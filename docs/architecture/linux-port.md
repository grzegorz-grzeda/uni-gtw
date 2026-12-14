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

The Gateway service is one single-threaded C process on rpi-04 that drives two CC1101 radios and bridges them to Home Assistant over MQTT. It reuses upstream's protocol core and radio interface and adapts the rest (ADR-0001).

## Components

```
linux/
  src/main.c          CLI: run | sniff | pair | send | probe
  src/loop.c          epoll loop: gpiod edge fds, mosquitto socket, timerfds
  src/cc1101_linux.c  radio_ops_t over spidev + libgpiod (one instance per radio)
  src/profile_*.c     register profiles: cosmo (upstream registers + freq_offset), bresser
  src/bresser.c       7-in-1 decoder (from rtl_433, GPL-2.0+)
  src/channel.c       COSMO channels, TX repeats, feedback, timeouts (adapted from upstream)
  src/state.c         state file: atomic write before TX
  src/config.c        TOML config (tomlc17, read-only)
  src/mqtt.c          libmosquitto bridge, HA discovery
  third_party/tomlc17/
components/cosmo/     shared with upstream (encode/decode, KeeLoq)
main/radio_ops.h      shared radio interface
```

Adapted files carry a header naming the upstream file and commit they came from (grill Q23).

## Data flow

- RX: CC1101 asserts GDO0 → libgpiod edge event on the request fd → loop reads the FIFO over spidev → Bresser decoder or `cosmo_decode` → channel/sensor update → MQTT publish.
- TX (COSMO): MQTT command or CLI → channel bumps the counter → state file written atomically (fsync, rename) → packet sent, then 3 repeats on a 400 ms timerfd; a new command for the same channel cancels the repeats.
- Timers: position poll, feedback timeout, MQTT keepalive.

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
