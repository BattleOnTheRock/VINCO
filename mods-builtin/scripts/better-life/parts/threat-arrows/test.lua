-- Test of the Threat arrows (docs/mod-tests.md): people who exist only here fight you from all sides, and each arrow must
-- point to them. The camera stands where the case wants it, by default behind you and looking north.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local W                                                      -- the people and the camera of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return setmetatable({who = who}, BODY) end
local ASK = {
  DOES_ENTITY_EXIST = function(e) return not e.gone end,
  IS_ENTITY_DEAD = function(e) return e.dead or false end,
  IS_ENTITY_ON_SCREEN = function(e) return e.seen or false end,
  IS_PED_IN_COMBAT = function(e, target) return not e.calm and target == ME end,
  GET_ENTITY_COORDS = function(e) return {x = W.at.x + e.x, y = W.at.y + e.y, z = W.at.z} end,
  IS_PED_ARMED = function(e) return e.armed == true end,
  GET_PED_RELATIONSHIP_GROUP_HASH = function(e) return e.friend and 99 or 7 end,
}
local function field(people, more)
  W = {people = people, marks = {}, texts = {}, at = vh.native("ENTITY::GET_ENTITY_COORDS", ME, false), back = 5.0, yaw = 0.0}
  for k, v in pairs(more or {}) do W[k] = v end
  T.fake("CAM::GET_GAMEPLAY_CAM_COORD", function() return {x = W.at.x + math.sin(W.yaw) * W.back, y = W.at.y - math.cos(W.yaw) * W.back, z = W.at.z + 1.0} end)
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0.0, y = 0.0, z = W.yaw} end)          -- radians, growing to the left
  T.fakeVh("native", function(name, ...)
    local e = ...
    if type(e) == "table" and e.who then return ASK[name:match("::(.*)")](e.who, select(2, ...)) end
    return vh.native(name, ...)
  end)
  T.fakeVh("nearby_people", function(radius, most)
    local out = {}
    for _, e in ipairs(W.people) do if math.sqrt(e.x ^ 2 + e.y ^ 2) <= radius and #out < most then out[#out + 1] = as(e) end end
    return out
  end)
  T.fakeVh("units", function() return W.units or "metric" end)
  T.fakeVh("draw_mark", function(x, y, size, angle, colour)
    W.marks[#W.marks + 1] = {x = x, y = y, size = size, angle = angle % 360, strong = colour & 0xFF, red = colour >> 8 == 0xF03A3A, amber = colour >> 8 == 0xFFB23E}
    vh.draw_mark(x, y, size, angle, colour)
  end)
  T.fakeVh("draw_text", function(text, ...) W.texts[#W.texts + 1] = text vh.draw_text(text, ...) end)
  T.later(function() T.set("threats", {}) end)
end
local function arrows()                                      -- what one frame draws
  T.set("nextScan", 0) T.wait(100)
  W.marks, W.texts = {}, {}
  T.till(500, function() return #W.marks > 0 end)
  local seen, one = {}, {}
  for _, m in ipairs(W.marks) do                             -- more than one frame may have gone by
    local key = string.format("%.0f %.3f", m.angle, m.size)
    if not seen[key] then seen[key], one[#one + 1] = true, m end
  end
  return one
end
local function where(m) return m and string.format("at %.2f, %.2f, %.0f degrees", m.x, m.y, m.angle) or "no arrow" end

T.case("each side of you", function()
  for _, side in ipairs({{"to the right", 30, 0, .97, .5, 90}, {"to the left", -30, 0, .03, .5, 270}, {"behind you", 0, -30, .5, .95, 180}, {"behind you on the right", 30, -30, nil, .95, 135}}) do
    field({{name = "enemy", x = side[2] + 0.0, y = side[3] + 0.0}})
    local list = arrows()
    local m = list[1]
    T.ok(side[1], #list == 1 and math.abs(m.angle - side[6]) < 1 and (not side[4] or math.abs(m.x - side[4]) < .01) and math.abs(m.y - side[5]) < .01 and m.red, where(m))
  end
  W.yaw = math.pi / 2                                        -- you look west now: who stands in the south is to the left
  W.people = {{name = "enemy", x = 0.0, y = -30.0}}
  local m = arrows()[1]
  T.ok("the camera turns: the arrow turns with it", m and math.abs(m.angle - 270) < 1, where(m))
end)

T.case("in first person the way you look counts", function()
  field({{name = "enemy", x = 0.0, y = 30.0}}, {back = 0.0, yaw = math.pi / 2})
  local m = arrows()[1]
  T.ok("you look west, somebody in the north is to the right", m and math.abs(m.angle - 90) < 1, where(m))
  W.yaw = math.pi
  m = arrows()[1]
  T.ok("you look south, they are behind you", m and math.abs(m.angle - 180) < 1, where(m))
end)

T.case("who gets an arrow", function()
  local e = {name = "enemy", x = 30.0, y = 0.0}
  field({e})
  T.ok("somebody who fights you out of sight", #arrows() == 1 and tostring(T.says("Fighting you right now")) == "1", T.says("Fighting you right now"))
  e.seen = true
  T.ok("in sight: no arrow, but counted", #arrows() == 0 and tostring(T.says("Fighting you right now")) == "1", T.says("Fighting you right now"))
  e.seen, e.calm = nil, true
  T.ok("who only stands there: nobody", #arrows() == 0 and T.says("Fighting you right now") == "nobody", T.says("Fighting you right now"))
  e.calm, e.dead = nil, true
  T.ok("the dead: nobody", #arrows() == 0 and T.says("Fighting you right now") == "nobody", T.says("Fighting you right now"))
  e.dead, e.gone = nil, true
  T.ok("gone between two looks: no arrow, no error", #arrows() == 0, "no arrow")
end)

T.case("many at once", function()
  field({{name = "a", x = 20.0, y = 0.0}, {name = "b", x = 50.0, y = 1.0}, {name = "c", x = -40.0, y = 0.0}})
  local list = arrows()
  T.ok("one arrow stands for everyone in that direction", #list == 2, #list .. " arrows for three people on two sides")
  local right = list[1].x > .5 and list[1] or list[2]
  local left = right == list[1] and list[2] or list[1]
  T.ok("the nearer, the stronger", right.strong > left.strong and right.size > left.size, string.format("20 m: %d, 40 m: %d of 255", right.strong, left.strong))
  T.shot("two-sides")
  W.people = {}
  for i = 1, 30 do W.people[i] = {name = "p" .. i, x = math.sin(i / 30 * math.pi * 2) * 30, y = math.cos(i / 30 * math.pi * 2) * 30} end
  list = arrows()
  T.ok("a whole crowd: twelve at most", #list <= 12 and #list > 1, #list .. " arrows for 30 people")
end)

T.case("before the first attack: hunters, and the dog", function()
  local e = {name = "hunter one", x = 60.0, y = 0.0, calm = true}
  field({e})
  T.fake("PED::GET_PED_RELATIONSHIP_GROUP_HASH", 99)
  T.fakeVh("model_key", function(p) return p.who and p.who.police and 2 or 1 end) T.fakeVh("model_name", function(key) return key == 2 and "s_m_y_policeofficer" or "a_m_y_aa_casual" end)
  T.fakeVh("story_person", function(p) return p.who ~= nil and p.who.story == true end)
  T.set("hunters", {}) T.set("dogAt", nil)
  local function hunt() T.emit("marked_person", {from = "bounty", who = "hunter one", name = "Bounty hunter", kind = "hunter"}) T.wait(60) end
  hunt() T.ok("off from the start", #arrows() == 0 and T.says("Coming, not fighting yet") == "nobody")
  T.toggle("Bounty hunters as they come", true)
  local m = arrows()[1]
  T.ok("60 m away and calm: an amber arrow to the right", m and m.amber and math.abs(m.angle - 90) < 1 and tostring(T.says("Coming, not fighting yet")) == "1", where(m))
  T.shot("hunters-come")
  e.calm = nil m = arrows()[1] T.ok("they attack: red", m and m.red and T.says("Coming, not fighting yet") == "nobody", where(m))
  e.calm = true T.set("hunters", {}) T.ok("nobody tells of them any more: nothing", #arrows() == 0)
  T.toggle("Bounty hunters as they come", false)
  e.x, e.armed = 20.0, true
  T.toggle("The dog warns you", true)
  T.ok("no dog: no warning", #arrows() == 0)
  T.emit("with", {from = "pet", kind = "pet", n = 1, names = {"Buddy"}}) T.wait(60)
  m = arrows()[1] T.ok("with the dog: somebody with a weapon, 20 m off, before the attack", m and m.amber, where(m)) T.shot("dog-warns")
  e.armed = false T.ok("empty hands: nothing", #arrows() == 0) e.armed = true
  e.police = true T.ok("an officer: nothing", #arrows() == 0) e.police = nil
  e.friend = true T.ok("somebody on your side: nothing", #arrows() == 0) e.friend = nil
  e.story = true T.ok("a person of the story: nothing", #arrows() == 0) e.story = nil
  e.x = 40.0 T.ok("40 m away: too far for a dog", #arrows() == 0) e.x = 20.0
  W.people[2] = {name = "attacker", x = 22.0, y = 0.0} m = arrows() T.ok("who fights already comes first", #m == 1 and m[1].red, #m)
  W.people[2] = nil T.emit("with", {from = "pet", kind = "pet", n = 0, names = {}}) T.wait(60) T.ok("the dog is gone: nothing", #arrows() == 0)
end)

T.case("the sliders", function()
  local e = {name = "enemy", x = 70.0, y = 0.0}
  field({e})
  T.ok("Range 60 m: somebody at 70 m has none", #arrows() == 0, "none")
  T.slide("Range", 100)
  T.ok("Range 100 m: there it is", #arrows() == 1, "one")
  e.x = 30.0
  T.slide("Arrow size", 10)
  local small = arrows()[1].size
  T.slide("Arrow size", 50)
  T.near("Arrow size 50 is five times 10", arrows()[1].size / small, 5, .01)
  T.slide("Distance from the middle", 50)
  local m = arrows()[1]
  T.ok("half the distance from the middle", math.abs(m.x - .735) < .01 and math.abs(m.y - .5) < .01, where(m))
  T.slide("Distance from the middle", 100)
  T.ok("no text without the switch", #W.texts == 0, #W.texts .. " texts")
  T.toggle("Show the distance", true) arrows()
  T.ok("the distance in metres", W.texts[1] == "30 m", tostring(W.texts[1]))
  W.units = "imperial" arrows()
  T.ok("and in yards", W.texts[1] == "33 yd", tostring(W.texts[1]))
end)

T.case("the game's own camera", function()
  local me, cam, rot = vh.native("ENTITY::GET_ENTITY_COORDS", ME, false), vh.native("CAM::GET_GAMEPLAY_CAM_COORD"), vh.native("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local dx, dy = me.x - cam.x, me.y - cam.y
  local off = math.sqrt(dx * dx + dy * dy)
  if off <= 1 then return T.skip("the camera behind you", "you play in first person") end
  T.game("it stands behind you", off < 15, string.format("%.1f m away", off))
  local turn = math.abs((math.atan(-dx, dy) - rot.z + math.pi) % (2 * math.pi) - math.pi)
  T.game("its turn is in radians: the same way as from its place", off < 15 and turn < .5, string.format("%.2f by its place, %.2f by its turn", math.atan(-dx, dy), rot.z))
end)
