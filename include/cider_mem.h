#ifndef CIDER_MEM_H
#define CIDER_MEM_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CIDER_MEM_ABI_VERSION 1u
#define CIDER_MEM_CONTENT_MAX 1024u
#define CIDER_MEM_SESSION_MAX 64u
#define CIDER_MEM_CHANNEL_MAX 32u
#define CIDER_MEM_PARENT_MAX 64u
typedef struct cider_mem cider_mem_t;
typedef enum cider_status {
 CIDER_OK=0, CIDER_EINVAL=1, CIDER_ENOMEM=2, CIDER_ENOTFOUND=3,
 CIDER_EEXISTS=4, CIDER_ESTATE=5, CIDER_EOWNER=6, CIDER_ECAPACITY=7,
 CIDER_EIO=8, CIDER_ECORRUPT=9, CIDER_EINDETERMINATE=10, CIDER_EINVARIANT=11
} cider_status_t;
typedef struct cider_fact {
 uint32_t struct_size; uint32_t abi_version; uint64_t fact_id;
 uint8_t trust; uint8_t reserved[7]; uint64_t timestamp_ns;
 char session_id[CIDER_MEM_SESSION_MAX];
 char channel[CIDER_MEM_CHANNEL_MAX];
 char parent_ref[CIDER_MEM_PARENT_MAX];
 uint32_t content_len; uint8_t content[CIDER_MEM_CONTENT_MAX];
 uint8_t digest_sha256[32];
} cider_fact_t;

#if defined(__cplusplus)
static_assert(offsetof(cider_fact_t, fact_id)==8, "CiderMem ABI fact_id offset");
static_assert(offsetof(cider_fact_t, timestamp_ns)==24, "CiderMem ABI timestamp offset");
static_assert(offsetof(cider_fact_t, session_id)==32, "CiderMem ABI session offset");
static_assert(offsetof(cider_fact_t, channel)==96, "CiderMem ABI channel offset");
static_assert(offsetof(cider_fact_t, parent_ref)==128, "CiderMem ABI parent offset");
static_assert(offsetof(cider_fact_t, content_len)==192, "CiderMem ABI content length offset");
static_assert(offsetof(cider_fact_t, content)==196, "CiderMem ABI content offset");
static_assert(offsetof(cider_fact_t, digest_sha256)==1220, "CiderMem ABI digest offset");
static_assert(sizeof(cider_fact_t)==1256, "CiderMem ABI fact size");
#else
_Static_assert(offsetof(cider_fact_t, fact_id)==8, "CiderMem ABI fact_id offset");
_Static_assert(offsetof(cider_fact_t, timestamp_ns)==24, "CiderMem ABI timestamp offset");
_Static_assert(offsetof(cider_fact_t, session_id)==32, "CiderMem ABI session offset");
_Static_assert(offsetof(cider_fact_t, channel)==96, "CiderMem ABI channel offset");
_Static_assert(offsetof(cider_fact_t, parent_ref)==128, "CiderMem ABI parent offset");
_Static_assert(offsetof(cider_fact_t, content_len)==192, "CiderMem ABI content length offset");
_Static_assert(offsetof(cider_fact_t, content)==196, "CiderMem ABI content offset");
_Static_assert(offsetof(cider_fact_t, digest_sha256)==1220, "CiderMem ABI digest offset");
_Static_assert(sizeof(cider_fact_t)==1256, "CiderMem ABI fact size");
#endif
/* Open performs journal recovery before returning a usable handle. */
cider_status_t cider_open(const char *journal_path, cider_mem_t **out);
void cider_close(cider_mem_t *mem);
cider_status_t cider_begin(cider_mem_t *mem, const char *owner);
cider_status_t cider_write(cider_mem_t *mem, const char *owner, const cider_fact_t *fact);
cider_status_t cider_evict(cider_mem_t *mem, const char *owner, uint64_t fact_id);
cider_status_t cider_commit(cider_mem_t *mem, const char *owner);
cider_status_t cider_rollback(cider_mem_t *mem, const char *owner);
cider_status_t cider_read(cider_mem_t *mem, uint64_t fact_id, cider_fact_t *out);
cider_status_t cider_used_bytes(cider_mem_t *mem, uint64_t *out);
cider_status_t cider_invariants(cider_mem_t *mem);
const char *cider_status_string(cider_status_t status);
#ifdef __cplusplus
}
#endif
#endif
