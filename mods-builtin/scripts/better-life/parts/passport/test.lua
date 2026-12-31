-- Test of Stamp book (docs/mod-tests.md): stamps, a round trip, tours from the kerb to the last stop with every wish, both events, calling off, a
-- mission and a load in the middle, the other character, thirty days, what an hour brings.
local own = T.need("_ENV").vh
local S, W, R = T.need("S"), T.need("W"), T.need("R")
local COORDS = "ENTITY::GET_ENTITY_COORDS"
local day, who, mission, car, speed, at, inCar, chosen
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function my() return T.need("my") end
local function clear() for _, k in ipairs({"my", "my_jason", "my_lucia", "my_taken"}) do own.store.delete(k) end end
local function here() return at[tostring(me())] end
local function start()
  R.stop("test")
  day, who, mission, car, speed, inCar, chosen = 1, "player_jason", false, nil, 0, {}, nil
  T.real(COORDS)
  at = {[tostring(me())] = {x = 0.0, y = 0.0, z = 5.0}}
  T.fake(COORDS, function(e) local a = at[tostring(e)] or here() if inCar[tostring(e)] then a = here() end return {x = a.x, y = a.y, z = a.z} end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", false)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) if tostring(e) == tostring(me()) then return car or 0 end return inCar[tostring(e)] and car or 0 end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  T.fake("TASK::TASK_ENTER_VEHICLE", function(e) inCar[tostring(e)] = true end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day % 28 + 1 end) T.fake("CLOCK::GET_CLOCK_MONTH", function() return day // 28 % 12 end) T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  T.fakeVh("model_name", function() return who end)
  T.fakeVh("decide", function(o) chosen = o return 1 end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(key, where, heading) local e = spawn(key, where, heading) if e then at[tostring(e)] = {x = where.x, y = where.y, z = where.z} end return e end)
  T.purse(1000, 1000)
  clear() T.need("whose").check() T.need("fetch")() T.set("resumeAt", 0)
  T.later(function() R.stop("test") clear() T.need("fetch")() end)
  T.mark()
end
local function stand(s) at[tostring(me())] = {x = s.x + 20, y = s.y, z = s.z} end
local function know(id) for _, s in ipairs(T.need("TRIP")[id].sights) do my().stamps[s.name] = 1 end end
local function guests(list) for i, id in ipairs(list) do for _, g in ipairs(W.GUESTS) do if g.id == id then local o = R.on.guests[i] if o then o.id, o.name, o.look, o.wish, o.hint, o.good, o.bad = g.id, g.name, g.look, g.wish, g.hint, g.good, g.bad end end end end end
local function tour(id, who_, answers)            -- answers: at the stops (a list), event -> what is chosen; -> the last "job_over"
  T.ok("the tour is taken", T.need("lead")(id) == true)
  T.till(3000, function() return R.on end)
  if not R.on then return nil end
  for i = #R.on.guests, #who_ + 1, -1 do table.remove(R.on.guests, i) end
  guests(who_)
  R.on.event = answers.event or 1
  T.till(20000, function() return R.on and R.on.phase == "board" end)
  car, speed, chosen = me(), 0, nil
  if R.on then local m = R.on.meet at[tostring(me())] = {x = m.x, y = m.y, z = m.z} end
  T.till(20000, function() return R.on and R.on.phase == "way" end)
  local n = 0
  while R.on and n < 60 do
    n = n + 1
    local s = R.on.fetch or R.on.stops[R.on.at]
    stand(s)
    if answers.speed then speed = answers.speed T.wait(1100) speed = 0 end
    T.till(3000, function() return chosen or not R.on end)
    if chosen then
      local c = chosen
      chosen = nil
      if c.title == "A bag is missing" or c.title == "Your cousin's shop" then c.on_answer(answers.choice or "no") else
        local pick = "true"
        for _, o in ipairs(c.options) do if o.id == "photo" and not answers.nophoto then pick = "photo" end end
        c.on_answer(pick == "photo" and pick or answers.tell or "true")
      end
    end
    T.wait(1100)
  end
  car = nil
  local _, v = T.sent("job_over")
  return v
end

T.case("44 sights, eight trips, words for all of them, no answer of a riddle", function()
  start()
  T.ok("44 sights", #T.need("SIGHTS") == 44 and #W.TRIPS == 8, #T.need("SIGHTS"))
  for _, s in ipairs(T.need("SIGHTS")) do if not W.SAY[s.name] then T.fail("no words for", s.name) end end
  local riddles = vh.read_file("parts/riddles/last-tape.txt") or ""
  for i = 1, 8 do riddles = riddles .. (vh.read_file("parts/riddles/tape-" .. i .. ".txt") or "") end
  for _, s in ipairs(T.need("SIGHTS")) do if riddles:find("map " .. s.name, 1, true) then T.fail("this is the answer of a riddle", s.name) end end
  for _, g in ipairs(W.GUESTS) do for _, m in ipairs(W.LOOKS[g.look]) do T.ok("the model of " .. g.name .. " exists", vh.find_model(m) ~= nil) end end
end)

T.case("stamps: standing still, on foot, once, and a round trip paid once", function()
  start()
  local t = T.need("TRIP").keys
  car = me() stand(t.sights[1]) T.wait(3300) T.ok("not from the car", next(my().stamps) == nil)
  car = nil speed = 5 T.wait(3300) T.ok("not while running", next(my().stamps) == nil)
  speed, mission = 0, true T.wait(3300) T.ok("not in a mission", next(my().stamps) == nil)
  mission = false T.wait(3300) T.ok("standing still: a stamp", my().stamps[t.sights[1].name] ~= nil and T.need("count")(t) == 1)
  local purse = T.purse()
  for _, s in ipairs(t.sights) do stand(s) T.wait(3300) end
  T.wait(10000)
  T.ok("the trip is done and pays a little", my().trips.keys ~= nil and T.purse() - purse == 60 * #t.sights, T.purse() - purse)
  purse = T.purse() my().stamps[t.sights[1].name] = nil stand(t.sights[1]) T.wait(3300) T.wait(10000) T.ok("once", T.purse() == purse)
  T.need("show")(T.need("TRIP").capri) T.wait(60) T.ok("the next one is shown", (T.sent("guide_to")) == 1)
  T.need("fill")() T.emit("docs_ask", {}) T.wait(60) local _, v = T.sent("docs") T.ok("the stamp book lies in Documents", v ~= nil and #v.list[1].items == 1 + 8 + 44) T.shot("page")
end)

T.case("a tour with everybody content", function()
  start()
  T.ok("not without knowing the trip", T.need("lead")("capri") == false and T.told("Collect three"))
  know("capri") local purse = T.purse()
  local v = tour("capri", {"winston", "joy"}, {event = 1, choice = "back"})
  T.ok("five stars", v ~= nil and v.stars == 5 and v.good, v and v.stars)
  T.wait(200) T.ok("paid", v and T.purse() - purse == v.pay and v.pay > 400 and v.pay < 1500, v and v.pay)
  T.ok("nobody of ours is left", S.room() == 3 and my().tours == 1)
end)

T.case("a tour that goes wrong, and one with something better than the truth", function()
  start() know("downtown")
  local v = tour("downtown", {"berta", "winston"}, {event = 2, choice = "hide", tell = "more", speed = 60})
  R.on = R.on T.ok("racing, invented, sold: few stars", v and v.stars <= 2 and not v.good, v and v.stars)
  T.ok("and it does not count as a good one", my().tours == 0)
  do know("downtown") local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) v = tour("downtown", {"berta", "winston"}, {event = 2, choice = "hide", tell = "more", speed = 60}) T.wait(200) T.ok("a full wallet: tour and souvenirs into the account", v and vh.bank() == bank + v.pay + T.need("S").wage(80), vh.bank() - bank .. " of " .. tostring(v and v.pay)) end
  local w = tour("downtown", {"otis", "joy"}, {event = 2, choice = "tell", tell = "more"})
  T.ok("for Otis it is the best tour of his life", w and w.stars >= 4, w and w.stars)
end)

T.case("hungry, in a hurry", function()
  start() know("walls")
  T.ok("taken", T.need("lead")("walls")) T.till(3000, function() return R.on end)
  guests({"paul", "kim"}) T.till(20000, function() return R.on.phase == "board" end) car = me() at[tostring(me())] = {x = R.on.meet.x, y = R.on.meet.y, z = 5.0} T.till(20000, function() return R.on.phase == "way" end)
  T.emit("place_found", {["for"] = "passport", list = {{x = 500, y = 500, name = "Snack"}}}) T.wait(60)
  at[tostring(me())] = {x = 510.0, y = 500.0, z = 5.0} T.wait(3300) T.ok("he has eaten", R.on.fed == true)
  local _, line = T.task("tour") T.ok("her plane stands at the top", line ~= nil and line.mid:find("plane in", 1, true) ~= nil, line and line.mid)
  R.on.since = R.on.since - 10000000 T.wait(1100) _, line = T.task("tour") T.ok("and is gone at some time", line.mid == "the plane is gone" and line.warn == true)
  local purse = T.purse() T.need("callOff")() T.wait(100)
  T.ok("called off: the cab is paid, the guests go", R.on == nil and purse - T.purse() == 40 and S.room() == 3)
end)

T.case("a mission, a load, the other one, nobody there", function()
  start() know("beach") T.need("lead")("beach") T.till(3000, function() return R.on end) T.till(20000, function() return R.on.phase == "board" end)
  mission = true T.wait(1200) T.ok("a mission ends it, for nothing", R.on == nil and T.purse() == 1000 and T.need("lead")("beach") == false)
  mission = false T.need("lead")("beach") T.till(3000, function() return R.on end) T.wait(3000)
  T.emit("player_spawned", {}) T.wait(60) T.ok("a load ends it", R.on == nil and S.room() == 3)
  T.set("resumeAt", 0) T.fakeVh("spawn_ped", function() return nil end)
  T.need("lead")("beach") T.till(3000, function() return R.on end) T.till(60000, function() return R.on == nil end) T.ok("nobody comes: it says so and ends", R.on == nil and T.told("nobody has come"))
  who = "player_lucia" T.need("whose").check() T.ok("Lucia has an empty stamp book", T.need("total")() == 0)
  who = "player_jason" T.need("whose").check() my().stamps = {} know("beach") T.ok("Jason has his", T.need("total")() == 6)
  T.emit("job_ask", {}) T.wait(60) local n, v = T.sent("job_offer") T.ok("a tour on the board", n == 1 and v.ok and v.id == "tour:beach", n)
end)

T.case("thirty days with a tour each: ranks grow, and an hour pays like other work", function()
  start() know("capri") know("walls")
  local sum = 0
  for d = 1, 30 do
    day = d
    T.purse(1000, 0)
    local stars = d % 6 == 0 and 2 or 4
    T.need("R") local before = T.purse()
    -- the way a tour is paid, without driving each of them
    local t = {trip = T.need("TRIP").capri, since = vh.ticks(), way = 6000}
    local J = T.need("J") local guests, stops = J.rank() >= 2 and 3 or 2, J.rank() >= 3 and 4 or 3
    J.book("x", (150 + 110 * stops + 60 * guests + math.min(350, t.way * 0.03)) * (0.6 + 0.1 * stars)) T.wait(60)
    if stars >= 3 then my().tours = my().tours + 1 end
    if d % 10 == 0 then own.store.set("my_jason", my()) T.emit("save_loaded", {matched = true, older = false}) T.wait(60) end
    sum = sum + T.purse() - before
  end
  local J = T.need("J")
  T.ok("the fourth rank after thirty days", J.rank() == 4, J.rank())
  local hour = sum / 30 * 6                       -- a tour of 6 km with three or four stops takes about ten minutes
  T.value("dollars an hour", hour) T.ok("between 3,000 and 8,000 dollars an hour is ordinary work", hour > 3000 and hour < 8000, hour)      -- the sums above are a copy of the formula in main.lua (pay of a tour), not its result
end)
T.case("money that is refused waits, one job at a time, and nobody pays for a tour without guests", function()
  -- Who keeps what: a wage or a prize is kept by job.lua (store "job_owed", paid every 10 s), souvenirs by the passport (my.owed, every 20 s).
  start() local function owed() return my().owed or {} end
  local function kept() local l = own.store.get("job_owed", nil) return type(l) == "table" and l or {} end
  local function said(text) local _, c = T.notices():gsub(text, "") return c end
  local add, bank = vh.cash_add, vh.bank_add local function shut() T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end) end
  local function open() T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) end
  local function settled() return #kept() == 0 and #owed() == 0 end
  T.later(function() local ok, list = pcall(T.need, "owed", "=job") if ok and type(list) == "table" then for k = #list, 1, -1 do list[k] = nil end end own.store.delete("job_owed") end)
  T.ok("nothing is owed from before", settled(), #kept() .. " / " .. #owed())
  local t = T.need("TRIP").keys local prize = 60 * #t.sights shut() T.mark()
  for _, s in ipairs(t.sights) do stand(s) T.wait(3300) end T.wait(10000)
  local k = kept()[1] or {}
  T.ok("a round trip is done, neither the wallet nor the account takes the prize: it waits, and that is said once", my().trips.keys ~= nil and said("your money waits") == 1 and T.purse() == 1000 and T.sent("income") == 0, T.notices())
  T.ok("it is kept once: by job.lua, in the store, with what it was for, and not in the passport as well", #kept() == 1 and k.sum == prize and k.what == t.name and k.kind == "prize" and #owed() == 0, #kept() .. " / " .. #owed())
  open() pcall(T.set, "owedAt", -1e9) T.mark() T.till(12000, settled) T.wait(100) local n, v = T.sent("income")
  T.ok("it comes when the wallet takes it, once, and that is said", T.purse() == 1000 + prize and settled() and n == 1 and v.sum == prize and v.kind == "prize" and T.told("$" .. prize .. " that was still owed to you is paid"), T.purse() .. ", " .. T.notices())
  pcall(T.set, "owedAt", -1e9) T.wait(11000) T.ok("and not again, neither by job.lua (every 10 s) nor by the passport", T.purse() == 1000 + prize and (T.sent("income")) == 1, T.purse())
  know("capri") shut() T.purse(1000, 1000) T.mark() v = tour("capri", {"winston", "joy"}, {event = 2, choice = "tell"}) T.wait(200)
  local wage, gift = kept()[1] or {}, owed()[1] or {}
  T.ok("a tour and its souvenirs wait as well, and the tour counts", v ~= nil and v.good and v.pay > 400 and my().tours == 1 and T.purse() == 1000 and T.sent("income") == 0, T.purse())
  T.ok("the wage is with job.lua, the souvenirs are in the passport of whoever is played, each once, and it is said once", #kept() == 1 and wage.sum == (v and v.pay) and #owed() == 1 and gift.kind == "gift" and gift.what == "souvenirs"
    and #(own.store.get("my_jason").owed or {}) == 1 and said("your money waits") == 1, #kept() .. " / " .. #owed() .. ", said " .. said("your money waits"))
  local both = (tonumber(wage.sum) or 0) + (tonumber(gift.sum) or 0)
  open() pcall(T.set, "owedAt", -1e9) T.mark() T.till(12000, settled) T.wait(100)
  T.ok("both come when the wallet takes them: two bookings, the sum of the two", settled() and T.purse() == 1000 + both and (T.sent("income")) == 2 and gift.sum > 0, T.purse() .. " of " .. 1000 + both)
  pcall(T.set, "owedAt", -1e9) T.wait(11000) T.ok("and neither comes a second time", T.purse() == 1000 + both and (T.sent("income")) == 2, T.purse())
  T.mark() T.need("lead")("capri") T.till(3000, function() return R.on end) T.wait(1200) local n, j = T.sent("job_on")
  T.ok("the job mods hear that a tour runs", n == 1 and j.on == true and j.from == "passport" and j.id == "tour:capri", n)
  T.mark() R.stop("test") T.wait(1200) n, j = T.sent("job_on") T.ok("and that it is over", n == 1 and j.on == false, n)
  T.emit("job_on", {from = "taxi", id = "fare", on = true}) T.wait(60) T.mark()
  T.ok("another job runs: no tour, and the reason is said", T.need("lead")("capri") == false and T.told("first finish the job you are doing"), T.notices())
  T.mark() T.emit("job_ask", {}) T.wait(60) local _, o = T.sent("job_offer") T.ok("the board says the same", o ~= nil and o.ok == false and o.why == "First finish the job you are doing", o and tostring(o.why))
  T.emit("job_on", {from = "taxi", id = "fare", on = false}) T.wait(60)
  T.purse(1000, 1000) T.ok("taken", T.need("lead")("capri") == true) T.till(3000, function() return R.on end) T.till(20000, function() return R.on and R.on.phase == "board" end)
  car, speed = me(), 0 if R.on then local m = R.on.meet at[tostring(me())] = {x = m.x, y = m.y, z = m.z} end T.till(20000, function() return R.on and R.on.phase == "way" end)
  if not R.on then return T.ok("on the way", false) end
  T.mark() for _, g in ipairs(R.on.guests) do if g.q then S.leave(g.q, "test", "now") g.q = nil g.lost = true end end T.wait(1300) local _, lost = T.sent("job_over")
  T.ok("every guest is gone on the way: the tour ends, and nobody pays for it", R.on == nil and T.purse() == 1000 and #owed() == 0 and lost ~= nil and lost.pay == 0 and lost.good == false and T.told("Nobody pays for a tour without guests"), T.purse())
  car = nil
  -- Jason and Lucia: the passport keeps for each of them, and job.lua writes down whose wage it is (job.lua, J.book and the timer below it)
  T.purse(1000, 1000) shut() T.mark() local ok, sum = T.need("book")("A tour", 300)
  T.ok("refused while Jason is played: kept, with his name", ok == false and #kept() == 1 and kept()[1].who == "jason" and #owed() == 0, tostring((kept()[1] or {}).who))
  who = "player_lucia" T.need("whose").check() T.wait(100) local hers, sum2 = T.need("book")("A tour", 200)
  T.ok("Lucia is played and is refused as well: two are kept, his first", hers == false and #kept() == 2 and kept()[2].who == "lucia" and #owed() == 0, #kept())
  open() T.mark() T.wait(21000)                    -- job.lua tries twice in that time
  T.ok("while Lucia is played hers comes, past his, and what Jason earned waits for him", (T.sent("income")) == 1 and T.purse() == 1000 + sum2 and #kept() == 1 and kept()[1].who == "jason" and kept()[1].sum == sum, T.purse())
  who = "player_jason" T.need("whose").check() T.till(12000, settled) T.wait(100)
  T.ok("back as Jason his comes, once, and nothing is owed any more", settled() and T.purse() == 1000 + sum2 + sum and (T.sent("income")) == 2, T.purse())
  T.purse(1000, 1000) T.need("lead")("capri") T.till(3000, function() return R.on end) if not R.on then return T.ok("a tour", false) end
  T.wait(1100) pcall(T.set, "long", 46 * 60) T.mark() T.wait(1300) local _, late = T.sent("job_over")
  T.ok("a tour nobody goes on with ends after 45 minutes, for nothing, and the board is free", R.on == nil and T.purse() == 1000 and late ~= nil and late.pay == 0 and late.good == false and T.told("They take a cab"), T.notices())
end)
-- The part itself goes off and on again, as the switch on the mods page does it. Last in the file: what the lines above hold of the mod is of the one that ran before.
local BUNDLE = "@better-life/main.lua"
local function part(id, on) T.need("switchPart", BUNDLE)(id, on) T.till(3000, function() return (T.need("running", BUNDLE)[id] ~= nil) == on end) T.wait(300) end
T.case("switched off in the middle of a tour: the job mods hear that it is over, nobody is paid, and nothing of it is there afterwards", function()
  start() know("capri") T.mark()
  T.ok("a tour is taken", T.need("lead")("capri") == true, T.notices()) T.till(3000, function() return R.on end) T.wait(1200)
  if not R.on then return T.ok("a tour runs", false) end
  local guests = #R.on.guests T.mark() part("passport", false)
  local n, j = T.sent("job_on")
  T.ok("the job mods hear that the tour is over", n == 1 and j.on == false and j.from == "passport" and j.id == "tour:capri", n)
  T.ok("nobody was paid and nobody pays", T.purse() == 1000 and T.sent("income") == 0 and T.sent("expense") == 0, T.purse())
  T.ok("no line is left at the top and no question is open", T.task("tour") == nil and T.panel() == nil and guests > 0, guests)
  part("passport", true)
  T.ok("on again: no tour runs", T.need("R").on == nil)
  T.need("R").stop("test")
end)
