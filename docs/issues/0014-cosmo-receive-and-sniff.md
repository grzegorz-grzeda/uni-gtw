---
id: ISSUE-0014
type: issue
title: COSMO receive and sniff
status: in-progress
spec: SPEC-0003
group: cosmo
labels: [radio, cosmo]
depends_on: [ISSUE-0010]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0014: COSMO receive and sniff

Run the COSMO profile on radio 1 and decode frames with `components/cosmo`, so `sniff --radio cosmo` shows serial, command, counter and feedback from remotes and motors. Part of SPEC-0003.

## Acceptance criteria

- [x] `sniff --radio cosmo` prints decoded 1-way and 2WAY frames (serial hex, command name, counter, payload) and raw hex for undecodable ones.
- [ ] Owner's wall remote serial captured and recorded (not committed if considered sensitive: keep in config only).
- [ ] Captured frames saved as test fixtures; host tests decode them.

## Test plan

Host tests with fixtures; manual sniff on rpi-04.

## Notes for the agent

`cosmo_decode` tries both protocols like upstream `channel_update_from_packet`.

## Out of scope

TX.

## Implementation notes (2026-12-14)

Left: owner's remote serial and captured fixtures from rpi-04.
