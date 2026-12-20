# VINCØ beta programme

Since 0.9.0 new versions can come out as **pre-releases** first, so testers can check them in the game before
everyone gets them. Being a tester is free and needs no sign-up.

## How to take part

1. Turn on **SETTINGS › System › Updates › Beta channel (pre-releases)**. With *Check for updates at start* or
   *Check for updates now*, the menu tells you when a pre-release is out. This is the menu's only network access:
   it reads GitHub's public release list and never downloads anything (see *Privacy and safety* in the README).
2. Download the pre-release from [GitHub Releases](https://github.com/BattleOnTheRock/VINCO/releases) (marked
   *Pre-release*) and install it with `install-vinco.ps1`, which keeps a backup of the version you have. Going back:
   `install-vinco.ps1 -Rollback` (both with the game closed).
3. Pick features from the wiki's **In-game test matrix**: each feature with a specification lists its test step by
   step, what must be true first and how to see it worked. Rows marked *Testing* or *Lab* need it most.
4. Report each result with the **Beta test result** form in the
   [issues](https://github.com/BattleOnTheRock/VINCO/issues/new/choose); add the diagnostic report from
   *SETTINGS › About › Diagnostic centre*.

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
