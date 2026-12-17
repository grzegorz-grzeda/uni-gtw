---
id: SPEC-0003
type: spec
title: COSMO roller blinds control (v0.2.0)
status: in-progress
group: cosmo
labels: [linux-port]
related: [arch/linux-port, domain/cosmo-radio, ADR-0001, ADR-0002, ADR-0003, SPEC-0002]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q1-Q24
---

# SPEC-0003: COSMO roller blinds control (v0.2.0)

Control the Mobilus COSMO 2WAY roller blinds from Home Assistant through the second CC1101, with the channel, feedback and pairing behaviour of upstream uni-gtw, durable rolling counters and pairing from the CLI only.

## Problem

The blinds are controllable only from Mobilus remotes. The vendor hub (Cosmo GTW) was rejected for a local, open gateway on rpi-04. Rolling counters and pairing make mistakes costly: a lost counter or a stray PROG can make a motor stop responding.

## Goals / Non-goals

- Goals: open/close/stop/set position from HA; state and position from motor feedback; external Mobilus remotes reflected in HA; pairing via CLI; counters never go backwards.
- Non-goals: tilt and switch/light device classes unless trivial; gates; web UI; pairing from HA.

## Users and stories

1. As the owner, I want each blind as a cover in HA, so that I can automate it.
2. As the owner, I want moves made with the wall remote to show in HA, so that state stays true.
3. As the owner, I want to pair a new blind from the command line with the MASTER remote, so that pairing never happens by accident.
4. As the owner, I want a service restart or power loss never to desync a motor, so that blinds keep working.

## Decisions

- Logic adapted from upstream `main/channel.c`, `main/radio.c`, `main/mqtt.c`, `main/background_worker.c` (ADR-0001, grill Q1, Q23).
- Topics as upstream; `unique_id` from serial (ADR-0002, Q3).
- Channels in TOML config, counters and state in JSON state written atomically before each TX; counter jump only after restore (ADR-0003, Q4, Q5; ISSUE-0006).
- Pairing (PROG, STOP_UP) and raw commands via CLI only (Q6); serial discovery via `sniff` (Q7).
- Upstream COSMO registers plus `freq_offset`; GDO0 on GPIO25, CE0 (Q18, Q19).

## Requirements

- Functional: commands OPEN/CLOSE/STOP and set_position (2WAY); TX 1 + 3 repeats at 400 ms, cancelled by a newer command; position poll every 60 s (configurable), held off 45 s after a command; feedback timeout 120 s; external remote serials per channel.
- Non-functional: an HA command reaches the air within 200 ms.
- Reliability: the counter persisted (fsync) before TX; a corrupt state file falls back to the last good copy (ISSUE-0006).
- Safety: no automation path to PROG; documented warning about balcony doors.

## Interfaces and contracts

- Config v1 adds `[[channel]]`: name, serial, proto (`1way`/`2way`), device_class, external_remotes.
- State v1: per serial counter, state, position, timestamps.
- MQTT: `unigtw/<name>/{state,position,obstruction,rssi}`, `{command,set_position}`; HA device discovery with cover + obstruction + RSSI. All SemVer-covered.
- CLI: `unigtw pair <channel> --stop-up|--prog`, `unigtw send <channel> up|down|stop`, `unigtw sniff --radio cosmo`.

## Testing strategy

- Host: channel state machine (optimistic state, feedback, timeouts, external remotes) with a fake radio and fake clock; TX scheduling and cancellation; MQTT payloads; COSMO round trips with `components/cosmo`; captured COSMO frames from `sniff`.
- rpi-04 manual checklist: sniff the wall remote, pair one test blind via STOP_UP, OPEN/CLOSE/STOP/position from HA, wall remote reflected, restart mid-sequence keeps counters.

## Rollout

Pair one blind first, run a week, then the rest. Tag `v0.2.0` (MINOR: new entities and config keys).

## Acceptance criteria

- [ ] ISSUE-0014 … ISSUE-0019 and ISSUE-0021 done.
- [ ] One blind controlled from HA for a week without a lost command caused by counters.
- [ ] `v0.2.0` tagged, CHANGELOG updated.

## Risks / Open questions

- Motors not confirmed as COSMO 2WAY yet (home-network open fact).
- Counter jump N after restore unknown: measure the motor's acceptance window.
- Frequency discrepancy (868.15 vs 868.2 MHz); freq_offset may be needed per module. The Bresser module needed +100 kHz (2026-12-17), so scan every module with `unigtw scan` before pairing (ISSUE-0021).
- Range from the ground-floor workshop to upstairs blinds unmeasured.
