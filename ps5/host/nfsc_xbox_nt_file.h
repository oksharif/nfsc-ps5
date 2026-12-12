#ifndef NFSC_XBOX_NT_FILE_H
#define NFSC_XBOX_NT_FILE_H
#include <stdint.h>
#include "nfsc_xbox_fs.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef uint32_t nfsc_ntstatus;
#define NFSC_STATUS_SUCCESS                 UINT32_C(0x00000000)
#define NFSC_STATUS_UNSUCCESSFUL            UINT32_C(0xC0000001)
#define NFSC_STATUS_NOT_IMPLEMENTED         UINT32_C(0xC0000002)
#define NFSC_STATUS_INVALID_HANDLE          UINT32_C(0xC0000008)
#define NFSC_STATUS_INVALID_PARAMETER       UINT32_C(0xC000000D)
#define NFSC_STATUS_END_OF_FILE             UINT32_C(0xC0000011)
#define NFSC_STATUS_ACCESS_DENIED           UINT32_C(0xC0000022)
#define NFSC_STATUS_OBJECT_NAME_NOT_FOUND   UINT32_C(0xC0000034)
#define NFSC_STATUS_OBJECT_NAME_COLLISION   UINT32_C(0xC0000035)
#define NFSC_STATUS_OBJECT_PATH_NOT_FOUND   UINT32_C(0xC000003A)
#define NFSC_STATUS_DISK_FULL               UINT32_C(0xC000007F)
#define NFSC_STATUS_INFO_LENGTH_MISMATCH     UINT32_C(0xC0000004)
#define NFSC_STATUS_INSUFFICIENT_RESOURCES  UINT32_C(0xC000009A)
enum { NFSC_FILE_SUPERSEDE=0, NFSC_FILE_OPEN=1, NFSC_FILE_CREATE=2,
       NFSC_FILE_OPEN_IF=3, NFSC_FILE_OVERWRITE=4, NFSC_FILE_OVERWRITE_IF=5 };
/* Supported FILE_INFORMATION_CLASS values (Xbox/NT numbering). */
enum {
    NFSC_FILE_BASIC_INFORMATION=4,
    NFSC_FILE_STANDARD_INFORMATION=5,
    NFSC_FILE_POSITION_INFORMATION=14,
    NFSC_FILE_END_OF_FILE_INFORMATION=20,
    NFSC_FILE_NETWORK_OPEN_INFORMATION=34,
    NFSC_FILE_FS_SIZE_INFORMATION=3
};
#define NFSC_FILE_ATTRIBUTE_READONLY  UINT32_C(0x00000001)
#define NFSC_FILE_ATTRIBUTE_HIDDEN    UINT32_C(0x00000002)
#define NFSC_FILE_ATTRIBUTE_DIRECTORY UINT32_C(0x00000010)
#define NFSC_FILE_ATTRIBUTE_ARCHIVE   UINT32_C(0x00000020)
#define NFSC_FILE_ATTRIBUTE_NORMAL    UINT32_C(0x00000080)
#define NFSC_GENERIC_READ       UINT32_C(0x80000000)
#define NFSC_GENERIC_WRITE      UINT32_C(0x40000000)
#define NFSC_GENERIC_ALL        UINT32_C(0x10000000)
#define NFSC_FILE_READ_DATA     UINT32_C(0x00000001)
#define NFSC_FILE_WRITE_DATA    UINT32_C(0x00000002)
#define NFSC_FILE_APPEND_DATA   UINT32_C(0x00000004)
#define NFSC_IO_OPENED  UINT64_C(1)
#define NFSC_IO_CREATED UINT64_C(2)
#define NFSC_IO_OVERWRITTEN UINT64_C(3)
typedef struct nfsc_xbox_io_status_block {
    nfsc_ntstatus status;
    uint64_t information;
} nfsc_xbox_io_status_block;
typedef struct nfsc_xbox_file_basic_information {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    uint32_t file_attributes;
    uint32_t reserved;
} nfsc_xbox_file_basic_information;
typedef struct nfsc_xbox_file_standard_information {
    int64_t allocation_size, end_of_file;
    uint32_t number_of_links;
    uint8_t delete_pending, directory;
    uint16_t reserved;
} nfsc_xbox_file_standard_information;
typedef struct nfsc_xbox_file_position_information { int64_t current_byte_offset; } nfsc_xbox_file_position_information;
typedef struct nfsc_xbox_file_network_open_information {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    int64_t allocation_size, end_of_file;
    uint32_t file_attributes;
    uint32_t reserved;
} nfsc_xbox_file_network_open_information;
typedef struct nfsc_xbox_file_end_of_file_information { int64_t end_of_file; } nfsc_xbox_file_end_of_file_information;
typedef struct nfsc_xbox_file_fs_size_information {
    int64_t total_allocation_units, available_allocation_units;
    uint32_t sectors_per_allocation_unit, bytes_per_sector;
} nfsc_xbox_file_fs_size_information;
/* Explicit 32-bit Xbox guest ABI. Never cast these to host adapter structs. */
#ifndef NFSC_XBOX_ABI_TYPES_DEFINED
#define NFSC_XBOX_ABI_TYPES_DEFINED
typedef struct nfsc_xbox_abi_io_status_block {
    uint32_t status_or_pointer;
    uint32_t information;
} nfsc_xbox_abi_io_status_block;
typedef struct nfsc_xbox_abi_file_basic_information {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    uint32_t file_attributes;
} nfsc_xbox_abi_file_basic_information;
typedef struct nfsc_xbox_abi_file_standard_information {
    int64_t allocation_size, end_of_file;
    uint32_t number_of_links;
    uint8_t delete_pending, directory;
} nfsc_xbox_abi_file_standard_information;
typedef struct nfsc_xbox_abi_file_position_information {
    int64_t current_byte_offset;
} nfsc_xbox_abi_file_position_information;
typedef struct nfsc_xbox_abi_file_network_open_information {
    int64_t creation_time, last_access_time, last_write_time, change_time;
    int64_t allocation_size, end_of_file;
    uint32_t file_attributes;
} nfsc_xbox_abi_file_network_open_information;
typedef struct nfsc_xbox_abi_file_fs_size_information {
    int64_t total_allocation_units, available_allocation_units;
    uint32_t sectors_per_allocation_unit, bytes_per_sector;
} nfsc_xbox_abi_file_fs_size_information;
#endif

struct nfsc_xbox_create_plan { int host_flags; int host_mode; };
int nfsc_xbox_create_plan(uint32_t desired_access, uint32_t disposition,
                          uint32_t host_mode, struct nfsc_xbox_create_plan *plan);
nfsc_ntstatus nfsc_ntstatus_from_errno(int error_number);
/* Guest ABI conversion: these routines copy fields; they never expose host structs. */
int nfsc_xbox_abi_write_iosb(nfsc_xbox_abi_io_status_block *guest,
    const nfsc_xbox_io_status_block *host);
int nfsc_xbox_abi_file_basic_from_host(nfsc_xbox_abi_file_basic_information *guest,
    const nfsc_xbox_file_basic_information *host);
int nfsc_xbox_abi_file_standard_from_host(nfsc_xbox_abi_file_standard_information *guest,
    const nfsc_xbox_file_standard_information *host);
int nfsc_xbox_abi_file_position_from_host(nfsc_xbox_abi_file_position_information *guest,
    const nfsc_xbox_file_position_information *host);
int nfsc_xbox_abi_file_network_open_from_host(nfsc_xbox_abi_file_network_open_information *guest,
    const nfsc_xbox_file_network_open_information *host);
int nfsc_xbox_abi_file_fs_size_from_host(nfsc_xbox_abi_file_fs_size_information *guest,
    const nfsc_xbox_file_fs_size_information *host);

nfsc_ntstatus nfsc_xbox_nt_create_file(nfsc_xbox_fs *fs, nfsc_xbox_handle *out,
    const char *xbox_path, uint32_t desired_access, uint32_t disposition,
    uint32_t mode, nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_read_file(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
    void *buffer, uint32_t length, const int64_t *offset,
    nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_write_file(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
    const void *buffer, uint32_t length, const int64_t *offset,
    nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_query_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle handle, uint32_t information_class, void *buffer,
    uint32_t buffer_length, nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_set_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle handle, uint32_t information_class, const void *buffer,
    uint32_t buffer_length, nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_query_volume_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle handle, uint32_t information_class, void *buffer,
    uint32_t buffer_length, nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_flush_buffers_file(nfsc_xbox_fs *fs, nfsc_xbox_handle handle, nfsc_xbox_io_status_block *iosb);
nfsc_ntstatus nfsc_xbox_nt_close(nfsc_xbox_fs *fs,nfsc_xbox_handle handle);
#ifdef __cplusplus
}
#endif
#endif
