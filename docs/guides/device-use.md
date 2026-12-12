# 📱 Everyday User Guide

> [!NOTE]
> **Security Boundary:** Management HTTP has no password login (`RELAY_HTTP_AUTH_*` settings are rejected at startup and Authorization headers confer no privilege). Anyone reaching HTTP can control the relay or device API; keep both on a trusted LAN, VPN, or SSH tunnel. See [migration](migration.md) and [implementation status](../implementation-status.md).

[← Guidebook](../README.md) · [Standalone Smartwatch & Config](standalone-generic.md) · [Firmware Setup](firmware-setup.md) · [`twitch-screen-ctl`](../../twitch-screen-ctl/README.md) · [Troubleshooting](troubleshooting.md)

Twitch Screen acts as an always-on round desk display. Even without a running relay, the ESP32 works as a standalone **Smartwatch** (showing time, Chillmate indoor sensors, outdoor weather, and UAH/USD exchange rate). When connected to the **Scala Relay**, it also receives **Twitch live/offline dashboards**, **DESK Weather/CPU gauges**, **adaptive notification cards**, and **centralized remote configuration** from the Admin Panel or `twitch-screen-ctl`.

---

## ⌚ Screens & Dashboard Precedence

The display controller chooses the active base screen automatically using your configured relay preferences (or smartwatch standalone settings when offline from the relay), while incoming notification cards always appear cleanly on top:

| Screen State | When It Shows | What You See |
|---|---|---|
| **Smartwatch Faces** (`clock`, `weather`, `sensors`, `combined`) | Default `Generic` base when not overridden by live Twitch, Weather, or CPU gauges | High-contrast vector watch face styled in your chosen theme (`obsidian`, `solar`, `emerald`, `crimson`, `violet`, `mono`, or `custom`) |
| **Twitch LIVE** | Relay is connected, channel is live, and `twitchDisplayEnabled` override is active | Red `LIVE` pill, ticking `h:mm:ss` uptime, viewer count, `FLW`/`MSG`/`SUB` chips, and 100 msg/min purple chat-activity edge ring |
| **Twitch OFFLINE** | `preferredDashboard: "twitch"` (or offline Twitch override) when stream is offline | Last known `FLW` / `MSG` / `SUB` counts and stream status (`OFFLINE` is a stream state, not a network error) |
| **DESK Weather / CPU Gauges** | Relay Display intent is `weather` or `cpu` with fresh relay telemetry | Horseshoe temperature gauge or concentric dual-ring host CPU & Memory gauge pushed from the relay |
| **Disconnected Orbital Fallback** | First boot or broken link before Wi-Fi/relay sync | Breathing purple/teal (or amber offline) concentric vector arcs — never blocks standalone HTTP watch faces once configured |

> [!TIP]
> You can use the Smartwatch faces (`combined`, `clock`, `weather`, `sensors`) continuously AND still receive Twitch `LIVE` screens + follow/sub/raid/chat cards when your stream goes live! Set **Preferred Dashboard = Generic** and **Twitch Override = On** in the Admin Panel or via `twitch-screen-ctl dashboard set --default generic --twitch-override on`.

---

## 🎨 Customizing Watch Faces, Themes & Brightness

Because this hardware build has no touchscreen, customization is instant and dynamic over the network — no reflashing required:

1. **Watch & Theme (Admin Panel):** Open `http://<relay-host>:8080/` in your browser, select your connected device, and use the **Watch & Theme (TCP)** card to pick the face (`combined`, `clock`, `weather`, `sensors`), theme (`obsidian`..`mono`, `custom`), brightness (`5–100%` PWM on `GPIO 15`), auto-rotate interval (`rotationSeconds`), Chillmate `/metrics` URL, weather provider, and UAH/USD FX provider.
2. **Unified CLI (`twitch-screen-ctl`) — works WITH OR WITHOUT a relay:**
   ```sh
   # Directly over LAN to the ESP32 (no relay required)
   PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --device http://<esp32-ip> \
     watch display --mode combined --theme solar --brightness 80 --apply

   # Or through the relay over TCP (also lets you set Twitch channel & dashboard)
   PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://<relay-host>:8080 \
     watch display --mode sensors --theme emerald
   PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://<relay-host>:8080 \
     twitch set --mode live --channel yourchannel
   ```
3. **Declarative Profiles:** Save your entire watch + relay setup in a TOML or JSON file (`profile export` / `profile apply`). See [`twitch-screen-ctl/README.md`](../../twitch-screen-ctl/README.md).

Settings changed via the Watch HTTP API (`:80`) or Watch TCP RPC (`0x2D`/`0x07`) are written directly to ESP32 NVS (`ts_watch`) and survive power cycles. Only Wi-Fi credentials (`WIFI_SSID`, `WIFI_PASSWORD`) and default compile-time fallbacks remain in `src/credentials.h`. You can even dynamically override the relay address via `/v1/relay` without reflashing.

---

## 📊 Reading the Live Twitch Dashboard

| Element | Meaning |
|---|---|
| Red `LIVE` pill | Relay reports the monitored stream is live |
| `h:mm:ss` timer | Stream uptime; ticks locally every second and re-anchors on telemetry broadcasts |
| Large viewer count | Most recent viewer count delivered by the relay |
| `FLW` chip | Most recently observed total follower count (`--` when unavailable) |
| `MSG` chip | Non-bot chat messages observed since the last stream start |
| `SUB` chip | Most recently observed total subscriber count (`--` when unavailable) |
| Purple edge ring | Chat rate (0–100+ messages per minute); activity gauge, not a goal bar |

Counts compact with `K`, `M`, `B` suffixes (`1234` → `1.2K`). Telemetry pushes every 5 seconds by default; restarting the relay resets in-memory `MSG` counters.

---

## 💌 Understanding Notification Cards

| Card | Accent | What It Shows |
|---|---|---|
| `STREAM LIVE` / `STREAM ENDED` | Green / Slate | Stream lifecycle transitions |
| `FOLLOW` | Purple | Follower display name |
| `SUB` / `GIFT` | Gold / Pink | Subscriber/gifter, tier, months/count |
| `RAID` | Red | Raider name and viewer count |
| `CHAT` | Cyan | Chatter and message (hidden by default; toggle `RELAY_CHAT_NOTIFICATIONS`) |
| `BITS` | Light purple | Chatter and Bits count |
| `INFO` / `MESSAGE` / `WARNING` / `ALERT` | Kind-specific | Manual HTTP cards or Linux Companion desktop notifications |

- **Queue & adaptive pacing:** Firmware holds 1 active card + 8 waiting cards in FIFO order. Native Twitch chat speeds up under backlog (**2.5 s** quiet, **500 ms** with 1–2 waiting, **250 ms** with 3+ waiting); explicit HTTP durations (`100–30000 ms`, default `8000 ms`) are honored without acceleration. `WARNING`/`ALERT` cards flash to catch attention.
- **ASCII folding:** The display font renders printable ASCII; emoji and non-Latin characters are safely folded/substituted and long strings end with `...`.

---

## 🔄 Power, Hardware Buttons & Connection Recovery

- **EN / Reset button** (accessible by removing the enclosure base): restarts the ESP32.
- **BOOT button**: hold with Reset only when entering USB serial download mode for flashing.
- **Automatic TCP backoff:** If the relay drops or Wi-Fi fluctuates, the firmware keeps running your smartwatch face locally and reconnects automatically using exponential backoff up to 30 seconds (plus jitter). When reconnecting to the same relay run within its in-memory history (**64 non-chat + 16 chat** cards), missed cards replay without entrance animations. Rebooting the ESP32 or restarting the relay clears replay positions.

---

## ✅ Daily Health Checks

From a trusted computer on your LAN:

```sh
# Check ESP32 standalone watch status, Wi-Fi IP, Chillmate/weather/FX fetch errors
curl --fail-with-body http://<esp32-ip>/v1/status

# Check relay readiness and connected devices
curl --fail-with-body http://127.0.0.1:8080/api/v1/status
curl --fail-with-body http://127.0.0.1:8080/api/v1/devices
```

Anyone reaching HTTP can control the relay or device API on port `80`/`8080`. Keep both management HTTP listeners and plain TCP `8099` strictly inside a trusted LAN, VPN, or SSH tunnel.

Next stops: [Standalone Smartwatch & AIP-136 Guide](standalone-generic.md) · [`twitch-screen-ctl` CLI](../../twitch-screen-ctl/README.md) · [Troubleshooting](troubleshooting.md)
