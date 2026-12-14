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

static bresser7_t dec(const char *s) {
  uint8_t m[BRESSER7_MSG_LEN];
  bresser7_t b;
  hex(s, m, sizeof(m));
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser7_decode(m, &b));
  return b;
}

void test_lux_and_uv(void) {
  bresser7_t b = dec("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa");
  TEST_ASSERT_EQUAL_HEX16(0x1e0f, b.id);
  TEST_ASSERT_EQUAL_INT(1, b.sensor_type);
  TEST_ASSERT_DOUBLE_WITHIN(100.0, 54000.0, b.light_lux); /* doc: "54.0 klx" */
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 2.6, b.uv_index);
  TEST_ASSERT_TRUE(b.has_wind_light);
}

void test_lux_and_uv_high(void) {
  bresser7_t b = dec("fe15b4a5a3da10aaaaaaaaaaaaaa8bdacbba382aacdaaaaaaa");
  TEST_ASSERT_DOUBLE_WITHIN(100.0, 109200.0, b.light_lux);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 6.7, b.uv_index);
}

void test_weather_fields(void) {
  bresser7_t b = dec("631d05c09e9a18abaabaaaaaaaaa8adacbacff9cafcaaaaaaa");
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
  bresser7_t b = dec("a6b2bf4b55aac8555555aa3e8f3eabca3355555555555555aa");
  TEST_ASSERT_EQUAL_INT(12, b.sensor_type);
  TEST_ASSERT_FALSE(b.has_wind_light);
}

void test_corrupt_digest(void) {
  uint8_t m[BRESSER7_MSG_LEN];
  bresser7_t b;
  hex("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa", m, sizeof(m));
  m[10] ^= 0x01;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_DIGEST, bresser7_decode(m, &b));
}

void test_empty_trailer_is_rejected(void) {
  uint8_t m[BRESSER7_MSG_LEN] = {0};
  bresser7_t b;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_SANITY, bresser7_decode(m, &b));
}

void test_packet_needs_d4(void) {
  uint8_t p[1 + BRESSER7_MSG_LEN];
  bresser7_t b;
  hex("9a59b4a5a3da10aaaaaaaaaaaaaa8bdac8afea28a8caaaaaaa", p + 1,
      BRESSER7_MSG_LEN);
  p[0] = 0xD5;
  TEST_ASSERT_EQUAL_INT(BRESSER_ERR_SYNC,
                        bresser7_decode_packet(p, sizeof(p), &b));
  p[0] = 0xD4;
  TEST_ASSERT_EQUAL_INT(BRESSER_OK, bresser7_decode_packet(p, sizeof(p), &b));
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
  return UNITY_END();
}
