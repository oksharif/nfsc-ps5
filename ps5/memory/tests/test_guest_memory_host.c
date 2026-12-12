#include "nfsc_guest_memory_host.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct fake_host {
    int reserve_calls, commit_calls, decommit_calls, release_calls;
    int fail_commit;
} fake_host;

static int reserve_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->reserve_calls; return 1; }
static int commit_cb(void *p, uint32_t b, uint32_t s, uint32_t prot)
{ fake_host *h=p; (void)b; (void)s; (void)prot; ++h->commit_calls; return !h->fail_commit; }
static int decommit_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->decommit_calls; return 1; }
static int release_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->release_calls; return 1; }

int main(void)
{
    nfsc_guest_mem_manager m;
    fake_host f;
    nfsc_guest_host_ops ops = {reserve_cb, commit_cb, decommit_cb, release_cb};
    memset(&f, 0, sizeof(f));
    assert(nfsc_guest_mem_init(&m, &ops, &f, 64u*1024u*1024u, 28u));

    assert(nfsc_guest_mem_reserve(&m, 0x75000123u, 0x2000u, 4u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.reserve_calls == 1);
    assert(nfsc_guest_mem_commit(&m, 0x75000000u, 0x1000u, 4u)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(nfsc_guest_mem_commit(&m, 0x75020000u, 0x1000u, 4u)
           == NFSC_GUEST_MEM_NOT_RESERVED);
    assert(nfsc_guest_mem_free(&m, 0x75000000u, 0x1000u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.decommit_calls == 1);
    assert(nfsc_guest_mem_free(&m, 0x75000000u, 1u, 1)
           == NFSC_GUEST_MEM_INVALID); /* Xbox MEM_RELEASE requires size=0 */
    assert(nfsc_guest_mem_free(&m, 0x75000000u, 0u, 1)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.release_calls == 1);

    f.fail_commit = 1;
    assert(nfsc_guest_mem_reserve(&m, 0x75010000u, 0x1000u, 4u, 1)
           == NFSC_GUEST_MEM_HOST_FAILURE);
    assert(f.release_calls == 2); /* failed commit rolled reservation back */

    assert(nfsc_guest_mem_reserve(&m, 64u*1024u*1024u, 0x1000u, 4u, 0)
           == NFSC_GUEST_MEM_CONFLICT); /* RAM mirror alias */
    assert(nfsc_guest_mem_reserve(&m, 0x7FFFF000u, 0x2000u, 4u, 0)
           == NFSC_GUEST_MEM_INVALID); /* outside guest user space */
    puts("guest memory host adapter tests: PASS");
    return 0;
}
