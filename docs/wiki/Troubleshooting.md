# Troubleshooting

Where the logs are, what to try first, and short answers to common questions.

## Logs and troubleshooting

Every game start writes a new set of logs to `mods\VINCO\logs`, named with the start time: `VINCOHook_<date>_<time>.log`,
`VINCO_Discovery_…` and others. Look into the newest `VINCOHook_…` log first if something does not work, and attach it to an
**[issue](https://github.com/BattleOnTheRock/VINCO/issues)**. *SETTINGS › About › Copy for bug report* puts the versions, game build and layer on the clipboard.

**Look through a log before you attach it: issues are public.** Paths in it have `<user>` in place of your Windows user name. The other folder names stay,
and Lua mods by others write what they like. Your layer's own files, such as VODKA's `crashes.log`, are not ours; there your name may well be in a path.

- **The menu does not open:** `VINCOHook.dll` must be in your layer's mods folder, with the folder `VINCO` beside it, and the layer must have mods switched on. The
  log says which game build was found; it has to be 1794606036. No new log at all: the layer did not load `VINCOHook.dll`.
- **You did not accept the licence:** the menu and the mods stay off then. The menu key (F4, or **B** on keyboards without F keys) shows the window again.
- **A message at the start:**

  | It says | What to do |
  |---|---|
  | the old version was loaded first | start the game once more. That start only switched the old version off |
  | another hook (`ViceHook.dll`) is already in this game | only one can run: take one of the two out of the mods folder <!-- old names on purpose --> |
  | the folder `VINCO` is missing beside `VINCOHook.dll` | copy the whole `mods` folder of the download again |
  | `VINCOHook.dll` and `VINCO.asi` are from different versions | the same: copy the whole folder, not single files |
  | a plugin was made for ViceHook | it does not run with VINCØ, see [INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#other-hooks-and-plugins) |

- **A row does nothing:** many [Lab] rows are untested; the log line of the row says what the game answered.
- **A native faulted:** VINCOHook catches the fault and stops calling that native after three faults in a row for
  the rest of the session. The log names the native and the place.
- **The menu is gone in the middle of a game:** a message names the key that loads it again (Insert). Please send the log.
- **The game crashed:** if there is a file `VINCO_crash_…` in `mods\VINCO\logs`, please attach it together with the log; *SETTINGS › About › Diagnostic centre
  and rollback* shows it. Older versions never got to write one under VODKA. 1.0.0 does it another way, which only a real crash can prove. Your layer may have
  a crash file of its own; VODKA calls it `crashes.log`.
- **A Lua mod does nothing or shows an error:** *MODS › Library › Problems* names it. While Labs is locked or an old single mod of
  the same kind is on, a part of *Better Life* stays off.
- **A row is grey:** its description says why, for example another game build, Labs locked, or nothing found to act on.
- **Your settings are gone after an update from 0.10.0 or older:** they are copied at the first start of 1.0.0. The log says what was taken over; the old
  files are still in `mods`.
- **Something went wrong after an update:** go back with `install-vinco.ps1 -Rollback` ([INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#go-back)).

What is known not to work is in [KNOWN-ISSUES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md).

## FAQ

**Which game version?** Build 1.0.2.1 of GTA VI on PC, story mode. On other builds the menu says so and switches off what it
cannot check.

**Do I need a layer?** Yes. VINCØ runs inside a layer that starts the game on PC and loads mods from a folder, see
[INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#compatibility).

**Does it work online?** No. VINCØ is for single-player only.

**Which version should I take?** The newest one, [1.0 Preview Alpha](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.0.0). It is not finished, so
expect bugs. All versions before it are outdated and superseded: they get no more fixes, and we clearly advise against using them any longer.
[INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#update) says how to replace one.

**Is it safe for my save?** Rows that can change the rest of the playthrough are marked *risky* and ask first; the menu warns
when the game saves with Lua mods on. Keep a copy of your save before you try Lab rows or new mods.

**Does it send anything?** No. There is one update check, off by default, see
[Privacy and safety](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md#privacy-and-safety).

**Why are most mods marked untested?** They pass the automatic tests, but nobody has watched them for long in the game. That is
what the mark says; it goes away when somebody has seen it work.

**Can I use my own Lua mods, or those of others?** Yes: a folder in `mods\scripts` with `main.lua` and `manifest.ini`. How to
write one: [lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md).

**Can I use other `.asi` plugins?** Those made for VINCØ, in `mods\VINCO\plugins`. Plugins made for ViceHook need ViceHook and do not run with 1.0.0.

**Does it cost anything?** No. If you paid for it, you were deceived.

**May I use it on my server, sell it or put it behind a paywall?** Not without permission: the [licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md) excludes every commercial use.
[In plain words](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md), with examples and how to ask.

**May I show it in videos and streams?** Yes, also when you earn money with the platform's advertising.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
