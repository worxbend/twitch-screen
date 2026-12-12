#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "watch_providers.h"

extern "C" void uiFaultHalt(const char *, int) {
  abort();
}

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

const char *LIVE_CHILLMATE =
    "# HELP mijia_temperature_celsius Last reported temperature.\n"
    "# TYPE mijia_temperature_celsius gauge\n"
    "mijia_temperature_celsius{name=\"living-room\",mac=\"A4:C1:38:6C:56:62\"} 17.6\n"
    "mijia_temperature_celsius{name=\"bedroom\",mac=\"B0:C1:38:00:00:02\"} 20.4\n"
    "# HELP mijia_humidity_percent Last reported relative humidity.\n"
    "# TYPE mijia_humidity_percent gauge\n"
    "mijia_humidity_percent{name=\"living-room\",mac=\"A4:C1:38:6C:56:62\"} 41.6\n"
    "mijia_humidity_percent{name=\"bedroom\",mac=\"B0:C1:38:00:00:02\"} 55.1\n"
    "# HELP mijia_battery_percent Last reported battery level.\n"
    "# TYPE mijia_battery_percent gauge\n"
    "mijia_battery_percent{name=\"living-room\",mac=\"A4:C1:38:6C:56:62\"} 100\n"
    "# HELP mijia_weight_kilograms Last reported body weight.\n"
    "# TYPE mijia_weight_kilograms gauge\n"
    "# HELP mijia_rssi_dbm Signal strength of the last advertisement.\n"
    "# TYPE mijia_rssi_dbm gauge\n"
    "mijia_rssi_dbm{name=\"living-room\",mac=\"A4:C1:38:6C:56:62\"} -63\n"
    "# HELP mijia_reading_age_seconds Seconds since the last valid frame.\n"
    "# TYPE mijia_reading_age_seconds gauge\n"
    "mijia_reading_age_seconds{name=\"living-room\",mac=\"A4:C1:38:6C:56:62\"} 9\n";

}  // namespace

int main() {
  // 1. Live Chillmate metrics default lock onto first sensor
  watch::SensorData sensor{};
  check(watch::parseChillmateMetrics(LIVE_CHILLMATE, strlen(LIVE_CHILLMATE), "", "", sensor),
        "parses live Chillmate exposition");
  check(sensor.valid && sensor.tempCentiC == 1760 && sensor.humidityCenti == 4160 &&
            sensor.batteryPct == 100 && sensor.rssiDbm == -63 && sensor.readingAgeSec == 9 &&
            strcmp(sensor.sensorName, "living-room") == 0,
        "locks onto first sensor without mixing bedroom metrics");

  // 2. Explicit MAC filter (case-insensitive) & Name filter
  watch::SensorData bedroom{};
  check(watch::parseChillmateMetrics(LIVE_CHILLMATE, strlen(LIVE_CHILLMATE), "",
                                     "b0:c1:38:00:00:02", bedroom),
        "case-insensitive MAC filter selects bedroom");
  check(bedroom.tempCentiC == 2040 && bedroom.humidityCenti == 5510 &&
            strcmp(bedroom.sensorName, "bedroom") == 0,
        "bedroom temperature and humidity match");

  // 3. NaN / bad Chillmate fails closed
  const char *nanProm = "mijia_temperature_celsius{name=\"x\",mac=\"00\"} NaN\n";
  check(!watch::parseChillmateMetrics(nanProm, strlen(nanProm), "", "", sensor),
        "rejects NaN temperature");

  // 4. Weather parsers: Open-Meteo, OWM, WeatherAPI, Relay
  const char *omJson =
      "{\"current\":{\"temperature_2m\":22.8,\"relative_humidity_2m\":58,\"weather_code\":2},"
      "\"daily\":{\"temperature_2m_min\":[15.4],\"temperature_2m_max\":[27.2]}}";
  watch::WeatherData wx{};
  check(watch::parseOpenMeteo(omJson, strlen(omJson), "Kyiv", wx) &&
            wx.tempCentiC == 2280 && wx.minCentiC == 1540 && wx.maxCentiC == 2720 &&
            wx.humidity == 58 && wx.condition == 2 && strcmp(wx.city, "Kyiv") == 0,
        "parses Open-Meteo forecast");

  const char *owmJson =
      "{\"main\":{\"temp\":19.25,\"temp_min\":16.0,\"temp_max\":21.0,\"humidity\":64},"
      "\"weather\":[{\"id\":501}],\"name\":\"Lviv\"}";
  check(watch::parseOpenWeatherMap(owmJson, strlen(owmJson), wx) &&
            wx.tempCentiC == 1925 && wx.condition == 6 && strcmp(wx.city, "Lviv") == 0,
        "parses OpenWeatherMap");

  const char *waJson =
      "{\"location\":{\"name\":\"Odesa\"},\"current\":{\"temp_c\":24.5,\"humidity\":50,"
      "\"condition\":{\"code\":1000}}}";
  check(watch::parseWeatherApi(waJson, strlen(waJson), wx) &&
            wx.tempCentiC == 2450 && wx.condition == 1 && strcmp(wx.city, "Odesa") == 0,
        "parses WeatherAPI");

  // 5. Monobank streaming scanner split in tiny chunks
  const char *monoJson =
      "[{\"currencyCodeA\":978,\"currencyCodeB\":980,\"rateBuy\":44.10,\"rateSell\":45.05},"
      "{\"currencyCodeA\":840,\"currencyCodeB\":980,\"date\":1733990000,\"rateBuy\":41.35,\"rateSell\":41.80}]";
  watch::MonobankStreamScanner scanner;
  scanner.reset();
  const size_t mLen = strlen(monoJson);
  for (size_t i = 0; i < mLen; i += 7) {
    const size_t n = (mLen - i) < 7 ? (mLen - i) : 7;
    scanner.feed(reinterpret_cast<const uint8_t *>(monoJson + i), n);
  }
  watch::FxData fx{};
  check(scanner.done() && scanner.result(fx) && fx.buyCentiUah == 4135 && fx.sellCentiUah == 4180 &&
            fx.hasSpread && fx.provider == watch::FxProvider::Monobank,
        "Monobank stream scanner finds USD/UAH across small chunks");

  // 6. NBU & PrivatBank
  const char *nbuJson = "[{\"r030\":840,\"txt\":\"Dollar\",\"rate\":41.425,\"cc\":\"USD\"}]";
  check(watch::parseNbuFx(nbuJson, strlen(nbuJson), fx) &&
            fx.buyCentiUah == 4143 && !fx.hasSpread && fx.provider == watch::FxProvider::Nbu,
        "parses NBU rate");

  const char *pbJson = "[{\"ccy\":\"USD\",\"base_ccy\":\"UAH\",\"buy\":\"41.20000\",\"sale\":\"41.75000\"}]";
  check(watch::parsePrivatBankFx(pbJson, strlen(pbJson), fx) &&
            fx.buyCentiUah == 4120 && fx.sellCentiUah == 4175 && fx.hasSpread &&
            fx.provider == watch::FxProvider::PrivatBank,
        "parses PrivatBank rate");

  printf("%u checks, %u failures\n", checks, failures);
  return failures != 0;
}
