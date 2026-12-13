#ifndef NFSC_XBOX_NT_THUNK_H
#define NFSC_XBOX_NT_THUNK_H

#include "nfsc_xbox_nt_dispatch.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_XBOX_KERNEL_THUNK_VA_BASE UINT32_C(0xFE000000)
#define NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS 378u
#define NFSC_XBOX_XBE_ORDINAL_FLAG UINT32_C(0x80000000)

typedef struct nfsc_xbox_nt_thunk_map {
    uint32_t count;
    uint32_t ordinals[NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS];
} nfsc_xbox_nt_thunk_map;

/* Build before the runtime rewrites XBE ordinal entries to synthetic VAs.
 * A zero entry is retained as an unexported slot; nonzero entries must carry
 * the XBE ordinal flag. */
int nfsc_xbox_nt_thunk_map_init(
    nfsc_xbox_nt_thunk_map *map,
    const nfsc_guest_memory_access_context *memory,
    uint32_t guest_thunk_table, uint32_t slot_count);

/* Return the exact stack-argument count for a supported file export. Returns
 * 0 for an unknown/unimplemented ordinal or malformed synthetic target. */
int nfsc_xbox_nt_thunk_argument_count(
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    size_t *arg_count);

/* Route a synthetic kernel thunk VA to the file-export dispatcher. guest_esp
 * must point at argument zero, after the synthetic call return was consumed. */
nfsc_ntstatus nfsc_xbox_nt_dispatch_synthetic_thunk(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    uint32_t guest_esp, size_t arg_count);

/* Same route, deriving the stack argument count from the audited ordinal map. */
nfsc_ntstatus nfsc_xbox_nt_dispatch_synthetic_thunk_auto(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    uint32_t guest_esp);

#ifdef __cplusplus
}
#endif
#endif
