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
    nfsc_xbox_fs fs;
    struct stat st;
    int fd;
    ssize_t count;

    assert(mkdtemp(temp) != NULL);
    snprintf(game, sizeof(game), "%s/game", temp);
    snprintf(save, sizeof(save), "%s/save", temp);
    assert(mkdir(game, 0700) == 0);
    assert(mkdir(save, 0700) == 0);
    assert(nfsc_xbox_fs_init(&fs, game, save) == 0);

    snprintf(xbox_file, sizeof(xbox_file), "D:\\\\career.dat");
    fd = nfsc_xbox_fs_open(&fs, xbox_file, O_CREAT | O_TRUNC | O_RDWR, 0600);
    assert(fd >= 0);
    assert(nfsc_xbox_fs_write(fd, "carbon", 6) == 6);
    assert(nfsc_xbox_fs_seek(fd, 0, SEEK_SET) == 0);
    count = nfsc_xbox_fs_read(fd, data, sizeof(data));
    assert(count == 6 && memcmp(data, "carbon", 6) == 0);
    assert(nfsc_xbox_fs_close(fd) == 0);
    assert(nfsc_xbox_fs_stat(&fs, xbox_file, &st) == 0 && st.st_size == 6);
    assert(nfsc_xbox_fs_unlink(&fs, xbox_file) == 0);

    assert(nfsc_xbox_fs_open(&fs, "D:\\\\..\\escape", O_RDONLY, 0) == -EINVAL);
    assert(nfsc_xbox_fs_open(&fs, "Q:\\\\unknown", O_RDONLY, 0) == -ENODEV);
    assert(nfsc_xbox_fs_init(&fs, "relative", save) == -EINVAL);

    {
        char title_dir[600];
        snprintf(title_dir, sizeof(title_dir), "%s/TitleData", save);
        assert(mkdir(title_dir, 0700) == 0);
        fd = nfsc_xbox_fs_open(&fs, "T:\\\\profile.bin",
                               O_CREAT | O_WRONLY, 0600);
        assert(fd >= 0);
        assert(nfsc_xbox_fs_close(fd) == 0);
        assert(unlink((snprintf(title_dir, sizeof(title_dir),
            "%s/TitleData/profile.bin", save), title_dir)) == 0);
        assert(rmdir((snprintf(title_dir, sizeof(title_dir),
            "%s/TitleData", save), title_dir)) == 0);
    }

    assert(rmdir(game) == 0);
    assert(rmdir(save) == 0);
    assert(rmdir(temp) == 0);
    puts("Xbox filesystem adapter tests passed");
    return 0;
}
