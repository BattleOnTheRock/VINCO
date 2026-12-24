# Contributing

Thanks for helping. A few rules keep the project safe, and free to share under its [licence](LICENSE.md).

**Open an issue before you send code.** Forks are welcome (README, *Forks and redistribution*). If you want to
contribute code to this repository, open an issue first and describe the change; the publisher will tell you how to
send it. Security problems go privately through [SECURITY.md](SECURITY.md).

**Bugs and wishes go to [this repository's issues](https://github.com/BattleOnTheRock/VINCO/issues).** Only the newest version,
[VINCØ 1.0 Preview Alpha](https://github.com/BattleOnTheRock/VINCO/releases/latest), is supported: please check there first whether the bug still happens. Add the lines of
*SETTINGS › About › Copy for bug report* and the newest `VINCO/logs/VINCOHook_<date>_<time>.log`.

1. **Build and test before you send code.** Run
   `powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1` (build, CTest,
   install) and the Python checks in `tests/` with `python -I`. Say which ones you ran
   and whether you tested in game.
   A row marked Lab or in testing needs a script in the release test (`menu/release_rows.inc` or `menu/release_new.inc`):
   it reads what the row changed, takes a picture and puts it back. `tests/release_coverage_test.py` looks after it.
2. **New or unconfirmed game functions go behind [Lab].** Mark the row with `lab(...)`, describe the
   native (id, arguments, source) in the row text, and use `risky(...)` for anything that changes the
   save. Only remove the [Lab] marker after an in-game confirmation.
3. **No invented natives or offsets.** Every native id must exist in `data/natives-1794606036.json`;
   every RVA must be checked against code bytes before it is called. Say in the issue where you learned it: the
   thanks go into [CREDITS.md](CREDITS.md).
4. **Third-party data only with its source credited.** The picture and name library ships with the
   repository; every source is named with its licence in [NOTICE.md](NOTICE.md), and every file has a row in
   [licences.tsv](licences.tsv). New data needs both, and the tool that generates it; `python -I tools/check_licences.py` says
   what is missing. Never commit game files, dumps, saves or logs.
5. **Single-player only.** Nothing that touches online play.
6. **Style:** C++17, MSVC `/W4` clean, no new dependencies without discussion. Keep the UI code
   (`menu/vinco_ui.h`, `menu/hub_ui.h`) free of natives and memory access.
7. **Your contribution and the licence.** You stay the author of what you write. By sending it you confirm that it is your own work and that you may
   give it away, and you allow BattleOnTheRock to use, change and pass it on as a part of VINCØ, under the
   [licence of VINCØ](LICENSE.md) and under other terms, commercial licences included. This permission is free of charge, holds
   worldwide and without a time limit, and is not exclusive: you may use your own code anywhere else as you like. Show that you agree with the
   line `Signed-off-by: <your GitHub name>` in every commit.
8. **No code of others.** Do not send code copied or translated from another project, whatever its licence. Ideas and facts are fine: name where you
   learned them.
9. **Mods and the licence.** Built-in mods, examples and mods that contain our code or parts of the SDK carry the [licence of VINCØ](LICENSE.md). Give a mod of yours a file
   `LICENSE.md` with its address and the line that begins with "Required Notice:" when you pass it on.
