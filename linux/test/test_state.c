#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "state.h"
#include "unity.h"

static config_t cfg;
static channel_store_t st;
static char dir[64], path[128], err[256];

static void add(const char *name, uint32_t serial) {
  channel_cfg_t *c = &cfg.channels[cfg.n_channels++];
  snprintf(c->name, sizeof(c->name), "%s", name);
  config_derive_mqtt_name(name, c->mqtt_name, sizeof(c->mqtt_name));
  c->serial = serial;
  c->proto = PROTO_COSMO_2WAY;
  c->bidirectional_feedback = true;
}

void setUp(void) {
  memset(&cfg, 0, sizeof(cfg));
  add("A", 0x40);
  add("B", 0x80);
  channels_init(&st, &cfg);
  strcpy(dir, "/tmp/unigtw_state_XXXXXX");
  TEST_ASSERT_NOT_NULL(mkdtemp(dir));
  snprintf(path, sizeof(path), "%s/state.json", dir);
}

void tearDown(void) {
  char cmd[160];
  snprintf(cmd, sizeof(cmd), "rm -rf %s", dir);
  TEST_ASSERT_EQUAL_INT(0, system(cmd));
}

static void write_file(const char *p, const char *s) {
  FILE *f = fopen(p, "w");
  fputs(s, f);
  fclose(f);
}

void test_missing_file_is_fresh_start(void) {
  TEST_ASSERT_EQUAL_INT(0, state_load(path, &st, err, sizeof(err)));
  TEST_ASSERT_EQUAL_UINT16(0, st.ch[0].counter);
}

void test_roundtrip_and_backup(void) {
  st.ch[0].counter = 7;
  st.ch[1].counter = 65535;
  st.ch[1].state = CH_STATE_PARTIALLY_OPEN;
  st.ch[1].position = 30;
  st.ch[1].has_position = true;
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, state_save(path, &st, err, sizeof(err)),
                                err);
  st.ch[0].counter = 8;
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, state_save(path, &st, err, sizeof(err)),
                                err);
  char bak[160];
  snprintf(bak, sizeof(bak), "%s.bak", path);
  TEST_ASSERT_EQUAL_INT(0, access(bak, F_OK));

  channel_store_t s2;
  channels_init(&s2, &cfg);
  TEST_ASSERT_EQUAL_INT(0, state_load(path, &s2, err, sizeof(err)));
  TEST_ASSERT_EQUAL_UINT16(8, s2.ch[0].counter);
  TEST_ASSERT_EQUAL_UINT16(65535, s2.ch[1].counter);
  TEST_ASSERT_EQUAL_INT(CH_STATE_PARTIALLY_OPEN, s2.ch[1].state);
  TEST_ASSERT_EQUAL_INT(30, s2.ch[1].position);
  TEST_ASSERT_EQUAL_STRING("b", s2.ch[1].prev_mqtt_name);
}

void test_corrupt_main_falls_back_to_bak(void) {
  st.ch[0].counter = 5;
  state_save(path, &st, err, sizeof(err));
  st.ch[0].counter = 6;
  state_save(path, &st, err, sizeof(err)); /* bak has 5 */
  write_file(path, "{ broken");
  channel_store_t s2;
  channels_init(&s2, &cfg);
  TEST_ASSERT_EQUAL_INT(0, state_load(path, &s2, err, sizeof(err)));
  TEST_ASSERT_EQUAL_UINT16(5, s2.ch[0].counter);
}

void test_corrupt_without_bak_refuses(void) {
  write_file(path, "{ broken");
  TEST_ASSERT_EQUAL_INT(-1, state_load(path, &st, err, sizeof(err)));
}

void test_partial_failure_leaves_store_untouched(void) {
  st.ch[0].counter = 3;
  const char *j = "{\"version\":1,\"channels\":[{\"serial\":\"0x00000040\","
                  "\"counter\":99},{\"serial\":\"0x80\",\"counter\":-1}]}";
  TEST_ASSERT_EQUAL_INT(-1, state_from_json(j, &st, err, sizeof(err)));
  TEST_ASSERT_EQUAL_UINT16(3, st.ch[0].counter);
}

void test_orphans_are_kept(void) {
  const char *j =
      "{\"version\":1,\"channels\":[{\"serial\":\"0x00000040\","
      "\"counter\":10},{\"serial\":\"0x00000C00\",\"counter\":500}]}";
  TEST_ASSERT_EQUAL_INT(0, state_from_json(j, &st, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(1, st.n_orphans);
  char *out = state_to_json(&st);
  TEST_ASSERT_NOT_NULL(strstr(out, "0x00000C00"));
  free(out);
}

void test_restore_adds_counter_jump(void) {
  st.ch[0].counter = 100;
  st.ch[1].counter = 65000;
  char backup[160];
  snprintf(backup, sizeof(backup), "%s/backup.json", dir);
  TEST_ASSERT_EQUAL_INT(0, state_save(backup, &st, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT_MESSAGE(
      0, state_restore(backup, path, 1000, err, sizeof(err)), err);
  channel_store_t s2;
  channels_init(&s2, &cfg);
  TEST_ASSERT_EQUAL_INT(0, state_load(path, &s2, err, sizeof(err)));
  TEST_ASSERT_EQUAL_UINT16(1100, s2.ch[0].counter);
  TEST_ASSERT_EQUAL_UINT16((65000 + 1000) & 0xFFFF, s2.ch[1].counter);
}

void test_rejects_unknown_version(void) {
  TEST_ASSERT_EQUAL_INT(-1, state_from_json("{\"version\":2,\"channels\":[]}",
                                            &st, err, sizeof(err)));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_missing_file_is_fresh_start);
  RUN_TEST(test_roundtrip_and_backup);
  RUN_TEST(test_corrupt_main_falls_back_to_bak);
  RUN_TEST(test_corrupt_without_bak_refuses);
  RUN_TEST(test_partial_failure_leaves_store_untouched);
  RUN_TEST(test_orphans_are_kept);
  RUN_TEST(test_restore_adds_counter_jump);
  RUN_TEST(test_rejects_unknown_version);
  return UNITY_END();
}
