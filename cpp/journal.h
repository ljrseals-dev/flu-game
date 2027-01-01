#ifndef CIDER_JOURNAL_H
#define CIDER_JOURNAL_H
#include "store.h"
#include <stdint.h>
typedef enum cider_journal_op {
 CIDER_J_BEGIN=1, CIDER_J_CREATE=2, CIDER_J_REPLACE=3,
 CIDER_J_EVICT=4, CIDER_J_COMMIT=5, CIDER_J_ROLLBACK=6
} cider_journal_op_t;
cider_status_t cider_journal_append(cider_store_t *s, cider_journal_op_t op,
 uint64_t txid, const void *payload, uint32_t payload_len, int durable);
cider_status_t cider_journal_recover(cider_store_t *s);
#endif
