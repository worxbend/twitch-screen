<div align="center">

<h1>⚡ Twitch Screen · Firmware</h1>

<p><strong>240 × 240 pixels. A surprising amount of personality.</strong></p>

<p>
  <img src="https://img.shields.io/badge/ESP32-DevKit_V1-E7352C?style=flat-square" alt="ESP32 DevKit V1">
  <img src="https://img.shields.io/badge/LVGL-9.6-00979C?style=flat-square" alt="LVGL 9.6">
  <img src="https://img.shields.io/badge/TFT__eSPI-GC9A01_40MHz-2EA043?style=flat-square" alt="TFT_eSPI GC9A01">
  <img src="https://img.shields.io/badge/Config-AIP--136_%3A80_%2B_NVS-6E40C9?style=flat-square" alt="AIP-136 HTTP and NVS">
  <img src="https://img.shields.io/badge/Protocol-TSB%2F3_%2B_DESK%2F1-3776AB?style=flat-square" alt="TSB/3 and DESK/1">
</p>

<p>
  <a href="../docs/guides/firmware-setup.md">Flash your device</a> ·
  <a href="../docs/guides/device-build.md">Wiring & build</a> ·
  <a href="../docs/guides/device-use.md">Daily use</a> ·
  <a href="../docs/README.md">Guidebook</a>
</p>

<img src="../twitch-screen-cad-design/output/preview/04_front.png" alt="Front CAD render of the round display enclosure" width="540">

<p><em>CAD visualization of the enclosure; physical fit remains to be validated.</em></p>

</div>

This firmware turns a classic ESP32 DevKit V1 and Waveshare GC9A01 LCD into an always-on stream dashboard. The [relay](../twitch-screen-relay/README.md) sends telemetry and notifications over persistent TCP; the device handles its own presentation, queue and reconnect loop. Your desk gets a tiny hype department. 💜

## ✨ What runs on the screen

- A self-contained vector **Smartwatch** view (`clock`, `weather`, `sensors`, `combined` faces) with configurable themes (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`, `custom`), PWM backlight brightness, Chillmate Prometheus indoor `/metrics`, selectable weather providers, UAH/USD exchange rates, NVS persistence, an on-device **AIP-136 HTTP server** (`:80`), and full **TCP link config parity** (`0x2D`/`0x07`); see [standalone-generic.md](../docs/guides/standalone-generic.md).
- Colorful instrument-style **Weather** and **CPU** dashboards, selectable through the relay admin; see [widget visuals and gauge meanings](../docs/guides/widgets.md).
- Red-yellow breathing gas when Wi-Fi/internet is unavailable, with distinct connectivity messages, plus linked **OFFLINE** and **LIVE** Twitch states.
- Viewer count, stream uptime, follower/subscriber totals and observed chat total.
- A chat-activity ring and event cards for follows, subs, gifts, raids, Bits, chat and stream transitions.
- Automatic retries and bounded replay after connection interruptions.
- Custom INFO, MESSAGE, WARNING and ALERT cards supplied by the relay.

The firmware exposes an on-device AIP-136 JSON server on port `80` and accepts matching updates over the relay TCP link, persisted in NVS (with PWM backlight dimming on `GPIO15`). Configure both relay Twitch monitoring and ESP32 watch settings via the Admin Panel or `twitch-screen-ctl`. Wi-Fi credentials remain compiled in via `credentials.h`. [Daily use](../docs/guides/device-use.md) explains timing, ASCII text support and recovery limits.

## DESK/1 & Runtime Implementation Status

The firmware enables the full **DESK/1 profile** (`CAP_DESK_V1`) after `desk::initializeApplicationBoot` verifies all base widgets, notification lifecycle callbacks, and a non-zero per-boot correlation identity, while keeping classic TSB/3 fallback compatible. All 23 additive DESK/1 vectors, the `native`/`native-sanitized`/`native-lvgl`/`native-lvgl-base`/`native-generic` suites, and `esp32dev` compilation pass; physical GC9A01 LCD observation and sustained Wi-Fi hardware soaking remain separate verification layers.

<details>
<summary>Detailed DESK/1 controller, generic smartwatch & runtime-pairing notes</summary>

The host-tested DESK controller, conservative clock model, additive codecs and
bounded report-intent scheduler are implemented as firmware modules. All 23 additive
canonical vectors are exercised alongside unchanged classic suites. The actual TCP
session has opt-in DESK dispatch and atomic reports. Main uses one controller for
classic cards and actual LVGL lifecycle callbacks; a memory-display LVGL test exercises
those callbacks under ASan/UBSan. The shared application greeting binding preserves
negotiated DESK sessions while retaining classic baseline/resume behavior. Main now
binds controller-selected Twitch and Generic bases through a rendering-only adapter;
notifications cover the entire base rather than only Twitch. First boot renders the
local disconnected orbital state before networking. Generic renders the pure-vector
Smartwatch UI (`clock`, `weather`, `sensors`, `combined` faces) with live themes,
NVS persistence, on-device AIP-136 HTTP (`:80`), Watch TCP RPC (`0x2D`/`0x07`),
Chillmate `/metrics`, direct or relay Weather, and UAH/USD FX; Weather/CPU views use fixed objects and
bounded text, with honest optional-field handling. Actual Receiver codecs and
LVGL animations test staged readiness, override hiding and freshness before and during
slide-out. The default ESP32 enables `CAP_DESK_V1` only after all base widgets,
notification lifecycle bindings and a nonzero immutable per-boot identity are ready.
Session readiness still requires calibrated coherent synchronization.
DESK STATS revision floors remain connection-scoped across source changes. Unknown/unavailable
Twitch measurements render `--`, distinct from observed zero; a source-switch control
invalidates prior-source values before the next render or card reveal.
See [controller boundaries and verification](docs/desk-controller.md) and the
[actual TCP application peer runbook](docs/runtime-pairing.md) for interfaces,
test commands, real kernel backpressure, process-restart, and process-suspension gates.

</details>

## 🚀 Quick start

From the **repository root**, install the pinned CLI and create the private header without replacing an existing one:

```sh
python3 -m venv .venv-pio
.venv-pio/bin/python -m pip install platformio==6.1.18
cd twitch-screen-firmware
if [ ! -e src/credentials.h ]; then
  cp src/credentials.example.h src/credentials.h
fi
```

Edit `src/credentials.h`: enter your Wi-Fi credentials, the relay computer's **LAN address**, TCP port `8099`, and optionally a unique device name. Leave `DEVICE_ID` empty for an automatic chip-derived identity. Do not commit this header or share a firmware binary containing your private settings.

The Wi-Fi password is recoverable from the firmware image/flash: this build does not enable flash encryption or secure boot. Use a trusted home network and physical device access; changing provisioning/security requires a separate migration with device recovery planning. HELLO identity/version control and non-ASCII bytes are replaced with `_` before transmission. The device TCP link is plaintext and unauthenticated; see the [protocol threat model](docs/PROTOCOL.md#2-transport-and-endianness).

Run these commands sequentially from `twitch-screen-firmware/`:

```sh
../.venv-pio/bin/pio test -e native
../.venv-pio/bin/pio run -e esp32dev
```

On Linux, also run the sanitizer gate:

```sh
../.venv-pio/bin/pio test -e native-sanitized
../.venv-pio/bin/pio test -e native-lvgl
../.venv-pio/bin/pio test -e native-lvgl-base
../.venv-pio/bin/pio test -e native-generic
```

Once the correct device is connected, upload and inspect it:

```sh
../.venv-pio/bin/pio run -e esp32dev -t upload
../.venv-pio/bin/pio device monitor
```

The monitor uses 115200 baud. Close it before another upload. For explicit port selection, OS setup and BOOT-button recovery, use the complete [firmware setup guide](../docs/guides/firmware-setup.md).

For relay-backed simulated stats/cards, start the [LAN-reachable simulated relay](../docs/guides/firmware-setup.md#start-a-relay-the-physical-device-can-reach) before boot and leave it running. Standalone Smartwatch mode (`clock`, `weather`, `sensors`, `combined`) can also run directly over Wi-Fi with no relay using the on-device HTTP `:80` AIP-136 API and [`twitch-screen-ctl --device`](../twitch-screen-ctl/README.md). The [first simulated stream tutorial](../docs/guides/first-simulated-stream.md) is a separate local exercise whose loopback-only listener cannot accept a physical ESP32. Management APIs require no application credentials; trusted private-network isolation plus Host/Origin defenses define the boundary. Twitch OAuth remains separate. The old Python/NDJSON demo is incompatible with TSB/3.

## 🔌 Wiring

Disconnect power before changing connections.

| LCD | ESP32 label | GPIO |
| --- | --- | --- |
| VCC | 3V3 | — |
| GND | GND | — |
| DIN | D23 | 23 |
| CLK | D18 | 18 |
| CS | D5 | 5 |
| DC | RX2 | 16 |
| RST | D4 | 4 |
| BL | D15 | 15 |

The authoritative configuration is in [platformio.ini](platformio.ini): GC9A01, 240 × 240, 40 MHz SPI, `huge_app.csv`, pinned libraries and compiler flags. TFT_eSPI receives its setup through those flags; there is no library `User_Setup.h` to edit.

## 🧭 Source map

| File | Responsibility |
| --- | --- |
| [main.cpp](src/main.cpp) | Arduino setup/loop, watchdog (`10 s`), queue admission, watch startup, and display dispatch |
| [watch_config.cpp](src/watch_config.cpp) | `WatchConfig` schema, 6 built-in themes + `custom` palette, field validation, CRC32 & defaults |
| [watch_json.h](src/watch_json.h) | Bounded zero-heap JSON parser & writer (`MAX_INPUT = 4096`) |
| [watch_providers.cpp](src/watch_providers.cpp) | Chillmate Prometheus `/metrics`, Open-Meteo / OWM / WeatherAPI, and Monobank / NBU / PrivatBank FX parsers |
| [watch_api.cpp](src/watch_api.cpp) | Shared AIP-136 HTTP/TCP router (`/v1/*`, `?updateMask`, `:apply`, `:refresh`, `:reset`) |
| [watch_tcp.cpp](src/watch_tcp.cpp) | Chunked TSB/3 Watch RPC bridge (`0x2D` `T_WATCH_RPC_REQ` / `0x07` `T_WATCH_RPC_RESP`, up to 4 KiB) |
| [watch_service.cpp](src/watch_service.cpp) | Embedded `esp_http_server` (`:80`), NVS (`Preferences` `ts_watch`), FreeRTOS background fetch task, SNTP/TLS |
| [ui_watch.cpp](src/ui_watch.cpp) | Pure-vector 240 × 240 smartwatch faces (`clock`, `weather`, `sensors`, `combined`) and dynamic theme styling |
| [ui_base.cpp](src/ui_base.cpp) / [ui_orbit.cpp](src/ui_orbit.cpp) / [ui_gauge.h](src/ui_gauge.h) | DESK base adapter routing Smartwatch/Orbit, Weather, CPU, and Twitch views |
| [link_client.cpp](src/link_client.cpp) | Transport-independent TSB/3 session, Watch RPC pump, deadlines and retry state |
| [link_transport_esp32.cpp](src/link_transport_esp32.cpp) | ESP32 Wi-Fi, DNS, dynamic `/v1/relay` host/port override, and nonblocking TCP integration |
| [proto_codec.cpp](src/proto_codec.cpp) / [desk_controller.h](src/desk_controller.h) | Bounded TSB/3 binary codecs, `DeskClock`, 8-card FIFO admission, and `DeskController` |
| [notify_queue.h](src/notify_queue.h) / [notification_wire.h](src/notification_wire.h) | Eight-entry waiting queue, replay position and wire notification conversion |
| [lv_port.cpp](src/lv_port.cpp) | LVGL/TFT bridge; 3,840-byte synchronous RGB565 partial draw buffer & LEDC PWM backlight (`GPIO 15`) |
| [ui_idle.cpp](src/ui_idle.cpp) / [ui_notify.cpp](src/ui_notify.cpp) | Twitch LIVE/OFFLINE dashboard and animated notification cards |
| [presentation.h](src/presentation.h) | Compact counts and readable chat colors |
| [include/lv_conf.h](include/lv_conf.h) | Project LVGL configuration |
| [test/](test/) | Host codec, queue, session, DESK controller, Watch API/provider, and LVGL regressions |
| [tools/build_version.py](tools/build_version.py) | Source commit identifier embedded in the device greeting |

LVGL and application callbacks remain on the Arduino loop. Network work must keep that loop responsive. When the queue is full, event consumption pauses; defensive refusal reconnects before a later sequence can cross the gap. ACK reports queue admission, not completed on-screen presentation.

## 🧪 Verification and limits

The DESK software precursors are described in [desk-controller.md](docs/desk-controller.md).
Negotiated generic cards reuse the existing widgets with compact metadata and a
wrapped, ellipsized body, or a multiline headline when bodyless. Classic cards keep
their original layout, including after retained cards cross a reconnect. Layout
choice never determines notification provenance or admission policy.

Boot setup supplies a nonzero, ephemeral 64-bit correlation identity once before network initialization (`main.cpp` invokes `desk::initializeApplicationBoot` so `CAP_DESK_V1` is advertised on `esp32dev` once widgets and notification callbacks are built; classic-only fallback remains available if uninitialized). Physical LCD pixel rendering, sustained Wi-Fi recovery, and board soak testing remain separate on-device checks.

From the repository root:

```sh
python3 tools/check_protocol_vectors.py
python3 twitch-screen-firmware/tools/test_pairing_runbook.py
.venv-pio/bin/python twitch-screen-firmware/tools/test_runner_contract.py
```

This checks the shared normative protocol vectors. Native tests and an ESP32 compile establish software results; they do not establish physical LCD rendering, Wi-Fi outage recovery or watchdog behavior on hardware. Record those observations separately after any upload.

Every minute, bounded [runtime measurements](docs/runtime-measurements.md) report cumulative loop/UI timing upper bounds and sampled heap/block/stack minima. Native tests verify the measurement arithmetic, not physical performance or continuous allocator minima.

Boot logs report watchdog initialization/subscription status and the configured 10-second timeout. Every minute the loop reports its minimum free stack in bytes. Exercise live cards, long text, replay bursts and reconnects before recording hardware headroom; no measured minimum is asserted by host tests. LVGL allocation/assertion failures halt rendering with a repeated serial diagnostic while keeping the idle task/watchdog fed, avoiding an allocation-triggered reboot loop. UART diagnostics are dropped when the output buffer is full so replay cannot block the display loop.

Replay cards appear immediately without entrance effects. Routine live cards slide once; WARNING/ALERT retain the attention flash. Hidden dashboard timers and animations pause until visible again. Full-queue input pauses end after twice the relay's advertised idle timeout (180 seconds for the default 90-second idle), then reconnect for replay without advancing the queue sequence.

PlatformIO commands share a package store: do not run installs/builds concurrently. If an old global virtual environment stops importing PlatformIO after a Python update, use the isolated setup above.

## 📚 Keep exploring

- [TSB/3 specification](docs/PROTOCOL.md) — the normative wire contract and finite replay guarantees.
- [Watch AIP-136 & TCP Proxy API](../docs/reference/watch-api.md) — `/v1/*` schemas, themes, Chillmate `/metrics`, and `0x2D`/`0x07` bridge.
- [Hardware build guide](../docs/guides/device-build.md) — parts, printing, wiring and assembly.
- [Troubleshooting](../docs/guides/troubleshooting.md) — display colors, Watch `:80` / Chillmate checks, upload failures and logs.
- [Relay setup](../docs/guides/relay-setup.md) and [Twitch application setup](../docs/guides/twitch-app-setup.md).
- [DESK contract](../docs/reference/desk-contract.md) — canonical system semantics alongside historical design records.
- [Project overview](../README.md).
