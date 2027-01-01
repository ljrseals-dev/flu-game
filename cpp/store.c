#include "store.h"
#include "journal.h"
#include "sha256.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/file.h>

static int bounded_string(const char *s, size_t cap) {
    size_t n;
    if (!s) return 0;
    n=strnlen(s,cap);
    return n>0 && n<cap;
}
static int fact_valid(const cider_fact_t *f) {
    return f && f->struct_size==sizeof(*f) &&
        f->abi_version==CIDER_MEM_ABI_VERSION && f->fact_id!=0 &&
        f->trust<=4 && f->content_len<=CIDER_MEM_CONTENT_MAX &&
        bounded_string(f->session_id,sizeof(f->session_id)) &&
        bounded_string(f->channel,sizeof(f->channel)) &&
        memchr(f->parent_ref,'\0',sizeof(f->parent_ref))!=NULL;
}
static int find_fact(cider_store_t *s, uint64_t id) {
    for (size_t i=0;i<s->count;i++) if (s->facts[i].fact_id==id) return (int)i;
    return -1;
}
static cider_status_t check_owner(cider_store_t *s, const char *owner) {
    if (!s || s->poisoned) return CIDER_ESTATE;
    if (!s->tx_active) return CIDER_ESTATE;
    if (!bounded_string(owner,CIDER_OWNER_MAX)) return CIDER_EINVAL;
    return strcmp(s->owner,owner)==0 ? CIDER_OK : CIDER_EOWNER;
}
static int sync_parent_directory(const char *path) {
    char directory[4096];
    size_t n=strlen(path);
    if (n==0 || n>=sizeof(directory)) return -1;
    memcpy(directory,path,n+1);
    char *slash=strrchr(directory,'/');
    if (!slash) {
        memcpy(directory,".",2);
    } else if (slash==directory) {
        slash[1]='\0';
    } else {
        *slash='\0';
    }
    int dfd=open(directory,O_RDONLY);
    if (dfd<0) return -1;
    int rc=fsync(dfd);
    close(dfd);
    return rc;
}
cider_status_t cider_store_open(cider_store_t *s, const char *path) {
    if (!s || !path || !path[0]) return CIDER_EINVAL;
    struct stat before;
    int existed=(stat(path,&before)==0);
    if (!existed && errno!=ENOENT) return CIDER_EIO;
    memset(s,0,sizeof(*s)); s->journal_fd=-1;
    int fd=open(path,O_RDWR|O_CREAT|O_APPEND,0600);
    if (fd<0) return CIDER_EIO;
    if (flock(fd,LOCK_EX|LOCK_NB)<0) { close(fd); return CIDER_ESTATE; }
    s->journal_fd=fd;
    if (!existed && sync_parent_directory(path)<0) {
        close(fd); s->journal_fd=-1; return CIDER_EIO;
    }
    cider_status_t rc=cider_journal_recover(s);
    if (rc!=CIDER_OK) { close(fd); s->journal_fd=-1; return rc; }
    rc=cider_store_invariants(s);
    if (rc!=CIDER_OK) { close(fd); s->journal_fd=-1; return rc; }
    return CIDER_OK;
}
void cider_store_close(cider_store_t *s) {
    if (!s) return;
    if (s->journal_fd>=0) close(s->journal_fd);
    s->journal_fd=-1;
}
cider_status_t cider_store_begin(cider_store_t *s, const char *owner) {
    if (!s || s->poisoned) return CIDER_ESTATE;
    if (s->tx_active) return CIDER_ESTATE;
    if (!bounded_string(owner,CIDER_OWNER_MAX)) return CIDER_EINVAL;
    if (s->next_txid==0 || s->next_txid==UINT64_MAX) return CIDER_ECAPACITY;
    uint64_t txid=s->next_txid;
    cider_status_t rc=cider_journal_append(s,CIDER_J_BEGIN,txid,NULL,0,1);
    if (rc!=CIDER_OK) return rc;
    s->active_txid=txid; s->next_txid=txid+1; s->tx_ops=0;
    s->snapshot_count=s->count;
    memcpy(s->snapshot,s->facts,s->count*sizeof(s->facts[0]));
    memcpy(s->owner,owner,strlen(owner)+1);
    s->tx_active=1;
    return CIDER_OK;
}
cider_status_t cider_store_write(cider_store_t *s, const char *owner,
                                 const cider_fact_t *fact) {
    cider_status_t rc=check_owner(s,owner);
    if (rc!=CIDER_OK) return rc;
    if (!fact_valid(fact)) return CIDER_EINVAL;
    if (s->tx_ops>=CIDER_STORE_MAX_TX_OPS) return CIDER_ECAPACITY;
    int at=find_fact(s,fact->fact_id);
    if (at<0 && s->count>=CIDER_STORE_MAX_FACTS) return CIDER_ECAPACITY;
    uint8_t wire[1244];
    /* Encode the version-1 journal fact payload explicitly; never dump a C struct. */
    size_t o=0;
    #define PUT64(v) do { uint64_t x_=(v); for(unsigned j_=0;j_<8;j_++) wire[o++]=(uint8_t)(x_>>(8u*j_)); } while(0)
    #define PUT32(v) do { uint32_t x_=(v); for(unsigned j_=0;j_<4;j_++) wire[o++]=(uint8_t)(x_>>(8u*j_)); } while(0)
    PUT64(fact->fact_id); wire[o++]=fact->trust;
    memcpy(wire+o,fact->reserved,7); o+=7; PUT64(fact->timestamp_ns);
    memcpy(wire+o,fact->session_id,sizeof(fact->session_id)); o+=sizeof(fact->session_id);
    memcpy(wire+o,fact->channel,sizeof(fact->channel)); o+=sizeof(fact->channel);
    memcpy(wire+o,fact->parent_ref,sizeof(fact->parent_ref)); o+=sizeof(fact->parent_ref);
    PUT32(fact->content_len);
    memcpy(wire+o,fact->content,sizeof(fact->content)); o+=sizeof(fact->content);
    cider_sha256(wire,o,wire+o);
    o+=sizeof(fact->digest_sha256);
    #undef PUT64
    #undef PUT32
    if (o!=sizeof(wire)) return CIDER_EINVARIANT;
    rc=cider_journal_append(s,at<0?CIDER_J_CREATE:CIDER_J_REPLACE,
                            s->active_txid,wire,(uint32_t)o,0);
    if (rc!=CIDER_OK) return rc;
    cider_fact_t normalized=*fact;
    memcpy(normalized.digest_sha256,wire+o-sizeof(normalized.digest_sha256),
           sizeof(normalized.digest_sha256));
    if (at<0) s->facts[s->count++]=normalized;
    else s->facts[(size_t)at]=normalized;
    s->tx_ops++;
    return CIDER_OK;
}
cider_status_t cider_store_evict(cider_store_t *s, const char *owner,
                                 uint64_t fact_id) {
    cider_status_t rc=check_owner(s,owner);
    if (rc!=CIDER_OK) return rc;
    if (s->tx_ops>=CIDER_STORE_MAX_TX_OPS) return CIDER_ECAPACITY;
    int at=find_fact(s,fact_id);
    if (at<0) return CIDER_ENOTFOUND;
    uint8_t payload[8];
    for (unsigned i=0;i<8;i++) payload[i]=(uint8_t)(fact_id>>(8u*i));
    rc=cider_journal_append(s,CIDER_J_EVICT,s->active_txid,payload,8,0);
    if (rc!=CIDER_OK) return rc;
    memmove(&s->facts[(size_t)at],&s->facts[(size_t)at+1],
            (s->count-(size_t)at-1)*sizeof(s->facts[0]));
    s->count--; memset(&s->facts[s->count],0,sizeof(s->facts[0]));
    s->tx_ops++;
    return CIDER_OK;
}
cider_status_t cider_store_commit(cider_store_t *s, const char *owner) {
    cider_status_t rc=check_owner(s,owner);
    if (rc!=CIDER_OK) return rc;
    rc=cider_store_invariants(s);
    if (rc!=CIDER_OK) return rc;
    rc=cider_journal_append(s,CIDER_J_COMMIT,s->active_txid,NULL,0,1);
    if (rc!=CIDER_OK) return rc; /* Commit outcome may be indeterminate; never auto-rollback. */
    s->tx_active=0; s->active_txid=0; s->snapshot_count=0; s->tx_ops=0;
    memset(s->owner,0,sizeof(s->owner));
    return CIDER_OK;
}
cider_status_t cider_store_rollback(cider_store_t *s, const char *owner) {
    cider_status_t rc=check_owner(s,owner);
    if (rc!=CIDER_OK) return rc;
    memcpy(s->facts,s->snapshot,s->snapshot_count*sizeof(s->facts[0]));
    if (s->count>s->snapshot_count)
        memset(&s->facts[s->snapshot_count],0,
               (s->count-s->snapshot_count)*sizeof(s->facts[0]));
    s->count=s->snapshot_count;
    rc=cider_journal_append(s,CIDER_J_ROLLBACK,s->active_txid,NULL,0,1);
    if (rc!=CIDER_OK) return rc;
    s->tx_active=0; s->active_txid=0; s->snapshot_count=0; s->tx_ops=0;
    memset(s->owner,0,sizeof(s->owner));
    return CIDER_OK;
}
cider_status_t cider_store_read(cider_store_t *s, uint64_t fact_id,cider_fact_t *out) {
    if (!s || !out) return CIDER_EINVAL;
    if (s->poisoned) return CIDER_ESTATE;
    const cider_fact_t *visible=s->tx_active?s->snapshot:s->facts;
    size_t visible_count=s->tx_active?s->snapshot_count:s->count;
    for (size_t i=0;i<visible_count;i++) {
        if (visible[i].fact_id==fact_id) { *out=visible[i]; return CIDER_OK; }
    }
    return CIDER_ENOTFOUND;
}
cider_status_t cider_store_used_bytes(cider_store_t *s,uint64_t *out) {
    if (!s || !out) return CIDER_EINVAL;
    if (s->poisoned) return CIDER_ESTATE;
    size_t visible_count=s->tx_active?s->snapshot_count:s->count;
    *out=(uint64_t)visible_count*(uint64_t)sizeof(cider_fact_t);
    return CIDER_OK;
}
cider_status_t cider_store_invariants(cider_store_t *s) {
    if (!s || s->count>CIDER_STORE_MAX_FACTS) return CIDER_EINVARIANT;
    for (size_t i=0;i<s->count;i++) {
        if (!fact_valid(&s->facts[i])) return CIDER_EINVARIANT;
        for (size_t j=i+1;j<s->count;j++)
            if (s->facts[i].fact_id==s->facts[j].fact_id) return CIDER_EINVARIANT;
    }
    return CIDER_OK;
}
