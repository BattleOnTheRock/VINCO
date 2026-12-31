-- Test of the Wanted display (docs/mod-tests.md): it sets the menu's Wanted widget and gives it back, and writes the stars
-- itself where there is no such widget. The menu's row is a stand-in here, so the player's own choice is not touched.
local OFF, WHILE, ALWAYS = 1, 2, 3                           -- the choices of ME > View > Wanted widget
local row, asked, texts
local theirs                                                 -- where the menu's stars stand; nil: nowhere

local function menu(at, missing)                             -- the menu's row stands on `at`; missing: a menu without it
  row, asked, texts, theirs = at, 0, {}, nil
  T.fakeVh("shown", function(v) if theirs and v == "stars" then return true, theirs end return false end)
  T.fakeVh("row_state", function(tab, name)
    if missing or tab ~= "View" or name ~= "Wanted widget" then return nil, "no such row" end
    return true, row
  end)
  T.fakeVh("row", function(tab, name, value) if missing then return nil, "no such row" end asked = asked + 1 row = value return true, value end)
  T.fakeVh("draw_text", function(text, x, y, size, colour, align) if colour >> 8 ~= 0 then texts[#texts + 1] = {text, colour, x, y, align} end vh.draw_text(text, x, y, size, colour, align) end)
end
local function drawn() texts = {} T.wait(200) return texts[1] and texts[1][1], texts[1] and texts[1][2] end

T.case("the menu's widget follows the choice", function()
  menu(OFF)
  T.choose("Show", "Always")
  T.ok("Always", row == ALWAYS, "the row stands on " .. row)
  T.choose("Show", "While wanted")
  T.ok("While wanted", row == WHILE, "the row stands on " .. row)
  asked = 0 T.choose("Show", "While wanted")
  T.ok("already there: the row is left alone", asked == 0, asked .. " times pressed")
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 3) T.set("stars", 3)
  T.ok("the widget shows the stars, the part writes nothing beside it", drawn() == nil, tostring(drawn()))
end)

T.case("switched off, your choice is back", function()
  for at, name in ipairs({"Off", "While wanted", "Always"}) do
    menu(at)
    local before = T.get("before")
    T.later(function() T.set("before", before) vh.store.set("wanted.cfg.before", before) end)
    T.set("before", nil)
    T.choose("Show", at == ALWAYS and "While wanted" or "Always")
    local during = row
    for _, fn in ipairs(T.need("running", "@better-life/main.lua").wanted.stops) do fn() end
    T.ok("it stood on " .. name, during ~= at and row == at, "during: " .. during .. ", afterwards: " .. row)
  end
end)

T.case("a menu without the widget: plain text", function()
  menu(OFF, true)
  T.later(function() T.set("widget", true) end)
  local stars = 0
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.choose("Show", "While wanted") T.wait(600)
  T.ok("While wanted, no star: nothing", drawn() == nil, tostring(drawn()))
  for n = 1, 5 do
    stars = n T.wait(600)
    local text, colour = drawn()
    T.ok(n .. (n == 1 and " star" or " stars"), text == "Wanted  " .. n and colour == 0xFF6B6BFF, tostring(text))
  end
  theirs = {x = .4, y = .03, w = .2, h = .08} T.ok("the menu's own stars are there after all: never two", drawn() == nil, tostring(drawn())) theirs = nil
  stars = 0 T.wait(600)
  T.ok("the stars are gone, the text as well", drawn() == nil, tostring(drawn()))
  T.choose("Show", "Always")
  local text, colour = drawn()
  T.ok("Always: it says you are not wanted", text == "Not wanted" and colour == 0xB8BEC9FF, tostring(text))
end)

local function on_file(warrant, days) T.emit("record", {from = "police-supremacy", open = 0, count = 1, warrant = warrant, probation = days}) T.wait(100) end
T.case("a warrant and probation", function()
  menu(OFF) T.set("files", {})
  T.toggle("On file: also on the screen", false)
  T.ok("nothing on file", T.says("Arrest warrant") == "no" and T.says("Probation") == "no" and T.says("Description known") == "-", T.says("Description known"))
  on_file(true, nil) T.ok("a warrant", T.says("Arrest warrant"):find("yes", 1, true) == 1 and T.says("Probation") == "no")
  T.ok("not on the screen by itself", drawn() == nil, tostring(drawn()))
  T.toggle("On file: also on the screen", true)
  local text, colour = drawn() T.ok("on the screen when you want it", text == "Arrest warrant" and colour == 0xFF6B6BFF, tostring(text)) T.shot("warrant")
  theirs = {x = .42, y = .03, w = .16, h = .08} drawn() local t = texts[1] T.ok("beside the menu's stars, wherever they stand", t and t[3] > .58 and t[3] < .6 and t[4] == .03 and t[5] == 0, t and string.format("%.3f %.3f", t[3], t[4])) T.shot("warrant-beside-the-stars")
  theirs = {x = .8, y = .5, w = .16, h = .08} drawn() t = texts[1] T.ok("on the right side of the screen: to their left", t and t[3] < .8 and t[3] > .78 and t[5] == 2, t and string.format("%.3f %.3f", t[3], t[4])) theirs = nil
  on_file(false, 6) text = drawn() T.ok("six days of probation", T.says("Probation") == "6 days" and text == "Probation: 6 days", tostring(text)) T.shot("probation")
  T.emit("record", {from = "court", warrant = true}) T.wait(100) T.ok("two who keep a record: the worse counts", T.says("Arrest warrant"):find("yes", 1, true) == 1 and T.says("Probation") == "6 days")
  for _, f in pairs(T.need("files")) do f.at = vh.ticks() - 30000 end
  T.ok("nobody tells it any more: gone", T.says("Arrest warrant") == "no" and drawn() == nil, tostring(drawn()))
end)
T.case("the description: clothes and car", function()
  menu(OFF) T.set("files", {}) T.set("poster", nil) T.set("seen", nil)
  local clothes, car = {1, 2, 3, 4}, "buffalo6"
  T.fakeVh("wears", function() return clothes end) T.fakeVh("model_key", function() return 1 end) T.fakeVh("model_name", function() return car end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car and vh.native("PLAYER::PLAYER_PED_ID") or nil end)
  local function says() T.wait(2100) return T.says("Description known") end
  T.toggle("On file: also on the screen", true)
  T.emit("wanted_changed", {level = 1, was = 0}) T.ok("as they saw you", says() == "your clothes and your car", T.says("Description known"))
  T.ok("on the screen", drawn() == "They look for: your clothes and your car", tostring(drawn())) T.shot("description")
  car = nil T.ok("on foot: the clothes", says() == "your clothes", T.says("Description known"))
  clothes = {1, 2, 3, 9} T.ok("another hat is not enough", says() == "your clothes", T.says("Description known"))
  clothes = {1, 2, 8, 9} T.ok("two other pieces: it no longer fits", says() == "it no longer fits", T.says("Description known"))
  T.ok("the screen says so, too", drawn() == "The description no longer fits", tostring(drawn())) T.shot("no-longer-fits")
  car = "buffalo6" T.ok("back in the car", says() == "your car", T.says("Description known"))
  car = "taxi" T.emit("wanted_changed", {level = 2, was = 1}) T.ok("another star: they have seen the new things", says() == "your clothes and your car", T.says("Description known"))
  T.emit("wanted_changed", {level = 0, was = 2}) T.ok("the stars are gone", says() == "-", T.says("Description known"))
  T.emit("description", {from = "bounty", clothes = true, car = false}) T.ok("the poster of Bounty", says() == "your clothes", T.says("Description known"))
  T.need("poster").at = vh.ticks() - 30000 T.ok("the poster came down", says() == "-", T.says("Description known"))
end)

T.case("what Police Supremacy says they know", function()
  menu(OFF) T.set("poster", nil) T.set("seen", nil) T.later(function() T.set("knows", nil) end)
  local function tell(more) local v = {from = "police-supremacy", clothes = true, car = true, fits = {clothes = true, car = false}, shown = true} for k, x in pairs(more or {}) do v[k] = x end T.emit("police_knows", v) T.wait(2100) return T.says("Description known") end
  T.ok("without a star: your clothes still fit", tell() == "your clothes", T.says("Description known"))
  T.ok("nothing fits any more", tell({fits = {}}) == "it no longer fits", T.says("Description known"))
  T.ok("they know nothing", tell({clothes = false, car = false, fits = {}}) == "-", T.says("Description known"))
  T.ok("hidden there: nothing here either", tell({shown = false}) == "-", T.says("Description known"))
end)

T.case("the row of the real menu", function()
  local ok, was = vh.row_state("View", "Wanted widget")
  if not T.ok("the menu has the row", ok, tostring(was)) then return end
  T.choose("Show", "Always") T.wait(300)
  local _, now = vh.row_state("View", "Wanted widget")
  T.game("Always reaches the menu", now == ALWAYS, "the row stands on " .. tostring(now))
  T.shot("not-wanted")
  T.choose("Show", "While wanted") T.wait(300)
  _, now = vh.row_state("View", "Wanted widget")
  T.game("While wanted, too", now == WHILE, "the row stands on " .. tostring(now))
end)

-- L6-25: what you chose here went back to what it was in the save you loaded: it was kept beside the things of the save.
T.case("what you chose here is a setting", function()
  local key, names = "wanted.", {"show", "file"}
  local was, rows = {}, {}
  for _, k in ipairs(names) do was[k] = {vh.store.get(key .. k), vh.store.get(key .. "cfg." .. k)} end
  for _, row in ipairs({"Wanted widget"}) do local ok, v = vh.row_state("View", row) if ok then rows[row] = v end end
  local function again() T.part("wanted", false) T.part("wanted") T.wait(200) end
  T.later(function()
    for _, k in ipairs(names) do vh.store.set(key .. k, was[k][1]) vh.store.set(key .. "cfg." .. k, was[k][2]) end
    again()
    for row, v in pairs(rows) do vh.row("View", row, v) end
  end)
  for _, k in ipairs(names) do vh.store.set(key .. "cfg." .. k, nil) end
  vh.store.set(key .. "show", 2) vh.store.set(key .. "file", true) again()
  T.ok("what 1.0.0 kept is still read", T.row("Show").value == 2 and T.row("On file: also on the screen", "toggle").on == true, tostring(T.row("Show").value))
  T.choose("Show", 1) T.toggle("On file: also on the screen", false)
  T.ok("kept where a load leaves it alone", vh.store.get(key .. "cfg.show") == 1 and vh.store.get(key .. "cfg.file") == false, tostring(vh.store.get(key .. "cfg.show")))
  vh.store.set(key .. "show", 2) vh.store.set(key .. "file", true) again()
  T.ok("and the old place no longer decides", T.row("Show").value == 1 and T.row("On file: also on the screen", "toggle").on == false, tostring(T.row("Show").value))
end)

-- The menu's own widget with the four symbols (face, clothes, car, camera), as Police Supremacy tells it. Only pictures: the menu draws them.
T.case("pictures: what the police know, in the menu's widget", function()
  if T.rehearsal then return end
  local ok, before = vh.row_state("View", "Wanted widget")
  if not ok then return T.skip("the symbols", "no such row") end
  T.later(function() vh.row("View", "Wanted widget", before) end)
  vh.row("View", "Wanted widget", ALWAYS)
  local now = {}
  local beat = vh.every(50, function() for _, k in ipairs({"known_face", "known_clothes", "known_car", "known_camera", "fits_face", "fits_clothes", "fits_car"}) do vh.shown(k, now[k] == true) end end)
  T.later(function() vh.cancel(beat) end)
  for _, s in ipairs({{"nothing-known", {}}, {"face-and-clothes-fit", {known_face = true, known_clothes = true, fits_face = true, fits_clothes = true}},
                      {"clothes-changed-filmed", {known_clothes = true, known_camera = true}}, {"everything", {known_face = true, known_clothes = true, known_car = true, known_camera = true, fits_face = true, fits_car = true}}}) do
    now = s[2]
    T.wait(1200)
    local _, at = vh.shown("known_face", now.known_face == true)
    T.game("the menu shows it: " .. s[1], at ~= nil, type(at) == "table" and string.format("%.3f, %.3f", at.x, at.y) or "nowhere") T.shot("symbols-" .. s[1])
  end
end)
