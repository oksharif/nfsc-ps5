#include "nfsc_xbox_nt_file.h"
#include <errno.h>
#include <fcntl.h>
int nfsc_xbox_create_plan(uint32_t access, uint32_t disposition,
                          uint32_t mode, struct nfsc_xbox_create_plan *plan)
{
    int wants_read, wants_write, flags;
    if (!plan) return -EINVAL;
    wants_read = (access & (NFSC_GENERIC_READ | NFSC_GENERIC_ALL | NFSC_FILE_READ_DATA)) != 0;
    wants_write = (access & (NFSC_GENERIC_WRITE | NFSC_GENERIC_ALL |
                             NFSC_FILE_WRITE_DATA | NFSC_FILE_APPEND_DATA)) != 0;
    if (!wants_read && !wants_write) wants_read = 1;
    if (wants_read && wants_write) flags = O_RDWR;
    else if (wants_write) flags = O_WRONLY;
    else flags = O_RDONLY;
    if ((access & NFSC_FILE_APPEND_DATA) && wants_write) flags |= O_APPEND;
    switch (disposition) {
    case NFSC_FILE_SUPERSEDE:
    case NFSC_FILE_OVERWRITE_IF: flags |= O_CREAT | O_TRUNC; break;
    case NFSC_FILE_OPEN: break;
    case NFSC_FILE_CREATE: flags |= O_CREAT | O_EXCL; break;
    case NFSC_FILE_OPEN_IF: flags |= O_CREAT; break;
    case NFSC_FILE_OVERWRITE: flags |= O_TRUNC; break;
    default: return -EINVAL;
    }
    plan->host_flags = flags;
    plan->host_mode = (int)(mode & 0777u);
    return 0;
}
nfsc_ntstatus nfsc_ntstatus_from_errno(int e)
{
    switch (e) {
    case 0: return NFSC_STATUS_SUCCESS;
    case EBADF: return NFSC_STATUS_INVALID_HANDLE;
    case EINVAL: return NFSC_STATUS_INVALID_PARAMETER;
    case EACCES: case EPERM: case EROFS: return NFSC_STATUS_ACCESS_DENIED;
    case EEXIST: return NFSC_STATUS_OBJECT_NAME_COLLISION;
    case ENOENT: return NFSC_STATUS_OBJECT_NAME_NOT_FOUND;
    case ENOTDIR: case ELOOP: return NFSC_STATUS_OBJECT_PATH_NOT_FOUND;
    case ENOSPC:
#ifdef EDQUOT
    case EDQUOT:
#endif
        return NFSC_STATUS_DISK_FULL;
    case ENOMEM: return NFSC_STATUS_INSUFFICIENT_RESOURCES;
    case ENOSYS:
#ifdef ENOTSUP
    case ENOTSUP:
#endif
        return NFSC_STATUS_NOT_IMPLEMENTED;
    default: return NFSC_STATUS_UNSUCCESSFUL;
    }
}
