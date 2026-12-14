---
id: ISSUE-0012
type: issue
title: MQTT bridge and Home Assistant discovery for weather
status: in-progress
spec: SPEC-0002
group: mqtt
labels: [mqtt, home-assistant]
depends_on: [ISSUE-0011]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0012: MQTT bridge and Home Assistant discovery for weather

libmosquitto integrated in the epoll loop: availability with LWT, HA device discovery for the weather sensors and diagnostics, republish on HA birth, and publishing decoded readings. Part of SPEC-0002.

## Acceptance criteria

- [x] Connects with user/password from config (password file), reconnects with backoff; `unigtw/availability` online/offline with LWT, retained.
- [x] Discovery `homeassistant/device/unigtw_bresser_<id>/config` with sensors: temperature, humidity, wind_speed (avg, gust), wind_direction, precipitation, illuminance, UV index, battery; `unique_id` `unigtw_bresser_<id>_<field>`; `expire_after` from config (default 300 s).
- [x] Diagnostic entities: RSSI, last packet age, radio error count, version.
- [x] On `homeassistant/status` = `online`, discovery then state are republished.
- [x] Builders for topics and payloads are unit-tested (JSON compared field by field).

## Test plan

Host: payload builder tests; an integration test against a local `mosquitto` in CI if available, else manual. Manual: HA shows entities.

## Notes for the agent

Use `mosquitto_socket()` and `mosquitto_loop_read/write/misc` from the loop; `mosquitto_want_write()` drives EPOLLOUT. Upstream reference for discovery JSON: `main/mqtt.c` (add provenance header). MQTT user and ACL on rpi-01 Mosquitto are set up by the owner (home-network repo).

## Out of scope

Cover entities (SPEC-0003).

## Implementation notes (2026-12-14)

Left: check entities in Home Assistant (ISSUE-0013).
