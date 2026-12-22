#!/usr/bin/env python3
"""Branding check of SPEC R-L5 (AC-L5.1).

    tools/check_branding.py                         # ui/src/ and plugin/
    tools/check_branding.py --build-dir build       # ... and the built plugin metadata in that build tree
    --root DIR                                      # repository to check (default: this script's repository)

Fails if one of the R-L5 words appears, in any case, in a file under ui/src/ or plugin/ (every file on disk,
tracked or not), or in the plugin metadata a build produced: inside each JUCE artefacts directory
(<build>/**/*_artefacts/) every Info.plist, PkgInfo, moduleinfo.json, *.entitlements, *.rc, desktop.ini and
JUCE's generated Info.txt / Defs.txt (the plugin name, company, description, codes and version). That covers
the VST3 bundle on every OS, the AU component and the standalone app on macOS, and the Windows version
resources. A --build-dir without any metadata file is an error, so a wrong path cannot pass.

The words are matched as plain substrings, so "CX-3" does not match the product name VTX-3.

Python 3.10+, standard library only. Exit status: 0 pass, 1 a word was found, 2 setup error.
"""

from __future__ import annotations

import argparse
import os
import sys
from pathlib import Path

DEFAULT_ROOT = Path(__file__).resolve().parent.parent
WORDS = ("korg", "cx-3", "bx-3", "hammond", "leslie")
SOURCE_DIRS = ("ui/src", "plugin")
METADATA_NAMES = {"info.plist", "pkginfo", "moduleinfo.json", "desktop.ini", "info.txt", "defs.txt"}
METADATA_SUFFIXES = (".entitlements", ".rc", ".plist")


def decode(data: bytes) -> str:
    if data.startswith((b"\xff\xfe", b"\xfe\xff")):
        return data.decode("utf-16", errors="replace")
    return data.decode("utf-8", errors="replace")


def scan_file(path: Path, label: str) -> list[str]:
    hits = []
    for n, line in enumerate(decode(path.read_bytes()).splitlines(), 1):
        low = line.lower()
        for w in WORDS:
            if w in low:
                hits.append(f"{label}:{n}: '{w}'")
    return hits


def walk_files(top: Path) -> list[Path]:
    out = []
    for dirpath, dirnames, filenames in os.walk(top):
        dirnames.sort()
        out.extend(Path(dirpath) / f for f in sorted(filenames))
    return out


def metadata_files(build: Path) -> list[Path]:
    found = []
    for dirpath, dirnames, _ in os.walk(build):
        dirnames.sort()
        keep = []
        for d in dirnames:
            if d.endswith("_artefacts"):
                found.extend(f for f in walk_files(Path(dirpath) / d)
                             if f.name.lower() in METADATA_NAMES or f.name.lower().endswith(METADATA_SUFFIXES))
            elif d not in ("_deps", "CMakeFiles", "node_modules"):
                keep.append(d)
        dirnames[:] = keep
    return found


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="VTX-3 branding check (SPEC R-L5)")
    ap.add_argument("--root", type=Path, default=DEFAULT_ROOT, help="repository root (default: %(default)s)")
    ap.add_argument("--build-dir", type=Path, action="append", default=[],
                    help="CMake build tree with VTX3_BUILD_PLUGIN=ON whose plugin metadata is checked too")
    args = ap.parse_args(argv)
    root = args.root.resolve()

    hits: list[str] = []
    checked = 0
    for rel in SOURCE_DIRS:
        top = root / rel
        if not top.is_dir():
            print(f"check_branding: {top} is missing", file=sys.stderr)
            return 2
        for f in walk_files(top):
            checked += 1
            hits += scan_file(f, f.relative_to(root).as_posix())
    meta = 0
    for build in args.build_dir:
        build = build.resolve()
        files = metadata_files(build) if build.is_dir() else []
        if not files:
            print(f"check_branding: no plugin metadata under {build} (build the VTX-3 targets first)",
                  file=sys.stderr)
            return 2
        for f in files:
            meta += 1
            hits += scan_file(f, str(f))

    for h in hits:
        print(f"FAIL {h}", file=sys.stderr)
    print(f"R-L5 branding: {checked} source files, {meta} built metadata files checked")
    if hits:
        print(f"check_branding: {len(hits)} hit(s)", file=sys.stderr)
        return 1
    print("check_branding: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
