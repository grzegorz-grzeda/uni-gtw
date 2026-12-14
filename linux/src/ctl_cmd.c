#include "ctl_cmd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ctl_cmd_parse(const char *line, ctl_cmd_t *out, char *err, int errlen) {
  char verb[16] = "", ch[64] = "", action[16] = "", arg[16] = "", extra[8] = "";
  int n = sscanf(line, "%15s %63s %15s %15s %7s", verb, ch, action, arg, extra);
  memset(out, 0, sizeof(*out));
  if (n >= 1 && strcmp(verb, "status") == 0 && n == 1) {
    out->kind = CTL_STATUS;
    return 0;
  }
  if (n < 3 || n > 4) {
    snprintf(err, (size_t)errlen,
             "usage: send <channel> up|down|stop|query|"
             "position <0-100> | pair <channel> "
             "stop_up|prog | status");
    return -1;
  }
  snprintf(out->channel, sizeof(out->channel), "%s", ch);
  if (strcmp(verb, "send") == 0) {
    out->kind = CTL_SEND;
    if (n == 3 && strcmp(action, "up") == 0)
      out->cmd = COSMO_BTN_UP;
    else if (n == 3 && strcmp(action, "down") == 0)
      out->cmd = COSMO_BTN_DOWN;
    else if (n == 3 && strcmp(action, "stop") == 0)
      out->cmd = COSMO_BTN_STOP;
    else if (n == 3 && strcmp(action, "query") == 0)
      out->cmd = COSMO_BTN_REQUEST_POSITION;
    else if (n == 4 && strcmp(action, "position") == 0) {
      char *end;
      long v = strtol(arg, &end, 10);
      if (*end || v < 0 || v > 100) {
        snprintf(err, (size_t)errlen, "position must be 0..100");
        return -1;
      }
      out->cmd = COSMO_BTN_SET_POSITION;
      out->extra = (uint8_t)v;
    } else {
      snprintf(err, (size_t)errlen, "unknown send action '%s'", action);
      return -1;
    }
    return 0;
  }
  if (strcmp(verb, "pair") == 0 && n == 3) {
    out->kind = CTL_PAIR;
    if (strcmp(action, "stop_up") == 0)
      out->cmd = COSMO_BTN_STOP_UP;
    else if (strcmp(action, "prog") == 0)
      out->cmd = COSMO_BTN_PROG;
    else {
      snprintf(err, (size_t)errlen, "pair action must be stop_up or prog");
      return -1;
    }
    return 0;
  }
  snprintf(err, (size_t)errlen, "unknown command '%s'", verb);
  return -1;
}
