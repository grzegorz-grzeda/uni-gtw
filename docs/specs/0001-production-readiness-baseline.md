---
id: SPEC-0001
type: spec
title: Production readiness baseline
status: in-progress
group: readiness
labels: [ci, security, deployment]
related: [topic/product, agent/development]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14, gaps against the global IoT defaults and the project profile
---

# SPEC-0001: Production readiness baseline

The gaps between this repo after bootstrap and the owner's IoT defaults (secured CI/CD, signed artifacts, SBOM, updates with rollback, per-device identity), scaled to the project profile: an internal Linux service on one Raspberry Pi, no CRA duties, GPL-3.0.

## Problem

The port will control physical blinds (a lock-out risk at balcony doors) and hold MQTT credentials and rolling counters. Without a reproducible build, pinned supply chain, safe deployment and durable state, a bad update or a lost counter file leaves the blinds unusable.

## Goals / Non-goals

- Goals: every gap below closed with evidence; CI green on `main`.
- Non-goals: secure boot, FOTA and per-device identity in the CRA sense (no device is placed on the market; the Pi's OS is managed in home-network), ESP32 firmware hardening.

## Users and stories

1. As the owner, I want a broken release rolled back with one command, so that the blinds keep working.
2. As the owner, I want credentials kept out of the repo and the image, so that a public fork leaks nothing.
3. As the owner, I want to know what is inside the image, so that I can react to a vulnerability.

## Decisions

- Deployment as a Docker container on rpi-04 (mini grill Q7).
- No CRA scope (mini grill Q8); revisit if Q5 changes.
- Main-direct git, Conventional Commits, `vX.Y.Z` tags from `linux/VERSION` (Q1, Q9).

## Requirements

- Security: least-privilege container; no secrets in git or image; GitHub Actions pinned by SHA with least-privilege `permissions:`.
- Reliability: state written atomically and backed up; rollback to the previous image tag.
- Supply chain: SBOM and vulnerability audit for each release; signed release image.

## Interfaces and contracts

No public contract changes. Adds a config/secret file location and the image tag scheme (`vX.Y.Z`, `linux/arm64`).

## Testing strategy

CI jobs prove the pipeline parts (SBOM present, signature verifies, audit runs). Deployment and rollback are checked by hand on rpi-04 and recorded in the issue.

## Rollout

ISSUE-0003 is needed by the v0.1.0 release (ISSUE-0013) and ISSUE-0006 by the blinds (ISSUE-0015). Otherwise any order, except ISSUE-0007 (GitHub fork) before ISSUE-0001, ISSUE-0005 and the published part of ISSUE-0003.

## Acceptance criteria

- [ ] ISSUE-0001 … ISSUE-0007 done.
- [ ] `linux.yml` has no placeholder jobs left.

## Risks / Open questions

- Is a registry needed (GHCR) or does rpi-04 build locally? Decide in ISSUE-0003.
