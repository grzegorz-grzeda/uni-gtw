---
id: agent/development
type: agent
title: Development guide
status: ready
group: tooling
created: 2026-12-14
updated: 2026-12-14
source: bootstrap stack scout 2026-12-14
---

# Development guide

How to build, test and change this repo. The Linux port in `linux/` does not exist yet; ISSUE-0008 creates it and must add its build/test/run commands here. Design: `arch/linux-port`.

## Commands

- Protocol core tests (host): `make -C components/cosmo/test run`. First build fetches Unity v2.6.0 from GitHub (needs network). CTest alternative: `cmake -S components/cosmo/test -B components/cosmo/test/build && ctest --test-dir components/cosmo/test/build --output-on-failure`.
- Host compile check: `gcc -std=c11 -Wall -Wextra -DHOST_TEST -Icomponents/cosmo/include -c components/cosmo/cosmo.c`.
- Lint (port code): `clang-format --dry-run -Werror` with `linux/.clang-format` (LLVM style, matches upstream's 2-space C).
- Upstream ESP32 firmware: `idf.py --preset esp32 build` (ESP-IDF 6.0.1, not installed on the workstation). Web UI: `cd main/web && pnpm run check`.

## Port dependencies (Debian trixie)

- `libgpiod-dev` 2.x (v2 API only), `libmosquitto-dev`, `libcjson-dev`, `pkg-config`, `cmake`; tomlc17 vendored in `linux/third_party/`. See `domain/rpi-spi-gpio`.
- Licence notices: rtl_433-derived decoder (GPL-2.0-or-later), tomlc17 (MIT).

## Seams

- `main/radio_ops.h`: the radio driver interface (`init`, `enter_rx`, `handle_rx_irq`, `transmit`, ...). The port adds a spidev + libgpiod implementation; the protocol layer stays unaware of the platform.
- `components/cosmo`: pure functions (`cosmo_encode`, `cosmo_decode`), testable on the host with `HOST_TEST`.
- MQTT topics and HA discovery: public contract (SemVer).

## Gotchas

- Include the protocol header as `"cosmo/cosmo.h"`, never `"cosmo.h"` (shadowed by `main/cosmo.h`).
- KeeLoq block is little-endian (`data[0]` is the LSB).
- CC1101 appends 2 status bytes (RSSI, LQI) after each 9-byte packet.
- Frequency: docs say 868.2 MHz for COSMO 2WAY; `main/cc1101.c` sets base ~868.15 MHz with channels 0/1. Verify on hardware.
- Rolling counters must survive restarts, or motors reject commands (ADR-0003, ISSUE-0006).
- On the Pi, spidev drives CS itself: the upstream `wait_miso` CHIP_RDY trick cannot work; use delay + status polling.
- One process owns the radios; CLI subcommands that send (`send`, `pair`) talk to the running daemon, never open spidev themselves.
- Adapted files start with a provenance header: upstream path and commit (ADR-0001).
- Submodules (`components/esp_littlefs`, `libs/json-gen-c`) are only needed for the ESP32 build.

## Git workflow in practice

- Commit straight to `main`, Conventional Commits, no AI attribution lines.
- Pull upstream fixes: `git fetch upstream && git merge upstream/master`. Keep upstream files unchanged where possible so merges stay clean; port code lives in `linux/`.
- Tags for the port: `vMAJOR.MINOR.PATCH` matching `linux/VERSION`. Upstream's bare `X.Y.Z` tags belong to the ESP32 firmware.
- Push only when the owner asks. Remote `origin` (owner's GitHub fork) does not exist yet.
