---
id: ISSUE-0002
type: issue
title: MQTT credentials and config outside the repo and image
status: ready
spec: SPEC-0001
group: readiness
labels: [security, config]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0002: MQTT credentials and config outside the repo and image

The Gateway service reads its config (MQTT host, user, password, radio pins) from a file mounted at runtime, never baked in. Part of SPEC-0001.

## Acceptance criteria

- [ ] Config file path is set by env var or flag; an example file with placeholders lives in `linux/config.example.*`.
- [ ] Real config is git-ignored; the image contains no config.
- [ ] gitleaks CI job passes on the full history.

## Test plan

Unit test for the config parser (missing keys, bad values). Manual: `docker image inspect` and `docker history` show no secrets.

## Notes for the agent

Config format is part of the SemVer contract: version it from the start.

## Out of scope

Anything not listed in the acceptance criteria.
