# Round dashboard widgets

The 240 × 240 GC9A01 smartwatch and telemetry dashboards use original vector LVGL
primitives: a dark themed canvas, rounded segmented horseshoe and dual-side arcs,
high-contrast Montserrat readings, precision tick rulers and small condition/core pictograms.
No Picsum photo downloads or bundled photographs are used.

Select **Generic** (smartwatch view), **Weather** or **CPU** using the relay admin's Display intent,
and customize smartwatch faces, themes, Chillmate sensors, weather and exchange-rate settings over the on-device HTTP API or relay TCP bridge. Selecting a dashboard changes presentation, not Twitch ingestion. Notifications
still cover the whole base and reveal the currently selected, fresh dashboard
when they finish. The Twitch dashboard and event-card artwork are unchanged.

## Generic (Smartwatch Vector Faces)

When Twitch override is inactive and relay Weather/CPU is not selected, the device renders configurable smartwatch vector faces (`clock`, `weather`, `sensors`, `combined`) with live-switchable color themes (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`, `custom`), PWM backlight brightness, optional auto-rotation, Chillmate indoor Prometheus `/metrics`, outdoor weather (`open_meteo`, `openweathermap`, `weatherapi`, `relay`), and UAH/USD exchange rates (`monobank`, `nbu`, `privatbank`). Other bases and notifications retain precedence.

See [standalone smartwatch behavior, AIP-136 API and verification](standalone-generic.md).

## Weather

The location, exact signed temperature and explicit Celsius/Fahrenheit unit are
shown with an original pictogram and condition label. Conditions cover unknown,
clear, partly cloudy, cloudy, fog, drizzle, rain, snow and thunderstorms. Humidity
is displayed only when the weather snapshot supplies it; an observed `0%` is not
missing data.

The temperature dial is a fixed cyan-to-coral scale with a white marker, not a
forecast high/low range. Its visual range is **−30 to 50 °C**, equivalent to
**−22 to 122 °F**. Values outside that range saturate the marker without changing
the numeric reading. Longer extreme readings use a smaller existing font rather
than truncating the number. Location labels are bounded and may be ellipsized.

Built-in weather comes from the relay, not a separate device HTTP request.
See [weather configuration and provider terms](weather.md). Expired or missing
weather falls back through the existing controller policy; the UI does not keep a
stale value looking live.

## CPU

The outer segmented ring represents CPU usage and the thinner inner ring represents
memory usage. The center displays CPU percentage, while a separate **Memory** label
identifies the inner measurement. Colors progress from cyan/mint to amber/coral as
usage increases; the readings also identify values without relying on color.

A present zero memory value displays `Memory 0.00%`; an absent measurement displays
`Memory unavailable` with an unfilled ring. Optional CPU temperature is not used as
a substitute memory reading. Values come from a companion's measured telemetry;
the firmware does not generate a pretend load or silently refresh expired samples.

## Rendering verification and captures

The gauge renderers use fixed LVGL primitives and bounded label storage, with no
additional fonts and zero heap allocations per update. The existing real-LVGL memory-display
suites (`native-lvgl-base` and `native-generic`) exercise widget selection, watch faces,
themes, Chillmate/weather/FX parsers, condition pictograms and notification transitions.

To capture the actual RGB565 render output using test telemetry, create an output
directory and run from the repository root with the installed PlatformIO CLI:

```sh
mkdir -p "$HOME/twitch-screen-ui-captures"
TS_UI_CAPTURE_DIR="$HOME/twitch-screen-ui-captures" \
  .venv-pio/bin/pio test -d twitch-screen-firmware \
  -e native-lvgl-base -f test_base_view
```

The optional output consists of binary PPM frames marked as synthetic codec-test
telemetry. These are actual LVGL framebuffer renders, not a separate approximation
of the UI, but do not certify pixels on the physical LCD. A production build,
connected-board application reports and physical visual inspection are separate
verification layers.
