/* CC1101 driver against a fake chip on the bus seam. */
#include <string.h>

#include "cc1101.h"
#include "unity.h"

typedef struct {
  uint8_t regs[0x30];
  uint8_t partnum, version, rxbytes, marcstate, freqest;
  uint8_t fifo[64];
  int not_ready_polls;
  int strobes[0x3E];
  int fail;
} fake_t;

static fake_t fk;
static cc1101_bus_t bus;
static cc1101_t dev;

static int fake_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len) {
  fake_t *f = ctx;
  if (f->fail)
    return -1;
  uint8_t hdr = tx[0], addr = hdr & 0x3F;
  bool read = hdr & 0x80, burst = hdr & 0x40;
  memset(rx, 0, len);
  rx[0] = f->not_ready_polls > 0 ? 0x80 : 0x00;
  if (len == 1 && addr >= 0x30) { /* strobe */
    f->strobes[addr]++;
    if (addr == 0x3D && f->not_ready_polls > 0)
      f->not_ready_polls--;
    return 0;
  }
  if (addr == 0x3F) { /* FIFO */
    if (read)
      memcpy(rx + 1, f->fifo, len - 1);
    else
      memcpy(f->fifo, tx + 1, len - 1);
    return 0;
  }
  if (addr == 0x3E) /* PATABLE */
    return 0;
  if (read && burst && addr >= 0x30) { /* status register */
    uint8_t v = addr == 0x30   ? f->partnum
                : addr == 0x31 ? f->version
                : addr == 0x3B ? f->rxbytes
                : addr == 0x35 ? f->marcstate
                : addr == 0x32 ? f->freqest
                               : 0;
    rx[1] = v;
    return 0;
  }
  if (read)
    rx[1] = f->regs[addr];
  else
    f->regs[addr] = tx[1];
  return 0;
}

static void no_delay(void *ctx, unsigned us) {
  (void)ctx;
  (void)us;
}

void setUp(void) {
  memset(&fk, 0, sizeof(fk));
  fk.version = 0x14;
  fk.marcstate = 0x0D; /* RX */
  bus.ctx = &fk;
  bus.xfer = fake_xfer;
  bus.delay_us = no_delay;
}
void tearDown(void) {}

void test_probe_ok(void) {
  fk.not_ready_polls = 3;
  TEST_ASSERT_EQUAL_INT(0, cc1101_probe(&dev, &bus));
  TEST_ASSERT_EQUAL_HEX8(0x14, dev.version);
  TEST_ASSERT_EQUAL_INT(1, fk.strobes[0x30]); /* SRES */
}

void test_probe_floating_bus(void) {
  fk.version = 0xFF;
  TEST_ASSERT_EQUAL_INT(-1, cc1101_probe(&dev, &bus));
  fk.version = 0x00;
  TEST_ASSERT_EQUAL_INT(-1, cc1101_probe(&dev, &bus));
}

void test_probe_never_ready(void) {
  fk.not_ready_polls = 1000;
  TEST_ASSERT_EQUAL_INT(-1, cc1101_probe(&dev, &bus));
}

void test_init_bresser_profile(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_BRESSER, 0.0));
  TEST_ASSERT_EQUAL_UINT8(26, dev.pkt_len);
  TEST_ASSERT_EQUAL_HEX8(0xAA, fk.regs[0x04]); /* SYNC1 */
  TEST_ASSERT_EQUAL_HEX8(0x2D, fk.regs[0x05]); /* SYNC0 */
  TEST_ASSERT_EQUAL_HEX8(0x21, fk.regs[0x0D]); /* FREQ2 */
  TEST_ASSERT_EQUAL_HEX8(0x65, fk.regs[0x0E]);
  TEST_ASSERT_EQUAL_HEX8(0x6A, fk.regs[0x0F]);
}

void test_init_cosmo_with_offset(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_COSMO, -15.87));
  TEST_ASSERT_EQUAL_UINT8(9, dev.pkt_len);
  TEST_ASSERT_EQUAL_HEX8(0xF6, fk.regs[CC1101_FSCTRL0]); /* -10 steps */
}

void test_fsctrl0_steps(void) {
  TEST_ASSERT_EQUAL_HEX8(0x00, cc1101_fsctrl0_for_offset(0.0));
  TEST_ASSERT_EQUAL_HEX8(0x01, cc1101_fsctrl0_for_offset(1.6));
  TEST_ASSERT_EQUAL_HEX8(0x7F, cc1101_fsctrl0_for_offset(1000.0));
  TEST_ASSERT_EQUAL_HEX8(0x80, cc1101_fsctrl0_for_offset(-1000.0));
}

void test_read_packet(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_COSMO, 0));
  for (int i = 0; i < 9; i++)
    fk.fifo[i] = (uint8_t)(i + 1);
  fk.fifo[9] = 0x40; /* RSSI raw 64 -> 32-74 = -42 dBm */
  fk.fifo[10] = 0x80;
  fk.rxbytes = 11;
  uint8_t buf[9];
  int8_t rssi;
  int16_t foff;
  TEST_ASSERT_EQUAL_INT(0, cc1101_read_packet(&dev, buf, &rssi, &foff));
  TEST_ASSERT_EQUAL_UINT8(9, buf[8]);
  TEST_ASSERT_EQUAL_INT8(-42, rssi);
}

void test_read_packet_overflow_flushes(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_COSMO, 0));
  int sfrx = fk.strobes[0x3A];
  fk.rxbytes = 0x80 | 11;
  uint8_t buf[9];
  int8_t rssi;
  int16_t foff;
  TEST_ASSERT_EQUAL_INT(-1, cc1101_read_packet(&dev, buf, &rssi, &foff));
  TEST_ASSERT_EQUAL_INT(sfrx + 1, fk.strobes[0x3A]);
}

void test_transmit_uses_channel_and_returns_to_rx0(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_COSMO, 0));
  uint8_t pkt[9] = {9, 8, 7, 6, 5, 4, 3, 2, 1};
  TEST_ASSERT_EQUAL_INT(0, cc1101_transmit(&dev, pkt, 9, 1));
  TEST_ASSERT_EQUAL_INT(1, fk.strobes[0x35]); /* STX */
  TEST_ASSERT_EQUAL_UINT8(9, fk.fifo[0]);
  TEST_ASSERT_EQUAL_UINT8(0, fk.regs[CC1101_CHANNR]);
}

void test_transmit_timeout(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_COSMO, 0));
  fk.marcstate = 0x13; /* stuck in TX */
  uint8_t pkt[9] = {0};
  TEST_ASSERT_EQUAL_INT(-1, cc1101_transmit(&dev, pkt, 9, 0));
}

void test_rssi_conversion(void) {
  TEST_ASSERT_EQUAL_INT8(-74, cc1101_rssi_dbm(0));
  TEST_ASSERT_EQUAL_INT8(-82, cc1101_rssi_dbm(0xF0)); /* (-16)/2-74 */
}

void test_freq_word(void) {
  TEST_ASSERT_EQUAL_HEX32(0x21656A, cc1101_freq_word(868.3));
  TEST_ASSERT_EQUAL_HEX32(0x2163F0, cc1101_freq_word(868.149902));
}

void test_profile_freq(void) {
  TEST_ASSERT_DOUBLE_WITHIN(0.0001, 868.1499,
                            cc1101_profile_freq_mhz(PROFILE_COSMO));
  TEST_ASSERT_DOUBLE_WITHIN(0.0001, 868.2999,
                            cc1101_profile_freq_mhz(PROFILE_BRESSER));
}

void test_scan_tune(void) {
  TEST_ASSERT_EQUAL_INT(0, cc1101_init(&dev, &bus, PROFILE_BRESSER, 100.0));
  int rx_before = fk.strobes[0x34];
  TEST_ASSERT_EQUAL_INT(0, cc1101_scan_tune(&dev, 868.4));
  TEST_ASSERT_EQUAL_HEX8(0x21, fk.regs[0x0D]);
  TEST_ASSERT_EQUAL_HEX8(0x66, fk.regs[0x0E]);
  TEST_ASSERT_EQUAL_HEX8(0x66, fk.regs[0x0F]);
  TEST_ASSERT_EQUAL_HEX8(0x00, fk.regs[CC1101_FSCTRL0]); /* absolute */
  TEST_ASSERT_EQUAL_HEX8(0xC8, fk.regs[0x10]); /* 101.6 kHz BW, DRATE_E kept */
  TEST_ASSERT_EQUAL_INT(rx_before + 1, fk.strobes[0x34]);
}

void test_scan_peak_center(void) {
  const double f[] = {868.300, 868.325, 868.350, 868.375,
                      868.400, 868.425, 868.450};
  const double r[] = {-104, -103, -99, -95, -94, -96, -103};
  TEST_ASSERT_DOUBLE_WITHIN(0.005, 868.4, cc1101_scan_peak_mhz(f, r, 7));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_probe_ok);
  RUN_TEST(test_probe_floating_bus);
  RUN_TEST(test_probe_never_ready);
  RUN_TEST(test_init_bresser_profile);
  RUN_TEST(test_init_cosmo_with_offset);
  RUN_TEST(test_fsctrl0_steps);
  RUN_TEST(test_read_packet);
  RUN_TEST(test_read_packet_overflow_flushes);
  RUN_TEST(test_transmit_uses_channel_and_returns_to_rx0);
  RUN_TEST(test_transmit_timeout);
  RUN_TEST(test_rssi_conversion);
  RUN_TEST(test_freq_word);
  RUN_TEST(test_profile_freq);
  RUN_TEST(test_scan_tune);
  RUN_TEST(test_scan_peak_center);
  return UNITY_END();
}
