/* MQTT topics and payloads, Home Assistant device discovery. Pure builders.
 * The topic layout follows upstream main/mqtt.c (alufers/uni-gtw @ 69295ae);
 * unique_id comes from the serial / sensor ID (ADR-0002). SemVer contract. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "bresser.h"
#include "channel.h"
#include "config.h"

typedef struct {
  unsigned long rx_cosmo;
  unsigned long rx_bresser;
  unsigned long rx_errors;
  unsigned long tx;
  unsigned long tx_errors;
} gateway_stats_t;

/* "<prefix>/<suffix>" */
void mqtt_topic(char *buf, size_t n, const mqtt_cfg_t *m, const char *suffix);
void mqtt_channel_topic(char *buf, size_t n, const mqtt_cfg_t *m,
                        const char *mqtt_name, const char *leaf);

/* "<discovery_prefix>/device/<object_id>/config" */
void mqtt_discovery_topic(char *buf, size_t n, const mqtt_cfg_t *m,
                          const char *object_id);
void mqtt_channel_object_id(char *buf, size_t n, uint32_t serial);
void mqtt_bresser_object_id(char *buf, size_t n, uint32_t id);

/* Discovery payloads (malloc'd JSON, free with free()). */
char *mqtt_discovery_gateway(const mqtt_cfg_t *m, const char *version);
char *mqtt_discovery_channel(const mqtt_cfg_t *m, const channel_t *ch,
                             const char *version);
/* Entities only for the field groups `b` has (has_* flags), so a 6-in-1
 * station gets no light/UV entities it cannot fill. */
char *mqtt_discovery_bresser(const mqtt_cfg_t *m, const bresser_t *b,
                             int expire_after_s, const char *version);

/* State payloads. */
/* Only the field groups `b` has. */
char *mqtt_bresser_state(const bresser_t *b, int8_t rssi, long timestamp);
char *mqtt_gateway_state(const gateway_stats_t *st, const char *version);

/* Commands: OPEN/CLOSE/STOP (also ON/OFF like upstream). 0 or -1. */
int mqtt_parse_cover_command(const char *payload, size_t len, cosmo_cmd_t *cmd);
/* 0..100. 0 or -1. */
int mqtt_parse_position(const char *payload, size_t len, int *pos);
