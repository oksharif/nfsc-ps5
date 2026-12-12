#include "nfsc_xbox_nt_file.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
int main(void)
{
    struct nfsc_xbox_create_plan p;
    assert(nfsc_xbox_create_plan(NFSC_GENERIC_READ,NFSC_FILE_OPEN,0644,&p)==0);
    assert((p.host_flags&O_ACCMODE)==O_RDONLY);
    assert((p.host_flags&(O_CREAT|O_TRUNC|O_EXCL))==0);
    assert(nfsc_xbox_create_plan(NFSC_GENERIC_READ|NFSC_GENERIC_WRITE,
                                  NFSC_FILE_SUPERSEDE,0600,&p)==0);
    assert((p.host_flags&O_ACCMODE)==O_RDWR);
    assert((p.host_flags&(O_CREAT|O_TRUNC))==(O_CREAT|O_TRUNC));
    assert(p.host_mode==0600);
    assert(nfsc_xbox_create_plan(NFSC_FILE_WRITE_DATA,NFSC_FILE_CREATE,0666,&p)==0);
    assert((p.host_flags&(O_CREAT|O_EXCL))==(O_CREAT|O_EXCL));
    assert((p.host_flags&O_ACCMODE)==O_WRONLY);
    assert(nfsc_xbox_create_plan(NFSC_FILE_APPEND_DATA,NFSC_FILE_OPEN_IF,0640,&p)==0);
    assert((p.host_flags&(O_CREAT|O_APPEND))==(O_CREAT|O_APPEND));
    assert(nfsc_xbox_create_plan(NFSC_GENERIC_WRITE,NFSC_FILE_OVERWRITE,0600,&p)==0);
    assert((p.host_flags&O_TRUNC)!=0 && (p.host_flags&O_CREAT)==0);
    assert(nfsc_xbox_create_plan(NFSC_GENERIC_READ,99,0600,&p)==-EINVAL);
    assert(nfsc_xbox_create_plan(NFSC_GENERIC_READ,NFSC_FILE_OPEN,0600,NULL)==-EINVAL);
    assert(nfsc_ntstatus_from_errno(0)==NFSC_STATUS_SUCCESS);
    assert(nfsc_ntstatus_from_errno(EBADF)==NFSC_STATUS_INVALID_HANDLE);
    assert(nfsc_ntstatus_from_errno(EINVAL)==NFSC_STATUS_INVALID_PARAMETER);
    assert(nfsc_ntstatus_from_errno(EACCES)==NFSC_STATUS_ACCESS_DENIED);
    assert(nfsc_ntstatus_from_errno(EEXIST)==NFSC_STATUS_OBJECT_NAME_COLLISION);
    assert(nfsc_ntstatus_from_errno(ENOENT)==NFSC_STATUS_OBJECT_NAME_NOT_FOUND);
    assert(nfsc_ntstatus_from_errno(ENOTDIR)==NFSC_STATUS_OBJECT_PATH_NOT_FOUND);
    assert(nfsc_ntstatus_from_errno(ENOSPC)==NFSC_STATUS_DISK_FULL);
    puts("Xbox NT file contract tests passed");
    return 0;
}
