/* Topic layout adapted from upstream main/mqtt.c (alufers/uni-gtw @ 69295ae).
 */
#include "mqtt_msgs.h"

#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ORIGIN_URL "https://github.com/alufers/uni-gtw"
#define GATEWAY_ID "unigtw_gateway"

void mqtt_topic(char *buf, size_t n, const mqtt_cfg_t *m, const char *suffix) {
  snprintf(buf, n, "%s/%s", m->topic_prefix, suffix);
}

void mqtt_channel_topic(char *buf, size_t n, const mqtt_cfg_t *m,
                        const char *mqtt_name, const char *leaf) {
  snprintf(buf, n, "%s/%s/%s", m->topic_prefix, mqtt_name, leaf);
}

void mqtt_discovery_topic(char *buf, size_t n, const mqtt_cfg_t *m,
                          const char *object_id) {
  snprintf(buf, n, "%s/device/%s/config", m->discovery_prefix, object_id);
}

void mqtt_channel_object_id(char *buf, size_t n, uint32_t serial) {
  snprintf(buf, n, "unigtw_%08x", (unsigned)serial);
}

void mqtt_bresser_object_id(char *buf, size_t n, uint32_t id) {
  snprintf(buf, n, "unigtw_bresser_%04x", (unsigned)id);
}

static cJSON *base(const mqtt_cfg_t *m, const char *dev_id, const char *name,
                   const char *mf, const char *model, const char *version,
                   bool via_gateway) {
  cJSON *root = cJSON_CreateObject();
  cJSON *dev = cJSON_AddObjectToObject(root, "device");
  cJSON *ids = cJSON_AddArrayToObject(dev, "identifiers");
  cJSON_AddItemToArray(ids, cJSON_CreateString(dev_id));
  cJSON_AddStringToObject(dev, "name", name);
  cJSON_AddStringToObject(dev, "manufacturer", mf);
  cJSON_AddStringToObject(dev, "model", model);
  if (via_gateway)
    cJSON_AddStringToObject(dev, "via_device", GATEWAY_ID);
  else
    cJSON_AddStringToObject(dev, "sw_version", version);
  cJSON *o = cJSON_AddObjectToObject(root, "origin");
  cJSON_AddStringToObject(o, "name", "unigtw-linux");
  cJSON_AddStringToObject(o, "sw_version", version);
  cJSON_AddStringToObject(o, "support_url", ORIGIN_URL);
  char t[160];
  mqtt_topic(t, sizeof(t), m, "availability");
  cJSON_AddStringToObject(root, "availability_topic", t);
  cJSON_AddObjectToObject(root, "components");
  return root;
}

static cJSON *component(cJSON *root, const char *key, const char *platform,
                        const char *unique_prefix, const char *name) {
  cJSON *cmps = cJSON_GetObjectItemCaseSensitive(root, "components");
  cJSON *c = cJSON_AddObjectToObject(cmps, key);
  cJSON_AddStringToObject(c, "platform", platform);
  char uid[96];
  snprintf(uid, sizeof(uid), "%s_%s", unique_prefix, key);
  cJSON_AddStringToObject(c, "unique_id", uid);
  if (name)
    cJSON_AddStringToObject(c, "name", name);
  else
    cJSON_AddNullToObject(c, "name");
  return c;
}

static char *finish(cJSON *root) {
  char *s = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return s;
}

char *mqtt_discovery_gateway(const mqtt_cfg_t *m, const char *version) {
  cJSON *root = base(m, GATEWAY_ID, "uni-gtw Linux gateway", "uni-gtw",
                     "Linux CC1101 gateway", version, false);
  char st[160];
  mqtt_topic(st, sizeof(st), m, "gateway/state");
  struct {
    const char *key, *name, *tmpl;
  } fields[] = {
      {"version", "Version", "{{ value_json.version }}"},
      {"rx_cosmo", "COSMO packets received", "{{ value_json.rx_cosmo }}"},
      {"rx_bresser", "Weather packets received", "{{ value_json.rx_bresser }}"},
      {"rx_errors", "Radio errors", "{{ value_json.rx_errors }}"},
      {"tx", "Packets sent", "{{ value_json.tx }}"},
  };
  for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
    cJSON *c =
        component(root, fields[i].key, "sensor", GATEWAY_ID, fields[i].name);
    cJSON_AddStringToObject(c, "state_topic", st);
    cJSON_AddStringToObject(c, "value_template", fields[i].tmpl);
    cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    if (i > 0)
      cJSON_AddStringToObject(c, "state_class", "total_increasing");
  }
  return finish(root);
}

char *mqtt_discovery_channel(const mqtt_cfg_t *m, const channel_t *ch,
                             const char *version) {
  char oid[48], t[160];
  mqtt_channel_object_id(oid, sizeof(oid), ch->cfg->serial);
  bool two_way = ch->cfg->proto == PROTO_COSMO_2WAY;
  cJSON *root = base(m, oid, ch->cfg->name, "Mobilus",
                     two_way ? "COSMO 2WAY" : "COSMO", version, true);
  const char *mn = ch->cfg->mqtt_name;

  cJSON *c = component(root, "cover", "cover", oid, NULL);
  cJSON_AddStringToObject(c, "device_class", ch->cfg->device_class);
  mqtt_channel_topic(t, sizeof(t), m, mn, "command");
  cJSON_AddStringToObject(c, "command_topic", t);
  mqtt_channel_topic(t, sizeof(t), m, mn, "state");
  cJSON_AddStringToObject(c, "state_topic", t);
  cJSON_AddStringToObject(c, "payload_open", "OPEN");
  cJSON_AddStringToObject(c, "payload_close", "CLOSE");
  cJSON_AddStringToObject(c, "payload_stop", "STOP");
  mqtt_channel_topic(t, sizeof(t), m, mn, "position");
  cJSON_AddStringToObject(c, "position_topic", t);
  if (two_way) {
    mqtt_channel_topic(t, sizeof(t), m, mn, "set_position");
    cJSON_AddStringToObject(c, "set_position_topic", t);
  }

  c = component(root, "obstruction", "binary_sensor", oid, "Obstruction");
  cJSON_AddStringToObject(c, "device_class", "problem");
  mqtt_channel_topic(t, sizeof(t), m, mn, "obstruction");
  cJSON_AddStringToObject(c, "state_topic", t);
  cJSON_AddStringToObject(c, "payload_on", "obstruction");
  cJSON_AddStringToObject(c, "payload_off", "clear");

  c = component(root, "rssi", "sensor", oid, "RSSI");
  cJSON_AddStringToObject(c, "device_class", "signal_strength");
  cJSON_AddStringToObject(c, "unit_of_measurement", "dBm");
  cJSON_AddStringToObject(c, "state_class", "measurement");
  cJSON_AddStringToObject(c, "entity_category", "diagnostic");
  mqtt_channel_topic(t, sizeof(t), m, mn, "rssi");
  cJSON_AddStringToObject(c, "state_topic", t);
  return finish(root);
}

char *mqtt_discovery_bresser(const mqtt_cfg_t *m, const bresser_t *b,
                             int expire_after_s, const char *version) {
  uint32_t id = b->id;
  char oid[48], name[48], st[160], leaf[48];
  mqtt_bresser_object_id(oid, sizeof(oid), id);
  snprintf(name, sizeof(name), "Weather station %04X", (unsigned)id);
  snprintf(leaf, sizeof(leaf), "bresser_%04x/state", (unsigned)id);
  mqtt_topic(st, sizeof(st), m, leaf);
  cJSON *root = base(m, oid, name, "Bresser",
                     b->protocol == 6 ? "6-in-1" : "7-in-1", version, true);
  struct {
    const char *key, *name, *platform, *dc, *unit, *sc, *tmpl;
    bool diag;
    bool on;
  } f[] = {
      {"temperature", "Temperature", "sensor", "temperature", "°C",
       "measurement", "{{ value_json.temperature_c }}", false, b->has_temp},
      {"humidity", "Humidity", "sensor", "humidity", "%", "measurement",
       "{{ value_json.humidity }}", false, b->has_temp},
      {"wind_speed", "Wind speed", "sensor", "wind_speed", "m/s", "measurement",
       "{{ value_json.wind_avg_ms }}", false, b->has_wind},
      {"wind_gust", "Wind gust", "sensor", "wind_speed", "m/s", "measurement",
       "{{ value_json.wind_gust_ms }}", false, b->has_wind},
      {"wind_direction", "Wind direction", "sensor", "wind_direction", "°",
       "measurement_angle", "{{ value_json.wind_dir_deg }}", false,
       b->has_wind},
      {"rain", "Rain", "sensor", "precipitation", "mm", "total_increasing",
       "{{ value_json.rain_mm }}", false, b->has_rain},
      {"illuminance", "Illuminance", "sensor", "illuminance", "lx",
       "measurement", "{{ value_json.light_lux }}", false, b->has_light},
      {"uv_index", "UV index", "sensor", NULL, "UV index", "measurement",
       "{{ value_json.uv_index }}", false, b->has_uv},
      {"battery", "Battery", "binary_sensor", "battery", NULL, NULL,
       "{{ 'OFF' if value_json.battery_ok else 'ON' }}", true, b->has_battery},
      {"rssi", "RSSI", "sensor", "signal_strength", "dBm", "measurement",
       "{{ value_json.rssi }}", true, true},
      {"last_seen", "Last seen", "sensor", "timestamp", NULL, NULL,
       "{{ as_datetime(value_json.timestamp) }}", true, true},
  };
  for (unsigned i = 0; i < sizeof(f) / sizeof(f[0]); i++) {
    if (!f[i].on)
      continue;
    cJSON *c = component(root, f[i].key, f[i].platform, oid, f[i].name);
    cJSON_AddStringToObject(c, "state_topic", st);
    cJSON_AddStringToObject(c, "value_template", f[i].tmpl);
    if (f[i].dc)
      cJSON_AddStringToObject(c, "device_class", f[i].dc);
    if (f[i].unit)
      cJSON_AddStringToObject(c, "unit_of_measurement", f[i].unit);
    if (f[i].sc)
      cJSON_AddStringToObject(c, "state_class", f[i].sc);
    if (f[i].diag)
      cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    if (strcmp(f[i].key, "last_seen") != 0)
      cJSON_AddNumberToObject(c, "expire_after", expire_after_s);
  }
  return finish(root);
}

static void add_rounded(cJSON *o, const char *k, double v) {
  cJSON_AddNumberToObject(
      o, k, (double)(long long)(v * 10.0 + (v < 0 ? -0.5 : 0.5)) / 10.0);
}

char *mqtt_bresser_state(const bresser_t *b, int8_t rssi, long timestamp) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddNumberToObject(o, "id", b->id);
  if (b->has_temp) {
    add_rounded(o, "temperature_c", b->temperature_c);
    cJSON_AddNumberToObject(o, "humidity", b->humidity);
  }
  if (b->has_wind) {
    add_rounded(o, "wind_avg_ms", b->wind_avg_ms);
    add_rounded(o, "wind_gust_ms", b->wind_gust_ms);
    cJSON_AddNumberToObject(o, "wind_dir_deg", b->wind_dir_deg);
  }
  if (b->has_light)
    cJSON_AddNumberToObject(o, "light_lux", b->light_lux);
  if (b->has_uv)
    add_rounded(o, "uv_index", b->uv_index);
  if (b->has_rain)
    add_rounded(o, "rain_mm", b->rain_mm);
  if (b->has_battery)
    cJSON_AddBoolToObject(o, "battery_ok", b->battery_ok);
  cJSON_AddBoolToObject(o, "startup", b->startup);
  cJSON_AddNumberToObject(o, "rssi", rssi);
  cJSON_AddNumberToObject(o, "timestamp", (double)timestamp);
  return finish(o);
}

char *mqtt_gateway_state(const gateway_stats_t *st, const char *version) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "version", version);
  cJSON_AddNumberToObject(o, "rx_cosmo", (double)st->rx_cosmo);
  cJSON_AddNumberToObject(o, "rx_bresser", (double)st->rx_bresser);
  cJSON_AddNumberToObject(o, "rx_errors", (double)st->rx_errors);
  cJSON_AddNumberToObject(o, "tx", (double)st->tx);
  return finish(o);
}

static int payload_is(const char *p, size_t len, const char *word) {
  return strlen(word) == len && memcmp(p, word, len) == 0;
}

int mqtt_parse_cover_command(const char *p, size_t len, cosmo_cmd_t *cmd) {
  if (payload_is(p, len, "OPEN") || payload_is(p, len, "ON"))
    *cmd = COSMO_BTN_UP;
  else if (payload_is(p, len, "CLOSE") || payload_is(p, len, "OFF"))
    *cmd = COSMO_BTN_DOWN;
  else if (payload_is(p, len, "STOP"))
    *cmd = COSMO_BTN_STOP;
  else
    return -1; /* PROG / STOP_UP are never accepted over MQTT (grill Q6) */
  return 0;
}

int mqtt_parse_position(const char *p, size_t len, int *pos) {
  char buf[8];
  if (len == 0 || len >= sizeof(buf))
    return -1;
  memcpy(buf, p, len);
  buf[len] = '\0';
  char *end;
  long v = strtol(buf, &end, 10);
  if (*end != '\0' || v < 0 || v > 100)
    return -1;
  *pos = (int)v;
  return 0;
}
