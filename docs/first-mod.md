# Write your first role play mod

[← Lua mods](lua-api.md) · [Every function](lua-reference.md) · [Examples](../examples/README.md)

In an hour you have a small mod of your own: **a baker who pays you to bring bread to somebody**. It has a person, a conversation, a way to go, pay and something that others can notice. You need a text editor and the game with VINCØ, no compiler.

Each step runs by itself. After each one: save, then *MODS › Library › Reload all mods* (or switch on *Live reload* on the page *Lua scripts*).

## 1. A folder and a page

Make the folder `mods\scripts\bread-run` with two files.

`manifest.ini`:

```ini
id = bread-run
name = Bread run
version = 0.1.0
author = Your name
min_vinco = 1.0.0
api = 1.1
status = experimental
permissions = look, cash
permission_reasons = look: sees whether you have arrived | cash: pays you for the bread
summary = A baker sends you across town
```

`main.lua`:

```lua
local page = vh.page("Bread run")
page:action("Ask the baker for work", function() vh.notify("The baker thinks about it") end)
```

The mod stands in the library, marked *Asks you*: that is what the player sees of the two permissions. Name only what you need, and say why in their words.

## 2. Somebody who talks

A role play mod lives from a choice. Put this in front of the page:

```lua
local run                                    -- what is going on: nil, or a table while you are on the way

local function start() vh.notify("Off you go") end

local function ask()
  if run then return vh.notify("One loaf at a time") end
  if vh.mission() then return vh.notify("Not during a mission") end
  vh.talk{name = "Baker", text = "Mrs Alvarez has not had her bread. Will you bring it to her?",
    options = {
      {id = "yes", text = "Of course", right = "$60"},
      {id = "no", text = "I have no time"},
    },
    on_answer = function(id)
      if id == "yes" then start() end        -- everything else is no yes: closed, too late, a scene of the game
    end}
end
```

and call it from the row: `page:action("Ask the baker for work", ask)`.

**Only the answer you wait for counts.** When somebody walks away, `id` is `nil`.

## 3. A way to go

```lua
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function here() return vh.native("ENTITY::GET_ENTITY_COORDS", me(), true) end

local function stop()
  if not run then return end
  vh.marker_remove(run.mark)
  vh.task_line("bread")
  run = nil
end

local function start()
  local at = here()
  local goal = vh.road_near({x = at.x + 400, y = at.y + 200, z = at.z})
  if not goal then return vh.notify("There is no street to bring it to") end
  run = {goal = goal, mark = vh.marker_add(goal, "objective"), till = vh.ticks() + 240000}
end
```

This `start` takes the place of the one from step 2. `me`, `here`, `stop` and `start` have to stand above `ask`, because Lua reads a file from top to bottom.

`vh.native` calls a function of the game. How to find one: `python -I tools/natives.py find entity coords` in the source of VINCØ.

## 4. The clock

```lua
vh.every(500, function()                     -- twice a second is enough
  if not run then return end
  local at, left = here(), (run.till - vh.ticks()) // 1000
  local far = math.sqrt((at.x - run.goal.x) ^ 2 + (at.y - run.goal.y) ^ 2)
  if far < 12 then
    stop()
    if vh.allowed("cash") and vh.cash_add(60) then
      vh.note{kind = "receipt", title = "Bakery", text = "Mrs Alvarez says thank you", amount = "$60"}
    else
      vh.notify("Mrs Alvarez says thank you")
    end
  elseif left <= 0 then
    stop()
    vh.notify("The bread is cold")
  else
    vh.task_line("bread", {left = "Bring the bread", mid = left .. " s", warn = left < 30})
  end
end)

vh.on_stop(stop)
```

- `vh.every` looks, `vh.on_frame` only draws. So the game stays smooth.
- Money is a booking that can fail, and the player may have refused it. The story goes on in both cases.
- `vh.on_stop` gives back what would stay. Cars and people you made belong in there, too.

## 5. Settings

What one player likes is too much for another. Let them choose:

```lua
local cfg = vh.settings{title = "Settings of the bread run",
  {id = "pay", label = "Pay", min = 20, max = 200, step = 20, default = 60, unit = "$"},
  {id = "minutes", label = "Time for it", min = 2, max = 10, step = 1, default = 4, unit = "min"},
}
```

Put it at the top of the file and use `cfg.pay` and `cfg.minutes * 60000`. The values are kept, and they are part of the player's profiles.

## 6. Part of the world

Tell the others what happened, and offer your job on the board of *Better Life*. Nobody has to be there to hear it:

```lua
vh.emit("day_line", {from = "bread-run", text = "Somebody brought bread to Mrs Alvarez"})      -- after the pay

vh.on("job_ask", function()
  vh.emit("job_offer", {from = "bread-run", id = "bread", title = "Bring bread", pay = cfg.pay, minutes = cfg.minutes, ok = run == nil})
end)
vh.on("job_take", function(_, v)
  if type(v) == "table" and v.from == "bread-run" then start() end
end)
```

All events of our mods: [Events between the mods](lua-api.md#events-between-the-mods).

## 7. A test

`test.lua` beside `main.lua` plays the mod without the game, in a second:

```lua
T.case("bread for money", function()
  local at = {x = 0, y = 0, z = 0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end)
  T.fakeVh("road_near", function(p) return p, 0 end)
  T.fakeVh("mission", function() return false end)
  T.purse(100)
  T.press("Ask the baker for work")
  T.answer("yes")
  at = T.need("run").goal
  T.wait(1000)
  T.ok("$60 more", T.purse() == 160, tostring(T.purse()))
end)
```

How to run it: [mod-tests.md](mod-tests.md#your-own-mod).

## 8. Before you give it away

- [ ] Nothing happens during a mission, and nobody of the story is touched (`vh.story_person`).
- [ ] No wanted level, no death and no move to another place without a question.
- [ ] Everything is given back when the mod is switched off. Try it in the middle of a job.
- [ ] It says what to do when a permission was refused.
- [ ] Texts are short and plain. Distances follow `vh.units()`.
- [ ] You have played it. If not, write `status = experimental` and say so in the README.
- [ ] `tools\pack-mod.ps1 <folder>` finds nothing and makes the zip.

**Where to go from here:** a person who really stands there ([parking](../examples/parking/README.md) shows how to make something and give it back), your own lines for everybody in town ([Talking to people](lua-api.md#talking-to-people-lines-and-answers-of-your-own)),
an app ([phone-app](../examples/phone-app/README.md)), or a second job in the same mod ([bundle](../examples/bundle/README.md)).
