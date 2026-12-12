# PS5 Firmware 13.60 Capability Probe

## Purpose

The first hardware probe targets the user's PS5 running firmware **13.60**.
The project is intentionally being developed for this one firmware first. The
portable game/runtime contracts remain separate from firmware-specific host
adapters so additional firmware profiles can be added later.

## Probe scope

`ps5/probe/nfsc_ps5_capability_probe.c` is a read-only executable. It reports:

- build target firmware label and pinned PayloadSDK commit;
- pointer, `uintptr_t`, and `size_t` widths;
- the host page size returned by POSIX `sysconf(_SC_PAGESIZE)`;
- the OS name, release, version, and machine fields returned by `uname()`.

The probe does **not** infer an exact PS5 firmware version from `uname()`.
It does not call undocumented kernel exports, allocate direct memory, reserve
virtual address ranges, change page protections, or test shared-memory aliases.
Those operations require verified title-process API declarations and a
separate carefully controlled console test.

## Build

Use the repository's PS5 toolchain and the pinned PayloadSDK v0.50 binary distribution. The toolchain invokes the SDK-provided `prospero-clang` wrapper:

```sh
cmake -S ps5 -B build/ps5 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake \
  -DPS5_PAYLOAD_SDK=/absolute/path/to/payload-sdk-v0.50 \
  -DNFSC_VALIDATE_CARBON_SOURCES=OFF

cmake --build build/ps5 --target nfsc_ps5_capability_probe
```

Transfer and launch the resulting executable using the user's established
homebrew workflow. Save the complete stdout output and provide it for review.
No installable PKG/SELF is produced by this probe target.

## Firmware strategy

- Current implementation target: PS5 firmware 13.60 only.
- Future compatibility: add separately verified firmware profiles behind the
  PS5 host boundary; do not scatter firmware checks through game code.
- A successful compile is not proof of console execution or memory aliasing.
- Host CI cannot substitute for a run on the actual 13.60 console.

## Current status

The probe source and build target are added. GitHub Actions run **48987997846** completed successfully on 2026-12-12: the pinned v0.50 SDK archive SHA-256 was verified, CMake configuration succeeded, the PS5 cross-build succeeded, and `readelf` confirmed an ELF64 x86-64 PIE executable. Artifact `nfsc-ps5-capability-probe-fw1360` (ID `16622691462`) was uploaded and is retained for 14 days. This is a cross-build result, not a console execution result. The executable has not yet been run on the user's PS5. The direct-memory backend remains unimplemented pending verified API contracts and hardware measurements.
