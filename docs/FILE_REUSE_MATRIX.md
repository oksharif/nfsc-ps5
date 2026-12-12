# File-Level Reuse and Adaptation Matrix

Assessment based on the inspected public default-branch files in `antoxa2584x/nfsc-sw` and `bystritskiy/reUndr2-ps5`. This is source review, not a build or console test.

## Executive decision

Use Carbon as the game/recompilation source of truth and reUndr2-ps5 as a platform architecture reference. Do not transplant the NFSU2 game layer. Carbon already has a Vulkan NV2A renderer and Carbon-specific manual overrides. The core task is a PS5 host/runtime boundary around Carbon's existing lifted game, with platform services adapted to PS5.

## Reuse / adaptation matrix

| Area | Carbon source | PS5 reference | Decision | Engineering notes |
|---|---|---|---|---|
| Lifted game C | `tools/regen.sh`, external generated `recomp_*.c` and `recomp_funcs.h` | PS5 CMake consumes external generated C | Keep Carbon; generate locally | Generated C comes from the user's XBE. Keep it outside Git. Preserve Carbon's seeds, MMIO list and manual exclusions. |
| Game startup | `src/main.c` | `ps5/src/main_ps5.c`, `native_start.c` | Adapt Carbon main; replace host bootstrap | Carbon owns game startup and guest-lock behavior. PS5 needs a native entry, app lifecycle, logging and a call into Carbon's game main. Do not link both entry points unchanged. |
| Manual overrides | `src/recomp_manual.c` | NFSU2 `recomp/src/recomp_manual.c` | Keep Carbon overrides | Carbon has distinct addresses and fixes for DSOUND, D3D fences/vblank and renderer behavior. NFSU2 address tables are not interchangeable. |
| Xbox kernel / Win32 | `xboxrecomp/src/kernel`, `src/platform` | `recomp/xboxrecomp/src/kernel`, `platform/win32_compat.c` | Reconcile and selectively reuse | PS5 reference has a fuller PS5-oriented kernel bridge, memory, threads, synchronization and filesystem. Compare symbols and ABI assumptions with Carbon's vendored toolkit first. |
| Guest memory | Carbon toolkit memory model, `g_xbox_mem_offset` | `ps5/src/memory_ps5.c`, `kernel/guest_vmem.c` | Adapt PS5 implementation | Reference uses 16 KiB pages, shared-memory reservations and direct-memory behavior. Validate guest layout, alignment, protection and fixed mappings against Carbon's generated code and tiled framebuffer aperture. |
| D3D8 / NV2A | `xboxrecomp/src/d3d`, `nv2a`, `nv2a_vk` | `nv2a_pb_exec.c`, `nv2a_pb_scan.c`, PS5 Vulkan bridge | Keep Carbon renderer; adapt bridge | Carbon already targets Vulkan. Preserve Carbon's pushbuffer, tiled framebuffer, shader and cube-map fixes. Adapt Vulkan device/presentation to PS5. |
| Vulkan build | Carbon `xboxrecomp/src/nv2a_vk/CMakeLists.txt` | PS5 CMake, Vulkan shim, pinned Mesa/PS5_Vulkan/glslang | Rewrite CMake integration | Carbon currently selects desktop Vulkan/SDL2 or Switch NVK. PS5 needs its own bridge and dependency graph; Switch NVK linking is not the PS5 path. |
| Switch glue | `src/switch_nx.c`, `src/switch_saltynx.c`, `switch/build.sh` | PS5 host files | Do not reuse | Depends on libnx, devkitPro, SDMC, NRO/NACP, Switch audio and thread priority. Retain only as behavioral documentation. |
| Controller | Xbox input service contract and Switch/Linux hosts | `ps5/src/input_ps5.c`, `pad_map.c`, `pad_ps5.h` | Adapt PS5 input bridge | Map PS5 pad state, hot-plug, user slots, vibration and shortcuts into Carbon's Xbox XInput contract. Verify button semantics and analog ranges. |
| Audio / APU | Carbon toolkit `src/apu`, `src/audio`, Carbon DSOUND overrides | `ps5/src/audio_ps5.c`, `audio_native.c` | Keep APU; adapt output | APU/DSOUND behavior is game/runtime-side. PS5 AudioOut queue, channel negotiation and drift handling are host-side examples. Revalidate sample format, channel count, latency and watchdog behavior. |
| Filesystem / disc | Carbon Switch expects unpacked game files | `ps5/src/disc_image.c`, `xbe_check.c`, `main_ps5.c` | Adapt after core boot | Reference offers XDVDFS extraction and XBE checks. Reuse only after Carbon file layout/revision is established. Never commit disc, XBE or extracted files. |
| XBE identity | Carbon `tools/regen.sh` consumes local XBE | PS5 `xbe_check.c`, `game_revision.h` | Write Carbon-specific validator | NFSU2's expected hash and section digests must not be copied. Carbon validation policy belongs in a local-only workflow and is deferred until the end. |
| FMV | Carbon game/toolkit decoder | PS5 `fmv_video.c`, `fmv_replace.c`, optional dav1d | Defer | First stabilize boot, menus, gameplay and audio. Confirm Carbon's movie format/timing before adapting NFSU2 replacement logic. |
| Port UI | Carbon's in-game options | PS5 Vulkan/ImGui port menu | Optional later | Preserve Carbon's settings. Add a separate PS5 overlay only after core functionality; NFSU2 labels/settings are not Carbon behavior. |
| Build system | Root Carbon CMake and `switch/build.sh` | `ps5/CMakeLists.txt`, `ps5/cmake/ps5.cmake`, `tools/build.sh` | Write Carbon PS5 build definition | Keep Carbon inputs and generated-code boundary, but split PS5 runtime, game, host and startup targets. Exclude Switch files. |
| Packaging | Switch NRO/NACP staging | `tools/package.py`, `ps5/sce_sys`, native linker | Adapt packaging workflow | Preserve separation between app-only release and local game-linked package. Verify SDK/tool licensing and package format before implementation. |
| Licenses | `xboxrecomp/LICENSE`, `NOTICE`, LGPL text | `LICENSE`, `NOTICE.md`, pinned dependencies | Preserve and expand notices | Carbon toolkit is described as MIT with identified xemu-derived LGPL-2.1-or-later files. PS5 reference documents GPL-3.0-or-later PS5 platform components plus other licenses. Audit every imported file and revision. |

## Carbon facts that determine the design

Carbon's project notes identify Xbox NTSC-U, title ID `0x4541009E`, XDK 5849 and the Most Wanted engine lineage. They state the Carbon project began from the NFSU1 port, itself derived from NFSU2. They also document Carbon-specific D3D/DSOUND/XPP/CRT overrides matched against the XDK 5849 library set, a Vulkan-only renderer focus, and Carbon-specific fixes in the manual overrides and NV2A path.

The Carbon root CMake currently builds its main and manual overrides, consumes generated C from an external directory, and has Windows/Linux and Switch paths. Its Vulkan subproject selects desktop Vulkan/SDL2 or Switch NVK. There is no PS5 target in the inspected configuration.

The PS5 reference CMake's most useful pattern is separation into four concerns: Xbox runtime, recompiled game, PS5 host services, and native startup/port UI. Its PS5 input, memory, audio, filesystem, XBE-checking and packaging files are architectural examples, not drop-in Carbon implementations.

## First implementation slice

1. Add a separate Carbon PS5 CMake entry point without changing Windows/Linux/Switch builds.
2. Define distinct targets for Carbon game code, Xbox runtime, PS5 host services and native PS5 startup.
3. Keep generated game C as a local external input.
4. Exclude Switch-only sources and dependencies from the PS5 target.
5. Add a preflight check for the PS5 toolchain and pinned dependencies; do not download proprietary SDKs or game data.
6. Do not attempt a full link until runtime symbols, ABI assumptions and license obligations are reconciled.

## Non-goals

- No ISO, `default.xbe`, extracted files or generated game C in Git.
- No NFSU2 XBE hash, title ID, save path, metadata or game UI copied into Carbon.
- No claim of a successful PS5 build or hardware test.
- No merge to `main`.
