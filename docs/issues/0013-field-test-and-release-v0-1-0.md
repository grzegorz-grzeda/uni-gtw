---
id: ISSUE-0013
type: issue
title: v0.1.0 field test on rpi-04 and release
status: ready
spec: SPEC-0002
group: release
labels: [release, deployment]
depends_on: [ISSUE-0012, ISSUE-0003]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0013: v0.1.0 field test on rpi-04 and release

Wire the radio, deploy the container on rpi-04, run the checklist, and tag v0.1.0. Part of SPEC-0002.

## Acceptance criteria

- [ ] Wiring per `domain/rpi-spi-gpio` (Bresser radio on CE1/GPIO24) documented with a photo reference in home-network `docs/nodes/rpi-04.md`.
- [ ] Checklist done and recorded: `probe`, `sniff`, HA values for 24 h, battery-out → unavailable.
- [ ] Measured transmit interval written into `domain/bresser-7in1`; expire_after default adjusted.
- [ ] `v0.1.0` tag, GHCR image, CHANGELOG entry.

## Test plan

Manual on rpi-04; results in the issue.

## Notes for the agent

Needs `dtparam=spi=on` on rpi-04 (home-network change). Deployment mechanics come from ISSUE-0003.

## Out of scope

COSMO radio wiring can be done now but is tested in SPEC-0003.
