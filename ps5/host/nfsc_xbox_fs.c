#define _POSIX_C_SOURCE 200809L
#include "nfsc_xbox_fs.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

static int copy_root(char *out, size_t capacity, const char *input)
{
    size_t length;
    if (!input || input[0] != '/')
        return -EINVAL;
    length = strlen(input);
    while (length > 1 && input[length - 1] == '/')
        --length;
    if (length >= capacity)
        return -ENAMETOOLONG;
    memcpy(out, input, length);
    out[length] = '\0';
    return 0;
}

int nfsc_xbox_fs_init(nfsc_xbox_fs *fs, const char *game_root,
                      const char *save_root)
{
    int result;
    if (!fs)
        return -EINVAL;
    memset(fs, 0, sizeof(*fs));
    result = copy_root(fs->game_root, sizeof(fs->game_root), game_root);
    if (result != 0)
        return result;
    result = copy_root(fs->save_root, sizeof(fs->save_root), save_root);
    if (result != 0) {
        memset(fs, 0, sizeof(*fs));
        return result;
    }
    fs->initialized = 1;
    return 0;
}

int nfsc_xbox_fs_resolve(const nfsc_xbox_fs *fs, const char *xbox_path,
                         char *host_path, size_t host_capacity)
{
    char drive;
    char relative[NFSC_FS_PATH_CAPACITY];
    int result;
    if (!fs || !fs->initialized || !xbox_path || !host_path ||
        host_capacity == 0)
        return -EINVAL;

    if (xbox_path[0] == '\\\\') {
        result = nfsc_xbox_device_path_map(xbox_path, fs->game_root,
            fs->save_root, host_path, host_capacity);
        return result == -2 ? -ENAMETOOLONG :
               result == -3 ? -ENODEV : result == 0 ? 0 : -EINVAL;
    }

    result = nfsc_xbox_path_parse(xbox_path, &drive, relative,
                                 sizeof(relative));
    if (result != 0)
        return result == -2 ? -ENAMETOOLONG : -EINVAL;
    result = nfsc_xbox_path_map(drive, relative, fs->game_root,
        fs->save_root, host_path, host_capacity);
    return result == -2 ? -ENAMETOOLONG :
           result == -3 ? -ENODEV : result == 0 ? 0 : -EINVAL;
}

int nfsc_xbox_fs_open(nfsc_xbox_fs *fs, const char *xbox_path,
                      int flags, mode_t mode)
{
    char host_path[NFSC_FS_PATH_CAPACITY];
    int result = nfsc_xbox_fs_resolve(fs, xbox_path, host_path,
                                      sizeof(host_path));
    int fd;
    if (result != 0)
        return result;
    fd = open(host_path, flags, mode);
    return fd < 0 ? -errno : fd;
}

ssize_t nfsc_xbox_fs_read(int fd, void *buffer, size_t length)
{
    ssize_t result = read(fd, buffer, length);
    return result < 0 ? (ssize_t)-errno : result;
}

ssize_t nfsc_xbox_fs_write(int fd, const void *buffer, size_t length)
{
    ssize_t result = write(fd, buffer, length);
    return result < 0 ? (ssize_t)-errno : result;
}

off_t nfsc_xbox_fs_seek(int fd, off_t offset, int whence)
{
    off_t result = lseek(fd, offset, whence);
    return result < 0 ? (off_t)-errno : result;
}

int nfsc_xbox_fs_close(int fd)
{
    return close(fd) == 0 ? 0 : -errno;
}

int nfsc_xbox_fs_stat(nfsc_xbox_fs *fs, const char *xbox_path,
                      struct stat *info)
{
    char host_path[NFSC_FS_PATH_CAPACITY];
    int result;
    if (!info)
        return -EINVAL;
    result = nfsc_xbox_fs_resolve(fs, xbox_path, host_path,
                                  sizeof(host_path));
    if (result != 0)
        return result;
    return stat(host_path, info) == 0 ? 0 : -errno;
}

int nfsc_xbox_fs_mkdir(nfsc_xbox_fs *fs, const char *xbox_path, mode_t mode)
{
    char host_path[NFSC_FS_PATH_CAPACITY];
    int result = nfsc_xbox_fs_resolve(fs, xbox_path, host_path,
                                      sizeof(host_path));
    if (result != 0)
        return result;
    return mkdir(host_path, mode) == 0 ? 0 : -errno;
}

int nfsc_xbox_fs_unlink(nfsc_xbox_fs *fs, const char *xbox_path)
{
    char host_path[NFSC_FS_PATH_CAPACITY];
    int result = nfsc_xbox_fs_resolve(fs, xbox_path, host_path,
                                      sizeof(host_path));
    if (result != 0)
        return result;
    return unlink(host_path) == 0 ? 0 : -errno;
}
