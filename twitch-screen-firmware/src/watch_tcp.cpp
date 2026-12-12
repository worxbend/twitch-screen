#include "watch_tcp.h"

#include <stdio.h>
#include <string.h>

namespace watch {

void TcpRpcBridge::reset() {
  resetRx();
  txActive_ = false;
  txRequestId_ = 0;
  txStatus_ = 200;
  txChunkIndex_ = 0;
  txLen_ = 0;
  txOffset_ = 0;
}

void TcpRpcBridge::resetRx() {
  rxActive_ = false;
  rxRequestId_ = 0;
  rxExpectedChunk_ = 0;
  rxTotal_ = 0;
  rxHave_ = 0;
  rxMethod_ = 0;
  rxPathLen_ = 0;
}

void TcpRpcBridge::stageResponse(uint16_t requestId, uint16_t status, const char *json, size_t len) {
  if (!json) {
    static const char ERR[] = "{\"error\":{\"code\":500,\"status\":\"INTERNAL\",\"message\":\"empty response\"}}";
    status = 500;
    json = ERR;
    len = strlen(ERR);
  }
  if (len > RPC_MAX_BODY) {
    static const char OVER[] = "{\"error\":{\"code\":500,\"status\":\"INTERNAL\",\"message\":\"response too large\"}}";
    status = 500;
    json = OVER;
    len = strlen(OVER);
  }
  if (json != txBuf_) {
    memcpy(txBuf_, json, len);
  }
  txBuf_[len] = '\0';
  txActive_ = true;
  txRequestId_ = requestId;
  txStatus_ = status;
  txChunkIndex_ = 0;
  txLen_ = len;
  txOffset_ = 0;
}

bool TcpRpcBridge::onRequestFrame(const uint8_t *payload, size_t len, RpcDispatchFn dispatch) {
  if (!payload || len < RPC_HEADER_SIZE || len > tsb::MAX_PAYLOAD) {
    resetRx();
    return false;
  }
  const uint16_t reqId = static_cast<uint16_t>(payload[0]) | (static_cast<uint16_t>(payload[1]) << 8);
  const uint8_t chunkIdx = payload[2];
  const uint8_t flags = payload[3];
  const uint16_t totalLen = static_cast<uint16_t>(payload[4]) | (static_cast<uint16_t>(payload[5]) << 8);
  const uint8_t methodRaw = payload[6];
  const uint8_t pathLen = payload[7];
  const size_t dataLen = len - RPC_HEADER_SIZE;

  if (reqId == 0 || (flags & ~0x07u) != 0) {
    resetRx();
    return false;
  }
  if ((flags & RPC_FLAG_ABORT) != 0) {
    if (rxActive_ && rxRequestId_ == reqId) resetRx();
    return true;
  }

  if ((flags & RPC_FLAG_FIRST) != 0) {
    if (chunkIdx != 0 || totalLen == 0 || totalLen > RPC_MAX_BODY ||
        pathLen == 0 || pathLen > RPC_MAX_PATH || pathLen > totalLen ||
        methodRaw < 1 || methodRaw > 3 || dataLen > totalLen) {
      resetRx();
      return false;
    }
    rxActive_ = true;
    rxRequestId_ = reqId;
    rxExpectedChunk_ = 1;
    rxTotal_ = totalLen;
    rxHave_ = static_cast<uint16_t>(dataLen);
    rxMethod_ = methodRaw;
    rxPathLen_ = pathLen;
    if (dataLen > 0) memcpy(rxBuf_, payload + RPC_HEADER_SIZE, dataLen);
  } else {
    if (!rxActive_ || reqId != rxRequestId_ || chunkIdx != rxExpectedChunk_ ||
        totalLen != rxTotal_ || static_cast<size_t>(rxHave_) + dataLen > rxTotal_) {
      resetRx();
      return false;
    }
    if (dataLen > 0) memcpy(rxBuf_ + rxHave_, payload + RPC_HEADER_SIZE, dataLen);
    rxHave_ = static_cast<uint16_t>(rxHave_ + dataLen);
    ++rxExpectedChunk_;
  }

  if ((flags & RPC_FLAG_LAST) == 0) return true;

  if (rxHave_ != rxTotal_) {
    resetRx();
    return false;
  }

  char pathAndQuery[RPC_MAX_PATH + 1] = {};
  memcpy(pathAndQuery, rxBuf_, rxPathLen_);
  pathAndQuery[rxPathLen_] = '\0';

  const char *query = "";
  char *qMark = strchr(pathAndQuery, '?');
  if (qMark) {
    *qMark = '\0';
    query = qMark + 1;
  }

  const char *body = rxBuf_ + rxPathLen_;
  const size_t bodyLen = static_cast<size_t>(rxTotal_ - rxPathLen_);

  HttpMethod method = HttpMethod::Get;
  if (rxMethod_ == 2) method = HttpMethod::Patch;
  else if (rxMethod_ == 3) method = HttpMethod::Post;

  txActive_ = false;
  txBuf_[0] = '\0';
  uint16_t status = 500;
  if (dispatch) {
    status = dispatch(method, pathAndQuery, query, body, bodyLen, txBuf_, sizeof(txBuf_));
  } else {
    snprintf(txBuf_, sizeof(txBuf_),
             "{\"error\":{\"code\":500,\"status\":\"INTERNAL\",\"message\":\"no dispatcher\"}}");
  }
  stageResponse(reqId, status, txBuf_, strnlen(txBuf_, RPC_MAX_BODY));
  resetRx();
  return true;
}

}  // namespace watch
