#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tomlc17.h"

static int fail(char *err, size_t errlen, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
static int fail(char *err, size_t errlen, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, errlen, fmt, ap);
  va_end(ap);
  return -1;
}

static const char *const k_device_classes[] = {
    "awning", "blind", "curtain", "damper", "door", "garage",
    "gate",   "shade", "shutter", "window", NULL};

bool config_device_class_valid(const char *dc) {
  for (int i = 0; k_device_classes[i]; i++)
    if (strcmp(dc, k_device_classes[i]) == 0)
      return true;
  return false;
}

void config_derive_mqtt_name(const char *name, char *out, size_t out_size) {
  size_t i = 0;
  for (; name[i] && i + 1 < out_size; i++) {
    unsigned char c = (unsigned char)tolower((unsigned char)name[i]);
    out[i] = (char)((isalnum(c)) ? c : '_');
  }
  out[i] = '\0';
}

/* ── typed getters ───────────────────────────────────────────────────────── */

typedef struct {
  char *err;
  size_t errlen;
  const char *ctx;
} pctx_t;

static int get_str(pctx_t *p, toml_datum_t tab, const char *key, char *dst,
                   size_t dstlen, const char *def) {
  toml_datum_t d = toml_get(tab, key);
  if (d.type == TOML_UNKNOWN) {
    if (!def)
      return fail(p->err, p->errlen, "%s: missing key '%s'", p->ctx, key);
    snprintf(dst, dstlen, "%s", def);
    return 0;
  }
  if (d.type != TOML_STRING)
    return fail(p->err, p->errlen, "%s: '%s' must be a string", p->ctx, key);
  if ((size_t)d.u.str.len >= dstlen)
    return fail(p->err, p->errlen, "%s: '%s' is too long", p->ctx, key);
  memcpy(dst, d.u.str.ptr, (size_t)d.u.str.len + 1);
  return 0;
}

static int get_int(pctx_t *p, toml_datum_t tab, const char *key, int64_t *dst,
                   const int64_t *def, int64_t min, int64_t max) {
  toml_datum_t d = toml_get(tab, key);
  if (d.type == TOML_UNKNOWN) {
    if (!def)
      return fail(p->err, p->errlen, "%s: missing key '%s'", p->ctx, key);
    *dst = *def;
    return 0;
  }
  if (d.type != TOML_INT64)
    return fail(p->err, p->errlen, "%s: '%s' must be an integer", p->ctx, key);
  if (d.u.int64 < min || d.u.int64 > max)
    return fail(p->err, p->errlen, "%s: '%s' out of range [%lld, %lld]", p->ctx,
                key, (long long)min, (long long)max);
  *dst = d.u.int64;
  return 0;
}

static int get_double(pctx_t *p, toml_datum_t tab, const char *key, double *dst,
                      double def, double min, double max) {
  toml_datum_t d = toml_get(tab, key);
  if (d.type == TOML_UNKNOWN) {
    *dst = def;
    return 0;
  }
  if (d.type == TOML_INT64)
    *dst = (double)d.u.int64;
  else if (d.type == TOML_FP64)
    *dst = d.u.fp64;
  else
    return fail(p->err, p->errlen, "%s: '%s' must be a number", p->ctx, key);
  if (*dst < min || *dst > max)
    return fail(p->err, p->errlen, "%s: '%s' out of range", p->ctx, key);
  return 0;
}

static int get_bool(pctx_t *p, toml_datum_t tab, const char *key, bool *dst,
                    bool def) {
  toml_datum_t d = toml_get(tab, key);
  if (d.type == TOML_UNKNOWN) {
    *dst = def;
    return 0;
  }
  if (d.type != TOML_BOOLEAN)
    return fail(p->err, p->errlen, "%s: '%s' must be true or false", p->ctx,
                key);
  *dst = d.u.boolean;
  return 0;
}

/* ── sections ────────────────────────────────────────────────────────────── */

static int parse_mqtt(pctx_t *p, toml_datum_t root, mqtt_cfg_t *m) {
  toml_datum_t t = toml_get(root, "mqtt");
  if (t.type != TOML_TABLE)
    return fail(p->err, p->errlen, "missing [mqtt] table");
  p->ctx = "[mqtt]";
  int64_t v;
  const int64_t def_port = 1883, def_ka = 30;
  if (get_str(p, t, "host", m->host, sizeof(m->host), NULL) ||
      get_int(p, t, "port", &v, &def_port, 1, 65535))
    return -1;
  m->port = (int)v;
  if (get_str(p, t, "user", m->user, sizeof(m->user), "") ||
      get_str(p, t, "password_file", m->password_file, sizeof(m->password_file),
              "") ||
      get_str(p, t, "client_id", m->client_id, sizeof(m->client_id),
              "unigtw") ||
      get_str(p, t, "topic_prefix", m->topic_prefix, sizeof(m->topic_prefix),
              "unigtw") ||
      get_str(p, t, "discovery_prefix", m->discovery_prefix,
              sizeof(m->discovery_prefix), "homeassistant") ||
      get_int(p, t, "keepalive_s", &v, &def_ka, 5, 3600))
    return -1;
  m->keepalive_s = (int)v;
  if (toml_get(t, "password").type != TOML_UNKNOWN)
    return fail(p->err, p->errlen,
                "[mqtt]: put the password in password_file, not in the config");
  return 0;
}

static int parse_radios(pctx_t *p, toml_datum_t root, config_t *c) {
  toml_datum_t arr = toml_get(root, "radio");
  if (arr.type == TOML_UNKNOWN)
    return fail(p->err, p->errlen, "missing [[radio]] entries");
  if (arr.type != TOML_ARRAY)
    return fail(p->err, p->errlen, "'radio' must be an array of tables");
  if (arr.u.arr.size > CONFIG_MAX_RADIOS)
    return fail(p->err, p->errlen, "at most %d [[radio]] entries",
                CONFIG_MAX_RADIOS);
  for (int i = 0; i < arr.u.arr.size; i++) {
    toml_datum_t t = arr.u.arr.elem[i];
    radio_cfg_t *r = &c->radios[i];
    char prof[16];
    int64_t v;
    const int64_t def_speed = 1000000;
    p->ctx = "[[radio]]";
    if (get_str(p, t, "profile", prof, sizeof(prof), NULL))
      return -1;
    if (strcmp(prof, "cosmo") == 0)
      r->profile = PROFILE_COSMO;
    else if (strcmp(prof, "bresser") == 0)
      r->profile = PROFILE_BRESSER;
    else
      return fail(p->err, p->errlen,
                  "[[radio]]: unknown profile '%s' (cosmo, bresser)", prof);
    for (int j = 0; j < i; j++)
      if (c->radios[j].profile == r->profile)
        return fail(p->err, p->errlen, "[[radio]]: profile '%s' used twice",
                    prof);
    if (get_str(p, t, "name", r->name, sizeof(r->name), prof) ||
        get_str(p, t, "spi_device", r->spi_device, sizeof(r->spi_device),
                NULL) ||
        get_str(p, t, "gpiochip", r->gpiochip, sizeof(r->gpiochip),
                "/dev/gpiochip0") ||
        get_int(p, t, "gdo0_line", &v, NULL, 0, 511))
      return -1;
    r->gdo0_line = (unsigned)v;
    if (get_int(p, t, "spi_speed_hz", &v, &def_speed, 10000, 6500000))
      return -1;
    r->spi_speed_hz = (uint32_t)v;
    if (get_double(p, t, "freq_offset_khz", &r->freq_offset_khz, 0.0, -200.0,
                   200.0))
      return -1;
  }
  c->n_radios = arr.u.arr.size;
  return 0;
}

static int parse_bresser(pctx_t *p, toml_datum_t root, bresser_cfg_t *b) {
  toml_datum_t t = toml_get(root, "bresser");
  b->n_ids = 0;
  b->expire_after_s = 300;
  if (t.type == TOML_UNKNOWN)
    return 0;
  p->ctx = "[bresser]";
  if (t.type != TOML_TABLE)
    return fail(p->err, p->errlen, "'bresser' must be a table");
  toml_datum_t ids = toml_get(t, "ids");
  if (ids.type != TOML_UNKNOWN) {
    if (ids.type != TOML_ARRAY || ids.u.arr.size > CONFIG_MAX_BRESSER_IDS)
      return fail(p->err, p->errlen,
                  "[bresser]: ids must be an array of up to %d integers",
                  CONFIG_MAX_BRESSER_IDS);
    for (int i = 0; i < ids.u.arr.size; i++) {
      toml_datum_t e = ids.u.arr.elem[i];
      if (e.type != TOML_INT64 || e.u.int64 < 0 || e.u.int64 > 0xFFFFFFFFLL)
        return fail(p->err, p->errlen, "[bresser]: ids must be 0..0xFFFFFFFF");
      b->ids[b->n_ids++] = (uint32_t)e.u.int64;
    }
  }
  int64_t v;
  const int64_t def = 300;
  if (get_int(p, t, "expire_after_s", &v, &def, 30, 86400))
    return -1;
  b->expire_after_s = (int)v;
  return 0;
}

static int parse_channels(pctx_t *p, toml_datum_t root, config_t *c) {
  toml_datum_t arr = toml_get(root, "channel");
  c->n_channels = 0;
  if (arr.type == TOML_UNKNOWN)
    return 0;
  if (arr.type != TOML_ARRAY)
    return fail(p->err, p->errlen, "'channel' must be an array of tables");
  if (arr.u.arr.size > CONFIG_MAX_CHANNELS)
    return fail(p->err, p->errlen, "at most %d [[channel]] entries",
                CONFIG_MAX_CHANNELS);
  for (int i = 0; i < arr.u.arr.size; i++) {
    toml_datum_t t = arr.u.arr.elem[i];
    channel_cfg_t *ch = &c->channels[i];
    int64_t v;
    char proto[8];
    const int64_t def_to = 120;
    p->ctx = "[[channel]]";
    if (get_str(p, t, "name", ch->name, sizeof(ch->name), NULL) ||
        get_int(p, t, "serial", &v, NULL, 1, 0xFFFFFFFFLL))
      return -1;
    ch->serial = (uint32_t)v;
    if (ch->serial & 0x1Fu)
      return fail(p->err, p->errlen,
                  "[[channel]] '%s': serial 0x%08X has low 5 bits set (not "
                  "transmitted; use a multiple of 0x20)",
                  ch->name, (unsigned)ch->serial);
    if (get_str(p, t, "proto", proto, sizeof(proto), "2way"))
      return -1;
    if (strcmp(proto, "2way") == 0)
      ch->proto = PROTO_COSMO_2WAY;
    else if (strcmp(proto, "1way") == 0)
      ch->proto = PROTO_COSMO_1WAY;
    else
      return fail(p->err, p->errlen,
                  "[[channel]] '%s': proto must be 1way or 2way", ch->name);
    if (get_str(p, t, "device_class", ch->device_class,
                sizeof(ch->device_class), "shutter"))
      return -1;
    if (!config_device_class_valid(ch->device_class))
      return fail(p->err, p->errlen,
                  "[[channel]] '%s': unknown device_class '%s'", ch->name,
                  ch->device_class);
    char derived[64];
    config_derive_mqtt_name(ch->name, derived, sizeof(derived));
    if (get_str(p, t, "mqtt_name", ch->mqtt_name, sizeof(ch->mqtt_name),
                derived) ||
        get_int(p, t, "feedback_timeout_s", &v, &def_to, 5, 3600))
      return -1;
    ch->feedback_timeout_s = (int)v;
    if (get_bool(p, t, "bidirectional_feedback", &ch->bidirectional_feedback,
                 ch->proto == PROTO_COSMO_2WAY))
      return -1;
    ch->n_remotes = 0;
    toml_datum_t rem = toml_get(t, "external_remotes");
    if (rem.type != TOML_UNKNOWN) {
      if (rem.type != TOML_ARRAY || rem.u.arr.size > CONFIG_MAX_REMOTES)
        return fail(p->err, p->errlen,
                    "[[channel]] '%s': external_remotes must be an array of up "
                    "to %d serials",
                    ch->name, CONFIG_MAX_REMOTES);
      for (int j = 0; j < rem.u.arr.size; j++) {
        toml_datum_t e = rem.u.arr.elem[j];
        if (e.type != TOML_INT64 || e.u.int64 <= 0 || e.u.int64 > 0xFFFFFFFFLL)
          return fail(p->err, p->errlen,
                      "[[channel]] '%s': bad external remote serial", ch->name);
        ch->remotes[ch->n_remotes++] = (uint32_t)e.u.int64;
      }
    }
    for (int j = 0; j < i; j++) {
      if (c->channels[j].serial == ch->serial)
        return fail(p->err, p->errlen, "[[channel]]: serial 0x%08X used twice",
                    (unsigned)ch->serial);
      if (strcmp(c->channels[j].mqtt_name, ch->mqtt_name) == 0)
        return fail(p->err, p->errlen, "[[channel]]: mqtt_name '%s' used twice",
                    ch->mqtt_name);
    }
  }
  c->n_channels = arr.u.arr.size;
  return 0;
}

int config_parse(const char *src, size_t len, config_t *out, char *err,
                 size_t errlen) {
  memset(out, 0, sizeof(*out));
  toml_result_t res = toml_parse(src, (int)len);
  if (!res.ok) {
    fail(err, errlen, "TOML: %s", res.errmsg);
    toml_free(res);
    return -1;
  }
  toml_datum_t root = res.toptab;
  pctx_t p = {err, errlen, "top level"};
  int64_t v;
  const int64_t def_pq = 60;
  int rc = -1;
  if (get_int(&p, root, "version", &v, NULL, 1, 1000))
    goto out;
  if (v != CONFIG_VERSION) {
    fail(err, errlen, "unsupported config version %lld (expected %d)",
         (long long)v, CONFIG_VERSION);
    goto out;
  }
  out->version = (int)v;
  if (get_str(&p, root, "state_file", out->state_file, sizeof(out->state_file),
              "/var/lib/unigtw/state.json") ||
      get_str(&p, root, "control_socket", out->control_socket,
              sizeof(out->control_socket), "/var/lib/unigtw/control.sock") ||
      get_str(&p, root, "log_level", out->log_level, sizeof(out->log_level),
              "info"))
    goto out;
  if (strcmp(out->log_level, "debug") && strcmp(out->log_level, "info") &&
      strcmp(out->log_level, "warn") && strcmp(out->log_level, "error")) {
    fail(err, errlen, "log_level must be debug, info, warn or error");
    goto out;
  }
  if (parse_mqtt(&p, root, &out->mqtt) || parse_radios(&p, root, out) ||
      parse_bresser(&p, root, &out->bresser) || parse_channels(&p, root, out))
    goto out;
  toml_datum_t cosmo = toml_get(root, "cosmo");
  p.ctx = "[cosmo]";
  if (cosmo.type == TOML_TABLE) {
    if (get_int(&p, cosmo, "position_query_interval_s", &v, &def_pq, 0, 86400))
      goto out;
    out->position_query_interval_s = (int)v;
  } else {
    out->position_query_interval_s = (int)def_pq;
  }
  if (out->n_channels > 0 && !config_find_radio(out, PROFILE_COSMO)) {
    fail(err, errlen,
         "[[channel]] entries need a [[radio]] with profile cosmo");
    goto out;
  }
  rc = 0;
out:
  toml_free(res);
  return rc;
}

static char *read_file(const char *path, size_t *len, char *err,
                       size_t errlen) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    fail(err, errlen, "%s: %s", path, strerror(errno));
    return NULL;
  }
  char *buf = NULL;
  size_t cap = 0, n = 0;
  for (;;) {
    if (n + 4096 + 1 > cap) {
      cap = cap ? cap * 2 : 8192;
      if (cap > 1 << 20) {
        fail(err, errlen, "%s: file too large", path);
        free(buf);
        fclose(f);
        return NULL;
      }
      char *nb = realloc(buf, cap);
      if (!nb) {
        free(buf);
        fclose(f);
        fail(err, errlen, "out of memory");
        return NULL;
      }
      buf = nb;
    }
    size_t r = fread(buf + n, 1, cap - n - 1, f);
    n += r;
    if (r == 0)
      break;
  }
  fclose(f);
  buf[n] = '\0';
  *len = n;
  return buf;
}

int config_load_file(const char *path, config_t *out, char *err,
                     size_t errlen) {
  size_t len;
  char *buf = read_file(path, &len, err, errlen);
  if (!buf)
    return -1;
  int rc = config_parse(buf, len, out, err, errlen);
  free(buf);
  return rc;
}

int config_load_password(config_t *cfg, char *err, size_t errlen) {
  cfg->mqtt.password[0] = '\0';
  if (!cfg->mqtt.password_file[0])
    return 0;
  size_t len;
  char *buf = read_file(cfg->mqtt.password_file, &len, err, errlen);
  if (!buf)
    return -1;
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
    buf[--len] = '\0';
  if (len >= sizeof(cfg->mqtt.password)) {
    free(buf);
    return fail(err, errlen, "password in %s is too long",
                cfg->mqtt.password_file);
  }
  memcpy(cfg->mqtt.password, buf, len + 1);
  free(buf);
  return 0;
}

const radio_cfg_t *config_find_radio(const config_t *cfg,
                                     radio_profile_t profile) {
  for (int i = 0; i < cfg->n_radios; i++)
    if (cfg->radios[i].profile == profile)
      return &cfg->radios[i];
  return NULL;
}
