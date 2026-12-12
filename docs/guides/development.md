# 🧑‍💻 Developer Guide & Local Workflows

> Nonempty `RELAY_HTTP_AUTH_*` settings fail startup; Authorization confers no privilege. Trusted-network isolation is mandatory. Smartwatch vector UI (`clock`, `weather`, `sensors`, `combined`), AIP-136 HTTP (`:80`) & TCP (`0x2D`/`0x07`) config API, `twitch-screen-ctl` CLI, DESK/1 delivery, runtime monitoring, and Admin snapshot/SSE/panel are implemented in source. Software tests do not establish physical LCD, live-provider, or complete product acceptance. See [migration](migration.md) and [implementation status](../implementation-status.md).

Each component has its own build directory — there is no monolithic root build. Use the subproject tools to run applications locally, build, and test; use root Python scripts to check shared `TSB/3` and `DESK/1` contracts.

For architecture and full file trees, see [Architecture & Code Structure](../reference/architecture.md).

---

## 📋 Prerequisites & Checkout

```sh
git clone https://github.com/worxbend/twitch-screen.git
cd twitch-screen
```

| Component | Required Tools | Version Source |
|---|---|---|
| **Relay** (`twitch-screen-relay/`) | JDK 25 on `PATH`, bundled `./mill`, Node.js (panel JS tests) | [`build.mill`](../../twitch-screen-relay/build.mill): Mill 1.1.9, Temurin JDK 25, Scala 3.9.0 |
| **Firmware** (`twitch-screen-firmware/`) | Python 3, PlatformIO `6.1.18`, host `g++`/`clang++` | [`platformio.ini`](../../twitch-screen-firmware/platformio.ini) pins platform & libraries (LVGL 9.6.0, TFT_eSPI 2.5.43) |
| **Control CLI** (`twitch-screen-ctl/`) | Python 3.12+ standard library only | [`pyproject.toml`](../../twitch-screen-ctl/pyproject.toml) |
| **Linux Companion** (`twitch-screen-client/`) | Python 3.12+, `dbus-daemon`, hash-locked `.venv` | [`requirements.lock`](../../twitch-screen-client/requirements.lock) (`dbus-fast`, `httpx`) |
| **Static Site** (`site/`) | Python 3.12+ (optional Chromium lock for browser checks) | [`requirements-browser.lock`](../../site/requirements-browser.lock) |
| **CAD** (`twitch-screen-cad-design/`) | FreeCAD 1.1.3, Blender 5.2, `uv` (optional — `output/` is prebuilt) | [`CAD README`](../../twitch-screen-cad-design/README.md) |
| **Container / Root checks** | Docker Engine + Compose v2, Python 3 stdlib | [`compose.yaml`](../../twitch-screen-relay/compose.yaml), [`tools/`](../../tools) |

Install JDK 25 via [Adoptium](https://adoptium.net/installation) (`java -version` should report 25), and set up an isolated PlatformIO venv from the repo root:

```sh
python3 -m venv .venv-pio
.venv-pio/bin/python -m pip install platformio==6.1.18
```

---

## ▶️ Running Every Application Locally

### 1. Run the Relay (`twitch-screen-relay/`)

**Option A — Native Simulated Mode (fastest for UI/API hacking):**
```sh
cd twitch-screen-relay
RELAY_TWITCH_MODE=simulated ./mill --no-server run
```
* Binds HTTP management/Admin Panel on `http://127.0.0.1:8080` (`/` for Admin Panel, `/docs` for Swagger UI) and `TSB/3` TCP on `127.0.0.1:8099`.
* To let a physical ESP32 on your LAN connect to a local dev relay:
  ```sh
  RELAY_DEVICE_HOST=0.0.0.0 RELAY_TWITCH_MODE=simulated ./mill --no-server run
  ```

**Option B — Docker Compose (reproducible container stack):**
```sh
cd twitch-screen-relay
python3 tools/compose.py --env-file .env.example up --build -d
python3 tools/compose.py --env-file .env.example logs --follow relay
```
Stop without deleting persistent state (`relay-data` volume): `python3 tools/compose.py --env-file .env.example stop`.

### 2. Build & Flash the Firmware (`twitch-screen-firmware/`)

Create `src/credentials.h` only if missing (never overwrite an existing private header):
```sh
cd twitch-screen-firmware
test -f src/credentials.h || cp src/credentials.example.h src/credentials.h
```
Edit `src/credentials.h` with your 2.4 GHz Wi-Fi SSID/password and your relay LAN IP (`SERVER_HOST` / `8099`), then flash & monitor (run PlatformIO commands sequentially):
```sh
../.venv-pio/bin/pio run -e esp32dev
../.venv-pio/bin/pio run -e esp32dev -t upload
../.venv-pio/bin/pio device monitor --baud 115200
```
Once booted on Wi-Fi, the serial log prints the device's IP address and `[watch] http server started on port 80` (direct AIP-136 API).

### 3. Run the Unified Control CLI (`twitch-screen-ctl/`)

Zero pip installs needed — uses pure Python 3.12+ stdlib from repo root:
```sh
# Directly configure the ESP32 over LAN (no relay required)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> watch status
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch display --mode combined --theme solar --brightness 85 --apply
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch sensors --enable --url http://chillmate.local/metrics

# Or configure BOTH relay Twitch/dashboard and ESP32 watch over TCP via --relay
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  devices list
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile apply twitch-screen-ctl/examples/desk-profile.example.toml
```

### 4. Run the Linux Companion (`twitch-screen-client/`)

```sh
cd twitch-screen-client
python3.12 -m venv .venv
.venv/bin/python -m pip install --require-hashes -r requirements.lock -r requirements-build.lock
.venv/bin/python -m hatchling build -t wheel
.venv/bin/python -m pip install --no-deps dist/twitch_screen_client-0.1.0-py3-none-any.whl
.venv/bin/twitch-screen-client check-config --config config.example.toml
```
See the [Companion README](../../twitch-screen-client/README.md) for foreground execution (`run`), privacy defaults, and XDG configuration paths.

### 5. Preview the Product Site (`site/`)

```sh
python3 site/tools/build.py --base-path /twitch-screen/ --canonical https://worxbend.github.io/twitch-screen/
python3 site/tools/preview.py --base-path /twitch-screen/ --port 8000
```
Open `http://127.0.0.1:8000/twitch-screen/`.

---

## 🗂️ Codebase Structure at a Glance

See [Architecture & Code Structure Overview](../reference/architecture.md#code-structure-overview) for detailed per-file breakdowns:
- **`twitch-screen-firmware/src/`**: `watch_config.*`, `watch_json.h`, `watch_providers.*`, `watch_api.*`, `watch_tcp.*`, `watch_service.*` (AIP-136 HTTP `:80`, NVS, Watch RPC, Chillmate/Weather/FX fetchers); `ui_watch.*`, `ui_base.*`, `ui_idle.*`, `ui_notify.*`, `lv_port.*` (LVGL UI + LEDC PWM GPIO 15); `link_client.*`, `desk_*.h` (TSB/3 + DESK/1).
- **`twitch-screen-relay/src/twitchscreen/relay/`**: `WatchConfigApi.scala`, `WatchRpcSession.scala`, `WatchRpcCodec.scala` (Watch TCP proxy); `DeviceHub.scala`, `DeviceSession.scala`, `AdminPanelApi.scala`, `DisplayApi.scala`, `MonitoringApi.scala`; `resources/admin/panel.{html,css,js}` (Admin Panel + Watch card).
- **`twitch-screen-ctl/src/twitch_screen_ctl/`**: `cli.py`, `client.py`, `transport.py`, `profile.py` (pure-stdlib dual-target CLI).
- **`twitch-screen-client/src/twitch_screen_client/`**: `capture.py`, `metrics.py`, `runtime.py`, `delivery.py`, `clock.py`.

---

## 🧪 Choose the check that proves the change

| Change | First checks | Additional evidence when relevant |
|---|---|---|
| Relay logic, HTTP API, or Watch TCP proxy | Relevant MUnit suite (`WatchConfigTcpSuite`, `ApiSuite`, etc.), `./mill compile`, Scalafmt | `./mill --no-server -j 1 test.testForked`; panel JS Node tests; simulated/live runtime check |
| Smartwatch UI, Chillmate/Weather/FX parsers, AIP-136 API | `pio test -e native-generic`, `native`, `native-sanitized`, `pio run -e esp32dev` | Visual LCD inspection on physical GC9A01 hardware |
| `TSB/3` / `DESK/1` bytes or semantics | `tools/check_protocol_vectors.py`, `tools/check_desk_contract.py`, both protocol suites | `native-runtime-peer` pairing & real-socket relay tests |
| `twitch-screen-ctl` CLI or profiles | `python3 -m unittest discover -s twitch-screen-ctl/tests -v` | Live `--device` and `--relay` dry/smoke run against local relay/board |
| Dependency or container change | `tools/audit_relay_dependencies.py`, relay tests, Docker build & `smoke_container.py` | Sustained memory sizing beyond 512 MiB default |
| Enclosure geometry or parameters | FreeCAD export + `verify_exports.py` + `verify_assembly` + `verify_walls` | Inspect Blender previews and caliper physical test prints |
| Documentation | Relative links, `#anchors`, `python3 -m unittest discover -s tools/tests -v` | Run demonstrated commands locally |

Run PlatformIO commands sequentially because they share package and build state.

---

## 🛰️ Relay Developer Commands

Run inside `twitch-screen-relay/`:

| Command | Purpose |
|---|---|
| `./mill compile` | Compile Scala sources with `-Werror`, `-Wunused:all`, `-Wvalue-discard`, `-Wnonunit-statement` |
| `./mill --no-server -j 1 test.testForked` | Fresh full serialized MUnit suite (includes real-socket and Watch TCP RPC suites) |
| `./mill test.testOnly twitchscreen.relay.device.WatchConfigTcpSuite` | Run one focused test suite |
| `./mill mill.scalalib.scalafmt/checkFormatAll` | Verify Scalafmt formatting without modifying files |
| `./mill mill.scalalib.scalafmt/` | Auto-format Scala sources |
| `./mill assembly` | Build standalone JAR at `out/assembly.dest/out.jar` |
| `./mill show resolvedRunMvnDeps` | Print resolved runtime dependency coordinates |

Also run the Admin Panel browser-module Node tests from the repository root:
```sh
node --test twitch-screen-relay/tools/tests/panel_authority.cjs
node twitch-screen-relay/tools/tests/panel_epoch.cjs
```

Focused relay suites cover: `Tsb3GoldenVectorSuite`, `FrameReaderSuite`, `ProtocolBoundarySuite`, `WatchRpcCodecSuite`, `WatchConfigTcpSuite`, `DeviceLinkSuite`, `DeviceBackpressureSuite`, `LifecycleOrderingSuite`, `ApplicationShutdownSuite`, `ManagementAuthSuite`, `ManagementRoutesSuite`, `TwitchRecoverySuite`, `EventSubWebhookSuite`, and `ConfigSuite`. New endpoint groups implement `ServerEndpoints` and register in [`Apis.scala`](../../twitch-screen-relay/src/twitchscreen/relay/Apis.scala).

---

## ⚡ Firmware Commands

Run inside `twitch-screen-firmware/` using the root `.venv-pio`:

| Command | Purpose |
|---|---|
| `../.venv-pio/bin/pio test -e native` | Host tests: codec, wire framing, session, queue, presentation, and parser fuzzing |
| `../.venv-pio/bin/pio test -e native -f test_link_session` | Focused single test suite |
| `../.venv-pio/bin/pio test -e native-sanitized` | Host suites under ASan + UBSan (Linux CI gate) |
| `../.venv-pio/bin/pio test -e native-lvgl` | Real LVGL 9 memory-display lifecycle & orbital UI under sanitizers (not physical pixels) |
| `../.venv-pio/bin/pio test -e native-lvgl-base` | Real LVGL base selection, notification coverage, Weather & CPU gauges |
| `../.venv-pio/bin/pio test -e native-generic` | Smartwatch vector faces (`clock`/`weather`/`sensors`/`combined`), 7 themes, AIP-136 router (`test_watch_api`), Chillmate Prometheus & Weather/FX parsers (`test_watch_providers`), and LVGL watch rendering (`test_watch_view`) |
| `../.venv-pio/bin/pio test -e native-runtime-peer --without-testing` | Build native Linux application peer binary for end-to-end TCP/SSE harnesses |
| `../.venv-pio/bin/pio run -e esp32dev` | Cross-compile the ESP32 firmware (`huge_app.csv`, `-Wall -Wextra -Werror`) |
| `../.venv-pio/bin/pio run -e esp32dev -t upload` | Flash a connected ESP32 over USB |
| `../.venv-pio/bin/pio device monitor --baud 115200` | Open 115200-baud serial monitor |

`tools/build_version.py` and `tools/sanitizers.py` are PlatformIO build hooks invoked by `platformio.ini`, not standalone CLI scripts.

---

## 🎛️ CLI (`twitch-screen-ctl`) & Shared Contract Commands

From the repository root:

```sh
# Control CLI unit tests
PYTHONPATH=twitch-screen-ctl/src python3 -m unittest discover -s twitch-screen-ctl/tests -v

# Shared protocol & DESK/1 contract checks
python3 tools/check_protocol_vectors.py
python3 tools/check_desk_contract.py

# Root documentation, CI, and tooling tests
python3 -m unittest discover -s tools/tests -v

# Relay runtime dependency OSV audit
python3 tools/audit_relay_dependencies.py

# Site unit tests
python3 -m unittest discover -s site/tests -v
```

To regenerate `vectors.h` after an approved `PROTOCOL.md` vector change (from `twitch-screen-firmware/`):
```sh
python3 test/test_proto_codec/gen_vectors.py docs/PROTOCOL.md test/test_proto_codec/vectors.h
```

---

<a id="container-checks"></a>
## 🐳 Container Checks

From the repository root with Docker running:

```sh
docker build --check twitch-screen-relay
docker build -t twitch-screen-relay:review twitch-screen-relay
python3 tools/smoke_container.py twitch-screen-relay:review
```

For Compose development from `twitch-screen-relay/`: `python3 tools/compose.py --env-file .env.example up --build -d`.

---

## 🔩 CAD & Generated Assets

Regenerate CAD deliverables from `twitch-screen-cad-design/` only when modifying `parameters.json` or geometry scripts:

```sh
flatpak run --env=QT_QPA_PLATFORM=offscreen --command=FreeCADCmd org.freecad.FreeCAD -c 'import sys; sys.path.insert(0,"scripts"); import export_project; export_project.main()'
uv run --with trimesh --with numpy --with networkx python scripts/verify_exports.py
flatpak run --env=QT_QPA_PLATFORM=offscreen --command=FreeCADCmd org.freecad.FreeCAD -c 'import sys; sys.path.insert(0,"scripts"); import verify_assembly, verify_walls; verify_assembly.main(); verify_walls.main()'
blender -b --threads 8 --python scripts/render_previews.py
python3 scripts/package_project.py
```

See [CAD README](../../twitch-screen-cad-design/README.md) for script invariants. To regenerate Twitch Glitch RGB565 header assets (`twitch-screen-firmware/`): `python3 tools/make_glitch.py`.

---

## 🤖 What CI actually runs

[`.github/workflows/ci.yml`](../../.github/workflows/ci.yml) runs on pushes and pull requests across Ubuntu 24.04 runners:

| Job | Gates |
|---|---|
| `relay` | JDK 25 setup; compilation; OSV dependency audit; serialized MUnit run (`./mill --no-server -j 1 test.testForked`); Scalafmt check |
| `protocol` | TSB/3 & DESK/1 vector/contract checks; root & relay-tool Python tests; panel Node epoch/authority tests; Python syntax compile check |
| `firmware` | PlatformIO 6.1.18; runner contract; `native`, `native-sanitized`, `native-lvgl`, `native-lvgl-base`, `native-generic`; runtime-peer pairing/recovery; example-only `esp32dev` build |
| `companion` | Hash-locked venv; source tests, wheel build/allowlist parity, installed-wheel tests, CLI `check-config` |
| `integration` | Assembled relay + `native-runtime-peer` + pinned Chromium + installed companion end-to-end TCP/SSE/restart/suspend checks |
| `container` | Docker build check; build `twitch-screen-relay:ci`; `smoke_container.py` |

The Linux release workflow ([`.github/workflows/release.yml`](../../.github/workflows/release.yml)) runs on `ubuntu-24.04` for `v*` tags and manual dispatches. It verifies the CLI, shared contracts, relay MUnit suites, Scalafmt, fat JAR assembly, and Docker smoke check, then packages Linux release assets via [`build_release_artifacts.py`](../../tools/build_release_artifacts.py):

```sh
python3 tools/build_release_artifacts.py \
  --version v0.2.0-rc.1 \
  --relay-jar twitch-screen-relay/out/assembly.dest/out.jar \
  --docker-image-tar /tmp/twitch-screen-relay-image.tar \
  --output-dir /tmp/release-dist
```

This writes `twitch-screen-relay-<ver>.jar`, `twitch-screen-relay-docker-<ver>-linux-amd64.tar.gz`, Linux-only `twitch-screen-ctl-<ver>-linux` (+ `.tar.gz`), the combined `twitch-screen-bundle-<ver>-linux-amd64.tar.gz`, and `SHA256SUMS.txt` (excluding firmware binaries and CAD deliverables).

Local Python syntax check:
```sh
python3 -m compileall -q twitch-screen-cad-design/scripts twitch-screen-firmware/tools tools twitch-screen-ctl/src twitch-screen-ctl/tests
```

Keep `.env*`, `twitch-screen-firmware/src/credentials.h`, `.venv*`, and build caches uncommitted. Review [`AGENTS.md`](../../AGENTS.md) and [`CONTRIBUTING.md`](../../CONTRIBUTING.md) before opening a PR.
