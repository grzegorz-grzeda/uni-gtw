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

How to build, test, run and change this repo. Design: `arch/linux-port`.

## Commands

- Port, canonical: `docker build -f linux/Dockerfile --target test .` builds on debian:trixie-slim, runs all Unity tests, then rebuilds the core with ASan/UBSan and runs them again. Context is the repo root (needs `components/cosmo`).
- Port, fast loop without installing libs: `docker build -f linux/Dockerfile --target deps -t unigtw-deps .` once, then `docker run --rm -v "$PWD":/src:ro -w /src unigtw-deps sh -c 'cmake -S linux -B /tmp/b && cmake --build /tmp/b -j && ctest --test-dir /tmp/b --output-on-failure'`.
- Port, native on trixie: `cmake -S linux -B linux/build && cmake --build linux/build && ctest --test-dir linux/build`. `-DUNIGTW_BUILD_APP=OFF` builds only the core + tests (no libgpiod/libmosquitto needed); `-DUNIGTW_SANITIZE=ON` adds ASan/UBSan.
- Format: clang-format 19 (Debian trixie) with `linux/.clang-format` over `linux/src linux/test linux/compat`; `third_party/` is excluded.
- CLI: `unigtw [--config PATH] [--verbose] run | check-config | probe | sniff [cosmo|bresser] | scan cosmo|bresser [--span kHz] [--step kHz] [--dwell s] | status | send <ch> up|down|stop|query|position N | pair <ch> stop_up|prog [--yes] | new-serial | state-restore <backup> [--counter-jump N] | version`. Config path also from `UNIGTW_CONFIG`.
- Protocol core tests (host): `make -C components/cosmo/test run`. First build fetches Unity v2.6.0 from GitHub (needs network). CTest alternative: `cmake -S components/cosmo/test -B components/cosmo/test/build && ctest --test-dir components/cosmo/test/build --output-on-failure`.
- Host compile check: `gcc -std=c11 -Wall -Wextra -DHOST_TEST -Icomponents/cosmo/include -c components/cosmo/cosmo.c`.
- Lint (port code): `clang-format --dry-run -Werror` with `linux/.clang-format` (LLVM style, matches upstream's 2-space C).
- Upstream ESP32 firmware: `idf.py --preset esp32 build` (ESP-IDF 6.0.1, not installed on the workstation). Web UI: `cd main/web && pnpm run check`.

## Port dependencies (Debian trixie)

- `libgpiod-dev` 2.x (v2 API only), `libmosquitto-dev`, `libcjson-dev`, `pkg-config`, `cmake`; tomlc17 vendored in `linux/third_party/`. See `domain/rpi-spi-gpio`.
- Licence notices: rtl_433-derived decoder (GPL-2.0-or-later), tomlc17 (MIT).

## Seams

- `cc1101_bus_t` (`linux/src/cc1101.h`): one SPI transfer with CS held + a delay. spidev implements it in `hw_linux.c`; `test_cc1101.c` implements a fake chip. Upstream `main/radio_ops.h` is ESP-bound and not used.
- Pure modules take time as an argument (`channel_*`, `txq_*`): tests drive a fake clock; `gateway.c` passes `time()` / CLOCK_MONOTONIC ms.
- `mqtt_msgs.c` builds every topic and JSON payload; `gateway.c` only publishes.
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

## Deploy on rpi-04 and roll back

1. Host prep (once): `dtparam=spi=on` in `/boot/firmware/config.txt`, reboot; `ls /dev/spidev0.* /dev/gpiochip0`.
2. In a folder on rpi-04: `linux/deploy/compose.yaml`, `.env` from `.env.example` (`GHCR_OWNER`, `UNIGTW_VERSION`, `SPI_GID`/`GPIO_GID` from `getent group spi gpio`), `config.toml` from `linux/config.example.toml`, `mqtt_password` (`sudo chown 10001 mqtt_password && chmod 400 mqtt_password`).
3. `docker compose run --rm unigtw check-config`, `docker compose run --rm unigtw probe`, then `docker compose up -d`.
4. Commands against the running service: `docker exec unigtw unigtw status`, `docker exec unigtw unigtw send living_room up`.
5. Rollback: set `UNIGTW_VERSION` to the previous tag in `.env`, `docker compose up -d`. State format v1 is shared by all 0.x versions; a future format change must ship a migration and say so in the CHANGELOG.
6. Verify a release image: `cosign verify ghcr.io/<owner>/unigtw:<version> --certificate-identity-regexp 'https://github.com/<owner>/uni-gtw/.github/workflows/linux.yml@refs/tags/v.*' --certificate-oidc-issuer https://token.actions.githubusercontent.com`.

State restore (after losing the volume): stop the service, copy the backup to the host, `docker compose run --rm -v ./backup.json:/b.json:ro unigtw state-restore /b.json --counter-jump 1000`, start it. The jump keeps counters ahead of what the motors last accepted (grill Q5).

## Git workflow in practice

- Commit straight to `main`, Conventional Commits, no AI attribution lines.
- Pull upstream fixes: `git fetch upstream && git merge upstream/master`. Keep upstream files unchanged where possible so merges stay clean; port code lives in `linux/`.
- Tags for the port: `vMAJOR.MINOR.PATCH` matching `linux/VERSION`. Upstream's bare `X.Y.Z` tags belong to the ESP32 firmware.
- Push only when the owner asks. Remote `origin` is the owner's fork `grzegorz-grzeda/uni-gtw` (default branch `main`).
