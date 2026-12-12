# Standalone Smartwatch & Config Server

Generic is now a pure-vector **smartwatch interface** with an on-device **AIP-136 HTTP configuration server** and matching **relay TCP configuration bridge**. It works completely standalone over Wi-Fi, and also runs seamlessly alongside Twitch dashboards, live stats, and notifications when connected to the relay.

## Watch Faces & Themes

Four built-in 240×240 circular vector faces use fixed LVGL arcs, labels, and vector graphics with zero runtime photo downloads or JPEG framebuffers:

- **`clock`**: Time (`HH:MM`, optional seconds, 12h/24h), weekday/date, seconds arc, and bottom precision tick ruler.
- **`weather`**: 270° thermal horseshoe arc with ringed marker dot, weather pictogram, temperature, min/max bounds, and humidity.
- **`sensors`**: Dual curved side arcs driven by a LAN **Chillmate** Prometheus `/metrics` endpoint (`mijia_temperature_celsius`, `mijia_humidity_percent`, `mijia_battery_percent`, `mijia_reading_age_seconds`).
- **`combined`**: Time, date, indoor Chillmate sensor reading, outdoor weather summary, **UAH/USD** exchange rate, and bottom tick ruler.

Six read-only built-in themes (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`) and one NVS-persisted mutable `custom` theme palette (`bg`, `surface`, `primary`, `secondary`, `accent`, `text`, `muted`) can be changed live without rebooting.

## Data Sources & Privacy

- **Weather providers**: `open_meteo` (keyless), `openweathermap` (API key), `weatherapi` (API key), `relay` (pushed via DESK/1 TCP), or `disabled`. Write-only `apiKey` values are persisted in NVS and never returned by `GET` responses (`apiKeySet: true`).
- **Chillmate indoor sensors**: Plain HTTP Prometheus `/metrics` parsing (`chillmate_prometheus`). No private IP is hardcoded; `sensors.url` defaults to empty/disabled and must be configured dynamically via HTTP API or TCP.
- **UAH/USD exchange rate**: `monobank` (streaming object scanner), `nbu`, `privatbank`, or `disabled`.
- **Clock**: Configurable POSIX timezone and SNTP server before verified TLS connections (`esp_crt_bundle`, no insecure TLS fallback).

## AIP-136 HTTP API & TCP Link Parity

The ESP32 exposes a resource-oriented JSON API on port `80` and the exact same router over additive TSB/3 TCP frames (`0x2D` / `0x07`) via the relay at `/api/v1/devices/{connection}/watch/...`:

- `GET /v1/status`, `GET /v1/config`
- `GET/PATCH /v1/display`, `/v1/clock`, `/v1/weather`, `/v1/sensors`, `/v1/exchangeRate`, `/v1/relay` (with `?updateMask=...`)
- `GET /v1/themes`, `GET/PATCH /v1/themes/{id}` (`custom` editable; built-ins `403 PERMISSION_DENIED`)
- AIP-136 custom methods: `POST /v1/display:apply`, `POST /v1/sources:refresh`, `POST /v1/config:reset`

Use the unified CLI tool `twitch-screen-ctl` (`twitch-screen-ctl/README.md`) to manage watch settings, themes, Chillmate sensors, and relay Twitch monitoring from one interface (`--device` over LAN or `--relay` over TCP).

## Verification Boundaries

Host AIP-136 parser/API unit tests, provider fixture checks, real-LVGL memory-display captures (`pio test -e native-generic`), and ESP32 compilation exercise firmware software logic. Physical LCD pixels, target Wi-Fi headroom, live third-party endpoints, and Chillmate LAN connectivity require connected-board observation.
