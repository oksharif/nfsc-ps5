#include "nfsc_xbox_nt_thunk.h"

#include <string.h>

int nfsc_xbox_nt_thunk_map_init(
    nfsc_xbox_nt_thunk_map *map,
    const nfsc_guest_memory_access_context *memory,
    uint32_t guest_thunk_table, uint32_t slot_count)
{
    uint32_t raw[NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS];
    if (!map || !memory || !guest_thunk_table || !slot_count ||
        slot_count > NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS)
        return 0;
    if (nfsc_guest_memory_copy_from(memory, raw, guest_thunk_table,
            (size_t)slot_count * sizeof(raw[0])) != NFSC_GUEST_ACCESS_OK)
        return 0;

    memset(map, 0, sizeof(*map));
    map->count = slot_count;
    for (uint32_t i = 0; i < slot_count; ++i) {
        if (raw[i] == 0) {
            map->ordinals[i] = 0;
            continue;
        }
        if ((raw[i] & NFSC_XBOX_XBE_ORDINAL_FLAG) == 0) {
            memset(map, 0, sizeof(*map));
            return 0;
        }
        map->ordinals[i] = raw[i] & ~NFSC_XBOX_XBE_ORDINAL_FLAG;
    }
    return 1;
}

nfsc_ntstatus nfsc_xbox_nt_dispatch_synthetic_thunk(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    uint32_t guest_esp, size_t arg_count)
{
    uint32_t delta, slot, ordinal;
    if (!fs || !memory || !map || !map->count ||
        map->count > NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS ||
        synthetic_target < NFSC_XBOX_KERNEL_THUNK_VA_BASE)
        return NFSC_STATUS_INVALID_PARAMETER;

    delta = synthetic_target - NFSC_XBOX_KERNEL_THUNK_VA_BASE;
    if ((delta & 3u) != 0)
        return NFSC_STATUS_INVALID_PARAMETER;
    slot = delta / 4u;
    if (slot >= map->count)
        return NFSC_STATUS_INVALID_PARAMETER;
    ordinal = map->ordinals[slot];
    if (ordinal == 0)
        return NFSC_STATUS_NOT_IMPLEMENTED;
    return nfsc_xbox_nt_dispatch_file_stack(fs, memory, ordinal,
                                             guest_esp, arg_count);
}
