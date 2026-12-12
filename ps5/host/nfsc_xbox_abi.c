#include "nfsc_xbox_nt_file.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>

_Static_assert(sizeof(nfsc_xbox_abi_io_status_block) == 8,
               "Xbox x86 IO_STATUS_BLOCK must be 8 bytes");
_Static_assert(offsetof(nfsc_xbox_abi_io_status_block, information) == 4,
               "Xbox IOSB information offset");
_Static_assert(sizeof(nfsc_xbox_abi_file_basic_information) == 40,
               "Xbox FILE_BASIC_INFORMATION layout");
_Static_assert(sizeof(nfsc_xbox_abi_file_standard_information) == 24,
               "Xbox FILE_STANDARD_INFORMATION layout");
_Static_assert(sizeof(nfsc_xbox_abi_file_position_information) == 8,
               "Xbox FILE_POSITION_INFORMATION layout");
_Static_assert(sizeof(nfsc_xbox_abi_file_network_open_information) == 56,
               "Xbox FILE_NETWORK_OPEN_INFORMATION layout");
_Static_assert(sizeof(nfsc_xbox_abi_file_fs_size_information) == 24,
               "Xbox FILE_FS_SIZE_INFORMATION layout");

int nfsc_xbox_abi_write_iosb(nfsc_xbox_abi_io_status_block *guest,
    const nfsc_xbox_io_status_block *host)
{
    if (!guest || !host) return -EINVAL;
    if (host->information > UINT32_MAX) return -EOVERFLOW;
    guest->status_or_pointer = host->status;
    guest->information = (uint32_t)host->information;
    return 0;
}

int nfsc_xbox_abi_file_basic_from_host(nfsc_xbox_abi_file_basic_information *g,
    const nfsc_xbox_file_basic_information *h)
{
    if (!g || !h) return -EINVAL;
    g->creation_time=h->creation_time; g->last_access_time=h->last_access_time;
    g->last_write_time=h->last_write_time; g->change_time=h->change_time;
    g->file_attributes=h->file_attributes;
    return 0;
}
int nfsc_xbox_abi_file_standard_from_host(nfsc_xbox_abi_file_standard_information *g,
    const nfsc_xbox_file_standard_information *h)
{
    if (!g || !h) return -EINVAL;
    g->allocation_size=h->allocation_size; g->end_of_file=h->end_of_file;
    g->number_of_links=h->number_of_links; g->delete_pending=h->delete_pending;
    g->directory=h->directory;
    return 0;
}
int nfsc_xbox_abi_file_position_from_host(nfsc_xbox_abi_file_position_information *g,
    const nfsc_xbox_file_position_information *h)
{
    if (!g || !h) return -EINVAL;
    g->current_byte_offset=h->current_byte_offset;
    return 0;
}
int nfsc_xbox_abi_file_network_open_from_host(nfsc_xbox_abi_file_network_open_information *g,
    const nfsc_xbox_file_network_open_information *h)
{
    if (!g || !h) return -EINVAL;
    g->creation_time=h->creation_time; g->last_access_time=h->last_access_time;
    g->last_write_time=h->last_write_time; g->change_time=h->change_time;
    g->allocation_size=h->allocation_size; g->end_of_file=h->end_of_file;
    g->file_attributes=h->file_attributes;
    return 0;
}
int nfsc_xbox_abi_file_fs_size_from_host(nfsc_xbox_abi_file_fs_size_information *g,
    const nfsc_xbox_file_fs_size_information *h)
{
    if (!g || !h) return -EINVAL;
    g->total_allocation_units=h->total_allocation_units;
    g->available_allocation_units=h->available_allocation_units;
    g->sectors_per_allocation_unit=h->sectors_per_allocation_unit;
    g->bytes_per_sector=h->bytes_per_sector;
    return 0;
}
