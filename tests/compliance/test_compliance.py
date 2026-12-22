#!/usr/bin/env python3
"""AC-L1.1, AC-L4.1 and AC-L5.1 (SPEC §13.4): the licence, LICENSES.md and branding checks.

    python3 tests/compliance/test_compliance.py -v                  # all three
    python3 tests/compliance/test_compliance.py -v AC_L1_1_Titles   # one criterion

ctest runs each class as one test named with its AC ID (tests/CMakeLists.txt). The environment variable
VTX3_BUILD_DIR (set by ctest when VTX3_BUILD_PLUGIN is ON) adds that build tree's plugin metadata to AC-L5.1.

The planted titles are assembled from fragments, like tools/check_licences.py, so this file passes the check
it tests. Python 3.10+, standard library only; needs git.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"

_GPL_WORDS = ("Gen" + "eral", "Pub" + "lic", "Lic" + "ense")
GPL = " ".join(("GNU",) + _GPL_WORDS)
AGPL = " ".join(("GNU", "Aff" + "ero") + _GPL_WORDS)
BARE = " ".join(_GPL_WORDS)
LGPL = " ".join(("GNU", "Les" + "ser") + _GPL_WORDS)
LGPL_V2 = " ".join(("GNU", "Lib" + "rary") + _GPL_WORDS)


def run(script: str, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(TOOLS / script), *args], capture_output=True, text=True,
                          encoding="utf-8", errors="replace")


def git(cwd: Path, *args: str) -> None:
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True)


def tracked_files() -> list[str]:
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-s", "-z"], check=True,
                         capture_output=True).stdout
    files = []
    for entry in out.split(b"\0"):
        if entry:
            meta, _, path = entry.partition(b"\t")
            if meta.split(b" ")[0] != b"160000":  # submodules
                files.append(path.decode("utf-8", errors="surrogateescape"))
    return files


def make_copy(extra: tuple[str, ...] = ()) -> Path:
    """A temporary copy of the repository: every tracked file (working-tree content), `git init` + `git add`.

    `extra` names untracked paths to copy as well (e.g. a submodule file), left untracked."""
    dest = Path(tempfile.mkdtemp(prefix="vtx3-compliance-"))
    for rel in tracked_files() + list(extra):
        src = ROOT / rel
        if src.is_file():
            (dest / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src, dest / rel)
    git(dest, "init", "-q")
    git(dest, "add", "-A", "--", ".", ":!third_party")
    return dest


def append(path: Path, text: str) -> str:
    """Appends text to a file and returns the old content."""
    old = path.read_text(encoding="utf-8")
    path.write_text(old + text, encoding="utf-8")
    return old


class AC_L1_1_Titles(unittest.TestCase):
    """AC-L1.1: the licence check passes on the repo; a GPL title planted in a copy makes it fail."""

    copy: Path

    @classmethod
    def setUpClass(cls) -> None:
        cls.copy = make_copy()

    @classmethod
    def tearDownClass(cls) -> None:
        shutil.rmtree(cls.copy, ignore_errors=True)

    def titles(self, root: Path) -> subprocess.CompletedProcess:
        return run("check_licences.py", "titles", "--root", str(root))

    def assert_planted(self, rel: str, text: str, fails: bool) -> None:
        path = self.copy / rel
        old = append(path, text)
        try:
            r = self.titles(self.copy)
            if fails:
                self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
                self.assertIn(rel, r.stderr)
            else:
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        finally:
            path.write_text(old, encoding="utf-8")

    def test_repo_passes(self) -> None:
        r = self.titles(ROOT)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_copy_passes_then_fails_with_planted_title(self) -> None:
        r = self.titles(self.copy)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assert_planted("core/organ/constants.h", f"\n// Licensed under the {GPL}, version 3.\n", True)
        r = self.titles(self.copy)
        self.assertEqual(r.returncode, 0, "the copy passes again once the title is removed")

    def test_title_variants(self) -> None:
        cases = {
            "AGPL": (f"\n// {AGPL}\n", True),
            "without GNU": (f"\n// {BARE}\n", True),
            "upper case": (f"\n// {GPL.upper()}\n", True),
            "British spelling": (f"\n// {GPL[:-2]}ce\n", True),
            "wrapped across comment lines": ("\n// GNU " + _GPL_WORDS[0] + "\n//   " + " ".join(_GPL_WORDS[1:])
                                             + "\n", True),
            "LGPL": (f"\n// {LGPL}\n", False),
            "LGPL v2 title": (f"\n// {LGPL_V2}\n", False),
            "SPDX identifiers": ("\n// SPDX: GPL-3.0-only, AGPL-3.0-or-later\n", False),
        }
        for name, (text, fails) in cases.items():
            with self.subTest(name):
                self.assert_planted("ui/src/main.ts", text, fails)

    def test_exclusions(self) -> None:
        for rel in ("docs/STATE.md", "SPEC.md", "KICKOFF.md"):
            with self.subTest(rel):
                self.assert_planted(rel, f"\n{GPL}\n", False)

    def test_only_tracked_files(self) -> None:
        planted = self.copy / "tools" / "planted.txt"
        planted.write_text(f"{AGPL}\n", encoding="utf-8")
        try:
            self.assertEqual(self.titles(self.copy).returncode, 0, "an untracked file is not checked")
            git(self.copy, "add", "tools/planted.txt")
            r = self.titles(self.copy)
            self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
            self.assertIn("AGPL", r.stderr)
        finally:
            git(self.copy, "rm", "-q", "--cached", "tools/planted.txt")
            planted.unlink()


class AC_L4_1_LicensesMd(unittest.TestCase):
    """AC-L4.1: docs/LICENSES.md lists every shipped component (and R-L2's licence rule holds)."""

    def test_every_shipped_component_listed(self) -> None:
        r = run("check_licences.py", "components")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_missing_row_fails(self) -> None:
        copy = make_copy(extra=("third_party/JUCE/JUCE.spdx.json",))
        try:
            # The copy has no node_modules: the npm production list comes from package-lock.json.
            r = run("check_licences.py", "components", "--root", str(copy))
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn("package-lock.json", r.stdout)
            md = copy / "docs" / "LICENSES.md"
            text = md.read_text(encoding="utf-8")
            for name in ("LunaSVG", "`svelte`", "Oswald", "`juce_gui_extra`", "`lightningcss`"):
                with self.subTest(name):
                    lines = [ln for ln in text.splitlines() if not ln.startswith(f"| {name} |")]
                    self.assertLess(len(lines), len(text.splitlines()), f"no row for {name}")
                    md.write_text("\n".join(lines) + "\n", encoding="utf-8")
                    r = run("check_licences.py", "components", "--root", str(copy))
                    self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
                    self.assertIn(name.strip("`"), r.stderr)
                    md.write_text(text, encoding="utf-8")
        finally:
            shutil.rmtree(copy, ignore_errors=True)


class AC_L5_1_Branding(unittest.TestCase):
    """AC-L5.1: no R-L5 word in ui/src, plugin/ or the built plugin metadata."""

    def test_sources_and_built_metadata(self) -> None:
        args = []
        build = os.environ.get("VTX3_BUILD_DIR")
        if build:
            args = ["--build-dir", build]
        r = run("check_branding.py", *args)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        if build:
            self.assertNotIn(" 0 built metadata files", r.stdout)

    def test_planted_word_fails(self) -> None:
        copy = make_copy()
        try:
            r = run("check_branding.py", "--root", str(copy))
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            for rel, word in (("ui/src/main.ts", "LESLIE"), ("plugin/src/Processor.h", "Cx-3")):
                with self.subTest(rel):
                    old = append(copy / rel, f"\n// {word}\n")
                    r = run("check_branding.py", "--root", str(copy))
                    self.assertEqual(r.returncode, 1, r.stdout + r.stderr)
                    self.assertIn(rel, r.stderr)
                    (copy / rel).write_text(old, encoding="utf-8")
        finally:
            shutil.rmtree(copy, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
