---
id: topic/history
type: topic
title: Project history
status: ready
group: product
created: 2026-12-14
updated: 2026-12-14
source: bootstrap history scout 2026-12-14
---

# Project history

Upstream uni-gtw was written by one maintainer (alufers) in seven weeks, April 8 to May 24, 2026, and has been dormant since. This fork starts from upstream `69295ae` (`0.2.1-2`) on 2026-12-14.

## Timeline

- 2026-04-08 first commit `11ec941`; 49 commits in April, 60 in May.
- Tags `0.0.1`–`0.0.6` (May 5–7), `0.1.0` (05-08), `0.1.1` (05-12), `0.2.0` (05-14), `0.2.1` (05-21): bursty, bare `X.Y.Z`.
- Last commit `69295ae` 2026-05-24 (docs). No activity for ~6.5 months before the fork.

## Areas

- Hotspots: `main/web/src`, `main/webserver.c`, `docs/docs`, `main/radio.c`, `components/cosmo`, `main/config.c`, `main/channel.c`, `.github/workflows`.
- Quiet: `components/` (since 2026-04-15), `tools/`, `libs/` (since 2026-05-05).
- Committed `node_modules` was removed in `236774e`, so raw churn counts for `main/web` are inflated.

## Conventions

- Upstream pushes straight to `master`; one PR ever (#11, SX1261, merge commit, no review). `master` is unprotected.
- Commit subjects: imperative sentence case ("Add …", "Fix …"), no Conventional Commits. This fork uses Conventional Commits from 2026-12-14.
- Version from `git describe` (no `PROJECT_VER`).
- Tests: host Unity tests for `components/cosmo` only (`components/cosmo/test`); not run in upstream CI. Feature commits rarely touch tests.

## In flight upstream

- Branch `oled-display` (`cc17f88`, "non-working OLED display support"), unmerged, 19 commits behind.
- Issues #6 (docs webpage) and #7 (Polish translation, apparently done but open).

## Debt and signals

- Repeated CI and formatting fix commits; actions pinned by major tag, builder image `:latest`.
- "Try fixing … memory leak while saving config": possibly unresolved.
- `sdkconfig` and `sdkconfig.old` committed.
- OTA URL hardcoded to `alufers/uni-gtw` (`main/ota.c`): irrelevant for the Linux port, relevant if the fork ever ships ESP32 builds.
- CLAUDE.md says IDF v6.0.0, `dependencies.lock` pins 6.0.1.
