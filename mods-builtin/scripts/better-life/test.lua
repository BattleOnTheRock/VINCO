-- Test of Better Life, the bundle (docs/mod-tests.md): does a part go on and off and leave nothing behind, do the rows for all parts
-- keep their word, does a broken part go alone. The parts have tests of their own. Here most of them are small stand-ins whose
-- text the test hands out in place of the real file; they talk to the test through the table BL.
local PARTS, running, pages, frames, levels = T.need("PARTS"), T.need("running"), T.need("pages"), T.need("frames"), T.need("levels")
local DISPLAYS = {"Cruise control", "Speedometer and trip computer", "Status display", "Weather display", "Wanted display", "Weapon display and crosshair", "Enemy health bars", "Threat arrows", "Game HUD automatic", "Phone apps"}
local LIFE = {"Needs", "Home and sleep", "Friends", "City traffic", "Street life", "City rhythm", "Status effects", "Map markers", "People answer"}
local ROLE = {"Injuries", "Economy & money balancer", "Small businesses", "Body feedback", "Police Supremacy", "Traffic rules", "Car care", "Rides", "City services", "Crime scene", "Traffic stop", "Licence and wallet", "Work", "Planner", "Conversations", "City news"}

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
  T.toggle("Needs", true) T.till(4000, function() return (bl.tick or 0) >= 4 and (bl.frame or 0) >= 8 end)      -- a frame may take a quarter of a second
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

T.case("a part brings the one it cannot do without, unless you switched that off", function()
  stage()
  T.fakeVh("notify", function() end)
  vh.store.delete("on.city-services")
  T.toggle("Police Supremacy", true) T.wait(200)
  T.ok("City services came with it", running["city-services"] ~= nil and vh.store.get("on.city-services") == true)
  T.toggle("City services", false) T.toggle("Police Supremacy", false) T.toggle("Police Supremacy", true) T.wait(200)
  T.ok("switched off by you it stays off", running["city-services"] == nil and vh.store.get("on.city-services") == false)
end)

T.case("what is not finished is said where you switch it on", function()
  stage() text.prison, text.news = "", ""
  local tries = T.says("Experimental")
  T.ok("the experimental parts by name", tries:find("Prison", 1, true) ~= nil and tries:find("Storm season", 1, true) ~= nil and not tries:find("Needs", 1, true), tries)
  local said, plain
  for _, p in ipairs(PARTS) do if p.id == "prison" then said = T.need("told")(p) elseif p.id == "news" then plain = T.need("told")(p) == p.about end end
  T.ok("its help says what is missing", #said > 120 and plain, said)
  T.mark() T.toggle("Prison", true) T.ok("and it is said once more when it goes on", #T.notices() > 0 and on("Prison"), T.notices())
  T.mark() T.toggle("City news", true) T.ok("not for the others", T.notices() == "" or not T.told("Experimental"), T.notices())
  for _, s in ipairs(T.need("STYLES")) do for _, id in ipairs(s.mods and {} or s.parts) do for _, p in ipairs(PARTS) do if p.id == id and p.experimental then T.ok("no quick start brings " .. p.name, false) end end end end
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
  local tick, own = bl.tick or 0, 0               -- a timer of our own beside it: slow frames keep both from their full ten in a second
  local beside = vh.every(100, function() own = own + 1 end)
  T.wait(1000) vh.cancel(beside)
  T.ok("one timer, not two", own >= 3 and math.abs(bl.tick - tick - own) <= 1 and bl.tick - tick <= 11, bl.tick - tick .. " in a second, ours " .. own)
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
    T.wait(500)
    T.toggle(p.name, false)
    T.wait(100)
    if open() ~= before then left[#left + 1] = p.name .. ": " .. open() before = open() end
    if running[p.id] or frames[p.id] then left[#left + 1] = p.name .. " runs" end
  end
  T.ok("every one starts", #slow == 0 and #PARTS >= 30, #PARTS .. " parts; " .. table.concat(slow, ", "))
  T.ok("none leaves anything behind", #left == 0 and next(levels) == nil, table.concat(left, "; "))
end)

T.case("Creator's Choice: everything that belongs to it, what is missing, and the way back", function()
  stage("")
  T.toggle("Weather display", false) T.toggle("Backroom", true)
  local mine = names()
  local asked, off = {}, {["Taxi fares"] = false, ["Doors"] = false, ["Pet dog"] = true}
  T.fakeVh("row_state", function(_, row) if off[row] == nil then return nil, "no such row" end return true, off[row] end)
  T.fakeVh("row", function(_, row, on) asked[#asked + 1] = row off[row] = on return true end)
  T.press("Creator's Choice") T.wait(400)
  local want, missing = {}, {}
  for _, s in ipairs(T.need("STYLES")) do for _, id in ipairs(s.parts) do want[id] = true end end
  for _, p in ipairs(PARTS) do if (want[p.id] == true) ~= (running[p.id] ~= nil) and p.id ~= "backroom" then missing[#missing + 1] = p.name end end
  T.ok("every part of it runs, and no other", #missing == 0, table.concat(missing, ", "))
  T.ok("what it does not know stays as it was", on("Backroom") and not on("Hardcore"))
  table.sort(asked)
  T.ok("the mods beside it that were off, once", table.concat(asked, ", ") == "Doors, Taxi fares", table.concat(asked, ", "))
  T.ok("no two of its parts share a key", T.need("clashes")() == "", T.need("clashes")())
  T.wait(1500)
  T.ok("nothing is missing", T.says("Your round is missing") == "nothing, it is all there", T.says("Your round is missing"))
  T.toggle("City news", false) off["Pet dog"] = false T.wait(1100)
  T.ok("what is off is named", T.says("Your round is missing") == "City news, Pet dog", T.says("Your round is missing"))
  T.toggle("Prison", false) T.toggle("Prison", true)
  T.press("Switch on what is missing") T.wait(400)
  T.ok("one press brings it", on("City news") and off["Pet dog"] == true)
  T.toggle("Shops and counters", false) T.press("It is fine without") T.wait(1100)
  T.ok("fine without: not called missing any more", T.says("Your round is missing") == "nothing, it is all there" and not on("Shops and counters"))
  T.press("Back to my own switches")
  T.ok("the way back", names() == mine and vh.store.get("style") == nil, names() .. " / " .. mine)
end)

T.case("the choice of the setup", function()
  local bl = stage("")
  T.fakeVh("row_state", function(_, row) if row == "Taxi fares" then return true, false end return nil, "no such row" end)
  local asked = 0
  T.fakeVh("row", function() asked = asked + 1 return true end)
  for _, p in ipairs(PARTS) do vh.store.delete("on." .. p.id) end
  T.toggle("Needs", false) T.toggle("Storm season", false) vh.store.set("style.told", nil)
  local before = names()
  T.emit("life_choice", "rubbish") T.emit("life_choice", {style = "chaos", n = 3}) T.emit("life_choice", {style = "creator"}) T.wait(200)
  T.ok("rubbish changes nothing", names() == before and vh.store.get("style") == nil)
  T.emit("life_choice", {style = "creator", replace = false, n = 3}) T.wait(300)
  T.ok("the parts come on, your own switches stay", on("Prison") and on("Hospital") and not on("Needs") and not on("Storm season"), names())
  T.ok("and are named as missing", T.says("Your round is missing") == "Needs, Storm season", T.says("Your round is missing"))
  T.ok("a mod that was left out in the setup is meant", asked == 0)
  T.toggle("Prison", false) T.emit("life_choice", {style = "creator", replace = true, n = 3}) T.wait(300)
  T.ok("the same choice counts once", not on("Prison") and not on("Needs"))
  T.emit("life_choice", {style = "roleplay", replace = true, n = 4}) T.wait(300)
  T.ok("a new one over your own switches, as you ticked", on("Needs") and on("Economy & money balancer") and not on("Storm season"))
  local bad = true
  for _, v in ipairs({"x", 9, {}, -1}) do vh.store.set("style", v) vh.store.set("style.fine", "x") bad = bad and pcall(T.need("rebuild")) end
  T.ok("a damaged store is no style", bad)
  vh.store.delete("style") vh.store.delete("style.fine")
end)

T.case("start from the beginning: what waits, what opens, and the old life", function()
  local bl = stage("")
  local B = T.need("begin")
  local old = {}
  for _, k in ipairs(vh.store.keys()) do if k:find("^economy%.") or k:find("^licence%.") or k:find("^aside%.") then old[k] = vh.store.get(k) vh.store.delete(k) end end
  T.later(function()
    for _, k in ipairs({"style", "style.fine", "style.before", "style.told"}) do vh.store.delete(k) end
    for _, p in ipairs(PARTS) do if running[p.id] then T.need("stop")(p, "test", "off") end end
    for _, k in ipairs(vh.store.keys()) do if k:find("^economy%.") or k:find("^licence%.") or k:find("^aside%.") then vh.store.delete(k) end end
    for k, v in pairs(old) do vh.store.set(k, v) end
    vh.store.delete("begin") B.reload()
  end)
  vh.store.delete("begin") B.reload()
  for _, name in ipairs({"Economy & money balancer", "Licence and wallet", "Friends", "City services", "News", "Business"}) do pcall(T.toggle, name, true) end
  T.ok("without a start everything is open", B.open("economy") and B.open("settled") and B.open("nonsense") and B.start and not B.on() and on("Economy & money balancer"))
  vh.store.set("economy.who_1", {held = 500}) T.need("round").begin()
  T.ok("not while the bank holds money of yours", not B.on() and T.told("The bank holds money"), T.notices())
  vh.store.set("economy.who_1", {score = 700}) vh.store.set("economy.cfg.life", 4) vh.store.set("licence.mark", "mine")
  T.toggle("Storm season", true)
  T.need("round").begin()
  T.ok("it begins, and First week shows it", B.on() and B.life() and on("First week") and on("City services"))
  T.ok("what has no step yet does not run", not running.economy and not running.licence and not running.friends and not running.storm, names())
  T.ok("... but stays switched on", vh.store.get("on.economy") == true and vh.store.get("on.licence") == true)
  T.ok("the old life lies aside, the settings stay", vh.store.get("licence.mark") == nil and vh.store.get("aside.licence.mark") == "mine" and vh.store.get("economy.cfg.life") == 4)
  local ok, why = B.open("economy") T.ok("one sentence says what is missing", ok == false and why == "First you need a bank account", why)
  T.ok("nothing before its turn", not select(1, B.open("account")) and B.steps()[1].id == "id" and B.steps()[2].state == "waits")
  B.done("id")
  T.emit("life_choice", {style = "roleplay", start = true, replace = false, n = 987654}) T.wait(120)
  T.ok("the setup once more: the start goes on", B.on() and B.open("id"))
  T.ok("the card opens the licence, friends come later", running.licence and not running.friends and not running.economy)
  local first = B.next(10) T.ok("one of them a day", first ~= nil and running[first.id] ~= nil and B.next(10) == nil and running[first.id] ~= nil, first and first.id)
  B.done("account") T.ok("the account opens the money", running.economy ~= nil)
  T.need("round").old()
  T.ok("the old life is back, whole", vh.store.get("licence.mark") == "mine" and vh.store.get("economy.who_1") ~= nil and not B.on() and not B.life() and vh.store.get("aside.licence.mark") == nil)
  T.mark() T.emit("life_choice", {style = "roleplay", start = true, replace = false, n = 987655}) T.wait(120)
  T.ok("the setup once more: a start that is kept aside is not thrown away", not B.on() and B.kept() == "start" and vh.store.get("licence.mark") == "mine" and T.told("is kept aside"), T.notices())
  T.need("round").old()
  T.ok("and the start is where it was", B.on() and B.open("account") and not B.open("drive"))
  T.need("round").begin()
  T.ok("begun again: at zero, and the old life still lies there", B.on() and not B.open("id") and vh.store.get("aside.licence.mark") == "mine")
  T.toggle("First week", false)
  T.ok("ended with First week: everything runs", not B.on() and running.economy and running.friends and running.licence)
  for _, v in ipairs({"x", 7, {}, {on = true}, {on = true, got = "x", later = {}}, {on = 1, got = {}, later = {}, life = 3, kept = 4}}) do
    vh.store.set("begin", v) B.reload()
    T.ok("a damaged store holds nothing back", B.open("economy") and B.kept() == nil and #B.steps() > 0, tostring(v))
  end
end)

T.case("the quick start", function()
  stage("")
  T.toggle("Hardcore", true) T.toggle("Route arrows", true)
  local taste = {"Hardcore", "Route arrows"}
  T.press("Everyday life")
  T.ok("everyday life", names() == list(DISPLAYS, LIFE, taste), names())
  T.ok("it says so", T.told("Better Life: Everyday life") and not T.told("Not started"), T.notices())
  T.press("Full role play")
  T.ok("full role play is all of that and more", names() == list(DISPLAYS, LIFE, ROLE, taste), names())
  T.press("Only the displays")
  T.ok("only the displays: the rest goes, matters of taste stay", names() == list(DISPLAYS, taste), names())
  T.ok("kept for the next start", vh.store.get("on.status") == true and vh.store.get("on.needs") == false and vh.store.get("on.hardcore") == true)
  T.toggle("Hardcore", false) T.toggle("Route arrows", false) T.press("Full role play")
  T.ok("what was off of those stays off", not on("Hardcore") and not on("Route arrows"), names())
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
  for i, name in ipairs({"VINCØ", "Game dark", "Game light", "No background", "Glass", "Pulse", "Slate"}) do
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
  T.wait(3100) T.row("Friends", "status").fn() T.till(2000, function() return T.row("Friends", "status").fn() == "two friends" end)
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
  vh.store.set("key.friends.bl_second", vh.key_code("F23")) T.wait(2200)
  T.ok("the player gives both the same: it says which", T.told("the same key for Needs: First key and Friends: Second key"), T.notices())
  T.ok("and the panel shows it", T.need("clashShown"):find("First key and Friends: Second key", 1, true) ~= nil, T.need("clashShown"))
  T.mark() T.wait(2200)
  T.ok("said once", T.notices() == "", T.notices())
  T.toggle("Needs", false)
  T.ok("one of them off: no clash", T.need("clashShown") == "", T.need("clashShown"))
  T.toggle("Needs", true)
  T.ok("on again: the panel shows it at once", T.need("clashShown") ~= "")
  vh.store.set("key.friends.bl_second", vh.key_code("F24")) T.wait(2200)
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
  local other = bl.other T.till(3000, function() return bl.other >= other + 4 end)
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

-- L6-1: a function that waited went on after its part was off, into a run nobody clears any more.
T.case("a part that waited is over when it goes off", function()
  local log = quiet()
  local bl = stage()
  local dark
  T.fakeVh("dim", function(amount) dark = amount return true end)
  text.needs = [[
    BL.vh = vh
    vh.after(100, function()
      vh.dim(1, 100)
      BL.began = true
      vh.wait(1000)
      BL.woke = true
      BL.mark = vh.marker_add({x = 1, y = 2, z = 3}, "objective")
      vh.dim(1, 100)
    end)
    vh.every(100, function() BL.round = (BL.round or 0) + 1 vh.wait(1000) BL.woke = true end) ]]
  T.toggle("Needs", true) T.till(3000, function() return bl.began and bl.round end)
  T.ok("it waits in the dark", bl.began and dark == 1 and not bl.woke, tostring(dark))
  T.toggle("Needs", false)
  T.ok("off in the dark: light again, though the part put nothing back", dark == 0, tostring(dark))
  T.wait(1600)
  T.ok("the functions that waited do not go on", not bl.woke and bl.mark == nil and dark == 0, "woke " .. tostring(bl.woke) .. ", mark " .. tostring(bl.mark) .. ", dark " .. tostring(dark))
  T.ok("and that is no error of the part", not log("needs: error"))
  local open = ledger()
  local before, own, f = open(), bl.vh, function() bl.late = true end
  local got = {own.every(50, f), own.after(50, f), own.on("bl_test", f), own.marker_add({x = 1, y = 2, z = 3}, "objective"), own.prompt{text = "Knock", on_use = f}}
  own.on_frame(f) own.meter("bl_late", "Late", 0.5) own.dim(1, 100)
  T.emit("bl_test", {}) T.wait(300)
  T.ok("what a run that is over still asks for is not given", next(got) == nil and open() == before and not bl.late and frames.needs == nil and levels.bl_late == nil and dark == 0 and T.panel() == nil, open())
end)

-- L6-3: all frame functions run in one call of the menu. After an endless loop in one part the menu leaves that call a fiftieth of its
-- work, and the parts behind it were stopped as endless too. The order was that of a hash table.
T.case("the frame functions run in the order of the panel, and an endless one takes nobody with it", function()
  local log = quiet()
  local bl = stage()
  local function draws(name) return "vh.on_frame(function() BL.order = (BL.order or '') .. '" .. name .. " ' BL.frames = (BL.frames or 0) + 1 end)" end
  text.friends, text.needs, text.rides, text.home = draws("friends"), draws("needs"), draws("rides"), draws("home")
  T.toggle("Rides", true) T.toggle("Friends", true) T.toggle("Home and sleep", true) T.toggle("Needs", true)
  bl.order, bl.frames = "", 0
  T.till(3000, function() return bl.frames >= 8 end)
  local want = {}
  for _, p in ipairs(PARTS) do if running[p.id] then want[#want + 1] = p.id end end
  T.ok("as the panel lists them, whichever went on first", bl.order:sub(1, #table.concat(want, " ") + 1) == table.concat(want, " ") .. " ", bl.order:sub(1, 60))
  if T.rehearsal then                             -- in the game it would stand still for a moment
    T.press("Everything off")
    text.needs = [[ vh.on_frame(function() if BL.loop then while true do end end end) ]]
    text.friends = [[ vh.on_frame(function() local x = 0 for i = 1, 600000 do x = x + i end BL.heavy = (BL.heavy or 0) + 1 end) ]]
    T.toggle("Needs", true) T.toggle("Friends", true) T.wait(200)
    T.mark() bl.loop = true T.wait(400)
    local heavy = bl.heavy T.wait(300)
    T.ok("the endless one is off, the one behind it with much to do goes on", not on("Needs") and on("Friends") and bl.heavy > heavy and T.told("Needs stopped after errors") and not T.told("Friends stopped"), T.notices())
  end
end)

-- L6-2: every vh.after stayed in the list of the part's timers for as long as the part ran.
T.case("a timer that is over is forgotten", function()
  local bl = stage()
  text.needs = [[
    BL.n = 0
    vh.every(50, function()
      BL.n = BL.n + 1
      vh.after(0, function() BL.once = (BL.once or 0) + 1 end)
      vh.cancel(vh.after(60000, function() BL.never = true end))
    end)
    BL.all = function() return vh.cancel_all() end ]]
  T.toggle("Needs", true) T.till(6000, function() return (bl.n or 0) >= 20 and (bl.once or 0) >= 19 end)
  T.wait(100)
  local kept = count(running.needs.timers)
  T.ok("twenty rounds with two short timers each: the part holds the one that goes on, and a short one at most", kept <= 2 and bl.once >= 19, kept .. " held after " .. tostring(bl.n) .. " rounds")
  local n = bl.all() T.wait(300)
  local stood = bl.n T.wait(300)
  T.ok("vh.cancel_all ends what is left", n >= 1 and n <= 2 and bl.n == stood and next(running.needs.timers) == nil and not bl.never, n .. " ended")
end)

-- L6-61: a line at the top and the places on the map of the pause menu belong to the mod, and the mod is the whole bundle: a part that went
-- off without taking them away left them standing.
T.case("a line at the top and places on the map go with their part", function()
  local lines, places = {}, {}
  T.fakeVh("task_line", function(id, line) lines[id] = line return true end)
  T.fakeVh("map_places", function(key, list) places[key] = list ~= nil and next(list) ~= nil and #list or nil return true end)
  local bl = stage()
  text.needs = [[
    vh.task_line("walk", {left = "On your way"})
    vh.task_line("gone", {left = "Over"}) vh.task_line("gone")
    vh.map_places("stands", {{name = "Sal's Ice", x = 1, y = 2}, {name = "Harbour Books", x = 3, y = 4}})
    vh.map_places("none", {{name = "x", x = 1, y = 2}}) vh.map_places("none", nil) ]]
  text.home = [[ vh.task_line("walk", {left = "At home"}) vh.map_places("stands", {{name = "Home", x = 5, y = 6}}) ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(200)
  T.ok("each part has its own line and its own list", lines["needs.walk"] ~= nil and lines["home.walk"] ~= nil and places["needs.stands"] == 2 and places["home.stands"] == 1,
    tostring(places["needs.stands"]) .. " and " .. tostring(places["home.stands"]) .. " places")
  T.toggle("Needs", false) T.wait(200)
  T.ok("off: its line and its places are gone, those of the other part stand", lines["needs.walk"] == nil and places["needs.stands"] == nil and lines["home.walk"] ~= nil and places["home.stands"] == 1,
    "line " .. tostring(lines["needs.walk"] ~= nil) .. ", places " .. tostring(places["needs.stands"]))
  T.ok("what the part took away itself is not asked for again", count(running.home.lines) == 1 and count(running.home.places) == 1, count(running.home.lines) .. " lines held")
end)

-- One listener of the menu for eight of the parts (2026-12-26; before, each vh.on of a part was one of the 2,048 the menu gives the
-- whole bundle). What a part can observe stays as it was; the checks marked "as before" pass on the frame of before as well.
T.case("events: the menu holds one listener for eight of the parts, and nothing else changes", function()
  local log = quiet()
  local bl = stage()
  local function heard() return table.concat(bl.heard, " ") end
  local function ears() return (T.get("hostEars")) end
  local before = ears()
  -- three parts, 20 listeners on one event, registered in turns; one of them writes into what it was handed
  local PART = [[ local ME = ...
    BL.heard = BL.heard or {}
    local function ear(i) return vh.on("bl_ring", function(name, v)
      BL.heard[#BL.heard + 1] = ME .. i .. (name == "bl_ring" and "" or "?") .. (v.n == 1 and v.list[1] == "a" and v.deep.x == 2 and "" or "!")
      v.n, v.list[1], v.deep.x, v.more = 99, "changed", 0, true
    end) end
    for i = 1, 4 do ear(i) end
    vh.on("bl_more", function() for i = 5, 7 do ear(i) end end) ]]
  text.needs, text.home, text.friends = "local f = function(...) " .. PART .. " end f('n')", "local f = function(...) " .. PART .. " end f('h')", "local f = function(...) " .. PART .. " end f('f')"
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.toggle("Friends", true) T.wait(100)
  T.emit("bl_more", {}) T.wait(200)
  T.emit("bl_ring", {n = 1, list = {"a", "b"}, deep = {x = 2}}) T.wait(200)
  T.ok("as before: every listener hears once, in the order they were registered, and each has its own table", heard() == "n1 n2 n3 n4 h1 h2 h3 h4 f1 f2 f3 f4 n5 n6 n7 h5 h6 h7 f5 f6 f7", heard())
  T.ok("21 listeners on one event and 3 on another: four of the menu's, not 24", before ~= nil and ears() - before == 4, tostring(before) .. " before, " .. tostring(ears()) .. " now")
  local held = 0 for _, run in pairs(running) do held = held + #run.events end
  T.ok("the parts still count their own: 24", held == 24, held)
  T.toggle("Home and sleep", false) T.wait(100) bl.heard = {}
  T.emit("bl_ring", {n = 1, list = {"a"}, deep = {x = 2}}) T.wait(200)
  T.ok("as before: a part goes off, its listeners are gone, the order of the others stays", heard() == "n1 n2 n3 n4 f1 f2 f3 f4 n5 n6 n7 f5 f6 f7", heard())
  T.toggle("Needs", false) T.toggle("Friends", false) T.wait(100)
  T.ok("the last listener goes: the menu's listeners go with it", ears() == before, tostring(ears()))
  -- added and removed from inside a listener; a listener that throws; a part that goes off in the middle
  text.needs = [[ BL.heard = {}
    local second, third
    vh.on("bl_ring", function()
      BL.heard[#BL.heard + 1] = "first"
      if BL.round == 1 then
        BL.off = {vh.off(third), vh.off(third), vh.off(12345678)}
        vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "late" end)
      end
    end)
    second = vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "second" if BL.round == 2 then error("this listener breaks") end end)
    third = vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "third" end)
    vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "fourth" if BL.round == 3 then BL.stopHome() end end) ]]
  text.home = [[ vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "home" end) vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "home again" end) ]]
  text.friends = [[ vh.on("bl_ring", function() BL.heard[#BL.heard + 1] = "friends" end) ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.toggle("Friends", true) T.wait(100)
  bl.round = 1 T.emit("bl_ring", {}) T.wait(200)
  T.ok("as before: one taken off from inside a listener does not hear, one added there hears the next event only", heard() == "first second fourth home home again friends", heard())
  T.ok("as before: vh.off says whether there was one", bl.off[1] == true and bl.off[2] == false and bl.off[3] == false, tostring(bl.off[1]) .. " " .. tostring(bl.off[2]) .. " " .. tostring(bl.off[3]))
  bl.round, bl.heard = 2, {} T.set("cost", {}) T.emit("bl_ring", {}) T.wait(200)
  T.ok("as before: a listener that throws stops no other, and the one added hears now, last", heard() == "first second fourth home home again friends late", heard())
  T.ok("the error is its part's own, and so is the time", log("needs: error 1: needs:") and T.need("cost").needs ~= nil and T.need("cost").home ~= nil and running.needs ~= nil)
  local stop = T.need("stop")
  bl.stopHome = function() for _, p in ipairs(PARTS) do if p.id == "home" then stop(p, "in the middle of an event") end end end
  bl.round, bl.heard = 3, {} T.emit("bl_ring", {}) T.wait(200)
  T.ok("as before: a part that goes off in the middle of an event hears no more of it, the part behind it does", heard() == "first second fourth friends late" and running.home == nil, heard())
end)

-- All listeners of one call share the work the menu allows it. One that never ends is stopped as before; the ones behind it are told
-- the event in the next tick, each once, and are not stopped for it.
T.case("events: an endless listener is stopped alone, the ones behind it hear the event a tick later", function()
  local log = quiet()
  local bl = stage()
  text.needs = [[ vh.on("bl_ring", function() BL.before = (BL.before or 0) + 1 end) vh.on("bl_ring", function() while true do end end) vh.on("bl_ring", function() BL.own = true end) ]]
  text.home = [[ vh.on("bl_ring", function(_, v) BL.home = (BL.home or 0) + (v.n == 1 and 1 or 100) v.n = 5 end) ]]
  text.friends = [[ vh.on("bl_ring", function(_, v) BL.friends = (BL.friends or 0) + (v.n == 1 and 1 or 100) end) ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.toggle("Friends", true) T.wait(100)
  T.emit("bl_ring", {n = 1}) T.till(20000, function() return running.needs == nil end) T.wait(300)
  T.ok("the endless one is off, and nothing more of its part ran", running.needs == nil and bl.before == 1 and not bl.own and T.told("Needs stopped after errors"), T.notices())
  T.ok("the parts behind it heard the event, once, with their own table, and go on", bl.home == 1 and bl.friends == 1 and running.home ~= nil and running.friends ~= nil, tostring(bl.home) .. ", " .. tostring(bl.friends))
end)

-- What the menu makes for a part, only pretended: the real game waited 20 s for every made-up model (2026-12-26, the menu stood still for two
-- minutes, and the full list would have taken hours).
local function made()
  local n, live, here, stands = 0, 0, {}, {}      -- here: on the menu's list; stands: in the world
  local function one() if live >= 1024 then return nil, "full" end n = n + 1 live = live + 1 here["made " .. n], stands["made " .. n] = true, true return "made " .. n end
  local function gone(e) if here[e] then here[e] = nil live = live - 1 end return true end
  for _, name in ipairs({"spawn_ped", "spawn_object", "spawn_vehicle"}) do T.fakeVh(name, one) end
  T.fakeVh("delete", function(e) stands[e] = nil return gone(e) end) T.fakeVh("release", gone)
  local native = vh.native
  T.fakeVh("native", function(name, ...)           -- as many arguments as came: a nil too many is refused
    local e = ...
    if type(e) == "string" and e:find("^made ") then return name == "ENTITY::DOES_ENTITY_EXIST" and stands[e] == true or nil end
    return native(name, ...)
  end)
end

-- What a part made and still has when it ends: people and things are deleted, a vehicle is let go (the menu takes it away once you do not
-- see it; one you sit in is yours). What the part deleted or let go itself is never touched. Until 2026-12-26 all of it stayed in the street.
local function spawns(real)                          -- what is deleted and let go from here on, by its text
  local deleted, released = {}, {}
  if not real then made() end
  local del, rel = vh.delete, vh.release
  T.fakeVh("delete", function(e) deleted[#deleted + 1] = tostring(e) return del(e) end)
  T.fakeVh("release", function(e) released[#released + 1] = tostring(e) rel(e) return true end)
  local function has(list, key) local n = 0 for _, k in ipairs(list) do if k == key then n = n + 1 end end return n end
  return deleted, released, has
end
local MAKES = [[ BL.made = BL.made or {}
  local AT = {x = 100.0, y = 200.0, z = 10.0}
  local mine = {}
  vh.after(50, function()
    local a, b, thing, car = vh.spawn_ped(1, AT, 0), vh.spawn_ped(1, AT, 0), vh.spawn_object(1, AT), vh.spawn_vehicle(1, AT, 0)
    local own, free = vh.spawn_ped(1, AT, 0), vh.spawn_vehicle(1, AT, 0)
    mine = {a, b, thing}
    BL.made[ME] = {a = tostring(a), b = tostring(b), thing = tostring(thing), car = tostring(car), own = tostring(own), free = tostring(free)}
    BL.took = {vh.delete(own), vh.release(free)}   -- what a part does itself: one deleted, one handed over for good
  end)
  vh.on("bl_boom", function() if ME == "needs" then error("this part breaks") end end)
  if ME == "friends" then vh.on_stop(function() for _, e in ipairs(mine) do vh.delete(e) end end) end ]]
T.case("a part that fails or goes off leaves nobody in the street, and no car is deleted", function()
  local log = quiet()
  local bl = stage()
  local deleted, released, has = spawns()
  for _, id in ipairs({"needs", "home", "friends"}) do text[id] = "local ME = '" .. id .. "' " .. MAKES end
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.toggle("Friends", true) T.wait(400)
  local n, h, f = bl.made.needs, bl.made.home, bl.made.friends
  T.ok("each made six", n and h and f and n.a ~= h.a and h.a ~= f.a, "")
  T.ok("its own delete and its own letting go work as before", bl.took[1] == true and bl.took[2] == true and has(deleted, n.own) == 1 and has(released, n.free) == 1, tostring(bl.took[1]) .. " " .. tostring(bl.took[2]))
  for _ = 1, 3 do T.emit("bl_boom", {}) T.wait(200) end
  T.ok("Needs was stopped after errors", running.needs == nil and T.told("Needs stopped after errors"), T.notices())
  T.ok("its two people and its thing are deleted, each once", has(deleted, n.a) == 1 and has(deleted, n.b) == 1 and has(deleted, n.thing) == 1, table.concat(deleted, ", "))
  T.ok("its car is let go, not deleted", has(released, n.car) == 1 and has(deleted, n.car) == 0, table.concat(released, ", "))
  T.ok("what it had deleted or handed over itself is not touched again", has(deleted, n.own) == 1 and has(released, n.free) == 1 and has(deleted, n.free) == 0)
  T.ok("nothing of the other parts went", has(deleted, h.a) + has(deleted, f.a) + has(released, h.car) + has(released, f.car) == 0)
  T.ok("the log says what it left", log("needs: it left 3 people or things, deleted, and 1 vehicles, let go"))
  T.toggle("Home and sleep", false) T.wait(200)
  T.ok("a part switched off: the same", has(deleted, h.a) == 1 and has(deleted, h.b) == 1 and has(deleted, h.thing) == 1 and has(released, h.car) == 1 and has(deleted, h.car) == 0, table.concat(deleted, ", "))
  T.toggle("Friends", false) T.wait(200)
  T.ok("a part that cleans up itself: nothing is deleted twice, its car is let go", has(deleted, f.a) == 1 and has(deleted, f.thing) == 1 and has(released, f.car) == 1, table.concat(deleted, ", "))
  T.ok("the frame's list is empty", next(T.need("madeOf")) == nil and T.need("madeCount") == 0, tostring(T.need("madeCount")))
  -- the game takes its time over somebody, and the part goes off meanwhile
  local stop, make = T.need("stop"), vh.spawn_ped
  text.needs = [[ vh.after(50, function() BL.late = {vh.spawn_ped(1, {x = 1.0, y = 1.0, z = 1.0}, 0)} BL.ran = true end) ]]
  local late
  T.fakeVh("spawn_ped", function(...) local e = make(...) late = tostring(e) for _, p in ipairs(PARTS) do if p.id == "needs" then stop(p, "while the game made somebody") end end return e end)
  T.toggle("Needs", true) T.wait(400)
  T.ok("somebody who comes after the part went off is deleted at once, and the part is given nobody", bl.ran and bl.late[1] == nil and late ~= nil and has(deleted, late) == 1, tostring(late))
end)

-- The menu gives one mod 1,024 things at a time, and the bundle is one mod. Until 2026-12-26 the 257th pushed the oldest out of the list,
-- and its part could not remove it any more. Now nothing is forgotten: when the list is full and everything in it still stands, the next
-- one is refused with a word, until somebody deletes or lets go.
T.case("many things: none is forgotten, and a full list says so", function()
  local log = quiet()
  local bl = stage()
  made()
  text.needs = [[ BL.first = vh.spawn_object(1, {x = 1.0, y = 1.0, z = 1.0}) BL.second = vh.spawn_object(1, {x = 1.0, y = 1.0, z = 1.0}) BL.del = function(e) return vh.delete(e) end ]]
  text.home = [[ BL.more = function(n) local e, why for _ = 1, n do e, why = vh.spawn_object(1, {x = 1.0, y = 1.0, z = 1.0}) end return e, why end ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(200)
  T.ok("256 made by two parts", bl.more(254) ~= nil and T.need("madeCount") == 256, T.need("madeCount"))
  T.ok("the 257th: made, and the oldest is still its part's to delete", bl.more(1) ~= nil and T.need("madeCount") == 257 and bl.del(bl.first) == true, T.need("madeCount"))
  T.ok("up to the 1,024 the menu gives", bl.more(1024 - T.need("madeCount")) ~= nil and T.need("madeCount") == 1024, T.need("madeCount"))
  T.wait(2200)
  T.ok("the page says so", T.says("People, cars and things they made") == "the menu knows 1024 of 1024", tostring(T.says("People, cars and things they made")))
  local e, why = bl.more(1)
  T.ok("one more: the part is told no, and why", e == nil and why == "full" and T.need("madeCount") == 1024, tostring(e) .. ", " .. tostring(why))
  T.ok("the log names who asked and who holds the most", log("home: it wants to make something, and the menu's list for all parts is full (1024). The most of it is of home: 1023"))
  T.wait(2200)
  T.ok("the page says that nothing new can be made", T.says("People, cars and things they made") == "the menu knows 1024 of 1024, all still there: nothing new can be made", tostring(T.says("People, cars and things they made")))
  T.ok("the other part takes one of its own away", bl.del(bl.second) == true and T.need("madeCount") == 1023, T.need("madeCount"))
  T.ok("then there is room again", bl.more(1) ~= nil and T.need("madeCount") == 1024, T.need("madeCount"))
  T.toggle("Home and sleep", false) T.wait(200)
  T.ok("the part that made them goes off: the list is empty again", T.need("madeCount") == 0, tostring(T.need("madeCount")))
end)
T.case("a full list: what is gone meanwhile leaves it", function()
  local bl = stage()
  local n, gone = 0, {}
  T.fakeVh("spawn_object", function() n = n + 1 return "thing " .. n end)
  T.fakeVh("delete", function() return true end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return not gone[e] end)
  local native = vh.native
  T.fakeVh("native", function(name, e, ...) if name == "ENTITY::DOES_ENTITY_EXIST" then return not gone[e] end return native(name, e, ...) end)
  text.home = [[ BL.more = function(n) for _ = 1, n do vh.spawn_object(1, {x = 1.0, y = 1.0, z = 1.0}) end end ]]
  T.toggle("Home and sleep", true) T.wait(100)
  bl.more(1024) for i = 1, 24 do gone["thing " .. i] = true end
  bl.more(1)
  T.ok("24 of 1,024 are gone when the next one is made: 1,001 are held", T.need("madeCount") == 1001 and count(running.home.made) == 1001, T.need("madeCount"))
end)

-- Why a part ends: the word the menu gives a single mod (vh.on_stop(function(why))).
T.case("a part hears why it ends", function()
  local log = quiet()
  local bl = stage()
  local HEARS = [[ BL.words = BL.words or {} local ME = "%s" vh.on_stop(function(why, more) BL.words[#BL.words + 1] = ME .. " " .. tostring(why) .. (more ~= nil and "?" or "") end)
    vh.on("bl_boom", function() error("this part breaks") end) vh.on("bl_half", function() vh.after(10, function() vh.wait(50) error("in the middle") end) end)
    if BL.broken then error("at the start") end ]]
  text.needs, text.home = HEARS:format("needs"), HEARS:format("home")
  local function said() local t = table.concat(bl.words or {}, ", ") bl.words = {} return t end
  T.toggle("Needs", true) T.toggle("Needs", false)
  local t = said() T.ok("you switch it off: off", t == "needs off", t)
  T.toggle("Needs", true) T.press("Everything off")
  t = said() T.ok("everything off: off", t == "needs off", t)
  T.toggle("Needs", true) T.need("switchPart")("needs", false) T.wait(300)
  t = said() T.ok("another part switches it off: off", t == "needs off", t)
  T.toggle("Needs", true) for _ = 1, 3 do T.emit("bl_boom", {}) T.wait(200) end
  t = said() T.ok("three errors: error", t == "needs error" and running.needs == nil, t)
  T.toggle("Needs", true) T.emit("bl_half", {}) T.wait(400)
  t = said() T.ok("an error half way through: error", t == "needs error" and running.needs == nil, t)
  bl.broken = true T.toggle("Needs", true) bl.broken = nil
  t = said() T.ok("an error at the start: error", t == "needs error" and running.needs == nil, t)
  local ended = T.need("ended")
  for _, word in ipairs({"off", "reload", "load", "undo", "fresh", "needs", "error"}) do
    T.toggle("Needs", true) T.toggle("Home and sleep", true)
    ended(word)
    t = said() T.ok("the whole bundle ends, " .. word .. ": every part hears that word", t == "needs " .. word .. ", home " .. word, t)
  end
  T.toggle("Needs", true) ended(nil)
  t = said() T.ok("a menu that says no word: none", t == "needs nil", t)
  T.need("rebuild")()
end)

-- A dozen parts pay something back when they end: a fare, a stake, a deposit. After a load that money belongs to the game before it.
T.case("nothing is paid into a save that was just loaded, by no part", function()
  local log = quiet()
  local bl = stage()
  text.needs = [[ vh.on_stop(function(why) BL.paid = {} for _, name in ipairs({"cash_add", "cash_take", "bank_add", "bank_take"}) do
    local ok, no = vh[name](10, "a fare") BL.paid[#BL.paid + 1] = name .. " " .. tostring(ok) .. (ok and "" or ": " .. tostring(no)) end end) ]]
  local ended = T.need("ended")
  for _, word in ipairs({"load", "undo", "fresh"}) do
    T.purse(500, 500) T.toggle("Needs", true) ended(word)
    local c, b = T.purse()
    T.ok(word .. ": wallet and account are left alone", c == 500 and b == 500 and #bl.paid == 4, "$" .. c .. " and $" .. b)
    T.ok(word .. ": and the part hears it", bl.paid[1] == "cash_add false: another save was loaded", bl.paid[1])
  end
  for _, word in ipairs({"off", "reload", "needs", "error"}) do
    bl.paid = nil T.purse(500, 500) T.toggle("Needs", true) ended(word) T.ok(word .. ": this is still your game, it is paid", bl.paid and bl.paid[1] == "cash_add true", bl.paid and bl.paid[1])
  end
end)

-- 2026-12-31: a rent of more than $5,000 was an error in the middle of the part, and the money was gone.
T.case("more than the wallet takes at once goes into the account", function()
  quiet()
  local bl = stage()
  text.needs = [[ BL.big = {pcall(vh.cash_add, 12000, "Rent")} BL.small = {pcall(vh.cash_add, 300, "Rent")} ]]
  T.purse(500, 500) T.toggle("Needs", true)
  local c, b = T.purse()
  T.ok("paid, not broken off", bl.big and bl.big[1] == true and bl.big[2] == true and c == 800 and b == 12500, "$" .. c .. " and $" .. b .. ", " .. tostring(bl.big and bl.big[2]))
end)

T.case("a new body: each part hears why, as the menu says it", function()
  local bl = stage()
  local HEARS = [[ BL.heard = BL.heard or {} vh.on("player_spawned", function(name, v) BL.heard[#BL.heard + 1] = "%s " .. name .. " " .. type(v) .. " " .. tostring(type(v) == "table" and v.why) if type(v) == "table" then v.why = "spoiled" end end) ]]
  text.needs, text.home = HEARS:format("needs"), HEARS:format("home") .. HEARS:format("home2")
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(100)
  for _, why in ipairs({"load", "death", "switch", "none"}) do
    bl.heard = {} T.emit("player_spawned", {why = why ~= "none" and why or nil}) T.wait(200)
    local w = why ~= "none" and why or "nil"
    local t = table.concat(bl.heard, ", ")
    T.ok(why == "none" and "without a word: none" or why, t == ("needs player_spawned table %s, home player_spawned table %s, home2 player_spawned table %s"):format(w, w, w), t)
  end
end)

-- Somebody of the street a part took over is the game's own: given back when the part goes off, never deleted.
T.case("what a part took over is given back, never deleted, and no other part takes or gives it", function()
  local log = quiet()
  local bl = stage()
  local AT = {x = 5.0, y = 5.0, z = 5.0}
  made()
  bl.a, bl.b, bl.c, bl.car = vh.spawn_ped(1, AT, 0), vh.spawn_ped(1, AT, 0), vh.spawn_ped(1, AT, 0), vh.spawn_vehicle(1, AT, 0)      -- the street
  local all = {bl.a, bl.b, bl.c, bl.car}
  local delete = vh.delete T.later(function() for _, e in ipairs(all) do delete(e) end end)
  local held, asked, back, killed = {}, {}, {}, {}
  T.fakeVh("adopt", function(e) local k = tostring(e) asked[#asked + 1] = k if k == tostring(bl.c) then return false, "story" end held[k] = true return true end)
  T.fakeVh("release", function(e) local k = tostring(e) back[#back + 1] = k if not held[k] then return false, "not yours" end held[k] = nil return true end)
  T.fakeVh("delete", function(e) killed[#killed + 1] = tostring(e) return false end)
  local native, took = vh.native, {}
  T.fakeVh("native", function(name, e, ...) if name == "ENTITY::SET_ENTITY_AS_MISSION_ENTITY" then took[#took + 1] = tostring(e) if e ~= bl.c then held[tostring(e)] = true end return end return native(name, e, ...) end)
  text.needs = [[ BL.r = {vh.adopt(BL.a)} BL.no = {vh.adopt(BL.c)} vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", BL.b, true, true) vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", BL.c, true, true) vh.adopt(BL.car)
    BL.give = function(e) return vh.release(e) end BL.del = function(e) return vh.delete(e) end ]]
  text.home = [[ BL.two = {vh.adopt(BL.a)} BL.rel = {vh.release(BL.a)} vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", BL.b, true, true) BL.take = function(e) return vh.adopt(e) end ]]
  T.toggle("Needs", true)
  T.ok("the answer goes on to the part: yes, or no and why", bl.r[1] == true and bl.no[1] == false and bl.no[2] == "story", tostring(bl.r[1]) .. ", " .. tostring(bl.no[1]) .. " " .. tostring(bl.no[2]))
  T.ok("three are held, also the one taken by the game's own name for it", count(running.needs.adopted) == 3 and count(T.need("adoptedBy")) == 3, count(running.needs.adopted))
  T.toggle("Home and sleep", true)
  T.ok("another part: taken", bl.two[1] == false and bl.two[2] == "taken", tostring(bl.two[2]))
  T.ok("and it can not give back what is not its own", bl.rel[1] == false and bl.rel[2] == "not yours" and #back == 0, tostring(bl.rel[2]))
  T.ok("nor take it by the game's name", #took == 2 and next(running.home.adopted) == nil, #took)
  T.ok("the part gives one back itself: the other can have it now", bl.give(bl.a) == true and bl.take(bl.a) == true and count(running.home.adopted) == 1 and #back == 1, #back)
  T.ok("vh.delete takes nobody of the street", bl.del(bl.b) == false and count(running.needs.adopted) == 2)
  killed = {} back = {}
  T.toggle("Needs", false) T.wait(100)
  table.sort(back) local want = {tostring(bl.b), tostring(bl.car)} table.sort(want)
  T.ok("the part goes off: what it still held is given back, the car as well", table.concat(back, ",") == table.concat(want, ","), table.concat(back, ", "))
  T.ok("and nobody was deleted", #killed == 0, table.concat(killed, ", "))
  T.ok("the log says it", log("needs: it still held 2 of the street, given back to the game"))
  T.ok("the other part keeps its own", count(T.need("adoptedBy")) == 1 and held[tostring(bl.a)] == true)
end)

T.case("what a part let go it can take back, and only that part", function()
  local bl = stage()
  local deleted, released, has = spawns()
  local let = {}
  local rel = vh.release
  T.fakeVh("release", function(e) let[tostring(e)] = true return rel(e) end)
  T.fakeVh("take_back", function(e) local k = tostring(e) if not let[k] then return false, "not yours" end let[k] = nil if e == bl.gone then return false, "gone" end return true end)
  text.needs = [[ local AT = {x = 5.0, y = 5.0, z = 5.0}
    BL.car, BL.ped, BL.gone = vh.spawn_vehicle(1, AT, 0), vh.spawn_ped(1, AT, 0), vh.spawn_vehicle(1, AT, 0)
    vh.release(BL.car) vh.release(BL.ped) vh.release(BL.gone) BL.back = function(e) return vh.take_back(e) end ]]
  text.home = [[ BL.other = function(e) return vh.take_back(e) end ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(100)
  T.ok("let go: nothing is held", T.need("madeCount") == 0, T.need("madeCount"))
  local ok, why = bl.other(bl.car) T.ok("another part: not its own", ok == false and why == "not yours", tostring(why))
  ok, why = bl.back(bl.gone) T.ok("the menu's no goes on to the part", ok == false and why == "gone", tostring(why))
  T.ok("taken back: held again", bl.back(bl.car) == true and bl.back(bl.ped) == true and T.need("madeCount") == 2, T.need("madeCount"))
  ok, why = bl.back(bl.car) T.ok("not twice", ok == false and why == "not yours", tostring(why))
  local before = has(released, tostring(bl.car))
  T.toggle("Needs", false) T.wait(100)
  T.ok("the part goes off: the car is let go, the person deleted, as before the letting go", has(deleted, tostring(bl.car)) == 0 and has(released, tostring(bl.car)) == before + 1 and has(deleted, tostring(bl.ped)) == 1, before)
end)

-- The Backroom sells you a car it has made and lets it go; Market has just taken it in. It still waits in the menu to be cleared away.
T.case("what a part let go, another part may take over: it is not cleared away then", function()
  local bl = stage()
  local deleted, released, has = spawns()
  local let, rel = {}, vh.release
  T.fakeVh("release", function(e) let[tostring(e)] = true return rel(e) end)
  T.fakeVh("take_back", function(e) local k = tostring(e) if not let[k] then return false, "not yours" end let[k] = nil return true end)
  text.needs = [[ BL.car = vh.spawn_vehicle(1, {x = 5.0, y = 5.0, z = 5.0}, 0) BL.let = function() return vh.release(BL.car) end BL.back = function() return vh.take_back(BL.car) end ]]
  text.home = [[ BL.adopt = function(e) return vh.adopt(e) end ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(100)
  local ok, why = bl.adopt(bl.car) T.ok("the first part has it: taken", ok == false and why == "taken", tostring(why))
  bl.let() T.ok("let go: the other one may have it", bl.adopt(bl.car) == true and let[tostring(bl.car)] == nil and T.need("madeCount") == 1, T.need("madeCount"))
  ok, why = bl.back() T.ok("and the first one does not take it away again", ok == false and why == "not yours", tostring(why))
  local before = has(released, tostring(bl.car))
  T.toggle("Needs", false) T.wait(100) T.ok("the first part goes off: it stays", has(released, tostring(bl.car)) == before, "")
  T.toggle("Home and sleep", false) T.wait(100) T.ok("the other one goes off: let go, never deleted", has(released, tostring(bl.car)) == before + 1 and has(deleted, tostring(bl.car)) == 0, "")
end)

T.case("a part ends its own timers only", function()
  local bl = stage()
  text.needs = [[ BL.id = vh.every(50, function() BL.n = (BL.n or 0) + 1 end) BL.once = vh.after(20, function() end) BL.end_ = function(id) return vh.cancel(id) end ]]
  text.home = [[ BL.other = function(id) return vh.cancel(id) end ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(200)
  T.ok("another part can not end it", bl.other(bl.id) == false)
  local n = bl.n T.wait(300)
  T.ok("it goes on", bl.n > n, bl.n)
  T.ok("one that has fired is over: false, as in a single mod", bl.end_(bl.once) == false)
  T.ok("its own: true, and once", bl.end_(bl.id) == true and bl.end_(bl.id) == false and next(running.needs.timers) == nil)
  n = bl.n T.wait(300) T.ok("it stands", bl.n == n, bl.n)
  local free = vh.every(60000, function() end)
  T.ok("one that belongs to no part, as a test makes it: ended as before", bl.other(free) == true)
end)

-- Two parts that call a meter the same, or want the same key.
T.case("two parts with a meter of one name: each has its own", function()
  local shown = {}
  T.fakeVh("meter", function(id, label, value) shown[id] = label and label .. " " .. value or nil return true end)
  local bl = stage()
  local function all() local out = {} for id, v in pairs(shown) do out[#out + 1] = id .. "=" .. v end table.sort(out) return table.concat(out, ", ") end
  local ONE = [[ vh.meter("bl_bar", "%s", %s) BL.set_%s = function(...) return vh.meter("bl_bar", ...) end BL.better = vh.better ]]
  text.needs, text.home = ONE:format("First", "0.5", "needs"), ONE:format("Second", "0.25", "home")
  T.toggle("Needs", true) T.toggle("Home and sleep", true)
  T.ok("both are shown", all() == "bl_bar=First 0.5, bl_bar~2=Second 0.25", all())
  T.ok("who asks by the name gets the first one's", bl.better.level("bl_bar") == .5, bl.better.level("bl_bar"))
  bl.set_home("Second", .75) bl.set_needs("First", 1)
  T.ok("each changes its own", all() == "bl_bar=First 1, bl_bar~2=Second 0.75" and bl.better.level("bl_bar") == 1, all())
  bl.set_home(nil)
  T.ok("one takes its own away", all() == "bl_bar=First 1" and bl.better.level("bl_bar") == 1, all())
  bl.set_home("Second", .1) T.toggle("Needs", false)
  T.ok("the first goes off: the other one's stays", all() == "bl_bar~2=Second 0.1" and bl.better.level("bl_bar") == nil, all())
  T.toggle("Home and sleep", false)
  T.ok("both off: none", all() == "", all())
end)

T.case("two parts on one key: both are called, and who is left keeps it", function()
  local keys = {}
  T.fakeVh("hotkey", function(key, fn) keys[vh.key_code(key)] = fn end)
  local down = {} T.fakeVh("key_down", function(k) return down[k] == true end)
  local bl = stage()
  local F24, F23 = vh.key_code("F24"), vh.key_code("F23")
  local HOT = [[ vh.hotkey("F24", function() BL.%s = (BL.%s or 0) + 1 end) BL.off_%s = function() vh.hotkey("F24", nil) end ]]
  text.needs, text.home = HOT:gsub("%%s", "needs"), HOT:gsub("%%s", "home")
  T.toggle("Needs", true) T.toggle("Home and sleep", true)
  keys[F24]() T.ok("the key calls both", bl.needs == 1 and bl.home == 1, tostring(bl.needs) .. ", " .. tostring(bl.home))
  T.toggle("Home and sleep", false)
  T.ok("one goes off: the other still has the key", keys[F24] ~= nil and (keys[F24]() or true) and bl.needs == 2 and bl.home == 1, tostring(bl.needs) .. ", " .. tostring(bl.home))
  T.toggle("Home and sleep", true) bl.off_needs() keys[F24]()
  T.ok("one takes it off itself: the same", bl.needs == 2 and bl.home == 2, tostring(bl.needs) .. ", " .. tostring(bl.home))
  T.toggle("Home and sleep", false) T.ok("nobody left: the key is free", keys[F24] == nil)
  T.toggle("Needs", false)
  -- the same with key rows, where the menu knows only the last one that asked
  local ROW = [[ local page = vh.page("%s page") page:key("bl_%s", "%s row", "F23", function() BL.%s = (BL.%s or 0) + 1 end) ]]
  bl.needs, bl.home = 0, 0
  text.needs, text.home = ROW:gsub("%%s", "needs"), ROW:gsub("%%s", "home")
  T.toggle("Needs", true) T.toggle("Home and sleep", true)
  T.key("home row") T.ok("a row pressed in the menu is that row alone", bl.needs == 0 and bl.home == 1, tostring(bl.needs) .. ", " .. tostring(bl.home))
  down[F23] = true T.key("home row") T.ok("the key itself: both", bl.needs == 1 and bl.home == 2, tostring(bl.needs) .. ", " .. tostring(bl.home))
  down[F23] = nil keys = {} T.toggle("Home and sleep", false)
  T.ok("one goes off: the key is given to the one that is left", keys[F23] ~= nil and (keys[F23]() or true) and bl.needs == 2 and bl.home == 2, tostring(bl.needs))
  T.toggle("Home and sleep", true) T.wait(2200) keys = {}
  vh.store.set("key.home.bl_home", F24) T.wait(2200)
  T.ok("you give one of them another key: the same", keys[F23] ~= nil and (keys[F23]() or true) and bl.needs == 3 and bl.home == 2, tostring(bl.needs))
end)

T.case("key rows of one name: each part keeps its own key, and every key of before stays", function()
  local bl = stage()
  local ROW = [[ local page = vh.page("%s page") page:key("fill", "%s fills", nil, function() end) BL.%s = function() return vh.store.get("key.fill", nil) end ]]
  text["car-care"], text.needs = ROW:gsub("%%s", "care"), ROW:gsub("%%s", "needs")
  local F23, F24 = vh.key_code("F23"), vh.key_code("F24")
  vh.store.set("key.fill", F23)                   -- what a player of before chose for Car care
  T.toggle("Car care", true) T.toggle("Needs", true)
  local function vk(name) return T.row(name, "key") end
  T.ok("the key you chose for Car care is still Car care's", bl.care() == F23 and T.need("keyCode")("fill", running["car-care"].keys.fill) == F23, tostring(bl.care()))
  T.ok("another part's row of the same name does not take it", bl.needs() == nil and running.needs.keys["needs.fill"] ~= nil, tostring(bl.needs()))
  vh.store.set("key.needs.fill", F24)
  T.ok("and has its own", bl.needs() == F24 and bl.care() == F23 and vk("needs fills") ~= nil, tostring(bl.needs()))
end)

-- What a part leaves on you goes with it (asked by the audit of the other parts, L2-18): the dark, a frozen player, its camera, the
-- police and everybody looking away, nothing can hurt you. Given back when the part goes off without doing so, when it fails, and not
-- while another part still holds the same.
-- The highest wanted level is the game's own, and it stays as a part left it: a part that set it to 0 and then failed left you without the
-- police for the rest of the session. Police Supremacy and Traffic stop put it back themselves; the frame does it for the stop that goes wrong.
T.case("a part that lowered the highest wanted level and ends: it is as before, unless somebody else set it since", function()
  local log = quiet()
  local bl = stage()
  local most, sets = 5, 0
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return most end)
  T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(level) most, sets = level, sets + 1 end)
  text.needs = [[ vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 2) vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 0) ]]
  T.toggle("Needs", true) T.wait(100)
  T.ok("it lowered it", most == 0, most)
  T.toggle("Needs", false) T.wait(100)
  T.ok("off without putting it back: the frame does, to what it was before the part", most == 5 and log("needs: it left you stars, given back"), most)
  sets = 0
  text.needs = [[ vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 0) vh.on_stop(function() vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 5) end) ]]
  T.toggle("Needs", true) T.wait(100) T.toggle("Needs", false) T.wait(100)
  T.ok("a part that puts it back itself: the frame adds nothing", most == 5 and sets == 2, most .. ", set " .. sets .. " times")
  text.needs = [[ vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 0) ]]
  T.toggle("Needs", true) T.wait(100)
  most = 3                                        -- another mod, or the game
  T.toggle("Needs", false) T.wait(100)
  T.ok("somebody else set another one meanwhile: theirs stays", most == 3, most)
  most = 5
  text.needs = [[ vh.native("PLAYER::SET_MAX_WANTED_LEVEL", 0) vh.after(50, function() vh.wait(50) error("in the middle") end) ]]
  T.toggle("Needs", true) T.till(3000, function() return running.needs == nil end) T.wait(100)
  T.ok("it failed with the level at 0: as before", running.needs == nil and most == 5, most)
end)

-- The menu's rows a part set with vh.row. Seven parts keep how a row stood themselves; the frame keeps it for all, and the two must agree.
T.case("a row of the menu a part switched goes back with it, and the part's own memory has the last word", function()
  local log = quiet()
  local bl = stage()
  local W, V = "View\nTest widget", "View\nSecond"
  local rows, sets = {[W] = 1, [V] = false}, 0
  T.fakeVh("row_state", function(tab, row) local v = rows[tab .. "\n" .. row] if v == nil then return nil, "no such row" end return true, v end)
  T.fakeVh("row", function(tab, row, value)
    local k = tab .. "\n" .. row
    if rows[k] == nil then return nil, "no such row" end
    sets = sets + 1
    if value ~= nil then rows[k] = value elseif type(rows[k]) == "boolean" then rows[k] = not rows[k] end
    return true, rows[k]
  end)
  local function kept(id) local list = vh.store.get("cfg.rows." .. (id or "needs"), nil) return type(list) == "table" and #list or 0 end
  local function life(lua, between) text.needs = lua T.toggle("Needs", true) T.wait(100) if between then between() end T.toggle("Needs", false) T.wait(100) end
  text.needs = [[ vh.row("View", "Test widget", 3) vh.row("View", "Second", true) vh.row("View", "Nothing", 1) ]]
  T.toggle("Needs", true) T.wait(100)
  T.ok("it switched two rows, and how they stood is kept as a setting", rows[W] == 3 and rows[V] == true and kept() == 2, tostring(rows[W]) .. ", " .. kept() .. " kept")
  T.toggle("Needs", false) T.wait(100)
  T.ok("off without putting them back: the frame does, and says so", rows[W] == 1 and rows[V] == false and log("needs: it left the menu's row View > Test widget switched. It is put back"), tostring(rows[W]) .. ", " .. tostring(rows[V]))
  T.ok("and nothing is kept of it", kept() == 0 and vh.store.get("cfg.rows.needs", nil) == nil)
  sets = 0
  life([[ vh.row("View", "Test widget", 3) vh.on_stop(function() vh.row("View", "Test widget", 1) end) ]])
  T.ok("a part that puts it back itself: the frame adds nothing", rows[W] == 1 and sets == 2, rows[W] .. ", set " .. sets .. " times")
  life([[ vh.row("View", "Test widget", 3) ]], function() rows[W] = 2 end)
  T.ok("you chose another one meanwhile: yours stays", rows[W] == 2, rows[W])
  rows[W] = 3                                     -- an earlier version left it at 3, and the part remembers that it was 4 before
  life([[ vh.store.set("cfg.before", 4) vh.row("View", "Test widget", 2) vh.on_stop(function() vh.row("View", "Test widget", 4) vh.store.delete("cfg.before") end) ]])
  T.ok("a part with an older memory of its own puts back at its end: its memory counts", rows[W] == 4 and kept() == 0, rows[W])
  rows[W] = 3
  life([[ vh.row("View", "Test widget", 2) BL.back = function() vh.row("View", "Test widget", 4) vh.store.delete("cfg.before") end ]], function() bl.back() end)
  T.ok("the same in the middle of its life: nothing is put back after it", rows[W] == 4 and kept() == 0, rows[W])
  rows[W] = 3                                     -- the game ended without a goodbye, with the row at 3; the part kept its memory in memory only
  vh.store.set("cfg.rows.needs", {{tab = "View", row = "Test widget", was = 1}})
  life([[ local _, was = vh.row_state("View", "Test widget") vh.on_stop(function() vh.row("View", "Test widget", was) end) ]])
  T.ok("after a game without a goodbye: back to what it was before that game", rows[W] == 1 and kept() == 0, rows[W])
  vh.store.set("cfg.rows.needs", {{tab = "View", row = "Test widget", was = 1}, {tab = "View", row = "Gone", was = 2}, "rubbish"})
  life([[ ]])
  T.ok("a note about a row that stands as it was, or is not there: dropped", rows[W] == 1 and kept() == 0 and vh.store.get("cfg.rows.needs", nil) == nil, kept())
  rows["Wanted\nNever wanted"] = true             -- the game ended in custody, and the file kept what the part had borrowed
  vh.store.set("cfg.rows.needs", {{tab = "Wanted", row = "Never wanted", was = false}})
  text.needs = [[ ]] T.toggle("Needs", true) T.wait(100)
  T.ok("the protection in custody goes at the next start, not at the end of the part", rows["Wanted\nNever wanted"] == false and kept() == 0)
  T.toggle("Needs", false) T.wait(100)
  rows[W] = 3
  life([[ vh.on_stop(function() vh.row("View", "Test widget", 5) end) ]])
  T.ok("a row touched only at its end is the part's own affair", rows[W] == 5 and kept() == 0, rows[W])
  rows[W] = 1
  life([[ vh.row("View", "Test widget", 3) vh.on_stop(function() error("the stop function fails") end) ]])
  T.ok("its stop function throws: put back all the same", rows[W] == 1, rows[W])
  life([[ vh.row("View", "Second") ]])
  T.ok("a flip without a value is something done, not a state: left as it is", rows[V] == true and kept() == 0, tostring(rows[V]))
  rows[V] = false
  text.needs, text.home = [[ vh.row("View", "Test widget", 2) ]], [[ vh.row("View", "Test widget", 3) ]]
  T.toggle("Needs", true) T.wait(100) T.toggle("Home and sleep", true) T.wait(100)
  T.toggle("Needs", false) T.wait(100)
  T.ok("two parts on one row, the first goes: the second one's choice stays", rows[W] == 3 and kept("home") == 1, rows[W])
  T.toggle("Home and sleep", false) T.wait(100)
  T.ok("the second goes: as it was before both", rows[W] == 1 and kept("home") == 0, rows[W])
  text.needs = [[ vh.row("View", "Test widget", 3) vh.after(50, function() vh.wait(50) error("in the middle") end) ]]
  T.toggle("Needs", true) T.till(3000, function() return running.needs == nil end) T.wait(100)
  T.ok("it failed with the row switched: as before", running.needs == nil and rows[W] == 1, rows[W])
end)

T.case("the seven parts that switch rows of the menu: every row is as before when they are off, also after a game without a goodbye", function()
  local log = quiet()
  stage()
  local rows, first = {}, {}
  local function at(tab, row)                     -- a row is there as soon as somebody asks for it: a choice at 1, a switch off
    local k, low = tab .. " > " .. row, row:lower()
    if rows[k] == nil then rows[k] = (low:find("widget", 1, true) or low:find("look", 1, true) or low:find("size", 1, true) or low:find("layout", 1, true) or row == "Crosshair") and 1 or false first[k] = rows[k] end
    return k
  end
  local has = vh.has
  T.fakeVh("has", function(name) return name == "row" or name == "row_state" or has(name) end)
  T.fakeVh("row_state", function(tab, row) return true, rows[at(tab, row)] end)
  T.fakeVh("row", function(tab, row, value) local k = at(tab, row) if value ~= nil then rows[k] = value end return true, rows[k] end)
  local IDS = {"dashboard", "gamehud", "status", "weather", "wanted", "weapon", "cruise-control"}
  local function each(fn) for _, id in ipairs(IDS) do for _, p in ipairs(PARTS) do if p.id == id then fn(p) end end end end
  local function changed() local out = {} for k, v in pairs(rows) do if v ~= first[k] then out[#out + 1] = k .. " = " .. tostring(v) end end table.sort(out) return out end
  local function kept() local out = {} for _, k in ipairs(vh.store.keys()) do if k:find("cfg.rows.", 1, true) == 1 or k:find(".cfg.before", 1, true) then out[#out + 1] = k end end table.sort(out) return out end
  each(function(p) T.need("start")(p) end) T.wait(1500)
  local set = changed()
  T.ok("they switch rows of the menu", #set >= 4, table.concat(set, ", "))
  local left, stores = {}, {}                     -- what a game that ends here without a goodbye leaves: the rows as they stand, and the stores
  for k, v in pairs(rows) do left[k] = v end
  for _, k in ipairs(kept()) do stores[k] = vh.json.encode({vh.store.get(k)}) end
  T.ok("the frame keeps how they stood", vh.store.get("cfg.rows.dashboard", nil) ~= nil and vh.store.get("cfg.rows.weapon", nil) ~= nil, table.concat(kept(), ", "))
  each(function(p) T.need("stop")(p, "test") end) T.wait(200)
  T.ok("all off: every row as it was", #changed() == 0, table.concat(changed(), ", "))
  T.ok("and nothing is kept about rows", #kept() == 0, table.concat(kept(), ", "))
  T.ok("the parts put them back themselves, the frame had nothing to add", not log("switched. It is put back"))
  for k, v in pairs(left) do rows[k] = v end
  for k, v in pairs(stores) do vh.store.set(k, vh.json.decode(v)[1]) end
  each(function(p) T.need("start")(p) end) T.wait(1500)
  each(function(p) T.need("stop")(p, "test") end) T.wait(200)
  T.ok("after a game without a goodbye, the next game, all off: every row as it was before the first", #changed() == 0, table.concat(changed(), ", "))
  T.ok("and nothing is kept about rows then", #kept() == 0, table.concat(kept(), ", "))
end)

-- vh.better.fighting: three parts asked the game who fights you, each for itself.
local function crowd(fars, fighting)              -- people made here: how far each is, and whether it fights you. w.p[i] is the i-th
  local w = {asks = 0, dead = {}, p = {}, fights = {}, far = {}}
  for i, d in ipairs(fars) do
    local e = vh.spawn_ped(1, {x = 1.0, y = 1.0, z = 1.0}, 0)
    T.later(function() vh.delete(e) end)
    w.p[i], w.far[tostring(e)], w.fights[tostring(e)] = e, d, fighting[i] == true
  end
  function w.names(list) local out = {} for _, e in ipairs(list) do for i, p in ipairs(w.p) do if p == e then out[#out + 1] = i end end end return table.concat(out, " ") end
  T.fakeVh("nearby_people", function(radius, most)
    local out = {}
    for _, e in ipairs(w.p) do if w.far[tostring(e)] <= radius then out[#out + 1] = e end end
    table.sort(out, function(a, b) return w.far[tostring(a)] < w.far[tostring(b)] end)
    while #out > most do out[#out] = nil end
    return out
  end)
  T.fake("PED::IS_PED_IN_COMBAT", function(p) w.asks = w.asks + 1 return w.fights[tostring(p)] == true end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(p) return w.dead[tostring(p)] == true end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return {x = w.far[tostring(e)] or 0.0, y = 0.0, z = 0.0} end)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
  return w
end
T.case("who fights you: one look for all parts, tables of its own for each, cut to the range asked for", function()
  if not T.rehearsal then return T.skip("who fights you", "with people only pretended: in the dry test") end
  local bl = stage()
  local w = crowd({10, 30, 70, 20}, {true, false, true, true})      -- 1 at 10 m, 2 at 30 m and calm, 3 at 70 m, 4 at 20 m
  text.needs = [[ BL.a = function(r) return vh.better.fighting(r) end BL.has = vh.has("better.fighting") ]]
  text.home = [[ BL.b = function(r) return vh.better.fighting(r) end ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(100)
  T.ok("a part can ask whether the look is there", bl.has == true)
  local a, set = bl.a(60)
  T.ok("the living who fight you within 60 m, the nearest first, and the same as a set", w.names(a) == "1 4" and set[tostring(w.p[1])] == true and set[tostring(w.p[4])] == true and set[tostring(w.p[2])] == nil, w.names(a))
  T.ok("everybody within 60 m was asked once", w.asks == 3, w.asks)
  local b = bl.b(60)
  T.ok("the next part gets that look: the game is not asked again", w.asks == 3 and w.names(b) == "1 4", w.asks)
  a[1] = "changed" table.remove(b)
  local c = bl.b(60)
  T.ok("each gets tables of its own: what one does to them, the next does not see", w.asks == 3 and #c == 2 and w.names(c) == "1 4", w.names(c))
  w.fights[tostring(w.p[2])] = true
  local d = bl.a(60)
  T.ok("a part is never handed its own earlier look: alone it sees what it saw before", w.asks == 6 and w.names(d) == "1 4 2", w.asks .. " asked, " .. w.names(d))
  local wide = bl.b(100)
  T.ok("somebody asks for more: looked again, as wide as that", w.asks == 10 and w.names(wide) == "1 4 2 3", w.asks .. " asked, " .. w.names(wide))
  local near = bl.a(20)
  T.ok("less asked for: cut from the wide look by distance", w.asks == 10 and w.names(near) == "1 4", w.asks .. " asked, " .. w.names(near))
  w.dead[tostring(w.p[1])] = true T.wait(250)
  local late = bl.a(60)
  T.ok("after a fifth of a second it is looked again, and the dead do not fight", w.asks == 14 and w.names(late) == "4 2", w.asks .. " asked, " .. w.names(late))
  T.toggle("Needs", false) T.wait(100)
  local off = bl.a(60)
  T.ok("a part that is off gets nothing and asks nothing", #off == 0 and w.asks == 14, w.asks)
end)
T.case("Enemy health bars and Threat arrows together ask the game once who fights you", function()
  if not T.rehearsal then return T.skip("who fights you", "with people only pretended: in the dry test") end
  local log = quiet()
  stage()
  local w = crowd({11, 12, 13, 14, 15, 16, 17, 18}, {})      -- eight passers-by
  for _, p in ipairs(PARTS) do if p.id == "enemy-bars" or p.id == "threat-arrows" then T.ok(p.name .. " runs", T.need("start")(p) == true) end end
  T.wait(1000)
  w.asks = 0
  T.wait(2000)
  T.ok("eight people, five looks in two seconds: each is asked once a look, not once for every part", w.asks >= 24 and w.asks <= 56, w.asks .. " questions in two seconds")
  T.ok("and neither part failed over it", running["enemy-bars"] ~= nil and running["threat-arrows"] ~= nil and not log("error"))
end)

T.case("a part that goes off gives you back: dark, frozen, its camera, unseen, unhurt", function()
  local log = quiet()
  local bl = stage()
  local me, dark, calls = vh.native("PLAYER::PLAYER_PED_ID"), nil, {}
  T.fakeVh("dim", function(amount) dark = amount return true end)
  local function note(name) T.fake(name, function(a, b) calls[#calls + 1] = name:match("::(.*)") .. " " .. tostring(name:find("CAMS", 1, true) and a or b) end) end
  for _, name in ipairs({"ENTITY::FREEZE_ENTITY_POSITION", "ENTITY::SET_ENTITY_INVINCIBLE", "CAM::RENDER_SCRIPT_CAMS", "PLAYER::SET_POLICE_IGNORE_PLAYER", "PLAYER::SET_EVERYONE_IGNORE_PLAYER"}) do note(name) end
  local function said(what) local c = 0 for _, l in ipairs(calls) do if l == what then c = c + 1 end end return c end
  local ALL = [[ local me = vh.native("PLAYER::PLAYER_PED_ID")
    vh.dim(1, 100) vh.native("ENTITY::FREEZE_ENTITY_POSITION", me, true) vh.native("ENTITY::SET_ENTITY_INVINCIBLE", me, true)
    vh.native("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0) vh.native("PLAYER::SET_POLICE_IGNORE_PLAYER", me, true) vh.native("PLAYER::SET_EVERYONE_IGNORE_PLAYER", me, true) ]]
  local BACK = {"FREEZE_ENTITY_POSITION false", "SET_ENTITY_INVINCIBLE false", "RENDER_SCRIPT_CAMS false", "SET_POLICE_IGNORE_PLAYER false", "SET_EVERYONE_IGNORE_PLAYER false"}
  local function back() local n = 0 for _, what in ipairs(BACK) do n = n + said(what) end return n end
  -- it forgot everything
  text.needs = ALL
  T.toggle("Needs", true) T.wait(100)
  T.ok("it holds you, in the dark", dark == 1 and said("FREEZE_ENTITY_POSITION true") == 1 and back() == 0, table.concat(calls, ", "))
  T.toggle("Needs", false) T.wait(100)
  local each = true for _, what in ipairs(BACK) do each = each and said(what) == 1 end
  T.ok("off, and its on_stop gave nothing back: the frame does, each thing once", each and dark == 0, table.concat(calls, ", ") .. "; dark " .. tostring(dark))
  T.ok("and the log says what it left", log("needs: it left you frozen, given back") and log("needs: it left you camera, given back"))
  -- it gives back itself
  calls, dark = {}, nil
  text.needs = ALL .. [[ vh.on_stop(function() vh.dim(0, 100) vh.native("ENTITY::FREEZE_ENTITY_POSITION", me, false) vh.native("ENTITY::SET_ENTITY_INVINCIBLE", me, false)
    vh.native("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) vh.native("PLAYER::SET_POLICE_IGNORE_PLAYER", me, false) vh.native("PLAYER::SET_EVERYONE_IGNORE_PLAYER", me, false) end) ]]
  T.toggle("Needs", true) T.wait(100) T.toggle("Needs", false) T.wait(100)
  T.ok("a part that gives back itself: the frame adds nothing", back() == 5 and dark == 0, table.concat(calls, ", "))
  -- it fails with you in its hands
  calls, dark = {}, nil
  text.needs = ALL .. [[ vh.after(100, function() vh.wait(100) error("in the middle") end) ]]
  T.toggle("Needs", true) T.till(3000, function() return running.needs == nil end) T.wait(100)
  T.ok("it failed half way: given back, and light", running.needs == nil and back() == 5 and dark == 0, table.concat(calls, ", ") .. "; dark " .. tostring(dark))
  -- it fails at its start
  calls, dark = {}, nil
  text.needs = ALL .. [[ error("at the start") ]]
  T.toggle("Needs", true) T.wait(100)
  T.ok("it failed at its start: given back as well", running.needs == nil and back() == 5 and dark == 0, table.concat(calls, ", ") .. "; dark " .. tostring(dark))
  -- two parts hold the same
  calls, dark = {}, nil
  text.needs, text.home = ALL, ALL .. [[ vh.on("bl_light", function() vh.dim(0, 100) end) ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(100)
  T.toggle("Needs", false) T.wait(100)
  T.ok("two parts hold you and one goes off: the other still has you, and its dark", back() == 0 and dark == 1, table.concat(calls, ", ") .. "; dark " .. tostring(dark))
  T.toggle("Needs", true) T.wait(100) dark = nil
  T.emit("bl_light", {}) T.wait(100)
  T.ok("one of two lifts its dark: the other one's stays", dark == nil, tostring(dark))
  T.toggle("Needs", false) T.toggle("Home and sleep", false) T.wait(100)
  T.ok("the last one goes off: all of it is given back, once", back() == 5 and dark == 0, table.concat(calls, ", ") .. "; dark " .. tostring(dark))
  -- somebody else, and what is not switched on
  calls = {}
  text.needs = [[ local other = vh.nearby_people(50, 1)[1] or 0
    vh.native("ENTITY::FREEZE_ENTITY_POSITION", other, true) vh.native("ENTITY::SET_ENTITY_INVINCIBLE", other, true) vh.native("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) ]]
  T.fakeVh("nearby_people", function() return {me + 1} end)
  T.toggle("Needs", true) T.wait(100) calls = {} T.toggle("Needs", false) T.wait(100)
  T.ok("somebody else it froze is its own business, and a camera it never switched on is not switched off", #calls == 0, table.concat(calls, ", "))
end)

-- What the Planner, the phone, City rhythm and Storm season ask to know whether a part is there (vh.better.running): a part that runs,
-- one that is off, one that failed at its start, one the frame stopped, and one that was never there.
T.case("is a part running: on, off, failed at its start, stopped, never there", function()
  local log = quiet()
  local bl = stage()
  text.friends = [[ BL.better = vh.better ]]
  text.needs = [[ vh.every(50, function() if BL.bang then error("bang") end end) ]]
  T.toggle("Friends", true) T.wait(100)
  local runs = bl.better.running
  T.ok("off: no", runs("needs") == false)
  T.toggle("Needs", true) T.wait(100)
  T.ok("on: yes", runs("needs") == true)
  bl.bang = true T.till(5000, function() return running.needs == nil end)
  T.ok("stopped after errors: no", runs("needs") == false and not on("Needs"))
  bl.bang = nil
  text.home = [[ BL.started = true error("at the start") ]]
  T.toggle("Home and sleep", true) T.wait(100)
  T.ok("failed at its start: no, and it did begin", bl.started == true and runs("home") == false)
  T.ok("never there: no, and no error", runs("no-such-part") == false and runs(nil) == false and runs(7) == false)
  T.ok("the one that asks runs itself", runs("friends") == true)
end)

-- A part that is off is out of memory too: the frame keeps nothing of the run that is over (its pages kept the run until the part was
-- started again). The test asks as a test does: can a variable of the part still be found from what the menu holds of the bundle.
T.case("a part that is off leaves nothing in memory", function()
  local bl = stage()
  text.needs = [[ local marker = {"here"} local page = vh.page("Needs") page:status("Marker", function() return marker[1] end) vh.on_stop(function() marker[1] = "over" end) ]]
  T.toggle("Needs", true) T.wait(200)
  T.ok("on: its variable is there", T.has("marker", "=needs"))
  T.toggle("Needs", false) T.wait(200)
  T.ok("off: nothing of it can be reached any more", not T.has("marker", "=needs"))
end)

-- The two last nets (2026-12-30): a part stopped by its errors comes back after a minute, twice at most; and nobody stays frozen for good.
T.case("a part that failed comes back, and one that forgets you frozen lets you go", function()
  local log = quiet()
  local bl = stage()
  local again = T.need("again") for k in pairs(again) do again[k] = nil end
  bl.bad = true
  text.home = [[ vh.every(50, function() if BL.bad then error("broken") end end) ]]
  T.toggle("Home and sleep", true) T.till(3000, function() return running.home == nil end)
  T.ok("stopped, and noted for a new start", running.home == nil and again.home and again.home.n == 1, tostring(again.home and again.home.n))
  bl.bad = false again.home.at = 0 T.wait(2600)
  local listed = false for _, name in ipairs(T.need("halted")) do listed = listed or name == "Home and sleep" end
  T.ok("it runs again", running.home ~= nil and not listed)
  T.toggle("Home and sleep", false) T.wait(200)
  again.home = {at = 0, n = 3} T.wait(2600)
  T.ok("a third time it stays off, and so does one you switched off yourself", running.home == nil)
  again.home = nil
  text.needs = [[ vh.native("ENTITY::FREEZE_ENTITY_POSITION", vh.native("PLAYER::PLAYER_PED_ID"), true) ]]
  T.toggle("Needs", true) T.wait(300)
  T.ok("frozen, and the frame knows it", running.needs.held.frozen ~= nil)
  T.wait(5000) T.ok("a scene has its time", running.needs.held.frozen ~= nil)
  T.mark() running.needs.held.frozen[3] = 150 T.wait(2600)
  T.ok("then you are free again, the part runs on", running.needs ~= nil and running.needs.held.frozen == nil and T.called("ENTITY::FREEZE_ENTITY_POSITION") == 1)
end)

-- What a part kept can be damaged. Only the value it cannot start with is put aside, and a list or number that is none counts as not there.
T.case("a part whose store is damaged starts all the same", function()
  local log = quiet()
  local bl = stage()
  text.needs = [[ local c = vh.store.get("cfg") or {a = 1} BL.a, BL.n, BL.money = c.a + 1, vh.store.get("n", 5), vh.store.get("money", 0) vh.store.set("runs", (vh.store.get("runs", 0)) + 1) ]]
  vh.store.set("needs.cfg", {a = "odd"}) vh.store.set("needs.n", "odd") vh.store.set("needs.money", 77) vh.store.set("needs.runs", 4)
  T.toggle("Needs", true) T.wait(200)
  T.ok("it runs, with a new list", running.needs ~= nil and bl.a == 2, tostring(bl.a))
  T.ok("a number that is a word is taken as new", bl.n == 5, tostring(bl.n))
  T.ok("everything else it kept is still there", bl.money == 77, tostring(bl.money))
  T.ok("the trials wrote nothing: one start, one count", vh.store.get("needs.runs") == 5, tostring(vh.store.get("needs.runs")))
  local aside = vh.store.get("broken.needs.cfg")
  T.ok("what was put aside is not lost", type(aside) == "table" and aside.a == "odd" and log("put aside"))
  T.toggle("Needs", false) T.wait(200)
  text.needs = [[ error("not the store") ]]
  T.toggle("Needs", true) T.wait(200)
  T.ok("another fault touches nothing", running.needs == nil and vh.store.get("needs.money") == 77 and vh.store.get("broken.needs.money") == nil)
end)

-- In testing: what the frame counts about its parts stands on the page "Check the game", not only in the log.
T.case("the parts themselves: what they hold, what they cost, who was stopped", function()
  local log = quiet()
  local bl = stage()
  local halted = T.need("halted") for i = #halted, 1, -1 do halted[i] = nil end
  T.set("nextCost", 0) T.wait(200)                -- what the parts of the cases before cost is counted and put away
  local function held() local t, l = tostring(T.says("Timers and listeners")):match("timers (%d+) of 1000, listeners (%d+) of 8192") return tonumber(t), tonumber(l) end
  T.wait(2200)
  local t0, l0 = held()
  T.ok("nothing runs: nothing is held", t0 == 0 and l0 == 0 and T.says("Stopped after errors") == "none", tostring(T.says("Timers and listeners")) .. "; " .. tostring(T.says("Stopped after errors")))
  text.needs = [[ for i = 1, 5 do vh.every(1000, function() end) end for i = 1, 7 do vh.on("some_event", function() end) end vh.on_frame(function() vh.native("PLAYER::PLAYER_PED_ID") end) ]]
  text.home = [[ vh.every(50, function() error("broken") end) ]]
  T.toggle("Needs", true) T.wait(2200)
  local t1, l1 = held()
  T.ok("a part with five timers and seven listeners on one event: five timers, and one listener of the menu for the seven", t1 == 5 and l1 == 1 and T.need("frame").held == 7, tostring(T.says("Timers and listeners")) .. ", the parts have " .. tostring(T.need("frame").held))
  T.set("nextCost", 0) T.wait(200)
  T.ok("the costliest part of the last minute has a name", tostring(T.says("Costliest part of the last minute")):find("^Needs: %d") ~= nil, tostring(T.says("Costliest part of the last minute")))
  T.toggle("Home and sleep", true) T.till(3000, function() return running.home == nil end)
  T.ok("a part the frame stopped is named", T.says("Stopped after errors") == "Home and sleep", tostring(T.says("Stopped after errors")))
  halted[1] = nil
end)

-- How an event goes from part to part: one sent from inside a listener arrives, each once; a listener that throws takes no other listener
-- with it, in its own part or in another; and whoever listened first hears first.
T.case("events between the parts: sent from inside a listener, and a listener that throws", function()
  local log = quiet()
  local bl = stage()
  text.needs = [[
    BL.heard = {}
    vh.on("bl_ping", function(_, v) BL.heard[#BL.heard + 1] = "needs ping " .. tostring(v.n) vh.emit("bl_pong", {n = v.n, from = "needs"}) end)
    vh.on("bl_boom", function() BL.heard[#BL.heard + 1] = "needs boom" error("a listener breaks") end)
    vh.on("bl_boom", function() BL.heard[#BL.heard + 1] = "needs boom, second listener" end)
    vh.on("bl_pong", function(_, v) BL.heard[#BL.heard + 1] = "needs pong " .. tostring(v.n) end) ]]
  text.home = [[
    vh.on("bl_pong", function(_, v) BL.heard[#BL.heard + 1] = "home pong " .. tostring(v.n) v.n = 99 end)
    vh.on("bl_boom", function() BL.heard[#BL.heard + 1] = "home boom" end)
    vh.on("bl_ping", function(_, v) BL.heard[#BL.heard + 1] = "home ping " .. tostring(v.n) end) ]]
  T.toggle("Needs", true) T.toggle("Home and sleep", true) T.wait(200)
  T.emit("bl_ping", {n = 1}) T.wait(300)
  local got = table.concat(bl.heard, "; ")
  local function times(what) local c = 0 for _, h in ipairs(bl.heard) do if h == what then c = c + 1 end end return c end
  T.ok("an event sent from inside a listener arrives at both parts, once each", times("needs pong 1") == 1 and times("home pong 1") == 1 and times("needs ping 1") == 1 and times("home ping 1") == 1, got)
  local first, second for i, h in ipairs(bl.heard) do if h == "needs ping 1" then first = i elseif h == "home ping 1" then second = i end end
  T.ok("whoever listened first hears first", first and second and first < second, got)
  bl.heard = {} T.emit("bl_pong", {n = 2}) T.wait(300)
  T.ok("each listener has its own copy of what was sent: nobody can change it for the next", times("needs pong 2") == 1 and times("home pong 2") == 1, table.concat(bl.heard, "; "))
  bl.heard = {} T.emit("bl_boom", {}) T.wait(300)
  T.ok("a listener that throws: the next one of its part and the other part still hear", times("needs boom") == 1 and times("needs boom, second listener") == 1 and times("home boom") == 1, table.concat(bl.heard, "; "))
  T.ok("and its part goes on after one error", on("Needs") and running.needs ~= nil)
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
  T.toggle("Weather display", true) T.toggle("Status display", true) T.wait(300)
  T.emit("interface", {weather = false}) T.wait(1000)
  T.ok("without the weather: its part goes, the status stays", not on("Weather display") and on("Status display"), names())
  T.emit("interface", {status = false}) T.wait(1000)
  T.ok("without the status: that one as well", not on("Status display") and on("Route arrows"), names())
  T.emit("interface", "nonsense") T.emit("interface", {arrows = "yes"}) T.wait(300)
  T.ok("nonsense changes nothing", on("Route arrows") and on("Map markers"), names())
end)

T.case("waiting is no work of a part", function()
  local cost, was, clock = {}, T.get("cost"), T.get("clock")
  if not clock then return T.skip("waiting is no work of a part", "no clock") end
  T.set("cost", cost) T.later(function() T.set("cost", was) T.set("clock", clock) end)
  local ms, rest = 0, 0
  T.set("clock", function() return ms, 0, rest end)
  local call, run = T.need("call"), {part = {id = "x", name = "X"}, errors = {}, alive = true}
  call(run, function() ms = ms + 7 end)
  T.near("work counts", cost.x and cost.x.ms or -1, 7, .001)
  call(run, function() ms, rest = ms + 200, rest + 199 end)
  T.near("a vehicle being made: only what is left counts", cost.x.ms, 8, .001)
  call(run, function() ms = ms + 5000 T.set("ticksSeen", T.get("ticksSeen") + 1) end)
  T.near("what ends in a later tick has waited, and does not count", cost.x.ms, 8, .001)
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
  local c = T.need("cost").friends if c then c.ms = c.ms + 1e6 end      -- the line names the twelve dearest, and which they are is up to the computer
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

-- What the bundle carries with every part on, where nothing happens: you stand still, on foot, by day. The menu gives one mod 1000 timers
-- and waits, 8,192 listeners (the frame asks for one for every eight of the parts on one event, see "events" in main.lua), 32 phone
-- apps, 48 screens and 16 prompts at a time, and the bundle is one mod. The budgets below are what
-- was counted on 2026-12-26 plus a fifth: a part that asks the game in every frame, writes its store in every round or forgets its
-- timers shows here, by name. What runs in every frame is counted by the frame, what timers and events bring by the second: until
-- 2026-12-26 both were one number a second, which said "too much" at 60 frames a second and "fine" at 20 for the same parts.
T.case("every part on at once: what the bundle carries", function()
  stage()
  local calls, framed, sets, sent = {}, {}, {}, {}      -- calls into a part: from timers and events, and from its vh.on_frame
  local asks = {}                                 -- natives a part asked in its vh.on_frame; the rest of what it asked comes from timers and events
  local call = T.need("call")
  local costs = {}                                -- the frame's own count by part, a table of this case (below)
  local function natives(id) local c = costs[id] return c and c.natives or 0 end
  T.set("call", function(run, fn, ...)
    local id, every = run.part.id, false
    for _, f in ipairs(frames[id] or {}) do if f == fn then every = true break end end
    if not every then calls[id] = (calls[id] or 0) + 1 return call(run, fn, ...) end
    local before = natives(id)
    call(run, fn, ...)                            -- a function for every frame answers nothing and cannot wait
    framed[id], asks[id] = (framed[id] or 0) + 1, (asks[id] or 0) + natives(id) - before
  end)
  T.later(function() T.set("call", call) end)
  local store, emit = vh.store, vh.emit
  local counted = {}
  for k, v in pairs(store) do counted[k] = v end
  counted.set = function(key, value) sets[key] = (sets[key] or 0) + 1 return store.set(key, value) end
  T.fakeVh("store", counted)
  T.fakeVh("emit", function(name, ...) sent[name] = (sent[name] or 0) + 1 return emit(name, ...) end)
  local slow = {}
  for _, p in ipairs(PARTS) do T.toggle(p.name, true) if not on(p.name) then slow[#slow + 1] = p.name end end
  T.ok("all of them run", #slow == 0, #PARTS .. " parts; not on: " .. table.concat(slow, ", "))
  T.wait(5000)                                    -- what a start sets off is over
  local function top(t, most)
    local list, sum = {}, 0
    for k, v in pairs(t) do list[#list + 1] = {k = k, v = v} sum = sum + v end
    table.sort(list, function(a, b) return a.v > b.v or a.v == b.v and a.k < b.k end)
    local out = {}
    for i = 1, math.min(#list, most or 8) do out[i] = list[i].k .. " " .. list[i].v end
    return sum, table.concat(out, ", "), list
  end
  local held = {timers = {}, listeners = {}, frames = {}, apps = {}, screens = {}, prompts = {}}
  for id, run in pairs(running) do
    held.timers[id], held.listeners[id], held.frames[id] = count(run.timers), #run.events, frames[id] and #frames[id] or 0
    held.apps[id], held.screens[id], held.prompts[id] = count(run.phone), count(run.screens), count(run.panels)
  end
  local sum = {}
  T.mark()                                        -- the value log takes 400 lines between two marks
  for what, t in pairs(held) do local n, list = top(t, 6) sum[what] = n T.log("value", what .. ": " .. n .. " (" .. list .. ")") end
  T.ok("timers: far from the 1000 one mod gets", sum.timers <= 400, sum.timers)
  local ears, names = T.need("hostEars"), T.need("earNames")
  T.log("value", "listeners: the parts have " .. sum.listeners .. " on " .. names .. " events, the menu holds " .. ears .. " for them")
  T.value("listeners of the parts", sum.listeners)
  T.value("listeners the menu holds for them", ears)
  T.ok("listeners the menu holds for the parts: 467 counted, 560 at most, of the 8,192 one mod gets", ears <= 560, ears)
  T.ok("the parts' own listeners: 1,743 counted, no limit of the menu any more, 2,400 to see a part that forgets them", sum.listeners <= 2400, sum.listeners)
  local rows, lost, twice = {}, {}, {}             -- every key row of before is there and is kept under its old name
  for id, run in pairs(running) do for name in pairs(run.keys) do if rows[name] then twice[#twice + 1] = name end rows[name] = id end end
  for full in pairs(T.need("OLD_KEYS")) do local id, name = full:match("^(.-)%.(.+)$") if rows[name] ~= id then lost[#lost + 1] = full end end
  T.ok("key rows: each of before is kept under the name it had, none twice", #lost == 0 and #twice == 0 and count(rows) >= 40, count(rows) .. " rows; lost: " .. table.concat(lost, ", ") .. "; twice: " .. table.concat(twice, ", "))
  T.ok("phone apps: within the 32 one mod gets", sum.apps <= 32, sum.apps)
  T.ok("screens: within the 48 one mod gets", sum.screens <= 48, sum.screens)
  T.ok("prompts while nothing is near: none", sum.prompts <= 2, sum.prompts)
  for _, t in ipairs({calls, framed, asks, sets, sent}) do for k in pairs(t) do t[k] = nil end end
  T.cost()
  T.set("nextCost", vh.ticks() + 3600000) T.set("cost", costs) T.set("ticksSeen", 0)
  T.later(function() T.set("nextCost", vh.ticks() + 60000) end)
  local from = vh.ticks()
  T.wait(20000)
  local s = (vh.ticks() - from) / 1000
  T.mark()
  local ms, all = T.cost()
  local seen = math.max(1, T.need("ticksSeen"))
  local function per(t, by) local out = {} for id, n in pairs(t) do out[id] = math.floor(n / by * 10 + 0.5) / 10 end return out end
  local later = {}
  for id, c in pairs(costs) do later[id] = c.natives - (asks[id] or 0) end
  local _, askList, dearest = top(per(asks, seen), 10)
  local _, laterList, busiest = top(per(later, s), 10)
  local nAsks, nLater, nFramed = 0, 0, 0
  for _, n in pairs(asks) do nAsks = nAsks + n end for _, n in pairs(later) do nLater = nLater + n end for _, n in pairs(framed) do nFramed = nFramed + n end
  T.log("value", string.format("%d frames in %.0f s, %.0f ms each", seen, s, s * 1000 / seen))
  T.log("value", string.format("natives in the functions for every frame, a frame: %.1f (%s)", nAsks / seen, askList))
  T.log("value", string.format("natives from timers and events, a second: %.0f (%s)", nLater / s, laterList))
  local nCalls, callList = top(calls, 10)
  local nSets, setList = top(sets, 10)
  local nSent, sentList = top(sent, 10)
  T.log("value", string.format("in %.0f s: %d calls into parts from timers and events (%s), %d from frames", s, nCalls, callList, nFramed))
  T.log("value", string.format("in %.0f s: %d values written to the store (%s)", s, nSets, setList))
  T.log("value", string.format("in %.0f s: %d events sent (%s)", s, nSent, sentList))
  T.log("value", string.format("a frame: %.3f ms, %.1f natives, with those from timers and events", ms, all))
  T.value("calls into parts a second, from timers and events", nCalls / s)
  T.value("calls into parts a frame", nFramed / seen)
  T.value("natives a second, from timers and events", nLater / s)
  T.value("values written to the store a minute", nSets / s * 60)
  T.value("events sent a second", nSent / s)
  T.value("natives a frame, in the functions for every frame", nAsks / seen)
  T.ok("calls into parts for every frame: 38 counted, 46 at most", nFramed / seen <= 46, string.format("%.1f a frame", nFramed / seen))
  T.ok("calls into parts from timers and events: 382 a second counted, 460 at most", nCalls / s <= 460, string.format("%.0f a second; %s", nCalls / s, callList))
  T.ok("natives from timers and events: 717 a second counted, 860 at most", nLater / s <= 860, string.format("%.0f a second; %s", nLater / s, laterList))
  T.ok("no part more than 73 of them a second while nothing happens", busiest[1] ~= nil and busiest[1].v <= 73, laterList)
  -- A function for every frame may look at the clock and ask some things only so many times a second (injuries, needs): 17 natives are asked in
  -- each frame and 280 a second beside them, counted with frames of 8, 17, 50 and 100 ms. So the budget is made of both.
  local function room(frame, second) return (frame * seen + second * s) / seen end
  T.ok("natives in the functions for every frame: 17 a frame and 280 a second counted, 20 and 340 at most", nAsks / seen <= room(20, 340), string.format("%.1f a frame, %.1f at most; %s", nAsks / seen, room(20, 340), askList))
  T.ok("no part more than 6 a frame and 75 a second of them while nothing happens", dearest[1] ~= nil and dearest[1].v <= room(6, 75), askList)
  T.ok("the store: 30 values a minute counted, 60 at most", nSets / s * 60 <= 60, string.format("%.0f a minute; %s", nSets / s * 60, setList))
  T.ok("events: 7 a second counted, 10 at most", nSent / s <= 10, string.format("%.1f a second; %s", nSent / s, sentList))
end)

T.case("what is on from the start", function()
  local first = {}
  for _, p in ipairs(PARTS) do if p.on then first[#first + 1] = p.name end end
  T.ok("the displays, the crosshair, cruise control, the status effects, the phone apps and Bleeding out, as the guide says", list(first) == list(DISPLAYS, {"Status effects", "Bleeding out"}), list(first))
  T.ok("the test leaves the parts as they were", names() == atFirst, names())
end)

-- ---------------------------------------------------------------------------------------------------- whole stories
-- Several real parts at once, and one thing that leads to the next. The parts talk only by their events here, as they do when you play:
-- a step goes on where the last one ended, nothing is put into a part by hand but the clock, the money and the luck. You stand far out
-- on the water, so that nobody is spawned and no office is near; the clerk is a stand-in for the person, the talk is the real one.
local w                                           -- day, hour, minute, at, dead, wanted
local function luck(v, percent)                   -- math.random(): v, math.random(100): percent, any other: its lowest
  local was = math.random
  math.random = function(a, b) if not a then return v end if a == 100 and not b then return percent or 50 end return b and a or 1 end
  T.later(function() math.random = was end)
end
local function hurry() for _, id in ipairs({"economy", "business"}) do if running[id] then T.set("nextTick", 0, "=" .. id) end end end      -- they look once a second: at once
local function see(times) for _ = 1, times or 3 do hurry() T.wait(60) end end
local function hops(count) for _ = 1, count or 4 do T.wait(40) end end      -- an event is told in the next frame, the answer to it in the one after: frames count here, not time
local function days(count)                        -- the calendar goes on, day by day
  for _ = 1, count or 1 do w.day = w.day + 1 hurry() T.wait(120) end
  see(2)
end
local function hour(h) w.hour = h see(2) end      -- the same day, later
local function story(name, parts, fn)
  T.case("story: " .. name, function()
    local was, had = {}, {}
    for _, p in ipairs(PARTS) do was[p.id] = running[p.id] ~= nil end
    for _, k in ipairs(vh.store.keys()) do had[k] = vh.json.encode({vh.store.get(k)}) end
    T.need("allOff")()
    for _, k in ipairs(vh.store.keys()) do for _, id in ipairs(parts) do if k:find(id .. ".", 1, true) == 1 then vh.store.delete(k) break end end end
    w = {day = 10, hour = 12, minute = 0, wanted = 0, at = {x = 20000.0, y = 20000.0, z = 5.0}}
    T.later(function()                            -- the stories end as they began: the parts and what they kept
      T.need("allOff")()
      for _, k in ipairs(vh.store.keys()) do if not had[k] then vh.store.delete(k) end end
      for k, v in pairs(had) do vh.store.set(k, vh.json.decode(v)[1]) end
      for _, p in ipairs(PARTS) do vh.store.set("on." .. p.id, was[p.id]) if was[p.id] then T.need("start")(p) end end
      T.need("rebuild")()
    end)
    T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
    T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return w.minute end)
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.at end) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end)
    T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.key and ped or nil end) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return w.key and ped or nil end) T.fake("PED::IS_PED_ON_FOOT", function() return w.key == nil end) T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
    T.fake("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", false) T.fake("CAM::IS_SCREEN_FADED_OUT", false)
    T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return false end)
    T.fakeVh("road_near", function() return nil end) T.fakeVh("nearby_people", function() return {} end) T.fakeVh("nearby_vehicles", function() return {} end)
    T.fakeVh("spawn_ped", function() return nil end) T.fakeVh("spawn_vehicle", function() return nil end)
    T.fakeVh("street", function() return "Ocean Drive", nil, "South Beach", "Vice City" end) T.fakeVh("units", function() return "metric" end)
    local key = vh.model_key T.fakeVh("model_key", function(e) return w.key or key(e) end)
    luck(.5)
    T.purse(5000, 100000)
    for _, id in ipairs(parts) do for _, p in ipairs(PARTS) do if p.id == id then T.ok(p.name .. " runs", T.need("start")(p) == true) end end end
    w.ped = ped
    if running.economy then
      for label, on in pairs({["Dearer the richer I am"] = false, ["A debt collector comes in person"] = false}) do T.toggle(label, on) end
      T.choose("Lifestyle", "Nothing") T.choose("Money balance", "As before") T.choose("How your income is taxed", "Once a day")
      T.set("nextCollect", vh.ticks() + 10 ^ 9, "=economy")            -- you pay your bills yourself
    end
    T.wait(3200) see()                            -- each has said once who it is
    T.mark()
    fn()
  end)
end
local function my() return T.need("my", "=economy") end
local function owed(from) local sum = 0 for _, b in ipairs(my().bills) do if not from or b.from == from then sum = sum + b.left end end return sum end
local function pay() local sum = owed() T.need("payOff", "=economy")(sum) see() return owed() == 0 end
local function row(app, path, words) for _, i in ipairs((T.phone(app, path))) do if type(i) == "table" and tostring(i.text):find(words, 1, true) == 1 then return i end end end
local function tap(app, path, words)              -- a button of the phone, as you press it
  local i = row(app, path, words)
  if not i then return T.ok("the phone has \"" .. words .. "\"", false, select(2, T.phone(app, path))) end
  if i.why then return T.ok("\"" .. words .. "\" can be pressed", false, i.why) end
  i.on(0) see()
  return true
end
local function moved() see() if T.get("moving", "=economy") then T.need("moving", "=economy").till = 0 end see(4) end      -- the bank takes a moment
-- The counter: whoever stands there is you yourself, the rest is the counter's own.
local function counter(id)
  local office for _, o in ipairs(T.need("OFFICES", "=city-services")) do if o.id == id then office = o end end
  T.set("askedAt", -1e9, "=townhall") T.need("town", "=counter").ask() hops()
  T.set("clerk", {office = office, place = w.at, q = {ped = w.ped}}, "=counter")
  T.need("served", "=counter")() hops(1)
  return T.panel()
end
local function option(words) for _, o in ipairs((T.panel() or {options = {}}).options) do if o.text:find(words, 1, true) == 1 then return o end end end
local function say(words)                         -- an answer by what it says -> what the clerk says to it
  local o = option(words)
  if not o and option("Other matters") then T.answer("matters") T.till(1500, T.panel) o = option(words) end
  if not o then T.ok("you can say \"" .. words .. "\"", false, T.panel() and vh.json.encode(T.panel()) or "nobody asks") return "" end
  T.answer(o.id) T.till(1500, T.panel) hops(2)      -- the part is asked, and answers, by events
  return T.panel() and T.panel().text or ""
end
local function goodbye() T.set("clerk", nil, "=counter") while T.panel() do T.answer(nil) end end

story("a shop of your own, from the stamp to the bad week", {"economy", "business", "city-services"}, function()
  T.toggle("Something happens each day", false) T.toggle("People in the shop", false)
  T.choose("Kind", 1) T.press("Open it where I stand") see()
  local shops = T.need("shops", "=business")
  if not T.ok("the shop is yours", #shops == 1 and T.purse() <= 2500, "$" .. T.purse()) then return end
  local cash = T.purse()
  my().score = 700
  T.ok("the bank wants to see it registered", (row("bank", "purpose:business", "Borrow $15,000") or {}).why == "Register Food stand first, at the town hall", tostring((row("bank", "purpose:business", "Borrow $15,000") or {}).why))
  counter("hall") T.shot("story: the town hall")
  say("Register Food stand") local answer = say("Register it")
  T.ok("the clerk stamps it: $100", answer:find("on the list now", 1, true) ~= nil and T.purse() == cash - 100, answer) goodbye() see()
  T.ok("and the bank sees it", (row("bank", "purpose:business", "Borrow $15,000") or {}).why ~= "Register Food stand first, at the town hall")
  local before = shops[1].till hour(16) T.ok("four hours on, something is in the till", shops[1].till > before, "$" .. shops[1].till)
  my().inToday = 6000 days() T.ok("the day's tax", owed("Leonida tax office") > 0, "$" .. owed("Leonida tax office"))
  local score = my().score days(3) T.ok("late: it counts against you", my().score < score, score .. " to " .. my().score)
  T.purse(0, 0) see() counter("hall") T.ok("no tax office on this map: the town hall takes it", T.panel() ~= nil)
  local talk = say("Your open bills") say("Let us talk") T.till(3000, function() for _, o in ipairs((T.panel() or {options = {}}).options) do if o.id == "5" then return true end end end)
  T.answer("5") hops() goodbye()
  T.ok("instalments, agreed at the counter", my().rates ~= nil and my().rates.days == 5 and owed() == 0, talk)
  T.purse(5000, 0) see()
  for _ = 1, 5 do if my().rates then days() T.purse(5000, 0) see() pay() end end
  T.ok("five parts later nothing is open", my().rates == nil and owed() == 0, "$" .. owed())
  T.ok("the shop is still there, and on the list", #shops == 1 and shops[1].law.reg == true)
end)

story("a car and its papers", {"economy", "market", "licence", "city-services", "traffic-stop"}, function()
  T.need("choose", "=licence")("have", true) hops()
  T.toggle("Licence and papers are required", true)
  T.purse(5000, 200000) see() T.mark()
  local why = T.need("H", "=market").forecourt.buy({model = "sultan", name = "Sultan", price = 21000})
  T.till(8000, function() return T.sent("car_bought") > 0 end) see()
  local n, car = T.sent("car_bought") T.ok("bought", n == 1 and car.model == "sultan", tostring(why))
  T.ok("Economy knows that it has no papers yet", #my().unreg == 1, #my().unreg .. "")
  T.ok("until then the contract does for an officer", T.need("bought", "=traffic-stop").sultan ~= nil)
  counter("hall") say("Register") local answer = say("Register it")
  T.ok("registered at the counter", answer:find("Here are your papers", 1, true) ~= nil and #my().unreg == 0 and owed("Motor vehicle office") == 85, answer) goodbye()
  T.purse(5000, 100000) see() T.ok("the fee is paid", pay(), "$" .. owed())
  w.key = vh.find_model("sultan") or vh.joaat("sultan")                -- at its wheel, for as long as Economy looks
  T.need("say", "=economy")() w.key = nil hops() local p = T.need("papers", "=traffic-stop")()
  T.ok("an officer finds nothing wrong", p.known and p.licence == "valid" and p.registered, vh.json.encode(p))
end)

story("three tickets", {"economy", "licence", "traffic-law", "city-services"}, function()
  T.need("choose", "=licence")("have", true) T.need("my", "=licence").probation = 0 hops()
  local law, list = "=traffic-law", T.need("file", "=traffic-law").list
  local function caught(what) T.set("recent", {}, law) T.set("speed", 25.0, law) T.set("limit", 13.4, law) T.need("ticket", law)(w.ped, what, vh.ticks()) hops() return list[1] end
  luck(.5, 100)
  local t = caught("fast")
  T.ok("a ticket, and it is a bill", t and t.fine >= 400 and owed("Police") == t.fine, "$" .. owed())
  T.ok("no points yet: you may still object", T.need("my", "=licence").points == 0)
  counter("police") say("It must be a long day") say("Ticket: speeding") local answer = say("Object to the ticket")
  T.ok("the objection is in", t.state == "objected" and t.kind == true, answer) goodbye()
  T.mark() hour(15) T.till(4000, function() return t.state == "over" end)
  T.ok("three hours later it has fallen, and the points with it", t.result == "fallen" and T.need("my", "=licence").points == 0 and T.sent("record_set") > 0, tostring(t.result)) T.wait(2100)
  luck(.5, 1)
  for _ = 1, 3 do t = caught("fast") T.press("Accept the newest ticket") T.wait(1700) end
  T.ok("three you accept: twelve points", T.need("my", "=licence").points == 12, T.need("my", "=licence").points .. "")
  T.need("tell", "=licence")() hops() local _, l = T.sent("licence")
  T.ok("that is the end of driving for now", l and l.kinds.car == "suspended", l and l.kinds.car)
  T.mark() caught("speed") T.ok("and the next ticket says so", T.told("no valid licence"), T.notices())
end)

story("small jobs make a name", {"economy", "work", "dashboard"}, function()
  local jobs, desk = T.need("my", "=work"), T.need("desk", "=work")
  T.ok("nobody vouches for a stranger", desk.noReference() ~= nil, (desk.noReference()))
  T.mark()
  for i = 1, 6 do T.emit("job_take", {from = "courier", id = "r" .. i}) T.wait(30) T.emit("income", {from = "courier", what = "a parcel round", sum = 200, kind = "wage", t = 1}) T.emit("job_over", {from = "courier", title = "A parcel round", good = true, stars = 5, pay = 200, minutes = 4}) hops() end
  T.ok("six rounds, and people talk well of you", jobs.name >= 60 and desk.noReference() == nil, jobs.name .. ", " .. tostring((desk.noReference())))
  T.emit("vouch_ask", {id = "story", n = 1}) hops() local n, v = T.sent("vouch") T.ok("somebody puts in a word for you", n == 1 and v.list[1].name == "Corinne Vale", n .. "")
  T.ok("Economy has the wages on slips", my().slips[1] ~= nil and my().slips[1].from == "courier" and my().slips[1].count == 6, my().slips[1] and vh.json.encode(my().slips[1]) or "none")
  -- a drive between two jobs, called private by the book: it was work
  T.emit("trip", {from = "Ocean Drive", to = "Harbour", metres = 9000, seconds = 600, work = false, car = "1", total = 9000, id = 1, day = T.need("S", "=stage").day(), t = 1}) hops()
  local way = my().week.way
  T.set("book", {{from = "Ocean Drive", to = "Harbour", m = 9000, s = 600, work = false, own = false, day = 1, at = 700, name = "A car", id = 1, d = T.need("S", "=stage").day()}}, "=logbook")
  T.emit("doc_do", {from = "dashboard", id = "book", act = "flip:1"}) hops()
  T.ok("put right in Documents: the tax return knows it", my().week.way == way + 9000, way .. " to " .. my().week.way)
  T.emit("logbook_ask", {days = 7}) hops() local _, b = T.sent("logbook") T.ok("and the logbook says by whose word", b and b.work >= 0 and b.hand ~= nil, b and vh.json.encode(b))
end)

story("a debt, a car, a new start", {"economy", "market"}, function()
  T.toggle("Debts are collected in steps", true)
  T.purse(5000, 40000) see() T.need("H", "=market").forecourt.buy({model = "sultan", name = "Sultan", price = 21000}) local cars = T.need("H", "=market").yard.cars
  T.till(8000, function() return #cars == 1 end) see() T.purse(0, 0) see()
  T.emit("bill", {from = "Clinic", what = "an operation", amount = 9000, kind = "medical"}) hops() T.mark()
  days(5) local n, m = T.sent("mail") T.ok("a letter first", my().force == 1, n .. " letters, step " .. my().force)
  for _ = 1, 10 do if #cars > 0 then days() end end
  T.ok("in the end they come for the car", #cars == 0 and T.sent("seize_ask") >= 1 and T.sent("seized") == 1, #cars .. " cars")
  local _, s = T.sent("seized") T.ok("what it fetched went to the debt", s and (owed() == 0 or owed() < 9000 or my().held > 0), s and s.sum .. " for it, $" .. owed() .. " open")
  T.emit("bill", {from = "Clinic", what = "another operation", amount = 9000, kind = "medical"}) hops()
  tap("bank", "debts", "A plan with a trustee") T.ok("a trustee takes the rest in hand", my().plan ~= nil and owed() == 0, "$" .. owed())
  for _ = 1, 12 do if my().plan then days() T.purse(5000, 0) see() pay() end end
  T.ok("after it you are free, and the bank talks to you", my().plan == nil and my().score >= 480 and owed() == 0, my().score .. ", $" .. owed())
end)

story("an address", {"economy", "city-services", "outdoors", "licence"}, function()
  local town = T.need("town", "=city-services")
  T.ok("no week pass for somebody without an address", select(2, town.act("week", "buy")) == false)
  counter("hall") say("Register your address") local answer = say("A rented flat") T.ok("registered", answer:find("Welcome to the city", 1, true) ~= nil, answer)
  say("There is something else") say("Week pass for residents") answer = say("I take it") T.ok("seven days of bus and rail: $25", town.hasPass() and T.purse() == 4975, "$" .. T.purse())
  local taxed = T.till(8000, function() return T.purse() == 4974 end)      -- a dollar of sales tax for it follows a moment later
  say("There is something else") say("Permit for camping") T.mark() answer = say("I take it") local n, p = T.sent("city_permit") T.ok("three nights in the parks: $30", n == 1 and p.kind == "camping" and taxed and T.purse() == 4944, "$" .. T.purse()) goodbye()
  T.emit("docs_ask", {}) hops() local docs = {} for _, x in ipairs(T.need("W", "=wallet").docs(function() return true end)) do docs[tostring(x[2].name)] = true end
  T.ok("all three are in your papers", docs["Proof of address"] and docs["Week pass"] and docs["Permit for camping"], vh.json.encode(docs))
  days(3) T.ok("three days on: the pass holds", town.hasPass()) days(1) T.ok("the permit has run out", not town.mayCamp()) days(3) T.ok("and after a week the pass, too", not town.hasPass())
  T.ok("the address stays", town.my().address == "a rented flat")
end)

story("hurt, and who pays for it", {"economy", "injuries", "effects", "work"}, function()
  T.emit("income", {from = "courier", what = "a parcel round", sum = 1000, kind = "wage"}) hops() days()
  tap("bank", "insurance", "Health insurance") tap("bank", "insurance", "Loss of work") pay()
  T.ok("insured", my().insured == true and my().cover.work == true)
  T.mark() T.need("charge", "=injuries")("Clinic", "a cast", 1000) hops()
  local n, b = T.sent("bill") T.ok("the clinic writes a bill, not for your wallet", n == 1 and b.kind == "medical" and T.purse() == 5000, n .. " bills")
  T.ok("the insurance pays the larger part", owed("Clinic") > 0 and owed("Clinic") < 500, "$" .. owed("Clinic"))
  local function got() return my().held + select(2, T.purse()) - 100000 end
  days() T.ok("no wage that day: loss of work pays three fifths", got() == 600, "$" .. got())
  days(5) T.ok("for three days, not for ever", got() == 1800, "$" .. got())
  pay() T.ok("and the bills are done", owed() == 0, "$" .. owed())
end)

story("a week in a cell", {"economy", "business", "market", "car-trade", "work", "city-services"}, function()
  T.toggle("Something happens each day", false) T.toggle("People in the shop", false)
  T.choose("Kind", 1) T.press("Open it where I stand") see()
  local shops, S = T.need("shops", "=business"), T.need("S", "=stage")
  local by = shops[1].law.by
  local trade = T.need("my", "=car-trade") trade.cars[#trade.cars + 1] = {model = "sultan", paid = 5000, value = 8000, due = S.day() + 3, faults = {}} T.wait(30)
  T.emit("job_take", {from = "work", id = "crates"}) hops()
  local name = T.need("my", "=work").name
  T.emit("custody", {on = true, place = "yard"}) hops()
  T.ok("the small job is over", T.get("job", "=small") == nil)
  for _ = 1, 7 do T.emit("custody", {on = true, place = "yard"}) days() end
  T.emit("custody", {on = false}) hops()
  T.ok("the office did not count the days", shops[1].law.by >= S.day() + 2 and shops[1].law.by > by and (shops[1].law.step or 0) == 0, shops[1].law.by - S.day() .. " days left, step " .. tostring(shops[1].law.step))
  T.ok("nobody sold your car from under you", #trade.cars >= 1 and trade.cars[1].due >= S.day() + 1, #trade.cars .. " cars")
  T.ok("the shop is still yours", #shops == 1 and shops[1].name == "Food stand")
  counter("hall") say("Register Food stand") T.ok("and there is still time for the stamp", option("Register it") ~= nil and (option("Register it").why or "") == "", T.panel() and T.panel().text) say("Register it") goodbye()
  T.ok("done", shops[1].law.reg == true)
end)

story("a tax return, rounded up", {"economy", "city-services", "dashboard"}, function()
  T.toggle("The tax office asks questions", true)
  T.emit("trip", {from = "Ocean Drive", to = "Harbour", metres = 90000, seconds = 3600, work = true, car = "1", total = 90000, id = 1, day = T.need("S", "=stage").day(), t = 1}) hops()
  my().inToday = 6000
  for _ = 1, 8 do if not my().ret then days() pay() T.purse(5000, 100000) see() end end
  T.ok("the week is over, the return is there", my().ret ~= nil and my().ret.way == 90000, my().ret and vh.json.encode(my().ret) or "none")
  luck(.1) T.mark() tap("taxes", "return", "Round it up") moved()
  T.ok("more than it should be, and they look at it", my().audit ~= nil and my().audit.cheat == true) days()
  local _, m = T.sent("mail") T.ok("a letter: three questions", my().audit and my().audit.day ~= nil, m and m.subject)
  counter("hall") say("It must be a long day") say("Your audit") say("Ask me")
  local asked = 0
  while my().audit and asked < 4 do
    if not T.till(4000, function() return option("Here it is") end) then break end
    asked = asked + 1
    T.answer(option("Here it is").why == "" and "show" or "none") T.wait(200)
  end
  T.ok("three questions, by the same clerk", asked == 3 and my().audit == nil, asked .. "")
  T.ok("the logbook knew better: it has to go back", owed("Leonida tax office") > 0, "$" .. owed("Leonida tax office")) goodbye()
  T.ok("paid, and over", pay(), "$" .. owed())
end)

-- A car you bought stands in the world as long as you are near it, made by Market. When Market stops it writes down where the car is and
-- lets it go; should that go wrong, the frame must not delete it: it is let go, and yours if you sit in it.
local makeCar = vh.spawn_vehicle                   -- the menu's own, before a story puts "no car comes" in its place
story("a car of yours when Market stops, and when its stop goes wrong", {"market"}, function()
  if not T.rehearsal then return T.skip("a car of yours when Market stops", "with a car only pretended: in the dry test") end
  local deleted, released, has = spawns(true)
  T.fakeVh("spawn_vehicle", makeCar)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 90 end)
  T.fakeVh("find_model", function(name) return vh.joaat(tostring(name)) end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  local function owned()
    local H = T.need("H", "=market")
    local Y, r = H.yard, H.cars.get("sultan")
    local car = Y.add({id = Y.newId(), model = "sultan", name = r.name, state = 100, miles = 0, paid = r.price, day = H.S.day(), at = {x = w.at.x + 12, y = w.at.y, z = 5.0, h = 0.0}})
    local o = Y.of(car)
    if not o then                                 -- as Market does it when you come near (begin() in yard.lua), without the waiting for a free place
      local e, k = Y.make(car, car.at, 0)
      if not e then return H, nil, k end
      o = {e = e, key = k, kind = "mine", car = car, since = vh.ticks(), last = H.S.pos(e), base = {x = car.at.x, y = car.at.y, z = car.at.z}, set = true}
      local live = T.need("live", "=yard")
      live[#live + 1] = o
    end
    return H, tostring(o.e)
  end
  local H, key, why = owned()
  T.ok("your car stands there, made by Market", key ~= nil and T.need("madeOf")[key] ~= nil and T.need("madeOf")[key].id == "market", tostring(key) .. " " .. tostring(why))
  if not key then return end
  local market for _, p in ipairs(PARTS) do if p.id == "market" then market = p end end
  T.need("stop")(market, "switched off") T.wait(200)
  T.ok("Market stops: it lets the car go itself, once, and nobody deletes it", has(released, key) == 1 and has(deleted, key) == 0, #released .. " let go, " .. #deleted .. " deleted")
  T.ok("Market runs again", T.need("start")(market) == true) T.wait(3200)
  H, key = owned()
  T.ok("the next car of yours stands there", key ~= nil, tostring(key))
  if not key then return end
  local log = quiet()
  H.yard.stop = function() error("the yard breaks while it stops") end
  T.need("stop")(market, "stopped after errors") T.wait(200)
  T.ok("its stop went wrong", log("market: stop function failed"))
  T.ok("the car is not deleted: the frame lets it go", has(deleted, key) == 0 and has(released, key) == 1 and log("market: it left 0 people or things, deleted, and "), has(released, key) .. " times let go, " .. has(deleted, key) .. " times deleted")
end)

story("a start from the beginning, from nothing to a licence", {"economy", "licence", "home", "city-services", "first-week", "friends"}, function()
  local B = T.need("begin")
  vh.store.delete("begin") B.reload()
  for _, id in ipairs({"economy", "licence", "home", "city-services", "first-week", "friends"}) do vh.store.set("on." .. id, true) end
  T.later(function() vh.store.delete("begin") B.reload() end)
  local cash, bank = vh.cash(), vh.bank()
  T.mark() T.need("round").begin() T.wait(1550)
  T.ok("only the town hall and the steps run", running["city-services"] and running["first-week"] and not running.economy and not running.home and not running.licence and not running.friends, names())
  T.mark() days(2)
  T.ok("two days without a bill, a letter or a visit", T.sent("mail") == 0 and vh.cash() == cash and vh.bank() == bank and select(2, T.notices():gsub(" | ", "")) <= 2, T.notices())
  counter("hall") say("Your first identity card") local answer = say("Here is my photo")
  T.ok("the clerk hands it over", answer:find("Welcome to Leonida", 1, true) ~= nil, answer) goodbye() T.till(2500, function() return running.licence and T.get("my", "=licence") and T.need("my", "=licence").mode end)
  T.ok("with it the driving school opens, the bank not yet", B.open("id") and running.licence and not running.economy)
  T.ok("and nobody asks how you want it", T.need("my", "=licence").mode == "earn", tostring(T.need("my", "=licence").mode))
  tap("bank", "", "Open an account") hops()
  T.ok("the account opens the money and homes", B.open("account") and running.economy and running.home)
  T.ok("and moves none", vh.cash() == cash and vh.bank() == bank, vh.cash() .. " " .. vh.bank())
  days(2)
  T.ok("no rent for a flat you do not have", my().noflat == true and owed() == 0, owed())
  B.finish() hops()
  T.ok("ended: friends too", running.friends ~= nil)
end)

-- Two cases of story(), named here because the menu looks for their names in this file:
--   T.case("story: a start from the beginning, from nothing to a licence")
--   T.case("story: a start from the beginning, by phone and to the end")
-- The rest of the way (sheet 48, what is to be seen in the game): the card by phone, every step up to the last, the old life there and back.
-- The money, the days and what other parts tell are the test's own; nothing is booked, saved or loaded.
story("a start from the beginning, by phone and to the end", {"economy", "licence", "home", "city-services", "first-week", "friends", "work"}, function()
  local B = T.need("begin")
  vh.store.delete("begin") B.reload()
  for _, id in ipairs({"economy", "licence", "home", "city-services", "first-week", "friends", "work"}) do vh.store.set("on." .. id, true) end
  T.later(function() for _, k in ipairs(vh.store.keys()) do if k:find("^aside%.") then vh.store.delete(k) end end vh.store.delete("begin") B.reload() end)
  vh.store.set("licence.mark", "the old life")
  local cash, bank = vh.cash(), vh.bank()
  T.need("round").begin() T.wait(1550)
  T.ok("the old life lies aside", vh.store.get("licence.mark") == nil and B.kept() == "own" and B.life())
  local function state(id) for _, s in ipairs(B.steps()) do if s.id == id then return s.state end end return "none" end
  local function phone(words) local i = row("steps", "", words) return i and tostring(i.right) end      -- the app Next steps
  T.ok("the app Next steps: the card now, the account later", phone("Identity card") == "now" and phone("Bank account") == "later", select(2, T.phone("steps", ""))) T.shot("start: next steps")
  hour(20) tap("steps", "", "Order it by phone") T.wait(1100) T.ok("ordered in the evening: not yet", state("id") == "open")
  w.day = w.day + 1 hour(7) T.wait(1200) T.ok("not before eight in the morning", state("id") == "open")
  hour(8) T.ok("at eight it is there", T.till(3000, function() return state("id") == "done" end), state("id")) T.wait(300)
  T.ok("the app knows it", phone("Identity card") == "done" and phone("Bank account") == "now", tostring(phone("Bank account")))
  tap("bank", "", "Open an account") hops() T.ok("the account, and no money moved", state("account") == "done" and vh.cash() == cash and vh.bank() == bank, vh.cash() .. " " .. vh.bank())
  for _, s in ipairs({{"job", "job_over", {good = true}, "First pay"}, {"drive", "licence", {kinds = {car = "valid"}}, "Driving licence"}, {"roof", "slept", {hours = 6, place = "motel"}, "A roof over your head"}, {"car", "economy", {papers = {mine = true}}, "A car with papers"}}) do
    if state(s[1]) ~= "done" then T.emit(s[2], s[3]) end
    T.ok(s[4] .. ": reached, and the app shows it", T.till(1500, function() return state(s[1]) == "done" end) and (phone(s[4]) == "done"), tostring(state(s[1])))
  end
  T.ok("settled in", B.open("settled"))
  T.need("round").old() hops() T.ok("the old life is back", vh.store.get("licence.mark") == "the old life" and not B.on() and B.kept() == "start")
  T.need("round").old() hops() T.ok("and the start again, where it was", vh.store.get("licence.mark") == nil and B.life() and B.open("settled"))
  T.toggle("First week", false) hops() T.ok("First week off: everything runs", not B.on() and running.friends ~= nil and running.economy ~= nil and running.licence ~= nil, names())
end)

-- Two parts hand you over in the dark: City services fetches you from the hall, Prison goes on. On 2026-12-31 the picture stayed black for 44 seconds,
-- because the first one held on to it. The ride is skipped, nothing is paid, and you are taken home at the end.
do
  local K = load(vh.read_file("parts/city-services/eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  K.real("for real: arrested, and on into the prison", function(me)
    local n, seen, said = K.n, {}, {}
    stage() T.toggle("City services", true) T.toggle("Prison", true) T.wait(1500)
    local home, at = K.pos(me), K.spot(6)
    local cop = at and K.person("s_m_x_ca_policeambient_00", at)
    if not cop then return T.skip("arrested, and on into the prison", "nobody could be placed") end
    K.face(cop, me)
    local id = vh.on("own_arrest_state", function(_, v) if type(v) == "table" and v.state then if not seen[v.state] then said[#said + 1] = v.state .. (v.text and " (" .. tostring(v.text) .. ")" or "") end seen[v.state] = true end end)
    T.later(function() vh.off(id) vh.emit("own_arrest_stop", {}) end)
    local answered = vh.on("prison_answer", function(_, v) if type(v) == "table" and v.yes then vh.emit("own_arrest_end", {how = "prison"}) end end)      -- as Police Supremacy does
    T.later(function() vh.off(answered) end)
    local since, longest, last = nil, 0, "never"
    local function till(ms, where, fn)
      return T.till(ms, function()
        local black = n("CAM::IS_SCREEN_FADED_OUT") == true      -- the game's own; ours is kept for each part
        for _, r in pairs(running) do black = black or r.dark ~= nil end
        if black then
          since = since or vh.ticks()
          if vh.ticks() - since > longest then longest, last = vh.ticks() - since, where end
        else since = nil end
        return fn()
      end)
    end
    local function answer(...)                     -- the question comes as a window or as a panel
      if T.screen() then for _, i in ipairs((T.screen(T.screen(), ""))) do for _, text in ipairs({...}) do if i.text == text and i.on then i.on() return true end end end return false end
      if T.panel() then T.answer((...)) return true end
    end
    local function asked() return T.screen() ~= nil or T.panel() ~= nil end
    T.emit("own_arrest", {from = "a test", level = 1, fine = 250, ride = "skip", talk = false, officer = tostring(cop), lent = true})
    if not T.game("to the station", till(150000, "ride", function() return seen.station or seen.refused or seen.over end) and seen.station == true, table.concat(said, ", ")) then return end
    T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = {x = home.x, y = home.y, z = home.z, h = 0.0}})
    if not T.game("the question comes", till(20000, "question", asked)) then return end
    T.shot("station-question") T.game("answered", answer("go", "Serve the sentence") == true)
    T.wait(300)
    T.game("fetched, and then the intake", till(45000, "intake", function() return seen.fetched and asked() end) == true, table.concat(said, ", "))
    till(4000, "intake", function() return false end) T.shot("station-intake-after-the-arrest")
    T.game("the picture is bright", since == nil, since and vh.ticks() - since .. " ms so far")
    T.value("the longest black moment, ms", longest .. ", " .. last) T.game("the picture is never black for long", longest > 0 and longest < 12000, longest)
    T.press("Stop it")
    T.game("home again, no cuffs", till(20000, "home", function() return K.far(K.pos(me), home) < 4 and n("TASK::IS_PED_CUFFED", me) ~= true end) == true)
    T.game("and bright", T.till(8000, function() return n("CAM::IS_SCREEN_FADED_OUT") ~= true end) == true)
  end, function() T.ok("both parts are there", running ~= nil and vh.read_file("parts/prison/holding.lua") ~= nil) end)
  -- What the player saw on 2026-12-31: a mugger came while the officer led them away, and the police car stood behind another car for good.
  K.real("for real: no mugger while you are led away, and on past a jam", function(me)
    local n, seen, said = K.n, {}, {}
    stage() T.toggle("City services", true) T.toggle("Street life", true) T.wait(1500)
    T.need("cfg", "=street-life").events = true
    local at = K.spot(6)
    local cop = at and K.person("s_m_x_ca_policeambient_00", at)
    if not cop then return T.skip("led away", "nobody could be placed") end
    K.face(cop, me)
    local id = vh.on("own_arrest_state", function(_, v) if type(v) == "table" and v.state then if not seen[v.state] then said[#said + 1] = v.state end seen[v.state] = true end end)
    local blocks = {}
    T.later(function() vh.off(id) vh.emit("own_arrest_stop", {}) for _, b in ipairs(blocks) do if K.there(b) then vh.delete(b) end end end)
    local function scene() return T.get("ev", "=street-life") end
    T.press("Muggers") T.wait(500)
    if scene() then scene().wished = false T.shot("led-mugger-before") end
    T.value("a mugger was there before", scene() and scene().kind or "none: nobody suitable near you")
    T.emit("own_arrest", {from = "a test", level = 1, fine = 250, talk = false, officer = tostring(cop), lent = true})
    T.game("the arrest begins, the mugger is gone", T.till(8000, function() return #said > 0 and scene() == nil end) == true, table.concat(said, ", "))
    local x = function() return T.get("a", "=ownarrest") end
    local tries, came = 0, 0
    local riding = T.till(150000, function()
      if vh.ticks() > tries + 5000 then tries = vh.ticks() if T.need("startEvent", "=street-life")(false) then came = came + 1 end end
      if scene() then came = came + 1 end
      return seen.over or seen.refused or x() ~= nil and x().state == "riding"
    end) and x() ~= nil and x().state == "riding"
    T.game("no event comes while you are held", came == 0, came .. " came")
    if not T.game("the ride begins", riding == true, table.concat(said, ", ")) then return end
    T.wait(2500)
    local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    if not K.there(car) then return T.game("you sit in the car", false) end
    local p, h = K.pos(car), n("ENTITY::GET_ENTITY_HEADING", car)
    local fx, fy = -math.sin(h), math.cos(h)
    for _, o in ipairs({{7, 0}, {-7, 0}, {1, 3.2}, {1, -3.2}}) do      -- before, behind and on both sides
      local b = K.car("bison3800", {x = p.x + fx * o[1] + fy * o[2], y = p.y + fy * o[1] - fx * o[2], z = p.z + 0.3}, h)
      if b then n("ENTITY::FREEZE_ENTITY_POSITION", b, true) blocks[#blocks + 1] = b end
    end
    T.wait(1500) K.shot(me, "led-jam") T.value("cars around it", #blocks)
    local from, since = K.pos(car), vh.ticks()
    local on = T.till(60000, function() return x() == nil or (x().jumps or 0) > 0 and not x().jumping and K.far(K.pos(car), from) > 40 end) and x() ~= nil
    T.game("it goes on past the jam", on == true, string.format("%.0f m after %d s", K.far(K.pos(car), from), (vh.ticks() - since) // 1000))
    if on then                                     -- the light comes back now: on the road, the right way round
      local h0, up = n("ENTITY::GET_ENTITY_HEADING", car), n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false)
      T.shot("led-light-0") T.wait(600) T.shot("led-light-1") T.wait(900) T.shot("led-light-2") T.wait(1500)
      local turned = math.deg(math.acos(math.max(-1, math.min(1, math.cos(n("ENTITY::GET_ENTITY_HEADING", car) - h0)))))
      T.game("it stands on the road when the light comes back", type(up) == "number" and up < 1.2, string.format("%.2f m", up or -1))
      T.game("and does not turn round", turned < 50, string.format("%.0f degrees in 3 s", turned))
    end
    if on then local q = K.pos(car) T.wait(8000) T.shot("led-after-the-jam") T.game("and drives on", x() == nil or K.far(K.pos(car), q) > 10, string.format("%.0f m in 8 s", K.far(K.pos(car), q))) end
    T.game("still nobody robs you", scene() == nil)
  end, function() T.ok("the two parts are there", running ~= nil and vh.read_file("parts/street-life/main.lua") ~= nil and vh.read_file("parts/city-services/ownarrest.lua") ~= nil) end)
end
