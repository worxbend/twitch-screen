# 🏗️ Architecture & Code Structure

Twitch Screen combines a self-contained **ESP32 smartwatch & sensor display** with an optional **Scala 3 relay server**, a **dual-target Python CLI (`twitch-screen-ctl`)**, an opt-in **Linux desktop companion**, a **FreeCAD enclosure**, and a **static product site**.

- **Device autonomy:** The ESP32 runs its own **AIP-136 HTTP configuration server (`:80`)**, NVS persistence (`ts_watch`), SNTP/POSIX clock, vector LVGL watch faces (`clock`, `weather`, `sensors`, `combined`), and background data fetchers for Chillmate Prometheus `/metrics`, Open-Meteo / OpenWeatherMap / WeatherAPI weather, and Monobank / NBU / PrivatBank UAH/USD exchange rates.
- **Relay & Twitch/DESK pipeline:** The Scala relay ingests Twitch (or deterministic simulated events), host CPU/RAM and weather telemetry, manages browser/API control (Admin Panel at `/`, Swagger at `/docs`, Watch TCP proxy), and pushes binary frames to ESP32 displays over persistent TCP (`TSB/3` + `DESK/1` + additive `0x2D`/`0x07` Watch RPC) on port `8099`.

This document describes the checked-in implementation, concurrency boundaries, persistence model, and complete repository code structure. For a runnable tutorial, start with [your first simulated stream](../guides/first-simulated-stream.md).

---

## 🌐 System boundaries & data flows

```mermaid
flowchart LR
  subgraph External["External & LAN Sources"]
    TW["Twitch: IRC / EventSub / Helix"]
    SIM["Deterministic Simulator"]
    WX["Open-Meteo / OWM / WeatherAPI"]
    FX["Monobank / NBU / PrivatBank"]
    CHILL["Chillmate LAN /metrics"]
    COMP["Linux Companion (D-Bus + /proc)"]
  end

  subgraph Control["Control Surfaces"]
    CTL["twitch-screen-ctl CLI (--relay / --device)"]
    PANEL["Relay Admin Panel (/) & Swagger (/docs)"]
  end

  subgraph Relay["Scala 3 Relay (:8080 HTTP / :8099 TCP)"]
    HTTP["Tapir/Netty HTTP + WatchConfigApi + AdminPanelApi"]
    FILTER["Display-name BotFilter"]
    BUS["Bounded EventBus"]
    ROUTER["NotificationRouter"]
    STATS["StatsAggregator"]
    SETTINGS["RuntimeSettingsWorker"]
    HUB["DeviceHub Actor"]
    TCP["DeviceSession + WatchRpcSession"]
    FILTER --> BUS
    BUS --> ROUTER
    BUS --> STATS
    ROUTER --> HUB
    STATS --> HUB
    SETTINGS --> HUB
    HTTP --> HUB
    HTTP --> SETTINGS
    HUB --> TCP
  end

  subgraph Device["ESP32 Firmware (:80 HTTP / LVGL 9 / NVS)"]
    WATCHHTTP["watch_service AIP-136 :80 & Worker"]
    NVS["NVS (ts_watch)"]
    LINK["LinkSession + WatchTcpBridge (0x2D/0x07)"]
    CTRL["DeskController (8-card FIFO)"]
    UI["ui_watch / ui_idle / ui_notify / ui_gauge"]
    LCD["lv_port (LEDC PWM GPIO15 + GC9A01 SPI)"]
    WATCHHTTP <--> NVS
    WATCHHTTP --> UI
    LINK <--> WATCHHTTP
    LINK --> CTRL
    CTRL --> UI
    UI --> LCD
  end

  TW --> FILTER
  SIM --> FILTER
  COMP -->|"HTTP /cpu + /notifications"| HTTP
  PANEL --> HTTP
  CTL -->|"--relay HTTP"| HTTP
  CTL -->|"--device HTTP :80"| WATCHHTTP
  TCP <-->|"TSB/3 + DESK/1 + 0x2D/0x07 TCP 8099"| LINK
  CHILL -->|"HTTP GET /metrics"| WATCHHTTP
  WX -->|"HTTPS / HTTP"| WATCHHTTP
  FX -->|"HTTPS"| WATCHHTTP
```

| Boundary | Contract | Responsibility |
|---|---|---|
| **Twitch → Relay** | IRC, Helix, EventSub (`twitch4j`) | Translate provider observations into `RelayEvent`s, manage broadcaster OAuth, and recover connections |
| **Inside Relay** | Bounded `EventBus` + 5 Ox Actors | Isolate Twitch ingestion, diagnostics, settings persistence, and per-device socket delivery |
| **Client → Relay** | HTTP `/api/v1/*` + `/`, default `:8080` | Notifications, desired display/monitoring intent, telemetry ingress, Admin SSE, Swagger, and Watch TCP RPC proxy |
| **Client → Device** | Direct LAN AIP-136 HTTP `:80` (`/v1/*`) | Direct watch configuration, Chillmate sensors, themes, brightness, weather/FX, and relay override with no relay required |
| **Relay ↔ Firmware** | `TSB/3` + `DESK/1` + `0x2D`/`0x07` over TCP `:8099` | Device-initiated persistent link for cards, stream stats, DESK widgets, Watch RPC config tunneling, and replay |
| **Device → LAN/Web** | HTTP + mbedTLS (`esp_crt_bundle`) | Background FreeRTOS fetch task polling Chillmate `/metrics`, Weather, and UAH/USD FX providers; SNTP clock sync |
| **Firmware → LCD** | LVGL 9 → `TFT_eSPI` (40 MHz SPI) | Render 240×240 vector smartwatch faces, DESK gauges, Twitch dashboard, notification cards, and LEDC PWM backlight (`GPIO 15`) |
| **CAD → Deliverables** | `parameters.json` + FreeCAD/Blender Python | Generate and validate BRep solids, STL/3MF meshes, assembly envelopes, and Cycles renders |

Unlike legacy pre-desk builds, the ESP32 **does run an embedded HTTP server (`:80`) and outbound HTTP/HTTPS clients** (`watch_service` + `watch_providers`), plus optional runtime relay host/port override (`/v1/relay`), while Wi-Fi credentials remain compiled in via `credentials.h` and Twitch credentials never touch the device.

---

<a id="code-structure-overview"></a>
## 🗂️ Code Structure Overview

Every subproject owns its own build tool and directory layout:

```text
twitch-screen/
├── .github/workflows/       CI gates (ci.yml, pages-build.yml, pages-deploy.yml)
├── docs/                    Guidebook (guides/, reference/, decisions/, implementation-status.md)
├── protocol/                Normative DESK/1 byte-offset tables & canonical JSON/binary fixtures
├── tools/                   Shared contract checkers, smoke harnesses & doc tests
├── twitch-screen-firmware/  ESP32 C++ / PlatformIO firmware & host tests
├── twitch-screen-relay/     Scala 3 / Mill / Ox / Tapir backend, Watch proxy & Admin Panel
├── twitch-screen-ctl/       Pure-stdlib Python 3.12+ unified control CLI (`--device` / `--relay`)
├── twitch-screen-client/    Linux D-Bus Notify + /proc CPU/RAM companion package
├── twitch-screen-cad-design/ Parametric FreeCAD 1.1.3 & Blender 5.2 enclosure design
└── site/                    Zero-dependency static product landing page & Chromium test harness
```

### Firmware (`twitch-screen-firmware/`)

| Module / Directory | Responsibility |
|---|---|
| `src/main.cpp` | Arduino setup/loop: hardware/LVGL init, `DeskController`/`Receiver` wiring, watch startup, watchdog (`10 s`), loop metrics |
| `src/watch_config.h/.cpp` | `WatchConfig` schema, 6 built-in themes + `custom` palette, field validation, CRC32 & factory defaults |
| `src/watch_json.h` | Zero-heap fixed-capacity JSON tokenizer & safe writer (`MAX_INPUT = 4096`) |
| `src/watch_providers.h/.cpp` | Streaming parsers for Chillmate Prometheus `/metrics`, Open-Meteo, OpenWeatherMap, WeatherAPI, Monobank, NBU, PrivatBank |
| `src/watch_api.h/.cpp` | Shared AIP-136 router (`/v1/status`, `/v1/config`, `/v1/{display,clock,weather,sensors,exchangeRate,relay}`, `/v1/themes/*`, `:apply`, `:refresh`, `:reset`) |
| `src/watch_tcp.h/.cpp` | `TcpRpcBridge`: chunked reassembly & response framing for `0x2D` `T_WATCH_RPC_REQ` / `0x07` `T_WATCH_RPC_RESP` |
| `src/watch_service.h/.cpp` | `esp_http_server` (`:80`), NVS (`Preferences` `"ts_watch"`), FreeRTOS source fetch worker (`watch_fetch`), SNTP/TZ, TLS CA bundle |
| `src/ui_watch.h/.cpp` | Pure-vector 240×240 circular LVGL smartwatch renderer (`clock`, `weather`, `sensors`, `combined` faces + theme color tokens) |
| `src/ui_base.h/.cpp`, `src/ui_gauge.h`, `src/ui_orbit.cpp`, `src/ui_idle.cpp`, `src/ui_notify.cpp` | Rendering adapter for DESK bases (Smartwatch/Orbit, Weather, CPU), Twitch live/offline screen, and animated 8-card notification overlays |
| `src/lv_port.h/.cpp` | `TFT_eSPI` GC9A01 bridge (`3,840 B` synchronous RGB565 partial buffer) and LEDC PWM backlight dimming (`GPIO 15`, 5 kHz 8-bit) |
| `src/link_client.h/.cpp`, `src/link_transport_esp32.cpp` | Transport-independent `TSB/3` state machine, Watch RPC pump integration, dynamic `/v1/relay` host/port routing, Wi-Fi/TCP adapter |
| `src/proto_codec.h/.cpp`, `src/desk_*.h` | Bounded binary codecs, `DeskClock`, `DeskController`, `DeskReceiver`, `DeskReportScheduler`, `DeskViewBoundary` |
| `test/` | Native host test suites (`test_proto_codec`, `test_link_session`, `test_desk_*`, `test_watch_api`, `test_watch_providers`, `test_watch_view`, `test_base_view`, etc.) |

### Relay (`twitch-screen-relay/`)

| Package / Path | Responsibility |
|---|---|
| `src/twitchscreen/relay/Main.scala`, `Dependencies.scala`, `ApplicationLifetime.scala` | Startup wiring, ordered consumer registration, bounded shutdown drain (`2 s` device writer drain) |
| `src/twitchscreen/relay/Apis.scala`, `http/` | Tapir/Netty route assembly, `BrowserBoundary` (`Host`/`Origin`/Fetch Metadata), JSON completion fence (`64 KiB`) |
| `src/twitchscreen/relay/device/` | `DeviceHub` actor, `DeviceSession`, `DeviceLinkServer`, `NotificationApi`, `DisplayApi`, `ClockApi`, `CpuApi`, `AdminApi`, `AdminPanelApi`, **`WatchConfigApi`**, **`WatchRpcSession`** |
| `src/twitchscreen/relay/protocol/` | `Tsb3Encoder`/`Tsb3Decoder`, `FrameReader`, `DeskMessageCodec`, **`WatchRpcCodec` (`0x2D`/`0x07`)** |
| `src/twitchscreen/relay/twitch/` | `LiveTwitchSource`, `SimulatedTwitchSource`, `DisabledTwitchSource`, `MonitoringApi`, `TwitchOAuthOwner`, `BotFilter`, `HelixPoller`, `EventSub*` |
| `src/twitchscreen/relay/settings/`, `weather/`, `bus/`, `stats/` | `RuntimeSettingsWorker` (`data/runtime-state.json`), `WeatherWorker` (`OpenMeteo`), `EventBus`, `StatsAggregator` |
| `src/twitchscreen/relay/activity/`, `alerts/`, `health/`, `observability/`, `config/` | Diagnostics, alert rules, PureConfig schema (`resources/application.conf`), OTel context propagation |
| `resources/admin/panel.{html,css,js}` | Bundled private Admin Panel served at `/` (Live SSE snapshots, Display/Twitch controls, **Watch & Theme (TCP)** editor, charts, history) |
| `test/src/twitchscreen/relay/` & `tools/tests/` | MUnit + real-socket suites (incl. `WatchRpcCodecSuite`, `WatchConfigTcpSuite`) and Node panel tests (`panel_authority.cjs`, `panel_epoch.cjs`) |

### Control CLI (`twitch-screen-ctl/`) & Companion (`twitch-screen-client/`)

| Path | Responsibility |
|---|---|
| `twitch-screen-ctl/src/twitch_screen_ctl/cli.py` | Pure-stdlib CLI commands (`watch`, `twitch`, `dashboard`, `devices`, `notify`, `profile`) |
| `twitch-screen-ctl/src/twitch_screen_ctl/transport.py` | `DualTargetTransport` routing `watch` calls directly to `--device` or through `--relay` TCP proxy |
| `twitch-screen-ctl/src/twitch_screen_ctl/client.py` & `profile.py` | High-level API client & declarative TOML/JSON `profile apply` / `profile export` engine |
| `twitch-screen-ctl/examples/desk-profile.example.toml` | Annotated declarative profile template covering both relay and device watch sections |
| `twitch-screen-client/src/twitch_screen_client/` | Isolated Python package: D-Bus `Notify` capture (`dbus_transport.py`), `/proc` CPU/RAM sampler (`metrics.py`), calibrated uploader (`runtime.py`) |

### Enclosure (`twitch-screen-cad-design/`), Site (`site/`), & Shared Tools

| Path | Responsibility |
|---|---|
| `twitch-screen-cad-design/parameters.json` & `scripts/` | 57 parametric dimensions, FreeCAD BRep builder (`pod_geometry.py`), STEP/STL/3MF/FCStd exporters, verifiers, Blender Cycles previews (`output/`) |
| `site/` | Deterministic stdlib HTML/CSS/SVG builder (`tools/build.py`), artifact verifier, and headless Chromium Playwright test suite |
| `protocol/` & `tools/` | Canonical `DESK/1` offsets & HTTP/wire fixtures, `check_protocol_vectors.py`, `check_desk_contract.py`, `smoke_container.py`, `e2e_device.py` |

---

## ⚙️ Relay assembly and lifetime

The relay uses **Scala 3**, **Ox** structured concurrency on JVM virtual threads, synchronous **Tapir** endpoints on Netty, **PureConfig** for HOCON configuration, **jsoniter-scala** for JSON, and **MacWire** for compile-time wiring. Exact versions are pinned in [`build.mill`](../../twitch-screen-relay/build.mill).

[`Dependencies.scala`](../../twitch-screen-relay/src/twitchscreen/relay/Dependencies.scala) assembles the graph in dependency order: bus and `DeviceHub`, activity/alert/metric consumers, notification router and `StatsAggregator`, `RuntimeSettingsWorker`, `TwitchSource`, TCP listener (`DeviceLinkServer`), and HTTP endpoints (`Apis`). Registering consumers before producers prevents startup events from being missed.

[`ApplicationLifetime.scala`](../../twitch-screen-relay/src/twitchscreen/relay/ApplicationLifetime.scala) gives the hub a bounded shutdown phase before cancelling the Ox scope: `DeviceHub` queues `SERVER_SHUTDOWN` `BYE` frames and permits device writers up to 2 seconds to drain before sockets close.

---

## 🎯 From a source observation to a card

[`TwitchSource`](../../twitch-screen-relay/src/twitchscreen/relay/twitch/TwitchSource.scala) selects `disabled`, `simulated`, or `live` ingestion (switchable dynamically via `GET`/`PATCH /api/v1/twitch/monitoring`). Simulation shares the exact downstream `BotFilter`, `EventBus`, `NotificationRouter`, and `StatsAggregator` pipeline as `live` mode.

[`BotFilter`](../../twitch-screen-relay/src/twitchscreen/relay/twitch/BotFilter.scala) filters ignored display names (trimmed lowercase) before `EventBus` admission so ignored bots do not consume replay slots or chat counters.

[`NotificationRouter`](../../twitch-screen-relay/src/twitchscreen/relay/device/NotificationRouter.scala) transforms stream/audience events into structured `EventRequest` payloads. Manual HTTP `POST /api/v1/notifications` entries enter `DeviceHub` directly without mutating Twitch follower/stream state.

---

## 📊 Statistics and lifecycle ordering

[`StatsState`](../../twitch-screen-relay/src/twitchscreen/relay/stats/StatsState.scala) maintains stream live/offline status, viewers, followers, subscribers, sliding 1-minute chat rate, and cumulative non-bot message count. [`StatsAggregator`](../../twitch-screen-relay/src/twitchscreen/relay/stats/StatsAggregator.scala) broadcasts absolute `STATS` snapshots every 5 seconds and atomically sequences stream start/end cards with their updated `STATS` snapshot inside one hub operation.

---

## 🧠 Concurrency, bounded queues, and memory

- **EventBus & Hub:** [`EventBus`](../../twitch-screen-relay/src/twitchscreen/relay/bus/EventBus.scala) gives each consumer a bounded queue so slow diagnostics cannot stall ingestion. [`DeviceHub`](../../twitch-screen-relay/src/twitchscreen/relay/device/DeviceHub.scala) serializes connection state, sequence allocation, and replay rings inside an actor without blocking on slow TCP writers.
- <a id="actor-mailboxes"></a>**Actor mailboxes:** Five Ox actors (`DeviceHub`, `TwitchAuth`, `ChannelStateTracker`, `TwitchRuntimeHealth`, and [`RuntimeSettingsWorker`](../../twitch-screen-relay/src/twitchscreen/relay/settings/RuntimeSettingsWorker.scala)) use a 16-operation mailbox capacity (`ask` exerts backpressure without dropping operations; external network calls run outside actor turns). `DeviceHub.connectedCount` uses an atomic counter.

| Resource | Default or fixed limit | Full-capacity / boundary behavior |
|---|---:|---|
| Internal relay bus subscriber queue | `1,024` events | Drops new offers to that slow subscriber and increments drop counter |
| Relay TCP sessions (incl. handshakes) | `64` sessions | Additional sockets are closed (`connectionsRefused` incremented) |
| Per-device outbound queue | `128` frames | Event gap closes that session; replaceable `STATS` may be dropped |
| Relay actor mailboxes | `16` operations | Calling virtual thread blocks (`ask` backpressure) |
| Non-chat / chat replay rings | `64` / `16` events | Oldest entries evicted per ring |
| Firmware notification queue | `8` cards | Pauses `EVENT` consumption; refuses overflow without advancing `last_seq` |
| Watch RPC (`0x2D` / `0x07`) payload | `4,096` bytes (`240` B/chunk) | Rejects oversized request/response (`413`); `5 s` relay RPC timeout (`503`) |
| Activity / Alert / Log buffers | `500` / `100` / `500` | Bounded RAM rings reset on restart |

---

<a id="reconnects-and-delivery-limits"></a>
## 🔄 Reconnects and delivery limits

The [TSB/3 specification](../../twitch-screen-firmware/docs/PROTOCOL.md) is the authoritative wire contract (fixed-offset little-endian payloads, 8-byte checked header, 256-byte max frame).

```mermaid
sequenceDiagram
  participant ESP as ESP32
  participant Relay as Relay Session & Hub
  ESP->>Relay: TCP connect + HELLO (last_seq, caps, DESK profile)
  Relay->>ESP: WELCOME (latest_seq, caps) [+ DESK sync frames]
  opt Eligible reconnect
    Relay->>ESP: Replay EVENT frames (REPLAY flag set)
  end
  Relay->>ESP: STATS + Weather/CPU + live EVENT
  ESP->>Relay: ACK (accepted sequence) / DEVICE_REPORT
  opt Watch Config over TCP (on-demand)
    Relay->>ESP: 0x2D WATCH_RPC_REQUEST chunk(s) (method, path?query, JSON)
    ESP->>Relay: 0x07 WATCH_RPC_RESPONSE chunk(s) (HTTP status, JSON)
  end
  Note over ESP,Relay: Heartbeats & adaptive card FIFO run independently
```

On cold boot `last_seq = 0` baselines to the relay's current sequence. Reconnecting within the same relay run replays retained events newer than `last_seq`. Sequence tracking reflects **queue admission**, not physical screen presentation. Replay is best-effort in RAM and resets on relay restart or device reboot. Watch configuration RPC (`0x2D`/`0x07`) flows over the same link without affecting `EVENT` sequence numbers or Twitch card ordering.

---

## ⚡ Firmware ownership, NVS & rendering

[`main.cpp`](../../twitch-screen-firmware/src/main.cpp) keeps LVGL rendering, UI transitions, Wi-Fi/TCP state machines, and notification lifecycle callbacks on the main Arduino loop (10 s task watchdog). Network polling (`watch_providers` for Chillmate `/metrics`, Weather, and UAH/USD FX) runs in a dedicated FreeRTOS worker task (`watch_fetch`) synchronized with a mutex so HTTP/TLS I/O never stalls display animations or TCP heartbeats.

- **NVS Config:** [`watch_service.cpp`](../../twitch-screen-firmware/src/watch_service.cpp) persists `WatchConfig` (display mode, theme ID, custom palette, PWM brightness, clock TZ/NTP, weather, Chillmate URL/filter, FX provider, and optional relay override) into ESP32 NVS (`Preferences` namespace `"ts_watch"`, key `"cfg_v1"`, CRC32 checked).
- **Display Port:** [`lv_port.cpp`](../../twitch-screen-firmware/src/lv_port.cpp) uses a static `3,840 B` partial draw buffer (240 × 8 lines × 2 B, swapped RGB565) with synchronous `TFT_eSPI` SPI transfers and LEDC 5 kHz 8-bit PWM dimming on `GPIO 15`.
- **View Ownership:** [`DeskController`](../../twitch-screen-firmware/src/desk_controller.h) selects the active base (`Twitch` when live+override, otherwise `Weather`, `CPU`, or `Generic`/Smartwatch via [`ui_watch.cpp`](../../twitch-screen-firmware/src/ui_watch.cpp) / [`ui_orbit.cpp`](../../twitch-screen-firmware/src/ui_orbit.cpp)). Notification cards in [`ui_notify.cpp`](../../twitch-screen-firmware/src/ui_notify.cpp) cleanly overlay the active base and reveal the updated base upon exit.

---

## 🔐 Management, observability, and persistence

HTTP management requires no login or token; trusted LAN/VPN/firewall isolation is mandatory. Nonempty obsolete `RELAY_HTTP_AUTH_*` settings fail startup. [`BrowserBoundary`](../../twitch-screen-relay/src/twitchscreen/relay/http/BrowserBoundary.scala) enforces allowed `Host`/`Origin`/Fetch Metadata headers and single JSON `Content-Type` headers on mutations. Direct HTTP and exact immediate-proxy HTTPS origins are supported; trusted HTTPS/proxy and mobile acceptance remain pending.

| State | Storage Location | Survives Restart? |
|---|---|---|
| ESP32 Watch Config (`display`, `themes/custom`, `clock`, `weather`, `sensors`, `exchangeRate`, `relay`) | ESP32 NVS (`Preferences` `"ts_watch"`) | **Yes** |
| ESP32 Wi-Fi SSID/Password & default `SERVER_HOST`/`PORT` | Compiled `src/credentials.h` in flash | **Yes** |
| ESP32 card FIFO & replay `last_seq` | ESP32 RAM | No |
| Relay startup settings | HOCON defaults + `RELAY_*` env vars | Via startup env |
| Desired display & Twitch monitoring intent | `RELAY_RUNTIME_STATE_FILE` (`data/runtime-state.json`) | **Yes** |
| Twitch OAuth access/refresh tokens | `RELAY_TWITCH_TOKEN_FILE` (`data/twitch-token.json`) | **Yes** |
| Card replay rings, stream stats, activity, alerts, logs | Relay RAM | No |
| Enclosure geometry & meshes | CAD `parameters.json` + versioned `output/` | **Yes** |

---

## 🔩 Mechanical project & recorded design context

The enclosure is an independent FreeCAD 1.1.3 parametric project ([CAD README](../../twitch-screen-cad-design/README.md)). [`parameters.json`](../../twitch-screen-cad-design/parameters.json) drives 57 dimensions across 4 printable parts (`shell`, `base`, `lcd_retainer`, `face_bezel`). Keep `scripts/` and `TwitchScreen.FCMacro` at their checked-in directory depth so FreeCAD proxy modules (`pod_document`) continue to recompute cleanly.

Architectural context and rationale live in [`docs/decisions/`](../decisions/README.md), [`PROTOCOL.md §1`](../../twitch-screen-firmware/docs/PROTOCOL.md#1-decisions-taken-from-the-design-review), and commit history (`eb00a94` TSB/3, `12a6737`/`fd42e6a` Twitch lifecycle recovery, `390a93f` ordered shutdown). Continue with the [Developer & Local Workflow Guide](../guides/development.md) or return to the [Guidebook](../README.md).
