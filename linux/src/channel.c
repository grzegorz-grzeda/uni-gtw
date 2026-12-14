/* Adapted from upstream main/channel.c and main/background_worker.c
 * (alufers/uni-gtw @ 69295ae). */
#include "channel.h"

#include <string.h>

#define QUERY_INHIBIT_S 45

static const char *const k_state_names[] = {
    "unknown",   "open",           "closed",  "opening",    "closing",
    "in_motion", "partially_open", "comfort", "obstruction"};

const char *ch_state_name(ch_state_t s) {
  return (unsigned)s < sizeof(k_state_names) / sizeof(k_state_names[0])
             ? k_state_names[s]
             : "unknown";
}

int ch_state_parse(const char *s, ch_state_t *out) {
  for (unsigned i = 0; i < sizeof(k_state_names) / sizeof(k_state_names[0]);
       i++)
    if (strcmp(s, k_state_names[i]) == 0) {
      *out = (ch_state_t)i;
      return 0;
    }
  return -1;
}

void channels_init(channel_store_t *s, const config_t *cfg) {
  memset(s, 0, sizeof(*s));
  for (int i = 0; i < cfg->n_channels; i++)
    s->ch[i].cfg = &cfg->channels[i];
  s->n = cfg->n_channels;
}

channel_t *channel_by_serial(channel_store_t *s, uint32_t serial) {
  for (int i = 0; i < s->n; i++)
    if (s->ch[i].cfg->serial == serial)
      return &s->ch[i];
  return NULL;
}

channel_t *channel_by_mqtt_name(channel_store_t *s, const char *mqtt_name) {
  for (int i = 0; i < s->n; i++)
    if (strcmp(s->ch[i].cfg->mqtt_name, mqtt_name) == 0)
      return &s->ch[i];
  return NULL;
}

channel_t *channel_by_name(channel_store_t *s, const char *name) {
  for (int i = 0; i < s->n; i++)
    if (strcmp(s->ch[i].cfg->name, name) == 0 ||
        strcmp(s->ch[i].cfg->mqtt_name, name) == 0)
      return &s->ch[i];
  return NULL;
}

static void apply_optimistic(channel_t *ch, cosmo_cmd_t cmd, time_t now) {
  bool bidir = ch->cfg->bidirectional_feedback;
  ch->last_command = now;
  ch_state_type_t t = bidir ? CH_STATE_TYPE_OPTIMISTIC : CH_STATE_TYPE_REPORTED;
  switch (cmd) {
  case COSMO_BTN_UP:
    ch->state = bidir ? CH_STATE_OPENING : CH_STATE_OPEN;
    ch->state_type = t;
    break;
  case COSMO_BTN_DOWN:
    ch->state = bidir ? CH_STATE_CLOSING : CH_STATE_CLOSED;
    ch->state_type = t;
    break;
  case COSMO_BTN_STOP:
    if (ch->state == CH_STATE_OPENING || ch->state == CH_STATE_CLOSING ||
        ch->state == CH_STATE_IN_MOTION)
      ch->state = CH_STATE_PARTIALLY_OPEN;
    ch->state_type = t;
    break;
  default:
    break;
  }
}

void channel_prepare_cmd(channel_t *ch, cosmo_cmd_t cmd, uint8_t extra,
                         time_t now, cosmo_packet_t *pkt) {
  ch->counter++;
  apply_optimistic(ch, cmd, now);
  memset(pkt, 0, sizeof(*pkt));
  pkt->proto = ch->cfg->proto;
  pkt->cmd = cmd;
  pkt->serial = ch->cfg->serial;
  pkt->counter = ch->counter;
  pkt->repeat = 3;
  pkt->extra_payload = extra;
}

static ch_state_t feedback_state(cosmo_cmd_t cmd, ch_state_t cur) {
  switch (cmd) {
  case COSMO_BTN_FEEDBACK_TOP:
    return CH_STATE_OPEN;
  case COSMO_BTN_FEEDBACK_BOTTOM:
    return CH_STATE_CLOSED;
  case COSMO_BTN_FEEDBACK_COMFORT:
    return CH_STATE_COMFORT;
  case COSMO_BTN_FEEDBACK_PARTIAL:
    return CH_STATE_PARTIALLY_OPEN;
  case COSMO_BTN_FEEDBACK_OBSTRUCTION:
    return CH_STATE_OBSTRUCTION;
  case COSMO_BTN_FEEDBACK_IN_MOTION:
    /* never downgrade a known direction to the generic in_motion */
    if (cur == CH_STATE_OPENING || cur == CH_STATE_CLOSING)
      return cur;
    return CH_STATE_IN_MOTION;
  default:
    return cur;
  }
}

static void apply_feedback(channel_t *ch, const cosmo_packet_t *pkt,
                           time_t now) {
  ch->state = feedback_state(pkt->cmd, ch->state);
  ch->state_type = CH_STATE_TYPE_REPORTED;
  ch->rssi = pkt->rssi;
  ch->last_seen = now;
  if (pkt->cmd == COSMO_BTN_FEEDBACK_PARTIAL) {
    if (pkt->proto == PROTO_COSMO_2WAY) {
      ch->position = pkt->extra_payload;
      ch->has_position = true;
    } else {
      ch->has_position = false;
    }
  } else if (pkt->cmd == COSMO_BTN_FEEDBACK_TOP ||
             pkt->cmd == COSMO_BTN_FEEDBACK_BOTTOM) {
    ch->has_position = false;
  }
}

channel_t *channel_apply_packet(channel_store_t *s, const cosmo_packet_t *pkt,
                                time_t now) {
  bool external = false;
  channel_t *ch = channel_by_serial(s, pkt->serial);
  for (int i = 0; !ch && i < s->n; i++)
    for (int j = 0; j < s->ch[i].cfg->n_remotes; j++)
      if (s->ch[i].cfg->remotes[j] == pkt->serial) {
        ch = &s->ch[i];
        external = true;
        break;
      }
  if (!ch || !ch->cfg->bidirectional_feedback)
    return NULL;
  bool motion = pkt->cmd == COSMO_BTN_UP || pkt->cmd == COSMO_BTN_DOWN ||
                pkt->cmd == COSMO_BTN_STOP;
  if (external && motion)
    apply_optimistic(ch, pkt->cmd, now); /* from the remote, not the motor */
  else
    apply_feedback(ch, pkt, now);
  return ch;
}

channel_t *channel_check_timeouts(channel_store_t *s, time_t now) {
  for (int i = 0; i < s->n; i++) {
    channel_t *ch = &s->ch[i];
    if (ch->state_type != CH_STATE_TYPE_OPTIMISTIC)
      continue;
    time_t last =
        ch->last_seen > ch->last_command ? ch->last_seen : ch->last_command;
    if (last <= 0 || now - last < ch->cfg->feedback_timeout_s)
      continue;
    if (ch->state == CH_STATE_OPENING || ch->state == CH_STATE_CLOSING ||
        ch->state == CH_STATE_IN_MOTION)
      ch->state = CH_STATE_PARTIALLY_OPEN;
    ch->state_type = CH_STATE_TYPE_TIMED_OUT;
    return ch;
  }
  return NULL;
}

void channel_inhibit_queries(channel_store_t *s, time_t now) {
  s->query_inhibit_until = now + QUERY_INHIBIT_S;
}

channel_t *channel_pick_position_query(channel_store_t *s, time_t now,
                                       int interval_s) {
  if (interval_s <= 0 || now < s->query_inhibit_until)
    return NULL;
  channel_t *best = NULL;
  for (int i = 0; i < s->n; i++) {
    channel_t *ch = &s->ch[i];
    if (!ch->cfg->bidirectional_feedback)
      continue;
    time_t ts = ch->last_position_query;
    if (ts != 0 && now - ts < interval_s)
      continue;
    if (!best || ts < best->last_position_query)
      best = ch;
  }
  if (best)
    best->last_position_query = now;
  return best;
}

const char *channel_state_mqtt(const channel_t *ch) {
  switch (ch->state) {
  case CH_STATE_CLOSED:
    return "closed";
  case CH_STATE_CLOSING:
    return "closing";
  case CH_STATE_OPENING:
  case CH_STATE_IN_MOTION:
    return "opening";
  case CH_STATE_OPEN:
  case CH_STATE_COMFORT:
  case CH_STATE_PARTIALLY_OPEN:
  case CH_STATE_OBSTRUCTION:
    return "open";
  default:
    return NULL;
  }
}

int channel_position_mqtt(const channel_t *ch) {
  switch (ch->state) {
  case CH_STATE_OPEN:
    return 100;
  case CH_STATE_CLOSED:
    return 0;
  case CH_STATE_OPENING:
  case CH_STATE_CLOSING:
  case CH_STATE_IN_MOTION:
  case CH_STATE_COMFORT:
  case CH_STATE_PARTIALLY_OPEN:
    return ch->has_position ? ch->position : 50;
  default:
    return 0;
  }
}

bool channel_obstructed(const channel_t *ch) {
  return ch->state == CH_STATE_OBSTRUCTION;
}
