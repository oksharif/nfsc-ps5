#include "nfsc_guest_memory_resolver.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    nfsc_guest_ram_map ram;
    nfsc_guest_memory_resolver resolver;
    nfsc_guest_memory_access_ops ops;
    nfsc_guest_memory_access_context access;
    unsigned char *span = (unsigned char *)calloc(1, 16384);
    unsigned char vma[24];
    unsigned char readonly_vma[8];
    unsigned char source[12];
    unsigned char output[12];
    void *host = NULL;
    size_t contiguous = 0;
    size_t i;

    assert(span != NULL);
    memset(&ram, 0, sizeof(ram));
    assert(nfsc_guest_ram_layout_init(&ram.layout, 8192, 1) ==
           NFSC_GUEST_RAM_OK);
    ram.span_base = span;
    ram.mapped_count = 2; /* primary RAM plus one mapped mirror view */
    assert(nfsc_guest_memory_resolver_init(&resolver, &ram));
    nfsc_guest_memory_resolver_get_ops(&ops);
    assert(nfsc_guest_memory_access_init(&access, &ops, &resolver));

    /* Primary and mirror addresses resolve to their own reserved views. */
    assert(!nfsc_guest_memory_resolver_resolve(&resolver, 0, 1,
        NFSC_GUEST_ACCESS_READ, &host, &contiguous));
    assert(nfsc_guest_memory_resolver_resolve(&resolver, 4099, 10,
        NFSC_GUEST_ACCESS_READ, &host, &contiguous));
    assert(host == span + 4099 && contiguous == 10);
    assert(nfsc_guest_memory_resolver_resolve(&resolver, 8194, 10,
        NFSC_GUEST_ACCESS_READ, &host, &contiguous));
    assert(host == span + 8194 && contiguous == 10);

    assert(nfsc_guest_memory_resolver_add_vma(&resolver, 0x10000,
        sizeof(vma), vma, NFSC_GUEST_VMA_READ | NFSC_GUEST_VMA_WRITE));
    assert(!nfsc_guest_memory_resolver_add_vma(&resolver, 0x10008,
        16, vma, NFSC_GUEST_VMA_READ));
    assert(!nfsc_guest_memory_resolver_add_vma(&resolver, 8, 8,
        vma, NFSC_GUEST_VMA_READ)); /* cannot shadow RAM */
    assert(nfsc_guest_memory_resolver_resolve(&resolver, 0x10004, 20,
        NFSC_GUEST_ACCESS_READ, &host, &contiguous));
    assert(host == vma + 4 && contiguous == sizeof(vma) - 4);
    assert(nfsc_guest_memory_resolver_add_vma(&resolver, 0x11000,
        sizeof(readonly_vma), readonly_vma, NFSC_GUEST_VMA_READ));
    assert(!nfsc_guest_memory_resolver_resolve(&resolver, 0x11000, 1,
        NFSC_GUEST_ACCESS_WRITE, &host, &contiguous));

    for (i = 0; i < sizeof(source); ++i)
        source[i] = (unsigned char)(0xA0u + i);
    assert(nfsc_guest_memory_copy_to(&access, 0x10000, source,
        sizeof(source)) == NFSC_GUEST_ACCESS_OK);
    memset(output, 0, sizeof(output));
    assert(nfsc_guest_memory_copy_from(&access, output, 0x10000,
        sizeof(output)) == NFSC_GUEST_ACCESS_OK);
    assert(memcmp(source, output, sizeof(source)) == 0);

    assert(nfsc_guest_memory_resolver_remove_vma(&resolver, 0x11000));
    assert(nfsc_guest_memory_resolver_remove_vma(&resolver, 0x10000));
    assert(!nfsc_guest_memory_resolver_resolve(&resolver, 0x10000, 1,
        NFSC_GUEST_ACCESS_READ, &host, &contiguous));
    free(span);
    puts("guest memory resolver tests passed");
    return 0;
}
