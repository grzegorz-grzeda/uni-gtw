/* Gateway configuration (TOML, read-only, ADR-0003). Format v1 is part of
 * the SemVer contract. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cosmo/cosmo.h"

#define CONFIG_VERSION 1
#define CONFIG_MAX_RADIOS 2
#define CONFIG_MAX_CHANNELS 32
#define CONFIG_MAX_REMOTES 8
#define CONFIG_MAX_BRESSER_IDS 8

typedef enum { PROFILE_COSMO = 0, PROFILE_BRESSER = 1 } radio_profile_t;

typedef struct {
  char name[16];
  radio_profile_t profile;
  char spi_device[64];
  char gpiochip[64];
  unsigned gdo0_line;
  uint32_t spi_speed_hz;
  double freq_offset_khz;
} radio_cfg_t;

typedef struct {
  char host[128];
  int port;
  char user[64];
  char password_file[256];
  char password[128]; /* loaded from password_file, never from the TOML */
  char client_id[64];
  char topic_prefix[32];
  char discovery_prefix[32];
  int keepalive_s;
} mqtt_cfg_t;

typedef struct {
  char name[32];
  char mqtt_name[64];
  uint32_t serial;
  cosmo_proto_t proto;
  char device_class[16];
  uint32_t remotes[CONFIG_MAX_REMOTES];
  int n_remotes;
  int feedback_timeout_s;
  bool bidirectional_feedback;
} channel_cfg_t;

typedef struct {
  uint32_t ids[CONFIG_MAX_BRESSER_IDS]; /* 16-bit 7-in-1, 32-bit 6-in-1 */
  int n_ids;
  int expire_after_s;
} bresser_cfg_t;

typedef struct {
  int version;
  char state_file[256];
  char control_socket[256];
  char log_level[8];
  mqtt_cfg_t mqtt;
  radio_cfg_t radios[CONFIG_MAX_RADIOS];
  int n_radios;
  bresser_cfg_t bresser;
  int position_query_interval_s;
  channel_cfg_t channels[CONFIG_MAX_CHANNELS];
  int n_channels;
} config_t;

/* Parse a TOML document. Returns 0 on success, -1 with a message in err. */
int config_parse(const char *src, size_t len, config_t *out, char *err,
                 size_t errlen);
int config_load_file(const char *path, config_t *out, char *err, size_t errlen);
/* Read mqtt.password from mqtt.password_file (trailing newline stripped). */
int config_load_password(config_t *cfg, char *err, size_t errlen);

const radio_cfg_t *config_find_radio(const config_t *cfg,
                                     radio_profile_t profile);
/* Lowercase, non-alphanumeric to '_' (same rule as upstream). */
void config_derive_mqtt_name(const char *name, char *out, size_t out_size);
bool config_device_class_valid(const char *dc);
