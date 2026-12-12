#include "nfsc_guest_ram.h"

#include <stddef.h>

nfsc_guest_ram_result nfsc_guest_ram_layout_init(
    nfsc_guest_ram_layout *layout, uint32_t ram_size,
    uint32_t mirror_count)
{
    uint64_t span;
    if (!layout || !ram_size)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;
    span = (uint64_t)ram_size * ((uint64_t)mirror_count + 1u);
    if (span > UINT32_MAX + 1ULL)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;
    layout->ram_size = ram_size;
    layout->mirror_count = mirror_count;
    layout->guest_span_size = span;
    return NFSC_GUEST_RAM_OK;
}

nfsc_guest_ram_result nfsc_guest_ram_resolve(
    const nfsc_guest_ram_layout *layout, uint32_t guest_address,
    uint32_t requested_size, uint32_t *physical_offset,
    uint32_t *contiguous_size, uint32_t *mirror_index)
{
    uint64_t address, offset, remaining;
    uint32_t span_index;

    if (!layout || !layout->ram_size || !requested_size ||
        !physical_offset || !contiguous_size || !mirror_index)
        return NFSC_GUEST_RAM_INVALID_ARGUMENT;

    address = guest_address;
    if (address >= layout->guest_span_size)
        return NFSC_GUEST_RAM_OUT_OF_RANGE;

    span_index = (uint32_t)(address / layout->ram_size);
    offset = address % layout->ram_size;
    remaining = (uint64_t)layout->ram_size - offset;

    *physical_offset = (uint32_t)offset;
    *contiguous_size = requested_size < remaining
        ? requested_size : (uint32_t)remaining;
    *mirror_index = span_index;
    return NFSC_GUEST_RAM_OK;
}
