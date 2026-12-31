# VINCØ beta programme

VINCØ grows faster than one person can test it. Whoever plays with it and writes down what they saw decides what counts as
confirmed. Being a tester is free and needs no sign-up.

**Now:** **VINCØ 1.1 (version number 1.1.0) is the newest version**, the one to use and the one to test. It is partly
stable: much of it has **only run in an automatic test in the game** so far, bugs are to be expected, and you should back up your saves. **All versions before it
are outdated and superseded.** They get no more fixes, and we clearly advise against using them any longer
([why, and what to do](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.1.0.md#older-versions-are-outdated)). What 1.1 still has to show is in the
[roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#what-is-still-to-be-confirmed), what is new in it in [the release list](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.1.0.md), and where the mods are going in [MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md).

**What the beta channel is for:** you do not need it for 1.1, which is published for everybody. Between two releases there can
be test builds of the next version, which GitHub marks as *pre-release*. The beta channel tells you about those. The version for everybody
is always the one marked *Latest* in the [list of releases](https://github.com/BattleOnTheRock/VINCO/releases).

## How to take part

1. Turn on **SETTINGS › System › Updates › Beta channel (pre-releases)**. With *Check for updates at start* or
   *Check for updates now*, the menu then also tells you when a test build newer than your version is out. This check sends nothing about you:
   it reads GitHub's public release list and never downloads anything (see [Privacy and safety](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md#privacy-and-safety)).
2. Download [1.1](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0), or a newer test build from the
   [list of releases](https://github.com/BattleOnTheRock/VINCO/releases), and install it with `install-vinco.ps1`, which keeps a backup of the version you have. Going back:
   `install-vinco.ps1 -Rollback` (both with the game closed).
3. Open **SETTINGS › About › Test list for testers**: every row not confirmed in game yet, with what to check, and
   *Works*, *Does not work* or *Skipped* per row (kept in `VINCO_TestResults.ini`). Rows marked *[log proof]* did
   something in this session that only shows when they work: check them first. The wiki's **In-game test matrix**
   has the specified features step by step.
4. **Let the script test:** the *test version*, a download of its own, tries the menu and every Lua mod by itself; with the *mod tests* the normal version
   tries its Lua mods. What each does, how to install, start and remove it: **[Tests in the game](https://github.com/BattleOnTheRock/VINCO/blob/main/tests-in-game/README.md)**. In 1.0.0 it is still part of the menu: with Labs on, *SETTINGS › Release test*. It takes over an
   hour for everything; you can also choose single parts. **Make a save of your own first and load it again afterwards:** the police may arrest
   you during the test, and that costs money of your story. The result is `report.html` in a folder of its own in `mods\VINCO\logs`.
   **Send us** the newest `VINCOHook_<date>_<time>.log`, and `report.html` and `mod-values.tsv` from that folder, as a zip in the form *Beta test result*. Please
   not `game-lists.tsv`, `talk.tsv` and `voices.tsv`: they hold words of the game. Step by step: [the release page](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.1.0.md#help-us-let-the-game-test-itself).
5. **Write the test report** (last row group of the test list): it writes `VINCO-Test-<date>_<time>.md` into
   `mods\VINCO\logs` and copies it to the clipboard – version, layer, game build, your results, the proving log lines and the diagnostic
   report, with paths and your Windows user name replaced. This report is not sent by itself: paste it into the **Beta test result**
   form in the [issues](https://github.com/BattleOnTheRock/VINCO/issues/new/choose) yourself (read it first).

If you agreed to **test reports**, a short report of fixed codes reaches us by itself when a fault happened, during the first 7 days after a release. It is no log:
please attach the log to an issue as before. What you saw still helps us most. What is in them, and how to switch them off: [privacy notice](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/PRIVACY.md).
Before you say yes you can look at what would be sent: *SETTINGS › System › Test reports › Show what would be sent*.

## What to look at

A good test is a small one: one mod, one thing, ten minutes. **Keep a save of your own first.**

| Look at | Because the automatic test cannot tell |
|---|---|
| does it feel right? | too often, too rarely, too hard, in the wrong moment |
| people and cars it makes | they stand on the ground, look the right way, drive on roads, and go away again |
| what stands on the screen | nothing lies on something else, also at the wheel, at night, in a talk and on a wide screen |
| the edges | die in the middle of it, load a save, switch it off, start a mission, get into a car, wait in the pause menu |
| two mods at once | two that talk to people, two that want the same key, two jobs |
| after a restart | what you set is still there, what was going on is over or goes on cleanly |

**Mods from others** have a page *What it may do* in *MODS › Library*. Please try both answers: with everything allowed, and with one point refused. The mod should say what does not work, and go on.

**Profiles** (*MODS › Library › Profiles*): use one, play a minute, *Undo the last one*. Everything has to be as it was.

**When the game does not start any more:** hold **Backspace** while the mods are loaded. Mods from others then stay off for this start. After two starts that end within a minute this happens by itself.

## Which log lines to send

The log is the newest `VINCOHook_<date>_<time>.log` in `mods\VINCO\logs`. These lines say most:

| Lines with | tell |
|---|---|
| `lua: Lua mod` | which mod runs, waits or was turned off, and why. The two or three lines behind it are the way to the fault |
| `needs`, `waits for`, `is there twice`, `does not get along with` | what the mod loader decided |
| `lua: safe start` | that mods from others stayed off, and why |
| `the player has not allowed` | a function was refused |
| `lua: Profile` | what a profile changed |
| `release test` | the result of each case of the automatic test, in the test version |
| `mod tests:` | the result of each mod that was tested in the normal version |
| `faulted in the game`, `not called any more` | a function of the game that stumbled |

*MODS › Library › Check and tools › Write a mod report* puts the states, errors and last lines of all mods into `VINCO_ModReport.txt`, without a private path. **Read what you send**, and take out what is nobody's business.

## What happens with the results

- A feature that works as its specification says, confirmed by a tester or the maintainer, is marked *confirmed in
  game* and moves to **Stable**; the regression test then keeps it that way.
- A failure gets the labels `beta` and `bug`, and the feature stays *Testing* until it is fixed.
- Testers who sent results are thanked by name (GitHub name) in the release notes, unless they ask not to be.

## Rules

- Back up your saves and your mods folder. 1.1 and all test builds are not finished.
- Single-player only.
- Never pay for VINCØ or for access to a test build: every version is free on GitHub, for every use that is not commercial
  ([licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md)).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
