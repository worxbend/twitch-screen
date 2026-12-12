# ⌚ Standalone Smartwatch & Config Server

Generic is now a pure-vector **smartwatch interface** with an on-device **AIP-136 HTTP configuration server** (port `80`) and matching **relay TCP configuration bridge** (`0x2D` / `0x07`). It works completely standalone over Wi-Fi with zero relay required, and also runs seamlessly alongside Twitch live/offline dashboards, DESK gauges, and notification cards whenever connected to `twitch-screen-relay`.

[← Guidebook](../README.md) · [Everyday User Guide](device-use.md) · [Watch AIP-136 API Reference](../reference/watch-api.md) · [`twitch-screen-ctl`](../../twitch-screen-ctl/README.md)

---

## 🖼️ Watch Faces & Themes

Four built-in 240 × 240 circular vector faces use fixed LVGL arcs, tick rulers, and vector pictograms with zero runtime photo downloads or JPEG framebuffers:

| Face (`display.mode`) | Layout & Content |
|---|---|
| **`clock`** | Large `HH:MM` (optional `:SS`, 12h/24h), weekday/date, sweeping seconds arc, and bottom precision tick ruler |
| **`weather`** | 270° thermal horseshoe arc with ringed indicator dot, weather condition pictogram, temperature (`°C`/`°F`), min/max bounds, city, and humidity |
| **`sensors`** | Dual curved side arcs driven by a LAN **Chillmate** Prometheus `/metrics` endpoint (`mijia_temperature_celsius`, `mijia_humidity_percent`, `mijia_battery_percent`, `mijia_rssi_dbm`, `mijia_reading_age_seconds`) |
| **`combined`** | Integrated face combining current time, date, indoor Chillmate sensor reading, outdoor weather summary, **UAH/USD** exchange rate, and bottom tick ruler |

### Built-in & Custom Themes

Six read-only built-in dark palettes and one mutable NVS-persisted `custom` palette can be switched live without rebooting (alongside `5–100%` LEDC PWM backlight dimming on `GPIO 15` and optional `rotationSeconds` auto-cycling):

* **Built-ins (`readOnly: true`):** `obsidian` (cyan/mint/amber), `solar` (amber/coral/gold), `emerald` (mint/cyan), `crimson` (rose/coral/amber), `violet` (purple/cyan/lavender), `mono` (crisp grayscale)
* **Custom (`id: "custom"`):** Persistent user palette with `#RRGGBB` tokens for `bg`, `surface`, `primary`, `secondary`, `accent`, `text`, and `muted`.

---

## 🌡️ Indoor Sensors, Weather, FX & Clock

| Subsystem | Supported Providers & Notes | Privacy & Validation |
|---|---|---|
| **Indoor Sensors (`/v1/sensors`)** | `chillmate_prometheus` — parses [Chillmate firmware](https://github.com/w0rxbend/chillmate/tree/main/firmware) `/metrics` (`mijia_temperature_celsius`, `mijia_humidity_percent`, `mijia_battery_percent`, `mijia_rssi_dbm`, `mijia_reading_age_seconds`) | `url` defaults to empty/disabled (no private IP compiled in). Filter optional `sensorName` (`name="..."`) or `sensorMac` (`mac="..."`). Refresh `5–3600 s`. |
| **Outdoor Weather (`/v1/weather`)** | `open_meteo` (keyless), `openweathermap` (API key), `weatherapi` (API key), `relay` (DESK/1 pushed from relay), `disabled` | Write-only `apiKey` stored in NVS; `GET` responses return `"apiKeySet": true/false` without ever leaking keys. Refresh `60–86400 s`. |
| **Exchange Rate (`/v1/exchangeRate`)** | `monobank` (streaming JSON scanner for USD `840` → UAH `980`), `nbu`, `privatbank`, `disabled` | Fetches UAH/USD buy/sell (or official NBU) rate over verified TLS (`esp_crt_bundle`). Refresh `60–86400 s`. |
| **Clock (`/v1/clock`)** | Configurable POSIX `timezone` (default Kyiv `EET-2EEST,M3.5.0/3,M10.5.0/4`), `use24h`, `showSeconds`, and `ntpServer` | SNTP synchronizes device time before verified HTTPS requests run. |
| **Relay Override (`/v1/relay`)** | Dynamic `enabled`, `host`, `port` overriding compile-time `SERVER_HOST`/`SERVER_PORT` (`""`/`0` uses `credentials.h`) | Allows pointing the device at a different relay LAN host/port without reflashing. |

---

## 🔌 AIP-136 HTTP API & TCP Link Parity

The ESP32 exposes a resource-oriented JSON API on port `80` and the exact same router over additive TSB/3 TCP frames (`0x2D` / `0x07`) via the relay at `/api/v1/devices/{connection}/watch/...` (see [Watch AIP-136 API Reference](../reference/watch-api.md) for all schemas):

- `GET /v1/status`, `GET /v1/config`
- `GET`/`PATCH /v1/display`, `/v1/clock`, `/v1/weather`, `/v1/sensors`, `/v1/exchangeRate`, `/v1/relay` (with `?updateMask=...`)
- `GET /v1/themes`, `GET`/`PATCH /v1/themes/{id}` (`custom` editable; built-ins return `403 PERMISSION_DENIED`)
- AIP-136 custom action methods: `POST /v1/display:apply`, `POST /v1/sources:refresh`, `POST /v1/config:reset`

---

## 🎛️ Configure with `twitch-screen-ctl` or `curl`

Use [`twitch-screen-ctl`](../../twitch-screen-ctl/README.md) with **`--device`** (no relay needed) or **`--relay`** (over the relay's TCP link):

```sh
# 1. Direct over LAN (standalone ESP32)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch display --mode combined --theme solar --brightness 85 --apply

PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch sensors --enable --url http://chillmate.local/metrics --name living-room --refresh 30

PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch weather --provider open_meteo --lat 50.4547 --lon 30.5238 --city Kyiv

PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch fx --provider monobank

# 2. Custom theme palette + immediate source refresh
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch theme set-custom --bg '#000000' --primary '#20DDF2' --accent '#FFBC35'
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch refresh --sources weather,sensors,exchangeRate

# 3. Over the relay TCP link + Twitch monitoring in one profile
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile apply twitch-screen-ctl/examples/desk-profile.example.toml
```

---

## 🧪 Verification Boundaries

Host AIP-136 parser/API unit tests (`test_watch_api`), Chillmate/Weather/FX provider fixture checks (`test_watch_providers`), real-LVGL memory-display watch rendering captures (`pio test -e native-generic`), relay `WatchRpcCodecSuite` / `WatchConfigTcpSuite`, and `pio run -e esp32dev` verify software logic. Physical LCD pixels, target Wi-Fi headroom, live third-party endpoints, and Chillmate LAN connectivity require connected-board observation.
