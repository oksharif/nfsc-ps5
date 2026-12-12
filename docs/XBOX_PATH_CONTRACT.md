# Xbox path contract

The first filesystem-facing Carbon/PS5 boundary parses absolute Xbox drive paths
and maps the retail drive letters observed in the pinned Carbon runtime.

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

The mapping function uses caller-supplied roots; it does not create directories
or access files. It intentionally does not yet implement device-object paths
(`\\Device\\CdRom0`, hard-disk partitions), partition image devices, or
title-created symbolic-link overrides. Those behaviors exist in the upstream
runtime and need separate Carbon-specific implementation and tests. The table
above is based on the pinned `kernel_path.c` retail path rules, not on
assumptions from another PS5 port.

## Host validation

```sh
cmake -S ps5/host -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

The standalone CMake target is also linked into the PS5 host contract target.
Host-only tests are disabled during cross-compilation. This is a path
translation contract, not yet a complete PS5 filesystem backend.
