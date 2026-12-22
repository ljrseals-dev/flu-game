#include "cider_mem.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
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
    char path[]="/tmp/cidermem-journal-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0); close(fd); unlink(path);
    cider_mem_t *m=NULL;
    must(cider_open(path,&m));
    cider_fact_t keep,drop,out;
    make_fact(&keep,1,"committed");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&keep));
    must(cider_commit(m,"test"));
    must(cider_invariants(m));

    make_fact(&drop,2,"rolled-back");
    must(cider_begin(m,"test"));
    must(cider_write(m,"test",&drop));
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
    cider_close(m);
    unlink(path);
    puts("cider C API transaction/recovery tests: PASS");
    return 0;
}
