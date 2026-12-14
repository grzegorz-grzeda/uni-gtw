/* Bresser 7-in-1 weather sensor decoder.
 * Ported from rtl_433 src/devices/bresser_7in1.c (merbanan/rtl_433 @ 9abb1f4),
 * Copyright (C) 2019 Christian W. Zuckschwerdt, GPL-2.0-or-later. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define BRESSER7_MSG_LEN 25

typedef enum {
  BRESSER_OK = 0,
  BRESSER_ERR_SYNC = -1,   /* first byte after the sync word is not 0xD4 */
  BRESSER_ERR_SANITY = -2, /* empty trailer or not a weather sensor */
  BRESSER_ERR_DIGEST = -3, /* LFSR digest mismatch */
} bresser_status_t;

typedef struct {
  uint16_t id;
  int sensor_type; /* 1 = 7-in-1, 12 = 3-in-1, 13 = 8-in-1 */
  bool startup;    /* recently powered on / reset */
  bool battery_ok;
  double temperature_c;
  int humidity;
  bool has_wind_light; /* false for the 3-in-1 */
  double wind_gust_ms;
  double wind_avg_ms;
  int wind_dir_deg;
  double rain_mm;
  double light_lux;
  double uv_index;
} bresser7_t;

uint16_t bresser_lfsr_digest16(const uint8_t *msg, unsigned bytes, uint16_t gen,
                               uint16_t key);

/* Decode a 25-byte message as received after "aa..aa 2d d4" (still whitened).
 */
bresser_status_t bresser7_decode(const uint8_t msg[BRESSER7_MSG_LEN],
                                 bresser7_t *out);

/* Decode a CC1101 packet from the Bresser profile: 0xD4 followed by the
 * 25-byte message. */
bresser_status_t bresser7_decode_packet(const uint8_t *pkt, unsigned len,
                                        bresser7_t *out);
