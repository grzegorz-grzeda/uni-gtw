#include <string.h>

#include "txq.h"
#include "unity.h"

static txq_t q;
void setUp(void) { txq_init(&q); }
void tearDown(void) {}

static cosmo_packet_t pk(uint32_t serial, cosmo_cmd_t cmd) {
  cosmo_packet_t p = {.serial = serial, .cmd = cmd, .repeat = 3};
  return p;
}

void test_one_plus_three_repeats_400ms_apart(void) {
  cosmo_packet_t p = pk(0x40, COSMO_BTN_UP), out;
  txq_submit(&q, &p, 1000);
  TEST_ASSERT_TRUE(txq_pop_due(&q, 1000, &out));
  TEST_ASSERT_FALSE(txq_pop_due(&q, 1399, &out));
  TEST_ASSERT_EQUAL_INT64(1, txq_next_due_in(&q, 1399));
  TEST_ASSERT_TRUE(txq_pop_due(&q, 1400, &out));
  TEST_ASSERT_TRUE(txq_pop_due(&q, 1800, &out));
  TEST_ASSERT_TRUE(txq_pop_due(&q, 2200, &out));
  TEST_ASSERT_FALSE(txq_pop_due(&q, 9999, &out));
  TEST_ASSERT_EQUAL_INT64(-1, txq_next_due_in(&q, 9999));
}

void test_new_command_cancels_pending_repeats(void) {
  cosmo_packet_t a = pk(0x40, COSMO_BTN_UP), b = pk(0x40, COSMO_BTN_STOP), out;
  txq_submit(&q, &a, 0);
  txq_pop_due(&q, 0, &out);
  txq_submit(&q, &b, 100);
  int n = 0;
  for (uint64_t t = 100; t < 5000; t += 50)
    while (txq_pop_due(&q, t, &out)) {
      TEST_ASSERT_EQUAL_INT(COSMO_BTN_STOP, out.cmd);
      n++;
    }
  TEST_ASSERT_EQUAL_INT(4, n);
}

void test_other_serials_interleave(void) {
  cosmo_packet_t a = pk(0x40, COSMO_BTN_UP), b = pk(0x80, COSMO_BTN_DOWN), out;
  txq_submit(&q, &a, 0);
  txq_submit(&q, &b, 0);
  TEST_ASSERT_TRUE(txq_pop_due(&q, 0, &out));
  TEST_ASSERT_TRUE(txq_pop_due(&q, 0, &out));
  TEST_ASSERT_FALSE(txq_pop_due(&q, 0, &out));
}

void test_full_queue(void) {
  for (uint32_t i = 0; i < TXQ_MAX; i++) {
    cosmo_packet_t p = pk((i + 1) << 5, COSMO_BTN_UP);
    TEST_ASSERT_EQUAL_INT(0, txq_submit(&q, &p, 0));
  }
  cosmo_packet_t p = pk(0xFFFFE0, COSMO_BTN_UP);
  TEST_ASSERT_EQUAL_INT(-1, txq_submit(&q, &p, 0));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_one_plus_three_repeats_400ms_apart);
  RUN_TEST(test_new_command_cancels_pending_repeats);
  RUN_TEST(test_other_serials_interleave);
  RUN_TEST(test_full_queue);
  return UNITY_END();
}
