/* Control socket: CLI subcommands that need the radio (send, pair, status)
 * talk to the running daemon, which owns the radios. One request line, one
 * reply ("ok ..." or "error ..."), then the server closes. */
#pragma once

#include <stddef.h>

#define CTL_MAX_LINE 256

int ctl_listen(const char *path);
/* Client side: send `line`, write the reply to buf. Returns 0 if the reply
 * starts with "ok", 1 for "error", -1 if the daemon is unreachable. */
int ctl_request(const char *path, const char *line, char *buf, size_t n);
/* Server side helpers. */
int ctl_read_request(int fd, char *line, size_t n);
void ctl_reply(int fd, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
