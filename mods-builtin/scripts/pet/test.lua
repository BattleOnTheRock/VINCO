-- Test of Pet dog (docs/mod-tests.md): every order, riding along, defending you, lost money, getting lost, dying and coming back.
local FOLLOW, FIGHT, STILL, WANDER, LEAVE = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_COMBAT_PED", "TASK::TASK_STAND_STILL", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_LEAVE_ANY_VEHICLE"
local SEAT, MOVE = "PED::SET_PED_INTO_VEHICLE", "ENTITY::SET_ENTITY_COORDS"

-- The stage. People, dogs and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case.
-- Where they are, what they sit in and who is dead is the test's word, so nobody has to walk; tasks and teleports are only noted.
local at, sits, dead, gone, let, taken, near, did, got, aim, heading
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.wait(ms or 100) end
local function dog() return T.get("dog") end
local function luck(v, later)                                 -- math.random answers v (0 to just below 1) of its range, after the first time `later`
  local was, times = math.random, 0
  math.random = function(a, b)
    times = times + 1
    if times > 1 and later then v = later end
    if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1))
  end
  T.later(function() math.random = was end)
end
local function stage()
  at, sits, dead, gone, let, taken, near, did, got, aim, heading = {}, {}, {}, {}, {}, {}, {}, {}, {}, nil, 0
  local home, delete = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(model, where, h)
      local e = real(model, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) end
      return e
    end)
  end
  T.fakeVh("release", function(e) let[id(e)] = true return true end)
  T.fakeVh("nearby_people", function(radius) did.radius = radius return near end)
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not gone[id(e)] end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return heading end)                      -- radians, as the game answers
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::GET_CURRENT_TARGET_FOR_PED", function() return aim end)
  T.fake("PED::IS_PED_IN_COMBAT", function(p) return p ~= nil and p == near.foe end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, s) return not taken[s] end)
  T.fake(MOVE, function(e, v) did[MOVE] = v at[id(e)] = v end)
  T.fake(SEAT, function(p, car, s) did[SEAT] = {p, car, s} sits[id(p)] = car end)
  T.fake(LEAVE, function(p) sits[id(p)] = nil end)
  for _, t in ipairs({FOLLOW, FIGHT, STILL, WANDER}) do T.fake(t, function(...) did[t] = {...} end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function()                                          -- the mod as it was: no dog, nobody to bite
    if dog() then T.need("sendHome")() end
    for _, k in ipairs({"foe", "target", "prey"}) do T.set(k, nil) end
    for _, k in ipairs({"targetUntil", "findAt"}) do T.set(k, 0) end
    T.set("bringPaused", false)
  end)
end
local function called() stage() T.press("Call my dog") T.wait(100) return dog() end
local function person(x, y) local p = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0) return p end
local function says(text) return T.says("Your dog"):find(text, 1, true) ~= nil end

T.case("eight breeds come when called", function()
  stage()
  local breeds = T.row("Breed", "choice").options
  T.ok("eight breeds to choose from", #breeds == 8, #breeds .. " breeds")
  for i, b in ipairs(breeds) do
    T.choose("Breed", i)
    T.mark()
    T.press("Call my dog") T.wait(100)
    T.ok(b .. " comes", dog() ~= nil and T.told("the " .. b .. " is with you") and T.sent("pet_called") == 1 and says("is at your heel"), T.notices())
    T.mark()
    T.press("Send home") T.wait(100)
    T.ok(b .. " goes home", dog() == nil and T.called(WANDER) == 1 and let[id(got[#got])] and says("is at home"), T.says("Your dog"))
  end
end)

T.case("one dog at a time, and no orders without one", function()
  called()
  T.mark()
  T.choose("Breed", 4) T.key("Call my dog")
  T.ok("a second call brings no second dog", #got == 1 and T.told("already with you"), T.notices())
  T.press("Send home")
  for _, b in ipairs({"Heel (follow me)", "Come here", "Stay / follow again", "Fetch", "Get my target", "Send home"}) do
    T.mark() T.press(b)
    T.ok(b .. " without a dog", T.told("no dog with you") and T.called(FOLLOW) + T.called(STILL) + T.called(FIGHT) == 0, T.notices())
  end
  T.ok("no distance without a dog", T.says("Distance") == "-", T.says("Distance"))
end)

T.case("no dog when nobody can be spawned", function()
  stage()
  T.fakeVh("spawn_ped", function() end)
  T.mark() T.press("Call my dog")
  T.ok("it says which switch is missing", dog() == nil and T.told("experimental spawning"), T.notices())
end)

T.case("it follows, stays and is brought back when lost", function()
  local d = called()
  for _, m in ipairs({.5, 1, 5}) do
    T.slide("Keeps this far away", m)
    T.press("Heel (follow me)")
    local o = did[FOLLOW][3]
    T.near("keeps " .. m .. " m away", math.sqrt(o.x ^ 2 + o.y ^ 2), m, m * .03)
  end
  put(d, 12, 0) T.mark() tick()
  T.ok("12 m behind: told to follow again", T.called(FOLLOW) >= 1 and T.says("Distance") == "12 m", T.says("Distance"))
  put(d, 100, 0) T.mark() tick()
  T.ok("100 m behind: beside you again", T.called(MOVE) == 1 and math.abs(did[MOVE].x) < 3 and math.abs(did[MOVE].y) < 3, T.says("Distance"))
  T.mark() T.key("Stay / follow again") T.wait(100)
  T.ok("the key: it stays", T.called(STILL) == 1 and says("stays") and T.told("stay"), T.says("Your dog"))
  put(d, 100, 0) T.mark() tick(300)
  T.ok("while it stays nobody fetches it", T.called(MOVE) == 0 and T.called(FOLLOW) == 0, T.says("Distance"))
  T.key("Stay / follow again")
  T.ok("the key again: it follows", says("is at your heel") and T.called(FOLLOW) >= 1, T.says("Your dog"))
end)

T.case("come here", function()
  local d = called()
  T.press("Stay / follow again")
  sits[id(d)] = person(0, 0)                                  -- anything it could sit in
  T.mark() T.press("Come here")
  T.ok("out of the car and to your side", T.called(LEAVE) == 1 and T.called(FOLLOW) == 1 and says("is at your heel"), T.effects())
end)

T.case("fetch", function()
  local d = called()
  T.toggle("Finds lost money when fetching", false)
  for _, h in ipairs({{0, 0, 25, "north"}, {math.pi / 2, -25, 0, "west"}, {math.pi, 0, -25, "south"}, {3 * math.pi / 2, 25, 0, "east"}}) do
    heading = h[1]
    T.press("Fetch")
    local to = T.need("fetchTo")
    T.ok("25 m the way you face: " .. h[4], math.abs(to.x - h[2]) < .5 and math.abs(to.y - h[3]) < .5, string.format("%.1f, %.1f", to.x, to.y))
  end
  heading = 0
  T.set("bond", 10) T.set("bondAt", vh.ticks() + 600000)
  T.mark() T.key("Fetch")
  T.ok("it runs", did[FOLLOW][3].y == 25 and says("is off fetching") and T.told("fetch!"), T.says("Your dog"))
  put(d, 0, 12) tick()
  T.ok("half way: still at it", says("is off fetching"), T.says("Your dog"))
  put(d, 0, 23) tick()
  T.ok("there: it turns round", says("is at your heel") and T.told("on the way back"), T.notices())
  T.ok("fetching makes you closer", T.need("bond") == 12, T.says("Friendship"))
  T.press("Fetch") put(d, 3, 3) T.set("fetchUntil", 0) tick()
  T.ok("something in the way: it comes back all the same", says("is at your heel"), T.says("Your dog"))
  sits[id(me())] = d T.mark() T.press("Fetch")
  T.ok("not from the car", T.told("get out of the car") and not says("fetching"), T.notices())
end)

T.case("lost money", function()
  local d = called()
  T.set("bondAt", vh.ticks() + 600000)
  local function run(bond, v, much)                           -- one trip with this friendship and this luck: what it brought
    T.set("bond", bond) T.purse(100) T.press("Fetch") put(d, 0, 25)
    luck(v, much) T.mark() tick()
    return T.purse() - 100
  end
  local before = T.need("found")
  local sum = run(0, 0)
  T.ok("the smallest wallet: $5", sum == 5 and T.told("found a wallet with $5"), T.notices())
  T.ok("the panel counts it", T.says("Found for you") == "$" .. before + 5, T.says("Found for you"))
  T.ok("not again within five minutes", run(100, 0) == 0 and T.need("findAt") - vh.ticks() > 290000 and T.need("findAt") - vh.ticks() <= 300000, math.floor((T.need("findAt") - vh.ticks()) / 1000) .. " s to go")
  T.set("findAt", 0)
  T.ok("as strangers it finds less often", run(0, .5) == 0, T.notices())
  T.ok("than as best friends", run(100, .5) > 0, T.notices())
  T.set("findAt", 0)
  local most = run(100, 0, .999)
  T.ok("the largest wallet: $65", most == 65, "$" .. most)
  T.set("findAt", 0)
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  before = T.need("found")
  T.ok("a full wallet: nothing counted", run(100, 0) == 0 and T.need("found") == before and T.told("on the way back"), T.notices())
  T.toggle("Finds lost money when fetching", false)
  T.set("findAt", 0)
  T.ok("switched off: it finds nothing", run(100, 0) == 0 and not T.told("wallet"), T.notices())
end)

T.case("friendship step by step", function()
  called()
  for _, b in ipairs({{0, "getting to know you"}, {19, "getting to know you"}, {20, "likes you"}, {50, "trusts you"}, {80, "best friends"}}) do
    T.set("bond", b[1])
    T.ok(b[1] .. " %", T.says("Friendship") == b[1] .. " %, " .. b[2], T.says("Friendship"))
  end
  T.set("bond", 40) T.set("bondAt", 0) tick()
  T.ok("a minute together: one more", T.need("bond") == 41 and T.need("bondAt") - vh.ticks() > 50000, T.says("Friendship"))
  T.set("bond", 100) T.set("bondAt", 0) tick()
  T.ok("100 % is the end", T.need("bond") == 100, T.says("Friendship"))
end)

T.case("get my target", function()
  local d = called()
  T.toggle("Defends me", false)
  T.mark() T.press("Get my target")
  T.ok("nobody aimed at", T.told("aim at a person first") and T.called(FIGHT) == 0, T.notices())
  local a, b = person(10, 0), person(12, 0)
  aim = a T.wait(100) aim = nil
  T.key("Get my target")
  T.ok("it goes for them", T.called(FIGHT) == 1 and did[FIGHT][1] == d and did[FIGHT][2] == a and says("goes for your target"), T.says("Your dog"))
  tick() T.ok("and keeps at it", says("goes for your target"), T.says("Your dog"))
  aim = b T.wait(100) aim = nil                               -- you look at somebody else meanwhile
  dead[id(a)] = true tick()
  T.ok("done: back to your heel, whoever you aim at by then", says("is at your heel"), T.says("Your dog"))
  T.press("Get my target") put(d, 45, 0) tick()
  T.ok("more than 40 m away from you: it comes back", says("is at your heel"), T.says("Your dog"))
  T.ok("remembered for 30 seconds", T.need("targetUntil") - vh.ticks() > 27000 and T.need("targetUntil") - vh.ticks() <= 30000, T.need("targetUntil") - vh.ticks() .. " ms left")
  T.set("targetUntil", vh.ticks() - 1) T.mark() T.press("Get my target")
  T.ok("and no longer", T.told("aim at a person first"), T.notices())
end)

T.case("it defends you", function()
  local d = called()
  local foe = person(8, 0)
  near = {foe} tick()
  T.ok("a peaceful person is left alone", T.called(FIGHT) == 0 and did.radius == 25, "looks " .. tostring(did.radius) .. " m around")
  near.foe = foe T.mark() tick()
  T.ok("who fights you is attacked", T.called(FIGHT) == 1 and did[FIGHT][2] == foe and says("defends you"), T.says("Your dog"))
  T.press("Stay / follow again")
  T.ok("Stay calls it off", says("stays"), T.says("Your dog"))
  T.press("Stay / follow again") tick()
  dead[id(foe)], near.foe = true, nil T.mark() tick()
  T.ok("they are down: back to your heel", T.called(FOLLOW) >= 1 and says("is at your heel"), T.says("Your dog"))
  dead[id(foe)], near.foe = nil, foe tick()
  T.press("Send home") T.toggle("Defends me", false) T.press("Call my dog") T.wait(100)
  T.ok("called anew it starts afresh", says("is at your heel"), T.says("Your dog"))
  T.mark() tick()
  T.ok("switched off: it stays out of it", T.called(FIGHT) == 0 and says("is at your heel"), T.says("Your dog"))
end)

T.case("riding along", function()
  local d = called()
  local car = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0)
  sits[id(me())], taken[0] = car, true
  T.mark() tick()
  T.ok("it takes the first free seat", T.called(SEAT) == 1 and did[SEAT][1] == d and did[SEAT][3] == 1, "seat " .. tostring(did[SEAT] and did[SEAT][3]))
  sits[id(me())] = nil T.mark() tick()
  T.ok("you get out, it gets out", T.called(LEAVE) == 1 and not sits[id(d)], T.effects())
  sits[id(me())] = car T.press("Stay / follow again") T.mark() tick()
  T.ok("told to stay it stays", T.called(SEAT) == 0, T.says("Your dog"))
  T.press("Stay / follow again") T.toggle("Rides in my car", false) T.mark() tick()
  T.ok("switched off: it does not get in", T.called(SEAT) == 0, T.effects())
  T.toggle("Rides in my car", true) tick()
  T.mark() T.press("Send home")
  T.ok("sent home from the car: it gets out first", T.called(LEAVE) == 1 and dog() == nil, T.effects())
end)

T.case("hurt, and called again", function()
  local d = called()
  T.toggle("A hurt dog needs a day or the clinic", false)
  dead[id(d)] = true T.mark() tick()
  T.ok("it goes home", dog() == nil and let[id(d)] and T.told("is hurt and went home") and says("is at home"), T.notices())
  T.press("Call my dog") T.wait(100)
  T.ok("and comes when called", dog() ~= nil and dog() ~= d and says("is at your heel"), T.says("Your dog"))
end)

T.case("bring my dog along", function()
  stage()
  T.set("broughtAt", vh.ticks() - 20000)
  tick() T.ok("off: nobody comes by itself", dog() == nil, T.says("Your dog"))
  T.toggle("Bring my dog along after a load too", true) tick()
  T.ok("on: it is there by itself", dog() ~= nil and says("is at your heel"), T.says("Your dog"))
  T.press("Send home")
  T.set("broughtAt", vh.ticks() - 20000) tick(1500)
  T.ok("sent home it stays at home", dog() == nil, T.says("Your dog"))
  T.press("Call my dog") T.wait(100)
  gone[id(dog())] = true                                      -- a load: the old one is no more
  T.set("broughtAt", vh.ticks() - 20000) tick() tick()
  T.ok("after a load it is there again", dog() ~= nil and #got == 3, #got .. " dogs so far")
  gone[id(dog())] = true
  T.fakeVh("spawn_ped", function() end)
  T.set("broughtAt", vh.ticks() - 20000) T.mark() tick() tick()
  T.ok("no spawning: it says so", T.told("paused until the next start"), T.notices())
  T.set("broughtAt", vh.ticks() - 20000) T.mark() tick(1500)
  T.ok("and does not try for ever", T.notices() == "", T.notices())
end)

T.case("its name", function()
  local was, answer = T.need("name"), nil
  T.later(function() T.set("name", was) vh.store.set("name", was) end)
  T.fakeVh("ask_text", function(_, start, fn) did = {start = start} fn(answer) end)
  answer = "Rex" T.mark() T.press("Give it a name")
  T.ok("Rex", T.says("Your dog"):find("Rex", 1, true) == 1 and T.told("called Rex") and vh.store.get("name") == "Rex" and did.start == was, T.says("Your dog"))
  answer = "" T.press("Give it a name")
  T.ok("no name: the old one stays", T.need("name") == "Rex", T.need("name"))
  answer = string.rep("a", 40) T.press("Give it a name")
  T.ok("a long one is cut to 24 letters", #T.need("name") == 24, T.need("name"))
end)

-- The clock, what the game shows of a posture, and the town are the test's word here.
local day, posing, free
local function life()
  local d = called()
  day, posing, free = 740000, true, true
  local S = T.need("S", "=pet-life")
  local was = {}
  for k, f in pairs({day = function() return day end, minute = function() return day * 1440 end, free = function() return free end}) do was[k], S[k] = S[k], f end
  T.later(function() for k, f in pairs(was) do S[k] = f end end)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", function() return posing end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 0 end)
  T.fakeVh("place_find", function() end)
  local L = T.need("L")
  local need, skill = L.need(), T.need("skill", "=pet-life")
  local old, olds = {}, {}
  for k, v in pairs(need) do old[k] = v end for k, v in pairs(skill) do olds[k] = v end
  T.later(function()
    L.endHunt(false)
    for k in pairs(need) do need[k] = old[k] end for k in pairs(skill) do skill[k] = nil end for k, v in pairs(olds) do skill[k] = v end
    vh.store.set("need", need) vh.store.set("tricks", skill) vh.store.set("hurt", 0) T.set("hurtTill", 0, "=pet-life") T.set("nextHunt", 0, "=pet-life")
  end)
  need.food, need.water, need.walk, need.treats, need.portions = 100, 100, 100, 30, 5
  for k in pairs(skill) do skill[k] = nil end
  T.set("nextHunt", 0, "=pet-life")
  return d, L, need
end
local function ready() T.set("holdUntil", 0) T.set("practised", -1e9, "=pet-life") end

T.case("tricks are learned", function()
  local d, L, need = life()
  local sit = L.tricks[1]
  T.ok("ten tricks", #L.tricks == 10, #L.tricks)
  T.near("a new trick works in 20 of 100", L.skill(sit), 20)
  luck(.5)
  T.mark() T.press("Trick: Sit") T.ok("at first it does not understand", T.told("does not understand"), T.notices())
  for _ = 1, 19 do ready() L.trick(sit, true) end
  T.near("after 20 tries with a treat: 95 %", L.skill(sit), 95)
  T.ok("which took 20 treats", need.treats == 10, need.treats)
  ready() T.mark() T.press("Trick: Sit") T.wait(3200)
  T.ok("now it sits", T.told("sit") and T.says("How well: Sit") == "95 %", T.says("How well: Sit"))
  T.ok("kept for the next start", vh.store.get("tricks").sit == 95, vh.store.get("tricks").sit)
  ready() L.trick(L.tricks[2], false) T.near("without a treat one more each time", L.skill(L.tricks[2]), 21)
  need.treats = 0 ready() T.mark() L.trick(L.tricks[2], true) T.ok("no treats left", T.told("treats are gone"), T.notices())
  T.purse(100) T.press("Buy ten treats") T.ok("ten treats for $20", need.treats == 10 and vh.cash() == 80, vh.cash())
end)

T.case("a trick this game does not show", function()
  local d, L, need = life()
  posing = false luck(0)
  local up = L.tricks[10]
  T.later(function() local f = T.need("failed", "=stage") f[up[3]] = nil vh.store.set("stage.poses", f) T.need("tricksPage")() end)
  for _ = 1, 3 do ready() L.trick(up, true) T.wait(6400) end
  T.ok("said openly and off the list", #L.missing() == 1 and L.missing()[1] == up[2] and T.row("Trick: " .. up[2]) == nil, table.concat(L.missing(), ", "))
  T.ok("the treats come back, nothing counted", need.treats == 30 and L.skill(up) == 20, need.treats)
end)

T.case("hunger, thirst and exercise", function()
  local d, L, need = life()
  for _ = 1, 60 do L.step(vh.ticks()) end
  T.near("a minute costs 1 % of food", need.food, 99, .1) T.near("and more water", need.water, 98.7, .1) T.ok("standing about bores it", need.walk < 99, need.walk)
  local walk = need.walk put(d, 10, 0) L.step(vh.ticks()) T.ok("running does it good", need.walk > walk, need.walk)
  need.food = 5 T.set("bond", 0) T.set("bondAt", vh.ticks() + 600000)
  T.ok("hungry it hears you in 35 of 100", L.chance() == 35, L.chance()) T.set("bond", 100) T.ok("as a friend in 85", L.chance() == 85, L.chance())
  luck(.95) T.mark() T.press("Fetch") T.ok("it does not run", not says("fetching") and T.told("It is hungry"), T.notices())
  T.mark() T.press("Feed it") T.ok("a bowl, and it is full", need.food == 100 and need.portions == 4 and T.told("eats"), need.portions) T.wait(600) T.shot("bowl")
  need.water = 3 ready() T.press("Give it water") T.ok("water", need.water == 100, need.water)
  need.portions = 0 ready() T.mark() T.press("Feed it") T.ok("nothing left", T.told("dog food is gone"), T.notices())
  need.food = 20 T.press("Send home") L.step(vh.ticks()) T.ok("at home there is a full bowl", need.food > 20, need.food)
end)

T.case("a nose for something real", function()
  local d, L = life()
  T.purse(100) T.set("bondAt", vh.ticks() + 600000)
  L.search("wallet") T.wait(200)
  local h = L.hunt()
  T.ok("it has a trail", h ~= nil and says("leads you"), T.says("Your dog")) if not h then return end
  local far = math.sqrt(h.at.x ^ 2 + h.at.y ^ 2) T.ok("60 to 110 m away", far > 55 and far < 115, string.format("%.0f m", far))
  put(d, 40, 0) L.step(vh.ticks()) T.ok("it waits for you", h.sat == true) put(d, 5, 0) L.step(vh.ticks()) T.ok("and goes on when you come", h.sat == false)
  put(d, h.at.x, h.at.y) put(me(), h.at.x + 3, h.at.y) L.step(vh.ticks()) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(100)
  local n, i = T.sent("income")
  T.ok("a wallet, $20 to $120, told as income", vh.cash() >= 120 and vh.cash() <= 220 and n == 1 and i.sum == vh.cash() - 100 and i.kind == "prize", vh.cash())
  T.ok("back at your heel", says("is at your heel") and L.hunt() == nil, T.says("Your dog"))
  T.mark() T.press("Search") T.ok("not again for 15 minutes", T.told("nothing in the air"), T.notices())
  T.set("nextHunt", 0, "=pet-life") T.purse(0) L.search("packet") T.wait(200) h = L.hunt() put(d, h.at.x, h.at.y) put(me(), h.at.x, h.at.y) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(1700)
  local m, loot = T.sent("loot") T.ok("a packet nobody buys: half its value", m == 1 and vh.cash() == loot.value // 2 and T.sent("income") == 1, vh.cash())
  T.set("nextHunt", 0, "=pet-life") T.purse(0) L.search("packet") T.wait(200) h = L.hunt() put(d, h.at.x, h.at.y) put(me(), h.at.x, h.at.y) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(100)
  m, loot = T.sent("loot") T.emit("loot_taken", {id = loot.id}) T.wait(1700) T.ok("Backroom takes it: no money twice", vh.cash() == 0 and T.told("Backroom knows"), T.notices())
  T.set("nextHunt", 0, "=pet-life") L.search("person") T.wait(200) h = L.hunt() put(d, h.at.x, h.at.y) put(me(), h.at.x, h.at.y) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(400)
  T.ok("a missing person sits there", T.need("people", "=stage")[1] ~= nil, #T.need("people", "=stage")) T.shot("missing")
  T.press("Search") T.need("S", "=pet-life").clear("test", "now")
end)

T.case("a trail for the police", function()
  local d, L = life()
  T.emit("dog_trail", {x = 50, y = 0, z = 5, from = "police-duty"}) T.wait(100)
  local h = L.hunt() T.ok("it takes it up", h ~= nil and h.kind == "trail" and says("leads you"), T.says("Your dog")) if not h then return end
  put(d, 50, 0) put(me(), 48, 0) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(100)
  local n, v = T.sent("dog_trail_done") T.ok("and says when it is there", n == 1 and v.ok and v.from == "police-duty", n)
  T.press("Send home") T.mark() T.emit("dog_trail", {x = 1, y = 2, from = "police-duty"}) T.wait(100)
  n, v = T.sent("dog_trail_done") T.ok("without a dog: no at once", n == 1 and v.ok == false, n)
end)

T.case("it watches", function()
  local d, L = life()
  local armed, foe = false, person(12, 0)
  T.fakeVh("weapon", function() return armed and 0x1B06D571 or 0 end) T.fakeVh("story_person", function() return false end)
  T.fake("PED::GET_PED_RELATIONSHIP_GROUP_HASH", function(p) return p == foe and 2 or 1 end)
  near = {foe} T.set("warnedAt", -1e9, "=pet-life")
  T.mark() L.step(vh.ticks()) T.ok("nobody armed: quiet", not T.told("growls"), T.notices())
  armed = true L.step(vh.ticks()) T.ok("a stranger with a weapon: it growls", T.told("12 m away"), T.notices())
  T.mark() T.set("warnedAt", -1e9, "=pet-life") L.step(vh.ticks()) T.ok("once for each", not T.told("growls"), T.notices())
  T.mark() T.press("Send home") L.step(vh.ticks()) T.wait(100) local n, v = T.sent("dog_home") T.ok("at home it watches the home", n >= 1 and v.on == true, n)
  T.press("Call my dog") T.wait(100) T.mark() L.step(vh.ticks()) T.wait(100) n, v = T.sent("dog_home") T.ok("with you it does not", n == 1 and v.on == false, n)
end)

T.case("hurt, and the animal clinic", function()
  local d, L = life()
  T.purse(1000)
  dead[id(d)] = true T.mark() tick()
  T.ok("shot it needs a day", L.hurt() and T.told("badly hurt") and says("is hurt"), T.says("Your dog"))
  T.mark() T.press("Call my dog") T.ok("it cannot come", dog() == nil and T.told("animal clinic"), T.notices())
  T.mark() T.press("At the animal clinic") T.ok("the way there", T.sent("guide_to") == 1 and vh.cash() == 1000, T.notices())
  local c = T.need("CLINIC", "=pet-life") put(me(), c.x + 5, c.y) T.press("At the animal clinic") T.ok("$250 and it is well", vh.cash() == 750 and not L.hurt(), vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 250, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  L.injure() day = day + 1 T.ok("or a game day later", not L.hurt()) put(me(), 0, 0)
  T.press("Call my dog") T.wait(100) gone[id(dog())] = true T.set("hurtTill", 0, "=pet-life") tick() T.ok("a load is no injury", not L.hurt())
end)

T.case("a cat at home", function()
  local d, L = life()
  local was, homes = L.cat(), T.need("homes", "=pet-life") T.set("cat", nil, "=pet-life") T.need("tricksPage")()
  T.later(function() T.set("cat", was, "=pet-life") vh.store.set("cat", was) T.set("homes", homes, "=pet-life") T.need("tricksPage")() end)
  T.set("homes", {}, "=pet-life") T.purse(500) T.mark() T.press("Take in a cat") T.ok("not in the street", L.cat() == nil and T.told("needs a home"), T.notices())
  T.emit("places", {from = "Homes", list = {{name = "For sale: villa", x = 500, y = 0}, {name = "Flat", x = 3, y = 0}}}) T.wait(100)
  T.press("Take in a cat") T.ok("at your door, $180", L.cat() ~= nil and vh.cash() == 320, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 180, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.set("pussAt", -1e9, "=pet-life") L.step(vh.ticks()) T.wait(500)
  T.ok("it is there", L.puss() ~= nil and T.says("Your cat"):find("is here") ~= nil, T.says("Your cat")) T.shot("cat")
  T.mark() put(me(), 100, 0) L.step(vh.ticks()) T.ok("you leave, it stays behind", L.puss() == nil, T.says("Your cat")) put(me(), 0, 0)
  T.press("Give the cat away") T.ok("given away", L.cat() == nil and T.says("Your cat") == "none", T.says("Your cat"))
end)

T.case("what the others hear", function()
  life()
  T.mark() T.emit("with_ask", {}) T.wait(100) local n, w = T.sent("with") T.ok("one dog, one seat", n == 1 and w.kind == "pet" and w.n == 1 and w.seats == 1, n)
  T.toggle("Carries what it finds (in testing)", true)
  local held, freed T.fake("ENTITY::ATTACH_ENTITY_TO_ENTITY", function(_, b) held = b end)
  local delete = vh.delete T.fakeVh("delete", function(e) freed = e return delete(e) end)
  T.need("C", "=pet-life").carry() T.wait(600)
  T.ok("the wallet hangs at the dog", held == dog() and T.get("carried") ~= nil, tostring(held))
  T.need("letGo")() T.ok("and is taken away again", freed ~= nil and T.get("carried") == nil, tostring(freed))
end)

T.case("a real dog", function()
  local delete, dogNow = vh.delete, nil
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  T.later(function() if dog() then T.need("sendHome")() end end)
  T.toggle("Defends me", false) T.toggle("Finds lost money when fetching", false)
  T.press("Call my dog")
  dogNow = dog()
  T.ok("it is there", dogNow ~= nil and vh.native("ENTITY::DOES_ENTITY_EXIST", dogNow), T.notices())
  local function off() return T.need("dist")(vh.native("ENTITY::GET_ENTITY_COORDS", dogNow, true), vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)) end
  T.wait(2500)
  T.game("it stands beside you", off() < 6, string.format("%.1f m away", off()))
  vh.native("ENTITY::SET_ENTITY_COORDS", dogNow, vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.0, y = 3.5, z = 0.0}), false, false, false, false, -1.0)   -- in front of you for the picture
  T.wait(400)
  T.shot("dog")
  local S, seen = T.need("S", "=pet-life"), 0
  for _, t in ipairs(T.need("L").tricks) do                   -- every posture once, with a picture: does this game show it?
    local ok
    T.need("C", "=pet-life").hold(8000)
    S.pose(dogNow, t[3], function(_, v) ok = v end)
    T.till(7000, function() return ok ~= nil end)
    if ok then seen = seen + 1 T.shot("trick " .. t[2]) end
    T.value("trick " .. t[2], ok == true and "seen" or "not shown")
  end
  T.game("the game shows its tricks", seen >= 5, seen .. " of 10")
  T.press("Heel (follow me)")
  T.press("Fetch")
  T.game("fetch: it runs off", T.till(9000, function() return off() > 8 end), string.format("%.1f m away", off()))
  T.press("Heel (follow me)")
  T.game("heel: it comes back", T.till(12000, function() return off() < 6 end), string.format("%.1f m away", off()))
end)
