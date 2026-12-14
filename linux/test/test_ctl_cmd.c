#include "ctl_cmd.h"
#include "unity.h"

static ctl_cmd_t c;
static char err[200];
void setUp(void) {}
void tearDown(void) {}

void test_status(void) {
  TEST_ASSERT_EQUAL_INT(0, ctl_cmd_parse("status", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(CTL_STATUS, c.kind);
}

void test_send(void) {
  TEST_ASSERT_EQUAL_INT(
      0, ctl_cmd_parse("send living_room down", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(CTL_SEND, c.kind);
  TEST_ASSERT_EQUAL_STRING("living_room", c.channel);
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_DOWN, c.cmd);
  TEST_ASSERT_EQUAL_INT(
      0, ctl_cmd_parse("send a position 55", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_SET_POSITION, c.cmd);
  TEST_ASSERT_EQUAL_UINT8(55, c.extra);
}

void test_send_rejects(void) {
  TEST_ASSERT_EQUAL_INT(
      -1, ctl_cmd_parse("send a position 101", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(-1, ctl_cmd_parse("send a prog", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(-1, ctl_cmd_parse("send a", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(-1, ctl_cmd_parse("", &c, err, sizeof(err)));
}

void test_pair(void) {
  TEST_ASSERT_EQUAL_INT(0,
                        ctl_cmd_parse("pair a stop_up", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(CTL_PAIR, c.kind);
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_STOP_UP, c.cmd);
  TEST_ASSERT_EQUAL_INT(0, ctl_cmd_parse("pair a prog", &c, err, sizeof(err)));
  TEST_ASSERT_EQUAL_INT(COSMO_BTN_PROG, c.cmd);
  TEST_ASSERT_EQUAL_INT(-1, ctl_cmd_parse("pair a up", &c, err, sizeof(err)));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_status);
  RUN_TEST(test_send);
  RUN_TEST(test_send_rejects);
  RUN_TEST(test_pair);
  return UNITY_END();
}
