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

T.case("shot down by the police is no escape", function()
  stage()
  stars(3) ago(60) T.emit("wanted_hurt", {from = "bleeding-out", level = 3}) paid("Bleeding out took the stars away", lose(), 0)
  T.ok("nothing is said", not T.told("You shook off"), T.notices())
  paid("the next chase counts again", chase(1, 30), 250)
  T.emit("wanted_hurt", {from = "bleeding-out", level = 1}) alone() paid("without a chase it means nothing", chase(1, 30), 250)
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
  -- Police Supremacy takes the stars away when you give up: for the game that looks like an escape
  for _, how in ipairs({{"own_arrest", {from = "police-supremacy", level = 2}}, {"prison_offer", {from = "police-supremacy", fine = 750}}, {"custody", {on = true}},
                        {"gave_up", {from = "police-supremacy", level = 2}}}) do
    alone() chase(1, 30) stars(2) ago(60) T.emit(how[1], how[2]) T.wait(100)
    paid("you gave up (" .. how[1] .. "), the stars go: no pay", lose(), 0)
    T.ok("and the run is over", T.says("Escapes in a row") == "0", T.says("Escapes in a row"))
  end
  alone() stars(2) ago(60) T.emit("offence", {id = "x", from = "outdoors", what = "fishing without a licence", grade = 1}) T.wait(100)
  paid("another matter in a chase changes nothing", lose(), 550)
end)

T.case("a load, a mission, a black screen", function()
  stage()
  local story, black = false, false
  T.fakeVh("mission", function() return story end) T.fake("CAM::IS_SCREEN_FADED_OUT", function() return black end)
  stars(3) ago(60) T.emit("player_spawned", {}) T.wait(100)
  paid("a save is loaded in the middle of a chase: its stars go, no pay", lose(), 0)
  T.ok("nothing is said, nothing is told", T.notices() == "" and T.sent("bounty_paid") == 0 and T.sent("income") == 0, T.notices())
  alone() paid("the next chase pays", chase(2, 30), 500)
  alone() stars(3) ago(60) black = true
  paid("the stars go behind a black screen: no escape", lose(), 0) black = false
  alone() story = true stars(3) ago(60) T.wait(400)
  T.ok("a chase of a mission shows no bounty", T.task("bounty") == nil, T.task("bounty"))
  story = false paid("and is not paid, also when the mission is over by then", lose(), 0)
  alone() stars(2) ago(60) story = true
  paid("a chase that ends in a mission is not paid either", lose(), 0) story = false
  alone() stars(2) T.set("nextLook", 0) story = true T.wait(1200) story = false ago(60)
  paid("nor one that went through a mission", lose(), 0)
  alone() paid("without a mission it pays as ever", chase(2, 30), 500)
end)

T.case("a full wallet", function()
  stage()
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  paid("no money", chase(2, 30), 0)
  T.ok("into the account", T.told("not paid") == false and T.told("paid. You shook off") and not T.told("not paid"), T.notices())
  stage()
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "the bank does not answer" end)
  paid("no money", chase(2, 30), 0)
  T.ok("neither takes it: it says why, and it does not count", T.told("not paid - the") and T.says("Earned") == "$0 with 0 escapes" and T.says("Escapes in a row") == "0", T.notices())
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
  stars(3) ago(5) T.wait(350)                      -- the line is told four times a second
  local line, v = T.task("bounty")
  T.ok("the first seconds", line == "Bounty | $750 | 0:05", line)
  T.near("its bar: 5 of the 20 s a chase must last", v and v.progress, .25, .02)
  ago(125) T.wait(350)
  line, v = T.task("bounty")
  T.ok("two minutes later, and the bar is full", line == "Bounty | $850 | 2:05" and v.progress == 1, line)
  T.ok("the panel says the same", T.says("On your head") == "$850 after 2:05", T.says("On your head"))
  T.toggle(SHOW, false) T.wait(1100)
  T.ok("switched off", T.task("bounty") == nil, T.task("bounty"))
  T.toggle(SHOW, true) T.wait(350)
  T.ok("and there again", T.task("bounty") ~= nil)
  local told, tell = 0, vh.task_line T.fakeVh("task_line", function(...) told = told + 1 return tell(...) end) T.wait(1000) T.fakeVh("task_line", tell)
  T.ok("told a few times a second, not every frame", told >= 2 and told <= 6, told .. " times in a second")
  lose()
  T.ok("gone with the police, at once", T.task("bounty") == nil and T.says("On your head") == "nothing", T.task("bounty"))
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
  T.fakeVh("story_person", function() return false end)      -- somebody a script made is one of the story's for the game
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
  do                                                          -- nobody takes the money: said once, tried again after five minutes
    alone() chase(4, 30) on(3.2) local had, cash, bank = wallet(), vh.cash_add, vh.bank_add
    T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "the wallet is full" end)
    T.wait(5600) T.ok("refused: it says why, and the price stands", T.told("not paid - the wallet is full") and standing.is(), T.notices())
    T.mark() T.wait(10400) T.ok("and is quiet after that", not T.told("not paid") and standing.is(), T.notices())
    T.ok("tried again in five minutes", not standing.over() and T.need("later", "=standing") - vh.ticks() > 270000, T.need("later", "=standing") - vh.ticks())
    T.press("Collect it now") T.ok("by hand it says it each time", T.told("not paid"), T.notices())
    T.fakeVh("cash_add", cash) T.fakeVh("bank_add", bank) T.set("later", 0, "=standing") T.wait(5600) T.ok("and then it is paid", not standing.is() and wallet() > had, wallet() - had)
  end
  alone() chase(4, 30) on(9)
  T.ok("never more than three days", standing.sum() == 1750, standing.sum())
end)

T.case("what stands is lost with an arrest or a death; ask me", function()
  world()
  T.choose("After an escape", "Let it stand")
  chase(2, 30) T.emit("police_arrest", {}) T.wait(100)
  T.ok("you arrest somebody as an officer: that is not your arrest", standing.is() and standing.sum() == 500, standing.sum())
  for _, how in ipairs({{"own_arrest", {from = "police-supremacy", level = 2, fine = 750, ride = "part"}, "you gave up, and they take you along"}, {"custody", {on = true, place = "prison"}, "a sentence"},
                        {"prison_offer", {from = "police-supremacy", fine = 750}, "a sentence is offered"}, {"gave_up", {from = "police-supremacy", level = 1}, "you gave up and pay a fine"}}) do
    if not standing.is() then alone() chase(2, 30) end
    T.emit(how[1], how[2]) T.wait(100)
    T.ok("an arrest: " .. how[3], not standing.is() and wallet() == 0, standing.sum())
  end
  T.emit("custody", {on = false}) T.emit("custody", "x") T.wait(100)
  alone() chase(2, 30) T.emit("custody", {on = false}) T.emit("offence", {id = "g2", from = "outdoors", what = "fishing without a licence", grade = 1}) T.wait(100)
  T.ok("out of the cell, or another matter: it stands", standing.is(), standing.sum())
  T.emit("own_arrest", {from = "traffic-stop", level = 1}) T.wait(100)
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
  T.ok("the others know that somebody came who means harm", T.sent("uninvited") == 1 and select(2, T.sent("uninvited")).harm == true)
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
  T.mark() T.wait(3100)
  T.ok("no gun permit is asked for in it", T.sent("guns_free") >= 1, T.sent("guns_free"))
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
T.case("the bail office: two presses, one trail", function()
  world()
  local marks, add, remove = {}, vh.marker_add, vh.marker_remove
  local function open() local c = 0 for _ in pairs(marks) do c = c + 1 end return c end
  T.fakeVh("marker_add", function(...) local k = add(...) if k then marks[k] = true end return k end)
  T.fakeVh("marker_remove", function(k) marks[k] = nil return remove(k) end)
  hunt.take(1) hunt.take(1) hunt.take(2) T.wait(1500)
  T.ok("pressed three times in a moment: one trail, one marker", hunt.job() ~= nil and hunt.job().i == 1 and open() == 1, open() .. " markers")
  hunt.take(2) T.wait(1500) T.ok("somebody else afterwards: the trail changes, the old marker goes", hunt.job() ~= nil and hunt.job().i == 2 and open() == 1, open() .. " markers")
  T.emit("player_spawned", {}) T.wait(100) T.ok("a load: no trail, no marker", hunt.job() == nil and open() == 0 and hunt.list()[2].state == "open", open() .. " markers")
end)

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
T.case("the bail office and your register", function()
  world() T.later(function() T.set("may", nil, "=hunt") end)
  local k, q
  for _ = 1, 2 do                                -- it asks every 20 seconds as well, which may fall into these 400 ms
    T.mark() T.emit("register_changed", {}) T.wait(400) k, q = T.sent("may_ask")
    if k <= 1 then break end
  end
  T.ok("the register is asked: nothing heavier than an offence", k == 1 and q.id == "bounty.office" and q.from == "bounty" and q.need.grade == 2, k)
  T.ok("no answer: everything is allowed", hunt.barred() == nil and T.says("Your register") == "nothing in the way", T.says("Your register"))
  T.emit("may", "x") T.emit("may", {id = "courier.office", ok = false, why = "not yours"}) T.wait(50) T.ok("an answer to somebody else is not ours", hunt.barred() == nil)
  T.emit("may", {id = "bounty.office", ok = false, why = "A crime in your register", help = "It is sealed after ten clean days"}) T.wait(50)
  T.mark() hunt.take(1) T.wait(700)
  T.ok("a crime in the register: nobody is looked for, with the reason and what helps", hunt.job() == nil and T.told("the bail office does not send you out. A crime in your register. It is sealed after ten clean days"), T.notices())
  T.ok("the page says it", T.says("Your register") == "A crime in your register", T.says("Your register"))
  T.mark() T.emit("job_ask", {}) T.wait(100) k, q = T.sent("job_offer") T.ok("Work shows the offers with the reason", k == 3 and q.ok == false and q.why == "A crime in your register", k)
  T.emit("may", {id = "bounty.office", ok = true}) T.wait(50) T.ok("cleared: allowed again", hunt.barred() == nil)
  T.emit("may", {id = "bounty.office", ok = false}) T.wait(50) T.ok("a no without words has ours", hunt.barred() == "Your register says no", tostring(hunt.barred()))
  T.set("may", {ok = false, why = "x", at = vh.ticks() - 45001}, "=hunt") T.ok("45 seconds without an answer: nobody keeps a register, allowed", hunt.barred() == nil)
  T.later(function() T.emit("custody", {on = false}) end) T.emit("custody", {on = true, place = "prison"}) T.wait(60) T.mark() hunt.take(1) T.wait(700)
  T.ok("locked up: nobody is sent out of a cell", hunt.job() == nil and T.told("Bounty: not now"), T.notices())
  T.emit("custody", {on = false}) T.wait(60)
  hunt.take(1) T.till(3000, function() return hunt.job() ~= nil end) T.ok("and the trail is taken up", hunt.job() ~= nil, T.notices())
end)
T.case("the bail office: clues, one who gives up, fetched and paid once", function()
  world()
  local passer = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = home.x - 5, y = home.y - 5, z = home.z}, 0)      -- beside you, not in you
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
  T.emit("suspect_state", {who = tostring(ped), state = "coming"})      -- before the picture: without an answer they walk off after 1.5 s
  T.shot("caught") T.wait(2500)
  T.ok("they wait for the car", T.get("hunt") and S.alive(ped))
  T.emit("suspect_state", {who = tostring(ped), state = "taken"}) T.wait(300)
  T.ok("paid exactly once", wallet() == t.pay and T.sent("job_over") == 1 and T.sent("income") == 1, wallet())
  j = after(2) near(j) if not j.q then return T.fail("nobody there") end
  ped = j.q.ped T.wait(700) j.state, j.startAt = "runs", vh.ticks() - 3000 T.wait(700) T.emit("suspect_state", {who = tostring(ped), state = "coming"}) T.mark()
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == ped end) T.wait(700) n, v = T.sent("suspect_drop")
  T.ok("dead before the car is there: it is called off", n == 1 and v.who == tostring(ped), n)
  vh.delete(passer)
end)
T.case("the bail office: roads are known only near you", function()
  world() T.fakeVh("road_near", function(v) local p = at[tostring(me())] if S.far(v, p) > 420 then return nil end return {x = v.x, y = v.y + 25, z = v.z}, 0 end)
  hunt.take(1) T.wait(100) T.emit("place_found", {["for"] = "bounty", list = {{name = "The Bent Fork", kind = "food", x = home.x + 1100, y = home.y, ground = home.z}}}) T.wait(700)
  local j = hunt.job() T.ok("somebody was seen at a place far away", j ~= nil and math.abs(j.at.x - home.x - 1100) < 1, T.notices()) if not j then return end
  put(me(), 800, 0) T.wait(700) T.ok("on the way there it becomes a place beside its road", math.abs(j.at.y - home.y - 25) < 1 and math.abs(j.at.x - home.x - 1106.5) < 1 and j == hunt.job(), string.format("%.1f, %.1f", j.at.x - home.x, j.at.y - home.y))
  hunt.stop() put(me(), 0, 0) hunt.take(1) T.wait(900) j = hunt.job() T.ok("no Map markers: near you", j ~= nil and S.far(j.at, home) > 240, T.notices())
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

-- ---------------------------------------------------------------- a price on you
local contract, whose = T.need("contract"), T.need("whose")
local player
local function priced()
  world()
  local kept = {}
  for _, k in ipairs({"price", "price_jason", "price_lucia", "price_taken"}) do kept[k] = vh.store.get(k) vh.store.delete(k) end
  player = "player_jason"
  local real = vh.model_name
  T.fakeVh("model_name", function(key) if key == vh.model_key(me()) then return player, "ped" end return real(key) end)
  whose.check()
  T.fakeVh("spawn_vehicle", function() return me() end) T.fakeVh("release", function() return true end)
  T.fake("TASK::TASK_ENTER_VEHICLE", nil)
  T.toggle("A price on you", true)
  T.later(function() P.stop("test") contract.forget() for _, k in ipairs({"price", "price_jason", "price_lucia", "price_taken"}) do vh.store.set(k, kept[k]) end end)
  T.mark()
end
local function violent(id, grade, more) local v = {id = id, what = "hurting somebody", grade = grade, seen = "witness", violent = true} for k, x in pairs(more or {}) do v[k] = x end T.emit("offence", v) T.wait(60) end
local function visit()                            -- the two of today, already beside you
  local u
  vh.after(0, contract.come) T.wait(800) u = P.running()
  for _, q in ipairs(u and u.people or {}) do put(q.ped, 3, 0) end
  T.till(12000, function() return T.panel() ~= nil and T.panel().name == "Bounty hunter" end)
  return u
end
T.case("a price on you: where it comes from", function()
  priced()
  violent("a", 2, {seen = "nobody"}) violent("b", 2, {own = true}) T.emit("offence", {id = "c", what = "speeding", grade = 1, seen = "officer"}) T.wait(60)
  T.ok("not for what nobody saw, for self-defence, for speeding", not contract.is())
  violent("d", 2) local first = contract.sum()
  T.ok("a violent matter somebody saw", first >= 800 and first <= 1100 and T.told("pays $" .. first), first .. " " .. T.notices())
  violent("d", 2) T.ok("the same matter counts once", contract.sum() == first, contract.sum())
  violent("d", 3) T.ok("it got worse: more", contract.sum() > first and T.told("rises to"), contract.sum())
  for i = 1, 12 do violent("e" .. i, 3) end T.ok("$10,000 at most", contract.sum() == 10000, contract.sum())
  contract.forget() chase(2, 30) T.ok("two stars are nothing", not contract.is()) alone() chase(3, 30) T.ok("three stars", contract.sum() == 750, contract.sum())
  T.toggle("A price on you", false) contract.forget() violent("z", 3) T.ok("switched off: nothing", not contract.is())
end)
T.case("a price on you: Jason and Lucia each have their own", function()
  priced()
  violent("a", 3) local his = contract.sum()
  player = "player_lucia" whose.check()
  T.ok("nobody pays for her", not contract.is(), contract.sum())
  violent("b", 2) local hers = contract.sum() T.ok("until she does something", hers > 0)
  player = "player_jason" whose.check() T.ok("his is as before", contract.sum() == his, contract.sum() .. ", " .. his)
  local u = visit() T.ok("they come for him", u ~= nil and contract.running())
  player = "player_lucia" whose.check() T.wait(200) T.ok("the other one is played: they go", P.running() == nil and not contract.running() and contract.sum() == hers)
end)
T.case("a price on you: they come once a day, for days", function()
  priced()
  local came, real = 0, contract.come
  contract.come = function() came = came + 1 local c = vh.store.get("price_jason") c.next = minutes + 1200 vh.store.set("price_jason", c) end
  T.later(function() contract.come = real end)
  local harm = S.mayHarm S.mayHarm = function() return S.mayCall() end T.later(function() S.mayHarm = harm end)      -- the day passes in seconds here
  S.mayCall = function() return true end
  violent("a", 3) T.wait(5500) T.ok("not at once", came == 0, came)
  on(0.5) T.wait(5500) T.ok("half a day later", came == 1, came)
  T.wait(5500) T.ok("once", came == 1, came)
  on(1) T.wait(5500) on(1) T.wait(5500) T.ok("again on the days after", came == 3, came)
  S.mayCall = function() return false end on(1) T.wait(5500) T.ok("not while the game has something else", came == 3, came)
  T.mark() on(3) T.wait(5500) T.ok("five days after the deed its time is up", not contract.is() and T.told("nobody pays"), T.notices())
end)
T.case("a price on you: pay, run, fight, or they get you", function()
  priced()
  T.purse(20000, 0) violent("a", 3) local sum = contract.sum() local quiet = T.need("S").cost(math.max(50, math.floor(sum * 0.4)))
  local u = visit() T.ok("they speak to you", u ~= nil and T.panel() ~= nil)
  T.answer("pay") T.wait(300)
  T.ok("40 % and they go, the price stays", P.running() == nil and wallet() == 20000 - quiet and contract.sum() == sum, string.format("%s %s %s %s %s", wallet(), sum, contract.sum(), quiet, tostring(P.running() and P.running().state)))
  T.ok("quiet for two days", vh.store.get("price_jason").next >= minutes + 2880)
  u = visit() T.answer("run") T.wait(1500) T.ok("run: they come after you, and do not get out again at once", u and u.state == "driving" and P.running() == u, u and u.state)
  T.mark() P.stop("lost") T.wait(100) T.ok("lost: for today", T.told("for today") and contract.is(), T.notices())
  T.purse(0, 0) u = visit() T.mark() T.answer("pay") T.wait(200) T.ok("no money: they fight", u and u.state == "fighting" and T.told("promises"), T.notices())
  T.emit("player_died", {}) T.wait(100) T.ok("they got you: the price is earned", not contract.is() and P.running() == nil)
  T.purse(500, 20000) violent("b", 3) sum = contract.sum() T.press("Pay that price off") T.wait(100)
  T.ok("paid off, from the bank when the wallet is too small", not contract.is() and vh.bank() == 20000 - math.floor(sum * 1.2), vh.bank())
  violent("c", 3) T.emit("player_died", {}) T.wait(100) T.ok("a death without them changes nothing", contract.is())
  T.ok("it is on the page", T.says("Somebody pays for you"):find("days left") ~= nil, T.says("Somebody pays for you"))
end)
