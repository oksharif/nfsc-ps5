#include "nfsc_guest_memory_host.h"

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

nfsc_guest_mem_status nfsc_guest_mem_reserve(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection, int commit_now)
{
    uint32_t base, size, i, free_slot = NFSC_GUEST_MEM_MAX_RESERVATIONS;
    nfsc_guest_mem_region *r;
    if (!m || nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_RESERVATION, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;
    /* This manager handles explicit extended-VM requests only. Physical RAM
     * and its mirror aliases belong to the Xbox RAM mapper, never this host
     * reservation table. Reject any overlap with the complete alias window. */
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
    if (!m->host.reserve(m->host_context, base, size))
        return NFSC_GUEST_MEM_NO_MEMORY;

    if (commit_now && !m->host.commit(m->host_context, base, size, protection)) {
        (void)m->host.release(m->host_context, base, size);
        return NFSC_GUEST_MEM_HOST_FAILURE;
    }

    r = &m->regions[free_slot];
    r->base = base;
    r->size = size;
    r->protection = commit_now ? protection : 0;
    r->used = 1;
    return NFSC_GUEST_MEM_SUCCESS;
}

nfsc_guest_mem_status nfsc_guest_mem_commit(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection)
{
    uint32_t base, size;
    if (!m || nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_COMMIT, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;
    if (!find_containing(m, base, size))
        return NFSC_GUEST_MEM_NOT_RESERVED;
    return m->host.commit(m->host_context, base, size, protection)
        ? NFSC_GUEST_MEM_SUCCESS : NFSC_GUEST_MEM_HOST_FAILURE;
}

nfsc_guest_mem_status nfsc_guest_mem_free(
    nfsc_guest_mem_manager *m, uint32_t requested_base,
    uint32_t requested_size, int release_all)
{
    uint32_t base, size, i;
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
                memset(r, 0, sizeof(*r));
                return NFSC_GUEST_MEM_SUCCESS;
            }
        }
        return NFSC_GUEST_MEM_NOT_RESERVED;
    }

    if (requested_size == 0 ||
        nfsc_guest_range_normalize(requested_base, requested_size,
            NFSC_GUEST_RANGE_COMMIT, &base, &size) != NFSC_GUEST_RANGE_OK)
        return NFSC_GUEST_MEM_INVALID;
    if (!find_containing(m, base, size))
        return NFSC_GUEST_MEM_NOT_RESERVED;
    return m->host.decommit(m->host_context, base, size)
        ? NFSC_GUEST_MEM_SUCCESS : NFSC_GUEST_MEM_HOST_FAILURE;
}
