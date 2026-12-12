#pragma once

#include <stddef.h>
#include <stdint.h>
#include "desk_state_codec.h"
#include "watch_api.h"
#include "watch_config.h"

namespace watch {

void start();
WatchSnapshot snapshot();
void setVisible(bool visible);
void setRelayConnected(bool connected);
void updateRelayWeather(const desk::wire::State &weather);

void relayEndpoint(char *hostOut, size_t hostCap, uint16_t &portOut, bool &enabledOut);
uint32_t relayConfigRevision();

uint16_t dispatchRequest(HttpMethod method, const char *path, const char *query,
                         const char *body, size_t bodyLen, char *outJson, size_t outCap);

// Host test seams (compiled outside Arduino builds as well)
void testReset();
void testSetSnapshot(const WatchSnapshot &s);
WatchSnapshot &testState();

}  // namespace watch
