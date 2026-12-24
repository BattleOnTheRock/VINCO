#!/usr/bin/env python3
"""Runs the built-in mods through played situations in a stand-in host (tests/modsim).

    python tests/mod_sim_test.py --lua path/to/lua.exe

Needs a plain Lua 5.4 interpreter, e.g. built from the Lua sources the CMake build fetched (_deps/lua-src/src, every
.c file but luac.c). Without --lua the test is skipped, as mod_lint_test.py is without --luac.
"""
import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--lua", help="a Lua 5.4 interpreter")
    args = ap.parse_args()
    if not args.lua:
        print("mod_sim_test: SKIPPED (no --lua given)")
        return 0
    src = (ROOT / "menu" / "luanatives.h").read_text(encoding="utf-8", errors="replace")
    rows = re.findall(r'\{"([A-Za-z0-9_:]+)",\s*0x[0-9A-Fa-f]+ull,\s*"([A-Za-z]*)"\}', src)
    if len(rows) < 1000:
        print(f"mod_sim_test: FAIL (only {len(rows)} natives read from menu/luanatives.h)")
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        sig = pathlib.Path(tmp) / "natives_sig.lua"
        sig.write_text("return {\n" + "\n".join(f'["{n}"]="{s}",' for n, s in rows) + "\n}\n", encoding="utf-8")
        sim = ROOT / "tests" / "modsim"
        run = subprocess.run([args.lua, str(sim / "scenarios.lua"), ROOT.as_posix(), sim.as_posix(), sig.as_posix()],
                             capture_output=True, text=True, encoding="utf-8", errors="replace", cwd=ROOT)
    out = run.stdout + run.stderr
    passed = out.count("\nPASS ") + (1 if out.startswith("PASS ") else 0)
    if run.returncode != 0 or "ALL PASS" not in out:
        print(out)
        print("mod_sim_test: FAIL")
        return 1
    print(f"mod_sim_test: PASS ({passed} scenarios, {len(rows)} native signatures)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
