#include "nfsc_guest_memory_access.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct test_space {
    unsigned char bytes[32];
    int readable;
    int writable;
    size_t max_span;
} test_space;

static int resolve(void *context, uint32_t address, size_t requested,
                   nfsc_guest_memory_access access, void **host,
                   size_t *contiguous)
{
    test_space *space = (test_space *)context;
    size_t available;
    if (address >= sizeof(space->bytes) ||
        (access == NFSC_GUEST_ACCESS_READ && !space->readable) ||
        (access == NFSC_GUEST_ACCESS_WRITE && !space->writable))
        return 0;
    available = sizeof(space->bytes) - address;
    if (available > space->max_span)
        available = space->max_span;
    *host = &space->bytes[address];
    *contiguous = requested < available ? requested : available;
    return 1;
}

int main(void)
{
    test_space space;
    nfsc_guest_memory_access_ops ops = { resolve };
    nfsc_guest_memory_access_context memory;
    unsigned char input[19];
    unsigned char output[19];
    size_t i;

    memset(&space, 0, sizeof(space));
    space.readable = 1;
    space.writable = 1;
    space.max_span = 5; /* force every operation across resolver boundaries */
    assert(nfsc_guest_memory_access_init(&memory, &ops, &space));

    for (i = 0; i < sizeof(input); ++i)
        input[i] = (unsigned char)(i + 1u);
    assert(nfsc_guest_memory_copy_to(&memory, 3, input, sizeof(input)) ==
           NFSC_GUEST_ACCESS_OK);
    memset(output, 0, sizeof(output));
    assert(nfsc_guest_memory_copy_from(&memory, output, 3, sizeof(output)) ==
           NFSC_GUEST_ACCESS_OK);
    assert(memcmp(input, output, sizeof(input)) == 0);

    assert(nfsc_guest_memory_copy_from(&memory, output, 31, 2) ==
           NFSC_GUEST_ACCESS_UNMAPPED);
    assert(nfsc_guest_memory_copy_to(&memory, UINT32_MAX - 1u, input, 4) ==
           NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW);
    assert(nfsc_guest_memory_copy_to(&memory, 1, input, SIZE_MAX) ==
           NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW);
    assert(nfsc_guest_memory_copy_from(&memory, NULL, 0, 0) ==
           NFSC_GUEST_ACCESS_OK);

    space.readable = 0;
    assert(nfsc_guest_memory_copy_from(&memory, output, 0, 1) ==
           NFSC_GUEST_ACCESS_UNMAPPED);
    space.readable = 1;
    space.writable = 0;
    assert(nfsc_guest_memory_copy_to(&memory, 0, input, 1) ==
           NFSC_GUEST_ACCESS_UNMAPPED);

    puts("guest memory access tests passed");
    return 0;
}
