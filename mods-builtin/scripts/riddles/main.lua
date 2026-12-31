-- Strange Leonida: riddles at real places of the map, without arrows, in plain text files. Built-in mod of VINCO (PolyForm Noncommercial
-- 1.0.0), off until you switch it on. In testing: nothing of it has been played in the game yet.
--   story.lua, play.lua, window.lua   the engine of Cases, the same files (tests/culture_test.py); here it is blind: it never shows the way
--   riddles.txt           the names of ours; my-riddles.txt those of the player, in its folder; howto.txt says how to write one
--   <name>.txt            a riddle, with .de.txt and .es.txt beside it. Whoever reads them knows everything
--   places.txt            the places that can be called by their name
-- What is kept belongs to the player and not to Jason or Lucia: whoever knows the answer knows it. The money goes to the one who is played.
-- Heard: "docs_ask", "doc_do", "contacts_ask", "contact_call", "save_loaded". Sent: "riddle_solved" {id, title, ending, n, own}.

local ID = "riddles"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local M = load(vh.read_file("story.lua"), "=story")()
local P = {stop = function() end, send = function() return nil, "none" end, running = function() return false end, far = function() end}      -- no cars come here
local function log(...) vh.log("riddles: " .. string.format(...)) end
local NAME, LAST, OURS = "Strange Leonida", "last-tape", 8
local MOST_OWN = 300                              -- dollars: a riddle somebody wrote for themselves is no bank
local cfg = {calls = true, days = 1, warm = false, lang = 1}
local page, notebook = vh.page(NAME), vh.page("Cards and marks")

M.PLACES, M.NAMED = {}, {}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if kind and not M.NAMED[name] then M.NAMED[name] = {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name} end
end

-- ---------------------------------------------------------------------------------------------------- the files and their languages
local stories, names, faults, reading, words = {}, {}, {}, true, {}
local function language()
  if cfg.lang > 1 then return ({"en", "de", "es"})[cfg.lang - 1] end
  local w = vh.translate("Language")
  return w == "Sprache" and "de" or w == "Idioma" and "es" or "en"
end
local function tr(id, text)
  local lang = language()
  if lang == "en" or not id then return text end
  words[id] = words[id] or {}
  if not words[id][lang] then words[id][lang] = M.words(vh.read_file(id .. "." .. lang .. ".txt")) end
  return words[id][lang][text] or vh.translate(text) or text
end
local function readAll(whole)
  stories, names, faults, words = {}, {}, {}, {}
  local function bad(file, line, text) faults[#faults + 1] = {file = file, line = line, text = text} end
  for own, list in ipairs({"riddles.txt", "my-riddles.txt"}) do
    for name in (vh.read_file(list) or ""):gmatch("[^\r\n]+") do
      name = name:match("^%s*(.-)%s*$")
      if name ~= "" and name:sub(1, 1) ~= "#" and not stories[name] then
        if not name:match("^[%w_%-]+$") or #name > 40 then bad(list, 0, '"' .. name:sub(1, 40) .. '" is no name for a riddle: letters, digits and - only')
        else
          local story, wrong = M.read(vh.read_file(name .. ".txt"))
          for _, f in ipairs(wrong) do bad(name .. ".txt", f.line, f.text) end
          if story then
            for _, pl in pairs(story.places) do if not pl.fixed then bad(name .. ".txt", pl.line, "a riddle needs a place by its name or its position: place hut: map Kudzu House"); story = nil break end end
          end
          if story then
            story.own = own == 2
            stories[name], names[#names + 1] = story, name
            for _, lang in ipairs(whole and {"de", "es"} or {}) do
              local _, miss = M.words(vh.read_file(name .. "." .. lang .. ".txt"), story)
              for _, f in ipairs(miss) do bad(name .. "." .. lang .. ".txt", f.line, f.text) end
            end
          end
        end
      end
    end
  end
  reading = false
  log("%d riddles, %d faults", #names, #faults)
  for i, f in ipairs(faults) do if i <= 20 then log("%s, line %d: %s", f.file, f.line, f.text) end end
end

-- ---------------------------------------------------------------------------------------------------- what is kept
local now_, aside, solved, marks, nextAt
local owed                                       -- rewards neither the wallet nor the account took: {sum, what, kind}, paid as soon as one of them does
local function fetch()
  local function tab(key) local t = vh.store.get(key, nil); return type(t) == "table" and t or {} end
  owed = vh.store.get("owed", nil)
  if type(owed) ~= "table" then owed = {} end
  now_ = vh.store.get("now", nil)
  if type(now_) ~= "table" or type(now_.id) ~= "string" then now_ = nil end
  aside, solved, marks = tab("aside"), tab("solved"), tab("marks")
  nextAt = tonumber(vh.store.get("next", nil))
end
fetch()
local engine, dirty, shown = nil, true, nil
local function count(own) local c = 0; for id in pairs(solved) do if stories[id] and stories[id].own == own and (own or id ~= LAST) then c = c + 1 end end return c end
local function open(story) return count(story.own) >= story.after end
local function hide() if shown then shown = nil; vh.emit("guide_off", {from = NAME}) end end

local function over(story, step, text)
  local id, has = now_ and now_.id, now_ and now_.has
  now_ = nil
  vh.store.set("now", nil)
  if not id then return end
  local first, amount, title = solved[id] == nil, nil, tr(id, story.title)
  hide()
  if first and step.pay then
    local sum = S.wage(math.min(step.pay, story.own and MOST_OWN or 5000))
    sum = math.min(5000, sum)
    local ok, why = vh.cash_add(sum)
    if not ok then ok, why = vh.bank_add(sum) end      -- a full wallet
    local kind = (step.deed or 0) < 0 and "dirty" or "prize"
    if ok then amount = "$" .. sum; vh.emit("income", {from = ID, what = title, sum = sum, kind = kind})
    else                                          -- until 2026-12-26 the riddle counted as solved and the reward was gone
      owed[#owed + 1] = {sum = sum, what = title, kind = kind}
      vh.store.set("owed", owed)
      log("not paid yet: %s", tostring(why))
    end
  end
  if step.cost then
    local sum = math.min(S.cost(step.cost), vh.cash() or 0)
    local ok, why = false, "the wallet is empty"
    if sum > 0 then ok, why = vh.cash_take(sum) end
    if ok then amount = "-$" .. sum; vh.emit("expense", {from = ID, what = title, sum = sum, kind = "fun"}) else log("not taken: %s", why) end
  end
  if first then
    solved[id] = {step = step.label, day = S.day(), has = has}
    if step.keep then marks[(story.own and "own:" or "") .. step.keep] = id end
    if step.deed and step.deed ~= 0 then S.deed("riddle", {points = math.max(-10, math.min(10, step.deed))}) end
    if step.news and not story.own then S.news(tr(id, step.news), {kind = "people", big = true}) end
  end
  aside[id] = nil
  nextAt = S.minute() + cfg.days * 1440
  vh.store.set("solved", solved) vh.store.set("aside", aside) vh.store.set("marks", marks) vh.store.set("next", nextAt)
  vh.note{kind = "receipt", title = title, text = text, amount = amount, seconds = 25}
  vh.emit("riddle_solved", {id = id, title = story.title, ending = step.label, n = count(story.own), own = story.own})
  if first and not story.own and id ~= LAST and count(false) == OURS then vh.after(27000, function() vh.note{kind = "info", title = NAME, text = "Eight cards, eight words. Lay them in the order of the tapes.", seconds = 15} end) end
  dirty = true
end
engine = load(vh.read_file("play.lua"), "=play")()(vh, S, M, P, {
  name = NAME, line = "riddle", blind = true, window = load(vh.read_file("window.lua"), "=window")()(vh), cfg = function() return cfg end, log = log, over = over,
  tr = function(text) return tr(now_ and now_.id, text) end, dog = function() end,
  save = function(state) if now_ and now_.step ~= state.step then hide() end now_ = state; vh.store.set("now", state); dirty = true end,
  clue = function(name)
    local story = now_ and stories[now_.id]
    if story and story.clues[name] then vh.note{kind = "info", title = "Cards and marks", text = tr(now_.id, story.clues[name].text), seconds = 10} end
    dirty = true
  end})

-- ---------------------------------------------------------------------------------------------------- one begins, one waits
local function putAside(why)
  if now_ then aside[now_.id] = now_; vh.store.set("aside", aside) end
  engine.stop(why)
  hide()
  now_, dirty = nil, true
  vh.store.set("now", nil)
end
local function begin(id)
  local story = stories[id]
  if not story then return false end
  if now_ and now_.id == id then engine.read() return true end
  if vh.has("mission") and vh.mission() == true then vh.notify(NAME .. ": not during a mission. Come back afterwards") return false end
  if not open(story) then vh.notify(string.format("%s: solve %d more first", NAME, story.after - count(story.own))) return false end
  if solved[id] and not story.own then vh.notify(NAME .. ": you know this place already") return false end
  if now_ then putAside("another riddle") end
  local state = aside[id]
  if not state then                               -- from the start, with what earlier riddles left behind
    state = {id = id, has = {}, places = {}}
    for name, pl in pairs(story.places) do state.places[name] = {x = pl.fixed.x, y = pl.fixed.y, z = pl.fixed.z, name = pl.fixed.name} end
    for _, name in ipairs(story.known) do if marks[(story.own and "own:" or "") .. name] then M.add(story, state.has, name) end end
  end
  aside[id] = nil
  vh.store.set("aside", aside)
  now_ = {id = id}
  log("%s begins%s", id, state.step and " where it stood" or "")
  engine.start(id, story, state.places, state)
  return true
end
local function goOn()                             -- after a load of the game or of the mod
  if not now_ or engine.running() then return end
  if not stories[now_.id] or type(now_.places) ~= "table" then now_ = nil; vh.store.set("now", nil) return end
  engine.start(now_.id, stories[now_.id], now_.places, now_)
end
local function hint()
  local run = engine.running()
  if not run then return vh.notify(NAME .. ": no riddle is open") end
  if run.step.kind ~= "find" then return vh.notify(NAME .. ": you have found the place. Look around") end
  local text = engine.hint()
  if not text then return vh.notify(NAME .. ": that was the last hint. You can have the place shown") end
  vh.note{kind = "info", title = "A hint", text = text, seconds = 20}
  dirty = true
end
local function spent() local list, most = engine.hints(); return most ~= nil and #list >= most end
local function show()                             -- whoever has had every hint may have the place
  local run = engine.running()
  if not run or run.step.kind ~= "find" then return vh.notify(NAME .. ": nothing to show") end
  if not spent() then return vh.notify(NAME .. ": take the hints first") end
  local pl = run.places[run.step.place]
  shown = run.id
  vh.emit("guide_to", {name = tr(run.id, run.story.title), x = pl.x, y = pl.y, z = pl.z, from = NAME})
  vh.notify(NAME .. ": the place is on your map")
end
local function nextOne() for _, id in ipairs(names) do local s = stories[id]; if not s.own and not solved[id] and not aside[id] and open(s) then return id end end end
local function offer()
  local id = nextOne()
  if not id then nextAt = nil return end
  S.called()
  nextAt = S.minute() + 1440
  vh.store.set("next", nextAt)
  local story = stories[id]
  if id == LAST then return vh.note{kind = "info", title = NAME, text = "Eight cards lie side by side. The last night is open.", seconds = 12} end
  vh.call{name = "Unknown number", text = tr(id, story.call.text), yes = "Listen to the tape", no = "Not now", seconds = 40, on_answer = function(a) if a == "yes" then begin(id) end end}
end

-- ---------------------------------------------------------------------------------------------------- the pages
local function state(id)
  local s = stories[id]
  return now_ and now_.id == id and "running" or aside[id] and "put aside" or solved[id] and "solved" or not open(s) and string.format("%d more first", s.after - count(s.own)) or "open"
end
local function doing()
  local run = engine.running()
  if not run then return "-" end
  local k = run.step.kind
  return k == "find" and "Find the place" or k == "talk" and "Somebody is there" or k == "choose" and "Decide" or "Look around"
end
local function fill()
  page:clear()
  page:section("Now")
  page:status("Riddle", function() return now_ and stories[now_.id] and tr(now_.id, stories[now_.id].title) or "none" end)
  page:status("What to do", doing)
  local run = engine.running()
  if run and run.step.kind == "find" then
    page:info(engine.text())
    for i, h in ipairs(engine.hints()) do page:info(i .. ": " .. h) end
  end
  page:action("Read it again", function() if engine.running() then engine.read() else vh.notify(NAME .. ": no riddle is open") end end)
  page:action("Give me a hint", hint)
  page:help("One after the other. The last one names the part of the map. It costs nothing.")
  page:action("Show me the place", show)
  page:help("Only after the last hint. Sets the marker of the map.")
  page:action("Put it aside", function() if now_ then putAside("put aside"); vh.notify(NAME .. ": put aside. Hints and answers stay") else vh.notify(NAME .. ": no riddle is open") end end)
  page:link("Cards and marks", notebook)
  for _, own in ipairs({false, true}) do
    local any = false
    for _, id in ipairs(names) do
      local s = stories[id]
      if s.own == own then
        if not any then any = true; page:section(own and "Your own riddles" or "The tapes") end
        page:action(tr(id, s.title), function() begin(id) end)
        page:help(tr(id, s.about))
        page:status(tr(id, s.title) .. " (" .. s.minutes .. " min)", function() return stories[id] and state(id) or "-" end)
      end
    end
  end
  if reading then page:info("The riddles are being read.") end
  page:section("Settings")
  cfg = page:settings({
    {id = "calls", label = "The next tape comes by phone", default = true, help = "One call when nothing else is going on. Without it you start the riddles here."},
    {id = "days", label = "Days between two tapes", min = 1, max = 7, step = 1, default = 1, help = "Days of the game."},
    {id = "warm", label = "Say warmer and colder", default = false, help = "Every 20 seconds, when you came at least 150 metres closer or went away from it."},
    {id = "lang", label = "Language of the riddles", options = {"as the menu", "English", "Deutsch", "Español"}, default = 1},
  }, function(id) if id == "lang" then dirty = true end end)
  page:section("Write your own")
  page:action("Check the riddles", function()
    readAll(true)
    dirty = true
    vh.notify(#faults == 0 and string.format("%s: %d riddles, no faults", NAME, #names) or string.format("%s: %d riddles, %d faults. They stand at the end of this page", NAME, #names, #faults))
  end)
  page:help("howto.txt in the folder of this part says how to write one. A riddle is a text file and can run nothing.")
  for i, f in ipairs(faults) do if i <= 30 then page:info(string.format("%s, line %d: %s", f.file, f.line, f.text)) end end
end
local function cards()                            -- {title, text} of what was found, in the order of the tapes
  local out = {}
  for _, id in ipairs(names) do
    local s = stories[id]
    if solved[id] then
      local list = {}
      for name, c in pairs(s.clues) do if type(solved[id].has) == "table" and solved[id].has[name] and not c.known then list[#list + 1] = c end end
      table.sort(list, function(a, b) return a.line < b.line end)
      for i, c in ipairs(list) do out[#out + 1] = {i == 1 and tr(id, s.title) or "", tr(id, c.text)} end
      if id == LAST then out[#out + 1] = {tr(id, s.title), tr(id, s.steps[solved[id].step] and s.steps[solved[id].step].text or "")} end
    end
  end
  return out
end
local function fillNotebook()
  notebook:clear()
  local list, last = cards(), stories[LAST]
  if #list == 0 then notebook:info("Empty. The words on the cards stand here.") end
  for _, c in ipairs(list) do if c[1] ~= "" then notebook:section(c[1]) end notebook:info(c[2]) end
  local any = false
  for _, name in ipairs(last and last.known or {}) do
    if marks[name] then if not any then any = true; notebook:section("What stays") end notebook:info(tr(LAST, last.clues[name].text)) end
  end
end
fill() fillNotebook()
vh.after(300, function()
  readAll()
  if not nextAt then nextAt = S.minute() + 30; vh.store.set("next", nextAt) end
  dirty = true
  if now_ then vh.after(3000, goOn) end
end)

-- ---------------------------------------------------------------------------------------------------- the phone
vh.on("docs_ask", function()
  local list, run = {}, engine.running()
  local found = cards()
  if run or #found > 0 then
    local items = {}
    if run then
      items[1] = {kind = "section", text = tr(run.id, run.story.title)}
      items[2] = {kind = "text", text = run.step.kind == "find" and engine.text() or doing()}
      for i, h in ipairs(engine.hints()) do items[#items + 1] = {kind = "text", text = i .. ": " .. h} end
      if run.step.kind == "find" then items[#items + 1] = spent() and {kind = "button", text = "Show me the place", act = "show"} or {kind = "button", text = "Give me a hint", act = "hint"} end
    end
    for _, c in ipairs(found) do items[#items + 1] = c[1] ~= "" and {text = c[1], sub = c[2]} or {kind = "text", text = c[2]} end
    list[1] = {id = "tapes", name = NAME, group = "Personal", sub = string.format("%d of %d cards", count(false), OURS), items = items}
  end
  vh.emit("docs", {from = NAME, list = list})
end)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == NAME then if v.act == "hint" then hint() elseif v.act == "show" then show() end end end)
local DORA = {"Good evening, Leonida. I bought a new microphone. It makes me sound ninety. I am ninety-one.",
  "Somebody asked me for a tenth tape. I asked for coffee. We are both waiting.",
  "Ines reads the listeners' letters now. She throws half of them away. It is the best half of the show.",
  "I drove past the wall with the tunnel. There was a new dent. Some people need two tries.",
  "People ask how it ends. It does not. They only switch off the light, and you go on talking."}
vh.on("contacts_ask", function()
  local e = solved[LAST]
  if not e then return end
  local gone = e.step == "voss"
  vh.emit("contacts", {from = ID, list = {{id = "dora", name = "Dora Quill", sub = gone and "This number is not in service" or "The Strange Hour",
    acts = {{act = "call", text = "Call her", why = gone and "Nobody picks up any more" or nil}}}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) == "table" and v.from == ID and v.act == "call" and solved[LAST] and solved[LAST].step ~= "voss" then vh.note{kind = "info", title = "Dora Quill", text = DORA[S.day() % #DORA + 1], seconds = 15} end
end)

-- ---------------------------------------------------------------------------------------------------- the clock
local resumeAt, round, warmAt, warmD = 0, 0, 0, nil
local function payOwed()                          -- every five seconds, never in a mission
  local o = owed[1]
  if not o then return end
  local sum = math.floor(tonumber(o.sum) or 0)
  if sum >= 1 and not (vh.cash_add(sum) or vh.bank_add(sum)) then return end
  table.remove(owed, 1)
  vh.store.set("owed", owed)
  if sum < 1 then return end
  vh.emit("income", {from = ID, what = tostring(o.what), sum = sum, kind = o.kind == "dirty" and "dirty" or "prize"})
  vh.note{kind = "receipt", title = tostring(o.what), text = "Your reward", amount = "$" .. sum, seconds = 12}
end
local function warmer(run, now)
  if not cfg.warm or not run or run.step.kind ~= "find" then warmD = nil return end
  if now - warmAt < 20000 then return end
  warmAt = now
  local d = S.far(S.pos(S.me()), run.places[run.step.place])
  if warmD and math.abs(warmD - d) >= 150 then vh.notify(NAME .. ": " .. (d < warmD and "warmer" or "colder")) warmD = d elseif not warmD then warmD = d end
end
vh.every(500, function()
  local me, now = S.me(), vh.ticks()
  round = round + 1
  if dirty and round % 2 == 0 then dirty = false; fill(); fillNotebook() end
  if not me or vh.paused() then return end
  if owed[1] and round % 10 == 5 and not (vh.has("mission") and vh.mission() ~= false) then payOwed() end
  local run = engine.running()
  if run then
    if vh.has("mission") and vh.mission() == true then return engine.pause("a mission runs") end
    if now < resumeAt or not S.alive(me) or vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return end
    engine.tick(me, now)
    warmer(engine.running(), now)
    if run.step.kind ~= "find" and round % 10 == 0 then vh.emit("event_running", {id = ID}) end
  elseif cfg.calls and round % 10 == 0 and not now_ and nextAt and S.minute() >= nextAt and S.hour() >= 8 and S.mayCall(10) then offer() end
end)
vh.on("player_spawned", function() engine.pause("the game was loaded") resumeAt = vh.ticks() + 3000 end)
vh.on("save_loaded", function()                   -- what is kept belongs to this save now
  engine.stop("the game was loaded")
  hide()
  fetch()
  if nextAt and nextAt - S.minute() > (cfg.days + 1) * 1440 then nextAt = S.minute() + 1440; vh.store.set("next", nextAt) end
  dirty = true
  if not reading then vh.after(3000, goOn) end
end)
vh.on_stop(function() engine.stop("the mod is off") hide() end)
