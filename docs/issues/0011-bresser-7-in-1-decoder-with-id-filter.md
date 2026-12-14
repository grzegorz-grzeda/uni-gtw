---
id: ISSUE-0011
type: issue
title: Bresser 7-in-1 decoder with ID filter
status: in-progress
spec: SPEC-0002
group: bresser
labels: [decoder, bresser]
depends_on: [ISSUE-0010]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0011: Bresser 7-in-1 decoder with ID filter

Port rtl_433's `bresser_7in1.c` (de-whitening, LFSR digest, fields) to a pure C function, filter by configured sensor IDs, and log unknown IDs. Part of SPEC-0002.

## Acceptance criteria

- [x] `bresser7_decode()` returns all fields (temperature, humidity, wind avg/gust/dir, rain, light, UV, battery, startup) for valid frames and rejects bad digests.
- [ ] Unit tests pass against at least 3 captures from rtl_433_tests and one capture from the owner's station (from ISSUE-0010).
- [x] Frames from IDs not in `[bresser] ids` are logged once per ID per hour and shown by `sniff` with the decoded ID, never published.
- [x] The file carries rtl_433's copyright and GPL-2.0-or-later notice and the upstream commit it was taken from.

## Test plan

Unity tests with fixtures in `linux/test/fixtures/bresser/`.

## Notes for the agent

rtl_433 checks `msg[21]` etc. after XOR 0xAA; keep its field scaling. See `domain/bresser-7in1`.

## Out of scope

Other Bresser models (5-in-1, 6-in-1).

## Implementation notes (2026-12-14)

Tests use 8 frames from the rtl_433 decoder's doc comment (no 7-in-1 captures exist in rtl_433_tests). Left: one capture from the owner's station.
