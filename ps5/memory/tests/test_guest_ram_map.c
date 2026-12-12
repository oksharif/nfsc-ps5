#include "nfsc_guest_ram_map.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct fake_host {
    uintptr_t span_address;
    void *backing_token;
    size_t span_size;
    int reserve_calls, create_calls, map_calls;
    int unmap_calls, release_calls, destroy_calls;
    int fail_map_at;
    int fail_unmap_once;
} fake_host;

static int reserve_span(void *p, size_t size, size_t alignment, void **base)
{
    fake_host *h = (fake_host *)p;
    ++h->reserve_calls;
    h->span_size = size;
    h->span_address = (uintptr_t)0x100000000ULL;
    assert(h->span_address % alignment == 0);
    *base = (void *)h->span_address;
    return 1;
}

static int create_backing(void *p, size_t size, void **backing)
{
    fake_host *h = (fake_host *)p;
    assert(size == 64u * 1024u * 1024u);
    ++h->create_calls;
    *backing = &h->backing_token;
    return 1;
}

static int map_view(void *p, void *backing, size_t offset, size_t size,
                    void *requested, void **mapped)
{
    fake_host *h = (fake_host *)p;
    assert(backing == &h->backing_token);
    assert(offset == 0u);
    assert(size == 64u * 1024u * 1024u);
    assert((uintptr_t)requested ==
           h->span_address + (uintptr_t)h->map_calls * size);
    ++h->map_calls;
    if (h->fail_map_at > 0 && h->map_calls == h->fail_map_at) {
        *mapped = NULL;
        return 0;
    }
    *mapped = requested;
    return 1;
}

static int unmap_view(void *p, void *mapped, size_t size)
{
    fake_host *h = (fake_host *)p;
    assert(mapped != NULL);
    assert(size == 64u * 1024u * 1024u);
    ++h->unmap_calls;
    if (h->fail_unmap_once) {
        h->fail_unmap_once = 0;
        return 0;
    }
    return 1;
}

static int release_span(void *p, void *base, size_t size)
{
    fake_host *h = (fake_host *)p;
    assert((uintptr_t)base == h->span_address);
    assert(size == h->span_size);
    ++h->release_calls;
    return 1;
}

static void destroy_backing(void *p, void *backing)
{
    fake_host *h = (fake_host *)p;
    assert(backing == &h->backing_token);
    ++h->destroy_calls;
}

static const nfsc_guest_ram_map_ops ops = {
    reserve_span, create_backing, map_view, unmap_view,
    release_span, destroy_backing
};

int main(void)
{
    nfsc_guest_ram_map map;
    fake_host f;

    memset(&f, 0, sizeof(f));
    assert(nfsc_guest_ram_map_init(&map, &ops, &f,
           64u * 1024u * 1024u, 28u, 0x4000u) == NFSC_GUEST_RAM_OK);
    assert(map.mapped_count == 29u);
    assert(f.map_calls == 29);
    assert(map.layout.guest_span_size == f.span_size);
    assert(nfsc_guest_ram_map_shutdown(&map) == NFSC_GUEST_RAM_OK);
    assert(f.unmap_calls == 29);
    assert(f.release_calls == 1);
    assert(f.destroy_calls == 1);

    /* A failure while creating a mirror rolls back all earlier views. */
    memset(&f, 0, sizeof(f));
    f.fail_map_at = 4;
    assert(nfsc_guest_ram_map_init(&map, &ops, &f,
           64u * 1024u * 1024u, 28u, 0x4000u)
           == NFSC_GUEST_RAM_HOST_FAILURE);
    assert(f.map_calls == 4);
    assert(f.unmap_calls == 3);
    assert(f.release_calls == 1);
    assert(f.destroy_calls == 1);

    /* If rollback itself fails, keep ownership metadata for a retry. */
    memset(&f, 0, sizeof(f));
    f.fail_map_at = 3;
    f.fail_unmap_once = 1;
    assert(nfsc_guest_ram_map_init(&map, &ops, &f,
           64u * 1024u * 1024u, 28u, 0x4000u)
           == NFSC_GUEST_RAM_HOST_FAILURE);
    assert(map.mapped_count == 2u);
    assert(map.span_reserved && map.backing_created);
    assert(nfsc_guest_ram_map_shutdown(&map) == NFSC_GUEST_RAM_OK);
    assert(f.release_calls == 1);
    assert(f.destroy_calls == 1);

    /* Reject host page sizes that cannot divide the RAM view. */
    memset(&f, 0, sizeof(f));
    assert(nfsc_guest_ram_map_init(&map, &ops, &f,
           64u * 1024u * 1024u, 28u, 0x3000u)
           == NFSC_GUEST_RAM_INVALID_ARGUMENT);

    puts("guest RAM mapping lifecycle tests: PASS");
    return 0;
}
