---
id: ADR-0001
type: adr
title: Adapt upstream channel and MQTT logic instead of emulating ESP-IDF
status: ready
group: architecture
related: [arch/linux-port]
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q1, Q2, Q23
---

# ADR-0001: Adapt upstream channel and MQTT logic instead of emulating ESP-IDF

## Context

Upstream `main/channel.c`, `mqtt.c`, `config.c` and `radio.c` depend on FreeRTOS, esp_mqtt, NVS and LittleFS. Only `components/cosmo` and `main/radio_ops.h` are platform-free. Options: a compatibility layer emulating ESP-IDF so upstream compiles unchanged; adapting the logic into `linux/`; or rewriting from scratch with only `cosmo.c`.

## Decision

Adapt. `components/cosmo` and `main/radio_ops.h` are used as-is; channel, MQTT and config logic is rewritten in `linux/` following upstream behaviour, on a single-threaded epoll loop. Each adapted file names its upstream source file and commit, and upstream merges are followed by a diff review of those files.

## Consequences

- No FreeRTOS/esp_mqtt emulation to maintain; the Linux code is idiomatic and testable on the host.
- Protocol fixes in `components/cosmo` arrive by `git merge upstream/master`; behaviour fixes in channel/MQTT logic must be ported by hand. Acceptable because upstream has been dormant since 2026-05-24.
