---
id: SPEC-0002
type: spec
title: Gateway service core and Bresser weather station (v0.1.0)
status: in-progress
group: bresser
labels: [linux-port]
related: [arch/linux-port, domain/bresser-7in1, domain/rpi-spi-gpio, ADR-0001, ADR-0003]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q1-Q24
---

# SPEC-0002: Gateway service core and Bresser weather station (v0.1.0)

The first release of the Linux Gateway service: the build, the event loop, the CC1101 driver over spidev and libgpiod, and receiving the Bresser 7-in-1 weather station into Home Assistant. It proves the radio stack without touching the blinds and replaces the owner's broken 868 MHz receiver.

## Problem

The owner's weather station has no working receiver, and the CC1101-on-Linux stack is unproven. Building blinds control on an unverified radio driver risks the motors and their rolling counters.

## Goals / Non-goals

- Goals: `linux/` builds and tests in CI; one CC1101 receives Bresser 7-in-1 frames on rpi-04; Home Assistant shows the weather sensors and diagnostics; deployed as a container.
- Non-goals: COSMO blinds (SPEC-0003), web UI, other Bresser variants beyond what the decoder handles for free.

## Users and stories

1. As the owner, I want the weather station's readings in Home Assistant, so that automations (blinds vs. wind and sun) have data.
2. As the owner, I want to see which sensor IDs are in range, so that I can configure mine and ignore the neighbour's.
3. As the owner, I want stale weather data shown as unavailable, so that a flat battery is visible.

## Decisions

- Adapt upstream, shared `components/cosmo`; own radio seam `cc1101_bus_t` because `main/radio_ops.h` is ESP-bound (grill Q1, ADR-0001 amendment).
- Single-threaded epoll loop (Q2); libmosquitto in the loop (Q11).
- TOML config read-only, JSON state (Q4, ADR-0003); tomlc17 vendored (Q20); cJSON (Q21).
- Decoder ported from rtl_433, radio parameters from BresserWeatherSensorReceiver (Q8).
- Sensor IDs listed in config; unknown IDs logged and shown by `sniff` (Q7, Q14).
- Weather as separate sensors under one HA device; `expire_after`; republish on HA birth (Q9, Q17).
- `unique_id` from sensor ID (ADR-0002).
- spidev-controlled CS; delay + status polling instead of MISO wait (Q10); GDO0 on GPIO24 for this radio, configurable (Q19).
- Diagnostics as HA entities and stderr logs (Q22). Bresser first, blinds in v0.2.0 (Q13).
- Image `debian:trixie-slim`, native arm64 CI, GHCR (Q15, Q16). MQTT 1883 with own user and ACL (Q24).

## Requirements

- Functional: receive, validate (LFSR digest) and decode 7-in-1 frames; publish temperature, humidity, wind speed/gust/direction, rain, light, UV, battery; CLI `run`, `sniff`, `probe`.
- Non-functional: a frame is published within 1 s of reception; the service survives MQTT broker restarts and reconnects.
- Security: no secrets in git or the image; non-root container with only its devices.
- Compliance: rtl_433-derived code keeps its GPL-2.0-or-later notice; tomlc17 MIT notice kept.

## Interfaces and contracts

- Config file v1 (TOML): `[mqtt]`, `[[radio]]` (spi device, gpiochip, gdo0 line, profile, freq_offset), `[bresser] ids = [...]`. SemVer-covered.
- MQTT: `unigtw/availability`; `unigtw/bresser_<id>/<field>`; discovery under `homeassistant/device/unigtw_bresser_<id>/config`. SemVer-covered.

## Testing strategy

- Host (Unity): Bresser decoder against rtl_433_tests captures; config parser; MQTT payload/discovery builders; CC1101 init sequence against a fake SPI.
- rpi-04 manual checklist: `probe` reads PARTNUM/VERSION; `sniff` shows frames; HA shows values; unplug the station battery → entities unavailable after expire_after.

## Rollout

Deploy via ISSUE-0003 to rpi-04; tag `v0.1.0`. No migration (new service).

## Acceptance criteria

- [ ] ISSUE-0008 … ISSUE-0013 done.
- [ ] HA shows live Bresser readings from rpi-04 for 24 h without gaps longer than expire_after.
- [ ] `v0.1.0` tagged; image on GHCR; CHANGELOG updated.

## Risks / Open questions

- Transmit interval unknown (~12 s quoted): measure, then set expire_after.
- CC1101 modules may be mislabelled 433 MHz parts or have large crystal error: `probe` plus freq_offset.
- Sensor ID may change after a battery swap.
