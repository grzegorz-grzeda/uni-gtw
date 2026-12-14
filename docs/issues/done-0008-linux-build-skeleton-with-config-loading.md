---
id: ISSUE-0008
type: issue
title: Linux build skeleton with config loading
status: done
spec: SPEC-0002
group: build
labels: [build, config, ci]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0008: Linux build skeleton with config loading

A `linux/` CMake project producing the `unigtw` binary with CLI parsing, version from `linux/VERSION`, TOML config loading (vendored tomlc17) and host unit tests wired into CI. Part of SPEC-0002.

## Acceptance criteria

- [x] `cmake -S linux -B linux/build && cmake --build linux/build` builds `unigtw` on Debian trixie (amd64) with libgpiod, libmosquitto and cJSON found via pkg-config.
- [x] `unigtw --version` prints the content of `linux/VERSION`; `unigtw --help` lists `run`, `sniff`, `probe`.
- [x] Config v1 parser loads `linux/config.example.toml` and rejects missing or invalid keys with a clear error (unit tests).
- [x] `ctest --test-dir linux/build` runs the Unity tests; the CI `build` job in `linux.yml` runs them (no longer skipped).
- [x] tomlc17 is in `linux/third_party/tomlc17/` with its LICENSE; clang-format check passes on `linux/src`.

## Test plan

Unity tests for config parsing: valid example, missing `[mqtt]`, bad GPIO number, unknown profile.

## Notes for the agent

Reuse Unity via FetchContent like `components/cosmo/test`. Keep `components/cosmo` compiled with `HOST_TEST` stubs or a small Linux log shim. Secrets: the MQTT password comes from a file path in config (ISSUE-0002).

## Out of scope

Radio access, MQTT connection.

## Implementation notes (2026-12-14)

CI runs the tests through `docker build --target test` in job `test`.
