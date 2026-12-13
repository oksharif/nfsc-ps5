#include "nfsc_guest_memory_resolver.h"

#include <stdint.h>
#include <string.h>

static int range_end(uint32_t base, uint32_t size, uint64_t *end)
{
    if (!size || !end)
        return 0;
    *end = (uint64_t)base + (uint64_t)size;
    return *end <= (uint64_t)UINT32_MAX + 1u;
}

int nfsc_guest_memory_resolver_init(
    nfsc_guest_memory_resolver *resolver,
    const nfsc_guest_ram_map *ram)
{
    if (!resolver || !ram || !ram->span_base || !ram->mapped_count ||
        !ram->layout.ram_size ||
        ram->mapped_count != ram->layout.mirror_count + 1u)
        return 0;
    memset(resolver, 0, sizeof(*resolver));
    resolver->ram = ram;
    return 1;
}

int nfsc_guest_memory_resolver_add_vma(
    nfsc_guest_memory_resolver *resolver, uint32_t guest_base,
    uint32_t size, void *host_base, uint8_t permissions)
{
    uint64_t end, ram_end;
    uintptr_t host_start;

    if (!resolver || !resolver->ram || !host_base ||
        (permissions & ~(NFSC_GUEST_VMA_READ | NFSC_GUEST_VMA_WRITE)) ||
        permissions == 0 || !range_end(guest_base, size, &end))
        return 0;
    ram_end = resolver->ram->layout.guest_span_size;
    if ((uint64_t)guest_base < ram_end)
        return 0;
    host_start = (uintptr_t)host_base;
    if ((uint64_t)size > (uint64_t)UINTPTR_MAX - host_start)
        return 0;

    for (uint32_t i = 0; i < NFSC_GUEST_VMA_MAX_REGIONS; ++i) {
        nfsc_guest_vma_region *region = &resolver->regions[i];
        uint64_t other_end;
        if (!region->active)
            continue;
        other_end = (uint64_t)region->guest_base + region->size;
        if ((uint64_t)guest_base < other_end &&
            (uint64_t)region->guest_base < end)
            return 0;
    }

    for (uint32_t i = 0; i < NFSC_GUEST_VMA_MAX_REGIONS; ++i) {
        nfsc_guest_vma_region *region = &resolver->regions[i];
        if (region->active)
            continue;
        region->guest_base = guest_base;
        region->size = size;
        region->host_base = host_base;
        region->permissions = permissions;
        region->active = 1;
        ++resolver->region_count;
        return 1;
    }
    return 0;
}

int nfsc_guest_memory_resolver_remove_vma(
    nfsc_guest_memory_resolver *resolver, uint32_t guest_base)
{
    if (!resolver)
        return 0;
    for (uint32_t i = 0; i < NFSC_GUEST_VMA_MAX_REGIONS; ++i) {
        nfsc_guest_vma_region *region = &resolver->regions[i];
        if (region->active && region->guest_base == guest_base) {
            memset(region, 0, sizeof(*region));
            --resolver->region_count;
            return 1;
        }
    }
    return 0;
}

int nfsc_guest_memory_resolver_resolve(
    void *context, uint32_t guest_address, size_t requested,
    nfsc_guest_memory_access access, void **host_address,
    size_t *contiguous_size)
{
    nfsc_guest_memory_resolver *resolver =
        (nfsc_guest_memory_resolver *)context;
    uint64_t ram_span;
    uint32_t physical_offset, ram_contiguous, mirror_index;

    if (!resolver || !resolver->ram || !requested ||
        !host_address || !contiguous_size ||
        (access != NFSC_GUEST_ACCESS_READ &&
         access != NFSC_GUEST_ACCESS_WRITE))
        return 0;

    /* Xbox page zero is deliberately unmapped; do not expose null/low
     * guest pointers merely because the RAM backing starts at offset zero. */
    if (guest_address < NFSC_XBOX_GUEST_PAGE_SIZE)
        return 0;

    ram_span = resolver->ram->layout.guest_span_size;
    if ((uint64_t)guest_address < ram_span) {
        if (nfsc_guest_ram_resolve(&resolver->ram->layout, guest_address,
                requested > UINT32_MAX ? UINT32_MAX : (uint32_t)requested,
                &physical_offset, &ram_contiguous, &mirror_index) !=
                NFSC_GUEST_RAM_OK)
            return 0;
        (void)physical_offset;
        (void)mirror_index;
        if ((uint64_t)guest_address + ram_contiguous > ram_span)
            return 0;
        *host_address = (unsigned char *)resolver->ram->span_base +
                        (size_t)guest_address;
        *contiguous_size = ram_contiguous;
        return 1;
    }

    for (uint32_t i = 0; i < NFSC_GUEST_VMA_MAX_REGIONS; ++i) {
        nfsc_guest_vma_region *region = &resolver->regions[i];
        uint64_t end, offset;
        uint8_t required = access == NFSC_GUEST_ACCESS_READ
            ? NFSC_GUEST_VMA_READ : NFSC_GUEST_VMA_WRITE;
        size_t available;
        if (!region->active ||
            !(region->permissions & required))
            continue;
        end = (uint64_t)region->guest_base + region->size;
        if ((uint64_t)guest_address < region->guest_base ||
            (uint64_t)guest_address >= end)
            continue;
        offset = (uint64_t)guest_address - region->guest_base;
        available = region->size - (size_t)offset;
        *host_address = (unsigned char *)region->host_base + (size_t)offset;
        *contiguous_size = requested < available ? requested : available;
        return 1;
    }
    return 0;
}

void nfsc_guest_memory_resolver_get_ops(nfsc_guest_memory_access_ops *ops)
{
    if (ops)
        ops->resolve = nfsc_guest_memory_resolver_resolve;
}
