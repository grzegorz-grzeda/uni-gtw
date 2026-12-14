/* Durable gateway state (JSON, ADR-0003): rolling counters and last known
 * channel state. Format v1 is part of the SemVer contract. */
#pragma once

#include "channel.h"

#define STATE_VERSION 1

/* Load state into the store (matching channels by serial). Tries `path`, then
 * `path`.bak. Missing files are not an error (fresh start). Entries for
 * serials no longer configured are kept as orphans and written back. */
int state_load(const char *path, channel_store_t *s, char *err, size_t errlen);

/* Atomic save: write path.tmp, fsync, keep the old file as path.bak, rename
 * path.tmp to path, fsync the directory. */
int state_save(const char *path, const channel_store_t *s, char *err,
               size_t errlen);

/* Restore a backup file into `path`, adding `jump` to every counter
 * (grill Q5: counters may have advanced after the backup was taken). */
int state_restore(const char *backup, const char *path, unsigned jump,
                  char *err, size_t errlen);

/* Serialise to a newly allocated JSON string (for tests and backups). */
char *state_to_json(const channel_store_t *s);
int state_from_json(const char *json, channel_store_t *s, char *err,
                    size_t errlen);
