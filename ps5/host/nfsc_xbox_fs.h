#ifndef NFSC_XBOX_FS_H
#define NFSC_XBOX_FS_H

#include <stddef.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "nfsc_xbox_path.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_FS_PATH_CAPACITY 4096

typedef struct nfsc_xbox_fs {
    char game_root[NFSC_FS_PATH_CAPACITY];
    char save_root[NFSC_FS_PATH_CAPACITY];
    int initialized;
} nfsc_xbox_fs;

/* Roots must already exist and be absolute paths. Returns 0 or -errno. */
int nfsc_xbox_fs_init(nfsc_xbox_fs *fs, const char *game_root,
                      const char *save_root);

/* Resolve an Xbox drive/device path into a host path. */
int nfsc_xbox_fs_resolve(const nfsc_xbox_fs *fs, const char *xbox_path,
                         char *host_path, size_t host_capacity);

/* Synchronous POSIX adapter. Return fd/count/offset on success, -errno on
 * failure. Handles are host descriptors for now, NOT Xbox HANDLE values. */
int nfsc_xbox_fs_open(nfsc_xbox_fs *fs, const char *xbox_path,
                      int flags, mode_t mode);
ssize_t nfsc_xbox_fs_read(int fd, void *buffer, size_t length);
ssize_t nfsc_xbox_fs_write(int fd, const void *buffer, size_t length);
off_t nfsc_xbox_fs_seek(int fd, off_t offset, int whence);
int nfsc_xbox_fs_close(int fd);
int nfsc_xbox_fs_stat(nfsc_xbox_fs *fs, const char *xbox_path,
                      struct stat *info);
int nfsc_xbox_fs_mkdir(nfsc_xbox_fs *fs, const char *xbox_path, mode_t mode);
int nfsc_xbox_fs_unlink(nfsc_xbox_fs *fs, const char *xbox_path);

#ifdef __cplusplus
}
#endif
#endif
