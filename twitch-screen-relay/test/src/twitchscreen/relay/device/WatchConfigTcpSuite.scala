package twitchscreen.relay.device

import io.opentelemetry.api.OpenTelemetry
import java.net.{ServerSocket, URI}
import java.net.http.{HttpClient, HttpRequest, HttpResponse}
import java.nio.charset.StandardCharsets
import ox.{forkDiscard, supervised}
import scala.concurrent.duration.DurationInt
import twitchscreen.relay.config.{Hostname, HttpConfig, Port}
import twitchscreen.relay.http.HttpApi
import twitchscreen.relay.protocol.*

class WatchConfigTcpSuite extends munit.FunSuite:
  ox.logback.InheritableMDC.init

  test("forwards AIP-136 watch GET/PATCH/POST over TSB/3 TCP while preserving Twitch notifications"):
    val reservation = ServerSocket(0)
    val httpPort = reservation.getLocalPort
    reservation.close()
    val httpConfig = HttpConfig(
      Hostname("127.0.0.1").toOption.get,
      Port(httpPort).toOption.get,
      allowedHosts = List(s"127.0.0.1:$httpPort"),
      allowedOrigins = List(s"http://127.0.0.1:$httpPort")
    )

    supervised:
      val (hub, tcpPort) = TestRelay.start()
      val binding = HttpApi(List(new WatchConfigApi(hub), new DeviceApi(hub)), httpConfig, OpenTelemetry.noop()).start()
      val http = HttpClient.newHttpClient()
      val device = TestDevice(tcpPort)
      try
        device.hello("watch-01", lastSeq = 0)
        val greeting = device.receiveMany(2)
        assertEquals(greeting.map(_.header.typeCode.known), List(Some(MessageType.Welcome), Some(MessageType.Stats)))
        val connId = hub.links.head.connection.value

        // Device responder loop handling 0x2D chunks over TCP and returning 0x07 chunks
        forkDiscard:
          var continue = true
          while continue do
            device.receive() match
              case None => continue = false
              case Some(frame) if frame.header.typeCode.value == WatchRpcCodec.RequestCode =>
                val p = frame.payload
                val reqId = (p(0) & 0xff) | ((p(1) & 0xff) << 8)
                val pathLen = p(7) & 0xff
                val data = p.drop(WatchRpcCodec.HeaderSize)
                val path = String(data.take(pathLen), StandardCharsets.UTF_8)
                val body = String(data.drop(pathLen), StandardCharsets.UTF_8)
                val (status, json) =
                  if path.startsWith("/v1/display") then (200, s"{\"echoPath\":\"$path\",\"got\":$body}")
                  else if path == "/v1/themes/obsidian" then (403, "{\"error\":{\"code\":403,\"status\":\"PERMISSION_DENIED\"}}")
                  else (200, "{\"ok\":true}")
                WatchRpcCodec
                  .encodeResponseFrames(reqId, status, json.getBytes(StandardCharsets.UTF_8))
                  .foreach(_.foreach(device.sendBytes))
              case Some(_) => ()

        val base = s"http://127.0.0.1:$httpPort/api/v1/devices/$connId/watch"
        val patchReq = HttpRequest
          .newBuilder(URI.create(s"$base/display?updateMask=mode,theme"))
          .header("Content-Type", "application/json")
          .method("PATCH", HttpRequest.BodyPublishers.ofString("{\"mode\":\"combined\",\"theme\":\"solar\"}"))
          .build()
        val patchResp = http.send(patchReq, HttpResponse.BodyHandlers.ofString())
        assertEquals(patchResp.statusCode(), 200)
        assert(patchResp.body().contains("/v1/display?updateMask=mode,theme"))
        assert(patchResp.body().contains("\"theme\":\"solar\""))

        val roReq = HttpRequest
          .newBuilder(URI.create(s"$base/themes/obsidian"))
          .header("Content-Type", "application/json")
          .method("PATCH", HttpRequest.BodyPublishers.ofString("{\"bg\":\"#111111\"}"))
          .build()
        val roResp = http.send(roReq, HttpResponse.BodyHandlers.ofString())
        assertEquals(roResp.statusCode(), 403)

        val refreshReq = HttpRequest
          .newBuilder(URI.create(s"$base/sources:refresh"))
          .header("Content-Type", "application/json")
          .POST(HttpRequest.BodyPublishers.ofString("{}"))
          .build()
        assertEquals(http.send(refreshReq, HttpResponse.BodyHandlers.ofString()).statusCode(), 200)

        // Verify Twitch notifications keep flowing on the exact same TCP link
        assert(hub.publish(EventRequest(NotificationKind.Follow, "viewer", "", 10.seconds)).isRight)

        // Disconnect returns 503/404 cleanly instead of hanging
        device.close()
        Thread.sleep(150)
        val afterReq = HttpRequest.newBuilder(URI.create(s"$base/config")).GET().build()
        val afterResp = http.send(afterReq, HttpResponse.BodyHandlers.ofString())
        assert(Set(404, 503).contains(afterResp.statusCode()))
      finally
        device.close()
        http.close()
        binding.stop()
