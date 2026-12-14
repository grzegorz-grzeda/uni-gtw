---
id: domain/cosmo-radio
type: domain
title: Mobilus COSMO radio protocol
status: ready
group: radio
related: [arch/linux-port, ADR-0001]
created: 2026-12-14
updated: 2026-12-14
reviewed: 2026-12-14
source: upstream code and docs; research 2026-12-14
---

# Mobilus COSMO radio protocol

Facts about the 868 MHz protocol Mobilus blinds speak, as implemented by upstream uni-gtw. The port reuses `components/cosmo` for packet encoding and the CC1101 register set from `main/cc1101.c`. Vendor behaviour is reverse-engineered; verify on hardware before relying on it.

## Physical layer

- 2-FSK, ~2.4 kBaud (`MDMCFG4=0x36`, `MDMCFG3=0x83`), deviation ~50 kHz (`DEVIATN=0x50`).
- Sync word 0x2DD4 (16/16), 4-byte preamble (`MDMCFG1=0x22`).
- Fixed 9-byte packets, no CRC, no whitening (`PKTCTRL0=0x00`); CC1101 appends RSSI and LQI.
- Frequency: docs say 868.0 MHz (COSMO) and 868.2 MHz (COSMO 2WAY). Code sets base ~868.15 MHz (`FREQ2..0 = 0x21 0x63 0xF0`) with `CHANNR` 0 for 1-way and 1 for 2WAY; RX stays on channel 0 with a wide filter. Unresolved; the port keeps the code values and adds `freq_offset` (grill Q18).
- GDO0 as `IOCFG0=0x06`: asserts on sync, deasserts at packet end (falling edge = packet ready).

## Packet

- KeeLoq, 528 rounds, one fixed 64-bit key for all devices (`KEELOQ_KEY` in `components/cosmo/cosmo.c`); little-endian block.
- 16-bit rolling counter in the encrypted word; motors reject stale counters.
- 21-bit serial (low 5 bits not transmitted), 5-bit command; 2WAY adds a payload byte (position, feedback).

## Behaviour (upstream)

- TX: 1 + 3 repeats, 400 ms apart; a new command for the same serial aborts the repeats (`main/radio.c`).
- Pairing: as a secondary remote, put the MASTER remote in programming mode (hold STOP+UP 5 s), send STOP_UP, leave programming mode. Without a remote: factory-reset the motor, send PROG (becomes MASTER); this erases all paired remotes and maybe endpoints.
- Feedback: 2WAY motors answer with state and position; upstream polls `REQUEST_POSITION` every 60 s (one channel per 10 s tick, held off 45 s after a command) and marks a state timed out after 120 s without feedback.
- External remotes: packets from a known remote's serial update the channel state optimistically.

## Security

The fixed key means anyone in range who captures a remote's packets can forge further commands for it. Not fixable here.

## Sources

- https://alufers.github.io/uni-gtw/docs/internals/the_cosmo_protocol
- https://alufers.github.io/uni-gtw/docs/usage/pairing_devices
- upstream files `main/cc1101.c`, `main/radio.c`, `main/channel.c`, `main/background_worker.c`, `components/cosmo/cosmo.c` at `69295ae`
