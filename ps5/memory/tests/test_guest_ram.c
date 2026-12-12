#include "nfsc_guest_ram.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    nfsc_guest_ram_layout layout;
    uint32_t offset, contiguous, mirror;
    const uint32_t ram = 64u * 1024u * 1024u;

    assert(nfsc_guest_ram_layout_init(&layout, ram, 28u) == NFSC_GUEST_RAM_OK);
    assert(layout.guest_span_size == (uint64_t)ram * 29u);

    assert(nfsc_guest_ram_resolve(&layout, 0x00070000u, 0x1000u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OK);
    assert(offset == 0x70000u && contiguous == 0x1000u && mirror == 0u);

    /* The first and 28th mirror resolve to the same physical byte offset. */
    assert(nfsc_guest_ram_resolve(&layout, 0x04070000u, 0x1000u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OK);
    assert(offset == 0x70000u && contiguous == 0x1000u && mirror == 1u);

    assert(nfsc_guest_ram_resolve(&layout, 28u * ram + 0x70000u, 0x1000u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OK);
    assert(offset == 0x70000u && contiguous == 0x1000u && mirror == 28u);

    /* An access crossing a mirror boundary must be split at the wrap. */
    assert(nfsc_guest_ram_resolve(&layout, ram - 0x1000u, 0x3000u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OK);
    assert(offset == ram - 0x1000u && contiguous == 0x1000u && mirror == 0u);
    assert(nfsc_guest_ram_resolve(&layout, ram, 0x2000u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OK);
    assert(offset == 0u && contiguous == 0x2000u && mirror == 1u);

    assert(nfsc_guest_ram_resolve(&layout, 29u * ram, 1u,
           &offset, &contiguous, &mirror) == NFSC_GUEST_RAM_OUT_OF_RANGE);
    assert(nfsc_guest_ram_layout_init(&layout, 0u, 28u)
           == NFSC_GUEST_RAM_INVALID_ARGUMENT);

    puts("guest RAM mirror resolver tests: PASS");
    return 0;
}
