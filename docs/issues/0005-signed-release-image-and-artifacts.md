---
id: ISSUE-0005
type: issue
title: Signed release image and artifacts
status: in-progress
spec: SPEC-0001
group: readiness
labels: [supply-chain, ci]
depends_on: [ISSUE-0001, ISSUE-0003, ISSUE-0007]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0005: Signed release image and artifacts

Sign the release image (and SBOM) on `v*` tags so rpi-04 can verify what it pulls. Part of SPEC-0001.

## Acceptance criteria

- [x] CI `sign` job signs the image with cosign keyless (GitHub OIDC); `permissions:` grants `id-token: write` only to that job.
- [ ] `cosign verify` with the repo's identity succeeds; the command is documented.

## Test plan

Tag a pre-release on the fork and verify the signature from the workstation.

## Notes for the agent

Only after the fork exists on GitHub (ISSUE-0007).

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

`cosign verify` command documented in `agent/development`; verify after the first tagged release.
