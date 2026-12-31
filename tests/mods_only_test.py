#!/usr/bin/env python3
"""The archive "only the mods" (tools/mods_pack.py, tools/make_release.py) and its way into a mods folder (tools/install-vinco.ps1 -ModsOnly),
on made-up folders below the temp folder. The key that signs is made here, at run time, and goes with the folder: the project's own key is
never needed for a test, and never in one.

    python -I tests/mods_only_test.py [source folder]
"""
import hashlib
import pathlib
import shutil
import subprocess
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import mods_pack  # noqa: E402
import sign_mods  # noqa: E402

done, bad = 0, []
OURS = "author = VINC\u00d8\n"


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, str(note)[:600])


def put(file, text):
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_bytes(text.encode("utf-8"))
    return file


def refused(call):
    try:
        call()
    except mods_pack.Refused as e:
        return str(e)
    return ""


def tree(folder):
    return {f.relative_to(folder).as_posix(): hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(folder.rglob("*")) if f.is_file()}


def tiny_repo(work, key_line=""):
    """A source folder of the shape make_release.py expects, with two mods in its package."""
    repo = work / "repo"
    for f in ("tools/make_release.py", "tools/own_mods.py", "tools/mods_pack.py", "tools/sign_mods.py", "tools/file_check.py", "tools/install-vinco.ps1", "tests/old_names_test.py"):
        put(repo / f, (ROOT / f).read_text(encoding="utf-8"))
    for f in ("LICENSE.md", "LICENSE-EXPLAINED.md", "NOTICE.md", "CREDITS.md", "docs/lua-api.md", "tests-in-game/README.md"):
        put(repo / f, f"text of {f}")
    put(repo / "docs/FEATURES.md", "Rows listed: 533. Stable: 1. Lab: 2.")
    if key_line:
        put(repo / "menu/mods_key.h", "namespace vhmods {\n" + key_line + "\n}\n")
    bin_dir = repo / "package/bin"
    # old names on purpose: the file of ours that plugins made for another loader look for
    for f in ("VINCOHook.dll", "VINCO/VINCO.asi", "VINCO/VINCO_BaseCatalog.tsv", "VINCO/VINCO_ModelNames.tsv", "VINCO/VINCO_Thumbs.tsv", "VINCO/VINCO_Logo.png", "VINCO/VINCO_Speedo.png",
              "VINCO/lang/de.txt", "VINCO/lang/es.txt", "VINCO/mapnames/10-leonida.tsv", "VINCO/foreign/ViceHook.dll", "VINCO/thumbs/vehicle_0.webp"):
        put(bin_dir / f, f"built: {f}")
    for mod, more in (("better-life", {"parts/needs/main.lua": "-- needs\n", "lang/de.txt": "a => b\n"}), ("taxi", {"guide.txt": "1. Drive\n"})):
        put(bin_dir / f"scripts/{mod}/main.lua", f"-- {mod}, new\r\nreturn 1\r\n")  # a checkout with CRLF: the list counts LF
        put(bin_dir / f"scripts/{mod}/manifest.ini", f"id = {mod}\nname = {mod.title()}\n{OURS}min_vinco = 1.0.0\n")
        for name, text in more.items():
            put(bin_dir / f"scripts/{mod}/{name}", text)
    put(bin_dir / "scripts/taxi/store.json", "somebody played with the package")
    put(bin_dir / "scripts/taxi/settings.json", "somebody played with the package")
    for f in ("taxi/test.lua", "better-life/parts/needs/main_test.lua", "probe/test.lua", "probe/main.lua", "probe/manifest.ini"):
        put(repo / "mods-builtin/scripts" / f, "a test\n")
    return repo


def make(repo, out, *more):
    r = subprocess.run([sys.executable, "-I", "-B", str(repo / "tools/make_release.py"), "--version", "1.1.0", "--tests", "7", "--no-gate", "--no-test-version", "a test of the packer",
                        "--out", str(out), *more], capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def install(folder, mods, *more):
    r = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(folder / "install-vinco.ps1"), "-Mods", str(mods), "-ModsOnly", "-SkipProgramCheck", *more],
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def the_rules(work):
    scripts = work / "rules/scripts"
    put(scripts / "taxi/main.lua", "return 1\n"), put(scripts / "taxi/manifest.ini", "min_vinco = 1.4.2\n"), put(scripts / "taxi/store.json", "{}")
    put(scripts / "pet/main.lua", "return 2\r\n"), put(scripts / "pet/manifest.ini", "min_vinco = 1.0.0\n"), put(scripts / "pet/parts/a.lua", "x\n")
    put(scripts / "probe/main.lua", "p"), put(scripts / "probe/manifest.ini", "p"), put(scripts / "lib/shared.lua", "no mod")
    put(work / "rules/source/pet/test.lua", "t\n"), put(work / "rules/source/pet/main.lua", "another one\n")
    check("the menu needed: the largest min_vinco of the mods", mods_pack.needed_menu(scripts) == "1.4.2", mods_pack.needed_menu(scripts))
    put(scripts / "taxi/manifest.ini", "min_vinco = 1.0.0\n")
    check("the menu needed: never older than the first that reads a signed list", mods_pack.needed_menu(scripts) == mods_pack.SIGNED_SINCE)
    text = mods_pack.list_text(scripts, "1.1.0.3", "1.1.0", tests_from=work / "rules/source")
    said = mods_pack.read_list(text)
    check("the list reads back", said is not None and said[:2] == ("1.1.0.3", "1.1.0") and sorted(said[2]) == ["pet", "taxi"], text)
    check("the list: no Game probe, no folder that is no mod, nothing a mod saved", "probe" not in text and "shared" not in text and "store" not in text)
    check("the list: a line end counts as LF", said[2]["pet"]["main.lua"] == hashlib.sha256(b"return 2\n").hexdigest())
    check("the list: the tests of the source are named, the mod's files are the package's", said[2]["pet"].get("test.lua") == hashlib.sha256(b"t\n").hexdigest() and "test.lua" not in said[2]["taxi"])
    check("the list: nothing but LF and ASCII", text.isascii() and "\r" not in text and text.endswith("\n"))
    for version in ("1.1", "1.1.0.0.1", "v1.1.0", "1.1.0-beta", "", "1.1.0."):
        check(f"no version of the mods: \"{version}\"", refused(lambda: mods_pack.list_text(scripts, version, "1.1.0")))
    check("the menu needed is three numbers", refused(lambda: mods_pack.list_text(scripts, "1.1.0", "1.1.0.1")))
    put(scripts / "pet/parts/a b.lua", "x")
    check("a name the menu would not read stops the list", "a b.lua" in refused(lambda: mods_pack.list_text(scripts, "1.1.0", "1.1.0")))
    (scripts / "pet/parts/a b.lua").unlink()
    for line in ("mod Pet 1", "mod pet 0", "file ../x.lua " + "0" * 64, "file a.lua " + "0" * 63, "file a/./b.lua " + "0" * 64, "file a.lua. " + "0" * 64, "something else"):
        check(f"a list with the line \"{line[:24]}\" is none", mods_pack.read_list("VINCO-MODS 1\nversion 1.1.0\nmenu 1.1.0\nmod taxi 1\nfile main.lua " + "0" * 64 + "\n" + line + "\n") is None)
    check("the source's own mods fit into a list", mods_pack.source_problems(ROOT) == [], mods_pack.source_problems(ROOT))
    check("the program is not built with a key that somebody forgot to tell about", True, sign_mods.header_key(ROOT))


def the_key(work):
    key, other = work / "keys/test.key", work / "keys/other.key"
    key.parent.mkdir()
    public = sign_mods.new_key(key)
    sign_mods.new_key(other)
    data = b"VINCO-MODS 1\n"
    signature = sign_mods.sign(key, data)
    check("a signature of the key fits", sign_mods.verify(public, data, signature) and len(signature) == 64)
    check("not over other bytes, not of another key, not with no key", not sign_mods.verify(public, data + b"x", signature) and not sign_mods.verify(sign_mods.public_of(other), data, signature)
          and not sign_mods.verify(bytes(64), data, signature))
    try:
        sign_mods.new_key(key)
        check("a key is never overwritten", False)
    except FileExistsError:
        check("a key is never overwritten", sign_mods.public_of(key) == public)
    try:
        sign_mods.new_key(ROOT / "tools" / "never.key")
        check("no key inside the repository", False)
    except sign_mods.NoKey:
        check("no key inside the repository", not (ROOT / "tools" / "never.key").exists())
    with_key, without = work / "with-key", work / "without-key"
    put(with_key / "menu/mods_key.h", sign_mods.header_line(public)), put(without / "menu/mods_key.h", "inline constexpr unsigned char kModsKey[64] = {0};")
    check("the header's key is read", sign_mods.header_key(with_key) == public and sign_mods.header_key(without) is None and sign_mods.header_key(work) is None)
    said = mods_pack.signature_for(with_key, "text", key, None)
    check("a list is signed with the program's key", said and sign_mods.verify(public, b"text", bytes.fromhex(said.strip())))
    check("another key than the program's stops it", "not the one of menu/mods_key.h" in refused(lambda: mods_pack.signature_for(with_key, "text", other, None)))
    check("a key for a program without one stops it", "holds no key" in refused(lambda: mods_pack.signature_for(without, "text", key, None)))
    check("a program with a key, and no key given: stops", "--mods-key" in refused(lambda: mods_pack.signature_for(with_key, "text", None, None)))
    check("... unless somebody says why", mods_pack.signature_for(with_key, "text", None, "the key is at home") is None)
    check("no key anywhere: unsigned, as before", mods_pack.signature_for(without, "text", None, None) is None)
    check("a file that is no key", "no key file" in refused(lambda: mods_pack.signature_for(with_key, "text", put(work / "keys/not.key", "hello"), None)))
    return key, public, other


def the_release(work, key, public):
    repo = tiny_repo(work, sign_mods.header_line(public))
    out = work / "out"
    code, said = make(repo, work / "out-none")
    check("make_release: a program with a key and no --mods-key makes no release", code != 0 and "--mods-key" in said, said)
    code, said = make(repo, out, "--mods-key", str(key))
    check("make_release with the key", code == 0, said)
    if code:
        return None
    pack = out / "VINCO-1.1.0-mods-only.zip"
    sums = (out / "SHA256SUMS.txt").read_text(encoding="utf-8")
    check("SHA256SUMS.txt names the archive", f"{hashlib.sha256(pack.read_bytes()).hexdigest()}  {pack.name}" in sums)
    with zipfile.ZipFile(pack) as z:
        names = sorted(z.namelist())
        listing, signature = z.read("mods/VINCO/VINCO-MODS.txt"), z.read("mods/VINCO/VINCO-MODS.sig").decode()
        read_me = z.read("READ-ME-MODS-ONLY.txt").decode("utf-8")
        main = z.read("mods/scripts/taxi/main.lua")
    check("the archive holds the mods, the list, its signature, the pages and the installer - nothing else", names == sorted(
        ["CREDITS.md", "LICENSE-EXPLAINED.md", "LICENSE.md", "NOTICE.md", "READ-ME-MODS-ONLY.txt", "install-vinco.ps1", "mods/VINCO/VINCO-MODS.sig", "mods/VINCO/VINCO-MODS.txt",
         "mods/scripts/better-life/lang/de.txt", "mods/scripts/better-life/main.lua", "mods/scripts/better-life/manifest.ini", "mods/scripts/better-life/parts/needs/main.lua",
         "mods/scripts/taxi/guide.txt", "mods/scripts/taxi/main.lua", "mods/scripts/taxi/manifest.ini"]), names)
    check("the list is signed with the key", sign_mods.verify(public, listing, bytes.fromhex(signature.strip())))
    said = mods_pack.read_list(listing.decode())
    check("the list: version <release>.0, the menu needed, both mods, the tests of the source", said and said[0] == "1.1.0.0" and said[1] == "1.1.0" and sorted(said[2]) == ["better-life", "taxi"]
          and "test.lua" in said[2]["taxi"] and "parts/needs/main_test.lua" in said[2]["better-life"], listing[:300])
    check("the list names the file as the archive has it", said and said[2]["taxi"]["main.lua"] == hashlib.sha256(main.replace(b"\r\n", b"\n")).hexdigest())
    for words in ("ENGLISH", "DEUTSCH", "ESPAÑOL", "-ModsOnly", "VINCO 1.1.0 or newer", "VINCO 1.1.0 oder neuer", "VINCO 1.1.0 o posterior", "better-life, taxi", "is signed by us", "version 1.1.0.0"):
        check(f"the read-me says \"{words}\"", words in read_me)
    check("the read-me has Windows line ends and no open place", "\r\n" in read_me and "{" not in read_me)
    with zipfile.ZipFile(out / "VINCO-1.1.0-win64.zip") as z:
        check("the whole zip brings the same list and signature, and its list of files names them", z.read("mods/VINCO/VINCO-MODS.txt") == listing and z.read("mods/VINCO/VINCO-MODS.sig").decode() == signature
              and f"{hashlib.sha256(listing).hexdigest()}  VINCO/VINCO-MODS.txt" in z.read("mods/VINCO/VINCO-FILES.txt").decode())
    check("the release notes name the archive", "VINCO-1.1.0-mods-only.zip" in (out / "RELEASE-NOTES.md").read_text(encoding="utf-8"))
    code, said = make(repo, work / "out-why", "--no-mods-signature", "the key is at home")
    with zipfile.ZipFile(work / "out-why" / "VINCO-1.1.0-mods-only.zip") as z:
        check("without a signature, and said why: the archive says so", code == 0 and "NOT signed" in said and "mods/VINCO/VINCO-MODS.sig" not in z.namelist()
              and "is not signed" in z.read("READ-ME-MODS-ONLY.txt").decode("utf-8"), said)
    code, said = make(repo, work / "out-version", "--mods-key", str(key), "--mods-version", "1.1")
    check("a version of the mods that is none makes no release", code != 0 and "three or four numbers" in said, said)
    return pack


def the_installer(work, pack):
    if sys.platform != "win32" or not shutil.which("powershell.exe"):
        print("mods_only_test: note: the installer was not tried (no Windows PowerShell)")
        return
    new = work / "unzipped"
    with zipfile.ZipFile(pack) as z:
        z.extractall(new)  # our own archive, made a moment ago

    def layer(name, menu="1.1.0"):
        mods = work / name / "mods"
        put(mods / "VINCOHook.dll", "the hook"), put(mods / "VINCO/VINCO.asi", "the menu"), put(mods / "VINCO/VINCO-VERSION.txt", menu + "\r\n")
        put(mods / "VINCO/VINCO_Settings.ini", "mine")
        old = {"scripts/taxi/main.lua": "-- taxi, old\n", "scripts/taxi/manifest.ini": f"id = taxi\n{OURS}", "scripts/taxi/parts/gone.lua": "-- of the old version\n",
               "scripts/better-life/main.lua": "-- better-life, old\n", "scripts/better-life/manifest.ini": f"id = better-life\n{OURS}"}
        for name_, text in old.items():
            put(mods / name_, text)
        put(mods / "VINCO/VINCO-FILES.txt", "# VINCO 1.1.0\r\n" + "".join(f"{hashlib.sha256(t.encode()).hexdigest()}  {n}\r\n" for n, t in old.items()))
        for f in ("store.json", "settings.json", "finds-1.txt", "notes of mine.txt", "parts/own.lua"):
            put(mods / "scripts/taxi" / f, "the player's")
        put(mods / "scripts/someone/main.lua", "-- a mod of somebody else"), put(mods / "scripts/loose.lua", "-- a single file")
        return mods

    mods = layer("a")
    before = tree(mods)
    code, said = install(new, mods)
    after = tree(mods)
    check("the installer: only the mods", code == 0 and "The mods 1.1.0.0 are installed" in said, said)
    check("the new mods are there, with the list and its signature", all((mods / n).read_bytes() == (new / "mods" / n).read_bytes() for n in
          ("scripts/taxi/main.lua", "scripts/taxi/guide.txt", "scripts/better-life/parts/needs/main.lua", "VINCO/VINCO-MODS.txt", "VINCO/VINCO-MODS.sig")))
    stays = ("VINCOHook.dll", "VINCO/VINCO.asi", "VINCO/VINCO-VERSION.txt", "VINCO/VINCO_Settings.ini", "VINCO/VINCO-FILES.txt", "scripts/taxi/store.json", "scripts/taxi/settings.json",
             "scripts/taxi/finds-1.txt", "scripts/taxi/notes of mine.txt", "scripts/taxi/parts/own.lua", "scripts/someone/main.lua", "scripts/loose.lua")
    check("the menu, the settings, what a mod saved, the player's files and the mods of others stay", all(after.get(n) == before[n] for n in stays), [n for n in stays if after.get(n) != before[n]])
    check("a file of ours that the new version no longer has is gone", "scripts/taxi/parts/gone.lua" not in after)
    backups = [n for n in after if n.startswith("VINCO-backups/mods-before-")]
    check("what was replaced lies in the backup", any(n.endswith("scripts/taxi/main.lua") for n in backups) and any(n.endswith("scripts/taxi/parts/gone.lua") for n in backups)
          and any(n.endswith("VINCO-MODS-BACKUP.txt") for n in backups), backups)
    check("nothing else changed", sorted(n for n in set(before) | set(after) if before.get(n) != after.get(n) and not n.startswith("VINCO-backups/")) == sorted(
        ["VINCO/VINCO-MODS.sig", "VINCO/VINCO-MODS.txt", "scripts/better-life/lang/de.txt", "scripts/better-life/main.lua", "scripts/better-life/manifest.ini", "scripts/better-life/parts/needs/main.lua",
         "scripts/taxi/guide.txt", "scripts/taxi/main.lua", "scripts/taxi/manifest.ini", "scripts/taxi/parts/gone.lua"]))
    code, said = install(new, mods)
    check("a second run changes nothing", code == 0 and "0 new files, 0 replaced" in said and {n: s for n, s in tree(mods).items() if "VINCO-backups" not in n} == {n: s for n, s in after.items() if "VINCO-backups" not in n}, said)

    mods = layer("old-menu", "1.0.3")
    before = tree(mods)
    code, said = install(new, mods)
    check("a menu that is too old: it says which one is needed and does nothing", code == 1 and "need VINCO 1.1.0 or newer" in said and tree(mods) == before, said)

    mods = layer("no-menu")
    for f in ("VINCOHook.dll", "VINCO/VINCO.asi", "VINCO/VINCO-VERSION.txt"):
        (mods / f).unlink()
    before = tree(mods)
    code, said = install(new, mods)
    check("no menu at all: nothing is done", code == 1 and "there is none" in said and tree(mods) == before, said)

    mods = layer("newer")
    put(mods / "VINCO/VINCO-MODS.txt", "VINCO-MODS 1\nversion 1.1.0.4\nmenu 1.1.0\nmod taxi 1\nfile main.lua " + hashlib.sha256(b"-- taxi, old\n").hexdigest() + "\n")
    before = tree(mods)
    code, said = install(new, mods)
    check("older mods over newer ones: refused", code == 1 and "are newer (1.1.0.4)" in said and tree(mods) == before, said)
    code, said = install(new, mods, "-Force")
    check("... unless -Force", code == 0 and (mods / "scripts/taxi/main.lua").read_bytes() == (new / "mods/scripts/taxi/main.lua").read_bytes()
          and any("mods-1.1.0.4-" in n for n in tree(mods)), said)

    mods = layer("changed")
    put(mods / "scripts/taxi/main.lua", "-- taxi, and my own lines\n")
    put(mods / "scripts/better-life/manifest.ini", "id = better-life\nauthor = Somebody Else\n"), put(mods / "scripts/better-life/main.lua", "-- another mod of this name\n")
    theirs = tree(mods / "scripts/better-life")
    code, said = install(new, mods)
    after = tree(mods)
    check("a file of ours that the player changed is kept as a copy and named", code == 0 and "scripts\\taxi\\main.lua" in said and "changed-files-" in said
          and any(n.startswith("VINCO-backups/changed-files-") and n.endswith("scripts/taxi/main.lua") for n in after), said)
    check("a mod of somebody else in a folder with one of our names is not touched, and the script says so", tree(mods / "scripts/better-life") == theirs and "scripts\\better-life is not VINCO's" in said, said)

    damaged = work / "damaged"
    shutil.copytree(new, damaged)
    put(damaged / "mods/scripts/taxi/main.lua", "-- not what the list says\n")
    mods = layer("from-damaged")
    before = tree(mods)
    code, said = install(damaged, mods)
    check("a download with a changed file: nothing is done", code == 1 and "damaged or was changed" in said and tree(mods) == before, said)
    (damaged / "mods/scripts/taxi/main.lua").write_bytes((new / "mods/scripts/taxi/main.lua").read_bytes())
    put(damaged / "mods/scripts/taxi/extra.lua", "-- slipped in\n")
    code, said = install(damaged, mods)
    check("a download with a file the list does not name: nothing is done", code == 1 and "not in the list" in said and tree(mods) == before, said)
    put(damaged / "mods/VINCO/VINCO-MODS.txt", "VINCO-MODS 1\nversion 1.1.0.0\nmenu 1.1.0\nmod taxi 1\nfile ..\\..\\x.lua " + "0" * 64 + "\n")
    code, said = install(damaged, mods)
    check("a list with a path that leads out: nothing is done", code == 1 and "VINCO-MODS.txt is damaged" in said and tree(mods) == before, said)

    mods = layer("locked")
    before = tree(mods)
    with open(mods / "scripts/better-life/main.lua", "rb"):  # held by another program: Windows refuses to move it
        code, said = install(new, mods)
    check("a file that is held: everything is put back as it was", code == 1 and "Everything is as it was before" in said and tree(mods) == before, said)


def main():
    with tempfile.TemporaryDirectory(prefix="vinco-mods-only-", ignore_cleanup_errors=True) as tmp:
        work = pathlib.Path(tmp)
        the_rules(work)
        if sys.platform != "win32":
            print("mods_only_test: note: signing was not tried (it needs Windows)")
        else:
            key, public, _ = the_key(work)
            pack = the_release(work, key, public)
            if pack:
                the_installer(work, pack)
    print(f"mods_only_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
