#!/usr/bin/env python3
"""docs/BETTER-LIFE.md is as the mods are, and no event hangs in the air: tools/mod_map.py --check, and that this check bites.

    python -I tests/mod_map_test.py [source folder]
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]


def run(root: Path) -> tuple[int, str]:
    r = subprocess.run([sys.executable, "-I", "-X", "utf8", str(root / "tools" / "mod_map.py"), "--check"], capture_output=True, encoding="utf-8")
    return r.returncode, r.stdout + r.stderr


def main() -> int:
    code, said = run(ROOT)
    wrong = [] if code == 0 else [said.strip()]
    with tempfile.TemporaryDirectory() as folder:           # a copy with one mistake at a time
        copy = Path(folder)
        for f in ("tools/mod_map.py", "tests/events_doc_test.py", "docs/BETTER-LIFE.md"):
            (copy / f).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / f, copy / f)
        shutil.copytree(ROOT / "mods-builtin" / "scripts", copy / "mods-builtin" / "scripts", ignore=lambda d, names: [n for n in names if Path(d, n).is_file() and not n.endswith((".lua", ".ini")) and n not in ("guide.txt", "state.txt")])
        life = copy / "mods-builtin" / "scripts" / "better-life"
        for file, more, must in ((life / "parts/weather/main.lua", '\nvh.emit("nobody_hears_this", {})\n', "nobody_hears_this: weather sends it and nobody hears it"),
                                 (life / "parts/weather/main.lua", '\nvh.on("nobody_sends_this", function() end)\n', "nobody_sends_this: weather hears it and nobody sends it"),
                                 (life / "parts/weather/main.lua", '\nvh.on("volunteered", function() end)\n', "volunteered: FOR_OTHERS names it, but weather hears it by now"),
                                 (life / "state.txt", "\nweather|experimental|The sky.\n", "out of date"), (life / "state.txt", "\nno-such-part|testing|All of it.\n", "there is no part no-such-part")):
            was = file.read_bytes()
            file.write_bytes(was + more.encode())
            code, said = run(copy)
            if code == 0 or must not in said: wrong.append(f"this mistake is not found: {more.strip()}\n{said.strip()[-600:]}")
            file.write_bytes(was)
    for line in wrong: print(line)
    print(f"mod_map_test: {'FAIL' if wrong else 'PASS'} ({ROOT})")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
