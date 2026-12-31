#!/usr/bin/env python3
"""docs/first-mod.md: somebody who follows the steps has a mod that runs. The pieces of the page are put together as it says, the test of
step 7 runs, and the manifest is the one of step 1. tests/author_files_test.py calls it.

    python -I tests/first_mod_steps.py <modtest.exe> <work folder>
"""
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
modtest, work = sys.argv[1], pathlib.Path(sys.argv[2]).resolve() / "first-mod"
steps = re.split(r"^## (\d)\. .*$", (ROOT / "docs/first-mod.md").read_text(encoding="utf-8"), flags=re.M)
code = {int(steps[i]): re.findall(r"```(\w+)\n(.*?)```", steps[i + 1], re.S) for i in range(1, len(steps), 2)}
lua = {n: [text for kind, text in blocks if kind == "lua"] for n, blocks in code.items()}

ask = lua[2][0]
stub = 'local function start() vh.notify("Off you go") end\n'
assert stub in ask, "step 2 has its first start()"
variable, asking = ask.split(stub)
row = 'page:action("Ask the baker for work", ask)\n'
assert row.strip() in steps[steps.index("2") + 1], "step 2 names the row"
main = "\n".join([lua[5][0], variable, lua[3][0], asking, 'local page = vh.page("Bread run")\n' + row, lua[4][0], lua[6][0]])
first = {"main.lua": lua[1][0], "manifest.ini": code[1][0][1], "test.lua": 'T.case("the row", function() T.mark() T.press("Ask the baker") T.ok("it says something", T.told("thinks"), T.notices()) end)\n'}
last = {"main.lua": main, "manifest.ini": code[1][0][1], "test.lua": lua[7][0]}
shutil.rmtree(work, ignore_errors=True)
bad = 0
for name, files in {"step-1": first, "bread-run": last}.items():
    folder = work / name / "mods" / "bread-run"
    folder.mkdir(parents=True)
    for file, text in files.items():
        (folder / file).write_text(text, encoding="utf-8")
    done = subprocess.run([modtest, str(work / name / "mods"), str(work / name / "run"), "bread-run", "-v"], capture_output=True, encoding="utf-8", errors="replace")
    bad += done.returncode != 0
    print(f"{'FAIL' if done.returncode else 'pass'}  {name}" + ("\n" + done.stdout[-1500:] if done.returncode else ""))
print(f"first_mod_steps: {'FAIL' if bad else 'PASS'}")
sys.exit(1 if bad else 0)
