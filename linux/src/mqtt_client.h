/* libmosquitto client driven from the gateway's epoll loop (no threads). */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "config.h"

typedef struct mqtt_client mqtt_client_t;

typedef struct {
  void *ud;
  void (*on_connect)(void *ud);
  void (*on_message)(void *ud, const char *topic, const char *payload,
                     size_t len);
} mqtt_handlers_t;

mqtt_client_t *mqtt_client_new(const mqtt_cfg_t *cfg, const mqtt_handlers_t *h);
void mqtt_client_free(mqtt_client_t *c);

/* Try to (re)connect if disconnected; rate-limited with backoff. */
void mqtt_client_service(mqtt_client_t *c);
bool mqtt_client_connected(const mqtt_client_t *c);

/* Socket for epoll (-1 when disconnected) and whether it wants EPOLLOUT. */
int mqtt_client_fd(mqtt_client_t *c);
bool mqtt_client_want_write(mqtt_client_t *c);
void mqtt_client_on_readable(mqtt_client_t *c);
void mqtt_client_on_writable(mqtt_client_t *c);
/* Keepalive and housekeeping; call about once per second. */
void mqtt_client_misc(mqtt_client_t *c);

int mqtt_client_publish(mqtt_client_t *c, const char *topic,
                        const char *payload, bool retain);
int mqtt_client_subscribe(mqtt_client_t *c, const char *pattern);
/* Publish "offline" and disconnect cleanly. */
void mqtt_client_shutdown(mqtt_client_t *c);
