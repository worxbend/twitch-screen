# Implementation status

`allSoftwareVerified: false`; `productAccepted: false`. This repository contains working software components and nominal CAD models, not complete physical LCD, hardware soak, enclosure print-fit, live Twitch account, desktop, or distribution-rights acceptance.

## Current Software Checkpoint: Smartwatch Vector UI, AIP-136 HTTP/TCP Config & `twitch-screen-ctl`

- **Firmware (`twitch-screen-firmware/`):** Replaced legacy photo-download/JPEG Generic screens with a pure-vector **Smartwatch UI** (`ui_watch.cpp`: `clock`, `weather`, `sensors`, `combined` circular LVGL faces), 6 built-in themes + mutable NVS-persisted `custom` palette (`watch_config.cpp`), LEDC PWM backlight dimming (`GPIO 15`, `lv_port.cpp`), Chillmate Prometheus `/metrics` & weather/UAH-USD FX providers (`watch_providers.cpp`), embedded AIP-136 HTTP `:80` server (`watch_service.cpp`, `watch_api.cpp`), and additive `0x2D`/`0x07` Watch RPC TCP framing (`watch_tcp.cpp`) alongside Twitch dashboards, DESK/1 widgets, and 8-card FIFO notifications.
  - Verified in host builds (`native` 13/13, `native-sanitized` 13/13, `native-lvgl` 2/2, `native-lvgl-base` 2/2, `native-generic` 3/3) and `pio run -e esp32dev` (RAM 23.9%, Flash 47.7%); physical LCD pixels, Chillmate LAN traffic, and real hardware soak remain separate connected-board observations.
- **Relay (`twitch-screen-relay/`):** Added `WatchRpcCodec.scala`, `WatchRpcSession.scala`, `WatchConfigApi.scala` (`/api/v1/devices/{connection}/watch/...`), and the **Watch & Theme (TCP)** card in `resources/admin/panel.{html,js}`.
  - Verified via `./mill --no-server -j 1 test.testForked` (137/137 MUnit suites including `WatchRpcCodecSuite` & `WatchConfigTcpSuite`), `scalafmt/checkFormatAll`, `panel_authority.cjs`, `panel_epoch.cjs`, and relay-tool tests.
- **Control CLI (`twitch-screen-ctl/`):** Added pure-stdlib Python 3.12+ CLI supporting direct LAN `--device` HTTP, `--relay` TCP proxy control (watch, Twitch channel, dashboard, notifications), and declarative TOML/JSON profiles (`tests/test_cli.py` 3/3 OK).

---

## Historical tag checkpoint: v0.1.0-beta.1 source preview

`allSoftwareVerified: false`; `productAccepted: false`. At the earlier `v0.1.0-beta.1` source
checkpoint (prior to replacing the photo-based Generic screen with the vector Smartwatch UI):
the scoped photo-Generic fixes were built and observed on an authorized ESP32 WROOM.
Historical wave results below describe their own frozen artifacts and missing
prerequisites at that time; private local evidence paths are not shipped as release
assets. See [changelog](../CHANGELOG.md).

## Historical integration wave 13

## Current independent wave-13 result

`allSoftwareVerified: false`; `productAccepted: false`. Independent full gates verify 738 relay tests in 91 suites, 26 firmware suite-environment cases with 396414 checks, 206 source and 206 installed companion tests, 98 site tests, 89 root tests and 22 relay-tool tests. Raw command/exit evidence is retained under `.agent-workflow/evidence/integrator/wave-13/` in `gates.json`, `integration-gates.json`, `owner-gates.json`, `final-gates.json` and `production-verified/gates.json`. `counts.json` parses unique test totals; `verification.json` independently rechecks current raw application records, original lifetimes, every fixture credit report, package parity and cleanup. Its passing status verifies those witnesses, not complete product acceptance.

Actual frozen Main and rebuilt documented Compose pass canonical CPU/weather bursts, retained-eight zero-credit synchronization, original expiry through source/control changes and reconnect, and the mandatory native classic-pressure/DESK/same-epoch-reconnect gate. All four immutable-baseline/current peer combinations pass over actual TCP against the exact extracted Compose assembly. Original baseline firmware executes its transport/queue socket adapter, not LVGL or a board. Default ESP32 advertisement remains disabled pending the complete joint failure/provider/suspend matrix and target prerequisites.

Canonical admin snapshot/SSE and bundled panel are mounted. Actual Main verifies admission limits, ninth-feed rejection, disconnect release, original source staleness, 67.61958786199102 seconds of inbound-silent SSE and real unread kernel-window cleanup after 13.276265965003404 seconds. Certificate-verified Caddy/Compose verifies trusted-hop identity, coalesced reset, source-generation/expiry and 66.36268664400268 seconds of inbound-silent feed. Chromium exercises responsive controls, keyboard/reduced motion, XSS-safe text, no periodic API fetches, two-tab admission, actual native FIFO/active identity and card completion across controls. These are finite software workflows; complete monitoring/epoch concurrency, producer-to-panel numeric correlation, browser error/reconnect/zoom/contrast coverage and physical mobile consent remain unaccepted.

Installed companion/private synthetic Notify/actual Compose/native gates correlate two normal, three denied-monitor and three malformed-response numeric CPU/memory applications. Every report conserves fixture credits: 40 normal, ten denied and 39 malformed-response reports. Strict original 8000 ms callback holds pass; historical failed timing witnesses remain unchanged. Thirteen Python modules match source, wheel and installed bytes. Same-port recovery, monitoring/capture transitions, held-response shutdown, scheduled reset, continuous-control/kernel-writer and terminal owners independently pass. Native application state and fake-daemon replies do not prove LCD pixels, supported desktop popups or an installed service.

Independent execution exposed and repaired three test-authority defects: outage diagnostics assumed an earlier upload implied a later sample remained available; expired-view verification ignored actual chronological link loss; and a pre-synchronization mutation selected the wrong epoch/connection observation. Expanded browser verification initially inspected a historical disconnected device rather than the new fresh peer. Repaired gates pass with their failed witnesses retained. The final source-manifest readback identifies only `tools/check_admin_browser.py` as changed after the production freeze; the fresh Main browser run separately exercises that harness correction. Historical display PATCH 503 and cleanup-timeout causes remain unexplained, not retroactively passed.

Review fixes for identical provider observation freshness, unknown FIFO null semantics, exact-root asset routing, epoch-scoped application joins and chronological baseline reconnect are covered by independently executed regressions. CI now runs runtime-observation and real production restart/admin/installed-producer gates. Readers distinguish mounted software from complete acceptance. Only C4's pinned streaming-support and C5's local-assets checkboxes are newly promoted; no complete slice is accepted.

Source-backed reader and resolved-notice inventories remain evidence of inspection, not redistribution grants. Site retains five planned full-product additions and original authored illustrations. Complete linked framework/font/skill obligations, artwork acquisition/brand terms, photographs and derivative/imported CAD rights remain unresolved. Protected AGENTS.md repair remains blocked by the prior denial; no retry or bypass occurred. Complete clean-checkout reader journeys, rendered anchors, hosted artifact/environment and rights/release acceptance remain open.

Scoped physical/service/live testing remains authorized after verified prerequisites. Actual `pio run -e esp32dev` fails because `credentials.h` is absent; no values were guessed or overwritten. This host is Ubuntu 26.04.1 rather than the declared Ubuntu 24.04/GNOME 46 target, and the companion service is inactive. Private Wi-Fi/relay target configuration, LCD observation, measured sixty-minute resource/watchdog soak, supported desktop/service, trusted physical mobile consent, usable worxbend grant and exact authenticated OBS AI scene/destination/output ownership remain missing or unverified. No board upload, service enablement, private capture, provider/live action or publication occurred in this integration wave. Historical authorized offline-board evidence does not close network/LCD acceptance.

Current slice actions, software matrix and next four-way assignments are in `.agent-workflow/jobs/integrate-13-integrator/notes.md` and `.agent-workflow/slices.json`. H/I physical/live blockers remain separate from software progress.

## Historical integration wave 12

# Implementation status: integration wave 12

## Current independent wave-12 result

`allSoftwareVerified: false`; `productAccepted: false`. Independent execution verifies 726 relay tests in 87 suites, 26 firmware suite-environment cases with 396414 checks, 190 source and 190 installed companion tests, 95 site tests, 88 shipped root tests and 16 relay-tool tests. The initial 37-command gate is `wave-12/gates.json`; actual owner/producer commands and expected prerequisite failures are in `integration-gates.json`, `producer-gates.json` and `production-acceptance/gates.json`. All paths are under `.agent-workflow/evidence/integrator/`. `wave-12/verification.json` independently rechecks raw observations, original lifetimes, exact artifacts and cleanup; its passing status is evidence verification, not product acceptance.

Fresh frozen Main and actual rebuilt Compose both pass the mandatory classic-pressure/DESK/same-epoch-reconnect command and canonical CPU/weather pressure fixtures. Twelve-write bursts produce the latest numeric adapters; eight retained pending cards grant zero initial reconnect credit without blocking current control. Both sources retain original expiry through override/source changes and reconnect. Every chronological view/report fence and all nine uncover boundaries are validated; covered or lower-revision stale reveals are rejected. All four baseline/current peer combinations also pass over actual TCP against the exact extracted Compose assembly. Baseline firmware uses original LinkSession/NotifyQueue with a test socket adapter, not a physical board. Default ESP32 advertisement remains disabled; complete provider/suspend/failure and target acceptance remain open.

The exact corrected native observer is SHA-256 `788b67f2325988cd40bfb59b85b55cfadddb891c56adc41f2f4cbcd5eef0754a`. Installed companion/private synthetic Notify/actual Compose runs verify two adjacent numeric CPU/memory applications and 39 conserved reports; original callback holds are 8001/8002 ms. Denied monitoring produces three numeric applications, ten idle reports and no cards. These finite corrected-artifact results resolve the numeric-adapter and original-hold handoffs at this software seam; historical 7998/7999 ms failed witnesses remain unchanged. Native adapter state is not LCD pixels or supported desktop popup evidence.

Internal reconnect/retained-eight/terminal/scheduled-reset, real continuous-control/kernel-writer and installed same-port/monitoring/capture/held-response shutdown gates independently pass again. A real blocked kernel write takes 3000 ms before closure, not an injected stream. Source/wheel/installed bytes and remotely accepted report identities are checked separately. The relay repair's earlier initial display-PATCH 503 remains a retained reliability observation: this full gate and three focused installed-recovery repetitions pass, but do not establish its root cause or convert that failed run into a pass.

C4 advances to `in_progress` only for installed internal inputs: reliable latest capture, absolute expiry/report/history deadlines, bounded disconnected history and DESK writer lanes. Canonical sanitized projection, monitoring join, compact charts and legacy pressure remain unfinished. Actual HTTP and Chromium still return 404 for admin snapshot/events/root; production SSE beyond 60 seconds, admission/slow-reader/reset/proxy cleanup and responsive controls cannot be accepted. C5 remains pending. No mocked network handler or isolated streaming spike replaces these gates.

A safe checked-in `.env.example` now supplies explicit non-Twitch loopback defaults. The documented guarded Compose path uses that template, not a private `.env`; real startup, generic POST and exact history identity/content readback pass. Cleanup independently verifies exact container absence, closed listeners and retained test-owned volume. Secret-exclusion rules and original-contribution licensing remain explicit. The A0 template checkbox alone is promoted; no whole slice is accepted. CI now executes the observer preallocation/UTF-8/EOF/cancellation regressions. Template, observer-CI and matrix-copy failing-then-passing regressions are retained.

Inventory consumes 167 complete reports, 48 reviews and 165 notes, covers 45 maintained Markdown surfaces and archives actual complete embedded JAR notices plus resolved firmware/font terms. Site keeps five full-product additions planned and bundles original illustrations only. Firmware-mark acquisition/version/brand rights, photographs, imported/derivative CAD and complete linked binary/framework/font/skill obligations remain unresolved. Protected AGENTS.md repair remains blocked by the prior denial; no retry, alternate path or replacement instructions were attempted. Hosted artifact/environment and final clean-checkout/reader acceptance remain open.

Scoped physical/service/live tests remain authorized after verified prerequisites. Actual target `pio run -e esp32dev` fails on absent `credentials.h`; no private target values were guessed or overwritten. Scoped checkout discovery found no real provider env file. This host is Ubuntu 26.04.1 rather than declared Ubuntu 24.04/GNOME 46, and companion service is inactive. LCD observation, measured 60-minute resource soak, supported desktop/service, usable worxbend grant, trusted physical mobile consent and exact authenticated OBS AI scene/destination/output ownership remain missing or unverified. No upload, service enablement, real desktop capture, provider/live action or publication occurred.

All slice criteria/evidence/blockers/actions are maintained in `.agent-workflow/slices.json`; the complete 23-slice matrix and next four-way assignments are in `.agent-workflow/jobs/integrate-12-integrator/notes.md`. Physical/live H/I remain blocked independently of software progress.

## Historical integration wave 11

# Implementation status: integration wave 11

## Current independent wave-11 result

`allSoftwareVerified: false`; `productAccepted: false`. No whole slice or additional acceptance checkbox is promoted. Independently executed gates verify 710 relay tests in 85 suites, 26 firmware suite-environment cases, 174 source and 174 installed companion tests, 87 site tests and 85 final root tests. Raw commands/exits are retained in `.agent-workflow/evidence/integrator/wave-11/gates.json`, `integration-gates.json` and `final-gates.json`. `verification.json` checks raw reports, exact artifact identity, submitted CPU values, installed module parity and cleanup. Prior sections below are historical, not current production claims.

The rebuilt default Docker relay now negotiates classic for old HELLOs and DESK/1 for valid capable HELLOs. The unchanged mandatory native application command with `--queue-pressure --require-desk --desk-reconnect` passes. Classic reconnect and ten-card/eight-pending pressure pass; capable application completes two cards with nine socket-written reports, and same-epoch reconnect completes three cards with eight/six reports across its two connections. Clock/display/weather/CPU/monitoring return 200. The default ESP32 build still does not advertise DESK; the complete default four-peer/provider/suspend matrix remains open. Native LVGL memory-display observations are not physical pixels.

Actual internal reconnect, retained-eight/zero-credit/minimum-capacity pressure, terminal expiry/suppression and scheduled injected discontinuity reset pass every report-conservation check. Continuous-control execution verifies 121 writes, 41 socket-written reports, 127 application views and 42 remotely accepted snapshots. Original ten-second and 100 ms holds are checked against timestamped actual lifecycle callbacks. A real blocked kernel write closes after a measured 3000 ms; it is not an injected failure stream. Twenty-five writer, 29 terminal and 13 shared lifecycle regressions reject original-identity phase reversals while permitting report coalescing. These finite gates do not establish arbitrary provider/suspend behavior.

Canonical monitoring ownership is now mounted. Absolute settings admission deadlines and abandonment prevent expired queued requests from committing after timeout. Bounded provider resolution runs outside the storage actor, preserving independent reads/display/disable. Actual scoped token and subscription consumers match resolved numeric broadcaster IDs, not mutable login text. Full regressions independently cover both wave-11 relay findings; source inspection confirms the production call paths. Real provider/grant acceptance remains separate from synthetic-provider tests.

The installed companion and exact final native Main assembly pass fifteen same-port recovery checks, three monitoring transitions, three additional private synthetic Notify captures across those transitions and four held-response stop/restart checks. Raw accepted epoch/revision/data correlate with submitted measured CPU/memory; child PID/configuration stays unchanged through monitoring edits. All thirteen installed Python modules equal source/wheel bytes. Five recovery JVM stops are graceful; two exceed ten seconds, so no universal five-second relay-stop claim is made. Ordinary private fake-daemon replies do not certify supported desktop popups or an installed user service.

Admin snapshot, admin events and root remain 404, confirmed over real HTTP and Chromium 155.0.8059.39. C4/C5 projection, SSE beyond 60 seconds, ninth-feed admission, slow-reader/reset/cleanup and responsive control/queue/chart workflows remain required software blockers. No mocked route or isolated SSE feasibility substitutes for these missing production gates.

Root/API/setup/migration/H preflight and public-site copy now distinguish mounted monitoring/default-relay negotiation from incomplete default ESP32/admin/provider acceptance. CI exercises the shared original-identity lifecycle validator. Three failing documentation/CI regressions and a later wording mismatch are retained before the final passing root suite. An initial extended verifier accidentally imported the CLI entry module; corrected byte-parity verification avoids executing it. This was a verifier invocation failure, not a product defect.

The fresh inventory consumes 154 complete reports and 44 reviews, covers 44 maintained reader surfaces and records actual resolved JAR/firmware notices. Site retains five planned full-product additions and original illustrations only. Firmware artwork acquisition/version/brand rights, photograph grants, imported/derivative CAD and complete linked binary/framework/font/skill obligations remain unresolved. Protected AGENTS.md repair remains blocked by the prior denial; no retry or bypass occurred. Full reader/rendered-anchor/clean-checkout and hosted artifact/environment acceptance remain unfinished.

Scoped physical/service/live tests remain authorized after prerequisites. Actual target `pio run -e esp32dev` fails on absent `credentials.h`; no target settings were invented or overwritten. This host is Ubuntu 26.04.1 rather than the declared Ubuntu 24.04/GNOME 46 target; companion service is inactive. LCD observation, measured 60-minute resource soak, supported desktop/service, operator-supplied private provider environment/usable worxbend grant, trusted physical mobile consent and exact OBS AI scene/destination/output ownership remain missing or unverified. No flash, service enablement, private capture, live action or publication occurred.

Every slice's evidence/blocker/action remains in `.agent-workflow/slices.json`; complete software matrix and production-first next assignments are in `.agent-workflow/jobs/integrate-11-integrator/notes.md`.

## Historical integration wave 10

# Implementation status: integration wave 10

## Current independent wave-10 result

`allSoftwareVerified: false`; `productAccepted: false`. Independently executed current gates verify 691 relay tests in 82 suites, 26 firmware suite-environment cases, 164 source and 164 installed companion tests, 75 site tests and 83 final root tests. Exact commands/exits are retained in `.agent-workflow/evidence/integrator/wave-10/gates.json` and `integration-gates.json`. `verification.json` parses raw counts, individual reports, artifact identity and exact cleanup; passing it does not accept missing product gates.

The internally gated actual hub/session and native LinkSession/Receiver/Controller/LVGL application pass two-session reconnect, retained-eight/zero-credit/minimum-capacity pressure and scheduled injected wall-discontinuity reset. Reports conserve credit individually. The terminal fixture completes eight FIFO cards with 32 socket-written reports, checks every ready report and all sixteen application views/eight uncovers, and compares the remotely accepted final report. Twenty-seven terminal and six CPU/weather freshness-verdict tests reject transient resurrection, missing reveals and inappropriate fallback masks. Memory-display observations are not LCD evidence.

Bounded source cancellation/join/recreation, scheduled continuing recovery, stable broadcaster/subscription-checked webhook dispatch/deduplication and authoritative source-alert fencing are now installed. The full relay gate independently exercises scheduled constructor/cleanup failure, supersession and reset races plus mounted signed old/current/duplicate/challenge/revocation callbacks. Historical blanket missing-coordinator claims are superseded. Complete real provider/suspend/source/episode/continuous-control/partial-and-blocked-kernel-writer acceptance still remains open, as does canonical monitoring resolution/admission/desired-effective/grant API installation.

Installed companion and the exact current Main assembly pass fifteen actual same-port recovery checks. The unchanged foreground PID/configuration survives bus and relay loss, denied-monitor CPU continuity, measured accepted epoch/revision/data correlation, original-age quota/outage behavior and graceful shutdown. Five owned JVMs exit without force; two stops take more than ten seconds, so no five-second relay-stop claim is made. Historical failed runs and their unproven causes remain preserved.

Actual rebuilt Docker negotiates classic for old and capable HELLOs. Classic reconnect and ten-card/eight-pending pressure pass. Required production DESK/reconnect exits 1 without readiness or reports. Clock/display/weather/CPU return 200; monitoring/admin snapshot/admin feed/root remain 404, confirmed by real Chromium 155.0.8059.39. Production SSE beyond 60 seconds, ninth-feed rejection, slow-reader/reset/cleanup and actual panel controls therefore remain blocked, not passed through mock handlers or isolated feasibility.

Root H/runbook/preflight copy now distinguishes installed recovery from unfinished acceptance. CI retains real CPU/weather recovery captures and executes the strict freshness verdict against them. Two red reader/CI regressions precede the repaired 83-test root result. The initial independent batch also preserves two argument-omission verifier failures; corrected commands use fresh actual captures and pass. Initial inventory waiting behind the owned Mill test timed out; final inventory completes. No failure is erased or relabeled a pass.

Fresh reader inventory covers 43 maintained surfaces, including CAD documentation, with 227 source identities recorded separately. Actual resolved LVGL MIT, TFT_eSPI MIT/BSD/FreeBSD and Montserrat/Font Awesome notice obligations are summarized in `THIRD_PARTY_NOTICES.md`. Embedded notices do not clear artwork acquisition, photograph grants, imported/derivative CAD or complete linked binary/framework/font/skill obligations. The site retains five planned full-product rows and original illustrations only. Protected AGENTS.md repair remains blocked; no retry or bypass.

A0's handoff/browser pin checkbox is checked with current evidence board, pinned Chrome/Playwright and actual browser execution. No full slice is promoted. C3 advances from pending to in progress at the installed precursor layer; canonical monitoring remains unmounted. All slice criteria/evidence/blockers/actions are in `.agent-workflow/slices.json`; the complete matrix and next assignments are in `.agent-workflow/jobs/integrate-10-integrator/notes.md`.

Scoped hardware/service/live tests remain authorized after prerequisites. Actual target `pio run -e esp32dev` fails on absent `credentials.h`. This host is Ubuntu 26.04.1 rather than the supported Ubuntu 24.04/GNOME 46 target; companion service is inactive. LCD visual evidence, measured 60-minute resource soak, supported desktop/popups/service, operator-supplied provider env/worxbend grant, trusted physical mobile consent and exact OBS AI scene/destination/output ownership remain missing or unverified. No target values, camera observations or provider success were guessed. No flash, service enable, private capture, live action or publication occurred.

## Historical integration wave 9

# Implementation status: integration wave 9

## Current independent wave-9 result

`allSoftwareVerified: false`; `productAccepted: false`. No additional full slice or acceptance checkbox is promoted. The independent 35-command batch passes 667 relay tests in 76 suites, 26 firmware suite-environment cases, 154 source and 154 installed companion tests, 75 site tests and 79 initial root tests. Final shipped root regressions pass 81. Raw commands and exits: `.agent-workflow/evidence/integrator/wave-09/gates.json` and `integration-gates.json`; `verification.json` independently parses raw counts, individual reports, assembly identity and cleanup.

Actual internally gated DeviceHub/DeviceSession pairs with the current native LinkSession/Receiver/Controller/LVGL application. Same-epoch reconnect completes two cards with ten conserved socket-written reports. Retained-eight/zero-credit/minimum-capacity pressure completes thirteen FIFO cards with forty-three conserved reports, current control and original CPU/weather expiry. Explicit hub reset completes three old/new-epoch cards and fourteen conserved reports, preserving original identities and active duration while invalidating old telemetry. This is real TCP/application evidence, not default production enablement, automatic discontinuity/source coordination or physical LCD proof.

Stable application-scoped OAuth ownership and reliable diagnostic admission now pass actual producer/storage/refresh/HTTP/TCP regressions. With synthetic valid application configuration, independently started final Main exposes authorization in disabled mode with HTTP 200, without token-file mutation. The installed companion and exact final assembly pass thirteen actual same-port recovery checks, including unchanged capture-child PID/configuration through epoch restart, new measured CPU correlation, no old-card replay and denied-monitor CPU independence. Five owned JVMs stop gracefully; children/listeners/scratch are verified closed. These finite results do not explain the historical wave-7 shutdown timeout retrospectively.

Actual rebuilt Docker still negotiates classic for old and capable HELLOs. Classic reconnect and ten-card/eight-pending pressure pass; required production DESK and capable reconnect exit 1 without readiness/reports. Clock/display/weather/CPU return 200; monitoring/admin snapshot/events/root remain 404, confirmed by real Chromium. Production SSE longevity, ninth-feed rejection, slow-reader/reset/cleanup and panel interactions therefore remain blocked. Automatic detector sampling plus bounded source cancel/join/recreation, stable webhook dispatch and runtime alerts must precede joint profile enablement. Source inspection confirms the injected discontinuity detector has no production scheduler.

Root OAuth/setup/API/migration copy now matches stable consent lifetime and credential-free network trust. CI runs the seven actual firmware failure scenarios rather than leaving the new gate unexercised. The first two added documentation/CI regressions failed, and the repaired full root suite passes. Public site keeps five full-product additions planned. Fresh inventory covers forty maintained reader surfaces, 191 resolved runtime JAR references and 57 firmware notice files; inclusion/notices are not rights grants. Artwork, photo, imported/derivative CAD and complete binary/framework/font/skill obligations remain unresolved. Protected AGENTS.md repair remains blocked by the prior denial; no retry or bypass.

Scoped physical/service/live tests remain authorized after prerequisites. Actual target `pio run -e esp32dev` fails on absent `credentials.h`; no target values were guessed, overwritten or uploaded. This host is Ubuntu 26.04.1, not the supported Ubuntu 24.04/GNOME 46 target, and the companion service is inactive. LCD visual evidence and measured 60-minute resource soak, supported desktop/popup/service, operator-supplied env/worxbend grant, trusted physical mobile consent and exact OBS AI scene/destination/output ownership remain missing or unverified. Historical offline upload is not current network/LCD acceptance.

## Current software slice matrix

Every slice retains its prior status: A1/A2 passed at normative/host layers only; C3/C4/C5 remain pending; B2/E4/H/I remain blocked; all other slices remain in progress. Fresh per-slice evidence, blockers and next actions are in `.agent-workflow/slices.json` and the complete matrix in `.agent-workflow/jobs/integrate-09-integrator/notes.md`. No implementation-status wording or passing internal gate promotes an unverified PLAN acceptance checkbox.

## Historical integration wave 8

# Implementation status: integration wave 8

## Current independent wave-8 result

`allSoftwareVerified: false`; `productAccepted: false`. No additional full slice or acceptance checkbox is promoted. The independent 34-command batch passes 649 relay tests in 72 suites, 26 firmware suite-environment cases, 140 source and 140 installed companion tests, 70 site tests and the initial 76 root tests. Final shipped root regressions pass 79 tests; final site regressions remain 70. Raw commands/exits are in `.agent-workflow/evidence/integrator/wave-08/gates.json`; final shared regressions and prerequisite-blocked commands remain separate. `verification.json` checks raw counts, exact assembly identity, per-report conservation and cleanup rather than trusting worker summaries.

Actual internal-gated `DeviceHub`/`DeviceSession` pairs with the current native `LinkSession`/Receiver/Controller/LVGL application. Ordinary same-epoch reconnect completes two ready sessions and two cards with ten socket-written reports. Minimum-capacity pressure retains eight pending cards across reconnect, grants zero event credit, applies current display/CPU/weather state and lets original telemetry freshness expire while the card remains active. All thirteen cards complete in FIFO order, with forty-four socket-written reports satisfying credit conservation individually. This is actual application TCP evidence behind an internal gate, not the default production listener or physical LCD. Resume baseline, deferred-report liveness, fair heartbeat and oldest-unapplied partial-control repairs also pass independent current regression tests.

The final assembled relay and installed companion pass eleven actual same-port recovery checks, including keepalive/server-closed ingress, persisted desired display intent, fresh epoch, RAM-only telemetry/history reset, calibrated late-write rejection, response-loss ambiguity, independently measured CPU readback, quota/backpressure/outage and private synthetic Notify owner restart. All four owned JVMs exit without forced kill, children are reaped, listeners close and scratch is removed. This closes the reproduced fixed-port rebind finding at the tested final-artifact layer. It does not retrospectively establish the exact cause of the historical wave-7 shutdown timeout or prove supported desktop/service acceptance.

Actual rebuilt Docker still negotiates classic for both HELLO variants. Classic reconnect and ten-card/eight-pending pressure pass. Required production DESK and same-epoch capable reconnect exit 1 without readiness or reports. Clock/display/weather/CPU return 200; monitoring/admin snapshot/events/root return 404. Real Chromium 155.0.8059.39 finds no panel. Missing routes do not verify SSE longevity, connection limits, reset/slow-reader behavior or admin workflows. Shared wall/monotonic discontinuity reset, complete source replacement/stable OAuth/runtime alerts and production complete-profile enablement remain required software work.

Current root and H runbook copy now distinguish mounted weather ingress from pending full-profile experience. CI invokes the actual short-write reconnect test with its binary, preventing its explicit skip from counting as coverage. Site full-product rows remain planned; original vectors and illustrative browsers are not device evidence. Fresh rights inventory records embedded notices and source identity only. Artwork acquisition/version/brand terms, photograph grants, imported/derivative CAD and complete framework/font/assembly/skill obligations remain unresolved. Protected AGENTS.md repair stays blocked by the prior denial; no retry or bypass.

Scoped physical/service/live acceptance is authorized only after verified prerequisites. The actual checkout `pio run -e esp32dev` fails on absent `credentials.h`; no guessed target configuration, overwrite or upload occurred. This host is Ubuntu 26.04.1, not Ubuntu 24.04/GNOME 46. LCD visual evidence and measured 60-minute loop/render/heap/stack/watchdog soak, supported desktop/service, operator-supplied provider environment/worxbend grant, physical mobile trust/consent and exact OBS AI scene/destination/output ownership remain missing or unverified. Historical offline upload remains historical, not network/LCD acceptance.

## Current software slice matrix

| Slice | Status | Independently verified layer and remaining acceptance |
|---|---|---|
| A0 | in_progress | Inventory and actual disabled Compose startup; final reader/template/context review remains |
| A1 | passed | Normative contract and unchanged classic/additive vectors; runtime acceptance is separate |
| A2 | passed | Controller/clock/reveal host tests and sanitizers; physical budgets are separate |
| A3 | in_progress | Credential-free HTTP/Host/Origin/HTTPS passes; production panel/CSP/feed and mobile consent remain |
| B1 | in_progress | Actual internal capable reconnect, zero-credit/minimum-capacity pressure; shared reset/full failure matrix and default enablement remain |
| B2 | blocked | Actual host card lifecycle/FIFO passes; full provenance/expiry/base matrix and LCD remain |
| B3 | in_progress | Actual LVGL/controller orbital software tests; LCD smoothness/resource/soak remain |
| B4 | in_progress | Actual per-report lifecycle/credit conservation; production diagnostics/admin and overhead remain |
| C1 | in_progress | Mounted desired PATCH/persistence and internal control apply; production/reset/uncertain-state acceptance remain |
| C2 | in_progress | Actual controller/LVGL synchronization/reveal/reconnect; default production and physical repeated switching remain |
| C3 | pending | Startup persisted intent/admission only; monitoring route/source/OAuth/alert replacement absent |
| C4 | pending | Production snapshot/feed returns 404; coherent bounds, >60-second SSE and lifecycle remain |
| C5 | pending | Production root returns 404; actual responsive control/keyboard/XSS/no-polling workflows remain |
| D1 | in_progress | Actual weather HTTP/calibrated age and internal delivery/expiry; complete production coalescing/reset matrix remains |
| D2 | in_progress | Actual LVGL/internal weather state; default producer-to-device and physical layout remain |
| E1 | in_progress | Actual CPU HTTP/calibration/limits/internal freshness; complete production coalescing/reset matrix remains |
| E2 | in_progress | Actual LVGL/internal CPU state and original expiry; default producer-to-device and physical layout remain |
| E3 | in_progress | Real private synthetic bus and measured counters/source-wheel parity; supported desktop/popup permission remains |
| E4 | blocked | Actual installed fixed-port recovery and finite failure matrix; complete device path and supported installed service remain |
| F | in_progress | Source-backed reader/CI corrections and license inventory; all reader journeys, protected denial and actual rights remain |
| G | in_progress | Local site/build/artifact/real browser passes; hosted artifact/environment and final rights/security remain |
| H | blocked | Read-only preflight and actual target-build failure preserved; named physical/live prerequisites remain |
| I | blocked | Software, H, rights and clean-checkout release acceptance incomplete; publication unauthorized |

Next four-way assignments and per-slice actions: `.agent-workflow/jobs/integrate-08-integrator/notes.md`. The exclusive integrator runs every prerequisite-ready authorized physical/live gate; missing inputs block only dependent work.

## Historical integration wave 7

## Historical independent wave-7 result

`allSoftwareVerified: false`; `productAccepted: false`. No whole-slice or acceptance-checkbox promotion. Independent current gates are indexed in `.agent-workflow/evidence/integrator/wave-07/gates.json`. These include full relay/source/installed-companion/firmware/site regressions, current Docker/Compose/certificate-verified private HTTPS and actual browser checks. Passing available regressions does not establish missing production paths.

The rebuilt Docker runtime returns 200 for clock/display/weather/CPU and 404 for runtime monitoring, admin snapshot/events and root. Actual weather HTTP confirms omitted-unit defaults, explicit-null rejection, Unicode/control-label parity, original calibrated expiry and invalid-write nonmutation. Installed measured companion CPU/card calibration and exact readback pass. Durable display merge/no-op/restart and original ingress boundary checks pass. Real Chrome finds no mounted panel. Evidence: `wave-07/production.json`, including image identity and exact cleanup. HTTP acceptance is not device application or suspend safety.

Actual firmware application/LVGL classic reconnect and ten-card/eight-pending pressure pass. Mandatory capable production pairing exits 1: no DESK negotiation/readiness and zero written reports. Production report/credit/TIME/recovery, minimum-capacity synchronization, source/control fences and shared discontinuity reset remain uninstalled or unverified. Synthetic actual-application CPU/weather recovery exercises retained-eight and zero-credit synchronization against a fixture peer only; it is not the production relay or LCD evidence. Firmware capability remains disabled.

Independent installed-client recovery initially failed with a timeout in synthetic foreground child cleanup. The raw failure is retained in `wave-07/recovery.log`; the initial scenario cause was obscured by cleanup. The harness now preserves asynchronous task stacks on graceful-shutdown timeout and kills/reaps only its owned child on failed cleanup, with a real stubborn-child regression. A subsequent ten-scenario actual recovery run and ten repeated actual capture/owner-restart/SIGTERM runs pass. Those repetitions do not establish the original timeout's root cause or close reliability acceptance. Monitoring/source replacement, stable OAuth lifetime coordination, admin/SSE over 60 seconds and browser controls remain open software gates.

Current guides/preflight now identify mounted weather HTTP without promoting complete weather-to-device behavior. CI includes the actual CPU/weather recovery fixture. Public full-product features remain planned. Rights inventory records actual notices, not grants; firmware artwork/font/framework, photographs, imported/derivative CAD and vendored-skill obligations remain unresolved. Protected AGENTS.md repair remains blocked by the prior denial; no retry or bypass occurred.

Physical/service/live tests are authorized after scoped prerequisites. Target credentials header is absent; supported Ubuntu 24.04/GNOME 46 session, actual LCD observations and measured 60-minute soak, private provider environment/grant, trusted physical mobile consent and exact OBS AI scene/destination ownership remain missing or unverified. Historical offline upload is not network/LCD acceptance. No flash, service enable, private capture, live action or publication was performed in this integration.

## Historical wave-6 result

`allSoftwareVerified: false`; `productAccepted: false`. No additional whole slice or PLAN acceptance checkbox is promoted. Current-source relay gates pass 634 tests across 68 suites; companion source and installed suites each pass 122 tests; site passes 55; final root regressions pass 75 and relay tool regressions pass six. Raw commands and exits are in `.agent-workflow/evidence/integrator/wave-06/gates.json`; that initial index retains the HTTPS test failure, with repaired real HTTPS evidence in `private-https-repaired.log` and final regressions in `final-gates.json`.

The rebuilt Docker runtime returns 200 for clock, display and CPU. The installed companion calibrates, uploads an actual measured CPU sample and synthetic card, and correlates exact accepted values with HTTP readback. Actual production ingress passes exact integer forms, Unicode scalar bounds, declared/chunked 64 KiB limits and accepted-exchange calibration headers. Display partial updates merge, equivalent writes are no-ops, and container restart preserves desired intent with a fresh epoch and missing CPU state. These checks verify desired state and HTTP ingress, not device application or suspend safety. Independent installed-companion recovery against the actual JVM assembly also passes six checks: delayed POST/CPU rejection without mutation, committed-response loss without duplication, restart/epoch recalibration preserving original age, measured CPU readback, and private synthetic Notify owner restart with normal daemon delivery and graceful SIGTERM. The fault gateway forwards real production responses rather than mocking acceptance. Evidence: `wave-06/recovery/recovery.json`; full sustained-outage/quota/slow-peer matrix remains pending.

Actual current firmware LinkSession/Controller/Receiver/LVGL memory-display application verifies classic reconnect/replay and ten complete ordered cards across eight pending slots. Both classic and capable TCP greetings still negotiate classic. Mandatory DESK pairing exits 1 without readiness or socket-written reports. Production report/credit/time calibration, retained-eight capable reconnect, minimum-capacity synchronization, control/source fences, shared discontinuity reset and slow-writer recovery remain unverified or uninstalled. Firmware capability remains disabled. Synthetic capable TCP tests exercise real application/report bytes, but their fabricated fixture peer is not the production relay.

Weather, runtime monitoring, admin snapshot, admin events and admin root return 404. Real Chrome 155.0.8059.39 finds no panel; missing-route checks do not accept SSE over 60 seconds or admin browser workflows. Production evidence, exact owned-container cleanup and closed listeners are recorded in `wave-06/production.json`, its pairing artifacts and browser/companion JSON.

All five demonstrated relay ingress review root causes and the firmware early-credit verdict repair are independently exercised by current gates and production probes at their actual layers. The HTTPS smoke check previously required byte-identical history despite advancing `remainingExpiryMs`; it now compares retained identity/content and ignores only that time-varying field. Regression rejects changed/new/removed publications; actual certificate-verified Caddy requests and hostile-origin/forwarding rejection pass after the repair. Companion's intermittent latest-only cancellation risk remains unclosed despite green suites.

F documentation now distinguishes mounted clock/display/CPU ingress from missing device/admin/weather/monitoring functionality and documents the implemented 100–30000 ms hold limit, fixed default, calibrated expiry and private runtime-state backup. Root CI includes the actual application-peer build and fail-closed verdict tests. Full reader-journey/rights and hosted workflow acceptance remain pending; public site full-product features stay planned rather than promoted from HTTP-only evidence.

Fresh inventory covers 33 documents, 191 resolved runtime JAR references and 57 firmware notice files. Embedded notices are not rights clearance. Twitch/Font Awesome asset acquisition/version/brand terms, photo grants, imported/derivative CAD rights, resolved binary/framework/font and vendored-skill obligations remain unresolved. Protected AGENTS.md repair remains blocked by the earlier denial; no retry or bypass occurred.

Scoped physical/service/live tests remain authorized after verified prerequisites. The current safe H preflight is blocked, not a scenario pass. Target firmware credentials are absent; this host is Ubuntu 26.04.1, not the required Ubuntu 24.04/GNOME 46 acceptance target; companion service is inactive. Historical offline board upload is not this wave's network/LCD evidence. Private target Wi-Fi/relay configuration, LCD observation, measured 60-minute soak, supported desktop synthetic popup/monitor permission, trusted mobile HTTPS/consent, supplied provider environment/worxbend grant and exact OBS AI scene/destination ownership remain missing or unverified. No flash, service enable, private capture, provider/live mutation or publication was performed.

Next assignments and the full software slice matrix are in `.agent-workflow/jobs/integrate-06-integrator/notes.md`. Install complete production DESK/session and shared reset authority before further isolated-codec milestones; then close weather/monitoring/admin and actual capable/companion failure-mode acceptance. H/I blockers remain explicit independently of software progress.

## Historical integration wave 5

## Historical independent wave-5 result

`allSoftwareVerified: false`; `productAccepted: false`. No whole slice or acceptance checkbox is promoted. The current 28-command independent batch passes: 603 relay tests across 63 suites, formatting, 24 firmware host/sanitizer/LVGL suite-environment cases, 107 source and 107 installed companion tests, 46 site tests, contract/classic vectors, wheel packaging/install/parity, Docker build/check, guarded Compose startup/migration, private certificate-verified HTTPS, dependency scan and actual site-browser checks. Final root regressions pass 74 tests. Raw commands, exit codes and tested layers are in `.agent-workflow/evidence/integrator/wave-05/gates.json`; final root evidence is `root-tests-final.log`.

The current rebuilt production container was paired over real HTTP/TCP with the current firmware LinkSession/Controller/Receiver/LVGL memory-display application. Classic reconnect/replay succeeds. Queue pressure retains eight pending cards and completes all ten in order. This is application behavior, not physical LCD evidence. Both classic and DESK-capable greetings receive classic WELCOME/STATS. Required DESK readiness exits 1. Real clock/display/weather/CPU/monitoring/admin snapshot/admin events and relay root return 404. The installed companion exits 2 without writes because canonical clock calibration is absent. Actual Chrome 155.0.8059.39 reads the production root/admin responses; it finds no control panel. Missing-route probes do not verify SSE or admin workflows. Exact owned-container absence and listener closure were checked after cleanup. Evidence: `wave-05/production.json` and its pairing/browser/companion artifacts.

Independent full regressions verify repaired saved-live degradation and persisted precedence (RFW5-01/02, COMP-R5-01), canonical pairing state-path documentation (R5-FW-01/RFW5-03), and submitted CPU measurement correlation (PAGES-W5-R1). These fixes do not install the missing production DESK/session/report/credit/clock-reset owners or canonical APIs. Public site claims remain planned where production is absent. A residual simulated-tutorial management-credential contradiction was fixed with a failing-then-passing regression. Preflight now distinguishes scoped authorization from unperformed actions and genuinely prohibited actions.

Fresh audit retains 33 documents, 191 resolved runtime JAR references and 57 firmware notice files in `wave-05/inventory.json`. Artwork acquisition/version/brand rights, photographer grants, imported/derivative CAD rights and complete resolved binary/framework/font/skill obligations remain unresolved. Embedded notices and original site vectors do not clear those rights. AGENTS.md remains absent/protected; the prior denial was not retried or bypassed. Reader journeys, complete licensing and hosted workflow/environment acceptance remain unfinished.

Scoped physical/service/live tests are authorized after prerequisite and resource-ownership checks, not universally forbidden. Current safe H preflight returns blocked exit 2. The connected CP2102 serial adapter is inventoried; checkout firmware credentials remain absent. The mission's earlier offline ESP32 upload and 75-second serial observation are historical physical evidence only, not network pairing, LCD observation or 60-minute soak. This wave did not flash, enable a service, capture private content or start a broadcast. Private target Wi-Fi/relay configuration, actual LCD visual evidence, measured resource soak, supported desktop synthetic-popup/monitor permission, trusted physical mobile consent, supplied private provider environment/worxbend grant and exact OBS v5 scene/destination ownership remain missing or unverified. Evidence: `wave-05/h-preflight.json` and `environment.json`.

Next wave must install the production relay authority and canonical ingress before another codec-only milestone. Then exercise actual capable firmware and installed companion pairing, report/credit/calibration/recovery, production SSE beyond 60 seconds and real admin browser workflows. Complete F/rights independently; preserve all H/I blockers until observed acceptance. Detailed assignments and slice matrix: `.agent-workflow/jobs/integrate-05-integrator/notes.md`.

## Historical integration wave 4

## Current independent wave-4 result

`allSoftwareVerified: false`; `productAccepted: false`. No new whole slice or acceptance checkbox is promoted. Historical sections below retain their original evidence, not current claims.

Current independent gates pass 591 relay tests across 61 suites, formatting, 24 native/sanitized/LVGL firmware suite-environment cases, 87 source and 87 installed companion tests, 45 site tests and 72 root tests. Container build/check, documented guarded Compose startup/migration, certificate-verified private Caddy HTTPS, exact artifact readback, actual pinned Stable site-browser checks and the Scala-to-firmware Receiver seam pass. Commands, exit codes and tested layers are retained in `.agent-workflow/evidence/integrator/wave-04/gates.json` and `final-gates.json`.

Real production TCP still negotiates classic WELCOME/STATS for classic and DESK-capable HELLO. Actual clock/display/weather/CPU/monitoring/admin snapshot/admin events return 404. New/new report-credit/calibration/recovery, canonical companion pairing, production SSE beyond 60 seconds and relay-admin browser workflows remain blocked. A successful missing-route probe is evidence of absence, not feature acceptance. Both shipped peers keep DESK disabled.

The firmware classic-resume regression R4-FW-01 passes actual outgoing HELLO/replay/migration tests in the independently rerun native/sanitizer gates. Relay persisted-settings filesystem/concurrency and companion failure-isolated shutdown precursors pass; they do not install missing production owners. Pages archive type/hierarchy rejection and real browser workflows pass; public CPU/weather/orbit/admin/companion claims remain planned. COMP-R4-B1/B2/B3 remain open production dependencies: canonical calibrated ingress, complete settings/source/session authority and discontinuity reset.

The relay setup guide now matches credential-free private HTTP, disabled startup, guarded Compose interpolation, loopback publication, exact-hop private HTTPS and provider-only consent. Regression tests reject its former management-token/live-override/wildcard-publication instructions. Other reader journeys, complete rights and hosted workflow/environment checks remain unfinished. AGENTS.md is absent; its protected-write denial remains binding and was not retried or bypassed.

Fresh read-only inventory records 33 documents, 191 runtime JAR references and 57 firmware notice files. Embedded notices do not clear redistribution rights. Actual Twitch/Font Awesome artwork acquisition/version/brand terms, photo grants, imported/derivative CAD rights and complete binary/framework/font/vendored-skill obligations remain release blockers. Original site illustrations do not clear firmware assets.

Safe H preflight returns expected blocked exit 2; scenario evidence is in `h-preflight-scenarios.json`. It inventories readiness only and does not automate physical acceptance. Private target firmware configuration/build, verified board/serial identity, physical LCD observation and 60-minute measured resource soak, supported desktop/popup/service permission, trusted physical mobile consent, operator-owned private env/worxbend grant and scoped OBS v5/OBS AI/live prerequisites remain pending. No flash, service enablement, private capture, live action or publication occurred.

Next wave: install relay settings/hub/session/discontinuity authority and canonical ingress before dependent admin expansion; pair actual firmware and companion afterward. Preserve disabled capability until complete software peer acceptance. Integrator repeats real TCP/HTTP/SSE/admin-browser gates and completes F/rights without retrying AGENTS.md.

## Historical integration wave 3

## Current independent result

`allSoftwareVerified: false`; `productAccepted: false`. No additional whole slice or physical/live acceptance is promoted. Historical sections below retain their original evidence and totals, not current claims.

Independent current-source execution passes 571 relay tests across 58 suites, formatting, 24 firmware native/sanitized/LVGL suite-environment cases, five custom-runner tests, synthetic scratch ESP32 compilation, 72 root tests, four Compose guards, 72 source and 72 installed companion tests, 40 site tests, site build/artifact verification, actual Docker/Compose migration/startup, certificate-verified Caddy HTTPS and dependency scanning. The 29-command batch initially failed one installed-companion test. Its status snapshot and actual request count used different baselines; the repaired test waits for two actual new uploads as well as status progress. Both complete companion suites then pass. The original failure is retained in `companion-installed-initial.log`, not erased.

Raw command/exit/layer evidence: `.agent-workflow/evidence/integrator/wave-03/gates.json` (initial batch) and `final-gates.json` (repair reruns and preflight). Source/artifact audit: `inventory.json`. The private-configuration checkout ESP32 build is not verified by synthetic compilation.

Real production TCP accepts classic and DESK-capable HELLOs but negotiates classic WELCOME/STATS with DESK disabled. Actual HTTP clock/display/weather/CPU/monitoring/admin snapshot/admin events return 404. Consequently production new/new report-credit/calibration/recovery, canonical companion pairing, production SSE beyond 60 seconds and relay-admin browser workflows remain blocked. Loopback precursor tests and public-site browser checks do not close those gates.

All eight actionable wave-3 precursor findings pass independent regressions: relay control-before-generation STATS, delivered-versus-reserved authority, exact delivered fence history, timeout-before-admission and barrier-versus-enqueue evidence; firmware connection-scoped STATS revision, availability projection and generation invalidation before reveal. Actual Scala-to-firmware sanitizer seam and LinkSession-to-LVGL tests pass. These owners remain precursors; production installation and deadlines/wakeups still require verification.

Real site-browser checks now use pinned Chrome for Testing Stable 155.0.8059.39 rather than the historical beta. Root/project paths, responsive widths, keyboard/reduced motion, emulated touch, text enlargement, script-failure/no-JavaScript fallback and network isolation pass. This does not certify hosted publication, physical mobile use, or broad security clearance. Site features retain planned labels for the unshipped full-profile experience.

Root CI now includes `native-lvgl-base`, tested by a red/green documentation regression. Actual LVGL base/orbit/weather/CPU adapters and STATS projection are software-tested, not proof of production capability or LCD pixels. The slice board retains A1/A2 acceptance only. B1/B4/C2/E3/E4 gained precursor evidence; C1/C3/C4/C5/D1/E1 production owners remain absent. D2/E2 have isolated widget evidence, not complete pairing or physical acceptance.

The current audit covers 33 documents, 191 resolved runtime JAR references and 57 firmware notice files. Maven scanning reports 181 coordinates, two unchanged exceptions expiring 2026-10-25 and zero unexcepted findings. Twitch mark acquisition/version and brand terms, photo grants, imported/derivative CAD rights and complete assembly/framework/font/skill obligations remain unresolved. Embedded notices and source inclusion are not permission grants. AGENTS.md remains absent/protected; its denied write was not retried or bypassed. Older guide reconciliation and rendered-anchor/hosted checks keep F incomplete.

Safe H preflight runs with expected exit 2 and records blocked scenarios in `h-preflight.json`. No flash, installed-service enablement, private desktop capture, provider/live action or publication occurred. H/I require verified board/serial/build identity, actual LCD observation, measured heap/stack/watchdog and 60-minute soak, supported Ubuntu 24.04 GNOME 46 Wayland synthetic desktop/popup and separately authorized service checks, trusted physical mobile consent, operator-owned private env/worxbend grant and scoped OBS v5/OBS AI prerequisites.

Next wave: relay installs the coherent hub/session DESK owner and canonical calibrated routes first; firmware completes boot/readiness and full-profile binding against that real owner; companion pairs only with canonical production routes; pages maintains truthful claims and checks hosted configuration without publishing. Integrator retains F/rights/protected-file blockers and repeats actual TCP/HTTP/SSE/admin-browser acceptance after implementation.

## Historical integration wave 2

### Independent wave-2 result

`allSoftwareVerified: false`; `productAccepted: false`. All 26 indexed wave-2 executable gates pass, but required production integrations remain absent. No new whole slice or physical/live acceptance is promoted. The sections headed historical below retain wave-1 evidence, not current test totals.

Current execution: 552 relay tests across 56 suites; formatting; 22 firmware native/sanitized/actual-LVGL suite-environment cases; five runner tests; scratch-only synthetic ESP32 compilation; 71 root tests before the added documentation regression; four Compose guard tests; 60 source and 60 installed companion tests; 28 site tests; real local Chromium; Docker build/check/smoke; actual Compose migration/startup; certificate-verified Caddy/relay HTTPS with notification readback and hostile-boundary rejection. Raw command/exit/layer records are in `.agent-workflow/evidence/integrator/wave-02/gates.json`; final shared-document regression passes 72 tests, recorded in `root-tests-final.log`.

Fresh production TCP sends classic and DESK-capable HELLOs: both negotiate classic WELCOME/STATS with DESK disabled. Actual HTTP clock/display/weather/CPU/monitoring/admin snapshot/admin events all return 404. Thus real new/new report-credit/calibration/recovery, companion-to-relay, production SSE beyond 60 seconds and admin browser workflows remain blocked, not mocked passes. Site Chromium 140.0.7339.16 passes behavioral checks only in restricted loopback previews; it is not a release-security baseline.

Independent repair dispositions: RFW2-01 request-completion fence passes actual typed-JSON socket regressions; RFW2-02 and COMP-R2-01 pass actual exact-hop certificate-verified Compose HTTPS and notification readback; R2-FW-01 passes shared state-mutating application greeting hooks through LinkSession; PAGES-W2-R1 passes source and installed latest-only calibration/lock/in-flight regressions. Those findings are verified repaired at their tested layers. Missing production integrations remain open.

Current slice changes: A3 exact-hop TLS precursor verified; B1 LinkSession and additional control/weather/CPU codecs verified but relay session owner absent; B3 actual LVGL orbital adapter verified in isolation, not bound to production base selection; C2 single controller/shared greeting/lifecycle precursor bound, complete DESK bases absent; E3/E4 now have 60-test source/installed evidence; G manifest-schema/claim/isolation precursors pass 28 tests. A0/F remain incomplete. A1/A2 retain historical normative/host acceptance. Every other full slice remains pending, in progress or blocked in `.agent-workflow/slices.json`.

Root CI now runs native-lvgl and refuses to overwrite a firmware credentials header. Safe H preflight executed with expected exit 2 and explicitly blocked scenarios; no flash, service enablement, private capture, provider/live action or publication occurred. AGENTS.md remains absent: prior protected-file denial was not retried or bypassed.

Artifact rights audit inspected 191 runtime JAR references, 57 resolved firmware notice files and 14 exact companion locked wheels. Fresh OSV scan covers 181 distinct Maven coordinates, two existing exceptions and zero unexcepted findings; expiry remains 2026-10-25. Embedded notice presence and git inclusion do not establish redistribution rights. Actual mark/photo/CAD acquisition grants, complete binary/framework/font/skill obligations, maintained browser review and hosted environment/remote link verification remain release blockers.

Next wave: relay completes real B1 runtime and canonical clock/CPU/notification interfaces before C1/C3/C4/C5 expansion; firmware binds controller selection to orbit/Twitch/weather/CPU and proves pre-reveal freshness; companion pairs only with actual canonical relay routes; pages reviews a maintained browser baseline and preserves planned claims. Integrator finishes remaining historical guide reconciliation and rights obligations, then repeats actual TCP/HTTP/SSE/browser gates. H/I still need verified board/build identity, physical LCD observation, measured resource/60-minute soak, supported desktop/service permission, trusted real mobile consent, operator-owned private env/grant and scoped OBS/provider prerequisites.

## Historical integration wave 1

Baseline: `b30b91f4a29bc70a50428ac1bf6894e3ba4b7ac2`, dirty working tree; no integration commit or release tag. This records independent local execution, not product completion. `allSoftwareVerified: false`. Physical/live H/I acceptance remains blocked even after any future software-green result.

## Independently verified software

- Relay: 535 tests across 52 suites, zero failures; all-source formatting passes.
- Firmware: nine native and nine ASan/UBSan suites pass; five runner-contract tests pass. Controller, report scheduler and additive codecs remain host-tested precursors.
- Contract: 12 layouts, 23 additive vectors and 25 HTTP examples pass; independent C++ sanitizer and Scala encoders pass. All 20 classic vectors remain unchanged.
- Root tooling: 71 tests pass, including three current-documentation boundary regression tests and safe H preflight tests; four Compose guard tests pass.
- Companion: 39 source tests and 39 installed-wheel tests pass, including real private synthetic buses/daemon children/HTTP fixtures and worker cleanup. Wheel/source allowlist parity passes. This is not production relay or real-desktop acceptance.
- Site: 19 tests, real Chromium root/project-path browser checks and exact artifact verification pass. Widths 320/768/1024/1440, keyboard/pause/reduced motion, emulated touch and no private network requests are exercised. No publication or real phone/provider acceptance.
- Docker build/check, actual documented Compose startup and obsolete-auth migration smoke pass. Root smoke exercises real credential-free HTTP and classic TCP delivery/shutdown within 512 MiB.
- A fresh real TCP probe sends classic and DESK-capable HELLOs to current runtime: both receive classic WELCOME/STATS with DESK disabled. This verifies fallback only, not all four implemented peers.
- A real HTTP probe returns 404 for clock, display, weather, CPU, monitoring and both admin routes. Production report/credit/calibration/recovery and admin browser workflows cannot pass while those owners are absent.
- The isolated pinned SSE feasibility stream stays open 75005 ms, releases its worker/listener, and preserves ordinary incomplete-header timeout. This is A1 feasibility, not production C4.
- ESP32 compile passes in a scratch source copy using synthetic example credentials: 67276 bytes static RAM, 1155081 bytes flash. The initial checkout build failed because its private credentials header is absent. No header was overwritten and no device was flashed. Static allocation is not runtime heap/stack/soak evidence.
- Dependency audit resolves 181 runtime coordinates, two advisories covered by existing exceptions, zero unexcepted findings. Exceptions still expire 2026-10-25; no complete security/rights clearance follows.

Raw private evidence is retained locally under `.agent-workflow/evidence/integrator/`, with command/exit/layer index in `gates.json` and the integrator job report. These excluded coordination files are not public release assets.

Resumed integration independently reran all 19 indexed gates, the real TCP/HTTP fallback probe and installed-wheel suite. The API, architecture and device-use authentication contradictions were repaired with regression tests. A source-link audit covers 33 maintained documents: AGENTS.md is the only missing target, and no heading-anchor candidate failed the conservative check. Rendered anchors and complete guide reconciliation remain pending. The isolated SSE rerun command was denied by unattended command approval; its earlier raw feasibility result is historical, not a new production acceptance result.

## Slice matrix

| Slice | Status | Demonstrated layer / remaining gate |
|---|---|---|
| A0 inventory/startup | in_progress | Touchpoint/docs inventory and real Compose pass; final templates/reader journeys remain incomplete |
| A1 locked contracts | passed | Normative schemas/layouts/vectors, isolated real Notify/SSE feasibility; no runtime acceptance implied |
| A2 controller | passed | Deterministic controller/clock/reveal-boundary host tests and sanitizers; actual LVGL wiring remains later work |
| A3 private HTTP | in_progress | Auth removal, migration/Host/Origin tests pass; trusted proxy/HTTPS/admin CSP/feed/browser gates pending |
| B1 negotiated integration | in_progress | Codec/report-intent precursors only; hub/session/TX/sync/credit/barrier/deadline runtime absent |
| B2 independent cards | blocked | Existing generic path passes classic smoke; production DESK provenance/expiry/reveal and physical transitions pending |
| B3 orbital firmware | pending | Browser illustration is not device animation; actual LVGL widgets/render budgets absent |
| B4 reporting | in_progress | Firmware report codec/scheduler host tests; actual report dispatch/relay diagnostics absent |
| C1 display ownership | pending | Mounted API, atomic persistence and reconnect publication absent |
| C2 controller binding | pending | Main/link/UI still use classic queue and pump; actual pre-render/reveal integration absent |
| C3 runtime monitoring | pending | Startup-captured source ownership remains; stable hot-switch/generation/alert gates absent |
| C4 admin projection/feed | pending | Real production endpoint is 404; isolated SSE feasibility is not projection/lifecycle/admission acceptance |
| C5 private panel | pending | No relay panel; public static site is separate |
| D1 weather relay | pending | Real GET returns 404; validated latest-slot/API absent |
| D2 weather widget | pending | Controller tests do not implement an LCD widget |
| E1 CPU relay | pending | Real GET returns 404; valid producer deadline/PUT slot absent |
| E2 CPU widget | pending | No production LCD widget |
| E3 companion foundations | in_progress | Synthetic capture/metrics/package pass; supported desktop/popup scope remains unverified |
| E4 companion integration | blocked | Fake-HTTP/wheel tests pass; actual relay clock/CPU/deadline routes absent; installed service unexercised |
| F docs/rights/CI | in_progress | Root copy, migration/status/runbook/licenses/CI migrated; old guides have explicit warnings, not final source reconciliation |
| G static microsite | in_progress | Local software gates pass; final F content/rights/browser-security and hosted workflow review pending |
| H physical/live | blocked | Read-only runner scaffold exists; hardware, visual/soak, real desktop/service/mobile/provider prerequisites outstanding |
| I release checkpoint | blocked | Software incomplete, rights unresolved, H absent; no product completion/publication |

## Source and review findings

Independent gates cover repaired Compose obsolete-auth bypass, TIME appended tails, maximum-weather clock horizon, companion suspend calibration and oversized numeric response containment. No remaining reproduced defect among those five findings is claimed open. This does not close missing production integrations or final software acceptance.

Source anchors: relay `Apis.scala` and `device/DeviceSession.scala`; firmware `main.cpp`, `link_client.cpp`, `desk_clock.h`; companion `clock.py` and `responses.py`; site `content/features.json`. Firmware does not advertise CAP_DESK_V1. Keep it disabled until complete negotiated runtime works.

## Documentation, CI and rights limitations

The root quickstart reflects credential-free current behavior. Older setup/API/configuration guides are explicitly marked obsolete for management-auth steps; banner warnings are mitigation, not complete F acceptance. Missing historical `tasks/` links were converted to explicit missing-history text, never fabricated. CAD geometry/BOM/assembly remain unchanged; no newly validated fit is implied.

AGENTS.md repair was refused by protected-file approval timeout. It remains absent, and CLAUDE.md's include stays a named blocker. No retry or alternate-path bypass occurred. Root CI now includes contract/Compose guards and companion source/wheel tests; syntax issues were corrected. Hosted Actions were not executed here.

[License map](../LICENSE.md) assigns selected licenses only to original contributions. [Third-party notices](../THIRD_PARTY_NOTICES.md) exclude unknown Twitch geometry/photo/CAD-reference rights and require resolved dependency/font notices. A source commit proves inclusion, not rights. Site bundles original illustrations only. No whole-repository cleared-rights assertion or public release approval.

## Next integration wave

Relay must complete B1 production synchronization/credit/report/expiry, then clock/settings/CPU/weather routes and stable source ownership before admin work. Firmware must bind the sole controller/report intent into link/main/LVGL with 512-byte atomic TX and actual reveal ordering, then widgets/orbits. Companion must exercise actual relay uploads/deadline/epoch/error cases without installing a service or reading private desktop messages. Pages must finish claim/rights reconciliation and browser-baseline review without publication. Integrator retains docs/CI/rights/AGENTS blockers and repeats independent real TCP/HTTP/SSE/browser gates after those owners land.

H prerequisites are named in [safe preflight](guides/end-to-end-testing.md). No unavailable physical/provider evidence may be replaced by ACKs, device reports, fake HTTP or browser illustrations.
