-- Test of Big jobs (docs/mod-tests.md): planning, preparing, every way of striking once, every way it fails, and the scene gone afterwards.
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local STARS = "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local w
local function job() return T.need("job") end
local function stage()
  while T.panel() do T.answer() end
  w = {here = {x = 0, y = 0, z = 5}, hour = 23, day = 770001, room = 3, stars = 0, left = 0, struck = 0, guard = {}, now = 0}
  local S = T.need("S")
  local was = {}
  for k, f in pairs({day = function() return w.day end, hour = function() return w.hour end, free = function() return not w.busy end, area = function() return "Millport Forest" end, room = function() return w.room end, there = function(e) return e ~= nil and not w.wreck end,
    alive = function(e) return e ~= nil and not (e == me() and w.dead) end, car = function(p) return p == me() and w.car or nil end, pose = function() end, still = function() end, things = function(list) return w.empty and {} or {me(), at = list[1].at} end, strike = function(set) if set then w.struck = w.struck + 1 end end,
    person = function(o) local q = {ped = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 100, y = 200, z = 10}, 0), at = o.at, name = o.name} w.guard[#w.guard + 1] = q return q end,
    leave = function(q) if q and not q.over then q.over = true w.left = w.left + 1 vh.delete(q.ped) end end,
    pos = function(e) if e == me() then return w.here end for _, q in ipairs(w.guard) do if q.ped == e then return q.at end end return w.truckAt or w.here end}) do was[k], S[k] = S[k], f end
  T.later(function() if job() then T.need("over")(nil) end T.need("clear")("now") while T.panel() do T.answer() end for k, f in pairs(was) do S[k] = f end end)
  local my, old = T.need("my"), {} for k, v in pairs(my) do old[k] = v end
  T.later(function() for k in pairs(my) do my[k] = nil end for k, v in pairs(old) do my[k] = v end T.need("save")() T.need("unmark")() if my.plan then T.need("show")() end T.need("build")() end)
  for k in pairs(my) do my[k] = nil end my.next, my.done, my.sum, my.lived = 0, {}, 0, T.need("REST")
  T.set("car", nil) T.set("crew", {}) T.set("crewAt", -1e9) T.set("watched", 0)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end) T.fake(STARS, function(_, n) w.stars = n end) T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return w.sight ~= false end) T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function() return w.aim == true end) T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true) T.fake("TASK::TASK_COMBAT_PED", nil)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("weapon", function() return 0 end) T.fakeVh("hands_up", function() w.up = (w.up or 0) + 1 return true end) T.fakeVh("give_weapon", function() return true end) T.fakeVh("outfit", function() return {mask = w.mask, uniform = w.uniform} end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 0 end) T.fakeVh("spawn_vehicle", function()                         -- somebody stands for the truck
    if w.empty then return nil end
    w.truck = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 100, y = 205, z = 10}, 0)
    return w.truck
  end) T.fakeVh("release", function() return true end)
  T.fakeVh("nearby_vehicles", function() return w.cars or {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", function() return w.taken == true end)
  T.set("full", false) T.set("lookAt", 0) T.need("build")() T.mark()
end
local function tick(times, step) for _ = 1, times or 1 do w.now = w.now + (step or 1000) T.need("tick")(vh.ticks() + w.now) end end
local function my() return T.need("my") end
local function at(right, ahead) local a = my().plan.at w.here = {x = a.x + (right or 0), y = a.y + (ahead or 0), z = 5} end
local function planned(name) T.press(name) if not my().plan then T.ok("planned", false, T.notices()) return false end at(0, 50) tick() T.wait(3500) return T.need("scene") ~= nil and T.need("scene").ok == true end
local function strike(way) T.press("Strike") T.wait(400) T.answer(way) T.wait(50) return job() ~= nil end

T.case("planning and preparing", function()
  stage() T.purse(1000)
  T.press("The crates") T.ok("planned, 500 to 1,300 m away", my().plan and my().plan.id == "crates" and T.need("S").far(my().plan.at, w.here) > 480 and T.need("S").far(my().plan.at, w.here) < 1320, T.notices())
  tick() T.ok("nothing stands there while you are far", T.need("scene") == nil) at(0, 50) tick() T.wait(3500)
  T.ok("near it stand two guards", T.need("scene") and #T.need("scene").guards == 2, #w.guard) T.shot("scene")
  T.press("Buy the tool") T.ok("the tool", my().tool == true and vh.cash() < 1000, vh.cash()) T.mark() T.press("This is the getaway car") T.ok("a car: only when you sit in it", T.told("sit in it"), T.notices()) w.car = me() T.press("This is the getaway car") T.ok("noted", T.need("car") ~= nil) w.car = nil
  tick(15) T.ok("not after 15 s of watching", not my().plan.photo) tick(16) T.ok("half a minute of watching is as good as photos", my().plan.photo == true)
  my().plan.photo = nil T.emit("photo", {what = "person", x = my().plan.at.x + 5, y = my().plan.at.y, z = 5, mark = 3}) T.wait(50) T.ok("photos of Photo mode", my().plan.photo == true)
  at(0, 400) tick() T.ok("you leave: everything gone", T.need("scene") == nil and w.left == 2 and w.struck == 1, w.left)
  T.press("Drop the plan") T.ok("dropped, the tool stays, nothing blocked", my().plan == nil and my().tool and my().next == 0)
end)

T.case("roads are known only near you", function()
  stage() local S = T.need("S") local function near() T.fakeVh("road_near", function(v) if S.far(v, w.here) > 420 then return nil end return {x = v.x, y = v.y + 20, z = 5}, 0 end) end near()
  T.press("The crates") local n, v = T.sent("place_find") T.ok("Map markers is asked for a place", n == 1 and v["for"] == "big-jobs" and v.from >= 500 and v.to <= 1300, n)
  T.emit("place_found", {["for"] = "big-jobs", list = {{name = "The old garage", kind = "garage", x = 900, y = 0, ground = 7}}}) T.wait(1500)
  T.ok("planned at a real place", my().plan and my().plan.at.x == 900 and my().plan.at.y == 0, T.notices()) if not my().plan then return end
  tick() T.ok("far away nothing is moved", my().plan.at.y == 0) w.here = {x = 600, y = 0, z = 5} tick() local a = my().plan.at T.ok("near it: beside its road", a.y == 20 and math.abs(a.x - 911) < .1, string.format("%.0f, %.0f", a.x, a.y)) tick() T.ok("once", my().plan.at.y == 20)
  at(0, 50) tick() T.wait(3500) T.ok("and the scene stands there", T.need("scene") and T.need("scene").ok == true, T.notices()) T.press("Drop the plan") T.wait(100)
  w.here = {x = 0, y = 0, z = 5} T.press("The crates") T.press("The safe") T.wait(1500) T.ok("no Map markers: a road as far as they are known", my().plan and my().plan.id == "safe" and S.far(my().plan.at, w.here) > 240, T.notices()) T.press("Drop the plan")
  T.fakeVh("road_near", function() return nil end) T.mark() T.press("The crates") T.wait(1500) T.ok("no road at all: it says so", my().plan == nil and T.told("no good place near you"), T.notices())
  near() T.press("The crates") w.mission = true T.emit("place_found", {["for"] = "big-jobs", list = {{name = "The old garage", kind = "garage", x = 900, y = 0, ground = 7}}}) T.wait(1500) T.ok("a mission in between: no plan", my().plan == nil, T.notices()) w.mission = false
end)

T.case("other cars in the way", function()                     -- a place taken by one car, then all of it
  stage() T.press("The courier truck") local first = my().plan and my().plan.at if not first then return T.ok("planned", false, T.notices()) end
  local S, was = T.need("S"), nil was = S.pos local parked = {} T.later(function() S.pos = was end)
  S.pos = function(e) for _, c in ipairs(parked) do if c.e == e then return c.at end end return was(e) end
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 100, y = 215, z = 10}, 0) T.later(function() vh.delete(e) end)
  parked[1] = {e = e, at = {x = first.x + 1, y = first.y, z = first.z}} w.cars = {e} w.here = {x = first.x, y = first.y + 40, z = 5}
  tick() T.wait(3500) local now = my().plan.at T.ok("one car there: the scene goes a little further along the road", T.need("scene") ~= nil and S.far(now, first) >= 6 and S.far(now, first) <= 41, string.format("%.1f m", S.far(now, first)))
  T.press("Drop the plan") T.wait(50) T.press("The courier truck") first = my().plan.at w.here = {x = first.x, y = first.y + 40, z = 5} S.pos = was
  local F = T.need("F") local at, near = F.at, F.near F.at = function() return false, "a vehicle" end F.near = function() return nil, nil, nil, "no free place" end T.later(function() F.at, F.near = at, near end)
  T.mark() tick(3) T.wait(200) T.ok("all of it taken: nothing is made, said once", T.need("scene") == nil and T.told("no room there now"), T.notices()) T.mark() tick(3) T.ok("not said again", not T.told("no room there now"), T.notices())
  F.at, F.near = at, near w.cars = {} T.set("lookAt", 0) tick() T.wait(3500) T.ok("as soon as there is room it begins", T.need("scene") ~= nil and T.need("scene").truck ~= nil, T.notices()) T.press("Drop the plan")
  if planned("The crates") then strike("fast") T.mark() T.emit("custody", {on = true, place = "prison"}) T.wait(50) T.ok("in a cell the strike is over", job() == nil and my().next == w.day + 3 and T.told("they have you"), T.notices()) end
end)

T.case("the tool and an older save", function()                -- how a load is told and asked about: better-life/parts/car-trade/test.lua
  stage() T.purse(1000) local R = T.need("receipts")
  local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  T.press("The crates") T.press("Buy the tool") T.ok("written down", my().tool == true and #R.list == 1 and R.list[1].sum == 1000 - vh.cash(), #R.list .. " entries")
  undo() T.ok("undone: no tool", not my().tool and #R.list == 0, tostring(my().tool)) T.press("Drop the plan")
end)

T.case("quietly", function()
  stage() T.purse(0) my().tool = true if not planned("The crates") then return T.ok("the scene", false, T.notices()) end
  T.emit("crew_list", {members = {{name = "Vince", trade = "talker", here = true}, {name = "Mara", trade = "driver", here = false}}}) T.wait(50) T.ok("one of the crew is here", T.need("here")() == 1)
  w.hour = 14 T.press("Strike") T.wait(400) T.ok("not by day", T.panel() and T.panel().options[1].why ~= nil) T.shot("plan") T.answer() w.hour = 23
  w.sight = false T.ok("it begins", strike("quiet") and T.told("Vince"), T.notices()) if not job() then return end
  at(0, 0) tick(6) T.ok("one crate, 6 s with the tool", job().took == 1, job().took) at(2.6, 0.6) tick(6) at(-2.4, 1.0) tick(6) T.ok("all three", job().took == 3 and job().out, job().took)
  local value = job().value T.mark() at(0, 520) tick() T.wait(1800)
  local k, l = T.sent("loot") local n, i = T.sent("income") local share = math.floor(math.floor(value / 100) * 100 * 0.1 / 100) * 100
  T.ok("8,000 to 14,000, a tenth for Vince", k == 1 and value >= 8000 and value <= 14000 and l.value == value - share, l and l.value) T.ok("nobody bought it: paid at once", n == 1 and i.kind == "dirty" and i.sum == l.value and vh.cash() == 5000, vh.cash())
  local _, o = T.sent("offence") local _, c = T.sent("crew_paid") T.ok("an offence with thin evidence, the crew is paid", o and o.grade == 3 and o.evidence == 25 and c and c.good == true) T.ok("no stars", w.stars == 0 and T.called(STARS) == 0)
  T.ok("the scene is gone", T.need("scene") == nil and w.left == 2 and w.struck >= 1 and job() == nil, w.left) T.mark() T.press("The safe") T.ok("three days of rest", my().next == w.day + 3 and T.told("3 days"), T.notices()) my().next = w.day T.mark() T.press("The safe") T.ok("three days in bed are not enough", my().plan == nil and T.told("3 days"), T.notices()) my().lived = 4800 T.mark() T.press("The safe") T.ok("one more day of play", T.told("Tomorrow"), T.notices())
  local S = T.need("S") local was = S.wage S.wage = function(sum) return sum // 2 end T.later(function() S.wage = was end) my().lived = 7200 T.ok("rested", T.need("refuse")() == nil, "") if planned("The crates") then strike("fast") job().value, job().took, job().crew = 10000, 3, 0 T.need("over") T.mark() T.need("win")() T.wait(1800) local _, x = T.sent("loot") T.ok("with the money balanced the loot brings half", x and x.value == 5000, x and x.value) end S.wage = was
end)

T.case("seen", function()
  stage() if not planned("The crates") then return T.ok("the scene", false, T.notices()) end
  w.sight = false strike("quiet") local g = w.guard[1].at w.sight = true
  w.here = {x = g.x, y = g.y - 2.5, z = 5} tick(2) T.ok("close behind a guard: he notices", T.told("looks over"), T.notices()) w.here = {x = g.x, y = g.y - 40, z = 5} tick(2) T.ok("out of sight again", job().way == "quiet")
  w.here = {x = g.x, y = g.y + 8, z = 5} tick(4) T.ok("in front of one for four seconds: the alarm", job().way == "fast" and job().seen and T.told("45 seconds"), T.notices()) T.ok("no star yet", w.stars == 0)
  tick(46) T.ok("still there: 2 stars, as said", w.stars == 2, w.stars) T.press("Call it off") T.ok("called off: the plan stays, no day lost", job() == nil and my().plan ~= nil and my().next == 0)
end)

T.case("the right clothes", function()
  stage() if not planned("The crates") then return T.ok("the scene", false, T.notices()) end
  T.ok("the row says what helps", T.says("Clothes"):find("^none") ~= nil, T.says("Clothes")) w.uniform = "guard" T.ok("a guard", T.says("Clothes") == "ready: you look like a guard", T.says("Clothes"))
  w.sight = false strike("quiet") w.sight = true local g = w.guard[1].at w.guard[2].at = {x = 9000, y = 9000, z = 5}
  local function near(ahead, s) w.guard[1].doubt = 0 for _, q in ipairs(T.need("scene").guards) do q.doubt = 0 end w.here = {x = g.x, y = g.y + ahead, z = 5} tick(s) return job() and job().way end
  T.ok("a guard, 4.1 m: nobody doubts", near(4.1, 14) == "quiet") T.mark() T.ok("3.9 m: eleven seconds", near(3.9, 11) == "quiet" and T.told("looks at your clothes"), T.notices()) tick(1) T.ok("the twelfth is too much", job().way == "fast")
  local function again() T.press("Call it off") my().plan = nil T.need("clear")("now") w.guard = {} T.need("build")() w.here = {x = 0, y = 0, z = 5} if not planned("The crates") then return false end w.sight = false strike("quiet") w.sight = true g = w.guard[1].at w.guard[2].at = {x = 9000, y = 9000, z = 5} return true end
  for _, u in ipairs({"police", "fire"}) do w.uniform = u if again() then T.ok(u .. ", 7.1 m: nothing", near(7.1, 9) == "quiet") T.ok("6.9 m: seven seconds, not eight", near(6.9, 7) == "quiet") tick(1) T.ok("the eighth", job().way == "fast") end end
  w.uniform = "guard" T.fakeVh("weapon", function() return 12345 end) if again() then T.ok("a weapon in the hand: as without the clothes", near(13, 3) == "quiet") tick(1) T.ok("four seconds", job().way == "fast") end
  T.fakeVh("weapon", function() return 0 end) w.uniform = "military" if again() then near(13, 4) T.ok("other uniforms do nothing", job().way == "fast") end
end)

T.case("fast, with Backroom", function()
  stage() T.purse(0) my().tool = true w.hour = 14 if not planned("The safe") then return T.ok("the scene", false, T.notices()) end
  T.ok("three guards", #w.guard == 3, #w.guard) strike("fast") at(0, 0) tick(3) T.ok("guards in the way", job().held == 0) w.aim = true tick() T.ok("hands up, all three", w.up == 3, w.up) w.aim = nil
  tick(20) T.ok("the safe, 20 s with the tool", job().took == 1, job().took) w.mask = true
  T.fakeVh("bank_add", function() w.bank = true return true end) T.mark() at(0, 520) tick() T.wait(300) local k, l = T.sent("loot") T.ok("the loot", k == 1 and l.value >= 18000 and l.value <= 30000, l and l.value) T.emit("loot_taken", {id = l.id}) T.wait(1600)
  T.ok("Backroom took it: no second money", vh.cash() == 0 and not w.bank and T.sent("income") == 0 and T.told("Backroom takes"), T.notices()) local _, o = T.sent("offence") T.ok("a mask helps", o and o.evidence == 30, o and o.evidence) T.ok("gone before the alarm", w.stars == 0)
end)

T.case("loudly, with the truck", function()
  stage() T.purse(0) if not planned("The courier truck") then return T.ok("the scene", false, T.notices()) end
  strike("loud") T.ok("3 stars at once, and they fight", w.stars == 3 and T.called("TASK::TASK_COMBAT_PED") == 2 and T.sent("police_called") == 1, w.stars) T.ok("the call says who made it", select(2, T.sent("police_called")).from == "big-jobs", vh.json.encode(select(2, T.sent("police_called")))) at(0, 0) w.car = w.truck T.mark() T.set("gunsAt", -1e9) tick(2) T.ok("Gun permits hears that a job runs", T.sent("guns_free") == 1, T.sent("guns_free")) T.ok("in the truck", job().took == 1 and job().out)
  at(0, 850) tick() T.ok("not with the police behind you", job() ~= nil) w.stars = 0 local value = job().value T.mark() tick() T.wait(1800) local _, l = T.sent("loot") T.ok("a fifth more, 30,000 at most", l and l.value == math.min(30000, math.floor(value * 1.2 / 100) * 100), l and l.value)
end)

T.case("the account does not take it: the buyer owes it, and pays later", function()
  stage() T.purse(0) my().tool = true if not planned("The crates") then return T.ok("the scene", false, T.notices()) end
  w.sight = false strike("quiet") at(0, 0) tick(6) at(2.6, 0.6) tick(6) at(-2.4, 1.0) tick(6)
  local add, busy, booked = vh.bank_add, true, 0
  T.fakeVh("bank_add", function(sum) if busy then return false, "Bank: the last booking is still being processed" end booked = booked + sum return add(sum) end)
  local value = job().value T.mark() at(0, 520) tick() T.wait(1800)
  local _, l = T.sent("loot") local n, i = T.sent("income")
  T.ok("the wallet takes its part", vh.cash() == 5000 and n == 1 and i.sum == 5000, vh.cash())
  T.ok("the rest is owed, with the reason", my().loot ~= nil and my().loot.value == l.value - 5000 and vh.store.get("my").loot.value == l.value - 5000 and T.told("still owes you") and T.told("still being processed"), T.notices())
  T.mark() T.wait(21000) T.ok("still refused: kept, asked for quietly", my().loot ~= nil and my().loot.value == l.value - 5000 and not T.told("owes") and T.sent("loot") == 0, T.notices())
  busy = false T.mark() T.wait(11000) n, i = T.sent("income")
  T.ok("the account is free: paid, once", my().loot == nil and vh.store.get("my").loot == nil and booked == l.value - 5000 and n == 1 and i.sum == l.value - 5000 and i.kind == "dirty" and T.told("pays the rest"), booked .. " " .. T.notices())
  T.mark() T.wait(21000) T.ok("and not a dollar more", booked == l.value - 5000 and T.sent("income") == 0 and vh.cash() == 5000, booked)
  T.ok("the value was the whole loot", l.value == math.floor(value / 100) * 100, l.value)
end)

T.case("one job at a time: a strike is told, and none begins beside another job", function()
  stage() my().tool = true if not planned("The crates") then return T.ok("the scene", false, T.notices()) end T.need("O").look()
  T.emit("job_on", {from = "taxi", id = "fare", on = true}) T.wait(100)
  T.mark() T.press("Strike") T.wait(400) T.ok("a fare is in your taxi: no strike, and it says so", job() == nil and T.told("Big job: first finish the job you are doing"), T.notices())
  T.emit("job_on", {from = "taxi", id = "fare", on = false}) T.wait(100)
  T.mark() w.sight = false local on = strike("quiet") local k, v = T.sent("job_on") T.ok("the fare is over: you strike, and the others hear of it at once", on and k == 1 and v.from == "big-jobs" and v.id == "strike" and v.on == true, T.notices())
  T.mark() T.need("over")(nil, "called off") T.wait(1300) k, v = T.sent("job_on") T.ok("called off: told within a second, once", job() == nil and k == 1 and v.on == false, k)
end)
T.case("how it ends badly, and stopping", function()
  stage() if not planned("The crates") then return T.ok("the scene", false, T.notices()) end
  strike("fast") at(0, 300) T.mark() tick() T.ok("left with nothing", job() == nil and my().plan == nil and my().next == w.day + 3 and T.sent("loot") == 0, T.notices())
  my().next, my().lived = 0, 7200 planned("The crates") strike("fast") w.dead = true tick() T.ok("dead: over, no loot", job() == nil and T.sent("loot") == 0) w.dead = nil
  my().next, my().lived = 0, 7200 planned("The courier truck") strike("fast") w.car = w.truck at(0, 0) tick(2) w.car = nil w.truckAt = {x = 5000, y = 0, z = 5} tick() T.ok("the truck left behind", job() == nil and T.told("stayed behind"), T.notices()) w.truckAt = nil
  my().next, my().lived = 0, 7200 planned("The crates") strike("fast") w.mission = true tick() T.ok("a mission: called off, nothing lost", job() == nil and my().plan ~= nil and my().next == 0) T.ok("and nothing stands there", T.need("scene") == nil) tick() T.ok("nor comes back meanwhile", T.need("scene") == nil) w.mission = nil
  my().plan = nil w.empty = true T.need("build")() w.here = {x = 0, y = 0, z = 5} T.press("The crates") at(0, 50) T.mark() tick() T.wait(3500) T.ok("nothing can be made: said, nothing lost", my().plan == nil and my().next == 0 and T.told("could not be built"), T.notices())
end)

T.case("in the game: the safe and its three guards", function()
  local S = T.need("S")
  if S.room() < 3 then return T.skip("three guards", "no room for them now") end
  local road, h = vh.road_near(vh.native("ENTITY::GET_ENTITY_COORDS", me(), true))
  if not road then return T.skip("three guards", "no road near") end
  local set, made = nil, 0
  T.later(function() S.clear("test", "now") end)
  local t, place = T.need("TARGETS")[3], T.need("place")
  h = math.rad(h or 0) local spot = {x = road.x + math.cos(h) * 11, y = road.y + math.sin(h) * 11, z = road.z}
  local list = {} for i, x in ipairs(t.things) do list[i] = {model = x[1], at = place(spot, h, x[2], x[3], -0.2), heading = h} end
  vh.after(0, function() set = S.things(list) or {} end) T.till(6000, function() return set ~= nil end) T.value("things", set and #set)
  for i = 1, 3 do local q, why = S.person{model = T.need("GUARDS"), at = place(spot, h, i * 2 - 4, 3), pose = "guard", name = "A guard"} made = made + (q and 1 or 0) if not q then T.value("guard " .. i, tostring(why)) end T.wait(800) end
  T.wait(2000) T.game("three things and three guards", set and #set == 3 and made == 3, made) T.shot("safe")
end)
T.case("Economy says that life costs more: the row says what will be taken", function()
  T.need("my").tool, T.need("my").plan = nil, {id = T.need("TARGETS")[1].id, h = 0, at = {x = 90000, y = 90000, z = 0}} T.need("build")() T.emit("economy", {cost = 1.5, pay = 1}) T.wait(1300)
  local row = T.row("Buy the tool")
  T.ok("the new price", row and row.label:find("$600", 1, true) ~= nil, row and row.label or "no row")
  T.need("my").plan = nil T.emit("economy", {cost = 1, pay = 1}) T.wait(1300)
end)
