#include "store.h"
#include <stdlib.h>
#include <string.h>

struct cider_mem { cider_store_t store; };

cider_status_t cider_open(const char *path,cider_mem_t **out) {
    if (!path || !out) return CIDER_EINVAL;
    *out=NULL;
    cider_mem_t *m=(cider_mem_t *)calloc(1,sizeof(*m));
    if (!m) return CIDER_ENOMEM;
    m->store.journal_fd=-1;
    cider_status_t rc=cider_store_open(&m->store,path);
    if (rc!=CIDER_OK) { free(m); return rc; }
    *out=m; return CIDER_OK;
}
void cider_close(cider_mem_t *m) {
    if (!m) return;
    cider_store_close(&m->store);
    free(m);
}
cider_status_t cider_begin(cider_mem_t *m,const char *owner) {
    return m ? cider_store_begin(&m->store,owner) : CIDER_EINVAL;
}
cider_status_t cider_write(cider_mem_t *m,const char *owner,const cider_fact_t *f) {
    return m ? cider_store_write(&m->store,owner,f) : CIDER_EINVAL;
}
cider_status_t cider_evict(cider_mem_t *m,const char *owner,uint64_t id) {
    return m ? cider_store_evict(&m->store,owner,id) : CIDER_EINVAL;
}
cider_status_t cider_commit(cider_mem_t *m,const char *owner) {
    return m ? cider_store_commit(&m->store,owner) : CIDER_EINVAL;
}
cider_status_t cider_rollback(cider_mem_t *m,const char *owner) {
    return m ? cider_store_rollback(&m->store,owner) : CIDER_EINVAL;
}
cider_status_t cider_read(cider_mem_t *m,uint64_t id,cider_fact_t *out) {
    return m ? cider_store_read(&m->store,id,out) : CIDER_EINVAL;
}
cider_status_t cider_used_bytes(cider_mem_t *m,uint64_t *out) {
    return m ? cider_store_used_bytes(&m->store,out) : CIDER_EINVAL;
}
cider_status_t cider_invariants(cider_mem_t *m) {
    return m ? cider_store_invariants(&m->store) : CIDER_EINVAL;
}
const char *cider_status_string(cider_status_t s) {
    switch (s) {
    case CIDER_OK: return "ok";
    case CIDER_EINVAL: return "invalid argument";
    case CIDER_ENOMEM: return "out of memory";
    case CIDER_ENOTFOUND: return "not found";
    case CIDER_EEXISTS: return "already exists";
    case CIDER_ESTATE: return "invalid state";
    case CIDER_EOWNER: return "transaction owner mismatch";
    case CIDER_ECAPACITY: return "capacity exhausted";
    case CIDER_EIO: return "I/O error";
    case CIDER_ECORRUPT: return "corrupt journal";
    case CIDER_EINDETERMINATE: return "commit outcome indeterminate; reopen required";
    case CIDER_EINVARIANT: return "store invariant violation";
    default: return "unknown status";
    }
}
