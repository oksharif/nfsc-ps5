# Xbox path contract

The first filesystem-facing Carbon/PS5 boundary parses Xbox drive paths and
maps the retail drive letters and device-object paths observed in the pinned
Carbon runtime.

## Drive mapping recovered from Carbon

| Xbox drive | Host-side root |
|---|---|
| C:, D:, Y: | configured game-data root |
| T: | save root / `TitleData` |
| U: | save root / `UserData` |
| Z: | save root / `Cache` |

The parser accepts DOS-style paths such as `D:\\cars\\career.dat` and the
NT object-manager form `\\??\\D:\\cars\\career.dat`. It normalizes
separators and rejects drive-relative paths, traversal components, forbidden
filename characters, and output truncation.

## Device-object mapping

- `\\Device\\CdRom0\\...` maps under the game-data root.
- `\\Device\\Harddisk0\\Partition1\\...` and
  `Partition2\\...` map under the game-data root.
- `Partition3\\...`, `Partition4\\...`, and `Partition5\\...`
  map under `save-root/Cache`.
- Opening a bare `PartitionN` device maps to
  `save-root/PartitionN.img` for N=0 through 5.

This mirrors the audited POSIX path rules in the pinned Carbon
`xboxrecomp/src/kernel/kernel_path.c`. The current contract deliberately
does not yet implement title-created symbolic-link overrides, actual partition
image creation/formatting, file handles, asynchronous I/O, or the complete
Xbox filesystem semantics.

## Host validation

```sh
cmake -S ps5/host -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

The standalone CMake target is linked into the PS5 host contract target.
Host-only tests are disabled during cross-compilation. The passing CI run
validates this path-translation contract only; it is not a PS5 filesystem
backend or a launchable game.


## Synchronous filesystem and handle adapter

`ps5/host/nfsc_xbox_fs.h/.c` provides a POSIX-backed boundary on top of
the Xbox path mapper:

- Initialization opens and retains directory descriptors for the configured
  absolute game-data and save roots. Both directories must already exist.
- Xbox DOS drive paths and the supported device-object paths are resolved
  relative to one of those roots.
- Parent components are traversed with `openat(O_DIRECTORY | O_NOFOLLOW)`;
  the final component is opened with `openat(O_NOFOLLOW)`. Metadata and
  mutations use `fstatat(AT_SYMLINK_NOFOLLOW)`, `mkdirat`, and `unlinkat`.
  This rejects symlinks in path components rather than following them outside
  the configured roots. Compilation intentionally fails if the platform
  lacks the required no-follow/directory flags.
- Open/read/write/seek/flush/metadata/resize/close use opaque, generation-tagged 32-bit handles
  backed by a bounded 128-entry table. Explicit-offset `pread`/`pwrite` operations preserve the shared file cursor. Stale handles fail with `-EBADF`.
  The table and descriptor operations are serialized with a C11 atomic lock.
- Errors are negative POSIX `errno` values; read/write return byte counts
  on success. Handles are adapter tokens, not yet Xbox kernel `HANDLE`
  values or NT object-manager semantics.
- `nfsc_xbox_fs_destroy` closes outstanding descriptors and root handles.
  The caller must stop concurrent filesystem operations before destroying it.

The adapter is synchronous. It does not yet implement NT status translation,
object attributes, share-access arbitration, directory enumeration,
asynchronous I/O, symbolic-link objects, or Xbox kernel handle semantics.
Save subdirectories such as `TitleData` and `UserData` must be provisioned
before files beneath them are opened; parent-directory creation is not
implicit.

Host CI tests exercise file lifecycle, stale-handle rejection, save-drive
mapping, invalid traversal, unsupported drives, and rejection of symlink
escapes. Passing those tests validates this adapter only, not the complete
Xbox NT filesystem contract or PS5 runtime permissions.
