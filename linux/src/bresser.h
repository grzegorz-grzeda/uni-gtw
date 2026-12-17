/* Bresser weather sensor decoders: 7-in-1 and 6-in-1 protocols.
 * Ported from rtl_433 src/devices/bresser_7in1.c (merbanan/rtl_433 @ 9abb1f4)
 * and src/devices/bresser_6in1.c (merbanan/rtl_433 @ 171eab4),
 * Copyright (C) 2019 Christian W. Zuckschwerdt, GPL-2.0-or-later. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define BRESSER7_MSG_LEN 25
#define BRESSER6_MSG_LEN 18

typedef enum {
  BRESSER_OK = 0,
  BRESSER_ERR_SYNC = -1,   /* first byte after the sync word is not 0xD4 */
  BRESSER_ERR_SANITY = -2, /* empty trailer or not a weather sensor */
  BRESSER_ERR_DIGEST = -3, /* digest or checksum mismatch */
} bresser_status_t;

/* One decoded message. The 6-in-1 protocol alternates between messages that
 * carry temperature/humidity and messages that carry rain, so every field
 * group has a has_* flag. */
typedef struct {
  uint32_t id;     /* 16-bit for 7-in-1, 32-bit for 6-in-1 */
  int protocol;    /* 7 or 6 */
  int sensor_type; /* 7-in-1: 1, 12 = 3-in-1, 13 = 8-in-1; 6-in-1: 1 */
  bool startup;    /* recently powered on / reset */
  bool has_battery;
  bool battery_ok;
  bool has_temp; /* temperature and humidity */
  double temperature_c;
  int humidity;
  bool has_wind;
  double wind_gust_ms;
  double wind_avg_ms;
  int wind_dir_deg;
  bool has_rain;
  double rain_mm;
  bool has_light;
  double light_lux;
  bool has_uv;
  double uv_index;
} bresser_t;

uint16_t bresser_lfsr_digest16(const uint8_t *msg, unsigned bytes, uint16_t gen,
                               uint16_t key);

/* Decode a 25-byte message as received after "aa..aa 2d d4" (still whitened).
 */
bresser_status_t bresser7_decode(const uint8_t msg[BRESSER7_MSG_LEN],
                                 bresser_t *out);

/* Decode an 18-byte 6-in-1 message as received after "aa..aa 2d d4". */
bresser_status_t bresser6_decode(const uint8_t msg[BRESSER6_MSG_LEN],
                                 bresser_t *out);

/* Decode a CC1101 packet from the Bresser profile: 0xD4 followed by the
 * message. Tries 7-in-1, then 6-in-1. */
bresser_status_t bresser_decode_packet(const uint8_t *pkt, unsigned len,
                                       bresser_t *out);

/* Fold a new message into the last known reading of the same sensor: field
 * groups present in `in` replace those in `acc`, the rest are kept. */
void bresser_merge(bresser_t *acc, const bresser_t *in);
