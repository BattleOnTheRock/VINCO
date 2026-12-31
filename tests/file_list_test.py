#!/usr/bin/env python3
"""The signed list of all files in a release (tools/file_check.py, tools/make_release.py, tools/release_gate.py), which the menu compares the
player's files with (menu/files_check.h; that side: tests/filechecktest.cpp). On a made-up package below the temp folder, with a key that is
made here, at run time: the project's own key is never needed for a test, and never in one.

    python -I tests/file_list_test.py [source folder]
"""
import hashlib
import importlib.util
import pathlib
import re
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import file_check  # noqa: E402
import make_release  # noqa: E402
import mods_pack  # noqa: E402
import sign_mods  # noqa: E402

done, bad = 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, str(note)[:600])


def refused(call):
    try:
        call()
    except mods_pack.Refused as e:
        return str(e)
    return ""


def load(name):
    spec = importlib.util.spec_from_file_location(pathlib.Path(name).stem, ROOT / name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def same_rules_on_both_sides():
    view, head = (ROOT / "menu/files_check_view.h").read_text(encoding="utf-8"), (ROOT / "menu/files_check.h").read_text(encoding="utf-8")
    words = lambda text, name: set(re.findall(r'"([^"]+)"', re.search(re.escape(name) + r"\[\] = \{(.*?)\};", text, re.S)[1]))
    check("the player's folders: the menu and the tool have the same", words(view, "kPlayersFolders") == set(file_check.PLAYERS_FOLDERS), words(view, "kPlayersFolders") ^ set(file_check.PLAYERS_FOLDERS))
    packer = re.match(r"VINCO/\(\(([^)]*)\)/", make_release.PLAYERS.pattern)
    check("... and the packer, too", packer and {f.lower() for f in packer[1].split("|")} == set(file_check.PLAYERS_FOLDERS), packer and packer[1])
    check("the lists that are not in the list", words(head, "kLists") == {n.lower() for n in file_check.LISTS})
    check("the names of the two files", f'"{file_check.LIST_NAME}"' in head and f'"{file_check.SIGN_NAME}"' in head)


def the_list():
    files = {"VINCOHook.dll": b"hook", "VINCO/VINCO.asi": b"menu", "VINCO/thumbs/a b.webp": b"p", "scripts/taxi/main.lua": b"x\r\n", "VINCO/VINCO-MODS.txt": b"m", "VINCO/VINCO-FILES.txt": b"f"}
    text = file_check.list_text("1.1.0-beta.1", "1.1.0.0", files)
    said = file_check.read_list(text)
    check("the list reads back, without the lists themselves", said and said[0] == "1.1.0" and said[1] == "1.1.0.0" and sorted(said[2]) == ["VINCO/VINCO.asi", "VINCO/thumbs/a b.webp", "VINCOHook.dll", "scripts/taxi/main.lua"], text)
    check("the sum is of the bytes as they are, with the size", said and said[2]["scripts/taxi/main.lua"] == (hashlib.sha256(b"x\r\n").hexdigest(), 3))
    for name in ("VINCO/../x", "other.asi", "VINCO/logs/a.log", "scripts/loose.lua", "VINCO/a.", "VINCO/a:b"):
        check(f"a name the menu would not read stops the list: {name}", name in refused(lambda: file_check.list_text("1.1.0", "1.1.0.0", {**files, name: b""})))
    check("two names that are one for Windows", refused(lambda: file_check.list_text("1.1.0", "1.1.0.0", {**files, "VINCO/vinco.ASI": b""})))
    check("no version", refused(lambda: file_check.list_text("1.1", "1.1.0.0", files)) and refused(lambda: file_check.list_text("1.1.0", "x", files)))
    check("a list that is cut off is none", all(file_check.read_list(text[:n]) is None for n in range(0, len(text), 11)))
    whole = {**files, "VINCO/VINCO-CHECK.txt": text.encode()}
    check("no key anywhere: a list without a signature fits", file_check.problems(whole, None) == [], file_check.problems(whole, None))
    check("another version than the release", file_check.problems(whole, None, "1.2.0") != [])


def the_release(work):
    helper = load("tests/mods_only_test.py")
    key, other = work / "test.key", work / "other.key"
    public = sign_mods.new_key(key)
    sign_mods.new_key(other)
    repo = helper.tiny_repo(work, sign_mods.header_line(public))
    out = work / "out"
    code, said = helper.make(repo, out, "--mods-key", str(key))
    check("make_release with the key", code == 0, said)
    if code:
        return
    pack = out / "VINCO-1.1.0-win64.zip"
    with zipfile.ZipFile(pack) as z:
        files = {n[len("mods/"):]: z.read(n) for n in z.namelist() if n.startswith("mods/")}
    listing = files["VINCO/VINCO-CHECK.txt"].decode()
    names = file_check.read_list(listing)
    check("the list names every file of the zip, the picture pages too", names and set(names[2]) == set(files) - file_check.LISTS and "VINCO/thumbs/vehicle_0.webp" in names[2], listing[:400])
    check("... and is signed with the same key as the list of the mods", sign_mods.verify(public, listing.encode(), bytes.fromhex(files["VINCO/VINCO-CHECK.sig"].decode().strip())))
    installers = files["VINCO/VINCO-FILES.txt"].decode()
    check("the installer's list names both, so they are brought along", all(f"{hashlib.sha256(files[f'VINCO/{n}']).hexdigest()}  VINCO/{n}" in installers for n in (file_check.LIST_NAME, file_check.SIGN_NAME)))
    sums = (out / "SHA256SUMS.txt").read_text(encoding="utf-8")
    check("SHA256SUMS.txt names them", "mods/VINCO/VINCO-CHECK.txt" in sums and "mods/VINCO/VINCO-CHECK.sig" in sums)
    with zipfile.ZipFile(out / "VINCO-1.1.0-mods-only.zip") as z:
        check("the archive with the mods alone has no such list", not [n for n in z.namelist() if "VINCO-CHECK" in n])
    check("the finished zip fits", file_check.problems_of_zip(pack, repo, "1.1.0") == [])

    fault = lambda change: file_check.problems({k: v for k, v in {**files, **change}.items() if v is not None}, public, "1.1.0")
    check("a file that was exchanged after the list", any("VINCO.asi is not the file" in p for p in fault({"VINCO/VINCO.asi": b"other"})))
    check("a file more, a file less", fault({"VINCO/more.txt": b""}) and fault({"VINCO/lang/de.txt": None}))
    check("no list, a damaged one", fault({"VINCO/VINCO-CHECK.txt": None}) and fault({"VINCO/VINCO-CHECK.txt": listing[:-9].encode()}))
    check("no signature while the program has a key", any("no signature" in p for p in fault({"VINCO/VINCO-CHECK.sig": None})))
    check("a signature of another key", any("not of the key" in p for p in fault({"VINCO/VINCO-CHECK.sig": (sign_mods.sign(other, listing.encode()).hex() + "\n").encode()})))

    gate = load("tools/release_gate.py")
    check("the gate: the finished zip fits, and so do the names of the package", gate.check_file_list(repo, pack, "1.1.0") == [], gate.check_file_list(repo, pack, "1.1.0"))
    wrong = work / "wrong.zip"
    with zipfile.ZipFile(wrong, "w") as z:
        for n, d in files.items():
            z.writestr("mods/" + n, d + b" " if n == "VINCOHook.dll" else d)
    check("the gate refuses a zip whose list does not fit", any("VINCOHook.dll" in p for p in gate.check_file_list(repo, wrong, "1.1.0")))
    check("the gate refuses a zip that is not there", gate.check_file_list(repo, work / "none.zip", None) != [])
    helper.put(repo / "package/bin/VINCO/odd;name .txt", "x")
    helper.put(repo / "package/bin/VINCO/a/b/c/d/e/f/g/h/i/j/k/l/m.txt", "x")
    check("the gate names a file the menu could not read out of the list", any("m.txt" in p for p in gate.check_file_list(repo, None, None)))
    code, said = helper.make(repo, work / "out-odd", "--mods-key", str(key))
    check("... and make_release makes no release with it", code != 0 and "reads no such name" in said, said)


def main():
    if sys.platform != "win32":
        print("file_list_test: SKIPPED, signing needs Windows")
        return 0
    same_rules_on_both_sides()
    the_list()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        the_release(pathlib.Path(tmp))
    print(f"file_list_test: {'FAIL' if bad else 'PASS'} ({done} checks)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
