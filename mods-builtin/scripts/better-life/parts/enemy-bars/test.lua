-- Test of the Enemy health bars (docs/mod-tests.md): people who exist only here lose health and armour step by step, and the
-- bar over their head must show it. They stand 5 m away, at the place on the screen the case gives them.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local HEAD = vh.joaat("skel_head")
local RED, BLUE, LATE, PALE = 0xE33434F0, 0x3D8BFFF8, 0xFFC9C9A0, 0xDCE6F2F0
local W                                                      -- the people of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return setmetatable({who = who}, BODY) end
local ASK = {
  DOES_ENTITY_EXIST = function(e) return not e.gone end,
  IS_ENTITY_DEAD = function(e) return e.dead or false end,
  IS_ENTITY_ON_SCREEN = function(e) return not e.hidden end,
  IS_PED_IN_COMBAT = function(e, target) return e.fights == true and target == ME end,
  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = function(e, by) return e.hurt == true and by == ME end,
  GET_ENTITY_HEALTH = function(e) return e.health end,
  GET_SCRIPT_TASK_STATUS = function(e, task) return e.up == task and 1 or 7 end,
  GET_ENTITY_MAX_HEALTH = function(e) return e.max end,
  GET_ENTITY_COORDS = function(e) return {x = W.at.x + e.far, y = W.at.y, z = W.at.z} end,
  GET_PED_BONE_COORDS = function(e, bone) if e.headless or bone ~= HEAD then return {x = 0.0, y = 0.0, z = 0.0} end return {x = W.at.x + e.far, y = W.at.y, z = W.at.z + .7} end,
  VI_GET_PED_VITAL_MAX = function(e, slot) return e.vest and slot == 1 and 100.0 or e.vest and slot == 2 and 50.0 or 0.0 end,
  VI_GET_PED_VITAL = function(e, slot) return e.vest and slot == 1 and math.min(100.0, e.vest) or e.vest and slot == 2 and math.max(0.0, e.vest - 100.0) or 0.0 end,
}
local function person(name, more)
  local e = {name = name, far = 5.0, health = 200, max = 200, sx = .5, sy = .3, fights = true}
  for k, v in pairs(more or {}) do e[k] = v end
  W.people[#W.people + 1] = e
  return e
end
local function field()
  W = {people = {}, rects = {}, at = vh.native("ENTITY::GET_ENTITY_COORDS", ME, false)}
  T.fakeVh("native", function(name, ...)
    local e = ...
    if type(e) == "table" and e.who then return ASK[name:match("::(.*)")](e.who, select(2, ...)) end
    return vh.native(name, ...)
  end)
  T.fakeVh("nearby_people", function(radius, most)
    local out = {}
    for _, e in ipairs(W.people) do if e.far <= radius and #out < most then out[#out + 1] = as(e) end end
    return out
  end)
  T.fakeVh("world_to_screen", function(x, _, z)
    for _, e in ipairs(W.people) do if math.abs(W.at.x + e.far - x) < .001 and not e.behind then W.up = z - W.at.z return e.sx, e.sy end end
  end)
  T.fakeVh("draw_rect", function(x, y, w, h, colour)
    vh.draw_rect(x, y, w, h, colour)
    for _, r in ipairs(W.rects) do if r.x == x and r.y == y and r.w == w and r.colour == colour then return end end   -- the same shape of the next frame
    W.rects[#W.rects + 1] = {x = x, y = y, w = w, h = h, colour = colour}
  end)
  T.later(function() T.set("marked", {}) end)
  T.set("marked", {})
end
local function frame() W.rects = {} T.wait(1) end            -- the drawing of one frame
local function look() T.set("nextScan", 0) T.set("nextRead", 0) frame() end
local function find(colour) for _, r in ipairs(W.rects) do if r.colour == colour then return r end end end
local function part(colour, full) local r = find(colour) return r and r.w / (full or .040) or 0 end
local function bars() return tostring(T.says("Bars right now")) end

T.case("the bar empties with the health they lose", function()
  field()
  local e = person("enemy")
  look()
  T.near("unhurt: full", part(RED), 1, .01)
  for _, h in ipairs({150, 100, 50}) do
    e.health = h look()
    T.near(h .. " of 200", part(RED), h / 200, .01)
  end
  T.ok("what was just lost is pale for a moment", part(LATE) > .1, string.format("%.2f of the bar", part(LATE)))
  T.wait(1500) look()
  T.ok("then it is gone", part(LATE) == 0, string.format("%.2f of the bar", part(LATE)))
  T.shot("quarter-left")
  e.health = 15 look()
  T.ok("the game leaves the killed at a few points: empty", find(RED) == nil, "15 of 200")
  local r = W.rects[1]
  T.ok("it hangs over the head, in the middle", r and math.abs(r.x + r.w / 2 - .5) < .001 and math.abs(W.up - .97) < .01, string.format("%.2f m above the place of the person", W.up))
  e.headless = true look()
  T.ok("nobody knows the head: half a metre over the person", math.abs(W.up - .5) < .01, string.format("%.2f m", W.up))
end)

T.case("small animals have little from the start", function()
  field()
  person("dog", {health = 15, max = 20})
  look()
  T.near("15 of 20", part(RED), .75, .01)
end)

T.case("armour lies over it in blue and goes first", function()
  field()
  local e = person("guard", {vest = 150.0})
  look()
  T.ok("full vest: blue over red", math.abs(part(BLUE) - 1) < .01 and math.abs(part(RED) - 1) < .01, string.format("blue %.2f, red %.2f", part(BLUE), part(RED)))
  e.vest = 75.0 look()
  T.ok("half of it shot away: the red shows", math.abs(part(BLUE) - .5) < .01 and math.abs(part(RED) - 1) < .01, string.format("blue %.2f, red %.2f", part(BLUE), part(RED)))
  e.vest = 0.0 e.health = 150 look()
  T.ok("the vest is gone, now it is health", find(BLUE) == nil and math.abs(part(RED) - .75) < .01, string.format("red %.2f", part(RED)))
end)

T.case("over whom", function()
  field()
  local e = person("enemy", {fights = false})
  local function shown() T.set("marked", {}) look() return find(RED) ~= nil end
  for i, want in ipairs({{true, false, false}, {true, true, false}, {true, true, true}}) do
    local name = T.row("Show over").options[i]
    T.choose("Show over", i)
    e.fights, e.hurt = true, nil local a = shown()
    e.fights, e.hurt = false, true local b = shown()
    e.hurt = nil local c = shown()
    T.ok(name, a == want[1] and b == want[2] and c == want[3], string.format("fights you %s, hurt by you %s, a passer-by %s", tostring(a), tostring(b), tostring(c)))
  end
  T.choose("Show over", 2) e.fights = true
  e.far = 60.0
  T.ok("Range 50 m: not at 60", not shown() and bars() == "none", bars())
  T.slide("Range", 70)
  T.ok("Range 70 m: there", shown() and bars() == "1", bars())
  e.far, e.hidden = 5.0, true T.ok("behind a wall of the screen: nothing drawn", not shown(), bars())
  e.hidden, e.behind = nil, true T.ok("behind the camera: nothing drawn", not shown(), bars())
  e.behind = nil T.toggle("Also over unhurt enemies", false)
  T.ok("only after the first hit: nothing yet", not shown(), bars())
  e.health = 180 look()
  T.near("the first hit: there it is", part(RED), .9, .01)
end)

T.case("three kinds side by side: who fights, who gives up, a target with a name", function()
  field()
  local texts = {}
  T.fakeVh("draw_text", function(text, x, y, size, colour, align) vh.draw_text(text, x, y, size, colour, align) texts[text] = {x = x, y = y, colour = colour} end)
  T.fakeVh("translate", function(text) return text end)
  T.set("named", {})
  local a, b, c = person("fighter", {sx = .3}), person("quitter", {sx = .5, far = 6.0}), person("Rosa Delgado", {sx = .7, far = 7.0, fights = false})
  T.emit("marked_person", {from = "bounty", who = "Rosa Delgado", name = "Rosa Delgado", kind = "target"}) T.wait(60) look()
  T.ok("names are off from the start: two bars, no name", bars() == "2" and next(texts) == nil, bars())
  T.toggle("Names of targets and hunters", true)
  b.up, b.fights = 0x61, false look() look()
  local function at(e, colour) for _, q in ipairs(W.rects) do if q.colour == colour and math.abs(q.x + q.w / 2 - e.sx) < .003 then return true end end return false end
  T.ok("who fights: red", at(a, RED)) T.ok("who gives up: pale, not red", at(b, PALE) and not at(b, RED))
  T.ok("the target: a bar although nobody fights, and the name over it", at(c, RED) and texts["Rosa Delgado"] ~= nil and math.abs(texts["Rosa Delgado"].x - .7) < .001 and texts["Rosa Delgado"].y < .3)
  T.ok("the page counts them", bars() == "3" and tostring(T.says("Of them giving up")) == "1", bars() .. ", " .. tostring(T.says("Of them giving up")))
  T.shot("three-kinds")
  b.up = 0x6A look() T.ok("held at gunpoint is giving up as well", at(b, PALE))
  b.up, b.fights = nil, true look() look() T.ok("fights again: red again", at(b, RED) and not at(b, PALE))
  T.need("named")["Rosa Delgado"].at = vh.ticks() - 13000 T.wait(1300) look() texts = {} frame()
  T.ok("nobody tells of the target any more: no bar, no name", not at(c, RED) and texts["Rosa Delgado"] == nil, bars())
end)

T.case("in the game: raised hands are seen", function()
  local who
  for _, p in ipairs(vh.nearby_people(40, 12)) do
    if not who and vh.native("PED::IS_PED_HUMAN", p) and not vh.story_person(p) and not vh.native("PED::GET_VEHICLE_PED_IS_USING", p, false) then who = p end
  end
  if not who then return T.skip("raised hands", "nobody on foot is near") end
  local before = T.need("givesUp")(who)
  vh.hands_up(who, 4000) T.wait(1500)
  T.game("the status says it", before == false and T.need("givesUp")(who) == true, tostring(before) .. ", then " .. tostring(T.need("givesUp")(who)))
  T.shot("hands-up")
  vh.native("TASK::CLEAR_PED_TASKS", who, false, false)
end)

-- L6-30: with no bar on the screen every picture asked the game who you are, and every look around asked of every passer-by whether
-- they are dead before it asked whether they fight. The names of people nobody tells of any more stayed while the names were off.
T.case("what it asks the game while nobody fights", function()
  field()
  local asked, native = {}, T.need("_ENV").vh.native
  T.fakeVh("native", function(name, ...) local k = name:match("::(.*)") asked[k] = (asked[k] or 0) + 1 return native(name, ...) end)
  for i = 1, 8 do person("passer-by " .. i, {fights = false, far = 5.0 + i}) end
  T.choose("Show over", 2)
  T.wait(500) asked = {} T.wait(2000)
  local looks = (asked.IS_PED_IN_COMBAT or 0) / 8
  T.ok("it looks around, some times in two seconds", looks >= 3 and looks <= 7 and bars() == "none", looks .. " looks")
  T.ok("you are looked up with each look, not in every picture", (asked.PLAYER_PED_ID or 0) <= looks + 1, (asked.PLAYER_PED_ID or 0) .. " times in two seconds")
  T.ok("a passer-by: does he fight, was he hurt, and no more", (asked.IS_ENTITY_DEAD or 0) == 0 and asked.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY == asked.IS_PED_IN_COMBAT, (asked.IS_ENTITY_DEAD or 0) .. " times asked whether somebody is dead")
  W.people[1].fights, W.people[2].fights, W.people[2].dead = true, true, true look()
  T.ok("who fights gets a bar, a dead one none", bars() == "1", bars())
  T.set("named", {})
  for i = 1, 30 do T.emit("marked_person", {from = "bounty", who = "gone " .. i, name = "Somebody", kind = "target"}) end T.wait(100)
  for _, w in pairs(T.need("named")) do w.at = vh.ticks() - 13000 end
  T.emit("marked_person", {from = "bounty", who = "here", name = "Somebody", kind = "target"}) T.wait(100)
  local kept = 0 for _ in pairs(T.need("named")) do kept = kept + 1 end
  T.ok("names are off: who is no longer told of is forgotten all the same", kept == 1, kept .. " kept")
end)

T.case("killed, gone and far away", function()
  field()
  local e = person("enemy")
  look() e.dead = true look()
  T.ok("killed: the empty bar stays a moment", #W.rects > 0 and find(RED) == nil, #W.rects .. " shapes")
  T.wait(1100)
  frame()
  T.ok("then it goes", #W.rects == 0 and bars() == "none", bars())
  e.dead = nil look() T.ok("(somebody again)", bars() == "1", bars())
  e.gone = true look() frame()
  T.ok("deleted by the game: gone without an error", #W.rects == 0, #W.rects .. " shapes")
  W.people = {}
  local f = person("runner") look() f.far = 90.0 T.wait(1300) frame()
  T.ok("ran away: gone", #W.rects == 0 and bars() == "none", bars())
end)

T.case("bar width and distance", function()
  field()
  local e = person("enemy")
  for _, w in ipairs({20, 40, 80}) do
    T.slide("Bar width", w) look()
    T.near("width " .. w, find(RED).w, w / 1000, .0005)
  end
  T.slide("Bar width", 40) e.far = 18.0 look()
  T.near("18 m away: half as wide", find(RED).w, .020, .0005)
  e.far = 45.0 look()
  T.near("never smaller than 45 %", find(RED).w, .018, .0005)
end)

T.case("many enemies close together", function()
  field()
  local a, b = person("near the crosshair", {sx = .50, sy = .45, far = 5.0}), person("behind him", {sx = .52, sy = .45, far = 6.0, health = 100})
  person("far off", {sx = .80, sy = .45, far = 7.0})
  look()
  local wide, small = 0, 0
  for _, r in ipairs(W.rects) do if r.colour == RED then if r.w > .01 then wide = wide + 1 else small = small + 1 end end end
  T.ok("whoever would cover a bar gets a small square", wide == 2 and small == 1, wide .. " bars, " .. small .. " squares")
  b.health = 80 look() frame()
  local first = find(RED)
  T.ok("the one you hit comes first", first and math.abs(first.x + .020 - b.sx) < .002, first and string.format("a bar at %.2f", first.x + .020) or "none")
  a.sx = .3 look()
  small = 0
  for _, r in ipairs(W.rects) do if r.colour == RED and r.w < .01 then small = small + 1 end end
  T.ok("with room for all: three bars", small == 0, small .. " squares")
  W.people = {} for i = 1, 20 do person("p" .. i, {far = 5.0 + i / 10, sx = i / 21}) end
  T.set("marked", {}) look()
  T.ok("twelve at most", bars() == "12", bars())
end)

T.case("real people", function()
  -- somebody of our own in front of the camera, standing: those near may sit, lie or be behind you
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", ME, {x = 1.2, y = 5.0, z = 0.0})
  local model, p = vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00")
  if model then p = vh.spawn_ped(model, ahead, 0.0) end
  if p then T.later(function() vh.delete(p) end) T.wait(900) end
  local near = vh.nearby_people(40, 12)
  if #near == 0 then return T.skip("bars over real people", "nobody is near") end
  p = p or near[1]
  local at, head = vh.native("ENTITY::GET_ENTITY_COORDS", p, false), vh.native("PED::GET_PED_BONE_COORDS", p, HEAD, {x = 0.0, y = 0.0, z = 0.0})
  T.game("the game knows where a head is", math.abs(head.x - at.x) < 2 and math.abs(head.y - at.y) < 2 and head.z > at.z - .5 and head.z < at.z + 2.2, string.format("%.2f m above the person's place", head.z - at.z))
  local hp, max = vh.native("ENTITY::GET_ENTITY_HEALTH", p), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
  T.game("and what health they have", hp > 0 and max > 0 and hp <= max, hp .. " of " .. max)
  T.choose("Show over", "Everyone near") T.wait(900)
  T.ok("everyone near has a bar", tonumber(bars()) ~= nil and tonumber(bars()) > 0, bars() .. " bars, " .. #near .. " people")
  T.shot("everyone-near")
  T.look("the bars lie over the heads", "see the picture everyone-near")
end)

-- The part goes off with a bar on the screen (a load does the same, the bundle starts anew): no bar is drawn any more and the game is
-- asked nothing; on again it shows what it showed. This way out had no test until 2026-12-26.
T.case("the part goes off with a bar on the screen", function()
  local function runs() return T.need("running", "@better-life/main.lua")["enemy-bars"] ~= nil end
  local function turn(on) T.need("switchPart", "@better-life/main.lua")("enemy-bars", on) T.till(2000, function() return runs() == on end) T.wait(200) end
  T.later(function() if not runs() then turn(true) end end)
  field() person("fighter") look()
  T.ok("a bar shows", bars() == "1" and #W.rects > 0, bars() .. ", " .. #W.rects .. " shapes")
  local asked, native = 0, T.need("_ENV").vh.native
  T.fakeVh("native", function(...) asked = asked + 1 return native(...) end)
  turn(false)
  asked, W.rects = 0, {}
  T.wait(1000)
  T.ok("off: nothing drawn, nothing asked", asked == 0 and #W.rects == 0, asked .. " asked, " .. #W.rects .. " drawn")
  turn(true)
  field() person("fighter") look()
  T.ok("on again: the bar is back", bars() == "1" and #W.rects > 0, bars() .. ", " .. #W.rects .. " shapes")
end)
