"""Command-line interface for dynamic Twitch Screen & relay configuration."""
import argparse
import json
import os
from pathlib import Path
import sys

from . import __version__
from .client import ControlClient
from .profile import apply_profile, export_profile, load_profile
from .transport import ControlError, DualTargetTransport


def _bool_arg(value: str) -> bool:
    low = value.strip().lower()
    if low in ("on", "true", "1", "yes"):
        return True
    if low in ("off", "false", "0", "no"):
        return False
    raise argparse.ArgumentTypeError(f"Expected on/off or true/false, got '{value}'.")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="twitch-screen-ctl",
        description="Configure Twitch Screen watch UI, themes, Chillmate sensors, weather, FX, and relay Twitch monitoring.",
    )
    parser.add_argument("--version", action="version", version=__version__)
    parser.add_argument("--relay", default=os.environ.get("TWITCH_SCREEN_RELAY"), help="Relay base URL (e.g. http://127.0.0.1:8080)")
    parser.add_argument("--device", default=os.environ.get("TWITCH_SCREEN_DEVICE"), help="Direct ESP32 base URL (e.g. http://192.168.1.50)")
    parser.add_argument("--connection", type=int, default=None, help="Target device connection ID when using --relay")
    parser.add_argument("--device-id", default=None, help="Target device ID when using --relay")
    parser.add_argument("--json", action="store_true", help="Compact single-line JSON output")

    top = parser.add_subparsers(dest="group", required=True)

    # --- twitch ---
    p_twitch = top.add_parser("twitch", help="Relay Twitch channel monitoring (requires --relay)")
    sub_tw = p_twitch.add_subparsers(dest="action", required=True)
    sub_tw.add_parser("get")
    tw_set = sub_tw.add_parser("set")
    tw_set.add_argument("--mode", choices=("disabled", "simulated", "live"))
    tw_set.add_argument("--channel")

    # --- dashboard ---
    p_dash = top.add_parser("dashboard", help="Relay default dashboard intent (requires --relay)")
    sub_dash = p_dash.add_subparsers(dest="action", required=True)
    sub_dash.add_parser("get")
    dash_set = sub_dash.add_parser("set")
    dash_set.add_argument("--default", dest="preferred", choices=("generic", "weather", "cpu"))
    dash_set.add_argument("--twitch-override", type=_bool_arg)

    # --- devices ---
    p_dev = top.add_parser("devices", help="List or disconnect relay-attached devices (requires --relay)")
    sub_dev = p_dev.add_subparsers(dest="action", required=True)
    sub_dev.add_parser("list")
    sub_dev.add_parser("disconnect")

    # --- notify ---
    p_ntf = top.add_parser("notify", help="Send test or custom notification card via relay (requires --relay)")
    sub_ntf = p_ntf.add_subparsers(dest="action", required=True)
    ntf_send = sub_ntf.add_parser("send")
    ntf_send.add_argument("--type", dest="kind", required=True)
    ntf_send.add_argument("--title", required=True)
    ntf_send.add_argument("--body", default="")
    ntf_send.add_argument("--ttl-ms", type=int)

    # --- profile ---
    p_prof = top.add_parser("profile", help="Apply or export declarative TOML/JSON configuration profiles")
    sub_prof = p_prof.add_subparsers(dest="action", required=True)
    prof_apply = sub_prof.add_parser("apply")
    prof_apply.add_argument("path", type=Path)
    sub_prof.add_parser("export")

    # --- watch ---
    p_watch = top.add_parser("watch", help="Watch faces, theme, sensors, weather, FX, clock & relay config (LAN HTTP or relay TCP)")
    sub_w = p_watch.add_subparsers(dest="action", required=True)
    sub_w.add_parser("status")
    sub_w.add_parser("config")
    sub_w.add_parser("reset")

    w_disp = sub_w.add_parser("display")
    w_disp.add_argument("--mode", choices=("clock", "weather", "sensors", "combined"))
    w_disp.add_argument("--theme")
    w_disp.add_argument("--brightness", type=int)
    w_disp.add_argument("--rotation", type=int)
    w_disp.add_argument("--units", choices=("metric", "imperial"))
    w_disp.add_argument("--apply", action="store_true", help="Invoke AIP-136 POST /v1/display:apply")

    w_theme = sub_w.add_parser("theme")
    sub_th = w_theme.add_subparsers(dest="theme_action", required=True)
    sub_th.add_parser("list")
    th_get = sub_th.add_parser("get")
    th_get.add_argument("id")
    th_custom = sub_th.add_parser("set-custom")
    for token in ("bg", "surface", "primary", "secondary", "accent", "text", "muted"):
        th_custom.add_argument(f"--{token}")

    w_clk = sub_w.add_parser("clock")
    w_clk.add_argument("--timezone")
    g_24 = w_clk.add_mutually_exclusive_group()
    g_24.add_argument("--24h", dest="use24h", action="store_true", default=None)
    g_24.add_argument("--12h", dest="use24h", action="store_false")
    w_clk.add_argument("--seconds", type=_bool_arg)
    w_clk.add_argument("--ntp")

    w_wx = sub_w.add_parser("weather")
    w_wx.add_argument("--provider", choices=("open_meteo", "openweathermap", "weatherapi", "relay", "disabled"))
    w_wx.add_argument("--lat", type=float)
    w_wx.add_argument("--lon", type=float)
    w_wx.add_argument("--city")
    g_key = w_wx.add_mutually_exclusive_group()
    g_key.add_argument("--api-key")
    g_key.add_argument("--clear-api-key", action="store_true")
    w_wx.add_argument("--refresh", type=int)

    w_sen = sub_w.add_parser("sensors")
    g_sen = w_sen.add_mutually_exclusive_group()
    g_sen.add_argument("--enable", dest="enabled", action="store_true", default=None)
    g_sen.add_argument("--disable", dest="enabled", action="store_false")
    w_sen.add_argument("--url", help="Chillmate Prometheus metrics endpoint (e.g. http://chillmate.local/metrics)")
    w_sen.add_argument("--name", dest="sensor_name")
    w_sen.add_argument("--mac", dest="sensor_mac")
    w_sen.add_argument("--refresh", type=int)

    w_fx = sub_w.add_parser("fx")
    w_fx.add_argument("--provider", choices=("monobank", "nbu", "privatbank", "disabled"))
    w_fx.add_argument("--refresh", type=int)

    w_rel = sub_w.add_parser("relay")
    g_rel = w_rel.add_mutually_exclusive_group()
    g_rel.add_argument("--enable", dest="enabled", action="store_true", default=None)
    g_rel.add_argument("--disable", dest="enabled", action="store_false")
    w_rel.add_argument("--host")
    w_rel.add_argument("--port", type=int)

    w_ref = sub_w.add_parser("refresh")
    w_ref.add_argument("--sources", help="Comma-separated subset: weather,sensors,exchangeRate")

    return parser


def _dispatch(args: argparse.Namespace, client: ControlClient) -> object:
    if args.group == "twitch":
        if args.action == "get":
            return client.get_twitch_monitoring()
        if args.mode is None and args.channel is None:
            raise ControlError("Specify --mode and/or --channel.")
        return client.set_twitch_monitoring(args.mode, args.channel)

    if args.group == "dashboard":
        if args.action == "get":
            return client.get_dashboard()
        if args.preferred is None and args.twitch_override is None:
            raise ControlError("Specify --default and/or --twitch-override.")
        return client.set_dashboard(args.preferred, args.twitch_override)

    if args.group == "devices":
        return client.list_devices() if args.action == "list" else client.disconnect_device()

    if args.group == "notify":
        return client.send_notification(args.kind, args.title, args.body, args.ttl_ms)

    if args.group == "profile":
        if args.action == "export":
            return export_profile(client)
        return apply_profile(client, load_profile(args.path))

    # --- watch ---
    act = args.action
    if act == "status":
        return client.watch_status()
    if act == "config":
        return client.watch_config()
    if act == "reset":
        return client.watch_reset()
    if act == "refresh":
        sources = [s.strip() for s in args.sources.split(",") if s.strip()] if args.sources else None
        return client.watch_refresh(sources)

    if act == "display":
        fields: dict[str, object] = {}
        if args.mode is not None:
            fields["mode"] = args.mode
        if args.theme is not None:
            fields["theme"] = args.theme
        if args.brightness is not None:
            fields["brightness"] = args.brightness
        if args.rotation is not None:
            fields["rotationSeconds"] = args.rotation
        if args.units is not None:
            fields["units"] = args.units
        if not fields and not args.apply:
            return client.t.watch_request("GET", "/v1/display")
        return client.patch_display(fields, apply_now=args.apply)

    if act == "theme":
        if args.theme_action == "list":
            return client.list_themes()
        if args.theme_action == "get":
            return client.get_theme(args.id)
        pal = {
            k: getattr(args, k)
            for k in ("bg", "surface", "primary", "secondary", "accent", "text", "muted")
            if getattr(args, k) is not None
        }
        if not pal:
            raise ControlError("Specify at least one palette color flag (e.g. --primary #20DDF2).")
        return client.patch_custom_theme(pal)

    if act == "clock":
        fields = {}
        if args.timezone is not None:
            fields["timezone"] = args.timezone
        if args.use24h is not None:
            fields["use24h"] = args.use24h
        if args.seconds is not None:
            fields["showSeconds"] = args.seconds
        if args.ntp is not None:
            fields["ntpServer"] = args.ntp
        return client.patch_clock(fields) if fields else client.t.watch_request("GET", "/v1/clock")

    if act == "weather":
        fields = {}
        if args.provider is not None:
            fields["provider"] = args.provider
        if args.lat is not None:
            fields["latitude"] = args.lat
        if args.lon is not None:
            fields["longitude"] = args.lon
        if args.city is not None:
            fields["city"] = args.city
        if args.api_key is not None:
            fields["apiKey"] = args.api_key
        elif args.clear_api_key:
            fields["apiKey"] = ""
        if args.refresh is not None:
            fields["refreshSeconds"] = args.refresh
        return client.patch_weather(fields) if fields else client.t.watch_request("GET", "/v1/weather")

    if act == "sensors":
        fields = {}
        if args.enabled is not None:
            fields["enabled"] = args.enabled
        if args.url is not None:
            fields["url"] = args.url
        if args.sensor_name is not None:
            fields["sensorName"] = args.sensor_name
        if args.sensor_mac is not None:
            fields["sensorMac"] = args.sensor_mac
        if args.refresh is not None:
            fields["refreshSeconds"] = args.refresh
        return client.patch_sensors(fields) if fields else client.t.watch_request("GET", "/v1/sensors")

    if act == "fx":
        fields = {}
        if args.provider is not None:
            fields["provider"] = args.provider
        if args.refresh is not None:
            fields["refreshSeconds"] = args.refresh
        return client.patch_exchange_rate(fields) if fields else client.t.watch_request("GET", "/v1/exchangeRate")

    if act == "relay":
        fields = {}
        if args.enabled is not None:
            fields["enabled"] = args.enabled
        if args.host is not None:
            fields["host"] = args.host
        if args.port is not None:
            fields["port"] = args.port
        return client.patch_relay(fields) if fields else client.t.watch_request("GET", "/v1/relay")

    raise ControlError(f"Unsupported command: {args.group} {act}")


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        transport = DualTargetTransport(
            relay_url=args.relay,
            device_url=args.device,
            connection=args.connection,
            device_id=args.device_id,
        )
        result = _dispatch(args, ControlClient(transport))
        if args.json:
            print(json.dumps(result, separators=(",", ":")))
        else:
            print(json.dumps(result, indent=2))
        return 0
    except (ControlError, OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
