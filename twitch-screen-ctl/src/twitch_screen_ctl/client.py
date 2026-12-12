"""High-level typed operations for relay management and ESP32 watch AIP-136 APIs."""
from .transport import DualTargetTransport


class ControlClient:
    """Orchestrates relay management and watch configuration over LAN HTTP or TCP bridge."""

    def __init__(self, transport: DualTargetTransport):
        self.t = transport

    # --- Relay-managed endpoints ---

    def get_twitch_monitoring(self) -> object:
        return self.t.relay_request("GET", "/twitch/monitoring")

    def set_twitch_monitoring(self, mode: str | None = None, channel: str | None = None) -> object:
        body: dict[str, object] = {}
        if mode is not None:
            body["mode"] = mode
        if channel is not None:
            body["channel"] = channel
        return self.t.relay_request("PATCH", "/twitch/monitoring", body)

    def get_dashboard(self) -> object:
        return self.t.relay_request("GET", "/display")

    def set_dashboard(
        self,
        preferred: str | None = None,
        twitch_override: bool | None = None,
    ) -> object:
        body: dict[str, object] = {}
        if preferred is not None:
            body["preferredDashboard"] = preferred
        if twitch_override is not None:
            body["twitchDisplayEnabled"] = twitch_override
        return self.t.relay_request("PATCH", "/display", body)

    def list_devices(self) -> object:
        return self.t.relay_request("GET", "/devices")

    def disconnect_device(self) -> object:
        conn = self.t.resolve_connection()
        return self.t.relay_request("POST", f"/devices/{conn}:disconnect", None)

    def send_notification(
        self,
        kind: str,
        title: str,
        body: str = "",
        ttl_ms: int | None = None,
    ) -> object:
        payload: dict[str, object] = {"type": kind, "title": title, "body": body}
        if ttl_ms is not None:
            payload["ttlMs"] = ttl_ms
        return self.t.relay_request("POST", "/notifications", payload)

    # --- Watch device endpoints (direct LAN HTTP or relay TCP tunnel) ---

    def watch_status(self) -> object:
        return self.t.watch_request("GET", "/v1/status")

    def watch_config(self) -> object:
        return self.t.watch_request("GET", "/v1/config")

    def watch_reset(self) -> object:
        return self.t.watch_request("POST", "/v1/config:reset", {})

    def watch_refresh(self, sources: list[str] | None = None) -> object:
        body: dict[str, object] = {"sources": sources} if sources else {}
        return self.t.watch_request("POST", "/v1/sources:refresh", body)

    def patch_display(self, fields: dict[str, object], apply_now: bool = False) -> object:
        path = "/v1/display:apply" if apply_now else "/v1/display"
        method = "POST" if apply_now else "PATCH"
        return self.t.watch_request(method, path, fields)

    def patch_clock(self, fields: dict[str, object]) -> object:
        return self.t.watch_request("PATCH", "/v1/clock", fields)

    def patch_weather(self, fields: dict[str, object]) -> object:
        return self.t.watch_request("PATCH", "/v1/weather", fields)

    def patch_sensors(self, fields: dict[str, object]) -> object:
        return self.t.watch_request("PATCH", "/v1/sensors", fields)

    def patch_exchange_rate(self, fields: dict[str, object]) -> object:
        return self.t.watch_request("PATCH", "/v1/exchangeRate", fields)

    def patch_relay(self, fields: dict[str, object]) -> object:
        return self.t.watch_request("PATCH", "/v1/relay", fields)

    def list_themes(self) -> object:
        return self.t.watch_request("GET", "/v1/themes")

    def get_theme(self, theme_id: str) -> object:
        return self.t.watch_request("GET", f"/v1/themes/{theme_id}")

    def patch_custom_theme(self, palette: dict[str, str]) -> object:
        return self.t.watch_request("PATCH", "/v1/themes/custom", {"palette": palette})
