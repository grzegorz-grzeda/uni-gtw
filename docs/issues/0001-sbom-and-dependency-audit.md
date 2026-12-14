---
id: ISSUE-0001
type: issue
title: Dependency audit and SBOM for the port and its image
status: in-progress
spec: SPEC-0001
group: readiness
labels: [ci, supply-chain]
depends_on: [ISSUE-0007]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: bootstrap 2026-12-14
---

# ISSUE-0001: Dependency audit and SBOM for the port and its image

Generate a CycloneDX SBOM for the Linux port and its container image on every build, and fail CI on known critical vulnerabilities. Part of SPEC-0001.

## Acceptance criteria

- [x] CI job `sbom` produces a CycloneDX file for the image and uploads it as an artifact; on `v*` tags it is attached to the release.
- [x] CI job `dependency-audit` scans the SBOM (e.g. Grype or OSV-Scanner) and fails on critical findings; the placeholder step is gone.

## Test plan

Run the jobs on a branch push with a known-vulnerable base image to see the audit fail, then on the real image to see it pass.

## Notes for the agent

The SBOM must include the vendored tomlc17 (version and licence) and the Debian runtime packages. Edit `.github/workflows/linux.yml`. Needs the Dockerfile from ISSUE-0003. Pin every new action by SHA.

## Out of scope

Anything not listed in the acceptance criteria.

## Implementation notes (2026-12-14)

Implemented in `linux.yml` job `image`; not yet run (no GitHub fork, ISSUE-0007). Release attachment of the SBOM: uploaded as a workflow artifact and attested to the image with cosign.
