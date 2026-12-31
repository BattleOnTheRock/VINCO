-- Test of Pet dog (docs/mod-tests.md): every order, riding along, defending you, lost money, getting lost, dying and coming back.
local FOLLOW, FIGHT, STILL, WANDER, LEAVE = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_COMBAT_PED", "TASK::TASK_STAND_STILL", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_LEAVE_ANY_VEHICLE"
local SEAT, MOVE = "PED::SET_PED_INTO_VEHICLE", "ENTITY::SET_ENTITY_COORDS"

-- The stage. People, dogs and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case.
-- Where they are, what they sit in and who is dead is the test's word, so nobody has to walk; tasks and teleports are only noted.
local at, sits, dead, gone, let, taken, near, did, got, aim, heading
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.till(400, function() return T.get("nextTick") > 0 end) T.wait(ms or 100) end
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
  put(d, 12, 0) T.mark() tick() T.till(1500, function() return T.called(FOLLOW) >= 1 end)      -- a slow picture of the game in between: 2026-12-26
  T.ok("12 m behind: told to follow again", T.called(FOLLOW) >= 1 and (T.says("Distance") == "12 m" or T.says("Distance") == "13 yd"), T.says("Distance"))
  put(d, 100, 0) T.mark() tick()
  T.ok("100 m behind: beside you again", T.called(MOVE) == 1 and math.abs(did[MOVE].x) < 3 and math.abs(did[MOVE].y) < 3, T.says("Distance"))
  T.mark() T.key("Stay / follow again") T.wait(100)
  T.ok("the key: it stays", T.called(STILL) == 1 and says("stays") and T.told("stay"), T.says("Your dog"))
  put(d, 100, 0) T.mark() tick(300)
  T.ok("while it stays nobody fetches it", T.called(MOVE) == 0 and T.called(FOLLOW) == 0, T.says("Distance"))
  T.key("Stay / follow again")
  T.ok("the key again: it follows", says("is at your heel") and T.called(FOLLOW) >= 1, T.says("Your dog"))
end)

T.case("somebody asks the dog: it turns, growls and says so", function()
  local d = called()
  put(d, 3, 0) T.mark()
  T.emit("dog_alert", {from = "test", x = 30, y = 30, z = 5}) T.wait(120)
  local TURN = "TASK::TASK_TURN_PED_TO_FACE_COORD"
  T.ok("it turns there", T.called(TURN) == 1) local _, v = T.sent("dog_alerted")
  T.ok("and answers", v ~= nil and v.from == "test" and type(v.name) == "string") T.wait(4500)
  put(d, 40, 0) T.mark() T.emit("dog_alert", {from = "test", x = 30, y = 30, z = 5}) T.wait(120)
  T.ok("not from far away", T.called(TURN) == 0)
  put(d, 3, 0) T.mark() T.emit("dog_alert", {from = "test"}) T.wait(120) T.ok("nothing without a place", T.called(TURN) == 0)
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

T.case("still getting up from a trick", function()
  local d = called() T.toggle("Finds lost money when fetching", false) T.set("bondAt", vh.ticks() + 600000)
  local fast = 0 T.fake("ENTITY::GET_ENTITY_SPEED", function() return fast end)
  local function later() T.need("fetchTo").asked = vh.ticks() - 2600 tick() end
  T.press("Fetch") put(d, 0, 2) T.mark() tick() T.ok("not at once", T.called(FOLLOW) == 0, T.called(FOLLOW))
  later() T.ok("it stands about: told again", T.called(FOLLOW) == 1 and did[FOLLOW][3].y == 25 and says("is off fetching"), T.called(FOLLOW))
  fast = 4 T.mark() later() T.ok("it runs: not again", T.called(FOLLOW) == 0, T.called(FOLLOW))
  fast = 0 later() later() T.mark() later() T.ok("three times at most", T.called(FOLLOW) == 0, T.called(FOLLOW))
  T.set("fetchUntil", 0) tick() T.ok("then it comes back", says("is at your heel"), T.says("Your dog"))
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
  aim = a T.till(1500, function() return T.get("target") == a end) aim = nil
  T.key("Get my target") T.till(1500, function() return T.called(FIGHT) >= 1 end)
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
  dead = {} put(d, 1, 0) aim = b T.wait(100) aim = nil T.fakeVh("story_person", function(e) return e == b end) T.mark() T.press("Get my target")
  T.ok("nobody of the story", T.told("not this person") and T.called(FIGHT) == 0 and says("is at your heel"), T.effects())
  T.fakeVh("story_person", function(e) if e == b then return true, "mod" end return false end) T.mark() T.press("Get my target")
  T.ok("but somebody another mod made, a bounty for one", T.called(FIGHT) == 1 and says("goes for your target"), T.effects())
end)

T.case("it defends you", function()
  local d = called()
  local foe = person(8, 0)
  near = {foe} T.till(3000, function() tick() return did.radius == 25 end)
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
  T.emit("apart", {from = "hospital", on = true, why = "hospital"}) T.wait(60) T.toggle("Rides in my car", true) T.mark() tick() T.ok("not in an ambulance", T.called(SEAT) == 0, T.effects())
  T.emit("apart", {from = "hospital", on = false}) T.wait(60) tick()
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

T.case("a load, a mission, a cell", function()
  local d = called()
  T.later(function() for _, k in ipairs({"cell", "cellHad", "cellBack"}) do T.set(k, false) end end)
  gone[id(d)] = true T.mark() tick()
  T.ok("a load took it: nobody says it is hurt", dog() == nil and not T.told("is hurt") and T.told("is back at home"), T.notices())
  T.toggle("Bring my dog along after a load too", true) T.fakeVh("mission", function() return true end)
  T.set("broughtAt", vh.ticks() - 20000) tick() T.ok("in a mission nobody is brought", dog() == nil, T.says("Your dog"))
  T.fakeVh("mission", function() return false end) T.set("broughtAt", vh.ticks() - 20000) tick() T.ok("after it the dog is there", dog() ~= nil, T.says("Your dog"))
  d = dog() gone[id(d)] = true T.mark() tick() T.ok("it comes by itself: a load is not even told", not T.told("at home") and not T.told("is hurt"), T.notices())
  T.set("broughtAt", vh.ticks() - 20000) tick() d = dog() if not T.ok("there again", d ~= nil) then return end
  T.emit("custody", "x") T.emit("custody", {on = false}) T.wait(60) T.ok("still with you", dog() == d)
  T.mark() T.emit("custody", {on = true, place = "prison"}) T.wait(60)
  local n, w = T.sent("with")
  T.ok("prison: no dog in a cell", dog() == nil and T.told("went home") and T.called(WANDER) == 1 and n >= 1 and w.n == 0, T.effects())
  T.set("broughtAt", vh.ticks() - 20000) tick() T.ok("and it is not brought there", dog() == nil, T.says("Your dog"))
  T.mark() T.press("Call my dog") T.ok("nor called: it says why", dog() == nil and T.told("cannot come into a cell"), T.notices())
  T.toggle("Bring my dog along after a load too", false)
  T.emit("custody", {on = false}) T.wait(60) tick() T.ok("out again: not in the same second", dog() == nil, T.says("Your dog"))
  T.set("broughtAt", vh.ticks() - 20000) tick() T.ok("but then it is back, also without the switch", dog() ~= nil and says("is at your heel"), T.says("Your dog"))
  T.press("Send home") T.set("broughtAt", vh.ticks() - 20000) tick() T.ok("once: sent home it stays there", dog() == nil, T.says("Your dog"))
  T.emit("came_back", {x = 0, y = 0, z = 0}) T.emit("came_back", "x") T.emit("came_back", {x = 0, y = 0, z = 0, with = {"partner"}}) T.wait(60) T.set("broughtAt", vh.ticks() - 20000) tick()
  T.ok("Come back here took you back without it: it stays at home", dog() == nil and T.get("cellBack") == false, T.says("Your dog"))
  T.emit("came_back", {x = 0, y = 0, z = 0, with = {"partner", "pet"}}) T.wait(60) T.ok("it was with you there: not in the same second", dog() == nil and T.get("cellBack") == true, "")
  T.till(6000, function() tick() return dog() ~= nil end) T.ok("and it is at your heel again", dog() ~= nil and says("is at your heel"), T.says("Your dog"))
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
  do local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.set("nextHunt", 0, "=pet-life") L.search("packet") T.wait(200) h = L.hunt() put(d, h.at.x, h.at.y) put(me(), h.at.x, h.at.y) h.there = -1e9 T.mark() L.step(vh.ticks()) T.wait(1700) loot = select(2, T.sent("loot")) T.ok("a full wallet: into the account", vh.bank() == bank + loot.value // 2, vh.bank() - bank) T.fakeVh("cash_add", nil) end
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
  T.emit("dog_trail", {x = 300, y = 0, z = 5, from = "cases"}) T.wait(100) T.ok("another trail", L.hunt() ~= nil and says("leads you"), T.says("Your dog"))
  T.mark() T.emit("player_spawned", {}) T.wait(100) n, v = T.sent("dog_trail_done")
  T.ok("you died on the way: the trail is over, and it is said", L.hunt() == nil and n == 1 and v.ok == false and v.from == "cases", n)
  T.ok("and the dog is at your heel again, not leading you for good", says("is at your heel") and T.need("mode") == "follow", T.says("Your dog"))
  T.press("Send home") T.mark() T.emit("dog_trail", {x = 1, y = 2, from = "police-duty"}) T.wait(100)
  n, v = T.sent("dog_trail_done") T.ok("without a dog: no at once", n == 1 and v.ok == false, n)
end)

T.case("at work for the police", function()
  local d = life() local K = T.need("K") T.later(function() K.stop() end)
  local poses = {} local S = T.need("S", "=pet-work") local pose = S.pose S.pose = function(_, name) poses[#poses + 1] = name end T.later(function() S.pose = pose end)
  local who = person(20, 0) near = {who} put(who, 20, 0) put(d, 0, 0) did = {}
  T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(...) did.go = {...} end)
  local function work(what, o) T.mark() local v = {from = "police-duty", what = what, who = id(who), x = 20, y = 0, z = 5} for k, x in pairs(o or {}) do v[k] = x end T.emit("dog_work", v) T.wait(60) end
  local function answered() local times, v = T.sent("dog_worked") return times == 1 and v or nil end
  local t = vh.ticks() local function step(ms) t = t + ms K.step(t) T.wait(30) end
  work("hold") T.ok("it runs after them", T.sent("dog_working") == 1 and did[FOLLOW] and did[FOLLOW][1] == d and did[FOLLOW][2] == who and says("is at work") and answered() == nil, T.says("Your dog"))
  put(d, 16.5, 0) step(1000) T.ok("3.5 m: not there yet", answered() == nil) put(d, 17.5, 0) step(1000) local v = answered() T.ok("there: it growls, and says so", v ~= nil and v.ok == true and v.what == "hold" and poses[#poses] == "dog_growl", poses[#poses])
  T.ok("it bites nobody", did[FIGHT] == nil) step(11000) T.ok("it stays a moment", K.on()) step(2000) T.ok("and comes back, without a second answer", not K.on() and says("is at your heel") and answered() ~= nil, T.says("Your dog"))
  for _, k in ipairs({{true, "dog_growl"}, {false, "dog_sit"}}) do
    put(d, 0, 0) poses, t = {}, vh.ticks() work("sniff", {there = k[1]}) T.ok("sniffing: it goes there", did.go ~= nil and K.on()) put(d, 19, 0) step(1000) T.ok("it sniffs", poses[1] == "dog_sniff" and answered() == nil) step(3600) v = answered()
    T.ok(k[1] and "something: it growls" or "nothing: it sits down", v ~= nil and v.ok and v.found == k[1] and poses[2] == k[2], poses[2]) step(4100) T.ok("then back to you", not K.on())
  end
  put(d, 0, 0) t = vh.ticks() work("hold") step(16000) v = answered() T.ok("15 s and not there: it gives up", v ~= nil and v.ok == false and not K.on())
  work("hold") gone[id(who)] = true step(1000) v = answered() T.ok("they are gone", v ~= nil and v.ok == false) gone = {}
  work("hold") T.press("Heel (follow me)") T.wait(60) step(1000) v = answered() T.ok("your own order counts more", v ~= nil and v.ok == false and says("is at your heel"))
  work("hold") T.emit("dog_work_off", {from = "somebody"}) T.wait(60) T.ok("only who asked may call it off", K.on()) T.emit("dog_work_off", {from = "police-duty"}) T.wait(60) T.ok("called off", not K.on())
  work("hold") T.emit("player_spawned", {}) T.wait(60) T.ok("a load", not K.on())
  local function no(name) v = answered() T.ok(name, v ~= nil and v.ok == false and not K.on() and T.sent("dog_working") == 0) end
  work("hold", {who = "nobody"}) no("somebody it cannot find") put(who, 61, 0) work("hold") no("61 m away") put(who, 20, 0)
  sits[id(me())] = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) work("hold") no("you sit in a car") sits = {}
  work("bite") T.ok("no other work", T.sent("dog_worked") == 0 and not K.on()) T.press("Send home") work("hold") no("no dog")
end)

T.case("it watches", function()
  local d, L = life()
  local armed, foe = false, person(12, 0)
  T.fakeVh("weapon", function() return armed and 0x1B06D571 or 0 end) T.fakeVh("story_person", function() return false end)
  T.fake("PED::GET_PED_RELATIONSHIP_GROUP_HASH", function(p) return p == foe and 2 or 1 end)
  near = {foe} T.set("warnedAt", -1e9, "=pet-life")
  T.mark() L.step(vh.ticks()) T.ok("nobody armed: quiet", not T.told("growls"), T.notices())
  armed = true L.step(vh.ticks()) T.ok("a stranger with a weapon: it growls", (T.told("12 m away") or T.told("13 yd away")), T.notices())
  T.mark() T.set("warnedAt", -1e9, "=pet-life") L.step(vh.ticks()) T.ok("once for each", not T.told("growls"), T.notices())
  T.mark() T.press("Send home") L.step(vh.ticks()) T.wait(100) local n, v = T.sent("dog_home") T.ok("at home it watches the home", n >= 1 and v.on == true, n)
  T.mark() T.press("Call my dog") T.wait(100) L.step(vh.ticks()) T.wait(100) n, v = T.sent("dog_home") T.ok("with you it does not", n >= 1 and v.on == false, n)      -- the mod's own second may have told it already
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
  for _ = 1, 3 do                                             -- the game sometimes says yes to a new animal and gives none (2026-12-26): it comes at the next try
    if not L.puss() then T.set("pussAt", -1e9, "=pet-life") L.step(vh.ticks()) T.till(2500, function() return L.puss() ~= nil end) end
  end
  T.ok("it is there", L.puss() ~= nil and T.says("Your cat"):find("is here") ~= nil, T.says("Your cat")) T.shot("cat")
  if L.puss() then
    local p = T.panel() T.mark() T.ok("the key beside it", p ~= nil and p.text == "Stroke the cat", p and p.text) T.answer("use") T.wait(60)
    T.ok("stroked: it purrs, and you are calmer", T.sent("calm") == 1 and T.told("purrs"), T.notices())
    T.mark() T.answer("use") T.wait(60) T.ok("not again at once", T.sent("calm") == 0, T.sent("calm"))
    T.wait(2500) L.puss().stroked = vh.ticks() - 61000 T.mark() T.answer("use") T.wait(60) T.ok("but a minute later", T.sent("calm") == 1 and T.told("purrs"), T.sent("calm"))
  end
  T.mark() put(me(), 100, 0) L.step(vh.ticks()) T.ok("you leave, it stays behind", L.puss() == nil, T.says("Your cat")) put(me(), 0, 0)
  T.press("Give the cat away") T.ok("given away", L.cat() == nil and T.says("Your cat") == "none", T.says("Your cat"))
end)

T.case("the cat, the bag and an older save", function()                -- how a load is told and asked about: better-life/parts/car-trade/test.lua
  local d, L, need = life() local R = L.receipts
  local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  local was, homes = L.cat(), T.need("homes", "=pet-life") T.set("cat", nil, "=pet-life") T.need("tricksPage")()
  T.later(function() T.set("cat", was, "=pet-life") vh.store.set("cat", was) T.set("homes", homes, "=pet-life") T.need("tricksPage")() end)
  T.emit("places", {from = "Homes", list = {{name = "Flat", x = 3, y = 0}}}) T.wait(100) T.purse(500) need.portions = 2
  L.buyFood() L.adoptCat() T.wait(50) T.ok("both written down", #R.list == 2 and need.portions == 12 and L.cat() ~= nil, #R.list .. " entries")
  undo(2) T.ok("undone: no cat, the food stays", L.cat() == nil and need.portions == 12, need.portions) undo() T.ok("and the food", need.portions == 2 and #R.list == 0, need.portions)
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
  T.need("C", "=pet-life").carry() T.wait(600) freed = nil T.mark()
  T.need("P").stop() T.need("L").stop() T.need("letGo")() T.need("sendHome")() T.wait(100)                      -- the four steps of vh.on_stop
  local k, v = T.sent("with")
  T.ok("the mod is switched off with the dog out and a find in its mouth: both are gone, and the others hear it", dog() == nil and freed ~= nil and T.get("carried") == nil and k >= 1 and v.n == 0, tostring(k))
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
    if ok then seen = seen + 1 T.wait(2500) T.shot("trick " .. t[2]) end      -- it needs a moment to get into it
    T.value("trick " .. t[2], ok == true and (S.runs(dogNow, t[3]) and "seen, still in it after 2.5 s" or "seen, out of it after 2.5 s") or "not shown")
  end
  T.game("the game shows its tricks", seen >= 5, seen .. " of 10")
  local cfg = T.need("cfg") local guards = cfg.guard cfg.guard = false T.later(function() cfg.guard = guards end)      -- on 2026-12-25 somebody hit you just then, and it defended you
  T.press("Heel (follow me)")
  T.press("Fetch")
  T.game("fetch: it runs off", T.till(16000, function() return off() > 8 end), string.format("%.1f m away", off()))
  T.press("Heel (follow me)")
  T.game("heel: it comes back", T.till(12000, function() return off() < 6 end), string.format("%.1f m away", off()))
end)

-- The ball and its own ways (play.lua): the postures and the clock are the test's word.
local ATTACH, GO, RUN = "ENTITY::ATTACH_ENTITY_TO_ENTITY", "TASK::TASK_GO_TO_COORD_ANY_MEANS", "TASK::TASK_GO_TO_ENTITY"
local function play()
  local d, c, P, S = life(), {hour = 12, rain = 0.0, poses = {}}, T.need("P"), T.need("S", "=pet-play")
  d = dog() c.P = P
  local was = {} for k, f in pairs({hour = function() return c.hour end, pose = function(_, name) c.poses[#c.poses + 1] = name end, still = function() end, canPose = function() return true end, runs = function() return true end,
    things = function(list) c.things = list return {} end, strike = function() c.struck = true end}) do was[k], S[k] = S[k], f end
  T.later(function() P.stop() for k, f in pairs(was) do S[k] = f end end)
  c.ball = vh.spawn_object(vh.find_model("prop_am_baseball_ball_01a"), {x = 0, y = 0, z = 5}, 0) or vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 0, y = 0, z = 5}, 0)
  local real = vh.delete T.later(function() real(c.ball) end) put(c.ball, 0, 0)
  T.fakeVh("spawn_object", function() return c.ball end) T.fakeVh("delete", function(e) c.gone = e return true end)
  for _, t in ipairs({GO, RUN, "ENTITY::DETACH_ENTITY", "ENTITY::SET_ENTITY_VELOCITY", "ENTITY::SET_ENTITY_COLLISION", "ENTITY::FREEZE_ENTITY_POSITION"}) do T.fake(t, nil) end
  T.fake(ATTACH, function(_, b) c.mouth = b end) T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true) T.fake("MISC::GET_RAIN_LEVEL", function() return c.rain end) T.fake("ENTITY::IS_ENTITY_IN_WATER", false) T.fake("PED::IS_PED_SHOOTING", function() return c.shot == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return c.speed or 0 end)
  for k, v in pairs({wet = 0, dried = 0, idleAt = 0, frightAt = -1e9}) do T.set(k, v, "=pet-play") end
  function c.said(name) for _, x in ipairs(c.poses) do if x == name then return true end end return false end
  return c, d
end
T.case("the ball: thrown, fetched, dropped, thrown again", function()
  local c, d = play() T.need("L").need().walk = 50
  T.mark() T.press("Throw the ball") T.wait(100) T.ok("it flies", c.P.state() == "fly" and says("is after the ball") and T.called("ENTITY::SET_ENTITY_VELOCITY") == 1, c.P.state())
  T.wait(2300) T.ok("it did not fly here: it lies 16 m ahead, the dog runs", c.P.state() == "run" and math.abs(at[id(c.ball)].y - 16) < .1 and T.called(GO) >= 1, at[id(c.ball)].y)
  put(d, 0, 15) T.wait(1100) T.ok("into its mouth", c.P.state() == "back" and id(c.mouth) == id(d), c.P.state()) put(d, 0, 2) T.wait(1100) T.ok("dropped before you", c.P.state() == "here" and at[id(c.ball)].y < 2 and says("is at your heel"), c.P.state())
  T.ok("exercise for it", T.need("L").need().walk > 57, T.need("L").need().walk) local p = T.panel() T.ok("the key beside the ball", p and p.text == "Throw the ball again", p and p.text) T.answer("use") T.wait(100) T.ok("again", c.P.state() == "fly", c.P.state())
  T.press("Heel (follow me)") T.wait(1100) T.ok("an order ends it", c.P.state() == nil and c.gone == c.ball)
  T.mark() sits[id(me())] = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) T.press("Throw the ball") T.ok("not from the car", T.told("get out of the car") and not c.P.playing(), T.notices()) sits[id(me())] = nil
end)
T.case("its own ways: off, then sitting around, rain and shots", function()
  local c, d = play() put(d, 1, 0) c.shot = true T.wait(600) T.ok("switched off: nothing", #c.poses == 0) c.shot = false
  T.set("leanAt", 0, "=pet-play") T.emit("body", "x") T.emit("body", {on = true, stress = 80}) T.mark()
  T.toggle("Has its own ways (in testing)", true) T.wait(23500) T.ok("you stand around: it does something", #c.poses >= 1, table.concat(c.poses, " "))
  do local k, v = T.sent("calm") T.ok("your nerves are frayed: it sits down beside you, and that calms", c.said("dog_sit") and k == 1 and v.by == 0.05 and T.told("sits down beside you") and T.get("leanAt", "=pet-play") > vh.ticks() + 200000, table.concat(c.poses, " ") .. " " .. tostring(k)) end
  T.mark() put(me(), 5, 0) T.wait(1200) T.ok("you walk on: it comes", T.called(FOLLOW) >= 1)
  c.rain = 0.8 T.wait(21500) put(me(), 9, 0) c.rain = 0.0 for i = 1, 8 do put(me(), 9 + 3 * i, 0) put(d, 8 + 3 * i, 0) T.wait(1000) end T.ok("after the rain it rolls itself dry", c.said("dog_roll") and T.told("rolls itself dry"), table.concat(c.poses, " "))
  T.set("holdUntil", 0) T.set("bond", 10) T.mark() c.shot = true T.wait(500) c.shot = false T.ok("shots, and it hardly knows you: it runs", T.told("frightened") and T.called(GO) >= 1, T.notices()) T.mark() T.wait(13500) T.ok("and comes back", T.told("comes back to you"), T.notices())
  T.set("frightAt", -1e9, "=pet-play") T.set("holdUntil", 0) T.set("bond", 60) T.mark() c.shot = true T.wait(500) c.shot = false T.ok("trusting you it ducks", T.told("ducks") and T.called(GO) == 0, T.notices())
  T.set("frightAt", -1e9, "=pet-play") T.set("holdUntil", 0) T.set("bond", 95) T.mark() c.shot = true T.wait(500) c.shot = false T.ok("a best friend growls", c.said("dog_growl") and not T.told("frightened"))
end)
T.case("its own ways: the car, and sleeping at home", function()
  local c, d = play() T.toggle("Has its own ways (in testing)", true) T.toggle("Rides in my car", true)
  local v = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) put(v, 0, 0) put(d, 12, 0) sits[id(me())] = v T.mark() tick() T.ok("it runs to the car first", T.called(RUN) == 1 and not sits[id(d)]) put(d, 2, 0) tick() T.ok("then it is in", sits[id(d)] == v)
  sits[id(d)] = nil put(d, 12, 0) c.speed = 12 tick() T.ok("you drive off: in at once", sits[id(d)] == v) sits[id(me())], sits[id(d)], c.speed = nil, nil, 0 tick()
  local homes = T.get("homes", "=pet-life") T.later(function() T.set("homes", homes, "=pet-life") end) T.emit("places", {from = "Homes", list = {{name = "Flat", x = 3, y = 0}}}) c.hour = 23 put(d, 1, 0) put(me(), 0, 0) T.set("holdUntil", 0) T.mark() T.wait(19000)
  T.ok("at home at night it sleeps on its bed", c.P.asleep() and c.said("dog_sleep") and c.things and c.things[1].model == "prop_am_dog_bed_01a", T.notices()) put(me(), 30, 0) T.mark() T.wait(1200) T.ok("you go, it comes along", not c.P.asleep() and c.struck and T.called(FOLLOW) >= 1)
end)
T.case("the ball in the game", function()                    -- does it fly, how far, and where does it hang at the mouth
  local p = me() local function there(x, y, z) return vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", p, {x = x, y = y, z = z}) end
  for _, m in ipairs(T.need("P").models) do T.game("known: " .. m, vh.find_model(m) ~= nil) end
  local e = vh.spawn_object(vh.find_model("prop_am_baseball_ball_01a"), there(0, 1, 1), 0) if not e then return T.game("the game makes a ball", false) end T.later(function() vh.delete(e) end)
  local from, h = vh.native("ENTITY::GET_ENTITY_COORDS", e, true), vh.native("ENTITY::GET_ENTITY_HEADING", p) vh.native("ENTITY::FREEZE_ENTITY_POSITION", e, false) vh.native("ENTITY::SET_ENTITY_VELOCITY", e, {x = -math.sin(h) * 13, y = math.cos(h) * 13, z = 6.0}) T.wait(400) T.shot("pet-ball-flies") T.wait(1600)
  local to = vh.native("ENTITY::GET_ENTITY_COORDS", e, true) T.value("the ball flew", string.format("%.1f m, %.1f m down", math.sqrt((to.x - from.x) ^ 2 + (to.y - from.y) ^ 2), from.z - to.z))
  local d = vh.spawn_ped(vh.find_model("crm_dog_retrieverlabrador_m_00"), there(1.2, 3, 0), h + 1.6) if not d then return T.game("a dog", false) end T.later(function() vh.delete(d) end) T.wait(800) vh.native("ENTITY::SET_ENTITY_COLLISION", e, false, false, false)
  for i, o in ipairs({{0.55, 0.25}, {0.7, 0.35}, {0.6, 0.1}}) do vh.native(ATTACH, e, d, 0, {x = 0.0, y = o[1], z = o[2]}, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2) T.wait(400) T.shot("pet-ball-mouth-" .. i) end
  T.value("index of the head", tostring(vh.native("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", d, vh.joaat("skel_head"))))
end)
T.case("somebody may pet it", function()
  local d, L = life() if not d then return end
  local S, poses, lent = T.need("S", "=pet-life"), {}, {}
  local p = person(4, 0) near = {p} ready()
  for k, f in pairs({pose = function(e, name) poses[#poses + 1] = (e == d and "dog " or "they ") .. name end, borrow = function(e) lent[#lent + 1] = e return true end}) do local was = S[k] S[k] = f T.later(function() S[k] = was end) end
  T.set("pettedAt", -1e9, "=pet-life")
  T.mark() local before = T.get("bond") T.emit("pet_asked", {who = "nobody"}) T.wait(60) T.ok("nobody of that name", #lent == 0)
  T.emit("pet_asked", {who = tostring(p)}) T.wait(60) T.ok("it sits down, they come", poses[1] == "dog dog_sit" and lent[1] == p, table.concat(poses, ", "))
  T.wait(3600) T.ok("they kneel before it", poses[2] == "they inspect", table.concat(poses, ", "))
  local n, v = T.sent("talk_say") T.ok("and say so", n == 1 and v.moment == "dog_yes" and v.who == tostring(p)) T.ok("you are closer, and calmer", T.get("bond") >= math.min(100, before + 1) and T.sent("calm") == 1, T.get("bond"))
  ready() T.emit("pet_asked", {who = tostring(p)}) T.wait(60) T.ok("not again at once", #lent == 1, #lent)
end)
