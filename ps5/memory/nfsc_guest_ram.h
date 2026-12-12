#ifndef NFSC_GUEST_RAM_H
#define NFSC_GUEST_RAM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct nfsc_guest_ram_layout {
    uint32_t ram_size;
    uint32_t mirror_count;
    uint64_t guest_span_size;
} nfsc_guest_ram_layout;

typedef enum nfsc_guest_ram_result {
    NFSC_GUEST_RAM_OK = 0,
    NFSC_GUEST_RAM_INVALID_ARGUMENT,
    NFSC_GUEST_RAM_OUT_OF_RANGE,
    NFSC_GUEST_RAM_HOST_FAILURE
} nfsc_guest_ram_result;

/* Describe the Xbox RAM window. mirror_count is the number of additional
 * views after the primary RAM view. The layout is address metadata only:
 * the platform backend must map every view to the same physical backing. */
nfsc_guest_ram_result nfsc_guest_ram_layout_init(
    nfsc_guest_ram_layout *layout, uint32_t ram_size,
    uint32_t mirror_count);

/* Resolve one guest address into a physical RAM offset. contiguous_size is
 * capped at the next RAM-wrap boundary; callers split accesses that cross
 * that boundary and resolve the following guest address separately. */
nfsc_guest_ram_result nfsc_guest_ram_resolve(
    const nfsc_guest_ram_layout *layout, uint32_t guest_address,
    uint32_t requested_size, uint32_t *physical_offset,
    uint32_t *contiguous_size, uint32_t *mirror_index);

#ifdef __cplusplus
}
#endif
#endif
