# Unified Control Client (`twitch-screen-ctl`)

Pure-stdlib Python 3.12+ CLI for dynamically configuring **both** the relay server
(Twitch channel, monitoring mode, default dashboard, test notifications) **and**
the ESP32 watch display (watch face, theme, Chillmate `/metrics` sensor URL,
weather provider, UAH/USD exchange rate, clock timezone, brightness, relay endpoint)
via **direct LAN HTTP** (`--device`) or **over the existing relay TCP link** (`--relay`).

## Usage

Run directly from source without installing dependencies:

```sh
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --help
```

### Direct ESP32 over LAN (`--device`)

```sh
# Switch watch face and theme immediately
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch display --mode combined --theme solar --brightness 85 --apply

# Configure Chillmate Prometheus /metrics dynamically
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch sensors --enable --url http://<chillmate-ip>/metrics --name living-room

# Trigger immediate fetch
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
  watch refresh
```

### Over Relay + TCP Link (`--relay`)

When `--relay` is given (or `TWITCH_SCREEN_RELAY`), `twitch-screen-ctl` controls
relay Twitch/dashboard state **and** forwards all `watch` commands over the
existing persistent TSB/3 TCP connection:

```sh
# Configure monitored Twitch channel and enable Twitch display override
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  twitch set --mode live --channel worxbend
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  dashboard set --default generic --twitch-override on

# Update ESP32 watch theme & sensors over TCP (auto-selects single connected device)
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  watch display --mode combined --theme emerald

# Apply an entire TOML/JSON profile in one shot
PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 \
  profile apply twitch-screen-ctl/examples/desk-profile.example.toml
```

## Verification

```sh
PYTHONPATH=twitch-screen-ctl/src python3 -m unittest discover -s twitch-screen-ctl/tests -v
```
