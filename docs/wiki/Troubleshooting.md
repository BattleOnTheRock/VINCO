# Troubleshooting

Every game start writes a new set of logs to `<mods folder>\ViceLogs\`, named with the start time:
`ViceHook_<date>_<time>.log`, `ViceConsole_…`, `ViceHook_Discovery_…`. Look there first if something does not work,
and attach the newest `ViceHook_…log` to an issue **[here](https://github.com/BattleOnTheRock/VINCO/issues)** (not at ViceHook). *SETTINGS › About › Copy for bug
report* puts the versions, game build and layer on the clipboard.

- **The menu does not open:** check that `ViceHook.dll` and `ViceMenu.asi` are both in the mods folder, and that
  *SETTINGS › About* (or the log) shows game build 1794606036.
- **A row does nothing:** many [Lab] rows are untested; the log line of the row says what the game answered.
- **A native faulted:** ViceHook catches the fault and stops calling that native after three faults in a row for
  the rest of the session. The log names the native.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
