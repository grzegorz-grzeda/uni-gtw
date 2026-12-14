#include "radio.h"

#include <stdio.h>
#include <string.h>

#include "log.h"

int radio_open(radio_t *r, const radio_cfg_t *cfg) {
  memset(r, 0, sizeof(*r));
  r->cfg = cfg;
  r->spi.fd = -1;
  if (spidev_open(&r->spi, cfg->spi_device, cfg->spi_speed_hz))
    return -1;
  cc1101_bus_t bus;
  spidev_bus(&r->spi, &bus);
  if (cc1101_init(&r->dev, &bus, cfg->profile, cfg->freq_offset_khz)) {
    LOGE("radio %s: CC1101 init failed on %s", cfg->name, cfg->spi_device);
    spidev_close(&r->spi);
    return -1;
  }
  char consumer[32];
  snprintf(consumer, sizeof(consumer), "unigtw-%s", cfg->name);
  r->edge = gpio_edge_open(cfg->gpiochip, cfg->gdo0_line, consumer);
  if (!r->edge) {
    spidev_close(&r->spi);
    return -1;
  }
  if (cc1101_enter_rx(&r->dev)) {
    radio_close(r);
    return -1;
  }
  r->open = true;
  LOGI("radio %s: CC1101 PARTNUM=0x%02X VERSION=0x%02X on %s, GDO0 %s:%u",
       cfg->name, r->dev.partnum, r->dev.version, cfg->spi_device,
       cfg->gpiochip, cfg->gdo0_line);
  return 0;
}

void radio_close(radio_t *r) {
  if (r->edge)
    gpio_edge_close(r->edge);
  r->edge = NULL;
  spidev_close(&r->spi);
  r->open = false;
}

int radio_fd(radio_t *r) { return gpio_edge_fd(r->edge); }
