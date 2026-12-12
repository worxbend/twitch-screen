#include "watch_api.h"
#include "watch_json.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace watch {

namespace {

const char *statusToken(uint16_t code) {
  switch (code) {
    case 400: return "INVALID_ARGUMENT";
    case 403: return "PERMISSION_DENIED";
    case 404: return "NOT_FOUND";
    case 405: return "METHOD_NOT_ALLOWED";
    case 413: return "PAYLOAD_TOO_LARGE";
    case 500: return "INTERNAL";
    default:  return "ERROR";
  }
}

uint16_t errorJson(uint16_t code, const char *msg, char *out, size_t cap) {
  size_t pos = 0;
  if (!out || cap == 0) return code;
  out[0] = '\0';
  appendf(out, cap, pos, "{\"error\":{\"code\":%u,\"status\":", static_cast<unsigned>(code));
  jsonEscapeAppend(out, cap, pos, statusToken(code));
  appendStr(out, cap, pos, ",\"message\":");
  jsonEscapeAppend(out, cap, pos, msg ? msg : "request error");
  appendStr(out, cap, pos, "}}");
  return code;
}

bool appendDisplayFields(char *out, size_t cap, size_t &pos, const DisplayConfig &d) {
  return appendStr(out, cap, pos, "{\"mode\":") &&
         jsonEscapeAppend(out, cap, pos, modeName(d.mode)) &&
         appendStr(out, cap, pos, ",\"theme\":") &&
         jsonEscapeAppend(out, cap, pos, d.theme) &&
         appendf(out, cap, pos, ",\"brightness\":%u,\"rotationSeconds\":%u,\"units\":",
                 static_cast<unsigned>(d.brightness), static_cast<unsigned>(d.rotationSeconds)) &&
         jsonEscapeAppend(out, cap, pos, unitsName(d.units)) &&
         appendChar(out, cap, pos, '}');
}

bool appendClockFields(char *out, size_t cap, size_t &pos, const ClockConfig &c) {
  return appendStr(out, cap, pos, "{\"timezone\":") &&
         jsonEscapeAppend(out, cap, pos, c.timezone) &&
         appendf(out, cap, pos, ",\"use24h\":%s,\"showSeconds\":%s,\"ntpServer\":",
                 c.use24h ? "true" : "false", c.showSeconds ? "true" : "false") &&
         jsonEscapeAppend(out, cap, pos, c.ntpServer) &&
         appendChar(out, cap, pos, '}');
}

bool appendWeatherFields(char *out, size_t cap, size_t &pos, const WeatherConfig &w) {
  return appendStr(out, cap, pos, "{\"provider\":") &&
         jsonEscapeAppend(out, cap, pos, weatherProviderName(w.provider)) &&
         appendf(out, cap, pos, ",\"latitude\":%.4f,\"longitude\":%.4f,\"city\":",
                 w.latitude, w.longitude) &&
         jsonEscapeAppend(out, cap, pos, w.city) &&
         appendf(out, cap, pos, ",\"apiKeySet\":%s,\"refreshSeconds\":%lu}",
                 w.apiKey[0] ? "true" : "false",
                 static_cast<unsigned long>(w.refreshSeconds));
}

bool appendSensorsFields(char *out, size_t cap, size_t &pos, const SensorsConfig &s) {
  return appendf(out, cap, pos, "{\"enabled\":%s,\"provider\":", s.enabled ? "true" : "false") &&
         jsonEscapeAppend(out, cap, pos, sensorProviderName(s.provider)) &&
         appendStr(out, cap, pos, ",\"url\":") &&
         jsonEscapeAppend(out, cap, pos, s.url) &&
         appendStr(out, cap, pos, ",\"sensorName\":") &&
         jsonEscapeAppend(out, cap, pos, s.sensorName) &&
         appendStr(out, cap, pos, ",\"sensorMac\":") &&
         jsonEscapeAppend(out, cap, pos, s.sensorMac) &&
         appendf(out, cap, pos, ",\"refreshSeconds\":%lu}",
                 static_cast<unsigned long>(s.refreshSeconds));
}

bool appendFxFields(char *out, size_t cap, size_t &pos, const ExchangeRateConfig &f) {
  return appendStr(out, cap, pos, "{\"provider\":") &&
         jsonEscapeAppend(out, cap, pos, fxProviderName(f.provider)) &&
         appendf(out, cap, pos, ",\"refreshSeconds\":%lu}",
                 static_cast<unsigned long>(f.refreshSeconds));
}

bool appendRelayFields(char *out, size_t cap, size_t &pos, const RelayConfig &r) {
  return appendf(out, cap, pos, "{\"enabled\":%s,\"host\":", r.enabled ? "true" : "false") &&
         jsonEscapeAppend(out, cap, pos, r.host) &&
         appendf(out, cap, pos, ",\"port\":%u}", static_cast<unsigned>(r.port));
}

bool appendThemeObject(char *out, size_t cap, size_t &pos, const char *id,
                       const ThemePalette &p, bool readOnly) {
  char bg[8], surface[8], primary[8], secondary[8], accent[8], text[8], muted[8];
  formatHexColor(p.bg, bg);
  formatHexColor(p.surface, surface);
  formatHexColor(p.primary, primary);
  formatHexColor(p.secondary, secondary);
  formatHexColor(p.accent, accent);
  formatHexColor(p.text, text);
  formatHexColor(p.muted, muted);
  return appendStr(out, cap, pos, "{\"id\":") &&
         jsonEscapeAppend(out, cap, pos, id) &&
         appendf(out, cap, pos, ",\"readOnly\":%s,\"palette\":{\"bg\":", readOnly ? "true" : "false") &&
         jsonEscapeAppend(out, cap, pos, bg) &&
         appendStr(out, cap, pos, ",\"surface\":") &&
         jsonEscapeAppend(out, cap, pos, surface) &&
         appendStr(out, cap, pos, ",\"primary\":") &&
         jsonEscapeAppend(out, cap, pos, primary) &&
         appendStr(out, cap, pos, ",\"secondary\":") &&
         jsonEscapeAppend(out, cap, pos, secondary) &&
         appendStr(out, cap, pos, ",\"accent\":") &&
         jsonEscapeAppend(out, cap, pos, accent) &&
         appendStr(out, cap, pos, ",\"text\":") &&
         jsonEscapeAppend(out, cap, pos, text) &&
         appendStr(out, cap, pos, ",\"muted\":") &&
         jsonEscapeAppend(out, cap, pos, muted) &&
         appendStr(out, cap, pos, "}}");
}

uint16_t serializeConfig(const WatchConfig &c, char *out, size_t cap) {
  size_t pos = 0;
  bool ok = appendf(out, cap, pos, "{\"schemaVersion\":%u,\"revision\":%lu,\"display\":",
                    static_cast<unsigned>(c.schemaVersion), static_cast<unsigned long>(c.revision)) &&
            appendDisplayFields(out, cap, pos, c.display) &&
            appendStr(out, cap, pos, ",\"clock\":") &&
            appendClockFields(out, cap, pos, c.clock) &&
            appendStr(out, cap, pos, ",\"weather\":") &&
            appendWeatherFields(out, cap, pos, c.weather) &&
            appendStr(out, cap, pos, ",\"sensors\":") &&
            appendSensorsFields(out, cap, pos, c.sensors) &&
            appendStr(out, cap, pos, ",\"exchangeRate\":") &&
            appendFxFields(out, cap, pos, c.exchangeRate) &&
            appendStr(out, cap, pos, ",\"relay\":") &&
            appendRelayFields(out, cap, pos, c.relay) &&
            appendStr(out, cap, pos, ",\"customTheme\":") &&
            appendThemeObject(out, cap, pos, "custom", c.customTheme, false) &&
            appendChar(out, cap, pos, '}');
  return ok ? 200 : errorJson(500, "response serialization overflow", out, cap);
}

uint16_t serializeStatus(const WatchSnapshot &s, char *out, size_t cap) {
  size_t pos = 0;
  char dateBuf[36] = {};
  if (s.clock.synced) {
    snprintf(dateBuf, sizeof(dateBuf), "%04u-%02u-%02uT%02u:%02u:%02u",
             static_cast<unsigned>(s.clock.year), static_cast<unsigned>(s.clock.month),
             static_cast<unsigned>(s.clock.day), static_cast<unsigned>(s.clock.hour),
             static_cast<unsigned>(s.clock.minute), static_cast<unsigned>(s.clock.second));
  }
  bool ok = appendf(out, cap, pos,
                    "{\"revision\":%lu,\"uptimeSeconds\":%lu,\"wifiConnected\":%s,"
                    "\"relayConnected\":%s,\"ip\":",
                    static_cast<unsigned long>(s.config.revision),
                    static_cast<unsigned long>(s.uptimeSec),
                    s.wifiConnected ? "true" : "false",
                    s.relayConnected ? "true" : "false") &&
            jsonEscapeAppend(out, cap, pos, s.ip) &&
            appendStr(out, cap, pos, ",\"activeFace\":") &&
            jsonEscapeAppend(out, cap, pos, modeName(s.activeFace)) &&
            appendf(out, cap, pos, ",\"clock\":{\"synced\":%s,\"localTime\":",
                    s.clock.synced ? "true" : "false") &&
            jsonEscapeAppend(out, cap, pos, dateBuf) &&
            appendf(out, cap, pos, "},\"weather\":{\"valid\":%s,\"stale\":%s,\"tempC\":%.2f,"
                                   "\"condition\":%u,\"city\":",
                    s.weather.valid ? "true" : "false",
                    s.weather.stale ? "true" : "false",
                    s.weather.tempCentiC / 100.0,
                    static_cast<unsigned>(s.weather.condition)) &&
            jsonEscapeAppend(out, cap, pos, s.weather.city) &&
            appendStr(out, cap, pos, ",\"error\":") &&
            jsonEscapeAppend(out, cap, pos, s.weather.error) &&
            appendf(out, cap, pos, "},\"sensors\":{\"valid\":%s,\"stale\":%s,\"tempC\":%.2f,"
                                   "\"humidityPct\":%.1f,\"batteryPct\":%u,\"readingAgeSec\":%lu,\"name\":",
                    s.sensor.valid ? "true" : "false",
                    s.sensor.stale ? "true" : "false",
                    s.sensor.tempCentiC / 100.0,
                    s.sensor.humidityCenti / 100.0,
                    static_cast<unsigned>(s.sensor.batteryPct),
                    static_cast<unsigned long>(s.sensor.readingAgeSec)) &&
            jsonEscapeAppend(out, cap, pos, s.sensor.sensorName) &&
            appendStr(out, cap, pos, ",\"error\":") &&
            jsonEscapeAppend(out, cap, pos, s.sensor.error) &&
            appendf(out, cap, pos, "},\"exchangeRate\":{\"valid\":%s,\"stale\":%s,\"buyUah\":%.2f,"
                                   "\"sellUah\":%.2f,\"provider\":",
                    s.fx.valid ? "true" : "false",
                    s.fx.stale ? "true" : "false",
                    s.fx.buyCentiUah / 100.0,
                    s.fx.sellCentiUah / 100.0) &&
            jsonEscapeAppend(out, cap, pos, fxProviderName(s.fx.provider)) &&
            appendStr(out, cap, pos, ",\"error\":") &&
            jsonEscapeAppend(out, cap, pos, s.fx.error) &&
            appendStr(out, cap, pos, "}}");
  return ok ? 200 : errorJson(500, "status serialization overflow", out, cap);
}

// Parse query parameter updateMask=a,b,c into static array of field names.
// Returns false if syntax is invalid or field count exceeds cap.
struct FieldMask {
  bool present = false;
  char fields[10][24] = {};
  size_t count = 0;

  bool allows(const char *name) const {
    if (!present) return true;
    for (size_t i = 0; i < count; ++i) {
      if (strcmp(fields[i], name) == 0) return true;
    }
    return false;
  }
};

bool extractQueryParam(const char *query, const char *key, char *out, size_t cap) {
  if (!query || !query[0]) return false;
  const size_t keyLen = strlen(key);
  const char *p = query;
  while (*p) {
    const char *amp = strchr(p, '&');
    const size_t segLen = amp ? static_cast<size_t>(amp - p) : strlen(p);
    if (segLen > keyLen && strncmp(p, key, keyLen) == 0 && p[keyLen] == '=') {
      const size_t vLen = segLen - keyLen - 1;
      if (vLen >= cap) return false;
      memcpy(out, p + keyLen + 1, vLen);
      out[vLen] = '\0';
      return true;
    }
    if (!amp) break;
    p = amp + 1;
  }
  return false;
}

bool parseUpdateMask(const char *query, const char *const *allowed, size_t allowedCount,
                     FieldMask &mask) {
  mask = FieldMask{};
  char raw[192] = {};
  if (!extractQueryParam(query, "updateMask", raw, sizeof(raw))) return true;
  if (!raw[0]) return false;
  mask.present = true;
  const char *p = raw;
  while (*p) {
    const char *comma = strchr(p, ',');
    const size_t len = comma ? static_cast<size_t>(comma - p) : strlen(p);
    if (len == 0 || len >= 24 || mask.count >= 10) return false;
    char field[24];
    memcpy(field, p, len);
    field[len] = '\0';
    bool known = false;
    for (size_t i = 0; i < allowedCount; ++i) {
      if (strcmp(allowed[i], field) == 0) { known = true; break; }
    }
    if (!known) return false;
    snprintf(mask.fields[mask.count++], sizeof(mask.fields[0]), "%s", field);
    if (!comma) break;
    p = comma + 1;
  }
  return mask.count > 0;
}

bool checkAllowedKeys(const JsonDoc &doc, int obj, const char *const *allowed,
                      size_t allowedCount) {
  const int n = doc.objectCount(obj);
  for (int i = 0; i < n; ++i) {
    const int k = doc.objectKey(obj, i);
    char keyBuf[32];
    if (!doc.asString(k, keyBuf, sizeof(keyBuf))) return false;
    bool ok = false;
    for (size_t j = 0; j < allowedCount; ++j) {
      if (strcmp(keyBuf, allowed[j]) == 0) { ok = true; break; }
    }
    if (!ok) return false;
  }
  return true;
}

bool applyDisplayPatch(const JsonDoc &doc, const FieldMask &mask, DisplayConfig &d) {
  static const char *const FIELDS[] = {"mode", "theme", "brightness", "rotationSeconds", "units"};
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 5)) return false;

  if (mask.allows("mode")) {
    const int t = doc.find("mode");
    if (t >= 0) {
      char buf[24];
      if (!doc.asString(t, buf, sizeof(buf)) || !parseModeName(buf, d.mode)) return false;
    }
  }
  if (mask.allows("theme")) {
    const int t = doc.find("theme");
    if (t >= 0) {
      char buf[16];
      if (!doc.asString(t, buf, sizeof(buf)) || !themeExists(buf)) return false;
      snprintf(d.theme, sizeof(d.theme), "%s", buf);
    }
  }
  if (mask.allows("brightness")) {
    const int t = doc.find("brightness");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 5 || v > 100) return false;
      d.brightness = static_cast<uint8_t>(v);
    }
  }
  if (mask.allows("rotationSeconds")) {
    const int t = doc.find("rotationSeconds");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 0 || v > 3600) return false;
      d.rotationSeconds = static_cast<uint16_t>(v);
    }
  }
  if (mask.allows("units")) {
    const int t = doc.find("units");
    if (t >= 0) {
      char buf[24];
      if (!doc.asString(t, buf, sizeof(buf)) || !parseUnitsName(buf, d.units)) return false;
    }
  }
  return true;
}

uint16_t handleDisplay(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                       WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendDisplayFields(out, cap, pos, state.config.display)
               ? 200
               : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"mode", "theme", "brightness", "rotationSeconds", "units"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 5, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  WatchConfig next = state.config;
  if (!applyDisplayPatch(doc, mask, next.display) || !validateConfig(next)) {
    return errorJson(400, "invalid display field", out, cap);
  }
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  if (next.display.rotationSeconds == 0) state.activeFace = next.display.mode;
  actions.configChanged = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendDisplayFields(out, cap, pos, state.config.display) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleClock(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                     WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendClockFields(out, cap, pos, state.config.clock) ? 200 : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"timezone", "use24h", "showSeconds", "ntpServer"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 4, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 4)) return errorJson(400, "unknown clock field", out, cap);

  WatchConfig next = state.config;
  if (mask.allows("timezone")) {
    const int t = doc.find("timezone");
    if (t >= 0) {
      char buf[64];
      if (!doc.asString(t, buf, sizeof(buf)) || !buf[0] ||
          hasControlOrNonAscii(buf, sizeof(buf))) return errorJson(400, "invalid timezone", out, cap);
      snprintf(next.clock.timezone, sizeof(next.clock.timezone), "%s", buf);
    }
  }
  if (mask.allows("use24h")) {
    const int t = doc.find("use24h");
    if (t >= 0 && !doc.asBool(t, next.clock.use24h)) return errorJson(400, "invalid use24h", out, cap);
  }
  if (mask.allows("showSeconds")) {
    const int t = doc.find("showSeconds");
    if (t >= 0 && !doc.asBool(t, next.clock.showSeconds)) return errorJson(400, "invalid showSeconds", out, cap);
  }
  if (mask.allows("ntpServer")) {
    const int t = doc.find("ntpServer");
    if (t >= 0) {
      char buf[64];
      if (!doc.asString(t, buf, sizeof(buf)) || !buf[0] ||
          hasControlOrNonAscii(buf, sizeof(buf))) return errorJson(400, "invalid ntpServer", out, cap);
      snprintf(next.clock.ntpServer, sizeof(next.clock.ntpServer), "%s", buf);
    }
  }
  if (!validateConfig(next)) return errorJson(400, "invalid clock configuration", out, cap);
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.clockChanged = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendClockFields(out, cap, pos, state.config.clock) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleWeather(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                       WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendWeatherFields(out, cap, pos, state.config.weather) ? 200 : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"provider", "latitude", "longitude", "city", "apiKey", "refreshSeconds"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 6, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 6)) return errorJson(400, "unknown weather field", out, cap);

  WatchConfig next = state.config;
  if (mask.allows("provider")) {
    const int t = doc.find("provider");
    if (t >= 0) {
      char buf[24];
      if (!doc.asString(t, buf, sizeof(buf)) || !parseWeatherProvider(buf, next.weather.provider)) {
        return errorJson(400, "invalid weather provider", out, cap);
      }
    }
  }
  if (mask.allows("latitude")) {
    const int t = doc.find("latitude");
    if (t >= 0 && (!doc.asDouble(t, next.weather.latitude) ||
                   next.weather.latitude < -90.0 || next.weather.latitude > 90.0)) {
      return errorJson(400, "invalid latitude", out, cap);
    }
  }
  if (mask.allows("longitude")) {
    const int t = doc.find("longitude");
    if (t >= 0 && (!doc.asDouble(t, next.weather.longitude) ||
                   next.weather.longitude < -180.0 || next.weather.longitude > 180.0)) {
      return errorJson(400, "invalid longitude", out, cap);
    }
  }
  if (mask.allows("city")) {
    const int t = doc.find("city");
    if (t >= 0) {
      char buf[32];
      if (!doc.asString(t, buf, sizeof(buf)) || hasControlOrNonAscii(buf, sizeof(buf))) {
        return errorJson(400, "invalid city", out, cap);
      }
      snprintf(next.weather.city, sizeof(next.weather.city), "%s", buf);
    }
  }
  if (mask.allows("apiKey")) {
    const int t = doc.find("apiKey");
    if (t >= 0) {
      char buf[64];
      if (!doc.asString(t, buf, sizeof(buf)) || hasControlOrNonAscii(buf, sizeof(buf))) {
        return errorJson(400, "invalid apiKey", out, cap);
      }
      snprintf(next.weather.apiKey, sizeof(next.weather.apiKey), "%s", buf);
    }
  }
  if (mask.allows("refreshSeconds")) {
    const int t = doc.find("refreshSeconds");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 60 || v > 86400) return errorJson(400, "invalid refreshSeconds", out, cap);
      next.weather.refreshSeconds = static_cast<uint32_t>(v);
    }
  }
  if (!validateConfig(next)) return errorJson(400, "invalid weather configuration", out, cap);
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.refreshWeather = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendWeatherFields(out, cap, pos, state.config.weather) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleSensors(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                       WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendSensorsFields(out, cap, pos, state.config.sensors) ? 200 : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"enabled", "provider", "url", "sensorName", "sensorMac", "refreshSeconds"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 6, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 6)) return errorJson(400, "unknown sensors field", out, cap);

  WatchConfig next = state.config;
  if (mask.allows("enabled")) {
    const int t = doc.find("enabled");
    if (t >= 0 && !doc.asBool(t, next.sensors.enabled)) return errorJson(400, "invalid enabled", out, cap);
  }
  if (mask.allows("provider")) {
    const int t = doc.find("provider");
    if (t >= 0) {
      char buf[32];
      if (!doc.asString(t, buf, sizeof(buf)) || !parseSensorProvider(buf, next.sensors.provider)) {
        return errorJson(400, "invalid sensor provider", out, cap);
      }
    }
  }
  if (mask.allows("url")) {
    const int t = doc.find("url");
    if (t >= 0) {
      char buf[128];
      if (!doc.asString(t, buf, sizeof(buf))) return errorJson(400, "invalid url", out, cap);
      if (buf[0] && !isValidHttpUrl(buf)) return errorJson(400, "url must be http:// or https://", out, cap);
      snprintf(next.sensors.url, sizeof(next.sensors.url), "%s", buf);
    }
  }
  if (mask.allows("sensorName")) {
    const int t = doc.find("sensorName");
    if (t >= 0) {
      char buf[32];
      if (!doc.asString(t, buf, sizeof(buf)) || hasControlOrNonAscii(buf, sizeof(buf))) {
        return errorJson(400, "invalid sensorName", out, cap);
      }
      snprintf(next.sensors.sensorName, sizeof(next.sensors.sensorName), "%s", buf);
    }
  }
  if (mask.allows("sensorMac")) {
    const int t = doc.find("sensorMac");
    if (t >= 0) {
      char buf[20];
      if (!doc.asString(t, buf, sizeof(buf)) || hasControlOrNonAscii(buf, sizeof(buf))) {
        return errorJson(400, "invalid sensorMac", out, cap);
      }
      snprintf(next.sensors.sensorMac, sizeof(next.sensors.sensorMac), "%s", buf);
    }
  }
  if (mask.allows("refreshSeconds")) {
    const int t = doc.find("refreshSeconds");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 5 || v > 3600) return errorJson(400, "invalid refreshSeconds", out, cap);
      next.sensors.refreshSeconds = static_cast<uint32_t>(v);
    }
  }
  if (!validateConfig(next)) {
    return errorJson(400, "sensors cannot be enabled with an empty url", out, cap);
  }
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.refreshSensors = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendSensorsFields(out, cap, pos, state.config.sensors) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleExchangeRate(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                            WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendFxFields(out, cap, pos, state.config.exchangeRate) ? 200 : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"provider", "refreshSeconds"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 2, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 2)) return errorJson(400, "unknown exchangeRate field", out, cap);

  WatchConfig next = state.config;
  if (mask.allows("provider")) {
    const int t = doc.find("provider");
    if (t >= 0) {
      char buf[24];
      if (!doc.asString(t, buf, sizeof(buf)) || !parseFxProvider(buf, next.exchangeRate.provider)) {
        return errorJson(400, "invalid exchangeRate provider", out, cap);
      }
    }
  }
  if (mask.allows("refreshSeconds")) {
    const int t = doc.find("refreshSeconds");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 60 || v > 86400) return errorJson(400, "invalid refreshSeconds", out, cap);
      next.exchangeRate.refreshSeconds = static_cast<uint32_t>(v);
    }
  }
  if (!validateConfig(next)) return errorJson(400, "invalid exchangeRate configuration", out, cap);
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.refreshFx = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendFxFields(out, cap, pos, state.config.exchangeRate) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleRelay(HttpMethod method, const char *query, const char *body, size_t bodyLen,
                     WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendRelayFields(out, cap, pos, state.config.relay) ? 200 : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  static const char *const FIELDS[] = {"enabled", "host", "port"};
  FieldMask mask;
  if (!parseUpdateMask(query, FIELDS, 3, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }
  if (!checkAllowedKeys(doc, doc.root(), FIELDS, 3)) return errorJson(400, "unknown relay field", out, cap);

  WatchConfig next = state.config;
  if (mask.allows("enabled")) {
    const int t = doc.find("enabled");
    if (t >= 0 && !doc.asBool(t, next.relay.enabled)) return errorJson(400, "invalid enabled", out, cap);
  }
  if (mask.allows("host")) {
    const int t = doc.find("host");
    if (t >= 0) {
      char buf[64];
      if (!doc.asString(t, buf, sizeof(buf)) || hasControlOrNonAscii(buf, sizeof(buf))) {
        return errorJson(400, "invalid relay host", out, cap);
      }
      snprintf(next.relay.host, sizeof(next.relay.host), "%s", buf);
    }
  }
  if (mask.allows("port")) {
    const int t = doc.find("port");
    if (t >= 0) {
      int32_t v = 0;
      if (!doc.asInt(t, v) || v < 0 || v > 65535) return errorJson(400, "invalid relay port", out, cap);
      next.relay.port = static_cast<uint16_t>(v);
    }
  }
  if (!validateConfig(next)) return errorJson(400, "invalid relay configuration", out, cap);
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.relayChanged = true;
  size_t pos = 0;
  return appendRelayFields(out, cap, pos, state.config.relay) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleThemes(HttpMethod method, const char *themeId, const char *query,
                      const char *body, size_t bodyLen, WatchSnapshot &state,
                      char *out, size_t cap, ApiActions &actions) {
  if (!themeId) {
    if (method != HttpMethod::Get) return errorJson(405, "method not allowed", out, cap);
    size_t pos = 0;
    if (!appendStr(out, cap, pos, "{\"themes\":[")) return errorJson(500, "overflow", out, cap);
    const BuiltinTheme *builtins = builtinThemes();
    for (size_t i = 0; i < builtinThemeCount(); ++i) {
      if (i > 0 && !appendChar(out, cap, pos, ',')) return errorJson(500, "overflow", out, cap);
      if (!appendThemeObject(out, cap, pos, builtins[i].id, builtins[i].palette, true)) {
        return errorJson(500, "overflow", out, cap);
      }
    }
    if (!appendChar(out, cap, pos, ',') ||
        !appendThemeObject(out, cap, pos, "custom", state.config.customTheme, false) ||
        !appendStr(out, cap, pos, "]}")) {
      return errorJson(500, "overflow", out, cap);
    }
    return 200;
  }

  ThemePalette palette;
  bool readOnly = true;
  if (!findThemePalette(state.config, themeId, palette, readOnly)) {
    return errorJson(404, "theme not found", out, cap);
  }
  if (method == HttpMethod::Get) {
    size_t pos = 0;
    return appendThemeObject(out, cap, pos, themeId, palette, readOnly)
               ? 200
               : errorJson(500, "overflow", out, cap);
  }
  if (method != HttpMethod::Patch) return errorJson(405, "method not allowed", out, cap);
  if (readOnly) return errorJson(403, "built-in themes are read-only; patch /v1/themes/custom", out, cap);

  static const char *const TOP[] = {"palette"};
  static const char *const PAL_FIELDS[] = {"bg", "surface", "primary", "secondary", "accent", "text", "muted"};
  FieldMask mask;
  if (!parseUpdateMask(query, PAL_FIELDS, 7, mask)) return errorJson(400, "invalid updateMask", out, cap);
  JsonDoc doc;
  if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() == 0) {
    return errorJson(400, "invalid or empty JSON object", out, cap);
  }

  // Accept either {"palette":{...}} or direct color tokens {"bg":"#...",...}
  int palObj = doc.find("palette");
  if (palObj >= 0) {
    if (!checkAllowedKeys(doc, doc.root(), TOP, 1) || !doc.isObject(palObj) ||
        doc.objectCount(palObj) == 0) {
      return errorJson(400, "invalid theme payload", out, cap);
    }
  } else {
    palObj = doc.root();
  }
  if (!checkAllowedKeys(doc, palObj, PAL_FIELDS, 7)) {
    return errorJson(400, "unknown palette field", out, cap);
  }

  WatchConfig next = state.config;
  auto applyHex = [&](const char *key, uint32_t &target) -> bool {
    if (!mask.allows(key)) return true;
    const int t = doc.find(key, palObj);
    if (t < 0) return true;
    char buf[16];
    return doc.asString(t, buf, sizeof(buf)) && parseHexColor(buf, target);
  };
  if (!applyHex("bg", next.customTheme.bg) ||
      !applyHex("surface", next.customTheme.surface) ||
      !applyHex("primary", next.customTheme.primary) ||
      !applyHex("secondary", next.customTheme.secondary) ||
      !applyHex("accent", next.customTheme.accent) ||
      !applyHex("text", next.customTheme.text) ||
      !applyHex("muted", next.customTheme.muted)) {
    return errorJson(400, "invalid #RRGGBB color value", out, cap);
  }
  ++next.revision;
  next.crc32 = computeCrc32(next);
  state.config = next;
  actions.configChanged = true;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendThemeObject(out, cap, pos, "custom", state.config.customTheme, false)
             ? 200
             : errorJson(500, "overflow", out, cap);
}

uint16_t handleDisplayApply(HttpMethod method, const char *body, size_t bodyLen,
                            WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method != HttpMethod::Post) return errorJson(405, "method not allowed", out, cap);
  if (body && bodyLen > 0) {
    JsonDoc doc;
    if (!doc.parse(body, bodyLen) || !doc.isObject()) {
      return errorJson(400, "invalid JSON object", out, cap);
    }
    if (doc.objectCount() > 0) {
      WatchConfig next = state.config;
      FieldMask all;
      if (!applyDisplayPatch(doc, all, next.display) || !validateConfig(next)) {
        return errorJson(400, "invalid display:apply payload", out, cap);
      }
      ++next.revision;
      next.crc32 = computeCrc32(next);
      state.config = next;
      actions.configChanged = true;
    }
  }
  state.activeFace = state.config.display.mode;
  actions.displayChanged = true;
  size_t pos = 0;
  return appendDisplayFields(out, cap, pos, state.config.display) ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleSourcesRefresh(HttpMethod method, const char *body, size_t bodyLen,
                              char *out, size_t cap, ApiActions &actions) {
  if (method != HttpMethod::Post) return errorJson(405, "method not allowed", out, cap);
  bool all = true;
  if (body && bodyLen > 0) {
    JsonDoc doc;
    if (!doc.parse(body, bodyLen) || !doc.isObject()) {
      return errorJson(400, "invalid JSON object", out, cap);
    }
    static const char *const TOP[] = {"sources"};
    if (!checkAllowedKeys(doc, doc.root(), TOP, 1)) return errorJson(400, "unknown field", out, cap);
    const int arr = doc.find("sources");
    if (arr >= 0) {
      if (!doc.isArray(arr)) return errorJson(400, "sources must be array", out, cap);
      all = false;
      const int n = doc.arraySize(arr);
      for (int i = 0; i < n; ++i) {
        char s[24];
        if (!doc.asString(doc.arrayElem(arr, i), s, sizeof(s))) {
          return errorJson(400, "invalid source entry", out, cap);
        }
        if (strcmp(s, "weather") == 0) actions.refreshWeather = true;
        else if (strcmp(s, "sensors") == 0) actions.refreshSensors = true;
        else if (strcmp(s, "exchangeRate") == 0) actions.refreshFx = true;
        else return errorJson(400, "unknown source name", out, cap);
      }
    }
  }
  if (all) {
    actions.refreshWeather = true;
    actions.refreshSensors = true;
    actions.refreshFx = true;
  }
  size_t pos = 0;
  bool first = true;
  appendStr(out, cap, pos, "{\"accepted\":true,\"queued\":[");
  if (actions.refreshWeather) { appendStr(out, cap, pos, "\"weather\""); first = false; }
  if (actions.refreshSensors) {
    if (!first) appendChar(out, cap, pos, ',');
    appendStr(out, cap, pos, "\"sensors\"");
    first = false;
  }
  if (actions.refreshFx) {
    if (!first) appendChar(out, cap, pos, ',');
    appendStr(out, cap, pos, "\"exchangeRate\"");
  }
  return appendStr(out, cap, pos, "]}") ? 200 : errorJson(500, "overflow", out, cap);
}

uint16_t handleConfigReset(HttpMethod method, const char *body, size_t bodyLen,
                           WatchSnapshot &state, char *out, size_t cap, ApiActions &actions) {
  if (method != HttpMethod::Post) return errorJson(405, "method not allowed", out, cap);
  if (body && bodyLen > 0) {
    JsonDoc doc;
    if (!doc.parse(body, bodyLen) || !doc.isObject() || doc.objectCount() > 0) {
      return errorJson(400, "config:reset takes empty body or {}", out, cap);
    }
  }
  const uint32_t nextRev = state.config.revision + 1;
  state.config = defaultConfig();
  state.config.revision = nextRev;
  state.config.crc32 = computeCrc32(state.config);
  state.sensor = SensorData{};
  state.weather = WeatherData{};
  state.fx = FxData{};
  state.activeFace = state.config.display.mode;
  actions.configChanged = true;
  actions.displayChanged = true;
  actions.clockChanged = true;
  actions.relayChanged = true;
  actions.refreshWeather = true;
  actions.refreshFx = true;
  return serializeConfig(state.config, out, cap);
}

}  // namespace

uint16_t handleRequest(HttpMethod method, const char *path, const char *query,
                       const char *body, size_t bodyLen, WatchSnapshot &state,
                       char *outJson, size_t outCap, ApiActions &actions) {
  actions = ApiActions{};
  if (!path || !outJson || outCap == 0) return errorJson(400, "invalid request", outJson, outCap);
  if (bodyLen > JsonDoc::MAX_INPUT) return errorJson(413, "request body too large", outJson, outCap);

  if (strcmp(path, "/v1/status") == 0) {
    return method == HttpMethod::Get ? serializeStatus(state, outJson, outCap)
                                     : errorJson(405, "method not allowed", outJson, outCap);
  }
  if (strcmp(path, "/v1/config") == 0) {
    return method == HttpMethod::Get ? serializeConfig(state.config, outJson, outCap)
                                     : errorJson(405, "method not allowed", outJson, outCap);
  }
  if (strcmp(path, "/v1/display") == 0) {
    return handleDisplay(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/clock") == 0) {
    return handleClock(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/weather") == 0) {
    return handleWeather(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/sensors") == 0) {
    return handleSensors(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/exchangeRate") == 0) {
    return handleExchangeRate(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/relay") == 0) {
    return handleRelay(method, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/themes") == 0) {
    return handleThemes(method, nullptr, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strncmp(path, "/v1/themes/", 11) == 0) {
    const char *id = path + 11;
    if (!id[0] || strchr(id, '/') != nullptr) return errorJson(404, "theme not found", outJson, outCap);
    return handleThemes(method, id, query, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/display:apply") == 0) {
    return handleDisplayApply(method, body, bodyLen, state, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/sources:refresh") == 0) {
    return handleSourcesRefresh(method, body, bodyLen, outJson, outCap, actions);
  }
  if (strcmp(path, "/v1/config:reset") == 0) {
    return handleConfigReset(method, body, bodyLen, state, outJson, outCap, actions);
  }
  return errorJson(404, "resource not found", outJson, outCap);
}

}  // namespace watch
