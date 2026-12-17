#include <stdio.h>
#include <string.h>

#include "config.h"
#include "unity.h"

static config_t cfg;
static char err[512];

void setUp(void) {
  memset(&cfg, 0, sizeof(cfg));
  err[0] = 0;
}
void tearDown(void) {}

static int parse(const char *s) {
  return config_parse(s, strlen(s), &cfg, err, sizeof(err));
}

#define MIN "version = 1\nstate_file = \"/tmp/s.json\"\n[mqtt]\nhost = \"h\"\n"
#define COSMO                                                                  \
  "[[radio]]\nprofile = \"cosmo\"\nspi_device = "                              \
  "\"/dev/spidev0.0\"\ngdo0_line = 25\n"
#define BRESSER                                                                \
  "[[radio]]\nprofile = \"bresser\"\nspi_device = "                            \
  "\"/dev/spidev0.1\"\ngdo0_line = 24\n"

void test_example_config_parses(void) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                config_load_file(FIXTURES
                                                 "/../../config.example.toml",
                                                 &cfg, err, sizeof(err)),
                                err);
  TEST_ASSERT_EQUAL_INT(2, cfg.n_radios);
  TEST_ASSERT_EQUAL_INT(1, cfg.n_channels);
  TEST_ASSERT_EQUAL_STRING("living_room", cfg.channels[0].mqtt_name);
  TEST_ASSERT_EQUAL_HEX32(0x0012A0E0, cfg.channels[0].serial);
  TEST_ASSERT_TRUE(cfg.channels[0].bidirectional_feedback);
  TEST_ASSERT_EQUAL_INT(0x1234, cfg.bresser.ids[0]);
}

void test_defaults(void) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse(MIN BRESSER), err);
  TEST_ASSERT_EQUAL_INT(1883, cfg.mqtt.port);
  TEST_ASSERT_EQUAL_STRING("unigtw", cfg.mqtt.topic_prefix);
  TEST_ASSERT_EQUAL_STRING("homeassistant", cfg.mqtt.discovery_prefix);
  TEST_ASSERT_EQUAL_UINT32(1000000, cfg.radios[0].spi_speed_hz);
  TEST_ASSERT_EQUAL_INT(PROFILE_BRESSER, cfg.radios[0].profile);
  TEST_ASSERT_EQUAL_INT(300, cfg.bresser.expire_after_s);
  TEST_ASSERT_EQUAL_INT(60, cfg.position_query_interval_s);
}

void test_rejects_wrong_version(void) {
  TEST_ASSERT_EQUAL_INT(-1, parse("version = 2\n[mqtt]\nhost=\"h\"\n" BRESSER));
}

void test_rejects_password_in_toml(void) {
  TEST_ASSERT_EQUAL_INT(-1, parse(MIN "password = \"x\"\n" BRESSER));
  TEST_ASSERT_NOT_NULL(strstr(err, "password_file"));
}

void test_rejects_serial_low_bits(void) {
  TEST_ASSERT_EQUAL_INT(
      -1, parse(MIN COSMO "[[channel]]\nname=\"a\"\nserial=0x21\n"));
  TEST_ASSERT_NOT_NULL(strstr(err, "low 5 bits"));
}

void test_rejects_channel_without_cosmo_radio(void) {
  TEST_ASSERT_EQUAL_INT(
      -1, parse(MIN BRESSER "[[channel]]\nname=\"a\"\nserial=0x40\n"));
}

void test_rejects_bad_device_class(void) {
  TEST_ASSERT_EQUAL_INT(
      -1,
      parse(
          MIN COSMO
          "[[channel]]\nname=\"a\"\nserial=0x40\ndevice_class=\"toaster\"\n"));
}

void test_rejects_duplicate_profile(void) {
  TEST_ASSERT_EQUAL_INT(-1, parse(MIN COSMO COSMO));
}

void test_one_way_channel(void) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(
      0,
      parse(MIN COSMO
            "[[channel]]\nname=\"Kitchen Blind\"\nserial=0x40\nproto=\"1way\"\n"
            "external_remotes=[0x80]\n"),
      err);
  TEST_ASSERT_EQUAL_INT(PROTO_COSMO_1WAY, cfg.channels[0].proto);
  TEST_ASSERT_FALSE(cfg.channels[0].bidirectional_feedback);
  TEST_ASSERT_EQUAL_STRING("kitchen_blind", cfg.channels[0].mqtt_name);
  TEST_ASSERT_EQUAL_INT(1, cfg.channels[0].n_remotes);
}

void test_derive_mqtt_name(void) {
  char out[64];
  /* byte-wise like upstream: each UTF-8 byte becomes _ */
  config_derive_mqtt_name("Sypialnia  Góra-2", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("sypialnia__g__ra_2", out);
}

void test_bresser_ids_32bit(void) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(
      0, parse(MIN BRESSER "[bresser]\nids = [0x1234, 0x21103852]\n"), err);
  TEST_ASSERT_EQUAL_INT(2, cfg.bresser.n_ids);
  TEST_ASSERT_EQUAL_HEX32(0x21103852, cfg.bresser.ids[1]);
  TEST_ASSERT_NOT_EQUAL(0,
                        parse(MIN BRESSER "[bresser]\nids = [0x100000000]\n"));
}

void test_password_file(void) {
  const char *pf = "/tmp/unigtw_test_pw";
  FILE *f = fopen(pf, "w");
  fputs("s3cret\n", f);
  fclose(f);
  char doc[512];
  snprintf(doc, sizeof(doc), MIN "user=\"u\"\npassword_file=\"%s\"\n" BRESSER,
           pf);
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, parse(doc), err);
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, config_load_password(&cfg, err, sizeof(err)),
                                err);
  TEST_ASSERT_EQUAL_STRING("s3cret", cfg.mqtt.password);
  remove(pf);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_example_config_parses);
  RUN_TEST(test_defaults);
  RUN_TEST(test_rejects_wrong_version);
  RUN_TEST(test_rejects_password_in_toml);
  RUN_TEST(test_rejects_serial_low_bits);
  RUN_TEST(test_rejects_channel_without_cosmo_radio);
  RUN_TEST(test_rejects_bad_device_class);
  RUN_TEST(test_rejects_duplicate_profile);
  RUN_TEST(test_one_way_channel);
  RUN_TEST(test_derive_mqtt_name);
  RUN_TEST(test_bresser_ids_32bit);
  RUN_TEST(test_password_file);
  return UNITY_END();
}
