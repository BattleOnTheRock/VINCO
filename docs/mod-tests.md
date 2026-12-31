# Tests of the Lua mods

[← VINCØ](../README.md) · [How to write a mod](lua-api.md)

Every built-in mod and every part of Better Life has a `test.lua` beside its `main.lua`. **What a mod can do gets its test in the
same change**; a mod without one fails `modtest`. The same file runs twice:

* **Without the game**: `build/Release/modtest.exe mods-builtin/scripts <work folder> [mod or part] [-v] [-frame 35-150] [-imperial] [-slow]` runs all of them in a
  few seconds with the real host, a small stand-in world and a clock of its own. It is part of `ctest`. `-imperial` answers in feet and miles (`ctest` runs both), `-slow` takes 0.6 s for each thing that is made. `-frame` makes the frames uneven, as
  the game does: a test that passes only with 50 ms a frame waits too tightly.
  `vh.goods` gives a short made-up list there (`tests/sample_goods.h`).
* **In the game, test version**: SETTINGS > Release test > "Lua mods". One after the other and alone, with an empty store; the player's own
  mods, stores and money stand aside. Results go into the log and `report.html`, everything the mod did into `mod-values.tsv`.
* **In the game, normal version**: SETTINGS > Mod tests, a switch that is off at every start. The tests are not in the normal package but in a download of their own, and only those of this
  version run. The part *Game probe*, pictures and pressed keys are left to the test version. Results go into the log and `mod-tests-<date>_<time>.txt`.

Which of the two a tester needs, and how to install and remove them: [Tests in the game](../tests-in-game/README.md).

## Starting the release test by itself

Everything from here to *Your own mod* is about the **test version** (`-DVINCO_TEST_VERSION=ON`, `tools/build-test-version.ps1`). The normal version does not read these files and leaves them alone.

Put a file `VINCO_ReleaseTest.txt` beside the menu (`mods\VINCO`) before the game starts: once you have stood in the game for 25 seconds, the test
begins without a key, and the file is deleted, so it happens once. `all` in it runs everything, also what changes the save. Words
separated by spaces run only these parts:

| Word | What runs |
|---|---|
| `newest` | the newest functions, all of them |
| `clothes` | of these only what needs clothes: what everybody wears, a jacket, rain, a night in the rain, a car that dries you, a police uniform from afar and close by |
| `cars` | the game's own lists, the parts of the car, and pictures of the vehicle studio from the driver's seat |
| `mirror`, `mirrorwide` | the real mirrors, or only the interior one |
| `mirrorcompare` | the reflection of the real mirror against the game's own mirror picture (*Real mirror: picture*), about five minutes: standing, in the evening, driving, after the menu; it says KEEP, REMOVE or LOOK |
| `mirrorhold` | the real mirror while driving, its place reckoned ahead against set in every picture (*Real mirror: steadying*), about six minutes: noon, evening, the camera swung, night, faster; from pictures of the rim it says how far it shakes, and KEEP, REMOVE or LOOK |
| `callcount` | counts for twenty seconds each in front of a shop and a flat which natives the game's own scripts call, in how many frames, and in how many of the frames that the hook's own two ways into a tick leave out; about a minute |
| `review` | switches Labs off for seven seconds and looks whether *Silent footsteps* and *Vignette and screen effects off* still hold |
| `standing` | spawns seven things through the libraries, on level ground and before a slope, and measures the gap under each after one and three seconds; a picture of each; at most five minutes |
| `snow` | writes the kind of the game's own snow cover, which is always 0, as 3, as 2 and as 0 again, with a wide picture and one of the ground each time; under two minutes; calls and saves nothing |
| `nearest` | *Get into the closest vehicle* with two cars of the test, one of them driven: which seat it takes, and how far the closest free wheel was; under a minute |
| `borrowed` | plays somebody else for a few seconds and opens the pause menu in the place of the game's page for saving: does it close, are you yourself again, is it said, and does it stay open in your own body; nothing is saved by hand; only when asked for by name; under two minutes |
| `radioheard` | your own radio at the wheel with tones too soft to be heard, by measured values: plays, a step quieter, turned down while a question is up, still outside the car, on again at its place, another station and back, off and on; before that how loud the game is with its own radio asked to go off and on; under two and a half minutes |
| `horn` | the horn of the menu, short, twice and long, from the seat, while getting out and from beside the car: how loud the game is before, meanwhile and after it, as Windows' mixer says; under two minutes |
| `hazards` | the blinkers of the menu: left, right, hazard lights, out of the car, and off; what the game says of each side, and eight pictures of the front with the hazard lights on; about a minute |
| `faults` | the steps and the situation a crash report and a fault report hold: the menu, a page, a row, into a car and out of it; held against what the game says; under two minutes; sends nothing |
| `sunset` | *Longer sunsets*: the hours of sunset and sunrise the game says with a picture of the sky at each side of it, how long a minute of the game takes before the window, in it, and after it, in the morning, and switched off in the middle; about three minutes |
| `carpictures` | *Pictures of your cars*: two cars of one model in red and blue, painted green, black and white, a motorbike and a lorry; you get out of each and stand some metres away, and the menu takes the picture by itself; whose it is, whether an old one stays until then, and the longest pause of the game with the copy and without; seven pictures in the folder of the run; under five minutes |
| `carmirror` | A measurement, no function: a second camera of the game's own mirror picture before a parked car while the view looks elsewhere; does the glass show the car, and is it still drawn when it is tiny or behind the camera; only when asked for by name; under two minutes |
| `fire` | *Fire modes*: a submachine gun is fired with the real mouse button on a quiet road, automatic, in bursts and in single shots, held long and clicked fast, also with frames made slow; counted by the rounds that go out of the magazine. The mouse belongs to a question of a round, so by its word alone it is left out; about two minutes |
| `head` | A measurement, no function: two hats, two masks and two glasses go on one over the other in two orders, and the log says after each which stay and which the game took off; two pictures. Your own clothes come back at the end |
| `hair` | A measurement, no function: hairstyles, colours, a beard, make-up, nails and tattoos of the game go on one after the other, tattoos first. The log has the place each one took, what it pushed out and whether your own look came back; about 13 pictures, 220 s at most. Not part of `all`. If hair should be missing afterwards, load your save |
| `streetclothes` | A measurement, no function: people of the street and at work are read one after the other, then up to two pieces of each kind go on you (gloves, rings, belts, holsters, body armour, vests, bags, necklaces, watches), with a picture of each. The log has what went on, what it pushed out, whether the game gives armour with it and whether your own clothes came back; about 20 pictures, 280 s at most. Not part of `all` |
| `wholescene` | the vehicles and people round you are read as when the game saves, you go to the other end of the town, come back, and they are staged again: on foot, on the road and with two stars; how long it is dark, who is missing, and what they do; in development; nothing is saved or loaded; only when asked for by name; about six minutes |
| `partsplain`, `partson`, `partsoff`, `partsboth`, `partslater`, `partsonce` | words of a round's question, not of this file: which step of making a copy of a car can close the game? Cars are made over and over in one way for four minutes: only made and set down; with parts put on; with parts taken off; both, as a restored scene does it; both with 0.6 s before the car is moved; all in one picture with you at the wheel. They may close the game; the crash report then names the step under "Last action" |
| `drive` | *Each model drives its own way* on a quiet road: the same slide and the same start with the car as it is, with each ready set, with what is kept for the model after getting out and in again, and with the row off, which has to be as at the beginning. What you had kept is there again afterwards |
| `stickers` | the stickers of the workshop on a car of the test, at up to five places with a picture each: still on after getting out and in, the live picture of the studio, one taken off, and all as before. Nothing goes into a garage or the save |
| `ownpixels` | question 421: the game draws an area with points of ours out of the hook, a card with colours, greys, small letters, a see-through part and a moving bar: over the game's displays, under them, and with the colours as plain numbers; time and memory go into the log. **It may close the game**, so it runs only when asked for by name and belongs behind everything else; it saves nothing; about two minutes, and up to two more to find a quiet road |
| `ourwardrobe` | question 660: in a clothes shop, our wardrobe beside the game's: does the hint come, does it open with the live picture, does a tried piece go on, does BACK TO WHAT I WORE bring everything back, and has the game its camera and keys again afterwards |
| `sceneoften`, `scenecars`, `sceneseats` | words of a round's question, not of this file: the crash of a restored scene once more, by the scene's own code. A chase is read in the town and staged again and again until about five minutes are over: with you and your car, to and fro between two places; only its vehicles at one quiet place; its vehicles with their people, deleted with them inside. They may close the game; the crash report then names the vehicle, its model and the step under "Last action" |
| `ourworkshop` | question 661: a car of the test at a repair shop: the same with one part, not paid; the car has to have its old parts back |
| `ourbill` | question 662: the same with paying: the sum is gone once, the part stays, and the test pays the money back |
| `theirwindows` | question 663, with you: you open and close the game's own wardrobe and workshop, the test writes down which parts of the screen come and go |
| `builder` | the page *Save builder*: every template of ours is chosen, and what the page says of now and then is read, with two pictures; nothing is put into the save, and money and training are compared before and after. Then the lists of finds and the statistics of the game are asked, only to read; under two minutes |
| `crashsearch` | the search for the mod that crashes the game, from the first step to the last, with a pretended culprit and without any crash: does everything run that should in each step, is the right one found, are the mods and the parts as before at the end; the mods are loaded about ten times; two pictures, at most five minutes |
| `dualsense` | the light bar and the triggers of a DualSense, each state for three seconds with the pad in your hand: your colour, wanted and badly hurt (both only pretended), at the wheel, with a gun, with an empty one, off again; what the hook says of the pad stands in the log. The first use could end the game. Without a DualSense it is over after ten seconds; not part of `all` |
| `rows`, `police`, `gravity` | the rows of the menu; those of the police; gravity and weight alone |
| `studios`, `inspector`, `pictures`, `panels`, `showcase`, `topics`, `studiopics` | the studios, the inspector, and the groups of pictures |
| `mods`, `mods:rides,conversations` | every Lua mod, or only those named |
| `phone`, `money`, `widgets`, `radio`, `homes`, `rides`, `talk`, `streets`, `minimap`, `interface`, `markers`, `backroom`, `voices`, `city`, `rescue`, `pickup`, `peds`, `hands`, `scenes` | one part each; `scenes`: what is shown when; `interface`: every set of displays, on foot, in a car, as in a mission and in *Arrange widgets*; `minimap`: also at the wheel and as in a mission |
| `tour`, `prison`, `custody`, `arrest`, `ownarrest`, `island`, `map`, `bridge`, `launch`, `setup`, `escmenu`, `screens` | one part each; `screens`: the five looks of the screens of the mods, and what closes them; `setup`: the two pages for the displays, and whether they stand in the game where they were put; `arrest` is a real one and costs money |
| `launch` | the launch screen's pages, drawn over the game, a picture of each |
| `round-a`, `round-b`, `round-a:again`, `round-b:again` | the questions only the game can answer, in blocks of at most 25 minutes, see [Rounds](#rounds); `:again` asks all of that round anew |
| `keep-1`, then `keep-2` | does it last? The first buys ten things and waits until the game saves by itself; the second, at the next start with the newest save, looks again, lets you die once, looks again, sells everything and gives data and money back. One word alone in the file, and nothing else is played in between |
| `round-c` | the few steps that need you. Nothing else runs: a line at the top leads you through |

## Rounds

Some things only the running game can answer: whether a plane stays where it was put, or after how many seconds the police come to an airfield. These questions stand in one list, `probe/rounds.txt`, and SETTINGS > Release test
asks them in rounds. **Round A** has the most wanted answers, **round B** everything else that runs by itself and what round A left open, **round C** what needs a player. A and B need no hands. A block takes 25 minutes at most; press the
row again, or start with the same word again, and it goes on where it stopped. Hold Backspace for one second to stop. What a question changes is put back after it: your place, stars, gun, health, the people and cars it made. Nothing here saves or loads a game.

One line of the list is `number|round|seconds|who|title`, and behind it, if you like, `|who waits for the answer`. Numbers are never given twice.

When you change how something is measured, its old answer is worth nothing: a line `stand|<n>|<numbers>` in the list, like `stand|2|42 43`, gives these questions a new stand, and each is asked anew the next time, also when it was answered.
Without such a line a question has stand 1.

| `who` | What is asked |
|---|---|
| `probe` | a measurement of the part *Game probe*; the same number stands in its `questions.lua` |
| `mod:<id>` | the `test.lua` of that mod or part of Better Life |
| `mod:<id>/<case> ; <case>` | only these cases of it, by their names or the beginning of them |
| `mod:<id>/!<case> ; <case>` | all cases but these |
| `mod:<id>/<case>@x,y,z` | the same, at that place: you are taken there first and back afterwards |
| a word | a part of the release test (`menu/release_rounds.inc`) |

A mod or a case that is not there is `skipped`, the reason stands in the log, and it is asked when a package brings it. A test that ran is `answered`, also when it says FAIL: the line `measure: M<number> no mod <id>: ...` names what failed.

`VINCO_TestRounds.txt` beside the menu keeps what became of each question, one a line: `number|times asked|answered, unclear, skipped, begun or open|crashed, absent or -`, and behind it the stand when that is not 1. It is written before a question begins. A question that ends the game is asked once
more, and after the second time it is left out and named. An unclear one is asked twice, too. Delete the file, or press *Forget the answers of both rounds*, to begin from the start.

The log has these lines, for a program that waits outside; `a` or `b` is the round:

```text
ROUND a begun: <n> questions, about <m> min
ROUND a waits: <why>                                       not possible yet, or a mission runs; three minutes at most
ROUND a question <number> begun
ROUND a alive <number>                                     every ten seconds
ROUND a question <number> done: <answered|unclear|skipped> <seconds> s
ROUND a over: <n> answered, <n> unclear, <n> skipped, <n> left
ROUND a stopped: <why>
```

`left` counts what is still open in that round: 0 means that nothing is left to ask. `python -I tools/read_measurements.py <folder with logs>` makes tables of the answers and says what follows from each.

## Your own mod

`modtest.exe` comes out of the build of VINCØ ([BUILDING.md](BUILDING.md)); there is no download of it. It takes a folder with mods in it, each as `<name>\main.lua` or, like the
[examples](../examples/README.md), as `<name>\mod\main.lua`, and a folder to work in:

```powershell
build\Release\modtest.exe examples C:\Temp\mods-work              # all examples
build\Release\modtest.exe C:\my-mods C:\Temp\mods-work parking -v   # one mod, and everything it says
```

Your files are only read: the mods run from copies in `scripts` in the work folder. `modtest` empties that at each start, so nothing of an earlier run counts, and you can take the same folder again. The file `modtest.txt` beside it marks it as made by
`modtest`: a `scripts` without it is somebody else's, and `modtest` stops instead of touching it. It also stops when the work folder lies in the folder of the mods, or while another `modtest` works in it.

The last line says PASS or FAIL, and the exit code is 1 when something failed. A name that no mod in your folder has is a FAIL, too, and it lists the names there are. An error in the log of the mod counts as a failure, too.
`tools/pack-mod.ps1 <folder of the mod>` looks through the mod (`tools/check_mod.py`: manifest, permissions, private paths, size), runs the same test and packs it into a zip when both pass. The parts of a [bundle](lua-api.md#bundles-one-mod-in-parts) are tested one by one, each with
the `test.lua` in its own folder: `modtest <folder> <work folder> <part>` runs a single one. While the bundle itself is tested, all its parts are off. How your mod lives with a permission that was refused: `T.fakeVh("allowed", function(group) return group ~= "cash" end)`. The Release test in the game leaves mods of other authors
alone: it only runs those that name VINCØ in their manifest, the examples among them.

A test of your own starts small: press a row, look what came of it. [hello/mod/test.lua](../examples/hello/mod/test.lua) does just that,
[parking/mod/test.lua](../examples/parking/mod/test.lua) also answers in the game's place.

## How a test is written

Before `test.lua` every switch, choice and slider on the mod's pages is turned each way and back, every status row is read and
every key row takes another key: nobody has to write that. `test.lua` says what the mod *does*: put a value to each step it
reacts to and look whether the right switch in the game moved.

```lua
T.case("hunger step by step", function()
  local values = T.keep(T.need("values"))       -- the mod's own local variable; put back after the case
  T.choose("Strictness", 3)                     -- presses the row, and puts it back after the case
  T.mark()                                      -- forget what happened so far
  values.food = 0.14
  T.wait(700)
  T.switch("food at 14 %", "PED::_SET_HEALTH_RECHARGE_MULTIPLIER", 0, 1)   -- the switch stands on 0 (1 if never touched)
  T.ok("it says so", T.told("very hungry"), T.notices())
end)
```

| | |
|---|---|
| `T.case(name, fn)` | one situation. If it breaks off, that is a FAIL and the next one goes on |
| `T.pass/fail/look/skip(name, detail)` | a verdict; `look`: only an eye can say, take a picture too |
| `T.ok(name, condition, detail)`, `T.near(name, value, wanted, off)` | PASS or FAIL. The detail tells the measured values |
| `T.game(name, condition, detail)` | the same, but only the game can answer: skipped by `modtest` when it does not hold |
| `T.switch(name, native, wanted, rest, off, arg)` | what the mod last gave that native (its last argument, or number `arg`); `rest` if it never called it |
| `T.mark()`, `T.called(native)`, `T.last(native, arg)` | calls since the mark: times, {arguments}, text; the last value ever |
| `T.sent(event)`, `T.told(text)`, `T.notices()`, `T.effects()` | events with their last payload, notices, everything in one line, all since the mark |
| `T.need(name)`, `T.get(name)`, `T.has(name)`, `T.set(name, value)` | a local variable or function of the mod by its name (it must be used by a function of the mod). A third argument names another chunk: `T.need("S", "=stage")`. In the test of a part, what is that part's as it runs now is looked through first, so a file every part loads gives the part's own. A name that several chunks of that name have is taken from the first part by its id that runs and has it, and the log of the test says so in a line `twice`; where nothing can decide, it is an error that says so. Setting a variable of the part under test while that part is off is an error too |
| `T.keep(table)`, `T.later(fn)` | put the table's fields back, or call `fn`, when the case is over, also after an error |
| `T.press/toggle/choose/slide/key(row, value)`, `T.says(row)`, `T.row(row)` | the rows of its pages, by label or the beginning of it |
| `T.wait(ms)`, `T.till(ms, condition)` | time. `wait` lets at least as many frames go by as it would be with 50 ms each (four at most). `till` waits for the condition and returns what it said last |
| `T.purse(wallet, bank)`, `T.bag(item)` | the money and items of the test. The player's are never touched |
| `T.emit(event, payload)` | an event, as another mod sends it |
| `T.part(id)` | switches another part of Better Life on beside this one; off again after the case |
| `T.fake(native, value or function)`, `T.real(native)` | the test answers in the game's place, for this mod only, until the case is over: a speed, rain, a person who is dead. A function gets the native's arguments and can also keep something from happening (a teleport, an explosion); the call still counts for `T.called` |
| `T.fakeVh(name, fn)` | the same for a function of `vh`: `nearby_people`, `mission`, `row`, `road_near`. In the test of a part it takes the place of the part's own function, so the bundle around it never sees the call: a faked `dim` hides the dark from the bundle, and a faked `store` is not written |
| `T.panel()`, `T.answer(id)`, `T.answer(nil, "timeout")` | the panels (`vh.talk`, `vh.call`, `vh.decide`, `vh.prompt`): during a test they are not shown. The newest open one, and its answer (`"use"` for a prompt). Their words and those of `vh.note` count for `T.told`, whether the screen would show a note or only *Past notes* keeps it |
| `T.talk(ped)` | the short right click on somebody (`vh.on_talk`): `true` when the mod took them |
| `T.task(name)` | the line at the top (`vh.task_line`): `"left | mid | right"` and its values, nil when none stands there |
| `T.phone(app, path)` | a page of the mod's app on the phone, and all its words; press with `page[i].on()` |
| `T.screen(id, path)` | the same for a screen of the mod; without arguments the id and the path of the one that is open. In a test every screen opens, also without the shop of the game |
| `T.screen_close(why)` | closes the open one for this reason, as the game would: `closed`, `mission`, `danger`, `gone`, `scene`, `off` |
| `T.shot(name)`, `T.value(name, value)` | a picture; a line in the value log |
| `T.tap(key, ms)` | presses a real key of the keyboard for `ms` (120), by its name as in `vh.key_code`. Answers whether it was pressed: never in the normal version, and not while another window is in front. For what the game itself reads |
| `T.hints()` | the words of the hints with a key that the game itself shows just now ("Open"), as a list; empty: none stands there; `nil`: not readable, as in the rehearsal. A second list: those with a grey key, which the game does not take now ("Cigarettes (full)"). A third: those of both that are an action of the player, `{kind, text, able}`, where `kind` is what `_MODIFY_PLAYER_UI_PROMPT` hides; what is not in it comes from a script of the game. Then whose hint for picking up it is, with *Pickup hint in our look*: `off`, `ours` (drawn, the game's is hidden), `game`, `left` (given back to the game for good) |
| `T.hold(list, ms)` | pictures of the game, drawn by the hook in every frame until `ms` (at most 1000) are over: `{store, picture, x, y, width, height, 0xRRGGBBAA, order}` each. Answers whether it is possible, the frames drawn and the frames missed |
| `T.leave = {"row", ...}`, `T.noSweep = true` | rows the turning of every switch leaves alone; no turning at all |

Rules: end as you began (`T.keep`, `T.later`); what you spawn you delete; no wanted level, death or teleport is left behind; no
waiting for luck, set the variable that decides; at most about two minutes a mod. A wrong test is worse than none: the numbers
come from what the mod promises on its page, not from what it happens to do.
