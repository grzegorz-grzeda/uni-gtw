/* COSMO transmit scheduler: 1 + repeat transmissions, 400 ms apart; a newer
 * command for the same serial cancels pending repeats. Behaviour adapted from
 * upstream main/radio.c:radio_do_tx (alufers/uni-gtw @ 69295ae). Pure. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cosmo/cosmo.h"

#define TXQ_MAX 16
#define TXQ_REPEAT_INTERVAL_MS 400

typedef struct {
  cosmo_packet_t pkt;
  int remaining;   /* transmissions left */
  uint64_t due_ms; /* monotonic time of the next transmission */
  bool used;
} txq_entry_t;

typedef struct {
  txq_entry_t e[TXQ_MAX];
  uint64_t last_tx_ms;
} txq_t;

void txq_init(txq_t *q);
/* Queue a command. Returns 0, or -1 if the queue is full. */
int txq_submit(txq_t *q, const cosmo_packet_t *pkt, uint64_t now_ms);
/* If something is due at now_ms, copy it to *out, account for it and return
 * true. Earliest-due first. */
bool txq_pop_due(txq_t *q, uint64_t now_ms, cosmo_packet_t *out);
/* Milliseconds until the next due transmission, or -1 if idle. */
int64_t txq_next_due_in(const txq_t *q, uint64_t now_ms);
