-- Cases: small crime stories to solve, written in plain text files. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing:
-- nothing of it has been seen in the game yet.
--   inquiry.lua   the words of 0.5.0, in front of story.lua: facts with a source, suspects, two facts beside each other, steps for the head
--   legwork.lua   those steps in the street, in front of play.lua: examine, watch, knock, somebody who looks round
--   board.lua     the notebook: what is known, from whom, what it says together, who it could have been
--   street.lua    a case out of a real crime scene that nobody has solved
--   later.lua     somebody of an earlier case turns up again
--   story.lua     reads and checks a story and walks every way through it; a file is only words and can run nothing
--   play.lua      plays it, a step at a time: find, go, talk, follow, search, photo, wait, choose, drive, fight, end
--   pursuit.lua   two people in a car who come for you (the same file as in Bounty)
--   stories.txt   the names of ours; my-stories.txt those of the player; howto.txt says how to write one
--   street-case.txt, street-self.txt   the two stories of street.lua
--   <story>.de.txt, <story>.es.txt   its translations. They lie beside the story and not in the menu's tables, so that somebody who
--                 passes a story on can bring its languages along
--   places.txt    real places, for when Map markers is off
-- Heard: "case_open" {id, title}: somebody has a story for you, so the next one comes sooner. The pet dog ("with") helps to search:
-- "dog_trail" {x, y, z, from} sends it ahead, "dog_trail_done" {from, ok} says that it is there, or that there is no dog. Of a crime scene
-- it hears "crime_scene_ask", "crime_scene", "crime_scene_find" and "crime_scene_result", and tells the last one itself (street.lua).

local ID = "cases"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local M = load(vh.read_file("inquiry.lua"), "=inquiry")()(load(vh.read_file("story.lua"), "=story")())
local P = load(vh.read_file("pursuit.lua"), "=pursuit")()(vh, S, ID)
local function log(...) vh.log("cases: " .. string.format(...)) end
local cfg = {calls = true, days = 2, easy = false, lang = 1, street = true, later = true}
local page, notebook = vh.page("Cases"), vh.page("Notebook")

local spots = {}                                  -- kind -> {{x, y, z, name}}, out of places.txt
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if kind then spots[kind] = spots[kind] or {}; table.insert(spots[kind], {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name}) end
end
M.PLACES = spots
M.NAMED = {}                                     -- the same places by their names: "place hut: map Merlin's Palace Casino"
for _, list in pairs(spots) do for _, s in ipairs(list) do M.NAMED[s.name] = s end end

-- ---------------------------------------------------------------------------------------------------- the stories and their languages
local stories, names, faults, reading = {}, {}, {}, true      -- id -> story; the order; what is wrong with which file
local words = {}                                  -- id -> {de = {...}, es = {...}}
local STREET = {"street-case", "street-self"}     -- not in the list: they need a crime scene
local now_, aside                                 -- below: "what is kept"
local function language()
  if cfg.lang > 1 then return ({"en", "de", "es"})[cfg.lang - 1] end
  local w = vh.translate("Language")              -- as the menu has it
  return w == "Sprache" and "de" or w == "Idioma" and "es" or "en"
end
local function tr(id, text)
  local short = text:sub(1, 1) == M.SHORT          -- only its first words
  if short then text = text:sub(2) end
  local lang = language()
  if lang ~= "en" and id then
    words[id] = words[id] or {}
    if not words[id][lang] then words[id][lang] = M.words(vh.read_file(id .. "." .. lang .. ".txt")) end
    text = words[id][lang][text] or text
  end
  local story = id and stories[id]
  if story and story.blanks and next(story.blanks) and text:find("{", 1, true) then      -- what a case out of the street got from there
    local state = now_ and now_.id == id and now_ or type(aside) == "table" and aside[id] or {}
    text = text:gsub("{([%w_]+)}", function(k) if story.blanks[k] then return vh.translate(type(state.blanks) == "table" and state.blanks[k] or story.blanks[k]) end end)
  end
  return short and M.short(text) or text
end
local function readAll(tell)                      -- from a timer: a breath after each story. tell: walk ours as well, which the tests have done already
  local found, order, wrong = {}, {}, {}          -- the old ones stay until all are read: a case may be running
  local function bad(file, f) wrong[#wrong + 1] = {file = file, line = f.line, text = f.text} end
  local function read(name, ours)
    M.trust = ours and not tell or nil
    local story, faults_ = M.read(vh.read_file(name .. ".txt"))
    M.trust = nil
    for _, f in ipairs(faults_) do bad(name .. ".txt", f) end
    found[name] = story
    if tell and story then                        -- what is missing in the languages, only when somebody asks
      for _, lang in ipairs({"de", "es"}) do
        local _, miss = M.words(vh.read_file(name .. "." .. lang .. ".txt"), story)
        for _, f in ipairs(miss) do bad(name .. "." .. lang .. ".txt", f) end
      end
    end
    vh.wait(20)
    return story
  end
  for _, list in ipairs({"stories.txt", "my-stories.txt"}) do
    for name in (vh.read_file(list) or ""):gmatch("[^\r\n]+") do
      name = name:match("^%s*(.-)%s*$")
      if name ~= "" and name:sub(1, 1) ~= "#" and not found[name] then
        if not name:match("^[%w_%-]+$") or #name > 40 then bad(list, {line = 0, text = '"' .. name:sub(1, 40) .. '" is no name for a story: letters, digits and - only'})
        elseif read(name, list == "stories.txt") then order[#order + 1] = name end
      end
    end
  end
  for _, name in ipairs(STREET) do read(name, true) end
  stories, names, faults, words = found, order, wrong, {}
  reading = false
  log("%d stories, %d faults", #names, #faults)
  for i, f in ipairs(faults) do if i <= 20 then log("%s, line %d: %s", f.file, f.line, f.text) end end
end

-- ---------------------------------------------------------------------------------------------------- what is kept
now_ = vh.store.get("case", nil)                  -- the case that runs: {id, step, has, places, hints; heard, blanks, scene}
aside = vh.store.get("aside", {})                 -- id -> the same, put aside
local ended = vh.store.get("ended", {})           -- id -> {step, day}
local marks = vh.store.get("marks", {})           -- "keep: name" at an end -> the case that left it; "known name" in a later one
local nextAt = tonumber(vh.store.get("next", nil))      -- game minute from which somebody calls
if type(aside) ~= "table" then aside = {} end
if type(ended) ~= "table" then ended = {} end
if type(marks) ~= "table" then marks = {} end
local function early(story)                       -- how many cases have to be over before this one
  local n = 0
  for _ in pairs(ended) do n = n + 1 end
  return math.max(0, story.after - n)
end
local engine, dirty = nil, true
local dogName, dogAt = nil, -1e9
vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" and (tonumber(v.n) or 0) > 0 then dogName, dogAt = type(v.names) == "table" and type(v.names[1]) == "string" and v.names[1] or "Your dog", vh.ticks() end end)
local record
vh.on("record", function(_, v) if type(v) == "table" then record = v end end)
local later = load(vh.read_file("later.lua"), "=later")()(vh, S, M, {tr = tr, log = log, sooner = function(minutes) nextAt = math.min(nextAt or 1e12, S.minute() + minutes); vh.store.set("next", nextAt) end})
local street, legwork, board                      -- below

local owed = vh.store.get("owed", {})             -- fees that could not be paid yet: {sum, what, kind}. The account takes one booking at a time and may refuse
if type(owed) ~= "table" then owed = {} end
local function fee(sum, what, kind)               -- -> paid, or false and why. The wallet first, then the account
  local ok, why = vh.cash_add(sum)
  if not ok then ok, why = vh.bank_add(sum) end      -- a full wallet
  if ok then vh.emit("income", {from = ID, what = what, sum = sum, kind = kind}) end
  return ok, why
end
local function payOwed()                          -- what is owed is tried again until it is booked, also after a load
  local o = owed[1]
  if o == nil or not S.me() or vh.paused() then return end
  local sum = type(o) == "table" and math.tointeger(tonumber(o.sum))
  if sum and sum >= 1 and sum <= 5000 then
    if not fee(sum, tostring(o.what or "Cases"):sub(1, 60), o.kind == "dirty" and "dirty" or "prize") then return end
    vh.notify(string.format("Cases: your fee of $%d is paid", sum))
  end
  table.remove(owed, 1)
  vh.store.set("owed", owed)
end
vh.every(10000, function() payOwed() end)
local wished = false                              -- "case_open" came while a case was on
local function over(story, step, text)            -- the end of a story, whatever it was
  local run = now_
  now_ = nil
  vh.store.set("case", nil)
  local id = run and run.id
  if not id then return end
  ended[id] = {step = step.label, day = S.day()}
  if step.keep then marks[step.keep] = id; vh.store.set("marks", marks) end
  later.note(id, story, step, run.places)
  aside[id] = nil
  nextAt = S.minute() + (wished and 60 or cfg.days * 1440)
  wished = false
  vh.store.set("ended", ended) vh.store.set("aside", aside) vh.store.set("next", nextAt)
  now_ = run                                      -- its blanks are still wanted for the last texts
  local title, amount = tr(id, story.title), nil
  local news = step.news and tr(id, step.news)
  now_ = nil
  if step.pay then
    local sum = math.min(5000, S.wage(step.pay))
    local kind = (step.deed or 0) < 0 and "dirty" or "prize"
    local ok, why = fee(sum, title, kind)
    if ok then amount = "$" .. sum
    else                                          -- neither takes it now: it is owed, and said
      while #owed >= 5 do table.remove(owed, 1) end
      owed[#owed + 1] = {sum = sum, what = title, kind = kind}
      vh.store.set("owed", owed)
      vh.notify(string.format("Cases: your fee of $%d could not be paid yet - %s. It comes as soon as it works", sum, tostring(why)))
      log("not paid yet: %s", why)
    end
  end
  if step.cost then
    local sum = math.min(S.cost(step.cost), vh.cash() or 0)      -- whoever has less pays less
    local ok, why = false, "the wallet is empty"
    if sum > 0 then ok, why = vh.cash_take(sum) end
    if ok then amount = "-$" .. sum; vh.emit("expense", {from = ID, what = title, sum = sum, kind = "law"}) else log("not taken: %s", why) end
  end
  vh.note{kind = "receipt", title = title, text = text, amount = amount, seconds = 20}
  if step.deed and step.deed ~= 0 then S.deed("case", {points = step.deed}) end
  if news then S.news(news, {kind = "crime", big = true}) end
  if step.record == "clean" and record and type(record.last) == "table" then
    for _, e in ipairs(record.last) do if type(e) == "table" and e.state == "open" and e.id ~= nil then vh.emit("record_set", {id = e.id, state = "closed"}); log("entry %s is closed", e.id) break end end
  end
  if run.scene then street.over(run.scene, step.label) end
  vh.emit("case_closed", {id = id, title = run.scene and title or story.title, ending = step.label})
  dirty = true
end
local function heardOf(name, odds)                -- a clue came in: into the notebook, with the step that brought it
  local id = now_ and now_.id
  local story = stories[id]
  if not story then return end
  if story.clues[name] then
    now_.heard = type(now_.heard) == "table" and now_.heard or {}
    if not now_.heard[name] then
      local n = 0
      for _ in pairs(now_.heard) do n = n + 1 end
      now_.heard[name] = {label = engine.running() and engine.running().step.label, day = S.day(), n = n + 1}      -- for the board: from which step
    end
    vh.note{kind = "info", title = "Notebook", text = tr(id, story.clues[name].text), seconds = 8}
  end
  for _, o in ipairs(odds) do
    vh.after(3000, function() vh.note{kind = "alarm", title = "Two clues do not fit", text = tr(id, o.text), seconds = 10} end)
    log("a new question: %s", o.id)
  end
  dirty = true
end
local function keep(state)                        -- where the case stands; what the engine does not know comes along
  if now_ and now_.id == state.id then state.heard, state.blanks, state.scene = now_.heard, now_.blanks, now_.scene end
  now_ = state
  vh.store.set("case", state)
  dirty = true
end
local file                                        -- the case file, below
engine = load(vh.read_file("play.lua"), "=play")()(vh, S, M, P, {
  window = load(vh.read_file("window.lua"), "=window")()(vh), known = function() return engine.running() and file.facts(engine.running()) or {} end,
  tr = function(text) return tr(now_ and now_.id, text) end, cfg = function() return cfg end, log = log, over = over,
  save = keep,
  dog = function() return vh.ticks() - dogAt < 60000 and dogName or nil end,
  clue = heardOf})

local function saveNow() if engine.running() then keep(engine.state()) end end
legwork = load(vh.read_file("legwork.lua"), "=legwork")()(vh, S, M, engine, {tr = function(text) return tr(now_ and now_.id, text) end, log = log, save = saveNow, tell = function(text) vh.notify("Cases: " .. text) end, clue = function(name, odds) heardOf(name, odds) end})
board = load(vh.read_file("board.lua"), "=board")()(vh, S, M, {fill = function(text) return engine.fill(text) end, heard = function(name) return now_ and type(now_.heard) == "table" and now_.heard[name] or nil end, save = saveNow, log = log, touched = function() dirty = true end})

-- ---------------------------------------------------------------------------------------------------- a story begins
local found = {}                                  -- answers of Map markers
vh.on("place_found", function(_, v) if type(v) == "table" and type(v["for"]) == "string" and v["for"]:find("^cases:") and type(v.list) == "table" then found[v["for"]:sub(7)] = v.list end end)
local function choosePlaces(story, given)         -- for each a real one, far enough from the others; from a timer. given: those that are known already
  found, given = {}, given or {}
  for name, pl in pairs(story.places) do if not pl.fixed and not pl.beside and not given[name] then vh.emit("place_find", {["for"] = "cases:" .. name, kinds = pl.kinds, from = pl.from, to = pl.to, most = 40}) end end
  vh.wait(600)
  local me = S.me()
  if not me then return nil end
  local here, out = S.pos(me), {}
  local order = {}
  for name, pl in pairs(story.places) do
    if given[name] then out[name] = given[name]
    elseif pl.fixed then out[name] = {x = pl.fixed.x + 0.0, y = pl.fixed.y + 0.0, z = pl.fixed.z + 0.0, name = pl.fixed.name}
    elseif not pl.beside then order[#order + 1] = name end
  end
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
  for name, pl in pairs(story.places) do           -- the doors round a place: 14 m apart, on both sides of it
    local by = pl.beside and out[pl.beside]
    if by then
      local at = legwork.along(by, (pl.n % 2 == 0 and 1 or -1) * (14 + pl.n // 2 * 14))
      out[name] = {x = at.x, y = at.y, z = at.z, name = by.name}
    end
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
local function begin(id, scene)                   -- scene: what street.lua gives along, {blanks, marks, places, scene}
  local story = stories[id]
  if not story or starting then return end
  if now_ and now_.id == id then return engine.again() end
  if vh.has("mission") and vh.mission() == true then return vh.notify("Cases: not during a mission") end
  if early(story) > 0 then return vh.notify(string.format("Cases: solve %d more first", early(story))) end
  if now_ then putAside("another case") end
  starting = true
  vh.after(0, function()
    local state = aside[id]
    if scene then state = nil end
    local places = state and state.places or choosePlaces(story, scene and scene.places)
    starting = false
    if not places then return vh.notify("Cases: no fitting places here") end
    aside[id] = nil
    vh.store.set("aside", aside)
    now_ = {id = id, heard = state and state.heard, blanks = scene and scene.blanks or state and state.blanks, scene = scene and scene.scene or state and state.scene}
    board.reset()
    if not state and #story.known > 0 then        -- what earlier cases left behind
      state = {has = {}}
      for _, name in ipairs(story.known) do if scene and scene.marks[name] or not scene and marks[name] then M.add(story, state.has, name) end end
    end
    vh.emit("with_ask", {}) vh.emit("record_ask", {})
    log("story %s begins%s", id, state and state.step and " where it stood" or "")
    engine.start(id, story, places, state)
    if scene then street.drop(scene.scene.id) end
  end)
end
local function restart(ms)                        -- after a load of the game or of the mod
  vh.after(ms, function()
    if not now_ or engine.running() then return end
    if not stories[now_.id] or type(now_.places) ~= "table" then now_ = nil; vh.store.set("case", nil) return end
    engine.start(now_.id, stories[now_.id], now_.places, now_)
  end)
end

street = load(vh.read_file("street.lua"), "=street")()(vh, S, M, {log = log, record = function() return record end,
  begin = function(id, blanks, known, places, scene) begin(id, {blanks = blanks, marks = known, places = places, scene = scene}) end})
local function offerStreet()                      -- somebody asks about a crime scene nobody has solved
  local s = street.due()
  local id = s and street.story(s)
  local story = id and stories[id]
  if not story or aside[id] then return false end
  S.called()
  log("%s gets in touch about the scene in %s", story.call.who, tostring(s.area))
  local was, blanks = now_, street.blanks(s)
  now_ = {id = id, blanks = blanks}               -- only for the words of the call
  local name, text = tr(id, story.people[story.call.who].name), tr(id, story.call.text)
  now_ = was
  vh.call{name = name, text = text, yes = "I am coming", no = "Not now", seconds = 30, on_answer = function(answer)
    if answer == "yes" and not now_ then vh.emit("record_ask", {}) street.begin(s, blanks) else street.asked(s) end
  end}
  return true
end
local function nextStory()                        -- one that was never played, else the one that is longest ago
  local best, bestDay
  for _, id in ipairs(names) do
    if not ended[id] and not aside[id] and early(stories[id]) == 0 then return id end
    local day = ended[id] and ended[id].day or 0
    if not aside[id] and early(stories[id]) == 0 and (not bestDay or day < bestDay) then best, bestDay = id, day end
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
  if type(v) ~= "table" then return end
  if now_ then wished = true return end           -- one is on: somebody rings an hour after its end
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
  if legwork.DOING[st.kind] then return legwork.DOING[st.kind] .. ": " .. at end
  return ({find = "Find the place", go = "Go to " .. at, talk = "Talk to " .. who .. ": " .. at, follow = "Follow " .. who, search = "Look around: " .. at, photo = "Take a photo: " .. at, wait = "Wait and watch: " .. at,
    choose = "Decide", drive = "Drive to " .. at, fight = "Fight or get away", ["end"] = "-"})[st.kind]
end
local function fillNotebook()
  notebook:clear()
  local run = engine.running()
  if not run then notebook:info("Empty. Clues stand here as soon as you find some.") return end
  notebook:section(tr(run.id, run.story.title))
  notebook:status("What to do", doing)
  board.fill(notebook, run)
end
file = load(vh.read_file("file.lua"), "=file")()(vh, board, {
  running = function() return engine.running() end, doing = doing, fill = function(text) return tr(now_ and now_.id, text) end, title = function() return tr(now_.id, stories[now_.id].title) end,
  way = function() engine.again() end, aside = function() if now_ then putAside("put aside"); vh.notify("Cases: put aside. It goes on from the same step") end end, begin = function(id) begin(id) end,
  hints = function() return engine.hints() end, hint = function() if engine.hint() then dirty = true else vh.notify("Cases: that was the last hint") end end,
  stories = function()
    local out = {}
    local function add(id) out[#out + 1] = {id = id, title = tr(id, stories[id].title), about = tr(id, stories[id].about), minutes = stories[id].minutes, state = now_ and now_.id == id and "running" or aside[id] and "put aside" or ended[id] and "over" or "new"} end
    for _, id in ipairs(names) do add(id) end
    for _, id in ipairs(STREET) do if aside[id] and stories[id] then add(id) end end
    return out
  end})
local function fill()
  page:clear()
  page:section("Now")
  page:status("Case", function() return now_ and stories[now_.id] and tr(now_.id, stories[now_.id].title) or "none" end)
  page:status("What to do", doing)
  page:action("Show me the way", function() if engine.running() then engine.again() else vh.notify("Cases: no case is open") end end)
  page:help("Sets the marker again. When a decision is open, it asks you once more.")
  local run = engine.running()
  if run and run.step.kind == "find" then
    page:info(engine.text())
    for i, h in ipairs(engine.hints()) do page:info(i .. ": " .. h) end
    page:action("Give me a hint", function()
      local text = engine.hint()
      if not text then return vh.notify("Cases: that was the last hint") end
      vh.note{kind = "info", title = "A hint", text = text, seconds = 20}
      dirty = true
    end)
    page:help("Nothing leads to this place. The last hint names the part of the map.")
  end
  page:link("Notebook", notebook)
  page:action("The case file", file.open)
  page:help("The notebook as a window: clues, people, the way and the other stories.")
  page:key("file", "The case file", nil, file.open)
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
  for _, id in ipairs(STREET) do
    if aside[id] and stories[id] then page:action(tr(id, stories[id].title), function() begin(id) end); page:help("Put aside. It goes on from the same step.") end
  end
  page:section("Settings")
  cfg = page:settings({
    {id = "calls", label = "People get in touch", default = true, help = "One call when nothing else is going on. Without it you start the stories here."},
    {id = "days", label = "Days between two cases", min = 1, max = 7, step = 1, default = 2, help = "Days of the game."},
    {id = "easy", label = "Easier following and driving", default = false, help = "9 to 55 metres instead of 15 to 40, and half as much time again when there is a clock."},
    {id = "street", label = "Cases out of the street", default = true, help = "In testing. When nobody is caught for a crime scene, the family or a paper asks you the next day to look again."},
    {id = "later", label = "People of old cases turn up", default = true, help = "In testing. Somebody of a case that is over comes up to you days later, or calls."},
    {id = "lang", label = "Language of the stories", options = {"as the menu", "English", "Deutsch", "Español"}, default = 1},
  }, function(id) if id == "lang" then dirty = true end end)
  page:section("Your own stories")
  page:action("Check the stories", function()
    if reading or starting then return end
    reading = true
    vh.after(0, function()
      readAll(true)
      fill() fillNotebook()
      vh.notify(#faults == 0 and string.format("Cases: %d stories, no faults", #names) or string.format("Cases: %d stories, %d faults. They stand at the end of this page", #names, #faults))
    end)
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
local function answerDocs()
  local run = engine.running()
  local list = {}
  if run then
    local items = board.items(run, doing())
    list[1] = {id = "case", name = tr(run.id, run.story.title), group = "Work", sub = "Case", items = items}
  end
  vh.emit("docs", {from = "Cases", list = list})
end
vh.on("docs_ask", answerDocs)
vh.on("doc_do", function(_, v)
  if type(v) == "table" and v.from == "Cases" and engine.running() then
    if v.act == "way" then engine.again() elseif board.touch(engine.running(), v.act) then dirty = true; answerDocs() end
  end
end)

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
    legwork.tick(me, now)
    if now - told > 5000 then told = now; vh.emit("event_running", {id = ID}); vh.emit("with_ask", {}) end
  elseif later.visit() then later.tick(me, now)
  elseif round % 10 == 0 and not now_ and not starting and S.mayCall(10) then
    if cfg.later and later.due() then vh.after(0, later.come)
    elseif cfg.calls and cfg.street and offerStreet() then return
    elseif cfg.calls and nextAt and S.minute() >= nextAt and S.hour() >= 8 then offer() end      -- nobody rings in the middle of the night
  end
end)
vh.on("player_died", function() if engine.running() and engine.running().step.kind == "fight" then died = true end end)
vh.on("save_loaded", function() died = false end)      -- you died and loaded a save: for that "player_spawned" has no "why". The fight is not lost in that save
vh.on("player_spawned", function(_, v)
  if type(v) == "table" and (v.why == "load" or v.why == "switch") then died = false end
  engine.pause("the game was loaded")
  later.stop("the game was loaded", "stay")
  resumeAt = vh.ticks() + 3000
  if nextAt and nextAt - S.minute() > (cfg.days + 1) * 1440 then nextAt = S.minute() + 1440; vh.store.set("next", nextAt) end      -- an older save: the clock went back
end)
vh.on_stop(function() engine.stop("the mod is off") later.stop("the mod is off") P.stop("the mod is off") end)
