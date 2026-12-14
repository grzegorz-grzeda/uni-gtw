---
id: topic/product
type: topic
title: Product
status: ready
group: product
related: [SPEC-0002, SPEC-0003, arch/linux-port]
created: 2026-12-14
updated: 2026-12-14
source: bootstrap mini grill 2026-12-14 Q1-Q10
---

# Product

A Linux service on a Raspberry Pi that controls Mobilus COSMO roller blinds and receives a Bresser 7-in-1 weather station through CC1101 868 MHz radios, integrated with Home Assistant over MQTT. It is a fork of [alufers/uni-gtw](https://github.com/alufers/uni-gtw) (ESP32 firmware) that adds a Linux port in `linux/`.

## For whom

The owner's home: one Raspberry Pi (`rpi-04`, Pi 3B+, ground-floor workshop, Raspberry Pi OS) with two CC1101 modules on SPI0 (CE0 blinds, CE1 weather station). Home Assistant and Mosquitto run on `rpi-01`. Network context lives in the `home-network` repo (`docs/nodes/rpi-04.md`, `docs/network/expansion.md` item 14).

## Scope

- In: COSMO 2WAY (and 1-way) blind control and state feedback, pairing via an existing MASTER remote, Bresser 7-in-1 receive, MQTT with HA discovery, Docker deployment on rpi-04.
- Out: changes to the upstream ESP32 firmware, web UI, OTA, Wi-Fi provisioning, SX1262, selling or distributing devices.

## Commercial intent

Internal / hobby. The KeeLoq key for COSMO is a constant in upstream code and the fork is GPL-3.0, so selling it carries legal risk; revisit compliance (CRA, GDPR) if this ever changes.

## Decisions (bootstrap mini grill, 2026-12-14)

| Q | Decision |
|---|---|
| Q1 Git | main-direct: commit straight to `main` |
| Q2 Default branch | `master` renamed to `main`; upstream merged from `upstream/master` |
| Q3 Product | sentence above |
| Q4 Fork layout | keep the ESP32 code untouched; add `linux/`, sharing `components/cosmo` |
| Q5 Commercial | internal / hobby |
| Q6 SemVer contract | MQTT topics and payloads + HA entities (`unique_id`), config file format, persisted state format (channels, rolling counters) |
| Q7 Deployment | Docker container on rpi-04, devices `/dev/spidev0.*` and `/dev/gpiochip*` passed in (like `otbr` and `sensor-bridge` there) |
| Q8 Compliance | GDPR no, CRA no (private use, not placed on the market) |
| Q9 Versioning | own line from `v0.1.0` with `v` prefix, in `linux/VERSION`; upstream keeps its bare `X.Y.Z` tags |
| Q10 GitHub | fork on the owner's GitHub account (public, GPL); push only when the owner asks |

Earlier decisions (before bootstrap, 2026-12-14): language C for maximum reuse of upstream code; one service drives both radios.

## Releases

- v0.1.0 (SPEC-0002): service core, CC1101 on Linux, Bresser 7-in-1 into HA.
- v0.2.0 (SPEC-0003): COSMO blinds control.
- Readiness (SPEC-0001) runs alongside.

Design: `arch/linux-port`; decisions from the 2026-12-14 grill (Q1–Q24) are in SPEC-0002, SPEC-0003 and ADR-0001…0003.
