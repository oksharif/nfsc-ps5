# Guest Virtual Memory: Carbon-to-PS5 Design

Status: design and source audit; implementation and runtime validation are pending.

## Source facts

### Carbon guest allocator

At pinned Carbon revision `655ec76ccec0756a00ee017b099f89461f496f82`:

- `xboxrecomp/src/kernel/guest_vmem.c` tracks guest pages at 4 KiB granularity.
- It handles explicit guest virtual addresses above `g_xbox_total_ram`; ordinary low guest RAM is handled by the existing RAM allocator.
- Xbox reservation bases are rounded to 64 KiB allocation granularity.
- The user-space ceiling is `0x7FFE0000`.
- It tracks reservation owner, reserve/commit state, and protection per guest page.
- For extended VMA, commit calls the Win32-compatible `VirtualAlloc` at `g_xbox_mem_offset + guest_va`.
- Decommit clears committed backing and preserves the reservation; release clears the reservation.
- Query reports a 7-word guest `MEMORY_BASIC_INFORMATION`-compatible structure.
- The code explicitly avoids the RAM mirror/alias range because returning it as independent memory could corrupt live guest RAM.

### PS5 host virtual-memory bridge

At pinned PS5 reference revision `2123ffcf960b9ca02049d12ccd15653658f211be`:

- The platform compatibility implementation provides `VirtualAlloc`, `VirtualFree`, `VirtualProtect` and `VirtualQuery`.
- Its PS5 path uses a 16 KiB host page constant (`PAGE_SIZE_PS5`), a region/view registry, host protection tracking and PS5 virtual-range reservation helpers.
- It distinguishes reserved ranges from committed views and tracks the backing needed for mapped views.
- It uses host-page rounding for mapping and protection. That rounding is a host implementation detail, not a change to Xbox guest page semantics.

## Required two-level model

Keep the two address-space contracts separate:

1. **Guest contract (Xbox):** 4 KiB page state, 64 KiB allocation-granularity reservations, Xbox status codes, guest addresses, mirror/alias policy and guest query semantics.
2. **Host contract (PS5):** 16 KiB page alignment, PS5 range reservation, physical/shared backing, host protections and actual mapped pointers.

A guest operation may span one or more host pages. The adapter must safely round the host operation outward while retaining the exact guest subrange and its guest-visible state. It must not report a guest commit as successful unless the entire required host backing is present and accessible.

## Recommended implementation boundary

Do not replace Carbon's `guest_vmem.c` with the NFSU2 reference copy. Keep Carbon's guest allocator and its Carbon-specific alias handling. Implement the PS5 host primitives behind the same Win32-compatible API expected by Carbon:

- PS5 implementation of `VirtualAlloc`
- PS5 implementation of `VirtualFree`
- PS5 implementation of `VirtualProtect`
- PS5 implementation of `VirtualQuery`
- PS5-backed mapping/reservation primitives used by Carbon's `xbox_memory_layout.c`

The existing PS5 reference compatibility layer is a source of implementation patterns, not a drop-in file: it is from another project revision and must be reconciled with Carbon's type definitions, handle model, mapping functions and memory-layout assumptions.

## Invariants to preserve

- Guest reservation base and size semantics remain Xbox-compatible.
- Host page operations are aligned to 16 KiB.
- A host page shared by multiple guest subranges cannot be decommitted or protected in a way that breaks a still-live guest subrange.
- Reserve-only memory must not be exposed as committed memory.
- Commit must be all-or-fail from the guest allocator's perspective; partial host mappings must be rolled back.
- Decommit must retain reservation ownership while removing or disabling committed backing as required by the host implementation.
- Release must reject invalid bases/sizes and must not release a range while views still refer to it.
- RAM mirror aliases, extended VMA and GPU/device apertures must remain distinct.
- All address arithmetic must be overflow-checked before rounding or pointer conversion.
- Guest-visible query regions must be coalesced by guest state/protection, not by host 16 KiB page boundaries alone.

## Test plan before integrating game code

### Guest allocator tests (host-independent where possible)

1. Reserve at a 64 KiB-aligned guest address and verify returned base/size.
2. Reject a conflicting reservation without changing the existing owner.
3. Commit a 4 KiB guest subrange and verify guest query state.
4. Commit two adjacent 4 KiB subranges that share one 16 KiB host page.
5. Decommit one subrange without invalidating its still-committed neighbor.
6. Release only with the exact reservation base and the Xbox-required size semantics.
7. Reject overflow, zero-size, out-of-range and mirror-alias requests.
8. Verify query coalescing and the 7-word guest information layout.

### PS5 host bridge tests

1. Reserve and release 16 KiB-aligned ranges.
2. Commit/protect/decommit a complete 16 KiB host page.
3. Exercise guest sub-page requests that share a host page.
4. Verify no neighboring live guest range loses access.
5. Verify failed multi-page operations roll back all earlier host allocations.
6. Exercise fixed-address collision and out-of-memory paths.
7. Verify mapped views and backing lifetimes across release.
8. Verify page-protection transitions without relying on desktop POSIX assumptions.

### Integration gates

- First pass: compile the PS5 memory bridge with the public PS5 toolchain.
- Second pass: run deterministic memory tests in a host test harness where the same logic can be isolated.
- Third pass: run PS5-side tests with logging and failure injection.
- Only then connect Carbon's `xbox_memory_layout.c` and generated game code.

## Known unresolved questions

- Exact PayloadSDK virtual-memory API and page/protection constraints must be confirmed against the locally installed SDK headers; do not guess function signatures.
- The Carbon memory-layout code has additional Windows mapping and mirror assumptions beyond `guest_vmem.c`; each call site must be audited before claiming full memory support.
- The PS5 reference implementation's current license and notices must be checked file-by-file before copying or adapting source.
- The target's actual memory budget, fixed-address availability and GPU shared-memory requirements need hardware validation.

## Exit criteria

Memory support is not complete until the guest allocator semantics pass the test plan, PS5 host backing is proven on the target, and Carbon's RAM mirrors, XBE sections, extended VMA and GPU apertures can coexist without overlap or access faults.


## Implemented guest-copy boundary (host-tested; resolver still platform-owned)

The portable memory layer now includes `nfsc_guest_memory_access`. It accepts a 32-bit guest address and copies data only after a resolver callback validates the mapping and requested access permission. Copies are split at resolver-provided contiguous-span boundaries, so a structure may safely cross adjacent guest mappings without assuming one contiguous host pointer.

- `copy_from` requires guest read permission; `copy_to` requires guest write permission.
- The resolver returns a host span and its valid contiguous length; null, zero-length, oversized spans and unmapped ranges fail closed.
- The complete guest address interval is checked in 64-bit arithmetic before any resolver call.
- The portable test resolver forces small mapping spans and verifies split copies, unmapped tails, read/write permission failures, zero-length copies and 32-bit address overflow.

This is deliberately an access contract, not yet a production resolver. No Xbox guest address is cast to a host pointer, and no PS5 VM mapping is assumed. The next integration step is a concrete resolver backed by the PS5 RAM/mirror map plus committed extended-VMA regions, followed by ABI bridge entry points that copy guest structures through this interface. The NT file adapter is not yet dispatched through the recompiled kernel import table.


## Guest-facing NT query bridge (initial integration)

A first guest-facing bridge now connects the NT file adapter to the validated guest-memory copy API:

- `NtQueryInformationFile` guest wrapper supports Basic (4), Standard (5), Position (14) and NetworkOpen (34) information classes.
- `NtQueryVolumeInformationFile` guest wrapper supports Size (3).
- Host-side adapter structures are populated in local storage, converted field-by-field to the explicit Xbox ABI structures, and copied to guest addresses only through the resolver.
- Guest IOSBs are written as the 8-byte Xbox structure. The reported `Information` byte count is the guest ABI structure size, not the host adapter structure size.
- Short guest buffers, unsupported classes, conversion errors, unmapped output buffers and invalid IOSB destinations fail without casting guest addresses to host pointers.

The bridge is compiled as a separate library and is included in the PS5 target graph. Host CI currently verifies that it builds alongside all existing filesystem and memory contract tests.

**Important boundary:** this is not yet a registered Xbox kernel export/ordinal dispatcher. A concrete PS5 guest-memory resolver is still required, and the bridge does not yet cover guest path strings, read/write buffers, create/close arguments, asynchronous I/O or all kernel file APIs. The actual recompiled Carbon kernel import table has not been wired to these wrappers.


The bridge now has an end-to-end host integration test using a bounded guest-memory resolver and a temporary Carbon-style game root. It verifies StandardInformation and VolumeSizeInformation payload conversion, guest IOSB byte counts, short-buffer status and unsupported-class handling. The bridge build/test workflow and the guest-memory overflow workflow both pass on the current implementation.


## Concrete guest-address resolver (portable core)

The access callback now has a concrete resolver for the existing RAM map and explicitly registered extended-VMA regions:

- RAM and mirror guest addresses resolve through the already-created contiguous reserved span. Each alias view is selected by guest virtual offset; the actual shared-backing aliasing remains the responsibility of the RAM-map platform backend.
- Extended VMA regions are registered only after the platform has mapped their backing. Registration rejects zero/overflowing ranges, overlap with RAM/mirrors, overlap with other VMAs, invalid permissions and host-pointer overflow.
- Each VMA carries explicit read/write permissions. Resolution returns only the contiguous bytes remaining in that region, allowing the generic copy layer to split at VMA boundaries.
- Removing a VMA unregisters it; the caller must first ensure the host mapping is no longer in use. Registration/removal and guest copies must be externally serialized; this portable registry intentionally does not invent a locking policy for the PS5 runtime.
- The resolver does not allocate memory, create PS5 mappings, or assume that a direct-memory API is callable. It consumes the live RAM map and host pointers supplied by the eventual PS5 VM backend.

Host tests cover primary RAM and mirror address selection, VMA boundary clipping, overlapping-range rejection, RAM-window exclusion, read/write permissions, copy round-trips and removal. This is now the concrete portable address resolver, but it is not yet a complete PS5 host VM implementation: platform mapping, backing creation, protections and runtime lifetime synchronization remain open.


## Guest-buffer NT file I/O

The guest bridge now also exposes synchronous `NtReadFile` and `NtWriteFile` wrappers for the data buffer and optional 64-bit byte offset:

- The complete guest data range and IOSB are permission-checked before the file operation begins.
- Optional byte offsets are copied from guest memory as 64-bit values and rejected if negative.
- I/O is transferred in bounded 16 KiB chunks; large requests do not require a single allocation proportional to the caller's full length.
- Reads copy host data to guest memory only through the validated resolver; writes first copy guest bytes into a bounded host buffer.
- IOSB information reports the total transferred byte count. EOF after a partial read is returned as success with the partial byte count; EOF before any data remains EOF.
- Host integration tests verify explicit-offset write/read round-trips, IOSB status/counts and rejection of an invalid guest buffer range.

The bridge remains synchronous and does not implement Event/APC/Key semantics, asynchronous completion, cancellation or guest kernel dispatch. Mapping lifetime must remain stable for the duration of a call; the current resolver registry requires external synchronization with VMA removal.


## Guest OBJECT_ATTRIBUTES / NtCreateFile bridge

The first guest-facing create path is implemented against the Carbon Xbox kernel contract. The pinned source defines `OBJECT_ATTRIBUTES` with a 32-bit root handle, a pointer to an 8-byte `ANSI_STRING`, and 32-bit attributes; it does **not** use a Unicode path descriptor for this API.

The bridge copies and validates those guest structures, rejects non-null root-directory handles and unsupported object-attribute bits, copies the counted ANSI path into bounded local storage, and then calls the existing rooted/symlink-safe host NT file adapter. On success it writes the opaque 32-bit adapter handle to the guest output address and writes the guest 8-byte IOSB. If writing the handle fails after open, it closes the just-created host handle.

The host integration test now creates the file through guest `OBJECT_ATTRIBUTES`, then queries metadata and performs guest-buffer read/write operations. This is still a synchronous subset: share-access arbitration, allocation-size semantics, EA buffers, full create options, case-insensitive lookup and kernel ordinal dispatch are not implemented. The path bytes are treated as the current Xbox ANSI path contract and are not transcoded.


## Remaining synchronous guest file operations

Guest wrappers are now also present for `NtSetInformationFile` (PositionInformation 14 and EndOfFileInformation 20), `NtFlushBuffersFile`, and `NtClose`. The set-information bridge copies the 64-bit guest value into a host adapter structure rather than casting guest memory. The integration test exercises position updates, EOF truncation, flush and close through these wrappers.


## Xbox kernel file-export ordinal dispatcher

An explicit ordinal dispatcher now translates the Carbon Xbox thunk ABI's 32-bit stack arguments into the guest-safe wrappers. The initial file export set is pinned to the Carbon bridge's audited export map:

| Ordinal | Export | Stack arguments |
|---:|---|---:|
| 187 | NtClose | 1 |
| 190 | NtCreateFile | 9 |
| 198 | NtFlushBuffersFile | 2 |
| 202 | NtOpenFile | 6 |
| 211 | NtQueryInformationFile | 5 |
| 218 | NtQueryVolumeInformationFile | 5 |
| 219 | NtReadFile | 8 |
| 226 | NtSetInformationFile | 5 |
| 236 | NtWriteFile | 8 |

The dispatcher validates argument counts and preserves the actual argument order used by the Xbox export ABI. `NtOpenFile` is routed through the create path with `FILE_OPEN`. Event/APC arguments on read/write are not silently dropped: non-null asynchronous completion arguments return `STATUS_NOT_IMPLEMENTED`. The current `NtCreateFile` adapter accepts the common synchronous options, but does not implement share arbitration, directory creation, EA buffers or physical preallocation.

The dispatcher is a callable portable component and is covered by host integration tests. **It is not yet hooked into Carbon's `RECOMP_ICALL` synthetic-thunk path**; that requires the PS5 runtime to supply the current guest stack arguments and resolver context, and to return the NTSTATUS in the emulated EAX register.




## RECOMP_ICALL contract audit and stack-count adapter

The pinned Carbon runtime template at `655ec76ccec0756a00ee017b099f89461f496f82` confirms the exact integration shape:

- `recomp_func_t` is `void (*)(void)`; `recomp_lookup_kernel(uint32_t xbox_va)` returns that callback type.
- `RECOMP_ICALL` checks manual overrides, generated code, then `recomp_lookup_kernel`, and invokes a resolved target through `RECOMP_ABI_CALL(_va, _fn)`.
- The translated call has already pushed its guest return VA. A kernel callback must consume that 4-byte return slot before reading arguments at `g_esp`; `STACK_ARG(0)` therefore corresponds to the ESP value after that increment.
- The callback communicates NTSTATUS through the thread-local guest `g_eax`. It must not return a host C value as the guest result.
- `RECOMP_ABI_CALL` itself does not pop the guest return address or translate the stack; that is the callee bridge's responsibility.

The portable bridge now adds `nfsc_xbox_nt_thunk_argument_count` and `nfsc_xbox_nt_dispatch_synthetic_thunk_auto`. They resolve the synthetic slot to its original ordinal, derive the audited argument count (1/2/5/6/8/9), and dispatch without a second, caller-maintained ordinal/count table. Tests cover known and unsupported thunk slots and malformed targets.



### Portable RECOMP_ICALL-compatible callback shim

A separate adapter now implements the exact `void (*)(void)` callback shape expected by the pinned runtime. Each recompiler thread binds its own context containing the filesystem, guest-memory resolver, thunk map, and pointers to that thread's guest ESP/EAX registers. Its lookup function returns a callback only for a known, supported synthetic file thunk. When invoked, the callback consumes the guest return-address dword, dispatches from the resulting ESP, and writes the NTSTATUS into guest EAX. The callback context is thread-local, so separate guest threads do not share pending thunk targets.

The host integration test calls this function pointer exactly as `RECOMP_ABI_CALL` does and verifies ESP advancement, EAX status, and that lookup fails after unbinding. This proves the portable callback contract, not integration with the upstream runtime binary.

**Still not connected to the Carbon runtime:** this repository does not contain the pinned recompiler's `recomp_types.h`, `recomp_lookup_kernel` implementation, or its thread-local register definitions. The remaining platform-side callback must bind the live `fs`, guest-memory resolver and thunk map, advance `g_esp` by exactly 4 for the synthetic return address, call the auto-dispatch entry point, and store the returned status in `g_eax`. It must be registered before recompiled game code starts. This commit makes the ordinal/argument contract deterministic but does not claim that Carbon's `RECOMP_ICALL` invokes it.

The `NtCreateFile` argument adapter rejects `FILE_NO_INTERMEDIATE_BUFFERING` because its alignment contract is not implemented; it does not silently treat that option as a no-op. `FILE_SYNCHRONOUS_IO_ALERT`, `FILE_SYNCHRONOUS_IO_NONALERT` and `FILE_NON_DIRECTORY_FILE` are accepted in the current synchronous-file subset. ShareAccess is parsed but not arbitrated.


A stack-entry variant, `nfsc_xbox_nt_dispatch_file_stack`, now copies up to nine 32-bit arguments from the guest stack through the resolver and then calls the ordinal dispatcher. Its contract matches the Carbon bridge's `STACK_ARG(0)`: the supplied guest ESP must already point at argument zero, after the synthetic call return address has been consumed. This creates the exact stack-to-dispatch seam the PS5 recompiler integration will need, without directly dereferencing guest ESP.


The resolver also keeps the Xbox null page unmapped: guest addresses below `0x1000` are rejected even though the primary RAM backing begins at offset zero. The resolver test now covers that guard alongside primary and mirror-window address selection.


## Synthetic kernel thunk routing

A final routing layer now connects the XBE import table format to the file ordinal dispatcher:

- The thunk-map initializer reads the guest XBE kernel thunk table through the safe guest-memory API before the runtime rewrites its entries.
- It decodes the XBE ordinal flag (`0x80000000`) and records the ordinal per slot, retaining zero slots as unexported.
- Synthetic targets use the audited Carbon convention `0xFE000000 + slot * 4`; unaligned targets and out-of-range slots are rejected.
- The thunk entry point resolves the slot to its original ordinal, copies arguments from guest ESP, and dispatches to the NT file wrapper.

Host integration tests now exercise the full route from a synthetic `NtClose` thunk VA through an XBE ordinal-table entry and guest stack argument to the host file handle close. This is the runtime-facing adapter seam, but the actual recompiler's `RECOMP_ICALL` must still call this entry point and supply its live stack, memory resolver and initialized ordinal map. That last hookup is not yet in the port.
