#include "state.h"

#include <cjson/cJSON.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fail(char *err, size_t errlen, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
static int fail(char *err, size_t errlen, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, errlen, fmt, ap);
  va_end(ap);
  return -1;
}

char *state_to_json(const channel_store_t *s) {
  cJSON *root = cJSON_CreateObject();
  cJSON_AddNumberToObject(root, "version", STATE_VERSION);
  cJSON *arr = cJSON_AddArrayToObject(root, "channels");
  for (int i = 0; i < s->n; i++) {
    const channel_t *ch = &s->ch[i];
    cJSON *o = cJSON_CreateObject();
    char serial[16];
    snprintf(serial, sizeof(serial), "0x%08X", (unsigned)ch->cfg->serial);
    cJSON_AddStringToObject(o, "serial", serial);
    cJSON_AddStringToObject(o, "mqtt_name", ch->cfg->mqtt_name);
    cJSON_AddNumberToObject(o, "counter", ch->counter);
    cJSON_AddStringToObject(o, "state", ch_state_name(ch->state));
    if (ch->has_position)
      cJSON_AddNumberToObject(o, "position", ch->position);
    cJSON_AddNumberToObject(o, "last_seen", (double)ch->last_seen);
    cJSON_AddNumberToObject(o, "last_command", (double)ch->last_command);
    cJSON_AddItemToArray(arr, o);
  }
  for (int i = 0; i < s->n_orphans; i++) {
    cJSON *o = cJSON_CreateObject();
    char serial[16];
    snprintf(serial, sizeof(serial), "0x%08X", (unsigned)s->orphans[i].serial);
    cJSON_AddStringToObject(o, "serial", serial);
    cJSON_AddNumberToObject(o, "counter", s->orphans[i].counter);
    cJSON_AddBoolToObject(o, "orphan", 1);
    cJSON_AddItemToArray(arr, o);
  }
  char *out = cJSON_Print(root);
  cJSON_Delete(root);
  return out;
}

static int apply_json(const char *json, channel_store_t *s, char *err,
                      size_t errlen);

/* All-or-nothing: a file that fails half-way leaves the store untouched. */
int state_from_json(const char *json, channel_store_t *s, char *err,
                    size_t errlen) {
  static channel_store_t tmp;
  tmp = *s;
  tmp.n_orphans = 0;
  if (apply_json(json, &tmp, err, errlen))
    return -1;
  *s = tmp;
  return 0;
}

static int apply_json(const char *json, channel_store_t *s, char *err,
                      size_t errlen) {
  cJSON *root = cJSON_Parse(json);
  if (!root)
    return fail(err, errlen, "state: invalid JSON");
  int rc = -1;
  cJSON *ver = cJSON_GetObjectItemCaseSensitive(root, "version");
  cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "channels");
  if (!cJSON_IsNumber(ver) || ver->valueint != STATE_VERSION) {
    fail(err, errlen, "state: unsupported version");
    goto out;
  }
  if (!cJSON_IsArray(arr)) {
    fail(err, errlen, "state: 'channels' missing");
    goto out;
  }
  cJSON *o;
  cJSON_ArrayForEach(o, arr) {
    cJSON *ser = cJSON_GetObjectItemCaseSensitive(o, "serial");
    cJSON *cnt = cJSON_GetObjectItemCaseSensitive(o, "counter");
    if (!cJSON_IsString(ser) || !cJSON_IsNumber(cnt) || cnt->valuedouble < 0 ||
        cnt->valuedouble > 65535) {
      fail(err, errlen, "state: bad channel entry");
      goto out;
    }
    uint32_t serial = (uint32_t)strtoul(ser->valuestring, NULL, 0);
    channel_t *ch = channel_by_serial(s, serial);
    if (!ch) {
      /* not configured (any more): keep its counter */
      if (s->n_orphans < CONFIG_MAX_CHANNELS) {
        s->orphans[s->n_orphans].serial = serial;
        s->orphans[s->n_orphans].counter = (uint16_t)cnt->valuedouble;
        s->n_orphans++;
      }
      continue;
    }
    ch->counter = (uint16_t)cnt->valuedouble;
    cJSON *st = cJSON_GetObjectItemCaseSensitive(o, "state");
    if (cJSON_IsString(st))
      ch_state_parse(st->valuestring, &ch->state);
    cJSON *pos = cJSON_GetObjectItemCaseSensitive(o, "position");
    if (cJSON_IsNumber(pos)) {
      ch->position = pos->valueint;
      ch->has_position = true;
    }
    cJSON *ls = cJSON_GetObjectItemCaseSensitive(o, "last_seen");
    if (cJSON_IsNumber(ls))
      ch->last_seen = (time_t)ls->valuedouble;
    cJSON *lc = cJSON_GetObjectItemCaseSensitive(o, "last_command");
    if (cJSON_IsNumber(lc))
      ch->last_command = (time_t)lc->valuedouble;
    cJSON *mn = cJSON_GetObjectItemCaseSensitive(o, "mqtt_name");
    if (cJSON_IsString(mn))
      snprintf(ch->prev_mqtt_name, sizeof(ch->prev_mqtt_name), "%s",
               mn->valuestring);
    ch->state_type = CH_STATE_TYPE_REPORTED;
  }
  rc = 0;
out:
  cJSON_Delete(root);
  return rc;
}

static char *slurp(const char *path, int *errno_out) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    *errno_out = errno;
    return NULL;
  }
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0 || n > (1 << 20)) {
    fclose(f);
    *errno_out = EFBIG;
    return NULL;
  }
  char *buf = malloc((size_t)n + 1);
  if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
    free(buf);
    fclose(f);
    *errno_out = EIO;
    return NULL;
  }
  buf[n] = '\0';
  fclose(f);
  return buf;
}

static int load_one(const char *path, channel_store_t *s, char *err,
                    size_t errlen, bool *missing) {
  int e = 0;
  char *buf = slurp(path, &e);
  *missing = false;
  if (!buf) {
    if (e == ENOENT) {
      *missing = true;
      return -1;
    }
    return fail(err, errlen, "%s: %s", path, strerror(e));
  }
  int rc = state_from_json(buf, s, err, errlen);
  free(buf);
  return rc;
}

int state_load(const char *path, channel_store_t *s, char *err, size_t errlen) {
  bool missing;
  if (load_one(path, s, err, errlen, &missing) == 0)
    return 0;
  bool main_missing = missing;
  char bak[512];
  snprintf(bak, sizeof(bak), "%s.bak", path);
  char err2[256];
  bool bak_missing;
  if (load_one(bak, s, err2, sizeof(err2), &bak_missing) == 0)
    return 0;
  if (main_missing && bak_missing)
    return 0; /* fresh start */
  return -1;  /* err holds the main file's problem */
}

static int write_all(int fd, const char *buf, size_t len) {
  while (len) {
    ssize_t w = write(fd, buf, len);
    if (w < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    buf += w;
    len -= (size_t)w;
  }
  return 0;
}

static int fsync_dir(const char *path) {
  char tmp[512];
  snprintf(tmp, sizeof(tmp), "%s", path);
  int fd = open(dirname(tmp), O_RDONLY | O_DIRECTORY);
  if (fd < 0)
    return -1;
  int rc = fsync(fd);
  close(fd);
  return rc;
}

static int save_json(const char *path, const char *json, char *err,
                     size_t errlen) {
  char tmp[512], bak[512];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  snprintf(bak, sizeof(bak), "%s.bak", path);
  int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
  if (fd < 0)
    return fail(err, errlen, "%s: %s", tmp, strerror(errno));
  if (write_all(fd, json, strlen(json)) || fsync(fd)) {
    int e = errno;
    close(fd);
    unlink(tmp);
    return fail(err, errlen, "%s: %s", tmp, strerror(e));
  }
  close(fd);
  /* Keep the previous good copy; a missing original is fine. */
  if (link(path, bak) != 0 && errno == EEXIST) {
    unlink(bak);
    if (link(path, bak) != 0 && errno != ENOENT)
      return fail(err, errlen, "%s: %s", bak, strerror(errno));
  }
  if (rename(tmp, path) != 0)
    return fail(err, errlen, "%s: %s", path, strerror(errno));
  if (fsync_dir(path) != 0)
    return fail(err, errlen, "fsync dir of %s: %s", path, strerror(errno));
  return 0;
}

int state_save(const char *path, const channel_store_t *s, char *err,
               size_t errlen) {
  char *json = state_to_json(s);
  if (!json)
    return fail(err, errlen, "state: out of memory");
  int rc = save_json(path, json, err, errlen);
  cJSON_free(json);
  return rc;
}

int state_restore(const char *backup, const char *path, unsigned jump,
                  char *err, size_t errlen) {
  int e = 0;
  char *buf = slurp(backup, &e);
  if (!buf)
    return fail(err, errlen, "%s: %s", backup, strerror(e));
  cJSON *root = cJSON_Parse(buf);
  free(buf);
  if (!root)
    return fail(err, errlen, "%s: invalid JSON", backup);
  cJSON *ver = cJSON_GetObjectItemCaseSensitive(root, "version");
  cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "channels");
  if (!cJSON_IsNumber(ver) || ver->valueint != STATE_VERSION ||
      !cJSON_IsArray(arr)) {
    cJSON_Delete(root);
    return fail(err, errlen, "%s: not a v%d state file", backup, STATE_VERSION);
  }
  cJSON *o;
  cJSON_ArrayForEach(o, arr) {
    cJSON *cnt = cJSON_GetObjectItemCaseSensitive(o, "counter");
    if (cJSON_IsNumber(cnt)) {
      unsigned v = ((unsigned)cnt->valuedouble + jump) & 0xFFFFu;
      cJSON_SetNumberValue(cnt, v);
    }
  }
  char *json = cJSON_Print(root);
  cJSON_Delete(root);
  int rc = save_json(path, json, err, errlen);
  cJSON_free(json);
  return rc;
}
