---
id: domain/rpi-spi-gpio
type: domain
title: Raspberry Pi SPI, GPIO and Debian trixie libraries
status: ready
group: platform
related: [arch/linux-port, ADR-0001]
created: 2026-12-14
updated: 2026-12-14
reviewed: 2026-12-14
source: research 2026-12-14
---

# Raspberry Pi SPI, GPIO and Debian trixie libraries

Platform facts for running two CC1101 radios on rpi-04 (Pi 3B+, Raspberry Pi OS 64-bit, Debian 13 trixie). Versions go stale: recheck on upgrades.

## SPI

- `dtparam=spi=on` enables SPI0: MOSI GPIO10, MISO GPIO9, SCLK GPIO11, CE0 GPIO8 (`/dev/spidev0.0`), CE1 GPIO7 (`/dev/spidev0.1`). Two devices on two CS lines are fine.
- `spi-bcm2835` always drives CS as a software GPIO, so user space cannot hold CS low and poll MISO for CC1101 CHIP_RDY. The port uses a delay after reset plus status-byte polling instead (grill Q10).
- SPI1 on Pi ≤3 cannot do the CC1101's SPI mode: use SPI0.

## GPIO

- GPIO24 (pin 18) and GPIO25 (pin 22) are free with SPI0 on: GDO0 of the Bresser and COSMO radios (grill Q19). Pins are configurable.
- libgpiod in trixie is 2.2.1 (`libgpiod-dev`, runtime `libgpiod3`), **v2 API**: `gpiod_chip_open`, line/request configs, `gpiod_chip_request_lines`, `gpiod_line_request_get_fd` + `read_edge_events`. v1 calls are gone. LGPL-2.1+.
- Pi 3 GPIO is `/dev/gpiochip0`; on a Pi 5 verify the chip (was gpiochip4 on older kernels). Keep the path configurable.

## Libraries in trixie

- libmosquitto 2.0.21 (`libmosquitto1`), EPL-2.0 OR BSD-3-Clause; `mosquitto_socket()` + `loop_read/write/misc` fit an epoll loop (grill Q11).
- cJSON 1.7.18 (`libcjson-dev`), MIT (grill Q21).
- No C TOML library is packaged. tomlc99 is obsolete; cktan/tomlc17 (MIT, C99) is its successor, vendored (grill Q20).

## Containers and CI

- Pass `/dev/spidev0.0`, `/dev/spidev0.1`, `/dev/gpiochip0` as devices; host groups `spi` and `gpio` via numeric `group_add`; no privileged mode.
- GitHub `ubuntu-24.04-arm` runners are free for public repos (GA 2025-08-07): native arm64 image builds (grill Q15).

## Sources

- https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/README
- https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/spi/spi-bcm2835.c
- https://pinout.xyz/pinout/spi
- https://packages.debian.org/trixie/libgpiod-dev , https://packages.debian.org/trixie/libmosquitto-dev , https://packages.debian.org/trixie/libcjson-dev
- https://github.com/cktan/tomlc17
- https://github.blog/changelog/2025-08-07-arm64-hosted-runners-for-public-repositories-are-now-generally-available/
