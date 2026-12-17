---
id: ISSUE-0020
type: issue
title: Bresser 6-in-1 decoder and partial-message merge
status: done
spec: SPEC-0002
group: bresser
labels: [decoder, bresser]
depends_on: [ISSUE-0011]
release: 0.1.0
created: 2026-12-18
updated: 2026-12-18
source: rpi-04 field test 2026-12-17
---

# ISSUE-0020: Bresser 6-in-1 decoder and partial-message merge

The owner's station is sold as a 5-in-1 (temperature, humidity, rain, wind speed and direction) and transmits the 6-in-1 protocol, not 7-in-1 as SPEC-0002 assumed. Port rtl_433's `bresser_6in1.c` next to the 7-in-1 decoder and handle its alternating messages. Part of SPEC-0002.

## Acceptance criteria

- [x] `bresser6_decode()` checks the LFSR digest (gen 0x8810, key 0x5412) and the add-with-carry checksum, returns 32-bit ID, temperature/humidity, wind, rain, UV, battery as rtl_433 does; non-weather sensor types (thermo/hygro, pool, soil) are rejected.
- [x] `bresser_decode_packet()` tries 7-in-1, then 6-in-1, on the same CC1101 profile (868.3 MHz, sync AA2D, 26-byte packets).
- [x] One `bresser_t` reading type with `has_*` flags per field group; `bresser_merge()` keeps groups a message does not carry.
- [x] Gateway keeps the last reading per configured ID, publishes the merged state, and publishes discovery only for groups seen (re-published when a group appears); no light/UV/battery entities a sensor never fills.
- [x] Sensor IDs in config are 0..0xFFFFFFFF; topics and `unique_id` use `%04x` (16-bit 7-in-1 IDs unchanged, 6-in-1 IDs print 8 digits).
- [x] `sniff` prints the protocol and only the fields a message carries.
- [x] Unit tests: two captures from the owner's station (rain and temperature message), one rtl_433 doc sample, negative temperature, corrupt digest/checksum, merge.

## Test plan

Unity tests in `linux/test/test_bresser.c`, `test_mqtt_msgs.c`, `test_config.c`; field check on rpi-04 under ISSUE-0013.

## Notes

- Captures 2026-12-17 on rpi-04, ID `0x21103852`: frames every 12 s, alternating temperature/humidity and rain messages, wind in both.
- The station is received only with `freq_offset_khz = 100` (signal near 868.4 MHz); see `domain/bresser-7in1`.
- Bit 3 of byte 6 is set in normal operation; rtl_433 prints it as "startup", BresserWeatherSensorReceiver treats a cleared bit as a recent start. We follow BWR.
- Battery bit (byte 13 bit 1) reads 0 ("low") on the owner's station and in rtl_433's 6-in-1 samples; trust it only after a battery swap shows it change.
- UV reads 0.0 on this station (no UV sensor); the entity appears because the field is valid BCD. Disable it in HA if unwanted.

## Out of scope

Thermo/hygro, pool and soil 6-in-1 sensors; 5-in-1 (old protocol, 13 bytes + inverted copy).
