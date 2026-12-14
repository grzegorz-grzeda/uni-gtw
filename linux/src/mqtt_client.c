#include "mqtt_client.h"

#include <mosquitto.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "log.h"
#include "mqtt_msgs.h"

struct mqtt_client {
  struct mosquitto *mosq;
  const mqtt_cfg_t *cfg;
  mqtt_handlers_t h;
  bool connected;
  bool ever_connected;
  time_t next_attempt;
  int backoff_s;
  char avail_topic[160];
};

static int s_lib_refs;

static void on_connect(struct mosquitto *m, void *ud, int rc) {
  (void)m;
  mqtt_client_t *c = ud;
  if (rc != 0) {
    LOGW("mqtt: connection refused: %s", mosquitto_connack_string(rc));
    return;
  }
  c->connected = true;
  c->backoff_s = 1;
  LOGI("mqtt: connected to %s:%d", c->cfg->host, c->cfg->port);
  mosquitto_publish(c->mosq, NULL, c->avail_topic, 6, "online", 1, true);
  if (c->h.on_connect)
    c->h.on_connect(c->h.ud);
}

static void on_disconnect(struct mosquitto *m, void *ud, int rc) {
  (void)m;
  mqtt_client_t *c = ud;
  if (c->connected)
    LOGW("mqtt: disconnected (%s)", mosquitto_strerror(rc));
  c->connected = false;
}

static void on_message(struct mosquitto *m, void *ud,
                       const struct mosquitto_message *msg) {
  (void)m;
  mqtt_client_t *c = ud;
  if (c->h.on_message)
    c->h.on_message(c->h.ud, msg->topic, msg->payload ? msg->payload : "",
                    (size_t)msg->payloadlen);
}

mqtt_client_t *mqtt_client_new(const mqtt_cfg_t *cfg,
                               const mqtt_handlers_t *h) {
  if (s_lib_refs++ == 0)
    mosquitto_lib_init();
  mqtt_client_t *c = calloc(1, sizeof(*c));
  if (!c)
    return NULL;
  c->cfg = cfg;
  c->h = *h;
  c->backoff_s = 1;
  mqtt_topic(c->avail_topic, sizeof(c->avail_topic), cfg, "availability");
  c->mosq = mosquitto_new(cfg->client_id, true, c);
  if (!c->mosq) {
    free(c);
    return NULL;
  }
  mosquitto_int_option(c->mosq, MOSQ_OPT_PROTOCOL_VERSION, MQTT_PROTOCOL_V311);
  if (cfg->user[0])
    mosquitto_username_pw_set(c->mosq, cfg->user,
                              cfg->password[0] ? cfg->password : NULL);
  mosquitto_will_set(c->mosq, c->avail_topic, 7, "offline", 1, true);
  mosquitto_connect_callback_set(c->mosq, on_connect);
  mosquitto_disconnect_callback_set(c->mosq, on_disconnect);
  mosquitto_message_callback_set(c->mosq, on_message);
  return c;
}

void mqtt_client_free(mqtt_client_t *c) {
  if (!c)
    return;
  mosquitto_destroy(c->mosq);
  free(c);
  if (--s_lib_refs == 0)
    mosquitto_lib_cleanup();
}

bool mqtt_client_connected(const mqtt_client_t *c) { return c->connected; }

void mqtt_client_service(mqtt_client_t *c) {
  if (c->connected || mosquitto_socket(c->mosq) >= 0)
    return;
  time_t now = time(NULL);
  if (now < c->next_attempt)
    return;
  int rc = c->ever_connected
               ? mosquitto_reconnect(c->mosq)
               : mosquitto_connect(c->mosq, c->cfg->host, c->cfg->port,
                                   c->cfg->keepalive_s);
  if (rc == MOSQ_ERR_SUCCESS) {
    c->ever_connected = true; /* TCP up; CONNACK arrives via on_connect */
  } else {
    LOGW("mqtt: connect to %s:%d failed: %s (retry in %d s)", c->cfg->host,
         c->cfg->port, mosquitto_strerror(rc), c->backoff_s);
    c->next_attempt = now + c->backoff_s;
    if (c->backoff_s < 60)
      c->backoff_s *= 2;
  }
}

int mqtt_client_fd(mqtt_client_t *c) { return mosquitto_socket(c->mosq); }
bool mqtt_client_want_write(mqtt_client_t *c) {
  return mosquitto_want_write(c->mosq);
}

static void check(mqtt_client_t *c, int rc) {
  if (rc == MOSQ_ERR_SUCCESS)
    return;
  if (rc == MOSQ_ERR_NO_CONN || rc == MOSQ_ERR_CONN_LOST ||
      rc == MOSQ_ERR_ERRNO) {
    if (c->connected)
      LOGW("mqtt: connection lost (%s)", mosquitto_strerror(rc));
    c->connected = false;
    mosquitto_disconnect(c->mosq);
    c->next_attempt = time(NULL) + c->backoff_s;
  }
}

void mqtt_client_on_readable(mqtt_client_t *c) {
  check(c, mosquitto_loop_read(c->mosq, 1));
}
void mqtt_client_on_writable(mqtt_client_t *c) {
  check(c, mosquitto_loop_write(c->mosq, 1));
}
void mqtt_client_misc(mqtt_client_t *c) {
  if (mosquitto_socket(c->mosq) >= 0)
    check(c, mosquitto_loop_misc(c->mosq));
}

int mqtt_client_publish(mqtt_client_t *c, const char *topic,
                        const char *payload, bool retain) {
  if (!c->connected)
    return -1;
  int rc = mosquitto_publish(c->mosq, NULL, topic, (int)strlen(payload),
                             payload, 0, retain);
  if (rc != MOSQ_ERR_SUCCESS) {
    LOGW("mqtt: publish %s failed: %s", topic, mosquitto_strerror(rc));
    return -1;
  }
  return 0;
}

int mqtt_client_subscribe(mqtt_client_t *c, const char *pattern) {
  return mosquitto_subscribe(c->mosq, NULL, pattern, 0) == MOSQ_ERR_SUCCESS
             ? 0
             : -1;
}

void mqtt_client_shutdown(mqtt_client_t *c) {
  if (c->connected) {
    mosquitto_publish(c->mosq, NULL, c->avail_topic, 7, "offline", 1, true);
    mosquitto_loop_write(c->mosq, 1);
    mosquitto_disconnect(c->mosq);
    mosquitto_loop_write(c->mosq, 1);
  }
  c->connected = false;
}
