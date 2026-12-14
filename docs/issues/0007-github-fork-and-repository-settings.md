---
id: ISSUE-0007
type: issue
title: GitHub fork and repository settings
status: ready
spec: SPEC-0001
group: readiness
labels: [repo, security]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0007: GitHub fork and repository settings

Create the owner's public GitHub fork as `origin` and turn on the settings the baseline depends on. Part of SPEC-0001.

## Acceptance criteria

- [ ] Fork exists; `origin` points to it; `main` pushed with tags `v*` only (upstream tags not pushed unless wanted).
- [ ] Private vulnerability reporting enabled (SECURITY.md relies on it); Dependabot alerts on.
- [ ] Default workflow token permissions set to read-only.
- [ ] CI `linux` workflow green on `main`.

## Test plan

Check the settings pages; run CI once.

## Notes for the agent

Owner action: pushing and creating the fork happen only on the owner's request. Upstream's `build.yml` will also run on the fork (ESP32 builds in the `esp-builder` container).

## Out of scope

Anything not listed in the acceptance criteria.
