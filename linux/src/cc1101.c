/* Adapted from upstream main/cc1101.c (alufers/uni-gtw @ 69295ae). */
#include "cc1101.h"

#include <math.h>
#include <string.h>

#include "log.h"

#define WRITE_BURST 0x40
#define READ_SINGLE 0x80
#define READ_BURST 0xC0

#define CC1101_SRES 0x30
#define CC1101_SRX 0x34
#define CC1101_STX 0x35
#define CC1101_SIDLE 0x36
#define CC1101_SFRX 0x3A
#define CC1101_SFTX 0x3B
#define CC1101_SNOP 0x3D
#define CC1101_PATABLE 0x3E
#define CC1101_FIFO 0x3F

#define STATUS_CHIP_RDYN 0x80
#define MARCSTATE_TX 0x13
#define REG_END 0xFF

/* COSMO: upstream register table, unchanged (868.149902 MHz base, 2-FSK,
 * ~2.4 kBaud, dev ~50 kHz, sync 0x2DD4, 9-byte fixed packets). */
static const cc1101_reg_t k_cosmo_regs[] = {
    {0x02, 0x06}, /* IOCFG0: GDO0 asserts on sync, deasserts at end of pkt */
    {0x03, 0x07}, /* FIFOTHR */
    {0x08, 0x00}, /* PKTCTRL0: fixed length, no CRC, no whitening */
    {0x0B, 0x06}, /* FSCTRL1 */
    {0x04, 0x2D}, /* SYNC1 */
    {0x05, 0xD4}, /* SYNC0 */
    {0x09, 0x00}, /* ADDR */
    {0x06, 0x09}, /* PKTLEN = 9 */
    {0x11, 0x83}, /* MDMCFG3 */
    {0x10, 0x36}, /* MDMCFG4: 400 kHz filter */
    {0x12, 0x02}, /* MDMCFG2: 2-FSK, 16/16 sync */
    {0x13, 0x22}, /* MDMCFG1: 4 preamble bytes */
    {0x14, 0xF8}, /* MDMCFG0: channel spacing 199.951 kHz */
    {0x15, 0x50}, /* DEVIATN */
    {0x18, 0x18}, /* MCSM0 */
    {0x19, 0x16}, /* FOCCFG */
    {0x1B, 0x43}, /* AGCCTRL2 */
    {0x1C, 0x40}, /* AGCCTRL1 */
    {0x1D, 0x91}, /* AGCCTRL0 */
    {0x20, 0xFB}, /* WORCTRL */
    {0x0D, 0x21}, /* FREQ2..0: 868.149902 MHz */
    {0x0E, 0x63}, {0x0F, 0xF0}, {REG_END, 0}};

/* Bresser 7-in-1: 868.3 MHz, 2-FSK, 8.207 kBaud, dev 57.13 kHz, RX BW
 * 270.8 kHz, sync 0xAA2D (first payload byte must be 0xD4), fixed 26 bytes
 * (0xD4 + 25-byte message). Parameters from BresserWeatherSensorReceiver. */
static const cc1101_reg_t k_bresser_regs[] = {
    {0x02, 0x06}, /* IOCFG0 */
    {0x03, 0x07}, /* FIFOTHR */
    {0x08, 0x00}, /* PKTCTRL0: fixed length, no CRC, no whitening */
    {0x07, 0x04}, /* PKTCTRL1: append status */
    {0x0B, 0x06}, /* FSCTRL1 */
    {0x04, 0xAA}, /* SYNC1 */
    {0x05, 0x2D}, /* SYNC0 */
    {0x09, 0x00}, /* ADDR */
    {0x06, 26},   /* PKTLEN */
    {0x10, 0x68}, /* MDMCFG4: CHANBW_E=1 M=2 (270.8 kHz), DRATE_E=8 */
    {0x11, 0x4B}, /* MDMCFG3: DRATE_M=75 -> 8.207 kBaud */
    {0x12, 0x02}, /* MDMCFG2: 2-FSK, 16/16 sync */
    {0x13, 0x22}, /* MDMCFG1 */
    {0x14, 0xF8}, /* MDMCFG0 */
    {0x15, 0x51}, /* DEVIATN: E=5 M=1 -> 57.13 kHz */
    {0x18, 0x18}, /* MCSM0 */
    {0x19, 0x16}, /* FOCCFG */
    {0x1B, 0x43}, /* AGCCTRL2 */
    {0x1C, 0x40}, /* AGCCTRL1 */
    {0x1D, 0x91}, /* AGCCTRL0 */
    {0x20, 0xFB}, /* WORCTRL */
    {0x0D, 0x21}, /* FREQ2..0: 868.2999 MHz */
    {0x0E, 0x65}, {0x0F, 0x6A}, {REG_END, 0}};

static const uint8_t k_patable[8] = {0xC0, 0, 0, 0, 0, 0, 0, 0};

const cc1101_reg_t *cc1101_profile_regs(radio_profile_t profile) {
  return profile == PROFILE_BRESSER ? k_bresser_regs : k_cosmo_regs;
}

uint8_t cc1101_profile_pkt_len(radio_profile_t profile) {
  return profile == PROFILE_BRESSER ? 26 : COSMO_RAW_PACKET_LEN;
}

uint8_t cc1101_fsctrl0_for_offset(double khz) {
  double steps = khz / (26000.0 / 16384.0);
  long v = (long)(steps < 0 ? steps - 0.5 : steps + 0.5);
  if (v > 127)
    v = 127;
  if (v < -128)
    v = -128;
  return (uint8_t)(int8_t)v;
}

/* ── low level ───────────────────────────────────────────────────────────── */

static int xfer(cc1101_t *dev, const uint8_t *tx, uint8_t *rx, size_t len) {
  return dev->bus.xfer(dev->bus.ctx, tx, rx, len);
}

int cc1101_strobe(cc1101_t *dev, uint8_t cmd, uint8_t *status) {
  uint8_t rx = 0;
  if (xfer(dev, &cmd, &rx, 1))
    return -1;
  if (status)
    *status = rx;
  return 0;
}

int cc1101_write_reg(cc1101_t *dev, uint8_t addr, uint8_t value) {
  uint8_t tx[2] = {addr, value}, rx[2];
  return xfer(dev, tx, rx, 2);
}

int cc1101_read_reg(cc1101_t *dev, uint8_t addr, uint8_t *value) {
  uint8_t tx[2] = {(uint8_t)(addr | READ_SINGLE), 0}, rx[2] = {0};
  if (xfer(dev, tx, rx, 2))
    return -1;
  *value = rx[1];
  return 0;
}

int cc1101_read_status(cc1101_t *dev, uint8_t addr, uint8_t *value) {
  uint8_t tx[2] = {(uint8_t)(addr | READ_BURST), 0}, rx[2] = {0};
  if (xfer(dev, tx, rx, 2))
    return -1;
  *value = rx[1];
  return 0;
}

static int write_burst(cc1101_t *dev, uint8_t addr, const uint8_t *buf,
                       uint8_t len) {
  uint8_t tx[65], rx[65];
  if (len > 64)
    return -1;
  tx[0] = (uint8_t)(addr | WRITE_BURST);
  memcpy(tx + 1, buf, len);
  return xfer(dev, tx, rx, (size_t)len + 1);
}

static int read_burst(cc1101_t *dev, uint8_t addr, uint8_t *buf, uint8_t len) {
  uint8_t tx[65] = {0}, rx[65] = {0};
  if (len > 64)
    return -1;
  tx[0] = (uint8_t)(addr | READ_BURST);
  if (xfer(dev, tx, rx, (size_t)len + 1))
    return -1;
  memcpy(buf, rx + 1, len);
  return 0;
}

/* SRES, then poll the status byte until CHIP_RDYn clears (replaces upstream's
 * MISO polling, impossible with kernel-controlled CS). */
static int reset(cc1101_t *dev) {
  uint8_t st = 0;
  if (cc1101_strobe(dev, CC1101_SRES, NULL))
    return -1;
  for (int i = 0; i < 100; i++) {
    dev->bus.delay_us(dev->bus.ctx, 100);
    if (cc1101_strobe(dev, CC1101_SNOP, &st))
      return -1;
    if (!(st & STATUS_CHIP_RDYN))
      return 0;
  }
  LOGE("cc1101: chip not ready after reset (status 0x%02X)", st);
  return -1;
}

int cc1101_probe(cc1101_t *dev, const cc1101_bus_t *bus) {
  memset(dev, 0, sizeof(*dev));
  dev->bus = *bus;
  if (reset(dev) || cc1101_read_status(dev, CC1101_PARTNUM, &dev->partnum) ||
      cc1101_read_status(dev, CC1101_VERSION, &dev->version))
    return -1;
  /* PARTNUM is 0x00; VERSION is 0x14 (or 0x04 on old parts); 0x00/0xFF mean
   * no chip or a floating bus. */
  if (dev->partnum != 0x00 || dev->version == 0x00 || dev->version == 0xFF) {
    LOGE("cc1101: not found (PARTNUM=0x%02X VERSION=0x%02X)", dev->partnum,
         dev->version);
    return -1;
  }
  return 0;
}

int cc1101_init(cc1101_t *dev, const cc1101_bus_t *bus, radio_profile_t profile,
                double freq_offset_khz) {
  if (cc1101_probe(dev, bus))
    return -1;
  dev->profile = profile;
  dev->pkt_len = cc1101_profile_pkt_len(profile);
  for (const cc1101_reg_t *r = cc1101_profile_regs(profile); r->addr != REG_END;
       r++)
    if (cc1101_write_reg(dev, r->addr, r->value))
      return -1;
  if (cc1101_write_reg(dev, CC1101_FSCTRL0,
                       cc1101_fsctrl0_for_offset(freq_offset_khz)))
    return -1;
  if (write_burst(dev, CC1101_PATABLE, k_patable, sizeof(k_patable)))
    return -1;
  /* Verify one register to catch a dead MISO line. */
  uint8_t pktlen = 0;
  if (cc1101_read_reg(dev, 0x06, &pktlen) || pktlen != dev->pkt_len) {
    LOGE("cc1101: register readback failed (PKTLEN=0x%02X)", pktlen);
    return -1;
  }
  return 0;
}

int cc1101_enter_rx(cc1101_t *dev) {
  if (cc1101_strobe(dev, CC1101_SIDLE, NULL) ||
      cc1101_write_reg(dev, CC1101_CHANNR, 0) ||
      cc1101_strobe(dev, CC1101_SFRX, NULL) ||
      cc1101_strobe(dev, CC1101_SRX, NULL))
    return -1;
  return 0;
}

int8_t cc1101_rssi_dbm(uint8_t raw) {
  int v = raw >= 128 ? ((int)raw - 256) / 2 - 74 : raw / 2 - 74;
  return (int8_t)v;
}

int cc1101_read_packet(cc1101_t *dev, uint8_t *buf, int8_t *rssi_dbm,
                       int16_t *freq_off_khz) {
  uint8_t rxbytes = 0;
  if (cc1101_read_status(dev, CC1101_RXBYTES, &rxbytes))
    return -1;
  uint8_t need = (uint8_t)(dev->pkt_len + CC1101_STATUS_BYTES);
  if ((rxbytes & 0x80) || (rxbytes & 0x7F) < need) {
    LOGD("cc1101: RX FIFO issue (RXBYTES=0x%02X), flushing", rxbytes);
    cc1101_enter_rx(dev);
    return -1;
  }
  uint8_t tmp[64];
  if (read_burst(dev, CC1101_FIFO, tmp, need))
    return -1;
  uint8_t freqest = 0;
  cc1101_read_status(dev, CC1101_FREQEST, &freqest);
  *freq_off_khz = (int16_t)(((int32_t)(int8_t)freqest * 26000) / 16384);
  *rssi_dbm = cc1101_rssi_dbm(tmp[dev->pkt_len]);
  memcpy(buf, tmp, dev->pkt_len);
  cc1101_enter_rx(dev);
  return 0;
}

int cc1101_transmit(cc1101_t *dev, const uint8_t *data, uint8_t len,
                    uint8_t channel) {
  if (cc1101_strobe(dev, CC1101_SIDLE, NULL) ||
      cc1101_write_reg(dev, CC1101_CHANNR, channel) ||
      cc1101_strobe(dev, CC1101_SFTX, NULL) ||
      cc1101_strobe(dev, CC1101_SFRX, NULL) ||
      write_burst(dev, CC1101_FIFO, data, len) ||
      cc1101_strobe(dev, CC1101_STX, NULL))
    return -1;
  /* ~30 ms on air at 2.4 kBaud; poll up to 150 ms like upstream. */
  int rc = -1;
  for (int i = 0; i < 30; i++) {
    dev->bus.delay_us(dev->bus.ctx, 5000);
    uint8_t ms = 0;
    if (cc1101_read_status(dev, CC1101_MARCSTATE, &ms))
      break;
    if ((ms & 0x1F) != MARCSTATE_TX) {
      rc = 0;
      break;
    }
  }
  if (rc)
    LOGW("cc1101: TX did not finish in time");
  cc1101_enter_rx(dev);
  return rc;
}

/* ── frequency scan ──────────────────────────────────────────────────────── */

#define XTAL_HZ 26000000.0
#define REG_FREQ2 0x0D
#define REG_MDMCFG4 0x10
#define CHANBW_101K 0xC0 /* CHANBW_E=3, CHANBW_M=0 */

uint32_t cc1101_freq_word(double mhz) {
  return (uint32_t)(mhz * 1e6 * 65536.0 / XTAL_HZ + 0.5);
}

double cc1101_profile_freq_mhz(radio_profile_t profile) {
  uint32_t w = 0;
  for (const cc1101_reg_t *r = cc1101_profile_regs(profile); r->addr != REG_END;
       r++)
    if (r->addr >= REG_FREQ2 && r->addr <= REG_FREQ2 + 2)
      w |= (uint32_t)r->value << (8 * (REG_FREQ2 + 2 - r->addr));
  return w * XTAL_HZ / 65536.0 / 1e6;
}

int cc1101_scan_tune(cc1101_t *dev, double mhz) {
  uint32_t w = cc1101_freq_word(mhz);
  uint8_t mdm4 = 0;
  if (cc1101_strobe(dev, CC1101_SIDLE, NULL) ||
      cc1101_read_reg(dev, REG_MDMCFG4, &mdm4) ||
      cc1101_write_reg(dev, REG_MDMCFG4,
                       (uint8_t)(CHANBW_101K | (mdm4 & 0x0F))) ||
      cc1101_write_reg(dev, CC1101_FSCTRL0, 0) ||
      cc1101_write_reg(dev, CC1101_CHANNR, 0) ||
      cc1101_write_reg(dev, REG_FREQ2, (uint8_t)(w >> 16)) ||
      cc1101_write_reg(dev, REG_FREQ2 + 1, (uint8_t)(w >> 8)) ||
      cc1101_write_reg(dev, REG_FREQ2 + 2, (uint8_t)w) ||
      cc1101_strobe(dev, CC1101_SRX, NULL))
    return -1;
  return 0;
}

double cc1101_scan_peak_mhz(const double *mhz, const double *rssi_dbm, int n) {
  int best = 0;
  for (int i = 1; i < n; i++)
    if (rssi_dbm[i] > rssi_dbm[best])
      best = i;
  double wsum = 0, fsum = 0;
  for (int i = 0; i < n; i++) {
    if (rssi_dbm[i] < rssi_dbm[best] - 3.0)
      continue;
    double w = pow(10.0, rssi_dbm[i] / 10.0);
    wsum += w;
    fsum += w * mhz[i];
  }
  return fsum / wsum;
}
