package twitchscreen.relay.protocol

import java.nio.charset.StandardCharsets

/** Additive TSB/3 chunked RPC codec carrying AIP-136 watch configuration requests/responses over the existing TCP link.
  *
  * Preserves all classic TSB/3 and DESK/1 message tables unchanged: `0x2d` travels relay → device and `0x07` travels device → relay.
  */
private[relay] object WatchRpcCodec:
  val RequestCode: Int = 0x2d
  val ResponseCode: Int = 0x07

  val FlagFirst: Int = 0x01
  val FlagLast: Int = 0x02
  val FlagAbort: Int = 0x04

  val HeaderSize: Int = 8
  val MaxChunkData: Int = 240
  val MaxPayloadBytes: Int = 4096
  val MaxPathBytes: Int = 192

  enum Method(val code: Int):
    case Get extends Method(1)
    case Patch extends Method(2)
    case Post extends Method(3)

  final case class Response(status: Int, body: Array[Byte])

  def encodeRequestFrames(
      requestId: Int,
      method: Method,
      pathAndQuery: String,
      body: Array[Byte]
  ): Either[String, Vector[Array[Byte]]] =
    if requestId <= 0 || requestId > 0xffff then Left("requestId must be 1..65535")
    else
      val pathBytes = pathAndQuery.getBytes(StandardCharsets.UTF_8)
      val bodyBytes = Option(body).getOrElse(Array.emptyByteArray)
      val total = pathBytes.length + bodyBytes.length
      if pathBytes.isEmpty || pathBytes.length > MaxPathBytes then Left("watch RPC path empty or exceeds 192 bytes")
      else if total > MaxPayloadBytes then Left("watch RPC payload exceeds 4096 bytes")
      else
        val combined = new Array[Byte](total)
        System.arraycopy(pathBytes, 0, combined, 0, pathBytes.length)
        if bodyBytes.nonEmpty then System.arraycopy(bodyBytes, 0, combined, pathBytes.length, bodyBytes.length)

        val chunks = Vector.newBuilder[Array[Byte]]
        var offset = 0
        var chunkIndex = 0
        while offset < combined.length || chunkIndex == 0 do
          if chunkIndex > 255 then return Left("too many RPC chunks")
          val chunkLen = math.min(MaxChunkData, combined.length - offset)
          val isFirst = chunkIndex == 0
          val isLast = offset + chunkLen >= combined.length
          val flags = (if isFirst then FlagFirst else 0) | (if isLast then FlagLast else 0)

          val payloadLen = HeaderSize + chunkLen
          val frame = new Array[Byte](Tsb3.HeaderSize + payloadLen)
          frame(0) = Tsb3.Magic0
          frame(1) = Tsb3.Magic1
          frame(2) = Tsb3.Version.toByte
          frame(3) = RequestCode.toByte
          frame(4) = (payloadLen & 0xff).toByte
          frame(5) = ((payloadLen >>> 8) & 0xff).toByte
          frame(6) = 0
          frame(7) = Tsb3.headerCheck(frame)

          val p = Tsb3.HeaderSize
          frame(p + 0) = (requestId & 0xff).toByte
          frame(p + 1) = ((requestId >>> 8) & 0xff).toByte
          frame(p + 2) = (chunkIndex & 0xff).toByte
          frame(p + 3) = (flags & 0xff).toByte
          frame(p + 4) = (total & 0xff).toByte
          frame(p + 5) = ((total >>> 8) & 0xff).toByte
          frame(p + 6) = (method.code & 0xff).toByte
          frame(p + 7) = (pathBytes.length & 0xff).toByte
          if chunkLen > 0 then System.arraycopy(combined, offset, frame, p + HeaderSize, chunkLen)

          chunks += frame
          offset += chunkLen
          chunkIndex += 1
        Right(chunks.result())

  def encodeResponseFrames(requestId: Int, status: Int, body: Array[Byte]): Either[String, Vector[Array[Byte]]] =
    if requestId <= 0 || requestId > 0xffff then Left("requestId must be 1..65535")
    else
      val bodyBytes = Option(body).getOrElse(Array.emptyByteArray)
      val total = bodyBytes.length
      if total > MaxPayloadBytes then Left("watch RPC response exceeds 4096 bytes")
      else
        val chunks = Vector.newBuilder[Array[Byte]]
        var offset = 0
        var chunkIndex = 0
        while offset < total || chunkIndex == 0 do
          val chunkLen = math.min(MaxChunkData, total - offset)
          val isFirst = chunkIndex == 0
          val isLast = offset + chunkLen >= total
          val flags = (if isFirst then FlagFirst else 0) | (if isLast then FlagLast else 0)
          val payloadLen = HeaderSize + chunkLen
          val frame = new Array[Byte](Tsb3.HeaderSize + payloadLen)
          frame(0) = Tsb3.Magic0
          frame(1) = Tsb3.Magic1
          frame(2) = Tsb3.Version.toByte
          frame(3) = ResponseCode.toByte
          frame(4) = (payloadLen & 0xff).toByte
          frame(5) = ((payloadLen >>> 8) & 0xff).toByte
          frame(6) = 0
          frame(7) = Tsb3.headerCheck(frame)

          val p = Tsb3.HeaderSize
          frame(p + 0) = (requestId & 0xff).toByte
          frame(p + 1) = ((requestId >>> 8) & 0xff).toByte
          frame(p + 2) = (chunkIndex & 0xff).toByte
          frame(p + 3) = (flags & 0xff).toByte
          frame(p + 4) = (total & 0xff).toByte
          frame(p + 5) = ((total >>> 8) & 0xff).toByte
          frame(p + 6) = (status & 0xff).toByte
          frame(p + 7) = ((status >>> 8) & 0xff).toByte
          if chunkLen > 0 then System.arraycopy(bodyBytes, offset, frame, p + HeaderSize, chunkLen)

          chunks += frame
          offset += chunkLen
          chunkIndex += 1
        Right(chunks.result())

  final class ResponseAssembler:
    private var activeRequestId = 0
    private var expectedChunk = 0
    private var totalLength = 0
    private var haveLength = 0
    private var statusCode = 500
    private var buffer: Array[Byte] = Array.emptyByteArray

    def reset(): Unit =
      activeRequestId = 0
      expectedChunk = 0
      totalLength = 0
      haveLength = 0
      statusCode = 500
      buffer = Array.emptyByteArray

    def accept(frame: Frame, expectedRequestId: Int): Either[String, Option[Response]] =
      if frame.header.typeCode.value != ResponseCode then Left("unexpected watch RPC response frame type")
      else
        val p = frame.payload
        if p.length < HeaderSize then Left("short watch RPC response frame")
        else
          val reqId = (p(0) & 0xff) | ((p(1) & 0xff) << 8)
          val chunkIdx = p(2) & 0xff
          val flags = p(3) & 0xff
          val total = (p(4) & 0xff) | ((p(5) & 0xff) << 8)
          val status = (p(6) & 0xff) | ((p(7) & 0xff) << 8)
          val dataLen = p.length - HeaderSize
          if reqId != expectedRequestId then Right(None)
          else if (flags & ~0x07) != 0 then
            reset()
            Left("invalid watch RPC flags")
          else if (flags & FlagAbort) != 0 then
            reset()
            Left("watch RPC aborted by device")
          else if (flags & FlagFirst) != 0 then
            if chunkIdx != 0 || total > MaxPayloadBytes || dataLen > total then
              reset()
              Left("invalid initial watch RPC response chunk")
            else
              activeRequestId = reqId
              expectedChunk = 1
              totalLength = total
              statusCode = status
              buffer = new Array[Byte](total)
              haveLength = dataLen
              if dataLen > 0 then System.arraycopy(p, HeaderSize, buffer, 0, dataLen)
              if (flags & FlagLast) != 0 then
                if haveLength != totalLength then
                  reset()
                  Left("watch RPC response length mismatch")
                else
                  val out = Response(statusCode, buffer)
                  reset()
                  Right(Some(out))
              else Right(None)
          else if activeRequestId != reqId || chunkIdx != expectedChunk || total != totalLength || haveLength + dataLen > totalLength then
            reset()
            Left("unexpected watch RPC continuation chunk")
          else
            if dataLen > 0 then System.arraycopy(p, HeaderSize, buffer, haveLength, dataLen)
            haveLength += dataLen
            expectedChunk += 1
            if (flags & FlagLast) != 0 then
              if haveLength != totalLength then
                reset()
                Left("watch RPC response length mismatch")
              else
                val out = Response(statusCode, buffer)
                reset()
                Right(Some(out))
            else Right(None)
