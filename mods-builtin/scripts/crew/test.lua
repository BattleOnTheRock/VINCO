-- Test of Crew (docs/mod-tests.md): who joins, calling and sending home, the three moods, your car and their own, changing and
-- letting go of a member, coming back after a load, and what Street race asks of them.
local FOLLOW, FIGHT, STILL, WANDER, CLEAR = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_COMBAT_PED", "TASK::TASK_STAND_STILL", "TASK::TASK_WANDER_STANDARD", "TASK::CLEAR_PED_TASKS"
local ENTER, LEAVE, ESCORT, SEAT = "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_VEHICLE_ESCORT", "PED::SET_PED_INTO_VEHICLE"
local MOVE, MOST, LIFE = "ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_MAX_HEALTH", "ENTITY::SET_ENTITY_HEALTH"

-- The stage. People and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case. Where
-- they are, what they sit in and who is dead is the test's word, so nobody has to walk; tasks and teleports are only noted.
local at, sits, seat, dead, gone, let, did, got, near, aim, heading, speed, room, marks, wild, side
local held, asked, no                                          -- who the mod holds (vh.adopt), whom it asked for, and why the answer is no
local MINE, STREET = 0x1234, 0x77                              -- the side you are on, and the one of everybody else
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.till(400, function() return T.get("nextTick") > 0 end) T.wait(ms or 100) end
local function here() return T.need("out") end                -- [member number] = {ped, ...}
local function out(p) sits[id(p)] = nil for _, s in pairs(seat) do for i, q in pairs(s) do if q == p then s[i] = nil end end end end
local function sit(p, car, s) out(p) sits[id(p)] = car seat[id(car)] = seat[id(car)] or {} seat[id(car)][s] = p end
local function stage(members)
  at, sits, seat, dead, gone, let, did, got, near, aim, heading, speed, room, marks, wild, side = {}, {}, {}, {}, {}, {}, {}, {}, {}, nil, 0, 0, 4, 0, nil, {}
  held, asked, no = {}, {}, nil
  local home, delete, addFor, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add_for, vh.marker_remove
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(m, where, h)
      local e = real(m, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) did[name] = h did.car = name == "spawn_vehicle" and e or did.car end
      return e
    end)
  end
  for _, name in ipairs({"release", "delete"}) do T.fakeVh(name, function(e) let[id(e)] = name held[id(e)] = nil return true end) end
  T.fakeVh("adopt", function(e) asked[#asked + 1] = e if no or gone[id(e)] then return false, no or "gone" end held[id(e)] = true return true end)
  T.fakeVh("story_person", function(e) return wild == "story" or held[id(e)] == true end)                      -- the real one says it of everybody a mod holds, too
  T.fakeVh("give_weapon", function(p, w) did.gun = w did.guns = (did.guns or 0) + 1 return true end)
  T.fakeVh("marker_add_for", function(...) marks = marks + 1 return addFor(...) end)
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("nearby_people", function() return near end)
  T.fakeVh("aimed_entity", function() return aim end)
  T.fakeVh("nearby_vehicles", function() return did.cars or {} end) T.fake("MISC::IS_POSITION_OCCUPIED", function() return did.taken == true end) T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return did.height or 1 end)
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not gone[id(e)] end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::IS_ENTITY_A_PED", function() return wild ~= "car" end)
  T.fake("PED::IS_PED_HUMAN", function() return wild ~= "dog" end)
  T.fake("PED::GET_PED_RELATIONSHIP_GROUP_HASH", function(p) return p == me() and MINE or side[id(p)] or STREET end)
  T.fake("PED::SET_PED_RELATIONSHIP_GROUP_HASH", function(p, g) side[id(p)] = g end)
  T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return wild == "busy" or held[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return heading end)                      -- radians, as the game answers
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("CAM::IS_SCREEN_FADED_OUT", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::IS_PED_IN_COMBAT", function(p) return p ~= nil and p == near.foe end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(car, s) return s < room and not (seat[id(car)] or {})[s] end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(car, s) return (seat[id(car)] or {})[s] end)
  T.fake(MOVE, function(e, v) did[MOVE] = v at[id(e)] = v end)
  T.fake(SEAT, function(p, car, s) did[SEAT] = {p, car, s} sit(p, car, s) end)
  T.fake(LEAVE, out)
  for _, t in ipairs({FOLLOW, FIGHT, STILL, WANDER, ENTER, ESCORT}) do T.fake(t, function(...) did[t] = {...} end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  local function empty() T.need("sendHome")(true) T.set("members", {}) T.need("save")() T.set("holding", false) T.set("racing", false) T.set("jailed", false) T.set("cellBack", false) T.set("spawnFails", 0) T.need("build")() end
  empty() T.later(empty)
  for _ = 1, members or 0 do T.press("Someone new joins") end
end
local function called(members) stage(members) T.press("Call the crew / send them home") T.wait(100) return here() end
local function person(x, y) return vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0) end
local function car() return vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) end
local function names() local t = {} for i, m in ipairs(T.need("members")) do t[i] = m.name end return t end
local function ahead(p) local a, b = at[id(p)], at[id(me())] return (a.x - b.x) * -math.sin(heading) + (a.y - b.y) * math.cos(heading) end   -- metres in front of you

T.case("who joins", function()
  stage()
  T.mark() T.press("Call the crew / send them home") T.ok("nobody yet", T.told("nobody yet") and T.says("With you") == "0 of 0", T.notices())
  T.mark() T.press("Wait here / come along") T.ok("nobody to wait", T.told("nobody is with you"), T.notices())
  local seen, twice = {}, false
  for i = 1, 4 do
    T.mark() T.press("Someone new joins")
    local m = T.need("members")[i]
    twice, seen[m.name] = twice or seen[m.name], true
    T.ok("number " .. i .. " joins", #T.need("members") == i and T.told(m.name .. " joins you") and T.says("With you") == "0 of " .. i, T.notices())
  end
  T.ok("four different names", not twice, table.concat(names(), ", "))
  T.mark() T.press("Someone new joins") T.ok("four is the most", #T.need("members") == 4 and T.told("four is the most"), T.notices())
  T.ok("kept for the next load", #vh.store.get("members", {}) == 4 and vh.store.get("members")[4].name == names()[4], #vh.store.get("members", {}) .. " in the store")
end)

T.case("called and sent home", function()
  stage(4)
  for _, h in ipairs({{0, "north"}, {math.pi / 2, "west"}, {math.pi, "south"}}) do
    heading = h[1] local n = marks
    T.mark() T.key("Call the crew / send them home") T.wait(100)
    T.ok("all four come", T.says("With you") == "4 of 4" and marks == n + 4 and T.told("4 are with you") and T.sent("crew_called") == 1, T.notices())
    local worst = -99 for i = 1, 4 do worst = math.max(worst, ahead(here()[i].ped)) end
    T.ok("behind your back, looking " .. h[2], worst < -1 and worst > -4, string.format("%.1f m", worst))
    T.near("facing where you face", did.spawn_ped, h[1], .01)
    T.mark() T.key("Call the crew / send them home")
    T.ok("the same key sends them home", T.says("With you") == "0 of 4" and marks == n and T.called(WANDER) == 4 and T.told("everyone goes home"), T.notices())
  end
  T.press("Call the crew / send them home") local p = here()[1].ped put(p, 80, 0) T.press("Call the crew / send them home")
  T.ok("who is far away is gone at once, who is near walks off", let[id(p)] == "delete" and let[id(got[#got])] == "release", tostring(let[id(p)]))
  T.fakeVh("spawn_ped", function() end) T.mark() T.press("Call the crew / send them home")
  T.ok("nobody can be spawned: it says which switch", T.says("With you") == "0 of 4" and T.told("experimental spawning"), T.notices())
end)

T.case("the person you aim at", function()
  stage()
  T.mark() T.press("Aimed person joins") T.ok("nobody aimed at", #T.need("members") == 0 and T.told("aim at a person first"), T.notices())
  aim = person(10, 0)
  for _, w in ipairs({"car", "dog"}) do wild = w T.mark() T.press("Aimed person joins") T.ok("a " .. w .. " does not join", #T.need("members") == 0 and T.told("aim at a person first"), T.notices()) end
  wild = nil sit(aim, car(), 0) T.mark() T.press("Aimed person joins") T.ok("nor who sits in a car", #T.need("members") == 0 and T.told("they sit in a car"), T.notices())
  out(aim)
  local ROLE = "PED::SET_PED_RELATIONSHIP_GROUP_HASH"
  for _, r in ipairs({{"story", "the story needs them"}, {"mission", "something else to do"}, {"taken", "something else to do"}, {"gone", "aim at a person first"}, {"full", "nobody more can be held now"}, {"refused", "nobody more can be held now"}}) do
    no = r[1] T.mark() T.press("Aimed person joins")
    T.ok("the menu says no (" .. no .. "): nobody joins, nothing is done to them, and it says why", #T.need("members") == 0 and T.told(r[2]) and T.called(ROLE) == 0 and #asked > 0 and here()[1] == nil, T.notices() .. " / " .. T.effects())
    asked = {}
  end
  no = nil local key = vh.model_key T.fakeVh("model_key", function() end) T.mark() T.press("Aimed person joins")
  T.ok("nor somebody the game cannot name", #T.need("members") == 0 and T.told("does not say who they are") and not held[id(aim)], T.notices()) T.fakeVh("model_key", key)
  local n = #got T.mark() T.press("Aimed person joins")
  T.ok("the person themselves joins", #T.need("members") == 1 and #got == n and here()[1].ped == aim and T.says("With you") == "1 of 1" and marks == 1, T.notices())
  T.mark() T.press("Aimed person joins") T.ok("only once", #T.need("members") == 1 and T.told("with you already"), T.notices())
  T.mark() tick() T.ok("and comes along", T.called(FOLLOW) == 1 and did[FOLLOW][1] == aim, T.effects())
  T.ok("on your side while they are with you", side[id(aim)] == MINE, tostring(side[id(aim)]))
  T.press("Wait here / come along") T.mark() T.press("Call the crew / send them home")
  T.ok("sent home nobody is waiting", T.says("With you") == "0 of 1", T.says("With you"))
  local _, hurt = T.called("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP")
  T.ok("and they are a person of the street again", side[id(aim)] == STREET and hurt and hurt[2] == 1 and hurt[3] == MINE, T.effects())
  aim = person(12, 0) T.press("Aimed person joins") T.mark() tick()
  T.ok("the next one comes along too", T.called(FOLLOW) >= 1 and T.says("With you") == "1 of 2", T.says("With you"))
end)
do                                                             -- whoever joined in the street is given back, however it ends, and never deleted
  local KEEP = "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"
  for _, e in ipairs({
    {"sent home", function() T.press("Call the crew / send them home") end, true},
    {"far away when you send them home", function(p) put(p, 90, 0) T.press("Call the crew / send them home") end, true},
    {"let go for good", function() T.press("Let this member go") end, true},
    {"dead", function(p) dead[id(p)] = true tick() end},
    {"no longer there", function(p) gone[id(p)] = true tick() end},
    {"a save is loaded", function(p) T.emit("player_spawned", {why = "load"}) end},
    {"you died", function(p) T.emit("player_spawned", {why = "death"}) end, true},
    {"you are the other one now", function(p) T.emit("player_spawned", {why = "switch"}) end, true},
    {"an older menu does not say why", function(p) T.emit("player_spawned", {}) end},
    {"you are locked up", function() T.emit("custody", {on = true}) end, true},
    {"the mod is switched off", function() T.need("P").stop() T.need("sendHome")(true) end, true}}) do T.case("joined in the street, then " .. e[1], function()
    stage() aim = person(10, 0) local p = aim T.press("Aimed person joins") T.ok("held while they are with you: " .. e[1], held[id(p)] == true, tostring(asked[1]))
    T.mark() e[2](p) T.wait(150)
    T.ok("given back: " .. e[1], let[id(p)] == "release" and not held[id(p)] and here()[1] == nil, tostring(let[id(p)]))
    if e[3] then T.ok("and a person of the street again: " .. e[1], side[id(p)] == STREET and T.last(KEEP) == 0, T.effects()) end
  end) end
end

T.case("a place for each of them", function()
  local place, tight, front, wide = T.need("place"), 99, 99, 0
  for i = 1, 4 do
    local x, y = place(i)
    front, wide = math.min(front, y), math.max(wide, math.sqrt(x * x + y * y))
    tight = math.min(tight, math.abs(x))
    for k = 1, i - 1 do local a, b = place(k) tight = math.min(tight, math.sqrt((a - x) ^ 2 + (b - y) ^ 2) / 2) end
  end
  T.ok("all behind you and not far", front > 1 and wide < 3, string.format("%.1f to %.1f m", front, wide))
  T.ok("nobody in anybody's way", tight >= .75, string.format("%.2f m to each side", tight))
  T.ok("the first two walk at your left and right", place(1) == -place(2) and place(1) > 0)
end)

T.case("what makes a member", function()
  stage()
  aim = person(10, 0) T.mark() T.press("Aimed person joins")
  T.ok("the game does not clear them away", #asked == 1 and asked[1] == aim and held[id(aim)] == true, #asked)
  T.ok("they do not run at shots", T.last("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS") == 1 and T.last("PED::SET_PED_KEEP_TASK") == 1, T.effects())
  T.ok("on your side", T.last("PED::SET_PED_RELATIONSHIP_GROUP_HASH") == 0x1234, T.effects())
  local _, safe = T.called("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP")
  T.ok("your side cannot hurt them", safe and safe[2] == 0 and safe[3] == 0x1234, T.effects())
  T.ok("with a pistol and the usual health", did.gun == T.need("GUNS")[2][2] and T.last(MOST) == 200 and T.last(LIFE, 2) == 200, tostring(did.gun))
  local m = T.need("members")[1]
  m.gun, m.health = 9, 7 T.need("build")()                    -- from a store of another version
  T.ok("numbers it does not know: the first entries on the page", T.row("Gun", "choice").value == 1 and T.row("Health", "choice").value == 1, T.says("With you"))
  T.press("Call the crew / send them home") did.gun = nil T.mark() T.press("Call the crew / send them home")
  T.ok("and for the member", T.says("With you") == "1 of 1" and did.gun == nil and T.last(MOST) == 200, T.effects())
end)

T.case("walking with you", function()
  local o = called(2)
  local function wide() for i = 1, 2 do o[i].task = nil end tick() local v = did[FOLLOW][3] return math.sqrt(v.x ^ 2 + v.y ^ 2) end
  local usual = wide()
  T.ok("beside and behind you", did[FOLLOW][3].y < 0 and usual < 3, string.format("%.1f m", usual))
  for _, p in ipairs({50, 300}) do T.slide("Distance they keep", p) T.near("Distance " .. p .. " %", wide() / usual, p / 100, .01) end
  put(o[1].ped, 95, 0) T.mark() tick()
  T.ok("lost: next to you again", T.called(MOVE) == 1 and math.abs(did[MOVE].x) < 4 and math.abs(did[MOVE].y) < 4, T.effects())
  heading = math.pi / 2 put(o[1].ped, 95, 0) tick()
  T.ok("behind your back, whichever way you look", ahead(o[1].ped) < -1 and ahead(o[1].ped) > -4, string.format("%.1f m", ahead(o[1].ped)))
  heading = 0
  T.mark() T.key("Wait here / come along") put(o[1].ped, 95, 0) tick()
  T.ok("they wait where they are", T.called(STILL) == 2 and T.called(FOLLOW) + T.called(MOVE) == 0 and T.told("they wait here") and T.says("With you") == "2 of 2, waiting", T.says("With you"))
  put(o[1].ped, 9, 0) T.mark() T.press("Wait here / come along") tick()
  T.ok("and come along again", T.called(FOLLOW) == 2 and T.told("they come along") and T.says("With you") == "2 of 2", T.says("With you"))
end)

T.case("three moods", function()
  local o = called(2)
  local foe, other = person(10, 0), person(12, 0)
  near, aim = {foe, other, foe = foe}, other
  T.choose("Mood", "Quiet") T.mark() tick() T.ok("Quiet: they never fight", T.called(FIGHT) == 0, T.effects())
  near.foe = nil T.choose("Mood", "Defend") T.mark() tick() T.ok("Defend: not at who you aim at", T.called(FIGHT) == 0, T.effects())
  T.ok("nobody fights you: Gun permits hears nothing", T.sent("guns_free") == 0) T.set("gunsAt", -1e9) near.foe = foe T.mark() tick() T.ok("a fight: it does", T.sent("guns_free") == 1) T.ok("Defend: at who fights you", T.called(FIGHT) == 2 and did[FIGHT][2] == foe, T.effects())
  T.mark() tick() T.ok("told once", T.called(FIGHT) == 0, T.effects())
  T.mark() T.choose("Mood", "Quiet") T.ok("Quiet again: they stop", T.called(CLEAR) == 2 and not o[1].target, T.effects())
  near.foe = nil T.choose("Mood", "Attack") T.mark() tick() T.ok("Attack: also at who you aim at", T.called(FIGHT) == 2 and did[FIGHT][2] == other, T.effects())
  aim = nil dead[id(other)] = true T.mark() tick() T.ok("done: back to you", T.called(FOLLOW) == 2 and not o[1].target, T.effects())
  aim = o[2].ped T.mark() tick() T.ok("never at each other", T.called(FIGHT) == 0, T.effects())
  local friend, star = person(14, 0), person(16, 0) side[id(friend)] = MINE
  aim = friend T.mark() tick() T.ok("nor at your partner or your dog: who is on your side", T.called(FIGHT) == 0 and not o[1].target, T.effects())
  T.fakeVh("story_person", function(e) return e == star end)
  aim = star T.mark() tick() T.ok("nor at somebody of the story", T.called(FIGHT) == 0 and not o[1].target, T.effects())
  T.fakeVh("story_person", function() return false end) T.mark() tick() T.ok("anybody else: yes", T.called(FIGHT) == 2 and did[FIGHT][2] == star, T.effects())
end)

T.case("in your car", function()
  local o = called(3)
  local c = car() sit(me(), c, -1) T.mark() tick()
  T.ok("everybody takes a seat of their own", T.called(ENTER) == 3 and o[1].task == "enter" and did[ENTER][4] == 2, T.effects())
  T.mark() tick() T.ok("told once", T.called(ENTER) == 0, T.effects())
  for i = 1, 3 do o[i].at = vh.ticks() - 10000 end T.mark() tick()
  T.ok("too slow: they are seated", T.called(SEAT) == 3 and sits[id(o[1].ped)] == c and seat[id(c)][2] == o[3].ped, T.effects())
  local foe = person(5, 0) near = {foe, foe = foe} T.mark() tick() T.ok("no fight out of the car", T.called(FIGHT) == 0, T.effects())
  near = {} out(me()) T.mark() tick() T.ok("you get out, they get out", T.called(LEAVE) == 3 and not sits[id(o[2].ped)], T.effects())
end)

T.case("a bump on the way", function()
  local o, m = called(2), T.need("members") local c = car() sit(me(), c, -1) sit(o[1].ped, c, 0) T.set("bumpAt", -1e9, "=crew-people")
  local function hit(from, to) speed = from T.wait(1100) T.mark() speed = to T.wait(1100) return T.notices() end
  T.ok("braking hard: nobody says a word", not hit(20, 12):find(m[1].name, 1, true), T.notices()) T.ok("a heavy bump: the one in your car does", hit(20, 5):find(m[1].name .. ": ", 1, true) ~= nil, T.notices()) T.ok("not at every bump", hit(20, 5) == "", T.notices())
  T.set("bumpAt", -1e9, "=crew-people") m[1].loyal = 20 local text = hit(20, 5) T.ok("somebody who has had enough says that", text:find("For this money", 1, true) or text:find("Let me out", 1, true), text) m[1].loyal = 50
  T.set("bumpAt", -1e9, "=crew-people") T.toggle("They talk on the way", false) T.ok("switched off: quiet", hit(20, 5) == "", T.notices()) T.toggle("They talk on the way", true) out(o[1].ped) here()[1].task = "enter" here()[1].at = vh.ticks() T.ok("nobody in your car: quiet", not hit(20, 5):find(m[1].name .. ": ", 1, true), T.notices())
end)

T.case("where nobody can come along", function()
  called(2) T.emit("apart", {from = "hospital", on = true, why = "hospital"}) T.wait(60)
  local c = car() sit(me(), c, -1) T.mark() tick()
  T.ok("they stay out of the ambulance, and you hear it", T.called(ENTER) + T.called(SEAT) == 0 and T.told("nobody can come along there"), T.effects())
  T.mark() tick() T.ok("said once", not T.told("nobody can come along there"), T.notices())
  T.emit("apart", {from = "hospital", on = false}) T.wait(60) T.mark() tick() T.ok("out again: they come along", T.called(ENTER) == 2, T.effects())
end)

T.case("their own car", function()
  local o = called(4)
  local c = car() room = 1 heading = math.pi / 2 sit(me(), c, -1) did.car = nil
  T.toggle("Own car for those without a seat", false) tick() T.ok("switched off: no second car", did.car == nil, T.effects())
  out(me()) for i = 1, 4 do o[i].task = nil end sit(me(), c, -1)
  T.toggle("Own car for those without a seat", true) T.set("ownCarAt", 0) speed = 30 tick() T.ok("not while you drive fast", did.car == nil, T.effects())
  speed = 5 T.mark() tick()
  local theirs = did.car
  T.ok("a second car, 11 m behind yours, facing the same way", theirs ~= nil and math.abs(at[id(theirs)].x - 11) < .1 and math.abs(at[id(theirs)].y) < .1 and math.abs(did.spawn_vehicle - heading) < .01, theirs and string.format("%.1f m, turned by %.2f", ahead(theirs), did.spawn_vehicle))
  T.ok("who has a seat with you keeps it, the others take the second car", o[1].task == "enter" and not sits[id(o[1].ped)] and sits[id(o[2].ped)] == theirs and sits[id(o[3].ped)] == theirs and sits[id(o[4].ped)] == theirs, T.says("With you"))
  T.ok("the driver follows you", T.called(ESCORT) == 1 and did[ESCORT][1] == o[2].ped and did[ESCORT][2] == theirs and did[ESCORT][3] == c, T.effects())
  local DRIVE = "TASK::TASK_VEHICLE_DRIVE_TO_COORD" T.fake(DRIVE, function(...) did[DRIVE] = {...} end)
  local ride = T.get("ride")
  put(theirs, 80, 0) ride.best, ride.bestAt = 80, vh.ticks() - 3000 T.mark() tick() T.ok("a moment behind you: nothing changes", ride.way == nil and T.called(DRIVE) == 0, T.effects())
  ride.bestAt = vh.ticks() - 6000 T.mark() tick()
  T.ok("no nearer for five seconds: it is told the place behind you", ride.way == "place" and T.called(DRIVE) == 1 and did[DRIVE][2] == theirs and math.abs(did[DRIVE][3].x - 9) < .1, T.effects())
  put(theirs, 60, 0) T.mark() tick() T.ok("nearer: it stays with that", ride.way == "place" and ride.best == 60, T.effects())
  ride.bestAt = vh.ticks() - 6000 T.mark() tick() T.ok("that does not help either: back to the escort", ride.way == nil and T.called(ESCORT) == 1, T.effects())
  put(theirs, 11, 0)
  sit(o[1].ped, c, 0) T.set("ownCarAt", 0) tick() T.ok("one second car is enough", did.car == theirs, T.effects())
  out(me()) put(me(), 250, 0) T.mark() tick() T.ok("left far behind: it is let go", T.get("ride") == nil and let[id(theirs)] == "release", T.effects())
  for i = 1, 4 do out(o[i].ped) put(o[i].ped, 250, 0) o[i].task = nil end
  room = 4 sit(me(), c, -1) tick() put(me(), 300, 0) did.car = nil T.set("ownCarAt", 0) tick()
  T.ok("you drove off before they were in: they come in their own", did.car ~= nil and sits[id(o[1].ped)] == did.car, T.effects())
end)

T.case("no room for a car", function()
  local o = called(1) local c, other = car(), car() room, heading = 0, 0 sit(me(), c, -1) did.car = nil T.set("crowded", 0)
  T.toggle("Own car for those without a seat", true) did.height = 40 T.set("ownCarAt", 0) tick() T.ok("in the air there is no second one", did.car == nil, T.effects()) did.height = nil
  put(other, 0, -11) did.cars = {other} T.set("ownCarAt", 0) tick()
  T.ok("a car stands behind you: theirs comes behind that one", did.car ~= nil and math.abs(at[id(did.car)].y + 18) < .1, did.car and at[id(did.car)].y or T.effects())
  T.need("dropRide")() out(o[1].ped) o[1].task = nil did.car = nil local F = T.need("F") local was, near2 = F.at, F.near F.at = function() return false, "a vehicle" end T.later(function() F.at, F.near = was, near2 end)
  T.mark() for _ = 1, 4 do T.set("ownCarAt", 0) tick() end T.ok("no room at all: none is made, and you hear why once", did.car == nil and T.told("no room for their car"), T.notices())
  T.need("members")[1].trade = 1 out(me()) F.near = function() return nil, nil, nil, "no free place" end T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 90 end) T.fakeVh("world_to_screen", function() end) T.fakeVh("mission", function() return false end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.mark() T.press("The driver picks me up") T.wait(300) T.ok("the driver finds no free road: said, nobody is on the way", T.need("P").trip() == nil and did.car == nil and T.told("full of cars"), T.notices())
  F.at, F.near = was, near2 T.mark() T.emit("custody", {on = true, place = "prison"}) T.wait(100) T.ok("in a cell nobody comes along", T.need("called") == false and T.need("jailed") == true, T.says("With you")) T.emit("custody", "x") T.ok("a word that is no table changes nothing", T.need("jailed") == true)
  T.mark() T.press("Call the crew / send them home") T.ok("called in the cell: no, and why", T.need("called") == false and T.told("nobody comes along into a cell") and T.says("With you") == "0 of 1", T.notices())
  T.mark() T.press("The driver picks me up") T.wait(300) T.ok("nor the driver with a car", T.need("P").trip() == nil and T.told("nobody comes along into a cell"), T.notices())
  T.toggle("Come back after a load", false) T.set("backAt", 0) tick() T.ok("nobody comes by itself there", T.says("With you") == "0 of 1", T.says("With you"))
  T.emit("custody", {on = false}) T.wait(100) T.ok("outside again", T.need("jailed") == false, "")
  T.near("who was with you comes back 12 seconds later", (T.need("backAt") - vh.ticks()) / 1000, 12, 1)
  T.set("backAt", 0) tick() T.ok("without the switch for loads", T.says("With you") == "1 of 1" and T.need("cellBack") == false, T.says("With you"))
  T.press("Call the crew / send them home") T.wait(100) T.set("backAt", 0) tick() T.ok("once: sent home they stay there", T.says("With you") == "0 of 1", T.says("With you"))
  T.emit("came_back", "x") T.emit("came_back", {x = 0, y = 0, z = 0}) T.emit("came_back", {x = 0, y = 0, z = 0, with = {"pet"}}) T.wait(100) T.set("backAt", 0) tick()
  T.ok("Come back here took you back without them: nobody comes", T.says("With you") == "0 of 1" and T.need("cellBack") == false, T.says("With you"))
  T.emit("came_back", {x = 0, y = 0, z = 0, with = {"crew"}}) T.wait(100) T.ok("they were with you there: not in the same second", T.says("With you") == "0 of 1" and T.need("cellBack") == true, T.says("With you"))
  T.set("backAt", 0) tick() T.ok("and they are with you again", T.says("With you") == "1 of 1" and T.need("cellBack") == false, T.says("With you"))
end)

T.case("somebody goes down", function()
  local o = called(2)
  T.toggle("Whoever falls is missing for a game day", false)
  local first = names()[1]
  dead[id(o[1].ped)] = true T.mark() tick()
  T.ok("one down, the other stays", T.told(first .. " is down") and T.says("With you") == "1 of 2" and marks == 1, T.notices())
  dead[id(here()[2].ped)] = true tick() tick() T.ok("both down: nobody with you", T.says("With you") == "0 of 2" and T.need("called") == false, T.says("With you"))
  T.press("Call the crew / send them home") T.ok("the next call brings both", T.says("With you") == "2 of 2", T.says("With you"))
  T.fake("ENTITY::GET_ENTITY_HEALTH", 50) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.ok("the panel: 25 %", T.says("Health") == names()[1] .. " 25 %, " .. names()[2] .. " 25 %", T.says("Health"))
  T.mark() T.press("Patch everyone up") T.ok("patched up", T.called(LIFE) == 2 and T.last(LIFE, 2) == 200, T.effects())
end)

T.case("changing a member", function()
  called(3)
  T.choose("Member", 2)
  local m = T.need("members")[2]
  for i, g in ipairs({"None", "Pistol", "Revolver", "Assault rifle", "Submachine gun"}) do
    did.gun = nil T.choose("Gun", g)
    T.ok("gun: " .. g, m.gun == i and did.gun == (i > 1 and T.need("GUNS")[i][2] or nil), tostring(did.gun))
  end
  for i, h in ipairs({200, 450, 750}) do T.mark() T.choose("Health", i) T.ok("health " .. h .. " at once", T.called(MOST) == 1 and T.last(MOST) == h and T.last(LIFE, 2) == h, tostring(T.last(MOST))) end
  local answer = "Rosa"
  T.fakeVh("ask_text", function(_, _, fn) fn(answer) end)
  T.press("Change the name") T.ok("Rosa", names()[2] == "Rosa" and T.row("Member", "choice").options[2] == "Rosa" and vh.store.get("members")[2].name == "Rosa", table.concat(names(), ", "))
  answer = "" T.press("Change the name") T.ok("no name: the old one stays", names()[2] == "Rosa", names()[2])
  answer = string.rep("a", 40) T.press("Change the name") T.ok("a long one is cut to 24 letters", #names()[2] == 24, names()[2])
  T.press("Call the crew / send them home") did.gun, did.guns = nil, 0 T.mark() T.press("Call the crew / send them home")
  T.ok("the next call brings them as they are", T.called(MOST) == 3 and did.guns == 3, did.guns .. " guns")
  local was = names()
  T.press("Let this member go") T.wait(100)
  T.ok("one goes, the others stay with you", #names() == 2 and names()[1] == was[1] and names()[2] == was[3] and T.says("With you") == "2 of 2" and #vh.store.get("members") == 2, table.concat(names(), ", "))
  T.press("Let this member go") T.press("Let this member go") T.wait(100)
  T.ok("the last one goes", #names() == 0 and T.says("With you") == "0 of 0" and marks == 0 and T.row("Member", "choice") == nil, T.says("With you"))
end)

T.case("back after a load", function()
  stage(2)
  T.set("backAt", 0) tick() T.ok("switched off: nobody comes by itself", T.says("With you") == "0 of 2", T.says("With you"))
  T.toggle("Come back after a load", true)
  T.fakeVh("mission", function() return true end) T.set("backAt", 0) tick() T.ok("the save is in a mission: nobody comes by itself", T.says("With you") == "0 of 2", T.says("With you"))
  T.fakeVh("mission", function() return false end)
  T.set("backAt", 0) tick() T.ok("switched on: they are there", T.says("With you") == "2 of 2", T.says("With you"))
  T.press("Call the crew / send them home") T.wait(100)
  if T.need("backAt") < math.huge then T.set("backAt", 0) end   -- the 30 seconds are over
  tick(900) T.ok("sent home they stay at home", T.says("With you") == "0 of 2", T.says("With you"))
  T.press("Call the crew / send them home") T.mark() T.emit("player_spawned", {}) T.wait(100)
  T.ok("a load: the old ones are gone", T.says("With you") == "0 of 2" and marks == 0, T.says("With you"))
  do local n, w = T.sent("with") T.ok("and the others hear that nobody is with you", n == 1 and w.n == 0 and w.seats == 0, n .. " times") end
  T.near("they come 12 seconds later", (T.need("backAt") - vh.ticks()) / 1000, 12, 1)
  T.set("backAt", 0) tick() T.ok("and there they are", T.says("With you") == "2 of 2", T.says("With you"))
  T.emit("player_spawned", {}) T.wait(100) T.fakeVh("spawn_ped", function() end) T.mark()
  for _ = 1, 6 do T.set("backAt", 0) tick() end
  T.ok("no spawning: it stops asking after three times", select(2, T.notices():gsub("nobody could be called", "")) == 3, T.notices())
end)

T.case("with Street race", function()
  called(2)
  T.mark() T.emit("crew_ask", {}) T.wait(100)
  local n, list = T.sent("crew_list")
  T.ok("who could drive", n == 1 and #list.members == 2 and list.members[1].name == names()[1] and math.tointeger(tonumber(list.members[2].model)) == T.need("members")[2].model, n .. " answers")
  T.emit("crew_race", {on = true}) T.wait(100) tick()
  T.ok("while they race they are not at your side", T.says("With you") == "0 of 2, racing", T.says("With you"))
  T.emit("crew_race", {on = false}) T.wait(100) T.ok("after it they are back", T.says("With you") == "2 of 2", T.says("With you"))
  T.press("Call the crew / send them home") T.emit("crew_race", {on = true}) T.wait(100) T.emit("crew_race", {on = false}) T.wait(100)
  T.ok("who was at home stays there", T.says("With you") == "0 of 2", T.says("With you"))
end)

-- The clock is the test's word too: a day and an hour.
local day, hour, stars = 740000, 12, 0
local function clock()
  day, hour, stars = 740000, 12, 0
  local S = T.need("S", "=crew-people")
  local d, h, m, free, may = S.day, S.hour, S.minute, S.free, S.mayCall
  S.day, S.hour, S.minute = function() return day end, function() return hour end, function() return day * 1440 + hour * 60 end
  S.free, S.mayCall = function() return stars == 0 end, function() return true end
  T.later(function() S.day, S.hour, S.minute, S.free, S.mayCall = d, h, m, free, may end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fakeVh("mission", function() return false end)
end
local function people() return T.need("P") end
local function step(times) for _ = 1, times or 1 do people().step(vh.ticks()) end end
local function trades(...) for i, t in ipairs({...}) do T.need("members")[i].trade = t end end

T.case("trades and loyalty", function()
  stage(4) clock()
  local m, seen = T.need("members"), {}
  for i = 1, 4 do seen[m[i].trade] = true end
  T.ok("the first four have four different trades", seen[1] and seen[2] and seen[3] and seen[4])
  T.near("everybody begins at 50", m[3].loyal, 50)
  T.need("P").fit({{name = "Old", model = 1}})
  local old = {{name = "Old", model = 1, gun = 2, health = 1}} people().fit(old)
  T.ok("a member of the version before gets a trade and 50", old[1].trade == 1 and old[1].loyal == 50 and old[1].owed == 0)
  T.choose("Member", 1) T.choose("Trade", "Shooter") T.ok("the trade can be chosen", m[1].trade == 4 and vh.store.get("members")[1].trade == 4, m[1].trade)
  T.mark() T.press("Call the crew / send them home") T.ok("a shooter hits more often", T.last("PED::SET_PED_ACCURACY") == 80 or T.called("PED::SET_PED_ACCURACY") > 0, T.effects())
  m[2].loyal = 5 T.choose("Mood", "Defend")
  local foe = person(9, 0) near = {foe, foe = foe} T.mark() tick()
  T.ok("who is about to leave does not fight for you", T.called(FIGHT) == 3, T.called(FIGHT) .. " of 4 fight")
  near = {}
  local gone1 = m[2].name T.mark() people().change(m[2], -10)
  T.ok("at 0 they go, the others keep their place", #names() == 3 and T.told(gone1) and T.says("With you") == "3 of 3" and here()[2] ~= nil and here()[4] == nil, T.says("With you") .. ", " .. T.notices())
end)

T.case("wages", function()
  stage(2) clock()
  T.purse(5000, 0)
  local m = T.need("members")
  T.press("Call the crew / send them home")
  T.ok("today counts", m[1].worked == day and T.says("Wages open") == "none", T.says("Wages open"))
  T.ok("the planner knows", T.sent("date_add") >= 1)
  T.press("Call the crew / send them home")
  day = day + 1 T.mark() step()
  T.ok("the next day $400 are open", T.says("Wages open"):find("^$400 for ") ~= nil, T.says("Wages open"))
  T.ok("and they ask, instead of taking it", T.panel() ~= nil and vh.cash() == 5000, vh.cash())
  T.shot("wages")
  T.answer("yes") T.wait(200)
  T.ok("paid: the money is gone and they like you more", vh.cash() == 4600 and m[1].loyal == 56 and T.says("Wages open") == "none", vh.cash() .. ", " .. m[1].loyal) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 400, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  day = day + 1 step() T.ok("a day at home costs nothing", T.says("Wages open") == "none", T.says("Wages open"))
  m[1].worked = day day = day + 1 step() if T.panel() then T.answer("no") T.wait(100) end
  local was = m[1].loyal
  day = day + 1 step() T.ok("a day without money costs 15", m[1].loyal == was - 15, was .. " to " .. m[1].loyal)
  if T.panel() then T.answer("no") T.wait(100) end
  T.mark() T.press("Send the wages as a bill") T.ok("no bill without Economy", T.told("needs Better Life > Economy") and m[1].owed > 0, T.notices())
  T.emit("economy", {owe = 0, pay = 1, cost = 1}) T.wait(100) T.mark() T.press("Send the wages as a bill")
  local n, b = T.sent("bill") T.ok("with Economy it goes to the bank", n == 1 and b.amount == 200 and m[1].owed == 0, n .. " bills")
  T.toggle("Pay the wages by itself", true) m[2].worked = day day = day + 1 T.purse(1000, 0) T.set("askAt", 0, "=crew-people") step()
  T.ok("paid by itself where you want that", vh.cash() == 800 and m[2].owed == 0, vh.cash())
  T.toggle("Pay the wages by itself", false) T.purse(0, 0) m[2].worked = day day = day + 1 step()
  T.mark() T.press("Pay the wages") T.ok("no money: they are told so and still wait", T.told("not paid") and m[2].owed == 1, T.notices())
end)

T.case("who falls is missing", function()
  local o = called(2) clock()
  local m = T.need("members")
  dead[id(o[1].ped)] = true T.mark() tick()
  T.ok("in hospital, and it costs trust", T.told("in hospital for a game day") and m[1].loyal == 42 and people().away(m[1]), T.notices())
  T.press("Call the crew / send them home") T.mark() T.press("Call the crew / send them home")
  T.ok("the next call brings only the other one", T.says("With you") == "1 of 2" and T.told("still in hospital"), T.says("With you"))
  T.press("Call the crew / send them home") day = day + 1 T.press("Call the crew / send them home")
  T.ok("a game day later both come", T.says("With you") == "2 of 2", T.says("With you"))
  do local on = true T.fakeVh("mission", function() return on end) T.key("Wait here / come along") for i = 1, 2 do put(here()[i].ped, 400, 0) end local was = m[2].loyal T.mark() tick() on = false
    T.ok("a mission takes you 400 m away: they go home, and nobody holds it against you", T.says("With you") == "0 of 2" and m[2].loyal == was and T.told("They went home"), was .. " to " .. m[2].loyal .. "; " .. T.notices()) end
  T.press("Call the crew / send them home")
  T.key("Wait here / come along") for i = 1, 2 do put(here()[i].ped, 400, 0) end local was = m[2].loyal T.mark() tick()
  T.ok("left standing 400 m away they go home, and remember it", T.says("With you") == "0 of 2" and m[2].loyal == was - 8, T.says("With you") .. ", " .. was .. " to " .. m[2].loyal .. "; " .. T.notices())
end)

T.case("do not kill", function()
  local o = called(1) clock()
  local foe = person(8, 0) near = {foe, foe = foe}
  local life = 200
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return e == foe and life or 200 end)
  local up = 0 T.fakeVh("hands_up", function(p) if p == foe then up = up + 1 end return true end)
  T.choose("Mood", "Do not kill") T.mark() tick() tick()
  T.ok("with their fists", T.last("WEAPON::SET_CURRENT_PED_WEAPON", 2) == vh.joaat("weapon_unarmed") and up == 0, T.effects())
  life = 100 tick() T.ok("half beaten the other one gives up", up == 1 and not o[1].target, up)
  T.mark() tick() T.ok("and is left alone", T.called(FIGHT) == 0, T.effects())
  T.choose("Mood", "Quiet")
end)

T.case("the medic and the talker", function()
  called(2) clock() trades(2, 3)
  T.set("bandaged", -1e9, "=crew-people")
  T.mark() T.emit("wounds", {count = 1, open = 1, bleed = 2}) T.wait(100) step() T.till(7000, function() return T.sent("ambulance") > 0 end)
  T.ok("the medic stops a bleeding", T.sent("ambulance") == 1 and T.told("bandages you"), T.notices())
  T.mark() step() T.wait(4300) T.ok("once in ten minutes", T.sent("ambulance") == 0)
  T.emit("wounds", {count = 0, open = 0, bleed = 0}) T.wait(100) T.set("woundsAt", -1e9, "=crew-people") T.set("bandaged", -1e9, "=crew-people")
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", 50) T.mark() step()
  T.ok("without Injuries they bring you up to 60 %", T.last(LIFE, 2) == 120, T.effects())
  T.mark() T.press("Talk the police down") T.ok("nothing to talk about", T.told("want nothing from you"), T.notices())
  local most = 5
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return most end) T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) most = v stars = math.min(stars, v) end)
  stars = 2 T.mark() T.press("Talk the police down")
  T.ok("one star less", stars == 1 and most == 1 and T.called("PLAYER::CLEAR_PLAYER_WANTED_LEVEL") == 0 and T.called("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL") == 0, T.effects())
  T.wait(2700) T.ok("a moment later there may be as many again as before", most == 5 and stars == 1, most)
  T.mark() T.press("Talk the police down") T.ok("once a game day", T.called("PLAYER::CLEAR_PLAYER_WANTED_LEVEL") == 0 and T.told("for today"), T.notices())
  day = day + 1 stars = 1 T.mark() T.press("Talk the police down") T.ok("the only star goes", T.called("PLAYER::CLEAR_PLAYER_WANTED_LEVEL") == 1 and most == 5, T.effects())
  day = day + 1 stars = 3 T.press("Talk the police down") T.ok("three are two", stars == 2 and most == 2) people().stop() T.ok("switched off meanwhile: nothing stays lowered", most == 5, most)
  day = day + 1 stars = 4 T.mark() T.press("Talk the police down") T.ok("not with four stars", T.called("PLAYER::CLEAR_PLAYER_WANTED_LEVEL") == 0 and T.told("nobody listens"), T.notices())
end)

T.case("the driver", function()
  called(1) clock() trades(1)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 90 end) T.fakeVh("world_to_screen", function() end)
  local goal T.fake("MAP::_GET_WAYPOINT_COORDS", function() return goal end)
  local DRIVE = "TASK::TASK_VEHICLE_DRIVE_TO_COORD" T.fake(DRIVE, function(...) did[DRIVE] = {...} end)
  T.mark() T.press("The driver takes me to my waypoint") T.ok("first a car", T.told("get into a car first"), T.notices())
  T.later(function() if people().trip() then people().endTrip() end end)      -- broken off here, the ride ran on into the next case
  T.mark() T.press("The driver picks me up") T.till(8000, function() return people().trip() ~= nil and did[DRIVE] ~= nil end)
  local t = people().trip()
  T.ok("a car comes, with the driver at the wheel", t ~= nil and t.state == "coming" and sits[id(here()[1].ped)] == t.car and did[DRIVE] ~= nil, T.notices())
  if not t then return end
  local d = math.sqrt(at[id(t.car)].x ^ 2 + at[id(t.car)].y ^ 2) T.ok("from about 120 m", d > 60 and d < 240, string.format("%.0f m", d))
  T.mark() T.press("The driver picks me up") T.ok("only one", T.told("on its way"), T.notices())
  put(t.car, 8, 0) step() T.ok("here", t.state == "here" and T.told("is here"), T.notices())
  sit(me(), t.car, 0) step() T.ok("no waypoint: it waits", t.state == "here" and T.told("set a waypoint"), T.notices())
  goal = {x = 900, y = 0, z = 0} T.choose("How they drive", "Calm") step()
  T.ok("off it goes, calmly", t.state == "driving" and did[DRIVE][3].x == 900 and did[DRIVE][4] == 13, did[DRIVE][4])
  put(me(), 890, 0) step() T.ok("there: the ride is over and the car is let go", people().trip() == nil and let[id(t.car)] == "release", tostring(let[id(t.car)]))
  put(me(), 0, 0) sits[id(me())] = nil T.press("The driver picks me up") T.till(8000, function() return people().trip() ~= nil end) t = people().trip()
  if t then
    let[id(t.car)] = nil T.mark() people().stop() T.need("sendHome")(true) T.wait(100)                      -- the two steps of vh.on_stop
    local k, v = T.sent("with")
    T.ok("the mod is switched off on the way: no ride, the car is let go, nobody is out, and the others hear it", people().trip() == nil and let[id(t.car)] ~= nil and T.need("called") == false and k >= 1 and v.n == 0, tostring(let[id(t.car)]))
  else T.fail("no second ride", T.notices()) end
  T.choose("How they drive", "Keep up with me")
end)

T.case("a personal request", function()
  called(1) clock() T.purse(1000, 0)
  local m = T.need("members")[1]
  T.ok("not at 50", not people().wants(m)) m.loyal, m.kind = 70, "money"
  T.ok("from 60 on there is something", people().wants(m))
  people().request(1, m) T.shot("request") T.answer("yes") T.wait(200)
  T.ok("the money is given, the loyalty grows", vh.cash() == 600 and m.loyal == 90 and m.done, vh.cash() .. ", " .. m.loyal) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 400, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  local early = vh.store.get("members")[1].second T.ok("it is stored while the question still stands", early ~= nil and early ~= m.trade, tostring(early))
  local lost = {name = "Old", trade = 1, done = true} people().fit({lost}) T.ok("a save from the middle of the question gets it, too", lost.second == 2, tostring(lost.second))
  T.answer("3") T.wait(200) T.ok("and a second trade opens", m.second ~= nil and m.second ~= m.trade and vh.store.get("members")[1].second == m.second, tostring(m.second))
  T.ok("which costs $50 more a day", select(1, (function() m.owed = 1 local s = people().owed() m.owed = 0 return s end)()) == 250)
  m.done, m.second, m.kind, m.loyal, m.wish = nil, nil, "quiet", 60, nil
  people().request(1, m) T.answer("yes") T.wait(100) step(5) T.ok("ten quiet minutes run", m.wish and m.wish.left <= 595 and m.wish.left > 590, m.wish and m.wish.left)
  stars = 1 step() T.ok("the police start them again", m.wish.left == 600) stars = 0 m.wish.left = 1 step() T.ok("done", m.done == true and m.loyal == 80, m.loyal)
  T.answer("2") T.wait(100)
  m.done, m.kind, m.wish = nil, "visit", nil
  T.fakeVh("road_near", function(v) local a = at[tostring(me())] if math.sqrt((v.x - a.x) ^ 2 + (v.y - a.y) ^ 2) > 420 then return nil end return {x = v.x, y = v.y, z = 5}, 0 end)      -- roads are known only near you
  people().request(1, m) T.mark() T.answer("yes") T.wait(100)
  T.ok("a visit has a place", m.wish and m.wish.x and T.sent("guide_to") == 1)
  put(me(), m.wish.x, m.wish.y) put(here()[1].ped, m.wish.x + 1, m.wish.y) step()
  T.ok("both there: done", m.done == true and m.wish == nil, T.notices()) T.answer("2") T.wait(100)
end)

T.case("two promises, two marks", function()
  called(2) clock()
  local m, flags, add, remove = T.need("members"), {}, vh.marker_add, vh.marker_remove
  local function open() local c = 0 for _ in pairs(flags) do c = c + 1 end return c end
  T.fakeVh("marker_add", function(...) local k = add(...) if k then flags[k] = true end return k end)
  T.fakeVh("marker_remove", function(k) flags[k] = nil marks = marks - 1 return remove(k) end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 0 end)
  for i = 1, 2 do m[i].loyal, m[i].kind, m[i].done, m[i].wish = 70, "visit", nil, nil people().request(i, m[i]) T.answer("yes") T.wait(100) end
  T.ok("each visit has its own mark", m[1].wish and m[2].wish and open() == 2, open() .. " marks")
  T.need("save")() local kept = vh.store.get("members")[1].wish T.ok("the promise is in the store", kept and kept.kind == "visit" and kept.x == m[1].wish.x)
  people().dropWish(m[1]) T.ok("one given up: its mark goes, the other stays", open() == 1, open() .. " marks")
  T.choose("Member", 2) T.mark() T.press("Let this member go") T.wait(100)
  T.ok("who is let go takes the mark along", open() == 0 and #names() == 1 and T.sent("guide_off") >= 1, open() .. " marks")
  local back = {kind = "visit", left = 600, x = 500, y = 0, z = 5} T.need("members")[1].wish = back T.mark() step()
  T.ok("after a load the place is on the map again", open() == 1 and T.sent("guide_to") == 1, open() .. " marks") step() T.ok("once", open() == 1 and T.sent("guide_to") == 1)
  T.need("members")[1].loyal = 5 T.mark() people().change(T.need("members")[1], -10)
  T.ok("who leaves by themselves takes it along too", open() == 0 and #names() == 0, open() .. " marks")
  local n, w = T.sent("with") T.ok("the last one is gone: the others hear it", n >= 1 and w.n == 0, n .. " times")
end)

T.case("talking and the others", function()
  called(2) clock() T.purse(500, 0)
  local m = T.need("members")[1]
  T.ok("there is something to say", #people().line(m) > 5, people().line(m))
  T.ok("a right click opens the talk", people().talk(1) == true) T.answer("bonus") T.wait(100)
  T.ok("a bonus of $100", vh.cash() == 400 and m.loyal == 58, m.loyal) do local k, e = T.sent("expense") T.ok("and Economy hears of the bonus", k == 1 and e.sum == 100, e and e.sum) end T.mark() people().bonus(m) T.ok("once a game day", vh.cash() == 400 and T.told("already"), T.notices())
  T.mark() T.emit("with_ask", {}) T.wait(100) local n, w = T.sent("with")
  T.ok("the others hear who is with you", n == 1 and w.kind == "crew" and w.n == 2 and w.seats == 2, n)
  T.emit("with", {from = "partner", kind = "partner", n = 1, seats = 1}) T.wait(100) T.ok("and the crew hears of them", T.says("Others with you") == "partner", T.says("Others with you"))
  T.set("ownCarAt", 1e12) room = 2 local c = car() sit(me(), c, -1) for i = 1, 2 do here()[i].task = nil end T.mark() tick()
  T.ok("your partner's seat stays free", T.called(ENTER) == 1 and did[ENTER][4] == 1, T.effects()) T.set("ownCarAt", 0)
  T.mark() T.emit("crew_add", {name = "Dana", model = tostring(m.model), trade = 2, who = "x"}) T.wait(100)
  n, w = T.sent("crew_added") T.ok("a friend can join", n == 1 and w.ok and names()[3] == "Dana" and T.need("members")[3].loyal == 60, table.concat(names(), ", "))
  T.mark() T.emit("crew_paid", {good = true}) T.wait(100) T.ok("a good job together", m.loyal == 68, m.loyal)
  T.ok("the share is the pay of this day, and you hear it", m.shared == day and m.worked == nil and T.told("the share of the job is their pay for today"), T.notices())
  people().worked(m) T.ok("no wage on top for that day", m.worked == nil, tostring(m.worked))
  do local was = m.loyal T.mark() T.emit("crew_paid", {good = false, all = true}) T.wait(100) T.ok("a job that failed: no share, the day is still owed", m.loyal == was - 4 and not T.told("their pay for today"), m.loyal) m.loyal = was end
  T.mark() T.emit("contacts_ask", {}) T.wait(100) n, w = T.sent("contacts") T.ok("in the phone's contacts", n == 1 and #w.list == 3, n)
  local days, d = nil, nil T.mark() T.emit("day_ask", {}) T.wait(100) days, d = T.sent("day_line") T.ok("a line for the morning", days == 1 and d.text:find("^3") ~= nil, d and d.text)
end)

T.case("a real crew", function()
  local delete = vh.delete
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  local function empty() T.need("sendHome")(true) T.set("members", {}) T.need("save")() T.need("build")() end
  empty() T.later(empty)
  T.choose("Mood", "Quiet")
  for _ = 1, 4 do T.press("Someone new joins") end
  T.press("Call the crew / send them home") T.wait(2500)
  T.ok("four people come", T.says("With you") == "4 of 4", T.says("With you"))
  local b, far = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), 0
  for _, o in pairs(here()) do local a = vh.native("ENTITY::GET_ENTITY_COORDS", o.ped, true) far = math.max(far, math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2)) end
  T.game("and stand around you", far < 9, string.format("%.1f m at most", far))
  local k = 0
  for _, o in pairs(here()) do                                -- in front of you for the picture: they follow behind your back
    k = k + 1
    vh.native("ENTITY::SET_ENTITY_COORDS", o.ped, vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = k * 1.3 - 2.0, y = 5.0, z = 0.0}), false, false, false, false, -1.0)
  end
  T.wait(900)
  T.shot("crew")
end)
