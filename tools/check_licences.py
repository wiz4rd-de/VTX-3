#!/usr/bin/env python3
"""Licence checks of SPEC §7.8 (R-L1 to R-L4).

    tools/check_licences.py                   # both checks below
    tools/check_licences.py titles            # R-L3 / AC-L1.1
    tools/check_licences.py components        # R-L4 / AC-L4.1 and the R-L2 licence rule
    tools/check_licences.py npm-table         # print the docs/LICENSES.md rows of the npm packages
    --root DIR                                # repository to check (default: this script's repository)

titles      Fails if a git-tracked first-party file contains the full title of the GNU GPL or of the GNU
            AGPL. Excluded: submodules, docs/, SPEC.md and KICKOFF.md. The titles are assembled from
            fragments below, so this file does not contain them. What counts as a title (DECISIONS.md, "CI,
            licences, benchmarks"): the three title words (general, public, then licence or license) in any
            case, separated by any run of whitespace or comment characters (a title wrapped across comment
            lines still matches), unless the word before them is "lesser" or "library": those are the
            LGPL's titles, which R-L3 does not name. "GNU" in front is optional, so the bare and the "GNU"
            forms match, and "affero" / "GNU affero" in front is reported as the AGPL. Abbreviations and
            SPDX identifiers (GPL-3.0-only, AGPL-3.0) are not titles.

components  Derives the shipped components and checks that docs/LICENSES.md lists each one, with its version
            and licence, in its "Shipped components" section:
              - the JUCE modules the plugin links (plugin/CMakeLists.txt, closed over the module
                dependencies of JUCE's JUCE.spdx.json, see below) and the third-party code those modules
                contain, minus what this configuration does not compile (NOT_COMPILED below);
              - the Windows WebView2 SDK (its pinned version in plugin/CMakeLists.txt);
              - the Emscripten runtime linked into the web build (the emcc pin of web/build.sh);
              - the npm production dependencies (`npm ls --omit=dev --all --json --long`; without an
                installed node_modules, package-lock.json);
              - the fonts declared in ui/src/fonts/fonts.css.
            It also applies R-L2's licence rule to every package in package-lock.json (all platforms):
            production packages need MIT, BSD, ISC, zlib, Apache-2.0, BSL-1.0 or OFL; build and test
            packages may also be MPL-2.0. Every build/test package must be listed in the "Build and test
            tools" section. Nothing shipped may be under a GPL-family licence (R-L1).

JUCE.spdx.json is read from the JUCE checkout in the dependency cache (.cache/deps, or TEMPLATE_DEPS_CACHE_DIR)
at the version that the pinned AudioPluginsCore release names. A plugin configure or `tools/fetch_core.sh --juce`
puts it there.

Python 3.10+, standard library only. Exit status: 0 pass, 1 a check failed, 2 setup error (no git, no JUCE
checkout, unreadable inputs).
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

DEFAULT_ROOT = Path(__file__).resolve().parent.parent

# ---------------------------------------------------------------------------------------------------------
# R-L3: the titles, from fragments.
_W_GENERAL = "gen" + "eral"
_W_PUBLIC = "pub" + "lic"
_W_LICENCE = "licen" + "[cs]e"
_W_AFFERO = "aff" + "ero"
_LGPL_WORDS = ("les" + "ser", "lib" + "rary")
# Between the words: whitespace and the characters that start or continue a comment line.
_SEP = r"[\s/*#;!'\"<>()\[\]{}=+|-]+"
_TITLE_RE = re.compile(r"\b" + _W_GENERAL + _SEP + _W_PUBLIC + _SEP + _W_LICENCE + r"\b", re.IGNORECASE)
_PREV_WORD_RE = re.compile(r"([A-Za-z]+)" + _SEP + r"$")

EXCLUDED_FILES = {"SPEC.md", "KICKOFF.md"}
EXCLUDED_DIRS = ("docs/",)


class SetupError(Exception):
    """An input the check needs is missing (exit status 2)."""


def git_files(root: Path) -> list[str]:
    """Git-tracked regular files (index entries), without submodules (gitlinks, mode 160000)."""
    if shutil.which("git") is None:
        raise SetupError("git not found")
    try:
        out = subprocess.run(["git", "-C", str(root), "ls-files", "-s", "-z"], check=True,
                             capture_output=True).stdout
    except subprocess.CalledProcessError as e:
        raise SetupError(f"git ls-files failed in {root}: {e.stderr.decode(errors='replace').strip()}") from e
    files = []
    for entry in out.split(b"\0"):
        if not entry:
            continue
        meta, _, path = entry.partition(b"\t")
        if meta.split(b" ")[0] == b"160000":
            continue
        files.append(path.decode("utf-8", errors="surrogateescape"))
    return files


def is_first_party(path: str) -> bool:
    return path not in EXCLUDED_FILES and not path.startswith(EXCLUDED_DIRS)


def find_titles(text: str) -> list[tuple[int, str, str]]:
    """(line, kind, matched text) for every GPL / AGPL title in text."""
    hits = []
    for m in _TITLE_RE.finditer(text):
        prev = _PREV_WORD_RE.search(text[max(0, m.start() - 80):m.start()])
        word = prev.group(1).lower() if prev else ""
        if word in _LGPL_WORDS:
            continue
        kind = "AGPL" if word == _W_AFFERO else "GPL"
        line = text.count("\n", 0, m.start()) + 1
        hits.append((line, kind, " ".join(m.group(0).split())))
    return hits


def check_titles(root: Path) -> list[str]:
    problems = []
    checked = 0
    for rel in git_files(root):
        if not is_first_party(rel):
            continue
        path = root / rel
        if not path.is_file():
            continue  # deleted in the working tree
        checked += 1
        text = path.read_bytes().decode("utf-8", errors="replace")
        for line, kind, title in find_titles(text):
            problems.append(f"{rel}:{line}: the {kind}'s title ('{title}')")
    if checked == 0:
        raise SetupError(f"no git-tracked first-party files under {root}")
    print(f"R-L3 licence titles: {checked} first-party files checked")
    return problems


# ---------------------------------------------------------------------------------------------------------
# R-L2 / R-L4: shipped components and docs/LICENSES.md.
ALLOWED_SHIPPED = {"MIT", "MIT-0", "BSD-2-Clause", "BSD-3-Clause", "0BSD", "ISC", "Zlib", "Apache-2.0",
                   "BSL-1.0", "OFL-1.1"}
ALLOWED_TOOLS = ALLOWED_SHIPPED | {"MPL-2.0"}

# Third-party code that JUCE.spdx.json lists inside a linked module but that this configuration does not
# compile: (reason, pattern in plugin/CMakeLists.txt that would compile it). A match makes it shipped.
NOT_COMPILED = {
    "ASIO SDK": ("JUCE_ASIO is 0 (JUCE's default; Windows ASIO support is not enabled)", r"JUCE_ASIO\s*=\s*1"),
    "AAX SDK": ("AAX is not in FORMATS", r"FORMATS[^\n)]*\bAAX\b"),
    "Oboe": ("Android only", r"\bANDROID\b"),
    "LV2": ("no LV2 format, LV2 hosting off", r"JUCE_PLUGINHOST_LV2\s*=\s*1|FORMATS[^\n)]*\bLV2\b"),
    "lilv": ("no LV2 format, LV2 hosting off", r"JUCE_PLUGINHOST_LV2\s*=\s*1|FORMATS[^\n)]*\bLV2\b"),
    "serd": ("no LV2 format, LV2 hosting off", r"JUCE_PLUGINHOST_LV2\s*=\s*1|FORMATS[^\n)]*\bLV2\b"),
    "sord": ("no LV2 format, LV2 hosting off", r"JUCE_PLUGINHOST_LV2\s*=\s*1|FORMATS[^\n)]*\bLV2\b"),
    "sratom": ("no LV2 format, LV2 hosting off", r"JUCE_PLUGINHOST_LV2\s*=\s*1|FORMATS[^\n)]*\bLV2\b"),
}
# juce_add_plugin links the format wrappers' module in addition to the modules named in plugin/CMakeLists.txt.
IMPLICIT_JUCE_MODULES = ("juce_audio_plugin_client",)
JUCE_OWN_LICENCE = "LicenseRef-JUCE-Commercial"
STARTER = "Starter"


@dataclass(frozen=True)
class Component:
    name: str
    version: str  # "" when the source has none
    licence: str  # the text the LICENSES.md row must contain
    origin: str


def read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8")
    except OSError as e:
        raise SetupError(f"cannot read {path}: {e}") from e


def cmake_set(path: Path, name: str) -> str:
    """The value of `set(NAME "value")` in a CMake file."""
    m = re.search(rf'^set\({name}\s+"([^"]+)"\)', read_text(path), re.MULTILINE)
    if not m:
        raise SetupError(f"{name} not found in {path}")
    return m.group(1)


def juce_spdx_path(root: Path) -> Path:
    """JUCE.spdx.json of the JUCE version that the pinned AudioPluginsCore release names."""
    hint = "run `tools/fetch_core.sh --juce`"
    deps = Path(os.environ.get("TEMPLATE_DEPS_CACHE_DIR") or root / ".cache" / "deps")
    core = os.environ.get("TEMPLATE_CORE_SOURCE_DIR")
    core_dir = Path(core) if core else (
        deps / f"AudioPluginsCore-{cmake_set(root / 'cmake' / 'Versions.cmake', 'TEMPLATE_CORE_VERSION')}")
    versions = core_dir / "cmake" / "CoreVersions.cmake"
    if not versions.is_file():
        raise SetupError(f"{versions} missing: {hint}")
    juce = f"JUCE-{cmake_set(versions, 'TEMPLATE_JUCE_VERSION')}"
    # The cache adds "-patched-<hash>" to the name when the core patches JUCE.
    for d in [deps / juce, *sorted(deps.glob(f"{juce}-patched-*"))]:
        if (d / "JUCE.spdx.json").is_file():
            return d / "JUCE.spdx.json"
    raise SetupError(f"{deps / juce / 'JUCE.spdx.json'} missing: {hint}")


def juce_components(root: Path) -> list[Component]:
    spdx_path = juce_spdx_path(root)
    spdx = json.loads(read_text(spdx_path))
    cmake = read_text(root / "plugin" / "CMakeLists.txt")
    packages = {p["SPDXID"]: p for p in spdx["packages"]}
    by_name = {p["name"]: p for p in spdx["packages"]}
    depends: dict[str, set[str]] = {}
    contains: dict[str, set[str]] = {}
    for r in spdx.get("relationships", []):
        kind, a, b = r["relationshipType"], r["spdxElementId"], r["relatedSpdxElement"]
        if kind == "DEPENDS_ON":
            depends.setdefault(a, set()).add(b)
        elif kind == "CONTAINS":
            contains.setdefault(a, set()).add(b)
    module_ids = {packages[i]["SPDXID"] for i in contains.get("SPDXRef-JUCE", set())
                  if packages[i]["name"].startswith("juce_")}

    named = set(re.findall(r"\bjuce::(juce_\w+)", cmake)) | set(IMPLICIT_JUCE_MODULES)
    pending = [by_name[n]["SPDXID"] for n in sorted(named) if n in by_name and by_name[n]["SPDXID"] in module_ids]
    if not pending:
        raise SetupError("no JUCE modules found in plugin/CMakeLists.txt")
    linked: set[str] = set()
    while pending:
        m = pending.pop()
        if m in linked:
            continue
        linked.add(m)
        pending.extend(d for d in depends.get(m, ()) if d in module_ids)

    out = []
    for m in sorted(linked, key=lambda i: packages[i]["name"]):
        p = packages[m]
        out.append(Component(p["name"], p["versionInfo"], STARTER, "JUCE module linked by the plugin"))
        for t in sorted(contains.get(m, ()), key=lambda i: packages[i]["name"]):
            tp = packages[t]
            skip = NOT_COMPILED.get(tp["name"])
            if skip and not re.search(skip[1], cmake):
                continue
            lic = tp.get("licenseConcluded") or tp.get("licenseDeclared") or "NOASSERTION"
            version = "" if tp.get("versionInfo") in (None, "NOASSERTION") else tp["versionInfo"]
            out.append(Component(tp["name"], version, STARTER if JUCE_OWN_LICENCE in lic else lic,
                                 f"third-party code in {p['name']}"))
    return out


def webview2_component(root: Path) -> Component:
    cmake = read_text(root / "plugin" / "CMakeLists.txt")
    m = re.search(r'set\(VTX3_WEBVIEW2_VERSION\s+"([^"]+)"\)', cmake)
    if not m:
        raise SetupError("VTX3_WEBVIEW2_VERSION not found in plugin/CMakeLists.txt")
    return Component("Microsoft.Web.WebView2", m.group(1), "BSD-3-Clause", "Windows WebView2 SDK (static loader)")


def emscripten_component(root: Path) -> Component:
    m = re.search(r'^EMCC_PIN="([^"]+)"', read_text(root / "web" / "build.sh"), re.MULTILINE)
    if not m:
        raise SetupError("EMCC_PIN not found in web/build.sh")
    return Component("Emscripten runtime", m.group(1), "MIT", "linked into the web build (vtx3-core.js/.wasm)")


def lockfile_packages(root: Path) -> dict[str, dict]:
    """package-lock.json entries by install path (node_modules/...)."""
    lock = json.loads(read_text(root / "package-lock.json"))
    if lock.get("lockfileVersion", 0) < 2:
        raise SetupError("package-lock.json must be lockfile version 2 or 3")
    return {k: v for k, v in lock["packages"].items() if k}


def lock_name(path: str, entry: dict) -> str:
    return entry.get("name") or path.rsplit("node_modules/", 1)[-1]


def npm_production(root: Path) -> tuple[list[Component], str]:
    npm = shutil.which("npm")
    if npm and (root / "node_modules").is_dir():
        r = subprocess.run([npm, "ls", "--omit=dev", "--all", "--json", "--long"], cwd=root,
                           capture_output=True, text=True, encoding="utf-8")
        if r.returncode != 0:
            raise SetupError(f"npm ls failed (run npm ci): {r.stderr.strip()[:500]}")
        found: dict[tuple[str, str], Component] = {}

        def walk(deps: dict) -> None:
            for name, info in (deps or {}).items():
                if "version" not in info:
                    continue
                key = (name, info["version"])
                if key not in found:
                    found[key] = Component(name, info["version"], info.get("license") or "", "npm production")
                walk(info.get("dependencies", {}))

        walk(json.loads(r.stdout).get("dependencies", {}))
        return sorted(found.values(), key=lambda c: c.name), "npm ls --omit=dev --all"
    comps = {(lock_name(p, e), e.get("version", "")): Component(lock_name(p, e), e.get("version", ""),
                                                               e.get("license") or "", "npm production")
             for p, e in lockfile_packages(root).items() if not e.get("dev")}
    return sorted(comps.values(), key=lambda c: c.name), "package-lock.json (no node_modules)"


def font_components(root: Path) -> list[Component]:
    css = read_text(root / "ui" / "src" / "fonts" / "fonts.css")
    families = sorted(set(re.findall(r"font-family:\s*['\"]([^'\"]+)['\"]", css)))
    if not families:
        raise SetupError("no @font-face font-family in ui/src/fonts/fonts.css")
    return [Component(f, "", "OFL-1.1", "bundled font (woff2)") for f in families]


def licence_ids(expr: str) -> list[list[str]]:
    """An SPDX expression as alternatives of conjunctions: 'A OR (B AND C)' -> [[A], [B, C]]."""
    expr = expr.strip().strip("()")
    return [[t.strip().strip("()") for t in re.split(r"\s+AND\s+", alt)] for alt in re.split(r"\s+OR\s+", expr)]


def licence_allowed(expr: str, allowed: set[str]) -> bool:
    return bool(expr) and any(all(t in allowed for t in alt) for alt in licence_ids(expr))


def gpl_family(expr: str) -> bool:
    return any(all(re.search(r"\b(A|L)?GPL", t) for t in alt) for alt in licence_ids(expr))


def licences_md_sections(root: Path) -> dict[str, list[list[str]]]:
    """Table rows (lists of cells) of docs/LICENSES.md, by kind: 'shipped' or 'tools'."""
    sections: dict[str, list[list[str]]] = {"shipped": [], "tools": []}
    path = root / "docs" / "LICENSES.md"
    if not path.is_file():
        return sections
    current = None
    for line in read_text(path).splitlines():
        if line.startswith("## "):
            title = line[3:].lower()
            if "build and test" in title:
                current = "tools"
            elif "shipped" in title and "not shipped" not in title:
                current = "shipped"
            else:
                current = None
            continue
        if current and line.startswith("|") and not re.match(r"^\|[\s:|-]+\|$", line):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            sections[current].append(cells)
    return sections


def cell_name(cell: str) -> str:
    return re.sub(r"[`*]", "", cell).strip().lower()


def listed(rows: list[list[str]], c: Component) -> bool:
    for cells in rows:
        if not cells or cell_name(cells[0]) != c.name.lower():
            continue
        row = " | ".join(cells)
        if c.version and c.version not in row:
            continue
        if c.licence and c.licence.lower() not in row.lower():
            continue
        return True
    return False


def check_components(root: Path) -> list[str]:
    problems: list[str] = []
    sections = licences_md_sections(root)
    if not sections["shipped"] or not sections["tools"]:
        problems.append("docs/LICENSES.md is missing or lacks a 'Shipped components' and a 'Build and test "
                        "tools' section with tables")
        return problems

    npm_prod, npm_source = npm_production(root)
    shipped = (juce_components(root) + [webview2_component(root), emscripten_component(root)] + npm_prod
               + font_components(root))
    for c in shipped:
        if not listed(sections["shipped"], c):
            want = ", ".join(x for x in (c.version, c.licence) if x)
            problems.append(f"docs/LICENSES.md, shipped components: no row for {c.name} ({want}; {c.origin})")
        if c.licence != STARTER and gpl_family(c.licence):
            problems.append(f"R-L1: shipped {c.name} is under {c.licence}")

    # R-L2 over the whole npm tree (every platform's optional packages included).
    lock = lockfile_packages(root)
    prod_in_lock = {(lock_name(p, e), e.get("version")) for p, e in lock.items() if not e.get("dev")}
    for c in npm_prod:
        if (c.name, c.version) not in prod_in_lock:
            problems.append(f"{npm_source}: {c.name}@{c.version} is not a production package in package-lock.json")
    tools = 0
    for path, e in sorted(lock.items()):
        name, version, lic = lock_name(path, e), e.get("version", ""), e.get("license") or ""
        dev = bool(e.get("dev"))
        if not licence_allowed(lic, ALLOWED_TOOLS if dev else ALLOWED_SHIPPED):
            what = "build/test" if dev else "production"
            problems.append(f"R-L2: {what} npm package {name}@{version} has licence '{lic or 'none'}'")
        if dev:
            tools += 1
            if not listed(sections["tools"], Component(name, version, lic, "npm build/test")):
                problems.append(f"docs/LICENSES.md, build and test tools: no row for {name} ({version}, {lic})")
    print(f"R-L4 components: {len(shipped)} shipped (npm from {npm_source}), {tools} npm build/test packages")
    return problems


def npm_table(root: Path) -> None:
    for path, e in sorted(lockfile_packages(root).items(), key=lambda kv: lock_name(*kv)):
        if e.get("dev"):
            extra = "optional, platform-specific" if e.get("optional") else ""
            print(f"| `{lock_name(path, e)}` | {e.get('version', '')} | {e.get('license', '')} | {extra} |")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="VTX-3 licence checks (SPEC R-L1 to R-L4)")
    ap.add_argument("check", nargs="?", default="all", choices=("all", "titles", "components", "npm-table"))
    ap.add_argument("--root", type=Path, default=DEFAULT_ROOT, help="repository root (default: %(default)s)")
    args = ap.parse_args(argv)
    root = args.root.resolve()
    try:
        if args.check == "npm-table":
            npm_table(root)
            return 0
        problems = []
        if args.check in ("all", "titles"):
            problems += check_titles(root)
        if args.check in ("all", "components"):
            problems += check_components(root)
    except SetupError as e:
        print(f"check_licences: {e}", file=sys.stderr)
        return 2
    for p in problems:
        print(f"FAIL {p}", file=sys.stderr)
    if problems:
        print(f"check_licences: {len(problems)} problem(s)", file=sys.stderr)
        return 1
    print("check_licences: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
