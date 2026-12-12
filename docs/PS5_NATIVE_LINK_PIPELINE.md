# PS5 native link pipeline

This document separates a verified linker smoke test from the still-incomplete
Carbon application build.

## Verified in CI

The workflow cross-compiles the native entry shim with the pinned PayloadSDK
and links `nfsc_native_link_smoke.elf` as an ELF64 position-independent
executable with `_start` as its entry point.

The smoke target uses `app/link_smoke_stubs.c` to provide test-only
implementations of `_init_env`, `atexit`, `exit`, and `main`. Those stubs
are deliberately not part of `nfsc_ps5_native_objects` and must never be
linked into the Carbon title.

The smoke ELF proves only that:
- the compiler can emit the native bootstrap object for the PS5 target;
- the SDK linker and its default PS5 ELF linker script can link a minimal PIE;
- the resulting ELF has an entry symbol named `_start`.

It does **not** prove that the PS5 loader accepts this ELF as a title,
that imports resolve on firmware 13.60, that SELF conversion/signing works,
or that any Carbon code runs.

## Required full-title stages

The eventual native application pipeline must keep these stages explicit:

1. Generate Carbon's recompilation output from a legally supplied matching
   Xbox executable and source revision.
2. Build the Carbon guest runtime and PS5 host adapters as separate archives.
3. Link the title with the correct native startup object, PS5 runtime,
   import-stub libraries, linker script, and an audited import/export map.
4. Inspect the linked ELF's dynamic symbols and program headers; reject
   unresolved or unexpected imports before conversion.
5. Convert the linked ELF into the PS5 native executable container using a
   verified, version-pinned native tooling chain.
6. Apply the appropriate SELF/FSELF signing/container process for the target
   environment and verify the resulting executable and companion modules.
7. Stage the title metadata, executable, required modules, and user-supplied
   game data into the ShadowMountPlus-compatible app folder and ZIP.
8. Test installation, launch, file access, graphics, audio, input, and save
   behavior on the actual 13.60 console.

## Why the PayloadSDK payload output is not the title

The SDK's `prospero-clang` wrapper normally adds payload startup objects and
payload-oriented default libraries. The Carbon title has a distinct native
entry point and therefore must deliberately control startup files and link
inputs. A generic PayloadSDK-built payload ELF is not an installable PS5 title.

A full title also needs more than a successful linker invocation: dynamic
imports must match modules available in the target title environment, and
the resulting ELF must pass through the native executable/container toolchain.
A normal ELF64 PIE is not automatically a valid `eboot.bin`.

## Current blockers

- The Carbon guest/runtime source set has not yet been integrated into the
  PS5 target graph.
- The PS5 host implementations for memory, graphics, audio, input, filesystem,
  and threading are not complete.
- The title's complete import map, required PRX modules, and compatible
  native conversion/signing toolchain have not been pinned and validated.
- The exact Carbon game data/XBE revision has not been supplied for a
  reproducible recompilation build.

No proprietary game executable or game data is stored in this repository.
