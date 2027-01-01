#ifndef CIDER_STORE_H
#define CIDER_STORE_H
#include "cider_mem.h"
#include <stddef.h>
#include <stdint.h>
#define CIDER_STORE_MAX_FACTS 256u
#define CIDER_STORE_MAX_TX_OPS 512u
#define CIDER_OWNER_MAX 64u
typedef struct cider_store {
 int journal_fd; int poisoned; int tx_active;
 size_t tx_ops;
 uint64_t next_txid; uint64_t active_txid; char owner[CIDER_OWNER_MAX];
 size_t count; cider_fact_t facts[CIDER_STORE_MAX_FACTS];
 size_t snapshot_count; cider_fact_t snapshot[CIDER_STORE_MAX_FACTS];
} cider_store_t;
cider_status_t cider_store_open(cider_store_t *s, const char *path);
void cider_store_close(cider_store_t *s);
cider_status_t cider_store_begin(cider_store_t *s, const char *owner);
cider_status_t cider_store_write(cider_store_t *s, const char *owner, const cider_fact_t *fact);
cider_status_t cider_store_evict(cider_store_t *s, const char *owner, uint64_t fact_id);
cider_status_t cider_store_commit(cider_store_t *s, const char *owner);
cider_status_t cider_store_rollback(cider_store_t *s, const char *owner);
cider_status_t cider_store_read(cider_store_t *s, uint64_t fact_id, cider_fact_t *out);
cider_status_t cider_store_used_bytes(cider_store_t *s, uint64_t *out);
cider_status_t cider_store_invariants(cider_store_t *s);
#endif
