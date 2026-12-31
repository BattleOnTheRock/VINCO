-- Test of Weapon display and crosshair (docs/mod-tests.md): four rows of the menu follow the part and go back with it.
local ID, BUNDLE = "weapon", "@better-life/main.lua"
local ROWS = {{"Weapon display", "Weapon widget", 3}, {"Crosshair", "Crosshair", 3}, {"Crosshair look", "Crosshair look", 4}, {"Crosshair size", "Crosshair size", 3}}
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function menu(stands)                                  -- the menu's rows answer from here instead of the player's own
  local m = {stands = stands, pressed = {}}
  T.fakeVh("row_state", function(_, row) if m.stands[row] == nil then return nil, "no such row" end return true, m.stands[row] end)
  T.fakeVh("row", function(tab, row, v) m.pressed[#m.pressed + 1] = tab .. " > " .. row .. " = " .. tostring(v) m.stands[row] = v return true, v end)
  local before, was = T.need("before"), {}
  for k, v in pairs(before) do was[k], before[k] = v, nil end
  T.later(function()                                         -- what the player had chosen, also for the part started anew
    local b = T.need("before")
    for k in pairs(b) do b[k] = nil end
    for k, v in pairs(was) do b[k] = v end
  end)
  return m
end

T.case("every choice moves its own row of the menu", function()
  for _, r in ipairs(ROWS) do
    local m = menu({["Weapon widget"] = 0, ["Crosshair"] = 0, ["Crosshair look"] = 0, ["Crosshair size"] = 0})
    for i = 1, r[3] do
      m.pressed = {}
      T.choose(r[1], i)
      T.ok(r[1] .. " " .. i, m.stands[r[2]] == i and #m.pressed == 1 and m.pressed[1] == "View > " .. r[2] .. " = " .. i, table.concat(m.pressed, ", "))
    end
    m.pressed = {}
    T.choose(r[1], r[3])
    T.ok(r[1] .. " chosen twice: pressed once", #m.pressed == 0, table.concat(m.pressed, ", "))
  end
end)

T.case("as it comes: a gun in hand, a crosshair while the game's is hidden", function()
  local gun, cross = T.row("Weapon display"), T.row("Crosshair")
  T.ok("the display", gun.options[gun.value] == "While a gun is in hand", gun.options[gun.value])
  T.ok("the crosshair", cross.options[cross.value] == "While the game's HUD is hidden", cross.options[cross.value])
end)

T.case("a menu without these rows", function()
  local m = menu({})
  for _, r in ipairs(ROWS) do T.choose(r[1], 1) end
  T.ok("nothing is pressed, nothing breaks", #m.pressed == 0 and next(T.need("before")) == nil, #m.pressed .. " presses")
end)

T.case("switched off, the rows go back", function()
  T.later(function() if not runs() then turn(true) end end)
  local m = menu({["Weapon widget"] = 3, ["Crosshair"] = 1, ["Crosshair look"] = 4, ["Crosshair size"] = 3})
  for _, r in ipairs(ROWS) do T.choose(r[1], 2) end
  T.ok("all four stand on the part's choice", m.stands["Weapon widget"] == 2 and m.stands["Crosshair"] == 2 and m.stands["Crosshair look"] == 2 and m.stands["Crosshair size"] == 2, table.concat(m.pressed, ", "))
  turn(false)
  T.ok("and on the player's again", m.stands["Weapon widget"] == 3 and m.stands["Crosshair"] == 1 and m.stands["Crosshair look"] == 4 and m.stands["Crosshair size"] == 3, table.concat(m.pressed, ", "))
end)

T.case("the condition, only with Hardcore", function()
  T.set("wear", nil)
  local texts, armed = {}, true
  local at, x, y
  T.fakeVh("draw_text", function(text, px, py, ...) texts[#texts + 1] = text x, y = px, py vh.draw_text(text, px, py, ...) end)
  T.fakeVh("shown", function(v) if at and v == "ammunition" then return true, at end return false end)
  T.fake("WEAPON::IS_PED_ARMED", function() return armed end)
  local function drawn() for k in pairs(texts) do texts[k] = nil end T.wait(150) return texts[1] end
  T.ok("nobody counts: it says so", T.says("Condition"):find("only with Hardcore", 1, true) == 1 and T.says("Shots since the last cleaning") == "-", T.says("Condition"))
  for _, w in ipairs({{12, 0, "clean"}, {150, 1, "dirty"}, {330, 4, "very dirty: clean it"}}) do
    T.emit("gun_wear", {from = "hardcore", shots = w[1], risk = w[2]}) T.wait(50)
    T.ok(w[1] .. " shots", T.says("Condition") == w[3] and tostring(T.says("Shots since the last cleaning")) == tostring(w[1]), T.says("Condition"))
  end
  T.ok("nothing on the screen by itself", drawn() == nil, tostring(drawn()))
  T.toggle("Say on the screen when it is dirty", true)
  T.ok("with the switch it is said", drawn() == "Your gun: very dirty: clean it", tostring(drawn())) T.shot("dirty")
  at = {x = .89, y = .08, w = .1, h = .05} T.ok("beside the menu's weapon widget", drawn() ~= nil and x < .89 and x > .87 and y > .08 and y < .13, string.format("%.3f %.3f", x, y)) T.shot("dirty-beside-the-widget") at = nil
  armed = false T.ok("not with empty hands", drawn() == nil) armed = true
  T.emit("gun_wear", {from = "hardcore", shots = 0, risk = 0}) T.wait(60) T.ok("cleaned: nothing to say", drawn() == nil and T.says("Condition") == "clean", tostring(drawn()))
  T.need("wear").at = vh.ticks() - 30000 T.ok("Hardcore is off: forgotten", T.says("Condition"):find("only with Hardcore", 1, true) == 1, T.says("Condition"))
end)

T.case("the permit, only with Gun permits", function()
  T.set("law", nil) T.set("wear", nil)
  local texts, hand = {}, 0x5875B5DC
  T.fakeVh("draw_text", function(text, ...) texts[#texts + 1] = text vh.draw_text(text, ...) end)
  T.fakeVh("weapon", function() return hand end) T.fake("WEAPON::IS_PED_ARMED", true)
  local function drawn() for k in pairs(texts) do texts[k] = nil end T.wait(150) return texts[1] end
  local ROW = "Permit for the gun in your hand"
  T.ok("nobody tells: it says so", T.says(ROW) == "only with Gun permits", T.says(ROW))
  T.toggle("Say on the screen when its permit is missing", true)
  for _, s in ipairs({{"free", "in order"}, {"waiting", "not released yet"}, {"locked", "no valid permit"}}) do
    T.emit("gun_law", {mode = "consequences", list = {{key = hand, name = "Klose K17", class = "own", state = s[1]}}}) T.wait(50)
    T.ok(s[1], T.says(ROW) == s[2] and drawn() == (s[1] ~= "free" and "Your gun: " .. s[2] or nil), T.says(ROW) .. ", " .. tostring(drawn()))
  end
  T.shot("no-permit")
  hand = 0x99B507EA T.ok("a knife needs none", T.says(ROW) == "none needed" and drawn() == nil, T.says(ROW))
  T.emit("gun_law", {off = true, list = {}}) T.wait(50) T.ok("Gun permits is off: forgotten", T.says(ROW) == "only with Gun permits", T.says(ROW))
  T.toggle("Say on the screen when its permit is missing", false)
end)

T.case("switched off, the player's own rows are back", function()
  local was, id = {}, {["Weapon widget"] = "show", ["Crosshair"] = "cross", ["Crosshair look"] = "look", ["Crosshair size"] = "size"}
  for row, k in pairs(id) do was[row] = T.need("before")[k] end
  local _, w = vh.row_state("View", "Weapon widget")
  T.game("the menu's weapon display is on", w == 2, "View > Weapon widget stands on " .. tostring(w))
  T.shot("weapon-display")
  T.later(function() if not runs() then turn(true) end end)
  turn(false)
  for row in pairs(id) do
    local good, v = vh.row_state("View", row)
    T.ok("off: " .. row .. " as before", not runs() and good and was[row] ~= nil and v == was[row], tostring(v) .. ", before " .. tostring(was[row]))
  end
  turn(true)
  T.ok("the part is on again", runs() and T.need("before").show == was["Weapon widget"], "remembers " .. tostring(T.need("before").show))
end)

-- L6-25: what you chose here went back to what it was in the save you loaded: it was kept beside the things of the save.
T.case("what you chose here is a setting", function()
  local key, names = "weapon.", {"show", "cross", "look", "size", "papers", "warn"}
  local was, rows = {}, {}
  for _, k in ipairs(names) do was[k] = {vh.store.get(key .. k), vh.store.get(key .. "cfg." .. k)} end
  for _, row in ipairs({"Weapon widget", "Crosshair", "Crosshair look", "Crosshair size"}) do local ok, v = vh.row_state("View", row) if ok then rows[row] = v end end
  local function again() T.part("weapon", false) T.part("weapon") T.wait(200) end
  T.later(function()
    for _, k in ipairs(names) do vh.store.set(key .. k, was[k][1]) vh.store.set(key .. "cfg." .. k, was[k][2]) end
    again()
    for row, v in pairs(rows) do vh.row("View", row, v) end
  end)
  for _, k in ipairs(names) do vh.store.set(key .. "cfg." .. k, nil) end
  vh.store.set(key .. "look", 4) vh.store.set(key .. "papers", true) again()
  T.ok("what 1.0.0 kept is still read", T.row("Crosshair look").value == 4 and T.row("Say on the screen when its permit is missing", "toggle").on == true, tostring(T.row("Crosshair look").value))
  T.choose("Crosshair look", 3) T.toggle("Say on the screen when it is dirty", true)
  T.ok("kept where a load leaves it alone", vh.store.get(key .. "cfg.look") == 3 and vh.store.get(key .. "cfg.warn") == true, tostring(vh.store.get(key .. "cfg.look")))
  vh.store.set(key .. "look", 1) vh.store.set(key .. "warn", false) again()
  T.ok("and the old place no longer decides", T.row("Crosshair look").value == 3 and T.row("Say on the screen when it is dirty", "toggle").on == true, tostring(T.row("Crosshair look").value))
end)
