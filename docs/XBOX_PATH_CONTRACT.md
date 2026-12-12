# Xbox path contract

The first filesystem-facing Carbon/PS5 boundary is a platform-independent
parser for absolute Xbox drive paths. It accepts DOS-style drive roots such as
`D:\\` and `T:\\`, normalizes separators to `/`, and preserves the drive
letter separately so a later PS5 mount table can map each virtual drive.

The parser rejects drive-relative paths, traversal components (`.` and
`..`), forbidden filename characters, control characters, and output
truncation. It does not access the filesystem or decide what Xbox drives map to.
That mapping must be based on Carbon's actual file-open call sites and content
layout, not assumptions borrowed from another game.

## Host validation

```sh
cmake -S ps5/host -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

This is a portable contract and unit test, not yet a PS5 filesystem backend.
