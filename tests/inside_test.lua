-- inside.lua outside the game: loading a room, standing in it, coming out again, and every way in which that can fail.
--   lua tests/inside_test.lua <a folder with inside.lua>
local file = assert(io.open(arg[1] .. "/inside.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

local function world(o)
  local w = {now = 0, pos = {x = 0, y = 0, z = 20}, held = false, stars = 0, pins = {}, ready = false, puts = 0, foot = true, mission = false, logs = {}}
  for k, v in pairs(o or {}) do w[k] = v end
  local N = {
    ["STREAMING::REQUEST_COLLISION_AT_COORD"] = function() end, ["ENTITY::DOES_ENTITY_EXIST"] = function() return true end,
    ["ENTITY::GET_ENTITY_COORDS"] = function() return {x = w.pos.x, y = w.pos.y, z = w.pos.z} end,
    ["ENTITY::GET_ENTITY_HEADING"] = function() return 1.5 end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(_, p) w.pos = {x = p.x, y = p.y, z = p.z}; w.puts = w.puts + 1; if w.starsOn == w.puts then w.stars = 2 end end,
    ["ENTITY::SET_ENTITY_HEADING"] = function(_, h) w.turned = h end,
    ["ENTITY::FREEZE_ENTITY_POSITION"] = function(_, on) w.held = on; if not on then w.pos.z = w.pos.z - (w.fall or 1) end end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["INTERIOR::GET_INTERIOR_AT_COORDS"] = function() return w.box or 7 end,
    ["INTERIOR::GET_INTERIOR_FROM_ENTITY"] = function() if not w.ready then return 0 end return w.inside and w.inside(w.pos) and 7 or 0 end,
    ["INTERIOR::PIN_INTERIOR_IN_MEMORY"] = function(id) w.pins[id] = true; w.asked = w.now end,
    ["INTERIOR::UNPIN_INTERIOR"] = function(id) w.pins[id] = nil end,
    ["INTERIOR::IS_INTERIOR_READY"] = function() if w.asked and w.now - w.asked >= (w.slow or 1000) then w.ready = true end return w.ready end,
    ["PLAYER::PLAYER_PED_ID"] = function() return 1 end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function(p) assert(p == 1, "the game wants the person here, not a number") return w.stars end,
    ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() w.stars = 0; w.cleared = true end,
    ["PED::IS_PED_ON_FOOT"] = function() return w.foot end,
  }
  local vh = {ticks = function() return w.now end, mission = function() return w.mission end, has = function() return true end, doors_near = function() return w.doors end}
  local I = load(text, "=inside")()(vh, {n = function(name, ...) return assert(N[name], name)(...) end, log = function(s) w.logs[#w.logs + 1] = s end, earned = function() return w.earned end})
  w.on = function(ms) w.now = w.now + ms; return not (w.stopAt and w.now >= w.stopAt) end
  return w, I
end
local function near(a, b) return math.abs(a.x - b.x) < 0.1 and math.abs(a.y - b.y) < 0.1 end
local yes = function() return true end

local w, I = world{inside = yes}
local at, why = I.enter(1, "hospital", w.on)
expect(at and near(at, I.houses.hospital.spots[1]) and at.room == 7, "in the first spot: " .. tostring(why))
expect(not w.held and w.pins[7], "inside: not held, the room is kept")
expect(I.leave(1, {x = 5, y = 6, z = 7, h = 2}, w.on) and near(w.pos, {x = 5, y = 6}) and not w.held and not next(w.pins) and w.turned == 2, "out: at the place, not held, the room is given back")

w, I = world{inside = function(p) return near(p, I.houses.vitus.spots[3]) end}
at = I.enter(1, "vitus", w.on)
expect(at and near(at, I.houses.vitus.spots[3]), "the first two spots do not hold: the third one is taken")

w, I = world{inside = function() return false end}
at, why = I.enter(1, "hospital", w.on)
expect(not at and why == "no floor" and near(w.pos, {x = 0, y = 0}) and math.abs(w.pos.z - 19) < 0.01 and not w.held and not next(w.pins), "nothing holds: back where you were, not held, nothing kept")

w, I = world{inside = yes, fall = 9}
at = I.enter(1, "hospital", w.on)
expect(not at and near(w.pos, {x = 0, y = 0}), "you would fall through the floor: that is no place")

for _, c in ipairs{{"stars", {stars = 1}}, {"mission", {mission = true}}, {"car", {foot = false}}} do
  w, I = world(c[2])
  at, why = I.enter(1, "hospital", w.on)
  expect(not at and why == c[1] and w.puts == 0 and not w.held, "not with " .. c[1] .. ", and nobody was moved")
end
w, I = world{}
w.mission = nil
expect(select(2, I.enter(1, "hospital", w.on)) == "mission", "the game does not say whether a mission runs: not either")
expect(select(2, I.enter(1, "nowhere", w.on)) == "unknown", "a house nobody knows")

w, I = world{inside = yes, starsOn = 1}
at = I.enter(1, "hamlet", w.on)
expect(at and w.stars == 0 and w.cleared, "stars that came with the move are taken back")
w, I = world{inside = yes, starsOn = 1, earned = true}
expect(I.enter(1, "hamlet", w.on) and w.stars == 2, "stars for something the player did stay")
w, I = world{inside = yes, slow = 1e9}
at = I.enter(1, "hospital", w.on)
expect(not at and near(w.pos, {x = 0, y = 0}) and not next(w.pins), "a room that never loads: back again")
w, I = world{inside = yes, stopAt = 700}
at, why = I.enter(1, "hospital", w.on)
expect(not at and why == "stopped" and not w.held and not next(w.pins), "stopped on the way: it says so, nobody is held")

w, I = world{inside = function(p) return p.x > 101 end, doors = {{x = 100, y = 50, z = 3}}}
I.add("shop", {name = "A shop", door = {x = 98, y = 50, z = 3}})
at = I.enter(1, "shop", w.on)
expect(at and near(at, {x = 101.6, y = 50}), "without a measured spot: the side of the door that is inside")
w, I = world{inside = yes, doors = nil}
I.add("shop", {name = "A shop", door = {x = 98, y = 50, z = 3}})
expect(not I.enter(1, "shop", w.on) and near(w.pos, {x = 0, y = 0}), "no doors known there: back again")

w, I = world{inside = yes, ready = true}
local s, far = I.near("hamlet", {x = -2651, y = -3536, z = 14})
expect(s == I.houses.hamlet.spots[1] and far < 1, "the nearest spot")
w.pos = {x = s.x, y = s.y, z = s.z}
expect(I.holds(1, s), "somebody stands in the room")
w.pos.z = s.z - 5
expect(not I.holds(1, s), "they fell through the floor")
print(string.format("inside: %d checks, %d failed", checks, failed))
os.exit(failed == 0 and 0 or 1)
