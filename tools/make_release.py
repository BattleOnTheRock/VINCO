"""Packs a GitHub release from a finished build.

Usage: python -I tools/make_release.py --version 1.0.0 --tests <number> --out <folder outside the repository> [--root <repo>] [--news <file.md>] [--no-test-reports "reason"] [--no-test-version "reason"]
                                     [--mods-key <key file> | --no-mods-signature "reason"] [--mods-version 1.0.0.0] [--mods-menu 1.0.0]

Takes package/bin of <repo> (run tools/build-windows.ps1 there first, it also puts the 3D module in), adds the four licence pages, and writes
  VINCO-<version>-win64.zip   mods/... (its content goes into the layer's mods folder), INSTALL.txt, install-vinco.ps1 and the licence pages
  SHA256SUMS.txt              checksums of the zip and of every file in it
  RELEASE-NOTES.md            text for the GitHub release page
for people who want the newest mods and not a new menu (tools/mods_pack.py):
  VINCO-<version>-mods-only.zip     mods/scripts as the first zip has it, the list of those files that the menu takes for ours (mods/VINCO/VINCO-MODS.txt, in
                                    the first zip as well) and our signature over it: --mods-key <key file>, the private key of menu/mods_key.h
for plugins made for other loaders, which few players have (docs/COMPATIBILITY.md):
  VINCO-<version>-other-loaders.zip  mods/VINCO/foreign alone, our engine for them. It is in none of the other zips
and for testers (tests-in-game/README.md says who needs which):
  VINCO-<version>-mod-tests.zip     the tests of the mods, out of mods-builtin/scripts: for the switch SETTINGS > Mod tests of the normal version
  VINCO-<version>-test-version.zip  the whole package once more, built with the Release test: from package-test/bin (tools/build-test-version.ps1).
                                    --no-test-version "reason" makes a release without it
None of the tests ever goes into the first zip: this script stops when it finds one.
In the zip, mods/VINCO/VINCO-FILES.txt lists every file of the package with its SHA-256, without the picture pages: install-vinco.ps1
reads it to check a download, to update and to go back. mods/VINCO/VINCO-CHECK.txt lists them all, with sizes and picture pages, and
VINCO-CHECK.sig is our signature over it, made with the same --mods-key: the menu compares the player's files with it (tools/file_check.py).
The finished zip is read back: a list that does not fit its files makes no release.
"""
import argparse
import hashlib
import importlib.util
import pathlib
import re
import subprocess
import sys
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import file_check  # noqa: E402  (the list the menu compares its files with)
import mods_pack  # noqa: E402  (the archive "only the mods" and the signed list of the mods)
import own_mods  # noqa: E402  (which files are tests, and which program is the test version)

# At the top of the zip and in mods/VINCO, where they stay when somebody passes on only that folder
LICENCES = ["LICENSE.md", "LICENSE-EXPLAINED.md", "NOTICE.md", "CREDITS.md"]
REPO = "https://github.com/BattleOnTheRock/VINCO"
# single mods of older versions that are parts of Better Life now; the same list is $RetiredMods in install-vinco.ps1
OLD_MODS = ["cruise-control", "economy", "flash-to-pass", "hardcore", "houses", "injuries", "map-markers", "needs", "police-supremacy",
            "route-arrows", "sleep", "threat-arrows", "world-events"]
# old names on purpose: the file has to have this name, and the text names the loaders those plugins were made for
OTHER_LOADERS = "VINCO/foreign/ViceHook.dll"
LOADERS_TEXT = """VINCO {version}: the extra file for plugins made for other loaders

You need this only for plugins (.asi or .dll) that were made for ViceHook, VISE or ScriptHook VI.
VINCO itself, all its mods, and Lua scripts run without it.

1. Install VINCO {version} first.
2. Copy the folder "mods" of this zip over the mods folder of your layer. The file then lies in
   mods\\VINCO\\foreign\\{file}. Not right into mods: there it would be another hook, and VINCO stays off.
3. In the game: MODS > Library > Made for other loaders. Every plugin is off until you switch it on.

The file is our own. It has this name because those plugins ask Windows for it.
A plugin is a program: it can do everything on your PC that you can do. Take plugins only from people you trust.
To remove it, delete the folder mods\\VINCO\\foreign while the game is closed.
"""
NEEDED = ["VINCOHook.dll", "VINCO/VINCO.asi", "VINCO/VINCO_BaseCatalog.tsv", "VINCO/VINCO_ModelNames.tsv", "VINCO/VINCO_Thumbs.tsv", "VINCO/VINCO_Logo.png",
          "VINCO/VINCO_Speedo.png", "VINCO/thumbs", "VINCO/lang/de.txt", "VINCO/lang/es.txt", "VINCO/mapnames/10-leonida.tsv", "scripts/better-life/main.lua"]
# and every mod of the source but the Game probe, which only the test version has: one that is missing in the package is noticed
NEEDED += sorted(f"scripts/{p.parent.name}/main.lua" for p in (pathlib.Path(__file__).resolve().parent.parent / "mods-builtin" / "scripts").glob("*/main.lua") if p.parent.name not in ("better-life", "probe"))
PAGES = "VINCO/thumbs/"
TOP = {"VINCOHook.dll", "VINCO", "scripts"}  # all that may lie in the mods folder
# What a mod has saved, what the player set in it (settings.json), and the copies that the menu keeps (.bad, store.before-reset.json, store.before-test.json)
SAVED = re.compile(r"(.*/)?(store|settings)\.(json|before-)[^/]*", re.I)
# What the menu and the player write into the folder VINCO. Never part of a package: it would be private, and in the way of theirs.
# install-vinco.ps1 has the same rules in Test-ListedPath.
PLAYERS = re.compile(r"VINCO/((logs|foreign|plugins|props|content|VINCO_Backups|sent-reports|reports-to-send|reports-preview|save-states|save-templates|car-pictures|id-pictures|keep-round|radio|radio-test|VINCO_ModProfiles|VINCO_ReleaseTestKept)/.*|[^/]*\.(ini|ini\.old|log|jsonl|try|run|part)|VINCO_Launch\.(png|jpe?g)|VINCO_Mod(s|ProfileBefore)\.json|(account-book|keep-round[^/]*)\.txt|VINCO_(Cars|People|NoLaunch|Silent|NameGuesses|ModOrder|Foreign|"
                     r"Takeover|ModReport|Untranslated|ReleaseTest|SceneTest|FullRepaint|TestReports|Faults|TestRounds|RadioFile|RadioVolume|MapKinds)[^/]*\.txt|VINCO_(MyVehicles|CarPictures|Catalog|Candidates|UserNames|ModelTraits|PartsRefused)[^/]*\.tsv)", re.I)

NOTICE_TEXT = """> [!IMPORTANT]
> **Free to use, not for sale.** By downloading or using VINCØ you accept the [licence]({repo}/blob/main/LICENSE.md): no commercial use, neither of all of it nor of
> parts. This includes servers that sell anything. If you do not agree, please do not download or use it. [In plain words]({repo}/blob/main/LICENSE-EXPLAINED.md)
"""

GUIDE = "tests-in-game/README.md"  # in both packages for testers, as TESTS-IN-GAME.md
TEST_VERSION = """This is the TEST VERSION of VINCO {version}: the normal version and the Release test. It is for testers, not for playing: it takes pictures of the
game's window, presses keys and drives by itself while a test runs. Everything about it: TESTS-IN-GAME.md. The normal version is the file
VINCO-{version}-win64.zip on the same page; installed over this one it takes its place, and your settings stay.

"""


def notes_with_notice(text, page):
    """The text of the release with the notice at its end, directly above the files, which GitHub puts under the text. The page in
    docs/releases ends with the notice, too; the checksums come between, so it moves down and stands there once."""
    notice = NOTICE_TEXT.format(repo=REPO)
    if page and notice not in text:
        sys.exit(f"docs/releases/{page} does not end with the notice about the licence, or its words differ (NOTICE_TEXT in tools/make_release.py)")
    return text.replace(notice, "").rstrip() + "\n\n" + notice


INSTALL = """VINCO {version} - mod menu and mod loader
{repo}

Free to use, not for sale. By using VINCO you accept the licence (LICENSE.md): no commercial use, neither of all of it nor of
parts. This includes servers that sell anything. If you do not agree, please do not use it. In plain words: LICENSE-EXPLAINED.md

This version is partly stable: some of what is new is untested, and some tests are still open. All versions before it are
outdated, please do not use them any longer.

Install
1. Close the game. Back up your saves.
2. Copy everything in the "mods" folder of this zip into the mods folder of your layer
   (VODKA: the folder "mods" beside vodka.exe, or Mods > Folders > Open folder in its launcher).
   Or let the script do it. It keeps a backup of the version you have:
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\\mods"
3. Start the game and press F4.
In the mods folder there is one file of VINCO then ({top_file}), one folder ({top_folder}), and the Lua mods in "scripts".

Update
The same. From 0.10.0 or older: the first start switches the old program files off (they get ".disabled" at the end of their names,
nothing is deleted) and copies your settings into the folder VINCO. If a message asks you to start the game once more, please do.
These old mods of VINCO in mods\\scripts are parts of Better Life now; the script moves them into the backup (what they have saved
stays), by hand you can delete their folders. A mod of somebody else with one of these names is not meant:
{old}.
A mod of somebody else in a folder with the name of one of our present mods (list at the end) stays, too: the script leaves ours
out and says so. By hand, leave our folder of that name out yourself, or the two get mixed.
Plugins (.asi) that were made for ViceHook do not run with VINCO; Lua mods do.

Go back to the version before (game closed)
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\\mods" -Rollback

Everything of yours (settings, looks, lists, logs) is in mods\\VINCO; what a Lua mod has saved is in its folder in mods\\scripts.

Uninstall
Delete {uninstall} from the mods folder. The folder VINCO also holds your settings. Then delete the {modcount} mods of VINCO in scripts:
{mods}.

Game build: GTA VI Xbox Series 1.0.2.1 (PE timestamp 1794606036). Single-player only. Use at your own risk.
The built-in Lua mods are off until you switch them on in MODS > Library. They are in testing.
Bugs and wishes: {repo}/issues
Checksums: SHA256SUMS.txt on the release page. Parts of others and their licences: NOTICE.md. Thanks: CREDITS.md.
"""

NOTES = """**VINCØ {version}** – a free mod menu and mod loader for GTA VI story mode with a hook, a menu and mods of its own.
Bugs and wishes: [the issues of this repository]({repo}/issues).

> **Single-player only. Use at your own risk. Back up your saves.** Not affiliated with or endorsed by Rockstar Games
> or Take-Two Interactive; contains no game code or game files. Free: **please never pay for it.**

### Requirements
- GTA VI, Xbox Series build **1.0.2.1** (PE timestamp 1794606036) on PC through **VODKA**, the layer VINCØ is tested and developed on
  (on Linux through Proton). Other layers: see the [installation page]({repo}/blob/main/docs/INSTALL.md).

### Install
1. Download `VINCO-{version}-win64.zip` below. Optional: compare it with `SHA256SUMS.txt`
   (PowerShell: `Get-FileHash .\\VINCO-{version}-win64.zip`).
2. Unzip it and copy everything in its `mods` folder into your layer's mods folder, or let `install-vinco.ps1` do it: it keeps a
   backup of the version you have, and `-Rollback` goes back.
3. Start the game and press **F4** (or **B**, for keyboards without F keys).

Updating from 0.10.0 or older: the same. The first start switches the old files off and takes your settings over.
Plugins that were made for ViceHook do not run with VINCØ, because only one hook can run in the game; Lua mods do.

### What is inside
- `VINCOHook.dll` – the hook, the only file a layer sees. `VINCO/VINCO.asi` – the menu. Both built from tag `v{version}` of this repository
  with `tools/build-windows.ps1` (Release, all {tests} test programs passed)
{studio}- `VINCO/`: the base library with {models} models (`VINCO_BaseCatalog.tsv`), names, {pages} picture pages (`thumbs/`), the menu in German and
  Spanish (`lang/`), the names for the game's world map (`mapnames/`), and later your settings and logs
- `scripts/`: {modcount} built-in Lua mods ({modlist}), off until you switch them on in *MODS › Library*. **In testing**
- the licence, the notices and the credits: `LICENSE.md`, `LICENSE-EXPLAINED.md`, `NOTICE.md`, `CREDITS.md`

### Only the mods
`VINCO-{version}-mods-only.zip` holds the built-in mods alone, for a VINCØ that is installed already: its `READ-ME-MODS-ONLY.txt` says how.
With the first zip you do not need it.

### For testers
`VINCO-{version}-mod-tests.zip` holds the tests of the mods, for the switch *SETTINGS › Mod tests*; `VINCO-{version}-test-version.zip` is VINCØ with the whole Release
test. To play you need neither: see [Tests in the game]({repo}/blob/main/tests-in-game/README.md).

{news}### Highlights
- {rows} menu rows in ten groups with short tabs (Home, Me, Inventory, Vehicle, Travel, People, World, Mods, Research,
  Settings) plus the catalogues
- Labs: experimental rows stay locked until you turn Labs on; risky rows are marked
- see the [gallery]({repo}#gallery), the [feature list]({repo}/blob/main/docs/FEATURES.md) and the
  [changelog]({repo}/blob/main/CHANGELOG.md)

### Known issues
See [Known issues and work in progress]({repo}/blob/main/docs/KNOWN-ISSUES.md).

### Checksums (SHA-256)
```
{sums}
```
"""


def mod_names(scripts):
    """The built-in mods as (folder, shown name), read from the package: a number in a text of its own was wrong once."""
    names = []
    for d in sorted(p for p in scripts.iterdir() if p.is_dir()):
        ini = d / "manifest.ini"
        m = re.search(r"^\s*name\s*=\s*(.+?)\s*$", ini.read_text(encoding="utf-8"), re.M) if ini.exists() else None
        names.append((d.name, m.group(1) if m else d.name))
    return names


def feature_rows(root, given):
    # One number everywhere: the rows docs/FEATURES.md lists (README, wiki and release notes); 0.9.0's notes said 326,
    # the count of layout entries, while the README said 421.
    m = re.search(r"Rows listed: (\d+)\.", (root / "docs" / "FEATURES.md").read_text(encoding="utf-8"))
    if not m:
        sys.exit("docs/FEATURES.md has no 'Rows listed' line: run tools/list_features.py")
    if given and given != m.group(1):
        sys.exit(f"--rows {given} differs from docs/FEATURES.md ({m.group(1)}): leave --rows out")
    return m.group(1)


def sha(source):
    h = hashlib.sha256()
    if isinstance(source, bytes):
        h.update(source)
    else:
        with open(source, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
    return h.hexdigest()


def collect(root, version, package="package"):
    """Everything below mods/ in the zip: path in the mods folder -> file, or bytes for what is written here. package-test: the test version."""
    bin_dir = root / package / "bin"
    testers = package != "package"
    for need in NEEDED:
        if not (bin_dir / need).exists():
            sys.exit(f"missing {bin_dir / need}: build first (tools/{'build-test-version' if testers else 'build-windows'}.ps1)")
    if own_mods.is_test_version(bin_dir / "VINCO" / "VINCO.asi") != testers:
        sys.exit(f"{package}/bin/VINCO/VINCO.asi is {'not ' if testers else ''}the test version (VINCO_TEST_VERSION, CMakeLists.txt): "
                 + ("run tools/build-test-version.ps1" if testers else "it is not for players. Run tools/build-windows.ps1"))
    files = {}
    for f in sorted(bin_dir.rglob("*")):
        name = f.relative_to(bin_dir).as_posix()
        # what a mod has saved is the player's, never part of a package (0.8.0 shipped one)
        if f.is_file() and not SAVED.fullmatch(name) and ".before-" not in f.name:
            files[name] = f
    files.pop(OTHER_LOADERS, None)  # a download of its own
    tests = sorted(n for n in files if n.startswith("scripts/") and own_mods.is_test(n[len("scripts/"):]))
    if tests and not testers:
        sys.exit(f"package/bin holds {len(tests)} tests of the mods, the first is {tests[0]}: they belong into the packages for testers. Install again: tools/build-windows.ps1")
    if testers and [n[len("scripts/"):] for n in tests] != mod_tests(root, probe=True):
        sys.exit(f"{package}/bin does not hold the tests of today's source: run tools/build-test-version.ps1 again")
    strange = sorted(n for n in files if n.split("/")[0] not in TOP)
    if strange:
        sys.exit(f"{package}/bin holds {', '.join(strange[:5])}: only {', '.join(sorted(TOP))} belong there. Rests of an older build? Delete the folder package and build again")
    private = sorted(n for n in files if PLAYERS.fullmatch(n))
    if private:
        sys.exit(f"{package}/bin holds {', '.join(private[:5])}: that belongs to a player. Was VINCO started from there? Delete the folder package and build again")
    if "VINCO/lua-api.md" not in files:
        files["VINCO/lua-api.md"] = root / "docs" / "lua-api.md"
    for page in LICENCES:
        files["VINCO/" + page] = root / page
    for name, source in files.items():
        if isinstance(source, pathlib.Path) and not source.is_file():
            sys.exit(f"missing {source}, it belongs to the package as {name}")
    files["VINCO/VINCO-VERSION.txt"] = (version + "\r\n").encode()  # read by install-vinco.ps1 and by the hook
    return dict(sorted(files.items()))


def mod_tests(root, probe=False):
    """The tests of the mods in the source, as paths below the folder "scripts". Without probe: only what the switch of the normal version runs."""
    scripts = root / "mods-builtin" / "scripts"
    names = (f.relative_to(scripts).as_posix() for f in scripts.rglob("*") if f.is_file())
    return sorted(n for n in names if own_mods.is_test(n) and not own_mods.PLAYERS.match(n.rsplit("/", 1)[-1]) and (probe or not n.startswith("probe/")))


def write_zip(path, parts):
    """parts: [(name in the zip, file or bytes)]"""
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, source in parts:
            if isinstance(source, bytes):
                z.writestr(name, source)
            else:
                z.write(source, name)
    return path


def mods_list(root, version, args):
    """The list of the mods of the package, and our signature over it or None: (text, signature, version of the mods, menu they need)."""
    scripts = root / "package" / "bin" / "scripts"
    try:
        mods_version = args.mods_version or version.split("-")[0] + ".0"
        menu = args.mods_menu or mods_pack.needed_menu(scripts)
        text = mods_pack.list_text(scripts, mods_version, menu, tests_from=root / "mods-builtin" / "scripts")
        signature = mods_pack.signature_for(root, text, args.mods_key, args.no_mods_signature)
    except mods_pack.Refused as e:
        sys.exit(f"the mods: {e} - no release built")
    if signature is None:
        print("make_release: the list of the mods is NOT signed" + (f". Reason: {args.no_mods_signature}" if args.no_mods_signature else ": menu/mods_key.h holds no key"))
    return text, signature, mods_version, menu


def with_mods_list(files, listed):
    """The list and its signature among the files of a package, where the menu looks for them."""
    files[f"VINCO/{mods_pack.LIST_NAME}"] = listed[0].encode("utf-8")
    if listed[1]:
        files[f"VINCO/{mods_pack.SIGN_NAME}"] = listed[1].encode("ascii")
    return dict(sorted(files.items()))


def with_check_list(root, version, files, mods_version, args):
    """The list of every file and its signature, for the menu's own check. Not for the test version: nobody is asked there."""
    try:
        text = file_check.list_text(version, mods_version, files)
        signature = mods_pack.signature_for(root, text, args.mods_key, args.no_mods_signature)
    except mods_pack.Refused as e:
        sys.exit(f"the files: {e} - no release built")
    if signature is None:
        print("make_release: the list of the files is NOT signed: the menu tells its players so")
    files[f"VINCO/{file_check.LIST_NAME}"] = text.encode("utf-8")
    if signature:
        files[f"VINCO/{file_check.SIGN_NAME}"] = signature.encode("ascii")
    return dict(sorted(files.items()))


def mods_only(root, version, out, files, listed, mods):
    """The archive with the mods alone. files: what the first zip holds below mods/."""
    text, signature, mods_version, menu = listed
    scripts = {n[len("scripts/"):]: s for n, s in files.items() if n.startswith("scripts/")}
    say = mods_pack.read_me(version, mods_version, menu, [d for d, _ in mods], signature, REPO).replace("\n", "\r\n").encode("utf-8")
    top = [("READ-ME-MODS-ONLY.txt", say), ("install-vinco.ps1", root / "tools" / "install-vinco.ps1")] + [(n, root / n) for n in LICENCES]
    return write_zip(out / f"VINCO-{version}-mods-only.zip", mods_pack.parts(scripts, text, signature, top))


def for_other_loaders(root, version, out):
    """The engine for plugins made for other loaders: a small zip of its own (31 December 2026), because few players need it."""
    say = LOADERS_TEXT.format(version=version, file=OTHER_LOADERS.rsplit("/", 1)[-1]).replace("\n", "\r\n").encode("utf-8")
    parts = [("READ-ME-OTHER-LOADERS.txt", say)] + [(n, root / n) for n in LICENCES] + [("mods/" + OTHER_LOADERS, root / "package" / "bin" / OTHER_LOADERS)]
    return write_zip(out / f"VINCO-{version}-other-loaders.zip", parts)


def for_testers(root, version, out, no_test_version, listed):
    """The one or two packages for testers. Returns their paths; what is wrong stops it before the first is written."""
    guide = [("TESTS-IN-GAME.md", root / GUIDE)] + [(n, root / n) for n in LICENCES]
    for name, page in guide:
        if not page.is_file():
            sys.exit(f"missing {page}, it belongs to the packages for testers as {name}")
    pack = (out / f"VINCO-{version}-mod-tests.zip", guide + [("mods/scripts/" + n, root / "mods-builtin" / "scripts" / n) for n in mod_tests(root)])
    if no_test_version:
        print(f"make_release: no test version in this release. Reason: {no_test_version}")
        return [write_zip(*pack)]
    files = collect(root, version, "package-test")
    asi = files["VINCO/VINCO.asi"].read_bytes()
    if version.split("-")[0].encode("utf-16-le") not in asi:
        sys.exit(f"package-test/bin/VINCO/VINCO.asi is not of version {version}: run tools/build-test-version.ps1 again")
    checked = subprocess.run([sys.executable, "-I", "-B", str(root / "tests" / "own_mods_test.py"), str(root), "--bin", str(root / "package-test" / "bin")], capture_output=True, text=True, errors="replace")
    if checked.returncode:
        sys.exit("the test version does not fit the mods of the source:\n" + checked.stdout[-1500:] + "\nrun tools/build-test-version.ps1 again")
    files = with_mods_list(files, listed)
    files["VINCO/VINCO-FILES.txt"] = file_list(version, files).encode()
    install = TEST_VERSION.format(version=version) + install_text(version, files, mod_names(root / "package-test" / "bin" / "scripts"))
    top = [("INSTALL.txt", install.replace("\n", "\r\n").encode("utf-8")), ("install-vinco.ps1", root / "tools" / "install-vinco.ps1")] + guide
    return [write_zip(*pack), write_zip(out / f"VINCO-{version}-test-version.zip", top + [("mods/" + n, s) for n, s in files.items()])]


def file_list(version, files):
    """VINCO-FILES.txt. install-vinco.ps1 reads the number of pages and every line "<SHA-256>  <path>"."""
    pages = sum(n.startswith(PAGES) for n in files)
    head = f"# VINCO {version}: the files of this version with their SHA-256, without the pages in {PAGES[:-1]} ({pages} picture pages)."
    return "\r\n".join([head] + [f"{sha(s)}  {n}" for n, s in files.items() if not n.startswith(PAGES)]) + "\r\n"


def old_names(files, texts):
    """Places of the package that still hold a name of the time before 1.0.0 (tests/old_names_test.py has the rules)."""
    path = pathlib.Path(__file__).resolve().parent.parent / "tests" / "old_names_test.py"
    spec = importlib.util.spec_from_file_location("old_names_test", path)
    rules = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(rules)
    out = []
    for name, source in [*files.items(), *texts.items()]:
        text = source if isinstance(source, str) else ""
        if isinstance(source, pathlib.Path) and source.suffix.lower() in rules.TEXT:
            text = source.read_text(encoding="utf-8", errors="replace")
        as_page = name.rsplit("/", 1)[-1] if name.rsplit("/", 1)[-1] in rules.CREDIT_PAGES else name
        out += [f"{name}:{n}: {line[:120]}" for n, line in rules.found(as_page, text)]
    return out


def install_text(version, files, mods):
    tops = sorted({n.split("/")[0] for n in files} - {"scripts"}, key=str.lower)
    folders = [t for t in tops if any(n.startswith(t + "/") for n in files)]
    single = [t for t in tops if t not in folders]
    return INSTALL.format(version=version, repo=REPO, old=", ".join(OLD_MODS), top_file=", ".join(single), top_folder=", ".join(folders),
                          uninstall=" and ".join(single + [f"the folder {f}" for f in folders]), modcount=len(mods), mods=", ".join(d for d, _ in mods))


def check_test_reports(root, asi, reason):
    """A version with test reports goes out only when the server has said that it is open (server/test-reports/check_server.py), or when the operator
    says why not. Nothing here goes online. Returns the line to print."""
    if reason is not None and not reason.strip():
        sys.exit('--no-test-reports needs a reason: --no-test-reports "why this version is not opened"')
    if not (root / "menu" / "test_reports.h").exists():
        return "test reports: this source has none"
    spec = importlib.util.spec_from_file_location("release_time", root / "tools" / "release_time.py")
    rt = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(rt)
    if not rt.address(root):
        return "test reports: off, this version has no address for them"
    if reason is not None:
        return f"test reports: NOT opened for this version. Reason: {reason.strip()}"
    wrong = rt.problems(root)
    if not wrong and rt.said(root)[0].encode() not in asi.read_bytes():
        wrong = ["package/bin/VINCO/VINCO.asi was built without this release time: build again"]
    wrong = wrong or rt.proof_problems(root)
    if wrong:
        sys.exit("test reports: " + "; ".join(wrong) + ".\nRun python -I server/test-reports/check_server.py, or say why this version is not opened: "
                 '--no-test-reports "reason" - no release built')
    return f"test reports: open on the server, for 7 days from {rt.said(root)[0]}"


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument("--tests", required=True, help="how many CTest tests passed")
    ap.add_argument("--rows", help="leave out: read from docs/FEATURES.md, the number the README and wiki show")
    ap.add_argument("--news", type=pathlib.Path, help="Markdown for a \"What's new\" section (optional)")
    ap.add_argument("--no-gate", action="store_true", help="skip tools/release_gate.py (never for a public release)")
    ap.add_argument("--no-test-reports", metavar="REASON", help="this version is not opened on the server of the test reports, and why")
    ap.add_argument("--no-test-version", metavar="REASON", help="a release without the zip of the test version, and why")
    ap.add_argument("--no-other-loaders", metavar="REASON", help="a release without the zip for plugins made for other loaders, and why")
    ap.add_argument("--mods-key", type=pathlib.Path, metavar="FILE", help="the private key that signs the list of the mods and the list of the files (tools/sign_mods.py). Outside the repository")
    ap.add_argument("--no-mods-signature", metavar="REASON", help="menu/mods_key.h holds a key, and this release still goes out without a signed list of the mods: why")
    ap.add_argument("--mods-version", help="leave out: <version>.0, the mods as this release brings them")
    ap.add_argument("--mods-menu", help="leave out: the oldest menu the mods run with, read from their manifests")
    args = ap.parse_args()
    if args.no_test_version is not None and not args.no_test_version.strip():
        sys.exit('--no-test-version needs a reason: --no-test-version "why there is none"')
    root, out = args.root.resolve(), args.out.resolve()
    if args.no_other_loaders is not None and not args.no_other_loaders.strip():
        sys.exit('--no-other-loaders needs a reason: --no-other-loaders "why there is none"')
    if args.no_other_loaders:
        print(f"make_release: no part for other loaders in this release. Reason: {args.no_other_loaders}")
    elif not (root / "package" / "bin" / OTHER_LOADERS).is_file():
        sys.exit(f"missing package/bin/{OTHER_LOADERS}: build first (tools/build-windows.ps1), or --no-other-loaders \"why there is none\"")
    if not re.fullmatch(r"\d+\.\d+\.\d+(-[\w.]+)?", args.version):
        sys.exit("--version is three numbers with dots, for example 1.0.0")
    if out == root or root in out.parents:
        sys.exit("--out must be outside the repository")
    if not args.no_gate:  # the release gate (ROADMAP.md, P0 quality): tests, features, specs and wiki, version, privacy
        gate = subprocess.run([sys.executable, "-I", str(root / "tools" / "release_gate.py"), "--version", args.version, "--root", str(root)])
        if gate.returncode:
            sys.exit("release gate failed - no release built")

    files = collect(root, args.version)
    print("make_release: " + check_test_reports(root, root / "package" / "bin" / "VINCO" / "VINCO.asi", args.no_test_reports))
    mods = mod_names(root / "package" / "bin" / "scripts")
    listed = mods_list(root, args.version, args)
    files = with_mods_list(files, listed)
    files = with_check_list(root, args.version, files, listed[2], args)
    files["VINCO/VINCO-FILES.txt"] = file_list(args.version, files).encode()
    install = install_text(args.version, files, mods)
    installer = root / "tools" / "install-vinco.ps1"
    has_studio = "VINCO/VincoStudio.dll" in files
    if not has_studio:
        print("make_release: no VincoStudio.dll in package/bin/VINCO (the log of build-windows.ps1 says why), the package comes without the 3D module")
    left = old_names(files, {"INSTALL.txt": install})
    if left:
        print("\n".join(left[:40]))
        sys.exit(f"{len(left)} places of the package still hold a name of the time before 1.0.0 - no release built")

    news = ""
    if args.news:
        news = f"### What's new in {args.version}\n" + args.news.read_text(encoding="utf-8").strip() + "\n\n"
    page = root / "docs" / "releases" / f"{args.version}.md"
    page_text = page.read_text(encoding="utf-8") if page.exists() else ""
    if page_text:
        notes_with_notice(page_text, page.name)  # says it now when the page has no notice, before the package is made
    if "<!-- OPEN" in page_text:
        sys.exit(f"docs/releases/{args.version}.md still has open places (<!-- OPEN ... -->)")
    rows = "" if page_text else feature_rows(root, args.rows)

    out.mkdir(parents=True, exist_ok=True)
    testers = [*([] if args.no_other_loaders else [for_other_loaders(root, args.version, out)]), *for_testers(root, args.version, out, args.no_test_version, listed)]
    testers.insert(0, mods_only(root, args.version, out, files, listed, mods))
    top = [("INSTALL.txt", install.replace("\n", "\r\n").encode("utf-8")), ("install-vinco.ps1", installer)] + [(n, root / n) for n in LICENCES]
    zip_path = write_zip(out / f"VINCO-{args.version}-win64.zip", top + [("mods/" + n, s) for n, s in files.items()])
    wrong = file_check.problems_of_zip(zip_path, root, args.version, args.no_mods_signature)
    if wrong:
        zip_path.unlink()
        print("\n".join(wrong[:20]))
        sys.exit("the list of the files does not fit the zip that was just written - no release built")

    lines = [f"{sha(z)}  {z.name}" for z in [zip_path, *testers]] + [""] + [f"{sha(s)}  {n}" for n, s in top]
    lines += [f"{sha(s)}  mods/{n}" for n, s in files.items() if not n.startswith(PAGES)]
    thumbs = [n for n in files if n.startswith(PAGES)]
    lines += [f"{sha(files[n])}  mods/{n}" for n in thumbs]
    (out / "SHA256SUMS.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

    key = "\n".join(l for l in lines if l.endswith((".zip", "VINCOHook.dll", "VINCO.asi")))
    if page_text:  # a release with a page of its own: that page is the text, the checksums follow
        notes = (page_text.rstrip() + f"\n\n## Checksums (SHA-256)\n\nBuilt from tag `v{args.version}` with `tools/build-windows.ps1`, all {args.tests} test "
                 "programs passed. Every file of the zip: `SHA256SUMS.txt` below.\n\n```\n" + key + "\n```\n")
    else:
        catalog = files["VINCO/VINCO_BaseCatalog.tsv"].read_text(encoding="utf-8")
        notes = NOTES.format(version=args.version, repo=REPO, tests=args.tests, rows=rows, pages=len(thumbs), news=news, sums=key,
                             models=sum(1 for l in catalog.splitlines() if l and l[0] != "#"), modcount=len(mods), modlist=", ".join(n for _, n in mods),
                             studio="- `VINCO/VincoStudio.dll`: optional, turns vehicles and weapons as 3D models in *STUDIO › Inspect*, read from your own "
                                    "game files\n" if has_studio else "")
    (out / "RELEASE-NOTES.md").write_text(notes_with_notice(notes, page.name if page_text else ""), encoding="utf-8", newline="\n")
    print(f"make_release: {zip_path.name} {zip_path.stat().st_size / 1e6:.1f} MB, {len(files) + len(top)} files, "
          f"SHA256SUMS.txt, RELEASE-NOTES.md -> {out}")


if __name__ == "__main__":
    main()
