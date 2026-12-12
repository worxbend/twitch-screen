package twitchscreen.relay.device

import java.nio.charset.StandardCharsets
import sttp.model.StatusCode
import sttp.shared.Identity
import sttp.tapir.*
import sttp.tapir.server.ServerEndpoint
import twitchscreen.relay.http.{Fail, Http, ServerEndpoints}
import twitchscreen.relay.protocol.WatchRpcCodec

/** Management endpoints forwarding device-level watch/theme/sensor/weather/FX AIP-136 requests over the existing TSB/3 TCP link. */
final class WatchConfigApi(hub: DeviceHub) extends ServerEndpoints:
  import WatchConfigApi.*

  private def forward(
      connection: ConnectionId,
      method: WatchRpcCodec.Method,
      path: String,
      updateMask: Option[String],
      body: String
  ): Either[Fail, (StatusCode, String)] =
    hub.watchRpcSession(connection) match
      case None => Left(Fail.NotFound(s"No connected device session #${connection.value} supports watch RPC"))
      case Some(session) =>
        val query = updateMask.filter(_.nonEmpty).map(m => s"?updateMask=$m").getOrElse("")
        val payload = Option(body).getOrElse("").getBytes(StandardCharsets.UTF_8)
        session.execute(method, s"$path$query", payload).map { resp =>
          val code = StatusCode.safeApply(resp.status) match
            case Right(sc) => sc
            case Left(_)   => StatusCode.InternalServerError
          (code, String(resp.body, StandardCharsets.UTF_8))
        }

  override val endpoints: List[ServerEndpoint[Any, Identity]] = List(
    getStatusEndpoint.handle(connection => forward(connection, WatchRpcCodec.Method.Get, "/v1/status", None, "")),
    getConfigEndpoint.handle(connection => forward(connection, WatchRpcCodec.Method.Get, "/v1/config", None, "")),
    getThemesEndpoint.handle(connection => forward(connection, WatchRpcCodec.Method.Get, "/v1/themes", None, "")),
    getThemeEndpoint.handle((connection, id) => forward(connection, WatchRpcCodec.Method.Get, s"/v1/themes/$id", None, "")),
    patchThemeEndpoint.handle { (connection, id, mask, body) =>
      forward(connection, WatchRpcCodec.Method.Patch, s"/v1/themes/$id", mask, body)
    },
    postDisplayApplyEndpoint.handle((connection, body) => forward(connection, WatchRpcCodec.Method.Post, "/v1/display:apply", None, body)),
    postSourcesRefreshEndpoint.handle((connection, body) =>
      forward(connection, WatchRpcCodec.Method.Post, "/v1/sources:refresh", None, body)
    ),
    postConfigResetEndpoint.handle((connection, body) => forward(connection, WatchRpcCodec.Method.Post, "/v1/config:reset", None, body)),
    getResourceEndpoint.handle { (connection, resource) =>
      if !Resources.contains(resource) then Left(Fail.NotFound(s"Unknown watch resource: $resource"))
      else forward(connection, WatchRpcCodec.Method.Get, s"/v1/$resource", None, "")
    },
    patchResourceEndpoint.handle { (connection, resource, mask, body) =>
      if !Resources.contains(resource) then Left(Fail.NotFound(s"Unknown watch resource: $resource"))
      else forward(connection, WatchRpcCodec.Method.Patch, s"/v1/$resource", mask, body)
    }
  )

object WatchConfigApi:
  private val Resources: Set[String] = Set("display", "clock", "weather", "sensors", "exchangeRate", "relay")

  private val jsonResponse = statusCode.and(stringJsonBody).and(header("Cache-Control", "no-store"))

  val getStatusEndpoint: PublicEndpoint[ConnectionId, Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.get
      .in("devices" / path[ConnectionId]("connection") / "watch" / "status")
      .out(jsonResponse)
      .summary("Read live watch runtime status over the device TCP link")
      .tag("watch")

  val getConfigEndpoint: PublicEndpoint[ConnectionId, Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.get
      .in("devices" / path[ConnectionId]("connection") / "watch" / "config")
      .out(jsonResponse)
      .summary("Read full watch configuration persisted on the device")
      .tag("watch")

  val getThemesEndpoint: PublicEndpoint[ConnectionId, Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.get
      .in("devices" / path[ConnectionId]("connection") / "watch" / "themes")
      .out(jsonResponse)
      .summary("List built-in and custom watch themes on the device")
      .tag("watch")

  val getThemeEndpoint: PublicEndpoint[(ConnectionId, String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.get
      .in("devices" / path[ConnectionId]("connection") / "watch" / "themes" / path[String]("themeId"))
      .out(jsonResponse)
      .summary("Read one watch theme palette on the device")
      .tag("watch")

  val patchThemeEndpoint: PublicEndpoint[(ConnectionId, String, Option[String], String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.patch
      .in("devices" / path[ConnectionId]("connection") / "watch" / "themes" / path[String]("themeId"))
      .in(query[Option[String]]("updateMask"))
      .in(stringJsonBody)
      .out(jsonResponse)
      .summary("Update the mutable custom watch theme on the device")
      .tag("watch")

  val getResourceEndpoint: PublicEndpoint[(ConnectionId, String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.get
      .in("devices" / path[ConnectionId]("connection") / "watch" / path[String]("resource"))
      .out(jsonResponse)
      .summary("Read one watch configuration resource (display, clock, weather, sensors, exchangeRate, relay)")
      .tag("watch")

  val patchResourceEndpoint: PublicEndpoint[(ConnectionId, String, Option[String], String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.patch
      .in("devices" / path[ConnectionId]("connection") / "watch" / path[String]("resource"))
      .in(query[Option[String]]("updateMask"))
      .in(stringJsonBody)
      .out(jsonResponse)
      .summary("Patch one watch configuration resource on the device")
      .tag("watch")

  val postDisplayApplyEndpoint: PublicEndpoint[(ConnectionId, String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.post
      .in("devices" / path[ConnectionId]("connection") / "watch" / "display:apply")
      .in(stringJsonBody)
      .out(jsonResponse)
      .summary("Immediately apply display settings on the device")
      .tag("watch")

  val postSourcesRefreshEndpoint: PublicEndpoint[(ConnectionId, String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.post
      .in("devices" / path[ConnectionId]("connection") / "watch" / "sources:refresh")
      .in(stringJsonBody)
      .out(jsonResponse)
      .summary("Trigger an immediate fetch of weather/sensors/exchangeRate sources on the device")
      .tag("watch")

  val postConfigResetEndpoint: PublicEndpoint[(ConnectionId, String), Fail, (StatusCode, String), Any] =
    Http.baseEndpoint.post
      .in("devices" / path[ConnectionId]("connection") / "watch" / "config:reset")
      .in(stringJsonBody)
      .out(jsonResponse)
      .summary("Reset watch configuration on the device to defaults")
      .tag("watch")
