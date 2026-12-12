#ifndef NFSC_GUEST_MEMORY_H
#define NFSC_GUEST_MEMORY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox guest virtual-memory rules. These are guest granules, not PS5 host
 * page sizes. The PS5 adapter must separately query/obey host page geometry. */
#define NFSC_XBOX_GUEST_PAGE_SIZE 4096u
#define NFSC_XBOX_RESERVE_GRANULARITY 65536u
#define NFSC_XBOX_USER_TOP 0x7FFE0000u

typedef enum nfsc_guest_range_result {
    NFSC_GUEST_RANGE_OK = 0,
    NFSC_GUEST_RANGE_ZERO_SIZE,
    NFSC_GUEST_RANGE_OVERFLOW,
    NFSC_GUEST_RANGE_OUT_OF_USER_SPACE,
    NFSC_GUEST_RANGE_INVALID_ARGUMENT,
    NFSC_GUEST_RANGE_ALIASED_RAM
} nfsc_guest_range_result;

typedef enum nfsc_guest_range_kind {
    NFSC_GUEST_RANGE_RESERVATION = 0,
    NFSC_GUEST_RANGE_COMMIT = 1
} nfsc_guest_range_kind;

/* Normalize a guest request using Xbox semantics:
 * - reservation base rounds down to 64 KiB;
 * - commit base rounds down to 4 KiB;
 * - end rounds up to 4 KiB;
 * - arithmetic is checked in 64 bits before narrowing.
 * This function does not allocate or map host memory. */
nfsc_guest_range_result nfsc_guest_range_normalize(
    uint32_t requested_base,
    uint32_t requested_size,
    nfsc_guest_range_kind kind,
    uint32_t *normalized_base,
    uint32_t *normalized_size);

/* Returns true when an explicit address falls in the Xbox RAM mirror alias
 * window [ram_size, ram_size * (1 + mirror_count)). Such addresses must not
 * be treated as independent backing memory by the PS5 adapter. */
int nfsc_guest_address_is_ram_alias(
    uint32_t address, uint32_t ram_size, uint32_t mirror_count);

#ifdef __cplusplus
}
#endif

#endif
