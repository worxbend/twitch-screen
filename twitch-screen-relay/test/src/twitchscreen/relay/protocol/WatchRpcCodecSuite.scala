package twitchscreen.relay.protocol

import java.nio.charset.StandardCharsets

class WatchRpcCodecSuite extends munit.FunSuite:
  test("single-chunk and multi-chunk request encoding round-trips through frame headers"):
    val body = ("{\"mode\":\"combined\",\"pad\":\"" + ("a" * 320) + "\"}").getBytes(StandardCharsets.UTF_8)
    val frames = WatchRpcCodec
      .encodeRequestFrames(42, WatchRpcCodec.Method.Patch, "/v1/display?updateMask=mode", body)
      .fold(err => fail(err), identity)
    assertEquals(frames.size, 2)
    frames.foreach: raw =>
      val hdr = FrameHeader.decode(raw, 0).fold(err => fail(err.describe), identity)
      assertEquals(hdr.typeCode.value, WatchRpcCodec.RequestCode)
      assert(hdr.length <= Tsb3.MaxPayload)

  test("rejects oversized path or payload and reassembles multi-chunk responses"):
    assert(WatchRpcCodec.encodeRequestFrames(1, WatchRpcCodec.Method.Get, "/v1/" + ("x" * 200), Array.emptyByteArray).isLeft)
    assert(WatchRpcCodec.encodeRequestFrames(1, WatchRpcCodec.Method.Patch, "/v1/display", new Array[Byte](4097)).isLeft)

    val respBytes = ("{\"revision\":7,\"data\":\"" + ("b" * 350) + "\"}").getBytes(StandardCharsets.UTF_8)
    val respFrames = WatchRpcCodec.encodeResponseFrames(9, 200, respBytes).fold(err => fail(err), identity)
    assertEquals(respFrames.size, 2)
    val asm = WatchRpcCodec.ResponseAssembler()
    val parsed0 = Frame(FrameHeader.decode(respFrames(0), 0).fold(err => fail(err.describe), identity), respFrames(0).drop(Tsb3.HeaderSize))
    val parsed1 = Frame(FrameHeader.decode(respFrames(1), 0).fold(err => fail(err.describe), identity), respFrames(1).drop(Tsb3.HeaderSize))
    assertEquals(asm.accept(parsed0, 9), Right(None))
    val done = asm.accept(parsed1, 9).fold(err => fail(err), _.get)
    assertEquals(done.status, 200)
    assertEquals(String(done.body, StandardCharsets.UTF_8), String(respBytes, StandardCharsets.UTF_8))
