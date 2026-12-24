# Privacy and safety

- **One opt-in network access, nothing else.** Since 0.9.0 the menu has an **update check**, its only network
  code. It is **off by default**: only with *Check for updates at start* switched on, or when you press *Check for
  updates now* (*SETTINGS › System › Updates*), does it make one HTTPS request to GitHub's public release list of
  VINCØ (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). The request carries no data about you or your PC –
  a plain GET with the generic name `VINCO-update-check`; like every web request, GitHub sees your IP address. It
  reads only the version names, never downloads or installs anything, and the result goes into the log. There is
  **no telemetry**: logs and reports leave your PC only when you copy them yourself. `VINCOHook.dll` has no network
  code. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **No personal data.** VINCØ reads the game's memory, its own files in the mods folder and, for 3D pictures, the models in
  your copy of the game; it does not read your documents, accounts or other programs. **One exception that only you switch on**, your own radio (off at first): it reads the music files in
  the folder you give it, or asks Windows what your player is playing and moves that player's volume. None of it is sent anywhere; the log names only a song file that cannot be played ([radio.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/radio.md)). Logs record
  game and menu events and the path of your mods folder. In that path `<user>` stands in place of your Windows user name; the other folder names stay, and Lua
  mods by others write what they like. So **look through a log before you attach it** to a public issue. *Copy for bug report* gives only versions, the game
  build, the layer's file name, how many functions of the game and hooks the menu could use, with the names of those it could not, and the file names of the log and of the
  last crash report.
- **Everything stays on your PC.** Logs, settings, discovery lists and the copies of your saves that the menu makes before it changes money or garages
  (`saves.before-vinco-<what>-<time>` beside your save folder) are written locally and never sent anywhere. The
  clipboard is only written when you click a row that says so, such as *Copy* or *Write the test report*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
