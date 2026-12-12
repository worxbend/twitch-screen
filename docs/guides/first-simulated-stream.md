---
id: first-simulated-stream
title: "Your first simulated stream"
description: "Run the relay locally and learn how simulated Twitch events become statistics and display notifications."
keywords:
  - "Twitch simulator"
  - "TSB/3"
  - "Relay"
  - "Notifications"
---

# Your first simulated stream

> [!NOTE]
> **Trusted Loopback Tutorial:** Management HTTP requires no login or password (`RELAY_HTTP_AUTH_*` settings are obsolete and fail startup). This tutorial binds both listeners strictly to `127.0.0.1`. See [migration](migration.md) for upgrading older setups.

Welcome! This tutorial is for someone who can run commands in a terminal and wants to understand what the relay does before wiring a display or registering a Twitch application. You do not need an ESP32, Twitch account, Docker, or Scala knowledge.

By the end, you will understand how to:

- Start a local stream simulation without Twitch credentials.
- Distinguish liveness health checks from richer management status endpoints on the loopback listener.
- Observe the difference between stream statistics and notification cards.
- Publish a card and identify where an ESP32 joins the pipeline.

We will start the relay, inspect it, watch its figures change, send a card, and stop it. Read from top to bottom. You will use one terminal for the relay and a second for requests.

## Before you start

Use a Linux or macOS terminal with Git, `curl`, OpenSSL, Python 3, and JDK 25 available on `PATH`. Follow [Adoptium's installation guide](https://adoptium.net/installation) to install Java, then check the selected version:

```sh
java -version
```

- `java -version` reports the Java runtime selected by this terminal. Confirm that the reported major version is **25** before continuing.

The bundled launcher downloads Mill 1.1.9 and the configured Temurin JDK 25; on older Linux systems it uses a JVM launcher that needs an existing Java installation to bootstrap. Allow internet access and time for the first toolchain and dependency downloads. Ports 8080 and 8099 must be free on this machine.

This walkthrough uses the repository defaults except for binding both listeners to your own computer. It requires no authentication secrets, tokens, or local credentials files.

## Get the checkout

The existing relay is the runnable example; no separate Scala example module is needed. Start a fresh checkout in **terminal 1**:

```sh
git clone https://github.com/worxbend/twitch-screen.git
cd twitch-screen/twitch-screen-relay
```

- `git clone` downloads the project into `twitch-screen`.
- `cd` goes straight into the relay module where the tutorial commands run. An existing checkout can begin at this same directory.

The [development guide](development.md) lists the build and verification commands for this example and the existing [container smoke companion](../../tools/smoke_container.py).

## 1. Start the source of events

The relay normally takes observations from Twitch. In `simulated` mode, a fixed script supplies those observations to the same downstream code. Let's start it in terminal 1 and leave it running.

```sh
RELAY_HTTP_HOST=127.0.0.1 RELAY_DEVICE_HOST=127.0.0.1 \
  RELAY_TWITCH_MODE=simulated ./mill --no-server run
```

- `RELAY_HTTP_HOST` and `RELAY_DEVICE_HOST` bind the HTTP and device listeners to loopback for this local exercise.
- `RELAY_TWITCH_MODE=simulated` selects the scripted source. `./mill --no-server run` starts the application without a persistent Mill server and displays its logs in this terminal.

Look for log messages containing:

```text
Simulating Twitch for 'simulated-channel': an audience event every 12 seconds
Device link listening on 127.0.0.1:8099 (protocol v3, max 64 sessions)
Management API on http://127.0.0.1:8080/docs
```

Timestamps, thread names, and the API's endpoint count surround these messages. A download or compilation phase may precede them. A configuration error or `Address already in use` means startup has failed; resolve the message using [troubleshooting](troubleshooting.md) before continuing. No management credentials are required in simulated mode; nonempty obsolete authentication settings fail startup.

## 2. Ask whether the relay is running

Health tells you that the process can serve HTTP. Status tells you what the relay is doing. Open **terminal 2** on the same loopback host:

```sh
curl -fsS http://127.0.0.1:8080/api/v1/health
curl -fsS http://127.0.0.1:8080/api/v1/status | python3 -m json.tool
```

- The first request reads liveness information. `-f` makes HTTP errors fail the command; `-sS` hides progress while keeping error messages.
- The second request reads the readiness and component status endpoint, and `python3 -m json.tool` formats its JSON response. No management token is required; keep the listener isolated to loopback or a trusted private network.

The health response is `{"status":"Up"}`. The status response returns **200**, with `twitch.mode` equal to `Simulated`, `twitch.health` equal to `Connected`, and `deviceLink.connectedDevices` equal to `0`.

Notice that `Connected` describes the simulated source. The detail says `synthetic events, no Twitch connection`; no contact with Twitch is needed. A healthy relay can also have no connected screens.

## 3. Watch the stream figures change

Statistics describe the stream now. The simulator begins in a live state, then periodically supplies totals; the relay publishes the resulting snapshot every five seconds.

```sh
curl -fsS http://127.0.0.1:8080/api/v1/stats | python3 -m json.tool
sleep 35
curl -fsS http://127.0.0.1:8080/api/v1/stats | python3 -m json.tool
```

- The first line reads the public statistics summary and formats it.
- `sleep 35` allows a 30-second simulated totals update and the regular statistics broadcast to occur.
- The final line reads the newer snapshot from the same endpoint.

Immediately after startup, `state` is `Live` but viewer, follower, and subscriber totals are zero. After the first telemetry update, the totals are `120`, `12400`, and `318`. Later updates move through a fixed pattern, so the values depend on how long you have spent reading. `uptimeSeconds` also jumps to a simulated stream age of about 12 minutes on the first totals update; it is not the relay process uptime.

`chatRate` rises as simulated messages arrive every two seconds. This HTTP summary includes state, viewers, followers, subscribers, uptime, and chat rate. The binary `STATS` message also carries the cumulative message count used by the display.

## 4. Read and create notification cards

A notification records something that happened. It has a sequence number and a display duration, while statistics are a replaceable snapshot. Let's inspect the retained notifications and publish one ourselves.

```sh
curl -fsS 'http://127.0.0.1:8080/api/v1/notifications?pageSize=5' | python3 -m json.tool
curl -fsS \
  -H 'Content-Type: application/json' \
  -d '{"type":"info","title":"Hello round display","body":"This card came through HTTP","ttlMs":8000}' \
  http://127.0.0.1:8080/api/v1/notifications | python3 -m json.tool
```

- The first request reads the five most recent retained notifications. `pageSize` is the query parameter; the quotes preserve the URL as one shell argument.
- `Content-Type` identifies the request body as JSON (required by the private HTTP boundary).
- `-d` selects POST and supplies an `info` card with an eight-second display duration.
- The final line selects the notification endpoint and formats the response.

The list contains a `notifications` array, newest first. Over time, the audience script produces `pixelpainter` following, `nightowl` subscribing, `bitbaron` cheering bits, `generouspanda` gifting subscriptions, `streamfriend` raiding, and `quietlurker` following. The seventh audience tick is a Nightbot message that the default bot filter removes. The script then repeats. It also emits a stream-start event at startup; it does not simulate stream endings.

Your POST returns a record with an assigned `seq`, an `id` such as `ntf-0023`, the supplied text, and `ttlMs: 8000`. The sequence and timestamp vary. Sending the POST again creates another card; this API does not deduplicate retries.

You will also see `chat` records even though the default `RELAY_CHAT_NOTIFICATIONS` policy is `hide`. The relay sequences and retains human chat, and counts it in statistics, before deciding whether to send chat cards to a device. The Nightbot line is filtered earlier, so it contributes neither a card nor a chat count.

## 5. Putting it together

Both the simulator and your HTTP request have reached the relay's notification hub. Now inspect the last boundary: the attached devices.

```sh
curl -fsS http://127.0.0.1:8080/api/v1/devices | python3 -m json.tool
```

- This reads the current device connections and formats the response.

The result is `{"devices":[]}`. The successful POST proves that the relay accepted and retained your card. It does not prove that a physical screen received or displayed it.

```mermaid
flowchart LR
  S[Simulated Twitch events] --> B[Event bus]
  B --> R[Card routing]
  B --> T[Statistics]
  P[HTTP notification POST] --> H[Device hub]
  R --> H
  T --> H
  H --> A[HTTP inspection]
  H --> L[TSB/3 over TCP 8099]
  L --> E[ESP32 and round LCD]
```

An ESP32 initiates a persistent TCP connection to port 8099. The relay sends binary `EVENT` and `STATS` frames there; the firmware does not poll this HTTP API. This tutorial bound that listener to loopback. The [firmware setup guide](firmware-setup.md) explains the LAN address and listener settings for a physical device.

The complete runnable example is the existing relay in simulated mode, which you have just exercised from source through its HTTP boundary. Its companion implementation is [SimulatedTwitchSource.scala](../../twitch-screen-relay/src/twitchscreen/relay/twitch/SimulatedTwitchSource.scala). The existing [container smoke script](../../tools/smoke_container.py) extends automated verification through a real TSB/3 handshake and shutdown; its run commands are in the [development guide](development.md#container-checks).

### Running the examples

<details>
<summary>Complete two-terminal workflow</summary>

This is the same workflow in one place. To replay it from scratch, stop the earlier relay first and begin in a parent directory without an existing `twitch-screen` checkout. Keep terminal 1 running after the final command:

```sh
git clone https://github.com/worxbend/twitch-screen.git
cd twitch-screen/twitch-screen-relay
RELAY_HTTP_HOST=127.0.0.1 RELAY_DEVICE_HOST=127.0.0.1 \
  RELAY_TWITCH_MODE=simulated ./mill --no-server run
```

- `git clone` creates the checkout; `cd` enters the runnable relay module directly.
- The final two lines bind both listeners to loopback and start the simulated source in the foreground.

Wait for the management startup message. Open terminal 2, then run:

```sh
curl -fsS http://127.0.0.1:8080/api/v1/health
curl -fsS http://127.0.0.1:8080/api/v1/status | python3 -m json.tool
curl -fsS http://127.0.0.1:8080/api/v1/stats | python3 -m json.tool
sleep 35
curl -fsS http://127.0.0.1:8080/api/v1/stats | python3 -m json.tool
curl -fsS 'http://127.0.0.1:8080/api/v1/notifications?pageSize=5' | python3 -m json.tool
curl -fsS \
  -H 'Content-Type: application/json' \
  -d '{"type":"info","title":"Hello round display","body":"This card came through HTTP","ttlMs":8000}' \
  http://127.0.0.1:8080/api/v1/notifications | python3 -m json.tool
curl -fsS http://127.0.0.1:8080/api/v1/devices | python3 -m json.tool
```

- The health request checks liveness; the status request inspects readiness and component state.
- The two statistics requests surround a 35-second observation interval.
- The first notification request lists recent records. The second declares JSON, posts an eight-second info card, and formats its assigned record.
- The final request inspects connected devices. Each `python3 -m json.tool` formats the preceding JSON response.

Expect health `Up`, status `200`, changing simulated statistics, a newly assigned notification sequence, and an empty device list. No physical screen is required. Finish with the next section's Ctrl+C shutdown step.

</details>

## 6. Stop the simulation and understand reset

The relay's recent cards, statistics, activity, and alerts live in memory. Press **Ctrl+C in terminal 1** and wait for the relay to exit.

The listeners close. Restarting the simulator starts its scripts, counters, and in-memory history again; there is no reset HTTP endpoint.

A device reconnecting during the same relay run can request a finite replay of retained events. A freshly booted device starts from the current sequence and does not receive an old backlog. The replay buffer is not durable storage and does not guarantee recovery after a relay restart. The [architecture reference](../reference/architecture.md#reconnects-and-delivery-limits) explains these boundaries.

## What you've learned

You have:

- Run the simulated source without Twitch credentials or hardware.
- Used liveness, statistics, and management endpoints on the loopback listener.
- Distinguished changing stream snapshots from sequenced notification cards.
- Published a card and located the TSB/3 connection that delivers it to an ESP32.

## Where to go next

- **Explore the bundled Admin Panel:** With the relay running, open **`http://127.0.0.1:8080/`** in your browser to inspect desired display intent (`Twitch`, `Generic`, `Weather`, `CPU`), live SSE telemetry, queue state, and the **Watch & Theme (TCP)** card (when an ESP32 is attached).
- **Try the CLI:** Run `PYTHONPATH=twitch-screen-ctl/src python3 -m twitch_screen_ctl --relay http://127.0.0.1:8080 dashboard get` from the repository root (see [`twitch-screen-ctl/README.md`](../../twitch-screen-ctl/README.md)).
- [Firmware setup](firmware-setup.md) connects a prepared board to the relay; [Standalone Smartwatch & Config](standalone-generic.md) covers watch faces, themes, and Chillmate sensors; [device build](device-build.md) covers the hardware and enclosure.
- [Relay setup](relay-setup.md) covers persistent configuration and deployment options.
- [Twitch application setup](twitch-app-setup.md) replaces simulated observations with a real channel.
- [Development](development.md) lists the automated checks, and [architecture](../reference/architecture.md) explains the implementation boundaries.
- Return to the [guidebook](../README.md) to choose another route.
