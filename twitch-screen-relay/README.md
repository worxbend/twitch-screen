<div align="center">

# 🛰️ twitch-screen-relay

**Your stream's backstage crew. Your tiny screen's very chatty friend.**

<p>
  <img src="https://img.shields.io/badge/Scala-3.9.0-DC322F?style=flat-square" alt="Scala 3.9.0">
  <img src="https://img.shields.io/badge/JDK-25-ED8B00?style=flat-square" alt="JDK 25">
  <img src="https://img.shields.io/badge/Build-Mill_1.1.9-2EA043?style=flat-square" alt="Mill 1.1.9">
  <img src="https://img.shields.io/badge/Stack-Ox_%2F_Tapir_%2F_Netty-6E40C9?style=flat-square" alt="Ox Tapir Netty">
</p>

Twitch activity → Scala relay → TSB/3 + DESK/1 + Watch RPC → ESP32 desk display ✨

[🏠 Project overview](../README.md) · [📚 Guidebook](../docs/README.md) · [🎮 Connect Twitch](../docs/guides/twitch-app-setup.md) · [🔌 HTTP API](../docs/reference/http-api.md) · [⌚ Watch API](../docs/reference/watch-api.md) · [🎛️ Control CLI](../twitch-screen-ctl/README.md)

</div>

The relay watches a Twitch channel, turns activity into notification cards and live stats, and pushes them to ESP32 displays over persistent TCP. It also provides a credential-free private management API, a simulator, diagnostics, and Swagger UI.

Built with **Scala 3**, **Ox**, synchronous **Tapir/Netty**, **jsoniter-scala**, **PureConfig**, **MacWire**, and **Twitch4J**. Versions are pinned in [build.mill](build.mill); the stack follows the [VirtusLab Scala Stack](https://vss.virtuslab.com/) approach.

## DESK/1, Watch RPC & Runtime Status

The relay mounts **DESK/1** session negotiation, **Watch TCP RPC** (`/api/v1/devices/{connection}/watch/...` over `0x2D`/`0x07`), durable desired display & Twitch monitoring settings (`data/runtime-state.json`), Open-Meteo `/api/v1/weather` & companion `/api/v1/cpu` ingress, canonical `/api/v1/admin/snapshot` + SSE `/api/v1/admin/events`, and the bundled Admin Panel (`/`). Classic TSB/3 devices keep full backward compatibility.

<details>
<summary>Detailed DESK/1, settings, weather, and admin observation notes</summary>

- **DESK/1 Delivery:** Negotiates the full DESK/1 profile when `HELLO` supplies `CAP_DESK_V1` and a valid profile tail, using calibrated deadlines, processed/enqueued cursors, and cumulative report credits. See [session pairing](docs/desk-session-pairing.md) and [delivery boundary](docs/desk-delivery.md).
- **Runtime Persistence:** `RELAY_RUNTIME_STATE_FILE` (default `data/runtime-state.json`) stores desired display & monitoring intent separately from OAuth tokens (`data/twitch-token.json`). Existing parent directories/files enforce strict `0700`/`0600` permissions.
- **Monitoring & Weather:** `PATCH /api/v1/twitch/monitoring` resolves live channel logins before acceptance and swaps sources asynchronously. See [runtime monitoring](docs/runtime-monitoring.md) and [weather ingress](docs/weather-ingress.md).
- **Admin Observation & Panel:** Atomic registration/capture, latest-only SSE coalescing, offline 15-minute disconnect history, and the **Watch & Theme (TCP)** editor; see [admin observation checks](docs/admin-observation.md).

</details>

## 🚀 First run: no Twitch account required

Have a Linux/macOS-style shell, Git, curl, OpenSSL, and **JDK 25 on `PATH`** ready. Mill's JVM launcher needs an installed Java runtime before it can download the pinned toolchain on platforms that cannot use its native launcher. See [native relay setup](../docs/guides/relay-setup.md#native-development-) for prerequisites and configuration.

From this directory:

```sh
RELAY_TWITCH_MODE=simulated ./mill run
```

The launcher downloads the pinned Mill **1.1.9** and Temurin **25** toolchain on first use. Management needs no login. Native HTTP and device listeners bind loopback by default.

Open **`http://localhost:8080/docs`** for Swagger UI. Check liveness:

```sh
curl --fail --silent --show-error http://localhost:8080/api/v1/health
```

Expected: `{"status":"Up"}`. The simulator produces a repeating stream of events, even with no device attached. For a physical display, explicitly bind `RELAY_DEVICE_HOST` to a trusted LAN/VPN interface, then set firmware `SERVER_HOST` to that address and `SERVER_PORT` to **8099**. Compose uses `RELAY_BIND_IP` for the published interface.

Send your first card from a terminal:

```sh
curl --fail --silent --show-error \
  -H 'Content-Type: application/json' \
  --data '{"type":"info","title":"Hello, tiny world","body":"The desk lore begins."}' \
  http://localhost:8080/api/v1/notifications
```

Want the guided version? Start with [your first simulated stream](../docs/guides/first-simulated-stream.md), then [run the relay](../docs/guides/relay-setup.md).

## 🎛️ Pick a mode

| Mode | What happens | Twitch credentials |
|---|---|---|
| `disabled` | Manual API notifications and device services | None |
| `simulated` | Synthetic follows, subs, gifts, raids, Bits, chat, totals, and an initial stream-start event | None |
| `live` | Real Twitch Helix, IRC, and EventSub integration | Client ID/secret, then broadcaster consent |

The native default is `disabled`; the supplied Compose file also uses `disabled`. Chat cards default to **hidden** so follows and raids can have their moment. Accepted chat still contributes to counters.

## 🎮 Connect your channel

Use the [complete Twitch setup guide](../docs/guides/twitch-app-setup.md) to register a **Confidential** app, set the exact callback, configure live mode, and grant consent as the broadcaster. The relay resolves the broadcaster's numeric ID from the channel login.

The default callback is `http://localhost:8080/api/v1/twitch/callback`. Start consent at the private `/api/v1/twitch/authorize`; open it from the configured same-origin browser. Tokens are saved in `data/twitch-token.json`, refreshed before expiry, and validated periodically. With valid application/OAuth configuration, consent and grant ownership now remain available in disabled and simulated ingestion modes too. Missing configuration leaves those routes unavailable without blocking generic operation. Runtime channel mutation and scheduled source recovery are installed; complete provider/device acceptance remains pending. See [runtime monitoring](docs/runtime-monitoring.md) and [runtime ownership](docs/runtime-ownership.md). The ESP32 never stores Twitch credentials.

Default EventSub delivery uses an outbound **WebSocket**, which suits a home LAN. Webhooks are also supported with a public HTTPS callback. Live event sources are deliberately split:

| Source | Responsibility |
|---|---|
| Anonymous IRC | Chat, subscriptions, gifts, Bits, raids |
| EventSub | Follows, stream online/offline, channel updates |
| Helix polling | Viewer, follower, and subscriber totals |

Default scopes are `moderator:read:followers` and `channel:read:subscriptions`. IRC event types are not backed up by EventSub subscriptions in this version. Real-account provider acceptance and sustained recovery still require validation with actual Twitch credentials.

## 🧠 How it fits together

```mermaid
flowchart LR
  Twitch["Twitch: IRC / EventSub / Helix"] --> Source["TwitchSource"]
  Simulator["Simulated source"] --> Source
  Source --> Bus["EventBus"]
  Bus --> Router["NotificationRouter"]
  Bus --> Stats["StatsAggregator"]
  Bus --> Diagnostics["Activity / alerts / metrics"]
  Router --> Hub["DeviceHub"]
  Stats --> Hub
  API["HTTP API / Admin Panel / CLI"] --> Hub
  API <-->|"WatchConfigApi + WatchRpcSession"| Hub
  Hub <-->|"TSB/3 + DESK/1 + 0x2D/0x07 · TCP 8099"| ESP32["ESP32 displays"]
```

`DeviceHub` serializes sequence allocation and retains two bounded replay rings: **64 non-chat notifications** by default and **16 chat notifications**. A reconnect can replay retained events; relay restarts reset that history. TSB/3 provides best-effort replay, not durable delivery.

Internal consumers have bounded queues so slow diagnostics cannot stall Twitch ingestion. Per-device backpressure protects event ordering: a failed event enqueue closes the affected connection before later events can pass it; stats frames may be dropped. Device sessions and workers live inside the application lifetime managed by Ox.

The binary [TSB/3 specification](../twitch-screen-firmware/docs/PROTOCOL.md) defines the shared contract. NDJSON v2 peers cannot connect. Device TCP trusts the LAN and has **no authentication or TLS**; keep it private.

## 🐳 Docker, persistence, and configuration

From this directory, without management credentials:

```sh
python3 tools/compose.py up --build -d
python3 tools/compose.py logs --tail=100 relay
```

Compose publishes ports **8080** and **8099** on loopback, starts disabled mode, sets a **512 MiB** starting memory budget, and persists the token directory in a named volume. Prebuilt Linux standalone JARs and offline `docker load` + Compose bundles are published via [`.github/workflows/release.yml`](../.github/workflows/release.yml). See [relay deployment](../docs/guides/relay-setup.md) for live-mode overrides, private environment files, backups, HTTPS, and headless consent.

Common settings:

| Variable | Default | Purpose |
|---|---|---|
| `RELAY_HTTP_ALLOWED_HOSTS` | Loopback authorities on `8080` | Exact Host allowlist, comma-separated |
| `RELAY_HTTP_ALLOWED_ORIGINS` | Loopback HTTP origins on `8080` | Exact browser-origin allowlist, comma-separated |
| `RELAY_BIND_IP` | `127.0.0.1` | Compose publish interface |
| `RELAY_HTTP_PORT` | `8080` | Management listener |
| `RELAY_DEVICE_PORT` | `8099` | ESP32 TCP listener |
| `RELAY_TWITCH_MODE` | `disabled` | Select source |
| `RELAY_CHAT_NOTIFICATIONS` | `hide` | Show/hide individual chat cards |
| `RELAY_NOTIFICATION_TTL` | `8 seconds` | Default duration for manually posted cards |
| `RELAY_STATS_INTERVAL` | `5 seconds` | Device dashboard push cadence |

The [complete configuration reference](../docs/reference/relay-configuration.md) distinguishes environment overrides from advanced HOCON settings. Config is read at startup; private `GET /api/v1/config` shows effective values with secrets masked. OpenTelemetry exports are opt-in through standard `OTEL_*` variables.

## 🔌 Your control room

| Endpoint | Use |
|---|---|
| `GET /api/v1/health` | Public HTTP liveness |
| `GET /api/v1/stats` | Public aggregate stats |
| `GET /api/v1/status` | Private integration/device readiness |
| `GET /api/v1/devices` | Device identities and traffic diagnostics |
| `GET /api/v1/clock` | Non-cacheable relay monotonic calibration sample |
| `GET`, `PATCH /api/v1/display` | Durable desired display control and independent CPU/weather readiness |
| `GET`, `PUT /api/v1/cpu` | Latest independently revisioned CPU sample with calibrated freshness |
| `GET`, `PUT /api/v1/weather` | Latest weather sample; external producers supply data |
| `GET`, `PATCH /api/v1/twitch/monitoring` | Desired/effective runtime source and channel; separate from display and OAuth |
| `GET`/`PATCH`/`POST /api/v1/devices/{connection}/watch/*` | Proxy AIP-136 watch/theme/Chillmate/weather/FX/relay requests over TCP (`0x2D`/`0x07`) |
| `GET /api/v1/admin/snapshot`, `/api/v1/admin/events` | Bounded canonical observations and same-origin coalesced SSE |
| `GET /` | Bundled private-network admin panel (includes **Watch & Theme (TCP)** editor); no login or CDN |
| `GET`, `POST /api/v1/notifications` | Original publication history and calibrated card admission |
| `GET /api/v1/activity`, `/alerts`, `/logs` | Recent activity and operational diagnostics |

Swagger UI is available at `/docs` and the bundled Admin Panel (including **Watch & Theme (TCP)**) at `/`. You can also control everything cleanly from the terminal using [`twitch-screen-ctl`](../twitch-screen-ctl/README.md):

```sh
PYTHONPATH=../twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://localhost:8080 \
  twitch set --mode live --channel worxbend
PYTHONPATH=../twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://localhost:8080 \
  watch display --mode combined --theme emerald
```

See the [HTTP API reference](../docs/reference/http-api.md) and [Watch AIP-136 & TCP Proxy API](../docs/reference/watch-api.md) for full request schemas, 64 KiB body caps (4 KiB on Watch TCP RPC), calibrated deadlines, rate-limit buckets, and error codes (`409`/`410`/`429`).

<details>
<summary>HTTP boundary, HTTPS Compose & DESK/1 status details</summary>

Use an SSH tunnel for management requests across networks. Exact trusted immediate-proxy/public-origin validation supports private HTTPS termination; see the [digest-pinned Caddy example](deploy/private-https/README.md). Direct HTTP and exact immediate-proxy HTTPS origins are enforced via Host, Origin, Fetch Metadata, and single JSON `Content-Type` rules. Obsolete `RELAY_HTTP_AUTH_*` settings fail startup intentionally; use `python3 tools/compose.py --env-file PATH up --build -d` for Compose deployments and run `python3 tools/smoke_compose.py`, `python3 tools/smoke_compose_migration.py`, or `python3 tools/smoke_private_https.py` to exercise isolated container gates.

</details>

## 🧑‍💻 Developer commands

Run these from `twitch-screen-relay/`:

| Command | Purpose |
|---|---|
| `./mill compile` | Compile with warnings treated as errors |
| `./mill test` | MUnit suites, including HTTP and real-socket regressions |
| `./mill test.testOnly twitchscreen.relay.http.ApiSuite` | Focused HTTP API suite |
| `./mill run` | Start with the current environment |
| `./mill assembly` | Build `out/assembly.dest/out.jar` |
| `./mill mill.scalalib.scalafmt/` | Format Scala sources |
| `./mill mill.scalalib.scalafmt/checkFormatAll` | Check formatting |

Run repository-wide checks from the repository root:

```sh
python3 tools/check_protocol_vectors.py
python3 tools/audit_relay_dependencies.py
docker build -t twitch-screen-relay:review twitch-screen-relay
python3 tools/smoke_container.py
```

The dependency audit uses OSV and fails on new advisories or incomplete scans; reviewed legacy exceptions expire on **2026-10-25** (see `tools/relay_dependency_exceptions.json`). The container smoke exercises the selected image under its 512 MiB memory budget, HTTP protection/redaction, TSB/3 handshake, and shutdown.

## 🗂️ Find your way around

| Location | Responsibility |
|---|---|
| `Main.scala`, `ApplicationLifetime.scala` | Entry point and application lifecycle |
| `Dependencies.scala`, `Apis.scala` | Dependency and endpoint assembly |
| `config/` | Typed configuration and validation |
| `protocol/` | `Tsb3*`, `FrameReader`, `DeskMessageCodec`, **`WatchRpcCodec`** (`0x2D`/`0x07`) |
| `device/` | `DeviceHub`, `DeviceSession`, **`WatchConfigApi`**, **`WatchRpcSession`**, `AdminApi`, `AdminPanelApi`, `DisplayApi`, `NotificationApi`, `ClockApi`, `CpuApi` |
| `twitch/` | Live/simulated/disabled sources, **`MonitoringApi`**, OAuth, IRC/EventSub/Helix adapters |
| `settings/`, `weather/` | `RuntimeSettingsWorker` (`runtime-state.json`), Open-Meteo `WeatherWorker` |
| `bus/`, `stats/` | Internal events and aggregate stream state |
| `activity/`, `alerts/`, `health/` | Operational state and diagnostics |
| `http/`, `observability/` | HTTP infrastructure, `BrowserBoundary`, logging, OpenTelemetry |
| `resources/admin/` | Bundled Admin Panel (`panel.html`, `panel.css`, `panel.js`, including **Watch & Theme (TCP)**) |
| `test/src/` & `tools/tests/` | MUnit + real-socket suites (incl. `WatchConfigTcpSuite`) and Node panel tests (`panel_authority.cjs`) |

Paths are under `src/twitchscreen/relay/` unless stated otherwise. One small [Java factory](src/twitchscreen/relay/twitch/EventSubFactory.java) bridges Twitch4J's Lombok-generated builder types; the surrounding integration remains Scala.

Contributors should keep protocol changes coordinated with firmware, preserve direct-style resource ownership, and run relevant suites. Start with the [guidebook](../docs/README.md) and [protocol](../twitch-screen-firmware/docs/PROTOCOL.md). New endpoints declare public, callback, or management access explicitly; unclassified routes fail startup.
