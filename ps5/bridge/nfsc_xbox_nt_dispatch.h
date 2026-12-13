#ifndef NFSC_XBOX_NT_DISPATCH_H
#define NFSC_XBOX_NT_DISPATCH_H

#include "nfsc_xbox_nt_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox kernel export ordinals verified against the pinned Carbon recompilation
 * bridge contract. These are export ordinals, not host function pointers. */
enum nfsc_xbox_nt_file_ordinal {
    NFSC_XBOX_ORD_NT_CLOSE = 187,
    NFSC_XBOX_ORD_NT_CREATE_FILE = 190,
    NFSC_XBOX_ORD_NT_FLUSH_BUFFERS_FILE = 198,
    NFSC_XBOX_ORD_NT_OPEN_FILE = 202,
    NFSC_XBOX_ORD_NT_QUERY_FULL_ATTRIBUTES_FILE = 210,
    NFSC_XBOX_ORD_NT_QUERY_INFORMATION_FILE = 211,
    NFSC_XBOX_ORD_NT_QUERY_VOLUME_INFORMATION_FILE = 218,
    NFSC_XBOX_ORD_NT_READ_FILE = 219,
    NFSC_XBOX_ORD_NT_SET_INFORMATION_FILE = 226,
    NFSC_XBOX_ORD_NT_WRITE_FILE = 236
};

/* Dispatch one synchronous file-kernel export. args contains 32-bit Xbox
 * stack arguments in declaration order. arg_count must match the export ABI.
 * Event/APC-based asynchronous I/O is explicitly unsupported. */
nfsc_ntstatus nfsc_xbox_nt_dispatch_file_stack(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t ordinal, uint32_t guest_esp, size_t arg_count);

nfsc_ntstatus nfsc_xbox_nt_dispatch_file(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t ordinal, const uint32_t *args, size_t arg_count);

#ifdef __cplusplus
}
#endif
#endif
