---
id: domain/bresser-7in1
type: domain
title: Bresser weather sensor radio (7-in-1 and 6-in-1)
status: ready
group: radio
related: [arch/linux-port, SPEC-0002]
created: 2026-12-14
updated: 2026-12-18
reviewed: 2026-12-14
source: research 2026-12-14
---

# Bresser weather sensor radio (7-in-1 and 6-in-1)

How Bresser outdoor sensors transmit and where proven decoders live. The port receives it on the second CC1101 (grill Q8, Q13).

## Radio

- 868.3 MHz, 2-FSK, 8.21 kBaud, deviation 57.136 kHz, CC1101 RX bandwidth 270 kHz (BresserWeatherSensorReceiver settings).
- Preamble ≥32 bits; sync 0xAA 0x2D, and the first payload byte must be 0xD4 (pattern `aa..aa 2d d4`). Fixed length; CC1101 CRC off.
- These differ from COSMO in rate, deviation, bandwidth and sync, so one CC1101 cannot listen to both; time-sharing would miss packets. Hence two radios.

## Packet

- Payload whitened with XOR 0xAA; ≥21 bytes (rtl_433 reads 25).
- Integrity: `lfsr_digest16(msg+2, 23, gen 0x8810, key 0xba95) ^ chk == 0x6df1`.
- Fields: 16-bit sensor ID, startup flag (0 = recently powered/reset), battery, temperature, humidity, wind gust/average (m/s), wind direction, rain (mm), light (klx), UV index. The same decoder covers PM, CO2, HCHO/VOC and 8-in-1 variants.
- Transmit interval: often quoted ~12 s; 12 s measured for the 6-in-1 station.
- Sensor ID after a battery change: reports conflict (Bresser manuals say a reset creates a new random code). Expect it may change (grill Q14).

## 6-in-1 protocol (the owner's station)

- Field test on rpi-04, 2026-12-17: the owner's station (sold as 5-in-1) sends the 6-in-1 protocol, ID `0x21103852`, one frame every 12 s.
- Same radio settings and sync as 7-in-1 (one CC1101 profile serves both), but the owner's setup only decodes with `freq_offset_khz = 100`: an RSSI sweep with 116 kHz RX bandwidth found the signal near 868.4 MHz, at about −94 dBm against a −103 dBm floor. At 868.3 MHz the signal sat on the edge of the 270 kHz filter and no sync was detected.
- Message: 18 bytes after `d4`, not whitened. `lfsr_digest16(msg+2, 15, gen 0x8810, key 0x5412) == msg[0..1]` and the sum of `msg[2..17]` ends in 0xFF.
- 32-bit ID in bytes 2..5; byte 6: sensor type (high nibble, 1 = weather), bit 3 set in normal operation, channel.
- Wind (inverted BCD) in every message. Bytes 12..14 carry either temperature/humidity or the inverted rain counter; byte 16 bit 0 marks a rain message. So temperature/humidity and rain each arrive every 24 s; the gateway merges them.
- Battery bit (byte 13 bit 1) reads 0 on this station and in rtl_433's samples: not trusted yet.

## Decoders and licences

- rtl_433 `src/devices/bresser_6in1.c` (@ 171eab4), C, GPL-2.0-or-later: ported for the owner's station (ISSUE-0020).
- rtl_433 `src/devices/bresser_7in1.c`, C, GPL-2.0-or-later: compatible with this GPL-3.0 project; keep the copyright notice. Test captures: rtl_433_tests repo. Chosen (grill Q8).
- matthias-bs/BresserWeatherSensorReceiver, C++ on RadioLib, MIT: source of the radio parameters; has include/exclude ID lists.

## Home Assistant

MQTT discovery has no `weather` platform; publish `sensor`s. Device classes: temperature, humidity, wind_speed, wind_direction, precipitation, illuminance; UV index has no device class (unit "UV index", state_class measurement).

## Sources

- https://github.com/merbanan/rtl_433/blob/master/src/devices/bresser_7in1.c
- https://github.com/matthias-bs/BresserWeatherSensorReceiver (src/WeatherSensor.cpp, wiki "How Sensor Reception works")
- https://www.gnu.org/licenses/license-list.html
- https://www.home-assistant.io/integrations/sensor/ , https://www.home-assistant.io/integrations/mqtt/
- https://community.home-assistant.io/t/bresser-5-in-1-battery-change-id-change/599780
