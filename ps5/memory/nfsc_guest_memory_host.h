#ifndef NFSC_GUEST_MEMORY_HOST_H
#define NFSC_GUEST_MEMORY_HOST_H

#include "nfsc_guest_memory.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_GUEST_MEM_MAX_RESERVATIONS 128u

typedef enum nfsc_guest_mem_status {
    NFSC_GUEST_MEM_SUCCESS = 0,
    NFSC_GUEST_MEM_INVALID,
    NFSC_GUEST_MEM_CONFLICT,
    NFSC_GUEST_MEM_NO_MEMORY,
    NFSC_GUEST_MEM_NOT_RESERVED,
    NFSC_GUEST_MEM_HOST_FAILURE,
    NFSC_GUEST_MEM_TABLE_FULL
} nfsc_guest_mem_status;

/* Host callbacks are deliberately SDK-neutral. A PS5 implementation must
 * provide fixed-address mappings and translate host errors to 0/1. */
typedef struct nfsc_guest_host_ops {
    int (*reserve)(void *context, uint32_t guest_base, uint32_t size);
    int (*commit)(void *context, uint32_t guest_base, uint32_t size,
                  uint32_t guest_protection);
    int (*decommit)(void *context, uint32_t guest_base, uint32_t size);
    int (*release)(void *context, uint32_t guest_base, uint32_t size);
} nfsc_guest_host_ops;

typedef struct nfsc_guest_mem_region {
    uint32_t base;
    uint32_t size;
    uint32_t protection;
    uint8_t used;
} nfsc_guest_mem_region;

typedef struct nfsc_guest_mem_manager {
    nfsc_guest_mem_region regions[NFSC_GUEST_MEM_MAX_RESERVATIONS];
    nfsc_guest_host_ops host;
    void *host_context;
    uint32_t ram_size;
    uint32_t mirror_count;
} nfsc_guest_mem_manager;

int nfsc_guest_mem_init(nfsc_guest_mem_manager *manager,
                        const nfsc_guest_host_ops *host,
                        void *host_context,
                        uint32_t ram_size,
                        uint32_t mirror_count);

/* Reserve at the normalized guest address. If commit_now is nonzero, commit
 * follows reserve; a failed commit rolls the host reservation back. */
nfsc_guest_mem_status nfsc_guest_mem_reserve(
    nfsc_guest_mem_manager *manager, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection, int commit_now);

/* Commit must be wholly contained in one existing reservation. */
nfsc_guest_mem_status nfsc_guest_mem_commit(
    nfsc_guest_mem_manager *manager, uint32_t requested_base,
    uint32_t requested_size, uint32_t protection);

/* release_all requires the exact reservation base. Otherwise decommit the
 * page-aligned subrange and keep the reservation metadata. */
nfsc_guest_mem_status nfsc_guest_mem_free(
    nfsc_guest_mem_manager *manager, uint32_t requested_base,
    uint32_t requested_size, int release_all);

#ifdef __cplusplus
}
#endif
#endif
