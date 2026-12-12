package twitchscreen.relay.device

import java.io.{BufferedInputStream, IOException, OutputStream}
import java.net.Socket
import java.time.Clock
import java.util.concurrent.Semaphore
import java.util.concurrent.atomic.AtomicReference
import org.slf4j.LoggerFactory
import ox.*
import ox.channels.{Channel, ChannelClosed, Source}
import ox.either.catching
import scala.annotation.tailrec
import scala.concurrent.duration.{DurationInt, DurationLong, FiniteDuration}
import twitchscreen.relay.config.DeviceLinkConfig
import twitchscreen.relay.protocol.*

/** One device connection, from `HELLO` to teardown — TSB/3 as specified in `twitch-screen-firmware/docs/PROTOCOL.md`.
  *
  * The session owns the socket and both directions of it. The reader runs in the session's own thread and its return value is the reason
  * the link ended; the writer and the heartbeat are forks that the session's scope cancels. The single way either side ends the other is
  * closing the socket: a socket read on a virtual thread is interruptible, so closing it unblocks the reader immediately instead of waiting
  * out the idle timeout.
  *
  * Three things this rewrite is for, beyond the change of encoding:
  *
  *   - **Every refusal now says why.** v2 closed the socket silently, so a device could not tell a version mismatch from a crashed relay
  *     and never applied the 30 s backoff floor that a mismatch needs. §6.7's `BYE` costs thirty-two bytes, once, at teardown, and is
  *     always stamped with the version byte of the frame that provoked it — which is what lets a device read a refusal from a relay whose
  *     version it does not speak.
  *   - **§4.6's two-tier rule, the right way round.** A malformed *frame* must not kill the link (§4.3: skip it, count it, keep reading); a
  *     malformed *stream* must (§4.4/§4.5: resynchronise by one byte until the budget runs out, then `BYE(5)` and close). v2 had this
  *     inverted — it tolerated bad frames forever and closed hard, with no `BYE`, on an over-long one.
  *   - **A `PONG` is never queued.** §6.3 requires it be sent as soon as the reader returns, not coalesced or deferred behind other work.
  *     It is written straight to the socket from the reader thread, so a device that has fallen behind on events still gets its pongs and
  *     does not declare the link dead and re-trigger the burst it was already behind on.
  */
private[device] object DeviceSession:
  private val logger = LoggerFactory.getLogger(getClass)

  /** §7: a version mismatch needs a reflash, not a retry. Hammering the relay buries the one log line that explains it. */
  private val VersionMismatchBackoff: FiniteDuration = 30.seconds

  /** Negotiate the complete DESK profile only with a valid capability/tail; classic peers keep their exact legacy path. Tests may
    * explicitly disable negotiation to exercise the old-relay/new-device fallback.
    */
  def run(socket: Socket, config: DeviceLinkConfig, hub: DeviceHub, clock: Clock, deskEnabled: Boolean = true): Unit =
    val remote = String.valueOf(socket.getRemoteSocketAddress)
    supervised:
      try
        prepare(socket)
        val counters = LinkCounters(clock)
        val sink = FrameSink(socket.getOutputStream, counters)
        val writeBudget = AtomicReference(config.handshakeTimeout)
        // Armed by each write and blocked otherwise; the budget is read as the watcher picks a write up (§11.1 rule 2).
        forkDiscard(sink.watchDeadline(() => writeBudget.get())(closeQuietly(socket)))
        // Buffered so that a 176-byte EVENT does not cost one syscall per field; the reader still accumulates,
        // because a buffered stream short-counts exactly as an unbuffered one does (§2).
        val source = BufferedInputStream(socket.getInputStream, Tsb3.MaxFrame)
        val reader = FrameReader(source, math.min(config.maxFrameLength - Tsb3.HeaderSize, Tsb3.MaxPayload), counters)
        // §11.1 rule 2 / §12: both timeouts are budgets for one COMPLETE frame, not per-read waits. SO_TIMEOUT alone restarts
        // on every byte, so a peer trickling one byte every few seconds could hold the handshake, or a half-sent frame, open forever.
        def budget(timeout: FiniteDuration) = FrameBudget(timeout, millis => socket.setSoTimeout(millis))
        handshake(reader, budget(config.handshakeTimeout), config, counters, deskEnabled) match
          case Left(refusal) =>
            logger.info(s"Refused device at $remote: ${refusal.reason.describe}")
            refuse(sink, refusal)
          case Right(accepted) =>
            writeBudget.set(if accepted.desk.isDefined then 3.seconds else config.idleTimeout)
            val rpc = WatchRpcSession(bytes => sink.writeBytes(bytes.toVector, finalWrite = false) == WriteResult.Written)
            val io = SessionIo(socket, remote, sink, counters, config, accepted.caps, accepted.text, watchRpc = Some(rpc))
            try serve(reader, budget(config.idleTimeout), io, accepted.hello, hub, clock, accepted.desk)
            finally rpc.close()
      finally
        // Closed here in the scope body rather than through a scope finalizer: a finalizer runs only once the scope
        // has joined its forks, and unblocking those forks is exactly what this close is for.
        closeQuietly(socket)

  private def prepare(socket: Socket): Unit =
    socket.setTcpNoDelay(true) // notifications are small and latency-sensitive; Nagle would add up to 40 ms
    socket.setKeepAlive(true) // second net under the application heartbeat, per §12

  /** The accepted `HELLO`, the capabilities negotiated from it, and the text policy those capabilities imply. */
  private final case class Handshake(
      hello: DeviceMessage.Hello,
      caps: Capabilities,
      text: TextPolicy,
      desk: Option[DeskGreetingCodec.HelloTail]
  )

  private final case class SessionIo(
      socket: Socket,
      remote: String,
      sink: FrameSink,
      counters: LinkCounters,
      config: DeviceLinkConfig,
      caps: Capabilities,
      text: TextPolicy,
      desk: Option[DeskConnection] = None,
      watchRpc: Option[WatchRpcSession] = None
  )

  /** Why a device was turned away, and the `BYE` it is owed. `version` is the version byte of the frame that provoked the refusal (§6.7),
    * not this relay's — a device speaking v4 must be able to read the refusal.
    */
  private final case class Refusal(
      reason: DisconnectReason,
      bye: Option[(ByeCode, ByeDetail)],
      version: ProtocolVersion,
      retryAfter: FiniteDuration = 0.seconds
  )

  /** §11.2: before `WELCOME` has been exchanged, §4.3's "skip the frame and continue" does not apply. The first inbound frame must be a
    * valid `HELLO`; anything else — wrong type, short payload, wrong version, invalid device id, an `rx_max` below 256 — is fatal and
    * answered with a `BYE` and a close.
    */
  private def handshake(
      reader: FrameReader,
      budget: FrameBudget,
      config: DeviceLinkConfig,
      counters: LinkCounters,
      deskEnabled: Boolean
  ): Either[Refusal, Handshake] =
    readFrame(reader, budget) match
      case Left(Inbound.Timeout) =>
        Left(Refusal(DisconnectReason.HandshakeTimeout, Some((ByeCode.HandshakeTimeout, ByeDetail.Zero)), Tsb3.Version))
      case Left(Inbound.Closed(reason)) => Left(Refusal(reason, None, Tsb3.Version))
      case Left(Inbound.Broken(error))  => Left(framingRefusal(error, Tsb3.Version))
      case Right(frame) =>
        counters.recordReceived(frame.header.frameSize)
        val version = frame.header.version
        Tsb3Decoder.fromDevice(frame) match
          case Right(hello: DeviceMessage.Hello) =>
            val desk = if deskEnabled then DeskGreetingCodec.decodeHello(frame).toOption.flatten else None
            val supported =
              if desk.isDefined then Capabilities.RelaySupported | Capabilities.fromWire(DeskGreetingCodec.CapabilityBit)
              else Capabilities.RelaySupported
            val caps = supported.intersect(hello.caps)
            logger.debug(
              s"Device ${hello.deviceId.value} on firmware '${WireStrings.sanitise(hello.fwVersion.value)}' asked for caps 0x${hello.caps.value.toHexString}, " +
                s"granted 0x${caps.value.toHexString}, rx_max ${hello.rxMax.value}"
            )
            Right(Handshake(hello, caps, TextPolicy.forCapabilities(caps), desk))

          case Right(other) =>
            Left(
              Refusal(
                DisconnectReason.HandshakeRejected(s"expected HELLO, got ${other.messageType}"),
                Some((ByeCode.BadHandshake, ByeDetail.of(other.messageType.code))),
                version
              )
            )

          case Left(error @ ProtocolError.UnsupportedVersion(received, _)) =>
            Left(versionRefusal(ProtocolVersion.fromWire(received.toByte), config, DisconnectReason.HandshakeRejected(error.describe)))

          case Left(error) =>
            // Anything else in the handshake window is a bad handshake, whatever §4.3 would have made of it later.
            val advice = error.byeAdvice.orElse(Some((ByeCode.BadHandshake, ByeDetail.of(frame.header.typeCode.value))))
            Left(Refusal(DisconnectReason.HandshakeRejected(error.describe), advice, version))

  private def serve(
      reader: FrameReader,
      idle: FrameBudget,
      io: SessionIo,
      hello: DeviceMessage.Hello,
      hub: DeviceHub,
      clock: Clock,
      deskHello: Option[DeskGreetingCodec.HelloTail]
  )(using Ox): Unit =
    import io.*
    val outbound = Channel.buffered[Outbound](config.outboundQueueCapacity)
    val drained = Channel.buffered[Unit](1)
    val connection = attachAndAnnounce(
      hub,
      AttachRequest(
        hello.deviceId,
        remote,
        Tsb3.Version,
        hello.lastSeq,
        caps,
        outbound,
        counters,
        socket,
        drained,
        deskHello,
        hello.fwVersion.value,
        watchRpc
      )
    )
    val selected = io.copy(desk = hub.desk(connection))
    try
      forkDiscard:
        try
          selected.desk match
            case Some(owner) => writeDesk(selected, owner)
            case None        => writeLoop(selected, outbound)
        finally drained.doneOrClosed().discard
      forkDiscard:
        selected.desk match
          case Some(owner) =>
            forever:
              sleep(config.pingInterval)
              if !owner.heartbeat(RelayMessage.Ping(Token.fromWire(clock.instant().getEpochSecond))) then closeQuietly(socket)
          case None => heartbeat(outbound, config, counters, clock)
      hub.detach(connection, readLoop(reader, idle, selected))
    finally
      selected.desk.foreach(_.close())
      outbound.doneOrClosed().discard

  @tailrec
  private def writeDesk(io: SessionIo, owner: DeskConnection): Unit =
    owner.next() match
      case None => closeQuietly(io.socket)
      case Some(value) =>
        val valid = value.bytes.size <= io.config.maxFrameLength
        val result =
          if !valid then WriteResult.Failed
          else io.sink.writeBytes(value.bytes, (value.bytes(3) & 0xff) == MessageType.Bye.code)
        owner.written(value, result == WriteResult.Written)
        if result == WriteResult.Written then writeDesk(io, owner) else closeQuietly(io.socket)

  /** Attaches the connection and logs it. `hub.attach` returns a fresh [[ConnectionId]] even when it refuses (stopping / reclaim limit) and
    * queues a final BYE instead; only an admitted connection is logged (K-148).
    */
  private[device] def attachAndAnnounce(hub: DeviceHub, request: AttachRequest): ConnectionId =
    val connection = hub.attach(request)
    if hub.link(connection).isDefined then
      logger.info(
        s"Device ${request.device.value} attached as #${connection.value} from ${request.remoteAddress} (last_seq=${request.lastSeq.value})"
      )
    connection

  /** Drains the outbound queue onto the socket. Each step has one of three outcomes: a written frame continues the loop; a write or
    * encoding failure closes the socket, which is what ends the session; and a drained queue (the final BYE was sent, or the device was
    * detached) closes the socket too. The last two share an action but not a meaning, so queue completion never passes through
    * [[WriteResult]].
    *
    * §10.1 puts the encoding here rather than in the hub: a per-frame buffer inside the hub would break the ordering guarantee that makes
    * sequence numbers mean anything, and the text policy is per connection anyway — one device may have a UTF-8 font while another does not
    * (§9.3).
    */
  @tailrec
  private def writeLoop(io: SessionIo, outbound: Source[Outbound]): Unit =
    outbound.receiveOrClosed() match
      case frame: Outbound =>
        io.counters.dequeued()
        writeFrame(io, frame) match
          case WriteResult.Written => writeLoop(io, outbound)
          case WriteResult.Failed  => closeQuietly(io.socket) // a write or encoding failure ends the session
      case ChannelClosed.Done         => closeQuietly(io.socket) // the queue drained: final BYE sent, or detached
      case ChannelClosed.Error(cause) => throw cause

  private def writeFrame(io: SessionIo, frame: Outbound): WriteResult =
    import io.*
    val encoded = frame.encoded(text)
    if encoded.length > config.maxFrameLength then
      counters.recordDropped()
      logger.warn(s"Dropped a ${frame.message.messageType} frame of ${encoded.length} bytes, past the ${config.maxFrameLength} limit")
      oversizedFramePolicy(frame.message)
    else
      frame.message match
        case _: RelayMessage.Bye => sink.writeFinal(encoded)
        case _                   => sink.write(encoded)

  /** What the writer does after dropping a frame past the length limit. An EVENT stops the writer, because a later EVENT must never cross
    * the gap its sequence number leaves; any other frame is replaceable and may be skipped.
    */
  private[device] def oversizedFramePolicy(message: RelayMessage): WriteResult = message match
    case _: RelayMessage.Event => WriteResult.Failed
    case _                     => WriteResult.Written

  /** Both peers ping periodically and answer promptly; either side can detect a half-open connection (§12).
    */
  private[device] def heartbeat(outbound: Channel[Outbound], config: DeviceLinkConfig, counters: LinkCounters, clock: Clock): Unit =
    forever:
      sleep(config.pingInterval)
      offerPing(outbound, counters, clock)

  /** One heartbeat tick. A full queue counts as a dropped frame (K-151); a closed queue is teardown, not a drop. */
  private[device] def offerPing(outbound: Channel[Outbound], counters: LinkCounters, clock: Clock): Unit =
    counters.offerQueued(outbound, Outbound(RelayMessage.Ping(Token.fromWire(clock.instant().getEpochSecond)))) match
      case false => counters.recordDropped()
      case _     => ()

  @tailrec
  private def readLoop(reader: FrameReader, idle: FrameBudget, io: SessionIo): DisconnectReason =
    import io.*
    readFrame(reader, idle) match
      case Left(Inbound.Timeout)        => DisconnectReason.IdleTimeout
      case Left(Inbound.Closed(reason)) => reason
      case Left(Inbound.Broken(error))  =>
        // §4.4/§4.5: the framing invariant itself is broken and the resync budget is spent. Best-effort BYE, then close.
        val refusal = framingRefusal(error, Tsb3.Version)
        refuse(sink, refusal)
        refusal.reason
      case Right(frame) =>
        // §12: any inbound frame of any type resets the idle timer, including one that is about to be skipped.
        counters.recordReceived(frame.header.frameSize)
        handle(frame, io) match
          case Some(reason) => reason
          case None         => readLoop(reader, idle, io)

  private def handle(frame: Frame, io: SessionIo): Option[DisconnectReason] =
    import io.*
    if !frame.header.version.isCurrent then
      val refusal = versionRefusal(
        frame.header.version,
        config,
        DisconnectReason.ProtocolViolation(s"frame carried version ${frame.header.version.value}")
      )
      refuse(sink, refusal)
      Some(refusal.reason)
    else if frame.header.typeCode.known.contains(MessageType.Hello) then duplicateHello(sink, frame)
    else if frame.header.typeCode.value == WatchRpcCodec.ResponseCode then
      watchRpc.foreach(_.onResponseFrame(frame))
      None
    else if desk.isDefined && frame.header.typeCode.value == 0x06 then
      DeskReportCodec.decode(frame).flatMap(desk.get.report) match
        case Right(_)     => None
        case Left(detail) => Some(DisconnectReason.ProtocolViolation(detail))
    else if desk.isDefined && frame.header.typeCode.value == DeskTimeCodec.RequestCode then
      DeskTimeCodec.decodeRequest(frame) match
        case Right(probe) if desk.get.time(probe) => None
        case _                                    => Some(DisconnectReason.ProtocolViolation("invalid or overflowing TIME request"))
    else
      Tsb3Decoder.fromDevice(frame) match
        case Right(DeviceMessage.Ping(token)) =>
          // §6.3: answered as soon as the reader returns, straight onto the socket. Queueing it behind the outbound
          // backlog is how a device that has fallen behind stops getting pongs, declares the link dead, reconnects,
          // and re-triggers the very burst it was behind on.
          sink.write(EncodedFrame(RelayMessage.Pong(token))) match
            case WriteResult.Written => None
            case WriteResult.Failed  => Some(DisconnectReason.WriteFailed)

        case Right(DeviceMessage.Pong(_)) => None // liveness is already recorded by `counters.recordReceived`

        case Right(DeviceMessage.Ack(seq)) =>
          // §6.6: informational. Delivery is never conditional on it and the relay never withholds events because of it.
          if caps.contains(Capabilities.Ack) then counters.recordAck(seq.value)
          None

        case Right(_: DeviceMessage.Hello) => duplicateHello(sink, frame)

        case Left(error) => rejectInbound(frame, error, io)

  /** An inbound frame that did not decode: skipped (the link survives) or refused (the link closes), per the error's disposition. */
  private def rejectInbound(frame: Frame, error: ProtocolError, io: SessionIo): Option[DisconnectReason] =
    import io.*
    error.disposition match
      case ErrorDisposition.SkipFrame =>
        // §4.3: well-framed but not usable. Discard the payload, count it, keep the link. The resync budget
        // resets too, because the frame was correctly framed.
        counters.recordSkipped(error)
        if logger.isDebugEnabled then logger.debug(s"Skipping an inbound frame: ${error.describe}")
        None
      case ErrorDisposition.CloseLink | ErrorDisposition.Resynchronize =>
        val refusal = Refusal(DisconnectReason.ProtocolViolation(error.describe), error.byeAdvice, frame.header.version)
        refuse(sink, refusal)
        Some(refusal.reason)

  private def versionRefusal(version: ProtocolVersion, config: DeviceLinkConfig, reason: DisconnectReason): Refusal =
    Refusal(reason, Some((ByeCode.UnsupportedVersion, ByeDetail.of(config.protocolVersion))), version, VersionMismatchBackoff)

  private def duplicateHello(sink: FrameSink, frame: Frame): Option[DisconnectReason] =
    val refusal = Refusal(
      DisconnectReason.ProtocolViolation("a second HELLO on an established session"),
      Some((ByeCode.DuplicateHello, ByeDetail.Zero)),
      frame.header.version
    )
    refuse(sink, refusal)
    Some(refusal.reason)

  /** §6.7: `BYE` is advisory, best-effort and always the last frame on the connection. The sender closes immediately after writing it and
    * never waits for a reply, so a failed write here is not worth reporting.
    */
  private def refuse(sink: FrameSink, refusal: Refusal): Unit =
    refusal.bye.foreach: (code, detail) =>
      val bye = RelayMessage.Bye(code, detail, refusal.retryAfter, reasonFor(code))
      sink.writeFinal(EncodedFrame(bye, version = refusal.version)).discard

  /** §6.7: `reason` is for logs only and is never parsed. Twenty-three content bytes, so each of these is written to fit. */
  private def reasonFor(code: ByeCode): String = code match
    case ByeCode.UnsupportedVersion => "relay speaks v3 only"
    case ByeCode.BadHandshake       => "expected HELLO first"
    case ByeCode.InvalidDeviceId    => "device id not usable"
    case ByeCode.FramingViolation   => "stream out of frame"
    case ByeCode.DuplicateHello     => "second HELLO"
    case ByeCode.ServerShutdown     => "relay shutting down"
    case ByeCode.Replaced           => "device id reclaimed"
    case ByeCode.RateLimit          => "too many frames"
    case ByeCode.InvalidParameter   => "HELLO field rejected"
    case ByeCode.HandshakeTimeout   => "no HELLO in time"
    // §6.7 forbids sending 4 and 6 and no refusal carries them; this arm only keeps the match exhaustive.
    case ByeCode.InvalidSequence | ByeCode.FrameTooLarge => s"reserved code ${code.value}"
    case ByeCode.Unknown(raw)                            => s"refused, code $raw"

  private def framingRefusal(error: ProtocolError, version: ProtocolVersion): Refusal =
    Refusal(DisconnectReason.FramingViolation(error.describe), error.byeAdvice, version)

  /** Turns the reader's blocking I/O into values. A read timeout is the idle timeout, not a failure; end of stream is the peer closing. */
  private def readFrame(reader: FrameReader, budget: FrameBudget): Either[Inbound, Frame] =
    reader
      .read(Some(budget))
      .catching[IOException]
      .fold(
        error => Left(Inbound.Closed(DisconnectReason.ReadFailed(Option(error.getMessage).getOrElse(error.getClass.getSimpleName)))),
        {
          case Right(frame)                          => Right(frame)
          case Left(_: ProtocolError.FrameTimeout)   => Left(Inbound.Timeout)
          case Left(ProtocolError.EndOfStream)       => Left(Inbound.Closed(DisconnectReason.PeerClosed))
          case Left(_: ProtocolError.TruncatedFrame) => Left(Inbound.Closed(DisconnectReason.PeerClosed))
          case Left(error)                           => Left(Inbound.Broken(error))
        }
      )

  private def closeQuietly(socket: Socket): Unit =
    socket.close().catching[IOException].left.foreach(error => logger.debug("Closing a device socket failed", error))

/** What one read attempt produced, when it did not produce a frame. */
private enum Inbound:
  /** No complete frame before the deadline: the handshake timeout before `WELCOME`, the idle timeout after it. */
  case Timeout

  /** The stream ended, cleanly or under our feet. There is nobody left to send a `BYE` to. */
  case Closed(reason: DisconnectReason)

  /** §4.4/§4.5: the framing invariant is broken past the resync budget. */
  case Broken(error: ProtocolError)

/** The one place bytes reach the socket, and therefore the one place they are serialised.
  *
  * Two threads legitimately write to a device: the writer fork draining the outbound queue, and the reader thread answering a `PING` the
  * moment it arrives (§6.3). Without this monitor those two could interleave halfway through a frame, which on a binary wire is
  * indistinguishable from corruption and would cost the device its resync budget. The monitor protects frame ordering and the final-BYE
  * guard. The write deadline is armed per write through a [[WriteDeadline]] that lives outside the monitor, so a writer blocked inside
  * `write` cannot hold its own deadline hostage.
  */
private[device] final class FrameSink(target: OutputStream, counters: LinkCounters, deadline: WriteDeadline = WriteDeadline()):
  private val logger = LoggerFactory.getLogger(classOf[FrameSink])

  /** Set once a `BYE` has been written; guarded by this object's monitor like every write. */
  private var closed = false

  /** Runs `onOverdue` whenever one write stays in flight past `limit`; see [[WriteDeadline.watch]]. Never returns. */
  def watchDeadline(limit: () => FiniteDuration)(onOverdue: => Unit): Nothing = deadline.watch(limit)(onOverdue)

  /** Returns Failed once the socket is gone, or once a `BYE` has gone out, which is the writer fork's signal to stop. §14: the byte count
    * is the true one, `8 + length`.
    */
  def write(frame: EncodedFrame): WriteResult = synchronized:
    if closed then WriteResult.Failed
    else
      try
        deadline.begin()
        frame.writeTo(target)
        target.flush()
        counters.recordSent(frame.length)
        WriteResult.Written
      catch
        case error: IOException =>
          logger.debug("Write to a device failed", error)
          closed = true
          WriteResult.Failed
      finally deadline.end()

  /** §6.7: `BYE` is always the last frame on the connection. Every write after this one is refused, so an `EVENT`, `STATS` or `PING` still
    * queued for the writer fork can never follow it onto the wire; the writer then closes the socket, as a refused write always does.
    */
  def writeBytes(bytes: Vector[Byte], finalWrite: Boolean): WriteResult = synchronized:
    if closed then WriteResult.Failed
    else
      try
        deadline.begin()
        target.write(bytes.toArray)
        target.flush()
        counters.recordSent(bytes.size)
        if finalWrite then closed = true
        WriteResult.Written
      catch
        case _: IOException =>
          closed = true
          WriteResult.Failed
      finally deadline.end()

  def writeFinal(frame: EncodedFrame): WriteResult = synchronized:
    val written = write(frame)
    closed = true
    written

/** K-140: the deadline for the one socket write in flight, armed when the write starts and cleared when it ends.
  *
  * The watcher blocks on a signal that only [[begin]] raises, so an idle session costs no wakeups at all. Once signalled it sleeps until
  * exactly `start + limit` of the write it saw, then runs `onOverdue` only if that same write is still in flight — each write is a distinct
  * token, so a later write never inherits an earlier one's deadline, and there is no poll lag past the budget. A write that begins while
  * the watcher waits on an earlier one leaves a permit behind, so the watcher re-arms from that write's own start.
  *
  * `begin` and `end` touch only an atomic and a semaphore, never the [[FrameSink]] monitor, so the watcher can close the socket while a
  * writer is blocked inside it.
  */
private[device] final class WriteDeadline(
    sleeper: FiniteDuration => Unit = duration => sleep(duration),
    nanoTime: () => Long = () => System.nanoTime()
):
  /** One write; compared by reference, so two writes that start in the same nanosecond are still distinct. */
  private final class Armed(val startedNanos: Long)

  private val inFlight = AtomicReference(Option.empty[Armed])
  private val signal = Semaphore(0)

  def begin(): Unit =
    inFlight.set(Some(Armed(nanoTime())))
    signal.release()

  def end(): Unit = inFlight.set(None)

  /** Blocks (interruptibly, so scope cancellation ends it) until a write is armed; never returns. */
  @tailrec
  def watch(limit: () => FiniteDuration)(onOverdue: => Unit): Nothing =
    signal.acquire()
    signal.drainPermits().discard
    inFlight
      .get()
      .foreach: write =>
        val remaining = write.startedNanos + limit().toNanos - nanoTime()
        if remaining > 0 then sleeper(remaining.nanos)
        if inFlight.get().exists(_ eq write) then onOverdue
    watch(limit)(onOverdue)

/** The outcome of writing one frame. `Failed` means only a write or encoding failure (or an EVENT that could not be sent), never queue
  * completion.
  */
private[device] enum WriteResult:
  case Written, Failed
