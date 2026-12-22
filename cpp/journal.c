#include "journal.h"

#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define J_HEADER_SIZE 24u
#define J_VERSION 1u
#define J_MAX_PAYLOAD 1244u
#define J_FACT_WIRE_SIZE 1244u

typedef struct pending_op {
    uint16_t op;
    uint64_t fact_id;
    cider_fact_t fact;
} pending_op_t;

static void put16(uint8_t *p, uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void put32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static void put64(uint8_t *p, uint64_t v) {
    for (unsigned i=0;i<8;i++) p[i]=(uint8_t)(v>>(8u*i));
}
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1]<<8)); }
static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint64_t get64(const uint8_t *p) {
    uint64_t v=0; for (unsigned i=0;i<8;i++) v |= (uint64_t)p[i]<<(8u*i); return v;
}
static uint32_t crc_step(uint32_t crc, const uint8_t *p, size_t n) {
    for (size_t i=0;i<n;i++) {
        crc ^= p[i];
        for (unsigned b=0;b<8;b++) crc=(crc>>1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc&1u));
    }
    return crc;
}
static uint32_t record_crc(const uint8_t header[J_HEADER_SIZE], const uint8_t *payload, size_t n) {
    uint32_t c=0xffffffffu;
    c=crc_step(c,header,20);
    if (n) c=crc_step(c,payload,n);
    return c ^ 0xffffffffu;
}
static int write_all(int fd, const uint8_t *p, size_t n) {
    while (n) {
        ssize_t w=write(fd,p,n);
        if (w<0 && errno==EINTR) continue;
        if (w<=0) return -1;
        p+=(size_t)w; n-=(size_t)w;
    }
    return 0;
}
static int pread_all(int fd, uint8_t *p, size_t n, off_t off) {
    size_t done=0;
    while (done<n) {
        ssize_t r=pread(fd,p+done,n-done,off+(off_t)done);
        if (r<0 && errno==EINTR) continue;
        if (r<0) return -1;
        if (r==0) return 0;
        done+=(size_t)r;
    }
    return 1;
}
static void encode_fact(uint8_t out[J_FACT_WIRE_SIZE], const cider_fact_t *f) {
    size_t o=0;
    put64(out+o,f->fact_id); o+=8;
    out[o++]=f->trust;
    memcpy(out+o,f->reserved,7); o+=7;
    put64(out+o,f->timestamp_ns); o+=8;
    memcpy(out+o,f->session_id,CIDER_MEM_SESSION_MAX); o+=CIDER_MEM_SESSION_MAX;
    memcpy(out+o,f->channel,CIDER_MEM_CHANNEL_MAX); o+=CIDER_MEM_CHANNEL_MAX;
    memcpy(out+o,f->parent_ref,CIDER_MEM_PARENT_MAX); o+=CIDER_MEM_PARENT_MAX;
    put32(out+o,f->content_len); o+=4;
    memcpy(out+o,f->content,CIDER_MEM_CONTENT_MAX); o+=CIDER_MEM_CONTENT_MAX;
    memcpy(out+o,f->digest_sha256,32);
}
static int decode_fact(cider_fact_t *f, const uint8_t in[J_FACT_WIRE_SIZE]) {
    size_t o=0;
    memset(f,0,sizeof(*f));
    f->struct_size=(uint32_t)sizeof(*f); f->abi_version=CIDER_MEM_ABI_VERSION;
    f->fact_id=get64(in+o); o+=8;
    f->trust=in[o++];
    memcpy(f->reserved,in+o,7); o+=7;
    f->timestamp_ns=get64(in+o); o+=8;
    memcpy(f->session_id,in+o,CIDER_MEM_SESSION_MAX); o+=CIDER_MEM_SESSION_MAX;
    memcpy(f->channel,in+o,CIDER_MEM_CHANNEL_MAX); o+=CIDER_MEM_CHANNEL_MAX;
    memcpy(f->parent_ref,in+o,CIDER_MEM_PARENT_MAX); o+=CIDER_MEM_PARENT_MAX;
    f->content_len=get32(in+o); o+=4;
    memcpy(f->content,in+o,CIDER_MEM_CONTENT_MAX); o+=CIDER_MEM_CONTENT_MAX;
    memcpy(f->digest_sha256,in+o,32);
    return f->fact_id!=0 && f->content_len<=CIDER_MEM_CONTENT_MAX &&
        memchr(f->session_id,'\0',CIDER_MEM_SESSION_MAX)!=NULL &&
        memchr(f->channel,'\0',CIDER_MEM_CHANNEL_MAX)!=NULL &&
        memchr(f->parent_ref,'\0',CIDER_MEM_PARENT_MAX)!=NULL;
}
static int find_fact(cider_store_t *s, uint64_t id) {
    for (size_t i=0;i<s->count;i++) if (s->facts[i].fact_id==id) return (int)i;
    return -1;
}
static int apply_pending(cider_store_t *s, const pending_op_t *p) {
    int at=find_fact(s,p->fact_id);
    if (p->op==CIDER_J_CREATE) {
        if (at>=0 || s->count>=CIDER_STORE_MAX_FACTS) return -1;
        s->facts[s->count++]=p->fact;
        return 0;
    }
    if (p->op==CIDER_J_REPLACE) {
        if (at<0) return -1;
        s->facts[(size_t)at]=p->fact;
        return 0;
    }
    if (p->op==CIDER_J_EVICT) {
        if (at<0) return -1;
        memmove(&s->facts[(size_t)at],&s->facts[(size_t)at+1],
                (s->count-(size_t)at-1)*sizeof(s->facts[0]));
        s->count--;
        memset(&s->facts[s->count],0,sizeof(s->facts[0]));
        return 0;
    }
    return -1;
}

cider_status_t cider_journal_append(cider_store_t *s, cider_journal_op_t op,
                                    uint64_t txid, const void *payload,
                                    uint32_t payload_len, int durable) {
    if (!s || s->journal_fd<0 || (payload_len && !payload) ||
        payload_len>J_MAX_PAYLOAD) return CIDER_EINVAL;
    uint8_t header[J_HEADER_SIZE]={0};
    memcpy(header,"CJR1",4); put16(header+4,J_VERSION); put16(header+6,(uint16_t)op);
    put64(header+8,txid); put32(header+16,payload_len);
    uint32_t crc=record_crc(header,(const uint8_t *)payload,payload_len);
    put32(header+20,crc);
    if (write_all(s->journal_fd,header,sizeof(header))<0 ||
        (payload_len && write_all(s->journal_fd,(const uint8_t *)payload,payload_len)<0)) {
        s->poisoned=1; return CIDER_EIO;
    }
    if (durable && fsync(s->journal_fd)<0) {
        /* A failed fsync has an indeterminate durable outcome. Reopen to resolve. */
        s->poisoned=1; return CIDER_EINDETERMINATE;
    }
    return CIDER_OK;
}

cider_status_t cider_journal_recover(cider_store_t *s) {
    struct stat st;
    if (!s || s->journal_fd<0 || fstat(s->journal_fd,&st)<0) return CIDER_EIO;
    off_t size=st.st_size, pos=0, last_complete=0;
    uint64_t active=0, max_txid=0;
    int in_tx=0;
    pending_op_t pending[CIDER_STORE_MAX_TX_OPS];
    size_t pending_count=0;
    while (pos<size) {
        uint8_t h[J_HEADER_SIZE];
        int rr=pread_all(s->journal_fd,h,sizeof(h),pos);
        if (rr<0) return CIDER_EIO;
        if (rr==0) break;
        if (memcmp(h,"CJR1",4)!=0 || get16(h+4)!=J_VERSION) return CIDER_ECORRUPT;
        uint16_t op=get16(h+6);
        uint64_t txid=get64(h+8);
        uint32_t len=get32(h+16);
        if (len>J_MAX_PAYLOAD) return CIDER_ECORRUPT;
        if ((off_t)len > size-pos-(off_t)J_HEADER_SIZE) break;
        uint8_t payload[J_MAX_PAYLOAD];
        if (len) {
            rr=pread_all(s->journal_fd,payload,len,pos+(off_t)J_HEADER_SIZE);
            if (rr<0) return CIDER_EIO;
            if (rr==0) break;
        }
        if (record_crc(h,payload,len)!=get32(h+20)) return CIDER_ECORRUPT;
        if (op==CIDER_J_BEGIN) {
            if (in_tx || len!=0 || txid==0 || txid<=max_txid) return CIDER_ECORRUPT;
            in_tx=1; active=txid; max_txid=txid; pending_count=0;
        } else if (op==CIDER_J_CREATE || op==CIDER_J_REPLACE) {
            if (!in_tx || txid!=active || len!=J_FACT_WIRE_SIZE ||
                pending_count>=CIDER_STORE_MAX_TX_OPS) return CIDER_ECORRUPT;
            pending[pending_count].op=op;
            if (!decode_fact(&pending[pending_count].fact,payload)) return CIDER_ECORRUPT;
            pending[pending_count].fact_id=pending[pending_count].fact.fact_id;
            pending_count++;
        } else if (op==CIDER_J_EVICT) {
            if (!in_tx || txid!=active || len!=8 ||
                pending_count>=CIDER_STORE_MAX_TX_OPS) return CIDER_ECORRUPT;
            pending[pending_count].op=op;
            pending[pending_count].fact_id=get64(payload);
            if (!pending[pending_count].fact_id) return CIDER_ECORRUPT;
            pending_count++;
        } else if (op==CIDER_J_COMMIT || op==CIDER_J_ROLLBACK) {
            if (!in_tx || txid!=active || len!=0) return CIDER_ECORRUPT;
            if (op==CIDER_J_COMMIT) {
                for (size_t i=0;i<pending_count;i++)
                    if (apply_pending(s,&pending[i])<0) return CIDER_ECORRUPT;
            }
            in_tx=0; active=0; pending_count=0;
            last_complete=pos+(off_t)J_HEADER_SIZE;
        } else {
            return CIDER_ECORRUPT;
        }
        pos+=(off_t)J_HEADER_SIZE+(off_t)len;
    }
    if (in_tx || pos<size) {
        if (ftruncate(s->journal_fd,last_complete)<0 || fsync(s->journal_fd)<0)
            return CIDER_EIO;
    }
    s->next_txid=max_txid+1;
    if (s->next_txid==0) return CIDER_ECORRUPT;
    return CIDER_OK;
}
