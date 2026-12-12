# Native bootstrap scaffold

## Purpose

`ps5/app/native_start.c` contains the small process-entry shim used by a
native homebrew executable. `ps5/app/main_ps5.c` is a diagnostic-only app
entrypoint: it sends a visible system notification and ensures
`/data/nfsc/` exists.

This is deliberately not the Carbon game launcher yet. It does not parse an
ISO, extract XDVDFS, load `default.xbe`, initialize Xbox RAM, or call the
recompiled game entry point. It also does not call the Direct Memory APIs.

## Current build boundary

CMake builds both sources as `nfsc_ps5_native_objects`, an OBJECT library.
The object files are compiled for the PS5 target with the pinned PayloadSDK.
They are not linked into an ELF/SELF and are not installable.

A real title build still needs a validated native link recipe, import stub
selection, required runtime libraries, SDK/module metadata, a native ELF to
SELF conversion/signing step, integrity verification, and the final folder/ZIP
staging. The package staging script must only be invoked after those inputs
exist.

## Reference provenance

The process-entry convention was studied from the MIT-licensed
`bystritskiy/reUndr2-ps5` reference. This scaffold is independently written;
do not copy NFSU2-specific code, identifiers, assets, or game paths into Carbon.
