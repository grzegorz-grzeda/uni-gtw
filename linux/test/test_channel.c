#include <stdio.h>
#include <string.h>

#include "channel.h"
#include "unity.h"

static config_t cfg;
static channel_store_t st;

static void add(const char *name, uint32_t serial, cosmo_proto_t proto) {
  channel_cfg_t *c = &cfg.channels[cfg.n_channels++];
  snprintf(c->name, sizeof(c->name), "%s", name);
  config_derive_mqtt_name(name, c->mqtt_name, sizeof(c->mqtt_name));
  c->serial = serial;
  c->proto = proto;
  c->bidirectional_feedback = proto == PROTO_COSMO_2WAY;
  c->feedback_timeout_s = 120;
  strcpy(c->device_class, "shutter");
}

void setUp(void) {
  memset(&cfg, 0, sizeof(cfg));
  add("Living", 0x1000, PROTO_COSMO_2WAY);
  add("Kitchen", 0x2000, PROTO_COSMO_1WAY);
  add("Bed", 0x3000, PROTO_COSMO_2WAY);
  cfg.channels[0].remotes[0] = 0x9000;
  cfg.channels[0].n_remotes = 1;
  channels_init(&st, &cfg);
}
void tearDown(void) {}

static cosmo_packet_t fb(uint32_t serial, cosmo_cmd_t cmd, uint8_t extra) {
  cosmo_packet_t p = {.proto = PROTO_COSMO_2WAY,
                      .cmd = cmd,
                      .serial = serial,
                      .extra_payload = extra,
                      .rssi = -60};
  return p;
}

void test_prepare_cmd_bumps_counter_and_is_optimistic(void) {
  channel_t *ch = &st.ch[0];
  ch->counter = 41;
  cosmo_packet_t p;
  channel_prepare_cmd(ch, COSMO_BTN_UP, 0, 100, &p);
  TEST_ASSERT_EQUAL_UINT16(42, p.counter);
  TEST_ASSERT_EQUAL_UINT16(42, ch->counter);
  TEST_ASSERT_EQUAL_UINT8(3, p.repeat);
  TEST_ASSERT_EQUAL_INT(CH_STATE_OPENING, ch->state);
  TEST_ASSERT_EQUAL_INT(CH_STATE_TYPE_OPTIMISTIC, ch->state_type);
}

void test_counter_wraps(void) {
  st.ch[0].counter = 0xFFFF;
  cosmo_packet_t p;
  channel_prepare_cmd(&st.ch[0], COSMO_BTN_STOP, 0, 1, &p);
  TEST_ASSERT_EQUAL_UINT16(0, p.counter);
}

void test_one_way_goes_straight_to_end_state(void) {
  cosmo_packet_t p;
  channel_prepare_cmd(&st.ch[1], COSMO_BTN_DOWN, 0, 1, &p);
  TEST_ASSERT_EQUAL_INT(CH_STATE_CLOSED, st.ch[1].state);
  TEST_ASSERT_EQUAL_INT(PROTO_COSMO_1WAY, p.proto);
}

void test_stop_while_moving_is_partial(void) {
  cosmo_packet_t p;
  channel_prepare_cmd(&st.ch[0], COSMO_BTN_DOWN, 0, 1, &p);
  channel_prepare_cmd(&st.ch[0], COSMO_BTN_STOP, 0, 2, &p);
  TEST_ASSERT_EQUAL_INT(CH_STATE_PARTIALLY_OPEN, st.ch[0].state);
}

void test_feedback_top_bottom_partial(void) {
  cosmo_packet_t p = fb(0x1000, COSMO_BTN_FEEDBACK_TOP, 0);
  TEST_ASSERT_EQUAL_PTR(&st.ch[0], channel_apply_packet(&st, &p, 10));
  TEST_ASSERT_EQUAL_INT(CH_STATE_OPEN, st.ch[0].state);
  TEST_ASSERT_EQUAL_INT(100, channel_position_mqtt(&st.ch[0]));
  TEST_ASSERT_EQUAL_INT8(-60, st.ch[0].rssi);
  p = fb(0x1000, COSMO_BTN_FEEDBACK_PARTIAL, 37);
  channel_apply_packet(&st, &p, 11);
  TEST_ASSERT_EQUAL_INT(37, channel_position_mqtt(&st.ch[0]));
  TEST_ASSERT_EQUAL_STRING("open", channel_state_mqtt(&st.ch[0]));
  p = fb(0x1000, COSMO_BTN_FEEDBACK_BOTTOM, 0);
  channel_apply_packet(&st, &p, 12);
  TEST_ASSERT_EQUAL_STRING("closed", channel_state_mqtt(&st.ch[0]));
  TEST_ASSERT_EQUAL_INT(0, channel_position_mqtt(&st.ch[0]));
}

void test_in_motion_keeps_direction(void) {
  cosmo_packet_t p;
  channel_prepare_cmd(&st.ch[0], COSMO_BTN_DOWN, 0, 1, &p);
  p = fb(0x1000, COSMO_BTN_FEEDBACK_IN_MOTION, 0);
  channel_apply_packet(&st, &p, 2);
  TEST_ASSERT_EQUAL_INT(CH_STATE_CLOSING, st.ch[0].state);
  TEST_ASSERT_EQUAL_INT(CH_STATE_TYPE_REPORTED, st.ch[0].state_type);
}

void test_obstruction(void) {
  cosmo_packet_t p = fb(0x1000, COSMO_BTN_FEEDBACK_OBSTRUCTION, 0);
  channel_apply_packet(&st, &p, 2);
  TEST_ASSERT_TRUE(channel_obstructed(&st.ch[0]));
  TEST_ASSERT_EQUAL_STRING("open", channel_state_mqtt(&st.ch[0]));
}

void test_external_remote_is_optimistic_without_rssi(void) {
  cosmo_packet_t p = fb(0x9000, COSMO_BTN_UP, 0);
  TEST_ASSERT_EQUAL_PTR(&st.ch[0], channel_apply_packet(&st, &p, 5));
  TEST_ASSERT_EQUAL_INT(CH_STATE_OPENING, st.ch[0].state);
  TEST_ASSERT_EQUAL_INT(0, st.ch[0].last_seen);
}

void test_unknown_and_one_way_ignored(void) {
  cosmo_packet_t p = fb(0x7777, COSMO_BTN_FEEDBACK_TOP, 0);
  TEST_ASSERT_NULL(channel_apply_packet(&st, &p, 5));
  p = fb(0x2000, COSMO_BTN_FEEDBACK_TOP, 0);
  TEST_ASSERT_NULL(channel_apply_packet(&st, &p, 5));
}

void test_timeout(void) {
  cosmo_packet_t p;
  channel_prepare_cmd(&st.ch[0], COSMO_BTN_UP, 0, 1000, &p);
  TEST_ASSERT_NULL(channel_check_timeouts(&st, 1119));
  TEST_ASSERT_EQUAL_PTR(&st.ch[0], channel_check_timeouts(&st, 1120));
  TEST_ASSERT_EQUAL_INT(CH_STATE_PARTIALLY_OPEN, st.ch[0].state);
  TEST_ASSERT_EQUAL_INT(CH_STATE_TYPE_TIMED_OUT, st.ch[0].state_type);
  TEST_ASSERT_NULL(channel_check_timeouts(&st, 2000));
}

void test_position_query_round_robin_and_inhibit(void) {
  channel_t *a = channel_pick_position_query(&st, 1000, 60);
  channel_t *b = channel_pick_position_query(&st, 1010, 60);
  TEST_ASSERT_NOT_NULL(a);
  TEST_ASSERT_NOT_NULL(b);
  TEST_ASSERT_NOT_EQUAL(a, b);
  TEST_ASSERT_TRUE(a->cfg->bidirectional_feedback &&
                   b->cfg->bidirectional_feedback);
  TEST_ASSERT_NULL(channel_pick_position_query(&st, 1020, 60));
  TEST_ASSERT_EQUAL_PTR(a, channel_pick_position_query(&st, 1060, 60));
  channel_inhibit_queries(&st, 1100);
  TEST_ASSERT_NULL(channel_pick_position_query(&st, 1144, 60));
  TEST_ASSERT_NOT_NULL(channel_pick_position_query(&st, 1145, 60));
  TEST_ASSERT_NULL(channel_pick_position_query(&st, 5000, 0));
}

void test_lookup(void) {
  TEST_ASSERT_EQUAL_PTR(&st.ch[1], channel_by_mqtt_name(&st, "kitchen"));
  TEST_ASSERT_EQUAL_PTR(&st.ch[1], channel_by_name(&st, "Kitchen"));
  TEST_ASSERT_NULL(channel_by_name(&st, "nope"));
}

void test_state_names_roundtrip(void) {
  for (int i = 0; i <= CH_STATE_OBSTRUCTION; i++) {
    ch_state_t s;
    TEST_ASSERT_EQUAL_INT(0, ch_state_parse(ch_state_name((ch_state_t)i), &s));
    TEST_ASSERT_EQUAL_INT(i, s);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_prepare_cmd_bumps_counter_and_is_optimistic);
  RUN_TEST(test_counter_wraps);
  RUN_TEST(test_one_way_goes_straight_to_end_state);
  RUN_TEST(test_stop_while_moving_is_partial);
  RUN_TEST(test_feedback_top_bottom_partial);
  RUN_TEST(test_in_motion_keeps_direction);
  RUN_TEST(test_obstruction);
  RUN_TEST(test_external_remote_is_optimistic_without_rssi);
  RUN_TEST(test_unknown_and_one_way_ignored);
  RUN_TEST(test_timeout);
  RUN_TEST(test_position_query_round_robin_and_inhibit);
  RUN_TEST(test_lookup);
  RUN_TEST(test_state_names_roundtrip);
  return UNITY_END();
}
