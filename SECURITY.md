# Security policy

## Supported versions

| Version | Supported |
|---|---|
| The current `main` branch of this repository | yes |
| Anything older, and any copy from somewhere else | no |

VINCØ supports one game build: GTA VI Xbox Series 1.0.2.1 (PE timestamp 1794606036).

## Report a vulnerability privately

**Do not open a public issue for a security problem.** Use GitHub's private reporting instead:
[Report a vulnerability](https://github.com/BattleOnTheRock/VINCO/security/advisories/new) (tab *Security*, button
*Report a vulnerability*). Only the publisher of this repository sees the report.

Please include:

- what is affected (file, row or feature) and what an attacker could do;
- the steps to reproduce it, and the VINCØ version (*SYSTEM › About › Copy for bug report*);
- whether the problem is already public.

Reports are read and answered as soon as possible; VINCØ is a free hobby project, so there is no fixed response
time. Please give a reasonable time for a fix before you publish anything. VINCØ is independent of ViceHook: do not
send VINCØ security reports to ViceHook or its author.

## What counts as a security problem

- code from outside running on your PC: a way out of the Lua sandbox, a crafted settings, name list or picture file
  that makes the menu or ViceHook run code or write outside its folders;
- leaks of personal data: anything that reads or sends personal information, or puts it into logs or the text of
  *Copy for bug report*;
- anything that lets the menu reach online play;
- problems in the build and setup scripts (for example a download that is not checked).

Not a security problem: game crashes, rows that do not work, or cheating in your own offline story game. Please
report those as a normal [issue](https://github.com/BattleOnTheRock/VINCO/issues).

## Stay safe

- Get VINCØ only from this repository: its source, or the zip on its
  [Releases](https://github.com/BattleOnTheRock/VINCO/releases) page with `SHA256SUMS.txt`. A `ViceHook.dll` or
  `ViceMenu.asi` offered somewhere else is not from us.
- Check the picture and name library against [LIBRARY-SHA256SUMS.txt](LIBRARY-SHA256SUMS.txt) and the checksums in
  the README.
- `.asi` plugins and Lua mods from other people run on your PC: install only those you trust.
