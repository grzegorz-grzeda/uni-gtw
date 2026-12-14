---
id: ISSUE-0006
type: issue
title: Durable state: channels and rolling counters
status: in-progress
spec: SPEC-0001
group: readiness
labels: [reliability, storage]
related: [ADR-0003]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0006: Durable state: channels and rolling counters

Persist channels and rolling counters so a restart, power loss or redeploy never resets a counter. Part of SPEC-0001.

## Acceptance criteria

- [x] State (JSON, cJSON) writes are atomic (write temp, fsync, rename) and happen before each TX (grill Q5).
- [x] On load, a corrupt file is detected and the last good copy is used.
- [ ] State is in a volume and included in a backup to pc-01, with the restore procedure documented.

## Test plan

Unit tests: round trip, torn write, corrupt file. Manual: pull the plug mid-operation on rpi-04.

## Notes for the agent

Storage format is part of the SemVer contract. Counter jump +N happens only when state is restored from a backup (CLI `unigtw state restore`), never on a normal load (grill Q5). N is an open question: measure the motor's acceptance window.

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

Left: backup of the `unigtw-state` volume to pc-01 (home-network backup job). Restore procedure documented in `agent/development`.
