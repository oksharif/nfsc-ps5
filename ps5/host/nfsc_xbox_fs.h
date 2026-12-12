#ifndef NFSC_XBOX_FS_H
#define NFSC_XBOX_FS_H

#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "nfsc_xbox_path.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_FS_PATH_CAPACITY 4096
#define NFSC_FS_MAX_HANDLES 128

typedef uint32_t nfsc_xbox_handle;

typedef struct nfsc_xbox_fs_handle_entry {
    nfsc_xbox_handle token;
    int fd;
} nfsc_xbox_fs_handle_entry;

typedef struct nfsc_xbox_fs {
    char game_root[NFSC_FS_PATH_CAPACITY];
    char save_root[NFSC_FS_PATH_CAPACITY];
    int game_root_fd;
    int save_root_fd;
    uint32_t next_generation;
    atomic_flag handle_lock;
    nfsc_xbox_fs_handle_entry handles[NFSC_FS_MAX_HANDLES];
    int initialized;
} nfsc_xbox_fs;

/* Roots must already exist and be absolute directories. Returns 0 or -errno. */
int nfsc_xbox_fs_init(nfsc_xbox_fs *fs, const char *game_root,
                      const char *save_root);
void nfsc_xbox_fs_destroy(nfsc_xbox_fs *fs);

/* Diagnostic only: resolve an Xbox path to its configured absolute host path. */
int nfsc_xbox_fs_resolve(const nfsc_xbox_fs *fs, const char *xbox_path,
                         char *host_path, size_t host_capacity);

/* Xbox-facing synchronous API. Handles are opaque generation-tagged tokens,
 * never raw host descriptors. All path traversal is rooted and rejects
 * symlinks in every component. Return handles/counts on success, -errno on
 * failure. Calls are safe to use from multiple threads. */
int nfsc_xbox_fs_open(nfsc_xbox_fs *fs, const char *xbox_path,
                      int flags, mode_t mode);
ssize_t nfsc_xbox_fs_read(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          void *buffer, size_t length);
ssize_t nfsc_xbox_fs_write(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                           const void *buffer, size_t length);
off_t nfsc_xbox_fs_seek(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                        off_t offset, int whence);
ssize_t nfsc_xbox_fs_read_at(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                             void *buffer, size_t length, off_t offset);
ssize_t nfsc_xbox_fs_write_at(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                              const void *buffer, size_t length, off_t offset);
int nfsc_xbox_fs_flush(nfsc_xbox_fs *fs, nfsc_xbox_handle handle);
int nfsc_xbox_fs_fstat(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                       struct stat *info);
int nfsc_xbox_fs_fstatvfs(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          struct statvfs *info);
int nfsc_xbox_fs_set_size(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          off_t size);
int nfsc_xbox_fs_close(nfsc_xbox_fs *fs, nfsc_xbox_handle handle);
int nfsc_xbox_fs_stat(nfsc_xbox_fs *fs, const char *xbox_path,
                      struct stat *info);
int nfsc_xbox_fs_mkdir(nfsc_xbox_fs *fs, const char *xbox_path, mode_t mode);
int nfsc_xbox_fs_unlink(nfsc_xbox_fs *fs, const char *xbox_path);

#ifdef __cplusplus
}
#endif
#endif
