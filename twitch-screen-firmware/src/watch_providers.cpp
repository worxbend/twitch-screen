#include "watch_providers.h"
#include "watch_json.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace watch {

namespace {

int32_t roundCenti(double v) {
  return static_cast<int32_t>(v >= 0.0 ? (v * 100.0 + 0.5) : (v * 100.0 - 0.5));
}

bool equalsIgnoreCase(const char *a, const char *b) {
  if (!a || !b) return false;
  while (*a && *b) {
    if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b))) {
      return false;
    }
    ++a;
    ++b;
  }
  return *a == '\0' && *b == '\0';
}

bool parseDoubleStrict(const char *s, size_t len, double &out) {
  if (!s || len == 0 || len >= 48) return false;
  char buf[48];
  memcpy(buf, s, len);
  buf[len] = '\0';
  char *endp = nullptr;
  const double v = strtod(buf, &endp);
  if (!endp || *endp != '\0' || !isfinite(v)) return false;
  out = v;
  return true;
}

bool parsePromLabels(const char *s, size_t len, char *nameOut, size_t nameCap,
                     char *macOut, size_t macCap) {
  nameOut[0] = '\0';
  macOut[0] = '\0';
  size_t i = 0;
  while (i < len) {
    while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == ',')) ++i;
    if (i >= len) break;
    const size_t kStart = i;
    while (i < len && s[i] != '=' && s[i] != ' ' && s[i] != '\t') ++i;
    const size_t kLen = i - kStart;
    while (i < len && (s[i] == ' ' || s[i] == '\t')) ++i;
    if (i >= len || s[i] != '=') return false;
    ++i;
    while (i < len && (s[i] == ' ' || s[i] == '\t')) ++i;
    if (i >= len || s[i] != '"') return false;
    ++i;
    char val[64];
    size_t vLen = 0;
    bool closed = false;
    while (i < len) {
      char c = s[i++];
      if (c == '\\' && i < len) {
        const char next = s[i++];
        if (next == 'n') c = '\n';
        else c = next;
      } else if (c == '"') {
        closed = true;
        break;
      }
      if (vLen + 1 < sizeof(val)) val[vLen++] = c;
    }
    if (!closed) return false;
    val[vLen] = '\0';
    auto copyClamped = [](char *dst, size_t dstCap, const char *src, size_t srcLen) {
      if (!dst || dstCap == 0) return;
      const size_t n = srcLen < dstCap - 1 ? srcLen : dstCap - 1;
      if (n > 0) memcpy(dst, src, n);
      dst[n] = '\0';
    };
    if (kLen == 4 && memcmp(s + kStart, "name", 4) == 0) {
      copyClamped(nameOut, nameCap, val, vLen);
    } else if (kLen == 3 && memcmp(s + kStart, "mac", 3) == 0) {
      copyClamped(macOut, macCap, val, vLen);
    }
  }
  return true;
}

bool parseSubJson(const char *buf, size_t len, FxData &out, bool isMonobank,
                  bool isNbu, bool isPrivat) {
  JsonDoc doc;
  if (!doc.parse(buf, len) || !doc.isObject()) return false;
  if (isMonobank) {
    int32_t a = 0, b = 0;
    if (!doc.asInt(doc.find("currencyCodeA"), a) ||
        !doc.asInt(doc.find("currencyCodeB"), b)) return false;
    if (a != 840 || b != 980) return false;
    double buy = 0.0, sell = 0.0, cross = 0.0;
    const int tBuy = doc.find("rateBuy");
    const int tSell = doc.find("rateSell");
    const int tCross = doc.find("rateCross");
    if (doc.asDouble(tBuy, buy) && doc.asDouble(tSell, sell) && buy > 0.0 && sell > 0.0) {
      out = FxData{};
      out.valid = true;
      out.buyCentiUah = roundCenti(buy);
      out.sellCentiUah = roundCenti(sell);
      out.hasSpread = true;
      out.provider = FxProvider::Monobank;
      return true;
    }
    if (doc.asDouble(tCross, cross) && cross > 0.0) {
      out = FxData{};
      out.valid = true;
      out.buyCentiUah = roundCenti(cross);
      out.sellCentiUah = out.buyCentiUah;
      out.hasSpread = false;
      out.provider = FxProvider::Monobank;
      return true;
    }
    return false;
  }
  if (isNbu) {
    char cc[16];
    if (!doc.asString(doc.find("cc"), cc, sizeof(cc)) || strcmp(cc, "USD") != 0) return false;
    double rate = 0.0;
    if (!doc.asDouble(doc.find("rate"), rate) || rate <= 0.0) return false;
    out = FxData{};
    out.valid = true;
    out.buyCentiUah = roundCenti(rate);
    out.sellCentiUah = out.buyCentiUah;
    out.hasSpread = false;
    out.provider = FxProvider::Nbu;
    return true;
  }
  if (isPrivat) {
    char ccy[16], base[16], sBuy[32], sSale[32];
    if (!doc.asString(doc.find("ccy"), ccy, sizeof(ccy)) || strcmp(ccy, "USD") != 0) return false;
    if (!doc.asString(doc.find("base_ccy"), base, sizeof(base)) || strcmp(base, "UAH") != 0) return false;
    if (!doc.asString(doc.find("buy"), sBuy, sizeof(sBuy)) ||
        !doc.asString(doc.find("sale"), sSale, sizeof(sSale))) return false;
    double buy = 0.0, sale = 0.0;
    if (!parseDoubleStrict(sBuy, strlen(sBuy), buy) ||
        !parseDoubleStrict(sSale, strlen(sSale), sale) || buy <= 0.0 || sale <= 0.0) return false;
    out = FxData{};
    out.valid = true;
    out.buyCentiUah = roundCenti(buy);
    out.sellCentiUah = roundCenti(sale);
    out.hasSpread = true;
    out.provider = FxProvider::PrivatBank;
    return true;
  }
  return false;
}

template <bool IsNbu, bool IsPrivat>
bool scanArrayObjects(const char *body, size_t len, FxData &out) {
  if (!body || len == 0) return false;
  bool inStr = false, esc = false, inObj = false;
  int depth = 0;
  size_t objStart = 0;
  for (size_t i = 0; i < len; ++i) {
    const char c = body[i];
    if (inStr) {
      if (esc) { esc = false; }
      else if (c == '\\') { esc = true; }
      else if (c == '"') { inStr = false; }
      continue;
    }
    if (c == '"') {
      inStr = true;
      continue;
    }
    if (c == '{') {
      if (depth == 0) {
        inObj = true;
        objStart = i;
      }
      ++depth;
    } else if (c == '}' && inObj) {
      if (--depth == 0) {
        inObj = false;
        const size_t objLen = i - objStart + 1;
        if (objLen <= JsonDoc::MAX_INPUT && parseSubJson(body + objStart, objLen, out, false, IsNbu, IsPrivat)) {
          return true;
        }
      }
    }
  }
  return false;
}

}  // namespace

uint8_t mapWmoCode(int32_t code) {
  if (code == 0 || code == 1) return 1; // Clear
  if (code == 2) return 2;              // Partly cloudy
  if (code == 3) return 3;              // Cloudy
  if (code == 45 || code == 48) return 4; // Fog
  if (code >= 51 && code <= 57) return 5; // Drizzle
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return 6; // Rain
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 7; // Snow
  if (code == 95 || code == 96 || code == 99) return 8; // Thunderstorm
  return 0;
}

uint8_t mapOwmCode(int32_t id) {
  if (id >= 200 && id < 300) return 8;
  if (id >= 300 && id < 400) return 5;
  if (id >= 500 && id < 600) return 6;
  if (id >= 600 && id < 700) return 7;
  if (id >= 700 && id < 800) return 4;
  if (id == 800) return 1;
  if (id == 801 || id == 802) return 2;
  if (id == 803 || id == 804) return 3;
  return 0;
}

uint8_t mapWeatherApiCode(int32_t code) {
  if (code == 1000) return 1;
  if (code == 1003) return 2;
  if (code == 1006 || code == 1009) return 3;
  if (code == 1030 || code == 1135 || code == 1147) return 4;
  if ((code >= 1150 && code <= 1171) || code == 1072) return 5;
  if (code == 1063 || (code >= 1180 && code <= 1201) || (code >= 1240 && code <= 1246)) return 6;
  if (code == 1066 || code == 1114 || code == 1117 || (code >= 1210 && code <= 1237) ||
      (code >= 1249 && code <= 1264)) return 7;
  if (code == 1087 || (code >= 1273 && code <= 1282)) return 8;
  return 0;
}

bool parseChillmateMetrics(const char *body, size_t len, const char *filterName,
                           const char *filterMac, SensorData &out) {
  if (!body || len == 0) return false;
  SensorData parsed{};
  bool hasTemp = false;
  bool lockedSensor = false;
  char lockedMac[20] = {};
  char lockedName[32] = {};

  size_t pos = 0;
  while (pos < len) {
    size_t lineEnd = pos;
    while (lineEnd < len && body[lineEnd] != '\n') ++lineEnd;
    size_t trimEnd = lineEnd;
    if (trimEnd > pos && body[trimEnd - 1] == '\r') --trimEnd;
    size_t start = pos;
    while (start < trimEnd && (body[start] == ' ' || body[start] == '\t')) ++start;
    pos = lineEnd < len ? lineEnd + 1 : len;

    if (start >= trimEnd || body[start] == '#') continue;

    // Parse metric name
    size_t cur = start;
    while (cur < trimEnd && body[cur] != '{' && body[cur] != ' ' && body[cur] != '\t') ++cur;
    const size_t nameLen = cur - start;
    if (nameLen == 0 || nameLen >= 64) continue;
    char metric[64];
    memcpy(metric, body + start, nameLen);
    metric[nameLen] = '\0';

    char lblName[32] = {};
    char lblMac[20] = {};
    if (cur < trimEnd && body[cur] == '{') {
      const size_t lblStart = ++cur;
      bool inQuotes = false;
      bool esc = false;
      size_t lblEnd = lblStart;
      bool foundBrace = false;
      while (cur < trimEnd) {
        const char ch = body[cur];
        if (inQuotes) {
          if (esc) esc = false;
          else if (ch == '\\') esc = true;
          else if (ch == '"') inQuotes = false;
        } else {
          if (ch == '"') inQuotes = true;
          else if (ch == '}') {
            lblEnd = cur++;
            foundBrace = true;
            break;
          }
        }
        ++cur;
      }
      if (!foundBrace) continue;
      if (!parsePromLabels(body + lblStart, lblEnd - lblStart, lblName, sizeof(lblName),
                           lblMac, sizeof(lblMac))) {
        continue;
      }
    }

    while (cur < trimEnd && (body[cur] == ' ' || body[cur] == '\t')) ++cur;
    if (cur >= trimEnd) continue;
    const size_t valStart = cur;
    while (cur < trimEnd && body[cur] != ' ' && body[cur] != '\t') ++cur;
    double val = 0.0;
    if (!parseDoubleStrict(body + valStart, cur - valStart, val)) continue;

    const bool knownMetric =
        strcmp(metric, "mijia_temperature_celsius") == 0 ||
        strcmp(metric, "mijia_humidity_percent") == 0 ||
        strcmp(metric, "mijia_battery_percent") == 0 ||
        strcmp(metric, "mijia_rssi_dbm") == 0 ||
        strcmp(metric, "mijia_reading_age_seconds") == 0;
    if (!knownMetric) continue;

    if (filterMac && filterMac[0]) {
      if (!equalsIgnoreCase(lblMac, filterMac)) continue;
    } else if (filterName && filterName[0]) {
      if (strcmp(lblName, filterName) != 0) continue;
    } else {
      if (!lockedSensor) {
        if (!lblMac[0] && !lblName[0]) continue;
        lockedSensor = true;
        snprintf(lockedMac, sizeof(lockedMac), "%s", lblMac);
        snprintf(lockedName, sizeof(lockedName), "%s", lblName);
      } else {
        const bool sameMac = lockedMac[0] ? equalsIgnoreCase(lblMac, lockedMac) : true;
        const bool sameName = lockedName[0] ? (strcmp(lblName, lockedName) == 0) : true;
        if (!sameMac || !sameName) continue;
      }
    }

    if (lblName[0] && !parsed.sensorName[0]) {
      snprintf(parsed.sensorName, sizeof(parsed.sensorName), "%s", lblName);
    }
    if (lblMac[0] && !parsed.sensorMac[0]) {
      snprintf(parsed.sensorMac, sizeof(parsed.sensorMac), "%s", lblMac);
    }

    if (strcmp(metric, "mijia_temperature_celsius") == 0) {
      if (val < -60.0 || val > 100.0) continue;
      parsed.tempCentiC = roundCenti(val);
      hasTemp = true;
    } else if (strcmp(metric, "mijia_humidity_percent") == 0) {
      if (val < 0.0 || val > 100.0) continue;
      parsed.humidityCenti = roundCenti(val);
      parsed.hasHumidity = true;
    } else if (strcmp(metric, "mijia_battery_percent") == 0) {
      if (val < 0.0 || val > 100.0) continue;
      parsed.batteryPct = static_cast<uint8_t>(val + 0.5);
      parsed.hasBattery = true;
    } else if (strcmp(metric, "mijia_rssi_dbm") == 0) {
      if (val < -128.0 || val > 20.0) continue;
      parsed.rssiDbm = static_cast<int16_t>(val >= 0.0 ? val + 0.5 : val - 0.5);
      parsed.hasRssi = true;
    } else if (strcmp(metric, "mijia_reading_age_seconds") == 0) {
      if (val < 0.0 || val > 4294967295.0) continue;
      parsed.readingAgeSec = static_cast<uint32_t>(val + 0.5);
      parsed.hasAge = true;
    }
  }

  if (!hasTemp) return false;
  parsed.valid = true;
  parsed.stale = false;
  parsed.error[0] = '\0';
  out = parsed;
  return true;
}

bool parseOpenMeteo(const char *body, size_t len, const char *city, WeatherData &out) {
  JsonDoc doc;
  if (!doc.parse(body, len) || !doc.isObject()) return false;
  const int cur = doc.find("current");
  if (!doc.isObject(cur)) return false;
  double temp = 0.0;
  if (!doc.asDouble(doc.find("temperature_2m", cur), temp)) return false;

  WeatherData parsed{};
  parsed.valid = true;
  parsed.tempCentiC = roundCenti(temp);

  double hum = 0.0;
  if (doc.asDouble(doc.find("relative_humidity_2m", cur), hum) && hum >= 0.0 && hum <= 100.0) {
    parsed.humidity = static_cast<uint8_t>(hum + 0.5);
    parsed.hasHumidity = true;
  }
  int32_t wmo = -1;
  if (doc.asInt(doc.find("weather_code", cur), wmo)) {
    parsed.condition = mapWmoCode(wmo);
  }
  const int daily = doc.find("daily");
  if (doc.isObject(daily)) {
    const int mins = doc.find("temperature_2m_min", daily);
    const int maxs = doc.find("temperature_2m_max", daily);
    double tMin = 0.0, tMax = 0.0;
    if (doc.isArray(mins) && doc.isArray(maxs) &&
        doc.asDouble(doc.arrayElem(mins, 0), tMin) &&
        doc.asDouble(doc.arrayElem(maxs, 0), tMax)) {
      parsed.minCentiC = roundCenti(tMin);
      parsed.maxCentiC = roundCenti(tMax);
      parsed.hasMinMax = true;
    }
  }
  if (city && city[0]) snprintf(parsed.city, sizeof(parsed.city), "%s", city);
  out = parsed;
  return true;
}

bool parseOpenWeatherMap(const char *body, size_t len, WeatherData &out) {
  JsonDoc doc;
  if (!doc.parse(body, len) || !doc.isObject()) return false;
  const int mainObj = doc.find("main");
  if (!doc.isObject(mainObj)) return false;
  double temp = 0.0;
  if (!doc.asDouble(doc.find("temp", mainObj), temp)) return false;

  WeatherData parsed{};
  parsed.valid = true;
  parsed.tempCentiC = roundCenti(temp);

  double tMin = 0.0, tMax = 0.0;
  if (doc.asDouble(doc.find("temp_min", mainObj), tMin) &&
      doc.asDouble(doc.find("temp_max", mainObj), tMax)) {
    parsed.minCentiC = roundCenti(tMin);
    parsed.maxCentiC = roundCenti(tMax);
    parsed.hasMinMax = true;
  }
  double hum = 0.0;
  if (doc.asDouble(doc.find("humidity", mainObj), hum) && hum >= 0.0 && hum <= 100.0) {
    parsed.humidity = static_cast<uint8_t>(hum + 0.5);
    parsed.hasHumidity = true;
  }
  const int wxArr = doc.find("weather");
  if (doc.isArray(wxArr) && doc.arraySize(wxArr) > 0) {
    const int wx0 = doc.arrayElem(wxArr, 0);
    int32_t id = 0;
    if (doc.isObject(wx0) && doc.asInt(doc.find("id", wx0), id)) {
      parsed.condition = mapOwmCode(id);
    }
  }
  char cityBuf[32];
  if (doc.asString(doc.find("name"), cityBuf, sizeof(cityBuf))) {
    snprintf(parsed.city, sizeof(parsed.city), "%s", cityBuf);
  }
  out = parsed;
  return true;
}

bool parseWeatherApi(const char *body, size_t len, WeatherData &out) {
  JsonDoc doc;
  if (!doc.parse(body, len) || !doc.isObject()) return false;
  const int cur = doc.find("current");
  if (!doc.isObject(cur)) return false;
  double temp = 0.0;
  if (!doc.asDouble(doc.find("temp_c", cur), temp)) return false;

  WeatherData parsed{};
  parsed.valid = true;
  parsed.tempCentiC = roundCenti(temp);

  double hum = 0.0;
  if (doc.asDouble(doc.find("humidity", cur), hum) && hum >= 0.0 && hum <= 100.0) {
    parsed.humidity = static_cast<uint8_t>(hum + 0.5);
    parsed.hasHumidity = true;
  }
  const int cond = doc.find("condition", cur);
  if (doc.isObject(cond)) {
    int32_t code = 0;
    if (doc.asInt(doc.find("code", cond), code)) {
      parsed.condition = mapWeatherApiCode(code);
    }
  }
  const int loc = doc.find("location");
  if (doc.isObject(loc)) {
    char cityBuf[32];
    if (doc.asString(doc.find("name", loc), cityBuf, sizeof(cityBuf))) {
      snprintf(parsed.city, sizeof(parsed.city), "%s", cityBuf);
    }
  }
  out = parsed;
  return true;
}

void weatherFromRelay(const desk::wire::State &relayWeather, WeatherData &out) {
  if (relayWeather.status != desk::Status::Fresh) {
    out.valid = false;
    out.stale = relayWeather.status == desk::Status::Stale;
    return;
  }
  WeatherData parsed{};
  parsed.valid = true;
  parsed.stale = false;
  if (relayWeather.unit == 1) {
    // Convert Fahrenheit centi-degrees to Celsius centi-degrees
    parsed.tempCentiC = (static_cast<int32_t>(relayWeather.temperature) - 3200) * 5 / 9;
  } else {
    parsed.tempCentiC = relayWeather.temperature;
  }
  parsed.hasMinMax = false;
  parsed.hasHumidity = (relayWeather.presence & 1u) != 0;
  parsed.humidity = relayWeather.humidity;
  parsed.condition = relayWeather.condition <= 8 ? relayWeather.condition : 0;
  snprintf(parsed.city, sizeof(parsed.city), "%s", relayWeather.label);
  out = parsed;
}

bool parseNbuFx(const char *body, size_t len, FxData &out) {
  return scanArrayObjects<true, false>(body, len, out);
}

bool parsePrivatBankFx(const char *body, size_t len, FxData &out) {
  return scanArrayObjects<false, true>(body, len, out);
}

void MonobankStreamScanner::reset() {
  inArray_ = false;
  inObj_ = false;
  inStr_ = false;
  esc_ = false;
  overflowObj_ = false;
  found_ = false;
  failed_ = false;
  braceDepth_ = 0;
  objLen_ = 0;
  parsed_ = FxData{};
}

void MonobankStreamScanner::tryParseObject() {
  if (overflowObj_ || objLen_ == 0) return;
  FxData candidate;
  if (parseSubJson(objBuf_, objLen_, candidate, true, false, false)) {
    parsed_ = candidate;
    found_ = true;
  }
}

void MonobankStreamScanner::feed(const uint8_t *data, size_t len) {
  if (!data || found_ || failed_) return;
  for (size_t i = 0; i < len && !found_ && !failed_; ++i) {
    const char c = static_cast<char>(data[i]);
    if (!inArray_) {
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
      if (c == '[') inArray_ = true;
      else { failed_ = true; return; }
      continue;
    }
    if (inObj_) {
      if (!overflowObj_) {
        if (objLen_ < sizeof(objBuf_)) objBuf_[objLen_++] = c;
        else overflowObj_ = true;
      }
      if (inStr_) {
        if (esc_) esc_ = false;
        else if (c == '\\') esc_ = true;
        else if (c == '"') inStr_ = false;
        continue;
      }
      if (c == '"') {
        inStr_ = true;
      } else if (c == '{') {
        ++braceDepth_;
      } else if (c == '}') {
        if (--braceDepth_ == 0) {
          inObj_ = false;
          tryParseObject();
        }
      }
    } else {
      if (c == '{') {
        inObj_ = true;
        inStr_ = false;
        esc_ = false;
        overflowObj_ = false;
        braceDepth_ = 1;
        objLen_ = 1;
        objBuf_[0] = '{';
      }
    }
  }
}

bool MonobankStreamScanner::result(FxData &out) const {
  if (!found_) return false;
  out = parsed_;
  return true;
}

bool parseMonobankFx(const char *body, size_t len, FxData &out) {
  if (!body || len == 0) return false;
  MonobankStreamScanner scanner;
  scanner.reset();
  scanner.feed(reinterpret_cast<const uint8_t *>(body), len);
  return scanner.result(out);
}

}  // namespace watch
