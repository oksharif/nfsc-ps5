#include "nfsc_xbox_nt_recomp_adapter.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct guest_space {
    unsigned char bytes[512];
} guest_space;

static int resolve_guest(void *context, uint32_t address, size_t requested,
                         nfsc_guest_memory_access access, void **host,
                         size_t *contiguous)
{
    guest_space *space = (guest_space *)context;
    size_t available;
    (void)access;
    if (address >= sizeof(space->bytes))
        return 0;
    available = sizeof(space->bytes) - address;
    *contiguous = requested < available ? requested : available;
    *host = &space->bytes[address];
    return 1;
}

int main(void)
{
    char base[] = "/tmp/nfsc_guest_bridge_XXXXXX";
    char game[512], save[512], file_path[512];
    nfsc_xbox_fs fs;
    nfsc_xbox_io_status_block io;
    nfsc_guest_memory_access_ops ops = { resolve_guest };
    nfsc_guest_memory_access_context memory;
    guest_space guest;
    nfsc_xbox_abi_file_standard_information standard;
    nfsc_xbox_abi_file_network_open_information full_attributes;
    nfsc_xbox_abi_file_fs_size_information volume;
    nfsc_xbox_abi_io_status_block iosb;
    nfsc_ntstatus status;
    uint32_t dispatch_args[9] = {0};
    uint32_t raw_thunks[4] = { 0x800000BBu, 0x800000BEu, 0x80000001u, 0u };
    nfsc_xbox_nt_thunk_map thunk_map;
    nfsc_xbox_handle handle = 0;
    struct guest_oa { uint32_t root, name, attributes; } oa = { 0, 64, 0x40 };
    struct guest_ansi { uint16_t length, maximum; uint32_t buffer; } ansi = { 12, 12, 80 };
    FILE *file;

    memset(&guest, 0, sizeof(guest));
    assert(nfsc_guest_memory_access_init(&memory, &ops, &guest));
    assert(mkdtemp(base) != NULL);
    snprintf(game, sizeof(game), "%s/game", base);
    snprintf(save, sizeof(save), "%s/save", base);
    assert(mkdir(game, 0700) == 0);
    assert(mkdir(save, 0700) == 0);
    snprintf(file_path, sizeof(file_path), "%s/asset.bin", game);
    file = fopen(file_path, "wb");
    assert(file != NULL);
    assert(fwrite("Carbon", 1, 6, file) == 6);
    assert(fclose(file) == 0);

    assert(nfsc_xbox_fs_init(&fs, game, save) == 0);
    memcpy(&guest.bytes[40], &oa, sizeof(oa));
    memcpy(&guest.bytes[64], &ansi, sizeof(ansi));
    memcpy(&guest.bytes[80], "D:\\asset.bin", 12);
    dispatch_args[0] = 4;
    dispatch_args[1] = NFSC_GENERIC_READ | NFSC_GENERIC_WRITE;
    dispatch_args[2] = 40;
    dispatch_args[3] = 8;
    dispatch_args[7] = NFSC_FILE_OPEN;
    dispatch_args[8] = 0x20; /* FILE_SYNCHRONOUS_IO_NONALERT */
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_CREATE_FILE, dispatch_args, 9);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&handle, &guest.bytes[4], sizeof(handle));
    memcpy(&iosb, &guest.bytes[8], sizeof(iosb));
    assert(handle != 0 && iosb.status_or_pointer == NFSC_STATUS_SUCCESS);

    dispatch_args[0] = handle;
    dispatch_args[1] = 8;
    dispatch_args[2] = 64;
    dispatch_args[3] = sizeof(standard);
    dispatch_args[4] = NFSC_FILE_STANDARD_INFORMATION;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_QUERY_INFORMATION_FILE, dispatch_args, 5);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&standard, &guest.bytes[64], sizeof(standard));
    memcpy(&iosb, &guest.bytes[8], sizeof(iosb));
    assert(standard.end_of_file == 6);
    assert(standard.number_of_links >= 1);
    assert(iosb.status_or_pointer == NFSC_STATUS_SUCCESS);
    assert(iosb.information == sizeof(standard));

    dispatch_args[0] = handle;
    dispatch_args[1] = 16;
    dispatch_args[2] = 128;
    dispatch_args[3] = sizeof(volume);
    dispatch_args[4] = NFSC_FILE_FS_SIZE_INFORMATION;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_QUERY_VOLUME_INFORMATION_FILE, dispatch_args, 5);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&volume, &guest.bytes[128], sizeof(volume));
    memcpy(&iosb, &guest.bytes[16], sizeof(iosb));
    assert(volume.sectors_per_allocation_unit == 32);
    assert(volume.bytes_per_sector == 512);
    assert(iosb.information == sizeof(volume));


    /* Query buffers above reused the OA/ANSI scratch range; restore it. */
    memcpy(&guest.bytes[40], &oa, sizeof(oa));
    memcpy(&guest.bytes[64], &ansi, sizeof(ansi));
    memcpy(&guest.bytes[80], "D:\\asset.bin", 12);
    /* NtQueryFullAttributesFile ordinal 210: two guest pointers, no IOSB. */
    status = nfsc_xbox_nt_query_full_attributes_file_guest(&fs, &memory,
        40, 200);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&full_attributes, &guest.bytes[200], sizeof(full_attributes));
    assert(full_attributes.end_of_file == 6);
    assert(full_attributes.file_attributes == NFSC_FILE_ATTRIBUTE_NORMAL);
    assert(full_attributes.allocation_size >= full_attributes.end_of_file);
    {
        uint32_t fullattr_args[2] = { 40, 200 };
        size_t fullattr_arg_count = 0;
        assert(nfsc_xbox_nt_dispatch_file(&fs, &memory,
            NFSC_XBOX_ORD_NT_QUERY_FULL_ATTRIBUTES_FILE,
            fullattr_args, 2) == NFSC_STATUS_SUCCESS);
        memcpy(&guest.bytes[440], &(uint32_t){ 0x800000D2u }, 4);
        assert(nfsc_xbox_nt_thunk_map_init(&thunk_map, &memory, 440, 1));
        assert(nfsc_xbox_nt_thunk_argument_count(&thunk_map,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE, &fullattr_arg_count));
        assert(fullattr_arg_count == 2);
    }

    status = nfsc_xbox_nt_query_information_file_guest(&fs, &memory,
        handle, NFSC_FILE_STANDARD_INFORMATION, 64, 1, 8);
    assert(status == NFSC_STATUS_INFO_LENGTH_MISMATCH);
    memcpy(&iosb, &guest.bytes[8], sizeof(iosb));
    assert(iosb.status_or_pointer == NFSC_STATUS_INFO_LENGTH_MISMATCH);
    assert(iosb.information == 0);

    status = nfsc_xbox_nt_query_information_file_guest(&fs, &memory,
        handle, 99, 64, sizeof(standard), 8);
    assert(status == NFSC_STATUS_NOT_IMPLEMENTED);

    /* Exercise guest-buffer write/read with an explicit 64-bit offset. */
    memcpy(&guest.bytes[120], &(int64_t){ 6 }, sizeof(int64_t));
    memcpy(&guest.bytes[256], "RACE", 4);
    dispatch_args[0] = handle;
    dispatch_args[1] = dispatch_args[2] = dispatch_args[3] = 0;
    dispatch_args[4] = 24;
    dispatch_args[5] = 256;
    dispatch_args[6] = 4;
    dispatch_args[7] = 120;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_WRITE_FILE, dispatch_args, 8);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&iosb, &guest.bytes[24], sizeof(iosb));
    assert(iosb.status_or_pointer == NFSC_STATUS_SUCCESS);
    assert(iosb.information == 4);

    memset(&guest.bytes[320], 0, 4);
    dispatch_args[4] = 32;
    dispatch_args[5] = 320;
    dispatch_args[6] = 4;
    dispatch_args[7] = 120;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_READ_FILE, dispatch_args, 8);
    assert(status == NFSC_STATUS_SUCCESS);
    assert(memcmp(&guest.bytes[320], "RACE", 4) == 0);
    memcpy(&iosb, &guest.bytes[32], sizeof(iosb));
    assert(iosb.status_or_pointer == NFSC_STATUS_SUCCESS);
    assert(iosb.information == 4);

    status = nfsc_xbox_nt_read_file_guest(&fs, &memory, handle,
        500, 20, 0, 32);
    assert(status == NFSC_STATUS_INVALID_PARAMETER);
    memcpy(&iosb, &guest.bytes[32], sizeof(iosb));
    assert(iosb.status_or_pointer == NFSC_STATUS_INVALID_PARAMETER);
    assert(iosb.information == 0);

    /* Guest set-position, set-EOF, flush and close paths. */
    memcpy(&guest.bytes[120], &(int64_t){ 2 }, sizeof(int64_t));
    dispatch_args[0] = handle;
    dispatch_args[1] = 40;
    dispatch_args[2] = 120;
    dispatch_args[3] = 8;
    dispatch_args[4] = NFSC_FILE_POSITION_INFORMATION;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_SET_INFORMATION_FILE, dispatch_args, 5);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&iosb, &guest.bytes[40], sizeof(iosb));
    assert(iosb.information == 8);

    status = nfsc_xbox_nt_query_information_file_guest(&fs, &memory,
        handle, NFSC_FILE_POSITION_INFORMATION, 160, 8, 40);
    assert(status == NFSC_STATUS_SUCCESS);
    {
        nfsc_xbox_abi_file_position_information position;
        memcpy(&position, &guest.bytes[160], sizeof(position));
        assert(position.current_byte_offset == 2);
    }

    memcpy(&guest.bytes[120], &(int64_t){ 8 }, sizeof(int64_t));
    dispatch_args[4] = NFSC_FILE_END_OF_FILE_INFORMATION;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_SET_INFORMATION_FILE, dispatch_args, 5);
    assert(status == NFSC_STATUS_SUCCESS);

    dispatch_args[0] = handle;
    dispatch_args[1] = 48;
    status = nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_FLUSH_BUFFERS_FILE, dispatch_args, 2);
    assert(status == NFSC_STATUS_SUCCESS);
    memcpy(&iosb, &guest.bytes[48], sizeof(iosb));
    assert(iosb.status_or_pointer == NFSC_STATUS_SUCCESS);

    dispatch_args[0] = handle;
    assert(nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_CLOSE, dispatch_args, 1) == NFSC_STATUS_SUCCESS);

    /* NtOpenFile ordinal 202 is NtCreateFile with FILE_OPEN disposition.
     * Earlier query/IOSB tests reused these guest scratch addresses. */
    memcpy(&guest.bytes[40], &oa, sizeof(oa));
    memcpy(&guest.bytes[64], &ansi, sizeof(ansi));
    memcpy(&guest.bytes[80], "D:\\asset.bin", 12);
    memset(dispatch_args, 0, sizeof(dispatch_args));
    dispatch_args[0] = 4;
    dispatch_args[1] = NFSC_GENERIC_READ;
    dispatch_args[2] = 40;
    dispatch_args[3] = 8;
    dispatch_args[5] = 0x20;
    assert(nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_OPEN_FILE, dispatch_args, 6) == NFSC_STATUS_SUCCESS);
    memcpy(&handle, &guest.bytes[4], sizeof(handle));
    memcpy(&guest.bytes[400], &handle, sizeof(handle));
    memcpy(&guest.bytes[360], raw_thunks, sizeof(raw_thunks));
    assert(nfsc_xbox_nt_thunk_map_init(&thunk_map, &memory, 360, 4));
    assert(thunk_map.ordinals[0] == NFSC_XBOX_ORD_NT_CLOSE);
    assert(thunk_map.ordinals[2] == 1u);
    assert(thunk_map.ordinals[3] == 0u);
    /* The upstream runtime rewrites this table after capture. The immutable
     * map must still route the original slot ordinal after that mutation. */
    {
        const uint32_t rewritten[4] = {
            NFSC_XBOX_KERNEL_THUNK_VA_BASE,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE + 4,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE + 8, 0u
        };
        memcpy(&guest.bytes[360], rewritten, sizeof(rewritten));
    }
    {
        size_t thunk_arg_count = 0;
        assert(nfsc_xbox_nt_thunk_argument_count(&thunk_map,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE, &thunk_arg_count));
        assert(thunk_arg_count == 1);
        assert(nfsc_xbox_nt_dispatch_synthetic_thunk_auto(&fs, &memory,
            &thunk_map, NFSC_XBOX_KERNEL_THUNK_VA_BASE, 400) ==
            NFSC_STATUS_SUCCESS);
        assert(nfsc_xbox_nt_thunk_argument_count(&thunk_map,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE + 4, &thunk_arg_count));
        assert(thunk_arg_count == 9);
    }
    assert(nfsc_xbox_nt_dispatch_synthetic_thunk(&fs, &memory,
        &thunk_map, NFSC_XBOX_KERNEL_THUNK_VA_BASE + 1, 400, 1) ==
        NFSC_STATUS_INVALID_PARAMETER);
    assert(nfsc_xbox_nt_dispatch_synthetic_thunk(&fs, &memory,
        &thunk_map, NFSC_XBOX_KERNEL_THUNK_VA_BASE + 8, 400, 1) ==
        NFSC_STATUS_NOT_IMPLEMENTED);
    assert(nfsc_xbox_nt_dispatch_synthetic_thunk(&fs, &memory,
        &thunk_map, NFSC_XBOX_KERNEL_THUNK_VA_BASE + 16, 400, 1) ==
        NFSC_STATUS_INVALID_PARAMETER);
    {
        size_t thunk_arg_count = 77;
        assert(!nfsc_xbox_nt_thunk_argument_count(&thunk_map,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE + 8, &thunk_arg_count));
        assert(thunk_arg_count == 77);
        assert(!nfsc_xbox_nt_thunk_argument_count(&thunk_map,
            NFSC_XBOX_KERNEL_THUNK_VA_BASE + 12, &thunk_arg_count));
    }
    /* Exercise the exact void(void) callback contract used by RECOMP_ICALL.
     * The guest stack starts at the synthetic return address; the adapter
     * consumes it, reads NtClose's one argument, and writes NTSTATUS to EAX. */
    memset(dispatch_args, 0, sizeof(dispatch_args));
    dispatch_args[0] = 4;
    dispatch_args[1] = NFSC_GENERIC_READ;
    dispatch_args[2] = 40;
    dispatch_args[3] = 8;
    dispatch_args[5] = 0x20;
    assert(nfsc_xbox_nt_dispatch_file(&fs, &memory,
        NFSC_XBOX_ORD_NT_OPEN_FILE, dispatch_args, 6) == NFSC_STATUS_SUCCESS);
    memcpy(&handle, &guest.bytes[4], sizeof(handle));
    memcpy(&guest.bytes[400], &(uint32_t){ 0x12345678u }, 4);
    memcpy(&guest.bytes[404], &handle, sizeof(handle));
    {
        uint32_t guest_esp = 400;
        uint32_t guest_eax = UINT32_MAX;
        nfsc_xbox_nt_recomp_context recomp_context = {
            &fs, &memory, &thunk_map, &guest_esp, &guest_eax
        };
        nfsc_xbox_nt_recomp_fn callback;
        assert(nfsc_xbox_nt_recomp_bind(&recomp_context));
        callback = nfsc_xbox_nt_recomp_lookup_kernel(
            NFSC_XBOX_KERNEL_THUNK_VA_BASE);
        assert(callback != NULL);
        callback();
        assert(guest_esp == 404);
        assert(guest_eax == (uint32_t)NFSC_STATUS_SUCCESS);

        /* RECOMP_ITAIL does not push a new return VA, but the current
         * caller's return VA remains at the top of the guest stack. The
         * target thunk must consume that existing dword exactly once, just
         * like an ordinary indirect call. Re-open a handle and exercise that
         * inherited-return-address entry shape through the same callback. */
        memset(dispatch_args, 0, sizeof(dispatch_args));
        dispatch_args[0] = 4;
        dispatch_args[1] = NFSC_GENERIC_READ;
        dispatch_args[2] = 40;
        dispatch_args[3] = 8;
        dispatch_args[5] = 0x20;
        assert(nfsc_xbox_nt_dispatch_file(&fs, &memory,
            NFSC_XBOX_ORD_NT_OPEN_FILE, dispatch_args, 6) ==
            NFSC_STATUS_SUCCESS);
        memcpy(&handle, &guest.bytes[4], sizeof(handle));
        memcpy(&guest.bytes[408], &(uint32_t){ 0x87654321u }, 4);
        memcpy(&guest.bytes[412], &handle, sizeof(handle));
        guest_esp = 408;
        guest_eax = UINT32_MAX;
        callback = nfsc_xbox_nt_recomp_lookup_kernel(
            NFSC_XBOX_KERNEL_THUNK_VA_BASE);
        assert(callback != NULL);
        callback();
        assert(guest_esp == 412);
        assert(guest_eax == (uint32_t)NFSC_STATUS_SUCCESS);

        nfsc_xbox_nt_recomp_unbind();
        assert(nfsc_xbox_nt_recomp_lookup_kernel(
            NFSC_XBOX_KERNEL_THUNK_VA_BASE) == NULL);
    }
    nfsc_xbox_fs_destroy(&fs);
    assert(unlink(file_path) == 0);
    assert(rmdir(game) == 0);
    assert(rmdir(save) == 0);
    assert(rmdir(base) == 0);
    puts("Xbox NT guest bridge tests passed");
    return 0;
}
