# Security policy

## Supported versions

| Version | Supported |
|---|---|
| The newest release, [VINCØ 1.1](https://github.com/BattleOnTheRock/VINCO/releases/latest) (version number 1.1.0), and the current `main` branch | yes |
| Every version before it, 0.3.4 to 1.0.0 | no: outdated and superseded, no more fixes, please do not use them any longer |
| Any copy from somewhere else | no |

VINCØ supports one game build: GTA VI Xbox Series 1.0.2.1 (PE timestamp 1794606036).

## Report a vulnerability privately

**Do not open a public issue for a security problem.** Use GitHub's private reporting instead:
[Report a vulnerability](https://github.com/BattleOnTheRock/VINCO/security/advisories/new) (tab *Security*, button
*Report a vulnerability*). Only the publisher of this repository sees the report.

Please include:

- what is affected (file, row or feature) and what an attacker could do;
- the steps to reproduce it, and the VINCØ version (*SETTINGS › About › Copy for bug report*);
- whether the problem is already public.

Reports are read and answered as soon as possible; VINCØ is a free hobby project, so there is no fixed response
time. Please give a reasonable time for a fix before you publish anything.

## What counts as a security problem

- code from outside running on your PC: a way out of the Lua sandbox, a crafted settings, name list or picture file
  that makes the menu or VINCOHook run code or write outside its folders;
- leaks of personal data: anything that reads or sends personal information, or puts it into logs or the text of
  *Copy for bug report*;
- a file in the mods folder that makes the menu start a program;
- a mod that is taken for one of VINCØ's own without being it;
- anything that lets the menu reach online play;
- problems in the build and setup scripts (for example a download that is not checked).

Not a security problem: game crashes, rows that do not work, or cheating in your own offline story game. Please
report those as a normal [issue](https://github.com/BattleOnTheRock/VINCO/issues).

## Stay safe

- Get VINCØ only from this repository: its source, or the zip on its
  [Releases](https://github.com/BattleOnTheRock/VINCO/releases) page with `SHA256SUMS.txt`. A `VINCOHook.dll` or
  `VINCO.asi` offered somewhere else is not from us. How to check a download, from the next version on also where it was built:
  [Check the download](docs/INSTALL.md#check-the-download).
- VINCØ can compare its files with the signed list of its release (asked once for each version; *SETTINGS › System › Check the files again*). That finds damaged, swapped
  and added files. It does not find a menu that was forged as a whole, because that one would do the checking: for this, compare the checksum of the zip.
- Check the picture and name library against [LIBRARY-SHA256SUMS.txt](LIBRARY-SHA256SUMS.txt), and the data of others
  against the checksums in [NOTICE.md](NOTICE.md) (it prints them for the lists that VINCØ includes as a whole).
- `.asi` plugins and Lua mods from other people run on your PC: install only those you trust.
