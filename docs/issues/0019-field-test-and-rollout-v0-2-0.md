---
id: ISSUE-0019
type: issue
title: v0.2.0 field test and rollout to all blinds
status: ready
spec: SPEC-0003
group: release
labels: [release, cosmo]
depends_on: [ISSUE-0018]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0019: v0.2.0 field test and rollout to all blinds

Pair one blind, run it for a week, then pair the rest and tag v0.2.0. Part of SPEC-0003.

## Acceptance criteria

- [ ] Motors confirmed as COSMO 2WAY and counted (closes the home-network open fact).
- [ ] Checklist: HA control, wall remote reflected, restart mid-repeat, power cut, state restore from backup with counter jump — results recorded.
- [ ] Range checked for every blind (RSSI in HA); freq_offset tuned with `unigtw scan cosmo` (ISSUE-0021).
- [ ] Remaining blinds paired; `v0.2.0` tagged; CHANGELOG updated.

## Test plan

Manual on rpi-04.

## Notes for the agent

Balcony-door blinds: test obstacle detection before automating them.

## Out of scope

Automations in HA.
