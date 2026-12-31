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
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", function() return w.full == true end) T.fake("TASK::IS_PED_BEING_ARRESTED", function() return w.arrest and 1 or 0 end)
  T.keep(T.need("cfg")) T.need("cfg").foreman, T.need("cfg").calls = false, false
  T.keep(T.need("offers")) clear(T.need("offers"))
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
  T.emit("record", {open = 0, convicted = {what = "robbery", grade = 3, days = 12, violent = true}}) T.wait(60) T.ok("convicted: not with the police, with the reason and the days", against(cop) == "Convicted: robbery. 12 more days", tostring(against(cop))) T.ok("other work does not ask for it", against(o) == nil, tostring(against(o)))
  T.emit("record", {open = 0, convicted = {what = "speeding", grade = 1, days = 1}}) T.wait(60) T.ok("the police mind a small matter, too, for its few days", against(cop) == "Convicted: speeding. 1 more day" and against(o) == nil, tostring(against(cop)))
  T.emit("record", {open = 0, probation = 4}) T.wait(60) T.ok("on probation", against(cop) == "On probation: 4 more days", tostring(against(cop))) T.emit("record", {open = 0}) T.wait(60) T.ok("clean again", against(cop) == nil, tostring(against(cop))) T.emit("record", {open = 1}) T.wait(60)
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

-- A small job by hand: go there, press the key, let the time of the work run out.
local function go(at) w.at = {x = at.x, y = at.y, z = at.z} T.wait(300) end
local function key(at) go(at) T.till(3000, function() return T.panel() ~= nil end) T.answer("use") T.wait(40) if job() and job().busy then job().busy.till = vh.ticks() end T.wait(320) end
local function begin(id, good) start(good or 0) luck(50) T.need("small").start(id) return job() end

T.case("reasons, a missed job, and making it good", function()
  local j = begin("sweep") T.ok("nothing yet", T.says("The last reason") == "nothing yet" and T.says("To make good") == "nothing", T.says("The last reason"))
  T.press("Stop working") T.wait(80) T.ok("broken off: the reason stands there", T.says("The last reason") == "Sweep a yard: broken off (-8), today" and T.says("To make good") == "Sweep a yard, for half the pay", T.says("The last reason"))
  my().name = 80 offer({pay = 400}) T.need("choosePick")() T.ok("no pick of the day until it is made good", my().pick == nil, tostring(my().pick))
  T.need("small").start("sweep") j = job() T.ok("the way back: half the pay", j ~= nil and j.pay == 110, tostring(j and j.pay)) go(j.at) for i = 1, 5 do key(j.from[i]) end T.till(3000, function() return my().miss == nil end)
  T.ok("made good", my().miss == nil and T.says("The last reason") == "Sweep a yard: made good (+4), today" and T.told("made good") and my().name == 88, T.says("The last reason") .. ", " .. my().name)
  begin("sweep") job().since = vh.ticks() - 900001 T.till(3000, function() return my().miss ~= nil end) T.ok("never came: the same, in its own words", job() == nil and T.told("you never came") and my().why[1].text == "Sweep a yard: you never came" and my().miss.id == "sweep", T.notices())
  w.day = 18 T.ok("after a week they forget it", T.says("To make good") == "nothing", T.says("To make good"))
  begin("sweep") w.arrest = true T.till(3000, function() return my().miss ~= nil end) T.ok("arrested at work: no points, but the work is left", job() == nil and my().name == 50 and my().miss ~= nil and T.told("you were arrested"), T.notices()) w.arrest = nil
  begin("sweep") T.emit("custody", {on = true}) T.till(3000, function() return my().miss ~= nil end) T.ok("a cell", job() == nil and my().miss ~= nil, "") begin("sweep") T.emit("custody", 5) T.emit("custody", {}) T.wait(60) T.ok("rubbish does nothing", job() ~= nil, "") T.need("small").stop("test")
  start() w.story = true over({good = false}) T.ok("the story called you away from another job: nobody minds", my().name == 50 and my().jobs.tst == nil and my().why[1].by == 0, tostring(my().name)) w.story = nil
  T.need("save")() local s = vh.store.get("work.who_" .. T.need("who"), {}) s.why = {"x", {text = 5}, {text = "ok", by = "7"}} s.miss = {id = 4} s.fore = {crates = 3, sweep = {good = "2", last = "odd"}} s.owed = "many" vh.store.set("work.who_" .. T.need("who"), s) T.set("who", nil) T.need("load_")()
  T.ok("rubbish in the store", #my().why == 1 and my().why[1].by == 7 and my().miss == nil and my().fore.crates == nil and my().fore.sweep.good == 2 and my().owed == 0, vh.json.encode(my().why))
end)

T.case("a full wallet keeps the wage", function()
  start() local full = true T.fakeVh("cash_add", function(sum) if full then return false, "the wallet is full" end return vh.cash_add(sum) end) T.need("small").start("sweep") local j = job() go(j.at) T.mark() for i = 1, 5 do key(j.from[i]) end
  local n, v = T.sent("job_over") T.ok("kept, and told", my().owed == 220 and T.sent("income") == 0 and n == 1 and v.pay == 220 and T.told("are kept for you"), T.notices())
  T.press("Fetch the wages") T.wait(80) T.ok("still no room", my().owed == 220, tostring(my().owed)) full = false T.purse(1000) T.mark() T.press("Fetch the wages") T.wait(80) n, v = T.sent("income") T.ok("then it comes, with a reason and the time", my().owed == 0 and vh.cash() == 1220 and n == 1 and v.what == "wages kept for you" and v.from == "work" and type(v.t) == "number", "$" .. vh.cash())
  T.mark() T.press("Fetch the wages") T.wait(80) T.ok("once", T.told("no wages are kept"), T.notices())
end)

T.case("Corinne Vale, and the reference", function()
  start() local desk = T.need("desk")
  T.mark() T.emit("contacts_ask", {}) T.wait(60) local v for _, x in ipairs({T.sent("contacts")}) do if type(x) == "table" and x.from == "work" then v = x end end T.ok("a contact with a word about you", v and v.list[1].name == "Corinne Vale" and v.list[1].say == desk.remark() and #v.list[1].acts == 3, v and v.list[1].say or "nobody")
  offer({id = "x", pay = 120}) offer({id = "y", pay = 260, title = "Paint a wall"}) T.mark() T.press("Ask Corinne Vale for a job") T.wait(800) T.ok("the best one you can have", T.panel() ~= nil and T.panel().kind == "call" and T.panel().text:find("Paint a wall, $260", 1, true) ~= nil, T.panel() and T.panel().text or T.notices()) T.answer("yes") T.wait(60) local n, t = T.sent("job_take") T.ok("yes: you are put down", n == 1 and t.id == "y", tostring(t and t.id))
  w.story = true T.mark() desk.advise() T.wait(800) T.ok("not in a mission", T.panel() == nil and T.told("not during a mission"), T.notices()) w.story = nil
  T.emit("contact_call", {from = "work", id = "adviser", act = "why"}) T.wait(60) T.ok("what they say about you", T.told("50 of 100"), T.notices())
  T.ok("no reference yet", T.says("Reference") == "From a reliability of 60", T.says("Reference")) T.mark() T.emit("vouch_ask", {id = "q", n = 1}) T.wait(60) T.ok("and nobody vouches for you", T.sent("vouch") == 0, "")
  my().name = 66 T.ok("jobs count, too", T.says("Reference") == "After 5 jobs done, you have 0", T.says("Reference")) my().jobs.tst = {good = 6, bad = 0, sum = 0}
  T.mark() T.emit("vouch_ask", {id = "q", n = 1}) T.emit("vouch_ask", "x") T.emit("vouch_ask", {}) T.wait(60) n, v = T.sent("vouch") T.ok("she vouches for you", n == 1 and v.id == "q" and v.from == "work" and v.list[1].name == "Corinne Vale" and v.list[1].trust == 66, tostring(n)) T.emit("docs_ask", {}) T.wait(80) n, v = T.sent("docs") local ref for _, d in ipairs(v.list) do if d.id == "reference" then ref = d end end T.ok("and on paper", ref ~= nil and T.says("Reference") == "in Documents", #v.list .. " papers")
  my().miss = {id = "sweep", title = "Sweep a yard", day = T.need("S").day()} T.ok("a missed job stands against it, and she says so", T.says("Reference"):find("make good") and desk.remark():find("Dora Lind waited for you", 1, true) ~= nil, desk.remark()) my().miss = nil
  T.ok("nobody has told us", T.says("You work as") == "nobody has asked yet", T.says("You work as")) T.emit("economy", {pay = 1, employed = false}) T.wait(60) T.ok("self-employed", T.says("You work as") == "self-employed", T.says("You work as")) T.emit("economy", {pay = 1, employed = true}) T.wait(60) T.ok("employed", T.says("You work as") == "employed", T.says("You work as"))
  -- she calls about the pick of the day
  local S = T.need("S") T.keep(S) local called = 0 S.mayCall = function() return true end S.called = function() called = called + 1 end my().name = 80 T.need("cfg").calls = true luck(1) clear(T.need("offers")) offer({pay = 400}) T.need("choosePick")()
  desk.callPick() T.ok("a call, once", called == 1 and T.panel() ~= nil, T.notices()) T.answer("no") desk.callPick() T.ok("not twice a day", called == 1, tostring(called)) T.need("cfg").calls = false
end)

T.case("a foreman with a memory", function()
  start() local desk, S = T.need("desk"), T.need("S") T.keep(S) local who, prompt, went local home = w.at local function again() w.at = home T.need("small").start("crates") go(job().at) T.till(3000, function() return not job() or job().foreAsked end) T.wait(60) end      -- a tick later it is known whether somebody stands there
  S.room = function() return w.crowd and 0 or 3 end S.seen = function() return false end S.passer = function() return 77 end S.keep = function() return "0x4D" end S.leave = function() went = true end
  S.person = function(o) who = o return {ped = w.ped, name = o.name} end S.offer = function(q, text, fn) prompt = {q = q, text = text, fn = fn} end
  again() T.ok("switched off: nobody", who == nil, "") T.need("small").stop("test")
  T.need("cfg").foreman, w.crowd = true, true again() T.ok("three people about already: nobody", who == nil and job() ~= nil, "") T.need("small").stop("test") w.crowd = nil
  again() local j = job() T.ok("Walt Brunner, eight metres from the crates", who ~= nil and who.name == "Walt Brunner" and math.abs(math.sqrt((who.at.x - j.at.x) ^ 2 + (who.at.y - j.at.y) ^ 2) - 8.06) < .1 and prompt.text == "Talk to Walt Brunner", who and who.name or "nobody")
  prompt.fn(prompt.q) T.ok("you are new", T.panel() and T.panel().text:find("You are the new one", 1, true) == 1, T.panel() and T.panel().text or "nothing") T.answer("word") T.ok("no good word for a stranger", T.panel() and T.panel().text:find("I hardly know you", 1, true) == 1, T.panel() and T.panel().text or "nothing")
  my().fore.crates = {good = 2, bad = 0, last = "good"} prompt.fn(prompt.q) T.answer("word") T.ok("after two good jobs", my().name == 52 and my().why[1].text == "Walt Brunner put in a good word for you", tostring(my().name)) prompt.fn(prompt.q) T.answer("word") T.ok("once a day", my().name == 52, tostring(my().name))
  my().fore.crates.last = "bad" prompt.fn(prompt.q) T.ok("he remembers", T.panel() and T.panel().text:find("you left me standing", 1, true) ~= nil, T.panel() and T.panel().text or "nothing") T.answer("bye")
  T.need("small").stop("test") T.ok("he goes with the job", went == true, "") for _ = 1, 4 do if T.panel() then T.answer(nil, "timeout") T.wait(40) end end
end)

T.case("the pick of the day", function()
  start() luck(50) my().name = 80
  local o = offer({pay = 400}) T.need("choosePick")() T.ok("one good offer, marked", T.need("isPick")(o), tostring(my().pick)) T.need("take")(o) T.mark() over({pay = 400, good = true, stars = 4}) local _, i = T.sent("income") T.ok("four stars: a quarter more", vh.cash() == 200 and i.sum == 100 and i.kind == "wage", "$" .. vh.cash())
  T.need("take")(o) over({pay = 400, good = true, stars = 5}) T.ok("once a day", vh.cash() == 200, "$" .. vh.cash()) w.day = 11 my().name = 50 T.need("choosePick")() T.ok("nothing for a name below 70", not T.need("isPick")(o), "")
end)

T.case("carrying crates", function()
  local j = begin("crates") if not T.ok("it begins, with a mark and a line", j ~= nil and j.pay == 230 and T.sent("guide_to") == 1, T.notices()) then return end
  go(j.at) T.till(4000, function() return j.set ~= nil end) T.value("boxes in the world", j.set and #j.set or 0) T.shot("crates")
  key(j.from[1]) T.ok("picked up", j.carry == true and w.pose == vh.joaat("carry_pickup_box_1"), "") key(j.to[1]) T.ok("and put down over there", j.done == 1 and not j.carry, tostring(j.done)) T.till(3000, function() return (T.task("job") or ""):find("1 of 6", 1, true) end) T.ok("the line counts", (T.task("job") or ""):find("1 of 6", 1, true) ~= nil, tostring(T.task("job"))) T.shot("one is over there")
  T.mark() for i = 2, 6 do key(j.from[i]) key(j.to[i]) end local n, v = T.sent("job_over") T.ok("six of six: paid, five stars", n == 1 and v.good and v.stars == 5 and vh.cash() == 330 and job() == nil, "$" .. vh.cash()) T.till(3000, function() return my().name ~= 50 end) T.ok("and it counts for your name", my().name == 54 and my().jobs.work.good == 1, tostring(my().name))
end)

T.case("sweeping, walking away, breaking off", function()
  local j = begin("sweep") go(j.at) key(j.from[1]) T.ok("a broom, one spot done", j.done == 1 and w.pose == vh.joaat("stand_sweep_withpushbroom"), tostring(j.done))
  go(j.from[2]) T.till(3000, function() return T.panel() ~= nil end) T.answer("use") T.wait(60) w.at = {x = w.at.x + 4, y = w.at.y, z = w.at.z} T.wait(300) T.ok("moving stops it", j.done == 1 and not j.busy and T.told("stay where you are"), T.notices()) T.mark() for i = 2, 5 do key(j.from[i]) end T.ok("five spots: $220", vh.cash() == 320 and job() == nil, "$" .. vh.cash())
  j = begin("sweep") go(j.at) key(j.from[1]) key(j.from[2]) T.mark() go({x = j.at.x + 200, y = j.at.y, z = 0}) local _, v = T.sent("job_over") T.ok("you walk away: that is giving up, nothing is paid, no good job", vh.cash() == 100 and v.good == false and v.pay == 0, "$" .. vh.cash())
  begin("sweep") T.mark() T.press("Stop working") T.till(3000, function() return my().name ~= 50 end) T.ok("broken off: nothing, and eight points", vh.cash() == 100 and my().name == 42, tostring(my().name)) begin("sweep") T.emit("player_spawned", {}) T.wait(60) T.ok("a save is loaded: over, no harm", job() == nil and my().name == 50, tostring(my().name)) begin("sweep") w.story = true T.wait(400) T.ok("a mission: over, no harm", job() == nil and my().name == 50, "")
end)

T.case("keeping watch", function()
  T.ok("not at rank 1", begin("guard") == nil and T.told("From rank 2"), T.notices()) local j = begin("guard", 3) go(j.at) j.next = vh.ticks() T.wait(400) T.ok("a noise", j.noise ~= nil and T.told("You hear something"), T.notices()) go(j.noise.at) T.ok("looked after", j.seen_ == 1 and not j.noise, tostring(j.seen_)) go(j.at) j.next = vh.ticks() T.wait(400) j.noise.till = 0 T.wait(300) T.ok("the second one not", j.heard == 2 and j.seen_ == 1, "")
  T.mark() j.stood = 200000 T.wait(400) local _, v = T.sent("job_over") T.ok("three minutes are over: three stars", v and v.stars == 3 and vh.cash() == 340, "$" .. vh.cash())
  my().watched = 2 T.mark() T.emit("job_over", {from = "work", id = "guard", title = "Keep watch", good = true, stars = 4, pay = 0, minutes = 3}) T.wait(60) T.set("toldAt", -1e9) T.wait(1100) local _, says = T.sent("work") T.ok("three watches: a contract as a guard, for whoever asks", my().watched == 3 and says and says.contracts.guard == true and T.told("contract as a guard"), T.notices())
  my().name = 30 T.set("toldAt", -1e9) T.wait(1100) T.ok("it rests while nobody can rely on you", select(2, T.sent("work")).contracts.guard == false) my().name = 50
  j = begin("guard", 3) go(j.at) go({x = j.at.x + 30, y = j.at.y, z = 0}) j.away = 31000 T.wait(300) T.ok("left your post: nothing", job() == nil and vh.cash() == 100 and T.told("You left your post"), "$" .. vh.cash())
end)

T.case("washing a car", function()
  local j = begin("wash", 3) go({x = j.at.x + 15, y = j.at.y, z = j.at.z}) T.till(5000, function() return j.car ~= nil or job() == nil end)
  if not job() then return T.game("a car to wash", false, T.notices()) end
  T.ok("beside the lane, at a free place", math.abs(math.sqrt((j.at.x - w.real.x) ^ 2 + (j.at.y - w.real.y) ^ 2)) < 30, "")
  T.ok("a dirty car", T.called("VEHICLE::SET_VEHICLE_DIRT_LEVEL") >= 1, "") T.shot("a dirty car") T.wait(300) T.mark()
  for i = 1, 5 do local p = T.till(3000, function() return T.panel() ~= nil end) if not p then break end T.answer("use") T.wait(40) if job() and job().busy then job().busy.till = vh.ticks() end T.wait(320) end
  T.ok("five things: clean, and paid", job() == nil and vh.cash() == 340 and T.told("It shines"), "$" .. vh.cash())
end)

T.case("no room for the car to wash", function()
  start(3) luck(50) T.fakeVh("nearby_vehicles", function() return {} end) local spawned = 0 T.fakeVh("spawn_vehicle", function() spawned = spawned + 1 end)
  T.need("small").start("wash") local j = job() local near = T.need("free", "=small") T.keep(near) near.near = function() return nil, nil, nil, "test" end go(j.at) T.ok("it waits, and puts it on nobody", spawned == 0 and T.told("no room for the car yet") and job() == j, T.notices())
  for _ = 1, 4 do T.till(3000, function() return job() ~= j or (j.lookAt or 0) > vh.ticks() end) j.lookAt = 0 end T.till(3000, function() return job() == nil end) T.ok("then it gives up, and nobody blames you", job() == nil and spawned == 0 and my().name == 50 and my().miss == nil and T.told("no room for a car here"), T.notices())
end)

T.case("seeing somebody home", function()
  start(8) luck(20) w.inside = {} T.need("small").start("escort") T.ok("you need a car", job() == nil and T.told("Get into a car first"), T.notices())
  local function ride(roll) start(8) luck(roll) w.inside = {[tostring(w.ped)] = w.ped} w.off = 6 w.at.x = w.real.x + 300 T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.health end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true) T.fake("TASK::TASK_ENTER_VEHICLE", function(p, c) w.inside[tostring(p)] = c end) T.need("small").start("escort") local j = job()
    w.off = 1500 go(j.at) T.till(5000, function() return j.q ~= nil or job() == nil end) if job() then T.shot("they wait") T.till(3000, function() return j.riding end) end return j end
  local j = ride(20) if not job() then return T.game("somebody to see home", false, T.notices()) end
  T.ok("they get in, and say where", j.riding == true and j.to ~= nil and T.sent("guide_to") == 2, T.notices()) T.near("over a kilometre", j.long, 1500, 80)
  w.at = {x = j.at.x + 700, y = j.at.y, z = 0} T.wait(400) T.ok("a car behind you: a yes or no", T.panel() ~= nil and T.panel().kind == "call", T.notices()) T.answer("yes") T.wait(60) w.at = {x = w.at.x + 550, y = w.at.y, z = 0} T.wait(400) T.ok("lost it", j.tip == 60 and T.told("That was good driving"), T.notices())
  T.ok("whoever sits in your car is not given up after a quarter of an hour", (function() j.since = vh.ticks() - 950000 T.wait(300) return job() == j end)(), T.notices())
  T.mark() go(j.to) local _, v = T.sent("job_over") T.ok("home: $430 and $60 for the drive", vh.cash() == 590 and v and v.stars == 5, "$" .. vh.cash())
  start(8) luck(20) T.need("small").start("escort") if job() then T.mark() job().since = vh.ticks() - 950000 T.wait(400) local n, o = T.sent("job_over") T.ok("whoever waits for you does not wait for ever", job() == nil and n == 1 and o.why == "never came", n .. " " .. T.notices()) end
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

-- ---------------------------------------------------------------- a steady job (steady.lua), the courses (courses.lua), the job centre (centre.lua)
local function R() return T.need("R") end
local function steady() return T.need("steady") end
local function employed(day)                      -- a new start with everybody hiring; you stand where you are, the work of a course takes a hundredth of its time
  start() w.day = day or 1 w.asked = {}
  T.keep(R()) R().pace = 0.01 T.need("cfg").scene, T.need("cfg").strict = false, 1
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body or 1.0 end)
  T.set("tone", "relaxed", "=steady") T.set("register", nil, "=steady") T.set("registerAt", -1e9, "=steady") T.set("city", nil, "=steady")
  T.set("prompt", nil, "=centre") T.set("at", nil, "=centre")
  T.later(function() R().stop("test") vh.store.delete("work.who_C4") end)
  T.mark()
end
local function firms() for id, title in pairs({postal = "Postal worker", server = "Process server", guard = "Security guard", refuse = "Refuse collector", lorry = "Lorry driver"}) do T.emit("job_offer", {from = "city-careers", id = id, title = title, pay = 1333, minutes = 20}) end T.emit("job_offer", {from = "taxi", id = "x", title = "Drive", pay = 200}) T.emit("job_offer", {from = "courier", id = "x", title = "Parcel", pay = 200}) T.wait(60) end
local function S_day() return T.need("S").day() end
local WANT                                       -- text of an answer -> chosen when it is there; else the good one
local function answer(p)
  for _, o in ipairs(p.options) do for text in pairs(WANT or {}) do if o.text:find(text, 1, true) then return o.id end end end
  for _, id in ipairs({"right", "sign", "yes", "no", "2", "true"}) do for _, o in ipairs(p.options) do if o.id == id then return id end end end
  return p.options[1].id
end
local function play(until_)
  for _ = 1, 1500 do
    local c = R().now()
    if not c then return true end
    if until_ and until_(c) then return true end
    if c.goal then w.at = {x = c.goal.x, y = c.goal.y, z = c.goal.z} end
    local p = T.panel()
    if p and p.kind == "prompt" then T.answer("use") elseif p and #p.options == 0 then T.answer(nil, "read") elseif p then w.asked[#w.asked + 1] = p.text T.answer(answer(p)) end
    T.wait(60)
  end
  return false
end
local function apply(id, want) firms() WANT = want steady().apply(id) play() WANT = nil return my().steady end
local function look() steady().tick() T.need("centre").tick() T.wait(120) end      -- the look every two seconds, now
local function shift(id, good, pay) T.emit("job_on", {from = "city-careers", id = id, on = true}) T.wait(60) T.emit("job_on", {from = "city-careers", id = id, on = false}) T.emit("job_over", {from = "city-careers", id = id, title = "A shift", pay = pay or 1300, good = good ~= false, stars = good == false and 1 or 5, minutes = 20}) T.wait(60) end
local function reload() T.need("save")() T.set("who", nil) T.need("load_")() end

T.case("an application: three questions, a contract", function()
  employed() T.emit("job_ask", {}) T.wait(60) local n, v = T.sent("job") T.ok("no job, and it says so", n >= 1 and v.has == false and v.who == "you", tostring(v and v.has))
  T.mark() local j = apply("postal") T.ok("hired after three questions", j ~= nil and j.id == "postal" and j.trial == 2 and #w.asked == 4, #w.asked .. " questions")
  n, v = T.sent("job_change") T.ok("told: hired", n == 1 and v.what == "hired" and v.id == "postal", tostring(v and v.what)) n, v = T.sent("job") T.ok("the whole of it", v.has and v.firm == "Go Postal" and v.boss == "Marlene Pike" and v.trial == true and v.next.day == j.day and v.next.minute == 480 and v.missed == 0 and v.guard == false, "")
  T.mark() T.emit("docs_ask", {}) T.wait(80) local _, d = T.sent("docs") local paper for _, x in ipairs(d.list) do if x.id == "contract" then paper = x end end T.ok("the contract is in Documents", paper ~= nil and paper.sub == "Postal worker, Go Postal", "")
  T.mark() T.emit("contacts_ask", {}) T.wait(60) _, d = T.sent("contacts") T.ok("the boss is in your contacts", #d.list == 2 and d.list[2].name == "Marlene Pike", "") T.ok("a second job: no", steady().against(steady().BY.refuse) == "Hand in your notice first", "")
  T.ok("in the menu", T.says("You are employed as") == "Postal worker, Go Postal" and T.says("Your boss") == "Marlene Pike, exact", T.says("You are employed as"))
  employed() j = apply("server", {["I would rather not"] = true, ["not my fault"] = true, ["nobody sees it"] = true, ["I need the money"] = true}) T.ok("bad answers: no, with the reason", j == nil and T.told("Not this time: you did not want to say"), T.notices()) T.ok("not twice a day", steady().against(steady().BY.server) == "They said no today. Ask again tomorrow", tostring(steady().against(steady().BY.server)))
  w.day = 2 firms() T.ok("but tomorrow", steady().against(steady().BY.server) == nil, tostring(steady().against(steady().BY.server)))
  T.mark() firms() steady().apply("server") play(function() return T.panel() ~= nil end) w.story = true T.wait(900) w.story = false T.ok("a mission in the interview: nobody minds", R().now() == nil and my().steady == nil and my().refused.server == S_day() - 1 and T.told("Nobody holds it against you"), T.notices())
  T.emit("vouch", {id = "work:apply", list = {}}) T.set("others", {}, "=stage")
end)

T.case("thirty days: hired, trial, a raise, missed, warned, sacked", function()
  employed(1) my().name = 60 T.need("cfg").strict = 3 apply("postal") local events, seen = {}, {}
  local function gather() local n, v = T.sent("job_change") if n > 0 then events[#events + 1] = v.what end T.mark() end
  gather()
  local shifts, missedAt = 0, nil
  for day = 2, 30 do
    w.day = day w.hour = 9 firms() look()
    local j = my().steady
    if not j then gather() break end
    if day == 12 then reload() j = my().steady T.ok("a load on day 12: the same job", j ~= nil and j.done == shifts and j.id == "postal", tostring(j and j.done)) end
    if day <= 18 then
      if S_day() == j.day then
        T.mark() shift("postal") shifts = shifts + 1 gather()
        j = my().steady
        if j.done - j.asked >= 5 and not seen.raise then seen.raise = true T.mark() WANT = {["always on time"] = true, ["Five percent"] = true} steady().raise() play() WANT = nil gather() end
      end
    else gather() end                             -- from here on you do not come any more
    if j and j.missed == 1 and not missedAt then missedAt = day end
    if day == 21 then reload() end
  end
  local text = table.concat(events, " ")
  T.ok("three shifts in a week", shifts >= 7 and shifts <= 9, shifts .. " shifts in 17 days")
  T.ok("in this order", text:find("hired.*trial_over.*raise.*sacked") ~= nil, text)
  T.ok("the job is gone, the reference is bad", my().steady == nil and my().refs[1].good == false and my().refs[1].how == "sacked" and my().refs[1].done == shifts, my().refs[1] and my().refs[1].text or "-")
  T.ok("they do not take you back at once", (steady().against(steady().BY.postal) or ""):find("They let you go") ~= nil, tostring(steady().against(steady().BY.postal))) T.ok("and the next one does", apply("refuse") ~= nil, T.notices())
end)

T.case("one shift missed after the other", function()
  employed(1) apply("postal") my().steady.trial = nil
  w.day = 5 T.mark() look() local n, v = T.sent("job_change") T.ok("the first: a word", n == 1 and v.what == "missed" and my().steady.missed == 1 and T.told("Your shift began without you"), T.notices()) T.ok("a new shift stands", my().steady.day == S_day() + 2, "")
  T.ok("your name suffers", my().name == 48, tostring(my().name))
  w.day = 10 T.mark() look() n, v = T.sent("job_change") T.ok("the second: a warning", v.what == "warned" and my().steady.warned == 1 and T.told("formal warning"), T.notices())
  w.day = 15 T.mark() look() n, v = T.sent("job_reference") T.ok("the third: the end", my().steady == nil and n == 1 and v.firm == "Go Postal" and v.good == false and T.told("You have lost your job"), T.notices())
  employed(1) apply("yard") w.day = 5 look() T.ok("in the trial", my().steady ~= nil, "") w.day = 10 look() T.ok("the second one is the end", my().steady == nil, "")
  employed(1) apply("postal") my().steady.missed, my().steady.warned, my().steady.trial = 1, 1, nil for i = 1, 5 do w.day = 1 + i * 3 my().steady.day = S_day() shift("postal") end T.ok("five in a row: forgotten", my().steady.missed == 0 and my().steady.warned == 0, "")
end)

T.case("a mission, a holiday, a cell", function()
  employed(1) apply("refuse") w.day = my().steady.day - (S_day() - 1) w.story = true look() w.story = false T.ok("a mission on that day is remembered", my().steady.excused == true, "") w.day = w.day + 3 T.mark() look() T.ok("the shift is moved, nobody minds", my().steady.missed == 0 and T.sent("job_change") == 0 and T.told("moved your shift") and my().steady.day > S_day(), T.notices())
  T.emit("job_on", {from = "city-careers", id = "refuse", on = true}) T.wait(60) T.need("small").start("sweep") T.ok("no small job beside a shift", job() == nil, "") w.story = nil my().steady.excused = true shift("refuse", false) T.ok("half a shift because of a mission is none missed", my().steady.missed == 0, "")
  T.need("cfg").strict = 3 w.hour = 6 w.day = 12 my().steady.day, my().steady.excused, my().steady.on = S_day(), nil, nil T.emit("city_day", {day = S_day(), closed = true, holiday = "x"}) T.wait(60) w.hour = 20 T.mark() look() T.ok("a holiday of the city", my().steady.missed == 0 and T.told("a holiday"), T.notices())
  w.day = 20 w.hour = 7 my().steady.day, my().steady.on = S_day(), nil T.emit("custody", {on = true, place = "x"}) T.wait(80) T.emit("custody", {on = false}) w.hour = 20 T.mark() look() local s = my().steady T.ok("a cell: once they are patient", T.sent("job_change") == 0 and s.missed == 0 and s.jailed == S_day() and s.day > S_day() and T.told("That can happen to a person once") and T.sent("mail") == 1, T.notices())
  reload() s = my().steady s.day = S_day() w.hour = 7 T.emit("custody", {on = true, place = "x"}) T.wait(80) T.emit("custody", {on = false}) w.hour = 20 T.mark() look() local _, v = T.sent("job_change") T.ok("the second time it is a shift missed, with words of its own", v and v.why == "you were locked up" and T.told("Locked up again") and my().steady.talk == nil, v and v.why or "nothing")
end)

-- The boss hears of the hospital, a cold, a cell; T.need("S").mayCall is let through, so the call comes at the next look
local function calls() local S = T.need("S") T.keep(S) S.mayCall = function() return not w.quiet end T.need("cfg").calls = true end
local function state(s, who) T.emit("hospital_state", {id = "h1", state = s, who = who or "player"}) T.wait(60) end
T.case("in hospital during the shift", function()
  employed(1) apply("refuse") calls() local j = my().steady w.day = 2 j.day = S_day()
  state("arrived", "person") T.ok("somebody else in hospital is nothing to them", not j.bed, "") state("coming") state("treated") T.ok("looked after in the street: no reason", not j.bed, "")
  state("driving") look() T.ok("on the way there: nothing yet, nobody rings a bed", j.bed == true and j.day == S_day() and T.panel() == nil, "") state("arrived") state("over") T.mark() look() look()
  T.ok("out again: moved, one call, nothing missed", j.day == S_day() + 2 and j.missed == 0 and T.panel() ~= nil and T.panel().kind == "call" and T.panel().text:find("Get well first", 1, true) ~= nil and T.sent("mail") == 0, T.panel() and T.panel().text or T.notices())
  T.answer("yes") look() T.ok("once", T.panel() == nil and j.day == S_day() + 2, "") 
  T.emit("job_on", {from = "city-careers", id = "refuse", on = true}) T.wait(60) T.ok("you come after all: that is the shift", j.on == true and j.day == S_day(), tostring(j.day - S_day())) shift("refuse") T.ok("and it counts", my().steady.done == 1, "")
  w.day = 6 j.day = S_day() state("waking") state("over") look() look() T.answer("no") T.wait(60) T.ok("sooner: tomorrow", j.day == S_day() + 1 and T.told("tomorrow, then"), tostring(j.day - S_day()))
  w.day = 10 j.day = S_day() state("arrived") state("over") w.quiet = true look() T.ok("no time for a call", T.panel() == nil and j.heard == S_day(), "") T.mark() w.day = 12 look() T.ok("then a letter", j.heard == nil and T.sent("mail") == 1 and T.panel() == nil, T.notices()) w.quiet = nil
  w.day = 14 j.day = S_day() T.emit("job_on", {from = "city-careers", id = "refuse", on = true}) T.wait(60) state("arrived") state("over") look() T.ok("a shift that has begun waits for you, City careers asks", j.day == S_day() and j.on == true and T.panel() == nil, "") shift("refuse", false) T.ok("not gone on with: not missed", my().steady.missed == 0, "")
  w.day = 20 j.day, j.on, j.bed, j.missed = S_day(), nil, nil, 0 T.need("cfg").notice = false state("arrived") state("over") T.ok("switched off: it is not their business", not j.bed, "")
end)

T.case("a storm on the day of the shift", function()
  employed(1) apply("refuse") calls() T.later(function() T.set("storm", false, "=steady") end) local j = my().steady w.day = 2 j.day = S_day()
  local function weather(s) T.emit("storm_state", {state = s, name = "storm", level = 1}) T.wait(60) end
  weather("warning") look() T.ok("a warning is no reason", j.day == S_day() and T.panel() == nil, "") weather("on") look() T.ok("the storm: the boss rings, tomorrow", j.day == S_day() + 1 and T.panel() ~= nil and T.panel().text:find("Stay at home", 1, true) ~= nil and T.panel().text:find("tomorrow", 1, true) ~= nil, T.panel() and T.panel().text or "")
  T.answer("yes") look() T.ok("once, and nothing was missed", T.panel() == nil and j.missed == 0 and j.day == S_day() + 1, "") w.day = 3 w.quiet = true T.mark() look() T.ok("still there the next day: moved again, a note is enough", j.day == S_day() + 1 and T.panel() == nil and T.told("Stay at home"), T.notices()) w.quiet = nil
  w.day = 4 look() local name = my().name T.answer("no") T.wait(60) T.ok("you come all the same", j.day == S_day() and my().name == name + 1 and T.told("Drive slowly"), T.notices()) look() T.ok("they do not ask again", T.panel() == nil and j.day == S_day(), "") reload() j = my().steady T.ok("nor after a load", j.stay == S_day(), tostring(j.stay))
  shift("refuse") T.ok("and it counts", j.done == 1, tostring(j.done)) w.day = 8 j.day = S_day() j.on = true look() T.ok("a shift that has begun goes on", j.day == S_day() and T.panel() == nil, "") j.on = nil weather("over") look() T.ok("over: as always", j.day == S_day() and T.panel() == nil, "")
  weather("on") weather("calm") T.mark() look() T.ok("the end was missed and Storm season says calm: no storm, nobody rings", T.get("storm", "=steady") == false and j.day == S_day() and T.panel() == nil and T.notices() == "", T.notices())
  weather("on") T.need("cfg").storm = false look() T.ok("switched off", j.day == S_day() and T.panel() == nil, "") T.need("cfg").storm = true j.id = "guard" look() T.ok("a guard is needed now", j.day == S_day() and T.panel() == nil, "") j.id = "refuse"
end)

T.case("a sick note of the hospital", function()
  employed(1) apply("postal") calls() local j = my().steady j.trial, j.done, j.pay, j.sick = nil, 8, 1000, {S_day(), S_day()} w.day = 2 j.day = S_day()
  T.emit("sick_note", {from = "hospital", day = S_day() - 4, till = S_day() - 1}) T.wait(60) T.ok("one that has run out is worth nothing", steady().why("sick") ~= nil)
  T.emit("sick_note", {from = "hospital", day = S_day(), till = S_day() + 1, place = "St. Vitus"}) T.wait(60) T.ok("a valid one: no sick day needed", steady().why("sick") == nil)
  T.purse(0, 0) T.mark() steady().sick() T.wait(60) T.ok("paid, none gone, and the boss has it", T.purse() == 600 and #j.sick == 2 and T.told("the note is here") and j.day > S_day(), T.notices())
  T.emit("sick_note", {day = 0, till = 0}) T.wait(40)
end)

T.case("a cold, and coming drunk", function()
  employed(1) apply("postal") calls() local j = my().steady j.trial, j.done, j.pay, j.sick = nil, 8, 1000, {S_day(), S_day()} w.day = 2 j.day = S_day()
  T.ok("both sick days are used", steady().why("sick") ~= nil, "") T.emit("body", {on = true, cold = 12, drunk = 0, look = 100, blood = 0}) T.wait(60) T.ok("but a real cold is a cold", steady().why("sick") == nil and steady().ill(), tostring(steady().why("sick")))
  T.purse(0, 0) T.mark() steady().sick() T.wait(60) T.ok("paid, no sick day gone, and they hear it", T.purse() == 600 and #j.sick == 2 and T.told("I can hear it") and j.day > S_day(), T.notices())
  luck(1) T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 90, good = true, stars = 5}) T.wait(60) T.ok("nobody calls it pretended", j.pretend == nil, tostring(j.pretend))
  j.day, j.sick = S_day(), {} T.emit("body", {on = true, cold = 12}) T.wait(60) look() T.ok("ill on the day of the shift: remembered", j.ill == true, "") w.day = 4 T.emit("body", {on = true, cold = 0}) T.wait(60) look() T.ok("missed, and they ask", j.missed == 1 and T.panel() ~= nil or T.panel() == nil and j.talk ~= nil, "") look()
  T.ok("were you ill", T.panel() and T.panel().text:find("Were you ill", 1, true) ~= nil, T.panel() and T.panel().text or "nothing") T.answer("no") T.wait(60) T.ok("you were: no sick day gone", j.missed == 0 and #j.sick == 0 and T.told("A cold is a cold"), T.notices())
  j.day = S_day() T.mark() T.emit("job_on", {from = "city-careers", id = "postal", on = true}) T.wait(60) T.emit("job_on", {from = "city-careers", id = "postal", on = false}) T.emit("job_over", {from = "city-careers", id = "postal", title = "A shift", pay = 0, good = false, why = "drunk"}) T.wait(60) local _, v = T.sent("job_change") T.ok("drunk at work: a shift missed", j.missed == 1 and v and v.why == "you came drunk" and my().why[2].text == "A shift: sent home, drunk", my().why[2].text)
  local name = my().name T.mark() T.emit("job_trouble", {from = "city-careers", id = "postal", what = "filthy at work", grade = 0}) T.wait(60) T.ok("grade 0 is only a remark", my().name == name - 1 and j.warned == 0 and T.sent("job_change") == 0, tostring(my().name))
end)

T.case("how you come to a small job", function()
  local function come(b, good) begin("sweep", good) T.emit("body", b) T.wait(60) go(job().at) T.wait(700) end
  come({drunk = 60, blood = 0, look = 100}) T.ok("drunk: sent home, on the phone when nobody stands there", job() == nil and T.panel() and T.panel().kind == "call" and T.panel().text:find("I can smell it", 1, true) ~= nil and my().miss ~= nil and my().miss.id == "sweep", T.notices()) T.answer("yes")
  local n, v = T.sent("job_over") T.ok("told to everybody, with the reason", n == 1 and v.good == false and v.why == "drunk" and my().name == 42 and my().why[1].text == "Sweep a yard: sent home, drunk", my().why[1].text)
  come({drunk = 20, blood = 55, look = 50}) local j = job() T.ok("bloody: a remark, a tenth less, and you may work", j ~= nil and j.began and j.tip == -22 and my().name == 49 and T.told("Is that blood"), T.notices()) for i = 1, 5 do key(j.from[i]) end T.ok("paid less", vh.cash() == 298, "$" .. vh.cash())
  my().steady = {id = "yard", since = 1, done = 4, row = 0, missed = 0, warned = 0, raise = 0, asked = 0, pay = 0, used = 0, sick = {}, day = S_day(), minute = 540, count = 0} steady().sloppy("filthy at work") T.ok("the firm remembers it", my().steady.foul == S_day() and my().steady.warned == 0, "") steady().sloppy("filthy at work") T.ok("the second time: a warning", my().steady.warned == 1 and T.told("I do not write a second one"), T.notices()) my().steady = nil
  come({drunk = 60}) T.emit("body", {drunk = 0}) T.wait(60) T.need("cfg").notice = false begin("sweep") T.need("cfg").notice = false T.emit("body", {drunk = 90, blood = 90, look = 0}) T.wait(60) go(job().at) T.wait(400) T.ok("switched off: nobody says a word", job() ~= nil and job().began ~= nil and not job().tip, "") T.need("cfg").notice = true T.emit("body", {drunk = 0, blood = 0, look = 100}) T.wait(60) T.need("small").stop("test")
end)

T.case("serious and strict: the clock counts", function()
  employed(1) T.emit("tone", {value = "serious"}) T.wait(60) apply("postal") local j = my().steady T.ok("serious: a longer trial", j.trial == 3, tostring(j.trial))
  local a, b = steady().window(j) T.ok("from two hours before to four after", b - a == 360, b - a) w.day = 2 w.hour = 14 T.mark() T.emit("job_over", {from = "city-careers", id = "postal", title = "x", pay = 1300, good = true, stars = 5}) T.wait(60) T.ok("too late: it does not count", j.done == 0, "") look() T.ok("and is missed", my().steady.missed == 1, "")
  w.day = 4 w.hour = 7 look() T.ok("an hour before you hear of it", T.told("Your shift is today at 8:00"), T.notices()) shift("postal") T.ok("on time", my().steady.done == 1, "")
  T.need("cfg").strict = 4 a, b = steady().window(my().steady) T.ok("your own setting goes first: strict", b - a == 120, b - a)
  employed(1) T.need("cfg").strict = 4 firms() my().name = 80 my().courses = {{id = "guard", name = "x", day = 1}} steady().apply("guard") play(function(c) return c.goal ~= nil end) T.ok("strict: they want to see you", R().now() ~= nil and R().now().goal ~= nil, "") play() T.ok("and five points", my().steady ~= nil and my().steady.trial == 4 and T.sent("may_ask") == 0, T.notices())
end)

T.case("what you kept quiet about", function()
  local function past(grade) T.emit("register", {entries = {{id = "r1", what = "robbery", level = "conviction", grade = grade, day = 1}, {id = "n", what = "noise", level = "note", grade = 1}}}) T.wait(60) end
  employed(1) past(2) apply("postal", {["Yes. Robbery"] = true}) T.ok("said: they can live with it", my().steady ~= nil and my().steady.secret == nil, T.notices())
  employed(1) past(2) luck(10) apply("postal", {["Nothing. My register"] = true}) local s = my().steady and my().steady.secret T.ok("kept quiet: written down", s ~= nil and s.what == "robbery" and s.at ~= nil, s and s.at or "nothing")
  reload() T.ok("a load does not change it", my().steady.secret ~= nil and my().steady.secret.at == s.at, "") my().steady.trial = nil for i = 1, s.at do w.day = 1 + i my().steady.day = S_day() past(2) T.mark() shift("postal") end T.ok("it comes out: a warning", my().steady ~= nil and my().steady.warned == 1 and my().steady.secret == nil and T.told("formal warning"), T.notices())
  employed(1) past(2) luck(10) apply("postal", {["Nothing. My register"] = true}) my().steady.trial = nil T.emit("register", {entries = {}}) T.wait(60) s = my().steady.secret for i = 1, s.at do w.day = 1 + i my().steady.day = S_day() shift("postal") end T.ok("out of the register by then: nobody hears of it", my().steady.warned == 0, "")
  past(3) T.emit("register_changed", {id = "r1", what = "robbery", to = "conviction"}) T.wait(60) T.ok("a crime while you are employed: out", my().steady == nil, "")
end)

T.case("ill, a day off, a notice", function()
  employed(1) apply("postal") my().steady.trial, my().steady.done, my().steady.pay = nil, 8, 1000 w.day = my().steady.day - S_day() + 1 T.purse(0, 0) T.mark()
  T.press("Call in sick") T.wait(80) T.ok("sick pay, and a new shift", T.purse() == 600 and my().steady.day == S_day() + 3 or my().steady.day == S_day() + 2, "$" .. T.purse()) luck(10) T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 90, good = true, stars = 5}) T.wait(60) T.ok("ill, but driving a cab", (my().steady.pretend or 0) > 0, "")
  w.day = w.day + 1 T.mark() look() T.ok("somebody saw you", my().steady.warned == 1 and T.sent("job_change") == 1, T.notices())
  T.purse(0, 0) T.press("Take a day off") T.wait(80) T.ok("a day off is paid, too", T.purse() == 600 and steady().offLeft() == 1, "$" .. T.purse() .. ", " .. steady().offLeft() .. " left")
  T.ok("no talk about pay twice", (steady().why("raise") or "") == "" , tostring(steady().why("raise"))) my().steady.asked = 6 T.ok("it takes five more shifts", steady().why("raise") == "After 3 more shifts", tostring(steady().why("raise")))
  T.mark() T.press("Hand in your notice") T.wait(80) local n, v = T.sent("job_reference") T.ok("a reference at the end", n == 1 and my().steady == nil and v.text ~= "", v and v.text or "") T.ok("after a warning not the best one", v.good == false, "")
  T.emit("contact_call", {from = "work", id = "boss", act = "quit"}) T.wait(60) T.ok("nobody to leave", T.told("You have no steady job"), T.notices())
end)

T.case("taxi, courier and small jobs are work, too", function()
  employed(1) apply("taxi") local j = my().steady T.ok("a firm for each", j ~= nil and j.id == "taxi", T.notices()) w.day = 2 for i = 1, 3 do T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 200, good = true, stars = 5, minutes = 4}) T.wait(60) if i == 2 then T.ok("two fares are not a shift yet", my().steady.count == 2 and my().steady.done == 0, "") T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", good = false, stars = 1}) T.wait(60) end end T.ok("three are", my().steady.done == 1 and my().steady.missed == 0, tostring(my().steady.done)) T.ok("and they are in your record", my().jobs.taxi.good == 3 and #my().worked == 1, "")
  employed(1) apply("courier") w.day = 2 for _ = 1, 3 do T.emit("job_over", {from = "courier", id = "parcel", title = "Parcel", pay = 200, good = true, stars = 4}) T.wait(60) end T.ok("three parcels", my().steady.done == 1 and my().jobs.courier.good == 3, "")
  employed(1) apply("yard") w.day = 2 for _ = 1, 2 do T.emit("job_over", {from = "work", id = "sweep", title = "Sweep", pay = 220, good = true, stars = 5}) T.wait(60) end T.ok("two small jobs for Walt Brunner", my().steady.done == 1, "")
  employed(1) apply("guard") T.set("toldAt", -1e9) T.mark() T.wait(1200) local _, v = T.sent("work") T.ok("employed as a guard: the contract counts for the gun permit", v.contracts.guard == true, "") T.emit("job_trouble", {from = "city-careers", id = "guard", what = "looked away for money", grade = 1}) T.wait(60) T.ok("what a career reports is a warning", my().steady.warned == 1, "")
end)

T.case("two characters, two jobs", function()
  employed(1) T.fakeVh("model_key", function(e) if e == w.ped then return w.key or 0xC3 end return 0x11 end) apply("postal") local first = my().steady.day
  w.key = 0xC4 T.emit("player_spawned", {}) T.wait(100) T.ok("the other one has none", T.need("who") == "C4" and my().steady == nil, tostring(T.need("who"))) apply("refuse") T.ok("and gets her own", my().steady.id == "refuse", "")
  w.day = 6 look() T.ok("she misses hers", my().steady.missed == 1, "") w.key = 0xC3 T.emit("player_spawned", {}) T.wait(100) T.ok("his is as he left it", my().steady.id == "postal" and my().steady.missed == 0, "")
  look() T.ok("his shift fell into her days: moved, and nobody missed him", my().steady.missed == 0 and my().steady.day > first and my().steady.day > S_day() and my().name == 52, my().steady.missed .. " missed, name " .. my().name)
  reload() T.ok("and that is kept", my().steady.day > S_day() and vh.store.get("work.played", "") == "C3", tostring(vh.store.get("work.played", "")))
  T.mark() T.emit("date_ask", {}) T.wait(60) local n, d = T.sent("date_add") T.ok("the Planner asks: the shift is said again", n == 1 and d.id == "shift" and d.day == my().steady.day, tostring(n))
  T.mark() w.key = 0xC5 T.emit("player_spawned", {}) T.wait(100) T.ok("somebody without a job is played: no shift in the calendar", my().steady == nil and T.sent("date_drop") >= 1, tostring(T.sent("date_drop"))) vh.store.delete("work.who_C5")
  w.key = 0xC3 T.emit("player_spawned", {}) T.wait(100)
end)

T.case("another one is played in the middle of a shift: it is no missed one", function()
  employed(1) T.fakeVh("model_key", function(e) if e == w.ped then return w.key or 0xC3 end return 0x11 end) apply("postal") local first = my().steady.day
  w.day = w.day + first - S_day() w.hour = 9 T.emit("job_on", {from = "city-careers", id = "postal", on = true}) T.wait(60) T.ok("begun", my().steady.on == true, tostring(my().steady.on))
  w.key = 0xC4 T.emit("player_spawned", {}) T.wait(100) w.day = w.day + 4 look()
  w.key = 0xC3 T.emit("player_spawned", {}) T.wait(100) T.emit("job_over", {from = "city-careers", id = "postal", title = "A shift", pay = 300, good = false, stars = 2}) T.wait(60)
  T.ok("the half shift is settled: no missed one", my().steady.missed == 0, my().steady.missed)
  look() T.ok("moved, and nobody holds it against you", my().steady.missed == 0 and my().steady.day > S_day() and not my().steady.on, my().steady.missed .. " missed")
end)
T.case("one job at a time, in the words of the job mods", function()
  employed(1) local small = T.need("small")
  T.emit("job_on", {from = "taxi", id = "fare", on = true}) T.emit("job_on", {from = "courier", id = "parcel", on = true}) T.wait(60)
  T.mark() small.start("sweep") T.ok("a fare runs: no small job, and the sentence all job mods use", job() == nil and T.told("First finish the job you are doing"), T.notices())
  T.mark() T.press("First aid") T.wait(60) T.ok("and no course", R().now() == nil and T.told("First finish the job you are doing"), T.notices())
  T.emit("job_on", {from = "courier", id = "parcel", on = false}) T.wait(60) small.start("sweep") T.ok("one of two jobs is over: still no", job() == nil, "")
  T.emit("job_on", {from = "taxi", id = "fare", on = false}) T.wait(60) T.mark() small.start("sweep") local n, v = T.sent("job_on") T.ok("both are over: it begins, and the others hear of it", job() ~= nil and n == 1 and v.from == "work" and v.on == true, n)
  T.set("saidAt", vh.ticks() - 1200000) T.mark() T.wait(1100) n, v = T.sent("job_on") T.ok("still at it after 20 minutes: said again", n == 1 and v.on == true and v.id == "sweep", n)
  small.stop("test") T.purse(5000, 0) T.press("First aid") T.till(2500, function() return T.get("roundOn") == true end) T.mark() R().stop("switched off") T.need("stopped")() T.wait(60) n, v = T.sent("job_on")
  T.ok("switched off in a course: the appointment is taken back", n == 1 and v.id == "appointment" and v.on == false, n)
  -- a steady job at the taxi firm, strict: the fare that begins in time is the shift, whatever the mod calls it
  employed(1) T.need("cfg").strict = 4 apply("taxi") local j = my().steady w.day = j.day - S_day() + 1 w.hour = 14 T.emit("job_on", {from = "taxi", id = "fare", on = true}) T.wait(60)
  T.ok("a fare in time begins the shift", j.on == true, tostring(j.on)) w.hour = 16 for _ = 1, 3 do T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 200, good = true, stars = 5}) T.wait(60) end
  T.ok("and the fares that end after the hour count", my().steady.done == 1 and my().steady.missed == 0, my().steady.done .. " done") T.emit("job_on", {from = "taxi", id = "fare", on = false}) T.wait(60)
  -- called off, nobody's fault
  employed(1) apply("refuse") j = my().steady w.day = j.day - S_day() + 1 w.hour = 7 local name, day = my().name, j.day T.emit("job_on", {from = "city-careers", id = "refuse", on = true}) T.wait(60)
  T.mark() T.emit("job_on", {from = "city-careers", id = "refuse", on = false}) T.emit("job_over", {from = "city-careers", id = "refuse", title = "A shift", pay = 0, good = false, why = "cut short"}) T.wait(60)
  T.ok("a job that was cut short costs nothing, and the shift is moved", my().name == name and my().steady.missed == 0 and my().steady.day > day and my().why[1].by == 0 and my().jobs["city-careers"] == nil, my().why[1].text)
end)

T.case("the fee of a course is never lost", function()
  local courses = T.need("courses") local function begun() T.press("First aid") play(function(c) return c.begun end) end
  employed(1) T.purse(5000, 0) begun() T.ok("written down when it is taken", my().paid ~= nil and my().paid.sum == 120 and vh.store.get("work.who_C3", {}).paid ~= nil, "")
  w.arrest = true T.wait(1200) w.arrest = nil T.ok("the game arrests you: the fee comes back", R().now() == nil and T.purse() == 5000 and my().paid == nil, "$" .. T.purse())
  begun() R().stop("switched off") T.ok("switched off in the middle: still written down", T.purse() == 4880 and vh.store.get("work.who_C3", {}).paid ~= nil, "$" .. T.purse())
  T.set("who", nil) T.need("load_")() T.set("toldAt", -1e9) T.wait(1200) T.ok("the next start pays it back", T.purse() == 5000 and T.told("yours again"), T.notices()) T.set("who", nil) T.need("load_")() T.set("toldAt", -1e9) T.wait(1200) T.ok("once", T.purse() == 5000, "$" .. T.purse())
  T.fakeVh("save_state", function() return {on = true, matched = true} end) begun() T.emit("player_spawned", {}) T.wait(100) T.set("toldAt", -1e9) T.wait(1200)
  T.ok("a load where the stores follow the saves: this save has the fee paid, so it comes back", T.purse() == 5000 and my().paid == nil, "$" .. T.purse())
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "busy" end) begun() w.story = true T.wait(900) w.story = false
  T.ok("no room anywhere: it is owed, not gone", my().back == 120 and my().paid == nil, tostring(my().back))
  my().owed = 0 T.fakeVh("cash_add", function(sum) return vh.cash_add(sum) end) T.mark() local ok = T.need("wage")(6200, "a test") local _, i = T.sent("income")
  T.ok("a wage above one booking: the rest is kept", ok and my().owed == 1200 and i.sum == 5000, tostring(my().owed)) my().owed = 0
end)

T.case("the courses, played", function()
  employed(1) T.purse(5000, 0)
  for _, c in ipairs(T.need("courses").LIST) do
    T.mark() w.asked = {} T.press(c.name) T.wait(100) local begun = R().now() ~= nil play()
    local n, v = T.sent("course_done") T.ok(c.name, begun and n == 1 and v.id == c.id and T.need("courses").has(c.id) ~= nil and T.sent("expense") == 1, #w.asked .. " questions and talks")
  end
  T.mark() T.emit("course_ask", {}) T.wait(60) local n, v = T.sent("courses") T.ok("asked for, all five", n >= 1 and #v.list == 5 and v.list[1].id == "forklift" and v.who == "you", n) T.mark() T.press("First aid") T.wait(60) T.ok("not twice", R().now() == nil and T.told("You have the certificate"), T.notices())
  T.emit("course_done", {from = "city-careers", id = "school-1", name = "Evening school: Book-keeping"}) T.emit("course_done", {from = "licence", points = 4}) T.wait(60) T.ok("what others teach is kept, a driving course is not", #my().courses == 6, #my().courses) reload() T.ok("and saved", #my().courses == 6, "")
  employed(1) T.purse(5000, 0) WANT = {["Yes, slowly"] = true, ["As high as it goes"] = true, ["Drive faster"] = true, ["Quickly"] = true} T.press("Forklift certificate") play() WANT = nil T.ok("not passed", not T.need("courses").has("forklift") and T.told("Not passed"), T.notices()) T.ok("the second try costs half", T.need("courses").price(T.need("courses").BY.forklift) == 90, "")
  local purse = T.purse() T.press("First aid") play(function(c) return c.begun end) T.ok("the fee is taken when it begins", T.purse() == purse - 120, "") w.story = true T.wait(900) w.story = false T.ok("a mission: the fee comes back", R().now() == nil and T.purse() == purse, T.notices())
  w.hour = 22 T.mark() T.press("First aid") T.wait(60) T.ok("not at night", T.told("from seven to eight in the evening"), T.notices())
end)

T.case("the other character, or a load, in the middle of a course", function()
  local courses = T.need("courses")
  employed(1) T.purse(5000, 0) T.fakeVh("model_key", function(e) if e == w.ped then return w.key or 0xC3 end return 0x11 end)
  -- the clock of the mod sees the other one before "player_spawned" comes
  T.press("Forklift certificate") play(function(c) return c.begun end) local fee = 5000 - T.purse() w.key = 0xC4 T.purse(700, 0) T.mark() T.wait(1300)
  T.ok("the course was not theirs", R().now() == nil and T.need("who") == "C4", tostring(R().now() and R().now().title)) T.emit("player_spawned", {}) T.wait(200)
  T.ok("and the fee is not either", fee > 0 and T.purse() == 700 and not T.told("yours again"), "$" .. T.purse())
  play() T.ok("no certificate for somebody who was not there", #my().courses == 0, #my().courses)
  w.key = 0xC3 T.purse(1000, 0) T.emit("player_spawned", {}) T.wait(300) T.set("toldAt", -1e9) T.wait(1300) T.ok("whoever paid gets it back when they are played again", T.purse() == 1000 + fee and #my().courses == 0, "$" .. T.purse()) T.set("toldAt", -1e9) T.wait(1300) T.ok("once", T.purse() == 1000 + fee, "$" .. T.purse())
  -- "player_spawned" first
  T.press("First aid") play(function(c) return c.begun end) w.key = 0xC4 T.purse(700, 0) T.emit("player_spawned", {}) T.wait(200) T.ok("the other order: the same", R().now() == nil and T.purse() == 700, "$" .. T.purse())
  -- work of another mod that was taken from the board
  T.set("taken", {key = "taxi|x", from = "taxi", id = "x", title = "Drive", at = 0, pick = true}) w.key = 0xC3 T.wait(1300) T.ok("what the one took from the board is not taken for the other", T.need("taken") == nil, "")
  -- a load puts the wallet back by itself
  employed(1) T.purse(5000, 0) T.press("First aid") play(function(c) return c.begun end) T.purse(5000, 0) T.mark() T.emit("player_spawned", {}) T.wait(300) T.ok("a load: the save has the money already", R().now() == nil and T.purse() == 5000, "$" .. T.purse())
  -- no room in the wallet
  employed(1) T.purse(20000, 0) T.press("First aid") play(function(c) return c.begun end) T.fakeVh("cash_add", function() return false, "the wallet is full" end) w.story = true T.wait(900) w.story = false T.ok("a full wallet: into the account", vh.bank() == 120, tostring(vh.bank()))
end)

T.case("unemployment pay", function()
  employed(1) T.fakeVh("better", {running = function(id) return id == "economy" end}) T.press("Ask for unemployment pay") T.ok("first you have to have worked", my().dole == nil and T.told("After 4 working days, you have 0"), T.notices())
  my().worked = {S_day(), S_day() - 1, S_day() - 2, S_day() - 3} T.purse(0, 0) T.press("Ask for unemployment pay") T.ok("then you get it", my().dole ~= nil and my().dole.left == 6, T.notices()) T.press("Fetch today's money") T.wait(80) local _, v = T.sent("income") T.ok("the first day", T.purse() == 260 and v.kind == "gift", "$" .. T.purse()) T.press("Fetch today's money") T.wait(80) T.ok("once a day", T.purse() == 260, "")
  w.day = 2 T.mark() T.press("Fetch today's money") T.wait(80) T.ok("the next day you have to do something", T.purse() == 260 and T.told("First apply somewhere"), T.notices()) apply("server", {["I would rather not"] = true, ["not my fault"] = true, ["nobody sees it"] = true, ["I need the money"] = true}) T.press("Fetch today's money") T.wait(80) T.ok("an application, also one that failed", T.purse() == 520, "$" .. T.purse())
  T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 90, good = true, stars = 5}) T.wait(60) w.day = 3 T.need("centre").did("a visit") T.press("Fetch today's money") T.wait(80) T.ok("you worked: she asks", T.panel() ~= nil, "") T.answer("yes") T.wait(80) T.ok("said so: nothing for that day", T.purse() == 520 and my().dole.lie == nil and my().dole.left == 3, "")
  T.emit("job_over", {from = "taxi", id = "fare", title = "Taxi fare", pay = 90, good = true, stars = 5}) T.wait(60) w.day = 4 T.need("centre").did("a visit") luck(10) T.press("Fetch today's money") T.wait(80) T.answer("no") T.wait(80) T.ok("a lie: paid", T.purse() == 780, "") reload() w.day = 7 T.mark() look() local n, b = T.sent("bill") T.ok("two days later all of it is paid back", n == 1 and b.amount == 780 and T.sent("offence") == 1 and my().dole == nil and T.need("centre").noDole():find("Not for") ~= nil, T.notices())
  employed(1) my().worked = {S_day(), S_day() - 1, S_day() - 2, S_day() - 3} my().notice = S_day() T.press("Ask for unemployment pay") T.press("Fetch today's money") T.wait(60) T.ok("left by yourself: three days later", my().dole.from == S_day() + 3 and T.told("It begins in 3 days"), T.notices())
end)

T.case("the counter, and a fresh start", function()
  employed(1) firms() local home = w.at T.need("centre").PLACES[1].x, T.need("centre").PLACES[1].y = T.need("centre").PLACES[1].x, T.need("centre").PLACES[1].y
  local p = T.need("centre").PLACES[2] w.at = {x = p.x + 5, y = p.y, z = p.z} look() T.ok("a key in front of the counter", T.panel() ~= nil and T.panel().text == "Job centre", T.panel() and T.panel().text or "nothing") T.answer("use") T.wait(100)
  local id = T.screen() local page = T.screen("centre", "") T.ok("the counter opens, with Corinne Vale", id ~= nil and page ~= nil and page.person.name == "Corinne Vale" and #page >= 4, tostring(id)) for _, path in ipairs({"steady", "suits", "courses", "dole", "fpostal", "cguard"}) do local q = T.screen("centre", path) T.ok("its page " .. path, q ~= nil and #q >= 2, q and #q) end
  local q, words = T.screen("centre", "") T.ok("it begins with the free places, and four tabs", #q.groups == 4 and q.groups[1].on == true and q.groups[1].open == "suits" and q.groups[2].open == "steady" and words:find("What they see of you", 1, true), words) T.shot("job centre")
  q = T.screen("centre", "fpostal") T.ok("a place belongs to its tab, and you can apply there", q.groups[1].on == true and q[#q].text == "Apply here", q[#q].text)
  q = T.screen("centre", "steady") T.ok("your job has its own", q.groups[2].on == true and q.groups[1].on == false)
  T.screen_close("closed") w.at = home look()
  T.set("askedAt", -1e9) T.mark() T.emit("web_ask", {}) T.wait(80) local _, site = T.sent("web_site") T.ok("the same on the phone", find(site.items, "Firms that suit you") ~= nil and site.pages.suits ~= nil and #site.pages.suits >= 4, "")
  T.emit("custody", {on = true, place = "x"}) T.wait(60) T.set("since", vh.ticks() - 400000, "=centre") T.set("heard", vh.ticks() - 100000, "=centre") T.emit("custody", {on = true, place = "x"}) T.wait(60) T.emit("custody", {on = false}) T.wait(80)
  T.ok("a sentence that a load ended is not added to the next short one", not steady().fresh() and T.sent("mail") == 0, "")
  T.emit("custody", {on = true, place = "x"}) T.wait(60) T.set("since", vh.ticks() - 301000, "=centre") T.mark() T.emit("custody", {on = false}) T.wait(80) T.ok("the week after prison", steady().fresh() and T.sent("mail") == 1, "") T.ok("who asks no questions comes first", not steady().suits()[1].f.ask, steady().suits()[1].f.id) T.ok("one course is free", T.need("courses").price(T.need("courses").BY.guard) == 0, "")
  T.emit("register", {entries = {{id = "r1", what = "robbery", level = "conviction", grade = 3, day = 1}}}) T.wait(60) T.ok("the yard takes you without a word about it", apply("yard") ~= nil and not table.concat(w.asked, " "):find("Convictions"), "") w.day = 9 T.ok("after a week it is over", not steady().fresh(), "")
end)
T.case("switched off in the middle of a small job: nothing is paid, and whoever heard that it runs hears that it is over", function()
  local j = begin("crates") if not j then return T.ok("a job runs", false) end
  T.wait(100) local purse = T.purse() T.mark() T.need("stopped")() T.wait(100)
  local n, v = T.sent("job_on")
  T.ok("the job is gone, unpaid", job() == nil and T.purse() == purse and T.sent("income") == 0, T.purse())
  T.ok("the others hear that it is over", n >= 1 and v.on == false and v.from == "work", n)
end)
T.case("a small job ends from outside: a death or a load, an arrest, a cell - nothing is paid, and the others hear that it is over", function()
  for _, e in ipairs({{"player_spawned", {}, "down, or a save was loaded"}, {"custody", {on = true, place = "x"}, "taken to a cell"}, {"own_arrest", {}, "arrested"}}) do
    local j = begin("crates") if not j then return T.ok("a job runs", false) end
    T.wait(100) local purse = T.purse() T.mark() T.emit(e[1], e[2]) T.wait(200)
    local n, v = T.sent("job_on")
    T.ok(e[3] .. ": the job is gone, unpaid, and said to be over", job() == nil and T.purse() == purse and T.sent("income") == 0 and n >= 1 and v.on == false, tostring(job() ~= nil) .. ", " .. n)
    T.emit("custody", {on = false}) T.wait(60)
  end
  if begin("crates") then T.wait(100) T.mark() T.need("small").stop("you are down") T.wait(60) T.ok("you are down: you are told that nobody blames you", job() == nil and T.told("Nobody blames you"), T.notices()) end
end)
