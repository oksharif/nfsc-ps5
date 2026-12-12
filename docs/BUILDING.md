# Building the Carbon PS5 Port

## Current scope

The PS5 CMake files currently provide a toolchain and a configuration skeleton only. They do not produce a runnable ELF, SELF, PKG or installable PS5 package. The game/runtime source selection and PS5 host adapters are still being implemented.

## Prerequisites

- CMake 3.24 or newer.
- Ninja (recommended).
- Clang/Clang++ with the `x86_64-sie-ps5` target.
- A locally installed public PayloadSDK checkout with `target/include` (firmware 13.60 target: v0.42 or newer; v0.50 was the latest release inspected on 2026-12-12).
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

The configure step checks the compiler target, SDK include directory and Carbon source paths. The custom target prints an explicit message that native linking is not implemented yet.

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
- It does not build a native PS5 executable or package.
- It does not test on PS5 hardware.

These milestones will be added separately with explicit build evidence.
