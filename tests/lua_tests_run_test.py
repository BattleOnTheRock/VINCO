#!/usr/bin/env python3
"""Every tests/*_test.lua is run by the build: a vinco_lua_test(<name> ...) stands in tests/cmake.

    python -I tests/lua_tests_run_test.py
"""
import re
import sys
from pathlib import Path

tests = Path(__file__).resolve().parent
run = {name for f in (tests / "cmake").glob("*.cmake") for name in re.findall(r"^\s*vinco_lua_test\((\w+)", f.read_text(encoding="utf-8"), re.M)}
there = {f.stem for f in tests.glob("*_test.lua")}
for name in sorted(there - run):
    print(f"tests/{name}.lua is run by nobody: add vinco_lua_test({name} ...) to a file in tests/cmake")
for name in sorted(run - there):
    print(f"vinco_lua_test({name}) names a test that is not there")
print(f"lua_tests_run_test: {'PASS' if there == run and there else 'FAIL'} ({len(there)} tests)")
sys.exit(there != run or not there)
