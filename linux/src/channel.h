/* COSMO channels: runtime state machine.
 * Adapted from upstream main/channel.c and main/background_worker.c
 * (alufers/uni-gtw @ 69295ae). Pure logic: no I/O, time passed in. */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "config.h"
#include "cosmo/cosmo.h"

typedef enum {
  CH_STATE_UNKNOWN = 0,
  CH_STATE_OPEN,
  CH_STATE_CLOSED,
  CH_STATE_OPENING,
  CH_STATE_CLOSING,
  CH_STATE_IN_MOTION,
  CH_STATE_PARTIALLY_OPEN,
  CH_STATE_COMFORT,
  CH_STATE_OBSTRUCTION,
} ch_state_t;

typedef enum {
  CH_STATE_TYPE_REPORTED = 0,
  CH_STATE_TYPE_OPTIMISTIC,
  CH_STATE_TYPE_TIMED_OUT,
} ch_state_type_t;

typedef struct {
  const channel_cfg_t *cfg;
  uint16_t counter;
  ch_state_t state;
  ch_state_type_t state_type;
  int position; /* 0..100, valid if has_position */
  bool has_position;
  int8_t rssi;
  time_t last_seen;
  time_t last_command;
  time_t last_position_query;
  char prev_mqtt_name[64]; /* from the state file; differs after a rename */
} channel_t;

/* Counters of channels that are in the state file but not in the config.
 * Kept so that re-adding a channel never restarts its counter at 0. */
typedef struct {
  uint32_t serial;
  uint16_t counter;
} channel_orphan_t;

typedef struct {
  channel_t ch[CONFIG_MAX_CHANNELS];
  int n;
  channel_orphan_t orphans[CONFIG_MAX_CHANNELS];
  int n_orphans;
  time_t query_inhibit_until;
} channel_store_t;

void channels_init(channel_store_t *s, const config_t *cfg);
channel_t *channel_by_serial(channel_store_t *s, uint32_t serial);
channel_t *channel_by_mqtt_name(channel_store_t *s, const char *mqtt_name);
channel_t *channel_by_name(channel_store_t *s, const char *name);

/* Prepare a command: bump the counter, apply optimistic state, fill pkt.
 * The caller must persist state before transmitting. */
void channel_prepare_cmd(channel_t *ch, cosmo_cmd_t cmd, uint8_t extra,
                         time_t now, cosmo_packet_t *pkt);

/* Apply a received packet. Returns the channel it changed, or NULL. */
channel_t *channel_apply_packet(channel_store_t *s, const cosmo_packet_t *pkt,
                                time_t now);

/* Time out one optimistic state per call (like upstream). */
channel_t *channel_check_timeouts(channel_store_t *s, time_t now);

/* Pick the 2WAY channel to query next, or NULL. Marks it queried. */
channel_t *channel_pick_position_query(channel_store_t *s, time_t now,
                                       int interval_s);
/* Hold off position queries after a user command (upstream: 45 s). */
void channel_inhibit_queries(channel_store_t *s, time_t now);

/* Home Assistant mappings (as upstream main/mqtt.c). */
const char *channel_state_mqtt(const channel_t *ch);
int channel_position_mqtt(const channel_t *ch);
bool channel_obstructed(const channel_t *ch);

const char *ch_state_name(ch_state_t s);
int ch_state_parse(const char *s, ch_state_t *out);
