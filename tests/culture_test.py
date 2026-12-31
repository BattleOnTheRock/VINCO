"""What Cases and the new parts for the city share or promise, without the game.
    python -I tests/culture_test.py
Cases and Strange Leonida play the same kind of files with the same engine: story.lua and play.lua are the same in both."""
import pathlib
import sys

SCRIPTS = pathlib.Path(__file__).resolve().parent.parent / "mods-builtin" / "scripts"
PARTS = SCRIPTS / "better-life" / "parts"
faults = []


def check(what, ok):
    if not ok:
        faults.append(what)


for name in ("story.lua", "play.lua"):
    a, b = SCRIPTS / "cases" / name, SCRIPTS / "riddles" / name
    check(f"{name} is not the same in cases and riddles: copy cases/{name}", a.read_bytes() == b.read_bytes())

# No public text gives a riddle away: the guide and the switch name none of the places.
answers = set()
for file in SCRIPTS.glob("riddles/*tape*.txt"):
    for line in file.read_text(encoding="utf-8").splitlines():
        if line.startswith("place ") and ": map " in line:
            answers.add(line.split(": map ", 1)[1].strip())
check("nine places to find", len(answers) == 9)
for file in (SCRIPTS / "riddles" / "guide.txt", SCRIPTS / "riddles" / "howto.txt", SCRIPTS / "better-life" / "main.lua", SCRIPTS / "cases" / "howto.txt"):
    text = file.read_text(encoding="utf-8")
    for answer in answers:
        check(f"{file.name} names the answer of a riddle: {answer}", answer not in text)

print("PASS culture" if not faults else "\n".join("FAIL " + f for f in faults))
sys.exit(1 if faults else 0)
