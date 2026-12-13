#ifndef NFSC_XBOX_NT_BRIDGE_H
#define NFSC_XBOX_NT_BRIDGE_H

#include "nfsc_guest_memory_access.h"
#include "nfsc_xbox_nt_file.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Guest-facing synchronous bridges. All guest buffers and IOSBs are accessed
 * through the validated guest-memory resolver, never by pointer casting. */
/* Xbox NtQueryFullAttributesFile: args are guest OBJECT_ATTRIBUTES32 and
 * guest FILE_NETWORK_OPEN_INFORMATION32 output. No IOSB is part of this ABI. */
nfsc_ntstatus nfsc_xbox_nt_query_full_attributes_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_object_attributes, uint32_t guest_information_buffer);

nfsc_ntstatus nfsc_xbox_nt_close_guest(
    nfsc_xbox_fs *fs, nfsc_xbox_handle handle);

nfsc_ntstatus nfsc_xbox_nt_flush_buffers_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_set_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_create_file_guest_abi(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_handle_out, uint32_t desired_access,
    uint32_t guest_object_attributes, uint32_t guest_iosb_address,
    uint32_t guest_allocation_size, uint32_t file_attributes,
    uint32_t share_access, uint32_t disposition, uint32_t create_options);

nfsc_ntstatus nfsc_xbox_nt_create_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_handle_out, uint32_t desired_access,
    uint32_t guest_object_attributes, uint32_t disposition,
    uint32_t host_mode, uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_read_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_buffer_address,
    uint32_t length, uint32_t guest_offset_address,
    uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_write_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_buffer_address,
    uint32_t length, uint32_t guest_offset_address,
    uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_query_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address);

nfsc_ntstatus nfsc_xbox_nt_query_volume_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address);

#ifdef __cplusplus
}
#endif
#endif
