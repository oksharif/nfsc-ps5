#!/usr/bin/env python3
"""Stage a native PS5 homebrew folder and ZIP from already-built inputs.

This tool does not compile, link, or sign eboot.bin. It never accepts game
images or extracted game data; the game remains a separate user-provided input.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TITLE_RE = re.compile(r"^PPSA[0-9]{5}$")
CONTENT_RE = re.compile(r"^UP[0-9]{4}-(PPSA[0-9]{5})_00-([A-Z0-9]{16})$")
VERSION_RE = re.compile(r"^[0-9]{2}\.[0-9]{3}\.[0-9]{3}$")


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def require_file(path: Path, label: str) -> Path:
    path = path.expanduser()
    if path.is_symlink() or not path.is_file():
        raise SystemExit(f"{label} is missing, a symlink, or not a regular file: {path}")
    return path.resolve()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--title-id", required=True, help="Unique local title ID, e.g. PPSA12345")
    parser.add_argument("--content-id", required=True, help="Full content ID matching the title ID")
    parser.add_argument("--version", default="01.000.000")
    parser.add_argument("--eboot", type=Path, required=True, help="Already linked and signed native eboot.bin")
    parser.add_argument("--libc-prx", type=Path, required=True, help="Matching public SDK libc.prx")
    parser.add_argument("--icon", type=Path, required=True, help="Original project-owned sce_sys/icon0.png")
    parser.add_argument("--readme", type=Path, required=True, help="Package installation instructions")
    parser.add_argument("--licenses", type=Path, help="Directory containing third-party notices")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    args = parser.parse_args()

    if not TITLE_RE.fullmatch(args.title_id):
        raise SystemExit("Invalid title ID: expected PPSA followed by five digits")
    match = CONTENT_RE.fullmatch(args.content_id)
    if not match or match.group(1) != args.title_id:
        raise SystemExit("Content ID must match UPxxxx-<TITLE_ID>_00-<16 uppercase letters/digits>")
    if not VERSION_RE.fullmatch(args.version):
        raise SystemExit("Invalid version; expected NN.NNN.NNN")

    eboot = require_file(args.eboot, "eboot.bin")
    libc = require_file(args.libc_prx, "libc.prx")
    icon = require_file(args.icon, "icon0.png")
    readme = require_file(args.readme, "README")
    licenses = args.licenses.expanduser() if args.licenses else None
    if licenses and (licenses.is_symlink() or not licenses.is_dir()):
        raise SystemExit(f"Licenses path is not a real directory: {licenses}")
    if licenses:
        licenses = licenses.resolve()
    if licenses and any(p.is_symlink() for p in licenses.rglob("*")):
        raise SystemExit("Licenses directory contains a symlink")

    title = args.title_id
    output_root = args.output.expanduser().resolve()
    output_root.mkdir(parents=True, exist_ok=True)
    app = output_root / title
    if app.exists():
        raise SystemExit(f"Refusing to overwrite existing staging directory: {app}")
    (app / "sce_sys").mkdir(parents=True)
    (app / "sce_module").mkdir()
    shutil.copy2(eboot, app / "eboot.bin")
    shutil.copy2(libc, app / "sce_module" / "libc.prx")
    shutil.copy2(icon, app / "sce_sys" / "icon0.png")
    shutil.copy2(readme, app / "README.txt")

    param = {
        "titleId": title,
        "contentId": args.content_id,
        "conceptId": title[4:],
        "contentVersion": args.version,
        "masterVersion": "01.00",
        "applicationCategoryType": 0,
        "applicationDrmType": "free",
        "attribute": 0,
        "attribute2": 0,
        "attribute3": 524352,
        "ageLevel": {"default": 0},
        "contentBadgeType": 1,
        "downloadDataSize": 256,
        "requiredSystemSoftwareVersion": "0x0000000000000000",
        "sdkVersion": "0x0000000000000000",
        "localizedParameters": {
            "defaultLanguage": "en-US",
            "en-US": {"titleName": "Need for Speed: Carbon"}
        }
    }
    (app / "sce_sys" / "param.json").write_text(
        json.dumps(param, indent=4) + "\n", encoding="utf-8"
    )
    if licenses:
        shutil.copytree(licenses, app / "licenses")

    # Deliberately allowlist package content: no ISO, XBE, extracted game files,
    # generated title code, signing keys, or arbitrary staging paths.
    inventory = {}
    for file in sorted(p for p in app.rglob("*") if p.is_file()):
        rel = file.relative_to(app).as_posix()
        if rel not in {
            "eboot.bin", "sce_module/libc.prx", "sce_sys/icon0.png",
            "sce_sys/param.json", "README.txt"
        } and not rel.startswith("licenses/"):
            raise SystemExit(f"Unexpected package path: {rel}")
        inventory[rel] = {"size": file.stat().st_size, "sha256": sha256(file)}

    archive = output_root / f"{title}-{args.version}.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for file in sorted(p for p in app.rglob("*") if p.is_file()):
            zf.write(file, f"{title}/{file.relative_to(app).as_posix()}")
    with zipfile.ZipFile(archive) as zf:
        bad = zf.testzip()
        expected = {f"{title}/{name}" for name in inventory}
        if bad or set(zf.namelist()) != expected:
            raise SystemExit(f"ZIP verification failed: {bad or 'file list mismatch'}")

    receipt = {
        "title_id": title,
        "content_id": args.content_id,
        "content_version": args.version,
        "eboot_sha256": inventory["eboot.bin"]["sha256"],
        "zip_sha256": sha256(archive),
        "zip_size": archive.stat().st_size,
        "game_data_included": False,
        "console_tested": False,
        "files": inventory
    }
    receipt_path = output_root / f"{title}-package-verification.json"
    receipt_path.write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "folder": str(app),
        "zip": str(archive),
        "verification": str(receipt_path),
        "title_id": title,
        "game_data_included": False,
        "console_tested": False
    }, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
