/* Gateway service loop. Behaviour of the COSMO side adapted from upstream
 * main/radio.c, main/mqtt.c and main/background_worker.c
 * (alufers/uni-gtw @ 69295ae). */
#include "gateway.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "bresser.h"
#include "channel.h"
#include "ctl.h"
#include "ctl_cmd.h"
#include "log.h"
#include "mqtt_client.h"
#include "mqtt_msgs.h"
#include "radio.h"
#include "state.h"
#include "txq.h"

enum { TAG_SIGNAL = 1, TAG_CTL, TAG_BRESSER, TAG_COSMO, TAG_MQTT };

#define TICK_MS 1000
#define SLOW_TICK_S 10
#define STATS_INTERVAL_S 60
#define UNKNOWN_ID_LOG_S 3600

typedef struct {
  uint32_t id;
  time_t logged;
} unknown_id_t;

/* Last known reading per configured sensor ID (index into cfg->bresser.ids).
 * 6-in-1 messages carry only part of the fields; merging keeps the rest. */
typedef struct {
  bool seen;
  bresser_t b;
} bresser_last_t;

typedef struct {
  config_t *cfg;
  const char *version;
  radio_t bresser, cosmo;
  channel_store_t ch;
  txq_t txq;
  mqtt_client_t *mqtt;
  gateway_stats_t stats;
  int epfd, sigfd, ctlfd;
  int mqtt_fd;
  uint32_t mqtt_events;
  uint64_t next_tick_ms;
  time_t last_slow, last_stats, republish_at;
  unknown_id_t unknown[16];
  bresser_last_t last[CONFIG_MAX_BRESSER_IDS];
  bool running;
} gw_t;

static uint64_t mono_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static int ep_add(gw_t *g, int fd, uint32_t tag, uint32_t events) {
  struct epoll_event ev = {.events = events, .data.u32 = tag};
  return epoll_ctl(g->epfd, EPOLL_CTL_ADD, fd, &ev);
}

/* ── publishing ──────────────────────────────────────────────────────────── */

static void publish_channel(gw_t *g, const channel_t *ch) {
  if (!mqtt_client_connected(g->mqtt))
    return;
  const mqtt_cfg_t *m = &g->cfg->mqtt;
  char t[200], v[16];
  const char *st = channel_state_mqtt(ch);
  if (st) {
    mqtt_channel_topic(t, sizeof(t), m, ch->cfg->mqtt_name, "state");
    mqtt_client_publish(g->mqtt, t, st, true);
  }
  snprintf(v, sizeof(v), "%d", channel_position_mqtt(ch));
  mqtt_channel_topic(t, sizeof(t), m, ch->cfg->mqtt_name, "position");
  mqtt_client_publish(g->mqtt, t, v, true);
  mqtt_channel_topic(t, sizeof(t), m, ch->cfg->mqtt_name, "obstruction");
  mqtt_client_publish(g->mqtt, t,
                      channel_obstructed(ch) ? "obstruction" : "clear", true);
  if (ch->last_seen) {
    snprintf(v, sizeof(v), "%d", ch->rssi);
    mqtt_channel_topic(t, sizeof(t), m, ch->cfg->mqtt_name, "rssi");
    mqtt_client_publish(g->mqtt, t, v, true);
  }
}

static void publish_stats(gw_t *g) {
  char t[160];
  mqtt_topic(t, sizeof(t), &g->cfg->mqtt, "gateway/state");
  char *p = mqtt_gateway_state(&g->stats, g->version);
  mqtt_client_publish(g->mqtt, t, p, true);
  free(p);
}

static void clear_renamed(gw_t *g, channel_t *ch) {
  if (!ch->prev_mqtt_name[0] ||
      strcmp(ch->prev_mqtt_name, ch->cfg->mqtt_name) == 0)
    return;
  static const char *leaves[] = {"state", "position", "obstruction", "rssi"};
  char t[200];
  for (unsigned i = 0; i < 4; i++) {
    mqtt_channel_topic(t, sizeof(t), &g->cfg->mqtt, ch->prev_mqtt_name,
                       leaves[i]);
    mqtt_client_publish(g->mqtt, t, "", true);
  }
  LOGI("channel '%s': renamed from mqtt_name '%s', old topics cleared",
       ch->cfg->name, ch->prev_mqtt_name);
  ch->prev_mqtt_name[0] = '\0';
}

static void publish_bresser_discovery(gw_t *g, const bresser_t *b) {
  const mqtt_cfg_t *m = &g->cfg->mqtt;
  char t[200], oid[48];
  char *p =
      mqtt_discovery_bresser(m, b, g->cfg->bresser.expire_after_s, g->version);
  mqtt_bresser_object_id(oid, sizeof(oid), b->id);
  mqtt_discovery_topic(t, sizeof(t), m, oid);
  mqtt_client_publish(g->mqtt, t, p, true);
  free(p);
}

static void publish_all(gw_t *g) {
  const mqtt_cfg_t *m = &g->cfg->mqtt;
  char t[200], oid[48];
  char *p = mqtt_discovery_gateway(m, g->version);
  mqtt_discovery_topic(t, sizeof(t), m, "unigtw_gateway");
  mqtt_client_publish(g->mqtt, t, p, true);
  free(p);
  /* Weather discovery needs the sensor's fields, so it waits for the first
   * message of each configured ID (on_bresser). */
  if (g->bresser.open)
    for (int i = 0; i < g->cfg->bresser.n_ids; i++)
      if (g->last[i].seen)
        publish_bresser_discovery(g, &g->last[i].b);
  for (int i = 0; i < g->ch.n; i++) {
    channel_t *ch = &g->ch.ch[i];
    clear_renamed(g, ch);
    p = mqtt_discovery_channel(m, ch, g->version);
    mqtt_channel_object_id(oid, sizeof(oid), ch->cfg->serial);
    mqtt_discovery_topic(t, sizeof(t), m, oid);
    mqtt_client_publish(g->mqtt, t, p, true);
    free(p);
  }
  /* states after the configs (HA guidance) */
  for (int i = 0; i < g->ch.n; i++)
    publish_channel(g, &g->ch.ch[i]);
  publish_stats(g);
}

/* ── COSMO commands ──────────────────────────────────────────────────────── */

/* Counter is persisted before the packet is queued (ADR-0003, grill Q5). */
static int send_cmd(gw_t *g, channel_t *ch, cosmo_cmd_t cmd, uint8_t extra,
                    bool user, char *err, size_t errlen) {
  if (!g->cosmo.open) {
    snprintf(err, errlen, "COSMO radio not available");
    return -1;
  }
  cosmo_packet_t pkt;
  time_t now = time(NULL);
  channel_prepare_cmd(ch, cmd, extra, now, &pkt);
  if (state_save(g->cfg->state_file, &g->ch, err, errlen)) {
    LOGE("state save failed, command not sent: %s", err);
    return -1;
  }
  if (txq_submit(&g->txq, &pkt, mono_ms())) {
    snprintf(err, errlen, "transmit queue full");
    return -1;
  }
  if (user)
    channel_inhibit_queries(&g->ch, now);
  LOGI("channel '%s': %s (counter %u)", ch->cfg->name, cosmo_cmd_name(cmd),
       (unsigned)pkt.counter);
  publish_channel(g, ch);
  return 0;
}

static void process_tx(gw_t *g) {
  cosmo_packet_t pkt;
  while (txq_pop_due(&g->txq, mono_ms(), &pkt)) {
    cosmo_raw_packet_t raw;
    if (cosmo_encode(&pkt, &raw) != ESP_OK) {
      g->stats.tx_errors++;
      continue;
    }
    uint8_t chan = pkt.proto == PROTO_COSMO_2WAY ? 1 : 0;
    if (cc1101_transmit(&g->cosmo.dev, raw.data, COSMO_RAW_PACKET_LEN, chan))
      g->stats.tx_errors++;
    else
      g->stats.tx++;
  }
}

/* ── radio RX ────────────────────────────────────────────────────────────── */

static int bresser_id_index(gw_t *g, uint32_t id) {
  for (int i = 0; i < g->cfg->bresser.n_ids; i++)
    if (g->cfg->bresser.ids[i] == id)
      return i;
  return -1;
}

static unsigned bresser_caps(const bresser_t *b) {
  return (unsigned)b->has_battery | (unsigned)b->has_temp << 1 |
         (unsigned)b->has_wind << 2 | (unsigned)b->has_rain << 3 |
         (unsigned)b->has_light << 4 | (unsigned)b->has_uv << 5 |
         (unsigned)b->protocol << 8;
}

static void log_unknown_id(gw_t *g, uint32_t id, const bresser_t *b) {
  time_t now = time(NULL);
  unknown_id_t *slot = NULL;
  for (unsigned i = 0; i < 16; i++) {
    if (g->unknown[i].id == id && g->unknown[i].logged) {
      if (now - g->unknown[i].logged < UNKNOWN_ID_LOG_S)
        return;
      slot = &g->unknown[i];
      break;
    }
    if (!slot && !g->unknown[i].logged)
      slot = &g->unknown[i];
  }
  if (!slot)
    slot = &g->unknown[id % 16];
  slot->id = id;
  slot->logged = now;
  LOGW("bresser: ignoring %d-in-1 sensor ID 0x%04X; add it to [bresser] ids "
       "to use it",
       b->protocol, (unsigned)id);
}

static void on_bresser(gw_t *g) {
  if (gpio_edge_read(g->bresser.edge) <= 0)
    return;
  uint8_t buf[64];
  int8_t rssi;
  int16_t foff;
  if (cc1101_read_packet(&g->bresser.dev, buf, &rssi, &foff)) {
    g->stats.rx_errors++;
    return;
  }
  bresser_t b;
  bresser_status_t st = bresser_decode_packet(buf, g->bresser.dev.pkt_len, &b);
  if (st != BRESSER_OK) {
    g->stats.rx_errors++;
    LOGD("bresser: undecodable packet (%d), rssi %d dBm", st, rssi);
    return;
  }
  g->stats.rx_bresser++;
  int idx = bresser_id_index(g, b.id);
  if (idx < 0) {
    log_unknown_id(g, b.id, &b);
    return;
  }
  bresser_last_t *last = &g->last[idx];
  unsigned caps_before = last->seen ? bresser_caps(&last->b) : 0;
  if (!last->seen)
    last->b = b;
  else
    bresser_merge(&last->b, &b);
  last->seen = true;
  const bresser_t *cur = &last->b;
  LOGD("bresser 0x%04X: %.1f C %d%% wind %.1f/%.1f m/s rain %.1f mm rssi %d",
       (unsigned)cur->id, cur->temperature_c, cur->humidity, cur->wind_avg_ms,
       cur->wind_gust_ms, cur->rain_mm, rssi);
  if (!mqtt_client_connected(g->mqtt))
    return;
  if (bresser_caps(cur) != caps_before)
    publish_bresser_discovery(g, cur);
  char t[160], leaf[48];
  snprintf(leaf, sizeof(leaf), "bresser_%04x/state", (unsigned)cur->id);
  mqtt_topic(t, sizeof(t), &g->cfg->mqtt, leaf);
  char *p = mqtt_bresser_state(cur, rssi, (long)time(NULL));
  mqtt_client_publish(g->mqtt, t, p, true);
  free(p);
}

static void on_cosmo(gw_t *g) {
  if (gpio_edge_read(g->cosmo.edge) <= 0)
    return;
  cosmo_raw_packet_t raw;
  int16_t foff;
  if (cc1101_read_packet(&g->cosmo.dev, raw.data, &raw.rssi, &foff)) {
    g->stats.rx_errors++;
    return;
  }
  cosmo_packet_t pkt;
  if (cosmo_decode(&raw, &pkt) != ESP_OK) {
    g->stats.rx_errors++;
    LOGD("cosmo: undecodable packet, rssi %d dBm", raw.rssi);
    return;
  }
  g->stats.rx_cosmo++;
  char s[160];
  cosmo_packet_to_str(&pkt, s, sizeof(s));
  LOGD("cosmo: %s freq_off=%+d kHz", s, foff);
  channel_t *ch = channel_apply_packet(&g->ch, &pkt, time(NULL));
  if (ch)
    publish_channel(g, ch);
}

/* ── MQTT callbacks ──────────────────────────────────────────────────────── */

static void on_mqtt_connect(void *ud) {
  gw_t *g = ud;
  const mqtt_cfg_t *m = &g->cfg->mqtt;
  char t[200];
  snprintf(t, sizeof(t), "%s/+/command", m->topic_prefix);
  mqtt_client_subscribe(g->mqtt, t);
  snprintf(t, sizeof(t), "%s/+/set_position", m->topic_prefix);
  mqtt_client_subscribe(g->mqtt, t);
  snprintf(t, sizeof(t), "%s/status", m->discovery_prefix);
  mqtt_client_subscribe(g->mqtt, t);
  publish_all(g);
}

static void on_mqtt_message(void *ud, const char *topic, const char *payload,
                            size_t len) {
  gw_t *g = ud;
  const mqtt_cfg_t *m = &g->cfg->mqtt;
  char t[200];
  snprintf(t, sizeof(t), "%s/status", m->discovery_prefix);
  if (strcmp(topic, t) == 0) {
    if (len == 6 && memcmp(payload, "online", 6) == 0) {
      /* HA restarted: republish after a short random delay (HA guidance) */
      g->republish_at = time(NULL) + 1 + rand() % 5;
      LOGI("mqtt: Home Assistant online, republishing discovery");
    }
    return;
  }
  size_t plen = strlen(m->topic_prefix);
  if (strncmp(topic, m->topic_prefix, plen) != 0 || topic[plen] != '/')
    return;
  const char *name = topic + plen + 1;
  const char *slash = strchr(name, '/');
  if (!slash)
    return;
  char mn[64];
  size_t nl = (size_t)(slash - name);
  if (nl >= sizeof(mn))
    return;
  memcpy(mn, name, nl);
  mn[nl] = '\0';
  channel_t *ch = channel_by_mqtt_name(&g->ch, mn);
  if (!ch)
    return;
  char err[256];
  if (strcmp(slash + 1, "command") == 0) {
    cosmo_cmd_t cmd;
    if (mqtt_parse_cover_command(payload, len, &cmd)) {
      LOGW("mqtt: %s: unsupported command payload", topic);
      return;
    }
    send_cmd(g, ch, cmd, 0, true, err, sizeof(err));
  } else if (strcmp(slash + 1, "set_position") == 0) {
    int pos;
    if (ch->cfg->proto != PROTO_COSMO_2WAY ||
        mqtt_parse_position(payload, len, &pos)) {
      LOGW("mqtt: %s: bad position", topic);
      return;
    }
    send_cmd(g, ch, COSMO_BTN_SET_POSITION, (uint8_t)pos, true, err,
             sizeof(err));
  }
}

static void sync_mqtt_fd(gw_t *g) {
  int fd = mqtt_client_fd(g->mqtt);
  uint32_t events = EPOLLIN | (mqtt_client_want_write(g->mqtt) ? EPOLLOUT : 0);
  if (fd != g->mqtt_fd) {
    if (g->mqtt_fd >= 0)
      epoll_ctl(g->epfd, EPOLL_CTL_DEL, g->mqtt_fd, NULL);
    g->mqtt_fd = fd;
    g->mqtt_events = 0;
    if (fd >= 0 && ep_add(g, fd, TAG_MQTT, events) == 0)
      g->mqtt_events = events;
    return;
  }
  if (fd >= 0 && events != g->mqtt_events) {
    struct epoll_event ev = {.events = events, .data.u32 = TAG_MQTT};
    epoll_ctl(g->epfd, EPOLL_CTL_MOD, fd, &ev);
    g->mqtt_events = events;
  }
}

/* ── control socket ──────────────────────────────────────────────────────── */

static void on_ctl(gw_t *g) {
  int fd = accept4(g->ctlfd, NULL, NULL, SOCK_CLOEXEC);
  if (fd < 0)
    return;
  char line[CTL_MAX_LINE] = "", err[256] = "bad request";
  ctl_cmd_t c;
  if (ctl_read_request(fd, line, sizeof(line)) ||
      ctl_cmd_parse(line, &c, err, sizeof(err))) {
    ctl_reply(fd, "error %s\n", line[0] ? err : "empty request");
    close(fd);
    return;
  }
  if (c.kind == CTL_STATUS) {
    ctl_reply(fd,
              "ok %d channel(s); rx cosmo=%lu bresser=%lu errors=%lu tx=%lu "
              "mqtt=%s\n",
              g->ch.n, g->stats.rx_cosmo, g->stats.rx_bresser,
              g->stats.rx_errors, g->stats.tx,
              mqtt_client_connected(g->mqtt) ? "connected" : "disconnected");
    for (int i = 0; i < g->ch.n; i++) {
      channel_t *ch = &g->ch.ch[i];
      ctl_reply(fd, "  %-20s 0x%08X %s counter=%u state=%s pos=%d rssi=%d\n",
                ch->cfg->name, (unsigned)ch->cfg->serial,
                ch->cfg->proto == PROTO_COSMO_2WAY ? "2way" : "1way",
                (unsigned)ch->counter, ch_state_name(ch->state),
                channel_position_mqtt(ch), ch->rssi);
    }
    close(fd);
    return;
  }
  channel_t *ch = channel_by_name(&g->ch, c.channel);
  if (!ch) {
    ctl_reply(fd, "error unknown channel '%s'\n", c.channel);
  } else if (send_cmd(g, ch, c.cmd, c.extra, true, err, sizeof(err))) {
    ctl_reply(fd, "error %s\n", err);
  } else {
    ctl_reply(fd, "ok %s sent to '%s'\n", cosmo_cmd_name(c.cmd), ch->cfg->name);
    if (c.kind == CTL_PAIR)
      LOGW("pairing command %s sent to '%s' from the control socket",
           cosmo_cmd_name(c.cmd), ch->cfg->name);
  }
  close(fd);
}

/* ── timers ──────────────────────────────────────────────────────────────── */

static void tick(gw_t *g) {
  time_t now = time(NULL);
  mqtt_client_misc(g->mqtt);
  if (g->republish_at && now >= g->republish_at) {
    g->republish_at = 0;
    if (mqtt_client_connected(g->mqtt))
      publish_all(g);
  }
  if (now - g->last_slow >= SLOW_TICK_S) {
    g->last_slow = now;
    channel_t *ch = channel_check_timeouts(&g->ch, now);
    if (ch) {
      LOGI("channel '%s': no feedback, state timed out", ch->cfg->name);
      publish_channel(g, ch);
    }
    ch = channel_pick_position_query(&g->ch, now,
                                     g->cfg->position_query_interval_s);
    if (ch) {
      char err[256];
      send_cmd(g, ch, COSMO_BTN_REQUEST_POSITION, 0, false, err, sizeof(err));
    }
  }
  if (now - g->last_stats >= STATS_INTERVAL_S) {
    g->last_stats = now;
    publish_stats(g);
  }
}

/* ── main loop ───────────────────────────────────────────────────────────── */

static int setup(gw_t *g) {
  char err[256];
  channels_init(&g->ch, g->cfg);
  if (state_load(g->cfg->state_file, &g->ch, err, sizeof(err))) {
    LOGE("cannot load state %s: %s (refusing to start: counters unknown; "
         "restore a backup with 'unigtw state-restore')",
         g->cfg->state_file, err);
    return -1;
  }
  txq_init(&g->txq);
  g->epfd = epoll_create1(EPOLL_CLOEXEC);
  sigset_t mask;
  sigemptyset(&mask);
  sigaddset(&mask, SIGTERM);
  sigaddset(&mask, SIGINT);
  sigprocmask(SIG_BLOCK, &mask, NULL);
  g->sigfd = signalfd(-1, &mask, SFD_CLOEXEC);
  if (g->epfd < 0 || g->sigfd < 0 || ep_add(g, g->sigfd, TAG_SIGNAL, EPOLLIN))
    return -1;
  const radio_cfg_t *rb = config_find_radio(g->cfg, PROFILE_BRESSER);
  const radio_cfg_t *rc = config_find_radio(g->cfg, PROFILE_COSMO);
  if (rb && (radio_open(&g->bresser, rb) ||
             ep_add(g, radio_fd(&g->bresser), TAG_BRESSER, EPOLLIN)))
    return -1;
  if (rc && (radio_open(&g->cosmo, rc) ||
             ep_add(g, radio_fd(&g->cosmo), TAG_COSMO, EPOLLIN)))
    return -1;
  g->ctlfd = ctl_listen(g->cfg->control_socket);
  if (g->ctlfd < 0 || ep_add(g, g->ctlfd, TAG_CTL, EPOLLIN))
    return -1;
  mqtt_handlers_t h = {g, on_mqtt_connect, on_mqtt_message};
  g->mqtt = mqtt_client_new(&g->cfg->mqtt, &h);
  if (!g->mqtt)
    return -1;
  g->mqtt_fd = -1;
  return 0;
}

static void teardown(gw_t *g) {
  if (g->mqtt) {
    mqtt_client_shutdown(g->mqtt);
    mqtt_client_free(g->mqtt);
  }
  if (g->bresser.open)
    radio_close(&g->bresser);
  if (g->cosmo.open)
    radio_close(&g->cosmo);
  if (g->ctlfd >= 0) {
    close(g->ctlfd);
    unlink(g->cfg->control_socket);
  }
  if (g->sigfd >= 0)
    close(g->sigfd);
  if (g->epfd >= 0)
    close(g->epfd);
}

int gateway_run(config_t *cfg, const char *version) {
  static gw_t g; /* large: keep off the stack */
  memset(&g, 0, sizeof(g));
  g.cfg = cfg;
  g.version = version;
  g.epfd = g.sigfd = g.ctlfd = g.mqtt_fd = -1;
  srand((unsigned)time(NULL) ^ (unsigned)getpid());
  if (setup(&g)) {
    teardown(&g);
    return 1;
  }
  LOGI("unigtw %s running: %d channel(s), %d weather sensor ID(s)", version,
       g.ch.n, cfg->bresser.n_ids);
  g.running = true;
  g.next_tick_ms = mono_ms();
  while (g.running) {
    mqtt_client_service(g.mqtt);
    sync_mqtt_fd(&g);
    uint64_t now = mono_ms();
    int64_t timeout =
        g.next_tick_ms > now ? (int64_t)(g.next_tick_ms - now) : 0;
    int64_t due = txq_next_due_in(&g.txq, now);
    if (due >= 0 && due < timeout)
      timeout = due;
    struct epoll_event evs[8];
    int n = epoll_wait(g.epfd, evs, 8, (int)timeout);
    if (n < 0 && errno != EINTR) {
      LOGE("epoll_wait: %s", strerror(errno));
      break;
    }
    for (int i = 0; i < n; i++) {
      switch (evs[i].data.u32) {
      case TAG_SIGNAL: {
        struct signalfd_siginfo si;
        if (read(g.sigfd, &si, sizeof(si)) == sizeof(si))
          LOGI("signal %u, stopping", si.ssi_signo);
        g.running = false;
        break;
      }
      case TAG_CTL:
        on_ctl(&g);
        break;
      case TAG_BRESSER:
        on_bresser(&g);
        break;
      case TAG_COSMO:
        on_cosmo(&g);
        break;
      case TAG_MQTT:
        if (evs[i].events & (EPOLLIN | EPOLLERR | EPOLLHUP))
          mqtt_client_on_readable(g.mqtt);
        if ((evs[i].events & EPOLLOUT) && mqtt_client_fd(g.mqtt) >= 0)
          mqtt_client_on_writable(g.mqtt);
        break;
      }
    }
    process_tx(&g);
    if (mono_ms() >= g.next_tick_ms) {
      g.next_tick_ms = mono_ms() + TICK_MS;
      tick(&g);
    }
  }
  teardown(&g);
  return 0;
}
