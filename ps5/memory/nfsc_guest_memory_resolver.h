#ifndef NFSC_GUEST_MEMORY_RESOLVER_H
#define NFSC_GUEST_MEMORY_RESOLVER_H

#include "nfsc_guest_memory.h"
#include "nfsc_guest_memory_access.h"
#include "nfsc_guest_ram_map.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_GUEST_VMA_MAX_REGIONS 128u
#define NFSC_GUEST_VMA_READ  0x01u
#define NFSC_GUEST_VMA_WRITE 0x02u

typedef struct nfsc_guest_vma_region {
    uint32_t guest_base;
    uint32_t size;
    void *host_base;
    uint8_t permissions;
    uint8_t active;
} nfsc_guest_vma_region;

typedef struct nfsc_guest_memory_resolver {
    const nfsc_guest_ram_map *ram;
    nfsc_guest_vma_region regions[NFSC_GUEST_VMA_MAX_REGIONS];
    uint32_t region_count;
} nfsc_guest_memory_resolver;

/* RAM mapping must already be live. VMA regions are registered only after the
 * platform has successfully mapped their host backing at host_base. */
int nfsc_guest_memory_resolver_init(
    nfsc_guest_memory_resolver *resolver,
    const nfsc_guest_ram_map *ram);
int nfsc_guest_memory_resolver_add_vma(
    nfsc_guest_memory_resolver *resolver, uint32_t guest_base,
    uint32_t size, void *host_base, uint8_t permissions);
int nfsc_guest_memory_resolver_remove_vma(
    nfsc_guest_memory_resolver *resolver, uint32_t guest_base);
void nfsc_guest_memory_resolver_get_ops(nfsc_guest_memory_access_ops *ops);

/* Resolver callback contract; normally installed via get_ops(). */
int nfsc_guest_memory_resolver_resolve(
    void *context, uint32_t guest_address, size_t requested,
    nfsc_guest_memory_access access, void **host_address,
    size_t *contiguous_size);

#ifdef __cplusplus
}
#endif
#endif
