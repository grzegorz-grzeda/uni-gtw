/* Ported from rtl_433 src/devices/bresser_7in1.c (merbanan/rtl_433 @ 9abb1f4)
 * and src/devices/bresser_6in1.c (merbanan/rtl_433 @ 171eab4).
 * Copyright (C) 2019 Christian W. Zuckschwerdt <zany@triq.net>
 * lfsr_digest16 from rtl_433 src/bit_util.c.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version. Distributed here as part of a GPL-3.0 work. */
#include "bresser.h"

#include <string.h>

#define SENSOR_TYPE_WEATHER 1
#define SENSOR_TYPE_WEATHER3 12
#define SENSOR_TYPE_WEATHER8 13

uint16_t bresser_lfsr_digest16(const uint8_t *msg, unsigned bytes, uint16_t gen,
                               uint16_t key) {
  uint16_t sum = 0;
  for (unsigned k = 0; k < bytes; ++k) {
    uint8_t data = msg[k];
    for (int i = 7; i >= 0; --i) {
      if ((data >> i) & 1)
        sum ^= key;
      if (key & 1)
        key = (uint16_t)((key >> 1) ^ gen);
      else
        key = (uint16_t)(key >> 1);
    }
  }
  return sum;
}

#define HI(b) ((b) >> 4)
#define LO(b) ((b) & 0x0f)

bresser_status_t bresser7_decode(const uint8_t in[BRESSER7_MSG_LEN],
                                 bresser_t *out) {
  uint8_t msg[BRESSER7_MSG_LEN];
  memcpy(msg, in, sizeof(msg));
  memset(out, 0, sizeof(*out));

  if (msg[21] == 0x00)
    return BRESSER_ERR_SANITY;

  int s_type = msg[6] >> 4;
  int nstartup = (msg[6] & 0x08) >> 3;

  for (unsigned i = 0; i < sizeof(msg); ++i)
    msg[i] ^= 0xaa;

  int chk = (msg[0] << 8) | msg[1];
  int digest = bresser_lfsr_digest16(&msg[2], 23, 0x8810, 0xba95);
  if ((chk ^ digest) != 0x6df1)
    return BRESSER_ERR_DIGEST;

  if (s_type != SENSOR_TYPE_WEATHER && s_type != SENSOR_TYPE_WEATHER3 &&
      s_type != SENSOR_TYPE_WEATHER8)
    return BRESSER_ERR_SANITY; /* air quality sensors not supported here */

  out->id = (uint16_t)((msg[2] << 8) | msg[3]);
  out->sensor_type = s_type;
  out->startup = !nstartup;
  int flags = msg[15] & 0x0f;
  out->battery_ok = (flags & 0x06) != 0x06;

  int wdir = HI(msg[4]) * 100 + LO(msg[4]) * 10 + HI(msg[5]);
  int wgst = HI(msg[7]) * 100 + LO(msg[7]) * 10 + HI(msg[8]);
  int wavg = LO(msg[8]) * 100 + HI(msg[9]) * 10 + LO(msg[9]);
  int rain = HI(msg[10]) * 100000 + LO(msg[10]) * 10000 + HI(msg[11]) * 1000 +
             LO(msg[11]) * 100 + HI(msg[12]) * 10 + LO(msg[12]);
  int temp = HI(msg[14]) * 100 + LO(msg[14]) * 10 + HI(msg[15]);
  int light = HI(msg[17]) * 100000 + LO(msg[17]) * 10000 + HI(msg[18]) * 1000 +
              LO(msg[18]) * 100 + HI(msg[19]) * 10 + LO(msg[19]);
  int uv = HI(msg[20]) * 100 + LO(msg[20]) * 10 + HI(msg[21]);

  out->temperature_c = temp > 600 ? (temp - 1000) * 0.1 : temp * 0.1;
  out->humidity = HI(msg[16]) * 10 + LO(msg[16]);
  out->protocol = 7;
  out->has_battery = true;
  out->has_temp = true;
  out->has_rain = true;
  out->rain_mm = rain * 0.1;
  out->has_wind = out->has_light = out->has_uv = s_type != SENSOR_TYPE_WEATHER3;
  out->wind_dir_deg = wdir;
  out->wind_gust_ms = wgst * 0.1;
  out->wind_avg_ms = wavg * 0.1;
  out->light_lux = light;
  out->uv_index = uv * 0.1;
  return BRESSER_OK;
}

bresser_status_t bresser6_decode(const uint8_t in[BRESSER6_MSG_LEN],
                                 bresser_t *out) {
  uint8_t msg[BRESSER6_MSG_LEN];
  memcpy(msg, in, sizeof(msg));
  memset(out, 0, sizeof(*out));

  int chk = (msg[0] << 8) | msg[1];
  if (chk != bresser_lfsr_digest16(&msg[2], 15, 0x8810, 0x5412))
    return BRESSER_ERR_DIGEST;
  unsigned sum = 0;
  for (int i = 2; i < BRESSER6_MSG_LEN; i++)
    sum += msg[i];
  if ((sum & 0xff) != 0xff)
    return BRESSER_ERR_DIGEST;

  /* 2: thermo/hygro, 3: pool thermometer, 4: soil probe: not supported. */
  int s_type = msg[6] >> 4;
  if (s_type != SENSOR_TYPE_WEATHER)
    return BRESSER_ERR_SANITY;

  out->protocol = 6;
  out->id = ((uint32_t)msg[2] << 24) | ((uint32_t)msg[3] << 16) |
            ((uint32_t)msg[4] << 8) | msg[5];
  out->sensor_type = s_type;
  /* rtl_433 prints bit 3 as "startup"; it is set in normal operation, so like
   * BresserWeatherSensorReceiver treat a cleared bit as a recent start. */
  out->startup = !((msg[6] >> 3) & 1);

  bool temp_ok = msg[12] <= 0x99 && (msg[13] & 0xf0) <= 0x90;
  int temp_raw = HI(msg[12]) * 100 + LO(msg[12]) * 10 + HI(msg[13]);
  double temp_c = temp_raw * 0.1;
  if ((msg[13] >> 3) & 1)
    temp_c = (temp_raw - 1000) * 0.1;
  if (temp_c < -50.0) /* Bresser 3-in-1 wind gauge, PN 7002531 */
    temp_c = -temp_raw * 0.1;
  int battery = (msg[13] >> 1) & 1;
  int humidity = HI(msg[14]) * 10 + LO(msg[14]);

  uint8_t uv15 = (uint8_t)~msg[15], uv16 = (uint8_t)~msg[16];
  bool uv_ok = (msg[16] & 0x0f) == 0 && uv15 <= 0x99 && (uv16 & 0xf0) <= 0x90;
  int uv_raw = HI(uv15) * 100 + LO(uv15) * 10 + HI(uv16);

  msg[7] ^= 0xff;
  msg[8] ^= 0xff;
  msg[9] ^= 0xff;
  bool wind_ok = msg[7] <= 0x99 && msg[8] <= 0x99 && msg[9] <= 0x99;
  int gust_raw = HI(msg[7]) * 100 + LO(msg[7]) * 10 + HI(msg[8]);
  int wavg_raw = HI(msg[9]) * 100 + LO(msg[9]) * 10 + LO(msg[8]);
  int wind_dir = HI(msg[10]) * 100 + LO(msg[10]) * 10 + HI(msg[11]);

  msg[12] ^= 0xff;
  msg[13] ^= 0xff;
  msg[14] ^= 0xff;
  bool rain_ok = msg[16] & 1;
  int rain_raw = HI(msg[12]) * 100000 + LO(msg[12]) * 10000 +
                 HI(msg[13]) * 1000 + LO(msg[13]) * 100 + HI(msg[14]) * 10 +
                 LO(msg[14]);

  /* A message carries either temperature/humidity or the rain counter in
   * bytes 12..14; rtl_433 decides by the rain flag for the rain counter and by
   * BCD validity for the temperature. */
  out->has_temp = temp_ok && !rain_ok;
  out->temperature_c = temp_c;
  out->humidity = humidity;
  out->has_battery = !rain_ok;
  out->battery_ok = battery;
  out->has_wind = wind_ok;
  out->wind_gust_ms = gust_raw * 0.1;
  out->wind_avg_ms = wavg_raw * 0.1;
  out->wind_dir_deg = wind_dir;
  out->has_rain = rain_ok;
  out->rain_mm = rain_raw * 0.1;
  out->has_uv = uv_ok;
  out->uv_index = uv_raw * 0.1;
  return BRESSER_OK;
}

bresser_status_t bresser_decode_packet(const uint8_t *pkt, unsigned len,
                                       bresser_t *out) {
  if (len < 1 || pkt[0] != 0xD4)
    return BRESSER_ERR_SYNC;
  bresser_status_t st = BRESSER_ERR_SYNC;
  if (len >= 1 + BRESSER7_MSG_LEN) {
    st = bresser7_decode(pkt + 1, out);
    if (st == BRESSER_OK)
      return st;
  }
  if (len >= 1 + BRESSER6_MSG_LEN)
    st = bresser6_decode(pkt + 1, out);
  return st;
}

void bresser_merge(bresser_t *acc, const bresser_t *in) {
  acc->id = in->id;
  acc->protocol = in->protocol;
  acc->sensor_type = in->sensor_type;
  acc->startup = in->startup;
  if (in->has_battery) {
    acc->has_battery = true;
    acc->battery_ok = in->battery_ok;
  }
  if (in->has_temp) {
    acc->has_temp = true;
    acc->temperature_c = in->temperature_c;
    acc->humidity = in->humidity;
  }
  if (in->has_wind) {
    acc->has_wind = true;
    acc->wind_gust_ms = in->wind_gust_ms;
    acc->wind_avg_ms = in->wind_avg_ms;
    acc->wind_dir_deg = in->wind_dir_deg;
  }
  if (in->has_rain) {
    acc->has_rain = true;
    acc->rain_mm = in->rain_mm;
  }
  if (in->has_light) {
    acc->has_light = true;
    acc->light_lux = in->light_lux;
  }
  if (in->has_uv) {
    acc->has_uv = true;
    acc->uv_index = in->uv_index;
  }
}
