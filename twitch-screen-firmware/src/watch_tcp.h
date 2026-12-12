#pragma once

#include <stddef.h>
#include <stdint.h>
#include "proto_codec.h"
#include "watch_api.h"

namespace watch {

constexpr uint8_t T_WATCH_RPC_REQ = 0x2Du;   // relay -> device
constexpr uint8_t T_WATCH_RPC_RESP = 0x07u;  // device -> relay

constexpr uint8_t RPC_FLAG_FIRST = 0x01u;
constexpr uint8_t RPC_FLAG_LAST  = 0x02u;
constexpr uint8_t RPC_FLAG_ABORT = 0x04u;

constexpr size_t RPC_HEADER_SIZE    = 8;
constexpr size_t RPC_MAX_CHUNK_DATA = 240;
constexpr size_t RPC_MAX_BODY       = 4096;
constexpr size_t RPC_MAX_PATH       = 192;

using RpcDispatchFn = uint16_t (*)(HttpMethod method, const char *path, const char *query,
                                   const char *body, size_t bodyLen,
                                   char *outJson, size_t outCap);

class TcpRpcBridge {
 public:
  void reset();

  // Consumes an incoming T_WATCH_RPC_REQ payload. Returns true if well-formed
  // enough to leave the link intact (even malformed RPC chunks never drop TCP).
  bool onRequestFrame(const uint8_t *payload, size_t len, RpcDispatchFn dispatch);

  bool hasPendingResponse() const { return txActive_; }

  template <typename Sender>
  void pumpOutput(Sender &sender) {
    if (!txActive_) return;
    while (txActive_) {
      const size_t remaining = txLen_ > txOffset_ ? (txLen_ - txOffset_) : 0;
      const size_t chunkLen = remaining > RPC_MAX_CHUNK_DATA ? RPC_MAX_CHUNK_DATA : remaining;
      const size_t payloadLen = RPC_HEADER_SIZE + chunkLen;
      const size_t frameLen = tsb::HEADER_SIZE + payloadLen;
      if (sender.available() < frameLen) break;

      uint8_t payload[tsb::MAX_PAYLOAD] = {};
      uint8_t flags = 0;
      if (txChunkIndex_ == 0) flags |= RPC_FLAG_FIRST;
      if (txOffset_ + chunkLen >= txLen_) flags |= RPC_FLAG_LAST;

      payload[0] = static_cast<uint8_t>(txRequestId_ & 0xFFu);
      payload[1] = static_cast<uint8_t>((txRequestId_ >> 8) & 0xFFu);
      payload[2] = txChunkIndex_;
      payload[3] = flags;
      payload[4] = static_cast<uint8_t>(txLen_ & 0xFFu);
      payload[5] = static_cast<uint8_t>((txLen_ >> 8) & 0xFFu);
      payload[6] = static_cast<uint8_t>(txStatus_ & 0xFFu);
      payload[7] = static_cast<uint8_t>((txStatus_ >> 8) & 0xFFu);
      if (chunkLen > 0) {
        for (size_t i = 0; i < chunkLen; ++i) {
          payload[RPC_HEADER_SIZE + i] = static_cast<uint8_t>(txBuf_[txOffset_ + i]);
        }
      }

      uint8_t frame[tsb::MAX_FRAME] = {};
      const tsb::EncodeResult encoded = tsb::encodeFrame(
          frame, sizeof(frame), T_WATCH_RPC_RESP, 0, payload, static_cast<uint16_t>(payloadLen));
      if (!encoded.ok() || !sender.enqueue(frame, encoded.size)) break;

      txOffset_ += chunkLen;
      ++txChunkIndex_;
      if ((flags & RPC_FLAG_LAST) != 0) {
        txActive_ = false;
        txLen_ = 0;
        txOffset_ = 0;
      }
    }
  }

 private:
  void resetRx();
  void stageResponse(uint16_t requestId, uint16_t status, const char *json, size_t len);

  bool rxActive_ = false;
  uint16_t rxRequestId_ = 0;
  uint8_t rxExpectedChunk_ = 0;
  uint16_t rxTotal_ = 0;
  uint16_t rxHave_ = 0;
  uint8_t rxMethod_ = 0;
  uint8_t rxPathLen_ = 0;
  char rxBuf_[RPC_MAX_BODY + 1] = {};

  bool txActive_ = false;
  uint16_t txRequestId_ = 0;
  uint16_t txStatus_ = 200;
  uint8_t txChunkIndex_ = 0;
  size_t txLen_ = 0;
  size_t txOffset_ = 0;
  char txBuf_[RPC_MAX_BODY + 1] = {};
};

}  // namespace watch
