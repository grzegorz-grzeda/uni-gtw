---
id: ISSUE-0004
type: issue
title: Least-privilege container
status: in-progress
spec: SPEC-0001
group: readiness
labels: [security, deployment]
depends_on: [ISSUE-0003]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0004: Least-privilege container

Run the Gateway service as a non-root user with only the devices it needs. Part of SPEC-0001.

## Acceptance criteria

- [x] Container user is non-root, member of the `spi` and `gpio` groups via `group_add`.
- [x] No `privileged: true`; `read_only: true` root fs with one writable volume for state; `cap_drop: [ALL]`.
- [ ] Service still controls a blind and receives the weather station.

## Test plan

Manual on rpi-04; `docker inspect` output recorded in the issue.

## Notes for the agent

Device group IDs differ between host and image: pass numeric GIDs.

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

Left: confirm on rpi-04 that the service works under these limits.
