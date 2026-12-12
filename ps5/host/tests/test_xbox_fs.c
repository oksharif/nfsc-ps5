#define _POSIX_C_SOURCE 200809L
#include "nfsc_xbox_fs.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char temp[] = "/tmp/nfsc-fs-test-XXXXXX";
    char game[512], save[512], xbox_file[128], data[16] = {0};
    char outside[512], linkpath[512], title_dir[600], title_file[640];
    nfsc_xbox_fs fs, badfs;
    struct stat st;
    nfsc_xbox_handle h, stale;
    ssize_t count;

    assert(mkdtemp(temp) != NULL);
    snprintf(game, sizeof(game), "%s/game", temp);
    snprintf(save, sizeof(save), "%s/save", temp);
    snprintf(outside, sizeof(outside), "%s/outside", temp);
    snprintf(linkpath, sizeof(linkpath), "%s/game/escape", temp);
    assert(mkdir(game, 0700) == 0);
    assert(mkdir(save, 0700) == 0);
    assert(mkdir(outside, 0700) == 0);
    assert(nfsc_xbox_fs_init(&fs, game, save) == 0);

    snprintf(xbox_file, sizeof(xbox_file), "D:\\career.dat");
    h = (nfsc_xbox_handle)nfsc_xbox_fs_open(&fs, xbox_file,
                                             O_CREAT | O_TRUNC | O_RDWR, 0600);
    assert((int32_t)h > 0);
    assert(nfsc_xbox_fs_write(&fs, h, "carbon", 6) == 6);
    assert(nfsc_xbox_fs_write_at(&fs, h, "X", 1, 1) == 1);
    assert(nfsc_xbox_fs_read_at(&fs, h, data, 6, 0) == 6);
    assert(memcmp(data, "cXrbon", 6) == 0);
    assert(nfsc_xbox_fs_fstat(&fs, h, &st) == 0 && st.st_size == 6);
    assert(nfsc_xbox_fs_flush(&fs, h) == 0);
    assert(nfsc_xbox_fs_set_size(&fs, h, 5) == 0);
    assert(nfsc_xbox_fs_set_size(&fs, h, 6) == 0);
    assert(nfsc_xbox_fs_seek(&fs, h, 0, SEEK_SET) == 0);
    count = nfsc_xbox_fs_read(&fs, h, data, sizeof(data));
    assert(count == 6 && memcmp(data, "cXrbo", 5) == 0 && data[5] == 0);
    stale = h;
    assert(nfsc_xbox_fs_close(&fs, h) == 0);
    assert(nfsc_xbox_fs_read(&fs, stale, data, sizeof(data)) == -EBADF);
    assert(nfsc_xbox_fs_stat(&fs, xbox_file, &st) == 0 && st.st_size == 6);
    assert(nfsc_xbox_fs_unlink(&fs, xbox_file) == 0);

    assert(symlink(outside, linkpath) == 0);
    assert(nfsc_xbox_fs_open(&fs, "D:\\escape\\owned.txt",
                             O_CREAT | O_WRONLY, 0600) == -ELOOP ||
           nfsc_xbox_fs_open(&fs, "D:\\escape\\owned.txt",
                             O_CREAT | O_WRONLY, 0600) == -ENOTDIR);
    assert(nfsc_xbox_fs_stat(&fs, "D:\\escape\\owned.txt", &st) < 0);
    assert(unlink(linkpath) == 0);

    assert(nfsc_xbox_fs_open(&fs, "D:\\..\\escape", O_RDONLY, 0) == -EINVAL);
    assert(nfsc_xbox_fs_open(&fs, "Q:\\unknown", O_RDONLY, 0) == -ENODEV);
    assert(nfsc_xbox_fs_init(&badfs, "relative", save) == -EINVAL);

    snprintf(title_dir, sizeof(title_dir), "%s/TitleData", save);
    snprintf(title_file, sizeof(title_file), "%s/profile.bin", title_dir);
    assert(mkdir(title_dir, 0700) == 0);
    h = (nfsc_xbox_handle)nfsc_xbox_fs_open(&fs, "T:\\profile.bin",
                                             O_CREAT | O_WRONLY, 0600);
    assert((int32_t)h > 0);
    assert(nfsc_xbox_fs_close(&fs, h) == 0);
    assert(unlink(title_file) == 0);
    assert(rmdir(title_dir) == 0);

    nfsc_xbox_fs_destroy(&fs);
    assert(rmdir(game) == 0);
    assert(rmdir(save) == 0);
    assert(rmdir(outside) == 0);
    assert(rmdir(temp) == 0);
    puts("Xbox filesystem adapter tests passed");
    return 0;
}
