#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mqtt_msgs.h"
#include "unity.h"

static mqtt_cfg_t m;
static channel_cfg_t cc;
static channel_t ch;

void setUp(void) {
  memset(&m, 0, sizeof(m));
  strcpy(m.topic_prefix, "unigtw");
  strcpy(m.discovery_prefix, "homeassistant");
  memset(&cc, 0, sizeof(cc));
  strcpy(cc.name, "Living room");
  strcpy(cc.mqtt_name, "living_room");
  strcpy(cc.device_class, "shutter");
  cc.serial = 0x0012A0E0;
  cc.proto = PROTO_COSMO_2WAY;
  memset(&ch, 0, sizeof(ch));
  ch.cfg = &cc;
}
void tearDown(void) {}

static cJSON *cmp(cJSON *root, const char *key) {
  return cJSON_GetObjectItemCaseSensitive(
      cJSON_GetObjectItemCaseSensitive(root, "components"), key);
}
static const char *str(cJSON *o, const char *k) {
  cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
  return cJSON_IsString(v) ? v->valuestring : NULL;
}

void test_topics(void) {
  char t[200];
  mqtt_channel_topic(t, sizeof(t), &m, "living_room", "command");
  TEST_ASSERT_EQUAL_STRING("unigtw/living_room/command", t);
  mqtt_channel_object_id(t, sizeof(t), 0x0012A0E0);
  TEST_ASSERT_EQUAL_STRING("unigtw_0012a0e0", t);
  mqtt_discovery_topic(t, sizeof(t), &m, "unigtw_0012a0e0");
  TEST_ASSERT_EQUAL_STRING("homeassistant/device/unigtw_0012a0e0/config", t);
}

void test_channel_discovery_unique_ids_from_serial(void) {
  char *s = mqtt_discovery_channel(&m, &ch, "0.2.0");
  cJSON *r = cJSON_Parse(s);
  TEST_ASSERT_NOT_NULL(r);
  cJSON *cover = cmp(r, "cover");
  TEST_ASSERT_EQUAL_STRING("unigtw_0012a0e0_cover", str(cover, "unique_id"));
  TEST_ASSERT_EQUAL_STRING("cover", str(cover, "platform"));
  TEST_ASSERT_EQUAL_STRING("shutter", str(cover, "device_class"));
  TEST_ASSERT_EQUAL_STRING("unigtw/living_room/set_position",
                           str(cover, "set_position_topic"));
  TEST_ASSERT_EQUAL_STRING("unigtw_0012a0e0_obstruction",
                           str(cmp(r, "obstruction"), "unique_id"));
  TEST_ASSERT_EQUAL_STRING("unigtw/availability", str(r, "availability_topic"));
  cJSON_Delete(r);
  free(s);
}

void test_one_way_has_no_set_position(void) {
  cc.proto = PROTO_COSMO_1WAY;
  char *s = mqtt_discovery_channel(&m, &ch, "0.2.0");
  cJSON *r = cJSON_Parse(s);
  TEST_ASSERT_NULL(str(cmp(r, "cover"), "set_position_topic"));
  cJSON_Delete(r);
  free(s);
}

void test_bresser_discovery(void) {
  bresser_t b = {.id = 0x1e0f,
                 .protocol = 7,
                 .has_battery = true,
                 .has_temp = true,
                 .has_wind = true,
                 .has_rain = true,
                 .has_light = true,
                 .has_uv = true};
  char *s = mqtt_discovery_bresser(&m, &b, 300, "0.1.0");
  cJSON *r = cJSON_Parse(s);
  TEST_ASSERT_NOT_NULL(r);
  cJSON *t = cmp(r, "temperature");
  TEST_ASSERT_EQUAL_STRING("unigtw_bresser_1e0f_temperature",
                           str(t, "unique_id"));
  TEST_ASSERT_EQUAL_STRING("unigtw/bresser_1e0f/state", str(t, "state_topic"));
  TEST_ASSERT_EQUAL_INT(300, cJSON_GetObjectItem(t, "expire_after")->valueint);
  TEST_ASSERT_EQUAL_STRING("diagnostic",
                           str(cmp(r, "battery"), "entity_category"));
  TEST_ASSERT_EQUAL_STRING("7-in-1",
                           str(cJSON_GetObjectItem(r, "device"), "model"));
  TEST_ASSERT_NOT_NULL(cmp(r, "illuminance"));
  cJSON_Delete(r);
  free(s);
}

void test_bresser_discovery_6in1_only_seen_fields(void) {
  bresser_t b = {.id = 0x21103852,
                 .protocol = 6,
                 .has_temp = true,
                 .has_wind = true,
                 .has_rain = true};
  char *s = mqtt_discovery_bresser(&m, &b, 300, "0.1.0");
  cJSON *r = cJSON_Parse(s);
  TEST_ASSERT_NOT_NULL(r);
  TEST_ASSERT_EQUAL_STRING("unigtw_bresser_21103852_rain",
                           str(cmp(r, "rain"), "unique_id"));
  TEST_ASSERT_EQUAL_STRING("unigtw/bresser_21103852/state",
                           str(cmp(r, "rain"), "state_topic"));
  TEST_ASSERT_EQUAL_STRING("6-in-1",
                           str(cJSON_GetObjectItem(r, "device"), "model"));
  TEST_ASSERT_NULL(cmp(r, "illuminance"));
  TEST_ASSERT_NULL(cmp(r, "uv_index"));
  TEST_ASSERT_NULL(cmp(r, "battery"));
  TEST_ASSERT_NOT_NULL(cmp(r, "rssi"));
  cJSON_Delete(r);
  free(s);
}

void test_bresser_state(void) {
  bresser_t b = {.id = 0x1e0f,
                 .has_temp = true,
                 .temperature_c = -3.25,
                 .humidity = 80,
                 .has_wind = true,
                 .wind_avg_ms = 1.04,
                 .has_battery = true,
                 .battery_ok = true};
  char *s = mqtt_bresser_state(&b, -70, 1700000000);
  cJSON *r = cJSON_Parse(s);
  TEST_ASSERT_DOUBLE_WITHIN(
      1e-9, -3.3, cJSON_GetObjectItem(r, "temperature_c")->valuedouble);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0,
                            cJSON_GetObjectItem(r, "wind_avg_ms")->valuedouble);
  TEST_ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(r, "battery_ok")));
  TEST_ASSERT_NULL(cJSON_GetObjectItem(r, "rain_mm"));
  TEST_ASSERT_NULL(cJSON_GetObjectItem(r, "light_lux"));
  cJSON_Delete(r);
  free(s);
}

void test_cover_commands(void) {
  cosmo_cmd_t c;
  TEST_ASSERT_EQUAL_INT(0, mqtt_parse_cover_command("OPEN", 4, &c));
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_UP, c);
  TEST_ASSERT_EQUAL_INT(0, mqtt_parse_cover_command("OFF", 3, &c));
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_DOWN, c);
  TEST_ASSERT_EQUAL_INT(0, mqtt_parse_cover_command("STOP", 4, &c));
  TEST_ASSERT_EQUAL_INT(-1, mqtt_parse_cover_command("PROG", 4, &c));
  TEST_ASSERT_EQUAL_INT(-1, mqtt_parse_cover_command("OPENX", 5, &c));
}

void test_positions(void) {
  int p;
  TEST_ASSERT_EQUAL_INT(0, mqtt_parse_position("42", 2, &p));
  TEST_ASSERT_EQUAL_INT(42, p);
  TEST_ASSERT_EQUAL_INT(-1, mqtt_parse_position("101", 3, &p));
  TEST_ASSERT_EQUAL_INT(-1, mqtt_parse_position("4x", 2, &p));
  TEST_ASSERT_EQUAL_INT(-1, mqtt_parse_position("", 0, &p));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_topics);
  RUN_TEST(test_channel_discovery_unique_ids_from_serial);
  RUN_TEST(test_one_way_has_no_set_position);
  RUN_TEST(test_bresser_discovery);
  RUN_TEST(test_bresser_discovery_6in1_only_seen_fields);
  RUN_TEST(test_bresser_state);
  RUN_TEST(test_cover_commands);
  RUN_TEST(test_positions);
  return UNITY_END();
}
