# Carbon kernel import coverage and next integration gates

Pinned reference: `antoxa2584x/nfsc-sw` at
`655ec76ccec0756a00ee017b099f89461f496f82`. This is an API inventory only;
it is not permission to copy title-specific or otherwise unlicensed code.

## Current port coverage

The PS5 branch currently has a clean-room, synchronous file adapter and a
separate guest ABI bridge for the following operations:

- `NtCreateFile`, `NtOpenFile`, `NtReadFile`, `NtWriteFile`, `NtClose`
- `NtFlushBuffersFile`
- `NtQueryFullAttributesFile` (ordinal 210; guest OBJECT_ATTRIBUTES32 +
  ANSI_STRING32; root-relative paths remain deliberately unsupported)
- `NtQueryInformationFile`: Basic (4), Standard (5), Position (14), and
  NetworkOpen (34)
- `NtSetInformationFile`: EndOfFile (20) and Position (14)
- `NtQueryVolumeInformationFile`: FsSize (3)

These are adapter implementations and host tests, not yet a runtime hookup
against Carbon-generated code or a console-verified Xbox ABI.

## Confirmed gaps in the pinned kernel surface

The pinned kernel file layer and Xbox kernel export inventory include these
operations that are not routed by the current PS5 file dispatcher:

| API / information class | Export ordinal | Current status | Integration gate |
|---|---:|---|---|
| `NtQueryDirectoryFile` | 207 | Not routed | Xbox ABI is not the desktop NT prototype: nine arguments, including an ANSI_STRING filename filter and restart flag; requires directory-handle enumeration, persistent scan state, variable-length guest records, and correct buffer/status behavior. |
| `NtDeleteFile` | 195 | Not routed | Requires delete-pending/handle lifetime semantics; do not approximate with an unsafe path unlink. |
| `NtSetInformationFile` / DispositionInformation (13) | 226 | Not routed | Requires delete-pending semantics and correct handle lifetime. |
| RenameInformation (10) | 226 | Not routed | Requires guest structure parsing, root-relative path policy, atomic rooted rename, and cross-root rejection. |
| AllocationInformation (19) | 226 | Not routed | Must distinguish allocation reservation from EOF changes and confirm the PS5 backend's allocation primitive. |
| InternalInformation (6), StreamInformation (36) | 211 | Not routed | Need observed title usage and a deliberate stable-ID/stream policy before implementation. |
| VolumeInformation (1), DeviceInformation (4), AttributeInformation (5), FullSizeInformation (7) | 218 | Not routed | Add only after the XBE import/use audit establishes which classes Carbon actually queries. |

The upstream kernel file layer additionally exposes
`NtFsControlFile` (200), `NtDeviceIoControlFile` (196), and symbolic-link
operations. These are not covered by the current adapter.

## NtQueryDirectoryFile ABI notes

The Xbox export is ordinal 207. The Xbox-specific prototype documented by the
pinned recompilation reference is:

`NtQueryDirectoryFile(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG, PANSI_STRING, BOOLEAN)`

This is nine 32-bit stack arguments. Do not copy the modern desktop NT
prototype, which includes a FileInformationClass and ReturnSingleEntry
argument and uses a Unicode filename filter. Xbox uses an ANSI_STRING filter.
The initial clean-room implementation should support only the directory
information layout(s) proven by Carbon's actual call sites; it must not infer
that every NT information class is accepted by the Xbox export.

The host backend currently stores opaque file descriptors in a generation-
tagged handle table. It has no directory cursor object, no stable scan state,
and no safe handle-relative path policy. A correct implementation therefore
needs a directory enumeration primitive tied to a live directory handle,
well-defined restart behavior, wildcard-filter handling, packed guest output
records with checked alignment/length arithmetic, and tests for exhaustion,
empty directories, truncated buffers, and stale handles. Event/APC completion
must remain explicitly unsupported unless a real completion model is added.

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
2. With the Xbox ABI confirmed, implement the directory-handle enumeration
   primitive and guest buffer packing for ordinal 207; keep unsupported
   event/APC paths explicit.
3. Add only the directory information layouts and filename-filter behavior
   actually used by Carbon.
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
