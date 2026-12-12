#pragma once

#include <lvgl.h>
#include <stdint.h>
#include <array>
#include "watch_config.h"

namespace watch {

class WatchView {
 public:
  void build(lv_obj_t *parent);
  void destroy();
  void setVisible(bool visible);
  void refresh(uint32_t nowMs);

  lv_obj_t *root() const { return root_; }
  bool visible() const { return visible_; }
  WatchMode activeMode() const { return activeMode_; }
  const char *themeId() const { return themeId_; }
  const char *topLabelText() const { return topBuf_; }
  const char *primaryLabelText() const { return primaryBuf_; }
  const char *secondaryLabelText() const { return secondaryBuf_; }
  const char *detailLabelText() const { return detailBuf_; }
  const char *footerLabelText() const { return footerBuf_; }
  const char *minLabelText() const { return minBuf_; }
  const char *maxLabelText() const { return maxBuf_; }

 private:
  static void onDrawVector(lv_event_t *event);
  static void onTimer(lv_timer_t *timer);

  void applyThemePalette(const WatchConfig &cfg, const ThemePalette &pal);
  void updateArcs(const WatchSnapshot &snap, const ThemePalette &pal);
  void updateLabels(const WatchSnapshot &snap, const ThemePalette &pal);
  void advanceRotation(const WatchSnapshot &snap, uint32_t nowMs);

  lv_obj_t *root_ = nullptr;
  lv_obj_t *vectorLayer_ = nullptr;
  lv_obj_t *marker_ = nullptr;
  lv_obj_t *leftArc_ = nullptr;
  lv_obj_t *rightArc_ = nullptr;
  std::array<lv_obj_t *, 4> ringArcs_{};

  lv_obj_t *topLabel_ = nullptr;
  lv_obj_t *primaryLabel_ = nullptr;
  lv_obj_t *secondaryLabel_ = nullptr;
  lv_obj_t *detailLabel_ = nullptr;
  lv_obj_t *footerLabel_ = nullptr;
  lv_obj_t *minLabel_ = nullptr;
  lv_obj_t *maxLabel_ = nullptr;
  lv_timer_t *timer_ = nullptr;

  bool visible_ = false;
  bool compactPrimary_ = false;
  WatchMode activeMode_ = WatchMode::Combined;
  uint8_t condition_ = 0;
  uint8_t tickPhase_ = 6;
  uint32_t lastRotateAtMs_ = 0;
  uint32_t lastThemeHash_ = 0;
  ThemePalette activePalette_{};
  char themeId_[16] = {};

  char topBuf_[40] = {};
  char primaryBuf_[24] = {};
  char secondaryBuf_[32] = {};
  char detailBuf_[48] = {};
  char footerBuf_[48] = {};
  char minBuf_[16] = {};
  char maxBuf_[16] = {};
};

}  // namespace watch
