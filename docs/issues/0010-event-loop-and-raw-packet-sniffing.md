---
id: ISSUE-0010
type: issue
title: Event loop and raw packet sniffing
status: ready
spec: SPEC-0002
group: radio
labels: [radio, cli]
depends_on: [ISSUE-0009]
release: 0.1.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0010: Event loop and raw packet sniffing

The epoll loop with libgpiod edge fds and timerfds, the RX path from GDO0 edge to FIFO read, and `unigtw sniff` printing raw packets with RSSI for a chosen radio. Part of SPEC-0002.

## Acceptance criteria

- [ ] One thread; epoll watches each radio's gpiod request fd and a timerfd; no busy waits.
- [ ] On a GDO0 falling edge the FIFO is read, RSSI/LQI parsed, RX re-armed; FIFO overflow is recovered (SFRX) and counted.
- [ ] `unigtw sniff --radio bresser` on rpi-04 prints hex frames from the weather station with timestamps and RSSI — sample output recorded in the issue (also measures the transmit interval).
- [ ] SIGTERM stops the loop cleanly within 1 s.

## Test plan

Host: loop test with a fake radio_ops that signals through an eventfd. Manual: sniff on rpi-04.

## Notes for the agent

Replace upstream's FreeRTOS queue/task from `main/radio.c`; keep its re-arm sequence.

## Out of scope

Decoding, MQTT.
