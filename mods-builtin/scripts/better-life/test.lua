-- Test of Better Life, the bundle (docs/mod-tests.md): does a part go on and off and leave nothing behind, do the rows for all parts
-- keep their word, does a broken part go alone. The parts have tests of their own. Here most of them are small stand-ins whose
-- text the test hands out in place of the real file; they talk to the test through the table BL.
local PARTS, running, pages, frames, levels = T.need("PARTS"), T.need("running"), T.need("pages"), T.need("frames"), T.need("levels")
local DISPLAYS = {"Cruise control", "Speedometer and trip computer", "Status display", "Weather display", "Wanted display", "Weapon display and crosshair", "Enemy health bars", "Threat arrows", "Game HUD automatic", "Phone apps"}
local LIFE = {"Needs", "Home and sleep", "Friends", "City traffic", "Street life", "City rhythm", "Status effects", "Map markers", "People answer"}
local ROLE = {"Injuries", "Economy & money balancer", "Small businesses", "Body feedback", "Police Supremacy", "Traffic rules", "Car care", "Rides", "City services"}

local text                                        -- part id -> what stands in its main.lua while the case runs
local function names()                            -- the parts that run, as the panel's switches show them
  local out = {}
  for _, p in ipairs(PARTS) do if T.row(p.name, "toggle").on then out[#out + 1] = p.name end end
  table.sort(out)
  return table.concat(out, ", ")
end
local function list(...)
  local out = {}
  for _, l in ipairs({...}) do for _, name in ipairs(l) do out[#out + 1] = name end end
  table.sort(out)
  return table.concat(out, ", ")
end
local function on(name) return T.row(name, "toggle").on end
local function count(t) local n = 0 for _ in pairs(t) do n = n + 1 end return n end
local atFirst = names()
-- Every part off and stand-ins in their files; afterwards the parts run that ran before.
local function stage(all)
  local was, had, read = {}, {}, vh.read_file
  for _, p in ipairs(PARTS) do was[p.id] = running[p.id] ~= nil end
  for _, k in ipairs(vh.store.keys()) do had[k] = true end
  T.press("Everything off")
  text, _G.BL = {}, {}
  T.later(function()                              -- runs after the real files are back: the last one set is undone first
    for _, k in ipairs(vh.store.keys()) do if not had[k] then vh.store.delete(k) end end
    T.need("allOff")()
    _G.BL = nil
    for _, p in ipairs(PARTS) do
      vh.store.set("on." .. p.id, was[p.id])
      if was[p.id] then T.need("start")(p) end
    end
    T.need("rebuild")()
  end)
  T.fakeVh("read_file", function(name) return text[name:match("^parts/(.+)/main%.lua$") or ""] or all and name:find("main.lua", 1, true) and all or read(name) end)
  T.wait(100)
  T.mark()
  return _G.BL
end
local function quiet()                            -- an error is meant to happen: into this list, not into the log
  local said = {}
  T.fakeVh("log", function(line) said[#said + 1] = line end)
  return function(what) for _, l in ipairs(said) do if l:find(what, 1, true) then return true end end return false end
end
-- What a part has asked the game's menu for and not given back: timers, events, keys, bars, marks on the map, questions, phone apps.
local function ledger()
  local open = {}
  local function book(name, back, what)
    local fn, undo = vh[name], back and vh[back]
    T.fakeVh(name, function(...)
      local id = fn(...)
      if id then open[what .. " " .. tostring(id)] = true end
      return id
    end)
    if undo then T.fakeVh(back, function(id) open[what .. " " .. tostring(id)] = nil return undo(id) end) end
  end
  local cancel, once = vh.cancel, vh.after
  book("every", nil, "timer")
  T.fakeVh("after", function(ms, fn)              -- a timer that ran is over by itself
    local id
    id = once(ms, function(...) open["timer " .. tostring(id)] = nil return fn(...) end)
    open["timer " .. tostring(id)] = true
    return id
  end)
  T.fakeVh("cancel", function(id) open["timer " .. tostring(id)] = nil return cancel(id) end)
  book("on", "off", "event")
  book("marker_add", nil, "mark") book("marker_add_for", "marker_remove", "mark")
  book("prompt", "note_close", "question")
  for _, name in ipairs({"talk", "call", "decide"}) do   -- answered: it is gone by itself
    local ask = vh[name]
    T.fakeVh(name, function(spec)
      local mine, id = {}, nil
      for k, v in pairs(spec) do mine[k] = v end
      mine.on_answer = function(...) open["question " .. tostring(id)] = nil if spec.on_answer then return spec.on_answer(...) end end
      id = ask(mine)
      if id then open["question " .. id] = true end
      return id
    end)
  end
  local app, away = vh.phone_app, vh.phone_remove
  T.fakeVh("phone_app", function(spec) open["app " .. spec.id] = true return app(spec) end)
  T.fakeVh("phone_remove", function(id) open["app " .. id] = nil return away(id) end)
  local meter, hotkey = vh.meter, vh.hotkey
  T.fakeVh("meter", function(id, ...) open["bar " .. id] = (...) ~= nil or nil return meter(id, ...) end)
  T.fakeVh("hotkey", function(key, fn) open["key " .. key] = fn ~= nil or nil return hotkey(key, fn) end)
  return function() local out = {} for k in pairs(open) do out[#out + 1] = k end table.sort(out) return table.concat(out, ", ") end
end

-- A part that uses everything a part can ask for.
local FULL = [[
  local n = vh.store.get("bl_runs", 0) + 1
  vh.store.set("bl_runs", n)
  BL.runs = n
  local function up(what) return function() BL[what] = (BL[what] or 0) + 1 end end
  vh.every(100, up("tick"))
  vh.after(60000, up("late"))
  vh.on("bl_test", up("event"))
  vh.on_frame(up("frame"))
  vh.on_stop(up("stopped"))
  vh.meter("bl_test", "Test", 0.5)
  vh.hotkey("F24", up("hotkey"))
  vh.marker_add({x = 1, y = 2, z = 3}, "objective")
  local page = vh.page("Test page")
  BL.cfg = page:settings({{id = "bl_level", label = "Test level", options = {"Low", "Middle", "High"}, default = 2}}, function(id, v) BL.changed = id .. " " .. v end)
  page:action("Test button", up("button"))
  page:key("bl_key", "Test key", "F23", up("key"))
  page:status("Test status", function() return "fine" end)
  BL.better = vh.better
  BL.vh = vh
  vh.phone_app{id = "bl_app", name = "Test app", view = function(path)
    return {title = "Test app", "Page " .. path, {kind = "button", text = "Do it", on = function(dir) BL.did = (BL.did or 0) + dir end}}
  end}
]]

T.case("a part goes on and off and leaves nothing behind", function()
  T.fakeVh("marker_add", function() return 7001 end) T.fakeVh("marker_remove", function() return true end)
  local open = ledger()
  local bl = stage()
  T.wait(1200)
  T.ok("all off: no part, no frame function, no bar", next(running) == nil and next(frames) == nil and next(levels) == nil and T.get("lookTimer") == nil, names())
  local before = open()
  text.needs = FULL
  T.toggle("Needs", true) T.wait(600)
  T.emit("bl_test", {}) T.wait(150)
  T.ok("on: its timer, frame function and event work", (bl.tick or 0) >= 4 and (bl.frame or 0) >= 8 and bl.event == 1, string.format("%s ticks, %s frames, %s events", bl.tick, bl.frame, bl.event))
  T.ok("on: its page is linked", T.row("Settings: Test page", "link") ~= nil)
  T.press("Test button") T.key("Test key")
  T.ok("on: its rows work", bl.button == 1 and bl.key == 1 and T.says("Test status") == "fine")
  T.ok("on: the others see its bar and that it runs", bl.better.level("bl_test") == .5 and bl.better.running("needs") and not bl.better.running("home"))
  T.ok("the panel remembers it", vh.store.get("on.needs") == true)
  local press = T.row("Test button").fn
  T.toggle("Needs", false)
  local tick, frame = bl.tick, bl.frame
  T.emit("bl_test", {}) press() T.wait(500)
  T.ok("off: nothing of it runs on", bl.tick == tick and bl.frame == frame and bl.event == 1 and bl.button == 1, string.format("%d ticks, %d frames more", bl.tick - tick, bl.frame - frame))
  T.ok("off: its own clean-up ran, once", bl.stopped == 1, bl.stopped)
  T.ok("off: no timer, event, key, bar, mark or app is left", open() == before, open())
  T.ok("off: its page is empty and not linked", T.row("Test button") == nil and T.row("Test key") == nil and T.row("Settings: Test page") == nil)
  T.ok("off: no bar for the others, no look for single mods", bl.better.level("bl_test") == nil and not bl.better.running("needs") and T.get("lookTimer") == nil)
  T.ok("the panel remembers that too", vh.store.get("on.needs") == false)
end)

T.case("a part comes back with what it kept", function()
  local bl = stage()
  text.needs, text.friends = FULL, FULL
  T.toggle("Needs", true)
  T.choose("Test level", 3)
  T.ok("it hears of its setting under its own name", bl.changed == "bl_level 3" and bl.cfg.bl_level == 3, bl.changed)
  local seen = {}
  for k, v in pairs(bl.cfg) do seen[#seen + 1] = k .. " " .. tostring(v) end
  T.ok("it can list its settings, and only its own", table.concat(seen, ", ") == "bl_level 3", table.concat(seen, ", "))
  T.toggle("Needs", false) T.toggle("Needs", true)
  T.ok("the second run", bl.runs == 2 and bl.cfg.bl_level == 3, bl.runs)
  T.ok("one page, not two", #pages.needs == 1 and T.row("Test level").value == 3)
  local tick = bl.tick or 0 T.wait(1000)
  T.ok("one timer, not two", bl.tick - tick >= 8 and bl.tick - tick <= 11, bl.tick - tick .. " in a second")
  T.toggle("Friends", true)
  T.ok("another part with the same names keeps its own", bl.runs == 1 and bl.cfg.bl_level == 2 and vh.store.get("needs.bl_runs") == 2 and vh.store.get("friends.bl_runs") == 1,
    string.format("run %s, level %s, kept %s and %s", bl.runs, bl.cfg.bl_level, vh.store.get("needs.bl_runs"), vh.store.get("friends.bl_runs")))
end)

T.case("questions, lines at the top and phone apps of a part", function()
  local bl = stage()
  text.needs, text.friends = FULL, FULL
  T.toggle("Friends", true) T.toggle("Needs", true)
  local own, answers = bl.vh, {}
  local function said(id, why) answers[#answers + 1] = id or why end
  local page, words = T.phone("needs.bl_app", "two")
  T.ok("its app on the phone, under the part's name", words == "Test app; Page two; Do it" and select(2, T.phone("friends.bl_app")) == "Test app; Page ; Do it", words)
  page[2].on(1)
  T.ok("the app's button works", bl.did == 1, bl.did)
  local opened, sign = nil, nil
  T.fakeVh("phone_open", function(id, path) opened = id .. " /" .. tostring(path) return true end)
  T.fakeVh("phone_badge", function(id, n) sign = id .. " " .. n end)
  own.phone_badge("bl_app", 3)
  T.ok("the number on its own app", sign == "needs.bl_app 3", sign)
  local mine = own.phone_open("bl_app", "x") and opened
  T.ok("it opens its own app and that of another part", mine == "needs.bl_app /x" and own.phone_open("economy.bank", "bills") and opened == "economy.bank /bills", mine .. ", " .. opened)
  own.talk{name = "Somebody", text = "Well?", options = {"Yes", {id = "never", text = "Never"}}, on_answer = said} T.answer("never")
  own.call{name = "Somebody", text = "Coming?", yes = "Yes", no = "No", on_answer = said} T.answer("no")
  own.decide{title = "Buy it", text = "All of it?", on_answer = said} T.answer(nil, "timeout")
  T.ok("the part hears every answer once", table.concat(answers, ", ") == "never, no, timeout" and T.panel() == nil, table.concat(answers, ", "))
  local prompt = own.prompt{text = "Knock", on_use = function() answers[#answers + 1] = "used" end}
  T.answer("use") T.answer("use")
  T.ok("a prompt stays until the part closes it", #answers == 5 and T.panel() ~= nil, #answers - 3 .. " times used")
  own.note_close(prompt)
  T.ok("closed", T.panel() == nil and next(running.needs.panels) == nil)
  own.prompt{text = "Knock", on_use = said} own.call{name = "Somebody", text = "Still there?", yes = "Yes", no = "No", on_answer = said} own.talk{name = "Somebody", text = "Hello", options = {"Hello"}, on_answer = said}
  own.task_line("bl_line", {left = "Test", mid = "0:10", right = "$5"})
  T.ok("a line at the top, under the part's name", T.task("needs.bl_line") == "Test | 0:10 | $5" and select(2, T.panel()) == 3, T.task("needs.bl_line"))
  T.toggle("Needs", false)
  T.ok("off: its questions go unanswered", T.panel() == nil and #answers == 5, select(2, T.panel()) or 0)
  page[2].on(1)
  T.ok("off: its app is gone, a page still open does nothing", not pcall(T.phone, "needs.bl_app") and bl.did == 1)
  T.ok("the other part keeps its app", T.phone("friends.bl_app") ~= nil)
  T.wait(1100)
  T.ok("off: its line is gone", T.task("needs.bl_line") == nil, T.task("needs.bl_line"))
end)

T.case("Phone apps on an older menu", function()
  stage()
  local has = vh.has
  T.fakeVh("has", function(what) return what ~= "phone_app" and has(what) end)
  T.toggle("Phone apps", true)
  T.ok("it starts, says so on its page and puts nothing on the phone", on("Phone apps") and T.row("Settings: Phone apps", "link") ~= nil and T.row("Letters", "status") == nil and not pcall(T.phone, "phone.mail"))
end)

T.case("each real part on and off", function()
  local open = ledger()
  stage()
  local before, left, slow = open(), {}, {}
  for _, p in ipairs(PARTS) do
    T.toggle(p.name, true)
    if not on(p.name) then slow[#slow + 1] = p.name end
    T.wait(700)
    T.toggle(p.name, false)
    T.wait(100)
    if open() ~= before then left[#left + 1] = p.name .. ": " .. open() before = open() end
    if running[p.id] or frames[p.id] then left[#left + 1] = p.name .. " runs" end
  end
  T.ok("every one starts", #slow == 0 and #PARTS >= 30, #PARTS .. " parts; " .. table.concat(slow, ", "))
  T.ok("none leaves anything behind", #left == 0 and next(levels) == nil, table.concat(left, "; "))
end)

T.case("the quick start", function()
  stage("")
  T.toggle("Street race", true) T.toggle("Hardcore", true) T.toggle("Firefights", true)
  local taste = {"Street race", "Hardcore", "Firefights"}
  T.press("Everyday life")
  T.ok("everyday life", names() == list(DISPLAYS, LIFE, taste), names())
  T.ok("it says so", T.told("Better Life: Everyday life") and not T.told("Not started"), T.notices())
  T.press("Full role play")
  T.ok("full role play is all of that and more", names() == list(DISPLAYS, LIFE, ROLE, taste), names())
  T.press("Only the displays")
  T.ok("only the displays: the rest goes, matters of taste stay", names() == list(DISPLAYS, taste), names())
  T.ok("kept for the next start", vh.store.get("on.status") == true and vh.store.get("on.needs") == false and vh.store.get("on.hardcore") == true)
  T.toggle("Hardcore", false) T.press("Full role play")
  T.ok("what was off of those stays off", not on("Hardcore") and not on("Route arrows") and not on("Game probe"), names())
  T.mark() T.press("Everything off")
  T.ok("everything off", names() == "" and next(running) == nil and T.told("every part is off"), names())
  local kept = true
  for _, p in ipairs(PARTS) do kept = kept and vh.store.get("on." .. p.id) == false end
  T.ok("and stays off at the next start", kept)
  local log = quiet()
  text.weather = "this is no Lua" T.mark()
  T.press("Only the displays")
  T.ok("one part that can't start is named, the others run", T.told("Not started: Weather display") and not on("Weather display") and on("Status display") and vh.store.get("on.weather") == false, T.notices())
end)

T.case("the look of all widgets", function()
  stage()
  local state, asked = {size = 100, opacity = 100, design = 1}, nil
  T.fakeVh("widget_look", function(what, set)
    if what ~= "all" then return nil end
    for k, v in pairs(set or {}) do state[k] = v end
    return {size = state.size, opacity = state.opacity, design = state.design}
  end)
  T.fakeVh("row", function(tab, label) asked = tab .. " > " .. label return true, true end)
  T.wait(700)
  local function shows(label) local r = T.row(label) return r and r.options[r.value] end
  T.ok("the panel shows the look as it is", shows("Size of all widgets") == "100 %" and shows("Opacity of all widgets") == "100 %" and shows("Design of all widgets") == "VINCØ", shows("Size of all widgets"))
  T.slide("Size of all widgets", 130) T.slide("Opacity of all widgets", 45)
  T.ok("size and opacity", state.size == 130 and state.opacity == 45, state.size .. " %, " .. state.opacity .. " %")
  for i, name in ipairs({"VINCØ", "Game dark", "Game light", "No background", "Glass", "Pulse"}) do
    state.design = i % 6 + 1
    T.choose("Design of all widgets", name)
    T.ok("design " .. name, state.design == i, state.design)
  end
  state.size, state.design = 80, 6
  T.wait(700)
  T.ok("changed elsewhere: the panel follows", shows("Size of all widgets") == "80 %" and shows("Design of all widgets") == "Pulse", shows("Size of all widgets") .. ", " .. shows("Design of all widgets"))
  T.press("Move widgets with the mouse")
  T.ok("it opens the menu's own arranging", asked == "View > Arrange widgets on the screen" and T.notices() == "", asked)
  T.fakeVh("row", function() return nil, "not in this menu" end)
  T.press("Move widgets with the mouse")
  T.ok("refused: it says why", T.told("not in this menu"), T.notices())
end)

T.case("how you are, and the guides", function()
  local bl = stage()
  local answers = [[ vh.on("day_ask", function(_, v) BL.asked = (BL.asked or 0) + 1 BL.peek = v and v.peek vh.emit("day_line", {from = "%s", text = "%s"}) end) ]]
  T.ok("nothing without parts", T.row("Body", "status") == nil and T.row("Guide for") == nil)
  text.needs, text.friends = answers:format("Body", "food 80 percent"), answers:format("Friends", "two friends") .. "BL.friend = true"
  T.toggle("Needs", true)
  T.set("askedAt", -99999)
  T.ok("first it asks", T.says("Body") == "nothing yet" and T.row("Friends", "status") == nil, T.says("Body"))
  T.till(2000, function() return T.says("Body") ~= "nothing yet" end)
  T.ok("then it shows the answer", T.says("Body") == "food 80 percent" and bl.peek == true, T.says("Body"))
  for _ = 1, 10 do T.says("Body") T.wait(100) end
  T.ok("it asks once in three seconds", bl.asked == 1, bl.asked)
  T.wait(2200) T.says("Body") T.wait(100)
  T.ok("and then again", bl.asked == 2, bl.asked)
  T.toggle("Needs", false)
  T.set("askedAt", vh.ticks())                    -- nothing is asked now: what stands there is only what was kept
  T.toggle("Needs", true)
  T.ok("off and on again: no old answer", T.says("Body") == "nothing yet", T.says("Body"))
  T.set("askedAt", -99999)
  T.ok("but a new one", T.till(2000, function() return T.says("Body") == "food 80 percent" end), T.says("Body"))
  T.toggle("Friends", true)
  T.wait(3100) T.row("Friends", "status").fn() T.wait(200)
  T.ok("a line for each part", T.row("Friends", "status").fn() == "two friends" and T.says("Body") == "food 80 percent")
  local played, title
  T.fakeVh("guide", function(steps, name) played, title = steps, name return true end)
  T.ok("a guide for each running part", table.concat(T.row("Guide for").options, ", ") == "Needs, Friends", table.concat(T.row("Guide for").options, ", "))
  T.choose("Guide for", "Friends") T.press("Start the guide")
  local clean = played and #played > 0
  for _, line in ipairs(played or {}) do clean = clean and line:sub(1, 1) ~= "#" and line:sub(1, 6) ~= "title:" end
  T.ok("the chosen one plays, step by step", title == "Friends" and clean, title .. ", " .. #(played or {}) .. " steps")
  T.toggle("Friends", false) T.press("Start the guide")
  T.ok("that part off: the guide of the one that is left", title == "Needs", title)
  T.toggle("Needs", false)
  T.ok("both off: no line, no guide", T.row("Body", "status") == nil and T.row("Guide for") == nil)
end)

T.case("two parts on the same key", function()
  local bl = stage()
  local one = [[ local page = vh.page("%s page") page:key("bl_%s", "%s key", "%s", function() BL.%s = true end) ]]
  text.needs, text.friends = one:format("First", "first", "First", "F23", "first"), one:format("Second", "second", "Second", "F24", "second")
  T.toggle("Needs", true) T.toggle("Friends", true) T.wait(2200)
  T.ok("two keys: nothing to say", T.need("clashShown") == "" and T.notices() == "", T.notices())
  vh.store.set("key.bl_second", vh.key_code("F23")) T.wait(2200)
  T.ok("the player gives both the same: it says which", T.told("the same key for Needs: First key and Friends: Second key"), T.notices())
  T.ok("and the panel shows it", T.need("clashShown"):find("First key and Friends: Second key", 1, true) ~= nil, T.need("clashShown"))
  T.mark() T.wait(2200)
  T.ok("said once", T.notices() == "", T.notices())
  T.toggle("Needs", false)
  T.ok("one of them off: no clash", T.need("clashShown") == "", T.need("clashShown"))
  T.toggle("Needs", true)
  T.ok("on again: the panel shows it at once", T.need("clashShown") ~= "")
  vh.store.set("key.bl_second", vh.key_code("F24")) T.wait(2200)
  T.ok("another key: solved", T.need("clashShown") == "", T.need("clashShown"))
end)

T.case("a part that breaks goes alone", function()
  local log = quiet()
  local bl = stage()
  local bad = [[ vh.every(100, function() if (BL.bad or 0) > 0 then BL.bad = BL.bad - 1 error("bang") end BL.fine = (BL.fine or 0) + 1 end)
    vh.on_stop(function() BL.stopped = (BL.stopped or 0) + 1 end) ]]
  text.needs, text.friends = bad, [[ vh.every(100, function() BL.other = (BL.other or 0) + 1 end) ]]
  T.toggle("Needs", true) T.toggle("Friends", true)
  bl.bad = 2 T.wait(600)
  T.ok("two errors: it goes on, the log has them", on("Needs") and bl.fine >= 2 and T.notices() == "" and log("needs: error 2: ") and log("bang"), T.notices())
  bl.bad = 1 T.wait(300)
  T.ok("the third within a minute: it stops and says so", not on("Needs") and running.needs == nil and T.told("Needs stopped after errors, the other parts go on"), T.notices())
  T.ok("its own clean-up ran", bl.stopped == 1, bl.stopped)
  local other = bl.other T.wait(500)
  T.ok("the other part goes on", on("Friends") and bl.other >= other + 4, bl.other - other .. " more")
  T.toggle("Needs", true) T.wait(200)
  local e = T.need("running").needs.errors
  bl.bad = 2 T.wait(400)
  for i = 1, #e do e[i] = e[i] - 61000 end
  bl.bad = 2 T.wait(400)
  T.ok("four errors over more than a minute: it goes on", on("Needs"), #e .. " within the minute")
end)

T.case("a part that breaks half way through", function()
  local log = quiet()
  local bl = stage()
  local dark
  T.fakeVh("dim", function(amount) dark = amount end)
  text.needs = [[ vh.on("bl_sleep", function() vh.after(10, function() vh.dim(1, 100) vh.wait(300) error("in the middle") end) end) vh.on_stop(function() BL.stopped = true end) ]]
  T.toggle("Needs", true)
  T.emit("bl_sleep", {}) T.wait(200)
  T.ok("the screen is dark", dark == 1 and on("Needs"), dark)
  T.wait(400)
  T.ok("one error is enough: off, and light again", not on("Needs") and dark == 0 and bl.stopped == true and T.told("Needs stopped after errors"), T.notices())
end)

T.case("a part that does not even start", function()
  local log = quiet()
  local open = ledger()
  local bl = stage()
  local before = open()
  text.needs, text.friends = "this is no Lua", [[ vh.every(100, function() BL.tick = true end) vh.on("bl_test", function() end) vh.page("Half a page"):action("Half a row", function() end) error("bang") ]]
  T.toggle("Needs", true)
  T.ok("not Lua: refused with a word", not on("Needs") and vh.store.get("on.needs") == false and T.told("Needs did not start"), T.notices())
  T.mark() T.toggle("Friends", true) T.wait(300)
  T.ok("broken at the start: refused with a word", not on("Friends") and T.told("Friends did not start") and T.told("bang"), T.notices())
  T.ok("and what it had begun is gone", bl.tick == nil and open() == before and T.row("Half a row") == nil and T.row("Settings: Half a page") == nil, open())
  if T.rehearsal then                             -- in the game it would stand still for a moment
    text.needs = [[ vh.on("bl_loop", function() while true do end end) ]]
    T.toggle("Needs", true) T.mark() T.emit("bl_loop", {}) T.wait(300)
    T.ok("an endless loop: off at once", not on("Needs") and T.told("Needs stopped after errors"), T.notices())
  end
end)

T.case("the single mod wins", function()
  local single = "Needs"
  T.fakeVh("row_state", function(tab, name) return true, tab == "Built-in" and name == single end)
  local bl = stage()
  text.needs, text.home = FULL, [[ vh.every(100, function() end) ]]
  T.toggle("Needs", true)
  T.ok("the single mod is on: the part stays off and says why", not on("Needs") and bl.runs == nil and T.told("the single mod Needs is on") and vh.store.get("on.needs") == false, T.notices())
  single = "Sleep" T.mark() T.toggle("Home and sleep", true)
  T.ok("also one from before that the part took in", not on("Home and sleep") and T.told("the single mod Sleep is on"), T.notices())
  single = nil T.toggle("Home and sleep", true) T.toggle("Needs", true)
  T.ok("no single mod: both run", on("Needs") and on("Home and sleep"))
  T.wait(2300) T.ok("and go on", on("Needs") and on("Home and sleep"))
  single = "Needs" T.mark() T.emit("mod_loaded", {}) T.wait(800)
  T.ok("the single mod goes on later: the part goes off and says so", not on("Needs") and on("Home and sleep") and T.told("Needs is off, the single mod Needs is on") and vh.store.get("on.needs") == false, T.notices())
  T.ok("nothing of it is left", bl.stopped == 1 and levels.bl_test == nil)
  single = "Buy a home" T.mark() T.wait(1300)
  T.ok("without that event it is seen within a second or so", not on("Home and sleep") and T.told("the single mod Buy a home is on"), T.notices())
end)

T.case("the menu hands over a set of displays", function()
  local bl = stage()
  local away = 0
  text.gamehud = 'vh.page("Game HUD automatic") vh.on("gamehud_away", function() BL.away = (BL.away or 0) + 1 end)'
  local function told() return bl.away or 0 end
  T.toggle("Threat arrows", true)
  T.emit("interface", {arrows = true, markers = true, threats = false, bars = false, gamehud = true}) T.wait(1000)
  T.ok("those of the set go on, the others off", on("Route arrows") and on("Map markers") and on("Game HUD automatic") and not on("Threat arrows") and not on("Enemy health bars"), names())
  away = told() T.ok("the game's own displays are to go", away == 1, away .. " times told")
  T.emit("interface", {gamehud = false}) T.wait(1000)
  T.ok("only what is named changes", on("Route arrows") and on("Map markers") and not on("Game HUD automatic") and told() == away, names())
  T.emit("interface", "nonsense") T.emit("interface", {arrows = "yes"}) T.wait(300)
  T.ok("nonsense changes nothing", on("Route arrows") and on("Map markers"), names())
end)

T.case("a part switches another, and what the parts cost", function()
  local bl = stage()
  local said = {}
  local log = vh.log
  T.fakeVh("log", function(line) said[#said + 1] = line return log(line) end)
  text.needs, text.friends = "BL.better = vh.better", FULL
  T.toggle("Needs", true)
  bl.better.switch("friends", true) T.wait(250)
  T.ok("on", on("Friends") and vh.store.get("on.friends") == true)
  T.set("nextCost", 0) T.wait(200)
  T.ok("the log says what it costs", (table.concat(said, "\n"):match("cost of the parts[^\n]*") or ""):find("friends %d") ~= nil, said[#said])
  bl.better.switch("friends", false) T.wait(250)
  T.ok("off", not on("Friends") and on("Needs") and vh.store.get("on.friends") == false)
end)

T.case("Check the game", function()
  local RESULTS = "=check"
  T.press("Check now")
  T.ok("it says how many answers are fine", T.notices():find("Better Life: %d+ of 11 answers are fine") ~= nil, T.notices())
  T.value("answers", T.notices())
  for _, name in ipairs({"You and your place", "The clock", "Health"}) do T.ok(name, T.says(name) ~= "-" and T.says(name):sub(1, 1) ~= "!", T.says(name)) end
  for _, name in ipairs({"Wallet and bank", "Roads near you", "Phone", "What the law keeps"}) do T.game(name, T.says(name) ~= "-" and T.says(name):sub(1, 1) ~= "!", T.says(name)) end
  T.mark() T.press("Start or stop the watch")
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.wait(400)
  T.ok("the watch runs for two minutes", T.told("watching") and T.says("Watching"):find("^11%d s left") ~= nil, T.says("Watching"))
  T.fake("PED::IS_PED_SHOOTING", true) T.wait(400)
  T.ok("a change is counted", tonumber(T.says("Watching"):match("(%d+) changes")) >= 1, T.says("Watching"))
  T.press("Start or stop the watch") T.wait(400)
  T.ok("stopped", T.says("Watching") == "off" and T.told("the watch is over"), T.says("Watching"))
  local near, line = {}, nil
  T.fakeVh("nearby_people", function() return near end)
  T.fakeVh("say", function(_, what) line = what return true end)
  T.mark() T.press("Test: the nearest person says it")
  T.ok("nobody there: it says so", T.told("nobody on foot near you") and line == nil, T.notices())
  near = {vh.native("PLAYER::PLAYER_PED_ID")}
  T.fake("PED::IS_PED_HUMAN", true) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.choose("A person says", "Thanks") T.press("Test: the nearest person says it")
  T.ok("the nearest one says the chosen line", line == "thanks" and T.told("took the line"), line)
end)

T.case("what is on from the start", function()
  local first = {}
  for _, p in ipairs(PARTS) do if p.on then first[#first + 1] = p.name end end
  T.ok("the displays, the crosshair, cruise control, the status effects, the phone apps and Bleeding out, as the guide says", list(first) == list(DISPLAYS, {"Status effects", "Bleeding out"}), list(first))
  T.ok("the test leaves the parts as they were", names() == atFirst, names())
end)
