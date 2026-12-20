# Privacy and safety

- **One opt-in network access, nothing else.** Since 0.9.0 the menu has an **update check**, its only network
  code. It is **off by default**: only with *Check for updates at start* switched on, or when you press *Check for
  updates now* (*SETTINGS › System › Updates*), does it make one HTTPS request to GitHub's public release list of
  VINCØ (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). The request carries no data about you or your PC –
  a plain GET with the generic name `VINCO-update-check`; like every web request, GitHub sees your IP address. It
  reads only the version names, never downloads or installs anything, and the result goes into the log. There is
  **no telemetry**: logs and reports leave your PC only when you copy them yourself. `ViceHook.dll` has no network
  code. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **No personal data.** VINCØ reads the game's memory and its own files beside the menu; it does not read your
  documents, accounts or other programs. Logs record game and menu events, not your Windows user name or folders.
  *Copy for bug report* gives only versions, the game build, the layer's file name and the log's file name.
- **Everything stays on your PC.** Logs, settings, discovery lists and the save backups of the garage experiment
  (`saves.before-vinco-garage-<time>` beside your save folder) are written locally and never sent anywhere. The
  clipboard is only written when you click *Copy*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
