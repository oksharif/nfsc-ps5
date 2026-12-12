# Building the Carbon PS5 Port

## Current scope

The PS5 CMake files provide the toolchain skeleton and a read-only firmware capability probe. The probe now cross-builds successfully to a PS5-targeted ELF with PayloadSDK v0.50. The Carbon game/runtime source selection, PS5 host adapters, runnable game executable and SELF are still not implemented. A separate strict folder/ZIP staging utility exists, but it requires a real already-linked native eboot.bin and matching libc.prx.

## Prerequisites

- CMake 3.24 or newer.
- Ninja (recommended).
- The pinned public PayloadSDK v0.50 binary distribution (its `bin/prospero-clang` compiler wrapper supplies the PS5 target and link environment).
- A locally installed public PayloadSDK v0.50 binary distribution with `target/include` and `bin/prospero-clang` (v0.42 introduced firmware 13.60 support).
- A local checkout of the pinned Carbon source revision (see `UPSTREAM_PINS.md`).
- Generated Carbon C from the user's own game dump, stored outside this repository. Generation is deferred until the final local-game validation phase.

No SDK, proprietary component, game executable or game asset is downloaded by this project.

## Configure the architecture skeleton

From the root of this repository:

```sh
cmake -S ps5 -B build/ps5 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake \
  -DPS5_PAYLOAD_SDK=/absolute/path/to/public-payload-sdk \
  -DNFSC_SOURCE_ROOT=/absolute/path/to/nfsc-sw
cmake --build build/ps5 --target nfsc_ps5_configure
```

The toolchain uses the official PayloadSDK compiler wrappers. The configure step checks the PS5 compiler wrapper, SDK include directory and Carbon source paths. The custom target prints an explicit message that native linking is not implemented yet.

If generated C is already available locally, it can be supplied with:

```sh
  -DNFSC_GEN_DIR=/absolute/path/to/private/carbon-generated-c
```

Do not place that directory under this public repository and do not commit its contents.

## Firmware target

The current target console runs PS5 system software 13.60. Use a PayloadSDK release that includes 13.60 firmware support (introduced in v0.42; v0.50 was the latest release inspected on 2026-12-12). SDK offset support alone does not validate the native memory backend or replace a console capability probe.

## What this does not prove

- It does not compile Carbon game code or Xbox runtime sources.
- It does not link PS5 host services or a Vulkan renderer.
- It does not build the Carbon game executable or SELF.\n- It does not produce a launchable ZIP yet: the staging tool is packaging infrastructure only and requires a real signed eboot.bin, matching libc.prx, project-owned icon, README and license notices.
- It does not test on PS5 hardware.

A dedicated GitHub Actions workflow (run `48987997846`) downloaded the pinned v0.50 SDK release, verified its SHA-256, cross-built the read-only capability probe, verified its ELF64 format, and uploaded artifact `nfsc-ps5-capability-probe-fw1360`. This validates the cross-build only; it does not test the executable on console.
\n## Homebrew folder and ZIP staging\n\n`tools/package_native.py` stages a top-level `PPSAxxxxx/` app folder and a matching ZIP from already-built inputs. It validates title/content ID consistency, writes `sce_sys/param.json`, copies `eboot.bin`, `sce_module/libc.prx`, the app icon and notices, and verifies the ZIP inventory. It deliberately does not compile or sign the executable and never includes game data. The title ID is not yet assigned; do not install a test package until the native executable and unique title metadata are ready.\n\nThe staging tool's Python 3.12 CI run `49011903460` passed syntax validation and both package tests. These tests use dummy files and prove only the folder/ZIP tool's behavior, not PS5 binary validity.\n