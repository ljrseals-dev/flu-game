#include "cider_mem.h"
#include "sha256.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void make_fact(cider_fact_t *f,uint64_t id,const char *text) {
    memset(f,0,sizeof(*f));
    f->struct_size=(uint32_t)sizeof(*f);
    f->abi_version=CIDER_MEM_ABI_VERSION;
    f->fact_id=id; f->trust=0; f->timestamp_ns=1;
    strcpy(f->session_id,"test-session");
    strcpy(f->channel,"test");
    f->content_len=(uint32_t)strlen(text);
    memcpy(f->content,text,f->content_len);
}
static void must(cider_status_t got) {
    if (got!=CIDER_OK) {
        fprintf(stderr,"unexpected status: %s\n",cider_status_string(got));
        abort();
    }
}
int main(void) {
    static const uint8_t abc_expected[32]={
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad
    };
    uint8_t abc_digest[32];
    cider_sha256((const uint8_t *)"abc",3,abc_digest);
    assert(memcmp(abc_digest,abc_expected,sizeof(abc_expected))==0);

    char path[]="/tmp/cidermem-journal-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0); close(fd); unlink(path);
    cider_mem_t *m=NULL;
    must(cider_open(path,&m));

    /* A journal has one live writer; a second handle must fail closed. */
    cider_mem_t *contender=NULL;
    assert(cider_open(path,&contender)==CIDER_ESTATE);
    assert(contender==NULL);

    cider_fact_t keep,drop,out;
    make_fact(&keep,1,"committed");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&keep));
    must(cider_commit(m,"test"));
    must(cider_invariants(m));
    must(cider_read(m,1,&out));
    unsigned char first_digest[32];
    unsigned char zero_digest[32]={0};
    memcpy(first_digest,out.digest_sha256,sizeof(first_digest));
    assert(memcmp(first_digest,zero_digest,sizeof(first_digest))!=0);

    /* Nested transactions and mutations by a different owner are rejected. */
    must(cider_begin(m,"test"));
    assert(cider_begin(m,"nested")==CIDER_ESTATE);
    assert(cider_write(m,"wrong-owner",&keep)==CIDER_EOWNER);
    assert(cider_evict(m,"wrong-owner",1)==CIDER_EOWNER);
    drop=keep;
    drop.trust=5;
    assert(cider_write(m,"test",&drop)==CIDER_EINVAL);
    must(cider_rollback(m,"test"));
    must(cider_read(m,1,&out));
    assert(out.content_len==strlen("committed"));
    assert(memcmp(out.content,"committed",out.content_len)==0);

    make_fact(&drop,2,"rolled-back");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&drop));
    assert(cider_read(m,2,&out)==CIDER_ENOTFOUND); /* no dirty reads */
    must(cider_rollback(m,"test"));
    assert(cider_read(m,2,&out)==CIDER_ENOTFOUND);
    cider_close(m); m=NULL;

    /* A process exit after a complete write but before COMMIT must not publish it. */
    pid_t child=fork(); assert(child>=0);
    if (child==0) {
        cider_mem_t *child_mem=NULL;
        if (cider_open(path,&child_mem)!=CIDER_OK) _exit(10);
        make_fact(&drop,3,"uncommitted-after-crash");
        if (cider_begin(child_mem,"crash")!=CIDER_OK) _exit(11);
        if (cider_write(child_mem,"crash",&drop)!=CIDER_OK) _exit(12);
        _exit(0);
    }
    int status=0; assert(waitpid(child,&status,0)==child);
    assert(WIFEXITED(status) && WEXITSTATUS(status)==0);
    must(cider_open(path,&m));
    must(cider_read(m,1,&out));
    assert(out.content_len==strlen("committed"));
    assert(memcmp(out.content,"committed",out.content_len)==0);
    assert(cider_read(m,2,&out)==CIDER_ENOTFOUND);
    assert(cider_read(m,3,&out)==CIDER_ENOTFOUND);
    must(cider_invariants(m));

    /* A committed replacement must be replayed as the newest fact version. */
    make_fact(&drop,1,"committed-replacement");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&drop));
    must(cider_commit(m,"test"));
    cider_close(m); m=NULL;
    must(cider_open(path,&m));
    must(cider_read(m,1,&out));
    assert(out.content_len==strlen("committed-replacement"));
    assert(memcmp(out.content,"committed-replacement",out.content_len)==0);
    assert(memcmp(out.digest_sha256,first_digest,sizeof(first_digest))!=0);

    /* Replacement and eviction both restore the prior committed snapshot. */
    make_fact(&drop,1,"replacement-must-rollback");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&drop));
    must(cider_read(m,1,&out));
    assert(out.content_len==strlen("committed-replacement")); /* old committed version remains visible */
    assert(cider_commit(m,"wrong-owner")==CIDER_EOWNER);
    must(cider_rollback(m,"test"));
    must(cider_read(m,1,&out));
    assert(out.content_len==strlen("committed-replacement"));
    assert(memcmp(out.content,"committed-replacement",out.content_len)==0);
    must(cider_begin(m,"test"));
    must(cider_evict(m,"test",1));
    must(cider_read(m,1,&out)); /* evicted version remains visible until commit */
    must(cider_rollback(m,"test"));
    must(cider_read(m,1,&out));

    cider_close(m); m=NULL;
    struct stat before,after;
    assert(stat(path,&before)==0);
    fd=open(path,O_WRONLY|O_APPEND); assert(fd>=0);
    assert(write(fd,"torn!",5)==5); close(fd);
    must(cider_open(path,&m));
    must(cider_read(m,1,&out));
    cider_close(m); m=NULL;
    assert(stat(path,&after)==0);
    assert(after.st_size==before.st_size); /* partial tail was truncated */

    /* A checksum failure in a committed record is rejected, not replayed. */
    fd=open(path,O_RDWR); assert(fd>=0);
    unsigned char byte=0;
    assert(pread(fd,&byte,1,57)==1);
    byte^=0x01;
    assert(pwrite(fd,&byte,1,57)==1);
    close(fd);
    assert(cider_open(path,&m)==CIDER_ECORRUPT);
    assert(m==NULL);
    unlink(path);
    puts("cider C API transaction/recovery tests: PASS");
    return 0;
}
