# VINCØ beta programme

Since 0.9.0 new versions can come out as **pre-releases** first, so testers can check them in the game before
everyone gets them. Being a tester is free and needs no sign-up.

**Now:** **0.9.0 is the stable release.** **0.10.0 (2026-12-20) is the first pre-release** for testers: it adds five
built-in Lua mods (Photo mode, Train driver, Street race, World events, Hardcore) that are **untested in game**. Pre-
releases come with the daily update (see the [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md)); where the mods are going is in
[MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/MOD-PLANS.md).

## How to take part

1. Turn on **SETTINGS › System › Updates › Beta channel (pre-releases)**. With *Check for updates at start* or
   *Check for updates now*, the menu tells you when a pre-release is out. This is the menu's only network access:
   it reads GitHub's public release list and never downloads anything (see *Privacy and safety* in the README).
2. Download the pre-release from [GitHub Releases](https://github.com/BattleOnTheRock/VINCO/releases) (marked
   *Pre-release*) and install it with `install-vinco.ps1`, which keeps a backup of the version you have. Going back:
   `install-vinco.ps1 -Rollback` (both with the game closed).
3. Open **SETTINGS › About › Test list for testers**: every row not confirmed in game yet, with what to check, and
   *Works*, *Does not work* or *Skipped* per row (kept in `ViceMenu_TestResults.ini`). Rows marked *[log proof]* did
   something in this session that only shows when they work: check them first. The wiki's **In-game test matrix**
   has the specified features step by step.
4. **Write the test report** (last row group of the test list): it writes `ViceLogs\VINCO-Test-<date>_<time>.md` and
   copies it to the clipboard – version, layer, game build, your results, the proving log lines and the diagnostic
   report, with paths and your Windows user name replaced. Nothing is sent: paste it into the **Beta test result**
   form in the [issues](https://github.com/BattleOnTheRock/VINCO/issues/new/choose) yourself (read it first).

## What happens with the results

- A feature that works as its specification says, confirmed by a tester or the maintainer, is marked *confirmed in
  game* and moves to **Stable**; the regression test then keeps it that way.
- A failure gets the labels `beta` and `bug`, and the feature stays *Testing* until it is fixed.
- Testers who sent results are thanked by name (GitHub name) in the release notes, unless they ask not to be.

## Rules

- Back up your saves and your mods folder. Pre-releases are not finished.
- Single-player only.
- Never pay for VINCØ or for access to a pre-release: every version is free on GitHub.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
