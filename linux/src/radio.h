/* One CC1101 radio on Linux: spidev + GDO0 edge request + driver. */
#pragma once

#include <stdbool.h>

#include "cc1101.h"
#include "config.h"
#include "hw_linux.h"

typedef struct {
  const radio_cfg_t *cfg;
  spidev_t spi;
  cc1101_t dev;
  gpio_edge_t *edge;
  bool open;
} radio_t;

/* Open SPI and GPIO, initialise the chip with the profile, enter RX. */
int radio_open(radio_t *r, const radio_cfg_t *cfg);
void radio_close(radio_t *r);
int radio_fd(radio_t *r);
