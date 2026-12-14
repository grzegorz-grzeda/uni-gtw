---
id: ISSUE-0018
type: issue
title: MQTT cover entities for blinds
status: in-progress
spec: SPEC-0003
group: mqtt
labels: [mqtt, home-assistant, cosmo]
depends_on: [ISSUE-0017, ISSUE-0012]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0018: MQTT cover entities for blinds

Expose each channel as an HA device with cover, obstruction and RSSI entities, and accept commands and set_position over MQTT. Part of SPEC-0003.

## Acceptance criteria

- [x] Discovery `homeassistant/device/unigtw_<serial>/config` with cover (+ position for 2WAY), obstruction binary_sensor, RSSI diagnostic; `unique_id` `unigtw_<serial>_<component>`.
- [x] `unigtw/<name>/command` accepts OPEN/CLOSE/STOP; `set_position` 0..100 for 2WAY; state and position published retained.
- [x] Renaming a channel in config keeps the HA entity (same unique_id), and old topics' retained messages are cleared.
- [x] No MQTT path triggers PROG or STOP_UP (test).

## Test plan

Host payload tests; manual HA check.

## Notes for the agent

Upstream reference `main/mqtt.c:build_discovery_json` (provenance header).

## Out of scope

Switch/light device classes.

## Implementation notes (2026-12-14)

Left: check in Home Assistant, including a rename.
