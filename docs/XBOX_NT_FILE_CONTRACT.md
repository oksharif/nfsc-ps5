# Xbox NT file contract (host adapter boundary)

This clean-room layer provides a deliberately narrow, synchronous NT-shaped
file API over the rooted POSIX filesystem adapter. It is not a binary-compatible
Xbox kernel ABI and does not import reference runtime implementation code.

The separate ABI declarations in `nfsc_xbox_nt_file.h` and converters in `nfsc_xbox_abi.c`
converters define the guest-facing 32-bit layouts independently from the host
adapter structures. In particular, Xbox `IO_STATUS_BLOCK` is 8 bytes
(status/pointer plus 32-bit information), while the host adapter IOSB is 16
bytes. Guest code must use the explicit conversion functions; it must never
cast a host IOSB or host information structure directly into guest memory.
Compile-time layout assertions and host tests guard the currently modeled
Xbox x86 structure sizes. This is a conversion boundary, not yet a complete
guest virtual-memory bridge or a claim that every XDK packing variant has
been validated on console.

## Implemented operations

- `NtCreateFile`-shaped create/open bridge for regular files and six create
  dispositions, with IOSB-style status/information reporting.
- `NtReadFile` and `NtWriteFile`, using current-position or explicit-offset I/O.
- `NtFlushBuffersFile` using the filesystem adapter's `fsync` operation.
- `NtClose` with stale-handle rejection.
- `NtQueryInformationFile` supports:
  - `FileBasicInformation` (class 4): timestamps and readonly/directory/normal
    attributes. Creation time is zero because portable POSIX stat has no
    portable birth-time field; timestamps have one-second precision here.
  - `FileStandardInformation` (class 5): allocation size, EOF, link count,
    delete-pending (always false), and directory flag.
  - `FilePositionInformation` (class 14): current byte offset.
  - `FileNetworkOpenInformation` (class 34): timestamps, EOF, rounded allocation size,
    and attributes for path/metadata probes.
- `NtQueryVolumeInformationFile` supports:
  - `FileFsSizeInformation` (class 3): reports total and available allocation
    units derived from the backing filesystem capacity of the already-open
    handle, while exposing Xbox FATX geometry as 32 sectors per allocation
    unit × 512 bytes per sector (16 KiB per cluster). Capacity is rounded down
    to whole 16 KiB units; it does not claim the host filesystem itself uses
    FATX or has FATX on-disk geometry.

- `NtSetInformationFile` supports:
  - `FilePositionInformation` (class 14): seek to a nonnegative byte offset.
  - `FileEndOfFileInformation` (class 20): truncate/extend to a nonnegative size.

For volume queries, the filesystem capacity is obtained with `fstatvfs` on the validated open handle, so game and save handles report the capacity of their respective backing mounts. Unsupported information classes return `STATUS_NOT_IMPLEMENTED`. Short buffers
return `STATUS_INFO_LENGTH_MISMATCH`; IOSB information is the number of bytes
returned or consumed for information queries/sets.

## Deliberate limitations

This is an adapter contract, not the exact Xbox XDK ABI. Structure layout and
class numbering must still be verified against the target XDK headers before
wiring game imports. Share-access arbitration, OBJECT_ATTRIBUTES, root-relative
names, asynchronous I/O, events/APCs, directory enumeration, rename/link,
delete-pending, allocation reservation, and setting basic timestamps/attributes
are not implemented. FileStandardInformation and FileNetworkOpenInformation allocation sizes are
reported rounded to 4 KiB, matching the Carbon compatibility layer's current
metadata convention; this is not a claim about the physical host allocation unit. FileBasicInformation creation time is unavailable and
reported as zero.

The filesystem authority remains `nfsc_xbox_fs`: all paths must pass its rooted
resolver and symlink-safe traversal. Never pass an untrusted translated host
path directly to POSIX syscalls. Host tests validate this adapter only; console
ABI compatibility and FW 13.60 syscall availability remain unproven.
