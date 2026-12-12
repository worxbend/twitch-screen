# 💜 Contributing to Twitch Screen

Thanks for helping make this round desk display easier to build, configure, test, and understand. A clear bug report, a measured hardware fit, a protocol test, or an accurate documentation update is valuable work.

## 🧭 Choose a workbench

| Area | Start with | Main tools |
|---|---|---|
| Relay, Twitch integration, Watch TCP proxy & HTTP API | [Developer guide](docs/guides/development.md), [Relay README](twitch-screen-relay/README.md) | Mill, Scala 3, JDK 25, Node.js (panel tests) |
| Firmware, smartwatch vector UI, AIP-136 HTTP `:80` & TSB/3 | [Firmware README](twitch-screen-firmware/README.md), [TSB/3 specification](twitch-screen-firmware/docs/PROTOCOL.md), [Watch API](docs/reference/watch-api.md) | PlatformIO 6.1.18, C++, LVGL 9 |
| Unified Control CLI & declarative profiles | [Control CLI README](twitch-screen-ctl/README.md) | Python 3.12+ (pure stdlib) |
| Linux desktop notification & CPU/RAM companion | [Companion README](twitch-screen-client/README.md) | Python 3.12+, `dbus-fast`, HTTPX, `dbus-daemon` |
| Enclosure and print fit | [CAD README](twitch-screen-cad-design/README.md), [Measurement checklist](twitch-screen-cad-design/docs/measurement_checklist.md) | FreeCAD 1.1.3, Blender 5.2 |
| Static product landing page | [Site README](site/README.md) | Python 3.12+, Playwright (test-only) |
| Tutorials, guides & API reference | [Guidebook](docs/README.md), [Documentation maintenance](docs/maintaining-documentation.md) | Markdown aligned with checked-in source |

## 📋 Before changing things

1. Read the relevant guide, architecture overview, and source files. Older wave notes can describe superseded behavior.
2. For a large feature or wire change, open an [issue](https://github.com/worxbend/twitch-screen/issues) describing the problem and proposed design.
3. Work on a short-lived branch targeting the intended base branch.
4. Keep unrelated fixes and cosmetic reformatting in separate commits.

See the [licensing map](LICENSE.md) for original contributions (MIT software, CC BY 4.0 docs/media, CERN-OHL-P-2.0 hardware). Unresolved third-party dependency, artwork, font, photo, and CAD-reference rights remain excluded from release clearance until audited.

## 🔍 Make the change reviewable

- Give each pull request one focused purpose, stating the problem, new behavior, and exact verification commands run.
- Add regression tests at the layer that owns the behavior (MUnit for relay Scala, PlatformIO native tests for firmware C++, `unittest` for CLI/companion/site/tools, `node --test` for panel JS).
- For firmware UI changes, distinguish host LVGL memory-framebuffer captures from real LCD photos/videos, and name your exact board and display module.
- For CAD changes, include changed `parameters.json` values, regenerated exports, validation reports, and physical caliper/print-fit notes.
- Update documentation alongside behavior, CLI, or HTTP/TCP schema changes. Keep `twitch-screen-firmware/docs/PROTOCOL.md` V1–V20 vectors and `protocol/` fixtures synchronized. Record major design trade-offs under [`docs/decisions/`](docs/decisions/README.md).

## 🧪 Run the relevant checks

See the [developer guide](docs/guides/development.md) for prerequisites and complete commands, and [`.github/workflows/ci.yml`](.github/workflows/ci.yml) for authoritative CI gates.

| Change | Verification to run |
|---|---|
| **Relay (`twitch-screen-relay/`)** | `./mill --no-server compile`, `./mill --no-server -j 1 test.testForked`, `./mill mill.scalalib.scalafmt/checkFormatAll`, panel Node tests, `python3 tools/audit_relay_dependencies.py` |
| **Firmware (`twitch-screen-firmware/`)** | Sequential `pio test` across `native`, `native-sanitized`, `native-lvgl`, `native-lvgl-base`, `native-generic`; build `native-runtime-peer` and `pio run -e esp32dev` |
| **Protocol / Shared contracts** | `python3 tools/check_protocol_vectors.py`, `python3 tools/check_desk_contract.py` |
| **Control CLI (`twitch-screen-ctl/`)** | `PYTHONPATH=twitch-screen-ctl/src python3 -m unittest discover -s twitch-screen-ctl/tests -v` |
| **Linux Companion (`twitch-screen-client/`)** | Source & wheel tests in isolated hash-locked `.venv`, `check_package.py`, CLI `check-config` |
| **Container** | `python3 tools/compose.py --env-file twitch-screen-relay/.env.example config`, Docker build & `tools/smoke_container.py` |
| **CAD (`twitch-screen-cad-design/`)** | Script syntax plus FreeCAD/trimesh geometry, export, assembly & wall checks when geometry changes |
| **Static site (`site/`)** | `python3 -m unittest discover -s site/tests -v` + `verify_artifact.py` |
| **Documentation** | `python3 -m unittest discover -s tools/tests -v`, relative links & `#anchor` resolution, command & schema accuracy against source |

Report honestly what ran and what stayed untested: a clean compile or host test pass does not prove physical LCD rendering, printed fit, or live Twitch consent.

## 🔐 Keep local and private files local

Never commit or paste Wi-Fi credentials, Twitch tokens, client secrets, Chillmate/LAN private IPs, or personal `.env` files. Use placeholders (`<esp32-ip>`, `http://chillmate.local/metrics`) in examples and redact captured logs or screenshots.

The repository ignores `.env*` overrides, `twitch-screen-firmware/src/credentials.h`, build directories, `.venv*`, and logs. CAD `output/` meshes and preview renders are intentionally committed; generated galleries/manifests/zips are excluded. See [`.gitignore`](.gitignore).

## 🐛 Report a problem with evidence

Include the commit SHA, OS, component, exact command, expected outcome, and observed outcome. Firmware issues should identify board/display hardware, wiring, and redacted 115200-baud serial logs. Relay issues should include ingestion mode (`disabled`, `simulated`, or `live`) and redact all tokens/secrets.

Do not post secrets in public issues. Use GitHub private vulnerability reporting when enabled, or ask the maintainer for a private channel first.

## 🤖 Agent-assisted contributions

Follow [`AGENTS.md`](AGENTS.md) at all times alongside the component build rules, including verification gates, credential/IP privacy, and commit/release boundaries. Verify generated docs, links, and commands with the same rigor as code.
