---
id: arch/linux-port
type: architecture
title: Linux port architecture
status: ready
group: architecture
related: [ADR-0001, ADR-0002, ADR-0003, domain/cosmo-radio, domain/bresser-7in1, domain/rpi-spi-gpio]
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q1-Q24
---

# Linux port architecture

The Gateway service is one single-threaded C process on rpi-04 that drives two CC1101 radios and bridges them to Home Assistant over MQTT. It reuses upstream's protocol core and adapts the rest (ADR-0001; upstream's `radio_ops.h` is ESP-bound, so the port has its own `cc1101_bus_t` seam).

## Components

```
linux/
  src/main.c          CLI: run | check-config | probe | sniff | status | send | pair | new-serial | state-restore
  src/gateway.c       epoll loop: signalfd, gpiod edge fds, mosquitto socket, control socket; 1 s tick
  src/radio.c         one CC1101: spidev + GDO0 edge request + driver
  src/hw_linux.c      spidev bus (SPI mode 0) and libgpiod v2 falling-edge requests
  src/cc1101.c        driver over cc1101_bus_t; register profiles cosmo (upstream) and bresser
  src/bresser.c       7-in-1 decoder (from rtl_433, GPL-2.0+)
  src/channel.c       COSMO channel state machine, feedback, timeouts, position poll (adapted)
  src/txq.c           TX scheduler: 1 + 3 repeats, 400 ms, cancel on newer command (adapted)
  src/state.c         state file: atomic write before TX, .bak fallback, restore with counter jump
  src/config.c        TOML config (tomlc17, read-only)
  src/mqtt_msgs.c     topics, payloads, HA discovery (pure)
  src/mqtt_client.c   libmosquitto driven from the loop (no threads)
  src/ctl.c, ctl_cmd.c  Unix control socket used by status/send/pair
  compat/             esp_err.h, esp_log.h so cosmo.c builds unchanged
  third_party/tomlc17/
components/cosmo/     shared with upstream (encode/decode, KeeLoq)
```

Adapted files carry a header naming the upstream file and commit they came from (grill Q23).

## Data flow

- RX: CC1101 asserts GDO0 → libgpiod edge event on the request fd → loop reads the FIFO over spidev → Bresser decoder or `cosmo_decode` → channel/sensor update → MQTT publish.
- TX (COSMO): MQTT command or CLI → channel bumps the counter → state file written atomically (fsync, rename) → packet queued in `txq`, sent now and 3 more times 400 ms apart (the loop's epoll timeout is the next due time, so no separate timerfd); a new command for the same channel cancels the repeats.
- Timers: one 1 s tick (MQTT keepalive, republish after HA birth, stats every 60 s); every 10 s one feedback timeout and one position query.
- Control socket (`control_socket`, mode 0600): `status`, `send`, `pair` from the CLI reach the running daemon, which alone owns the radios.

## Concurrency

One thread, one epoll set (grill Q2). No locks. Long operations do not exist (packets are 9–25 bytes; SPI transfers take microseconds).

## Configuration and state

- Config (TOML, mounted read-only): MQTT host/user/password file, radio SPI device, GDO0 GPIO, freq_offset per radio, Bresser sensor IDs, COSMO channels (name, serial, protocol, device class, external remote serials). See ADR-0003.
- State (JSON via cJSON, writable volume): per-channel counter, last state, position, timestamps. Written atomically before every TX. After a restore from backup, counters jump by N (grill Q5).

## MQTT contract (SemVer)

- Prefix `unigtw` (configurable); `<p>/availability` with LWT; per channel `<p>/<name>/{state,position,obstruction,rssi}` and `{command,set_position}`; weather and diagnostics under the Bresser device.
- HA device discovery, `unique_id` from the channel serial or Bresser sensor ID (ADR-0002).
- On `homeassistant/status` = `online`: republish discovery, then state (grill Q17). Weather sensors use `expire_after`.
- Diagnostic entities: RSSI, last packet age, radio errors, version (grill Q22).

## Deployment

Docker image `debian:trixie-slim` + `libgpiod3`, `libmosquitto1`, `libcjson1` (grill Q16), built on native arm64 CI runners, pushed to GHCR, pulled by tag on rpi-04 (grill Q15; SPEC-0001 ISSUE-0003, ISSUE-0004). MQTT on 1883 in the LAN with its own user and ACL (grill Q24).

## Threat model (short)

- Radio: COSMO commands are forgeable by anyone in range (fixed KeeLoq key); out of scope.
- MQTT: a leaked password lets an attacker move blinds; ACL limits the service to its topics. Pairing is not reachable over MQTT (grill Q6).
- Host: the container sees only its SPI and GPIO devices, runs non-root (ISSUE-0004).
- Safety: blinds at balcony doors can lock someone out; keep motor obstacle detection and endpoints intact; never send PROG from automation.
