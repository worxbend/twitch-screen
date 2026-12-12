# 🟣 Round Dashboard Widgets

The 240 × 240 GC9A01 smartwatch and telemetry dashboards use pure-vector LVGL primitives: dark themed canvases, rounded segmented horseshoe and dual-side arcs, crisp Montserrat typography, precision tick rulers, and vector condition/sensor pictograms. Zero runtime photo downloads or JPEG framebuffers are used.

[← Guidebook](../README.md) · [Standalone Smartwatch & Config](standalone-generic.md) · [Relay Weather](weather.md) · [Watch AIP-136 API](../reference/watch-api.md)

Select **Generic** (smartwatch view), **Weather**, or **CPU** using the relay admin panel's Display intent (or `twitch-screen-ctl dashboard set`), and customize smartwatch faces, themes, Chillmate sensors, weather, and UAH/USD exchange rates via the on-device HTTP API (`:80`) or relay TCP bridge (`0x2D`/`0x07`). Selecting a dashboard changes presentation, not Twitch ingestion. Incoming notification cards still cover the whole base and reveal the updated base screen on completion; the Twitch LIVE/OFFLINE dashboard remains unchanged.

## ⌚ Generic (Smartwatch Vector Faces)

When Twitch override is inactive and relay Weather/CPU gauges are not selected, the device renders configurable smartwatch vector faces (`clock`, `weather`, `sensors`, `combined`) with live-switchable color themes (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`, `custom`), LEDC PWM backlight brightness (`5–100%` on `GPIO 15`), optional auto-rotation (`rotationSeconds`), Chillmate indoor Prometheus `/metrics`, outdoor weather (`open_meteo`, `openweathermap`, `weatherapi`, `relay`), and UAH/USD exchange rates (`monobank`, `nbu`, `privatbank`). Other bases and notification overlays retain controller precedence.

See [Standalone Smartwatch & Config Server](standalone-generic.md).

## 🌤️ Relay Weather Widget (`preferredDashboard: "weather"`)

When using the dedicated DESK/1 Weather gauge pushed by the relay:

- Displays location, signed temperature (`°C` or `°F`), original condition pictogram (clear, partly cloudy, cloudy, fog, drizzle, rain, snow, thunderstorms, or unknown), and optional humidity (observed `0%` is displayed; absent humidity stays blank).
- The 270° temperature dial maps **−30 to 50 °C** (**−22 to 122 °F**) on a fixed cyan-to-coral gradient with a marker dot. Values outside bounds clamp the marker without altering the numeric temperature.
- Data is supplied by the relay's [Open-Meteo collector](weather.md) or external `PUT /api/v1/weather`. Expired/missing relay weather falls back cleanly rather than pretending stale data is live. *(Note: On-device smartwatch weather with `open_meteo` / `openweathermap` / `weatherapi` works independently via [Smartwatch config](standalone-generic.md).)*

## 💻 Host CPU Gauge (`preferredDashboard: "cpu"`)

When fed measured telemetry by the Linux companion (`twitch-screen-client`) or external `PUT /api/v1/cpu`:

- Outer segmented ring shows CPU utilization; thinner inner ring shows host physical Memory utilization.
- Colors shift smoothly from cyan/mint to amber/coral with rising utilization while numeric labels remain primary.
- Present `0.00%` memory renders `Memory 0.00%`; absent memory renders `Memory unavailable` with an unfilled inner ring. CPU temperature is never substituted for missing memory.

## 🧪 Rendering Verification & Framebuffer Captures

All vector widgets use fixed LVGL objects and bounded C string storage with zero per-frame heap allocations. Both real-LVGL memory-display host suites (`native-lvgl-base` and `native-generic`) verify layout bounds, watch faces, theme switching, Chillmate/Weather/FX parsers, and notification transitions.

To capture raw RGB565 PPM frames from host test telemetry (run from repo root):

```sh
mkdir -p "$HOME/twitch-screen-ui-captures"
TS_UI_CAPTURE_DIR="$HOME/twitch-screen-ui-captures" \
  .venv-pio/bin/pio test -d twitch-screen-firmware \
  -e native-lvgl-base -f test_base_view
```

These captures come from real LVGL framebuffer rendering on the host, not a separate mock UI, though final physical color calibration, SPI smoothness, and PWM brightness still require checking on the actual GC9A01 panel.
