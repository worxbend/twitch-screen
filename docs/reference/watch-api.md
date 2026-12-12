# ⌚ Watch AIP-136 & TCP Proxy API Reference

[Guidebook](../README.md) · [Standalone Smartwatch Guide](../guides/standalone-generic.md) · [Relay HTTP API](http-api.md) · [Architecture](architecture.md) · [`twitch-screen-ctl`](../../twitch-screen-ctl/README.md)

The ESP32 firmware runs an embedded, resource-oriented JSON HTTP server (`esp_http_server` on **port `80`**) inspired by [AIP-136](https://google.aip.dev/136) custom methods and `updateMask` field masks. **The exact same request router runs over both:**

1. **Direct LAN HTTP** — `http://<esp32-ip>/v1/...` (no relay required)
2. **Relay TCP Proxy** — `http://<relay-host>:8080/api/v1/devices/{connection}/watch/...` (tunneled over the persistent `TSB/3` TCP connection on port `8099` using additive frames `0x2D` `WATCH_RPC_REQUEST` and `0x07` `WATCH_RPC_RESPONSE`)

Source of truth: [`watch_config.h`](../../twitch-screen-firmware/src/watch_config.h), [`watch_config.cpp`](../../twitch-screen-firmware/src/watch_config.cpp), [`watch_api.cpp`](../../twitch-screen-firmware/src/watch_api.cpp), [`watch_tcp.h`](../../twitch-screen-firmware/src/watch_tcp.h), [`watch_service.cpp`](../../twitch-screen-firmware/src/watch_service.cpp), and [`WatchConfigApi.scala`](../../twitch-screen-relay/src/twitchscreen/relay/device/WatchConfigApi.scala).

---

## 🔒 Transport, Privacy & Limits

| Property | Direct ESP32 (`:80`) | Relay TCP Proxy (`/api/v1/devices/{connection}/watch/...`) |
|---|---|---|
| Base path | `/v1` | `/api/v1/devices/{connection}/watch` |
| Authentication | None (trusted LAN/VPN isolation) | Relay private-network boundary (`Host`/`Origin`/`Fetch Metadata`, JSON `Content-Type` on mutations) |
| Max JSON request/response body | `4096` bytes (`JsonDoc::MAX_INPUT` / `RPC_MAX_BODY`) | `4096` bytes over chunked TCP (`240` B/chunk, `5 s` RPC timeout) |
| Persistence | Immediate save to ESP32 NVS (`Preferences` namespace `"ts_watch"`, key `"cfg_v1"`, CRC32 validated) | Same NVS commit on device before TCP response returns |
| Write-only secrets | `weather.apiKey` is never echoed back (`apiKeySet: true`/`false` only) | Same (`WatchConfigApi` relays device JSON verbatim) |

---

## 🗺️ Route Matrix

| Method | Direct ESP32 Path | Relay Proxy Path (`/api/v1/devices/{connection}/watch/...`) | Description |
|---|---|---|---|
| `GET` | `/v1/status` | `/status` | Live runtime state: Wi-Fi, relay TCP, local IP, active face, synced clock, fetched weather/sensor/FX readings & errors |
| `GET` | `/v1/config` | `/config` | Full persisted configuration document (with `apiKeySet` boolean, no raw `apiKey`) |
| `GET`, `PATCH` | `/v1/display` | `/display` | Active watch face, theme ID, PWM brightness (`GPIO 15`), auto-rotation, and units |
| `GET`, `PATCH` | `/v1/clock` | `/clock` | POSIX timezone string, 12h/24h format, seconds display, SNTP server |
| `GET`, `PATCH` | `/v1/weather` | `/weather` | Weather provider, coordinates, city label, write-only `apiKey`, refresh cadence |
| `GET`, `PATCH` | `/v1/sensors` | `/sensors` | Chillmate Prometheus `/metrics` enable flag, URL, optional `sensorName`/`sensorMac` filter, cadence |
| `GET`, `PATCH` | `/v1/exchangeRate` | `/exchangeRate` | UAH/USD FX provider (`monobank`, `nbu`, `privatbank`, `disabled`) and refresh cadence |
| `GET`, `PATCH` | `/v1/relay` | `/relay` | Dynamic relay link enable toggle and host/port runtime override |
| `GET` | `/v1/themes` | `/themes` | List all 6 read-only built-in themes plus mutable `custom` theme |
| `GET`, `PATCH` | `/v1/themes/{id}` | `/themes/{id}` | Inspect any theme; `PATCH` modifies `"custom"` palette (`403` on built-ins) |
| `POST` | `/v1/display:apply` | `/display:apply` | Immediately apply and save optional display fields and switch to the target face |
| `POST` | `/v1/sources:refresh` | `/sources:refresh` | Queue immediate background refresh for all or a `sources` subset (`weather`, `sensors`, `exchangeRate`) |
| `POST` | `/v1/config:reset` | `/config:reset` | Reset NVS watch config to firmware defaults, clear cached readings, and queue fresh fetches |

Every `PATCH` route accepts an optional `?updateMask=field1,field2` query parameter (up to `10` fields). Unknown mask keys or unknown JSON keys return `400 INVALID_ARGUMENT`.

---

## 📋 Resource Schemas & Validation Rules

### 1. Runtime Status — `GET /v1/status`

```json
{
  "revision": 4,
  "uptimeSeconds": 1842,
  "wifiConnected": true,
  "relayConnected": true,
  "ip": "192.0.2.50",
  "activeFace": "combined",
  "clock": { "synced": true, "localTime": "2026-12-12T18:05:12" },
  "weather": { "valid": true, "stale": false, "tempC": 3.40, "condition": 2, "city": "Kyiv", "error": "" },
  "sensors": {
    "valid": true, "stale": false, "tempC": 22.85, "humidityPct": 44.2,
    "batteryPct": 91, "readingAgeSec": 18, "name": "living-room", "error": ""
  },
  "exchangeRate": { "valid": true, "stale": false, "buyUah": 41.20, "sellUah": 41.65, "provider": "monobank", "error": "" }
}
```

---

### 2. Display Settings — `GET` / `PATCH /v1/display`

| Field | Type | Default | Constraints & Values |
|---|---|---|---|
| `mode` | string | `"combined"` | `"clock"`, `"weather"`, `"sensors"`, `"combined"` |
| `theme` | string | `"obsidian"` | `"obsidian"`, `"solar"`, `"emerald"`, `"crimson"`, `"violet"`, `"mono"`, `"custom"` |
| `brightness` | integer | `90` | `5`–`100` (controls LEDC 5 kHz 8-bit PWM on `GPIO 15`) |
| `rotationSeconds` | integer | `0` | `0` (fixed face) or `1`–`3600` seconds auto-rotation across faces |
| `units` | string | `"metric"` | `"metric"` (°C, km/h) or `"imperial"` (°F) |

```sh
# Direct LAN HTTP with ?updateMask
curl -fsS -X PATCH -H 'Content-Type: application/json' \
  -d '{"mode":"sensors","theme":"emerald","brightness":85}' \
  'http://<esp32-ip>/v1/display?updateMask=mode,theme,brightness'

# Same update via Relay TCP proxy (connection #1)
curl -fsS -X PATCH -H 'Content-Type: application/json' \
  -d '{"mode":"sensors","theme":"emerald","brightness":85}' \
  'http://127.0.0.1:8080/api/v1/devices/1/watch/display?updateMask=mode,theme,brightness'
```

---

### 3. Clock & Timezone — `GET` / `PATCH /v1/clock`

| Field | Type | Default | Constraints |
|---|---|---|---|
| `timezone` | string | `"EET-2EEST,M3.5.0/3,M10.5.0/4"` | Non-empty printable ASCII POSIX TZ rule (`&lt; 64` bytes) |
| `use24h` | boolean | `true` | `true` for 24-hour (`HH:MM`), `false` for 12-hour |
| `showSeconds` | boolean | `true` | Draw seconds ring / seconds digits |
| `ntpServer` | string | `"pool.ntp.org"` | Non-empty printable ASCII SNTP host (`&lt; 64` bytes) |

---

### 4. Weather Provider — `GET` / `PATCH /v1/weather`

| Field | Type | Default | Constraints & Values |
|---|---|---|---|
| `provider` | string | `"open_meteo"` | `"open_meteo"`, `"openweathermap"`, `"weatherapi"`, `"relay"`, `"disabled"` |
| `latitude` | number | `50.4547` | Finite `-90.0` to `90.0` |
| `longitude` | number | `30.5238` | Finite `-180.0` to `180.0` |
| `city` | string | `"Kyiv"` | Printable ASCII (`&lt; 32` bytes) |
| `apiKey` | string | `""` (write-only) | Required for `openweathermap` and `weatherapi`; pass `""` to clear; **never returned in `GET`** |
| `apiKeySet` | boolean | `false` (read-only) | Computed by `GET` (`true` when `apiKey` is non-empty) |
| `refreshSeconds` | integer | `300` | `60`–`86400` seconds |

> [!NOTE]
> Selecting `provider: "relay"` lets the watch screen consume the DESK/1 `WeatherSnapshot` pushed from `twitch-screen-relay` over TCP instead of making direct HTTPS requests from the ESP32.

---

### 5. Chillmate Indoor Sensors — `GET` / `PATCH /v1/sensors`

Reads Prometheus text metrics exposed by a LAN [Chillmate gateway](https://github.com/w0rxbend/chillmate/tree/main/firmware) at its `/metrics` endpoint.

| Field | Type | Default | Constraints & Values |
|---|---|---|---|
| `enabled` | boolean | `false` | Cannot be `true` when `url` is empty (`400`) |
| `provider` | string | `"chillmate_prometheus"` | Only `"chillmate_prometheus"` is supported |
| `url` | string | `""` | Must be empty or start with `http://` / `https://` (`&lt; 128` bytes, no whitespace/control chars) |
| `sensorName` | string | `""` | Optional case-insensitive match against Prometheus `name="..."` label (`&lt; 32` bytes) |
| `sensorMac` | string | `""` | Optional case-insensitive match against Prometheus `mac="..."` label (`&lt; 20` bytes) |
| `refreshSeconds` | integer | `30` | `5`–`3600` seconds |

**Parsed Chillmate Prometheus Metrics:**
* `mijia_temperature_celsius` — indoor temperature (°C, converted according to `display.units`)
* `mijia_humidity_percent` — relative humidity (%)
* `mijia_battery_percent` — BLE sensor battery (%)
* `mijia_rssi_dbm` — BLE RSSI (dBm)
* `mijia_reading_age_seconds` — age of last BLE advertisement (s)

```sh
curl -fsS -X PATCH -H 'Content-Type: application/json' \
  -d '{"enabled":true,"url":"http://chillmate.local/metrics","sensorName":"living-room","refreshSeconds":30}' \
  http://<esp32-ip>/v1/sensors
```

---

### 6. UAH / USD Exchange Rate — `GET` / `PATCH /v1/exchangeRate`

| Field | Type | Default | Constraints & Values |
|---|---|---|---|
| `provider` | string | `"monobank"` | `"monobank"`, `"nbu"`, `"privatbank"`, `"disabled"` |
| `refreshSeconds` | integer | `900` | `60`–`86400` seconds |

- **`monobank`**: Streams `api.monobank.ua/bank/currency` (`currencyCodeA: 840`, `currencyCodeB: 980`) with a sliding-window object scanner so large bank payloads fit easily in ESP32 SRAM.
- **`nbu`**: Parses official NBU rate JSON for USD/UAH.
- **`privatbank`**: Parses PrivatBank cashless/cash USD/UAH rates.

---

### 7. Dynamic Relay Override — `GET` / `PATCH /v1/relay`

| Field | Type | Default | Constraints |
|---|---|---|---|
| `enabled` | boolean | `true` | Enable/disable the persistent `TSB/3` TCP connection to the relay |
| `host` | string | `""` | Override host (`&lt; 64` printable ASCII chars, no spaces); empty string uses `SERVER_HOST` from `credentials.h` |
| `port` | integer | `0` | `0`–`65535`; `0` uses `SERVER_PORT` from `credentials.h` |

> [!WARNING]
> When overriding `/v1/relay` *over* the relay TCP proxy, setting `enabled: false` or pointing `host`/`port` elsewhere immediately drops the current TCP session; use direct LAN HTTP (`http://<esp32-ip>/v1/relay`) to re-enable or change it while disconnected.

---

### 8. Themes & Custom Palette — `GET /v1/themes`, `GET` / `PATCH /v1/themes/{id}`

**Built-in themes (`readOnly: true`):** `obsidian` (default), `solar`, `emerald`, `crimson`, `violet`, `mono`. Attempting to `PATCH` a built-in theme returns `403 PERMISSION_DENIED`.

**Custom theme (`id: "custom"`, `readOnly: false`):** Accepts either `{"palette": {...}}` or flat color keys (`bg`, `surface`, `primary`, `secondary`, `accent`, `text`, `muted`), each in `#RRGGBB` format:

```sh
curl -fsS -X PATCH -H 'Content-Type: application/json' \
  -d '{"bg":"#000000","surface":"#101820","primary":"#00E5FF","accent":"#FFB300"}' \
  http://<esp32-ip>/v1/themes/custom
```

---

### 9. AIP-136 Custom Action Methods

* **`POST /v1/display:apply`** — Optionally applies any `/v1/display` patch fields, persists to NVS, and immediately forces `activeFace = display.mode` (even if `rotationSeconds > 0`):
  ```sh
  curl -fsS -X POST -H 'Content-Type: application/json' \
    -d '{"mode":"combined","theme":"solar"}' \
    http://<esp32-ip>/v1/display:apply
  ```
* **`POST /v1/sources:refresh`** — Triggers immediate asynchronous fetch on the ESP32 worker task. Empty `{}` refreshes all enabled sources, or pass `{"sources":["weather","sensors","exchangeRate"]}`:
  ```sh
  curl -fsS -X POST -H 'Content-Type: application/json' \
    -d '{"sources":["sensors","weather"]}' \
    http://<esp32-ip>/v1/sources:refresh
  ```
  Returns `{"accepted":true,"queued":["weather","sensors"]}`.
* **`POST /v1/config:reset`** — Takes an empty body or `{}`, restores all NVS settings to `defaultConfig()`, clears cached weather/sensor/FX telemetry, saves to NVS, and triggers fresh fetches.

---

## ❌ Error Envelope

Device API validation and routing errors return standard JSON:

```json
{
  "error": {
    "code": 400,
    "status": "INVALID_ARGUMENT",
    "message": "sensors cannot be enabled with an empty url"
  }
}
```

When proxied through the relay (`/api/v1/devices/{connection}/watch/...`), relay-layer failures follow the relay's error format (`404` when `{connection}` is unknown/classic-only without Watch RPC, `409` if an RPC request is already in flight on that connection, `503` if the device disconnects or times out after `5 s`).
