-- Test of Game HUD automatic (docs/mod-tests.md): when the game's HUD and minimap go, and that they come back.
local ID, BUNDLE = "gamehud", "@better-life/main.lua"
local HUD, MAP = "Hide the game's HUD", "Hide the game's minimap"
local function runs(id) return T.need("running", BUNDLE)[id or ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function menu(hud, map)                                -- the menu's rows answer from here: the player's own HUD stays
  local m = {stands = {[HUD] = hud, [MAP] = map}, pressed = {}}
  T.fakeVh("row_state", function(_, row) if m.gone then return nil, "no such row" end return true, m.stands[row] end)
  T.fakeVh("row", function(_, row, v)
    if m.refuse then return nil, m.refuse end
    m.pressed[#m.pressed + 1] = row .. " = " .. tostring(v) m.stands[row] = v
    return true, v
  end)
  local before, state, why = T.need("before"), T.need("state"), T.keep(T.need("why"))
  for k in pairs(why) do why[k] = nil end
  T.set("before", {}) T.set("state", {hud = false, map = false})
  T.later(function() T.set("before", before) T.set("state", state) end)
  T.keep(T.need("cfg"))
  return m
end
local function parts(list)                                   -- which other parts of Better Life run
  T.fakeVh("better", {running = function(id) return list[id] == true end, level = function() end})
end
local function car(there)                                    -- only asked whether there is one: any entity will do
  T.fake("PED::GET_VEHICLE_PED_IS_USING", there and vh.native("PLAYER::PLAYER_PED_ID") or nil)
end
local function stands(m) T.wait(1300) return tostring(m.stands[HUD]) .. "/" .. tostring(m.stands[MAP]) end
local function is(what, m, want) local now = stands(m) return T.ok(what, now == want, "HUD/minimap hidden: " .. now .. ", wanted " .. want) end

T.case("the game's HUD: kept, with the Status display, always", function()
  local m, on = menu(false, false), {}
  parts(on) car(false)
  T.choose("The game's minimap", 1)
  T.choose("The game's HUD", 1)
  on.status = true
  is("Keep: never touched", m, "false/false")
  T.ok("no row was pressed", #m.pressed == 0 and T.says("HUD now") == "shown", table.concat(m.pressed, ", "))
  T.choose("The game's HUD", 2)
  is("Status display on: hidden", m, "true/false")
  T.ok("the page says so", T.says("HUD now") == "hidden", T.says("HUD now"))
  on.status = nil
  is("Status display off: shown", m, "false/false")
  T.choose("The game's HUD", 3)
  is("Hide it always", m, "true/false")
  T.choose("The game's HUD", 1)
  is("Keep: shown again", m, "false/false")
  T.ok("the page says that too", T.says("HUD now") == "shown", T.says("HUD now"))
end)

T.case("the game's minimap: only while you drive by the arrows", function()
  local m, on = menu(false, false), {}
  parts(on) car(false)
  T.choose("The game's HUD", 1)
  T.choose("The game's minimap", 2)
  for _, s in ipairs({{"on foot, no arrows", false, false, false, false}, {"driving, no arrows", true, false, false, false}, {"driving, arrows, no speedometer", true, true, false, false},
                      {"driving, speedometer, no arrows", true, false, true, false}, {"driving by the arrows", true, true, true, true}, {"out of the car", false, true, true, false}}) do
    car(s[2])
    on["route-arrows"], on.dashboard = s[3], s[4]
    is(s[1], m, "false/" .. tostring(s[5]))
    T.ok(s[1] .. ": the page", T.says("Minimap now") == (s[5] and "hidden" or "shown"), T.says("Minimap now"))
  end
  T.choose("The game's minimap", 3)
  is("Hide it always, on foot too", m, "false/true")
  T.choose("The game's minimap", 1)
  is("Keep: shown again", m, "false/false")
end)

T.case("four situations, and afterwards everything as before", function()
  local m = menu(false, false)
  parts({}) car(false)
  m.stands["Clean recording mode"] = false
  T.choose("The game's HUD", 1) T.choose("The game's minimap", 1)
  local stars, foe = 0, false
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fakeVh("nearby_people", function() return foe and {vh.native("PLAYER::PLAYER_PED_ID")} or {} end) T.fake("PED::IS_PED_IN_COMBAT", true)
  T.choose("On foot", "Hide the minimap") T.choose("In a fight", "Show both") T.choose("At the wheel", "Hide the HUD") T.choose("Taking pictures", "Hide both")
  is("off from the start: nothing happens", m, "false/false") T.ok("the page says so", T.says("Situation now") == "-", T.says("Situation now"))
  T.toggle("A profile for each situation", true)
  is("on foot", m, "false/true") T.ok("named", T.says("Situation now") == "On foot", T.says("Situation now"))
  car(true) is("at the wheel", m, "true/false") T.ok("named", T.says("Situation now") == "At the wheel", T.says("Situation now"))
  foe = true is("a fight, at the wheel too", m, "false/false") T.ok("named", T.says("Situation now") == "In a fight", T.says("Situation now"))
  foe = false is("it goes on for a moment", m, "false/false") T.set("fightAt", -1e9)
  is("then the wheel again", m, "true/false")
  car(false) stars = 2 is("with stars", m, "false/false") stars = 0 T.set("fightAt", -1e9)
  m.stands["Clean recording mode"] = true is("taking pictures", m, "true/true") T.ok("named", T.says("Situation now") == "Taking pictures", T.says("Situation now"))
  m.stands["Clean recording mode"] = false is("the picture is taken", m, "false/true")
  T.choose("On foot", "As set above") T.choose("The game's HUD", 3) is("as set above: the two rows count", m, "true/false")
  T.choose("The game's HUD", 1) T.toggle("A profile for each situation", false)
  is("profiles off: everything as before", m, "false/false")
end)

T.case("the menu's own rows, as a mission begins and ends", function()
  T.keep(T.need("cfg"))
  parts({}) car(false)
  local mission = false
  T.fakeVh("mission", function() return mission end)
  local function rows()
    T.wait(1600)
    local a, hud = vh.row_state("View", HUD)
    local b, map = vh.row_state("View", MAP)
    return a and b and tostring(hud) .. "/" .. tostring(map) or "no such rows"
  end
  T.toggle("A profile for each situation", false) T.toggle("Bring them back in missions", true)
  T.choose("The game's HUD", 3) T.choose("The game's minimap", 3)
  local now = rows() T.game("no mission: both really hidden", now == "true/true", "HUD/minimap hidden: " .. now)
  T.shot("gamehud-away")
  mission = true
  now = rows() T.game("a mission: both really back", now == "false/false", "HUD/minimap hidden: " .. now)
  T.shot("gamehud-back-for-a-mission")
  mission = false
  now = rows() T.game("the mission is over: hidden again", now == "true/true", "HUD/minimap hidden: " .. now)
  T.choose("The game's HUD", 1) T.choose("The game's minimap", 1) T.wait(1300)
end)

T.case("in a mission the game's own displays are back", function()
  local m, mission = menu(false, false), false
  parts({}) car(false)
  m.stands["Clean recording mode"] = false
  T.fakeVh("mission", function() return mission end)
  T.toggle("Bring them back in missions", true)
  T.choose("The game's HUD", 3) T.choose("The game's minimap", 3)
  is("no mission: both hidden", m, "true/true")
  mission = true is("a mission: both back", m, "false/false")
  T.ok("the page tells why", T.says("HUD now") == "shown for the mission" and T.says("Minimap now") == "shown for the mission", T.says("HUD now"))
  mission = nil is("not known, in a mission until now: they stay", m, "false/false")
  mission = false is("no mission: hidden", m, "true/true")
  mission = nil is("not known for a moment: nothing changes", m, "true/true")
  T.fake("DLC::GET_IS_LOADING_SCREEN_ACTIVE", true) T.wait(6000)
  is("not known because it loads: nothing changes either", m, "true/true")
  T.fake("DLC::GET_IS_LOADING_SCREEN_ACTIVE", false) T.wait(1200)
  T.wait(5000) is("not known for five seconds: they are back, nobody loses an objective", m, "false/false")
  T.ok("the page says that it is not known", T.says("HUD now"):find("does not say", 1, true) ~= nil, T.says("HUD now"))
  mission = false is("known again, and none: hidden", m, "true/true")
  mission = true
  T.toggle("Bring them back in missions", false)
  is("switched off: hidden in missions too", m, "true/true")
  T.toggle("Bring them back in missions", true)
  is("and on again", m, "false/false")
  m.stands["Clean recording mode"] = true
  T.choose("Taking pictures", "Hide both") T.toggle("A profile for each situation", true)
  is("taking pictures goes before the mission", m, "true/true")
  T.toggle("A profile for each situation", false)
  mission = false
  T.choose("The game's HUD", 1) T.choose("The game's minimap", 1)
  is("nothing to hide: nothing to bring back", m, "false/false")
end)

T.case("a set of displays that stands in for the game's", function()
  local m = menu(false, false)
  parts({}) car(false)
  T.fakeVh("mission", function() return false end)
  T.choose("The game's HUD", 2) T.choose("The game's minimap", 1)
  vh.emit("gamehud_away", {})
  T.wait(600)
  is("both hidden, always", m, "true/true")
  T.ok("and the page has it", T.need("cfg").hud == 3 and T.need("cfg").map == 3)
end)

T.case("the menu refuses: it says so and tries again", function()
  local m = menu(false, false)
  parts({}) car(false)
  m.refuse = "not on this build"
  T.choose("The game's minimap", 1)
  T.choose("The game's HUD", 3)
  is("nothing hidden", m, "false/false")
  T.ok("the page tells why", T.says("HUD now") == "not changed: not on this build", T.says("HUD now"))
  T.choose("The game's HUD", 1)
  T.ok("Keep: nothing to complain about", T.says("HUD now") == "shown", T.says("HUD now"))
  T.choose("The game's HUD", 3)
  m.refuse = nil
  is("allowed again: hidden a second later", m, "true/false")
  T.choose("The game's HUD", 1)
  is("and shown again", m, "false/false")
  m.gone = true
  T.choose("The game's minimap", 3)
  is("an older menu without the row", m, "false/false")
  T.ok("the page tells that as well", T.says("Minimap now"):find("not changed", 1, true) ~= nil, T.says("Minimap now"))
end)

T.case("switched off, both are back as they were", function()
  T.later(function() if not runs() then turn(true) end end)
  for _, was in ipairs({{false, false}, {true, false}}) do
    local m = menu(was[1], was[2])
    parts({}) car(false)
    T.choose("The game's HUD", 3) T.choose("The game's minimap", 3)
    is("both hidden", m, "true/true")
    turn(false)
    T.ok("off: as before", not runs() and m.stands[HUD] == was[1] and m.stands[MAP] == was[2],
      tostring(m.stands[HUD]) .. "/" .. tostring(m.stands[MAP]) .. ", before " .. tostring(was[1]) .. "/" .. tostring(was[2]))
    turn(true)
    T.ok("the part is on again", runs())
  end
end)

T.case("with the real Status display beside it", function()
  T.choose("The game's HUD", 2)
  T.part("status")
  T.ok("it runs", runs("status"))
  T.wait(1500)
  local good, state = vh.row_state("View", HUD)
  T.game("the game's HUD is hidden, or the page tells why not", good and state == true or T.says("HUD now"):find("not changed", 1, true) ~= nil, tostring(state) .. ", the page says: " .. T.says("HUD now"))
  T.shot("without-the-games-hud")
end)
