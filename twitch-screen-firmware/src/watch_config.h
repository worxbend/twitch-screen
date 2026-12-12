#pragma once

#include <stddef.h>
#include <stdint.h>

namespace watch {

enum class WatchMode : uint8_t { Clock = 0, Weather = 1, Sensors = 2, Combined = 3 };
enum class WatchUnits : uint8_t { Metric = 0, Imperial = 1 };
enum class WeatherProvider : uint8_t {
  Disabled = 0,
  OpenMeteo = 1,
  OpenWeatherMap = 2,
  WeatherApi = 3,
  Relay = 4
};
enum class SensorProvider : uint8_t { ChillmatePrometheus = 0 };
enum class FxProvider : uint8_t { Disabled = 0, Monobank = 1, Nbu = 2, PrivatBank = 3 };

struct ThemePalette {
  uint32_t bg;
  uint32_t surface;
  uint32_t primary;
  uint32_t secondary;
  uint32_t accent;
  uint32_t text;
  uint32_t muted;
};

struct BuiltinTheme {
  const char *id;
  ThemePalette palette;
};

struct DisplayConfig {
  WatchMode mode;
  char theme[16];
  uint8_t brightness;
  uint16_t rotationSeconds;
  WatchUnits units;
};

struct ClockConfig {
  char timezone[64];
  bool use24h;
  bool showSeconds;
  char ntpServer[64];
};

struct WeatherConfig {
  WeatherProvider provider;
  double latitude;
  double longitude;
  char city[32];
  char apiKey[64];
  uint32_t refreshSeconds;
};

struct SensorsConfig {
  bool enabled;
  SensorProvider provider;
  char url[128];
  char sensorName[32];
  char sensorMac[20];
  uint32_t refreshSeconds;
};

struct ExchangeRateConfig {
  FxProvider provider;
  uint32_t refreshSeconds;
};

struct RelayConfig {
  bool enabled;
  char host[64];
  uint16_t port;
};

constexpr uint32_t WATCH_CONFIG_MAGIC = 0x54535731u;
constexpr uint16_t WATCH_CONFIG_SCHEMA = 1;

struct WatchConfig {
  uint32_t magic;
  uint16_t schemaVersion;
  uint16_t reserved;
  uint32_t revision;
  DisplayConfig display;
  ClockConfig clock;
  WeatherConfig weather;
  SensorsConfig sensors;
  ExchangeRateConfig exchangeRate;
  RelayConfig relay;
  ThemePalette customTheme;
  uint32_t crc32;
};

struct WeatherData {
  bool valid = false;
  bool stale = false;
  int32_t tempCentiC = 0;
  int32_t minCentiC = 0;
  int32_t maxCentiC = 0;
  bool hasMinMax = false;
  uint8_t humidity = 0;
  bool hasHumidity = false;
  uint8_t condition = 0;
  char city[32] = {};
  uint32_t updatedAtMs = 0;
  char error[48] = {};
};

struct SensorData {
  bool valid = false;
  bool stale = false;
  int32_t tempCentiC = 0;
  int32_t humidityCenti = 0;
  bool hasHumidity = false;
  uint8_t batteryPct = 0;
  bool hasBattery = false;
  int16_t rssiDbm = 0;
  bool hasRssi = false;
  uint32_t readingAgeSec = 0;
  bool hasAge = false;
  char sensorName[32] = {};
  char sensorMac[20] = {};
  uint32_t updatedAtMs = 0;
  char error[48] = {};
};

struct FxData {
  bool valid = false;
  bool stale = false;
  int32_t buyCentiUah = 0;
  int32_t sellCentiUah = 0;
  bool hasSpread = false;
  FxProvider provider = FxProvider::Disabled;
  uint32_t updatedAtMs = 0;
  char error[48] = {};
};

struct ClockData {
  bool synced = false;
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t day = 0;
  uint8_t wday = 0;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t second = 0;
};

struct WatchSnapshot {
  WatchConfig config = {};
  WeatherData weather = {};
  SensorData sensor = {};
  FxData fx = {};
  ClockData clock = {};
  bool wifiConnected = false;
  bool relayConnected = false;
  char ip[20] = {};
  uint32_t uptimeSec = 0;
  WatchMode activeFace = WatchMode::Combined;
};

WatchConfig defaultConfig();
uint32_t computeCrc32(const WatchConfig &cfg);
bool validateConfig(const WatchConfig &cfg);

size_t builtinThemeCount();
const BuiltinTheme *builtinThemes();
bool findThemePalette(const WatchConfig &cfg, const char *id, ThemePalette &out, bool &readOnly);
bool themeExists(const char *id);

const char *modeName(WatchMode mode);
bool parseModeName(const char *s, WatchMode &out);

const char *unitsName(WatchUnits units);
bool parseUnitsName(const char *s, WatchUnits &out);

const char *weatherProviderName(WeatherProvider p);
bool parseWeatherProvider(const char *s, WeatherProvider &out);

const char *sensorProviderName(SensorProvider p);
bool parseSensorProvider(const char *s, SensorProvider &out);

const char *fxProviderName(FxProvider p);
bool parseFxProvider(const char *s, FxProvider &out);

bool parseHexColor(const char *s, uint32_t &out);
void formatHexColor(uint32_t rgb, char out[8]);
bool isValidHttpUrl(const char *url);
bool hasControlOrNonAscii(const char *s, size_t maxLen);

}  // namespace watch
