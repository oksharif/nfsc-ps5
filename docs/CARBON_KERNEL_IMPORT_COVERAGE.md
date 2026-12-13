# Carbon kernel import coverage and next integration gates

Pinned reference: `antoxa2584x/nfsc-sw` at
`655ec76ccec0756a00ee017b099f89461f496f82`. This is an API inventory only;
it is not permission to copy title-specific or otherwise unlicensed code.

## Current port coverage

The PS5 branch currently has a clean-room, synchronous file adapter and a
separate guest ABI bridge for the following operations:

- `NtCreateFile`, `NtOpenFile`, `NtReadFile`, `NtWriteFile`, `NtClose`
- `NtFlushBuffersFile`
- `NtQueryInformationFile`: Basic (4), Standard (5), Position (14), and
  NetworkOpen (34)
- `NtSetInformationFile`: EndOfFile (20) and Position (14)
- `NtQueryVolumeInformationFile`: FsSize (3)

These are adapter implementations and host tests, not yet a runtime hookup
against Carbon-generated code or a console-verified Xbox ABI.

## Confirmed gaps in the pinned kernel surface

The pinned `kernel_file.c` also implements or declares these file-facing
operations that are not routed by the current PS5 file dispatcher:

| API / information class | Current status | Integration gate |
|---|---|---|
| `NtQueryFullAttributesFile` | Not routed | Parse Xbox 32-bit OBJECT_ATTRIBUTES + ANSI_STRING; safely stat through rooted path resolver; emit guest FILE_NETWORK_OPEN_INFORMATION. |
| `NtQueryDirectoryFile` / DirectoryInformation (1) | Not routed | Requires directory handle enumeration, restart/single-entry semantics, variable-length guest records, and correct buffer overflow/status behavior. |
| `NtDeleteFile` / DispositionInformation (13) | Not routed | Requires delete-pending/handle lifetime semantics; do not approximate with an unsafe path unlink. |
| RenameInformation (10) | Not routed | Requires guest structure parsing, root-relative path policy, atomic rooted rename, and cross-root rejection. |
| AllocationInformation (19) | Not routed | Must distinguish allocation reservation from EOF changes and confirm the PS5 backend's allocation primitive. |
| InternalInformation (6), StreamInformation (36) | Not routed | Need observed title usage and a deliberate stable-ID/stream policy before implementation. |
| VolumeInformation (1), DeviceInformation (4), AttributeInformation (5), FullSizeInformation (7) | Not routed | Add only after the XBE import/use audit establishes which classes Carbon actually queries. |

The upstream kernel file layer additionally exposes `NtFsControlFile`,
`NtDeviceIoControlFile`, and symbolic-link operations. These are not covered
by the current adapter.

## Thread and synchronization evidence

The pinned source has concrete implementations for:

- Thread lifecycle and scheduling: `PsCreateSystemThreadEx`,
  `PsTerminateSystemThread`, `KeDelayExecutionThread`,
  `KeSetBasePriorityThread`, `KeQueryBasePriorityThread`,
  `KeAlertThread`, `NtYieldExecution`, suspend/resume, and duplicate-object.
- Synchronization: event and semaphore creation/signaling, single/multiple
  waits, mutants, timers, and DPC initialization.
- Memory: contiguous/system memory allocation, physical-page locking,
  address-protection queries/updates, kernel stacks, and virtual-memory
  allocation/query/free.

The generic runtime vtable currently models guest memory, host threads,
monotonic clock/sleep, and optional event wait objects. It does **not** yet
model Xbox handle/object identity, semaphores, mutants, timers/DPCs, alertable
wait/APC delivery, suspend/resume, IRQL, physical-page locking, or Xbox
allocation/protection semantics. These must not be treated as implemented
merely because the generic host boundary exists.

## Implementation order after XBE import inventory

1. Run the actual Carbon XBE import/thunk audit and record only imports and
   call sites present in this title. Do not implement every upstream export
   speculatively.
2. If present, add `NtQueryFullAttributesFile` first: it is a bounded,
   synchronous path metadata operation and can reuse the rooted resolver and
   the existing NetworkOpen ABI converter.
3. Add directory enumeration only when its actual call patterns are known;
   design buffer packing and restart behavior against the observed Carbon
   call sites.
4. Implement file delete/rename/allocation only with explicit handle/path
   lifetime and backend semantics; unsupported cases must return a deliberate
   NTSTATUS rather than silently succeeding.
5. Derive thread, wait, timer, and memory requirements from the generated
   import/call inventory. Expand the platform vtable only for proven needs.

## Validation boundary

Host CI validates the adapter's modeled behavior. It does not prove that
Carbon calls these exports, that the 32-bit guest layouts match every XDK
packing variant, that PS5 system calls are callable on firmware 13.60, or
that the game boots. The next title-specific validation input is the user's
private `default.xbe`; keep it and all generated game code/assets outside the
public repository.
