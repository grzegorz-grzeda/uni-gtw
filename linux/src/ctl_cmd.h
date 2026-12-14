/* Parsing of control-socket requests (pure). */
#pragma once

#include <stdint.h>

#include "cosmo/cosmo.h"

typedef enum { CTL_STATUS, CTL_SEND, CTL_PAIR } ctl_kind_t;

typedef struct {
  ctl_kind_t kind;
  char channel[64];
  cosmo_cmd_t cmd;
  uint8_t extra; /* position for SET_POSITION */
} ctl_cmd_t;

/* Grammar:
 *   status
 *   send <channel> up|down|stop|query|position <0-100>
 *   pair <channel> stop_up|prog
 * Returns 0, or -1 with a message in err. */
int ctl_cmd_parse(const char *line, ctl_cmd_t *out, char *err, int errlen);
