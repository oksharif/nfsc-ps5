#include "nfsc_guest_memory_host.h"

#include <stdlib.h>
#include <string.h>

static int overlaps(uint32_t a, uint32_t as, uint32_t b, uint32_t bs)
{
    uint64_t ae = (uint64_t)a + as;
    uint64_t be = (uint64_t)b + bs;
    return (uint64_t)a < be && (uint64_t)b < ae;
}

static nfsc_guest_mem_region *find_containing(
    nfsc_guest_mem_manager *m, uint32_t base, uint32_t size)
{
    uint32_t i;
    uint64_t end = (uint64_t)base + size;
    for (i = 0; i < NFSC_GUEST_MEM_MAX_RESERVATIONS; ++i) {
        nfsc_guest_mem_region *r = &m->regions[i];
        if (r->used && base >= r->base &&
            end <= (uint64_t)r->base + r->size)
            return r;
    }
    return NULL;
}

static const nfsc_guest_mem_region *find_address(
    const nfsc_guest_mem_manager *m, uint32_t address)
{
    uint32_t i;
    for (i = 0; i < NFSC_GUEST_MEM_MAX_RESERVATIONS; ++i) {
        const nfsc_guest_mem_region *r = &m->regions[i];
        if (r->used && address >= r->base &&
            (uint64_t)address < (uint64_t)r->base + r->size)
            return r;
    }
    return NULL;
}

static void region_metadata_free(nfsc_guest_mem_region *r)
{
    free(r->page_states);
    free(r->page_protections);
    memset(r, 0, sizeof(*r));
}

int nfsc_guest_mem_init(nfsc_guest_mem_manager *m,
                        const nfsc_guest_host_ops *host,
                        void *context, uint32_t ram_size,
                        uint32_t mirror_count)
{
    if (!m || !host || !host->reserve || !host->commit ||
        !host->decommit || !host->release || !ram_size)
        return 0;
    memset(m, 0, sizeof(*m));
    m->host = *host;
    m->host_context = context;
    m->ram_size = ram_size;
    m->mirror_count = mirror_count;
    return 1;
}

void nfsc_guest_mem_destroy(nfsc_guest_mem_manager *m)
{
    uint32_t i;
    if (!m)
        return;
    for (i = 0; i < NFSC_GUEST_MEM_MAX_RESERVATIONS; ++i) {
        nfsc_guest_mem_region *r = &m->regions[i];
        if (!r->used)
            continue;
        (void)m->host.release(m->host_context, r->base, r->size);
        region_metadata_free(r);
    }
    memset(m, 0, sizeof(*m));
}

nfsc_guest_mem_status nfsc_guest_mem_reserve(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection, int commit_now)
{
    uint32_t base, size, i, free_slot = NFSC_GUEST_MEM_MAX_RESERVATIONS;
    uint32_t page_count;
    nfsc_guest_mem_region *r;
    uint8_t *states;
    uint32_t *protections;

    if (!m || nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_RESERVATION, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;

    /* This manager handles explicit extended-VM requests only. Physical RAM
     * and its mirror aliases belong to the Xbox RAM mapper. */
    if (base < m->ram_size)
        return NFSC_GUEST_MEM_INVALID;
    {
        uint64_t alias_end = (uint64_t)m->ram_size *
                             ((uint64_t)m->mirror_count + 1u);
        uint64_t request_end = (uint64_t)base + size;
        if ((uint64_t)base < alias_end && request_end > m->ram_size)
            return NFSC_GUEST_MEM_CONFLICT;
    }

    for (i = 0; i < NFSC_GUEST_MEM_MAX_RESERVATIONS; ++i) {
        r = &m->regions[i];
        if (!r->used && free_slot == NFSC_GUEST_MEM_MAX_RESERVATIONS)
            free_slot = i;
        if (r->used && overlaps(base, size, r->base, r->size))
            return NFSC_GUEST_MEM_CONFLICT;
    }
    if (free_slot == NFSC_GUEST_MEM_MAX_RESERVATIONS)
        return NFSC_GUEST_MEM_TABLE_FULL;

    page_count = size / NFSC_XBOX_GUEST_PAGE_SIZE;
    states = (uint8_t *)calloc(page_count, sizeof(*states));
    protections = (uint32_t *)calloc(page_count, sizeof(*protections));
    if (!states || !protections) {
        free(states);
        free(protections);
        return NFSC_GUEST_MEM_NO_MEMORY;
    }

    if (!m->host.reserve(m->host_context, base, size)) {
        free(states);
        free(protections);
        return NFSC_GUEST_MEM_NO_MEMORY;
    }

    r = &m->regions[free_slot];
    r->base = base;
    r->size = size;
    r->allocation_protection = protection;
    r->page_states = states;
    r->page_protections = protections;
    r->used = 1;

    if (commit_now) {
        if (!m->host.commit(m->host_context, base, size, protection)) {
            /* If rollback fails, retain the reservation in our table so it
             * remains visible and can be explicitly released by the caller. */
            if (m->host.release(m->host_context, base, size)) {
                region_metadata_free(r);
            } else {
                memset(states, NFSC_GUEST_MEM_PAGE_RESERVED, page_count);
            }
            return NFSC_GUEST_MEM_HOST_FAILURE;
        }
        memset(states, NFSC_GUEST_MEM_PAGE_COMMITTED, page_count);
        for (i = 0; i < page_count; ++i)
            protections[i] = protection;
    } else {
        memset(states, NFSC_GUEST_MEM_PAGE_RESERVED, page_count);
    }

    return NFSC_GUEST_MEM_SUCCESS;
}

nfsc_guest_mem_status nfsc_guest_mem_commit(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection)
{
    uint32_t base, size, first, count, i;
    nfsc_guest_mem_region *r;

    if (!m || nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_COMMIT, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;
    r = find_containing(m, base, size);
    if (!r)
        return NFSC_GUEST_MEM_NOT_RESERVED;

    if (!m->host.commit(m->host_context, base, size, protection))
        return NFSC_GUEST_MEM_HOST_FAILURE;

    first = (base - r->base) / NFSC_XBOX_GUEST_PAGE_SIZE;
    count = size / NFSC_XBOX_GUEST_PAGE_SIZE;
    for (i = first; i < first + count; ++i) {
        r->page_states[i] = NFSC_GUEST_MEM_PAGE_COMMITTED;
        r->page_protections[i] = protection;
    }
    return NFSC_GUEST_MEM_SUCCESS;
}

nfsc_guest_mem_status nfsc_guest_mem_free(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, int release_all)
{
    uint32_t base, size, i, first, count;
    nfsc_guest_mem_region *r;

    if (!m)
        return NFSC_GUEST_MEM_INVALID;
    if (release_all) {
        if (requested_size != 0)
            return NFSC_GUEST_MEM_INVALID;
        for (i = 0; i < NFSC_GUEST_MEM_MAX_RESERVATIONS; ++i) {
            r = &m->regions[i];
            if (r->used && r->base == requested_base) {
                if (!m->host.release(m->host_context, r->base, r->size))
                    return NFSC_GUEST_MEM_HOST_FAILURE;
                region_metadata_free(r);
                return NFSC_GUEST_MEM_SUCCESS;
            }
        }
        return NFSC_GUEST_MEM_NOT_RESERVED;
    }

    if (requested_size == 0 ||
        nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_COMMIT, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;
    r = find_containing(m, base, size);
    if (!r)
        return NFSC_GUEST_MEM_NOT_RESERVED;
    if (!m->host.decommit(m->host_context, base, size))
        return NFSC_GUEST_MEM_HOST_FAILURE;

    first = (base - r->base) / NFSC_XBOX_GUEST_PAGE_SIZE;
    count = size / NFSC_XBOX_GUEST_PAGE_SIZE;
    for (i = first; i < first + count; ++i) {
        r->page_states[i] = NFSC_GUEST_MEM_PAGE_RESERVED;
        r->page_protections[i] = 0;
    }
    return NFSC_GUEST_MEM_SUCCESS;
}

nfsc_guest_mem_status nfsc_guest_mem_query(
    const nfsc_guest_mem_manager *m, uint32_t address,
    nfsc_guest_mem_info *info)
{
    const nfsc_guest_mem_region *r;
    uint32_t page_base, index, first, last;
    uint8_t state;
    uint32_t protection;

    if (!m || !info)
        return NFSC_GUEST_MEM_INVALID;
    r = find_address(m, address);
    if (!r)
        return NFSC_GUEST_MEM_NOT_RESERVED;

    page_base = address & ~(NFSC_XBOX_GUEST_PAGE_SIZE - 1u);
    index = (page_base - r->base) / NFSC_XBOX_GUEST_PAGE_SIZE;
    state = r->page_states[index];
    protection = r->page_protections[index];

    first = index;
    while (first > 0 &&
           r->page_states[first - 1] == state &&
           r->page_protections[first - 1] == protection)
        --first;
    last = index + 1;
    while (last < r->size / NFSC_XBOX_GUEST_PAGE_SIZE &&
           r->page_states[last] == state &&
           r->page_protections[last] == protection)
        ++last;

    info->base_address = r->base + first * NFSC_XBOX_GUEST_PAGE_SIZE;
    info->allocation_base = r->base;
    info->allocation_protection = r->allocation_protection;
    info->region_size = (last - first) * NFSC_XBOX_GUEST_PAGE_SIZE;
    info->state = (nfsc_guest_mem_page_state)state;
    info->protection = protection;
    return NFSC_GUEST_MEM_SUCCESS;
}
