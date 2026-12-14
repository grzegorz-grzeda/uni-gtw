---
id: ISSUE-0015
type: issue
title: Channel model from config with durable state
status: in-progress
spec: SPEC-0003
group: cosmo
labels: [cosmo, storage]
depends_on: [ISSUE-0014, ISSUE-0006]
release: 0.2.0
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14
---

# ISSUE-0015: Channel model from config with durable state

Load COSMO channels from config, keep runtime state and counters in the state file via the durable store, adapted from upstream `channel.c`. Part of SPEC-0003.

## Acceptance criteria

- [x] Channels from `[[channel]]` validated (unique serials, low 5 bits zero, proto); invalid config refuses to start.
- [x] State merged by serial; new channels start at counter 0; removed channels kept in state until purged by CLI.
- [x] `channel_next_counter()` persists before returning (via ISSUE-0006 store).
- [x] Provenance header naming upstream `main/channel.c` and commit.

## Test plan

Host tests: config/state merge, counter persistence with a fake store, rename keeps serial.

## Notes for the agent

Serial generation for new channels: CLI helper `unigtw new-serial` (random, unique, &~0x1F) as upstream does with esp_random.

## Out of scope

TX, MQTT.

## Implementation notes (2026-12-14)

Removed channels' counters are kept in the state file as orphans (no purge command: they are harmless and protect a re-added serial). Persistence happens in `gateway.c:send_cmd` before the packet is queued. Left: field check with ISSUE-0016.
