#include "nfsc_xbox_nt_file.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>

#define NFSC_NT_EPOCH_DELTA INT64_C(11644473600)
static int64_t unix_seconds_to_nt(int64_t seconds)
{
    if (seconds > INT64_MAX / INT64_C(10000000) - NFSC_NT_EPOCH_DELTA)
        return INT64_MAX;
    if (seconds < INT64_MIN / INT64_C(10000000) + NFSC_NT_EPOCH_DELTA)
        return INT64_MIN;
    return (seconds + NFSC_NT_EPOCH_DELTA) * INT64_C(10000000);
}
static void set_iosb(nfsc_xbox_io_status_block *iosb, nfsc_ntstatus status, uint64_t info)
{
    if (iosb) { iosb->status=status; iosb->information=info; }
}
static nfsc_ntstatus fail_errno(int rc) { return nfsc_ntstatus_from_errno(-rc); }
int nfsc_xbox_create_plan(uint32_t access, uint32_t disposition,
                          uint32_t mode, struct nfsc_xbox_create_plan *plan)
{
    int rd, wr, flags;
    if (!plan) return -EINVAL;
    rd = (access & (NFSC_GENERIC_READ|NFSC_GENERIC_ALL|NFSC_FILE_READ_DATA)) != 0;
    wr = (access & (NFSC_GENERIC_WRITE|NFSC_GENERIC_ALL|NFSC_FILE_WRITE_DATA|NFSC_FILE_APPEND_DATA)) != 0;
    if (!rd && !wr) rd = 1;
    flags = rd && wr ? O_RDWR : (wr ? O_WRONLY : O_RDONLY);
    if ((access & NFSC_FILE_APPEND_DATA) && wr) flags |= O_APPEND;
    switch (disposition) {
    case NFSC_FILE_SUPERSEDE: case NFSC_FILE_OVERWRITE_IF: flags |= O_CREAT|O_TRUNC; break;
    case NFSC_FILE_OPEN: break;
    case NFSC_FILE_CREATE: flags |= O_CREAT|O_EXCL; break;
    case NFSC_FILE_OPEN_IF: flags |= O_CREAT; break;
    case NFSC_FILE_OVERWRITE: flags |= O_TRUNC; break;
    default: return -EINVAL;
    }
    plan->host_flags=flags; plan->host_mode=(int)(mode&0777u); return 0;
}
nfsc_ntstatus nfsc_ntstatus_from_errno(int e)
{
    switch(e) {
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
nfsc_ntstatus nfsc_xbox_nt_create_file(nfsc_xbox_fs *fs, nfsc_xbox_handle *out,
    const char *path, uint32_t access, uint32_t disposition, uint32_t mode,
    nfsc_xbox_io_status_block *iosb)
{
    struct nfsc_xbox_create_plan p;
    struct stat before;
    int existed, h;
    if (!fs || !out || !path) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    if (nfsc_xbox_create_plan(access,disposition,mode,&p)<0) {
        set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER;
    }
    existed = nfsc_xbox_fs_stat(fs,path,&before)==0;
    h=nfsc_xbox_fs_open(fs,path,p.host_flags,(mode_t)p.host_mode);
    if (h<0) { nfsc_ntstatus s=fail_errno(h); set_iosb(iosb,s,0); return s; }
    *out=(nfsc_xbox_handle)h;
    if (disposition==NFSC_FILE_CREATE || (!existed && (disposition==NFSC_FILE_OPEN_IF || disposition==NFSC_FILE_OVERWRITE_IF || disposition==NFSC_FILE_SUPERSEDE)))
        set_iosb(iosb,NFSC_STATUS_SUCCESS,NFSC_IO_CREATED);
    else if (disposition==NFSC_FILE_SUPERSEDE || disposition==NFSC_FILE_OVERWRITE || disposition==NFSC_FILE_OVERWRITE_IF)
        set_iosb(iosb,NFSC_STATUS_SUCCESS,NFSC_IO_OVERWRITTEN);
    else set_iosb(iosb,NFSC_STATUS_SUCCESS,NFSC_IO_OPENED);
    return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_read_file(nfsc_xbox_fs *fs,nfsc_xbox_handle h,
    void *buf,uint32_t len,const int64_t *offset,nfsc_xbox_io_status_block *iosb)
{
    ssize_t n;
    if (!fs || !iosb || (!buf && len)) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    if (offset && *offset>=0) n=nfsc_xbox_fs_read_at(fs,h,buf,len,(off_t)*offset);
    else n=nfsc_xbox_fs_read(fs,h,buf,len);
    if (n<0) { nfsc_ntstatus s=fail_errno((int)n); set_iosb(iosb,s,0); return s; }
    if (n==0 && len) { set_iosb(iosb,NFSC_STATUS_END_OF_FILE,0); return NFSC_STATUS_END_OF_FILE; }
    set_iosb(iosb,NFSC_STATUS_SUCCESS,(uint64_t)n); return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_write_file(nfsc_xbox_fs *fs,nfsc_xbox_handle h,
    const void *buf,uint32_t len,const int64_t *offset,nfsc_xbox_io_status_block *iosb)
{
    ssize_t n;
    if (!fs || !iosb || (!buf && len)) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    if (offset && *offset>=0) n=nfsc_xbox_fs_write_at(fs,h,buf,len,(off_t)*offset);
    else n=nfsc_xbox_fs_write(fs,h,buf,len);
    if (n<0) { nfsc_ntstatus s=fail_errno((int)n); set_iosb(iosb,s,0); return s; }
    set_iosb(iosb,NFSC_STATUS_SUCCESS,(uint64_t)n); return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_query_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle h, uint32_t cls, void *buffer, uint32_t length,
    nfsc_xbox_io_status_block *iosb)
{
    struct stat st;
    uint64_t needed;
    nfsc_ntstatus status;
    if (!fs || !iosb || !buffer) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    switch (cls) {
    case NFSC_FILE_BASIC_INFORMATION: needed=sizeof(nfsc_xbox_file_basic_information); break;
    case NFSC_FILE_STANDARD_INFORMATION: needed=sizeof(nfsc_xbox_file_standard_information); break;
    case NFSC_FILE_POSITION_INFORMATION: needed=sizeof(nfsc_xbox_file_position_information); break;
    case NFSC_FILE_NETWORK_OPEN_INFORMATION: needed=sizeof(nfsc_xbox_file_network_open_information); break;
    default: set_iosb(iosb,NFSC_STATUS_NOT_IMPLEMENTED,0); return NFSC_STATUS_NOT_IMPLEMENTED;
    }
    if (length < needed) { set_iosb(iosb,NFSC_STATUS_INFO_LENGTH_MISMATCH,0); return NFSC_STATUS_INFO_LENGTH_MISMATCH; }
    if (cls == NFSC_FILE_POSITION_INFORMATION) {
        off_t pos=nfsc_xbox_fs_seek(fs,h,0,SEEK_CUR);
        if (pos<0) { status=fail_errno((int)pos); set_iosb(iosb,status,0); return status; }
        ((nfsc_xbox_file_position_information *)buffer)->current_byte_offset=(int64_t)pos;
    } else {
        int rc=nfsc_xbox_fs_fstat(fs,h,&st);
        if (rc<0) { status=fail_errno(rc); set_iosb(iosb,status,0); return status; }
        if (cls == NFSC_FILE_STANDARD_INFORMATION) {
            nfsc_xbox_file_standard_information *v=(nfsc_xbox_file_standard_information *)buffer;
            v->allocation_size=((int64_t)st.st_size + 4095) & ~INT64_C(4095);
            v->end_of_file=(int64_t)st.st_size;
            v->number_of_links=(uint32_t)st.st_nlink;
            v->delete_pending=0;
            v->directory=S_ISDIR(st.st_mode) ? 1u : 0u;
            v->reserved=0;
        } else if (cls == NFSC_FILE_BASIC_INFORMATION) {
            nfsc_xbox_file_basic_information *v=(nfsc_xbox_file_basic_information *)buffer;
            v->creation_time=0; /* POSIX stat has no portable birth-time field. */
            v->last_access_time=unix_seconds_to_nt((int64_t)st.st_atime);
            v->last_write_time=unix_seconds_to_nt((int64_t)st.st_mtime);
            v->change_time=unix_seconds_to_nt((int64_t)st.st_ctime);
            v->file_attributes=S_ISDIR(st.st_mode) ? NFSC_FILE_ATTRIBUTE_DIRECTORY :
                ((st.st_mode & 0222) ? NFSC_FILE_ATTRIBUTE_NORMAL : NFSC_FILE_ATTRIBUTE_READONLY);
            v->reserved=0;
        } else {
            nfsc_xbox_file_network_open_information *v=(nfsc_xbox_file_network_open_information *)buffer;
            v->creation_time=0;
            v->last_access_time=unix_seconds_to_nt((int64_t)st.st_atime);
            v->last_write_time=unix_seconds_to_nt((int64_t)st.st_mtime);
            v->change_time=unix_seconds_to_nt((int64_t)st.st_ctime);
            v->end_of_file=(int64_t)st.st_size;
            v->allocation_size=(v->end_of_file + 4095) & ~INT64_C(4095);
            v->file_attributes=S_ISDIR(st.st_mode) ? NFSC_FILE_ATTRIBUTE_DIRECTORY :
                ((st.st_mode & 0222) ? NFSC_FILE_ATTRIBUTE_NORMAL : NFSC_FILE_ATTRIBUTE_READONLY);
            v->reserved=0;
        }
    }
    set_iosb(iosb,NFSC_STATUS_SUCCESS,needed);
    return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_set_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle h, uint32_t cls, const void *buffer, uint32_t length,
    nfsc_xbox_io_status_block *iosb)
{
    int rc;
    int64_t value;
    uint64_t needed;
    nfsc_ntstatus status;
    if (!fs || !iosb || !buffer) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    if (cls==NFSC_FILE_END_OF_FILE_INFORMATION) needed=sizeof(nfsc_xbox_file_end_of_file_information);
    else if (cls==NFSC_FILE_POSITION_INFORMATION) needed=sizeof(nfsc_xbox_file_position_information);
    else { set_iosb(iosb,NFSC_STATUS_NOT_IMPLEMENTED,0); return NFSC_STATUS_NOT_IMPLEMENTED; }
    if (length<needed) { set_iosb(iosb,NFSC_STATUS_INFO_LENGTH_MISMATCH,0); return NFSC_STATUS_INFO_LENGTH_MISMATCH; }
    if (cls==NFSC_FILE_END_OF_FILE_INFORMATION)
        value=((const nfsc_xbox_file_end_of_file_information *)buffer)->end_of_file;
    else
        value=((const nfsc_xbox_file_position_information *)buffer)->current_byte_offset;
    if (value<0 || (uint64_t)value>(uint64_t)INT64_MAX) {
        set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER;
    }
    if (cls==NFSC_FILE_END_OF_FILE_INFORMATION) rc=nfsc_xbox_fs_set_size(fs,h,(off_t)value);
    else {
        off_t pos=nfsc_xbox_fs_seek(fs,h,(off_t)value,SEEK_SET);
        rc=pos<0 ? (int)pos : 0;
    }
    if (rc<0) { status=fail_errno(rc); set_iosb(iosb,status,0); return status; }
    set_iosb(iosb,NFSC_STATUS_SUCCESS,needed);
    return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_query_volume_information_file(nfsc_xbox_fs *fs,
    nfsc_xbox_handle h, uint32_t cls, void *buffer, uint32_t length,
    nfsc_xbox_io_status_block *iosb)
{
    struct statvfs vfs;
    nfsc_xbox_file_fs_size_information *out;
    uint64_t fragment, total_bytes, available_bytes;
    int rc;
    const uint64_t cluster_bytes = UINT64_C(16384);

    if (!fs || !iosb || !buffer) {
        set_iosb(iosb, NFSC_STATUS_INVALID_PARAMETER, 0);
        return NFSC_STATUS_INVALID_PARAMETER;
    }
    if (cls != NFSC_FILE_FS_SIZE_INFORMATION) {
        set_iosb(iosb, NFSC_STATUS_NOT_IMPLEMENTED, 0);
        return NFSC_STATUS_NOT_IMPLEMENTED;
    }
    if (length < sizeof(*out)) {
        set_iosb(iosb, NFSC_STATUS_INFO_LENGTH_MISMATCH, 0);
        return NFSC_STATUS_INFO_LENGTH_MISMATCH;
    }
    rc = nfsc_xbox_fs_fstatvfs(fs, h, &vfs);
    if (rc < 0) {
        nfsc_ntstatus status = fail_errno(rc);
        set_iosb(iosb, status, 0);
        return status;
    }
    fragment = vfs.f_frsize ? (uint64_t)vfs.f_frsize : (uint64_t)vfs.f_bsize;
    if (fragment == 0 ||
        (uint64_t)vfs.f_blocks > UINT64_MAX / fragment ||
        (uint64_t)vfs.f_bavail > UINT64_MAX / fragment) {
        set_iosb(iosb, NFSC_STATUS_UNSUCCESSFUL, 0);
        return NFSC_STATUS_UNSUCCESSFUL;
    }
    total_bytes = (uint64_t)vfs.f_blocks * fragment;
    available_bytes = (uint64_t)vfs.f_bavail * fragment;
    out = (nfsc_xbox_file_fs_size_information *)buffer;
    out->total_allocation_units = (int64_t)(total_bytes / cluster_bytes);
    out->available_allocation_units = (int64_t)(available_bytes / cluster_bytes);
    out->sectors_per_allocation_unit = 32;
    out->bytes_per_sector = 512;
    set_iosb(iosb, NFSC_STATUS_SUCCESS, sizeof(*out));
    return NFSC_STATUS_SUCCESS;
}

nfsc_ntstatus nfsc_xbox_nt_flush_buffers_file(nfsc_xbox_fs *fs, nfsc_xbox_handle h,
    nfsc_xbox_io_status_block *iosb)
{
    int rc;
    nfsc_ntstatus status;
    if (!fs || !iosb) { set_iosb(iosb,NFSC_STATUS_INVALID_PARAMETER,0); return NFSC_STATUS_INVALID_PARAMETER; }
    rc=nfsc_xbox_fs_flush(fs,h);
    if (rc<0) { status=fail_errno(rc); set_iosb(iosb,status,0); return status; }
    set_iosb(iosb,NFSC_STATUS_SUCCESS,0);
    return NFSC_STATUS_SUCCESS;
}
nfsc_ntstatus nfsc_xbox_nt_close(nfsc_xbox_fs *fs,nfsc_xbox_handle h)
{
    int rc;
    if (!fs) return NFSC_STATUS_INVALID_PARAMETER;
    rc=nfsc_xbox_fs_close(fs,h);
    return rc<0 ? fail_errno(rc) : NFSC_STATUS_SUCCESS;
}
