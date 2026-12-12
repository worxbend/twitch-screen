<div align="center">

<h1>🖥️ Twitch Screen</h1>

<p><strong>A round ESP32 desk smartwatch, indoor sensor hub &amp; Twitch stream dashboard.</strong></p>

<p>
  <img src="https://img.shields.io/badge/ESP32-LVGL_9-00979C?style=flat-square" alt="ESP32 LVGL 9">
  <img src="https://img.shields.io/badge/Relay-Scala_3_%2F_Ox-DC322F?style=flat-square" alt="Scala 3 and Ox">
  <img src="https://img.shields.io/badge/CLI-Python_3.12+-3776AB?style=flat-square" alt="Python 3.12+">
  <img src="https://img.shields.io/badge/API-AIP--136_%2B_TSB%2F3-6E40C9?style=flat-square" alt="AIP-136 and TSB/3">
  <img src="https://img.shields.io/badge/License-MIT_%7C_CC--BY--4.0_%7C_CERN--OHL--P--2.0-2EA043?style=flat-square" alt="MIT, CC BY 4.0, CERN OHL P 2.0">
</p>

<p>
  <a href="docs/README.md">📚 Guidebook</a> ·
  <a href="docs/guides/device-use.md">📱 User Guide</a> ·
  <a href="docs/guides/standalone-generic.md">⌚ Watch &amp; Sensors</a> ·
  <a href="twitch-screen-ctl/README.md">🎛️ Control CLI</a> ·
  <a href="docs/guides/development.md">🧑‍💻 Developer Docs</a> ·
  <a href="docs/reference/architecture.md">🏗️ Architecture</a> ·
  <a href="docs/guides/device-build.md">🛠️ Build a Device</a> ·
  <a href="CONTRIBUTING.md">💜 Contribute</a>
</p>

<table>
  <tr>
    <td align="center"><img src="twitch-screen-cad-design/output/preview/01_front_hero.png" alt="Front CAD render of the round 240x240 display pod enclosure" width="380"></td>
    <td align="center"><img src="twitch-screen-cad-design/output/preview/06_exploded.png" alt="Exploded CAD render showing enclosure parts, GC9A01 LCD, and ESP32" width="380"></td>
  </tr>
</table>

<p><em>Nominal CAD enclosure renders; physical print fit and GC9A01 LCD pixels are verified separately on target hardware.</em></p>

</div>

**Twitch Screen** turns an ESP32 DevKit V1 and a **240 × 240 round Waveshare GC9A01 LCD** into a customizable desk companion. Run it **standalone over Wi-Fi** as a pure-vector smartwatch with live sensors, weather, and exchange rates — or pair it with the **Scala relay** for real-time Twitch stats, event cards, Linux desktop telemetry, and centralized control.

---

## ✨ Highlights

- **Pure-Vector Smartwatch & On-Device AIP-136 Config Server** — Renders four crisp LVGL circular faces (`clock`, `weather`, `sensors`, `combined`) with 6 built-in themes (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`) plus an NVS-persisted `custom` theme, LEDC PWM brightness (`5–100%` on `GPIO 15`), and optional auto-rotation — zero photo downloads or JPEG framebuffers.
- **Dynamic LAN & Web Telemetry** — Polls a LAN **Chillmate Prometheus `/metrics`** hub (`mijia_temperature_celsius`, `mijia_humidity_percent`, battery, RSSI, reading age), outdoor weather (`open_meteo`, `openweathermap`, `weatherapi`, or relay-pushed `relay`), and **UAH/USD exchange rates** (`monobank`, `nbu`, `privatbank`), all configurable at runtime on HTTP `:80` or over the relay TCP link (`0x2D`/`0x07`).
- **Live Twitch Dashboard & Notification FIFO** — Displays live viewer counts, uptime, follower/subscriber/message totals, a 100 msg/min chat-activity edge ring, and an 8-card FIFO notification queue with adaptive chat pacing across `disabled`, `simulated`, and `live` ingestion modes.
- **Unified Control CLI (`twitch-screen-ctl`) & Private Admin Panel** — Pure-stdlib Python 3.12+ CLI supporting **direct LAN HTTP (`--device`, no relay needed)**, **relay TCP proxy (`--relay`)**, and declarative TOML/JSON profiles, paired with the relay's live SSE Admin Panel at `/` featuring a **Watch & Theme (TCP)** editor.

---

## 📊 Capability & Verification Matrix

| Capability | Current Scope |
|---|---|
| **Smartwatch vector UI (`clock`, `weather`, `sensors`, `combined`) & themes** | Implemented in firmware; host LVGL/provider tests pass & `esp32dev` compiles cleanly; physical LCD pixel inspection stays separate |
| **On-device AIP-136 HTTP (`:80`), NVS & `0x2D`/`0x07` TCP RPC proxy** | Resource API (`display`, `clock`, `weather`, `sensors`, `exchangeRate`, `relay`, `themes`) & `:apply`/`:refresh`/`:reset` pass host, relay MUnit & native suites |
| **Unified control CLI (`twitch-screen-ctl`) & TOML/JSON profiles** | Pure-stdlib Python CLI tested against mock dual-target HTTP transport for both direct LAN (`--device`) and relay (`--relay`) workflows |
| **Generic notifications & classic TCP delivery** | Production path for manual cards & replay; relay admission does not certify visible LCD pixels |
| **Twitch live/simulated/disabled ingestion, dashboard & event cards** | Production Helix/IRC/EventSub pipeline & deterministic simulator; live provider acceptance requires user credentials |
| **Credential-free private HTTP boundary** | Enforces trusted LAN/VPN/loopback isolation + Host/Origin/Fetch Metadata checks; obsolete `RELAY_HTTP_AUTH_*` settings fail startup |
| **DESK/1 contract, controller & delivery owner** | Actual internal-gated hub/session and default relay/native application negotiation installed; default ESP32 enables DESK after widget/lifecycle init and boot identity; LCD checks remain separate |
| **Clock/display/weather/CPU HTTP APIs** | Mounted calibrated ingress and durable desired display intent; no DESK/LCD application guarantee |
| **Scheduled clock-discontinuity recovery & source ownership** | Installed bounded cancellation/join/retry and source-fenced webhook/alerts; complete provider/suspend/writer acceptance remains pending |
| **Runtime channel switching** | Canonical monitoring API (`GET`/`PATCH /api/v1/twitch/monitoring`) and async source application installed; real-provider acceptance remains pending |
| **Reported admin queues, Admin Panel (`/`) & Watch (TCP) card** | Mounted canonical snapshot/SSE, Watch RPC proxy, and bundled panel; broader race/browser/physical acceptance remains pending |
| **Linux companion (`twitch-screen-client`)** | Installed measured-CPU/card HTTP pairing and private synthetic-bus recovery pass; supported desktop/service/LCD acceptance pending |
| **Built-in backend weather** | Optional relay-owned Open-Meteo collector & TCP weather widget delivery; see [weather guide](docs/guides/weather.md) |
| **Telemetry gauges (Weather / CPU) & Orbital Breathing** | Software-tested LVGL adapters and base selection; physical LCD appearance remains a separate check |
| **Static product site & parametric CAD enclosure** | Deterministic site build/browser-tested (publication not authorized); nominal FreeCAD design validated (print fit requires physical validation) |

---

## First success without Twitch

### Option A: Start the Relay with Docker Compose

Requires Docker Engine with Compose v2 and Python 3. From the repository root:

```sh
cd twitch-screen-relay
python3 tools/compose.py --env-file .env.example up --build -d
curl --fail http://127.0.0.1:8080/api/v1/health
curl --fail -H 'Content-Type: application/json' \
  -d '{"type":"info","title":"Desk check","body":"Generic notification","ttlMs":8000}' \
  http://127.0.0.1:8080/api/v1/notifications
```

Defaults use `disabled` Twitch ingestion, no channel, hidden chat cards, and loopback-only ports. Open the private **Admin Panel** at **`http://127.0.0.1:8080/`** or **Swagger UI** at **`http://127.0.0.1:8080/docs`**. Stop only this stack with `python3 tools/compose.py stop` (preserving its token volume).

> [!IMPORTANT]
> **Trusted Network Boundary:** Management has no application password — anyone reaching HTTP can inspect or control the relay. Obsolete `RELAY_HTTP_AUTH_*` settings fail startup. Keep HTTP (`8080`) and plain TCP (`8099`) on a trusted LAN, VPN, or SSH tunnel. Explicit LAN & private Caddy HTTPS setup lives in the [relay guide](docs/guides/relay-setup.md) (local certificate-verified HTTPS passes container smoke tests; real mobile CA trust remains pending).

### Option B: Run the Relay Natively in Simulated Mode

With **JDK 25** available on `PATH`:

```sh
cd twitch-screen-relay
RELAY_TWITCH_MODE=simulated ./mill --no-server run
```

See the [first simulated stream tutorial](docs/guides/first-simulated-stream.md) for a step-by-step tour. Native listeners bind loopback by default; set `RELAY_DEVICE_HOST=0.0.0.0` (on a firewalled trusted LAN) when attaching a physical ESP32.

### Option C: Configure Your ESP32 Watch Directly or Through the Relay

[`twitch-screen-ctl`](twitch-screen-ctl/README.md) runs on pure Python 3.12+ standard library with zero external packages:

```sh
# Direct over LAN (no relay server needed)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch display --mode combined --theme emerald --brightness 85 --apply

PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch sensors --enable --url http://chillmate.local/metrics --refresh 30

# Or via relay TCP link + configure Twitch channel & dashboard from one TOML profile
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile apply twitch-screen-ctl/examples/desk-profile.example.toml
```

### Option D: Prebuilt Linux Release Artifacts (Relay JAR, Docker Bundle & Standalone CLI)

Tagged (`v*`) and manual [Release workflow](.github/workflows/release.yml) runs publish ready-to-run Linux assets on GitHub Releases (`SHA256SUMS.txt` verified):

- **`twitch-screen-bundle-<ver>-linux-amd64.tar.gz`** — All-in-one Linux bundle with pre-saved Docker image tar, standalone JAR, Compose files, `.env.example`, `start-docker.sh`, `start-jar.sh`, and Linux `twitch-screen-ctl` binary.
- **`twitch-screen-relay-docker-<ver>-linux-amd64.tar.gz`** & **`twitch-screen-relay-<ver>.jar`** — Offline Docker tar or Java 25 executable relay JAR (`java -jar twitch-screen-relay-<ver>.jar`).
- **`twitch-screen-ctl-<ver>-linux`** & **`.tar.gz`** — Linux-only pure-stdlib executable zipapp CLI (`python3` 3.12+).

```sh
tar -xzf twitch-screen-bundle-<ver>-linux-amd64.tar.gz
cd twitch-screen-<ver>
./start-docker.sh          # loads prebuilt Docker image and starts Compose on loopback
# or: RELAY_TWITCH_MODE=simulated ./start-jar.sh
./bin/twitch-screen-ctl --help
```

---

## 🗂️ Repository & Component Map

| Directory | Component | Documentation |
|---|---|---|
| [`twitch-screen-firmware/`](twitch-screen-firmware/README.md) | ESP32 / Arduino / LVGL 9 smartwatch UI, AIP-136 `:80` server, NVS, TSB/3 & Watch RPC | [Firmware README](twitch-screen-firmware/README.md) |
| [`twitch-screen-relay/`](twitch-screen-relay/README.md) | Scala 3 / Mill / Ox / Tapir backend, Twitch IRC/EventSub/Helix, Watch TCP proxy & Admin Panel | [Relay README](twitch-screen-relay/README.md) |
| [`twitch-screen-ctl/`](twitch-screen-ctl/README.md) | Dual-target Python 3.12+ CLI (`--device` LAN or `--relay` TCP) & declarative profiles | [CLI README](twitch-screen-ctl/README.md) |
| [`twitch-screen-client/`](twitch-screen-client/README.md) | Linux desktop D-Bus notification & `/proc` CPU/RAM companion daemon | [Companion README](twitch-screen-client/README.md) |
| [`twitch-screen-cad-design/`](twitch-screen-cad-design/README.md) | Parametric FreeCAD enclosure, STL/3MF meshes, Blender renders & geometry validation | [CAD README](twitch-screen-cad-design/README.md) |
| [`site/`](site/README.md) | Deterministic static landing page & headless Chromium verifier | [Site README](site/README.md) |
| [`docs/`](docs/README.md) | Full User Guide, Developer Docs, Architecture, Watch/HTTP APIs & ADRs | [Guidebook Index](docs/README.md) |
| [`protocol/`](protocol/) & [`tools/`](tools/) | Normative `DESK/1` offset tables, golden-vector & contract checkers, CI smoke harnesses | [Developer Guide](docs/guides/development.md) |

---

## 🧪 Workbenches & Quality Gates

- **Relay:** `cd twitch-screen-relay && ./mill --no-server -j 1 test.testForked` and `./mill mill.scalalib.scalafmt/checkFormatAll`
- **Firmware:** `cd twitch-screen-firmware` then sequentially run `../.venv-pio/bin/pio test -e native`, `native-sanitized`, `native-lvgl`, `native-lvgl-base`, `native-generic`, and `pio run -e esp32dev`
- **Control CLI:** `PYTHONPATH=twitch-screen-ctl/src python3 -m unittest discover -s twitch-screen-ctl/tests -v`
- **Companion:** isolated `.venv` in `twitch-screen-client/`, `PYTHONPATH=src .venv/bin/python -m unittest discover -s tests -v` (requires `dbus-daemon`)
- **CAD & Site:** CAD validation scripts under `twitch-screen-cad-design/`, site tests via `python3 -m unittest discover -s site/tests -v`
- **Shared Contracts & Tooling:** `python3 tools/check_protocol_vectors.py`, `python3 tools/check_desk_contract.py`, `python3 -m unittest discover -s tools/tests -v`

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) is the source of truth for automated gates. Local software tests do not replace physical GC9A01 LCD inspection, 3D-printed fit checks, or live Twitch account verification — see [End-to-end preflight](docs/guides/end-to-end-testing.md) and [Developer Guide](docs/guides/development.md).

---

## 📜 Licensing & Notices

Original software is licensed under MIT, original documentation and illustrations under CC BY 4.0, and original hardware designs under CERN-OHL-P-2.0 — see [LICENSE.md](LICENSE.md). Third-party artwork, fonts, reference imagery, and dependency rights remain separate prerequisites before binary/product distribution.

Independent open-source DIY project, not affiliated with Twitch.
