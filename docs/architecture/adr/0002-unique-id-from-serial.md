---
id: ADR-0002
type: adr
title: Home Assistant unique_id derived from the channel serial
status: ready
group: architecture
related: [arch/linux-port]
created: 2026-12-14
updated: 2026-12-14
source: grill 2026-12-14 Q3
---

# ADR-0002: Home Assistant unique_id derived from the channel serial

## Context

Upstream builds `unique_id` from `mqtt_name`, which comes from the channel name; renaming a channel deletes and recreates the HA entity and loses its history. `unique_id` is part of the SemVer contract, so changing it later is a breaking change. There are no existing uni-gtw installations to stay compatible with.

## Decision

Keep upstream's topic layout (`unigtw/<name>/...`) for readability, but derive `unique_id` from the channel serial (COSMO) or the sensor ID (Bresser): `unigtw_<serial-hex>_<component>`.

## Consequences

- Renaming a channel changes topics but keeps HA entities and history.
- A Bresser sensor ID change (battery swap) creates a new device; the old one must be removed in HA.
- Not compatible with upstream HA entities; irrelevant here.
