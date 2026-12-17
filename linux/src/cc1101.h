/* CC1101 driver over an abstract SPI bus.
 * Adapted from upstream main/cc1101.c (alufers/uni-gtw @ 69295ae).
 * Differences: chip select is owned by the bus (Linux spidev drives CS), so
 * CHIP_RDY is checked from the status byte instead of polling MISO. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"

typedef struct {
  void *ctx;
  /* One full-duplex transfer with CS asserted for its duration. */
  int (*xfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len);
  void (*delay_us)(void *ctx, unsigned us);
} cc1101_bus_t;

typedef struct {
  cc1101_bus_t bus;
  radio_profile_t profile;
  uint8_t pkt_len; /* payload bytes per packet (without 2 status bytes) */
  uint8_t partnum;
  uint8_t version;
} cc1101_t;

#define CC1101_STATUS_BYTES 2

/* Register / strobe addresses used outside the driver. */
#define CC1101_FSCTRL0 0x0C
#define CC1101_CHANNR 0x0A
#define CC1101_PARTNUM 0x30
#define CC1101_VERSION 0x31
#define CC1101_FREQEST 0x32
#define CC1101_MARCSTATE 0x35
#define CC1101_RXBYTES 0x3B

typedef struct {
  uint8_t addr;
  uint8_t value;
} cc1101_reg_t;

/* Register table for a profile, terminated by {0xFF, 0}. */
const cc1101_reg_t *cc1101_profile_regs(radio_profile_t profile);
uint8_t cc1101_profile_pkt_len(radio_profile_t profile);
/* FSCTRL0 value for a frequency offset in kHz (signed, ~1.587 kHz steps). */
uint8_t cc1101_fsctrl0_for_offset(double khz);

/* Reset, verify chip identity, apply profile. 0 on success. */
int cc1101_init(cc1101_t *dev, const cc1101_bus_t *bus, radio_profile_t profile,
                double freq_offset_khz);
/* Reset and read PARTNUM/VERSION only. */
int cc1101_probe(cc1101_t *dev, const cc1101_bus_t *bus);

int cc1101_write_reg(cc1101_t *dev, uint8_t addr, uint8_t value);
int cc1101_read_reg(cc1101_t *dev, uint8_t addr, uint8_t *value);
int cc1101_read_status(cc1101_t *dev, uint8_t addr, uint8_t *value);
int cc1101_strobe(cc1101_t *dev, uint8_t cmd, uint8_t *status);

/* Flush RX FIFO and enter RX on channel 0. */
int cc1101_enter_rx(cc1101_t *dev);

/* Read one packet after GDO0 fell. buf gets dev->pkt_len bytes.
 * Returns 0, or -1 after recovering from a FIFO problem (packet dropped). */
int cc1101_read_packet(cc1101_t *dev, uint8_t *buf, int8_t *rssi_dbm,
                       int16_t *freq_off_khz);

/* Send one packet on `channel` and return to RX. */
int cc1101_transmit(cc1101_t *dev, const uint8_t *data, uint8_t len,
                    uint8_t channel);

int8_t cc1101_rssi_dbm(uint8_t raw);

/* ── frequency scan (`unigtw scan`) ─────────────────────────────────────────
 */

#define CC1101_RSSI 0x34

/* FREQ2..0 word for a carrier in MHz (26 MHz crystal). */
uint32_t cc1101_freq_word(double mhz);
/* Base frequency of a profile's register table, in MHz. */
double cc1101_profile_freq_mhz(radio_profile_t profile);
/* Retune an initialised radio to `mhz` for RSSI measurement: FSCTRL0 = 0
 * (absolute frequency), RX filter narrowed to 101.6 kHz, back into RX. The
 * profile is no longer usable for packets afterwards; re-init to receive. */
int cc1101_scan_tune(cc1101_t *dev, double mhz);
/* Centre of the strongest signal in a scan: power-weighted mean of the bins
 * within 3 dB of the maximum. */
double cc1101_scan_peak_mhz(const double *mhz, const double *rssi_dbm, int n);
