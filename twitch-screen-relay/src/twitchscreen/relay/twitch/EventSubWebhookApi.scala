package twitchscreen.relay.twitch

import com.github.plokhotnyuk.jsoniter_scala.core.{JsonReaderException, readFromString}
import com.github.twitch4j.eventsub.condition.EventSubCondition
import com.github.twitch4j.eventsub.{EventSubSubscription, EventSubSubscriptionStatus, EventSubTransportMethod}
import scala.jdk.CollectionConverters.*
import com.github.twitch4j.eventsub.subscriptions.{SubscriptionType, SubscriptionTypes}
import com.github.twitch4j.helix.TwitchHelix
import java.nio.charset.StandardCharsets.UTF_8
import java.security.MessageDigest
import java.time.{Clock, Instant}
import java.util.concurrent.{CompletableFuture, TimeUnit, TimeoutException}
import java.time.format.DateTimeParseException
import javax.crypto.Mac
import javax.crypto.spec.SecretKeySpec
import org.slf4j.LoggerFactory
import ox.discard
import ox.either.catching
import scala.util.control.NonFatal
import sttp.shared.Identity
import sttp.tapir.*
import sttp.tapir.server.ServerEndpoint
import twitchscreen.relay.bus.EventBus
import twitchscreen.relay.config.TwitchConfig
import twitchscreen.relay.http.{Fail, Http, ServerEndpoints}

/** The EventSub webhook transport: Twitch posts here instead of the relay holding a WebSocket open.
  *
  * The endpoint is unauthenticated by design — Twitch cannot present a credential — so the HMAC signature over (message id + timestamp +
  * body) *is* the authentication, and a body that fails it never reaches the bus. Authenticated IDs are retained through their entire
  * allowed timestamp window, so concurrent delivery and clock skew cannot publish the same event twice.
  */
private[twitch] final class EventSubWebhookApi(
    config: TwitchConfig,
    bus: EventBus,
    tracker: ChannelStateTracker,
    filter: BotFilter,
    clock: Clock,
    observeSubscription: (String, Option[String]) => Unit
) extends ServerEndpoints:
  import EventSubWebhookApi.*

  private val logger = LoggerFactory.getLogger(getClass)
  private var deduplication = WebhookDeduplication()
  private var broadcaster = Option.empty[String]
  private var subscriptions = Map.empty[String, String]
  private var registrations = Map.empty[String, CompletableFuture[String]]

  private[twitch] def useDeduplication(owner: WebhookDeduplication): Unit = synchronized:
    deduplication = owner

  /** Resolved provider identity, not operator-entered channel text, gates every supported callback. */
  private[twitch] def bindBroadcaster(id: String): Unit = synchronized:
    require(id.nonEmpty)
    if !broadcaster.contains(id) then
      subscriptions = Map.empty
      registrations = List("stream.online", "stream.offline", "channel.update", "channel.follow")
        .map(_ -> CompletableFuture[String]())
        .toMap
    broadcaster = Some(id)

  private[twitch] def prepareSubscription(kind: String): Unit = synchronized:
    if HealthComponent.subscription(kind).isDefined && broadcaster.isDefined then
      subscriptions = subscriptions - kind
      registrations = registrations.updated(kind, CompletableFuture[String]())

  private[twitch] def bindSubscription(kind: String, id: String): Unit = synchronized:
    if HealthComponent.subscription(kind).isDefined && id.nonEmpty && broadcaster.isDefined then
      subscriptions = subscriptions.updated(kind, id)
      registrations.get(kind).foreach(_.complete(id).discard)

  private def verifyIdentity(messageType: String, envelope: EventSubEnvelope): Either[Fail, Unit] =
    // Twitch's challenge may race the create-subscription response. Wait only for that bounded registration,
    // never while holding the owner lock and never bind an ID merely because an incoming body claims it.
    val registering = synchronized:
      val subscription = envelope.subscription
      val matches = broadcaster.isDefined && subscription.condition.flatMap(_.broadcasterUserId) == broadcaster
      if messageType == "webhook_callback_verification" && matches && subscriptions.get(subscription.kind).isEmpty then
        registrations.get(subscription.kind)
      else None
    val registered = registering.fold[Either[Fail, Unit]](Right(())): pending =>
      try
        pending.get(1, TimeUnit.SECONDS).discard
        Right(())
      catch case _: TimeoutException => Left(Fail.Unavailable("EventSub subscription awaiting reconciliation"))
    registered.flatMap: _ =>
      synchronized:
        val subscription = envelope.subscription
        if HealthComponent.subscription(subscription.kind).isEmpty then Right(())
        else
          val conditionMatches = broadcaster.isDefined && subscription.condition.flatMap(_.broadcasterUserId) == broadcaster
          val eventMatches = envelope.event.forall(payload =>
            payload.broadcasterUserId == broadcaster && payload.broadcasterUserLogin.contains(config.channel)
          )
          val id = subscription.id.filter(_.nonEmpty)
          // Reconciliation binds the provider's accepted ID. Unknown/retired challenges cannot activate current health.
          if conditionMatches && id.isDefined && subscriptions.get(subscription.kind) == id &&
            (messageType != "notification" || eventMatches)
          then Right(())
          else Left(Fail.Unauthorized("EventSub callback does not belong to the current broadcaster/subscription"))
  private val mapping = EventSubMapping(tracker, config.channel, event => filter.publish(bus, event))

  private val callbackServerEndpoint: ServerEndpoint[Any, Identity] =
    EventSubWebhookApi.callbackEndpoint.handle(handleCallback)

  override val endpoints: List[ServerEndpoint[Any, Identity]] = List(callbackServerEndpoint)

  private[twitch] def handleCallback(
      messageId: String,
      timestamp: String,
      signature: String,
      messageType: String,
      body: String
  ): Either[Fail, String] =
    for
      _ <- verifySignature(messageId, timestamp, signature, body)
      sent <- verifyFreshness(timestamp)
      envelope <- parse(body)
      _ <- verifyIdentity(messageType, envelope)
      response <-
        if messageType == "notification" || messageType == "revocation" then
          deduplication
            .claim(messageId, clock.instant(), sent.plus(ReplayWindow).plusNanos(1))
            .flatMap:
              case WebhookClaim.Duplicate => Right("")
              case WebhookClaim.Fresh     => dispatchClaimed(messageId, messageType, envelope)
        else dispatch(messageType, envelope)
    yield response

  private def dispatchClaimed(id: String, messageType: String, envelope: EventSubEnvelope): Either[Fail, String] =
    var completed = false
    try
      val result = dispatch(messageType, envelope)
      if result.isRight then
        deduplication.complete(id)
        completed = true
      result
    catch
      case NonFatal(error) =>
        logger.warn(s"EventSub dispatch failed (${error.getClass.getSimpleName}); allowing redelivery")
        Left(Fail.Unavailable("EventSub dispatch failed; retry delivery"))
    finally if !completed then deduplication.release(id)

  /** Twitch replays are valid signatures on stale bodies; ten minutes is the window Twitch documents. */
  private def verifyFreshness(timestamp: String): Either[Fail, Instant] =
    Instant
      .parse(timestamp)
      .catching[DateTimeParseException]
      .left
      .map(_ => Fail.IncorrectInput("unparseable Twitch-Eventsub-Message-Timestamp"))
      .filterOrElse(
        sent => java.time.Duration.between(sent, clock.instant()).abs().compareTo(ReplayWindow) <= 0,
        Fail.Unauthorized("Twitch-Eventsub-Message-Timestamp is outside the replay window")
      )

  private def verifySignature(messageId: String, timestamp: String, signature: String, body: String): Either[Fail, Unit] =
    val expected = "sha256=" + hmacSha256(config.eventSub.secret.value, messageId + timestamp + body)
    // Constant-time comparison: a length-sensitive `==` would leak the signature one byte at a time.
    if MessageDigest.isEqual(expected.getBytes(UTF_8), signature.getBytes(UTF_8)) then Right(())
    else
      logger.warn("Rejected an EventSub callback with a bad signature")
      Left(Fail.Unauthorized("bad Twitch-Eventsub-Message-Signature"))

  private def parse(body: String): Either[Fail, EventSubEnvelope] =
    readFromString[EventSubEnvelope](body)
      .catching[JsonReaderException]
      .left
      .map(error => Fail.IncorrectInput(s"unreadable EventSub payload: ${error.getMessage}"))
      .flatMap: envelope =>
        if Option(envelope.subscription).exists(sub => sub.kind != null && sub.kind.nonEmpty) then Right(envelope)
        else Left(Fail.IncorrectInput("missing EventSub subscription metadata"))

  private def dispatch(messageType: String, envelope: EventSubEnvelope): Either[Fail, String] = messageType match
    case "webhook_callback_verification" =>
      envelope.challenge
        .toRight(Fail.IncorrectInput("verification payload carried no challenge"))
        .tapRight: _ =>
          observeSubscription(envelope.subscription.kind, None)
          logger.info(s"Twitch verified the EventSub callback for ${envelope.subscription.kind}")

    case "notification" =>
      if HealthComponent.subscription(envelope.subscription.kind).isEmpty then Right("")
      else
        envelope.event
          .toRight(Fail.IncorrectInput("notification payload carried no event"))
          .map: payload =>
            mapping.dispatch(envelope.subscription.kind, payload)
            ""

    case "revocation" =>
      val reason = envelope.subscription.status.getOrElse("revoked")
      logger.warn(s"Twitch revoked the ${envelope.subscription.kind} subscription: $reason")
      observeSubscription(envelope.subscription.kind, Some(s"subscription $reason"))
      Right("")

    case unknown =>
      logger.debug(s"Ignoring EventSub message type '$unknown'")
      Right("")

private[twitch] object EventSubWebhookApi:
  private val ReplayWindow = java.time.Duration.ofMinutes(10)

  val callbackEndpoint: PublicEndpoint[(String, String, String, String, String), Fail, String, Any] =
    Http.callbackEndpoint.post
      .in("twitch" / "eventsub")
      .in(header[String]("Twitch-Eventsub-Message-Id"))
      .in(header[String]("Twitch-Eventsub-Message-Timestamp"))
      .in(header[String]("Twitch-Eventsub-Message-Signature"))
      .in(header[String]("Twitch-Eventsub-Message-Type"))
      .in(stringBody)
      .out(stringBody)
      .summary("Twitch EventSub callback")
      .description(
        "Called by Twitch, not by operators. Authenticated by the HMAC signature over the message id, timestamp and body."
      )

  def create(
      config: TwitchConfig,
      bus: EventBus,
      tracker: ChannelStateTracker,
      filter: BotFilter,
      clock: Clock,
      observeSubscription: (String, Option[String]) => Unit = (_, _) => ()
  ): EventSubWebhookApi =
    EventSubWebhookApi(config, bus, tracker, filter, clock, observeSubscription)

  /** The subscriptions Twitch grants any application, with no user's consent behind them. */
  def unscopedSubscriptions(broadcasterId: String): List[(SubscriptionType[?, ?, ?], EventSubCondition)] = List(
    SubscriptionTypes.STREAM_ONLINE -> EventSubFactory.streamOnline(broadcasterId),
    SubscriptionTypes.STREAM_OFFLINE -> EventSubFactory.streamOffline(broadcasterId),
    SubscriptionTypes.CHANNEL_UPDATE_V2 -> EventSubFactory.channelUpdate(broadcasterId)
  )

  /** Follows need `moderator:read:followers` granted to this application, so they can only be registered after consent. */
  def scopedSubscriptions(broadcasterId: String): List[(SubscriptionType[?, ?, ?], EventSubCondition)] = List(
    SubscriptionTypes.CHANNEL_FOLLOW_V2 -> EventSubFactory.follow(broadcasterId, broadcasterId)
  )

  /** Reconcile this application and broadcaster's subscriptions, removing obsolete callback URLs and duplicates. Application credentials
    * are selected by the client with no default user token.
    *
    * Every call here uses the application token, so a 401 from any of them calls `appTokenRejected` to have the session rebuild the client
    * with a fresh token. Iteration deliberately continues: each remaining kind is still observed as failed on this pass, so no component
    * keeps a stale healthy status, and the rebuild itself is paced by the maintenance loop rather than by this method.
    *
    * Each kind is observed once per pass: `Healthy` when an enabled subscription exists at our callback, `Awaiting` while Twitch has not
    * yet verified the callback, and `Failed` when any call for that kind threw.
    */
  def reconcileSubscriptions(
      helix: TwitchHelix,
      config: TwitchConfig,
      subscriptions: List[(SubscriptionType[?, ?, ?], EventSubCondition)],
      observe: (String, EventSubOutcome) => Unit,
      appTokenRejected: () => Unit,
      bindSubscription: (String, String) => Unit = (_, _) => (),
      prepareSubscription: String => Unit = _ => ()
  ): Unit =
    subscriptions.foreach: (kind, condition) =>
      try
        val existing = listSubscriptions(helix, kind).filter(sub =>
          sub.getCondition == condition && Option(sub.getTransport).exists(_.getMethod == EventSubTransportMethod.WEBHOOK)
        )
        val usable = existing.find(sub =>
          sub.getTransport.getCallback == config.eventSub.callbackUrl && (sub.getStatus == EventSubSubscriptionStatus.ENABLED ||
            sub.getStatus == EventSubSubscriptionStatus.WEBHOOK_CALLBACK_VERIFICATION_PENDING)
        )
        // List credentials constrain ownership to this client. Keep unrelated broadcasters/kinds/transports intact.
        existing
          .filterNot(sub => usable.exists(_.getId == sub.getId))
          .foreach: stale =>
            helix.deleteEventSubSubscription(null, stale.getId).execute().discard
        if usable.isEmpty then
          prepareSubscription(kind.getName)
          val created = helix
            .createEventSubSubscription(
              null,
              EventSubFactory.webhookSubscription(kind, condition, config.eventSub.callbackUrl, config.eventSub.secret.value)
            )
            .execute()
          created.getSubscriptions.asScala
            .filter(sub =>
              sub.getCondition == condition && Option(sub.getTransport).exists(transport =>
                transport.getMethod == EventSubTransportMethod.WEBHOOK && transport.getCallback == config.eventSub.callbackUrl
              )
            )
            .foreach(sub => bindSubscription(kind.getName, sub.getId))
          val enabled = created.getSubscriptions.asScala.exists(_.getStatus == EventSubSubscriptionStatus.ENABLED)
          observe(kind.getName, if enabled then EventSubOutcome.Healthy else EventSubOutcome.Awaiting)
        else
          usable.foreach(sub => bindSubscription(kind.getName, sub.getId))
          observe(
            kind.getName,
            if usable.exists(_.getStatus == EventSubSubscriptionStatus.ENABLED) then EventSubOutcome.Healthy else EventSubOutcome.Awaiting
          )
      catch
        case NonFatal(error) =>
          if HelixPoller.isUnauthorized(error) then appTokenRejected()
          observe(kind.getName, EventSubOutcome.Failed(s"registration failed (${error.getClass.getSimpleName}); retrying"))

  /** Bound remote pagination and detect repeated cursors; deletion waits until the whole listing completes. */
  private def listSubscriptions(helix: TwitchHelix, kind: SubscriptionType[?, ?, ?]): Vector[EventSubSubscription] =
    var cursor = Option.empty[String]
    var seen = Set.empty[String]
    var subscriptions = Vector.empty[EventSubSubscription]
    var more = true
    var pages = 0
    while more do
      if pages >= 100 then throw IllegalStateException("EventSub pagination exceeded 100 pages")
      val page = helix.getEventSubSubscriptions(null, null, kind, null, cursor.orNull, 100).execute()
      subscriptions = subscriptions ++ page.getSubscriptions.asScala
      pages += 1
      cursor = Option(page.getPagination).flatMap(page => Option(page.getCursor)).filter(_.nonEmpty)
      cursor.foreach: next =>
        if seen.contains(next) then throw IllegalStateException("EventSub pagination repeated a cursor")
        seen = seen + next
      more = cursor.isDefined
    subscriptions

  extension [E, T](either: Either[E, T])
    private def tapRight(effect: T => Unit): Either[E, T] =
      either.foreach(effect)
      either

private def hmacSha256(secret: String, message: String): String =
  val mac = Mac.getInstance("HmacSHA256")
  mac.init(SecretKeySpec(secret.getBytes(UTF_8), "HmacSHA256"))
  mac.doFinal(message.getBytes(UTF_8)).map(byte => f"$byte%02x").mkString
