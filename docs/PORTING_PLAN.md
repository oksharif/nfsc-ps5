# Carbon → Native PS5 Porting Plan

## 1. Current baseline

The Carbon upstream project, `antoxa2584x/nfsc-sw`, is an Xbox static-recompilation project. Its published documentation identifies the target as the NTSC-U release (Xbox title ID `0x4541009E`), built with XDK 5849 and the Most Wanted engine lineage. It lifts the Xbox executable to C with `xboxrecomp` and currently documents Linux and Nintendo Switch targets.

The PS5 reference project, `bystritskiy/reUndr2-ps5`, demonstrates a separate native PS5 host/runtime around a statically recompiled Xbox Need for Speed title. Its documented platform pieces include PS5 Vulkan integration, SDL3, DualSense input, audio, filesystem/disc-image handling, packaging, and a pinned dependency build.

These are reference implementations, not proof that Carbon already runs on PS5. Carbon-specific compatibility and PS5 hardware validation remain to be done.

## 2. Proposed repository layout

The initial implementation should keep platform code separate from the game-specific recompilation:

```text
nfsc-ps5/
  docs/
    PORTING_PLAN.md
    BUILDING.md
    COMPATIBILITY.md
  cmake/
    toolchains/
  platform/
    ps5/
      app/
      audio/
      filesystem/
      input/
      memory/
      video/
  runtime/
    xbox/
      kernel/
      xpp/
      dsound/
      d3d/
  tools/
    check-environment.py
    validate-local-game.py
  tests/
    host/
    fixtures/
```

This is a proposed structure. Directories should be added when the corresponding implementation exists; do not add placeholder source files that imply functionality.

## 3. Integration strategy

### A. Establish a clean upstream baseline

- Record the exact Carbon upstream commit used for each local development snapshot.
- Review upstream history and the current build scripts before adapting them.
- Prefer a documented upstream remote or pinned source revision over copying large source trees without provenance.
- Keep generated game C, extracted assets, and all game-derived binary data outside this public repository.

### B. Separate the Xbox runtime contract

Create a small platform boundary for the services the recompiled game expects:

- virtual memory and guest address mapping;
- threads, synchronization, timers, and IRQL-like scheduling semantics;
- filesystem and asynchronous file I/O;
- XPP/USB controller services;
- DirectSound/APU output;
- NV2A/D3D8 command submission and presentation.

The Carbon project already contains Xbox-specific manual overrides and fixes. These must be preserved and tested; the PS5 port should replace host/platform dependencies, not discard Carbon's game-specific fixes.

### C. Port the host/runtime to PS5

Use the NFSU2 PS5 project as an architectural reference for:

- PS5 application entry point and lifecycle;
- SDL3 display/input bridge where compatible;
- PS5 Vulkan device and presentation path;
- DualSense mapping to the Xbox button layout;
- audio output and channel mapping;
- persistent per-title storage, logs, and configuration;
- package metadata and reproducible release assembly.

Do not assume source files can be copied wholesale. Before importing or adapting code, record its origin, exact revision, license, notices, modifications, and any additional distribution obligations.

### D. Build and test in layers

1. Host-side compile of the Carbon recompiled target.
2. Host-side Vulkan validation using a software Vulkan implementation where possible.
3. Unit tests for memory mapping, input translation, file lookup, and package validation.
4. PS5 SDK/toolchain compile and link.
5. PS5 boot test with no game data present (error handling and app lifecycle).
6. Local-game validation and first boot on the user's console.
7. Graphics, audio, controller, save-data, and performance regression testing.

A successful host build is not a PS5 hardware test. Each result must be reported separately.

## 4. Known Carbon-specific risks to track

The Carbon upstream engineering notes describe issues and fixes that need explicit regression coverage during the PS5 adaptation:

- Xbox kernel and XPP stubs that can silently return incorrect results;
- timer semantics and asynchronous callbacks;
- USB controller enumeration;
- tiled framebuffer aperture/address folding;
- Vulkan flip/vblank synchronization;
- DirectSound/APU watchdog and audio timing;
- HUFF/video decoding and FMV texture updates;
- cube-map reflections and other NV2A shader/texture modes;
- split-screen surface addressing.

These are upstream-reported findings, not independently verified by this PS5 project. Re-test each on the target runtime rather than assuming a Switch/Linux result transfers to PS5.

## 5. Licensing and clean-room rules

- Carbon's `xboxrecomp` toolkit identifies itself as MIT, with specific xemu-derived APU/register files under LGPL-2.1-or-later and corresponding notices.
- The NFSU2 PS5 reference describes its host/tools as MIT but also documents GPL-3.0-or-later PS5 platform components and additional third-party notices.
- The exact licenses of every file and dependency must be checked at the revision actually used. This document is not a legal conclusion that the combined project has one simple license.
- Do not copy proprietary Sony SDKs, system modules, signing keys, credentials, or copyrighted game files.
- Do not commit `default.xbe`, disc images, extracted game folders, textures, audio, movies, saves, or generated C/data derived from the user's game dump.
- Keep game validation local. The public repository may contain the validator's source code, but never the user's executable or dump.

## 6. Definition of done

A feature is complete only when its implementation, tests, and evidence are recorded. The release milestone requires:

- reproducible build instructions and pinned dependencies;
- successful host and PS5 builds;
- successful PS5 launch and local game validation;
- working DualSense input, Vulkan rendering, and audio;
- documented known issues and tested package contents;
- license and third-party notices included in the release.

## 7. Immediate next engineering tasks

1. Inspect the Carbon repository's CMake targets, build scripts, runtime entry points, and generated-code boundaries.
2. Inspect the PS5 reference's app entry point, CMake toolchain, Vulkan bridge, input, audio, and package scripts.
3. Produce a file-by-file reuse/adaptation matrix with license notes.
4. Implement only the smallest host-side integration slice after the matrix is reviewed.
