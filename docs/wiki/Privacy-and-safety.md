# Privacy and safety

- **Two network accesses, both only if you want them.** The first is the **update check**. It is **off by default**: only with *Check for updates at start* switched on, or when you press *Check for
  updates now* (*SETTINGS › System › Updates*), does it make one HTTPS request to GitHub's public release list of
  VINCØ (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). The request carries no data about you or your PC –
  a plain GET with the generic name `VINCO-update-check`; like every web request, GitHub sees your IP address. It
  reads only the version names, never downloads or installs anything, and the result goes into the log. The second is the
  **test reports**, see the next point. Without your yes no log and no report leaves your PC, unless you copy it yourself. `VINCOHook.dll` has no network
  code. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **Test reports, only after your yes.** A preview version asks at the start of the game: *Yes*, *No* (then it asks again at the next start) or *Don't ask again*. A finished
  release never asks; there it is off until you switch it on. After a yes, a short report goes to our server at the next start of the game when a fault happened, only
  during the first 7 days after a release.
  - **What is in it:** fixed codes only: kind and place of the fault, the last 30 steps before it, the situation in steps (in a car, mission, weather), versions and which of our mods were on.
  - **What we do not get:** logs, names, anything you typed, folder paths, places on the map, your PC's hardware, an identifier. The server necessarily sees your IP address while a report arrives; we do not store it.
  - **Where and how long:** with Cloudflare, possibly outside the EU. The server only adds up and keeps a few examples for each fault; all of it is deleted 180 days after the release.
  - **Your control:** switch it off, or read word for word what would be sent and what was sent: *SETTINGS › System › Test reports*. Everything about it: [privacy notice](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/PRIVACY.md).
- **No personal data on purpose.** VINCØ reads the game's memory, its own files in the mods folder and, for 3D pictures, the models in
  your copy of the game; it does not read your documents, accounts or other programs. **One exception that only you switch on**, your own radio (off at first): it reads the music files in
  the folder you give it, or asks Windows what your player is playing and moves that player's volume. None of it is sent anywhere; the log names only a song file that cannot be played ([radio.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/radio.md)). Logs record
  game and menu events and the path of your mods folder. In that path `<user>` stands in place of your Windows user name; the other folder names stay, and Lua
  mods by others write what they like. So **look through a log before you attach it** to a public issue. *Copy for bug report* gives only versions, the game
  build, the layer's file name, how many functions of the game and hooks the menu could use, with the names of those it could not, and the file names of the log and of the
  last crash report.
- **Everything else stays on your PC.** The logs do too. Settings, discovery lists and the copies of your saves that the menu makes before it changes money or garages
  (`save-copies` in VINCØ's own folder, the newest ten) are written locally and never sent anywhere, with or without test reports. The
  clipboard is only written when you click a row that says so, such as *Copy* or *Write the test report*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
