# Upstream Revision Pins and Source Identity

Review date: 2026-12-12

This file records immutable upstream revisions inspected for the Carbon → native PS5 work. The revisions are references only; no upstream repository has been copied into this project.

## Pinned source revisions

| Role | Repository | Immutable commit | Commit date |
|---|---|---|---|
| Carbon Xbox static recompilation | https://github.com/antoxa2584x/nfsc-sw | `655ec76ccec0756a00ee017b099f89461f496f82` | 2026-10-18 |
| Native PS5 architecture reference | https://github.com/bystritskiy/reUndr2-ps5 | `2123ffcf960b9ca02049d12ccd15653658f211be` | 2026-11-13 |
| PS5 target SDK baseline | https://github.com/ps5-payload-dev/sdk | `4122b714c7e7a9449d403812b9d640bf7a55af3f` (v0.50) | 2026-11-19 |

The commit identifiers above are immutable. Re-check upstream before using newer revisions. PayloadSDK v0.42 (`4eb701204fc3f8d31e84cf8ca272974e2be9c867`) first added firmware 13.60 support; v0.50 is pinned as the current development baseline.

## Carbon identity evidence

The pinned Carbon repository's `README.md` describes the project as the original Xbox NTSC-U release of Need for Speed: Carbon, statically recompiled for Linux and Nintendo Switch. Its `CLAUDE.md` independently identifies Xbox NTSC-U, title ID `0x4541009E`, XDK 5849 and the Most Wanted engine lineage.

The pinned `tools/regen.sh` uses:
- `NFSC_XBE` as the local input XBE;
- `NFSC_GEN_DIR` as the local generated-C output;
- `--game-name "NFS Carbon"`;
- Carbon's `src/recomp_manual.c`;
- MMIO sections `DSOUND,XPP,D3D,D3DX,XGRPH`.

These are the strongest Carbon-specific identity signals inspected. The user's local XBE is not needed for this source pinning step.

## Important inherited/stale naming

The same Carbon commit still contains inherited NFSU2 naming in several places:

- Root CMake: `project(nfsu2_recomp C)`, `NFSU2_GEN_DIR`, `NFSU2_VULKAN`.
- Root CMake source list: includes `src/switch_nx.c` and `src/switch_saltynx.c` directly.
- `src/main.c`: boot banner, environment variables, path defaults and several comments retain NFSU2 identifiers and behavior.
- README documents that the CMake options/runtime variables keep the `NFSU2_` prefix inherited from the port this project came from.
- `CLAUDE.md` points to a historical repository URL `nfsuc-sw`, while the reviewed public repository is `nfsc-sw`.

Therefore, do not infer Carbon identity from CMake project names or runtime variable prefixes. Do not blindly carry NFSU2 title constants, default paths, save paths, boot text or UI into a PS5 target. The Carbon-specific source and generated-code contract must be used.

## PS5 target firmware and SDK baseline

The user's target console firmware is 13.60. The official `ps5-payload-dev/sdk` release notes state that v0.42 added 13.60 firmware support; v0.50 was the latest release inspected on 2026-12-12. Use v0.50 or a later compatible release for development. This SDK baseline does not prove availability or semantics of the direct-memory functions required by the RAM mirror backend; those remain subject to target-console probing.

SDK releases: https://github.com/ps5-payload-dev/sdk/releases

## PS5 reference revision and dependencies

The pinned PS5 reference has already moved its recompilation/runtime into `recomp/`; its `ps5/CMakeLists.txt` builds separate runtime, game, host, port UI and native-start targets. Its `ps5/dependencies.json` pins SDL3, PS5_Mesa, PS5_Vulkan, PS5_PayloadSDK, glslang, SPIRV-Tools, SPIRV-Headers and dav1d to exact revisions.

The reference's `NOTICE.md` describes its host and SDL3 bridge as MIT, but the PS5 executable also links GPL-3.0-or-later PS5 Platform/Vulkan components. This must be reviewed before any reuse or redistribution. The reference's NFSU2 game layer, title metadata, XBE checks, game assets and title-specific patches are not Carbon inputs.

## Integration rules derived from the audit

1. Carbon is the source of truth for game code, seeds, manual overrides, NV2A behavior and Xbox runtime expectations.
2. The PS5 repository is an architectural and platform-code reference only.
3. Reconcile the Carbon vendored toolkit with the PS5 reference's runtime before selecting individual files; do not add both complete runtime trees.
4. Use Carbon's `NFSC_XBE` / `NFSC_GEN_DIR` generation contract. Keep generated C and all game data outside this public repository.
5. Keep NFSU2 legacy names behind explicit compatibility decisions; use Carbon-specific names in new PS5-facing interfaces.
6. No PS5 SDK, signing material, game data, XBE, disc image, extracted assets or generated game code may be committed.
