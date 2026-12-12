# PS5 Direct-Memory Backend Research

Review date: 2026-12-12

## Target console

- User-confirmed target firmware: **13.60**.
- The PS5 PayloadSDK release history states that v0.42 added firmware 13.60 support; v0.50 is the latest release inspected for this review. Use v0.50 (or a later compatible release) as the development baseline, not an older SDK that predates 13.60.
- SDK firmware-offset support is not proof that the direct-memory API signatures, exports, permissions, or alias behavior are correct for this title process on 13.60. Those still require independent verification and a console probe on the user's device.
- The 16 KiB / 64 KiB memory geometry cited below was measured by a separate project on firmware 12.09. Treat it as a hypothesis for 13.60 until measured on the target console.

SDK release history: https://github.com/ps5-payload-dev/sdk/releases

## Decision

The next backend candidate is a direct-memory allocation mapped through multiple fixed virtual views, inside one reserved virtual range. This is a better fit for Xbox RAM mirrors than POSIX shared memory: the inspected PS5 console probe reports that POSIX shared mappings consume the title's much smaller flexible-memory budget, while one direct-memory allocation can be mapped at multiple addresses and charged to the direct-memory pool.

This is a technical design decision, not an implemented backend. No Sony API calls have been added to the project yet.

## Evidence and observed geometry

The public WizGery/PS5_PayloadSDK platform-layer probe reports measurements from a PS5 title process running system software 12.09:

- sysconf(_SC_PAGESIZE) reports 16 KiB.
- Direct-memory allocations are rounded to 64 KiB units.
- The shared-memory implementation allocates one direct-memory object, then maps ranges of that object at multiple addresses.
- Fixed-address mappings inside a previously reserved virtual range were tested.
- Unmapping a view can be followed by reserving that exact address again, leaving a hole reserved until the whole arena is released.
- The probe reports that a single direct-memory allocation can be mapped multiple times; its shared-memory wrapper uses the same direct-memory start plus an offset for each view.

These measurements are evidence from that project's tested console and firmware, not a guarantee for every PS5 firmware or every homebrew launch mode. The user's target console still needs a capability probe.

Reference: https://github.com/WizGery/PS5_PayloadSDK/blob/main/platform/docs/PROBE.md

## Candidate exported libkernel operations

The inspected platform layer declares and uses the following exported operations:

| Operation | Intended backend role |
|---|---|
| sceKernelReserveVirtualRange | Reserve one contiguous span for all RAM views; verify the returned address and reject unexpected placement when exact placement is required. |
| sceKernelAllocateDirectMemory | Allocate one backing region, rounded to 64 KiB. |
| sceKernelMapDirectMemory | Map the same backing offset at each exact view address, with fixed placement and CPU read/write protection. |
| sceKernelMunmap | Remove an individual view and later release the complete reserved span. |
| sceKernelReleaseDirectMemory | Release the one backing allocation only after all views have been removed. |
| sceKernelMprotect | Change protections at host-page granularity, subject to the 16 KiB limitation below. |

The declarations and implementation in the reference project are GPL-3.0-or-later. This repository must not copy its header, source, helper functions, or platform layer. A future clean-room adapter may declare independently verified exported interfaces, but only after checking the applicable SDK headers/NIDs, symbol availability in the actual title process, calling convention, return codes, and target firmware.

Reference API header (for research only): https://github.com/WizGery/PS5_PayloadSDK/blob/main/platform/include/ps5platform/kernel.h

## Mapping algorithm candidate

1. Validate that the Xbox RAM size is a multiple of the measured host page size and the direct-memory allocation unit.
2. Reserve a single virtual span sized for the primary RAM view plus all mirrors.
3. Allocate exactly one direct-memory backing object for the RAM bytes.
4. Map backing offset zero at each view address using fixed placement. Every map must return the exact requested address.
5. Publish the RAM base only after every view succeeds.
6. On failure, unmap successful views in reverse order, re-reserving each hole if required by the host API; release the full span; then release the backing allocation.
7. During shutdown, preserve retryable ownership state if any unmap or release operation fails.

The existing nfsc_guest_ram_map lifecycle interface already models most of this sequence. A future PS5 adapter should implement its callbacks rather than bypassing the portable manager.

## Critical constraints

### 4 KiB guest pages versus 16 KiB host pages

Four Xbox guest pages share one PS5 host page. A guest protection change affecting only one 4 KiB page cannot be represented by a normal 16 KiB host protection change. The adapter must not silently widen permissions or claim exact protection semantics. Before enabling the backend, either:

- prove that the game's actual protection patterns can be safely grouped at 16 KiB boundaries; or
- add a separate, tested software fault/protection mechanism that preserves guest semantics; or
- reject incompatible protection requests explicitly.

### Direct-memory allocation and process context

The probe evidence comes from a title process. Payload allocation APIs and title allocation APIs are not interchangeable. The backend must establish whether the final native application can allocate from its own direct-memory pool, whether an app-scoped allocation API is required, and whether the loader grants the necessary exports. Do not assume a payload-only API is valid inside the final title process.

### Address-space placement

A hint is not proof of exact placement. Every reservation and mapping must compare the returned address with the requested address. Unexpected placement is a hard failure; never accept a shifted mirror span.

### Coherence and lifetime

All views must alias the same backing bytes. Independent allocations or memcpy-based fallbacks are invalid. Backing must outlive every mapped view. The reservation must outlive all mapped views and remain owned until teardown completes.

### Licensing

The reference platform layer identifies itself as GPL-3.0-or-later. It is not being vendored or linked. This note records API facts and measured behavior only. Any future dependency or code reuse requires a separate license decision.

## Required verification before implementation can be called complete

- Identify the target console firmware and homebrew launch mode.
- Verify the relevant libkernel symbols are available to the title process and resolve them without depending on GPL platform code.
- Verify exact function signatures, alignment, flags, and error semantics against a compatible public SDK declaration and runtime probe.
- Probe the actual host page size and direct-memory allocation granularity at runtime.
- Map the same backing at two or more fixed addresses and prove write-after-write/read-after-write coherence in both directions.
- Test reservation collision, unexpected placement, partial map failure, rollback, repeated init/shutdown, and cleanup failure.
- Confirm that all 29 Xbox views fit in a legal virtual range on the target firmware.
- Resolve the guest/host page protection mismatch before enabling game execution.

## Current status

- Portable resolver and transactional lifecycle manager: implemented and host-tested.
- Direct-memory backend: not implemented.
- PS5 runtime capability probe: not implemented.
- Console alias-coherence test: not run.
- Final PS5 title/package build: not available yet.

## Read-only export discovery probe

The follow-up capability probe now performs a read-only dynamic symbol lookup for
these candidate libkernel exports: `sceKernelReserveVirtualRange`,
`sceKernelAllocateDirectMemory`, `sceKernelMapDirectMemory`,
`sceKernelMunmap`, `sceKernelReleaseDirectMemory`, and
`sceKernelMprotect`. It uses `dlsym(RTLD_DEFAULT, ...)` and reports each
symbol as FOUND or MISSING in the PS5 system notification.

This checks whether the names resolve in the payload's current global dynamic
symbol scope. It does not prove that the functions are callable from a native
title process, validate their prototypes/flags, establish permissions, or
prove that any operation succeeds. The probe invokes none of these functions
and makes no memory changes. A missing result may mean the export is not
present in the current global scope; it is not by itself proof that no
alternate module handle or API path exists.

## Confirmed FW 13.60 symbol discovery result

On 2026-12-12, the user ran the read-only export-discovery ELF on the target
PS5 (FW 13.60) and supplied a photograph of the notification. All six queried
names resolved through `dlsym(RTLD_DEFAULT, ...)`:

- `sceKernelReserveVirtualRange`: FOUND
- `sceKernelAllocateDirectMemory`: FOUND
- `sceKernelMapDirectMemory`: FOUND
- `sceKernelMunmap`: FOUND
- `sceKernelReleaseDirectMemory`: FOUND
- `sceKernelMprotect`: FOUND

This confirms symbol visibility in this payload process on the tested console.
It does not establish ABI/prototype correctness, permissions, successful calls,
or availability in a native-title process. No memory operation was invoked.

Next non-mutating check: resolve and call only the documented zero-argument
direct-memory-size query (if its symbol resolves), report the returned pool
size, and continue to avoid allocation/mapping until the API contract and
firmware-specific behavior are sufficiently established.

## Direct-memory size query probe (FW 13.60)

The next probe resolves `sceKernelGetDirectMemorySize` with
`dlsym(RTLD_DEFAULT, ...)`. If present, it calls this zero-argument query
and reports the returned byte count. This is intended as a non-mutating
capability query: it does not allocate, map, unmap, protect, or release memory.
The result is meaningful only if the function's ABI and return value match the
expected SDK contract on the tested firmware. The probe must be run on the
target console to obtain the value; CI only verifies cross-compilation.
