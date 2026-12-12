# Carbon source integration audit

This repository does not vendor the Carbon recompilation checkout. The audit
script operates on a user-supplied local checkout and reports source boundaries
without copying, compiling, or printing generated game code.

## Run locally

```sh
python3 tools/audit_carbon_sources.py --source-root /path/to/nfsc-sw
python3 tools/audit_carbon_sources.py --source-root /path/to/nfsc-sw --format json
```

The expected upstream revision is pinned in the script. The script checks
required source/toolkit files and groups paths by integration decision:
- host-specific game entry and Switch glue must not be carried into PS5 as-is;
- manual game overrides require individual ABI and behavior review;
- platform primitives are candidates only, not automatically PS5-safe;
- Xbox kernel, D3D/NV2A, APU/audio, input, USB and video code each need a
  dedicated adapter/semantic audit;
- generated C derived from a local XBE stays private and outside this repository.

## Licensing stop condition

The pinned upstream repository snapshot has no root-level LICENSE file.
The vendored `xboxrecomp` subtree has an MIT LICENSE and a NOTICE identifying
specific LGPL-2.1-or-later files (including selected APU and NV2A material).
This does not establish a licence for the title-specific game source or
generated output. Do not copy or redistribute those parts until their
provenance and permissions are clear. Keep original notices for any future
permitted reuse.

The report is an integration inventory, not legal advice or authorization to
reuse source. It deliberately fails closed when required toolkit metadata is
missing.
