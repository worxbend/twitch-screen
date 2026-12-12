#include "watch_service.h"
#include "watch_providers.h"
#include "watch_tcp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <esp_http_server.h>
#include <esp_sntp.h>
#include <freertos/semphr.h>
#include <time.h>
#include "app_log.h"
#include "lv_port.h"
#endif

namespace watch {

namespace {

WatchSnapshot gState;
bool gInitialized = false;
uint32_t gRelayRev = 1;

void ensureInit() {
  if (!gInitialized) {
    gState = WatchSnapshot{};
    gState.config = defaultConfig();
    gState.activeFace = gState.config.display.mode;
    gInitialized = true;
  }
}

#ifdef ARDUINO

SemaphoreHandle_t gMutex = nullptr;
TaskHandle_t gWorkerTask = nullptr;
httpd_handle_t gHttpd = nullptr;
Preferences gPrefs;
std::atomic<bool> gStarted{false};
std::atomic<bool> gForceWeather{true};
std::atomic<bool> gForceSensors{true};
std::atomic<bool> gForceFx{true};
std::atomic<uint32_t> gRelayRevision{1};

char gRespBuf[RPC_MAX_BODY + 1] = {};
char gReqBuf[RPC_MAX_BODY + 1] = {};
char gNetBody[4096] = {};
char gHttpHost[96] = {};
char gHttpPath[384] = {};
char gHttpReq[512] = {};
char gHttpLine[256] = {};
uint8_t gHttpChunk[256] = {};
bool gWifiLogged = false;
uint32_t gLastWeatherFetchAt = 0;
uint32_t gLastSensorFetchAt = 0;
uint32_t gLastFxFetchAt = 0;
char gAppliedTz[64] = {};
char gAppliedNtp[64] = {};

extern "C" const uint8_t bundleStart[] asm("_binary_x509_crt_bundle_start");
extern "C" const uint8_t bundleEnd[] asm("_binary_x509_crt_bundle_end");

struct Guard {
  Guard() {
    if (gMutex) xSemaphoreTake(gMutex, portMAX_DELAY);
  }
  ~Guard() {
    if (gMutex) xSemaphoreGive(gMutex);
  }
};

void saveConfigNvs(const WatchConfig &cfg) {
  if (gPrefs.begin("ts_watch", false)) {
    gPrefs.putBytes("cfg_v1", &cfg, sizeof(cfg));
    gPrefs.end();
  }
}

void loadConfigNvs(WatchConfig &cfg) {
  cfg = defaultConfig();
  if (gPrefs.begin("ts_watch", false)) {
    WatchConfig stored{};
    const size_t n = gPrefs.getBytesLength("cfg_v1");
    if (n == sizeof(WatchConfig) && gPrefs.getBytes("cfg_v1", &stored, sizeof(stored)) == sizeof(stored) &&
        stored.crc32 == computeCrc32(stored) && validateConfig(stored)) {
      cfg = stored;
    } else {
      gPrefs.putBytes("cfg_v1", &cfg, sizeof(cfg));
    }
    gPrefs.end();
  }
}

void applyClockSettings(const ClockConfig &clk) {
  if (strcmp(gAppliedTz, clk.timezone) != 0 || strcmp(gAppliedNtp, clk.ntpServer) != 0) {
    snprintf(gAppliedTz, sizeof(gAppliedTz), "%s", clk.timezone);
    snprintf(gAppliedNtp, sizeof(gAppliedNtp), "%s", clk.ntpServer);
    configTzTime(gAppliedTz, gAppliedNtp);
  }
}

void wakeWorker() {
  if (gWorkerTask) xTaskNotifyGive(gWorkerTask);
}

bool parseUrlParts(const char *url, bool &isHttps, char *host, size_t hostCap,
                   uint16_t &port, char *path, size_t pathCap) {
  if (!url || !isValidHttpUrl(url)) return false;
  size_t off = 0;
  if (strncmp(url, "https://", 8) == 0) {
    isHttps = true;
    off = 8;
    port = 443;
  } else {
    isHttps = false;
    off = 7;
    port = 80;
  }
  const char *p = url + off;
  const char *slash = strchr(p, '/');
  const size_t hpLen = slash ? static_cast<size_t>(slash - p) : strlen(p);
  if (hpLen == 0 || hpLen >= hostCap) return false;

  char hostPort[96] = {};
  if (hpLen >= sizeof(hostPort)) return false;
  memcpy(hostPort, p, hpLen);
  hostPort[hpLen] = '\0';

  char *colon = strchr(hostPort, ':');
  if (colon) {
    *colon = '\0';
    const long prt = strtol(colon + 1, nullptr, 10);
    if (prt < 1 || prt > 65535) return false;
    port = static_cast<uint16_t>(prt);
  }
  const size_t hLen = strlen(hostPort);
  if (hLen == 0 || hLen >= hostCap) return false;
  memcpy(host, hostPort, hLen);
  host[hLen] = '\0';
  const char *rawPath = slash ? slash : "/";
  const size_t pLen = strlen(rawPath);
  if (pLen >= pathCap) return false;
  memcpy(path, rawPath, pLen);
  path[pLen] = '\0';
  return true;
}

int readHttpLine(WiFiClient &client, char *out, size_t cap, uint32_t deadlineMs) {
  size_t n = 0;
  while (millis() < deadlineMs) {
    if (client.available() > 0) {
      const int c = client.read();
      if (c < 0) break;
      if (c == '\r') continue;
      if (c == '\n') {
        out[n] = '\0';
        return static_cast<int>(n);
      }
      if (n + 1 < cap) out[n++] = static_cast<char>(c);
    } else {
      if (!client.connected()) break;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
  out[n] = '\0';
  return -1;
}

template <typename OnChunk>
bool httpGetStream(const char *url, uint32_t timeoutMs, int &httpStatus, OnChunk onChunk) {
  bool isHttps = false;
  uint16_t port = 80;
  httpStatus = 0;
  gHttpHost[0] = '\0';
  gHttpPath[0] = '\0';
  if (!parseUrlParts(url, isHttps, gHttpHost, sizeof(gHttpHost), port, gHttpPath, sizeof(gHttpPath))) return false;

  WiFiClient plain;
  WiFiClientSecure tls;
  WiFiClient *client = nullptr;
  if (isHttps) {
    if (bundleEnd > bundleStart) {
      tls.setCACertBundle(bundleStart);
    } else {
      return false;
    }
    tls.setTimeout(timeoutMs / 1000 + 1);
    if (!tls.connect(gHttpHost, port)) return false;
    client = &tls;
  } else {
    plain.setTimeout(timeoutMs / 1000 + 1);
    if (!plain.connect(gHttpHost, port)) return false;
    client = &plain;
  }

  const uint32_t deadline = millis() + timeoutMs;
  const int reqLen = snprintf(
      gHttpReq, sizeof(gHttpReq),
      "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: twitch-screen/1\r\n"
      "Accept: application/json,text/plain\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
      gHttpPath, gHttpHost);
  if (reqLen <= 0 || static_cast<size_t>(reqLen) >= sizeof(gHttpReq)) {
    client->stop();
    return false;
  }
  if (client->write(reinterpret_cast<const uint8_t *>(gHttpReq), static_cast<size_t>(reqLen)) != static_cast<size_t>(reqLen)) {
    client->stop();
    return false;
  }

  if (readHttpLine(*client, gHttpLine, sizeof(gHttpLine), deadline) <= 0) {
    client->stop();
    return false;
  }
  const char *sp = strchr(gHttpLine, ' ');
  if (!sp) {
    client->stop();
    return false;
  }
  httpStatus = atoi(sp + 1);

  bool chunked = false;
  long contentLength = -1;
  for (;;) {
    const int n = readHttpLine(*client, gHttpLine, sizeof(gHttpLine), deadline);
    if (n < 0) {
      client->stop();
      return false;
    }
    if (n == 0) break;
    if (strncasecmp(gHttpLine, "Transfer-Encoding:", 18) == 0 && strcasestr(gHttpLine + 18, "chunked") != nullptr) {
      chunked = true;
    } else if (strncasecmp(gHttpLine, "Content-Length:", 15) == 0) {
      contentLength = atol(gHttpLine + 15);
    }
  }

  if (httpStatus != 200) {
    client->stop();
    return false;
  }

  if (chunked) {
    for (;;) {
      const int szLen = readHttpLine(*client, gHttpLine, sizeof(gHttpLine), deadline);
      if (szLen <= 0) break;
      const long chunkSize = strtol(gHttpLine, nullptr, 16);
      if (chunkSize <= 0) break;
      long rem = chunkSize;
      while (rem > 0 && millis() < deadline) {
        const size_t want = rem > static_cast<long>(sizeof(gHttpChunk)) ? sizeof(gHttpChunk) : static_cast<size_t>(rem);
        const int got = client->read(gHttpChunk, want);
        if (got > 0) {
          onChunk(gHttpChunk, static_cast<size_t>(got));
          rem -= got;
        } else if (!client->connected()) {
          break;
        } else {
          vTaskDelay(pdMS_TO_TICKS(5));
        }
      }
      readHttpLine(*client, gHttpLine, sizeof(gHttpLine), deadline); // trailing CRLF after chunk
    }
  } else {
    long rem = contentLength;
    while (millis() < deadline && (rem < 0 || rem > 0)) {
      const int avail = client->available();
      if (avail > 0) {
        size_t want = sizeof(gHttpChunk);
        if (rem >= 0 && rem < static_cast<long>(want)) want = static_cast<size_t>(rem);
        const int got = client->read(gHttpChunk, want);
        if (got > 0) {
          onChunk(gHttpChunk, static_cast<size_t>(got));
          if (rem >= 0) rem -= got;
        }
      } else if (!client->connected()) {
        break;
      } else {
        vTaskDelay(pdMS_TO_TICKS(5));
      }
    }
  }
  client->stop();
  return true;
}

bool httpGetBuffered(const char *url, uint32_t timeoutMs, char *bodyOut, size_t bodyCap,
                     size_t &lenOut, int &httpStatus) {
  lenOut = 0;
  bool overflow = false;
  const bool ok = httpGetStream(url, timeoutMs, httpStatus, [&](const uint8_t *data, size_t n) {
    if (overflow) return;
    if (lenOut + n >= bodyCap) {
      overflow = true;
      return;
    }
    memcpy(bodyOut + lenOut, data, n);
    lenOut += n;
  });
  bodyOut[lenOut] = '\0';
  return ok && !overflow && lenOut > 0;
}

void refreshClockState(WatchSnapshot &s) {
  const time_t now = time(nullptr);
  if (now < 1700000000) {
    s.clock.synced = false;
    return;
  }
  struct tm tmNow{};
  localtime_r(&now, &tmNow);
  s.clock.synced = true;
  s.clock.year = static_cast<uint16_t>(tmNow.tm_year + 1900);
  s.clock.month = static_cast<uint8_t>(tmNow.tm_mon + 1);
  s.clock.day = static_cast<uint8_t>(tmNow.tm_mday);
  s.clock.wday = static_cast<uint8_t>(tmNow.tm_wday);
  s.clock.hour = static_cast<uint8_t>(tmNow.tm_hour);
  s.clock.minute = static_cast<uint8_t>(tmNow.tm_min);
  s.clock.second = static_cast<uint8_t>(tmNow.tm_sec);
}

void fetchSensors(const SensorsConfig &cfg) {
  if (!cfg.enabled || !cfg.url[0]) return;
  size_t len = 0;
  int status = 0;
  if (!httpGetBuffered(cfg.url, 4000, gNetBody, sizeof(gNetBody), len, status)) {
    appLog("[watch] sensors failed status=%d\n", status);
    Guard g;
    snprintf(gState.sensor.error, sizeof(gState.sensor.error), "http status %d", status);
    gState.sensor.stale = gState.sensor.valid;
    return;
  }
  SensorData parsed{};
  const bool ok = parseChillmateMetrics(gNetBody, len, cfg.sensorName, cfg.sensorMac, parsed);
  if (ok) {
    appLog("[watch] sensors ok name=%s temp=%.1fC rh=%.1f%%\n",
           parsed.sensorName, parsed.tempCentiC / 100.0, parsed.humidityCenti / 100.0);
  } else {
    appLog("[watch] sensors parse failed len=%u\n", static_cast<unsigned>(len));
  }
  Guard g;
  if (ok) {
    parsed.updatedAtMs = millis();
    gState.sensor = parsed;
  } else {
    snprintf(gState.sensor.error, sizeof(gState.sensor.error), "metrics parse failed");
    gState.sensor.stale = gState.sensor.valid;
  }
}

void fetchWeather(const WeatherConfig &cfg) {
  if (cfg.provider == WeatherProvider::Disabled || cfg.provider == WeatherProvider::Relay) return;
  if ((cfg.provider == WeatherProvider::OpenWeatherMap || cfg.provider == WeatherProvider::WeatherApi) &&
      !cfg.apiKey[0]) {
    Guard g;
    snprintf(gState.weather.error, sizeof(gState.weather.error), "apiKey required");
    return;
  }
  char url[384] = {};
  if (cfg.provider == WeatherProvider::OpenMeteo) {
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,relative_humidity_2m,weather_code"
             "&daily=temperature_2m_min,temperature_2m_max&forecast_days=1"
             "&temperature_unit=celsius&timezone=auto",
             cfg.latitude, cfg.longitude);
  } else if (cfg.provider == WeatherProvider::OpenWeatherMap) {
    snprintf(url, sizeof(url),
             "https://api.openweathermap.org/data/2.5/weather?lat=%.4f&lon=%.4f"
             "&units=metric&appid=%s",
             cfg.latitude, cfg.longitude, cfg.apiKey);
  } else if (cfg.provider == WeatherProvider::WeatherApi) {
    snprintf(url, sizeof(url),
             "https://api.weatherapi.com/v1/current.json?key=%s&q=%.4f,%.4f&aqi=no",
             cfg.apiKey, cfg.latitude, cfg.longitude);
  } else {
    return;
  }

  size_t len = 0;
  int status = 0;
  if (!httpGetBuffered(url, 8000, gNetBody, sizeof(gNetBody), len, status)) {
    appLog("[watch] weather provider=%s failed status=%d\n", weatherProviderName(cfg.provider), status);
    Guard g;
    snprintf(gState.weather.error, sizeof(gState.weather.error), "http status %d", status);
    gState.weather.stale = gState.weather.valid;
    return;
  }

  WeatherData parsed{};
  bool ok = false;
  if (cfg.provider == WeatherProvider::OpenMeteo) {
    ok = parseOpenMeteo(gNetBody, len, cfg.city, parsed);
  } else if (cfg.provider == WeatherProvider::OpenWeatherMap) {
    ok = parseOpenWeatherMap(gNetBody, len, parsed);
  } else if (cfg.provider == WeatherProvider::WeatherApi) {
    ok = parseWeatherApi(gNetBody, len, parsed);
  }
  if (ok) {
    appLog("[watch] weather provider=%s ok temp=%.1fC cond=%u\n",
           weatherProviderName(cfg.provider), parsed.tempCentiC / 100.0,
           static_cast<unsigned>(parsed.condition));
  } else {
    appLog("[watch] weather provider=%s parse failed len=%u\n",
           weatherProviderName(cfg.provider), static_cast<unsigned>(len));
  }
  Guard g;
  if (ok) {
    if (cfg.city[0] && !parsed.city[0]) snprintf(parsed.city, sizeof(parsed.city), "%s", cfg.city);
    parsed.updatedAtMs = millis();
    gState.weather = parsed;
  } else {
    snprintf(gState.weather.error, sizeof(gState.weather.error), "weather parse failed");
    gState.weather.stale = gState.weather.valid;
  }
}

void fetchFx(const ExchangeRateConfig &cfg) {
  if (cfg.provider == FxProvider::Disabled) return;
  if (cfg.provider == FxProvider::Monobank) {
    MonobankStreamScanner scanner;
    scanner.reset();
    int status = 0;
    const bool okNet = httpGetStream("https://api.monobank.ua/bank/currency", 9000, status,
                                     [&](const uint8_t *data, size_t n) { scanner.feed(data, n); });
    FxData parsed{};
    const bool ok = okNet && scanner.result(parsed);
    if (ok) {
      appLog("[watch] fx provider=%s ok buy=%.2f sell=%.2f\n",
             fxProviderName(cfg.provider), parsed.buyCentiUah / 100.0, parsed.sellCentiUah / 100.0);
    } else {
      appLog("[watch] fx provider=%s failed status=%d\n", fxProviderName(cfg.provider), status);
    }
    Guard g;
    if (ok) {
      parsed.updatedAtMs = millis();
      gState.fx = parsed;
    } else {
      snprintf(gState.fx.error, sizeof(gState.fx.error), "monobank status %d", status);
      gState.fx.stale = gState.fx.valid;
    }
    return;
  }

  const char *url = cfg.provider == FxProvider::Nbu
                        ? "https://bank.gov.ua/NBUStatService/v1/statdirectory/exchange?valcode=USD&json"
                        : "https://api.privatbank.ua/p24api/pubinfo?json&exchange&coursid=5";
  size_t len = 0;
  int status = 0;
  if (!httpGetBuffered(url, 8000, gNetBody, sizeof(gNetBody), len, status)) {
    appLog("[watch] fx provider=%s failed status=%d\n", fxProviderName(cfg.provider), status);
    Guard g;
    snprintf(gState.fx.error, sizeof(gState.fx.error), "http status %d", status);
    gState.fx.stale = gState.fx.valid;
    return;
  }
  FxData parsed{};
  const bool ok = cfg.provider == FxProvider::Nbu ? parseNbuFx(gNetBody, len, parsed)
                                                  : parsePrivatBankFx(gNetBody, len, parsed);
  if (ok) {
    appLog("[watch] fx provider=%s ok buy=%.2f sell=%.2f\n",
           fxProviderName(cfg.provider), parsed.buyCentiUah / 100.0, parsed.sellCentiUah / 100.0);
  } else {
    appLog("[watch] fx provider=%s failed status=%d\n", fxProviderName(cfg.provider), status);
  }
  Guard g;
  if (ok) {
    parsed.updatedAtMs = millis();
    gState.fx = parsed;
  } else {
    snprintf(gState.fx.error, sizeof(gState.fx.error), "fx parse failed");
    gState.fx.stale = gState.fx.valid;
  }
}

void workerLoop(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
    if (WiFi.status() != WL_CONNECTED) {
      gWifiLogged = false;
      continue;
    }
    if (!gWifiLogged) {
      gWifiLogged = true;
      appLog("[watch] wifi connected ip=%s\n", WiFi.localIP().toString().c_str());
    }

    WatchConfig cfg;
    {
      Guard g;
      cfg = gState.config;
    }
    const uint32_t now = millis();
    const bool tlsClockReady = time(nullptr) > 1700000000;

    if (cfg.sensors.enabled && cfg.sensors.url[0] &&
        (gForceSensors.exchange(false) || gLastSensorFetchAt == 0 ||
         now - gLastSensorFetchAt >= cfg.sensors.refreshSeconds * 1000UL)) {
      gLastSensorFetchAt = now;
      fetchSensors(cfg.sensors);
    }

    if (tlsClockReady && cfg.weather.provider != WeatherProvider::Disabled &&
        cfg.weather.provider != WeatherProvider::Relay &&
        (gForceWeather.exchange(false) || gLastWeatherFetchAt == 0 ||
         now - gLastWeatherFetchAt >= cfg.weather.refreshSeconds * 1000UL)) {
      gLastWeatherFetchAt = now;
      fetchWeather(cfg.weather);
    }

    if (tlsClockReady && cfg.exchangeRate.provider != FxProvider::Disabled &&
        (gForceFx.exchange(false) || gLastFxFetchAt == 0 ||
         now - gLastFxFetchAt >= cfg.exchangeRate.refreshSeconds * 1000UL)) {
      gLastFxFetchAt = now;
      fetchFx(cfg.exchangeRate);
    }
  }
}

const char *httpStatusLine(uint16_t code) {
  switch (code) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 403: return "403 Forbidden";
    case 404: return "404 Not Found";
    case 405: return "405 Method Not Allowed";
    case 413: return "413 Payload Too Large";
    case 415: return "415 Unsupported Media Type";
    default:  return "500 Internal Server Error";
  }
}

esp_err_t sendHttpJson(httpd_req_t *req, uint16_t status, const char *json) {
  httpd_resp_set_status(req, httpStatusLine(status));
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

esp_err_t httpdWildcardHandler(httpd_req_t *req) {
  HttpMethod method = HttpMethod::Get;
  if (req->method == HTTP_PATCH) method = HttpMethod::Patch;
  else if (req->method == HTTP_POST) method = HttpMethod::Post;
  else if (req->method != HTTP_GET) {
    return sendHttpJson(req, 405, "{\"error\":{\"code\":405,\"status\":\"METHOD_NOT_ALLOWED\",\"message\":\"unsupported method\"}}");
  }

  if (req->content_len > RPC_MAX_BODY) {
    return sendHttpJson(req, 413, "{\"error\":{\"code\":413,\"status\":\"PAYLOAD_TOO_LARGE\",\"message\":\"request body exceeds 4096 bytes\"}}");
  }

  if (method == HttpMethod::Patch || (method == HttpMethod::Post && req->content_len > 0)) {
    char ct[64] = {};
    if (httpd_req_get_hdr_value_str(req, "Content-Type", ct, sizeof(ct)) != ESP_OK ||
        strncasecmp(ct, "application/json", 16) != 0) {
      return sendHttpJson(req, 415, "{\"error\":{\"code\":415,\"status\":\"UNSUPPORTED_MEDIA_TYPE\",\"message\":\"Content-Type application/json required\"}}");
    }
  }

  char fullUri[600] = {};
  const size_t uLen = strnlen(req->uri, sizeof(fullUri));
  if (uLen >= sizeof(fullUri)) {
    return sendHttpJson(req, 400, "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"URI too long\"}}");
  }
  memcpy(fullUri, req->uri, uLen);
  fullUri[uLen] = '\0';
  const char *query = "";
  char *q = strchr(fullUri, '?');
  if (q) {
    *q = '\0';
    query = q + 1;
  }

  Guard g;
  size_t got = 0;
  while (got < req->content_len) {
    const int n = httpd_req_recv(req, gReqBuf + got, req->content_len - got);
    if (n <= 0) {
      if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
      return sendHttpJson(req, 400, "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"truncated request body\"}}");
    }
    got += static_cast<size_t>(n);
  }
  gReqBuf[got] = '\0';

  ApiActions actions;
  refreshClockState(gState);
  gState.wifiConnected = WiFi.status() == WL_CONNECTED;
  gState.uptimeSec = millis() / 1000UL;
  if (gState.wifiConnected) {
    snprintf(gState.ip, sizeof(gState.ip), "%s", WiFi.localIP().toString().c_str());
  } else {
    gState.ip[0] = '\0';
  }
  const uint16_t status = handleRequest(method, fullUri, query, gReqBuf, got,
                                        gState, gRespBuf, sizeof(gRespBuf), actions);
  if (actions.configChanged) {
    saveConfigNvs(gState.config);
  }
  if (actions.displayChanged) {
    lvPortSetBrightness(gState.config.display.brightness);
  }
  if (actions.clockChanged) {
    applyClockSettings(gState.config.clock);
  }
  if (actions.relayChanged) {
    gRelayRevision.fetch_add(1);
  }
  if (actions.refreshWeather) gForceWeather.store(true);
  if (actions.refreshSensors) gForceSensors.store(true);
  if (actions.refreshFx) gForceFx.store(true);
  if (actions.refreshWeather || actions.refreshSensors || actions.refreshFx) wakeWorker();

  const char *mStr = method == HttpMethod::Get ? "GET" : (method == HttpMethod::Patch ? "PATCH" : "POST");
  appLog("[watch] api %s %s -> %u rev=%lu\n", mStr, fullUri, static_cast<unsigned>(status),
         static_cast<unsigned long>(gState.config.revision));

  return sendHttpJson(req, status, gRespBuf);
}

void startHttpServer() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.uri_match_fn = httpd_uri_match_wildcard;
  cfg.stack_size = 8192;
  cfg.max_uri_handlers = 8;
  cfg.lru_purge_enable = true;
  if (httpd_start(&gHttpd, &cfg) != ESP_OK) {
    appLog("[watch] httpd_start failed\n");
    return;
  }
  httpd_uri_t getUri{};
  getUri.uri = "/v1/*";
  getUri.method = HTTP_GET;
  getUri.handler = httpdWildcardHandler;

  httpd_uri_t patchUri{};
  patchUri.uri = "/v1/*";
  patchUri.method = HTTP_PATCH;
  patchUri.handler = httpdWildcardHandler;

  httpd_uri_t postUri{};
  postUri.uri = "/v1/*";
  postUri.method = HTTP_POST;
  postUri.handler = httpdWildcardHandler;
  httpd_register_uri_handler(gHttpd, &getUri);
  httpd_register_uri_handler(gHttpd, &patchUri);
  httpd_register_uri_handler(gHttpd, &postUri);
  appLog("[watch] AIP-136 HTTP server listening on port %u\n", static_cast<unsigned>(cfg.server_port));
}

#endif  // ARDUINO

}  // namespace

void start() {
#ifdef ARDUINO
  if (gStarted.exchange(true)) return;
  if (!gMutex) gMutex = xSemaphoreCreateMutex();
  {
    Guard g;
    ensureInit();
    loadConfigNvs(gState.config);
    gState.activeFace = gState.config.display.mode;
    lvPortSetBrightness(gState.config.display.brightness);
    applyClockSettings(gState.config.clock);
  }
  startHttpServer();
  xTaskCreate(workerLoop, "watch-worker", 8192, nullptr, 1, &gWorkerTask);
  wakeWorker();
#else
  ensureInit();
#endif
}

WatchSnapshot snapshot() {
#ifdef ARDUINO
  Guard g;
  ensureInit();
  refreshClockState(gState);
  gState.wifiConnected = WiFi.status() == WL_CONNECTED;
  gState.uptimeSec = millis() / 1000UL;
  if (gState.wifiConnected) {
    snprintf(gState.ip, sizeof(gState.ip), "%s", WiFi.localIP().toString().c_str());
  } else {
    gState.ip[0] = '\0';
  }
  return gState;
#else
  ensureInit();
  return gState;
#endif
}

void setVisible(bool visible) {
  (void)visible;
#ifdef ARDUINO
  if (visible) wakeWorker();
#endif
}

void setRelayConnected(bool connected) {
#ifdef ARDUINO
  Guard g;
  ensureInit();
  gState.relayConnected = connected;
#else
  ensureInit();
  gState.relayConnected = connected;
#endif
}

void updateRelayWeather(const desk::wire::State &weather) {
#ifdef ARDUINO
  Guard g;
  ensureInit();
  if (gState.config.weather.provider == WeatherProvider::Relay) {
    weatherFromRelay(weather, gState.weather);
    if (gState.weather.valid) gState.weather.updatedAtMs = millis();
  }
#else
  ensureInit();
  if (gState.config.weather.provider == WeatherProvider::Relay) {
    weatherFromRelay(weather, gState.weather);
  }
#endif
}

void relayEndpoint(char *hostOut, size_t hostCap, uint16_t &portOut, bool &enabledOut) {
#ifdef ARDUINO
  Guard g;
  ensureInit();
  snprintf(hostOut, hostCap, "%s", gState.config.relay.host);
  portOut = gState.config.relay.port;
  enabledOut = gState.config.relay.enabled;
#else
  ensureInit();
  snprintf(hostOut, hostCap, "%s", gState.config.relay.host);
  portOut = gState.config.relay.port;
  enabledOut = gState.config.relay.enabled;
#endif
}

uint32_t relayConfigRevision() {
#ifdef ARDUINO
  return gRelayRevision.load();
#else
  return gRelayRev;
#endif
}

uint16_t dispatchRequest(HttpMethod method, const char *path, const char *query,
                         const char *body, size_t bodyLen, char *outJson, size_t outCap) {
#ifdef ARDUINO
  Guard g;
  ensureInit();
  refreshClockState(gState);
  gState.wifiConnected = WiFi.status() == WL_CONNECTED;
  gState.uptimeSec = millis() / 1000UL;
  ApiActions actions;
  const uint16_t status = handleRequest(method, path, query, body, bodyLen,
                                        gState, outJson, outCap, actions);
  if (actions.configChanged) {
    saveConfigNvs(gState.config);
  }
  if (actions.displayChanged) {
    lvPortSetBrightness(gState.config.display.brightness);
  }
  if (actions.clockChanged) {
    applyClockSettings(gState.config.clock);
  }
  if (actions.relayChanged) {
    gRelayRevision.fetch_add(1);
  }
  if (actions.refreshWeather) gForceWeather.store(true);
  if (actions.refreshSensors) gForceSensors.store(true);
  if (actions.refreshFx) gForceFx.store(true);
  if (actions.refreshWeather || actions.refreshSensors || actions.refreshFx) wakeWorker();
  return status;
#else
  ensureInit();
  ApiActions actions;
  const uint16_t status = handleRequest(method, path, query, body, bodyLen,
                                        gState, outJson, outCap, actions);
  if (actions.relayChanged) ++gRelayRev;
  return status;
#endif
}

void testReset() {
  gInitialized = false;
  gRelayRev = 1;
  ensureInit();
}

void testSetSnapshot(const WatchSnapshot &s) {
  ensureInit();
  gState = s;
}

WatchSnapshot &testState() {
  ensureInit();
  return gState;
}

}  // namespace watch
