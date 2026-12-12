#include "ui_watch.h"
#include "ui_common.h"
#include "watch_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace watch {

namespace {

constexpr uint32_t THERMAL_COLORS[] = {0x20DDF2u, 0x23E88Bu, 0xFFBC35u, 0xFF526Au};
constexpr int RING_DIAMETER = 224;
constexpr int RING_WIDTH = 10;
constexpr int SIDE_DIAMETER = 216;
constexpr int SIDE_WIDTH = 9;

lv_obj_t *makeLabel(lv_obj_t *root, const lv_font_t *font, int width, int yOff,
                    lv_text_align_t align = LV_TEXT_ALIGN_CENTER) {
  lv_obj_t *lbl = lv_label_create(root);
  lv_obj_set_style_text_font(lbl, font, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(0xF5F7FA), 0);
  lv_obj_set_style_text_align(lbl, align, 0);
  lv_obj_set_size(lbl, width, lv_font_get_line_height(font));
  lv_label_set_long_mode(lbl, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_align(lbl, LV_ALIGN_CENTER, 0, yOff);
  lv_label_set_text_static(lbl, "");
  return lbl;
}

int32_t toDisplayTempCenti(int32_t centiC, WatchUnits units) {
  if (units == WatchUnits::Imperial) {
    return (centiC * 9) / 5 + 3200;
  }
  return centiC;
}

int clampVal(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

int32_t roundWhole(int32_t centi) {
  return centi >= 0 ? (centi + 50) / 100 : (centi - 50) / 100;
}

void formatTempOneDecimal(int32_t centi, bool withDeg, char *out, size_t cap) {
  const bool neg = centi < 0;
  const uint32_t mag = static_cast<uint32_t>(neg ? -centi : centi);
  const unsigned whole = static_cast<unsigned>(mag / 100u);
  const unsigned tenths = static_cast<unsigned>((mag % 100u + 5u) / 10u);
  if (tenths >= 10u) {
    snprintf(out, cap, "%s%u.0%s", neg ? "-" : "", whole + 1u, withDeg ? "°" : "");
  } else {
    snprintf(out, cap, "%s%u.%u%s", neg ? "-" : "", whole, tenths, withDeg ? "°" : "");
  }
}

uint32_t hashTheme(const WatchConfig &cfg, const ThemePalette &p) {
  uint32_t h = 2166136261u;
  auto mix = [&](uint32_t v) {
    h ^= v;
    h *= 16777619u;
  };
  mix(p.bg);
  mix(p.surface);
  mix(p.primary);
  mix(p.secondary);
  mix(p.accent);
  mix(p.text);
  mix(p.muted);
  mix(static_cast<uint32_t>(cfg.display.mode));
  return h;
}

const char *wdayName(uint8_t w) {
  static const char *const NAMES[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  return w < 7 ? NAMES[w] : "---";
}

const char *monthName(uint8_t m) {
  static const char *const NAMES[] = {
      "---", "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
      "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  return (m >= 1 && m <= 12) ? NAMES[m] : "---";
}

const char *condName(uint8_t c) {
  static const char *const NAMES[] = {
      "Unknown", "Clear", "Partly cloudy", "Cloudy",
      "Fog", "Drizzle", "Rain", "Snow", "Storm"};
  return c <= 8 ? NAMES[c] : NAMES[0];
}

bool modeAvailable(WatchMode mode, const WatchConfig &cfg) {
  switch (mode) {
    case WatchMode::Clock:    return true;
    case WatchMode::Weather:  return cfg.weather.provider != WeatherProvider::Disabled;
    case WatchMode::Sensors:  return cfg.sensors.enabled;
    case WatchMode::Combined: return true;
    default:                  return true;
  }
}

WatchMode nextEnabledMode(WatchMode current, const WatchConfig &cfg) {
  const uint8_t start = static_cast<uint8_t>(current);
  for (uint8_t step = 1; step <= 4; ++step) {
    const WatchMode candidate = static_cast<WatchMode>((start + step) % 4u);
    if (modeAvailable(candidate, cfg)) return candidate;
  }
  return WatchMode::Clock;
}

}  // namespace

void WatchView::onTimer(lv_timer_t *timer) {
  auto *self = static_cast<WatchView *>(lv_timer_get_user_data(timer));
  if (!self || !self->visible_) return;
  self->refresh(lv_tick_get());
}

void WatchView::onDrawVector(lv_event_t *event) {
  auto *self = static_cast<WatchView *>(lv_event_get_user_data(event));
  if (!self) return;
  lv_area_t area;
  lv_obj_get_coords(self->vectorLayer_, &area);
  lv_layer_t *layer = lv_event_get_layer(event);
  const ThemePalette &pal = self->activePalette_;

  auto drawLine = [&](int x1, int y1, int x2, int y2, uint32_t color, int width) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = area.x1 + x1;
    d.p1.y = area.y1 + y1;
    d.p2.x = area.x1 + x2;
    d.p2.y = area.y1 + y2;
    d.color = lv_color_hex(color);
    d.width = width;
    d.round_start = 1;
    d.round_end = 1;
    lv_draw_line(layer, &d);
  };

  auto drawDisc = [&](int x, int y, int r, uint32_t color) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_hex(color);
    d.bg_opa = LV_OPA_COVER;
    lv_area_t a = {area.x1 + x - r, area.y1 + y - r, area.x1 + x + r, area.y1 + y + r};
    lv_draw_rect(layer, &d, &a);
  };

  // Bottom precision tick ruler (clock & combined faces, inspired by reference dial)
  if (self->activeMode_ == WatchMode::Clock || self->activeMode_ == WatchMode::Combined) {
    constexpr int TICKS = 13;
    const int cy = self->activeMode_ == WatchMode::Clock ? 184 : 196;
    const int spacing = 9;
    const int centerIdx = TICKS / 2;
    for (int i = 0; i < TICKS; ++i) {
      const int dx = i - centerIdx;
      const int x = 120 + dx * spacing;
      const bool isMajor = (dx == 0) || (abs(dx) == 3) || (abs(dx) == 6);
      const int halfH = (dx == 0) ? 7 : (isMajor ? 5 : 3);
      const uint32_t col = (dx == 0) ? pal.primary : (isMajor ? pal.text : pal.muted);
      drawLine(x, cy - halfH, x, cy + halfH, col, dx == 0 ? 2 : 1);
    }
    // Small upward pointer dot sliding with current seconds phase
    const int px = 120 + (static_cast<int>(self->tickPhase_ % 13u) - centerIdx) * spacing;
    drawDisc(px, cy + 12, 2, pal.secondary);
  }

  // Weather icon at top center (weather face)
  if (self->activeMode_ == WatchMode::Weather) {
    const int cx = 120;
    const int cy = 46;
    const uint8_t c = self->condition_;
    if (c == 1 || c == 2) {
      const int sx = (c == 1) ? cx : (cx - 7);
      const int sy = (c == 1) ? cy : (cy - 5);
      drawDisc(sx, sy, 6, pal.accent);
      for (int a = 0; a < 360; a += 45) {
        const int dx = lv_trigo_cos(a);
        const int dy = lv_trigo_sin(a);
        drawLine(sx + dx * 9 / 32768, sy + dy * 9 / 32768,
                 sx + dx * 12 / 32768, sy + dy * 12 / 32768, pal.accent, 2);
      }
    }
    if (c >= 2 && c != 7 && c != 0) {
      drawDisc(cx - 7, cy + 2, 5, pal.text);
      drawDisc(cx, cy - 1, 7, pal.text);
      drawDisc(cx + 8, cy + 3, 5, pal.text);
    }
    if (c == 4) {
      drawLine(cx - 10, cy + 11, cx + 10, cy + 11, pal.primary, 2);
      drawLine(cx - 7, cy + 15, cx + 7, cy + 15, pal.muted, 2);
    } else if (c == 5 || c == 6) {
      for (int x = cx - 6; x <= cx + 6; x += 6) {
        drawLine(x, cy + 9, x - 2, cy + 14, pal.primary, 2);
      }
    } else if (c == 7) {
      for (int a = 0; a < 180; a += 60) {
        const int dx = lv_trigo_cos(a) * 11 / 32768;
        const int dy = lv_trigo_sin(a) * 11 / 32768;
        drawLine(cx - dx, cy - dy, cx + dx, cy + dy, pal.primary, 2);
      }
    } else if (c == 8) {
      drawLine(cx + 2, cy + 8, cx - 3, cy + 13, pal.accent, 2);
      drawLine(cx - 3, cy + 13, cx + 2, cy + 13, pal.accent, 2);
      drawLine(cx + 2, cy + 13, cx - 2, cy + 18, pal.accent, 2);
    } else if (c == 0 || c > 8) {
      drawDisc(cx, cy, 4, pal.muted);
    }
  }

  // Sensors face: dual droplet / thermometer accent dots
  if (self->activeMode_ == WatchMode::Sensors) {
    drawDisc(115, 166, 3, pal.primary);
    drawDisc(125, 168, 4, pal.secondary);
  }
}

void WatchView::build(lv_obj_t *parent) {
  if (root_) return;
  root_ = lv_obj_create(parent);
  lv_obj_remove_style_all(root_);
  lv_obj_set_size(root_, PANEL, PANEL);
  lv_obj_center(root_);
  clearDecor(root_);
  lv_obj_set_style_bg_color(root_, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);

  // 270-degree 4-segment horseshoe ring (135..405 degrees, matching UI gauge style)
  for (unsigned i = 0; i < ringArcs_.size(); ++i) {
    lv_obj_t *arc = ringArcs_[i] = lv_arc_create(root_);
    lv_obj_remove_style_all(arc);
    lv_obj_set_size(arc, RING_DIAMETER, RING_DIAMETER);
    lv_obj_center(arc);
    clearDecor(arc);
    lv_arc_set_rotation(arc, 135 + static_cast<int>(i) * 69);
    lv_arc_set_range(arc, 0, 10000);
    lv_arc_set_bg_angles(arc, 0, 63);
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
      lv_obj_set_style_arc_width(arc, RING_WIDTH, part);
      lv_obj_set_style_arc_rounded(arc, true, part);
      lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, part);
    }
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x161B22), LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(THERMAL_COLORS[i]), LV_PART_INDICATOR);
    lv_arc_set_value(arc, 10000);
  }

  // Dual curved side arcs (used on Sensors face: left = indoor temp, right = humidity)
  leftArc_ = lv_arc_create(root_);
  lv_obj_remove_style_all(leftArc_);
  lv_obj_set_size(leftArc_, SIDE_DIAMETER, SIDE_DIAMETER);
  lv_obj_center(leftArc_);
  clearDecor(leftArc_);
  lv_arc_set_rotation(leftArc_, 130);
  lv_arc_set_bg_angles(leftArc_, 0, 100);
  lv_arc_set_range(leftArc_, 0, 10000);
  for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
    lv_obj_set_style_arc_width(leftArc_, SIDE_WIDTH, part);
    lv_obj_set_style_arc_rounded(leftArc_, true, part);
    lv_obj_set_style_arc_opa(leftArc_, LV_OPA_COVER, part);
  }
  lv_obj_set_style_arc_color(leftArc_, lv_color_hex(0x161B22), LV_PART_MAIN);
  lv_obj_set_style_arc_color(leftArc_, lv_color_hex(0xFF9F1C), LV_PART_INDICATOR);
  lv_obj_set_hidden(leftArc_, true);

  rightArc_ = lv_arc_create(root_);
  lv_obj_remove_style_all(rightArc_);
  lv_obj_set_size(rightArc_, SIDE_DIAMETER, SIDE_DIAMETER);
  lv_obj_center(rightArc_);
  clearDecor(rightArc_);
  lv_arc_set_rotation(rightArc_, 310);
  lv_arc_set_bg_angles(rightArc_, 0, 100);
  lv_arc_set_range(rightArc_, 0, 10000);
  for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
    lv_obj_set_style_arc_width(rightArc_, SIDE_WIDTH, part);
    lv_obj_set_style_arc_rounded(rightArc_, true, part);
    lv_obj_set_style_arc_opa(rightArc_, LV_OPA_COVER, part);
  }
  lv_obj_set_style_arc_color(rightArc_, lv_color_hex(0x161B22), LV_PART_MAIN);
  lv_obj_set_style_arc_color(rightArc_, lv_color_hex(0x20DDF2), LV_PART_INDICATOR);
  lv_obj_set_hidden(rightArc_, true);

  // Ringed position marker dot along the outer horseshoe arc
  marker_ = lv_obj_create(root_);
  lv_obj_remove_style_all(marker_);
  clearDecor(marker_);
  lv_obj_set_size(marker_, 13, 13);
  lv_obj_set_style_radius(marker_, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(marker_, lv_color_hex(0xF5F7FA), 0);
  lv_obj_set_style_bg_opa(marker_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(marker_, 3, 0);
  lv_obj_set_style_border_color(marker_, lv_color_black(), 0);

  vectorLayer_ = lv_obj_create(root_);
  lv_obj_remove_style_all(vectorLayer_);
  clearDecor(vectorLayer_);
  lv_obj_set_size(vectorLayer_, PANEL, PANEL);
  lv_obj_center(vectorLayer_);
  lv_obj_add_event_cb(vectorLayer_, onDrawVector, LV_EVENT_DRAW_MAIN, this);

  topLabel_ = makeLabel(root_, &lv_font_montserrat_14, 152, -70);
  primaryLabel_ = makeLabel(root_, &lv_font_montserrat_48, 176, -12);
  secondaryLabel_ = makeLabel(root_, &lv_font_montserrat_20, 168, 28);
  detailLabel_ = makeLabel(root_, &lv_font_montserrat_14, 172, 54);
  footerLabel_ = makeLabel(root_, &lv_font_montserrat_14, 152, 74);
  minLabel_ = makeLabel(root_, &lv_font_montserrat_14, 56, 76, LV_TEXT_ALIGN_CENTER);
  maxLabel_ = makeLabel(root_, &lv_font_montserrat_14, 56, 76, LV_TEXT_ALIGN_CENTER);
  lv_obj_align(minLabel_, LV_ALIGN_CENTER, -36, 76);
  lv_obj_align(maxLabel_, LV_ALIGN_CENTER, 36, 76);
  lv_obj_set_hidden(minLabel_, true);
  lv_obj_set_hidden(maxLabel_, true);

  timer_ = lv_timer_create(onTimer, 250, this);
  lv_timer_pause(timer_);

  lv_obj_set_hidden(root_, true);
  refresh(0);
}

void WatchView::destroy() {
  if (timer_) {
    lv_timer_delete(timer_);
    timer_ = nullptr;
  }
  if (root_) {
    lv_obj_delete(root_);
    root_ = nullptr;
  }
  vectorLayer_ = nullptr;
  marker_ = nullptr;
  leftArc_ = nullptr;
  rightArc_ = nullptr;
  ringArcs_.fill(nullptr);
  topLabel_ = primaryLabel_ = secondaryLabel_ = detailLabel_ = footerLabel_ = nullptr;
  minLabel_ = maxLabel_ = nullptr;
  visible_ = false;
  lastThemeHash_ = 0;
}

void WatchView::setVisible(bool visible) {
  visible_ = visible;
  watch::setVisible(visible);
  if (!root_) return;
  lv_obj_set_hidden(root_, !visible);
  if (timer_) {
    if (visible) lv_timer_resume(timer_);
    else lv_timer_pause(timer_);
  }
  if (visible) {
    lastRotateAtMs_ = lv_tick_get();
    refresh(lastRotateAtMs_);
  }
}

void WatchView::applyThemePalette(const WatchConfig &cfg, const ThemePalette &pal) {
  const uint32_t h = hashTheme(cfg, pal);
  snprintf(themeId_, sizeof(themeId_), "%s", cfg.display.theme);
  if (h == lastThemeHash_ && strcmp(themeId_, cfg.display.theme) == 0) return;
  lastThemeHash_ = h;
  activePalette_ = pal;

  lv_obj_set_style_bg_color(root_, lv_color_hex(pal.bg), 0);
  lv_obj_set_style_border_color(marker_, lv_color_hex(pal.bg), 0);
  lv_obj_set_style_bg_color(marker_, lv_color_hex(pal.text), 0);

  lv_obj_set_style_text_color(topLabel_, lv_color_hex(pal.muted), 0);
  lv_obj_set_style_text_color(primaryLabel_, lv_color_hex(pal.text), 0);
  lv_obj_set_style_text_color(secondaryLabel_, lv_color_hex(pal.primary), 0);
  lv_obj_set_style_text_color(detailLabel_, lv_color_hex(pal.text), 0);
  lv_obj_set_style_text_color(footerLabel_, lv_color_hex(pal.accent), 0);
  lv_obj_set_style_text_color(minLabel_, lv_color_hex(0x20DDF2u), 0);
  lv_obj_set_style_text_color(maxLabel_, lv_color_hex(0xFF526Au), 0);

  for (auto *arc : ringArcs_) {
    lv_obj_set_style_arc_color(arc, lv_color_hex(pal.surface), LV_PART_MAIN);
  }
  lv_obj_set_style_arc_color(leftArc_, lv_color_hex(pal.surface), LV_PART_MAIN);
  lv_obj_set_style_arc_color(rightArc_, lv_color_hex(pal.surface), LV_PART_MAIN);
}

void WatchView::advanceRotation(const WatchSnapshot &snap, uint32_t nowMs) {
  if (snap.config.display.rotationSeconds == 0) {
    activeMode_ = snap.config.display.mode;
    lastRotateAtMs_ = nowMs;
    return;
  }
  if (!modeAvailable(activeMode_, snap.config)) {
    activeMode_ = nextEnabledMode(activeMode_, snap.config);
    lastRotateAtMs_ = nowMs;
    return;
  }
  const uint32_t intervalMs = static_cast<uint32_t>(snap.config.display.rotationSeconds) * 1000u;
  if (lastRotateAtMs_ == 0) lastRotateAtMs_ = nowMs;
  if (nowMs - lastRotateAtMs_ >= intervalMs) {
    lastRotateAtMs_ = nowMs;
    activeMode_ = nextEnabledMode(activeMode_, snap.config);
  }
}

void WatchView::updateArcs(const WatchSnapshot &snap, const ThemePalette &pal) {
  const bool dualSide = (activeMode_ == WatchMode::Sensors);
  for (auto *arc : ringArcs_) lv_obj_set_hidden(arc, dualSide);
  lv_obj_set_hidden(leftArc_, !dualSide);
  lv_obj_set_hidden(rightArc_, !dualSide);
  lv_obj_set_hidden(marker_, dualSide);

  if (dualSide) {
    if (snap.sensor.valid) {
      const int tempBp = clampVal((snap.sensor.tempCentiC + 1000) * 10000 / 6000, 0, 10000);
      const int humBp = snap.sensor.hasHumidity
                            ? clampVal(snap.sensor.humidityCenti, 0, 10000)
                            : 0;
      lv_arc_set_value(leftArc_, tempBp);
      lv_arc_set_value(rightArc_, humBp);
      lv_obj_set_style_arc_color(leftArc_, lv_color_hex(pal.accent), LV_PART_INDICATOR);
      lv_obj_set_style_arc_color(rightArc_, lv_color_hex(pal.primary), LV_PART_INDICATOR);
    } else {
      lv_arc_set_value(leftArc_, 0);
      lv_arc_set_value(rightArc_, 0);
    }
    return;
  }

  int markerBp = 5000;
  bool showMarker = true;
  if (activeMode_ == WatchMode::Clock) {
    const int sec = snap.clock.synced ? snap.clock.second : 0;
    const int sweep = sec * 270 / 59;
    markerBp = sec * 10000 / 59;
    for (unsigned i = 0; i < ringArcs_.size(); ++i) {
      int deg = sweep - static_cast<int>(i) * 69;
      deg = clampVal(deg, 0, 63);
      lv_obj_set_style_arc_color(
          ringArcs_[i], lv_color_hex((i % 2 == 0) ? pal.primary : pal.secondary),
          LV_PART_INDICATOR);
      lv_arc_set_value(ringArcs_[i], deg * 10000 / 63);
    }
    showMarker = snap.clock.synced;
  } else {
    // Weather or Combined uses thermal 270-degree horseshoe spectrum + position marker
    for (unsigned i = 0; i < ringArcs_.size(); ++i) {
      lv_obj_set_style_arc_color(ringArcs_[i], lv_color_hex(THERMAL_COLORS[i]), LV_PART_INDICATOR);
      lv_arc_set_value(ringArcs_[i], snap.weather.valid ? 10000 : 2500);
    }
    if (snap.weather.valid) {
      if (snap.weather.hasMinMax && snap.weather.maxCentiC > snap.weather.minCentiC) {
        markerBp = clampVal(
            (snap.weather.tempCentiC - snap.weather.minCentiC) * 10000 /
                (snap.weather.maxCentiC - snap.weather.minCentiC),
            0, 10000);
      } else {
        markerBp = clampVal((snap.weather.tempCentiC + 3000) * 10000 / 8000, 0, 10000);
      }
      showMarker = true;
    } else {
      showMarker = false;
    }
  }

  lv_obj_set_hidden(marker_, !showMarker);
  if (showMarker) {
    const int radius = (RING_DIAMETER - RING_WIDTH) / 2;
    const int angle = 135 + markerBp * 270 / 10000;
    const int x = radius * lv_trigo_cos(angle) / (1 << LV_TRIGO_SHIFT);
    const int y = radius * lv_trigo_sin(angle) / (1 << LV_TRIGO_SHIFT);
    lv_obj_align(marker_, LV_ALIGN_CENTER, x, y);
  }
}

void WatchView::updateLabels(const WatchSnapshot &snap, const ThemePalette &) {
  const WatchUnits units = snap.config.display.units;
  const char unitChar = units == WatchUnits::Imperial ? 'F' : 'C';

  // Reset default label geometry per mode
  const bool weatherFace = (activeMode_ == WatchMode::Weather);
  lv_obj_set_hidden(minLabel_, !weatherFace);
  lv_obj_set_hidden(maxLabel_, !weatherFace);

  char top[40] = {};
  char primary[24] = {};
  char secondary[32] = {};
  char detail[48] = {};
  char footer[48] = {};
  char minT[16] = {};
  char maxT[16] = {};

  if (activeMode_ == WatchMode::Clock) {
    lv_obj_align(topLabel_, LV_ALIGN_CENTER, 0, -64);
    lv_obj_align(primaryLabel_, LV_ALIGN_CENTER, 0, -14);
    lv_obj_align(secondaryLabel_, LV_ALIGN_CENTER, 0, 22);
    lv_obj_align(detailLabel_, LV_ALIGN_CENTER, 0, 46);
    lv_obj_align(footerLabel_, LV_ALIGN_CENTER, 0, 82);

    if (snap.clock.synced) {
      snprintf(top, sizeof(top), "%s %u %s",
               wdayName(snap.clock.wday), static_cast<unsigned>(snap.clock.day),
               monthName(snap.clock.month));
      unsigned hr = snap.clock.hour;
      const char *ampm = "";
      if (!snap.config.clock.use24h) {
        ampm = hr >= 12 ? " PM" : " AM";
        hr = hr % 12u;
        if (hr == 0) hr = 12;
      }
      snprintf(primary, sizeof(primary), "%02u:%02u", hr, static_cast<unsigned>(snap.clock.minute));
      if (snap.config.clock.showSeconds) {
        snprintf(secondary, sizeof(secondary), ":%02u%s",
                 static_cast<unsigned>(snap.clock.second), ampm);
      } else {
        snprintf(secondary, sizeof(secondary), "%s", ampm[0] ? ampm + 1 : "");
      }
    } else {
      snprintf(top, sizeof(top), "%s", snap.wifiConnected ? "SYNCING TIME" : "NO WI-FI");
      snprintf(primary, sizeof(primary), "--:--");
    }
    snprintf(detail, sizeof(detail), "%s",
             snap.relayConnected ? "RELAY LINKED" : (snap.wifiConnected ? "STANDALONE" : "OFFLINE"));
  } else if (activeMode_ == WatchMode::Weather) {
    lv_obj_align(topLabel_, LV_ALIGN_CENTER, 0, -40);
    lv_obj_align(primaryLabel_, LV_ALIGN_CENTER, 0, -4);
    lv_obj_align(secondaryLabel_, LV_ALIGN_CENTER, 0, 34);
    lv_obj_align(detailLabel_, LV_ALIGN_CENTER, 0, 56);
    lv_obj_align(footerLabel_, LV_ALIGN_CENTER, 0, 76);

    snprintf(top, sizeof(top), "%s",
             snap.weather.city[0] ? snap.weather.city : (snap.config.weather.city[0] ? snap.config.weather.city : "Weather"));
    if (snap.weather.valid) {
      const int32_t disp = toDisplayTempCenti(snap.weather.tempCentiC, units);
      snprintf(primary, sizeof(primary), "%ld°", static_cast<long>(roundWhole(disp)));
      snprintf(secondary, sizeof(secondary), "%s", condName(snap.weather.condition));
      if (snap.weather.hasHumidity) {
        snprintf(detail, sizeof(detail), "RH %u%% • °%c", static_cast<unsigned>(snap.weather.humidity), unitChar);
      } else {
        snprintf(detail, sizeof(detail), "°%c", unitChar);
      }
      if (snap.weather.hasMinMax) {
        snprintf(minT, sizeof(minT), "%ld", static_cast<long>(roundWhole(toDisplayTempCenti(snap.weather.minCentiC, units))));
        snprintf(maxT, sizeof(maxT), "%ld", static_cast<long>(roundWhole(toDisplayTempCenti(snap.weather.maxCentiC, units))));
      }
    } else {
      snprintf(primary, sizeof(primary), "--°");
      snprintf(secondary, sizeof(secondary), "%s",
               snap.config.weather.provider == WeatherProvider::Disabled ? "Disabled" : "Waiting");
    }
  } else if (activeMode_ == WatchMode::Sensors) {
    lv_obj_align(topLabel_, LV_ALIGN_CENTER, 0, -68);
    lv_obj_align(primaryLabel_, LV_ALIGN_CENTER, 0, -14);
    lv_obj_align(secondaryLabel_, LV_ALIGN_CENTER, 0, 26);
    lv_obj_align(detailLabel_, LV_ALIGN_CENTER, 0, 62);
    lv_obj_align(footerLabel_, LV_ALIGN_CENTER, 0, 82);

    if (snap.sensor.valid) {
      snprintf(top, sizeof(top), "%s",
               snap.sensor.sensorName[0] ? snap.sensor.sensorName : "Indoor sensor");
      formatTempOneDecimal(toDisplayTempCenti(snap.sensor.tempCentiC, units), true, primary, sizeof(primary));
      if (snap.sensor.hasHumidity) {
        char humStr[12];
        formatTempOneDecimal(snap.sensor.humidityCenti, false, humStr, sizeof(humStr));
        snprintf(secondary, sizeof(secondary), "%s%% RH", humStr);
      }
      if (snap.sensor.hasBattery && snap.sensor.hasAge) {
        snprintf(detail, sizeof(detail), "BAT %u%% • %lus",
                 static_cast<unsigned>(snap.sensor.batteryPct),
                 static_cast<unsigned long>(snap.sensor.readingAgeSec));
      } else if (snap.sensor.hasBattery) {
        snprintf(detail, sizeof(detail), "BAT %u%%", static_cast<unsigned>(snap.sensor.batteryPct));
      }
      if (snap.sensor.stale) snprintf(footer, sizeof(footer), "STALE");
    } else {
      snprintf(top, sizeof(top), "%s", snap.config.sensors.enabled ? "CHILLMATE" : "SENSORS OFF");
      snprintf(primary, sizeof(primary), "--.-°");
      snprintf(secondary, sizeof(secondary), "%s",
               snap.config.sensors.enabled ? "No reading" : "Configure URL");
    }
  } else {
    // Combined watch face: time + indoor sensor + outdoor weather + UAH/USD FX
    lv_obj_align(topLabel_, LV_ALIGN_CENTER, 0, -72);
    lv_obj_align(primaryLabel_, LV_ALIGN_CENTER, 0, -30);
    lv_obj_align(secondaryLabel_, LV_ALIGN_CENTER, 0, 12);
    lv_obj_align(detailLabel_, LV_ALIGN_CENTER, 0, 38);
    lv_obj_align(footerLabel_, LV_ALIGN_CENTER, 0, 58);

    if (snap.clock.synced) {
      snprintf(top, sizeof(top), "%s %u %s",
               wdayName(snap.clock.wday), static_cast<unsigned>(snap.clock.day),
               monthName(snap.clock.month));
      unsigned hr = snap.clock.hour;
      if (!snap.config.clock.use24h) {
        hr = hr % 12u;
        if (hr == 0) hr = 12;
      }
      snprintf(primary, sizeof(primary), "%02u:%02u", hr, static_cast<unsigned>(snap.clock.minute));
    } else {
      snprintf(top, sizeof(top), "%s", snap.wifiConnected ? "COMBINED" : "NO WI-FI");
      snprintf(primary, sizeof(primary), "--:--");
    }

    char inPart[18] = "IN --";
    if (snap.sensor.valid) {
      char tBuf[10];
      formatTempOneDecimal(toDisplayTempCenti(snap.sensor.tempCentiC, units), true, tBuf, sizeof(tBuf));
      if (snap.sensor.hasHumidity) {
        snprintf(inPart, sizeof(inPart), "IN %s %u%%", tBuf,
                 static_cast<unsigned>(roundWhole(snap.sensor.humidityCenti)));
      } else {
        snprintf(inPart, sizeof(inPart), "IN %s", tBuf);
      }
    }
    char outPart[18] = "OUT --";
    if (snap.weather.valid) {
      const long wWhole = static_cast<long>(roundWhole(toDisplayTempCenti(snap.weather.tempCentiC, units)));
      snprintf(outPart, sizeof(outPart), "OUT %ld°", wWhole);
    }
    snprintf(secondary, sizeof(secondary), "%s", inPart);
    if (snap.weather.valid) {
      snprintf(detail, sizeof(detail), "%s • %s", outPart, condName(snap.weather.condition));
    } else {
      snprintf(detail, sizeof(detail), "%s", outPart);
    }

    if (snap.fx.valid) {
      char bBuf[12], sBuf[12];
      formatTempOneDecimal(snap.fx.buyCentiUah, false, bBuf, sizeof(bBuf));
      formatTempOneDecimal(snap.fx.sellCentiUah, false, sBuf, sizeof(sBuf));
      if (snap.fx.hasSpread && snap.fx.buyCentiUah != snap.fx.sellCentiUah) {
        snprintf(footer, sizeof(footer), "USD %s/%s", bBuf, sBuf);
      } else {
        snprintf(footer, sizeof(footer), "USD %s UAH", bBuf);
      }
    } else if (snap.config.exchangeRate.provider != FxProvider::Disabled) {
      snprintf(footer, sizeof(footer), "USD -- UAH");
    }
  }

  // Adjust primary font smoothly if string is longer than 5 glyphs
  const bool wantCompact = strlen(primary) > 5;
  if (compactPrimary_ != wantCompact) {
    compactPrimary_ = wantCompact;
    const lv_font_t *f = wantCompact ? &lv_font_montserrat_28 : &lv_font_montserrat_48;
    lv_obj_set_style_text_font(primaryLabel_, f, 0);
    lv_obj_set_height(primaryLabel_, lv_font_get_line_height(f));
  }

  setStaticLabel(topLabel_, topBuf_, top);
  setStaticLabel(primaryLabel_, primaryBuf_, primary);
  setStaticLabel(secondaryLabel_, secondaryBuf_, secondary);
  setStaticLabel(detailLabel_, detailBuf_, detail);
  setStaticLabel(footerLabel_, footerBuf_, footer);
  setStaticLabel(minLabel_, minBuf_, minT);
  setStaticLabel(maxLabel_, maxBuf_, maxT);

  if (condition_ != snap.weather.condition) {
    condition_ = snap.weather.condition;
    lv_obj_invalidate(vectorLayer_);
  }
}

void WatchView::refresh(uint32_t nowMs) {
  if (!root_) return;
  const WatchSnapshot snap = watch::snapshot();
  advanceRotation(snap, nowMs);
  tickPhase_ = snap.clock.synced ? static_cast<uint8_t>(snap.clock.second % 13u) : 6u;

  ThemePalette pal;
  bool ro = true;
  if (!findThemePalette(snap.config, snap.config.display.theme, pal, ro)) {
    bool ignore = true;
    findThemePalette(snap.config, "obsidian", pal, ignore);
  }
  applyThemePalette(snap.config, pal);
  updateArcs(snap, pal);
  updateLabels(snap, pal);
  lv_obj_invalidate(vectorLayer_);
}

}  // namespace watch
