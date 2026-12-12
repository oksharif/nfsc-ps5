#!/usr/bin/env python3
"""Read-only preflight for a local Carbon-to-PS5 development checkout.

This script never downloads files, accesses the network, reads game data, or
modifies the workspace. Configure paths with environment variables or flags.
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
from pathlib import Path


def check_path(label: str, value: str | None, required: tuple[str, ...] = ()) -> dict:
    if not value:
        return {"name": label, "status": "not-configured", "path": None}
    path = Path(value).expanduser()
    missing = [item for item in required if not (path / item).exists()]
    return {
        "name": label,
        "status": "ok" if path.is_dir() and not missing else "missing",
        "path": str(path),
        "missing": missing,
    }


def check_command(name: str) -> dict:
    resolved = shutil.which(name)
    return {"name": name, "status": "ok" if resolved else "missing", "path": resolved}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--carbon-root", default=os.getenv("CARBON_SOURCE_ROOT"))
    parser.add_argument("--toolkit-root", default=os.getenv("CARBON_XBOXRECOMP_DIR"))
    parser.add_argument("--generated-root", default=os.getenv("CARBON_GEN_DIR"))
    parser.add_argument("--ps5-sdk-root", default=os.getenv("PS5_SDK_ROOT"))
    parser.add_argument("--ps5-vulkan-root", default=os.getenv("PS5_VULKAN_ROOT"))
    parser.add_argument("--json", action="store_true", help="print machine-readable JSON")
    args = parser.parse_args()

    checks = [
        check_command("git"),
        check_command("cmake"),
        check_command("ninja"),
        check_command("python3"),
        check_command("clang"),
        check_path("Carbon source checkout", args.carbon_root,
                   ("CMakeLists.txt", "src/main.c", "src/recomp_manual.c")),
        check_path("xboxrecomp toolkit", args.toolkit_root,
                   ("CMakeLists.txt", "src/platform/xbox_winnt.h", "src/kernel/guest_vmem.c")),
        check_path("locally generated Carbon C (private; do not commit)", args.generated_root,
                   ("recomp_funcs.h",)),
        check_path("PS5 SDK/toolchain root", args.ps5_sdk_root),
        check_path("PS5 Vulkan/dependency checkout", args.ps5_vulkan_root),
    ]

    ready = all(item["status"] == "ok" for item in checks)
    report = {
        "project": "nfsc-ps5",
        "mode": "read-only",
        "ready_for_configure": ready,
        "checks": checks,
        "notes": [
            "This is an environment preflight, not a compiler or console test.",
            "Generated game code and game files must remain outside the public repository.",
            "PS5 SDK and dependency locations are supplied by the developer; this tool does not download them.",
            "A passing report does not establish license compatibility or successful linking.",
        ],
    }

    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print("Carbon → Native PS5 environment preflight")
        for item in checks:
            detail = item.get("path") or "not set"
            if item.get("missing"):
                detail += " (missing: " + ", ".join(item["missing"]) + ")"
            print(f"[{item['status'].upper()}] {item['name']}: {detail}")
        print()
        print("Ready for CMake configure:" if ready else "Not ready for CMake configure.")
        print("This does not mean the project has built or run on PS5.")

    return 0 if ready else 1


if __name__ == "__main__":
    raise SystemExit(main())
