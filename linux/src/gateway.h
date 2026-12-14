/* The Gateway service: one thread, one epoll loop (grill Q2). */
#pragma once

#include "config.h"

/* Runs until SIGTERM/SIGINT. Returns the process exit code. */
int gateway_run(config_t *cfg, const char *version);
