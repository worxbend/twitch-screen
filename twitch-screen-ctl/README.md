<div align="center">

<h1>🎛️ twitch-screen-ctl</h1>

<p><strong>Unified control CLI for ESP32 watch faces, themes, Chillmate sensors &amp; relay Twitch monitoring.</strong></p>

<p>
  <img src="https://img.shields.io/badge/Python-3.12+-3776AB?style=flat-square" alt="Python 3.12+">
  <img src="https://img.shields.io/badge/Dependencies-Zero_(stdlib)-2EA043?style=flat-square" alt="Zero Dependencies">
  <img src="https://img.shields.io/badge/API-AIP--136-6E40C9?style=flat-square" alt="AIP-136">
  <img src="https://img.shields.io/badge/Transport-LAN_HTTP_%2B_Relay_TCP-00979C?style=flat-square" alt="LAN HTTP and Relay TCP">
</p>

<p>
  <a href="../README.md">🏠 Project Overview</a> ·
  <a href="../docs/README.md">📚 Guidebook</a> ·
  <a href="../docs/reference/watch-api.md">⌚ Watch AIP-136 API</a> ·
  <a href="../docs/guides/standalone-generic.md">🌡️ Standalone Watch Guide</a>
</p>

</div>

`twitch-screen-ctl` configures **both** the [ESP32 watch display](../twitch-screen-firmware/README.md) (watch face, theme, custom palette, Chillmate `/metrics` sensor URL, weather provider, UAH/USD exchange rate, clock timezone, PWM brightness, relay override) **and** the [Scala relay server](../twitch-screen-relay/README.md) (monitored Twitch channel, ingestion mode, default dashboard/override, test notifications).

> [!TIP]
> **No relay server required for watch settings:** pass `--device http://<esp32-ip>` to talk straight to the ESP32's embedded AIP-136 HTTP server over your LAN, or pass `--relay http://<relay-host>:8080` to configure both the relay and any attached device over its persistent TCP link (`0x2D`/`0x07`).

---

## 🔀 Direct LAN (`--device`) vs Relay TCP (`--relay`)

| Capability | `--device http://<esp32-ip>` | `--relay http://127.0.0.1:8080` |
|---|---|---|
| Watch `status`, `config`, `reset`, `refresh` | Direct LAN HTTP `:80` | Proxied over `TSB/3` TCP `0x2D`/`0x07` |
| Watch `display`, `theme`, `clock`, `weather`, `sensors`, `fx`, `relay` | Direct LAN HTTP `:80` | Proxied over `TSB/3` TCP (`--connection` / `--device-id` optional when 1 device is connected) |
| Relay `twitch`, `dashboard`, `devices`, `notify` | Not applicable (`--relay` required) | Relay `/api/v1/*` HTTP API |
| Declarative `profile apply` / `profile export` | Applies/exports `[watch.*]` sections | Applies/exports both `[relay.*]` and `[watch.*]` sections |

---

## ▶️ Running Locally

No external `pip install` or virtual environment is needed — Python 3.12+ standard library only (`tomllib` + `urllib`):

```sh
# From the repository root
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --help

# Or download the standalone Linux zipapp from GitHub Releases (chmod +x)
./twitch-screen-ctl-<ver>-linux --help

# Optional editable install into a venv or pipx
python3 -m pip install -e twitch-screen-ctl/
twitch-screen-ctl --help
```

Set environment defaults if you prefer omitting flags:

```sh
export TWITCH_SCREEN_RELAY=http://127.0.0.1:8080
export TWITCH_SCREEN_DEVICE=http://<esp32-ip>
```

Use `--json` before any subcommand for compact single-line JSON output suitable for scripts.

---

## 📖 Command Reference

### 1. Direct ESP32 LAN Usage (`--device`, no relay needed)

```sh
# Read live watch state (Wi-Fi IP, synced time, weather, Chillmate sensors, FX)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> watch status

# Switch face, theme, PWM brightness (5-100), rotation (0 or seconds), units, and apply immediately
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch display --mode combined --theme solar --brightness 85 --rotation 0 --units metric --apply

# Configure Chillmate Prometheus /metrics dynamically
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch sensors --enable --url http://chillmate.local/metrics --name living-room --refresh 30

# Configure weather (open_meteo, openweathermap, weatherapi, relay, disabled)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch weather --provider open_meteo --lat 50.4547 --lon 30.5238 --city Kyiv --refresh 300

# Configure UAH/USD exchange rate (monobank, nbu, privatbank, disabled)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch fx --provider monobank --refresh 900

# Customize colors on the mutable "custom" theme
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch theme set-custom --bg '#000000' --primary '#20DDF2' --accent '#FFBC35'

# Configure timezone / 12h-24h clock / SNTP
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch clock --timezone 'EET-2EEST,M3.5.0/3,M10.5.0/4' --24h --seconds on --ntp pool.ntp.org

# Dynamically override relay target on the device without reflashing
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch relay --enable --host 192.0.2.10 --port 8099

# Force immediate background fetch or factory-reset NVS watch settings
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch refresh --sources weather,sensors,exchangeRate
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> watch reset
```

### 2. Over Relay + TCP Link (`--relay`)

When targeting the relay with multiple attached boards, pass `--connection 1` or `--device-id desk-lcd-01` (optional when only one device is connected):

```sh
# Inspect attached devices
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 devices list

# Set Twitch ingestion mode & channel dynamically
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  twitch set --mode live --channel worxbend

# Set default base dashboard (generic = Smartwatch, weather, cpu) & live Twitch override
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  dashboard set --default generic --twitch-override on

# Update ESP32 watch settings over the existing TCP link
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  watch display --mode combined --theme emerald

# Publish a manual notification card to connected screens
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  notify send --type info --title 'Hello' --body 'Updated from twitch-screen-ctl' --ttl-ms 8000
```

---

## 📄 Declarative TOML / JSON Profiles

Export your live device/relay configuration or apply an entire profile in one command:

```sh
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile apply twitch-screen-ctl/examples/desk-profile.example.toml

PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile export > my-desk-profile.json
```

See [`examples/desk-profile.example.toml`](examples/desk-profile.example.toml) for the full schema (`[relay.display]`, `[relay.twitch]`, `[watch.display]`, `[watch.clock]`, `[watch.weather]`, `[watch.sensors]`, `[watch.exchange_rate]`, `[watch.relay]`, and `[watch.custom_theme]`).

---

## 🗂️ Package Structure & Tests

```text
twitch-screen-ctl/
├── pyproject.toml                       Zero-dependency Python 3.12+ package config
├── examples/desk-profile.example.toml   Sample declarative TOML profile
├── src/twitch_screen_ctl/
│   ├── __main__.py                      Module entrypoint (`python3 -m twitch_screen_ctl`)
│   ├── cli.py                           Subcommand parser & handlers
│   ├── transport.py                     Dual-target HTTP / relay-TCP-proxy router
│   ├── client.py                        High-level API wrapper & theme helpers
│   └── profile.py                       TOML/JSON profile apply & export engine
└── tests/test_cli.py                    Unit tests with mock dual-target HTTP server
```

Run the test suite from the repository root:

```sh
PYTHONPATH=twitch-screen-ctl/src python3 -m unittest discover -s twitch-screen-ctl/tests -v
```
