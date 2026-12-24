-- Test of Work (docs/mod-tests.md): the test is every job in the city, and does each small job once with the time turned forward. The
-- place of a job is a few steps from where you really stand, so that boxes and people are in the picture; where YOU stand is faked.
local w
local function clear(t) for k in pairs(t) do t[k] = nil end end
local function my() return T.need("my") end
local function job() return T.get("job", "=small") end
local function find(page, label) for _, it in ipairs(page or {}) do if type(it) == "table" and it.text == label then return it end end end
local function luck(percent) local was = math.random math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return percent end return b and a or 1 end T.later(function() math.random = was end) end
local function start(good)                       -- a stranger at noon on the tenth, on foot, 100 m from the place of the next job
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  w = {ped = ped, real = real, at = {x = real.x + 100, y = real.y, z = real.z}, day = 10, hour = 12, wanted = 0, speed = 0, health = 1.0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == ped or w.inside and w.inside[tostring(e)] then return w.at end return real end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return w.inside and w.inside[tostring(e)] or nil end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(e, h) w.pose = h end) T.fake("TASK::CLEAR_PED_TASKS", nil) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("paused", function() return false end) T.fakeVh("road_near", function() if w.noRoad then return nil end return {x = real.x + (w.off or 6), y = real.y + 4, z = real.z}, 0 end) T.fakeVh("model_key", function(e) if e == ped then return 0xC3 end return 0x11 end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.keep(T.need("cfg")) T.keep(T.need("offers")) clear(T.need("offers"))
  T.later(function() T.need("small").stop("test") T.set("who", nil) vh.store.delete("work.who_C3") end)
  T.set("who", nil) vh.store.delete("work.who_C3") T.need("load_")() T.set("taken", nil) T.set("others", {}, "=stage") T.set("econAt", -1e9, "=stage")
  for _, v in ipairs({"recordAt", "paperAt", "ecoAt", "askedAt"}) do T.set(v, -1e9) end
  if good then my().jobs.work = {good = good, bad = 0, sum = 0} end
  T.purse(100, 50000) T.mark()
end
local function offer(v) v.from, v.id, v.title = v.from or "tst", v.id or "a", v.title or "Deliver a cake" T.emit("job_offer", v) T.wait(60) return T.need("offers")[v.from .. "|" .. v.id] end
local function over(v) v.from, v.title = v.from or "tst", v.title or "Deliver a cake" T.emit("job_over", v) T.wait(60) end

T.case("the board: offers, conditions, taking one", function()
  start()
  local against = T.need("against")
  local o = offer({pay = 120, minutes = 6, place = "South Beach"}) T.ok("an offer from a job", o ~= nil and against(o) == nil, "") T.ok("what the job itself says", against(offer({id = "b", ok = false, why = "Get into a car first"})) == "Get into a car first", "")
  local gold = offer({id = "c", pay = 950}) T.ok("$950: only for somebody reliable", against(gold) == "They want somebody more reliable (55)", tostring(against(gold))) my().name = 60 T.ok("at 60 they take you", against(gold) == nil, tostring(against(gold)))
  local cab, cop, fly, boat = offer({from = "taxi"}), offer({from = "police-duty"}), offer({from = "air-service"}), offer({from = "harbour"}) T.ok("nobody keeps papers: nothing is asked for", not against(cab) and not against(cop) and not against(fly), "")
  T.emit("licence", {kinds = {car = "valid", pilot = "none", boat = "expired"}, points = 8}) T.emit("record", {open = 1, count = 1}) T.wait(60)
  T.ok("Taxi: eight points are too many", against(cab) == "Too many points on your licence", tostring(against(cab))) T.ok("Air service: a pilot's licence", against(fly) == "You need a licence for this", "") T.ok("Harbour: it has run out", against(boat) == "Your licence has run out", "") T.ok("Police duty: a clean record", against(cop) == "Only with a clean record", tostring(against(cop)))
  -- on the phone
  T.set("askedAt", -1e9) T.mark() T.emit("web_ask", {}) T.wait(80) local n, site = T.sent("web_site") T.ok("the board as a page of the Browser", n == 1 and find(site.items, "Deliver a cake") ~= nil and T.sent("job_ask") == 1, #site.items .. " lines")
  local row = find(site.items, "Deliver a cake") T.ok("each with a page of its own", site.pages[row.open] ~= nil and find(site.pages[row.open], "Take it") ~= nil, tostring(row.open)) T.emit("web_do", {from = "work", id = "jobs", act = "take:tst|a"}) T.wait(60) local c, v = T.sent("job_take") T.ok("taken: the job hears it", c == 1 and v.from == "tst" and v.id == "a", c .. " times")
  T.emit("web_do", {from = "work", id = "jobs", act = "take:tst|gone"}) T.wait(60) T.ok("one that is gone", T.told("somebody else was faster"), T.notices()) T.choose("Offer number", 1) T.ok("the board in the menu too", T.says("That is") ~= "no offer with that number", T.says("That is"))
  T.mark() T.press("Take this offer") T.wait(60) T.ok("by number", T.sent("job_take") == 1 or T.told("Only") or T.told("You need") or T.told("licence"), T.notices())
end)

T.case("reliability, ranks, the record", function()
  start()
  local rank = T.need("rank")
  over({pay = 200, good = true, stars = 5, minutes = 4}) T.ok("well done: four more", my().name == 54, tostring(my().name)) over({pay = 150, good = true, stars = 3}) T.ok("done: three more", my().name == 57, tostring(my().name)) over({good = false}) T.ok("broken off: eight less", my().name == 49, tostring(my().name))
  T.ok("two good jobs: still rank 1", rank("tst") == 1, tostring(rank("tst"))) for _, s in ipairs({{3, 2}, {8, 3}, {16, 4}, {30, 5}}) do my().jobs.tst.good = s[1] T.ok(s[1] .. " good ones: rank " .. s[2], rank("tst") == s[2], tostring(rank("tst"))) end
  offer({from = "taxi", rank = 4, ranks = {"a", "b", "c", "Driver with a name"}}) T.ok("a job that counts its own rank is believed", rank("taxi") == 4 and my().jobs.taxi.name == "Driver with a name", tostring(rank("taxi")))
  T.mark() T.till(11500, function() return T.sent("work") > 0 end) local _, v = T.sent("work") T.ok("every ten seconds the others hear it", v ~= nil and v.reliability == 49 and v.ranks.tst == 5 and v.ranks.taxi == 4 and v.ranks.work == 1, v and v.reliability or "nothing")
  T.mark() T.emit("docs_ask", {}) T.wait(80) _, v = T.sent("docs") T.ok("a work record and, without Economy, a payslip", #v.list == 2 and v.list[1].group == "Work" and #v.list[1].items == 4, #v.list .. " papers") T.emit("economy", {pay = 1}) T.wait(60) T.mark() T.emit("docs_ask", {}) T.wait(80) T.ok("Economy writes its own payslips", #select(2, T.sent("docs")).list == 1, "")
  T.need("save")() local was = my() T.set("who", nil) T.need("load_")() T.ok("kept in the store", my() ~= was and my().name == 49 and my().jobs.tst.good == 30 and #my().list == 3, #my().list .. " jobs") my().name = 28 T.mark() over({good = false}) T.ok("under 25 it says so", my().name == 20 and T.told("break off too much"), T.notices())
end)

T.case("the pick of the day", function()
  start() luck(50) my().name = 80
  local o = offer({pay = 400}) T.need("choosePick")() T.ok("one good offer, marked", T.need("isPick")(o), tostring(my().pick)) T.need("take")(o) T.mark() over({pay = 400, good = true, stars = 4}) local _, i = T.sent("income") T.ok("four stars: a quarter more", vh.cash() == 200 and i.sum == 100 and i.kind == "wage", "$" .. vh.cash())
  T.need("take")(o) over({pay = 400, good = true, stars = 5}) T.ok("once a day", vh.cash() == 200, "$" .. vh.cash()) w.day = 11 my().name = 50 T.need("choosePick")() T.ok("nothing for a name below 70", not T.need("isPick")(o), "")
end)

-- A small job by hand: go there, press the key, let the time of the work run out.
local function go(at) w.at = {x = at.x, y = at.y, z = at.z} T.wait(300) end
local function key(at) go(at) T.till(3000, function() return T.panel() ~= nil end) T.answer("use") T.wait(40) if job() and job().busy then job().busy.till = vh.ticks() end T.wait(320) end
local function begin(id, good) start(good or 0) luck(50) T.need("small").start(id) return job() end

T.case("carrying crates", function()
  local j = begin("crates") if not T.ok("it begins, with a mark and a line", j ~= nil and j.pay == 230 and T.sent("guide_to") == 1, T.notices()) then return end
  go(j.at) T.till(4000, function() return j.set ~= nil end) T.value("boxes in the world", j.set and #j.set or 0) T.shot("crates")
  key(j.from[1]) T.ok("picked up", j.carry == true and w.pose == vh.joaat("carry_pickup_box_1"), "") key(j.to[1]) T.ok("and put down over there", j.done == 1 and not j.carry, tostring(j.done)) T.wait(400) T.ok("the line counts", (T.task("job") or ""):find("1 of 6", 1, true) ~= nil, tostring(T.task("job"))) T.shot("one is over there")
  T.mark() for i = 2, 6 do key(j.from[i]) key(j.to[i]) end local n, v = T.sent("job_over") T.ok("six of six: paid, five stars", n == 1 and v.good and v.stars == 5 and vh.cash() == 330 and job() == nil, "$" .. vh.cash()) T.ok("and it counts for your name", my().name == 54 and my().jobs.work.good == 1, tostring(my().name))
end)

T.case("sweeping, walking away, breaking off", function()
  local j = begin("sweep") go(j.at) key(j.from[1]) T.ok("a broom, one spot done", j.done == 1 and w.pose == vh.joaat("stand_sweep_withpushbroom"), tostring(j.done))
  go(j.from[2]) T.till(3000, function() return T.panel() ~= nil end) T.answer("use") T.wait(60) w.at = {x = w.at.x + 4, y = w.at.y, z = w.at.z} T.wait(300) T.ok("moving stops it", j.done == 1 and not j.busy and T.told("stay where you are"), T.notices()) T.mark() for i = 2, 5 do key(j.from[i]) end T.ok("five spots: $220", vh.cash() == 320 and job() == nil, "$" .. vh.cash())
  j = begin("sweep") go(j.at) key(j.from[1]) key(j.from[2]) T.mark() go({x = j.at.x + 200, y = j.at.y, z = 0}) local _, v = T.sent("job_over") T.ok("you walk away: paid for two of five, no good job", vh.cash() == 188 and v.good == false, "$" .. vh.cash())
  begin("sweep") T.mark() T.press("Stop working") T.wait(60) T.ok("broken off: nothing, and eight points", vh.cash() == 100 and my().name == 42, tostring(my().name)) begin("sweep") T.emit("player_spawned", {}) T.wait(60) T.ok("a save is loaded: over, no harm", job() == nil and my().name == 50, tostring(my().name)) begin("sweep") w.story = true T.wait(400) T.ok("a mission: over, no harm", job() == nil and my().name == 50, "")
end)

T.case("keeping watch", function()
  T.ok("not at rank 1", begin("guard") == nil and T.told("From rank 2"), T.notices()) local j = begin("guard", 3) go(j.at) j.next = vh.ticks() T.wait(400) T.ok("a noise", j.noise ~= nil and T.told("You hear something"), T.notices()) go(j.noise.at) T.ok("looked after", j.seen_ == 1 and not j.noise, tostring(j.seen_)) go(j.at) j.next = vh.ticks() T.wait(400) j.noise.till = 0 T.wait(300) T.ok("the second one not", j.heard == 2 and j.seen_ == 1, "")
  T.mark() j.stood = 200000 T.wait(400) local _, v = T.sent("job_over") T.ok("three minutes are over: three stars", v and v.stars == 3 and vh.cash() == 340, "$" .. vh.cash()) j = begin("guard", 3) go(j.at) go({x = j.at.x + 30, y = j.at.y, z = 0}) j.away = 31000 T.wait(300) T.ok("left your post: nothing", job() == nil and vh.cash() == 100 and T.told("You left your post"), "$" .. vh.cash())
end)

T.case("washing a car", function()
  local j = begin("wash", 3) go({x = j.at.x + 15, y = j.at.y, z = j.at.z}) T.till(5000, function() return j.car ~= nil or job() == nil end)
  if not job() then return T.game("a car to wash", false, T.notices()) end
  T.ok("a dirty car", T.called("VEHICLE::SET_VEHICLE_DIRT_LEVEL") >= 1, "") T.shot("a dirty car") T.wait(300) T.mark()
  for i = 1, 5 do local p = T.till(3000, function() return T.panel() ~= nil end) if not p then break end T.answer("use") T.wait(40) if job() and job().busy then job().busy.till = vh.ticks() end T.wait(320) end
  T.ok("five things: clean, and paid", job() == nil and vh.cash() == 340 and T.told("It shines"), "$" .. vh.cash())
end)

T.case("seeing somebody home", function()
  start(8) luck(20) w.inside = {} T.need("small").start("escort") T.ok("you need a car", job() == nil and T.told("Get into a car first"), T.notices())
  local function ride(roll) start(8) luck(roll) w.inside = {[tostring(w.ped)] = w.ped} w.off = 6 w.at.x = w.real.x + 300 T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.health end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true) T.fake("TASK::TASK_ENTER_VEHICLE", function(p, c) w.inside[tostring(p)] = c end) T.need("small").start("escort") local j = job()
    go(j.at) T.till(5000, function() return j.q ~= nil or job() == nil end) if job() then T.shot("they wait") w.off = 1500 T.till(3000, function() return j.riding end) end return j end
  local j = ride(20) if not job() then return T.game("somebody to see home", false, T.notices()) end
  T.ok("they get in, and say where", j.riding == true and j.to ~= nil and T.sent("guide_to") == 2, T.notices()) T.near("over a kilometre", j.long, 1500, 80)
  w.at = {x = j.at.x + 700, y = j.at.y, z = 0} T.wait(400) T.ok("a car behind you: a yes or no", T.panel() ~= nil and T.panel().kind == "call", T.notices()) T.answer("yes") T.wait(60) w.at = {x = w.at.x + 550, y = w.at.y, z = 0} T.wait(400) T.ok("lost it", j.tip == 60 and T.told("That was good driving"), T.notices())
  T.mark() go(j.to) local _, v = T.sent("job_over") T.ok("home: $430 and $60 for the drive", vh.cash() == 590 and v and v.stars == 5, "$" .. vh.cash())
  j = ride(50) if job() then w.at = {x = j.at.x + 700, y = j.at.y, z = 0} T.wait(400) w.speed = 9 T.answer("yes") T.wait(300) T.ok("they want to stop", j.halt ~= nil, "") w.speed = 0 T.wait(400) T.ok("stopped", j.tip == 40, tostring(j.tip)) w.health = .8 T.mark() go(j.to) _, v = T.sent("job_over") T.ok("with a dent: three stars", v and v.stars == 3 and vh.cash() == 570, v and v.stars .. " stars" or "none") end
  j = ride(90) if job() then T.toggle("Something can happen on the way", true) w.at = {x = j.at.x + 700, y = j.at.y, z = 0} T.wait(400) T.ok("or nothing happens", T.panel() == nil, "") w.inside[tostring(w.ped)] = nil T.wait(300) j.out = vh.ticks() - 46000 T.wait(300) T.ok("left alone in the car: nothing paid", job() == nil and vh.cash() == 100, "$" .. vh.cash()) end
end)

T.case("offers of our own, large jobs, no road", function()
  start(16) local list = T.need("small").offers() T.ok("three, with pay and time", #list == 3 and list[1].from == "work" and list[1].pay >= 220 and list[1].rank == 4, #list .. " offers") w.day = 11 T.ok("other ones tomorrow", T.need("small").offers()[1].id ~= list[1].id, "")
  T.toggle("Large jobs", true) luck(50) T.need("small").start("sweep") T.ok("large: more to do, more to earn", job() and job().pay == 352, tostring(job() and job().pay)) T.need("small").stop("test") T.toggle("Large jobs", false) w.noRoad = true T.mark() T.need("small").start("sweep") T.ok("no road near: it says so", job() == nil and T.told("nobody needs you around here"), T.notices())
  w.noRoad = nil T.emit("job_take", {from = "work", id = "crates"}) T.wait(60) T.ok("taken from the board", job() ~= nil and job().id == "crates", "")
end)

T.case("a firm of your own", function()
  start(16) luck(50) local small = T.need("small") small.found() T.ok("not before rank 5", my().firm == nil and T.told("from rank 5"), T.notices()) my().jobs.work.good = 30 T.press("Open the firm") T.ok("opened, from the account", my().firm ~= nil and select(2, T.purse()) == 41000, "$" .. select(2, T.purse()))
  T.purse(2000) for _ = 1, 4 do T.press("Take a helper on") end T.ok("three helpers at most", my().firm.helpers == 3 and vh.cash() == 200, tostring(my().firm.helpers)) w.day = 12 small.settle() T.near("two days, three helpers: about $180 each", my().firm.till, 1080, 6) small.settle() T.near("a day counts once", my().firm.till, 1080, 6)
  T.mark() T.press("Fetch the takings") T.ok("fetched, and told", my().firm.till == 0 and vh.cash() > 1200 and select(2, T.sent("income")).kind == "shop", "$" .. vh.cash()) T.press("Let a helper go") T.ok("one goes", my().firm.helpers == 2, "") T.emit("web_ask", {}) T.wait(80) T.ok("on the phone too", select(2, T.sent("web_site")).pages.firm ~= nil, "")
end)

T.case("the firm and the money balance; days slept away", function()
  start(16) luck(50) local small = T.need("small") my().jobs.work.good = 30
  T.emit("economy", {pay = .5, cost = 1.5, shops = 6}) T.wait(60) T.later(function() T.emit("economy", {pay = 1, cost = 1, shops = 1}) T.wait(60) end)
  T.purse(20000) T.press("Open the firm") for _ = 1, 3 do T.press("Take a helper on") end
  local paid = 20000 - vh.cash() T.ok("half as much again to open", paid == 13500 + 2700, "$" .. paid)
  local f = my().firm f.day, f.till, f.lived = w.day - 1, 0, 1 small.settle() T.near("three times the takings", f.till, 1620, 10)
  T.near("it pays for itself in 9 to 15 days", paid / (3 * 3 * (420 * .9 - 240)), 13, 2)
  f.day, f.till, f.lived = w.day - 3, 0, 0 small.settle() T.ok("three days slept away: nothing", f.till == 0, "$" .. f.till)
  small.lived(1200) f.day = w.day - 1 small.settle() T.near("twenty minutes of play: half a day", f.till, 810, 10)
end)
