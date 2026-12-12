#pragma once

#include <stddef.h>
#include <stdint.h>
#include "desk_state_codec.h"
#include "watch_config.h"

namespace watch {

bool parseChillmateMetrics(const char *body, size_t len, const char *filterName,
                           const char *filterMac, SensorData &out);

bool parseOpenMeteo(const char *body, size_t len, const char *city, WeatherData &out);
bool parseOpenWeatherMap(const char *body, size_t len, WeatherData &out);
bool parseWeatherApi(const char *body, size_t len, WeatherData &out);
void weatherFromRelay(const desk::wire::State &relayWeather, WeatherData &out);

bool parseNbuFx(const char *body, size_t len, FxData &out);
bool parsePrivatBankFx(const char *body, size_t len, FxData &out);

class MonobankStreamScanner {
 public:
  void reset();
  void feed(const uint8_t *data, size_t len);
  bool done() const { return found_; }
  bool failed() const { return failed_; }
  bool result(FxData &out) const;

 private:
  void tryParseObject();

  bool inArray_ = false;
  bool inObj_ = false;
  bool inStr_ = false;
  bool esc_ = false;
  bool overflowObj_ = false;
  bool found_ = false;
  bool failed_ = false;
  int braceDepth_ = 0;
  char objBuf_[384] = {};
  size_t objLen_ = 0;
  FxData parsed_ = {};
};

bool parseMonobankFx(const char *body, size_t len, FxData &out);

uint8_t mapWmoCode(int32_t code);
uint8_t mapOwmCode(int32_t id);
uint8_t mapWeatherApiCode(int32_t code);

}  // namespace watch
