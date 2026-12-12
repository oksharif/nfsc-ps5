#define _POSIX_C_SOURCE 200809L
#include "nfsc_xbox_fs.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#if !defined(O_NOFOLLOW) || !defined(O_DIRECTORY)
#error "Secure Xbox filesystem requires O_NOFOLLOW and O_DIRECTORY"
#endif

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

static void lock_handles(nfsc_xbox_fs *fs)
{
    while (atomic_flag_test_and_set_explicit(&fs->handle_lock,
                                              memory_order_acquire)) { }
}

static void unlock_handles(nfsc_xbox_fs *fs)
{
    atomic_flag_clear_explicit(&fs->handle_lock, memory_order_release);
}

int nfsc_xbox_fs_init(nfsc_xbox_fs *fs, const char *game_root,
                      const char *save_root)
{
    int result;
    if (!fs)
        return -EINVAL;
    memset(fs, 0, sizeof(*fs));
    fs->game_root_fd = -1;
    fs->save_root_fd = -1;
    atomic_flag_clear(&fs->handle_lock);

    result = copy_root(fs->game_root, sizeof(fs->game_root), game_root);
    if (result != 0)
        return result;
    result = copy_root(fs->save_root, sizeof(fs->save_root), save_root);
    if (result != 0)
        return result;

    fs->game_root_fd = open(fs->game_root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fs->game_root_fd < 0)
        return -errno;
    fs->save_root_fd = open(fs->save_root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fs->save_root_fd < 0) {
        result = -errno;
        close(fs->game_root_fd);
        fs->game_root_fd = -1;
        return result;
    }
    fs->next_generation = 1;
    fs->initialized = 1;
    return 0;
}

void nfsc_xbox_fs_destroy(nfsc_xbox_fs *fs)
{
    size_t i;
    if (!fs || !fs->initialized)
        return;
    lock_handles(fs);
    for (i = 0; i < NFSC_FS_MAX_HANDLES; ++i) {
        if (fs->handles[i].token != 0) {
            close(fs->handles[i].fd);
            fs->handles[i].token = 0;
            fs->handles[i].fd = -1;
        }
    }
    fs->initialized = 0;
    unlock_handles(fs);
    close(fs->game_root_fd);
    close(fs->save_root_fd);
    fs->game_root_fd = -1;
    fs->save_root_fd = -1;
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

    if (xbox_path[0] == '\\') {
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

/* Convert a mapped absolute path back to a root-relative path. */
static int get_root_relative(const nfsc_xbox_fs *fs, const char *xbox_path,
                             int *root_fd, char *relative, size_t capacity)
{
    char absolute[NFSC_FS_PATH_CAPACITY];
    const char *root;
    size_t root_len;
    int result = nfsc_xbox_fs_resolve(fs, xbox_path, absolute, sizeof(absolute));
    if (result != 0)
        return result;

    if (strncmp(absolute, fs->game_root, strlen(fs->game_root)) == 0 &&
        (absolute[strlen(fs->game_root)] == '/' ||
         absolute[strlen(fs->game_root)] == '\0')) {
        root = fs->game_root;
        *root_fd = fs->game_root_fd;
    } else if (strncmp(absolute, fs->save_root, strlen(fs->save_root)) == 0 &&
        (absolute[strlen(fs->save_root)] == '/' ||
         absolute[strlen(fs->save_root)] == '\0')) {
        root = fs->save_root;
        *root_fd = fs->save_root_fd;
    } else {
        return -EPERM;
    }

    root_len = strlen(root);
    while (absolute[root_len] == '/')
        ++root_len;
    if (strlen(absolute + root_len) >= capacity)
        return -ENAMETOOLONG;
    strcpy(relative, absolute + root_len);
    if (relative[0] == '\0')
        strcpy(relative, ".");
    return 0;
}

/* Open the parent directory by walking each component with O_NOFOLLOW. */
static int open_parent(int root_fd, const char *relative, char *leaf,
                       size_t leaf_capacity)
{
    char path[NFSC_FS_PATH_CAPACITY];
    char *cursor, *slash;
    int current, next;
    size_t leaf_len;

    if (!relative || relative[0] == '\0' || strcmp(relative, ".") == 0)
        return -EISDIR;
    if (strlen(relative) >= sizeof(path))
        return -ENAMETOOLONG;
    strcpy(path, relative);
    cursor = path;
    current = dup(root_fd);
    if (current < 0)
        return -errno;

    for (;;) {
        slash = strchr(cursor, '/');
        if (!slash)
            break;
        *slash = '\0';
        if (cursor[0] == '\0' || strcmp(cursor, ".") == 0 ||
            strcmp(cursor, "..") == 0) {
            close(current);
            return -EINVAL;
        }
        next = openat(current, cursor,
                      O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (next < 0) {
            int error = errno;
            close(current);
            return -error;
        }
        close(current);
        current = next;
        cursor = slash + 1;
    }

    leaf_len = strlen(cursor);
    if (leaf_len == 0 || leaf_len >= leaf_capacity ||
        strcmp(cursor, ".") == 0 || strcmp(cursor, "..") == 0) {
        close(current);
        return -EINVAL;
    }
    memcpy(leaf, cursor, leaf_len + 1);
    return current;
}

static int open_secure(nfsc_xbox_fs *fs, const char *xbox_path,
                       int flags, mode_t mode)
{
    char relative[NFSC_FS_PATH_CAPACITY], leaf[256];
    int root_fd, parent_fd, fd, result;
    result = get_root_relative(fs, xbox_path, &root_fd, relative,
                               sizeof(relative));
    if (result != 0)
        return result;
    parent_fd = open_parent(root_fd, relative, leaf, sizeof(leaf));
    if (parent_fd < 0)
        return parent_fd;
    fd = openat(parent_fd, leaf, flags | O_NOFOLLOW | O_CLOEXEC, mode);
    result = fd < 0 ? -errno : fd;
    close(parent_fd);
    return result;
}

static int allocate_handle(nfsc_xbox_fs *fs, int fd)
{
    size_t i;
    nfsc_xbox_handle token;
    lock_handles(fs);
    for (i = 0; i < NFSC_FS_MAX_HANDLES; ++i)
        if (fs->handles[i].token == 0)
            break;
    if (i == NFSC_FS_MAX_HANDLES) {
        unlock_handles(fs);
        close(fd);
        return -EMFILE;
    }
    if (fs->next_generation == 0 || fs->next_generation > 0x007fffffU)
        fs->next_generation = 1;
    token = (fs->next_generation++ << 8) | (nfsc_xbox_handle)(i + 1);
    fs->handles[i].fd = fd;
    fs->handles[i].token = token;
    unlock_handles(fs);
    return (int)token;
}

static int find_handle_locked(nfsc_xbox_fs *fs, nfsc_xbox_handle token)
{
    size_t i;
    for (i = 0; i < NFSC_FS_MAX_HANDLES; ++i)
        if (fs->handles[i].token == token)
            return (int)i;
    return -1;
}

int nfsc_xbox_fs_open(nfsc_xbox_fs *fs, const char *xbox_path,
                      int flags, mode_t mode)
{
    int fd;
    if (!fs || !fs->initialized)
        return -EINVAL;
    fd = open_secure(fs, xbox_path, flags, mode);
    if (fd < 0)
        return fd;
    return allocate_handle(fs, fd);
}

ssize_t nfsc_xbox_fs_read(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          void *buffer, size_t length)
{
    ssize_t result;
    int index;
    if (!fs || !fs->initialized || (!buffer && length != 0))
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = read(fs->handles[index].fd, buffer, length);
    result = result < 0 ? (ssize_t)-errno : result;
    unlock_handles(fs);
    return result;
}

ssize_t nfsc_xbox_fs_write(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                           const void *buffer, size_t length)
{
    ssize_t result;
    int index;
    if (!fs || !fs->initialized || (!buffer && length != 0))
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = write(fs->handles[index].fd, buffer, length);
    result = result < 0 ? (ssize_t)-errno : result;
    unlock_handles(fs);
    return result;
}

off_t nfsc_xbox_fs_seek(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                        off_t offset, int whence)
{
    off_t result;
    int index;
    if (!fs || !fs->initialized)
        return (off_t)-EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return (off_t)-EBADF;
    }
    result = lseek(fs->handles[index].fd, offset, whence);
    result = result < 0 ? (off_t)-errno : result;
    unlock_handles(fs);
    return result;
}


ssize_t nfsc_xbox_fs_read_at(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                             void *buffer, size_t length, off_t offset)
{
    ssize_t result;
    int index;
    if (!fs || !fs->initialized || offset < 0 || (!buffer && length != 0))
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = pread(fs->handles[index].fd, buffer, length, offset);
    result = result < 0 ? (ssize_t)-errno : result;
    unlock_handles(fs);
    return result;
}

ssize_t nfsc_xbox_fs_write_at(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                              const void *buffer, size_t length, off_t offset)
{
    ssize_t result;
    int index;
    if (!fs || !fs->initialized || offset < 0 || (!buffer && length != 0))
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = pwrite(fs->handles[index].fd, buffer, length, offset);
    result = result < 0 ? (ssize_t)-errno : result;
    unlock_handles(fs);
    return result;
}

int nfsc_xbox_fs_flush(nfsc_xbox_fs *fs, nfsc_xbox_handle handle)
{
    int index, result;
    if (!fs || !fs->initialized)
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = fsync(fs->handles[index].fd) == 0 ? 0 : -errno;
    unlock_handles(fs);
    return result;
}

int nfsc_xbox_fs_fstat(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                       struct stat *info)
{
    int index, result;
    if (!fs || !fs->initialized || !info)
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = fstat(fs->handles[index].fd, info) == 0 ? 0 : -errno;
    unlock_handles(fs);
    return result;
}

int nfsc_xbox_fs_fstatvfs(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          struct statvfs *info)
{
    int index, result;
    if (!fs || !fs->initialized || !info)
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = fstatvfs(fs->handles[index].fd, info) == 0 ? 0 : -errno;
    unlock_handles(fs);
    return result;
}

int nfsc_xbox_fs_set_size(nfsc_xbox_fs *fs, nfsc_xbox_handle handle,
                          off_t size)
{
    int index, result;
    if (!fs || !fs->initialized || size < 0)
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    result = ftruncate(fs->handles[index].fd, size) == 0 ? 0 : -errno;
    unlock_handles(fs);
    return result;
}

int nfsc_xbox_fs_close(nfsc_xbox_fs *fs, nfsc_xbox_handle handle)
{
    int index, fd, result;
    if (!fs || !fs->initialized)
        return -EINVAL;
    lock_handles(fs);
    index = find_handle_locked(fs, handle);
    if (index < 0) {
        unlock_handles(fs);
        return -EBADF;
    }
    fd = fs->handles[index].fd;
    fs->handles[index].fd = -1;
    fs->handles[index].token = 0;
    result = close(fd) == 0 ? 0 : -errno;
    unlock_handles(fs);
    return result;
}

static int secure_parent_operation(nfsc_xbox_fs *fs, const char *xbox_path,
                                   char *leaf, size_t leaf_capacity,
                                   int *parent_fd)
{
    char relative[NFSC_FS_PATH_CAPACITY];
    int root_fd, result;
    result = get_root_relative(fs, xbox_path, &root_fd, relative,
                               sizeof(relative));
    if (result != 0)
        return result;
    *parent_fd = open_parent(root_fd, relative, leaf, leaf_capacity);
    return *parent_fd < 0 ? *parent_fd : 0;
}

int nfsc_xbox_fs_stat(nfsc_xbox_fs *fs, const char *xbox_path,
                      struct stat *info)
{
    char leaf[256];
    int parent_fd, result;
    if (!info)
        return -EINVAL;
    result = secure_parent_operation(fs, xbox_path, leaf, sizeof(leaf),
                                     &parent_fd);
    if (result != 0)
        return result;
    result = fstatat(parent_fd, leaf, info, AT_SYMLINK_NOFOLLOW) == 0
        ? 0 : -errno;
    close(parent_fd);
    return result;
}

int nfsc_xbox_fs_mkdir(nfsc_xbox_fs *fs, const char *xbox_path, mode_t mode)
{
    char leaf[256];
    int parent_fd, result;
    result = secure_parent_operation(fs, xbox_path, leaf, sizeof(leaf),
                                     &parent_fd);
    if (result != 0)
        return result;
    result = mkdirat(parent_fd, leaf, mode) == 0 ? 0 : -errno;
    close(parent_fd);
    return result;
}

int nfsc_xbox_fs_unlink(nfsc_xbox_fs *fs, const char *xbox_path)
{
    char leaf[256];
    int parent_fd, result;
    result = secure_parent_operation(fs, xbox_path, leaf, sizeof(leaf),
                                     &parent_fd);
    if (result != 0)
        return result;
    result = unlinkat(parent_fd, leaf, 0) == 0 ? 0 : -errno;
    close(parent_fd);
    return result;
}
