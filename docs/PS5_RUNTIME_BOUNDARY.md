# PS5 Runtime Boundary Audit

This document records the next-level source audit of the current public default-branch snapshots of `antoxa2584x/nfsc-sw` and `bystritskiy/reUndr2-ps5`. It is source inspection only; no source was compiled and no PS5 hardware was used.

## 1. Important source-tree caveat

The repository name and project notes identify the Carbon effort, but the inspected Carbon root `CMakeLists.txt` still declares `project(nfsu2_recomp C)`, uses `NFSU2_GEN_DIR` / `NFSU2_VULKAN`, and its comments describe NFSU2. The project notes separately identify Carbon's Xbox NTSC-U target (title ID `0x4541009E`) and XDK 5849.

Treat those CMake identifiers as inherited/stale integration naming until the source revision and generated-code identity have been independently verified. Do not infer the game identity from CMake project names, and do not rename or regenerate game code until the upstream commit and XBE provenance are pinned.

## 2. What the Carbon runtime currently builds

The inspected Carbon `xboxrecomp/CMakeLists.txt` composes these subprojects:

- `src/platform`
- `src/kernel`
- `src/d3d`
- `src/audio`
- `src/apu`
- `src/nv2a`
- `src/usb`
- `src/input`
- `src/video`
- either `src/nv2a_vk` or `src/nv2a_gl`

Its umbrella `xboxrecomp` interface target links kernel, D3D8, DirectSound, input, USB, APU, NV2A and video, plus one renderer. This is useful as a map of runtime responsibilities, but adding the entire directory to a PS5 build is not currently safe.

### Why a straight add_subdirectory is not the PS5 integration

- `src/platform/CMakeLists.txt` creates POSIX `win32_compat.c` on every non-Windows target; PS5 needs a PS5-compatible implementation or carefully selected compatibility layer.
- `src/kernel/CMakeLists.txt` finds OpenSSL on non-Windows/non-Switch builds. A PS5 target should not accidentally enter this desktop branch.
- `src/input/CMakeLists.txt` finds SDL2 on non-Windows builds and only has an explicit libnx source for Switch. PS5 needs its own controller implementation and must not inherit SDL2 discovery by accident.
- `src/nv2a_vk/CMakeLists.txt` selects desktop Vulkan + SDL2 or Switch NVK. It has no PS5 dependency branch.
- The root game target includes `src/switch_nx.c` and `src/switch_saltynx.c` unconditionally in its source list. A PS5 target must explicitly omit them.
- The root target expects generated code in a named external directory and fails configuration if `recomp_funcs.h` is absent. That generated code must stay local and untracked.

## 3. What the PS5 reference contributes

The inspected PS5 reference separates its build into four conceptual libraries:

1. Xbox runtime (`nfsu2_runtime`): selected kernel, audio/APU, USB, NV2A and renderer sources.
2. Recompiled game (`nfsu2_game`): game main, manual overrides, title-specific support and external generated C.
3. PS5 host (`nfsu2_host`): memory, input, audio, XBE checking, disc handling, screen and FMV host services.
4. Native startup / UI (`nfsu2_start`, `nfsu2_port`): PS5 entry point, Vulkan shim and optional menu.

The reference toolchain sets target triple `x86_64-sie-ps5`, uses a public PayloadSDK sysroot and expects the matching PS5 compiler. Its native startup is a platform loader entry point, not a normal desktop `main`.

These names and implementation details belong to the NFSU2 project. Reuse the separation pattern, not the title-specific identifiers or assumptions.

## 4. Xbox runtime services that require explicit PS5 decisions

| Service | Carbon implementation boundary | PS5 work / risk |
|---|---|---|
| Generic Win32 vocabulary and host primitives | `src/platform/xbox_winnt.h`, `src/platform/win32_compat.c` | Decide which types/helpers remain portable and which POSIX calls need PS5-specific wrappers. Avoid compiling POSIX compatibility wholesale. |
| Guest virtual memory | `src/kernel/guest_vmem.c`, `xbox_memory_layout.c` | Audit allocation, fixed mapping, page protection, shared views and guest-address assumptions against PS5 16 KiB pages and the PS5 memory API. This is a high-risk prerequisite. |
| Kernel and object services | `src/kernel/kernel_*.c`, `kernel_bridge.c` | Enumerate imports and host calls; preserve Xbox semantics, not just function signatures. Add tests for handles, wait objects, thread lifecycle, timers and file I/O. |
| GPU command execution | `src/kernel/nv2a_pb_scan.c`, `nv2a_pb_exec.c`, `src/nv2a/*` | Keep Carbon's NV2A/D3D behavior. Audit framebuffer aperture, tiled surfaces, fences and vblank before changing presentation. |
| Vulkan renderer | `src/nv2a_vk/nv2a_vk.c` and shader generators | Replace desktop/Switch Vulkan wiring with a PS5 bridge and exact pinned dependencies. Validate Vulkan extension/format/queue assumptions. |
| APU / DirectSound | `src/apu/*`, `src/audio/*`, Carbon manual overrides | Keep the Xbox audio emulation path; adapt only the device output and timing. Verify format, channel layout, buffering, underruns and watchdog interactions. |
| USB/XInput | `src/usb/*`, `src/input/xinput_device.c` | Keep the Xbox-facing input contract; implement PS5 libScePad translation separately. Do not copy NFSU2 pad structs or title-specific combo filters without ABI review. |
| Filesystem | `src/kernel/kernel_file.c` and title file access | Choose a local game directory contract and implement path mapping/case behavior. Do not import NFSU2's title ID, save path or folder assumptions. |

## 5. Proposed target graph

The Carbon PS5 build should eventually have this dependency direction:

```text
nfsc_ps5_app (native PS5 entry + PS5 package)
  ├── nfsc_ps5_host (memory, pad, audio device, filesystem, logging)
  ├── nfsc_game (Carbon main + Carbon manual overrides + local generated C)
  └── nfsc_xbox_runtime (selected Xbox kernel/APU/USB/NV2A services)
        └── nfsc_vulkan (Carbon NV2A Vulkan renderer + PS5 Vulkan bridge)
```

The target names above are proposed names, not existing build targets.

Keep dependencies flowing from the game/runtime toward narrow host interfaces. Do not let the Carbon game target include PS5 SDK headers directly. Keep generated C external and compile it with conservative per-source flags separate from the runtime.

## 6. Safe next implementation sequence

1. Pin the exact Carbon upstream commit and record its tree hash in the project.
2. Confirm the game-specific generated-code contract and identify the correct Carbon source main/manual override pair.
3. Add a PS5 toolchain file that checks for an already-installed public PayloadSDK and matching Clang target; do not download SDKs.
4. Add a PS5-only CMake configure skeleton with explicit required paths and no desktop/Switch auto-detection.
5. Initially build only portable host-independent unit tests and the smallest runtime subset.
6. Add PS5 memory, input, audio and Vulkan bridges one at a time, with compile/link evidence per layer.

## 7. Guest-memory adapter contract

The portable layer in `ps5/memory/` now separates Xbox guest-address rules from the eventual PS5 host mapping calls:

- `nfsc_guest_memory.c` normalizes guest reservations/commits with checked arithmetic.
- `nfsc_guest_memory_host.c` tracks extended guest reservations and delegates reserve, commit, decommit and release to four SDK-neutral host callbacks.
- The host adapter rejects low physical-RAM addresses and any request intersecting the RAM mirror alias window. Those addresses belong to the Xbox RAM mapper, not this extended-VM allocator.
- `MEM_RELEASE` follows the Xbox contract: exact reservation base and zero size. A failed initial commit attempts to release the just-created host reservation.

The callbacks are intentionally not implemented with guessed PS5 APIs. The next step is to map them to the exact public PayloadSDK / PS5 memory primitives after verifying their signatures, page granularity and fixed-address guarantees. Xbox guest 4 KiB pages must not be assumed to match the PS5 host page size (the current audit flags 16 KiB as a host-side concern).

A standalone CMake project is provided at `ps5/memory/CMakeLists.txt` so the portable contract and fake-host tests can be built without configuring the PS5 SDK project:

```sh
cmake -S ps5/memory -B build/memory
cmake --build build/memory
ctest --test-dir build/memory --output-on-failure
```

These commands are documented but have not yet been run in this environment. The fake host validates lifecycle/rollback logic; it does not prove that PS5 fixed mappings or page protection work.

## 8. Current status

- Source review: completed for the files and paths listed above.
- File reuse decision: architecture patterns only; no wholesale NFSU2 source copy.
- Portable guest-memory contract and callback adapter: implemented; host tests authored.
- PS5 host callback implementation: not implemented; exact SDK API audit required.
- PS5 CMake integration: configuration skeleton only.
- Build/configure/link: not run.
- Console test: not run.


## 9. PS5 virtual-memory API findings (reference audit)

A source-level audit of the public header `platform/include/ps5platform/shm.h` in the `mihawk-99/PS5_PayloadSDK` fork found a higher-level platform API for the memory contract. This is a third-party SDK fork/platform layer, not an API that can be assumed to exist in every PayloadSDK installation. Do not include it or link against it until the exact SDK revision and license are deliberately selected.

Relevant declared operations:

- `ps5_vrange_reserve_at(address, bytes)`: reserve a virtual range at an exact address; the header documents 64 KiB address alignment.
- `ps5_vrange_release(base, bytes)`: release a range and its committed backing.
- `ps5_vrange_commit(address, bytes, protection)`: commit backing and set access; already-backed memory changes protection while retaining contents.
- `ps5_vrange_decommit(address, bytes)`: return fully covered backing units; partial units are zeroed and retained.
- `ps5_shm_create/map/unmap/destroy`: create direct-memory backing and map multiple views, useful for RAM mirrors/aliases rather than ordinary extended allocations.

The same header documents 64 KiB backing units and 16 KiB protection pages. This differs from the current guest contract's 4 KiB Xbox granularity. A future adapter must therefore maintain guest-page state separately and coalesce/translate host operations safely; it must not forward arbitrary 4 KiB guest commits directly as if the host supported them. Fixed reservation failure, occupied ranges, partial decommit and rollback need explicit tests. The API's semantics are evidence from this fork's header, not proof of availability or behavior on the user's console.

The `exec.h` header is a separate executable-memory/JIT interface. It is not a substitute for ordinary guest RAM or virtual-memory reservation and should not be used for this allocator.

## 10. Host CI

Added `.github/workflows/guest-memory.yml` on `dev/ps5-port`. It configures the standalone `ps5/memory` CMake project on Ubuntu, builds it, and runs CTest on pushes affecting the memory layer, pull requests, or manual dispatch. This validates portable code only; it does not compile the PS5 target or test the console APIs.


## 11. Guest virtual-memory page-state tracking

The host adapter now keeps guest state at Xbox 4 KiB granularity for every page in each reservation:

- reservation ownership and allocation-time protection are retained;
- commit updates page state and protection only after the host callback succeeds;
- decommit returns only the selected guest pages to RESERVED and clears their current protection;
- query coalesces adjacent pages with identical state/protection, returning the reservation base and allocation protection;
- if a reserve+commit operation fails and the host also refuses rollback, the still-live reservation is retained in the table so it can be queried and explicitly released instead of becoming an untracked host leak.

This is a guest semantic model, not yet a native PS5 memory implementation. The callbacks still receive Xbox guest ranges. A PS5 backend must map these onto host allocation/protection granules without invalidating neighboring guest pages. In particular, on a 16 KiB host protection page, four 4 KiB guest pages can have distinct states/protections; a direct one-to-one host-protect translation is not generally correct. The implementation must either maintain a compatible host mapping strategy or explicitly reject unsupported protection combinations rather than silently weakening isolation.

The reference Carbon runtime's guest_vmem.c also uses one record per 4 KiB guest page, preserves reservation ownership across decommit, and reports the whole aliased RAM interval as already reserved in its query path so a title's own free-space scanner skips it. Our current adapter mirrors the per-page state/ownership portion for explicit extended-VMA reservations; the full Xbox query path and RAM-mirror mapper remain separate tasks.


## 12. Xbox RAM mirror address resolver

Added a platform-neutral RAM-window resolver in ps5/memory/nfsc_guest_ram.[ch]. It models a primary RAM view followed by the configured number of mirror views. For a 64 MiB retail layout with 28 mirrors, the guest-visible window is 29 × 64 MiB. A guest address resolves to its physical RAM offset using modulo RAM size, and the result reports the mirror index.

The resolver deliberately caps each result at the next RAM-wrap boundary. Callers must split an access that crosses a boundary and resolve the next guest address again; this avoids accidentally treating wrapped bytes as contiguous host memory.

This is only the address-translation contract. It does not map multiple host virtual views to one backing object and does not prove that the PS5 process can create those aliases. The native backend still needs an experimentally verified shared-backing/map-view primitive, exact-address reservation behavior, and teardown tests. If the PS5 environment refuses aliases, the fallback must be an explicit guest pointer translation strategy; silently allocating independent copies is incorrect because writes through mirrors must be coherent.


## 13. Transactional RAM mirror mapping contract

Added nfsc_guest_ram_map.[ch]. It defines a host-neutral lifecycle for the primary RAM view and its mirrors: reserve the full contiguous guest span, create one backing object, map the same backing offset at every exact view address, and tear down in reverse order. Initialization is all-or-cleanup; if cleanup itself fails, state is retained for a later shutdown retry. Host page size is supplied by the backend, and each RAM view must be divisible by it.

The fake-host lifecycle test verifies the expected 29 views for 64 MiB RAM + 28 mirrors, exact view placement, rollback after a failed mirror, and retry after an unmap failure. This is not a real virtual-memory alias test. The PS5 implementation still needs a real shared-backing backend and console validation.
