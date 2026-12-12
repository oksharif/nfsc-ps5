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
