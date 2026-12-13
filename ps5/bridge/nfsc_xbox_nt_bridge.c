#include "nfsc_xbox_nt_bridge.h"

#include <string.h>
#include <stdint.h>

typedef union nfsc_file_host_buffer {
    nfsc_xbox_file_basic_information basic;
    nfsc_xbox_file_standard_information standard;
    nfsc_xbox_file_position_information position;
    nfsc_xbox_file_network_open_information network;
    nfsc_xbox_file_fs_size_information volume_size;
} nfsc_file_host_buffer;

typedef union nfsc_file_guest_buffer {
    nfsc_xbox_abi_file_basic_information basic;
    nfsc_xbox_abi_file_standard_information standard;
    nfsc_xbox_abi_file_position_information position;
    nfsc_xbox_abi_file_network_open_information network;
    nfsc_xbox_abi_file_fs_size_information volume_size;
} nfsc_file_guest_buffer;

static nfsc_ntstatus write_guest_iosb(
    const nfsc_guest_memory_access_context *memory, uint32_t guest_address,
    nfsc_ntstatus status, uint64_t information)
{
    nfsc_xbox_io_status_block host_iosb;
    nfsc_xbox_abi_io_status_block guest_iosb;

    host_iosb.status = status;
    host_iosb.information = information;
    if (nfsc_xbox_abi_write_iosb(&guest_iosb, &host_iosb) != 0)
        return NFSC_STATUS_INVALID_PARAMETER;
    if (nfsc_guest_memory_copy_to(memory, guest_address, &guest_iosb,
            sizeof(guest_iosb)) != NFSC_GUEST_ACCESS_OK)
        return NFSC_STATUS_INVALID_PARAMETER;
    return status;
}

#include <limits.h>

#define NFSC_GUEST_IO_CHUNK 16384u

static int validate_guest_range(
    const nfsc_guest_memory_access_context *memory, uint32_t address,
    size_t length, nfsc_guest_memory_access access)
{
    uint64_t end = (uint64_t)address + (uint64_t)length;
    size_t checked = 0;
    if (!memory || !memory->ops.resolve)
        return 0;
    if (!length)
        return 1;
    if (end > (uint64_t)UINT32_MAX + 1u)
        return 0;
    while (checked < length) {
        uint64_t current = (uint64_t)address + checked;
        size_t contiguous = 0;
        void *mapped = NULL;
        size_t remaining = length - checked;
        if (current > UINT32_MAX ||
            !memory->ops.resolve(memory->resolver_context,
                (uint32_t)current, remaining, access, &mapped,
                &contiguous) ||
            !mapped || !contiguous || contiguous > remaining)
            return 0;
        checked += contiguous;
    }
    return 1;
}

static nfsc_ntstatus guest_file_io(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_buffer_address,
    uint32_t length, uint32_t guest_offset_address,
    uint32_t guest_iosb_address, int is_write)
{
    unsigned char chunk[NFSC_GUEST_IO_CHUNK];
    nfsc_xbox_io_status_block host_iosb;
    int64_t base_offset = 0;
    int64_t explicit_offset = 0;
    uint64_t transferred = 0;
    nfsc_ntstatus status = NFSC_STATUS_SUCCESS;
    nfsc_guest_memory_access buffer_access = is_write
        ? NFSC_GUEST_ACCESS_READ : NFSC_GUEST_ACCESS_WRITE;

    if (!fs || !memory || !guest_iosb_address ||
        !validate_guest_range(memory, guest_iosb_address,
            sizeof(nfsc_xbox_abi_io_status_block), NFSC_GUEST_ACCESS_WRITE))
        return NFSC_STATUS_INVALID_PARAMETER;
    if ((length && !guest_buffer_address) ||
        !validate_guest_range(memory, guest_buffer_address, length,
            buffer_access))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);

    if (guest_offset_address) {
        if (!validate_guest_range(memory, guest_offset_address,
                sizeof(explicit_offset), NFSC_GUEST_ACCESS_READ) ||
            nfsc_guest_memory_copy_from(memory, &explicit_offset,
                guest_offset_address, sizeof(explicit_offset)) !=
                NFSC_GUEST_ACCESS_OK || explicit_offset < 0)
            return write_guest_iosb(memory, guest_iosb_address,
                                    NFSC_STATUS_INVALID_PARAMETER, 0);
        base_offset = explicit_offset;
    }

    memset(&host_iosb, 0, sizeof(host_iosb));
    while (transferred < length) {
        uint32_t amount = (uint32_t)((length - transferred) >
            NFSC_GUEST_IO_CHUNK ? NFSC_GUEST_IO_CHUNK :
            (length - transferred));
        int64_t current_offset;
        const int64_t *offset_pointer = NULL;

        if (guest_offset_address) {
            if (transferred > (uint64_t)INT64_MAX - (uint64_t)base_offset) {
                status = NFSC_STATUS_INVALID_PARAMETER;
                break;
            }
            current_offset = base_offset + (int64_t)transferred;
            offset_pointer = &current_offset;
        }

        if (is_write) {
            if (nfsc_guest_memory_copy_from(memory, chunk,
                    guest_buffer_address + (uint32_t)transferred,
                    amount) != NFSC_GUEST_ACCESS_OK) {
                status = NFSC_STATUS_INVALID_PARAMETER;
                break;
            }
            status = nfsc_xbox_nt_write_file(fs, handle, chunk, amount,
                offset_pointer, &host_iosb);
        } else {
            status = nfsc_xbox_nt_read_file(fs, handle, chunk, amount,
                offset_pointer, &host_iosb);
            if (status == NFSC_STATUS_SUCCESS && host_iosb.information) {
                if (host_iosb.information > amount ||
                    nfsc_guest_memory_copy_to(memory,
                        guest_buffer_address + (uint32_t)transferred,
                        chunk, (size_t)host_iosb.information) !=
                        NFSC_GUEST_ACCESS_OK) {
                    status = NFSC_STATUS_INVALID_PARAMETER;
                    break;
                }
            }
        }

        if (status == NFSC_STATUS_END_OF_FILE && transferred != 0) {
            status = NFSC_STATUS_SUCCESS;
            break;
        }
        if (status != NFSC_STATUS_SUCCESS)
            break;
        if (host_iosb.information > amount) {
            status = NFSC_STATUS_UNSUCCESSFUL;
            break;
        }
        transferred += host_iosb.information;
        if (host_iosb.information < amount || host_iosb.information == 0)
            break;
    }

    if (length == 0)
        status = NFSC_STATUS_SUCCESS;
    return write_guest_iosb(memory, guest_iosb_address, status, transferred);
}

typedef struct nfsc_guest_object_attributes32 {
    uint32_t root_directory;
    uint32_t object_name;
    uint32_t attributes;
} nfsc_guest_object_attributes32;

typedef struct nfsc_guest_ansi_string32 {
    uint16_t length;
    uint16_t maximum_length;
    uint32_t buffer;
} nfsc_guest_ansi_string32;

_Static_assert(sizeof(nfsc_guest_object_attributes32) == 12,
               "Xbox OBJECT_ATTRIBUTES32 size");
_Static_assert(sizeof(nfsc_guest_ansi_string32) == 8,
               "Xbox ANSI_STRING32 size");

nfsc_ntstatus nfsc_xbox_nt_close_guest(
    nfsc_xbox_fs *fs, nfsc_xbox_handle handle)
{
    if (!fs)
        return NFSC_STATUS_INVALID_PARAMETER;
    return nfsc_xbox_nt_close(fs, handle);
}

nfsc_ntstatus nfsc_xbox_nt_flush_buffers_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_iosb_address)
{
    nfsc_xbox_io_status_block host_iosb;
    nfsc_ntstatus status;
    if (!fs || !memory || !guest_iosb_address ||
        !validate_guest_range(memory, guest_iosb_address,
            sizeof(nfsc_xbox_abi_io_status_block), NFSC_GUEST_ACCESS_WRITE))
        return NFSC_STATUS_INVALID_PARAMETER;
    status = nfsc_xbox_nt_flush_buffers_file(fs, handle, &host_iosb);
    return write_guest_iosb(memory, guest_iosb_address, status,
                            host_iosb.information);
}

nfsc_ntstatus nfsc_xbox_nt_set_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address)
{
    nfsc_xbox_io_status_block host_iosb;
    nfsc_ntstatus status;
    int64_t value;

    if (!fs || !memory || !guest_iosb_address ||
        !validate_guest_range(memory, guest_iosb_address,
            sizeof(nfsc_xbox_abi_io_status_block), NFSC_GUEST_ACCESS_WRITE))
        return NFSC_STATUS_INVALID_PARAMETER;
    if (!guest_buffer_address ||
        !validate_guest_range(memory, guest_buffer_address,
            sizeof(value), NFSC_GUEST_ACCESS_READ))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);

    if (information_class != NFSC_FILE_POSITION_INFORMATION &&
        information_class != NFSC_FILE_END_OF_FILE_INFORMATION)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_NOT_IMPLEMENTED, 0);
    if (buffer_length < sizeof(value))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INFO_LENGTH_MISMATCH, 0);
    if (nfsc_guest_memory_copy_from(memory, &value, guest_buffer_address,
            sizeof(value)) != NFSC_GUEST_ACCESS_OK)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);

    if (information_class == NFSC_FILE_POSITION_INFORMATION) {
        nfsc_xbox_file_position_information position;
        position.current_byte_offset = value;
        status = nfsc_xbox_nt_set_information_file(fs, handle,
            information_class, &position, sizeof(position), &host_iosb);
    } else {
        nfsc_xbox_file_end_of_file_information eof;
        eof.end_of_file = value;
        status = nfsc_xbox_nt_set_information_file(fs, handle,
            information_class, &eof, sizeof(eof), &host_iosb);
    }
    return write_guest_iosb(memory, guest_iosb_address, status,
                            host_iosb.information);
}

nfsc_ntstatus nfsc_xbox_nt_create_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_handle_out, uint32_t desired_access,
    uint32_t guest_object_attributes, uint32_t disposition,
    uint32_t host_mode, uint32_t guest_iosb_address)
{
    nfsc_guest_object_attributes32 object_attributes;
    nfsc_guest_ansi_string32 object_name;
    nfsc_xbox_handle handle = 0;
    nfsc_xbox_io_status_block host_iosb;
    char path[NFSC_FS_PATH_CAPACITY];
    nfsc_ntstatus status;

    if (!fs || !memory || !guest_handle_out || !guest_object_attributes ||
        !guest_iosb_address ||
        !validate_guest_range(memory, guest_handle_out, sizeof(handle),
            NFSC_GUEST_ACCESS_WRITE) ||
        !validate_guest_range(memory, guest_iosb_address,
            sizeof(nfsc_xbox_abi_io_status_block), NFSC_GUEST_ACCESS_WRITE))
        return NFSC_STATUS_INVALID_PARAMETER;
    if (!validate_guest_range(memory, guest_object_attributes,
            sizeof(object_attributes), NFSC_GUEST_ACCESS_READ) ||
        nfsc_guest_memory_copy_from(memory, &object_attributes,
            guest_object_attributes, sizeof(object_attributes)) !=
            NFSC_GUEST_ACCESS_OK)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);

    /* Carbon's Xbox kernel contract uses ANSI_STRING, not UNICODE_STRING. */
    if (object_attributes.root_directory != 0 ||
        object_attributes.object_name == 0 ||
        (object_attributes.attributes & ~UINT32_C(0x40)) != 0 ||
        !validate_guest_range(memory, object_attributes.object_name,
            sizeof(object_name), NFSC_GUEST_ACCESS_READ) ||
        nfsc_guest_memory_copy_from(memory, &object_name,
            object_attributes.object_name, sizeof(object_name)) !=
            NFSC_GUEST_ACCESS_OK ||
        object_name.length == 0 ||
        object_name.length > object_name.maximum_length ||
        object_name.length >= sizeof(path) ||
        object_name.buffer == 0 ||
        !validate_guest_range(memory, object_name.buffer, object_name.length,
            NFSC_GUEST_ACCESS_READ) ||
        nfsc_guest_memory_copy_from(memory, path, object_name.buffer,
            object_name.length) != NFSC_GUEST_ACCESS_OK)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);

    if (memchr(path, '\0', object_name.length) != NULL)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INVALID_PARAMETER, 0);
    path[object_name.length] = '\0';

    status = nfsc_xbox_nt_create_file(fs, &handle, path, desired_access,
        disposition, host_mode & 0777u, &host_iosb);
    if (status == NFSC_STATUS_SUCCESS) {
        if (nfsc_guest_memory_copy_to(memory, guest_handle_out, &handle,
                sizeof(handle)) != NFSC_GUEST_ACCESS_OK) {
            (void)nfsc_xbox_nt_close(fs, handle);
            return write_guest_iosb(memory, guest_iosb_address,
                                    NFSC_STATUS_INVALID_PARAMETER, 0);
        }
    }
    return write_guest_iosb(memory, guest_iosb_address, status,
                            host_iosb.information);
}

nfsc_ntstatus nfsc_xbox_nt_create_file_guest_abi(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_handle_out, uint32_t desired_access,
    uint32_t guest_object_attributes, uint32_t guest_iosb_address,
    uint32_t guest_allocation_size, uint32_t file_attributes,
    uint32_t share_access, uint32_t disposition, uint32_t create_options)
{
    int64_t allocation_size;
    (void)share_access; /* Share arbitration is not implemented by this adapter. */

    if (!fs || !memory || !guest_iosb_address)
        return NFSC_STATUS_INVALID_PARAMETER;
    if (create_options & ~UINT32_C(0x70))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_NOT_IMPLEMENTED, 0);
    if ((create_options & UINT32_C(0x30)) == UINT32_C(0x30) ||
        (file_attributes & NFSC_FILE_ATTRIBUTE_DIRECTORY))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_NOT_IMPLEMENTED, 0);
    if (guest_allocation_size) {
        if (!validate_guest_range(memory, guest_allocation_size,
                sizeof(allocation_size), NFSC_GUEST_ACCESS_READ) ||
            nfsc_guest_memory_copy_from(memory, &allocation_size,
                guest_allocation_size, sizeof(allocation_size)) !=
                NFSC_GUEST_ACCESS_OK || allocation_size < 0)
            return write_guest_iosb(memory, guest_iosb_address,
                                    NFSC_STATUS_INVALID_PARAMETER, 0);
        /* Allocation size is a hint; the POSIX adapter does not promise
         * preallocation, and must not confuse it with end-of-file. */
    }
    return nfsc_xbox_nt_create_file_guest(fs, memory, guest_handle_out,
        desired_access, guest_object_attributes, disposition, 0600,
        guest_iosb_address);
}

nfsc_ntstatus nfsc_xbox_nt_read_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_buffer_address,
    uint32_t length, uint32_t guest_offset_address,
    uint32_t guest_iosb_address)
{
    return guest_file_io(fs, memory, handle, guest_buffer_address, length,
                         guest_offset_address, guest_iosb_address, 0);
}

nfsc_ntstatus nfsc_xbox_nt_write_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t guest_buffer_address,
    uint32_t length, uint32_t guest_offset_address,
    uint32_t guest_iosb_address)
{
    return guest_file_io(fs, memory, handle, guest_buffer_address, length,
                         guest_offset_address, guest_iosb_address, 1);
}

nfsc_ntstatus nfsc_xbox_nt_query_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address)
{
    nfsc_file_host_buffer host_buffer;
    nfsc_file_guest_buffer guest_buffer;
    nfsc_xbox_io_status_block host_iosb;
    nfsc_ntstatus status;
    size_t guest_size = 0;
    void *host_output = NULL;

    memset(&host_buffer, 0, sizeof(host_buffer));
    memset(&guest_buffer, 0, sizeof(guest_buffer));
    memset(&host_iosb, 0, sizeof(host_iosb));

    switch (information_class) {
    case NFSC_FILE_BASIC_INFORMATION:
        guest_size = sizeof(guest_buffer.basic);
        host_output = &host_buffer.basic;
        break;
    case NFSC_FILE_STANDARD_INFORMATION:
        guest_size = sizeof(guest_buffer.standard);
        host_output = &host_buffer.standard;
        break;
    case NFSC_FILE_POSITION_INFORMATION:
        guest_size = sizeof(guest_buffer.position);
        host_output = &host_buffer.position;
        break;
    case NFSC_FILE_NETWORK_OPEN_INFORMATION:
        guest_size = sizeof(guest_buffer.network);
        host_output = &host_buffer.network;
        break;
    default:
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_NOT_IMPLEMENTED, 0);
    }

    if (!fs || !memory || guest_buffer_address == 0 ||
        guest_iosb_address == 0)
        return NFSC_STATUS_INVALID_PARAMETER;
    if (buffer_length < guest_size)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INFO_LENGTH_MISMATCH, 0);

    status = nfsc_xbox_nt_query_information_file(fs, handle,
        information_class, host_output,
        (uint32_t)(information_class == NFSC_FILE_BASIC_INFORMATION
            ? sizeof(host_buffer.basic)
            : information_class == NFSC_FILE_STANDARD_INFORMATION
                ? sizeof(host_buffer.standard)
                : information_class == NFSC_FILE_POSITION_INFORMATION
                    ? sizeof(host_buffer.position)
                    : sizeof(host_buffer.network)),
        &host_iosb);

    if (status == NFSC_STATUS_SUCCESS) {
        int conversion = 0;
        switch (information_class) {
        case NFSC_FILE_BASIC_INFORMATION:
            conversion = nfsc_xbox_abi_file_basic_from_host(
                &guest_buffer.basic, &host_buffer.basic);
            break;
        case NFSC_FILE_STANDARD_INFORMATION:
            conversion = nfsc_xbox_abi_file_standard_from_host(
                &guest_buffer.standard, &host_buffer.standard);
            break;
        case NFSC_FILE_POSITION_INFORMATION:
            conversion = nfsc_xbox_abi_file_position_from_host(
                &guest_buffer.position, &host_buffer.position);
            break;
        case NFSC_FILE_NETWORK_OPEN_INFORMATION:
            conversion = nfsc_xbox_abi_file_network_open_from_host(
                &guest_buffer.network, &host_buffer.network);
            break;
        }
        if (conversion != 0 ||
            nfsc_guest_memory_copy_to(memory, guest_buffer_address,
                &guest_buffer, guest_size) != NFSC_GUEST_ACCESS_OK) {
            status = NFSC_STATUS_INVALID_PARAMETER;
            host_iosb.information = 0;
        } else {
            host_iosb.information = guest_size;
        }
    }

    return write_guest_iosb(memory, guest_iosb_address, status,
                            host_iosb.information);
}


#include <errno.h>
#include <limits.h>
#include <sys/stat.h>

#define NFSC_NT_EPOCH_DELTA INT64_C(11644473600)
static int64_t fullattr_unix_seconds_to_nt(int64_t seconds)
{
    if (seconds > INT64_MAX / INT64_C(10000000) - NFSC_NT_EPOCH_DELTA)
        return INT64_MAX;
    if (seconds < INT64_MIN / INT64_C(10000000) + NFSC_NT_EPOCH_DELTA)
        return INT64_MIN;
    return (seconds + NFSC_NT_EPOCH_DELTA) * INT64_C(10000000);
}

nfsc_ntstatus nfsc_xbox_nt_query_full_attributes_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    uint32_t guest_object_attributes, uint32_t guest_information_buffer)
{
    nfsc_guest_object_attributes32 attributes;
    nfsc_guest_ansi_string32 name;
    nfsc_xbox_abi_file_network_open_information output;
    struct stat info;
    char path[NFSC_FS_PATH_CAPACITY];
    int rc;
    size_t output_size = sizeof(output);

    if (!fs || !memory || !guest_object_attributes ||
        !guest_information_buffer ||
        !validate_guest_range(memory, guest_object_attributes,
            sizeof(attributes), NFSC_GUEST_ACCESS_READ) ||
        !validate_guest_range(memory, guest_information_buffer,
            output_size, NFSC_GUEST_ACCESS_WRITE) ||
        nfsc_guest_memory_copy_from(memory, &attributes,
            guest_object_attributes, sizeof(attributes)) !=
            NFSC_GUEST_ACCESS_OK)
        return NFSC_STATUS_INVALID_PARAMETER;

    /* Xbox OBJECT_ATTRIBUTES32 carries an ANSI_STRING32. Root-relative
     * names are deliberately rejected until handle-relative path semantics
     * are implemented by the filesystem backend. */
    if (attributes.root_directory != 0 || attributes.object_name == 0 ||
        (attributes.attributes & ~UINT32_C(0x40)) != 0 ||
        !validate_guest_range(memory, attributes.object_name,
            sizeof(name), NFSC_GUEST_ACCESS_READ) ||
        nfsc_guest_memory_copy_from(memory, &name, attributes.object_name,
            sizeof(name)) != NFSC_GUEST_ACCESS_OK ||
        name.length == 0 || name.length > name.maximum_length ||
        name.length >= sizeof(path) || name.buffer == 0 ||
        !validate_guest_range(memory, name.buffer, name.length,
            NFSC_GUEST_ACCESS_READ) ||
        nfsc_guest_memory_copy_from(memory, path, name.buffer, name.length) !=
            NFSC_GUEST_ACCESS_OK)
        return NFSC_STATUS_INVALID_PARAMETER;

    if (memchr(path, '\\0', name.length) != NULL)
        return NFSC_STATUS_INVALID_PARAMETER;
    path[name.length] = '\\0';

    rc = nfsc_xbox_fs_stat(fs, path, &info);
    if (rc < 0)
        return nfsc_ntstatus_from_errno(-rc);

    memset(&output, 0, sizeof(output));
    output.creation_time = 0; /* Portable POSIX stat has no birth-time field. */
    output.last_access_time =
        fullattr_unix_seconds_to_nt((int64_t)info.st_atime);
    output.last_write_time =
        fullattr_unix_seconds_to_nt((int64_t)info.st_mtime);
    output.change_time =
        fullattr_unix_seconds_to_nt((int64_t)info.st_ctime);
    output.end_of_file = (int64_t)info.st_size;
    output.allocation_size =
        (output.end_of_file + 4095) & ~INT64_C(4095);
    output.file_attributes = S_ISDIR(info.st_mode)
        ? NFSC_FILE_ATTRIBUTE_DIRECTORY
        : ((info.st_mode & 0222) ? NFSC_FILE_ATTRIBUTE_NORMAL
                                 : NFSC_FILE_ATTRIBUTE_READONLY);

    if (nfsc_guest_memory_copy_to(memory, guest_information_buffer,
            &output, output_size) != NFSC_GUEST_ACCESS_OK)
        return NFSC_STATUS_INVALID_PARAMETER;
    return NFSC_STATUS_SUCCESS;
}

nfsc_ntstatus nfsc_xbox_nt_query_volume_information_file_guest(
    nfsc_xbox_fs *fs, const nfsc_guest_memory_access_context *memory,
    nfsc_xbox_handle handle, uint32_t information_class,
    uint32_t guest_buffer_address, uint32_t buffer_length,
    uint32_t guest_iosb_address)
{
    nfsc_xbox_file_fs_size_information host_buffer;
    nfsc_xbox_abi_file_fs_size_information guest_buffer;
    nfsc_xbox_io_status_block host_iosb;
    nfsc_ntstatus status;

    if (!fs || !memory || guest_buffer_address == 0 ||
        guest_iosb_address == 0)
        return NFSC_STATUS_INVALID_PARAMETER;
    if (information_class != NFSC_FILE_FS_SIZE_INFORMATION)
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_NOT_IMPLEMENTED, 0);
    if (buffer_length < sizeof(guest_buffer))
        return write_guest_iosb(memory, guest_iosb_address,
                                NFSC_STATUS_INFO_LENGTH_MISMATCH, 0);

    memset(&host_buffer, 0, sizeof(host_buffer));
    memset(&guest_buffer, 0, sizeof(guest_buffer));
    memset(&host_iosb, 0, sizeof(host_iosb));

    status = nfsc_xbox_nt_query_volume_information_file(fs, handle,
        information_class, &host_buffer, sizeof(host_buffer), &host_iosb);
    if (status == NFSC_STATUS_SUCCESS) {
        if (nfsc_xbox_abi_file_fs_size_from_host(&guest_buffer,
                &host_buffer) != 0 ||
            nfsc_guest_memory_copy_to(memory, guest_buffer_address,
                &guest_buffer, sizeof(guest_buffer)) != NFSC_GUEST_ACCESS_OK) {
            status = NFSC_STATUS_INVALID_PARAMETER;
            host_iosb.information = 0;
        } else {
            host_iosb.information = sizeof(guest_buffer);
        }
    }
    return write_guest_iosb(memory, guest_iosb_address, status,
                            host_iosb.information);
}
