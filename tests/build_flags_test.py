"""The flags that a crash would be the first sign of. Run: python -I tests/build_flags_test.py

/GT: a script is a fiber, and a fiber goes on on whatever thread the next tick runs on. Without it the compiler may keep the address of a
thread_local of the old thread. /EHa: a fault of a native can be caught where the code catches it.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
RUNS_IN_FIBERS = ("vinco_lua", "VINCO", "VINCOHook")
FLAGS = ("/GT", "/EHa")


def missing(text):
    """[target: flag] that CMakeLists.txt does not set."""
    text = re.sub(r"#[^\n]*", "", text)
    out = []
    for target in RUNS_IN_FIBERS:
        given = " ".join(re.findall(rf"target_compile_options\(\s*{target}\s([^)]*)\)", text))
        words = re.split(r"[\s;:>]+", given)
        out += [f"{target}: {f}" for f in FLAGS if f not in words]
    return out


real = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
failed = [f"CMakeLists.txt does not build {m}" for m in missing(real)]
if missing("target_compile_options(vinco_lua PRIVATE /EHa)  # /GT\ntarget_compile_options(VINCO PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHa /GT>)"
           "\ntarget_compile_options(VINCOHook PRIVATE /GTx /EHa)") != ["vinco_lua: /GT", "VINCOHook: /GT"]:
    failed.append("this test does not find a flag that is missing")
for f in failed:
    print("build_flags_test: FAIL " + f)
print(f"build_flags_test: {'FAIL' if failed else 'PASS'}")
sys.exit(1 if failed else 0)
