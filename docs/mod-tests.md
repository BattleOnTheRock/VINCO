# Tests of the Lua mods

[← VINCØ](../README.md) · [How to write a mod](lua-api.md)

Every built-in mod and every part of Better Life has a `test.lua` beside its `main.lua`. **What a mod can do gets its test in the
same change**; a mod without one fails `modtest`. The same file runs twice:

* **Without the game**: `build/Release/modtest.exe mods-builtin/scripts <work folder> [mod or part] [-v]` runs all of them in a
  few seconds with the real host, a small stand-in world and a clock of its own. It is part of `ctest`.
  `vh.goods` gives a short made-up list there (`tests/sample_goods.h`).
* **In the game**: SETTINGS > Release test > "Lua mods". One after the other and alone, with an empty store; the player's own
  mods, stores and money stand aside. Results go into the log and `report.html`, everything the mod did into `mod-values.tsv`.

## Starting the release test by itself

Put a file `VINCO_ReleaseTest.txt` beside the menu (`mods\VINCO`) before the game starts: once you have stood in the game for 25 seconds, the test
begins without a key, and the file is deleted, so it happens once. `all` in it runs everything, also what changes the save. Words
separated by spaces run only these parts:

| Word | What runs |
|---|---|
| `newest` | the newest functions, all of them |
| `clothes` | of these only what needs clothes: what everybody wears, a jacket, rain, a night in the rain, a car that dries you, a police uniform from afar and close by |
| `cars` | the game's own lists, the parts of the car, and pictures of the vehicle studio from the driver's seat |
| `mirror`, `mirrorwide` | the real mirrors, or only the interior one |
| `rows`, `police`, `gravity` | the rows of the menu; those of the police; gravity and weight alone |
| `studios`, `inspector`, `pictures`, `panels`, `showcase`, `topics`, `studiopics` | the studios, the inspector, and the groups of pictures |
| `mods`, `mods:rides,conversations` | every Lua mod, or only those named |
| `phone`, `money`, `widgets`, `radio`, `homes`, `rides`, `talk`, `streets`, `minimap`, `interface`, `markers`, `backroom`, `voices`, `city`, `rescue`, `pickup`, `peds`, `hands`, `scenes` | one part each; `scenes`: what is shown when; `interface`: every set of displays, on foot, in a car, as in a mission and in *Arrange widgets*; `minimap`: also at the wheel and as in a mission |
| `tour`, `prison`, `custody`, `arrest`, `ownarrest`, `island`, `map`, `bridge`, `launch`, `setup`, `escmenu` | one part each; `setup`: the two pages for the displays, and whether they stand in the game where they were put; `arrest` is a real one and costs money |
| `launch` | the launch screen's pages, drawn over the game, a picture of each |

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
`tools/pack-mod.ps1 <folder of the mod>` runs the same test and packs the mod into a zip when it passes. The Release test in the game leaves mods of other authors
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
| `T.need(name)`, `T.get(name)`, `T.has(name)`, `T.set(name, value)` | a local variable or function of the mod by its name (it must be used by a function of the mod) |
| `T.keep(table)`, `T.later(fn)` | put the table's fields back, or call `fn`, when the case is over, also after an error |
| `T.press/toggle/choose/slide/key(row, value)`, `T.says(row)`, `T.row(row)` | the rows of its pages, by label or the beginning of it |
| `T.wait(ms)`, `T.till(ms, condition)` | time. `till` waits for the condition and returns what it said last |
| `T.purse(wallet, bank)`, `T.bag(item)` | the money and items of the test. The player's are never touched |
| `T.emit(event, payload)` | an event, as another mod sends it |
| `T.part(id)` | switches another part of Better Life on beside this one; off again after the case |
| `T.fake(native, value or function)`, `T.real(native)` | the test answers in the game's place, for this mod only, until the case is over: a speed, rain, a person who is dead. A function gets the native's arguments and can also keep something from happening (a teleport, an explosion); the call still counts for `T.called` |
| `T.fakeVh(name, fn)` | the same for a function of `vh`: `nearby_people`, `mission`, `row`, `road_near` |
| `T.panel()`, `T.answer(id)`, `T.answer(nil, "timeout")` | the panels (`vh.talk`, `vh.call`, `vh.decide`, `vh.prompt`): during a test they are not shown. The newest open one, and its answer (`"use"` for a prompt). Their words and those of `vh.note` count for `T.told` |
| `T.talk(ped)` | the short right click on somebody (`vh.on_talk`): `true` when the mod took them |
| `T.task(name)` | the line at the top (`vh.task_line`): `"left | mid | right"` and its values, nil when none stands there |
| `T.phone(app, path)` | a page of the mod's app on the phone, and all its words; press with `page[i].on()` |
| `T.shot(name)`, `T.value(name, value)` | a picture; a line in the value log |
| `T.leave = {"row", ...}`, `T.noSweep = true` | rows the turning of every switch leaves alone; no turning at all |

Rules: end as you began (`T.keep`, `T.later`); what you spawn you delete; no wanted level, death or teleport is left behind; no
waiting for luck, set the variable that decides; at most about two minutes a mod. A wrong test is worse than none: the numbers
come from what the mod promises on its page, not from what it happens to do.
