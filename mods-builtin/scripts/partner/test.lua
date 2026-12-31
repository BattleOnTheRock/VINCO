-- Test of Partner (docs/mod-tests.md): every order, fighting, riding and driving, the emergency call, self-defence, saved
-- vehicle spots, and who they are.
local FOLLOW, FIGHT, HANDS, ARREST, STILL, WANDER = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_COMBAT_PED", "TASK::TASK_HANDS_UP", "TASK::TASK_ARREST_PED", "TASK::TASK_STAND_STILL", "TASK::TASK_WANDER_STANDARD"
local ENTER, LEAVE, OUT, DRIVE, HALT = "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_LEAVE_VEHICLE", "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "VEHICLE::BRING_VEHICLE_TO_HALT"
local AIM, CUFF, BESIDE = "TASK::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD", "TASK::CUFF_PED", "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY"
local SEAT, WARP, MOVE, MOST, LIFE = "PED::SET_PED_INTO_VEHICLE", "PED::_WARP_PED_OUT_OF_VEHICLE", "ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_MAX_HEALTH", "ENTITY::SET_ENTITY_HEALTH"

-- The stage. People and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case. Where
-- they are, what they sit in and who is dead is the test's word, so nobody has to walk; tasks and teleports are only noted.
local at, sits, seat, dead, let, did, got, near, stars, speed, aim, heading, goal, hurt, shooting, marks, cuffed, story, seen
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.till(400, function() return T.get("nextTick") > 0 end) T.wait(ms or 100) end
local function partner() return T.get("partner") end
local function out(p) sits[id(p)] = nil for s, q in pairs(seat) do if q == p then seat[s] = nil end end end
local function sit(p, car, s) out(p) sits[id(p)], seat[s] = car, p end
local function stage()
  at, sits, seat, dead, let, did, got, near, stars, speed, aim, heading, goal, hurt, shooting, marks = {}, {}, {}, {}, {}, {}, {}, {}, 0, 0, nil, 0, {x = 2000, y = 0, z = 0}, false, false, 0
  cuffed, story, seen = {}, {}, true
  T.set("ringAt", 1e12, "=partner-life") T.later(function() T.set("ringAt", vh.ticks(), "=partner-life") end)      -- nobody calls in the middle of a case
  local home, delete, addFor, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add_for, vh.marker_remove
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(m, where, h)
      local e = real(m, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) did[name] = h end
      return e
    end)
  end
  T.fakeVh("release", function(e) let[id(e)] = true return true end)
  T.fakeVh("give_weapon", function(p, w) did.gun = w return true end)
  T.fakeVh("marker_add_for", function(...) marks = marks + 1 return addFor(...) end)
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("nearby_people", function() return near end)
  T.fakeVh("nearby_vehicles", function() return did.cars or {} end) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return heading end)                      -- radians, as the game answers
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return story[id(e)] == true end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return seen end)
  T.fake("TASK::IS_PED_CUFFED", function(p) return cuffed[id(p)] == true end)
  T.fake(CUFF, function(p) cuffed[id(p)] = true end)
  T.fake("TASK::UNCUFF_PED", function(p) cuffed[id(p)] = nil end)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED", function() return hurt end)
  T.fake("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", function() hurt = false end)
  T.fake("PED::IS_PED_SHOOTING", function() return shooting end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::GET_CURRENT_TARGET_FOR_PED", function() return aim end)
  T.fake("PED::IS_PED_IN_COMBAT", function(p) return p ~= nil and p == near.foe end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, s) return seat[s] == nil end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(_, s) return seat[s] end)
  T.fake("MAP::_GET_WAYPOINT_COORDS", function() return goal end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() stars = 0 end)
  T.fake(MOVE, function(e, v) did[MOVE] = v at[id(e)] = v end)
  T.fake(SEAT, function(p, car, s) did[SEAT] = {p, car, s} sit(p, car, s) end)
  T.fake(LEAVE, out) T.fake(OUT, out) T.fake(WARP, out)
  for _, t in ipairs({FOLLOW, FIGHT, HANDS, ARREST, STILL, WANDER, ENTER, DRIVE, HALT, AIM}) do T.fake(t, function(...) did[t] = {...} end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function()                                          -- the mod as it was: alone, nobody to fight, no police on the way
    T.need("arrest").stop()
    if partner() then T.press("Call / dismiss partner") end
    for _, k in ipairs({"foe", "target", "suspect", "driving", "held", "taken"}) do T.set(k, nil) end
    for _, k in ipairs({"targetUntil", "defendUntil", "shotUntil", "officersTill"}) do T.set(k, 0) end
    T.set("officers", {}) T.set("spots", {}) T.need("saveSpots")()
  end)
end
local function called() stage() T.press("Call / dismiss partner") T.wait(100) return partner() end
local function person(x, y) return vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0) end
local function car(x) return vh.spawn_vehicle(vh.find_model("sultan"), {x = x or 0, y = 0, z = 5}, 0) end
local function look(p) aim = p T.wait(100) aim = nil end      -- you aim at somebody for a moment
local function says(text) return T.says("With you"):find(text, 1, true) ~= nil end

T.case("called and sent home", function()
  stage()
  T.ok("nobody at first", T.says("With you") == "Nobody" and T.says("Health") == "-", T.says("With you"))
  T.mark() T.press("Call / dismiss partner") T.wait(100)
  local p = partner()
  T.ok("called: there, and following", p ~= nil and says("following") and T.sent("partner_called") == 1 and marks == 1 and T.called(FOLLOW) >= 1, T.notices())
  T.mark() T.key("Call / dismiss partner")
  T.ok("the same key sends them home", partner() == nil and T.told("dismissed") and marks == 0 and T.called(WANDER) == 1 and let[id(p)], T.effects())
  for _, b in ipairs({"Follow me", "Wait here", "Attack my target", "Hold my target at gunpoint", "Drive me to my waypoint", "Patch them up"}) do
    T.mark() T.press(b) T.ok(b .. " without a partner", T.told("nobody with you"), T.notices())
  end
  T.fakeVh("spawn_ped", function() end) T.mark() T.press("Call / dismiss partner")
  T.ok("nobody can be spawned: it says which switch", partner() == nil and T.told("experimental spawning"), T.notices())
end)

T.case("follow and wait", function()
  local p = called()
  for _, m in ipairs({1, 1.5, 6}) do
    T.slide("Keeps this far behind me", m) tick()
    local o = did[FOLLOW][3]
    T.ok(m .. " m behind you", math.abs(math.sqrt(o.x ^ 2 + o.y ^ 2) - m) < m * .03 and o.y < 0, string.format("%.2f m", math.sqrt(o.x ^ 2 + o.y ^ 2)))
  end
  for _, h in ipairs({{0, 0, -3, "north"}, {math.pi / 2, 3, 0, "west"}, {math.pi, 0, 3, "south"}}) do
    heading = h[1] put(p, 95, 0) tick()
    local v = at[id(p)]
    T.ok("left behind: 3 m behind your back, looking " .. h[4], math.abs(v.x - h[2]) < .1 and math.abs(v.y - h[3]) < .1, string.format("%.1f, %.1f", v.x, v.y))
  end
  T.mark() T.key("Wait here") T.ok("they wait", says("waiting") and T.called(STILL) == 1 and T.told("waiting"), T.says("With you"))
  put(p, 200, 0) T.mark() tick() T.ok("and stay where they are", T.called(MOVE) == 0 and T.called(FOLLOW) == 0, T.effects())
  T.key("Follow me") T.ok("they follow again", says("following"), T.says("With you"))
end)

T.case("gun, health and look", function()
  stage()
  for i, g in ipairs({"Pistol", "Revolver", "Submachine gun", "Assault rifle", "None"}) do
    T.choose("Gun", g) did.gun = nil T.press("Call / dismiss partner")
    T.ok("they bring: " .. g, (did.gun ~= nil) == (g ~= "None") and (g == "None" or did.gun == T.need("GUNS")[i][2]), tostring(did.gun))
    T.press("Call / dismiss partner")
  end
  T.press("Call / dismiss partner") did.gun = nil T.choose("Gun", "Revolver")
  T.ok("another gun at once", did.gun == T.need("GUNS")[2][2], tostring(did.gun))
  T.mark() T.choose("Health", 3) T.ok("health counts from the next call", T.called(MOST) == 0, T.effects())
  T.press("Call / dismiss partner")
  for i, h in ipairs({200, 450, 750}) do
    T.choose("Health", i) T.mark() T.press("Call / dismiss partner")
    T.ok(h .. " points of health", T.called(MOST) == 1 and T.last(MOST) == h and T.last(LIFE, 2) == h, tostring(T.last(MOST)))
    if i < 3 then T.press("Call / dismiss partner") end
  end
  T.game("the game takes 750", vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", partner(), false) == 750, tostring(vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", partner(), false)))
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 800) T.fake("ENTITY::GET_ENTITY_HEALTH", 200)
  T.ok("the panel: 25 %", T.says("Health") == "25 %", T.says("Health"))
  T.mark() T.press("Patch them up") T.ok("patched up", T.last(LIFE, 2) == 800 and T.told("patched up"), T.effects())
  T.press("Call / dismiss partner")
  local find = vh.find_model
  T.fakeVh("find_model", function(m) did.model = m return find(m) end)
  for i, l in ipairs(T.need("LOOKS")) do
    if l[2] then
      T.choose("Look (from the next call)", i) T.press("Call / dismiss partner")
      T.ok("look: " .. l[1], partner() ~= nil and did.model == l[2], did.model) T.press("Call / dismiss partner")
    end
  end
  T.set("lookKey", nil) T.mark() T.choose("Look (from the next call)", 6)
  T.ok("the look of nobody", T.told("aim at a person first"), T.notices())
  look(person(9, 0)) T.mark() T.choose("Look (from the next call)", 6)
  T.ok("the person you aimed at", T.told("looks like the person you aimed at") and T.get("lookKey") ~= nil, T.notices())
  T.press("Call / dismiss partner") T.ok("comes with the next call", partner() ~= nil, T.says("With you"))
end)

T.case("your target: attack", function()
  local p = called()
  T.toggle("Fights whoever fights me", false)
  T.mark() T.press("Attack my target") T.ok("nobody aimed at", T.told("aim at a person first") and T.called(FIGHT) == 0 and T.says("Your target") == "none", T.notices())
  local t = person(10, 0) look(t)
  T.ok("remembered for 30 seconds", T.says("Your target"):find("^for 2[89] s$") ~= nil, T.says("Your target"))
  T.key("Attack my target")
  T.ok("they attack", T.called(FIGHT) == 1 and did[FIGHT][1] == p and did[FIGHT][2] == t and says("fighting for you"), T.says("With you"))
  T.mark() tick() T.ok("and are not called away", T.called(FOLLOW) == 0, T.effects())
  dead[id(t)] = true tick() T.ok("done: they come back to you", says("following") and T.called(FOLLOW) >= 1, T.says("With you"))
  dead = {} T.press("Wait here") T.press("Attack my target") dead[id(t)] = true T.mark() tick()
  T.ok("waiting before: they wait there", says("waiting") and T.called(STILL) == 1, T.says("With you"))
  dead = {} T.set("targetUntil", vh.ticks() - 1) T.mark() T.press("Attack my target")
  T.ok("after 30 seconds nobody", T.told("aim at a person first"), T.notices())
end)

T.case("your target: at gunpoint", function()
  local p = called()
  T.mark() T.press("Hold my target at gunpoint") T.ok("nobody aimed at", T.told("aim at a person first"), T.notices())
  local t = person(10, 0) look(t) T.mark() T.key("Hold my target at gunpoint")
  T.ok("hands up", T.called(HANDS) == 1 and did[HANDS][1] == t and did[HANDS][3] == p and T.told("at gunpoint") and says("holding somebody"), T.effects())
  tick()
  local a = did[AIM]
  if T.ok("your partner keeps the gun on them", a ~= nil and a[1] == p, T.effects()) then
    T.near("at the person", a[3].x, 10, .1)
    T.ok("with one small step to the side", math.abs(a[2].y - at[id(p)].y) < 1 and math.abs(a[2].x - at[id(p)].x) < 1, string.format("%.1f, %.1f", a[2].x, a[2].y))
  end
  T.need("held").till = vh.ticks() T.mark() tick()
  T.ok("15 seconds later it ends, and they follow as before", T.get("held") == nil and T.called(STILL) == 0 and T.called(FOLLOW) >= 1 and T.called(AIM) == 0 and says("following"), T.says("With you"))
  local function again() put(t, 10, 0) dead = {} look(t) T.press("Hold my target at gunpoint") return T.get("held") ~= nil end
  T.press("Wait here") again() again() T.need("held").till = vh.ticks() T.mark() tick()
  T.ok("told to wait before: they wait", T.get("held") == nil and T.called(STILL) == 1 and says("waiting"), T.says("With you"))
  T.press("Follow me") again() T.press("Attack my target") dead[id(t)] = true tick() T.ok("out of the hold into a fight: they follow after it", says("following"), T.says("With you"))
  T.ok("again", again()) T.press("Follow me") T.mark() tick()
  T.ok("another order ends it", T.get("held") == nil and T.called(AIM) == 0 and says("following"), T.says("With you"))
  again() dead[id(t)] = true tick() T.ok("they die: it ends", T.get("held") == nil and T.told("they are down"), T.notices())
  again() put(t, 80, 0) tick() T.ok("they are gone: it ends", T.get("held") == nil and T.told("they got away"), T.notices())
  again() T.choose("Gun", "None") T.mark() tick() T.ok("without a gun nobody aims", T.called(AIM) == 0, T.effects()) T.choose("Gun", 1)
  again() T.press("Emergency call on my target") T.wait(100)
  T.need("held").till = vh.ticks() T.mark() tick()
  T.ok("the police are called: held until they are there", T.get("held") ~= nil and T.called(HANDS) >= 1, T.effects())
  T.emit("suspect_state", {who = tostring(t), state = "coming"}) T.wait(100)
  T.emit("suspect_state", {who = tostring(t), state = "here"}) T.wait(100) tick()
  T.ok("they have them: it ends", T.get("held") == nil and T.told("the police have them"), T.notices())
end)

T.case("they defend you", function()
  local p = called()
  local foe = person(20, 0) near = {foe} T.mark() tick()
  T.ok("a peaceful person is left alone", T.called(FIGHT) == 0, T.says("With you"))
  near.foe = foe T.mark() tick()
  T.ok("who fights you is attacked", T.called(FIGHT) == 1 and did[FIGHT][2] == foe and says("fighting for you"), T.says("With you"))
  near.foe, dead[id(foe)] = nil, true T.mark() tick()
  T.ok("they are down: back to you", says("following") and T.called(FOLLOW) >= 1, T.says("With you"))
  near.foe, dead = foe, {} T.toggle("Fights whoever fights me", false) T.mark() tick()
  T.ok("switched off: they stay out of it", T.called(FIGHT) == 0 and says("following"), T.says("With you"))
  T.toggle("Fights whoever fights me", true) dead[id(p)] = true T.mark() tick()
  T.ok("your partner dies", partner() == nil and marks == 0 and T.told("is down") and T.says("With you") == "Nobody", T.notices())
end)

T.case("in and out of your car", function()
  local p = called()
  local c = car() sit(me(), c, -1) put(p, 3, 0) T.mark() tick()
  T.ok("you get in, they get in", T.called(ENTER) == 1 and did[ENTER][2] == c, T.effects())
  put(p, 70, 0) T.mark() tick() T.ok("you drove off without them: they sit beside you", T.called(SEAT) == 1 and seat[0] == p, T.effects())
  T.mark() tick() T.ok("then nothing more", T.called(ENTER) + T.called(SEAT) + T.called(OUT) == 0, T.effects())
  out(me()) T.mark() tick() T.ok("you get out, they get out", T.called(OUT) == 1 and not sits[id(p)], T.effects())
  sit(p, c, 0) T.mark() T.press("Call / dismiss partner") T.ok("sent home from the car: they get out", T.called(LEAVE) == 1, T.effects())
end)

T.case("where nobody can come along", function()
  local p = called() T.emit("apart", {from = "hospital", on = true, why = "hospital"}) T.wait(60)
  local c = car() sit(me(), c, -1) put(p, 3, 0) T.mark() tick()
  T.ok("they do not sit down beside the medic", T.called(ENTER) + T.called(SEAT) == 0, T.effects())
  T.emit("apart", {from = "hospital", on = false}) T.wait(60) T.mark() tick() T.ok("out again: they come along", T.called(ENTER) + T.called(SEAT) == 1, T.effects())
end)

T.case("they drive you", function()
  local p = called()
  local c = car()
  local function no(what, text) T.mark() T.press("Drive me to my waypoint") T.wait(500) T.ok("not " .. what, T.told(text) and T.called(DRIVE) == 0 and not says("driving"), T.notices()) end
  no("on foot", "get into a car first")
  sit(me(), c, -1) goal = {x = 0, y = 0, z = 0} no("without a waypoint", "set a waypoint")
  goal = {x = 2000, y = 0, z = 0} speed = 10 no("in a moving car", "stop the car first") speed = 0
  sit(person(0, 0), c, 0) no("with the seat beside you taken", "is taken") seat[0] = nil
  local function go() out(me()) sit(me(), c, -1) put(me(), 0, 0) T.mark() T.press("Drive me to my waypoint") T.till(5000, function() return T.called(DRIVE) > 0 end) T.wait(100) end
  for _, v in ipairs({30, 70, 160}) do
    T.slide("Speed when they drive", v) go()
    T.near("they drive at " .. v .. " kph", did[DRIVE][4] * 3.6, v, .1)
  end
  T.ok("they at the wheel, you beside them", seat[-1] == p and seat[0] == me() and did[DRIVE][3].x == 2000 and says("driving") and T.told("drives you to your waypoint"), T.says("With you"))
  tick() T.ok("on the way", says("driving"), T.says("With you"))
  put(me(), 1980, 0) T.mark() tick()
  T.ok("25 m before the goal they stop", T.called(HALT) == 1 and T.told("here we are") and not says("driving"), T.notices())
  go() out(me()) tick() T.ok("you get out: that ends it", not says("driving"), T.says("With you"))
  go() T.press("Follow me") T.ok("Follow me ends it", says("following"), T.says("With you"))
  go() T.press("Wait here") T.ok("Wait here ends it", says("waiting"), T.says("With you"))
  local t = person(10, 0) go() look(t) T.press("Attack my target")
  T.ok("Attack ends it", says("fighting for you"), T.says("With you"))
  dead[id(t)] = true tick() dead = {}
  go() look(t) T.press("Hold my target at gunpoint") T.ok("so does holding somebody", says("holding somebody") and not says("driving"), T.says("With you"))
  go() T.press("Call / dismiss partner") T.press("Call / dismiss partner") T.mark() tick()
  T.ok("sent home and called again: they get in as a passenger", says("following") and T.called(ENTER) == 1, T.says("With you"))
end)

T.case("you must not drive any more", function()
  local p, said = called(), nil local c = car() T.later(function() T.set("wheel", nil) end)
  local function ask() T.mark() T.emit("drive_me", {from = "test", why = "drunk"}) T.wait(60) local count, v = T.sent("drive_me_state") return count, v or {} end
  local function driven() T.till(4000, function() return T.called(DRIVE) > 0 end) T.wait(60) return T.called(DRIVE) end
  sit(me(), c, -1) local count, v = ask() T.ok("they offer to drive, the answer waits for you", count == 0 and T.panel() and T.panel().kind == "call" and T.panel().text:find("Give me the keys", 1, true) ~= nil, T.notices())
  T.answer("no") T.wait(60) count, v = T.sent("drive_me_state") T.ok("no: nobody drives", count == 1 and v.ok == false and v.why == "no" and T.need("wheel") == nil, tostring(v.why))
  ask() T.answer("yes") T.wait(60) count, v = T.sent("drive_me_state") T.ok("yes: to the waypoint", v.ok == true and driven() == 1 and did[DRIVE][3].x == 2000 and seat[-1] == p, T.notices())
  count, v = ask() T.ok("at the wheel already", v.ok == true and T.panel() == nil, tostring(v.why)) T.press("Follow me")
  goal = {x = 0, y = 0, z = 0} T.emit("places", {from = "Homes", list = {{name = "Flat", x = 700, y = 0, z = 3}, {name = "For sale: hut", x = 50, y = 0, z = 3}}}) T.wait(60) out(me()) out(p)
  ask() T.answer("yes") tick() T.ok("on foot they wait until you sit in it", T.called(DRIVE) == 0 and T.need("wheel") ~= nil, "") sit(me(), c, 0) T.set("nextTick", 0) T.ok("without a waypoint: home", driven() == 1 and did[DRIVE][3].x == 700 and T.told("drives you home"), T.notices()) T.press("Follow me")
  T.emit("places", {from = "Homes", list = {}}) T.wait(60) ask() T.ok("no home either: they say so", T.panel().text:find("Set a point on the map", 1, true) ~= nil, T.panel().text) T.answer("yes") tick() T.ok("and ask again", T.called(DRIVE) == 0 and T.told("where to?"), T.notices()) goal = {x = 900, y = 0, z = 0} T.set("nextTick", 0) T.ok("a point on the map, and off they go", driven() == 1 and did[DRIVE][3].x == 900, "") T.press("Follow me")
  T.mark() T.emit("drive_me", {from = "test", why = "drunk", agreed = true}) T.wait(60) count, v = T.sent("drive_me_state")
  T.ok("you chose it where the police asked: no second question", count == 1 and v.ok == true and T.panel() == nil and driven() == 1, T.panel() and T.panel().text) T.press("Follow me")
  T.need("cfg").wheel = false count, v = ask() T.ok("switched off", v.ok == false and v.why == "off", tostring(v.why)) T.need("cfg").wheel = true put(p, 200, 0) count, v = ask() T.ok("too far away", v.ok == false and v.why == "nobody with you", tostring(v.why)) put(p, 1, 0)
  T.press("Call / dismiss partner") count, v = ask() T.ok("nobody with you: said at once", count == 1 and v.ok == false and v.why == "nobody with you", tostring(v.why))
end)

T.case("the emergency call", function()
  stage()
  T.mark() T.press("Emergency call on my target") T.ok("nobody aimed at", T.told("aim at a person first"), T.notices())
  local t = person(10, 0) look(t) T.mark() T.key("Emergency call on my target")
  T.ok("a patrol is on its way", T.told("a patrol is on its way") and math.abs(T.need("policeAt") - vh.ticks() - 8000) < 300, T.notices())
  local n, v = T.sent("suspect_ready")
  T.ok("the patrol car is asked first, for somebody nobody holds", n == 1 and v.who == tostring(t) and v.loose == true and v.mine == false, vh.json.encode(v or {}))
  T.mark() T.press("Emergency call on my target") T.ok("one patrol at a time", T.told("already on their way"), T.notices())
  tick() T.ok("not there yet", #got == 1, #got - 1 .. " officers")
  T.wait(2200) T.ok("no answer: the two officers on foot", T.need("walkers") == true and T.says("Last arrest"):find("City services is off", 1, true) ~= nil, T.says("Last arrest"))
  T.set("policeAt", vh.ticks()) T.mark() tick()
  T.ok("after 8 seconds two officers arrest them", #got == 3 and T.called(ARREST) == 2 and did[ARREST][2] == t, #got - 1 .. " officers")
  T.set("officersTill", vh.ticks() - 1) T.mark() tick()
  T.ok("later they walk off", T.called(WANDER) == 2 and let[id(got[2])] and let[id(got[3])] and #T.need("officers") == 0, T.effects())
  look(t) T.press("Emergency call on my target") dead[id(t)] = true T.wait(1000) T.set("policeAt", vh.ticks()) tick()
  T.ok("the target died meanwhile: nobody comes", #got == 3 and T.get("suspect") == nil, #got - 1 .. " officers")
  story[id(t)] = true dead = {} look(t) T.mark() T.press("Emergency call on my target")
  T.ok("nobody of a mission", T.told("not this person") and T.sent("suspect_ready") == 0 and T.get("suspect") == nil, T.notices())
end)

T.case("the officers lead them off", function()
  stage()
  local t = person(10, 0) look(t) T.press("Emergency call on my target") T.wait(2200) T.set("policeAt", vh.ticks()) tick()
  if not T.ok("two officers", #got == 3, #got - 1 .. " officers") then return end
  put(got[2], 11, 0) T.mark() tick()
  T.ok("with them: the cuffs", cuffed[id(t)] == true, T.effects()) T.wait(900)
  T.ok("and off on foot, beside the officer", did[BESIDE] ~= nil and did[BESIDE][1] == t and did[BESIDE][2] == got[2] and T.says("Last arrest"):find("led away on foot", 1, true) ~= nil, T.says("Last arrest"))
  put(t, 60, 0) T.wait(600) T.ok("60 m away and in sight: still together", T.need("arrest").has(t))
  seen = false T.wait(900)
  T.ok("out of sight: free again, and the officers go", not T.need("arrest").has(t) and not cuffed[id(t)] and let[id(got[2])] and let[id(got[3])] and not let[id(t)], T.effects())
end)

T.case("the patrol car takes them", function()
  stage()
  local t = person(10, 0)
  local function call() dead, cuffed, let, seen = {}, {}, {}, true put(t, 10, 0) look(t) T.mark() T.press("Emergency call on my target") T.wait(100) end
  local function answer(state, text) T.emit("suspect_state", {who = tostring(t), state = state, text = text}) T.wait(100) end
  call() answer("coming") T.wait(2200) T.set("policeAt", 0) tick()
  T.ok("it comes: no officers on foot", #got == 1 and T.says("Last arrest") == "the patrol car is coming", T.says("Last arrest"))
  T.ok("and nobody holds them so far", T.called(HANDS) == 0, T.effects())
  answer("near") T.wait(600) T.ok("the officer gets out: hands up", T.called(HANDS) == 1 and did[HANDS][1] == t, T.effects())
  answer("here") T.mark() T.wait(600) tick() T.ok("he has them: no more tasks from here", T.called(HANDS) + T.called(STILL) == 0, T.effects())
  answer("taken") tick()
  T.ok("taken away", T.says("Last arrest") == "taken away in a patrol car" and T.get("suspect") == nil and #got == 1 and T.sent("suspect_drop") == 0, T.says("Last arrest"))
  call() answer("coming") answer("refused", "no road near you") T.set("policeAt", 0) tick()
  T.ok("it cannot come: the officers on foot", #got == 3 and T.says("Last arrest"):find("no road near you", 1, true) ~= nil, T.says("Last arrest"))
  T.set("officersTill", 0) tick()
  call() answer("coming") put(t, 300, 0) T.wait(600) tick()
  T.ok("they run: the car is called off", T.sent("suspect_drop") == 1 and T.get("suspect") == nil and #got == 3, T.says("Last arrest"))
  call() answer("coming") T.emit("player_spawned", {}) T.wait(100) tick()
  T.ok("a load in between: over", T.sent("suspect_drop") == 1 and T.get("suspect") == nil and not T.need("arrest").has(t), T.says("Last arrest"))
end)

T.case("self-defence", function()
  stage()
  local function attacked(n) T.set("defendUntil", 0) hurt = true T.wait(100) stars = n T.mark() T.wait(100) end
  for _, n in ipairs({1, 2}) do attacked(n) T.ok("hurt first: " .. n .. " star(s) cleared", stars == 0 and T.told("self-defence accepted"), T.notices()) end
  attacked(3) T.ok("three stars stay", stars == 3, stars .. " stars") stars = 0
  T.near("for 20 seconds", (T.need("defendUntil") - vh.ticks()) / 1000, 20, 1)
  T.set("defendUntil", vh.ticks() - 1) stars = 1 T.wait(100) T.ok("not later", stars == 1, stars .. " star") stars = 0
  T.set("defendUntil", 0) shooting = true T.wait(100) shooting = false attacked(1)
  T.ok("you shot first: they stay", stars == 1, stars .. " star") stars = 0
  T.set("shotUntil", vh.ticks() - 1) attacked(1) T.ok("20 seconds after your shot it counts again", stars == 0, stars .. " stars")
  T.set("defendUntil", 0) stars = 1 hurt = true T.wait(100) T.ok("wanted already: they stay", stars == 1, stars .. " star") stars = 0
  T.toggle("Self-defence", false) attacked(1) T.ok("switched off: they stay", stars == 1, stars .. " star")
end)
T.case("self-defence has an end", function()
  stage()
  local defence, cop, struck = T.need("defence"), person(3, 3), nil
  T.later(function() defence.mission, defence.was, defence.pardoned = false, false, false end)
  put(cop, 3, 3) got[#got + 1] = cop
  T.fakeVh("mission", function() return did.mission == true end)
  T.set("isPolice", function(p) return p == cop end) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(p) return p == struck end)
  local function hit() T.set("defendUntil", 0) T.set("shotUntil", 0) hurt = true T.wait(100) return T.need("defendUntil") end
  local till = hit() T.wait(1000) hurt = true T.wait(100) T.ok("a second hit does not make it longer", till > 0 and T.need("defendUntil") == till, T.need("defendUntil") - till)
  stars = 1 T.wait(100) T.ok("the first star is gone", stars == 0) T.wait(100)
  shooting = true T.wait(100) shooting = false stars = 1 hurt = true T.wait(100) T.ok("you shoot after the pardon: over", stars == 1 and T.need("defendUntil") == 0, stars .. " star") stars = 0
  hurt = true T.wait(100) stars = 1 T.wait(100) T.ok("and the next hit does not start it again", stars == 1, stars .. " star") stars = 0
  hit() shooting = true T.wait(100) shooting = false stars = 2 T.wait(100) T.ok("shooting back before the pardon is still defence", stars == 0, stars .. " stars")
  near = {cop} hit() stars = 1 T.wait(100) T.ok("an officer near you, not hurt: cleared", stars == 0, stars .. " star")
  struck = cop hit() stars = 1 T.wait(100) T.ok("you have hurt the officer: they stay", stars == 1 and T.need("defendUntil") == 0, stars .. " star") stars, struck, near = 0, nil, {}
  did.mission = true tick() hit() stars = 1 T.wait(100) T.ok("in a mission nothing happens", stars == 1 and hurt == true, stars .. " star") stars = 0
  did.mission = nil tick() T.ok("and its hits do not count after it", T.need("defendUntil") == 0 and hurt == false) hit() stars = 1 T.wait(100) T.ok("after it as before", stars == 0, stars .. " star")
end)

T.case("a load and a cell", function()
  local p = called() if not p then return T.ok("called", false, T.notices()) end
  local h = T.need("L").heart() local mood = h.mood T.later(function() h.mood = mood end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and e ~= p end) T.mark() tick() T.ok("the load took them: nobody was shot, the mood stays", partner() == nil and marks == 0 and h.mood == mood and not T.told("is down"), T.notices())
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end) T.press("Call / dismiss partner") T.wait(100) T.emit("custody", "x") T.emit("custody", {on = false}) T.wait(50) T.ok("still with you", partner() ~= nil, "")
  T.mark() T.emit("custody", {on = true, place = "prison"}) T.wait(50) T.ok("nobody comes along into a cell", partner() == nil and T.told("waits for you outside") and T.get("cellBack") == true, T.notices())
  T.mark() T.press("Call / dismiss partner") T.wait(100) T.ok("and nobody can be called into one, with the reason", partner() == nil and T.told("nobody comes along into a cell"), T.notices())
  T.emit("custody", {on = true, place = "prison"}) tick() T.ok("as long as you sit, nobody comes", partner() == nil and T.get("cellBack") == true, "")
  story.mission = true T.fakeVh("mission", function() return story.mission end)
  T.mark() T.emit("custody", {on = false}) T.set("backAt", 0) tick() T.ok("out again, but a mission runs: they wait", partner() == nil and T.get("cellBack") == true, T.notices())
  story.mission = false T.emit("custody", {on = true}) T.emit("custody", {on = false}) tick() T.ok("out again: not in the same second", partner() == nil, "")
  T.till(12000, function() tick() return partner() ~= nil end) T.ok("who was with you is back, a few seconds after you are out", partner() ~= nil and T.get("cellBack") == false and T.sent("partner_called") ~= nil, T.effects())
  T.press("Call / dismiss partner") T.wait(100) T.emit("custody", {on = true}) T.emit("custody", {on = false}) T.set("backAt", 0) tick() tick()
  T.ok("sent away before the cell: nobody comes by themselves", partner() == nil and T.get("cellBack") == false, "")
  T.press("Call / dismiss partner") T.wait(100) T.emit("custody", {on = true}) T.wait(50) T.emit("player_spawned", {}) T.emit("custody", {on = false}) T.set("backAt", 0) tick() tick()
  T.ok("another save was loaded meanwhile: nobody comes", partner() == nil and T.get("cellBack") == false, "")
  T.emit("came_back", {x = 0, y = 0, z = 0}) T.emit("came_back", "x") T.emit("came_back", {x = 0, y = 0, z = 0, with = {"pet", "crew"}}) T.set("backAt", 0) tick()
  T.ok("Come back here took you back, and they were not with you then: nobody comes", partner() == nil and T.get("cellBack") == false, "")
  T.emit("came_back", {x = 0, y = 0, z = 0, with = {"pet", "partner"}}) T.wait(50) T.ok("they were with you: not in the same second", partner() == nil and T.get("cellBack") == true, "")
  T.till(8000, function() tick() return partner() ~= nil end) T.ok("and they are there again", partner() ~= nil, T.notices())
  local p = partner() T.emit("came_back", {x = 0, y = 0, z = 0, with = {"partner"}}) T.set("backAt", 0) tick() T.ok("with you already: no second one", partner() == p and T.get("cellBack") == false, "")
end)

T.case("parking spots", function()
  stage()
  T.set("spots", {})
  T.mark() T.press("Save this vehicle's spot") T.ok("on foot there is nothing to save", T.told("get in a vehicle first") and T.says("Saved") == "0", T.notices())
  local c = car(100) heading = 2.5 sit(me(), c, -1) T.mark() T.press("Save this vehicle's spot")
  T.ok("saved", T.told("vehicle spot saved") and T.says("Saved") == "1" and #vh.store.get("spots", {}) == 1, T.notices())
  put(c, 110, 0) T.key("Save this vehicle's spot") T.ok("the same vehicle elsewhere: its spot moves", T.says("Saved") == "1" and T.need("spots")[1].x == 110, T.says("Saved"))
  sits = {} local n = #got
  tick() T.ok("it still stands there: no second one", #got == n, #got - n .. " new")
  dead[id(c)] = true
  put(me(), 110 - 300, 0) tick() T.ok("300 m away: nothing yet", #got == n, #got - n .. " new")
  put(me(), 110 - 40, 0) tick() T.ok("nor before your eyes", #got == n, #got - n .. " new")
  put(me(), 110 - 150, 0) tick()
  T.ok("you come back: it waits there, turned as before", #got == n + 1 and at[id(got[#got])].x == 110 and did.spawn_vehicle == 2.5, "turned by " .. tostring(did.spawn_vehicle))
  tick() T.ok("one is enough", #got == n + 1, #got - n .. " new")
  local ours, other = T.need("spots")[1].vehicle, car(130) put(other, 111, 0) dead[id(ours)] = true did.cars = {other, ours} T.wait(20) put(ours, 400, 400) n = #got
  put(me(), 110 - 100, 0) T.mark() tick() T.ok("somebody parks there: none on top of it, said once", #got == n and T.told("somebody stands on a spot") and T.says("Taken by somebody else") == "1", T.notices())
  T.need("spots")[1].lookAt = 0 T.mark() tick() T.ok("not said again", #got == n and not T.told("somebody stands"), T.notices())
  did.cars, T.need("spots")[1].lookAt = {}, 0 T.fakeVh("mission", function() return true end) T.wait(20) tick() T.ok("not in a mission", #got == n, #got - n .. " new")
  T.fakeVh("mission", function() return false end) tick() T.ok("free again: it stands there, the wreck is given back", #got == n + 1 and let[id(ours)] ~= nil and T.says("Taken by somebody else") == "0", #got - n .. " new")
  local kept = vh.store.get("spots", {})[1] or {}
  T.ok("kept for the next load", math.type(kept.key) == "integer" and kept.x == 110 and kept.h == 2.5, vh.json.encode(kept))
  T.mark() T.press("Forget all spots") T.ok("forgotten", T.says("Saved") == "0" and #vh.store.get("spots", {}) == 0, T.notices())
end)
T.case("the vehicle of a saved spot is held, and given back", function()
  stage() T.set("spots", {})
  local held, no, asked = {}, nil, 0
  T.fakeVh("adopt", function(e) asked = asked + 1 if no then return false, no end held[id(e)] = true return true end)
  T.fakeVh("release", function(e) let[id(e)] = true held[id(e)] = nil return true end)
  local function save(c) sit(me(), c, -1) T.mark() T.press("Save this vehicle's spot") sits = {} end
  local c = car(100) save(c) T.ok("held: the game does not clear it away", held[id(c)] == true and asked == 1 and T.told("vehicle spot saved"), T.notices())
  save(c) T.ok("the same one again: not asked twice", asked == 1 and #T.need("spots") == 1, asked)
  T.press("Forget all spots") T.ok("the spots are forgotten: it is the game's again", let[id(c)] == true and not held[id(c)], tostring(let[id(c)]))
  c = car(120) save(c) dead[id(c)] = true put(me(), 120 - 150, 0) tick()
  T.ok("a wreck: given back when the next one comes", let[id(c)] == true and T.need("spots")[1].vehicle ~= c and T.need("spots")[1].vehicle ~= nil, tostring(let[id(c)]))
  T.press("Forget all spots") put(me(), 0, 0) c = car(140) save(c) T.need("stopAll")() T.ok("switched off: given back", let[id(c)] == true and not held[id(c)], tostring(let[id(c)]))
  T.set("spots", {})
  for i, why in ipairs({"mission", "taken"}) do
    no, c = why, car(150 + 10 * i) save(c) T.ok("somebody else keeps it (" .. why .. "): the spot is saved", #T.need("spots") == i and T.told("vehicle spot saved") and not T.told("take it away"), T.notices())
  end
  for i, why in ipairs({"story", "full", "refused"}) do
    no, c = why, car(170 + 10 * i) save(c) T.ok("it cannot be held (" .. why .. "): the spot is saved, and it says what may happen", #T.need("spots") == 2 + i and T.told("vehicle spot saved") and T.told("the game may take this one away"), T.notices())
  end
  let = {} T.press("Forget all spots") T.ok("what was not ours is not given back", next(let) == nil, tostring(next(let)))
end)

T.case("their name", function()
  called()
  local was, answer = T.need("name"), "Rosa"
  T.later(function() T.set("name", was) vh.store.set("name", was) end)
  T.fakeVh("ask_text", function(_, start, fn) did.start = start fn(answer) end)
  T.press("Give them a name") T.ok("Rosa", did.start == was and T.says("With you") == "Rosa, following" and vh.store.get("name") == "Rosa", T.says("With you"))
  answer = "" T.press("Give them a name") T.ok("no name: the old one stays", T.need("name") == "Rosa", T.need("name"))
  answer = string.rep("a", 40) T.press("Give them a name") T.ok("a long one is cut to 24 letters", #T.need("name") == 24, T.need("name"))
end)

-- Life: the clock and the town are the test's word, and the heart is put back afterwards.
local day, hour, rain, area
local function step(times) for _ = 1, times or 1 do T.need("L").step(vh.ticks()) end end
local function life(here)
  stage()
  day, hour, rain, area = 740000, 12, 0, "Downtown"
  local S, L = T.need("S", "=partner-life"), T.need("L")
  local was = {}
  for k, f in pairs({day = function() return day end, hour = function() return hour end, minute = function() return day * 1440 + hour * 60 end, area = function() return area end,
                     free = function() return stars == 0 end, mayCall = function() return stars == 0 end, seen = function() return false end}) do was[k], S[k] = S[k], f end
  T.later(function() for k, f in pairs(was) do S[k] = f end end)
  local h, old = L.heart(), {}
  for k, v in pairs(h) do old[k] = v h[k] = nil end
  T.later(function() for k in pairs(h) do h[k] = nil end for k, v in pairs(old) do h[k] = v end vh.store.set("heart", h) T.set("near", {}, "=partner-life") T.set("homes", {}, "=partner-life") end)
  h.mood, h.day = 60, day
  T.set("nextLine", 1e12, "=partner-life") T.set("askedAt", 1e12, "=partner-life") T.later(function() T.set("askedAt", -1e9, "=partner-life") T.set("nextLine", 0, "=partner-life") end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return rain end) T.fake("ENTITY::IS_ENTITY_IN_WATER", false)
  T.fakeVh("mission", function() return false end)
  if here then T.press("Call / dismiss partner") T.wait(100) end
  return L, h
end

T.case("the mood", function()
  local L, h = life(true)
  T.near("everybody begins at 60", h.mood, 60)
  T.emit("deed", {what = "rescue", points = 6}) T.wait(100) T.near("a good deed", h.mood, 63)
  T.emit("deed", {what = "theft", points = -3}) T.wait(100) T.near("a bad one", h.mood, 60)
  T.emit("deed", {what = "murder", points = -10}) T.wait(100) T.near("a very bad one", h.mood, 54)
  stars = 2 T.set("minute", 59, "=partner-life") step() T.near("a minute with the police behind you", h.mood, 53) stars = 0
  T.ok("the panel says it", T.says("Mood") == "all right (53)", T.says("Mood"))
  h.mood = 60 dead[id(partner())] = true tick() T.near("shot down beside you", h.mood, 50)
  T.emit("deed", {what = "rescue", points = 6}) T.wait(100) T.near("alone nothing counts", h.mood, 50)
end)

T.case("what they say", function()
  local L = life(true)
  T.ok("60 sentences and more", #L.lines >= 60, #L.lines)
  local seen, wrong = {}, nil
  for _, l in ipairs(L.lines) do if seen[l[2]] then wrong = l[2] end seen[l[2]] = true end T.ok("no sentence twice", wrong == nil, tostring(wrong))
  step() local last, twice = {}, nil
  for _ = 1, 12 do local t = L.line() if t then if last[t] then twice = t end last[t] = true end end
  T.ok("twelve in a row are different", twice == nil and next(last) ~= nil, tostring(twice))
  local function only(word) step() for _, l in ipairs(L.lines) do if l[1]:find(word) and L.fits(l[1]) then return true end end return false end
  T.ok("nothing about rain in the sun", not only("rain")) rain = .5 T.ok("but in the rain", only("rain")) rain = 0
  hour = 1 T.ok("at night", only("night") and not only("morning")) hour = 7 T.ok("in the morning", only("morning") and not only("night")) hour = 12
  area = "Ocean Beach" T.ok("at the beach", only("beach")) area = "Downtown" T.ok("not in town", not only("beach"))
  stars = 2 T.ok("with the police behind you", only("wanted")) stars = 0
  T.set("nextLine", 0, "=partner-life") T.mark() step() T.ok("said by itself", T.notices() ~= "" and T.need("nextLine", "=partner-life") - vh.ticks() >= 239000, T.notices())
  T.toggle("Says something on the way", false) T.set("nextLine", 0, "=partner-life") T.mark() step() T.ok("switched off: quiet", T.notices() == "", T.notices())
end)

T.case("a wish a day", function()
  local L, h = life(true)
  local w = L.wishes
  L.newWish("eat") T.ok("the page says it", T.says("Today's wish"):find("Eat with your partner") ~= nil, T.says("Today's wish"))
  T.emit("fed", {food = .5}) T.wait(100) T.ok("eating together", h.wish.done and h.mood == 68 and T.says("Today's wish") == "done", h.mood)
  h.mood = 60 L.newWish("walk") for i = 1, 240 do put(me(), i * 1.2, 0) put(partner(), i * 1.2, 1) step() end
  T.ok("four minutes on foot", h.wish.done == true, h.wish.left)
  L.newWish("sea") area = "Ocean Beach" step(60) T.ok("a minute at the beach", h.wish.done == true, h.wish.left)
  L.newWish("quiet") step(10) T.ok("quiet time runs", h.wish.left == 890, h.wish.left) stars = 1 step() T.ok("a siren starts it again", h.wish.left == 900, h.wish.left) stars = 0
  T.emit("place_found", {["for"] = "partner", list = {{name = "Diner", kind = "food", x = 300, y = 0}, {name = "Fair", kind = "fun", x = 500, y = 0}}}) T.wait(100)
  L.newWish("fun") put(me(), 300, 0) put(partner(), 301, 0) step(5) T.ok("a diner is no fair", h.wish.left == 60, h.wish.left)
  put(me(), 500, 0) put(partner(), 501, 0) step(60) T.ok("the fair is", h.wish.done == true, h.wish.left)
  L.newWish("eat") h.together = 400 h.mood = 60 day = day + 1 step() T.near("a forgotten wish", h.mood, 57)
  h.wish, h.together = nil, 121 T.mark() step() T.ok("the next one comes by itself", L.wish() ~= nil and T.notices() ~= "", T.notices())
end)

T.case("lives with you", function()
  local L, h = life()
  h.since, h.seen = day, day
  T.emit("places", {from = "Homes", list = {{name = "For sale: villa", x = 0, y = 0}, {name = "Flat", x = 1000, y = 0, z = 5}}}) T.wait(100)
  T.ok("only homes that are yours", #L.homes() == 1, #L.homes())
  step() T.ok("far away nobody waits", L.door() == nil)
  put(me(), 930, 0) T.set("doorAt", -1e9, "=partner-life") step() T.wait(500)
  T.ok("home: they stand at the door", L.door() ~= nil, T.notices()) if not L.door() then return end
  put(L.door().ped, 1000, 0) h.mood = 80 put(me(), 996, 0) T.mark() step() T.ok("a greeting for the mood", T.told("I missed you") and h.mood == 81, T.notices()) T.shot("door")
  T.press("Call / dismiss partner") T.wait(100) T.ok("called there is only one of them", L.door() == nil or L.door().over == true, tostring(partner()))
  T.press("Call / dismiss partner")
  T.set("lived", 0, "=partner-life") T.purse(0) day = day + 1 T.mark() step() T.wait(100) T.ok("a day slept away brings no rent", vh.cash() == 0 and T.sent("income") == 0, vh.cash()) T.set("lived", 2400, "=partner-life")
  T.purse(0) day = day + 1 T.mark() step() T.wait(100) local n, i = T.sent("income") T.ok("a part of the rent", vh.cash() == 120 and n == 1 and i.kind == "rent", vh.cash())
  T.set("lived", 2400, "=partner-life") h.mood = 30 day = day + 1 step() T.ok("not when the mood is low", vh.cash() == 120, vh.cash())
  do local writes, set = 0, vh.store.set
    vh.store.set = function(k, v) if k == "rent_lived" then writes = writes + 1 end return set(k, v) end
    T.set("lived", 0, "=partner-life") T.wait(100000) vh.store.set = set      -- 100 s hold one or two full minutes, and five steps of 20 s
    T.ok("the time lived is counted once a minute, not every 20 s: each write goes to the disk", writes >= 1 and writes <= 2 and T.get("lived", "=partner-life") == writes * 60, writes .. " writes")
    T.set("lived", 2400, "=partner-life") end
  put(me(), 0, 0) h.mood, h.called = 60, nil T.set("door", nil, "=partner-life") T.set("ringAt", -1e9, "=partner-life")
  local random = math.random T.later(function() math.random = random end) math.random = function(a, b) return a and 1 or 0 end
  step() math.random = random T.ok("they call", T.panel() ~= nil and h.called == true) T.answer("yes") T.wait(200) step() T.wait(200)
  T.ok("and come when you say yes", partner() ~= nil, T.says("With you"))
end)

T.case("a quarrel and making up", function()
  local L, h = life(true)
  T.purse(1000) h.mood = 20 T.mark() step() T.ok("below 25 they want to talk", T.talk() ~= nil or T.panel() ~= nil) T.shot("quarrel")
  T.answer("go") T.wait(200)
  T.ok("then go: they are gone, and it is on your mind", partner() == nil and L.away() and T.sent("calm") == 1, T.says("Mood"))
  T.mark() T.press("Call / dismiss partner") T.ok("they do not come now", partner() == nil and T.told("does not want to see you"), T.notices())
  T.press("Make up") T.answer("flowers") T.wait(200) T.ok("flowers and an apology", not L.away() and h.mood == 55 and vh.cash() == 920, vh.cash() .. ", " .. h.mood)
  T.press("Call / dismiss partner") T.wait(100) T.ok("and they are back", partner() ~= nil)
  h.mood, h.quarrel = 20, nil step() T.answer("promise") T.wait(200) T.ok("a promise", h.mood == 45 and h.promise == day, h.mood)
  stars = 1 T.set("minute", 59, "=partner-life") step() T.ok("broken by the next siren", h.mood == 32 and h.promise == nil, h.mood) stars = 0
  h.mood, h.quarrel = 20, day step() T.ok("one quarrel a day", T.panel() == nil, T.panel() and tostring(T.panel().text))
  hour = 12 h.away = day * 1440 + 13 * 60 T.ok("away for an hour", L.away()) hour = 14 T.ok("over by itself", not L.away())
  h.away, h.mood, h.quarrel = 0, 20, nil T.set("quarrelAt", 0, "=partner-life") T.later(function() T.set("quarrelAt", 0, "=partner-life") end)
  if not partner() then T.press("Call / dismiss partner") T.wait(100) end
  step() T.ok("the question again", T.panel() ~= nil and partner() ~= nil) T.mark() T.answer(nil, "scene") T.wait(200)
  T.ok("a scene of the game takes it away: that is no answer", partner() ~= nil and not L.away() and h.mood == 20 and h.quarrel == nil and T.sent("calm") == 0, T.says("Mood"))
  step() T.ok("and it is not asked again at once", T.panel() == nil)
  T.set("quarrelAt", 0, "=partner-life") step() T.ok("but a minute later", T.panel() ~= nil) T.answer(nil, "timeout") T.wait(200)
  T.ok("no word in 45 seconds is an answer: they go", partner() == nil and L.away(), T.says("Mood"))
end)

T.case("nobody of the story, and switched off", function()
  local p = called()
  local t = person(10, 0) look(t)
  T.fakeVh("story_person", function(e) return e == t end)
  for _, b in ipairs({"Attack my target", "Hold my target at gunpoint", "Emergency call on my target"}) do
    T.mark() T.press(b) T.wait(100)
    T.ok(b .. ": not somebody of the story", T.told("not this person") and T.called(FIGHT) + T.called(HANDS) == 0 and T.sent("suspect_ready") == 0 and T.get("held") == nil and T.get("suspect") == nil, T.effects())
  end
  T.fakeVh("story_person", function(e) if e == t then return true, "mod" end return false end)      -- what the game says of somebody the menu or a mod made
  T.press("Hold my target at gunpoint") T.ok("somebody a mod made is held", T.get("held") ~= nil, T.says("With you")) T.set("held", nil)
  T.fakeVh("story_person", function() return false end)
  T.press("Hold my target at gunpoint") T.ok("anybody else is held", T.get("held") ~= nil, T.says("With you"))
  T.mark() T.need("stopAll")() T.wait(100)
  local n, w = T.sent("with")
  T.ok("the mod is switched off: they walk off", partner() == nil and T.called(WANDER) == 1 and let[id(p)] == true and T.get("held") == nil, T.effects())
  T.ok("and the others hear that nobody is with you", n >= 1 and w.n == 0 and w.seats == 0, n .. " times, n = " .. tostring(w and w.n))
end)

T.case("flowers, shifts and what the others hear", function()
  local L, h = life(true)
  h.since = day - 7 T.purse(500) T.press("Give flowers") T.ok("on your day they count 12", h.mood == 72 and vh.cash() == 420, h.mood)
  T.mark() T.press("Give flowers") T.ok("once a game day", vh.cash() == 420 and T.told("still fresh"), T.notices())
  T.mark() T.emit("job_over", {from = "city-jobs", id = "1", title = "Fire", pay = 900, good = true, stars = 5, minutes = 9}) T.wait(100)
  local n, i = T.sent("income") T.ok("a tenth more for a shift together", vh.cash() == 510 and n == 1 and i.sum == 90 and h.mood == 74, vh.cash())
  do local bank, mood = vh.bank(), h.mood T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.emit("job_over", {from = "city-jobs", id = "2", title = "Fire", pay = 900, good = true, stars = 5, minutes = 9}) T.wait(100) T.ok("a full wallet: into the account", vh.bank() == bank + 90, vh.bank() - bank) h.mood = mood T.fakeVh("cash_add", nil) end
  T.mark() T.emit("with_ask", {}) T.wait(100) local w n, w = T.sent("with") T.ok("one companion, one seat", n >= 1 and w.kind == "partner" and w.seats == 1, n)
  T.ok("a right click opens the talk", L.talk() == true) T.answer("nice") T.wait(100) T.ok("a kind word", h.mood == 76, h.mood)
  T.mark() T.emit("contacts_ask", {}) T.wait(100) n, w = T.sent("contacts") T.ok("in the phone", n == 1 and w.list[1].name == T.need("name"), n)
  T.ok("the page says how long you are together", T.says("Together") == "7 days", T.says("Together"))
  T.mark() T.emit("vouch_ask", {id = "court:1", ["for"] = "a home", n = 1}) T.wait(50) n, w = T.sent("vouch")
  T.ok("they give their word for you", n == 1 and w.id == "court:1" and w.list[1].name == T.need("name") and w.list[1].from == "partner" and w.list[1].trust == 76, n)
  do local mood = h.mood h.mood = 49 T.mark() T.emit("vouch_ask", {id = "court:2"}) T.emit("vouch_ask", "x") T.emit("vouch_ask", {}) T.wait(50) T.ok("not when you two do not get on, and not without a question", T.sent("vouch") == 0, T.sent("vouch"))
    h.mood, h.away = 80, day * 1440 + hour * 60 + 60 T.emit("vouch_ask", {id = "court:3"}) T.wait(50) T.ok("and not while they do not speak to you", T.sent("vouch") == 0, T.sent("vouch")) h.mood, h.away = mood, nil
    local since = h.since h.since = nil T.emit("vouch_ask", {id = "court:4"}) T.wait(50) T.ok("nobody who never was with you", T.sent("vouch") == 0 and T.says("Together") == "not yet", T.says("Together")) h.since = since end
  do local mood = h.mood T.emit("job_over", {from = "city-jobs", id = "3", title = "Fire", pay = 0, good = false, stars = 0, why = "cut short"}) T.wait(100) T.ok("called off, nobody's fault: they are not cross", h.mood == mood, h.mood)
    T.emit("job_over", {from = "city-jobs", id = "3", title = "Fire", pay = 0, good = false, stars = 0}) T.wait(100) T.ok("broken off by you: a little", h.mood == mood - 1, h.mood) h.mood = mood end
  local look, key, name = T.need("look"), T.get("lookKey"), T.need("name") T.later(function() T.set("name", name) vh.store.set("name", name) T.set("lookKey", key) vh.store.set("look_key", key) T.set("known", {}) end)
  T.mark() T.choose("Look (from the next call)", 7) T.ok("nobody known yet", T.told("nobody yet"), T.notices())
  T.emit("known", {list = {{id = "1", name = "Dana", model = "a_f_y_aa_nightlife_casual_mixed_mid_00"}}}) T.wait(100) T.choose("Look (from the next call)", 7) T.answer("1") T.wait(100)
  T.ok("somebody you know: name and look", T.need("name") == "Dana" and T.get("lookKey") ~= nil, T.need("name"))
end)

T.case("a real partner", function()
  local delete = vh.delete
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  T.later(function() if partner() then T.press("Call / dismiss partner") end end)
  T.toggle("Fights whoever fights me", false) T.toggle("Self-defence", false) T.choose("Gun", 1)
  T.press("Call / dismiss partner")
  local p = partner()
  T.ok("somebody comes", p ~= nil and vh.native("ENTITY::DOES_ENTITY_EXIST", p), T.notices())
  T.wait(2500)
  local a, b = vh.native("ENTITY::GET_ENTITY_COORDS", p, true), vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local d = math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2)
  T.game("and stands behind you", d < 6, string.format("%.1f m away", d))
  T.game("with a pistol", vh.weapon(p) == 0x5875B5DC, string.format("weapon 0x%X", vh.weapon(p) or 0))
  T.shot("partner")
end)
