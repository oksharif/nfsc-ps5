# Need for Speed: Carbon — Native PS5 Port

An experimental effort to bring the **Original Xbox** version of *Need for Speed: Carbon* to a native PlayStation 5 homebrew application.

## Target

- Game: Need for Speed: Carbon — Original Xbox
- Xbox title ID: `4541009E`
- Executable name: `default.xbe`
- Intended platform: PlayStation 5 homebrew
- Intended graphics backend: Vulkan
- Intended input: DualSense
- Intended output: installable PS5 package

This repository is for porting infrastructure, compatibility work, build scripts, and documentation. It does not distribute the game or any copyrighted game data.

## Technical starting points

The project will evaluate and adapt the following public research and codebases, subject to their licenses and compatibility:

- [nfsc-sw](https://github.com/antoxa2584x/nfsc-sw) — static recompilation work for the Xbox version of Carbon.
- [reUndr2-ps5](https://github.com/bystritskiy/reUndr2-ps5) — reference architecture for a native PS5 port of an Xbox-era Need for Speed title.

No code is assumed reusable until its license, notices, dependencies, and provenance have been reviewed.

## Planned work

1. Audit the Carbon recompilation project, generated-code workflow, dependencies, and licensing.
2. Identify Xbox-specific runtime services that need PS5 equivalents (filesystem, timing, threading, input, audio, and graphics).
3. Establish a reproducible host-side build and validation workflow.
4. Add PS5 platform integration and Vulkan rendering support.
5. Implement DualSense input and audio output.
6. Package and test an installable PS5 application on compatible hardware.

## Repository hygiene

Do **not** commit any of the following:

- ISO images, disc dumps, `default.xbe`, or other copyrighted game files.
- Extracted textures, audio, video, models, or other proprietary game assets.
- Generated source or data derived from a game dump unless its redistribution is clearly authorized.
- Proprietary SDKs, credentials, signing material, or personal access tokens.

Use legally obtained local game files only in the user's private build environment. Any future verification of the local executable and its hash belongs in a local validation workflow, not in this public repository.

## Status

Experimental infrastructure stage. The firmware 13.60 capability probe has run on the user's console. CI now also links a minimal ELF64 PIE with the native `_start` entry using test-only stubs. This validates the basic compiler/linker path only; it is not a game executable or a console-installable title. The Carbon native executable, PS5 runtime integration, and console-launchable package do not yet exist.

See [the native link pipeline notes](docs/PS5_NATIVE_LINK_PIPELINE.md) for the exact scope of the linker smoke test and the remaining full-title stages.

## Development workflow

Development should take place on feature branches. Changes should be reviewed before they are merged into `main`.
