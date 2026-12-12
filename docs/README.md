<div align="center">
<h1>📖 The Twitch Screen Guidebook</h1>
<p><strong>From first local simulation to a customized ESP32 smartwatch &amp; Twitch desk dashboard. ✨</strong><br>
Everything you need to configure, run locally, wire, flash, extend, and contribute.</p>
<p><a href="../README.md">🏠 Project Overview</a> · <a href="guides/first-simulated-stream.md">🚀 First Run</a> · <a href="guides/device-use.md">📱 User Guide</a> · <a href="guides/development.md">🧑‍💻 Developer Docs</a> · <a href="guides/troubleshooting.md">🧯 Troubleshooting</a></p>
</div>

> [!NOTE]
> **Current scope:** The pure-vector Smartwatch UI (`clock`, `weather`, `sensors`, `combined`), themes, on-device AIP-136 HTTP (`:80`) & Watch TCP RPC (`0x2D`/`0x07`), Chillmate `/metrics`, `twitch-screen-ctl` CLI, DESK/1 relay negotiation, runtime monitoring, and Admin Panel (`/`) are implemented in source. Legacy Basic/Bearer management auth is removed; see [migration](guides/migration.md) and [implementation status](implementation-status.md) for verified layers vs pending hardware gates.

Twitch Screen combines a programmable **ESP32 smartwatch & sensor display** (which works completely standalone over Wi-Fi) with an optional **Scala relay server** for Twitch dashboards, notification cards, desktop telemetry, and centralized control.

---

## 🧭 Choose your starting point

| Your goal | Recommended path |
|---|---|
| **Try the software without hardware** | [First simulated stream](guides/first-simulated-stream.md) → [Relay setup](guides/relay-setup.md) → Open `http://127.0.0.1:8080/` |
| **Use ESP32 standalone (Watch, Weather, Chillmate Sensors, FX)** | [Firmware setup](guides/firmware-setup.md) → [Standalone Smartwatch & Config Server](guides/standalone-generic.md) → [Control CLI](../twitch-screen-ctl/README.md) |
| **Use full Twitch + Watch + Notifications setup** | [Parts & assembly](guides/device-build.md) → [Relay setup](guides/relay-setup.md) → [Firmware setup](guides/firmware-setup.md) → [Twitch app setup](guides/twitch-app-setup.md) → [Everyday user guide](guides/device-use.md) |
| **Develop, run everything locally, or contribute** | [Developer guide](guides/development.md) → [Architecture & code structure](reference/architecture.md) → [API references](reference/watch-api.md) → [Contribution guide](../CONTRIBUTING.md) |

---

## 🛠️ Complete Hardware + Software Journey

| Step | Guide | Checkpoint before moving on |
|---|---|---|
| **1 · Meet the software** 🧪 | [First simulated stream](guides/first-simulated-stream.md) | Relay health responds; simulated stats and Admin Panel load on loopback |
| **2 · Gather and measure** 📏 | [Device build](guides/device-build.md) | Your actual ESP32, GC9A01 LCD, cable loom, and screws match your measurements |
| **3 · Wire on the bench** 🔌 | [Wiring and assembly](guides/device-build.md) | Unpowered connections match the firmware pin map (incl. PWM backlight on `GPIO 15`) |
| **4 · Host the relay** 🖥️ | [Relay setup](guides/relay-setup.md) | Private HTTP/panel on `8080` and TCP `8099` are reachable on your trusted LAN |
| **5 · Flash & configure watch** ⚡ | [Firmware setup](guides/firmware-setup.md) | Board joins 2.4 GHz Wi-Fi, serves AIP-136 HTTP `:80`, and connects to the relay |
| **6 · Print and close up** 🖨️ | [Printing and assembly](guides/device-build.md) | Fit, cable loop, and USB clearance pass a physical check |
| **7 · Connect Twitch & sensors** 🟣 | [Twitch app setup](guides/twitch-app-setup.md) & [Watch guide](guides/standalone-generic.md) | Broadcaster consent succeeds; Chillmate/Weather/FX providers return live readings |
| **8 · Customize & automate** 🎛️ | [Everyday user guide](guides/device-use.md) & [`twitch-screen-ctl`](../twitch-screen-ctl/README.md) | Faces, custom themes, brightness, profiles, and Twitch override behave as desired |

Test electronics on the bench before closing the 3D-printed shell. Nominal CAD renders cannot confirm your specific clone board tolerances.

---

## 👤 User Documentation (`docs/guides/`)

| Guide | What it covers |
|---|---|
| [Everyday User Guide](guides/device-use.md) | Watch faces, themes, brightness, Chillmate sensors, Twitch live/offline states, notification FIFO, Admin Panel, and CLI control |
| [Standalone Smartwatch & Config Server](guides/standalone-generic.md) | Pure-vector `clock`/`weather`/`sensors`/`combined` faces, built-in & `custom` themes, Chillmate Prometheus `/metrics`, Open-Meteo/OWM/WeatherAPI, Monobank/NBU/PrivatBank FX, AIP-136 & `twitch-screen-ctl` |
| [Unified Control CLI (`twitch-screen-ctl`)](../twitch-screen-ctl/README.md) | Direct LAN (`--device`) vs Relay TCP (`--relay`) modes, full command reference, and declarative TOML/JSON profiles |
| [First Simulated Stream](guides/first-simulated-stream.md) | Beginner walkthrough using only your computer with no ESP32 or Twitch account |
| [Configure and Run the Relay](guides/relay-setup.md) | Local native (`./mill`) and Docker Compose startup, LAN/VPN firewall boundaries, private HTTPS Caddy proxy, storage, and Admin Panel |
| [Configure and Flash Firmware](guides/firmware-setup.md) | Isolated PlatformIO setup, `credentials.h`, host test suites, USB upload, serial monitor diagnostics, and NVS updates |
| [Connect Your Twitch Channel](guides/twitch-app-setup.md) | Developer Console app registration, OAuth redirect URL, scopes, SSH/HTTPS consent, and WebSocket vs Webhook EventSub |
| [Relay Weather & Weather Widget](guides/weather.md) | Relay-side Open-Meteo polling (`RELAY_WEATHER_*`), DESK Weather gauge vs ESP32 on-device weather providers, freshness & attribution |
| [Round Dashboard Widgets](guides/widgets.md) | Smartwatch vector faces, DESK Weather & CPU gauges, orbital states, and RGB565 host framebuffer capture |
| [Build the Hardware & Enclosure](guides/device-build.md) | Electronics BOM, GPIO wiring (including GPIO 15 PWM backlight), caliper checklist, slicer settings, and enclosure assembly |
| [Troubleshooting](guides/troubleshooting.md) | Symptom → diagnostic check → resolution across USB, LCD wiring, Wi-Fi/TCP, Watch `:80` API, Chillmate `/metrics`, SNTP/TLS, and Twitch |
| [Migration & Compatibility](guides/migration.md) | Upgrading past Basic/Bearer auth removal, tightened 30 s card hold limits, and legacy photo-based Generic replacement |

---

## 🧑‍💻 Developer Documentation & API Reference

| Document | Use it when… |
|---|---|
| [Developer Guide & Local Workflows](guides/development.md) | Running every service/CLI/site locally, running test suites & linters, and checking CI quality gates |
| [Architecture & Code Structure](reference/architecture.md) | Understanding end-to-end event/control flows, thread/actor ownership, NVS/RAM persistence, and the full codebase directory/file map |
| [Watch AIP-136 & TCP Proxy API](reference/watch-api.md) | Integrating with ESP32 `/v1/*` HTTP endpoints or relay `/api/v1/devices/{connection}/watch/...` RPC routes, schemas, `?updateMask`, and custom actions |
| [Relay HTTP API](reference/http-api.md) | Calling relay `/api/v1/*` endpoints (notifications, display, Twitch monitoring, CPU/weather ingress, admin snapshot/SSE) and boundary rules |
| [Relay Configuration Reference](reference/relay-configuration.md) | Looking up exact `RELAY_*` environment variables, HOCON keys, validation ranges, and OpenTelemetry flags |
| [DESK/1 System Contract](reference/desk-contract.md) | Reviewing canonical `DESK/1` state semantics, calibration, and epoch/deadline invariants |
| [TSB/3 Wire Protocol](../twitch-screen-firmware/docs/PROTOCOL.md) | Inspecting binary frame offsets, `DESK/1` extensions, and additive `0x2D`/`0x07` Watch RPC framing |
| [End-to-End Testing & Preflight](guides/end-to-end-testing.md) | Running repository-level safety preflights and understanding physical/live acceptance criteria |
| [Implementation Status](implementation-status.md) | Checking verified software layers vs pending hardware/provider/release gates |
| [Architecture Decision Records](decisions/README.md) | Reviewing recorded architectural trade-offs |
| [Maintaining Documentation](maintaining-documentation.md) | Following source-checking, link hygiene, and writing conventions for docs PRs |

---

## 🛠️ Component Workbenches

* [**Firmware (`twitch-screen-firmware/`)**](../twitch-screen-firmware/README.md) — ESP32 / Arduino / LVGL 9 / PlatformIO
* [**Relay (`twitch-screen-relay/`)**](../twitch-screen-relay/README.md) — Scala 3 / Mill / Ox / Tapir / Netty / Twitch4J
* [**Control CLI (`twitch-screen-ctl/`)**](../twitch-screen-ctl/README.md) — Pure-stdlib Python 3.12+ CLI & TOML/JSON profiles
* [**Linux Companion (`twitch-screen-client/`)**](../twitch-screen-client/README.md) — D-Bus notifications & host CPU/RAM uploader
* [**CAD Enclosure (`twitch-screen-cad-design/`)**](../twitch-screen-cad-design/README.md) — FreeCAD 1.1.3 & Blender 5.2 parametric enclosure
* [**Product Site (`site/`)**](../site/README.md) — Deterministic static site & Playwright browser verifier

---

## 🧾 About this documentation

The guides document the checked-in source implementation; current code and configuration files win over older historical notes. Documentation defaults and wire specifications are kept synchronized with `tools/tests/` automated contract checks. Review dates: Twitch OAuth & LAN boundary reviewed **2026-09-25**; Smartwatch AIP-136 UI, Watch TCP RPC, Chillmate `/metrics`, FX providers, and `twitch-screen-ctl` added **2026-12-12**.
