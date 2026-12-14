---
id: ISSUE-0003
type: issue
title: Deploy to rpi-04 with rollback
status: in-progress
spec: SPEC-0001
group: readiness
labels: [deployment]
depends_on: [ISSUE-0002]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0003: Deploy to rpi-04 with rollback

Ship the Gateway service as a `linux/arm64` Docker image and run it on rpi-04 with compose, pinned to a version tag, with a one-command rollback. Part of SPEC-0001.

## Acceptance criteria

- [x] `linux/Dockerfile` on `debian:trixie-slim` (runtime `libgpiod3`, `libmosquitto1`, `libcjson1`) is built on a native `ubuntu-24.04-arm` runner and pushed to GHCR on `v*` tags (grill Q15, Q16).
- [x] A compose snapshot for rpi-04 pins the image by tag and passes only `/dev/spidev0.0`, `/dev/spidev0.1` and the GDO0 gpiochip.
- [ ] Rollback procedure (previous tag) is written in `docs/agents/development.md` and tried once on rpi-04.
- [ ] home-network `docs/nodes/rpi-04.md` lists the service.

## Test plan

Manual on rpi-04: deploy vN, deploy vN+1, roll back to vN; blinds respond after each step.

## Notes for the agent

Needed by ISSUE-0013. Follow the otbr / sensor-bridge pattern on rpi-04 (`~/<service>/compose.yaml`). `dtparam=spi=on` is needed on the host.

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

Dockerfile, CI job and `linux/deploy/compose.yaml` written; rollback procedure in `agent/development`. Left: first push to GHCR, a rollback tried on rpi-04, home-network entry.
