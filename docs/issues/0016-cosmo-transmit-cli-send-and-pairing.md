---
id: ISSUE-0016
type: issue
title: COSMO transmit, CLI send and pairing
status: in-progress
spec: SPEC-0003
group: cosmo
labels: [cosmo, radio, cli]
depends_on: [ISSUE-0015, ISSUE-0009]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0016: COSMO transmit, CLI send and pairing

The TX path: encode with `cosmo_encode`, transmit with 3 repeats at 400 ms via timerfd, cancel on a newer command, plus CLI `send` and `pair`. Part of SPEC-0003.

## Acceptance criteria

- [x] TX waits for the radio to leave TX state with a bounded poll, then returns to RX.
- [x] Repeats scheduled on timerfd; a new command for the same serial cancels pending repeats (unit test with fake clock).
- [x] `unigtw send <ch> up|down|stop` and `unigtw pair <ch> --stop-up|--prog` work against a running service (local control socket) and refuse unknown channels; `--prog` asks for confirmation.
- [ ] Manual: a test blind paired via STOP_UP with the MASTER remote and moved with `send` — recorded in the issue.

## Test plan

Host: scheduling and cancellation; manual on rpi-04.

## Notes for the agent

CLI talks to the running daemon over a Unix socket in the state volume (one process owns the radio). Upstream reference `main/radio.c:radio_do_tx`.

## Out of scope

Feedback handling, MQTT.

## Implementation notes (2026-12-14)

Repeats are scheduled by `txq` deadlines in the epoll timeout. CLI form: `unigtw pair <ch> stop_up|prog [--yes]`. Left: pairing a test blind.
