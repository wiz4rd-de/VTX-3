#!/usr/bin/env python3
"""Generate banks/vtx3-default.vtx3bank (SPEC §15.3) from the readable sources in banks/default/.

Each source file banks/default/NN-<anything>.json holds one registration in the `.vtx3` format of SPEC §4.5
(including "vtx3": 1, so every source is also a loadable registration file); NN (01..64) is its slot.
Every slot without a source file is the INIT registration (R-P4). The output is written in the canonical
form of §4.5, byte-identical to what VTX-3 itself writes (core/panel/files.cpp).

Python 3.10+, standard library only. The committed output is embedded into the core at build time, so
building never needs Python.

    tools/make_default_bank.py           # (re)write banks/vtx3-default.vtx3bank
    tools/make_default_bank.py --check   # exit 1 if the committed file is not up to date
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ROOT / "banks" / "default"
OUTPUT = ROOT / "banks" / "vtx3-default.vtx3bank"
NUM_SLOTS = 64

# (key, low, high) of the integer keys of a registration, in canonical order after "name" (§4.1, §4.5).
DRAWBARS = ("upper", "lower")
SCALARS = (
    ("upper_sel", 0, 3),
    ("lower_sel", 0, 3),
    ("perc_4", 0, 1),
    ("perc_223", 0, 1),
    ("perc_vol", 0, 127),
    ("perc_decay", 0, 127),
    ("click", 0, 127),
    ("overdrive", 0, 127),
    ("bass", 0, 127),
    ("treble", 0, 127),
    ("rotary_on", 0, 1),
    ("rotary_fast", 0, 1),
)
KEYS = ("name", "upper", "upper_sel", "lower", "lower_sel") + tuple(k for k, _, _ in SCALARS[2:])

# R-P4: the §4.1 INIT column, name INIT.
INIT = {
    "name": "INIT",
    "upper": [8, 8, 8, 0, 0, 0, 0, 0, 0],
    "upper_sel": 0,
    "lower": [0, 0, 8, 8, 0, 0, 0, 0, 0],
    "lower_sel": 0,
    "perc_4": 0,
    "perc_223": 0,
    "perc_vol": 100,
    "perc_decay": 40,
    "click": 40,
    "overdrive": 0,
    "bass": 64,
    "treble": 64,
    "rotary_on": 0,
    "rotary_fast": 0,
}


class SourceError(Exception):
    pass


def _no_duplicates(pairs):
    seen = {}
    for k, v in pairs:
        if k in seen:
            raise SourceError(f"duplicate key {k!r}")
        seen[k] = v
    return seen


def _is_int(v) -> bool:
    return isinstance(v, int) and not isinstance(v, bool)


def validate(reg: dict, where: str) -> dict:
    if reg.get("vtx3") != 1 or not _is_int(reg.get("vtx3")):
        raise SourceError(f'{where}: "vtx3" must be the integer 1')
    for k in KEYS:
        if k not in reg:
            raise SourceError(f"{where}: missing key {k!r}")
    name = reg["name"]
    if not isinstance(name, str) or len(name) > 12 or name != name.rstrip(" "):
        raise SourceError(f"{where}: name must be 0-12 characters without trailing spaces")
    if any(not (0x20 <= ord(c) <= 0x7E) for c in name):
        raise SourceError(f"{where}: name must be ASCII 0x20-0x7E")
    for k in DRAWBARS:
        v = reg[k]
        if not isinstance(v, list) or len(v) != 9 or not all(_is_int(x) and 0 <= x <= 8 for x in v):
            raise SourceError(f"{where}: {k!r} must be nine integers 0..8")
    for k, lo, hi in SCALARS:
        v = reg[k]
        if not _is_int(v) or not lo <= v <= hi:
            raise SourceError(f"{where}: {k!r} must be an integer {lo}..{hi}")
    return {k: reg[k] for k in KEYS}


def load_sources() -> list[dict]:
    bank = [dict(INIT) for _ in range(NUM_SLOTS)]
    seen: dict[int, Path] = {}
    for path in sorted(SOURCES.glob("*.json")):
        m = re.match(r"^(\d\d)-", path.name)
        if not m:
            raise SourceError(f"{path.name}: the file name must start with the slot number NN-")
        slot = int(m.group(1))
        if not 1 <= slot <= NUM_SLOTS:
            raise SourceError(f"{path.name}: slot {slot} is outside 1..{NUM_SLOTS}")
        if slot in seen:
            raise SourceError(f"{path.name}: slot {slot} is also defined by {seen[slot].name}")
        seen[slot] = path
        try:
            reg = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=_no_duplicates)
        except json.JSONDecodeError as e:
            raise SourceError(f"{path.name}: {e}") from e
        bank[slot - 1] = validate(reg, path.name)
    return bank


def _name(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def _registration(reg: dict, indent: str) -> str:
    m = indent + "  "
    lines = [indent + "{", f"{m}\"name\": {_name(reg['name'])},"]
    lines.append(f"{m}\"upper\": [{', '.join(str(x) for x in reg['upper'])}],")
    lines.append(f"{m}\"upper_sel\": {reg['upper_sel']},")
    lines.append(f"{m}\"lower\": [{', '.join(str(x) for x in reg['lower'])}],")
    lines.append(f"{m}\"lower_sel\": {reg['lower_sel']},")
    tail = [k for k, _, _ in SCALARS[2:]]
    for i, k in enumerate(tail):
        lines.append(f"{m}\"{k}\": {reg[k]}" + ("," if i + 1 < len(tail) else ""))
    lines.append(indent + "}")
    return "\n".join(lines)


def canonical_bank(bank: list[dict]) -> str:
    """The §4.5 canonical bank layout: LF line ends, final newline, 4 more spaces per registration."""
    parts = ["{", '  "vtx3": 1,', '  "registrations": [']
    regs = [_registration(r, "    ") for r in bank]
    parts.append(",\n".join(regs))
    parts += ["  ]", "}"]
    return "\n".join(parts) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="fail if the committed bank is out of date")
    args = ap.parse_args()
    try:
        text = canonical_bank(load_sources())
    except SourceError as e:
        print(f"make_default_bank: {e}", file=sys.stderr)
        return 2
    data = text.encode("ascii")
    if args.check:
        if not OUTPUT.exists() or OUTPUT.read_bytes() != data:
            print(f"make_default_bank: {OUTPUT.relative_to(ROOT)} is out of date; run tools/make_default_bank.py",
                  file=sys.stderr)
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date")
        return 0
    OUTPUT.write_bytes(data)
    print(f"wrote {OUTPUT.relative_to(ROOT)} ({len(data)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
