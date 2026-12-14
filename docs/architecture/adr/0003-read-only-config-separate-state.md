---
id: ADR-0003
type: adr
title: Read-only TOML config, separate JSON state file
status: ready
group: architecture
related: [arch/linux-port, ISSUE-0002, ISSUE-0006]
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q4, Q5, Q20, Q21
---

# ADR-0003: Read-only TOML config, separate JSON state file

## Context

Upstream keeps channels, MQTT credentials, hardware settings and rolling counters in one `config.json`, edited by the web UI and rewritten 5 s after changes (not atomic). The port has no web UI. Counters must never go backwards, and the owner already uses TOML for sensor-bridge on rpi-04.

## Decision

- Config: TOML (vendored tomlc17), written by the owner, mounted read-only. Channels, radios, sensor IDs, MQTT settings; secrets via a separate file path.
- State: JSON (cJSON), written only by the service, in a volume. Written atomically (temp, fsync, rename) before every TX. After restoring state from a backup, counters jump by N.
- Both formats carry a `version` field and are part of the SemVer contract.

## Consequences

- Config can be versioned and reviewed; the service never fights the owner's edits.
- Two formats to version instead of one.
- Adding a channel means editing the config and restarting the service (acceptable: rare).
