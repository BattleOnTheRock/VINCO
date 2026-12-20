"""Packs a GitHub release from a finished build.

Usage: python -I tools/make_release.py --version 0.4.0 --out <folder outside the repository> [--root <repo>] [--news <file.md>]

Takes package/bin of <repo> (run tools/build-windows.ps1 there first), adds the licence files the way
SETUP-AND-BUILD.bat does (VINCO-LICENSE, VINCO-NOTICE.md, VINCO-LICENSE-MinHook.txt, VINCO-LICENSE-Lua.txt, VINCO-LICENSE-Kerosene.txt) and writes
  VINCO-<version>-win64.zip   mods/... (copy its contents into the layer's mods folder) + INSTALL.txt
  SHA256SUMS.txt              checksums of the zip and of every file in it
  RELEASE-NOTES.md            text for the GitHub release page
"""
import argparse
import subprocess
import hashlib
import pathlib
import sys
import re
import zipfile

LICENCES = ["LICENSE", "NOTICE.md", "third_party/LICENSE-MinHook.txt", "third_party/LICENSE-Lua.txt",
            "third_party/LICENSE-Kerosene.txt"]
REPO = "https://github.com/BattleOnTheRock/VINCO"

INSTALL = """VINCO {version} - a ViceHook inspired Modmenu
{repo}

Install
1. Copy everything in the "mods" folder of this zip into your layer's mods folder
   (CNF-Larp: the "mods" folder beside larp.exe).
   Or, with a backup of the version you have (game closed):
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\\mods"
2. Start the game and press F4.

Go back to the version before (rollback, game closed):
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\\mods" -Rollback

Game build: GTA VI Xbox Series 1.0.2.1 (PE timestamp 1794606036). Single-player only. Use at your own risk and back up
your saves. Free software - please never pay for it. Bugs and wishes: {repo}/issues (not to ViceHook or its author).
Checksums: SHA256SUMS.txt on the release page. Licences and credits: mods\\VINCO-LICENSE, mods\\VINCO-NOTICE.md.

Built-in Lua mods (scripts folder) are off until you switch them on in MODS > Built-in. They are in testing:
the interfaces they use are not confirmed in game yet.

Uninstall: delete ViceHook.dll, ViceMenu.asi, VINCO_Logo.png, VINCO_Speedo.png, the ViceHook_*.tsv files, the VINCO-* files and the
thumbs folder from the mods folder, and the nineteen built-in mods in scripts\\ (and ViceLogs and ViceMenu_*.ini if you like).
"""

NOTES = """**VINCØ {version}** – a free, mouse-and-keyboard mod menu for GTA VI story mode,
inspired by and built on the open-source ViceHook. Not made, maintained or supported by ViceHook or its author:
please send bugs and wishes only to [this repository's issues]({repo}/issues).

> **Single-player only. Use at your own risk. Back up your saves.** Not affiliated with or endorsed by Rockstar Games
> or Take-Two Interactive; contains no game code or game files. Free: **please never pay for it.**

### Requirements
- GTA VI, Xbox Series build **1.0.2.1** (PE timestamp 1794606036) on PC through **VODKA** (the layer VINCØ is tested and developed on since 2026-12-19; on Linux through Proton) or
  CNF-Larp (tested up to 0.5.0). Other layers: see the README.

### Install
1. Download `VINCO-{version}-win64.zip` below. Optional: compare it with `SHA256SUMS.txt`
   (PowerShell: `Get-FileHash .\\VINCO-{version}-win64.zip`).
2. Unzip it and copy everything in its `mods` folder into your layer's mods folder.
3. Start the game and press **F4** (or **B**, for keyboards without F keys).

Updating from a self-built copy: replace the files; your settings (`ViceMenu_*.ini`) and the libraries the Discovery
Logger filled stay as they are.

### What is inside
- `ViceHook.dll`, `ViceMenu.asi` – built from tag `v{version}` of this repository with `tools/build-windows.ps1`
  (Release, all {tests} tests passed)
- the picture and name library: `thumbs/` ({pages} atlas pages), `ViceHook_Thumbs.tsv`, `ViceHook_ModelNames.tsv`,
  `ViceHook_Clothing.tsv`, `ViceHook_Workshop.tsv`
- `scripts/`: nineteen built-in Lua mods (Partner, Map markers, Sleep, Pet dog, Courier jobs, Bounty, Buy a home,
  Cruise control, Police duty, Taxi fares, Speed records, Route arrows, Sandbox guns, Threat arrows, Photo mode, Train driver, Street race, World events, Hardcore), off until you switch them on in MODS › Built-in.
  **In testing:** the interfaces they use are not confirmed in game yet
- `VINCO_Logo.png`, `VINCO_Speedo.png` (speedometer and widget art) and the licence files (`VINCO-LICENSE`, `VINCO-NOTICE.md`, MinHook, Lua and Kerosene licences)

{news}### Highlights
- {rows} menu rows in ten groups with short tabs (Home, Me, Inventory, Vehicle, Travel, People, World, Mods, Research,
  Settings) plus catalogues: vitals and moves, wanted level and uniforms, weapons and money, vehicles, garages and
  driving, teleports and saved positions, time, weather and the city, people and bodyguards, clothing (4,831 items),
  props, a native explorer and Lua mods
- Labs: experimental rows stay locked until you turn Labs on; risky rows are marked
- see the [gallery]({repo}#gallery), the [feature list]({repo}/blob/main/docs/FEATURES.md) and the
  [changelog]({repo}/blob/main/CHANGELOG.md)

### Known issues
See [Known issues and work in progress]({repo}#known-issues-and-work-in-progress) in the README.

### Checksums (SHA-256)
```
{sums}
```
"""


def feature_rows(root, given):
    # One number everywhere: the rows docs/FEATURES.md lists (README, wiki and release notes); 0.9.0's notes said 326,
    # the count of layout entries, while the README said 421.
    m = re.search(r"Rows listed: (\d+)\.", (root / "docs" / "FEATURES.md").read_text(encoding="utf-8"))
    if not m:
        sys.exit("docs/FEATURES.md has no 'Rows listed' line: run tools/list_features.py")
    if given and given != m.group(1):
        sys.exit(f"--rows {given} differs from docs/FEATURES.md ({m.group(1)}): leave --rows out")
    return m.group(1)


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument("--tests", default="11")
    ap.add_argument("--rows", help="leave out: read from docs/FEATURES.md, the number the README and wiki show")
    ap.add_argument("--news", type=pathlib.Path, help="Markdown for a \"What's new\" section (optional)")
    ap.add_argument("--no-gate", action="store_true", help="skip tools/release_gate.py (never for a public release)")
    args = ap.parse_args()
    root, out = args.root.resolve(), args.out.resolve()
    if not args.no_gate:  # the release gate (ROADMAP.md, P0 quality): tests, features, specs and wiki, version, privacy
        gate = subprocess.run([sys.executable, "-I", str(root / "tools" / "release_gate.py"), "--version", args.version, "--root", str(root)])
        if gate.returncode:
            sys.exit("release gate failed - no release built")
    if out == root or root in out.parents:
        sys.exit("--out must be outside the repository")
    bin_dir = root / "package" / "bin"
    for need in ("ViceHook.dll", "ViceMenu.asi", "ViceHook_Thumbs.tsv", "thumbs"):
        if not (bin_dir / need).exists():
            sys.exit(f"missing {bin_dir / need}: build first")
    out.mkdir(parents=True, exist_ok=True)

    files = []  # (name in zip, source)
    for f in sorted(bin_dir.rglob("*")):
        # a mod's saved settings (store.json, .bad) are the player's, never part of a package (0.8.0 shipped one)
        if f.is_file() and f.name not in ("store.json", "store.json.bad"):
            files.append(("mods/" + f.relative_to(bin_dir).as_posix(), f))
    for lic in LICENCES:
        files.append(("mods/VINCO-" + pathlib.Path(lic).name, root / lic))
    install = INSTALL.format(version=args.version, repo=REPO)

    zip_path = out / f"VINCO-{args.version}-win64.zip"
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr("INSTALL.txt", install.replace("\n", "\r\n"))
        z.writestr("mods/VINCO-VERSION.txt", args.version + "\r\n")  # read by install-vinco.ps1 for its backups
        z.write(root / "tools" / "install-vinco.ps1", "install-vinco.ps1")
        for name, src in files:
            z.write(src, name)

    lines = [f"{sha(zip_path)}  {zip_path.name}", ""]
    lines += [f"{sha(src)}  {name}" for name, src in files if not name.startswith("mods/thumbs/")]
    thumbs = [(n, s) for n, s in files if n.startswith("mods/thumbs/")]
    lines += [f"{sha(src)}  {name}" for name, src in thumbs]
    (out / "SHA256SUMS.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

    key = [l for l in lines if l.endswith((zip_path.name, "ViceHook.dll", "ViceMenu.asi"))]
    news = ""
    if args.news:
        news = f"### What's new in {args.version}\n" + args.news.read_text(encoding="utf-8").strip() + "\n\n"
    (out / "RELEASE-NOTES.md").write_text(
        NOTES.format(version=args.version, repo=REPO, tests=args.tests, rows=feature_rows(root, args.rows), pages=len(thumbs),
                     news=news, sums="\n".join(key)), encoding="utf-8", newline="\n")
    print(f"make_release: {zip_path.name} {zip_path.stat().st_size / 1e6:.1f} MB, {len(files) + 1} files, "
          f"SHA256SUMS.txt, RELEASE-NOTES.md -> {out}")


if __name__ == "__main__":
    main()
