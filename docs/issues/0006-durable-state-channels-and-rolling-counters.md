---
id: ISSUE-0006
type: issue
title: Durable state: channels and rolling counters
status: ready
spec: SPEC-0001
group: readiness
labels: [reliability, storage]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0006: Durable state: channels and rolling counters

Persist channels and rolling counters so a restart, power loss or redeploy never resets a counter. Part of SPEC-0001.

## Acceptance criteria

- [ ] State writes are atomic (write temp, fsync, rename) and happen before each TX.
- [ ] On load, a corrupt file is detected and the last good copy is used.
- [ ] State is in a volume and included in a backup to pc-01, with the restore procedure documented.

## Test plan

Unit tests: round trip, torn write, corrupt file. Manual: pull the plug mid-operation on rpi-04.

## Notes for the agent

Storage format is part of the SemVer contract. Consider leaving a counter gap (e.g. +16) after load in case the last write was lost.

## Out of scope

Anything not listed in the acceptance criteria.
