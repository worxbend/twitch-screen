#pragma once

#include <stddef.h>
#include <stdint.h>
#include "watch_config.h"

namespace watch {

enum class HttpMethod : uint8_t { Get = 1, Patch = 2, Post = 3 };

struct ApiActions {
  bool configChanged = false;
  bool displayChanged = false;
  bool clockChanged = false;
  bool relayChanged = false;
  bool refreshWeather = false;
  bool refreshSensors = false;
  bool refreshFx = false;
};

uint16_t handleRequest(HttpMethod method, const char *path, const char *query,
                       const char *body, size_t bodyLen, WatchSnapshot &state,
                       char *outJson, size_t outCap, ApiActions &actions);

}  // namespace watch
