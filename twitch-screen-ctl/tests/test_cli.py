"""Tests for twitch-screen-ctl dual-target CLI and profile application."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import io
import json
from pathlib import Path
import tempfile
import threading
import unittest
from contextlib import redirect_stdout

from twitch_screen_ctl.cli import main


class _RecorderHandler(BaseHTTPRequestHandler):
    records = []
    mode = "relay"

    def do_GET(self):
        self._handle("GET")

    def do_PATCH(self):
        self._handle("PATCH")

    def do_POST(self):
        self._handle("POST")

    def _handle(self, method):
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(length) if length > 0 else b""
        if method in ("PATCH", "POST"):
            ctype = self.headers.get("Content-Type", "")
            if not ctype.startswith("application/json"):
                self.send_response(415)
                self.end_headers()
                self.wfile.write(b'{"error":"Content-Type required"}')
                return
        body = json.loads(raw.decode("utf-8")) if raw else None
        self.records.append((method, self.path, body))

        if self.mode == "relay" and self.path == "/api/v1/devices":
            resp = {"devices": [{"connection": 7, "device": "lcd-01"}]}
        elif self.path.endswith("/twitch/monitoring"):
            resp = {"desired": {"mode": "live", "channel": "worxbend"}}
        elif self.path.endswith("/display"):
            resp = {"mode": "combined", "theme": "solar"}
        else:
            resp = {"ok": True, "path": self.path, "echo": body}

        out = json.dumps(resp).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(out)))
        self.end_headers()
        self.wfile.write(out)

    def log_message(self, format, *args):
        return


def _start_server(mode):
    class Handler(_RecorderHandler):
        pass

    Handler.records = []
    Handler.mode = mode
    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server, Handler.records, f"http://127.0.0.1:{server.server_port}"


class ControlCliTests(unittest.TestCase):
    def test_direct_device_watch_commands_and_relay_guard(self):
        srv, records, url = _start_server("device")
        try:
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = main(["--device", url, "--json", "watch", "sensors", "--enable",
                           "--url", "http://chillmate.local/metrics", "--name", "living-room"])
            self.assertEqual(rc, 0)
            self.assertEqual(records[-1], ("PATCH", "/v1/sensors", {
                "enabled": True,
                "url": "http://chillmate.local/metrics",
                "sensorName": "living-room",
            }))

            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = main(["--device", url, "watch", "theme", "set-custom", "--primary", "#112233"])
            self.assertEqual(rc, 0)
            self.assertEqual(records[-1], ("PATCH", "/v1/themes/custom", {"palette": {"primary": "#112233"}}))

            # Relay-only command fails cleanly when only --device is passed
            rc = main(["--device", url, "twitch", "set", "--mode", "live", "--channel", "worxbend"])
            self.assertEqual(rc, 2)
        finally:
            srv.shutdown()
            srv.server_close()

    def test_relay_mode_controls_twitch_and_tunnels_watch_over_tcp_routes(self):
        srv, records, url = _start_server("relay")
        try:
            rc = main(["--relay", url, "twitch", "set", "--mode", "live", "--channel", "worxbend"])
            self.assertEqual(rc, 0)
            self.assertEqual(records[-1], ("PATCH", "/api/v1/twitch/monitoring", {"mode": "live", "channel": "worxbend"}))

            rc = main(["--relay", url, "watch", "fx", "--provider", "nbu", "--refresh", "600"])
            self.assertEqual(rc, 0)
            self.assertEqual(records[1], ("GET", "/api/v1/devices", None))
            self.assertEqual(records[-1], ("PATCH", "/api/v1/devices/7/watch/exchangeRate", {
                "provider": "nbu",
                "refreshSeconds": 600,
            }))

            rc = main(["--relay", url, "watch", "refresh"])
            self.assertEqual(rc, 0)
            self.assertEqual(records[-1], ("POST", "/api/v1/devices/7/watch/sources:refresh", {}))
        finally:
            srv.shutdown()
            srv.server_close()

    def test_profile_apply_configures_both_relay_and_watch(self):
        srv, records, url = _start_server("relay")
        try:
            with tempfile.TemporaryDirectory() as tmp:
                prof = Path(tmp) / "desk.toml"
                prof.write_text(
                    '[relay.display]\npreferredDashboard = "generic"\ntwitchDisplayEnabled = false\n\n'
                    '[relay.twitch]\nmode = "simulated"\nchannel = "demo"\n\n'
                    '[watch.display]\nmode = "combined"\ntheme = "emerald"\n\n'
                    '[watch.sensors]\nenabled = true\nurl = "http://chillmate.local/metrics"\n',
                    encoding="utf-8",
                )
                rc = main(["--relay", url, "profile", "apply", str(prof)])
                self.assertEqual(rc, 0)
            paths = [(m, p) for m, p, _ in records]
            self.assertIn(("PATCH", "/api/v1/display"), paths)
            self.assertIn(("PATCH", "/api/v1/twitch/monitoring"), paths)
            self.assertIn(("PATCH", "/api/v1/devices/7/watch/display"), paths)
            self.assertIn(("PATCH", "/api/v1/devices/7/watch/sensors"), paths)
        finally:
            srv.shutdown()
            srv.server_close()


if __name__ == "__main__":
    unittest.main()
