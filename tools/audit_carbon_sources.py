#!/usr/bin/env python3
"""Audit a private nfsc-sw checkout without copying or compiling game code.

The report is intentionally conservative: it classifies known integration
boundaries and flags missing provenance/licensing evidence. It never reads
binary game files or emits generated source.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

PINNED_COMMIT = "655ec76ccec0756a00ee017b099f89461f496f82"

REQUIRED = (
    "src/main.c",
    "src/recomp_manual.c",
    "tools/regen.sh",
    "xboxrecomp/CMakeLists.txt",
    "xboxrecomp/LICENSE",
    "xboxrecomp/NOTICE",
)

GROUPS = {
    "game_entry_host_specific": (
        "src/main.c",
        "src/switch_nx.c",
        "src/switch_saltynx.c",
    ),
    "game_manual_overrides_review_required": (
        "src/recomp_manual.c",
    ),
    "portable_headers_candidate_only": (
        "xboxrecomp/src/platform/xbox_winnt.h",
        "xboxrecomp/src/platform/mmio_decode.h",
    ),
    "platform_backend_replace_for_ps5": (
        "xboxrecomp/src/platform/win32_compat.c",
        "xboxrecomp/src/platform/win32_compat.h",
    ),
    "kernel_semantics_audit_and_adapter_required": (
        "xboxrecomp/src/kernel/",
    ),
    "graphics_runtime_audit_required": (
        "xboxrecomp/src/d3d/",
        "xboxrecomp/src/nv2a/",
        "xboxrecomp/src/nv2a_vk/",
        "xboxrecomp/src/nv2a_gl/",
    ),
    "audio_runtime_audit_and_device_replace": (
        "xboxrecomp/src/apu/",
        "xboxrecomp/src/audio/",
    ),
    "input_backend_replace_for_dualsense": (
        "xboxrecomp/src/input/",
    ),
    "usb_device_backend_audit": (
        "xboxrecomp/src/usb/",
    ),
    "video_backend_replace_or_rework": (
        "xboxrecomp/src/video/",
    ),
    "generated_game_code_private_only": (
        "recomp_funcs.h",
        "recomp_",
    ),
}

def exists(root: Path, rel: str) -> bool:
    return (root / rel).exists()

def matches(root: Path, pattern: str) -> list[str]:
    if pattern.endswith("/"):
        base = root / pattern[:-1]
        if not base.exists():
            return []
        return sorted(p.relative_to(root).as_posix()
                      for p in base.rglob("*") if p.is_file())
    if pattern == "recomp_funcs.h":
        return sorted(p.relative_to(root).as_posix()
                      for p in root.rglob(pattern) if p.is_file())
    if pattern == "recomp_":
        return sorted(p.relative_to(root).as_posix()
                      for p in root.rglob("recomp_*.c") if p.is_file())
    return [pattern] if exists(root, pattern) else []

def audit(root: Path) -> dict:
    root = root.resolve()
    missing = [p for p in REQUIRED if not exists(root, p)]
    groups = {}
    for name, patterns in GROUPS.items():
        found = []
        for pattern in patterns:
            found.extend(matches(root, pattern))
        groups[name] = sorted(set(found))

    root_license = next((name for name in ("LICENSE", "LICENSE.txt", "COPYING")
                         if exists(root, name)), None)
    toolkit_license = exists(root, "xboxrecomp/LICENSE")
    toolkit_notice = exists(root, "xboxrecomp/NOTICE")
    return {
        "source_root": str(root),
        "expected_upstream_commit": PINNED_COMMIT,
        "required_paths": {p: exists(root, p) for p in REQUIRED},
        "missing_required_paths": missing,
        "licensing": {
            "repository_root_license_found": root_license,
            "xboxrecomp_license_found": toolkit_license,
            "xboxrecomp_notice_found": toolkit_notice,
            "warning": (
                "No root-level licence was found in the pinned upstream snapshot. "
                "Do not redistribute or copy title/game-specific source until its "
                "licence and provenance are clarified."
                if root_license is None else None
            ),
            "notice": (
                "The xboxrecomp NOTICE identifies LGPL-2.1-or-later files; "
                "review per-file obligations before linking or redistribution."
                if toolkit_notice else "NOTICE missing: stop before reusing toolkit files."
            ),
        },
        "groups": groups,
        "generated_code_policy": (
            "Generated C derived from the user's local XBE must remain outside "
            "this public repository and must not be included in audit output."
        ),
        "result": "incomplete" if missing or not toolkit_license or not toolkit_notice
                  else "audit_only_no_source_reuse_authorized",
    }

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", required=True, type=Path,
                        help="Path to a local nfsc-sw checkout")
    parser.add_argument("--format", choices=("json", "text"), default="text")
    args = parser.parse_args()
    report = audit(args.source_root)
    if args.format == "json":
        print(json.dumps(report, indent=2, ensure_ascii=False))
    else:
        print("NFSC source integration audit")
        print(f"Source: {report['source_root']}")
        print(f"Expected pin: {PINNED_COMMIT}")
        print(f"Result: {report['result']}")
        print("\nLicensing:")
        for key, value in report["licensing"].items():
            if value:
                print(f"  {key}: {value}")
        print("\nSource groups:")
        for name, files in report["groups"].items():
            print(f"  {name}: {len(files)} file(s)")
            for path in files[:8]:
                print(f"    - {path}")
            if len(files) > 8:
                print(f"    ... and {len(files) - 8} more")
        if report["missing_required_paths"]:
            print("\nMissing required paths:")
            for path in report["missing_required_paths"]:
                print(f"  - {path}")
    return 0 if report["result"] != "incomplete" else 2

if __name__ == "__main__":
    raise SystemExit(main())
