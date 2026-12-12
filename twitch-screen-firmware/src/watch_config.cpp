#include "watch_config.h"

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace watch {

namespace {

const BuiltinTheme BUILTIN_THEMES[] = {
    {"obsidian", {0x000000u, 0x12161Cu, 0x20DDF2u, 0x23E88Bu, 0xFFBC35u, 0xF5F7FAu, 0x7E8B99u}},
    {"solar",    {0x000000u, 0x1A1410u, 0xFF9F1Cu, 0xFF526Au, 0xFFD166u, 0xFFF8F0u, 0x9C8A78u}},
    {"emerald",  {0x000000u, 0x0F1A15u, 0x23E88Bu, 0x20DDF2u, 0xA3F7BFu, 0xF2FFF8u, 0x6E9482u}},
    {"crimson",  {0x000000u, 0x1B1014u, 0xFF4D6Du, 0xFF8FA3u, 0xFFBC35u, 0xFFF5F7u, 0x99737Du}},
    {"violet",   {0x000000u, 0x14101Fu, 0x9D4EDDu, 0x20DDF2u, 0xE0AAFFu, 0xF8F4FFu, 0x88789Cu}},
    {"mono",     {0x000000u, 0x161616u, 0xFFFFFFu, 0xB8B8B8u, 0xE0E0E0u, 0xFFFFFFu, 0x7A7A7Au}},
};

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
  if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
  return -1;
}

bool validNulTerminated(const char *s, size_t size) {
  return memchr(s, '\0', size) != nullptr;
}

}  // namespace

size_t builtinThemeCount() {
  return sizeof(BUILTIN_THEMES) / sizeof(BUILTIN_THEMES[0]);
}

const BuiltinTheme *builtinThemes() {
  return BUILTIN_THEMES;
}

bool themeExists(const char *id) {
  if (!id || !id[0]) return false;
  if (strcmp(id, "custom") == 0) return true;
  for (size_t i = 0; i < builtinThemeCount(); ++i) {
    if (strcmp(BUILTIN_THEMES[i].id, id) == 0) return true;
  }
  return false;
}

bool findThemePalette(const WatchConfig &cfg, const char *id, ThemePalette &out, bool &readOnly) {
  if (!id || !id[0]) return false;
  if (strcmp(id, "custom") == 0) {
    out = cfg.customTheme;
    readOnly = false;
    return true;
  }
  for (size_t i = 0; i < builtinThemeCount(); ++i) {
    if (strcmp(BUILTIN_THEMES[i].id, id) == 0) {
      out = BUILTIN_THEMES[i].palette;
      readOnly = true;
      return true;
    }
  }
  return false;
}

const char *modeName(WatchMode mode) {
  switch (mode) {
    case WatchMode::Clock:    return "clock";
    case WatchMode::Weather:  return "weather";
    case WatchMode::Sensors:  return "sensors";
    case WatchMode::Combined: return "combined";
    default:                  return "combined";
  }
}

bool parseModeName(const char *s, WatchMode &out) {
  if (!s) return false;
  if (strcmp(s, "clock") == 0) { out = WatchMode::Clock; return true; }
  if (strcmp(s, "weather") == 0) { out = WatchMode::Weather; return true; }
  if (strcmp(s, "sensors") == 0) { out = WatchMode::Sensors; return true; }
  if (strcmp(s, "combined") == 0) { out = WatchMode::Combined; return true; }
  return false;
}

const char *unitsName(WatchUnits units) {
  return units == WatchUnits::Imperial ? "imperial" : "metric";
}

bool parseUnitsName(const char *s, WatchUnits &out) {
  if (!s) return false;
  if (strcmp(s, "metric") == 0) { out = WatchUnits::Metric; return true; }
  if (strcmp(s, "imperial") == 0) { out = WatchUnits::Imperial; return true; }
  return false;
}

const char *weatherProviderName(WeatherProvider p) {
  switch (p) {
    case WeatherProvider::Disabled:       return "disabled";
    case WeatherProvider::OpenMeteo:      return "open_meteo";
    case WeatherProvider::OpenWeatherMap: return "openweathermap";
    case WeatherProvider::WeatherApi:     return "weatherapi";
    case WeatherProvider::Relay:          return "relay";
    default:                              return "disabled";
  }
}

bool parseWeatherProvider(const char *s, WeatherProvider &out) {
  if (!s) return false;
  if (strcmp(s, "disabled") == 0) { out = WeatherProvider::Disabled; return true; }
  if (strcmp(s, "open_meteo") == 0) { out = WeatherProvider::OpenMeteo; return true; }
  if (strcmp(s, "openweathermap") == 0) { out = WeatherProvider::OpenWeatherMap; return true; }
  if (strcmp(s, "weatherapi") == 0) { out = WeatherProvider::WeatherApi; return true; }
  if (strcmp(s, "relay") == 0) { out = WeatherProvider::Relay; return true; }
  return false;
}

const char *sensorProviderName(SensorProvider p) {
  (void)p;
  return "chillmate_prometheus";
}

bool parseSensorProvider(const char *s, SensorProvider &out) {
  if (!s) return false;
  if (strcmp(s, "chillmate_prometheus") == 0) {
    out = SensorProvider::ChillmatePrometheus;
    return true;
  }
  return false;
}

const char *fxProviderName(FxProvider p) {
  switch (p) {
    case FxProvider::Disabled:   return "disabled";
    case FxProvider::Monobank:   return "monobank";
    case FxProvider::Nbu:        return "nbu";
    case FxProvider::PrivatBank: return "privatbank";
    default:                     return "disabled";
  }
}

bool parseFxProvider(const char *s, FxProvider &out) {
  if (!s) return false;
  if (strcmp(s, "disabled") == 0) { out = FxProvider::Disabled; return true; }
  if (strcmp(s, "monobank") == 0) { out = FxProvider::Monobank; return true; }
  if (strcmp(s, "nbu") == 0) { out = FxProvider::Nbu; return true; }
  if (strcmp(s, "privatbank") == 0) { out = FxProvider::PrivatBank; return true; }
  return false;
}

bool parseHexColor(const char *s, uint32_t &out) {
  if (!s || s[0] != '#' || strlen(s) != 7) return false;
  uint32_t v = 0;
  for (int i = 1; i < 7; ++i) {
    const int d = hexDigit(s[i]);
    if (d < 0) return false;
    v = (v << 4) | static_cast<uint32_t>(d);
  }
  out = v;
  return true;
}

void formatHexColor(uint32_t rgb, char out[8]) {
  snprintf(out, 8, "#%06lX", static_cast<unsigned long>(rgb & 0xFFFFFFu));
}

bool isValidHttpUrl(const char *url) {
  if (!url || !url[0]) return false;
  size_t off = 0;
  if (strncmp(url, "http://", 7) == 0) off = 7;
  else if (strncmp(url, "https://", 8) == 0) off = 8;
  else return false;
  if (url[off] == '\0' || url[off] == '/' || url[off] == '?' || url[off] == '#') return false;
  for (size_t i = 0; url[i] != '\0'; ++i) {
    const unsigned char c = static_cast<unsigned char>(url[i]);
    if (c <= 0x20 || c >= 0x7F) return false;
  }
  return true;
}

bool hasControlOrNonAscii(const char *s, size_t maxLen) {
  if (!s) return true;
  for (size_t i = 0; i < maxLen; ++i) {
    if (s[i] == '\0') return false;
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x20 || c >= 0x7F) return true;
  }
  return true;
}

WatchConfig defaultConfig() {
  WatchConfig cfg{};
  cfg.magic = WATCH_CONFIG_MAGIC;
  cfg.schemaVersion = WATCH_CONFIG_SCHEMA;
  cfg.reserved = 0;
  cfg.revision = 1;

  cfg.display.mode = WatchMode::Combined;
  snprintf(cfg.display.theme, sizeof(cfg.display.theme), "obsidian");
  cfg.display.brightness = 90;
  cfg.display.rotationSeconds = 0;
  cfg.display.units = WatchUnits::Metric;

  snprintf(cfg.clock.timezone, sizeof(cfg.clock.timezone), "EET-2EEST,M3.5.0/3,M10.5.0/4");
  cfg.clock.use24h = true;
  cfg.clock.showSeconds = true;
  snprintf(cfg.clock.ntpServer, sizeof(cfg.clock.ntpServer), "pool.ntp.org");

  cfg.weather.provider = WeatherProvider::OpenMeteo;
  cfg.weather.latitude = 50.4547;
  cfg.weather.longitude = 30.5238;
  snprintf(cfg.weather.city, sizeof(cfg.weather.city), "Kyiv");
  cfg.weather.apiKey[0] = '\0';
  cfg.weather.refreshSeconds = 300;

  cfg.sensors.enabled = false;
  cfg.sensors.provider = SensorProvider::ChillmatePrometheus;
  cfg.sensors.url[0] = '\0';
  cfg.sensors.sensorName[0] = '\0';
  cfg.sensors.sensorMac[0] = '\0';
  cfg.sensors.refreshSeconds = 30;

  cfg.exchangeRate.provider = FxProvider::Monobank;
  cfg.exchangeRate.refreshSeconds = 900;

  cfg.relay.enabled = true;
  cfg.relay.host[0] = '\0';
  cfg.relay.port = 0;

  cfg.customTheme = BUILTIN_THEMES[0].palette;
  cfg.crc32 = computeCrc32(cfg);
  return cfg;
}

uint32_t computeCrc32(const WatchConfig &cfg) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&cfg);
  const size_t len = offsetof(WatchConfig, crc32);
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= bytes[i];
    for (int b = 0; b < 8; ++b) {
      crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

bool validateConfig(const WatchConfig &cfg) {
  if (cfg.magic != WATCH_CONFIG_MAGIC || cfg.schemaVersion != WATCH_CONFIG_SCHEMA) return false;
  if (static_cast<uint8_t>(cfg.display.mode) > 3) return false;
  if (!validNulTerminated(cfg.display.theme, sizeof(cfg.display.theme)) ||
      !themeExists(cfg.display.theme)) return false;
  if (cfg.display.brightness < 5 || cfg.display.brightness > 100) return false;
  if (cfg.display.rotationSeconds > 3600) return false;
  if (static_cast<uint8_t>(cfg.display.units) > 1) return false;

  if (!validNulTerminated(cfg.clock.timezone, sizeof(cfg.clock.timezone)) ||
      !cfg.clock.timezone[0] ||
      hasControlOrNonAscii(cfg.clock.timezone, sizeof(cfg.clock.timezone))) return false;
  if (!validNulTerminated(cfg.clock.ntpServer, sizeof(cfg.clock.ntpServer)) ||
      !cfg.clock.ntpServer[0] ||
      hasControlOrNonAscii(cfg.clock.ntpServer, sizeof(cfg.clock.ntpServer))) return false;

  if (static_cast<uint8_t>(cfg.weather.provider) > 4) return false;
  if (!isfinite(cfg.weather.latitude) || cfg.weather.latitude < -90.0 || cfg.weather.latitude > 90.0) return false;
  if (!isfinite(cfg.weather.longitude) || cfg.weather.longitude < -180.0 || cfg.weather.longitude > 180.0) return false;
  if (!validNulTerminated(cfg.weather.city, sizeof(cfg.weather.city)) ||
      hasControlOrNonAscii(cfg.weather.city, sizeof(cfg.weather.city))) return false;
  if (!validNulTerminated(cfg.weather.apiKey, sizeof(cfg.weather.apiKey)) ||
      hasControlOrNonAscii(cfg.weather.apiKey, sizeof(cfg.weather.apiKey))) return false;
  if (cfg.weather.refreshSeconds < 60 || cfg.weather.refreshSeconds > 86400) return false;

  if (static_cast<uint8_t>(cfg.sensors.provider) > 0) return false;
  if (!validNulTerminated(cfg.sensors.url, sizeof(cfg.sensors.url))) return false;
  if (cfg.sensors.url[0] && !isValidHttpUrl(cfg.sensors.url)) return false;
  if (cfg.sensors.enabled && !cfg.sensors.url[0]) return false;
  if (!validNulTerminated(cfg.sensors.sensorName, sizeof(cfg.sensors.sensorName)) ||
      hasControlOrNonAscii(cfg.sensors.sensorName, sizeof(cfg.sensors.sensorName))) return false;
  if (!validNulTerminated(cfg.sensors.sensorMac, sizeof(cfg.sensors.sensorMac)) ||
      hasControlOrNonAscii(cfg.sensors.sensorMac, sizeof(cfg.sensors.sensorMac))) return false;
  if (cfg.sensors.refreshSeconds < 5 || cfg.sensors.refreshSeconds > 3600) return false;

  if (static_cast<uint8_t>(cfg.exchangeRate.provider) > 3) return false;
  if (cfg.exchangeRate.refreshSeconds < 60 || cfg.exchangeRate.refreshSeconds > 86400) return false;

  if (!validNulTerminated(cfg.relay.host, sizeof(cfg.relay.host)) ||
      hasControlOrNonAscii(cfg.relay.host, sizeof(cfg.relay.host))) return false;
  for (size_t i = 0; cfg.relay.host[i] != '\0'; ++i) {
    if (cfg.relay.host[i] == ' ') return false;
  }

  return true;
}

}  // namespace watch
