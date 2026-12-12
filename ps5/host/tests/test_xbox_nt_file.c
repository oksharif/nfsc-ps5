#include "nfsc_xbox_nt_file.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void)
{
    char base[]="/tmp/nfsc_nt_file_XXXXXX", game[512], save[512], path[512], data[16]={0};
    nfsc_xbox_fs fs; nfsc_xbox_handle h=0; nfsc_xbox_io_status_block io;
    int64_t off=0; nfsc_ntstatus st;
    assert(mkdtemp(base)!=NULL);
    snprintf(game,sizeof(game),"%s/game",base); snprintf(save,sizeof(save),"%s/save",base);
    assert(mkdir(game,0700)==0); assert(mkdir(save,0700)==0);
    snprintf(path,sizeof(path),"%s/asset.bin",game);
    FILE *f=fopen(path,"wb"); assert(f); assert(fwrite("Carbon",1,6,f)==6); fclose(f);
    assert(nfsc_xbox_fs_init(&fs,game,save)==0);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\asset.bin",NFSC_GENERIC_READ,NFSC_FILE_OPEN,0600,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==NFSC_IO_OPENED);
    st=nfsc_xbox_nt_read_file(&fs,h,data,6,&off,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==6 && memcmp(data,"Carbon",6)==0);
    off=6; st=nfsc_xbox_nt_read_file(&fs,h,data,1,&off,&io);
    assert(st==NFSC_STATUS_END_OF_FILE && io.information==0);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_SUCCESS);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_INVALID_HANDLE);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\new.bin",NFSC_GENERIC_WRITE,NFSC_FILE_CREATE,0600,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==NFSC_IO_CREATED);
    st=nfsc_xbox_nt_write_file(&fs,h,"OK",2,NULL,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==2);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_SUCCESS);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\new.bin",NFSC_GENERIC_WRITE,NFSC_FILE_CREATE,0600,&io);
    assert(st==NFSC_STATUS_OBJECT_NAME_COLLISION);
    nfsc_xbox_fs_destroy(&fs);
    unlink(path); snprintf(path,sizeof(path),"%s/new.bin",game); unlink(path);
    rmdir(game); rmdir(save); rmdir(base);
    puts("Xbox NT file bridge tests passed"); return 0;
}
