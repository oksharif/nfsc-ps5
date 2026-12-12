#ifndef NFSC_GUEST_RAM_MAP_H
#define NFSC_GUEST_RAM_MAP_H

#include "nfsc_guest_ram.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_GUEST_RAM_MAX_MIRRORS 28u
#define NFSC_GUEST_RAM_MAX_VIEWS (NFSC_GUEST_RAM_MAX_MIRRORS + 1u)

typedef struct nfsc_guest_ram_map_ops {
    int (*reserve_span)(void *context, size_t size, size_t alignment,
                        void **span_base);
    int (*create_backing)(void *context, size_t size, void **backing);
    /* Map backing offset zero at requested_address. On success, mapped_address
     * must equal requested_address. Failure must leave no mapping behind. */
    int (*map_view)(void *context, void *backing, size_t backing_offset,
                    size_t size, void *requested_address,
                    void **mapped_address);
    /* Remove the view but keep its address reserved until release_span. */
    int (*unmap_view)(void *context, void *mapped_address, size_t size);
    int (*release_span)(void *context, void *span_base, size_t size);
    void (*destroy_backing)(void *context, void *backing);
} nfsc_guest_ram_map_ops;

typedef struct nfsc_guest_ram_map {
    nfsc_guest_ram_layout layout;
    nfsc_guest_ram_map_ops host;
    void *host_context;
    void *span_base;
    void *backing;
    void *views[NFSC_GUEST_RAM_MAX_VIEWS];
    size_t host_page_size;
    uint32_t mapped_count;
    uint8_t span_reserved;
    uint8_t backing_created;
} nfsc_guest_ram_map;

/* Transactionally reserve a contiguous guest span and map the primary RAM
 * view plus all mirrors to one shared backing object. host_page_size is
 * supplied by the concrete backend and must be a power of two. */
nfsc_guest_ram_result nfsc_guest_ram_map_init(
    nfsc_guest_ram_map *mapping, const nfsc_guest_ram_map_ops *host,
    void *host_context, uint32_t ram_size, uint32_t mirror_count,
    size_t host_page_size);

/* Tear down views in reverse order, release the reservation, then destroy
 * backing. On a host cleanup failure, state is retained so shutdown can retry. */
nfsc_guest_ram_result nfsc_guest_ram_map_shutdown(
    nfsc_guest_ram_map *mapping);

#ifdef __cplusplus
}
#endif
#endif
