# PS5 Firmware 13.60 Capability Probe

## Purpose

The first hardware probe targets the user's PS5 running firmware **13.60**.
The project is intentionally being developed for this one firmware first. The
portable game/runtime contracts remain separate from firmware-specific host
adapters so additional firmware profiles can be added later.

## Probe scope and visible feedback

`ps5/probe/nfsc_ps5_capability_probe.c` is a read-only payload. On entry it
sends a short PS5 system notification, then measures and sends a second
notification containing:

- build target firmware label and pinned PayloadSDK commit;
- pointer width;
- the host page size returned by POSIX `sysconf(_SC_PAGESIZE)`;
- the OS name, release, and machine fields returned by `uname()`;
- an explicit note that direct-memory APIs and shared aliases were not tested.

The notification call follows the public PayloadSDK `hello_world` sample's
`sceKernelSendNotificationRequest` usage. The probe does **not** infer an
exact PS5 firmware version from `uname()`. It does not allocate direct
memory, reserve virtual address ranges, change page protections, or test
shared-memory aliases. Those operations require verified title-process API
declarations and a separate carefully controlled console test.

The payload is intentionally short-lived. It can disappear from an active
process list after sending its notifications; the visible system notification
is the execution confirmation.

## Build

Use the repository's PS5 toolchain and the pinned PayloadSDK v0.50 binary distribution. The toolchain invokes the SDK-provided `prospero-clang` wrapper:

```sh
cmake -S ps5 -B build/ps5 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5.cmake \
  -DPS5_PAYLOAD_SDK=/absolute/path/to/payload-sdk-v0.50 \
  -DNFSC_VALIDATE_CARBON_SOURCES=OFF

cmake --build build/ps5 --target nfsc_ps5_capability_probe
```

Transfer and launch the resulting ELF using the user's established Payload
Manager workflow. No installable PKG/SELF is produced by this probe target.

## Firmware strategy

- Current implementation target: PS5 firmware 13.60 only.
- Future compatibility: add separately verified firmware profiles behind the
  PS5 host boundary; do not scatter firmware checks through game code.
- A successful cross-build is not proof of console execution or memory aliasing.
- Host CI cannot substitute for a run on the actual 13.60 console.

## Current status

The notification-enabled probe source and build target are added on
`dev/ps5-port`. GitHub Actions run **49007177677** completed successfully on
2026-12-12: the pinned v0.50 SDK archive SHA-256 was verified, CMake
configuration succeeded, the PS5 cross-build succeeded, and the ELF was
uploaded as artifact **16630497703**. The uploaded file is
`nfsc_ps5_capability_probe.elf`. This is a cross-build result, not a confirmed
console execution result. The direct-memory backend remains unimplemented
pending verified API contracts and hardware measurements.
## Confirmed hardware result — PS5 firmware 13.60

On 2026-12-12, the user launched `nfsc_ps5_capability_probe.elf` on the target PS5 and supplied a photograph of the resulting system notification. The notification confirms:

- `Execution: SUCCESS`;
- build target label `FW 13.60` and SDK commit prefix `4122b714c7e7`;
- `Page size: 16384 bytes` (16 KiB);
- `Pointer: 8 bytes` (64-bit process);
- `OS: FreeBSD`, `Release: 0.0-prototype`, `Machine: amd64`.

This is the first confirmed on-console execution result for this project. The 16 KiB page-size observation is measured on the user's actual FW 13.60 console, rather than inferred from another firmware or host CI. It does **not** establish direct-memory API availability, direct-memory allocation behavior, exact-address mapping, shared backing, or alias coherence: the probe explicitly reported `Direct memory: NOT TESTED` and performed no such operations.
