#include <stdlib.h>
#include <string.h>

#include "bresser.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* Samples from the rtl_433 bresser_7in1.c doc comment (start at the digest). */
static void hex(const char *s, uint8_t *out, unsigned n) {
  for (unsigned i = 0; i < n; i++) {
    char b[3] = {s[2 * i], s[2 * i + 1], 0};
    out[i] = (uint8_t)strtoul(b, NULL, 16);
  }
}

static bresser_t dec(const char *s) {
  uint8_t m[BRESSER7_MSG_LEN];
  bresser_t b;
  hex(s, m, sizeof(m));
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser7_decode(m, &b));
  return b;
}

void test_lux_and_uv(void) {
  bresser_t b = dec("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa");
  TEST_ASSERT_EQUAL_HEX16(0x1e0f, b.id);
  TEST_ASSERT_EQUAL_INT(1, b.sensor_type);
  TEST_ASSERT_DOUBLE_WITHIN(100.0, 54000.0, b.light_lux); /* doc: "54.0 klx" */
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 2.6, b.uv_index);
  TEST_ASSERT_TRUE(b.has_wind);
  TEST_ASSERT_TRUE(b.has_light);
  TEST_ASSERT_EQUAL_INT(7, b.protocol);
}

void test_lux_and_uv_high(void) {
  bresser_t b = dec("fe15b4a5a3da10aaaaaaaaaaaaaa8bdacbba382aacdaaaaaaa");
  TEST_ASSERT_DOUBLE_WITHIN(100.0, 109200.0, b.light_lux);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 6.7, b.uv_index);
}

void test_weather_fields(void) {
  bresser_t b = dec("631d05c09e9a18abaabaaaaaaaaa8adacbacff9cafcaaaaaaa");
  TEST_ASSERT_EQUAL_HEX16(0xaf6a, b.id);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 20.7, b.temperature_c);
  TEST_ASSERT_EQUAL_INT(61, b.humidity);
  TEST_ASSERT_EQUAL_INT(343, b.wind_dir_deg);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1.0, b.wind_gust_ms);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1.0, b.wind_avg_ms);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, b.rain_mm);
  TEST_ASSERT_TRUE(b.battery_ok);
}

void test_three_in_one_has_no_wind(void) {
  bresser_t b = dec("a6b2bf4b55aac8555555aa3e8f3eabca3355555555555555aa");
  TEST_ASSERT_EQUAL_INT(12, b.sensor_type);
  TEST_ASSERT_FALSE(b.has_wind);
  TEST_ASSERT_FALSE(b.has_light);
  TEST_ASSERT_TRUE(b.has_temp);
}

void test_corrupt_digest(void) {
  uint8_t m[BRESSER7_MSG_LEN];
  bresser_t b;
  hex("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa", m, sizeof(m));
  m[10] ^= 0x01;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_DIGEST, bresser7_decode(m, &b));
}

void test_empty_trailer_is_rejected(void) {
  uint8_t m[BRESSER7_MSG_LEN] = {0};
  bresser_t b;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_SANITY, bresser7_decode(m, &b));
}

void test_packet_needs_d4(void) {
  uint8_t p[1 + BRESSER7_MSG_LEN];
  bresser_t b;
  hex("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa", p + 1,
      BRESSER7_MSG_LEN);
  p[0] = 0xD5;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_SYNC,
                        bresser_decode_packet(p, sizeof(p), &b));
  p[0] = 0xD4;
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser_decode_packet(p, sizeof(p), &b));
}

/* 6-in-1. Owner's station (sold as 5-in-1), captured on rpi-04 2026-12-17:
 * 0xD4, the 18-byte message, then the CC1101 tail (zeros). */
static const char *OWN_RAIN =
    "d4dd892110385218ffffff1588fefcbfff01d900000000000000";
static const char *OWN_TEMP =
    "d4011e2110385218ffffff1588002099fff0ea00000000000000";

static bresser_t dec_pkt(const char *s) {
  uint8_t p[26];
  bresser_t b;
  hex(s, p, sizeof(p));
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser_decode_packet(p, sizeof(p), &b));
  return b;
}

void test_6in1_temperature_message(void) {
  bresser_t b = dec_pkt(OWN_TEMP);
  TEST_ASSERT_EQUAL_INT(6, b.protocol);
  TEST_ASSERT_EQUAL_HEX32(0x21103852, b.id);
  TEST_ASSERT_EQUAL_INT(1, b.sensor_type);
  TEST_ASSERT_FALSE(b.startup); /* bit 3 set = running (as in BWR) */
  TEST_ASSERT_TRUE(b.has_temp);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.2, b.temperature_c);
  TEST_ASSERT_EQUAL_INT(99, b.humidity);
  TEST_ASSERT_TRUE(b.has_wind);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, b.wind_avg_ms);
  TEST_ASSERT_EQUAL_INT(158, b.wind_dir_deg);
  TEST_ASSERT_FALSE(b.has_rain);
  TEST_ASSERT_TRUE(b.has_battery);
  TEST_ASSERT_FALSE(b.has_light);
}

void test_6in1_rain_message(void) {
  bresser_t b = dec_pkt(OWN_RAIN);
  TEST_ASSERT_EQUAL_INT(6, b.protocol);
  TEST_ASSERT_TRUE(b.has_rain);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1034.0, b.rain_mm);
  TEST_ASSERT_FALSE(b.has_temp);
  TEST_ASSERT_FALSE(b.has_battery);
  TEST_ASSERT_FALSE(b.has_uv);
}

void test_6in1_rtl433_sample(void) {
  /* From the rtl_433 bresser_6in1.c doc comment. */
  uint8_t m[BRESSER6_MSG_LEN];
  bresser_t b;
  hex("c5f4188002c318ffffff3098028494fff0bc", m, sizeof(m));
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser6_decode(m, &b));
  TEST_ASSERT_EQUAL_HEX32(0x188002c3, b.id);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 2.8, b.temperature_c);
  TEST_ASSERT_EQUAL_INT(94, b.humidity);
  TEST_ASSERT_EQUAL_INT(309, b.wind_dir_deg);
  TEST_ASSERT_TRUE(b.has_uv);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, b.uv_index);
}

void test_6in1_negative_temperature(void) {
  uint8_t m[BRESSER6_MSG_LEN];
  bresser_t b;
  /* OWN_TEMP with msg[12..13] = 0x99 0x58: raw 995, sign bit -> -0.5 C;
   * digest and checksum recomputed in the test. */
  hex("011e2110385218ffffff1588995899fff0ea", m, sizeof(m));
  uint16_t d = bresser_lfsr_digest16(&m[2], 15, 0x8810, 0x5412);
  m[0] = (uint8_t)(d >> 8);
  m[1] = (uint8_t)d;
  unsigned sum = 0;
  for (int i = 2; i < 17; i++)
    sum += m[i];
  m[17] = (uint8_t)(0xff - (sum & 0xff));
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser6_decode(m, &b));
  TEST_ASSERT_DOUBLE_WITHIN(0.01, -0.5, b.temperature_c);
}

void test_6in1_bad_checksum(void) {
  uint8_t m[BRESSER6_MSG_LEN];
  bresser_t b;
  hex("011e2110385218ffffff1588002099fff0ea", m, sizeof(m));
  m[17] ^= 0x01;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_DIGEST, bresser6_decode(m, &b));
  hex("011e2110385218ffffff1588002099fff0ea", m, sizeof(m));
  m[14] ^= 0x10;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_DIGEST, bresser6_decode(m, &b));
}

void test_noise_is_rejected(void) {
  uint8_t p[26];
  bresser_t b;
  hex("d4dd892110385218ffffff1588fefcbfff01d900000000000000", p, sizeof(p));
  p[5] ^= 0x40;
  TEST_ASSERT_NOT_EQUAL(BRESSER_OK, bresser_decode_packet(p, sizeof(p), &b));
}

void test_merge_keeps_other_groups(void) {
  bresser_t acc = dec_pkt(OWN_TEMP);
  bresser_t rain = dec_pkt(OWN_RAIN);
  bresser_merge(&acc, &rain);
  TEST_ASSERT_TRUE(acc.has_temp);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.2, acc.temperature_c);
  TEST_ASSERT_TRUE(acc.has_rain);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1034.0, acc.rain_mm);
  TEST_ASSERT_TRUE(acc.has_battery);
  TEST_ASSERT_TRUE(acc.has_wind);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_lux_and_uv);
  RUN_TEST(test_lux_and_uv_high);
  RUN_TEST(test_weather_fields);
  RUN_TEST(test_three_in_one_has_no_wind);
  RUN_TEST(test_corrupt_digest);
  RUN_TEST(test_empty_trailer_is_rejected);
  RUN_TEST(test_packet_needs_d4);
  RUN_TEST(test_6in1_temperature_message);
  RUN_TEST(test_6in1_rain_message);
  RUN_TEST(test_6in1_rtl433_sample);
  RUN_TEST(test_6in1_negative_temperature);
  RUN_TEST(test_6in1_bad_checksum);
  RUN_TEST(test_noise_is_rejected);
  RUN_TEST(test_merge_keeps_other_groups);
  return UNITY_END();
}
