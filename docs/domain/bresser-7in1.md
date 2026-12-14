---
id: domain/bresser-7in1
type: domain
title: Bresser 7-in-1 weather sensor radio
status: ready
group: radio
related: [arch/linux-port, SPEC-0002]
created: 2026-12-14
updated: 2026-12-14
reviewed: 2026-12-14
source: research 2026-12-14
---

# Bresser 7-in-1 weather sensor radio

How the owner's Bresser 7-in-1 outdoor sensor transmits and where proven decoders live. The port receives it on the second CC1101 (grill Q8, Q13).

## Radio

- 868.3 MHz, 2-FSK, 8.21 kBaud, deviation 57.136 kHz, CC1101 RX bandwidth 270 kHz (BresserWeatherSensorReceiver settings).
- Preamble ≥32 bits; sync 0xAA 0x2D, and the first payload byte must be 0xD4 (pattern `aa..aa 2d d4`). Fixed length; CC1101 CRC off.
- These differ from COSMO in rate, deviation, bandwidth and sync, so one CC1101 cannot listen to both; time-sharing would miss packets. Hence two radios.

## Packet

- Payload whitened with XOR 0xAA; ≥21 bytes (rtl_433 reads 25).
- Integrity: `lfsr_digest16(msg+2, 23, gen 0x8810, key 0xba95) ^ chk == 0x6df1`.
- Fields: 16-bit sensor ID, startup flag (0 = recently powered/reset), battery, temperature, humidity, wind gust/average (m/s), wind direction, rain (mm), light (klx), UV index. The same decoder covers PM, CO2, HCHO/VOC and 8-in-1 variants.
- Transmit interval: often quoted ~12 s, not confirmed; measure (sets `expire_after`).
- Sensor ID after a battery change: reports conflict (Bresser manuals say a reset creates a new random code). Expect it may change (grill Q14).

## Decoders and licences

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
