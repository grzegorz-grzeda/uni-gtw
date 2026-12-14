#include "hw_linux.h"

#include <errno.h>
#include <fcntl.h>
#include <gpiod.h>
#include <linux/spi/spidev.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "log.h"

int spidev_open(spidev_t *s, const char *path, uint32_t speed_hz) {
  s->fd = open(path, O_RDWR | O_CLOEXEC);
  if (s->fd < 0) {
    LOGE("%s: %s", path, strerror(errno));
    return -1;
  }
  uint8_t mode = SPI_MODE_0, bits = 8;
  if (ioctl(s->fd, SPI_IOC_WR_MODE, &mode) < 0 ||
      ioctl(s->fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
      ioctl(s->fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed_hz) < 0) {
    LOGE("%s: SPI setup failed: %s", path, strerror(errno));
    close(s->fd);
    s->fd = -1;
    return -1;
  }
  s->speed_hz = speed_hz;
  return 0;
}

void spidev_close(spidev_t *s) {
  if (s->fd >= 0)
    close(s->fd);
  s->fd = -1;
}

static int spidev_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len) {
  spidev_t *s = ctx;
  struct spi_ioc_transfer t;
  memset(&t, 0, sizeof(t));
  t.tx_buf = (uintptr_t)tx;
  t.rx_buf = (uintptr_t)rx;
  t.len = (uint32_t)len;
  t.speed_hz = s->speed_hz;
  t.bits_per_word = 8;
  if (ioctl(s->fd, SPI_IOC_MESSAGE(1), &t) < 0) {
    LOGE("spidev transfer failed: %s", strerror(errno));
    return -1;
  }
  return 0;
}

static void delay_us(void *ctx, unsigned us) {
  (void)ctx;
  struct timespec ts = {us / 1000000u, (long)(us % 1000000u) * 1000L};
  while (nanosleep(&ts, &ts) < 0 && errno == EINTR) {
  }
}

void spidev_bus(spidev_t *s, cc1101_bus_t *bus) {
  bus->ctx = s;
  bus->xfer = spidev_xfer;
  bus->delay_us = delay_us;
}

/* ── libgpiod v2 ─────────────────────────────────────────────────────────── */

struct gpio_edge {
  struct gpiod_chip *chip;
  struct gpiod_line_request *req;
  struct gpiod_edge_event_buffer *buf;
};

gpio_edge_t *gpio_edge_open(const char *chip_path, unsigned line,
                            const char *consumer) {
  gpio_edge_t *g = calloc(1, sizeof(*g));
  struct gpiod_line_settings *ls = NULL;
  struct gpiod_line_config *lc = NULL;
  struct gpiod_request_config *rc = NULL;
  if (!g)
    return NULL;
  g->chip = gpiod_chip_open(chip_path);
  if (!g->chip) {
    LOGE("%s: %s", chip_path, strerror(errno));
    goto fail;
  }
  ls = gpiod_line_settings_new();
  lc = gpiod_line_config_new();
  rc = gpiod_request_config_new();
  g->buf = gpiod_edge_event_buffer_new(16);
  if (!ls || !lc || !rc || !g->buf)
    goto fail;
  gpiod_line_settings_set_direction(ls, GPIOD_LINE_DIRECTION_INPUT);
  gpiod_line_settings_set_edge_detection(ls, GPIOD_LINE_EDGE_FALLING);
  gpiod_line_settings_set_bias(ls, GPIOD_LINE_BIAS_PULL_UP);
  unsigned int offset = line;
  if (gpiod_line_config_add_line_settings(lc, &offset, 1, ls) < 0)
    goto fail;
  gpiod_request_config_set_consumer(rc, consumer);
  g->req = gpiod_chip_request_lines(g->chip, rc, lc);
  if (!g->req) {
    LOGE("%s line %u: %s", chip_path, line, strerror(errno));
    goto fail;
  }
  gpiod_line_settings_free(ls);
  gpiod_line_config_free(lc);
  gpiod_request_config_free(rc);
  return g;
fail:
  gpiod_line_settings_free(ls);
  gpiod_line_config_free(lc);
  gpiod_request_config_free(rc);
  gpio_edge_close(g);
  return NULL;
}

void gpio_edge_close(gpio_edge_t *g) {
  if (!g)
    return;
  if (g->req)
    gpiod_line_request_release(g->req);
  if (g->buf)
    gpiod_edge_event_buffer_free(g->buf);
  if (g->chip)
    gpiod_chip_close(g->chip);
  free(g);
}

int gpio_edge_fd(gpio_edge_t *g) { return gpiod_line_request_get_fd(g->req); }

int gpio_edge_read(gpio_edge_t *g) {
  int n = gpiod_line_request_read_edge_events(g->req, g->buf, 16);
  if (n < 0) {
    LOGE("gpiod read: %s", strerror(errno));
    return -1;
  }
  int falling = 0;
  for (int i = 0; i < n; i++) {
    struct gpiod_edge_event *ev = gpiod_edge_event_buffer_get_event(g->buf, i);
    if (gpiod_edge_event_get_event_type(ev) == GPIOD_EDGE_EVENT_FALLING_EDGE)
      falling++;
  }
  return falling;
}
