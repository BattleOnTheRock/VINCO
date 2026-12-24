# VINCØ beta programme

VINCØ grows faster than one person can test it. Whoever plays with it and writes down what they saw decides what counts as
confirmed. Being a tester is free and needs no sign-up.

**Now:** **VINCØ 1.0 Preview Alpha (version number 1.0.0) is the newest version**, the one to use and the one to test. It is not
finished: much of it has **only run in an automatic test in the game** so far, bugs are to be expected, and you should back up your saves. **All versions before it
are outdated and superseded.** They get no more fixes, and we clearly advise against using them any longer
([why, and what to do](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.0.0.md#older-versions-are-outdated)). What 1.0 Preview Alpha still has to show is in the
[roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#what-is-still-to-be-confirmed), what is new in it in [the release list](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.0.0.md), and where the
mods are going in [MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md).

**What the beta channel is for:** you do not need it for 1.0 Preview Alpha, which is published for everybody. Between two releases there can
be test builds of the next version, which GitHub marks as *pre-release*. The beta channel tells you about those. The version for everybody
is always the one marked *Latest* in the [list of releases](https://github.com/BattleOnTheRock/VINCO/releases).

## How to take part

1. Turn on **SETTINGS › System › Updates › Beta channel (pre-releases)**. With *Check for updates at start* or
   *Check for updates now*, the menu then also tells you when a test build newer than your version is out. This is the menu's only network access:
   it reads GitHub's public release list and never downloads anything (see [Privacy and safety](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md#privacy-and-safety)).
2. Download [1.0 Preview Alpha](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.0.0), or a newer test build from the
   [list of releases](https://github.com/BattleOnTheRock/VINCO/releases), and install it with `install-vinco.ps1`, which keeps a backup of the version you have. Going back:
   `install-vinco.ps1 -Rollback` (both with the game closed).
3. Open **SETTINGS › About › Test list for testers**: every row not confirmed in game yet, with what to check, and
   *Works*, *Does not work* or *Skipped* per row (kept in `VINCO_TestResults.ini`). Rows marked *[log proof]* did
   something in this session that only shows when they work: check them first. The wiki's **In-game test matrix**
   has the specified features step by step.
4. **Let the script test:** with Labs on, *SETTINGS › Release test* tries the menu and every Lua mod by itself. It takes over an
   hour for everything; you can also choose single parts. **Make a save of your own first and load it again afterwards:** the police may arrest
   you during the test, and that costs money of your story. The result is `report.html` in a folder of its own in `mods\VINCO\logs`.
   **Send us** the newest `VINCOHook_<date>_<time>.log`, and `report.html` and `mod-values.tsv` from that folder, as a zip in the form *Beta test result*. Please
   not `game-lists.tsv`, `talk.tsv` and `voices.tsv`: they hold words of the game. Step by step: [the release page](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.0.0.md#help-us-let-the-game-test-itself).
5. **Write the test report** (last row group of the test list): it writes `VINCO-Test-<date>_<time>.md` into
   `mods\VINCO\logs` and copies it to the clipboard – version, layer, game build, your results, the proving log lines and the diagnostic
   report, with paths and your Windows user name replaced. Nothing is sent: paste it into the **Beta test result**
   form in the [issues](https://github.com/BattleOnTheRock/VINCO/issues/new/choose) yourself (read it first).

## What happens with the results

- A feature that works as its specification says, confirmed by a tester or the maintainer, is marked *confirmed in
  game* and moves to **Stable**; the regression test then keeps it that way.
- A failure gets the labels `beta` and `bug`, and the feature stays *Testing* until it is fixed.
- Testers who sent results are thanked by name (GitHub name) in the release notes, unless they ask not to be.

## Rules

- Back up your saves and your mods folder. 1.0 Preview Alpha and all test builds are not finished.
- Single-player only.
- Never pay for VINCØ or for access to a test build: every version is free on GitHub, for every use that is not commercial
  ([licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md)).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
