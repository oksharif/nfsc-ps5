# Native PS5 package flow (Carbon)

This document records the packaging boundary observed in the pinned
`bystritskiy/reUndr2-ps5` reference. It is an architecture guide, not a claim
that Carbon already has a native executable.

## What the reference actually ships

The reference release ZIP contains a top-level title-ID directory, for example
`PPSA99027/`, with the app payload inside it. The user extracts that folder
under `/data/homebrew/`. The README lists ShadowMountPlus and an FTP server as
requirements; it does not describe a payload that synthesizes the application
binary. The app tile is made available through the homebrew registration flow.

The app folder includes at least:

- `eboot.bin`: the already-linked and signed native executable;
- `sce_sys/param.json` and `sce_sys/icon0.png`: title metadata and tile icon;
- `sce_module/libc.prx`: the matching runtime module;
- project-owned readme, licenses and other explicitly allowed app resources.

The reference build converts its linked ELF with its native linking tool, signs
the result as FSELF, inspects integrity, stages the module and metadata, then
creates and verifies the ZIP. Its `--release` mode intentionally excludes game
data.

## Game data is a separate input

The reference app itself looks for the user's own disc image under
`/data/nfsu2/` (or supported USB locations). On first launch, the native app
extracts the image to its title-specific game directory. This is app behavior,
not a job performed by the installer payload.

Carbon's corresponding location and extraction implementation must be Carbon
specific. Do not use the NFSU2 path or title ID as-is. The Carbon app must
validate the expected local game revision before launching; the public package
must never contain an ISO, XBE, extracted assets, saves or generated game code.

## Carbon implementation status

- [x] Record the reference package structure and separate app/game-data flow.
- [x] Add a strict folder + ZIP staging utility for already-built inputs.
- [x] Generate title metadata from an explicit title/content ID supplied at build time.
- [ ] Select and reserve a unique Carbon title ID/content ID.
- [ ] Implement Carbon's native entry point and app lifecycle.
- [ ] Produce a real Carbon `eboot.bin` and matching `libc.prx` from the pinned SDK.
- [ ] Add Carbon-owned `sce_sys/icon0.png` and install instructions.
- [ ] Implement Carbon ISO discovery, validation and extraction in the native app.
- [ ] Validate the ZIP on the console using ShadowMountPlus.
- [ ] Validate the first-run game-data flow on the console.

The staging utility does not sign executables, create a PKG, register an app on
the console, or claim that a staged folder is launchable. It refuses to overwrite
an existing output folder and allowlists the contents it places in the ZIP.

## Build handoff

Once the native build exists, call:

```sh
python3 tools/package_native.py \
  --title-id PPSAxxxxx \
  --content-id UP9000-PPSAxxxxx_00-XXXXXXXXXXXXXXXX \
  --version 01.000.000 \
  --eboot build/native/eboot.bin \
  --libc-prx build/sdk/libc.prx \
  --icon ps5/assets/icon0.png \
  --readme ps5/release/README.txt \
  --licenses build/licenses \
  --output dist
```

The title ID is deliberately not hard-coded: it must be selected and checked
for uniqueness before the first install. The `eboot.bin` input must already
have passed the PS5 native link/sign/integrity stage.
