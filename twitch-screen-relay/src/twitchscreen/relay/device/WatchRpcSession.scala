package twitchscreen.relay.device

import java.util.concurrent.{CompletableFuture, Semaphore, TimeUnit, TimeoutException}
import java.util.concurrent.atomic.{AtomicBoolean, AtomicInteger}
import scala.concurrent.duration.{DurationInt, FiniteDuration}
import twitchscreen.relay.http.Fail
import twitchscreen.relay.protocol.{Frame, WatchRpcCodec}

/** Per-connection bounded RPC bridge for tunneling AIP-136 watch requests/responses over the device's persistent TSB/3 socket. */
private[relay] final class WatchRpcSession(writeFrame: Array[Byte] => Boolean):
  private val permit = Semaphore(1)
  private val closed = AtomicBoolean(false)
  private val nextId = AtomicInteger(0)
  private val stateLock = new Object()
  private var inFlightId = 0
  private var pending: Option[CompletableFuture[Either[Fail, WatchRpcCodec.Response]]] = None
  private val assembler = WatchRpcCodec.ResponseAssembler()

  def execute(
      method: WatchRpcCodec.Method,
      pathAndQuery: String,
      body: Array[Byte],
      timeout: FiniteDuration = 5.seconds
  ): Either[Fail, WatchRpcCodec.Response] =
    if closed.get() then Left(Fail.Unavailable("device disconnected"))
    else if !permit.tryAcquire(500, TimeUnit.MILLISECONDS) then Left(Fail.Conflict("watch RPC busy on this device connection"))
    else
      try
        if closed.get() then Left(Fail.Unavailable("device disconnected"))
        else
          val requestId = allocateId()
          WatchRpcCodec.encodeRequestFrames(requestId, method, pathAndQuery, body) match
            case Left(err) => Left(Fail.IncorrectInput(err))
            case Right(frames) =>
              val future = new CompletableFuture[Either[Fail, WatchRpcCodec.Response]]()
              stateLock.synchronized:
                inFlightId = requestId
                assembler.reset()
                pending = Some(future)
              val sent = frames.forall(writeFrame)
              if !sent then
                clearPending(requestId)
                Left(Fail.Unavailable("failed to write watch RPC frame to device"))
              else
                try future.get(timeout.toMillis, TimeUnit.MILLISECONDS)
                catch
                  case _: TimeoutException => Left(Fail.Unavailable("device watch RPC timed out"))
                  case _: InterruptedException =>
                    Thread.currentThread().interrupt()
                    Left(Fail.Unavailable("watch RPC interrupted"))
                finally clearPending(requestId)
      finally permit.release()

  def onResponseFrame(frame: Frame): Unit =
    stateLock.synchronized:
      val currentId = inFlightId
      pending.foreach: future =>
        assembler.accept(frame, currentId) match
          case Right(Some(resp)) =>
            val _ = future.complete(Right(resp))
          case Right(None) => ()
          case Left(err) =>
            val _ = future.complete(Left(Fail.Unavailable(err)))

  def close(): Unit =
    if closed.compareAndSet(false, true) then
      stateLock.synchronized:
        pending.foreach: f =>
          val _ = f.complete(Left(Fail.Unavailable("device disconnected")))
        pending = None
        inFlightId = 0
        assembler.reset()

  private def clearPending(requestId: Int): Unit =
    stateLock.synchronized:
      if inFlightId == requestId then
        pending = None
        inFlightId = 0
        assembler.reset()

  private def allocateId(): Int =
    var candidate = 0
    while candidate == 0 do candidate = nextId.incrementAndGet() & 0xffff
    candidate
