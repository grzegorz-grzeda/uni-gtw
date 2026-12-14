/* Linux hardware access: spidev bus for the CC1101 and a libgpiod v2 edge
 * request for GDO0. */
#pragma once

#include <stdint.h>

#include "cc1101.h"

typedef struct {
  int fd;
  uint32_t speed_hz;
} spidev_t;

int spidev_open(spidev_t *s, const char *path, uint32_t speed_hz);
void spidev_close(spidev_t *s);
/* Fill a cc1101_bus_t that talks through this spidev. */
void spidev_bus(spidev_t *s, cc1101_bus_t *bus);

typedef struct gpio_edge gpio_edge_t;

/* Request `line` on `chip` as input with falling-edge events. */
gpio_edge_t *gpio_edge_open(const char *chip, unsigned line,
                            const char *consumer);
void gpio_edge_close(gpio_edge_t *g);
/* File descriptor that becomes readable when an edge is pending. */
int gpio_edge_fd(gpio_edge_t *g);
/* Drain pending events; returns the number of falling edges read (>= 0) or
 * -1 on error. */
int gpio_edge_read(gpio_edge_t *g);
