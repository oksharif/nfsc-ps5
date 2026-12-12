# Xbox NT file contract (host adapter boundary)

This clean-room layer defines a narrow policy bridge between Xbox NT-style
file operations and the rooted POSIX filesystem adapter. It does not import
reference runtime implementation code and is not yet a callable kernel ABI.

## Implemented policy
- Maps all six NT create dispositions to POSIX open flags for regular files.
- Maps generic read/write/all, file read/write data and append-data access.
- Maps a selected errno subset to NTSTATUS values.
- Restricts host creation mode to permission bits (0777).

## Deliberate limitations
This is not yet a callable NtCreateFile/NtReadFile ABI shim. It does not
interpret OBJECT_ATTRIBUTES, root-directory-relative names, share-access
conflicts, file attributes, directory-only opens, events/APCs, asynchronous
completion, IO_STATUS_BLOCK, file information classes, volume geometry,
or delete-pending semantics. ENOENT alone cannot distinguish a missing leaf
from a missing parent. FILE_SUPERSEDE is approximated as create-or-truncate
and does not preserve NT replacement metadata semantics.

The existing nfsc_xbox_fs remains the filesystem authority: paths must pass
its rooted resolver and symlink-safe traversal. Never pass an untrusted
translated host path directly to POSIX syscalls.

Host tests validate mapping policy only; console ABI compatibility and FW
13.60 syscall availability remain unproven.
