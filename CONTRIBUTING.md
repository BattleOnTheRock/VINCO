# Contributing

Thanks for helping. A few rules keep the project safe and redistributable.

**Ask before you fork or send code.** For now the publisher asks that nobody forks VINCØ or publishes copies of it
(README, *Forks and redistribution*). If you want to contribute code, open an issue first and describe the change;
the publisher will tell you how to send it. Security problems go privately through [SECURITY.md](SECURITY.md).

**Bugs and wishes go to [this repository's issues](https://github.com/BattleOnTheRock/VINCO/issues).** VINCØ is independent of ViceHook: please never send
VINCØ reports to ViceHook or its author. Add the lines of *SYSTEM › About › Copy for bug report* and the newest
`ViceLogs\ViceHook_<date>_<time>.log`.

1. **Build and test before you send code.** Run
   `powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1` (build, reload test,
   CTest, install) and the Python checks in `tests/` with `python -I`. Say which ones you ran
   and whether you tested in game.
2. **New or unconfirmed game functions go behind [Lab].** Mark the row with `lab(...)`, describe the
   native (id, arguments, source) in the row text, and use `risky(...)` for anything that changes the
   save. Only remove the [Lab] marker after an in-game confirmation.
3. **No invented natives or offsets.** Every native id must exist in `data/natives-1794606036.json`;
   every RVA must be checked against code bytes before it is called. Name your source in a comment.
4. **Third-party data only with its source credited.** The picture and name library ships with the
   repository; every source is named with its licence in NOTICE.md and the README. New data needs the
   same, and the tool that generates it. Never commit game files, dumps, saves or logs.
5. **Single-player only.** Nothing that touches online play.
6. **Style:** C++17, MSVC `/W4` clean, no new dependencies without discussion. Keep the UI code
   (`menu/vice_ui.h`, `menu/hub_ui.h`) free of natives and memory access.
7. Code contributions are accepted under the MIT licence of this repository.
