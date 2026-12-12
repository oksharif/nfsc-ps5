#include "nfsc_xbox_nt_file.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void)
{
    char base[]="/tmp/nfsc_nt_file_XXXXXX", game[512], save[512], path[512], data[16]={0};
    nfsc_xbox_fs fs; nfsc_xbox_handle h=0; nfsc_xbox_io_status_block io;
    int64_t off=0; nfsc_ntstatus st;
    nfsc_xbox_file_standard_information standard;
    nfsc_xbox_file_basic_information basic;
    nfsc_xbox_file_network_open_information network;
    nfsc_xbox_file_position_information position;
    nfsc_xbox_file_end_of_file_information eof;
    nfsc_xbox_file_fs_size_information volume;
    {
        nfsc_xbox_abi_io_status_block guest_ios;
        nfsc_xbox_abi_file_basic_information guest_basic;
        nfsc_xbox_abi_file_standard_information guest_standard;
        nfsc_xbox_abi_file_network_open_information guest_network;
        nfsc_xbox_abi_file_fs_size_information guest_volume;
        nfsc_xbox_io_status_block host_ios={NFSC_STATUS_SUCCESS, UINT64_C(0x12345678)};
        memset(&basic,0,sizeof(basic)); basic.creation_time=1234; basic.file_attributes=NFSC_FILE_ATTRIBUTE_ARCHIVE;
        memset(&standard,0,sizeof(standard)); standard.end_of_file=9876; standard.number_of_links=1;
        memset(&network,0,sizeof(network)); network.end_of_file=9876; network.file_attributes=NFSC_FILE_ATTRIBUTE_NORMAL;
        memset(&volume,0,sizeof(volume)); volume.total_allocation_units=100; volume.available_allocation_units=50;
        volume.sectors_per_allocation_unit=32; volume.bytes_per_sector=512;
        assert(nfsc_xbox_abi_write_iosb(&guest_ios,&host_ios)==0);
        assert(guest_ios.status_or_pointer==NFSC_STATUS_SUCCESS && guest_ios.information==UINT32_C(0x12345678));
        assert(nfsc_xbox_abi_file_basic_from_host(&guest_basic,&basic)==0);
        assert(guest_basic.creation_time==1234 && guest_basic.file_attributes==NFSC_FILE_ATTRIBUTE_ARCHIVE);
        assert(nfsc_xbox_abi_file_standard_from_host(&guest_standard,&standard)==0);
        assert(guest_standard.end_of_file==9876 && guest_standard.number_of_links==1);
        assert(nfsc_xbox_abi_file_network_open_from_host(&guest_network,&network)==0);
        assert(guest_network.end_of_file==9876 && guest_network.file_attributes==NFSC_FILE_ATTRIBUTE_NORMAL);
        assert(nfsc_xbox_abi_file_fs_size_from_host(&guest_volume,&volume)==0);
        assert(guest_volume.sectors_per_allocation_unit==32 && guest_volume.bytes_per_sector==512);
        host_ios.information=UINT64_C(0x100000000);
        assert(nfsc_xbox_abi_write_iosb(&guest_ios,&host_ios)==-EOVERFLOW);
    }
    assert(mkdtemp(base)!=NULL);
    snprintf(game,sizeof(game),"%s/game",base); snprintf(save,sizeof(save),"%s/save",base);
    assert(mkdir(game,0700)==0); assert(mkdir(save,0700)==0);
    snprintf(path,sizeof(path),"%s/asset.bin",game);
    FILE *f=fopen(path,"wb"); assert(f); assert(fwrite("Carbon",1,6,f)==6); fclose(f);
    assert(nfsc_xbox_fs_init(&fs,game,save)==0);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\asset.bin",NFSC_GENERIC_READ|NFSC_GENERIC_WRITE,NFSC_FILE_OPEN,0600,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==NFSC_IO_OPENED);
    st=nfsc_xbox_nt_query_volume_information_file(&fs,h,NFSC_FILE_FS_SIZE_INFORMATION,&volume,sizeof(volume),&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==sizeof(volume));
    assert(volume.sectors_per_allocation_unit==32 && volume.bytes_per_sector==512);
    assert(volume.total_allocation_units>0 && volume.available_allocation_units>=0);
    st=nfsc_xbox_nt_query_volume_information_file(&fs,h,NFSC_FILE_FS_SIZE_INFORMATION,&volume,1,&io);
    assert(st==NFSC_STATUS_INFO_LENGTH_MISMATCH);
    st=nfsc_xbox_nt_query_volume_information_file(&fs,h,1,&volume,sizeof(volume),&io);
    assert(st==NFSC_STATUS_NOT_IMPLEMENTED);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_STANDARD_INFORMATION,&standard,sizeof(standard),&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==sizeof(standard));
    assert(standard.end_of_file==6 && standard.number_of_links>=1 && standard.directory==0);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_NETWORK_OPEN_INFORMATION,&network,sizeof(network),&io);
    assert(st==NFSC_STATUS_SUCCESS && network.end_of_file==6 && network.allocation_size>=6);
    assert(network.file_attributes==NFSC_FILE_ATTRIBUTE_NORMAL);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_BASIC_INFORMATION,&basic,sizeof(basic),&io);
    assert(st==NFSC_STATUS_SUCCESS && basic.file_attributes==NFSC_FILE_ATTRIBUTE_NORMAL);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_POSITION_INFORMATION,&position,sizeof(position),&io);
    assert(st==NFSC_STATUS_SUCCESS && position.current_byte_offset==0);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_STANDARD_INFORMATION,&standard,1,&io);
    assert(st==NFSC_STATUS_INFO_LENGTH_MISMATCH);
    st=nfsc_xbox_nt_read_file(&fs,h,data,6,&off,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==6 && memcmp(data,"Carbon",6)==0);
    position.current_byte_offset=2;
    st=nfsc_xbox_nt_set_information_file(&fs,h,NFSC_FILE_POSITION_INFORMATION,&position,sizeof(position),&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==sizeof(position));
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_POSITION_INFORMATION,&position,sizeof(position),&io);
    assert(st==NFSC_STATUS_SUCCESS && position.current_byte_offset==2);
    eof.end_of_file=3;
    st=nfsc_xbox_nt_set_information_file(&fs,h,NFSC_FILE_END_OF_FILE_INFORMATION,&eof,sizeof(eof),&io);
    assert(st==NFSC_STATUS_SUCCESS);
    st=nfsc_xbox_nt_query_information_file(&fs,h,NFSC_FILE_STANDARD_INFORMATION,&standard,sizeof(standard),&io);
    assert(st==NFSC_STATUS_SUCCESS && standard.end_of_file==3);
    eof.end_of_file=-1;
    st=nfsc_xbox_nt_set_information_file(&fs,h,NFSC_FILE_END_OF_FILE_INFORMATION,&eof,sizeof(eof),&io);
    assert(st==NFSC_STATUS_INVALID_PARAMETER);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_SUCCESS);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_INVALID_HANDLE);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\new.bin",NFSC_GENERIC_WRITE,NFSC_FILE_CREATE,0600,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==NFSC_IO_CREATED);
    st=nfsc_xbox_nt_write_file(&fs,h,"OK",2,NULL,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==2);
    st=nfsc_xbox_nt_flush_buffers_file(&fs,h,&io);
    assert(st==NFSC_STATUS_SUCCESS && io.information==0);
    assert(nfsc_xbox_nt_close(&fs,h)==NFSC_STATUS_SUCCESS);
    st=nfsc_xbox_nt_create_file(&fs,&h,"D:\\new.bin",NFSC_GENERIC_WRITE,NFSC_FILE_CREATE,0600,&io);
    assert(st==NFSC_STATUS_OBJECT_NAME_COLLISION);
    nfsc_xbox_fs_destroy(&fs);
    unlink(path); snprintf(path,sizeof(path),"%s/new.bin",game); unlink(path);
    rmdir(game); rmdir(save); rmdir(base);
    puts("Xbox NT file bridge tests passed"); return 0;
}
