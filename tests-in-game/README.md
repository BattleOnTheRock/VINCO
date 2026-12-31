# Tests in the game

[← VINCØ](../README.md) · [Being a tester](../docs/BETA.md) · [How a test is written](../docs/mod-tests.md)

VINCØ can check itself while the game runs. The scripts for it are **not in the normal version** any more: whoever only plays does not need them, and some of them do things a virus scanner looks at twice,
such as taking pictures of the game's window and pressing keys. Nothing of it is secret: every file is in this repository, and this page says what it does.

**You only want to play?** Then you need nothing from this page.

## Which one do I need?

| | Mod tests | Test version |
|---|---|---|
| File on the [release page](https://github.com/BattleOnTheRock/VINCO/releases) | `VINCO-<version>-mod-tests.zip` | `VINCO-<version>-test-version.zip` |
| What it is | the tests of the built-in Lua mods, text files only, as an addition to the normal version | VINCØ once more, with the whole Release test in its menu |
| Where in the menu | *SETTINGS › Mod tests* | *SETTINGS › Release test*, while *Labs* is on |
| What it tests | each built-in mod and each part of Better Life, alone | also the rows of the menu, the studios, the displays, the phone, the prisons, and the questions only the game can answer |
| Takes pictures of the game's window | no | yes |
| Presses keys, moves the mouse, drives | no | yes |
| For | trying one mod after a change, or helping for some minutes | a whole test run, hands off |

Both files belong to exactly one version. Take them from the same release page as your VINCØ.

## Before you begin

1. **Save your game in a slot of its own**, and best copy your saves as well. The tests never write into a save you made by hand and never load one. But the game may save by itself meanwhile, and that
   automatic save can hold what a test left: a changed clock, or money from a test the game was closed in.
2. Close the game before you copy files.
3. Stand outside, on foot, at a quiet place with some room round you.

## Mod tests, with the normal version

**Install:** unzip `VINCO-<version>-mod-tests.zip` and copy what is in its folder `mods` into the mods folder of your layer (VODKA: the folder `mods` beside `vodka.exe`). Only files named `test.lua` or
`..._test.lua` are added, each beside the mod it belongs to.

**Switch on:** *SETTINGS › Mod tests › Mod tests*. The switch is off after every start of the game, and you can turn it on and off while you play. Without the files, or with those of another
version, the page says so and nothing runs. VINCØ compares every test with a checksum that was built into it: a file that is not one of ours, or was changed, is not run. Nothing is loaded from the net.

**One test:** under *One mod alone*, press **TEST** at the mod.

**All of them:** press **START** at *Run all mod tests*. They run one after the other, which can take the better part of an hour.

While a test runs your own mods stand aside, and the mod under test begins with empty settings and pretended money. You cannot be hurt. Hold **Backspace** for one second to stop. At the end your
mods, their settings and what they had saved are back; if the game closes in between, that happens at the next start.

**Results:** on the same page, in the log, and in `mods\VINCO\logs\mod-tests-<date>_<time>.txt`. `LOOK` means that a person has to look, `SKIP` that it could not run.

## The test version

**Install:** it is a whole VINCØ and takes the place of the normal one, your settings stay. Unzip `VINCO-<version>-test-version.zip` and run in that folder, with the game closed:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\mods"
```

Or copy everything in its folder `mods` into your mods folder. Properties › Details of `VINCO.asi` then says *test version*, and so does the first part of the log.

**Switch on:** *SETTINGS › Labs*, then open *SETTINGS › Release test*.

**One part:** switch off what you do not want under *What runs*, then press **START**. Many parts take one to six minutes. Or name parts in a file, see below.

**Everything:** press **START** at *Run all tests, one after the other*. That takes about two and a half hours. **ALL** also does what can change your story: a part on your gun, and a real arrest.

**A round:** *Round A* and *Round B* ask the questions only the running game can answer, in blocks of at most 25 minutes, and go on where they stopped, also after a crash. *Round C* leads you
through the few steps that need a person.

**Without a key:** put a text file `VINCO_ReleaseTest.txt` into `mods\VINCO` before the game starts, with the words of the parts in it, for example `round-a` or `mods:rides,conversations`. The test begins once you
have stood in the game for 25 seconds, and the file is deleted, so it happens once. [All words](../docs/mod-tests.md#starting-the-release-test-by-itself).

**What it does meanwhile**

- It takes pictures of the game's window, only while the game is in front. They stay on your PC, in `mods\VINCO\logs`.
- It presses keys and moves the mouse for some parts, so keep your **hands off**. Hold **Backspace** for one second to stop.
- It teleports you, drives, makes cars and people, changes clock and weather, and gives and takes stars. All of it is put back at the end, and you stand where you began.
- It ends by itself when a mission begins, when the game loads, or when you die.
- Afterwards **load your own save**. Do not go on from the automatic one.

**Results:** in `mods\VINCO\logs` a folder `release-test-<date>_<time>` with `report.html`, the pictures and `mod-values.tsv`, and the log beside it.

## Telling us

Nothing is sent by itself. Put these files into a zip and attach it to the form [Beta test result](https://github.com/BattleOnTheRock/VINCO/issues/new/choose):

| From | File |
|---|---|
| both | the newest `VINCOHook_<date>_<time>.log` in `mods\VINCO\logs` |
| the mod tests | `mod-tests-<date>_<time>.txt` beside it |
| the test version | `report.html` and `mod-values.tsv` from the newest folder `release-test-<date>_<time>` |

Say which graphics card you have, Windows or Linux, and the size of your screen. If the game crashed, say what you saw last. Look through the files before you send them. Please leave out `game-lists.tsv`, `talk.tsv` and
`voices.tsv`: they hold words of the game. We need a picture only when something on it looks wrong.

## Taking everything away again

- **Mod tests:** turn the switch off. To remove the files, close the game and delete every `test.lua` and `*_test.lua` in the folders of our mods in `mods\scripts`, or install the normal version once more with
  `install-vinco.ps1`, which clears them away. Left there they do nothing.
- **Test version:** install the normal version of the same number over it in the same way, or go back with `install-vinco.ps1 -Mods "<your layer>\mods" -Rollback`. Copied by hand, some test files stay behind; they do nothing either.
  Did the game close in the middle of a test? Then start the test version once more and wait until you stand in the game, so that it can put everything back, and change over after that.
- **Results:** delete the folders `release-test-...` and the files `mod-tests-...` in `mods\VINCO\logs`, and `VINCO_TestRounds.txt` in `mods\VINCO`.

## When a virus scanner complains

The test version is the likelier one to be reported, because of the pictures and the keys. The normal version has no pictures of the window, no measurements and none of the test scripts. It still presses a key
of the game for you in a few places, such as closing the pause menu or taking out the phone. We cannot promise what a scanner says about either. Please do not switch your scanner off for us: compare the file with
`SHA256SUMS.txt` on the release page, or [build it yourself](#building-both).

## Building both

```powershell
powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1        # the normal version, with all checks: package\bin
powershell -ExecutionPolicy Bypass -File tools\build-test-version.ps1   # behind it, the test version: package-test\bin
```

Both come from the same source. The only difference is the CMake option `VINCO_TEST_VERSION`, which is off by itself: on, `VINCO.asi` gets the Release test (`menu/release_test.inc` and what it includes), and the package gets the tests of the mods
and the part *Game probe* of Better Life. The tests lie beside their mods in [`mods-builtin/scripts`](../mods-builtin/scripts), so that a change of a mod and of its test are one change. `tools/make_release.py` packs the files of a release and
stops when a test is in the normal one.
