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


## Synchronous filesystem adapter

`ps5/host/nfsc_xbox_fs.h/.c` now provides a small POSIX-backed boundary on
top of the path mapper:

- Initialize explicit absolute game-data and save roots.
- Resolve DOS drive paths and the currently supported device-object paths.
- Open, read, write, seek, close, stat, create a directory, and unlink.
- Errors are returned as negative POSIX `errno` values; read/write return
  byte counts on success.
- File descriptors are host descriptors, not Xbox `HANDLE` values. This
  layer does not implement NT status translation, object attributes,
  share-access arbitration, directory enumeration, asynchronous I/O,
  symbolic-link objects, or Xbox file-handle tables.

The adapter currently uses ordinary POSIX path operations. The lexical path
parser blocks traversal components, but this version does **not** prevent a
pre-existing symlink beneath a configured root from redirecting access outside
that root. It must only be used with trusted, locally staged content until a
root-fd/openat-based containment layer is added. Save subdirectories such as
`TitleData` and `UserData` must be provisioned before files beneath them
are opened; this adapter intentionally does not create parent directories.

Host CI tests exercise create/write/seek/read/stat/unlink, save-drive mapping,
invalid traversal and unsupported drives. Passing those tests validates the
synchronous adapter only, not full Xbox NT file semantics or PS5 runtime
permissions.
