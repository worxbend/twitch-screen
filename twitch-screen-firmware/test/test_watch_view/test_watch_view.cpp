#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <array>
#include "ui_base.h"
#include "ui_idle.h"
#include "ui_notify.h"
#include "watch_service.h"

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

std::array<uint16_t, 240 * 240> framebuffer{};

void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  const int width = lv_area_get_width(area);
  const uint32_t stride = lv_draw_buf_width_to_stride(width, LV_COLOR_FORMAT_RGB565);
  for (int y = area->y1; y <= area->y2; ++y) {
    for (int x = area->x1; x <= area->x2; ++x) {
      uint16_t pixel;
      memcpy(&pixel, pixels + (y - area->y1) * stride + (x - area->x1) * 2, 2);
      if (x >= 0 && x < 240 && y >= 0 && y < 240) framebuffer[y * 240 + x] = pixel;
    }
  }
  lv_display_flush_ready(display);
}

void capture(const char *name) {
  const char *dir = getenv("TS_UI_CAPTURE_DIR");
  if (!dir || !*dir) return;
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  char path[512];
  snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
  FILE *out = fopen(path, "wb");
  if (!out) return;
  fprintf(out, "P6\n240 240\n255\n");
  for (uint16_t pixel : framebuffer) {
    const uint8_t r = (pixel >> 11) & 31, g = (pixel >> 5) & 63, b = pixel & 31;
    const uint8_t rgb[] = {
        static_cast<uint8_t>((r << 3) | (r >> 2)),
        static_cast<uint8_t>((g << 2) | (g >> 4)),
        static_cast<uint8_t>((b << 3) | (b >> 2))};
    fwrite(rgb, 1, 3, out);
  }
  fclose(out);
}

unsigned countNonBlackPixels() {
  unsigned lit = 0;
  for (uint16_t p : framebuffer) {
    if (p != 0) ++lit;
  }
  return lit;
}

}  // namespace

extern "C" void uiFaultHalt(const char *file, int line) {
  fprintf(stderr, "LVGL assertion: %s:%d\n", file, line);
  abort();
}

int main() {
  lv_init();
  lv_display_t *display = lv_display_create(240, 240);
  std::array<uint8_t, 240 * 8 * 2> pixels{};
  lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(display, pixels.data(), nullptr, pixels.size(), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);

  watch::testReset();
  auto &s = watch::testState();
  s.wifiConnected = true;
  s.clock.synced = true;
  s.clock.year = 2026;
  s.clock.month = 12;
  s.clock.day = 12;
  s.clock.wday = 6;
  s.clock.hour = 15;
  s.clock.minute = 7;
  s.clock.second = 25;
  s.weather.valid = true;
  s.weather.tempCentiC = 2300;
  s.weather.minCentiC = 1600;
  s.weather.maxCentiC = 3000;
  s.weather.hasMinMax = true;
  s.weather.humidity = 48;
  s.weather.hasHumidity = true;
  s.weather.condition = 1;
  snprintf(s.weather.city, sizeof(s.weather.city), "Kyiv");

  s.config.sensors.enabled = true;
  snprintf(s.config.sensors.url, sizeof(s.config.sensors.url), "http://chillmate.local/metrics");
  s.sensor.valid = true;
  s.sensor.tempCentiC = 1760;
  s.sensor.humidityCenti = 4160;
  s.sensor.hasHumidity = true;
  s.sensor.batteryPct = 100;
  s.sensor.hasBattery = true;
  s.sensor.readingAgeSec = 9;
  s.sensor.hasAge = true;
  snprintf(s.sensor.sensorName, sizeof(s.sensor.sensorName), "living-room");

  s.fx.valid = true;
  s.fx.buyCentiUah = 4135;
  s.fx.sellCentiUah = 4180;
  s.fx.hasSpread = true;
  s.fx.provider = watch::FxProvider::Monobank;

  uiBaseView().build(1);
  uiNotifyInit();
  desk::Selection sel;
  sel.base = desk::Base::DisconnectedOrbit;
  desk::wire::State emptyState{};
  uiBaseView().apply(sel, emptyState, emptyState);

  auto &w = uiBaseView().watch();
  const uint32_t initialChildren = lv_obj_get_child_count(w.root());

  // 1. Combined watch face
  lv_tick_inc(20);
  w.refresh(100);
  lv_refr_now(nullptr);
  check(w.activeMode() == watch::WatchMode::Combined &&
            strcmp(w.primaryLabelText(), "15:07") == 0 &&
            strstr(w.secondaryLabelText(), "17.6") != nullptr &&
            strstr(w.footerLabelText(), "USD 41.4/41.8") != nullptr,
        "combined face renders time, indoor sensor, outdoor weather and UAH/USD");
  check(countNonBlackPixels() > 500, "combined face draws visible smartwatch dial");
  capture("watch-combined");

  // 2. Clock watch face + solar theme
  char resp[1024];
  const char *clockPatch = "{\"mode\":\"clock\",\"theme\":\"solar\"}";
  check(watch::dispatchRequest(watch::HttpMethod::Patch, "/v1/display", "",
                               clockPatch, strlen(clockPatch), resp, sizeof(resp)) == 200,
        "switch to clock + solar theme via AIP API");
  w.refresh(200);
  lv_refr_now(nullptr);
  check(w.activeMode() == watch::WatchMode::Clock &&
            strcmp(w.themeId(), "solar") == 0 &&
            strcmp(w.primaryLabelText(), "15:07") == 0 &&
            strcmp(w.secondaryLabelText(), ":25") == 0,
        "clock face applies solar theme and HH:MM/:SS");
  capture("watch-clock");

  // 3. Weather watch face + min/max horseshoe endpoints
  const char *wxPatch = "{\"mode\":\"weather\",\"theme\":\"obsidian\"}";
  check(watch::dispatchRequest(watch::HttpMethod::Patch, "/v1/display", "",
                               wxPatch, strlen(wxPatch), resp, sizeof(resp)) == 200,
        "switch to weather");
  w.refresh(300);
  lv_refr_now(nullptr);
  check(w.activeMode() == watch::WatchMode::Weather &&
            strcmp(w.minLabelText(), "16") == 0 &&
            strcmp(w.maxLabelText(), "30") == 0,
        "weather face displays min/max horseshoe endpoints");
  capture("watch-weather");

  // 4. Sensors watch face + Chillmate dual arcs
  const char *senPatch = "{\"mode\":\"sensors\"}";
  check(watch::dispatchRequest(watch::HttpMethod::Patch, "/v1/display", "",
                               senPatch, strlen(senPatch), resp, sizeof(resp)) == 200,
        "switch to sensors");
  w.refresh(400);
  lv_refr_now(nullptr);
  check(w.activeMode() == watch::WatchMode::Sensors &&
            strstr(w.primaryLabelText(), "17.6") != nullptr &&
            strstr(w.secondaryLabelText(), "41.6%") != nullptr,
        "sensors face displays Chillmate temp & humidity");
  capture("watch-sensors");

  // 5. Auto-rotation & custom theme with zero object growth
  const char *rotPatch = "{\"rotationSeconds\":5,\"theme\":\"custom\"}";
  check(watch::dispatchRequest(watch::HttpMethod::Patch, "/v1/display", "",
                               rotPatch, strlen(rotPatch), resp, sizeof(resp)) == 200,
        "enable auto-rotation + custom theme");
  const auto beforeMode = w.activeMode();
  w.refresh(6000);
  check(w.activeMode() != beforeMode && strcmp(w.themeId(), "custom") == 0,
        "auto-rotation advances enabled watch face");

  for (unsigned i = 0; i < 200; ++i) {
    w.refresh(7000 + i * 300);
  }
  check(lv_obj_get_child_count(w.root()) == initialChildren,
        "repeated watch updates allocate no extra LVGL objects");

  uiBaseView().destroy();
  lv_display_delete(display);
  lv_deinit();
  printf("%u checks, %u failures\n", checks, failures);
  return failures != 0;
}
