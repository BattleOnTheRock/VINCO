-- Test of Bounty (docs/mod-tests.md): whole chases in a moment. The test says how many stars there are and how long it took, and
-- counts the pay: $250 a star, $50 a minute, a quarter more for each escape in a row, 10 % for each other car.
local CAR, CAUGHT, DEAD = "PED::GET_VEHICLE_PED_IS_USING", "PLAYER::IS_PLAYER_BEING_ARRESTED", "ENTITY::IS_ENTITY_DEAD"
local STAR, MINUTE, SHORT, ROW, SHOW = "For each star", "For each minute", "Shortest chase that counts", "More for escapes in a row", "Show the bounty while you are chased"
local ONE = {__eq = function(a, b) return a.id == b.id end}     -- a car of the test: every answer is a new object, as the game's
local car, caught, dead, level

local function stars(n) T.emit("wanted_changed", {level = n, was = level}) level = n T.wait(150) end
local function ago(seconds) T.set("since", vh.ticks() - math.floor(seconds * 1000)) end
local function lose() local had = T.purse() T.mark() stars(0) return T.purse() - had end       -- -> what it paid
local function chase(n, seconds) stars(n) ago(seconds) return lose() end
local function alone() T.set("streak", 0) end                                          -- the next one is no escape in a row
local function stage()
  car, caught, dead, level = nil, false, false, 0
  T.fake(CAR, function() return car and setmetatable({id = car}, ONE) or nil end)
  T.fake(CAUGHT, function() return caught end)
  T.fake(DEAD, function() return dead end)
  T.press("Forget my records")
  T.set("peak", 0) T.set("lost", false) alone()
  T.purse(0)
  T.later(function() T.set("peak", 0) alone() end)
end
local function paid(what, got, want) T.ok(what, got == want, "$" .. got .. ", wanted $" .. want) end

T.case("a star, a minute", function()
  stage()
  paid("one star, half a minute", chase(1, 30), 250)
  T.ok("it says so and tells the other mods", T.told("Bounty: $250 paid. You shook off 1 star in 0:30") and T.sent("bounty_paid") == 1, T.notices())
  alone() paid("three stars, two minutes and five seconds", chase(3, 125), 850)
  alone() stars(2) stars(4) stars(1) ago(40) paid("the highest level counts: 2, 4, then 1", lose(), 1000)
  alone() paid("five stars, a quarter of an hour: ten minutes count", chase(5, 900), 1750)
  T.slide(STAR, 100) T.slide(MINUTE, 200)
  alone() paid("other prices: $100 and $200", chase(2, 130), 600)
  T.slide(STAR, 1000) T.slide(MINUTE, 300)
  alone() paid("never more than $5,000", chase(5, 600), 5000)
end)

T.case("how long a chase must last", function()
  stage()
  paid("18 s are too short", chase(3, 18), 0)
  T.ok("nothing is said", T.notices() == "" and T.sent("bounty_paid") == 0, T.notices())
  paid("21 s count", chase(3, 21), 750)
  T.slide(SHORT, 60) alone()
  paid("set to 60: 58 s are too short", chase(3, 58), 0)
  paid("set to 60: 61 s count", chase(3, 61), 800)
end)

T.case("escapes in a row", function()
  stage()
  for i, want in ipairs({1000, 1250, 1500, 1750, 2000, 2000}) do paid("escape " .. i, chase(4, 30), want) end
  T.ok("it counts them", T.told("escape 6 in a row") and T.says("Escapes in a row"):find("^6, %d+:%d%d left") ~= nil, T.says("Escapes in a row"))
  T.set("lastEscape", vh.ticks() - 601000)
  T.ok("ten minutes later it is over", T.says("Escapes in a row") == "0", T.says("Escapes in a row"))
  paid("and the next one pays as the first", chase(4, 30), 1000)
  T.toggle(ROW, false)
  paid("switched off: no more for a row", chase(4, 30), 1000)
end)

T.case("another car on the way", function()
  stage()
  local function with(...)
    alone() stars(2)
    for _, id in ipairs({...}) do car = id T.set("nextLook", 0) T.wait(150) end
    car = nil ago(30)
    return lose()
  end
  paid("the same car all the time", with(1, 1, 1), 500)
  paid("one other car: 10 % more", with(1, 2), 550)
  paid("back in the first one: no more than that", with(1, 2, 1, 2), 550)
  paid("five cars: 30 % at most", with(1, 2, 3, 4, 5), 650)
  paid("the next chase begins anew", with(1), 500)
end)

T.case("nothing after dying or an arrest, and the run is over", function()
  stage()
  chase(1, 30) stars(3) ago(60)
  T.emit("player_died", {}) T.wait(150)
  T.ok("dead: nothing on your head", T.says("On your head") == "nothing", T.says("On your head"))
  paid("dead: no pay", lose(), 0)
  T.ok("dead: the run is over", T.says("Escapes in a row") == "0", T.says("Escapes in a row"))
  chase(1, 30) stars(3) ago(60) dead = true
  paid("the police go because you are dead: no pay", lose(), 0)
  dead = false alone()
  chase(1, 30) stars(3) ago(60) caught = true
  paid("arrested: no pay", lose(), 0)
  T.ok("arrested: the run is over", T.says("Escapes in a row") == "0", T.says("Escapes in a row"))
  caught = false alone()
  chase(1, 30) stars(3) ago(60) caught = true T.set("nextLook", 0) T.wait(1200) caught = false T.wait(1200)
  paid("arrested, and the stars go when you are free again: no pay", lose(), 0)
  T.ok("the run is over then too", T.says("Escapes in a row") == "0", T.says("Escapes in a row"))
  paid("the chase after that pays again", chase(1, 30), 250)
end)

T.case("a full wallet", function()
  stage()
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  paid("no money", chase(2, 30), 0)
  T.ok("it says why, and it does not count", T.told("not paid - the wallet is full") and T.says("Earned") == "$0 with 0 escapes" and T.says("Escapes in a row") == "0", T.notices())
end)

T.case("your name in the street, and the records", function()
  stage()
  T.ok("nobody", T.says("The street calls you") == "Nobody")
  for _, r in ipairs({{2500, "Troublemaker"}, {10000, "Outlaw"}, {30000, "Most wanted"}, {75000, "Leonida legend"}}) do
    T.set("total", r[1] - 250) alone() chase(1, 30)
    T.ok("$" .. r[1] .. ": " .. r[2], T.says("The street calls you") == r[2] and T.told("the street calls you \"" .. r[2]), T.says("The street calls you"))
  end
  T.press("Forget my records") alone()
  chase(3, 125) alone() chase(1, 200)
  T.ok("best pay, longest chase, earned", T.says("Best pay") == "$850" and T.says("Longest chase") == "3:20" and T.says("Earned") == "$1250 with 2 escapes", T.says("Best pay") .. ", " .. T.says("Longest chase") .. ", " .. T.says("Earned"))
  T.ok("they are kept", vh.store.get("total") == 1250 and vh.store.get("best").pay == 850 and vh.store.get("escapes") == 2)
  T.press("Forget my records")
  T.ok("forgotten", T.says("Best pay") == "$0" and T.says("Earned") == "$0 with 0 escapes" and T.says("Longest chase") == "0:00" and vh.store.get("total") == 0, T.says("Earned"))
end)

T.case("what you see while you are chased", function()
  stage()
  T.wait(1100)
  T.ok("nothing without a chase", T.task("bounty") == nil, T.task("bounty"))
  stars(3) ago(5) T.wait(100)
  local line, v = T.task("bounty")
  T.ok("the first seconds", line == "Bounty | $750 | 0:05", line)
  T.near("its bar: 5 of the 20 s a chase must last", v and v.progress, .25, .02)
  ago(125) T.wait(100)
  line, v = T.task("bounty")
  T.ok("two minutes later, and the bar is full", line == "Bounty | $850 | 2:05" and v.progress == 1, line)
  T.ok("the panel says the same", T.says("On your head") == "$850 after 2:05", T.says("On your head"))
  T.toggle(SHOW, false) T.wait(1100)
  T.ok("switched off", T.task("bounty") == nil, T.task("bounty"))
  T.toggle(SHOW, true) T.wait(150)
  T.ok("and there again", T.task("bounty") ~= nil)
  lose() T.wait(1100)
  T.ok("gone with the police", T.task("bounty") == nil and T.says("On your head") == "nothing")
  stars(2) T.wait(150) T.emit("player_died", {}) T.wait(1200)
  T.ok("gone when you die", T.task("bounty") == nil, T.task("bounty"))
  stars(0)
end)
T.case("a picture", function()
  stage()
  stars(3) ago(125) T.wait(200)
  T.shot("on-your-head")
end)

-- ---------------------------------------------------------------- the price that stands, the hunters, the bail office
local S, P, standing, hunt = T.need("S"), T.need("P"), T.need("standing"), T.need("hunt")
local COORDS, WANTED = "ENTITY::GET_ENTITY_COORDS", "PLAYER::GET_PLAYER_WANTED_LEVEL"
local at, home, minutes
local start = 730000
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y) at[tostring(e)] = {x = home.x + x, y = home.y + y, z = home.z} end
local clothes
local function world()                            -- a small world of the test's own: it says where everybody is and what day it is
  stage()
  T.real(COORDS)
  local h = vh.native(COORDS, me(), true)
  at, home, clothes = {}, {x = h.x, y = h.y, z = h.z}, {11, 22, 33}
  put(me(), 0, 0)
  T.fake(COORDS, function(e) local a = at[tostring(e)] or home return {x = a.x, y = a.y, z = a.z} end)
  T.fake("ENTITY::GET_ENTITY_SPEED", 0) T.fake(WANTED, 0) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", false)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("wears", function() return clothes end)
  T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  T.fakeVh("street", function() return nil, nil, "Test Beach", nil end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(key, where, heading)
    local e = spawn(key, where, heading)
    if e then at[tostring(e)] = {x = where.x, y = where.y, z = where.z} end
    return e
  end)
  local day, minute, may = S.day, S.minute, S.mayCall
  start = start + 20                             -- every case has a day of its own
  minutes = start * 1440 + 600
  S.day, S.minute, S.mayCall = function() return minutes // 1440 end, function() return minutes end, function() return false end
  T.purse(0, 0)
  T.toggle("Bounty hunters while it stands", false)
  T.later(function()
    S.day, S.minute, S.mayCall = day, minute, may
    standing.lose("test") hunt.stop() P.stop("test") standing.forget() hunt.forget()
    vh.store.set("office", nil)
  end)
  T.wait(200) T.mark()
end
local function wallet() return vh.cash() or 0 end
local function on(days) minutes = minutes + math.floor(days * 1440) end

T.case("let it stand: a quarter more each day, three days at most, paid once", function()
  world()
  T.choose("After an escape", "Let it stand")
  T.ok("nothing is paid at once", chase(4, 30) == 0 and standing.sum() == 1000, standing.sum())
  T.ok("the other mods hear of the escape, and of the date", T.sent("bounty_paid") == 1 and T.sent("date_add") == 1)
  on(0.9) T.ok("not a full day: the same", standing.sum() == 1000, standing.sum())
  on(0.1) T.ok("one day: a quarter more", standing.sum() == 1250, standing.sum())
  T.ok("the page says it", T.says("Still out") == "$1250, day 1 of 3", T.says("Still out"))
  local n, site = T.sent("web_site")
  T.emit("web_ask", {}) T.wait(100) n, site = T.sent("web_site")
  local words = vh.json.encode(site and site.items or {})
  T.ok("the poster in the Browser", n == 1 and words:find("WANTED", 1, true) and words:find("$1250", 1, true) and words:find("Test Beach", 1, true), words)
  T.shot("poster")
  on(1) T.mark()
  T.emit("web_do", {from = "bounty", act = "collect"}) T.wait(200)
  T.ok("collected after two days", wallet() == 1500 and not standing.is(), wallet())
  local times, income = T.sent("income")
  T.ok("the income is told once", times == 1 and income.sum == 1500 and income.from == "bounty", times)
  T.emit("web_do", {from = "bounty", act = "collect"}) T.press("Collect it now") T.wait(200)
  T.ok("it is paid once only", wallet() == 1500, wallet())
  alone() chase(4, 30) on(3.2) T.wait(5200)
  T.ok("after three days it is paid by itself", wallet() == 1500 + 1750 and not standing.is(), wallet())
  alone() chase(4, 30) on(9)
  T.ok("never more than three days", standing.sum() == 1750, standing.sum())
end)

T.case("what stands is lost with an arrest or a death; ask me", function()
  world()
  T.choose("After an escape", "Let it stand")
  chase(2, 30) T.emit("police_arrest", {}) T.wait(100)
  T.ok("an arrest", not standing.is() and wallet() == 0)
  alone() chase(2, 30) T.emit("player_died", {}) T.wait(100)
  T.ok("a death", not standing.is() and wallet() == 0)
  T.choose("After an escape", "Ask me") alone()
  chase(2, 30)
  T.ok("it asks first", wallet() == 0 and T.panel() ~= nil and not standing.is())
  T.answer("yes") T.ok("yes: it stands", standing.sum() == 500, standing.sum())
  alone() chase(2, 30) T.answer("no")
  T.ok("no: paid at once, and the other goes on standing", wallet() == 500 and standing.sum() == 500, wallet())
  alone() chase(2, 30) T.answer("yes")
  T.ok("a second one is added", standing.sum() == 1000, standing.sum())
end)

T.case("other clothes, and awards", function()
  world()
  T.choose("After an escape", "Let it stand")
  chase(3, 40)
  T.ok("without a shot and on foot", T.says("Awards") == "1 without a shot, 1 on foot", T.says("Awards"))
  T.ok("you look like the poster", standing.hidden() == false)
  clothes = {11, 22, 44} T.ok("another jacket: nobody knows you", standing.hidden() == true)
  T.fake("PED::IS_PED_SHOOTING", true) alone()
  stars(2) T.wait(200) ago(30) lose()
  T.ok("with a shot there is no award for that", T.says("Awards") == "1 without a shot, 2 on foot", T.says("Awards"))
end)

local function hunters()                          -- two of them, already beside you
  T.fakeVh("spawn_vehicle", function() return me() end)      -- the car is made of nothing: only what they do counts here
  T.fakeVh("release", function() return true end)
  T.choose("After an escape", "Let it stand")
  alone() chase(4, 30) T.mark()
  vh.after(0, standing.hunt)
  T.wait(800)
  local u = P.running()
  if not u then return end
  for _, q in ipairs(u.people) do put(q.ped, 3, 0) end
  T.till(12000, function() return T.panel() ~= nil end)
  return u
end
T.case("the poster: Wanted display hears what still fits", function()
  world()
  T.choose("After an escape", "Let it stand")
  chase(4, 30) clothes = clothes or {11, 22, 33} T.mark() T.wait(5200)
  local times, v = T.sent("description")
  T.ok("told while it stands: the clothes fit", times >= 1 and v.clothes == true and v.car == false, times)
  clothes = {1} T.wait(5200) v = select(2, T.sent("description"))
  T.ok("in other clothes they do not", v.clothes == false)
end)
T.case("the hunters: when they come", function()
  world()
  T.fakeVh("spawn_vehicle", function() return me() end) T.fakeVh("release", function() return true end)
  T.choose("After an escape", "Let it stand")
  T.toggle("Bounty hunters while it stands", true)
  local came = 0
  local real = standing.hunt
  standing.hunt = function() came = came + 1 real() end
  T.later(function() standing.hunt = real end)
  chase(4, 30) S.mayCall = function() return true end
  T.wait(5500) T.ok("not at once", came == 0, came)
  local ticks = vh.ticks
  T.fakeVh("ticks", function() return ticks() + 1201000 end)
  clothes = {1} T.wait(5500) T.ok("twenty minutes later, in other clothes: nobody", came == 0, came)
  clothes = {11, 22, 33} T.fakeVh("ticks", function() return ticks() + 1900000 end)
  T.wait(5500) T.ok("in the clothes of the poster they come", came == 1 and P.running() ~= nil, came)
  T.ok("the others know that somebody came", T.sent("uninvited") == 1)
  T.wait(5500) T.ok("once only", came == 1, came)
end)
T.case("the hunters: half of it, or a fight", function()
  world()
  local u = hunters()
  T.ok("two in one car", u ~= nil and #u.people == 2)
  if not u then return end
  T.ok("they speak to you", T.panel() ~= nil)
  local n, who = T.sent("marked_person")
  T.ok("Enemy bars and Threat arrows hear who they are", n >= 2 and who.kind == "hunter", n)
  T.shot("hunters")
  T.answer("half") T.wait(300)
  T.ok("half is gone, and so are they", standing.sum() == 500 and P.running() == nil, standing.sum())
  u = hunters()
  T.answer("fight") T.wait(200)
  T.ok("a fight", u and u.state == "fighting" and T.called("TASK::TASK_COMBAT_PED") == 2)
  T.fake("ENTITY::GET_ENTITY_HEALTH", 1) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.wait(1200)
  T.ok("beaten: the price goes on standing", P.running() == nil and standing.stats().beaten == 1 and standing.is())
end)

local function after(nature)                      -- on the trail of the one of today who has this nature
  local list, i = hunt.list(), nil
  for k, t in ipairs(list) do if t.nature == nature then i = k end end
  hunt.take(i)
  T.till(3000, function() return hunt.job() ~= nil end)
  return hunt.job(), list[i]
end
local function near(j) local p = j.at put(me(), p.x - home.x + 12, p.y - home.y) T.till(5000, function() return j.q ~= nil end) end
T.case("the bail office: three a day, the same after a load", function()
  world()
  local list = hunt.list()
  local kinds, sums = {}, true
  for _, t in ipairs(list) do kinds[t.nature] = true; if t.pay < 800 or t.pay > 2500 then sums = false end end
  T.ok("three, one of each nature, $800 to $2,500", #list == 3 and kinds[1] and kinds[2] and kinds[3] and sums)
  T.ok("three different people", list[1].who ~= list[2].who and list[2].who ~= list[3].who and list[1].who ~= list[3].who)
  T.ok("the same list later that day", hunt.list() == list and vh.store.get("office").day == S.day())
  T.emit("job_ask", {}) T.wait(100)
  T.ok("offered as work", T.sent("job_offer") == 3, T.sent("job_offer"))
  on(1) T.ok("others the next day", hunt.list() ~= list)
end)
T.case("the bail office: clues, one who gives up, fetched and paid once", function()
  world()
  local passer = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), home, 0)
  local j, t = after(1)
  T.ok("on the trail, 250 m or more away", j ~= nil and S.far(home, j.at) > 240, j and S.far(home, j.at))
  if not j then return end
  T.ok("the marker is not the place itself", S.far(j.shown, j.at) > 40, S.far(j.shown, j.at))
  put(me(), j.shown.x - home.x, j.shown.y - home.y) at[tostring(passer)] = at[tostring(me())]
  T.fakeVh("nearby_people", function() return {passer} end)
  T.fake("PED::IS_PED_HUMAN", true)
  T.till(6000, function() return j.ask ~= nil end)
  T.answer("use") T.wait(300)
  T.ok("a clue, and a smaller circle", j.clues == 1 and j.circle == 60 and S.far(j.shown, j.at) < 40, j.clues)
  T.ok("nobody is asked twice", T.told("Yes, not long ago") and j.ask == nil)
  T.fakeVh("nearby_people", function() return {} end)
  near(j)
  T.ok("there they stand", j.q ~= nil)
  if not j.q then return end
  local ped = j.q.ped
  T.mark()
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function(_, e) return e == ped end)
  T.wait(700)
  local n, v = T.sent("suspect_ready")
  T.ok("hands up, and the patrol car is asked", T.called("TASK::TASK_HANDS_UP") == 1 and n == 1 and v.who == tostring(ped) and v.mine == true, n)
  T.ok("paid in full", wallet() == t.pay and t.state == "caught", wallet())
  T.shot("caught")
  T.emit("suspect_state", {who = tostring(ped), state = "coming"}) T.wait(2500)
  T.ok("they wait for the car", T.get("hunt") and S.alive(ped))
  T.emit("suspect_state", {who = tostring(ped), state = "taken"}) T.wait(300)
  T.ok("paid exactly once", wallet() == t.pay and T.sent("job_over") == 1 and T.sent("income") == 1, wallet())
  vh.delete(passer)
end)
T.case("the bail office: one runs, one fights, dead pays 40 %", function()
  world()
  local j, t = after(2) near(j)
  if not j.q then return T.fail("nobody there") end
  local target
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function(_, e) return e == target end)
  target = j.q.ped T.wait(700) target = nil
  T.ok("they run", j.state == "runs" and T.called("TASK::TASK_FLEE_PED") >= 1, j.state)
  put(me(), 0, 0) at[tostring(j.q.ped)] = {x = home.x + 150, y = home.y, z = home.z} T.wait(700)
  T.ok("150 m away: got away, no money", hunt.job() == nil and t.state == "away" and wallet() == 0, t.state)
  j, t = after(3) near(j)
  if not j.q then return T.fail("nobody there") end
  target = j.q.ped T.wait(700) target = nil
  T.ok("they fight", j.state == "fights" and T.called("TASK::TASK_COMBAT_PED") >= 1, j.state)
  local ped = j.q.ped
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == ped end) T.wait(1300)
  T.ok("dead: 40 %", t.state == "dead" and wallet() == math.floor(t.pay * 0.4), wallet() .. " of " .. t.pay)
  j, t = after(1)
  hunt.drop("test") T.ok("given up: open again", hunt.job() == nil and t.state == "open", t.state)
end)

T.case("the driver of a far car stays: 180 m away and out of sight", function()
  world()
  local P, using = T.need("P"), {}
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fakeVh("spawn_vehicle", function() return me() end) T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  T.fakeVh("road_near", function() return {x = home.x, y = home.y - 180, z = home.z}, 0 end)      -- the only road there is
  local u vh.after(0, function() u = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.wait(900)
  T.ok("two people, 180 m away", u ~= nil and #u.people == 2 and P.far() > 170, P.far())
  if not u then return end
  T.wait(10000)
  T.ok("ten seconds later the driver is still there", P.running() == u and not u.people[1].over and S.alive(u.people[1].ped) and P.far() > 170, P.far())
  T.ok("and both count among the three", S.room() == 1, S.room())
  P.stop() T.ok("nobody is left", S.room() == 3, S.room())
end)

T.case("the hunters: a road in two halves", function()
  world()
  local P = T.need("P")
  local made, cars, using, screen = {}, 0, {}, false
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return screen end)
  T.fakeVh("spawn_vehicle", function(_, p, h) cars = cars + 1 made[cars] = {x = p.x - home.x, y = p.y - home.y, h = h} return me() end)
  T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  -- two lanes 20 m apart with grass between them: the right one leads north, the left one south. You stand on the right one.
  T.fakeVh("road_near", function(v) local right = v.x >= home.x return {x = home.x + (right and 2 or -18), y = v.y, z = v.z}, right and 0 or 180 end)
  local u, over, again
  vh.after(0, function() u = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00", over = function(how) over = how end, again = function(x) again = x end} end)
  T.wait(900)
  T.ok("the first one begins south of you, on your half", u ~= nil and made[1] and made[1].x == 2 and made[1].y < -60 and math.abs(made[1].h) < 0.01, vh.json.encode(made[1]))
  if not u then return end
  T.wait(2500) T.ok("120 m away and out of sight: they are not taken away", P.running() == u and S.room() == 1, S.room())
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.wait(1800)
  T.ok("they did not get here: once more, on the other half", again ~= nil and cars == 2 and made[2].x == -18 and over == nil, vh.json.encode(made[2]))
  u = P.running()
  if not u then return T.fail("nobody the second time") end
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.wait(1800)
  T.ok("and then never mind: told once, nobody left", over == "gone" and P.running() == nil and cars == 2 and S.room() == 3, tostring(over) .. " " .. S.room())
  T.fakeVh("world_to_screen", function() return 0.5, 0.5 end)
  local no, why = nil, nil vh.after(0, function() no, why = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.wait(300)
  T.ok("nobody appears before your eyes", no == nil and why == "in view" and cars == 2, tostring(why))
end)
