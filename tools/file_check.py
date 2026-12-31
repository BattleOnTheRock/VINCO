#!/usr/bin/env python3
"""The list of all files of a release, which the menu compares with what lies on the disk (menu/files_check.h reads the form written here:
change the two together).

tools/make_release.py writes it into the package, signed with the key of --mods-key, and reads the finished zip back with problems_of_zip:
a release whose list does not fit its files is not made.
  mods/VINCO/VINCO-CHECK.txt   VINCO-CHECK 1 / version / mods / files <n> / file <SHA-256> <size> <path>, every line with LF
  mods/VINCO/VINCO-CHECK.sig   our signature over its bytes (tools/sign_mods.py)
VINCO-FILES.txt is another list, the installer's: without sizes and picture pages, and builds of one's own have it, too. It names these two,
so that tools/install-vinco.ps1 brings them along and takes them away again.

    python -I tools/file_check.py <VINCO-x.y.z-win64.zip> [--root <source folder>]     does the zip fit its list, and the list our key?
"""
import argparse
import hashlib
import pathlib
import re
import sys
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import mods_pack  # noqa: E402
import sign_mods  # noqa: E402

LIST_NAME, SIGN_NAME = "VINCO-CHECK.txt", "VINCO-CHECK.sig"
# Not in the list, as kLists in menu/files_check.h: the lists themselves. Those of the mods are exchanged with newer mods and have a signature of their own.
LISTS = {f"VINCO/{n}" for n in (LIST_NAME, SIGN_NAME, "VINCO-FILES.txt", mods_pack.LIST_NAME, mods_pack.SIGN_NAME)}
# The folders of the player, as kPlayersFolders in menu/files_check_view.h and the first group of PLAYERS in make_release.py (tests/file_list_test.py)
PLAYERS_FOLDERS = ("logs", "foreign", "plugins", "props", "content", "vinco_backups", "sent-reports", "reports-to-send", "reports-preview", "save-states", "save-templates", "car-pictures", "id-pictures",
                   "keep-round", "radio", "radio-test", "vinco_modprofiles", "vinco_releasetestkept")
MOST_FILES, MOST_BYTES = 20000, 4 << 20


def file_path(path):
    """May the menu read this name out of the list? The same rule as listedPath in menu/files_check.h."""
    low = path.lower()
    if not path or len(path.encode("utf-8")) > 400 or low in {n.lower() for n in LISTS}:
        return False
    if low != "vincohook.dll" and not low.startswith("vinco/") and not re.match(r"scripts/[^/]+/", low):
        return False
    if low.startswith("vinco/") and low.split("/")[1] in PLAYERS_FOLDERS:
        return False
    parts = path.split("/")
    return len(parts) <= 12 and all(p and p[-1] not in ". " and not re.search(r'[\x00-\x1f\\:*?"<>|]', p) for p in parts)


def _bytes(source):
    return source if isinstance(source, bytes) else pathlib.Path(source).read_bytes()


def list_text(version, mods_version, files):
    """The list for the files of a package: {path in the mods folder: file, or bytes}."""
    if not mods_pack.version_number(version.split("-")[0], (3,)) or not mods_pack.version_number(mods_version):
        raise mods_pack.Refused(f"the list of the files needs a version of the menu and one of the mods, not \"{version}\" and \"{mods_version}\"")
    names = sorted(n for n in files if n not in LISTS)
    strange = [n for n in names if not file_path(n)]
    if strange:
        raise mods_pack.Refused(f"{strange[0]}: the menu reads no such name out of the list of the files (tools/file_check.py, file_path)")
    if not names or len(names) > MOST_FILES or len({n.lower() for n in names}) != len(names):
        raise mods_pack.Refused("the list of the files has none, too many, or two names that are one for Windows")
    lines = ["VINCO-CHECK 1", f"version {version.split('-')[0]}", f"mods {mods_version}", f"files {len(names)}"]
    for n in names:
        data = _bytes(files[n])
        lines.append(f"file {hashlib.sha256(data).hexdigest()} {len(data)} {n}")
    text = "\n".join(lines) + "\n"
    if len(text.encode("utf-8")) > MOST_BYTES:
        raise mods_pack.Refused("the list of the files is longer than the menu reads")
    return text


def read_list(text):
    """What a list says: (version, version of the mods, {path: (sum, size)}); None when it is not one. The second reading of parse in files_check.h."""
    lines = text.split("\n")
    if len(lines) < 6 or lines[-1] != "" or lines[0] != "VINCO-CHECK 1":
        return None
    head = [re.fullmatch(p, line) for p, line in zip((r"version (\S+)", r"mods (\S+)", r"files (\d{1,5})"), lines[1:4])]
    if not all(head) or not mods_pack.version_number(head[0][1]) or not mods_pack.version_number(head[1][1]):
        return None
    out = {}
    for line in lines[4:-1]:
        row = re.fullmatch(r"file ([0-9a-f]{64}) (\d{1,12}) (.+)", line)
        if not row or not file_path(row[3]) or row[3] in out:
            return None
        out[row[3]] = (row[1], int(row[2]))
    return (head[0][1], head[1][1], out) if len(out) == int(head[2][1]) and len({n.lower() for n in out}) == len(out) else None


def problems(files, public, version=None, unsigned_why=None):
    """What does not fit between a package {path in the mods folder: file or bytes} and the list in it; nothing: []."""
    if f"VINCO/{LIST_NAME}" not in files:
        return [f"files: the package has no {LIST_NAME}"]
    data = _bytes(files[f"VINCO/{LIST_NAME}"])
    said = read_list(data.decode("utf-8", errors="replace"))
    if said is None:
        return [f"files: {LIST_NAME} cannot be read"]
    out = []
    if version and said[0] != version.split("-")[0]:
        out.append(f"files: {LIST_NAME} is of version {said[0]}, not {version}")
    there = {n for n in files if n not in LISTS}
    out += [f"files: {n} is in the package and not in {LIST_NAME}" for n in sorted(there - set(said[2]))[:5]]
    out += [f"files: {n} is in {LIST_NAME} and not in the package" for n in sorted(set(said[2]) - there)[:5]]
    for n in sorted(there & set(said[2])):
        d = _bytes(files[n])
        if (hashlib.sha256(d).hexdigest(), len(d)) != said[2][n]:
            out.append(f"files: {n} is not the file of {LIST_NAME}")
    sign = files.get(f"VINCO/{SIGN_NAME}")
    if public is None:
        if sign is not None:
            out.append(f"files: {SIGN_NAME} is there, but this program has no key to read it with")
    elif sign is None:
        if not (unsigned_why or "").strip():
            out.append(f"files: {LIST_NAME} has no signature, and the program has a key")
    else:
        text = _bytes(sign).decode("ascii", errors="replace").strip()
        if not re.fullmatch(r"[0-9a-fA-F]{128}", text) or not sign_mods.verify(public, data, bytes.fromhex(text)):
            out.append(f"files: the signature {SIGN_NAME} is not of the key in menu/mods_key.h")
    return out


def problems_of_zip(path, root, version=None, unsigned_why=None):
    """The same for a finished zip: what a player will unpack. Nothing is written to the disk."""
    with zipfile.ZipFile(path) as z:
        files = {i.filename[len("mods/"):]: z.read(i) for i in z.infolist() if i.filename.startswith("mods/") and not i.is_dir()}
    return problems(files, sign_mods.header_key(root), version, unsigned_why)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("zip", type=pathlib.Path)
    p.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    a = p.parse_args()
    wrong = problems_of_zip(a.zip, a.root)
    for line in wrong:
        print("file_check: " + line)
    print(f"file_check: {'FAIL' if wrong else 'PASS'} ({a.zip.name})")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
