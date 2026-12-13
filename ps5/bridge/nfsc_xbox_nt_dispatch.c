#include "nfsc_xbox_nt_dispatch.h"

nfsc_ntstatus nfsc_xbox_nt_dispatch_file(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t ordinal, const uint32_t *args, size_t arg_count)
{
    if (!fs || !args)
        return NFSC_STATUS_INVALID_PARAMETER;

    switch (ordinal) {
    case NFSC_XBOX_ORD_NT_CREATE_FILE:
        if (arg_count != 9)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_create_file_guest_abi(fs, memory,
            args[0], args[1], args[2], args[3], args[4],
            args[5], args[6], args[7], args[8]);

    case NFSC_XBOX_ORD_NT_OPEN_FILE:
        if (arg_count != 6)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_create_file_guest_abi(fs, memory,
            args[0], args[1], args[2], args[3], 0,
            0, args[4], NFSC_FILE_OPEN, args[5]);

    case NFSC_XBOX_ORD_NT_CLOSE:
        if (arg_count != 1)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_close_guest(fs, args[0]);

    case NFSC_XBOX_ORD_NT_FLUSH_BUFFERS_FILE:
        if (arg_count != 2)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_flush_buffers_file_guest(fs, memory,
            args[0], args[1]);

    case NFSC_XBOX_ORD_NT_READ_FILE:
    case NFSC_XBOX_ORD_NT_WRITE_FILE:
        if (arg_count != 8)
            return NFSC_STATUS_INVALID_PARAMETER;
        /* This adapter is synchronous. Event/APC completion is not silently
         * discarded because callers may depend on its signaling semantics. */
        if (args[1] || args[2] || args[3]) {
            if (memory && args[4]) {
                nfsc_xbox_abi_io_status_block iosb;
                iosb.status_or_pointer = NFSC_STATUS_NOT_IMPLEMENTED;
                iosb.information = 0;
                if (nfsc_guest_memory_copy_to(memory, args[4], &iosb,
                        sizeof(iosb)) != NFSC_GUEST_ACCESS_OK)
                    return NFSC_STATUS_INVALID_PARAMETER;
            }
            return NFSC_STATUS_NOT_IMPLEMENTED;
        }
        if (ordinal == NFSC_XBOX_ORD_NT_READ_FILE)
            return nfsc_xbox_nt_read_file_guest(fs, memory,
                args[0], args[5], args[6], args[7], args[4]);
        return nfsc_xbox_nt_write_file_guest(fs, memory,
            args[0], args[5], args[6], args[7], args[4]);

    case NFSC_XBOX_ORD_NT_QUERY_FULL_ATTRIBUTES_FILE:
        if (arg_count != 2)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_query_full_attributes_file_guest(fs, memory,
            args[0], args[1]);

    case NFSC_XBOX_ORD_NT_QUERY_INFORMATION_FILE:
        if (arg_count != 5)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_query_information_file_guest(fs, memory,
            args[0], args[4], args[2], args[3], args[1]);

    case NFSC_XBOX_ORD_NT_SET_INFORMATION_FILE:
        if (arg_count != 5)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_set_information_file_guest(fs, memory,
            args[0], args[4], args[2], args[3], args[1]);

    case NFSC_XBOX_ORD_NT_QUERY_VOLUME_INFORMATION_FILE:
        if (arg_count != 5)
            return NFSC_STATUS_INVALID_PARAMETER;
        return nfsc_xbox_nt_query_volume_information_file_guest(fs, memory,
            args[0], args[4], args[2], args[3], args[1]);

    default:
        return NFSC_STATUS_NOT_IMPLEMENTED;
    }
}

nfsc_ntstatus nfsc_xbox_nt_dispatch_file_stack(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t ordinal, uint32_t guest_esp, size_t arg_count)
{
    uint32_t args[9];
    size_t bytes;
    if (!fs || !memory || arg_count == 0 ||
        arg_count > sizeof(args) / sizeof(args[0]))
        return NFSC_STATUS_INVALID_PARAMETER;
    bytes = arg_count * sizeof(args[0]);
    if (nfsc_guest_memory_copy_from(memory, args, guest_esp, bytes) !=
        NFSC_GUEST_ACCESS_OK)
        return NFSC_STATUS_INVALID_PARAMETER;
    return nfsc_xbox_nt_dispatch_file(fs, memory, ordinal, args, arg_count);
}
