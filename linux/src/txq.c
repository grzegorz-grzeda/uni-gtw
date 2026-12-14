/* Adapted from upstream main/radio.c:radio_do_tx (alufers/uni-gtw @ 69295ae).
 */
#include "txq.h"

#include <string.h>

void txq_init(txq_t *q) { memset(q, 0, sizeof(*q)); }

int txq_submit(txq_t *q, const cosmo_packet_t *pkt, uint64_t now_ms) {
  /* A newer command for the same channel replaces any pending one. */
  for (int i = 0; i < TXQ_MAX; i++)
    if (q->e[i].used && q->e[i].pkt.serial == pkt->serial)
      q->e[i].used = false;
  for (int i = 0; i < TXQ_MAX; i++) {
    if (!q->e[i].used) {
      q->e[i].used = true;
      q->e[i].pkt = *pkt;
      q->e[i].remaining = 1 + pkt->repeat;
      q->e[i].due_ms = now_ms;
      return 0;
    }
  }
  return -1;
}

bool txq_pop_due(txq_t *q, uint64_t now_ms, cosmo_packet_t *out) {
  txq_entry_t *best = NULL;
  for (int i = 0; i < TXQ_MAX; i++) {
    txq_entry_t *e = &q->e[i];
    if (e->used && e->due_ms <= now_ms && (!best || e->due_ms < best->due_ms))
      best = e;
  }
  if (!best)
    return false;
  *out = best->pkt;
  q->last_tx_ms = now_ms;
  if (--best->remaining <= 0)
    best->used = false;
  else
    best->due_ms = now_ms + TXQ_REPEAT_INTERVAL_MS;
  return true;
}

int64_t txq_next_due_in(const txq_t *q, uint64_t now_ms) {
  int64_t best = -1;
  for (int i = 0; i < TXQ_MAX; i++) {
    const txq_entry_t *e = &q->e[i];
    if (!e->used)
      continue;
    int64_t d = e->due_ms > now_ms ? (int64_t)(e->due_ms - now_ms) : 0;
    if (best < 0 || d < best)
      best = d;
  }
  return best;
}
