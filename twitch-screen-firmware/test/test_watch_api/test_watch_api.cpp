#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "watch_api.h"
#include "watch_json.h"
#include "watch_service.h"
#include "watch_tcp.h"

namespace {

unsigned checks = 0;
unsigned failures = 0;

void check(bool ok, const char *msg) {
  ++checks;
  if (!ok) {
    ++failures;
    printf("FAIL: %s\n", msg);
  }
}

struct MockSender {
  size_t cap = 512;
  std::vector<std::vector<uint8_t>> frames;
  size_t available() const { return cap; }
  bool enqueue(const uint8_t *frame, size_t size) {
    frames.emplace_back(frame, frame + size);
    return true;
  }
};

}  // namespace

extern "C" void uiFaultHalt(const char *, int) {
  abort();
}

int main() {
  watch::testReset();
  char buf[4096];
  watch::ApiActions act;
  watch::WatchSnapshot &snap = watch::testState();

  // 1. Default config has NO hardcoded private Chillmate URL and sensors disabled
  check(watch::handleRequest(watch::HttpMethod::Get, "/v1/config", "", nullptr, 0,
                             snap, buf, sizeof(buf), act) == 200,
        "GET /v1/config succeeds");
  check(strstr(buf, "\"enabled\":false") != nullptr && strstr(buf, "\"url\":\"\"") != nullptr,
        "sensors disabled with empty URL by default");
  check(strstr(buf, "192.168") == nullptr, "no hardcoded private IP in default config");

  // 2. Patch display with updateMask + apply
  const char *dispPatch = "{\"mode\":\"weather\",\"theme\":\"solar\",\"brightness\":55}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/display", "updateMask=mode,theme",
                             dispPatch, strlen(dispPatch), snap, buf, sizeof(buf), act) == 200,
        "PATCH /v1/display with updateMask succeeds");
  check(snap.config.display.mode == watch::WatchMode::Weather, "mode updated by mask");
  check(strcmp(snap.config.display.theme, "solar") == 0, "theme updated by mask");
  check(snap.config.display.brightness == 90, "unmasked brightness preserved");
  check(act.configChanged && act.displayChanged, "display flags set");

  // 3. Unknown updateMask field / unknown JSON field / duplicate key rejection
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/display", "updateMask=bogus",
                             dispPatch, strlen(dispPatch), snap, buf, sizeof(buf), act) == 400,
        "unknown updateMask field returns 400");
  const char *dupJson = "{\"brightness\":60,\"brightness\":70}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/display", "",
                             dupJson, strlen(dupJson), snap, buf, sizeof(buf), act) == 400,
        "duplicate JSON key rejected with 400");
  const char *unknownKey = "{\"unknownField\":1}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/display", "",
                             unknownKey, strlen(unknownKey), snap, buf, sizeof(buf), act) == 400,
        "unknown JSON key rejected with 400");

  // 4. Write-only weather apiKey masking
  const char *wxPatch = "{\"provider\":\"openweathermap\",\"apiKey\":\"secret-key-123\",\"city\":\"Lviv\"}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/weather", "",
                             wxPatch, strlen(wxPatch), snap, buf, sizeof(buf), act) == 200,
        "PATCH /v1/weather succeeds");
  check(strstr(buf, "\"apiKeySet\":true") != nullptr, "apiKeySet reported true");
  check(strstr(buf, "secret-key-123") == nullptr, "apiKey is never echoed in response");

  // 5. Sensors enable requires valid http(s) URL
  const char *badSensors = "{\"enabled\":true}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/sensors", "",
                             badSensors, strlen(badSensors), snap, buf, sizeof(buf), act) == 400,
        "enabling sensors without url fails with 400");
  const char *goodSensors =
      "{\"enabled\":true,\"url\":\"http://chillmate.local/metrics\",\"sensorName\":\"living-room\",\"refreshSeconds\":15}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/sensors", "",
                             goodSensors, strlen(goodSensors), snap, buf, sizeof(buf), act) == 200,
        "configuring Chillmate URL succeeds");
  check(strstr(buf, "\"enabled\":true") != nullptr &&
            strstr(buf, "http://chillmate.local/metrics") != nullptr,
        "sensors URL persisted in response");

  // 6. Exchange rate & Relay endpoints
  const char *fxPatch = "{\"provider\":\"privatbank\",\"refreshSeconds\":600}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/exchangeRate", "",
                             fxPatch, strlen(fxPatch), snap, buf, sizeof(buf), act) == 200 &&
            act.refreshFx,
        "PATCH /v1/exchangeRate triggers refresh");
  const char *relPatch = "{\"host\":\"relay.local\",\"port\":9001}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/relay", "",
                             relPatch, strlen(relPatch), snap, buf, sizeof(buf), act) == 200 &&
            act.relayChanged && snap.config.relay.port == 9001,
        "PATCH /v1/relay updates host and port");

  // 7. Themes: built-ins read-only (403), custom editable (200)
  check(watch::handleRequest(watch::HttpMethod::Get, "/v1/themes", "", nullptr, 0,
                             snap, buf, sizeof(buf), act) == 200 &&
            strstr(buf, "\"obsidian\"") != nullptr && strstr(buf, "\"custom\"") != nullptr,
        "GET /v1/themes returns built-ins and custom");
  const char *themePatch = "{\"palette\":{\"primary\":\"#112233\"}}";
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/themes/obsidian", "",
                             themePatch, strlen(themePatch), snap, buf, sizeof(buf), act) == 403,
        "PATCH built-in theme refused with 403");
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/themes/missing", "",
                             themePatch, strlen(themePatch), snap, buf, sizeof(buf), act) == 404,
        "unknown theme returns 404");
  check(watch::handleRequest(watch::HttpMethod::Patch, "/v1/themes/custom", "",
                             themePatch, strlen(themePatch), snap, buf, sizeof(buf), act) == 200 &&
            snap.config.customTheme.primary == 0x112233u,
        "PATCH /v1/themes/custom updates palette");

  // 8. AIP-136 custom methods: :apply, :refresh, :reset
  check(watch::handleRequest(watch::HttpMethod::Post, "/v1/sources:refresh", "",
                             "{\"sources\":[\"sensors\",\"exchangeRate\"]}", 38,
                             snap, buf, sizeof(buf), act) == 200 &&
            act.refreshSensors && act.refreshFx && !act.refreshWeather,
        "POST /v1/sources:refresh queues requested subset");
  check(watch::handleRequest(watch::HttpMethod::Post, "/v1/config:reset", "", "{}", 2,
                             snap, buf, sizeof(buf), act) == 200 &&
            snap.config.display.mode == watch::WatchMode::Combined &&
            !snap.config.sensors.enabled,
        "POST /v1/config:reset restores defaults");

  // 9. TcpRpcBridge multi-chunk request assembly + multi-chunk response pumping
  watch::TcpRpcBridge bridge;
  const char *rpcPath = "/v1/clock";
  // Repeat whitespace or long payload > 240B to span multiple chunks
  char bigPatch[360];
  snprintf(bigPatch, sizeof(bigPatch),
           "{\"timezone\":\"UTC0\",\"use24h\":false,\"showSeconds\":false,"
           "\"ntpServer\":\"time.cloudflare.com\"}%180s",
           " ");
  std::vector<uint8_t> combined;
  combined.insert(combined.end(), rpcPath, rpcPath + strlen(rpcPath));
  combined.insert(combined.end(), bigPatch, bigPatch + strlen(bigPatch));
  const uint16_t total = static_cast<uint16_t>(combined.size());
  check(total > watch::RPC_MAX_CHUNK_DATA, "RPC test spans multiple chunks");

  size_t off = 0;
  uint8_t chunkIdx = 0;
  while (off < combined.size()) {
    const size_t n = (combined.size() - off) > watch::RPC_MAX_CHUNK_DATA
                         ? watch::RPC_MAX_CHUNK_DATA
                         : (combined.size() - off);
    uint8_t payload[tsb::MAX_PAYLOAD] = {};
    uint8_t flags = (chunkIdx == 0 ? watch::RPC_FLAG_FIRST : 0) |
                    (off + n >= combined.size() ? watch::RPC_FLAG_LAST : 0);
    payload[0] = 42;
    payload[1] = 0;
    payload[2] = chunkIdx;
    payload[3] = flags;
    payload[4] = static_cast<uint8_t>(total & 0xFFu);
    payload[5] = static_cast<uint8_t>((total >> 8) & 0xFFu);
    payload[6] = 2; // PATCH
    payload[7] = static_cast<uint8_t>(strlen(rpcPath));
    memcpy(payload + watch::RPC_HEADER_SIZE, combined.data() + off, n);
    check(bridge.onRequestFrame(payload, watch::RPC_HEADER_SIZE + n, watch::dispatchRequest),
          "bridge accepts multi-chunk RPC request");
    off += n;
    ++chunkIdx;
  }
  MockSender sender;
  bridge.pumpOutput(sender);
  check(!bridge.hasPendingResponse() && !sender.frames.empty(),
        "bridge emits complete chunked TSB/3 response");
  check(!watch::testState().config.clock.use24h &&
            strcmp(watch::testState().config.clock.timezone, "UTC0") == 0,
        "TCP RPC mutated watch clock state");

  printf("%u checks, %u failures\n", checks, failures);
  return failures != 0;
}
