#!/usr/bin/env python3
"""The mods of the finished package are the ones its VINCO.asi was built with: the program knows VINCO's own mods by their files
(menu/mod_grants.h), and the list of them is compiled in at its build (cmake/own_mods_list.cmake). A mod that was changed after the build,
or a program built for other mods (-DVINCO_OWN_MODS_FROM, a package for tests), would make the menu ask the player about a mod of ours.

    python -I tests/package_own_mods_test.py [source folder]

Reads the folder "package", so CTest leaves it out and tools/release_gate.py runs it after the install. Without a package it says SKIPPED,
which the gate takes as "did not run". The checks themselves are in tests/own_mods_test.py (--bin).
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent
BIN = ROOT / "package" / "bin"

if not (BIN / "VINCO" / "VINCO.asi").is_file():
    print(f"package_own_mods_test: SKIPPED, there is no package in {ROOT}")
    sys.exit(0)
r = subprocess.run([sys.executable, "-I", "-B", str(ROOT / "tests" / "own_mods_test.py"), str(ROOT), "--bin", str(BIN)], capture_output=True, text=True, errors="replace")
lines = [line for line in (r.stdout + r.stderr).splitlines() if line.startswith("FAIL")]
print("\n".join(lines[:20]))
print(f"package_own_mods_test: {'PASS' if r.returncode == 0 else 'FAIL'} ({(r.stdout.strip().splitlines() or ['no answer'])[-1]})")
sys.exit(1 if r.returncode else 0)
