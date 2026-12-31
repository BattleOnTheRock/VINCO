# Building

How to build VINCØ yourself, run the tests, render the gallery and pack a release.

## The quick way

Double-click `SETUP-AND-BUILD.bat`: it checks the PC, offers to install what is missing, builds, tests and copies the finished
files into `mods\`. The steps are in [INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#option-b-build-it-yourself).

## By hand

Requirements: Windows 10/11 x64, Visual Studio 2022 or newer (or Build Tools 2022) with *Desktop development with C++*,
CMake 3.21+, Git, and Python 3 for the Python checks.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

or double-click `build-windows.bat`. The script configures, builds (Release), runs the CTest suite, installs to `package\` and builds and tests the 3D module in
`studio/`. Each run writes `logs\build-<date>-<time>-<pid>.log`; `OPEN-LATEST-LOG.bat` opens the newest one.

| In `package\` | What it is |
|---|---|
| `bin\` | what a player copies into the mods folder: `VINCOHook.dll`, the folder `VINCO` with menu, lists and pictures, `scripts` with the built-in Lua mods |
| `SDK\vinco\` | the headers for plugins |
| beside them | the licence files and the pages that go along |

### The two libraries, and building without a network

Both are fetched when the project is configured, always the same version, and used unchanged:

| Library | From | Fixed by |
|---|---|---|
| MinHook 1.3.4 | its repository | commit `c3fcafdc10146beb5919319d0683e44e3c30d537` |
| Lua 5.4.9 | `https://www.lua.org/ftp/lua-5.4.9.tar.gz` | SHA-256 `2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6` |

Without a network, or when you want to look at them first: unpack both into folders of your own and name these at the configure step. CMake then fetches nothing.

```powershell
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_MINHOOK=C:/libs/minhook -DFETCHCONTENT_SOURCE_DIR_LUA=C:/libs/lua-5.4.9
```

Their licences are in [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md).

## Tests

`ctest --test-dir build -C Release --output-on-failure` runs everything that needs no game: the C++ tests, the tests of the Lua mods (`modtest`, see
[mod-tests.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/mod-tests.md)) and the Python checks. A Python check can also be run alone:

```powershell
python -I tests/ui_contract_test.py .
python -I tests/source_sanity.py .
python -I tests/page_links_test.py .
python -I tests/page_menu_test.py .
```

Without Python 3 the build says which checks it leaves out.

On GitHub every push runs `.github/workflows/build.yml`. Started by hand with the name of one test program, it builds and runs only that one.

Every routine of the game that the menu calls by its address stands with its first 16 bytes in `menu/game/first_bytes.h`, and none is called before they were compared.
Where the menu changes code, the few bytes it replaces stand beside the change and are compared right before it. The hook (`hook/`) checks its own places itself.
After a new address in the table,
`python -I tools/first_bytes.py <your game file>` fills them in from your own copy of the game, which is only read; with `--check` it compares instead.

After a change to the menu, the natives or a mod, `python -I tools/check_all.py` says in a few seconds which generated file is not current and which command writes it anew.

`tools/release_gate.py` adds the checks of the feature list, the wiki, the version, the licences and private data. A release is built only when it passes.

## The test version

What only the game can show is tried there by a script, the *Release test*. It is not in the normal build. Behind `tools\build-windows.ps1`,
`tools\build-test-version.ps1` builds the same source once more with `-DVINCO_TEST_VERSION=ON`, in folders of its own: `build-test` and `package-test\bin`. Both versions, and what they do in the game:
[Tests in the game](https://github.com/BattleOnTheRock/VINCO/blob/main/tests-in-game/README.md). `tools/make_release.py` packs both; without a test version it wants a reason (`--no-test-version "why"`).

## Files of the library

The names, lists and pictures of the libraries come with this repository, so nobody has to make them. The menu also works without them, but then it shows keys in place of
names, and no pictures. In the mods folder they are in `mods\VINCO`.

| File | What it holds | Made by | From |
|---|---|---|---|
| `VINCO_BaseCatalog.tsv` | the library everybody starts with: 3,234 models with their spawn keys, each seen in the game | `tools/make_base_catalog.py` | what VINCØ's own Discovery Logger wrote down |
| `VINCO_ModelNames.tsv` | names and groups of vehicles, people, animals and props | `tools/model_names.py` | open lists; a name goes in only when its key can be worked out from it |
| `VINCO_Clothing.tsv` | names of clothes the game has no words for | `tools/make_stand_in_names.py` | lists of others, see [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md) |
| `VINCO_Workshop.tsv` | names of vehicle parts, until the game has loaded its own | `tools/make_stand_in_names.py` | a list of others, see [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md) |
| `VINCO_Thumbs.tsv` and `thumbs\` | the pictures: 325 vehicles, 296 animals, 2,060 people, 18,786 props, 70 weapons and 4,709 clothing items on 927 pages | `tools/build_thumb_atlas.py` (needs Pillow) | pictures of others, see [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md) |

Where the running game has the same list, the menu reads it there, and the file only fills gaps.

Every program says at its top what it needs. The lists and pictures it reads are not part of this repository; how the picture pages are made is in
[DISCOVERY-LOGGER.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/DISCOVERY-LOGGER.md#picture-atlas). `LIBRARY-SHA256SUMS.txt` in the repository has the SHA-256 of every library file.
Lists and pictures of others are not under our licence.

## Gallery and release zip

Gallery: the pictures of this version and their texts are in `docs/gallery-1.0` (`index.tsv`: file, small picture, kind, titles and
captions in three languages). `python -I tools/render_gallery.py --pages` writes [GALLERY.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/GALLERY.md), its German and Spanish
pages and the short gallery on the three main pages from that list; it stops when a picture is missing.

`python -P -E tools/render_gallery.py --library-data <folder>` renders every menu page with `pagerender.exe` (built with the
rest; it runs the real `VINCO.asi` without the game) into `build/pagerender/pictures`. It needs Pillow
(`pip install --user pillow`). `--out <new folder>` writes
somewhere else, `--build <folder>` takes another build. It stops when the menu shows no Lua mods, or a page is missing or is not the one it should be. The folder is `mods\VINCO` of your layer; only the lists of models are copied from it, never settings or saved positions.

The pictures of `docs/gallery-1.0` come from `python -X utf8 tools/make_gallery.py`; its first lines say how. `--out <folder>` leaves the gallery as it is and
writes somewhere else. `python -X utf8 tests/page_fit_test.py` looks in English, German and Spanish whether a text sticks out of its box or runs into another,
also in the clothing library, the wardrobe, the uniforms and both workshops; `--only <regular expression>` takes some of its walks.
Without the game the studios show made-up clothes, uniforms, weapon parts and vehicle parts (`tests/sample_lists.h`). For the real ones take
`--game-lists <game-lists.tsv>`, in both programs: the *Release test* of the test version writes that file into the folder of its pictures. Its clothes and uniforms are always
there, the parts only when the run opened the studios. Both programs say once which lines they left out and which
lists were not in the file and are made up. It holds numbers, names and values of the game's own lists, nothing about you or your PC.

The galleries of older versions (`docs/gallery`, `docs/gallery-0.4`) stay as they are.

Release zip: `python -I tools/make_release.py --version <x.y.z> --tests <number of tests that passed> --out <folder outside the repository>` packs
`package\bin` and the licence files into `VINCO-<x.y.z>-win64.zip` with `SHA256SUMS.txt` and the release notes.

**The list of all files.** `mods\VINCO\VINCO-CHECK.txt` names every file of the package with its size and SHA-256, and `VINCO-CHECK.sig` is the signature over it, made with the
same `--mods-key` as below. The menu compares the player's files with it ([`menu/files_check.h`](https://github.com/BattleOnTheRock/VINCO/blob/main/menu/files_check.h)). `make_release.py` reads the finished zip back and
makes no release when the list does not fit; `python -I tools/file_check.py <zip>` and `release_gate.py --zip <zip>` ask the same later. The test version and builds of your
own have no such list, and their menu does not ask.

**Only the mods.** Every release also gets `VINCO-<x.y.z>-mods-only.zip`: `mods\scripts` as the first zip has it, a read-me in English, German and Spanish, the
installer (`install-vinco.ps1 -ModsOnly`) and `mods\VINCO\VINCO-MODS.txt`. That list names the version of the mods (`<x.y.z>.0`; `--mods-version` for another),
the oldest menu they run with (the largest `min_vinco` of their manifests, at least 1.1.0; `--mods-menu` for another) and every file with its SHA-256.

The menu knows its own mods by their files, so newer mods beside an older menu would look changed to it. The list is therefore **signed**, and the menu takes a
signed list beside the one it was built with ([`menu/mod_signed.h`](https://github.com/BattleOnTheRock/VINCO/blob/main/menu/mod_signed.h)): ECDSA P-256 through Windows' own `bcrypt.dll`. The key is made once, by the
maintainer:

```powershell
python -I tools/sign_mods.py --new-key D:\keys\vinco-mods.key   # outside the repository; never overwrites a key
```

It prints the line with the public half for [`menu/mods_key.h`](https://github.com/BattleOnTheRock/VINCO/blob/main/menu/mods_key.h). The private half stays in that file on the maintainer's PC: it is never
committed, uploaded or put into a log, and a copy belongs somewhere offline. Whoever has it can make any mod look like one of ours. From then on a release is made with
`--mods-key D:\keys\vinco-mods.key`; `make_release.py` stops when the key file is not the one of the program, and when the program has a key and none was given
(`--no-mods-signature "reason"` says that this is meant). As long as `menu/mods_key.h` holds no key, nothing is signed, the menu takes no signed list, and an archive
of mods beside an older menu is asked about like mods of somebody else. Tests make a key of their own at run time (`tests/mods_only_test.py`,
`tests/modsignedtest.cpp`).

`.github/workflows/release-package.yml` does the same on a machine of GitHub, only when the maintainer starts it. Started for a tag, it also has GitHub certify the
checksums (an [attestation](https://docs.github.com/en/actions/concepts/security/artifact-attestations)). It publishes nothing: the package waits as an artifact of the
run. Only the files of that run carry the proof. A package that was built somewhere else has other checksums, even from the same source.

## For authors of plugins and mods

- **Plugins (C++):** the SDK is in `sdk/vinco`. A plugin exports `vincoStart` and `vincoStop`, needs no import library and goes into `mods\VINCO\plugins`.
  *Insert* loads it again while the game runs. `hook.h` is the whole interface in plain C, `calls.h` the same for C++. What a plugin draws it draws anew in
  every tick of its script; places and sizes are parts of the window from the top left, colours `0xRRGGBBAA`:

  ```cpp
  namespace draw = vinco::draw;
  draw::fill({0.70f, 0.10f, 0.20f, 0.08f}, 0x101820E6);                     // x, y, width, height
  draw::text("Fuel", 0.71f, 0.11f, 0.025f, 0xFFFFFFFF);                     // the usual font, from its place to the right
  draw::text("42", 0.89f, 0.11f, draw::Look(0.04f, 0x7CF0B4FF).ends().font(VINCO_FONT_NARROW, 700));
  draw::text("Ocean Drive", 0.5f, 0.5f, draw::Look(0.02f, 0xFFFFFFFF).around(35.f).rim(0x000000C0));  // turned round its middle
  draw::image(picture, {0.70f, 0.20f, 0.10f, 0.f});                         // as high as its proportions ask for
  ```

  The same line in C: `VincoTextLook look = VINCO_TEXT_LOOK(0.025f, 0xFFFFFFFFu); hook->text("Fuel", 0.71f, 0.11f, &look);`

  A call that makes no sense draws nothing, and the log does not say so. The limits: `draw::polygon` takes 3 to 32 corners, `draw::polygonBlend` 3 to 64;
  a corner, or the place of a text turned with `around`, may lie from -4 to 5; such a text has at most 400 bytes. `hook.h` has them as numbers
  (`VINCO_MOST_CORNERS`, `VINCO_MOST_BLEND_CORNERS`, `VINCO_LEAST_PLACE`, `VINCO_LARGEST_PLACE`, `VINCO_MOST_AROUND_BYTES`).
- **Lua mods:** the API is in [lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md), examples are in [`examples`](https://github.com/BattleOnTheRock/VINCO/blob/main/examples), the built-in mods in `mods-builtin/scripts`. How a mod gets its
  tests: [mod-tests.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/mod-tests.md).
- **Licence:** mods carry the same licence as VINCØ, see [the licence in plain words](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md).

Contributions: see [CONTRIBUTING.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CONTRIBUTING.md).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
