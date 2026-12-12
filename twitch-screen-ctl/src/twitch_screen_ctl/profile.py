"""Declarative TOML/JSON profile application and export."""
import json
from pathlib import Path
import tomllib

from .client import ControlClient
from .transport import ControlError


def load_profile(path: Path) -> dict:
    raw = path.read_bytes()
    if len(raw) > 32768:
        raise ControlError("Profile file exceeds 32 KiB.")
    if path.suffix.lower() == ".json":
        data = json.loads(raw.decode("utf-8"))
    else:
        data = tomllib.loads(raw.decode("utf-8"))
    if not isinstance(data, dict):
        raise ControlError("Profile root must be a table/object.")
    return data


def apply_profile(client: ControlClient, profile: dict) -> dict[str, object]:
    results: dict[str, object] = {}

    relay = profile.get("relay")
    if isinstance(relay, dict):
        if not client.t.has_relay:
            results["relaySkipped"] = "No --relay configured; skipped [relay.*] sections."
        else:
            display = relay.get("display")
            if isinstance(display, dict) and display:
                results["relay.display"] = client.set_dashboard(
                    preferred=display.get("preferredDashboard"),
                    twitch_override=display.get("twitchDisplayEnabled"),
                )
            twitch = relay.get("twitch")
            if isinstance(twitch, dict) and twitch:
                results["relay.twitch"] = client.set_twitch_monitoring(
                    mode=twitch.get("mode"),
                    channel=twitch.get("channel"),
                )

    watch = profile.get("watch")
    if isinstance(watch, dict):
        custom = watch.get("custom_theme") or watch.get("customTheme")
        if isinstance(custom, dict) and custom:
            results["watch.customTheme"] = client.patch_custom_theme(custom)
        if isinstance(watch.get("display"), dict) and watch["display"]:
            results["watch.display"] = client.patch_display(watch["display"])
        if isinstance(watch.get("clock"), dict) and watch["clock"]:
            results["watch.clock"] = client.patch_clock(watch["clock"])
        if isinstance(watch.get("weather"), dict) and watch["weather"]:
            results["watch.weather"] = client.patch_weather(watch["weather"])
        if isinstance(watch.get("sensors"), dict) and watch["sensors"]:
            results["watch.sensors"] = client.patch_sensors(watch["sensors"])
        fx = watch.get("exchange_rate") or watch.get("exchangeRate")
        if isinstance(fx, dict) and fx:
            results["watch.exchangeRate"] = client.patch_exchange_rate(fx)
        if isinstance(watch.get("relay"), dict) and watch["relay"]:
            results["watch.relay"] = client.patch_relay(watch["relay"])

    return results


def export_profile(client: ControlClient) -> dict[str, object]:
    out: dict[str, object] = {}
    if client.t.has_relay:
        disp = client.get_dashboard()
        mon = client.get_twitch_monitoring()
        desired = mon.get("desired", {}) if isinstance(mon, dict) else {}
        out["relay"] = {
            "display": {
                "preferredDashboard": disp.get("preferredDashboard"),
                "twitchDisplayEnabled": disp.get("twitchDisplayEnabled"),
            } if isinstance(disp, dict) else {},
            "twitch": {
                "mode": desired.get("mode"),
                "channel": desired.get("channel"),
            },
        }
    cfg = client.watch_config()
    if isinstance(cfg, dict):
        palette = (cfg.get("customTheme") or {}).get("palette", {})
        weather = dict(cfg.get("weather") or {})
        weather.pop("apiKeySet", None)
        out["watch"] = {
            "display": cfg.get("display", {}),
            "clock": cfg.get("clock", {}),
            "weather": weather,
            "sensors": cfg.get("sensors", {}),
            "exchangeRate": cfg.get("exchangeRate", {}),
            "relay": cfg.get("relay", {}),
            "customTheme": palette,
        }
    return out
