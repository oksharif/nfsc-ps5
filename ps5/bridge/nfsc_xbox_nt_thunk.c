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

int nfsc_xbox_nt_thunk_argument_count(
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    size_t *arg_count)
{
    uint32_t delta, slot, ordinal;
    size_t count;

    if (!map || !arg_count || !map->count ||
        map->count > NFSC_XBOX_KERNEL_THUNK_MAX_SLOTS ||
        synthetic_target < NFSC_XBOX_KERNEL_THUNK_VA_BASE)
        return 0;

    delta = synthetic_target - NFSC_XBOX_KERNEL_THUNK_VA_BASE;
    if ((delta & 3u) != 0)
        return 0;
    slot = delta / 4u;
    if (slot >= map->count)
        return 0;

    ordinal = map->ordinals[slot];
    switch (ordinal) {
    case NFSC_XBOX_ORD_NT_CLOSE:
        count = 1;
        break;
    case NFSC_XBOX_ORD_NT_CREATE_FILE:
        count = 9;
        break;
    case NFSC_XBOX_ORD_NT_FLUSH_BUFFERS_FILE:
    case NFSC_XBOX_ORD_NT_OPEN_FILE:
        count = ordinal == NFSC_XBOX_ORD_NT_OPEN_FILE ? 6 : 2;
        break;
    case NFSC_XBOX_ORD_NT_QUERY_FULL_ATTRIBUTES_FILE:
        count = 2;
        break;
    case NFSC_XBOX_ORD_NT_QUERY_INFORMATION_FILE:
    case NFSC_XBOX_ORD_NT_QUERY_VOLUME_INFORMATION_FILE:
    case NFSC_XBOX_ORD_NT_SET_INFORMATION_FILE:
        count = 5;
        break;
    case NFSC_XBOX_ORD_NT_READ_FILE:
    case NFSC_XBOX_ORD_NT_WRITE_FILE:
        count = 8;
        break;
    default:
        return 0;
    }

    *arg_count = count;
    return 1;
}

nfsc_ntstatus nfsc_xbox_nt_dispatch_synthetic_thunk_auto(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    const nfsc_xbox_nt_thunk_map *map, uint32_t synthetic_target,
    uint32_t guest_esp)
{
    size_t arg_count;
    if (!nfsc_xbox_nt_thunk_argument_count(map, synthetic_target, &arg_count))
        return NFSC_STATUS_NOT_IMPLEMENTED;
    return nfsc_xbox_nt_dispatch_synthetic_thunk(fs, memory, map,
        synthetic_target, guest_esp, arg_count);
}
