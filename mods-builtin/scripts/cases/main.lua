-- Cases: small crime stories to solve, written in plain text files. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing:
-- nothing of it has been seen in the game yet.
--   story.lua     reads and checks a story and walks every way through it; a file is only words and can run nothing
--   play.lua      plays it, a step at a time: go, talk, follow, search, photo, wait, choose, drive, fight, end
--   pursuit.lua   two people in a car who come for you (the same file as in Bounty)
--   stories.txt   the names of our six; my-stories.txt those of the player; howto.txt says how to write one
--   <story>.de.txt, <story>.es.txt   its translations. They lie beside the story and not in the menu's tables, so that somebody who
--                 passes a story on can bring its languages along
--   places.txt    real places, for when Map markers is off
-- Heard: "case_open" {id, title}: somebody has a story for you, so the next one comes sooner. The pet dog ("with") helps to search:
-- "dog_trail" {x, y, z, from} sends it ahead, "dog_trail_done" {from, ok} says that it is there, or that there is no dog.

local ID = "cases"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local M = load(vh.read_file("story.lua"), "=story")()
local P = load(vh.read_file("pursuit.lua"), "=pursuit")()(vh, S, ID)
local function log(...) vh.log("cases: " .. string.format(...)) end
local cfg = {calls = true, days = 2, easy = false, lang = 1}
local page, notebook = vh.page("Cases"), vh.page("Notebook")

local spots = {}                                  -- kind -> {{x, y, z, name}}, out of places.txt
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if kind then spots[kind] = spots[kind] or {}; table.insert(spots[kind], {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name}) end
end
M.PLACES = spots

-- ---------------------------------------------------------------------------------------------------- the stories and their languages
local stories, names, faults, reading = {}, {}, {}, true      -- id -> story; the order; what is wrong with which file
local words = {}                                  -- id -> {de = {...}, es = {...}}
local function language()
  if cfg.lang > 1 then return ({"en", "de", "es"})[cfg.lang - 1] end
  local w = vh.translate("Language")              -- as the menu has it
  return w == "Sprache" and "de" or w == "Idioma" and "es" or "en"
end
local function tr(id, text)
  local lang = language()
  if lang == "en" or not id then return text end
  words[id] = words[id] or {}
  if not words[id][lang] then words[id][lang] = M.words(vh.read_file(id .. "." .. lang .. ".txt")) end
  return words[id][lang][text] or text
end
local function readAll(tell)
  stories, names, faults, words = {}, {}, {}, {}
  for _, list in ipairs({"stories.txt", "my-stories.txt"}) do
    for name in (vh.read_file(list) or ""):gmatch("[^\r\n]+") do
      name = name:match("^%s*(.-)%s*$")
      if name ~= "" and name:sub(1, 1) ~= "#" and not stories[name] then
        if not name:match("^[%w_%-]+$") or #name > 40 then faults[#faults + 1] = {file = list, line = 0, text = '"' .. name:sub(1, 40) .. '" is no name for a story: letters, digits and - only'}
        else
          local story, bad = M.read(vh.read_file(name .. ".txt"))
          for _, f in ipairs(bad) do faults[#faults + 1] = {file = name .. ".txt", line = f.line, text = f.text} end
          if story then stories[name] = story; names[#names + 1] = name end
          if tell and story then                  -- what is missing in the languages, only when somebody asks
            for _, lang in ipairs({"de", "es"}) do
              local _, miss = M.words(vh.read_file(name .. "." .. lang .. ".txt"), story)
              for _, f in ipairs(miss) do faults[#faults + 1] = {file = name .. "." .. lang .. ".txt", line = f.line, text = f.text} end
            end
          end
        end
      end
    end
  end
  reading = false
  log("%d stories, %d faults", #names, #faults)
  for i, f in ipairs(faults) do if i <= 20 then log("%s, line %d: %s", f.file, f.line, f.text) end end
end

-- ---------------------------------------------------------------------------------------------------- what is kept
local now_ = vh.store.get("case", nil)            -- the case that runs: {id, step, has, places}
local aside = vh.store.get("aside", {})           -- id -> the same, put aside
local ended = vh.store.get("ended", {})           -- id -> {step, day}
local nextAt = tonumber(vh.store.get("next", nil))      -- game minute from which somebody calls
if type(aside) ~= "table" then aside = {} end
if type(ended) ~= "table" then ended = {} end
local engine, dirty = nil, true
local dogName, dogAt = nil, -1e9
vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" and (tonumber(v.n) or 0) > 0 then dogName, dogAt = type(v.names) == "table" and type(v.names[1]) == "string" and v.names[1] or "Your dog", vh.ticks() end end)
local record
vh.on("record", function(_, v) if type(v) == "table" then record = v end end)

local function over(story, step, text)            -- the end of a story, whatever it was
  local run = now_
  now_ = nil
  vh.store.set("case", nil)
  local id = run and run.id
  if not id then return end
  ended[id] = {step = step.label, day = S.day()}
  aside[id] = nil
  nextAt = S.minute() + cfg.days * 1440
  vh.store.set("ended", ended) vh.store.set("aside", aside) vh.store.set("next", nextAt)
  local title, amount = tr(id, story.title), nil
  if step.pay then
    local sum = math.min(5000, S.wage(step.pay))
    local ok, why = vh.cash_add(sum)
    if ok then amount = "$" .. sum; vh.emit("income", {from = ID, what = title, sum = sum, kind = (step.deed or 0) < 0 and "dirty" or "prize"})
    else log("not paid: %s", why) end
  end
  if step.cost then
    local sum = math.min(S.cost(step.cost), vh.cash() or 0)      -- whoever has less pays less
    local ok, why = false, "the wallet is empty"
    if sum > 0 then ok, why = vh.cash_take(sum) end
    if ok then amount = "-$" .. sum; vh.emit("expense", {from = ID, what = title, sum = sum, kind = "law"}) else log("not taken: %s", why) end
  end
  vh.note{kind = "receipt", title = title, text = text, amount = amount, seconds = 20}
  if step.deed and step.deed ~= 0 then S.deed("case", {points = step.deed}) end
  if step.news then S.news(tr(id, step.news), {kind = "crime", big = true}) end
  if step.record == "clean" and record and type(record.last) == "table" then
    for _, e in ipairs(record.last) do if type(e) == "table" and e.state == "open" and e.id ~= nil then vh.emit("record_set", {id = e.id, state = "closed"}); log("entry %s is closed", e.id) break end end
  end
  vh.emit("case_closed", {id = id, title = story.title, ending = step.label})
  dirty = true
end
engine = load(vh.read_file("play.lua"), "=play")()(vh, S, M, P, {
  tr = function(text) return tr(now_ and now_.id, text) end, cfg = function() return cfg end, log = log, over = over,
  save = function(state) now_ = state; vh.store.set("case", state); dirty = true end,
  dog = function() return vh.ticks() - dogAt < 60000 and dogName or nil end,
  clue = function(name, odds)
    local id = now_ and now_.id
    local story = stories[id]
    if not story then return end
    if story.clues[name] then vh.note{kind = "info", title = "Notebook", text = tr(id, story.clues[name].text), seconds = 8} end
    for _, o in ipairs(odds) do
      vh.after(3000, function() vh.note{kind = "alarm", title = "Two clues do not fit", text = tr(id, o.text), seconds = 10} end)
      log("a new question: %s", o.id)
    end
    dirty = true
  end})

-- ---------------------------------------------------------------------------------------------------- a story begins
local found = {}                                  -- answers of Map markers
vh.on("place_found", function(_, v) if type(v) == "table" and type(v["for"]) == "string" and v["for"]:find("^cases:") and type(v.list) == "table" then found[v["for"]:sub(7)] = v.list end end)
local function choosePlaces(story)                -- for each a real one, far enough from the others; from a timer
  found = {}
  for name, pl in pairs(story.places) do vh.emit("place_find", {["for"] = "cases:" .. name, kinds = pl.kinds, from = pl.from, to = pl.to, most = 40}) end
  vh.wait(600)
  local me = S.me()
  if not me then return nil end
  local here, out = S.pos(me), {}
  local order = {}
  for name in pairs(story.places) do order[#order + 1] = name end
  table.sort(order)
  for _, name in ipairs(order) do
    local pl, good, best, bestD = story.places[name], {}, nil, 1e12
    local function free(s) for _, o in pairs(out) do if S.far(o, s) < 120 then return false end end return true end
    local function look(list)
      for _, s in ipairs(list) do
        if type(s) == "table" and tonumber(s.x) and tonumber(s.y) and type(s.name) == "string" and free(s) then
          local d = S.far(s, here)
          if d >= pl.from and d <= pl.to then good[#good + 1] = s end
          if d > 60 and d < bestD then best, bestD = s, d end
        end
      end
    end
    look(found[name] or {})
    if #good == 0 then for _, k in ipairs(pl.kinds) do look(spots[k] or {}) end end
    local s = #good > 0 and good[math.random(#good)] or best
    if not s then return nil end
    out[name] = {x = s.x + 0.0, y = s.y + 0.0, z = (tonumber(s.ground) or tonumber(s.z) or here.z) + 0.0, name = s.name}
    log("place %s: %s, %.0f m", name, s.name, S.far(s, here))
  end
  return out
end
local starting = false
local function putAside(why)
  if now_ then aside[now_.id] = now_; vh.store.set("aside", aside) end
  engine.stop(why)
  now_ = nil
  vh.store.set("case", nil)
  dirty = true
end
local function begin(id)
  local story = stories[id]
  if not story or starting then return end
  if now_ and now_.id == id then return engine.again() end
  if vh.has("mission") and vh.mission() == true then return vh.notify("Cases: not during a mission") end
  if now_ then putAside("another case") end
  starting = true
  vh.after(0, function()
    local state = aside[id]
    local places = state and state.places or choosePlaces(story)
    starting = false
    if not places then return vh.notify("Cases: no fitting places here") end
    aside[id] = nil
    vh.store.set("aside", aside)
    now_ = {id = id}
    vh.emit("with_ask", {}) vh.emit("record_ask", {})
    log("story %s begins%s", id, state and " where it stood" or "")
    engine.start(id, story, places, state)
  end)
end
local function restart(ms)                        -- after a load of the game or of the mod
  vh.after(ms, function()
    if not now_ or engine.running() then return end
    if not stories[now_.id] or type(now_.places) ~= "table" then now_ = nil; vh.store.set("case", nil) return end
    engine.start(now_.id, stories[now_.id], now_.places, now_)
  end)
end

local function nextStory()                        -- one that was never played, else the one that is longest ago
  local best, bestDay
  for _, id in ipairs(names) do
    if not ended[id] and not aside[id] then return id end
    local day = ended[id] and ended[id].day or 0
    if not aside[id] and (not bestDay or day < bestDay) then best, bestDay = id, day end
  end
  return best
end
local function offer()                            -- somebody gets in touch
  local id = nextStory()
  local story = id and stories[id]
  if not story then return end
  S.called()
  log("%s gets in touch about %s", story.call.who, id)
  nextAt = S.minute() + 1440                      -- "not now": in a game day again
  vh.store.set("next", nextAt)
  vh.call{name = tr(id, story.people[story.call.who].name), text = tr(id, story.call.text), yes = "I am coming", no = "Not now", seconds = 30,
    on_answer = function(answer) if answer == "yes" then begin(id) end end}
end
vh.on("case_open", function(_, v)
  if type(v) ~= "table" or now_ then return end
  nextAt = math.min(nextAt or 1e12, S.minute())
  vh.store.set("next", nextAt)
  log("somebody has a story: %s", v.title)
end)

-- ---------------------------------------------------------------------------------------------------- the pages
local function doing()                            -- what to do now, in one line
  local run = engine.running()
  if not run then return "-" end
  local st = run.step
  local at = st.place and run.places[st.place].name or ""
  local who = st.who and run.story.people[st.who] and tr(run.id, run.story.people[st.who].name) or ""
  return ({go = "Go to " .. at, talk = "Talk to " .. who .. ": " .. at, follow = "Follow " .. who, search = "Look around: " .. at, photo = "Take a photo: " .. at, wait = "Wait and watch: " .. at,
    choose = "Decide", drive = "Drive to " .. at, fight = "Fight or get away", ["end"] = "-"})[st.kind]
end
local function fillNotebook()
  notebook:clear()
  local run = engine.running()
  if not run then notebook:info("Empty. Clues stand here as soon as you find some.") return end
  notebook:section(tr(run.id, run.story.title))
  notebook:status("What to do", doing)
  local any = false
  for name, c in pairs(run.story.clues) do if run.has[name] then any = true; notebook:info(tr(run.id, c.text)) end end
  if not any then notebook:info("No clues yet.") end
  local asked = false
  for _, o in ipairs(run.story.odds) do
    if run.has[o.id] then
      if not asked then asked = true; notebook:section("What does not fit") end
      notebook:info(tr(run.id, o.text))
    end
  end
end
local function fill()
  page:clear()
  page:section("Now")
  page:status("Case", function() return now_ and stories[now_.id] and tr(now_.id, stories[now_.id].title) or "none" end)
  page:status("What to do", doing)
  page:action("Show me the way", function() if engine.running() then engine.again() else vh.notify("Cases: no case is open") end end)
  page:help("Sets the marker again. When a decision is open, it asks you once more.")
  page:link("Notebook", notebook)
  page:action("Put it aside", function() if now_ then putAside("put aside"); vh.notify("Cases: put aside. It goes on from the same step") end end)
  page:section("The stories")
  if reading then page:info("The stories are being read.") end
  for _, id in ipairs(names) do
    local story = stories[id]
    page:action(tr(id, story.title), function() begin(id) end)
    page:help(tr(id, story.about))
    page:status(tr(id, story.title) .. " (" .. story.minutes .. " min)", function()
      return now_ and now_.id == id and "running" or aside[id] and "put aside" or ended[id] and "over" or "new"
    end)
  end
  page:section("Settings")
  cfg = page:settings({
    {id = "calls", label = "People get in touch", default = true, help = "One call when nothing else is going on. Without it you start the stories here."},
    {id = "days", label = "Days between two cases", min = 1, max = 7, step = 1, default = 2, help = "Days of the game."},
    {id = "easy", label = "Easier following and driving", default = false, help = "9 to 55 metres instead of 15 to 40, and half as much time again when there is a clock."},
    {id = "lang", label = "Language of the stories", options = {"as the menu", "English", "Deutsch", "Español"}, default = 1},
  }, function(id) if id == "lang" then dirty = true end end)
  page:section("Your own stories")
  page:action("Check the stories", function()
    readAll(true)
    fill() fillNotebook()
    vh.notify(#faults == 0 and string.format("Cases: %d stories, no faults", #names) or string.format("Cases: %d stories, %d faults. They stand at the end of this page", #names, #faults))
  end)
  page:help("howto.txt in the folder of the mod says how to write one. A story is a text file and can run nothing.")
  for i, f in ipairs(faults) do if i <= 30 then page:info(string.format("%s, line %d: %s", f.file, f.line, f.text)) end end
end
fill() fillNotebook()
vh.after(300, function()
  readAll()
  if not nextAt then nextAt = S.minute() + 60; vh.store.set("next", nextAt) end      -- the first one comes in the first hours
  dirty = true
  if now_ then log("goes on with %s", now_.id) restart(4000) end
end)

-- ---------------------------------------------------------------------------------------------------- the phone: a paper in Documents
vh.on("docs_ask", function()
  local run = engine.running()
  local list = {}
  if run then
    local items = {{kind = "text", text = tr(run.id, run.story.about)}, {text = "What to do", sub = doing()}, {kind = "section", text = "Notebook"}}
    for name, c in pairs(run.story.clues) do if run.has[name] then items[#items + 1] = {kind = "text", text = tr(run.id, c.text)} end end
    for _, o in ipairs(run.story.odds) do if run.has[o.id] then items[#items + 1] = {kind = "text", text = "? " .. tr(run.id, o.text)} end end
    items[#items + 1] = {kind = "button", text = "Show me the way", act = "way"}
    list[1] = {id = "case", name = tr(run.id, run.story.title), group = "Work", sub = "Case", items = items}
  end
  vh.emit("docs", {from = "Cases", list = list})
end)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == "Cases" and v.act == "way" then engine.again() end end)

-- ---------------------------------------------------------------------------------------------------- the clock
local resumeAt, died, told, round = 0, false, 0, 0
vh.every(500, function()
  local me, now = S.me(), vh.ticks()
  round = round + 1
  if dirty and round % 2 == 0 then dirty = false; fill(); fillNotebook() end
  if not me or vh.paused() then return end
  if engine.running() then
    if vh.has("mission") and vh.mission() == true then return engine.pause("a mission runs") end
    if now < resumeAt or not S.alive(me) then return end
    if died then died = false; if engine.running().step.lost then engine.done("lost") return end end
    engine.tick(me, now)
    if now - told > 5000 then told = now; vh.emit("event_running", {id = ID}); vh.emit("with_ask", {}) end
  elseif cfg.calls and round % 10 == 0 and not now_ and not starting and nextAt and S.minute() >= nextAt and S.mayCall(10) then offer() end
end)
vh.on("player_died", function() if engine.running() and engine.running().step.kind == "fight" then died = true end end)
vh.on("player_spawned", function()
  engine.pause("the game was loaded")
  resumeAt = vh.ticks() + 3000
  if nextAt and nextAt - S.minute() > (cfg.days + 1) * 1440 then nextAt = S.minute() + 1440; vh.store.set("next", nextAt) end      -- an older save: the clock went back
end)
vh.on_stop(function() engine.stop("the mod is off") P.stop("the mod is off") end)
