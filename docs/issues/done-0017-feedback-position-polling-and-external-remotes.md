---
id: ISSUE-0017
type: issue
title: Feedback, position polling and external remotes
status: done
spec: SPEC-0003
group: cosmo
labels: [cosmo]
depends_on: [ISSUE-0016]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0017: Feedback, position polling and external remotes

Apply motor feedback and external remote packets to channel state, poll positions of 2WAY channels, and time out unconfirmed states, following upstream. Part of SPEC-0003.

## Acceptance criteria

- [x] Feedback packets update state, position and obstruction; external remote UP/DOWN/STOP set optimistic state.
- [x] Position poll every `position_query_interval_s` (default 60), one channel per 10 s tick, held off 45 s after a command.
- [x] Unconfirmed optimistic state times out after `feedback_timeout_s` (default 120).
- [x] All behaviours covered by host tests with a fake clock.

## Test plan

Host tests ported from the behaviour in upstream `channel.c` and `background_worker.c`.

## Notes for the agent

Keep upstream's mapping of partial/comfort/obstruction to HA states.

## Out of scope

Tilt.

## Implementation notes (2026-12-14)

Covered by `test_channel` with a fake clock.
