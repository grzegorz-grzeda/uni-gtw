---
id: ISSUE-0009
type: issue
title: CC1101 driver over spidev and libgpiod
status: in-progress
spec: SPEC-0002
group: radio
labels: [radio, hardware]
depends_on: [ISSUE-0008]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0009: CC1101 driver over spidev and libgpiod

A `radio_ops_t` implementation for Linux: register access over spidev, reset with delay and status polling instead of MISO wait, GDO0 edge requests via libgpiod v2, and register profiles for Bresser and COSMO. Part of SPEC-0002.

## Acceptance criteria

- [x] `cc1101_linux.c` implements every `radio_ops_t` member used by the RX path; register writes go through one SPI transfer helper.
- [x] Reset/CHIP_RDY handled by delay plus status-byte polling; timeout returns an error (unit test with fake SPI).
- [x] Bresser profile sets 868.3 MHz, 8.21 kBaud, 57 kHz deviation, 270 kHz RX BW, sync AA2D, fixed length; COSMO profile copies upstream registers; `freq_offset` applied via FSCTRL0.
- [ ] `unigtw probe` on rpi-04 prints PARTNUM and VERSION of both modules (expected 0x00 / 0x14 or 0x04) — recorded in the issue.

## Test plan

Host: fake SPI records the init sequence and compares it with the expected register table per profile. Manual: `probe` on rpi-04.

## Notes for the agent

See `domain/rpi-spi-gpio` for why MISO cannot be polled. Upstream reference: `main/cc1101.c` (add the provenance header). libgpiod v2 API only.

## Out of scope

TX path (SPEC-0003).

## Implementation notes (2026-12-14)

No `radio_ops_t`: upstream's header is ESP-bound (ADR-0001 amendment); the driver sits on `cc1101_bus_t`. Left: `probe` on rpi-04.
