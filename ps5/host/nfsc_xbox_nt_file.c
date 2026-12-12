#include "nfsc_xbox_nt_file.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>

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
static nfsc_ntstatus fail_errno(int rc)
{
    return nfsc_ntstatus_from_errno(-rc);
}
static void set_iosb(nfsc_xbox_io_status_block *iosb, nfsc_ntstatus status, uint64_t info)
{
    if (iosb) { iosb->status=status; iosb->information=info; }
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
nfsc_ntstatus nfsc_xbox_nt_close(nfsc_xbox_fs *fs,nfsc_xbox_handle h)
{
    int rc;
    if (!fs) return NFSC_STATUS_INVALID_PARAMETER;
    rc=nfsc_xbox_fs_close(fs,h);
    return rc<0 ? fail_errno(rc) : NFSC_STATUS_SUCCESS;
}
