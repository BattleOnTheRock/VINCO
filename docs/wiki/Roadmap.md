# VINCØ roadmap to 1.0

VINCØ started as a mod menu with a Lua loader. From 0.8 on it is also a **mod loader**: Lua mods get their own settings
pages in the menu, a manager and a documented API. **1.0 has to run smoothly** – every feature specified, tested in
game and safe to switch on. The 0.8.x and 0.9.x releases lead there.

Each item is ticked when it is in a release. Dates, not promises.

## Daily update

From 2026-12-20 VINCØ gets **at least one update every day**. Each daily update has three parts:

- **Content** – new or improved menu rows, fixes and documentation.
- **Mod** – work on the built-in Lua mods (new mods or new parts of existing ones).
- **Planning** – the plans in [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md) and this roadmap are brought up to date.

New work comes out as a **pre-release** for testers first and is marked **untested** until it has been seen working in
the game. A version becomes the stable release only after testing. **Now:** 0.9.0 is the stable release; 0.10.0 is the
first pre-release (five new, untested built-in mods).

## P0 · Quality

- [x] GitHub Actions: every push is built and tested on Windows (0.8.1)
- [x] One set of feature maturity levels for the menu, the docs and the wiki (0.8.1)
- [x] In-game test matrix, generated from the feature specs (0.8.1)
- [x] Regression tests for every confirmed feature (0.8.2: `tests/regression_test.py` keeps every row confirmed in game and every native the menu calls)
- [x] Release gate: a release is built only when tests, specs, docs and the privacy scan pass (0.8.1, first version)
- [x] Structured bug tracker: issue forms for bugs, ideas and Lua mods, labels by area and maturity (0.8.2)

## P0 · Stability

- [x] Central compatibility layer: `menu/compat.h` is the one place that knows the supported game builds (0.8.2)
- [x] Central native validation: the natives the menu calls are listed from the source and checked against the game's table at build time and once in game (0.8.2)
- [x] Better crash diagnosis: `ViceHook.dll` writes a crash report (module and offset, the native that ran, the last menu row) into ViceLogs (0.8.2)
- [x] Runtime matrix (game build × layer: VODKA, other loaders, Linux / Wine) in the wiki, from `specs/runtime.toml` (0.8.2)
- [x] Safe hook lifecycle: a register of every hook, hooks off on unload, leftovers after a plugin reload logged (0.8.2)

## P1 · User interface

- [x] Global feature search: rows, paths, descriptions, choice values and feature ids (0.8.3)
- [x] Favourites and history: pins on Home, Recent keeps 8 rows across starts (0.8.3)
- [x] Uniform tooltips: every row's context panel shows its maturity and, with a spec, what it needs and what happens when it can't run (0.8.3)
- [x] Profiles and configuration import: three settings profiles and `ViceMenu_Import.ini` (0.8.3)
- [x] Better controller support: the game pad can drive the menu, opt-in (0.8.3; in testing)

## P1 · Features

- [x] Garage management: copy, remove and 10 spots specified with save criteria (0.8.4; 10 spots and remove still need the in-game test)
- [x] Navigation extended: route arrows steadier, taller, in five colours (0.8.1, 0.8.4)
- [x] HUD configuration: every widget in one place (*ME › View*), *Hide all widgets* (0.8.4)
- [x] Research database: `specs/research.toml`, rendered into the wiki (0.8.4)

## P1 · Lua ecosystem

- [x] Lua API documented: reference in the wiki plus an index generated from the source; the build fails when a function is not described (0.8.5)
- [x] Script manager (0.8.5)
- [x] Live reload and debugger: reload on save (opt-in), errors with the Lua stack trace, a log per mod (0.8.5)
- [x] Mod manifests and permissions: `permissions = natives, spawn, cash, files` (0.8.5)
- [x] Better settings pages for mods: sections and sliders (0.8.1, first step)

## P2 · Product maturity

- [x] Documentation platform: the GitHub wiki generated from the source (`tools/build_wiki.py`, 29 pages) and published with `tools/publish_wiki.py` (0.9.0)
- [x] Built-in update check: off by default, reads GitHub's public release list, never downloads (0.9.0)
- [x] Rollback system: settings snapshots with undo, save backups listed, `install-vinco.ps1` with backup and `-Rollback` (0.9.0)
- [x] Diagnostic centre: *SETTINGS › About › Diagnostic centre and rollback* checks build, DLL, natives, hooks, crashes, Lua mods, files and logs (0.9.0)
- [x] Public roadmap (this file, 0.8.1)
- [x] Beta tester programme: beta channel in the menu, pre-releases, a test form, [docs/BETA.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/BETA.md) (0.9.0)

## Feature specifications

Every feature gets a short specification with clear acceptance criteria (`specs/features.toml`, rendered into the wiki
by `tools/build_wiki.py`):

| Field | Meaning |
|---|---|
| Feature ID | A stable id, e.g. `vehicle.repair` |
| Expected behaviour | What it does |
| Preconditions | What must be true before it runs |
| Success condition | How to see that it worked |
| Failure behaviour | What happens when it cannot run (never a crash) |
| Side effects | What else may change (nothing unwanted) |
| Risk | normal, or risky (can change the rest of the playthrough) |
| Supported builds | The game builds it was made and tested for |

Features that change the save get extra criteria: what is written into the save, whether it survives a reload, and how
to undo it.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
