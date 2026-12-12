#include "nfsc_guest_memory_host.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct fake_host {
    int reserve_calls, commit_calls, decommit_calls, release_calls;
    int fail_commit, fail_decommit, fail_release;
} fake_host;

static int reserve_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->reserve_calls; return 1; }
static int commit_cb(void *p, uint32_t b, uint32_t s, uint32_t prot)
{ fake_host *h=p; (void)b; (void)s; (void)prot; ++h->commit_calls; return !h->fail_commit; }
static int decommit_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->decommit_calls; return !h->fail_decommit; }
static int release_cb(void *p, uint32_t b, uint32_t s)
{ fake_host *h=p; (void)b; (void)s; ++h->release_calls; return !h->fail_release; }

int main(void)
{
    nfsc_guest_mem_manager m;
    nfsc_guest_mem_info info;
    fake_host f;
    nfsc_guest_host_ops ops = {reserve_cb, commit_cb, decommit_cb, release_cb};
    memset(&f, 0, sizeof(f));
    assert(nfsc_guest_mem_init(&m, &ops, &f, 64u*1024u*1024u, 28u));

    /* A non-aligned request rounds to a 64 KiB reservation and three 4 KiB
     * guest pages. Only the explicitly committed page becomes committed. */
    assert(nfsc_guest_mem_reserve(&m, 0x75000123u, 0x2000u, 4u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.reserve_calls == 1);
    assert(nfsc_guest_mem_query(&m, 0x75000010u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.base_address == 0x75000000u);
    assert(info.region_size == 0x3000u);
    assert(info.allocation_base == 0x75000000u);
    assert(info.allocation_protection == 4u);
    assert(info.state == NFSC_GUEST_MEM_PAGE_RESERVED);

    assert(nfsc_guest_mem_commit(&m, 0x75001000u, 0x1000u, 4u)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(nfsc_guest_mem_query(&m, 0x75001020u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.base_address == 0x75001000u);
    assert(info.region_size == 0x1000u);
    assert(info.state == NFSC_GUEST_MEM_PAGE_COMMITTED);
    assert(info.protection == 4u);

    assert(nfsc_guest_mem_commit(&m, 0x75020000u, 0x1000u, 4u)
           == NFSC_GUEST_MEM_NOT_RESERVED);

    /* Decommit changes only the selected page back to RESERVED. */
    assert(nfsc_guest_mem_free(&m, 0x75001000u, 0x1000u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.decommit_calls == 1);
    assert(nfsc_guest_mem_query(&m, 0x75001000u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.state == NFSC_GUEST_MEM_PAGE_RESERVED);
    assert(info.protection == 0u);

    assert(nfsc_guest_mem_free(&m, 0x75000000u, 1u, 1)
           == NFSC_GUEST_MEM_INVALID); /* MEM_RELEASE requires size=0 */
    assert(nfsc_guest_mem_free(&m, 0x75000000u, 0u, 1)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(f.release_calls == 1);
    assert(nfsc_guest_mem_query(&m, 0x75000000u, &info)
           == NFSC_GUEST_MEM_NOT_RESERVED);

    /* Host callback failures must not corrupt the guest page-state model. */
    assert(nfsc_guest_mem_reserve(&m, 0x75010000u, 0x1000u, 2u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    f.fail_commit = 1;
    assert(nfsc_guest_mem_commit(&m, 0x75010000u, 0x1000u, 2u)
           == NFSC_GUEST_MEM_HOST_FAILURE);
    assert(nfsc_guest_mem_query(&m, 0x75010000u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.state == NFSC_GUEST_MEM_PAGE_RESERVED);
    f.fail_commit = 0;
    assert(nfsc_guest_mem_commit(&m, 0x75010000u, 0x1000u, 2u)
           == NFSC_GUEST_MEM_SUCCESS);

    f.fail_decommit = 1;
    assert(nfsc_guest_mem_free(&m, 0x75010000u, 0x1000u, 0)
           == NFSC_GUEST_MEM_HOST_FAILURE);
    assert(nfsc_guest_mem_query(&m, 0x75010000u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.state == NFSC_GUEST_MEM_PAGE_COMMITTED);
    f.fail_decommit = 0;
    assert(nfsc_guest_mem_free(&m, 0x75010000u, 0x1000u, 0)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(nfsc_guest_mem_free(&m, 0x75010000u, 0u, 1)
           == NFSC_GUEST_MEM_SUCCESS);

    /* Failed reserve+commit normally rolls back. If host release also fails,
     * retain the reservation in metadata so it can be queried and retried. */
    f.fail_commit = 1;
    f.fail_release = 1;
    assert(nfsc_guest_mem_reserve(&m, 0x75020000u, 0x1000u, 4u, 1)
           == NFSC_GUEST_MEM_HOST_FAILURE);
    assert(nfsc_guest_mem_query(&m, 0x75020000u, &info)
           == NFSC_GUEST_MEM_SUCCESS);
    assert(info.state == NFSC_GUEST_MEM_PAGE_RESERVED);
    f.fail_release = 0;
    assert(nfsc_guest_mem_free(&m, 0x75020000u, 0u, 1)
           == NFSC_GUEST_MEM_SUCCESS);

    assert(nfsc_guest_mem_reserve(&m, 64u*1024u*1024u, 0x1000u, 4u, 0)
           == NFSC_GUEST_MEM_CONFLICT); /* RAM mirror alias */
    assert(nfsc_guest_mem_reserve(&m, 0x7FFFF000u, 0x2000u, 4u, 0)
           == NFSC_GUEST_MEM_INVALID); /* outside guest user space */

    nfsc_guest_mem_destroy(&m);
    puts("guest memory host adapter tests: PASS");
    return 0;
}
