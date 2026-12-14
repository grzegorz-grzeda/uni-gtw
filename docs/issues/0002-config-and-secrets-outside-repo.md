---
id: ISSUE-0002
type: issue
title: MQTT credentials and config outside the repo and image
status: in-progress
spec: SPEC-0001
group: readiness
labels: [security, config]
related: [ADR-0003]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0002: MQTT credentials and config outside the repo and image

The Gateway service reads its config (MQTT host, user, password, radio pins) from a file mounted at runtime, never baked in. Part of SPEC-0001.

## Acceptance criteria

- [x] Config file path is set by env var or flag; the MQTT password is read from a separate file whose path is in the TOML config; `linux/config.example.toml` holds placeholders only.
- [x] Real config is git-ignored; the image contains no config.
- [ ] gitleaks CI job passes on the full history.

## Test plan

Unit test for the config parser (missing keys, bad values). Manual: `docker image inspect` and `docker history` show no secrets.

## Notes for the agent

Config is TOML v1 (ADR-0003), part of the SemVer contract. The parser itself lands in ISSUE-0008; this issue covers the secret handling and the image/git checks.

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

gitleaks job unchanged; first run needs the fork (ISSUE-0007).
