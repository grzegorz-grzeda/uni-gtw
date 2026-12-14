---
id: ISSUE-0007
type: issue
title: GitHub fork and repository settings
status: done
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

- [x] Fork exists; `origin` points to it; `main` pushed with tags `v*` only (upstream tags not pushed unless wanted).
- [x] Private vulnerability reporting enabled (SECURITY.md relies on it); Dependabot alerts on.
- [x] Default workflow token permissions set to read-only.
- [x] CI `linux` workflow green on `main`.

## Test plan

Check the settings pages; run CI once.

## Notes for the agent

Owner action: pushing and creating the fork happen only on the owner's request. Upstream's `build.yml` will also run on the fork (ESP32 builds in the `esp-builder` container).

## Out of scope

Anything not listed in the acceptance criteria.

## Progress (2026-12-14)

Fork `grzegorz-grzeda/uni-gtw` created; default branch set to `main` (upstream's `master` stays as the fork's mirror branch); `origin` added and `main` pushed, no upstream tags. Actions enabled (forks start with workflows off), private vulnerability reporting and Dependabot alerts on, default token read-only. First `linux` run green: lint, test, image (arm64), secret-scan.
