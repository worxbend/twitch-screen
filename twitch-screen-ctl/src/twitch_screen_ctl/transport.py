"""HTTP transport for direct ESP32 LAN access and relay TCP-tunneled access."""
from dataclasses import dataclass
import json
import urllib.error
from urllib.parse import urlsplit
import urllib.request


class ControlError(RuntimeError):
    """Raised on transport, validation, or remote API failure without echoing secrets."""

    def __init__(self, message: str, status: int | None = None, payload: object = None):
        super().__init__(message)
        self.status = status
        self.payload = payload


def validate_base_url(url: str) -> str:
    if not isinstance(url, str) or not url.strip():
        raise ControlError("Endpoint URL must be non-empty.")
    cleaned = url.strip().rstrip("/")
    parsed = urlsplit(cleaned)
    if parsed.scheme not in ("http", "https") or not parsed.hostname:
        raise ControlError("Endpoint URL must use http:// or https:// with a host.")
    if parsed.username is not None or parsed.password is not None or parsed.query or parsed.fragment:
        raise ControlError("Endpoint URL must not include credentials, query, or fragment.")
    return cleaned


@dataclass
class DualTargetTransport:
    """Routes relay and watch requests over either relay HTTP+TCP or direct device HTTP."""

    relay_url: str | None = None
    device_url: str | None = None
    connection: int | None = None
    device_id: str | None = None
    timeout: float = 8.0

    def __post_init__(self) -> None:
        if self.relay_url:
            self.relay_url = validate_base_url(self.relay_url)
        if self.device_url:
            self.device_url = validate_base_url(self.device_url)
        if not self.relay_url and not self.device_url:
            raise ControlError(
                "Specify --device URL (or TWITCH_SCREEN_DEVICE) or --relay URL (or TWITCH_SCREEN_RELAY)."
            )

    @property
    def has_relay(self) -> bool:
        return self.relay_url is not None

    def request_raw(self, base: str, method: str, path: str, body: dict | None = None) -> object:
        url = f"{base}{path}"
        headers = {"Accept": "application/json", "Cache-Control": "no-store"}
        data: bytes | None = None
        if body is not None or method in ("PATCH", "POST", "PUT"):
            headers["Content-Type"] = "application/json"
            data = json.dumps({} if body is None else body).encode("utf-8")

        req = urllib.request.Request(url, data=data, headers=headers, method=method)
        try:
            with urllib.request.urlopen(req, timeout=self.timeout) as resp:
                raw = resp.read().decode("utf-8", errors="replace")
                return json.loads(raw) if raw else {}
        except urllib.error.HTTPError as exc:
            raw = exc.read().decode("utf-8", errors="replace")
            payload = None
            msg = f"HTTP {exc.code} from {path}"
            try:
                payload = json.loads(raw) if raw else None
                if isinstance(payload, dict):
                    if isinstance(payload.get("error"), dict) and "message" in payload["error"]:
                        msg = f"HTTP {exc.code}: {payload['error']['message']}"
                    elif isinstance(payload.get("error"), str):
                        msg = f"HTTP {exc.code}: {payload['error']}"
            except ValueError:
                pass
            raise ControlError(msg, status=exc.code, payload=payload) from None
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            raise ControlError(f"Request failed for {path}: {exc}") from None

    def relay_request(self, method: str, api_path: str, body: dict | None = None) -> object:
        if not self.relay_url:
            raise ControlError("This command requires a relay target (--relay or TWITCH_SCREEN_RELAY).")
        return self.request_raw(self.relay_url, method, f"/api/v1{api_path}", body)

    def resolve_connection(self) -> int:
        if self.connection is not None:
            return self.connection
        resp = self.relay_request("GET", "/devices")
        devices = resp.get("devices", []) if isinstance(resp, dict) else []
        if self.device_id:
            matched = [d for d in devices if d.get("device") == self.device_id]
            if not matched:
                raise ControlError(f"No connected device matches --device-id '{self.device_id}'.")
            return int(matched[0]["connection"])
        if len(devices) == 1:
            return int(devices[0]["connection"])
        if not devices:
            raise ControlError("Relay has no connected devices. Connect a device or use --device for direct LAN.")
        names = ", ".join(f"#{d.get('connection')}:{d.get('device')}" for d in devices)
        raise ControlError(f"Multiple devices connected ({names}); specify --connection or --device-id.")

    def watch_request(
        self,
        method: str,
        v1_path: str,
        body: dict | None = None,
        update_mask: list[str] | None = None,
    ) -> object:
        query = f"?updateMask={','.join(update_mask)}" if update_mask else ""
        if self.device_url:
            return self.request_raw(self.device_url, method, f"{v1_path}{query}", body)
        conn = self.resolve_connection()
        suffix = v1_path.removeprefix("/v1")
        return self.relay_request(method, f"/devices/{conn}/watch{suffix}{query}", body)
