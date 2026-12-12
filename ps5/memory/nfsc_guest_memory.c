#include "nfsc_guest_memory.h"

#include <stddef.h>

nfsc_guest_range_result nfsc_guest_range_normalize(
    uint32_t requested_base,
    uint32_t requested_size,
    nfsc_guest_range_kind kind,
    uint32_t *normalized_base,
    uint32_t *normalized_size)
{
    uint64_t start;
    uint64_t end;
    uint64_t alignment;

    if (normalized_base == NULL || normalized_size == NULL)
        return NFSC_GUEST_RANGE_INVALID_ARGUMENT;
    if (requested_size == 0)
        return NFSC_GUEST_RANGE_ZERO_SIZE;
    if (kind != NFSC_GUEST_RANGE_RESERVATION &&
        kind != NFSC_GUEST_RANGE_COMMIT)
        return NFSC_GUEST_RANGE_INVALID_ARGUMENT;

    alignment = kind == NFSC_GUEST_RANGE_RESERVATION
        ? NFSC_XBOX_RESERVE_GRANULARITY
        : NFSC_XBOX_GUEST_PAGE_SIZE;

    start = (uint64_t)requested_base & ~(alignment - 1u);
    end = (uint64_t)requested_base + (uint64_t)requested_size;
    if (end > UINT32_MAX)
        return NFSC_GUEST_RANGE_OVERFLOW;

    end = (end + NFSC_XBOX_GUEST_PAGE_SIZE - 1u) &
          ~((uint64_t)NFSC_XBOX_GUEST_PAGE_SIZE - 1u);

    if (end > NFSC_XBOX_USER_TOP || end <= start)
        return NFSC_GUEST_RANGE_OUT_OF_USER_SPACE;

    *normalized_base = (uint32_t)start;
    *normalized_size = (uint32_t)(end - start);
    return NFSC_GUEST_RANGE_OK;
}

int nfsc_guest_address_is_ram_alias(
    uint32_t address, uint32_t ram_size, uint32_t mirror_count)
{
    uint64_t alias_end;

    if (ram_size == 0 || mirror_count == 0)
        return 0;

    alias_end = (uint64_t)ram_size * ((uint64_t)mirror_count + 1u);
    return (uint64_t)address >= (uint64_t)ram_size &&
           (uint64_t)address < alias_end;
}
