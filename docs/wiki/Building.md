# Building

Requirements: Windows 10/11 x64, Visual Studio 2022 or newer (or Build Tools 2022) with *Desktop development with C++*,
CMake 3.21+, Git (MinHook is fetched at configure time; Lua 5.4.7 is downloaded and checked by SHA-256), and
Python 3 for the Python checks.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

or double-click `build-windows.bat`. The script configures, builds (Release), runs the plugin reload test and the
CTest suite, and installs to `package\` (`package\bin` holds the drop-in files, `package\SDK` the plugin SDK). Each
run writes `logs\build-<date>-<time>-<pid>.log`; `OPEN-LATEST-LOG.bat` opens the newest one.

Python checks (no game needed):

```powershell
python -I tests/ui_contract_test.py .
python -I tests/source_sanity.py .
python -I tests/model_names_test.py .
python -I tests/thumb_atlas_files_test.py .
```

Gallery: `python -P -E tools/render_gallery.py --library-data <your mods folder>` renders every page with
`pagerender.exe` (built with the rest; a stand-in `ViceHook.dll` that runs the real `ViceMenu.asi` without the game)
and rewrites the gallery above. It needs Pillow (`pip install --user pillow`) and copies only the libraries' model
lists from the mods folder, never settings or saved positions.

Release zip: `python -I tools/make_release.py --version <x.y.z> --out <folder outside the repository>` packs
`package\bin` and the licence files into `VINCO-<x.y.z>-win64.zip` with `SHA256SUMS.txt` and the release notes.

Plugin authors: the SDK is in `sdk/inc` (C++), the Lua API in [docs/lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md), two Lua
examples in `examples/` and the built-in mods in `mods-builtin/scripts/`. Contributions: see [CONTRIBUTING.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CONTRIBUTING.md).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
