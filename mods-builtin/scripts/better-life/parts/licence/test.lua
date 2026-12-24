-- Test of Licence and wallet (docs/mod-tests.md): the choice, theory, lessons, the test drive on a road that exists only here, points,
-- suspension, courses, the end of a licence, lost and forged cards, and every page of the wallet. The car, its place and its speed
-- are the test's own, so nothing on the street is touched. Only the last case puts a real examiner into a real car.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local school, S, H = T.need("school"), T.need("S"), T.need("H")
local COUNTER = {red = "PLAYER::_0x1AD78A0216DC5A93", pavement = "PLAYER::_0x67F00F0822E9711A", wrongway = "PLAYER::_0x7BEA0023BBB4007C", hitcar = "PLAYER::_0x344BA8917949F47F", hitped = "PLAYER::_0xA165B007F6008060"}
local W                                            -- the world of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end
local function place() return {x = W.x, y = W.y, z = 5.0} end
local ASK = {
  GET_PED_IN_VEHICLE_SEAT = function() return not W.passenger and ME or as({name = "somebody else"}) end,
  GET_ENTITY_SPEED = function() return W.speed end, GET_ENTITY_HEADING = function() return W.h end,
  GET_ENTITY_COORDS = place, DOES_ENTITY_EXIST = function(e) return not e.gone end, IS_ENTITY_DEAD = function() return false end,
  _0x0E2EAF351DD42328 = function() return W.road end, GET_ENTITY_HEIGHT_ABOVE_GROUND = function() return W.high or 0.5 end,
  IS_VEHICLE_SEAT_FREE = function() return not W.full end, SET_PED_INTO_VEHICLE = function() W.seated = (W.seated or 0) + 1 end,
  GET_VEHICLE_PED_IS_USING = function() return as(W.car) end, IS_ENTITY_ON_SCREEN = function() return true end,
  SET_ENTITY_AS_MISSION_ENTITY = function() end, SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = function() end, SET_PED_KEEP_TASK = function() end, TASK_LEAVE_ANY_VEHICLE = function() W.left = true end,
}
local function native(name, ...)
  for i = 1, select("#", ...) do
    local a = select(i, ...)
    if type(a) == "table" and a.who then
      local answer = ASK[name:match("::(.*)")]
      if not answer then T.fail("a question this test does not know", name) return nil end
      return answer(a.who)
    end
  end
  return vh.native(name, ...)
end
local function my() return T.need("my") end
local function told() local _, v = T.sent("licence") return v or {kinds = {}, classes = {}} end
local function economy(papers, more)               -- as Economy speaks every three seconds
  local t = {papers = papers, cost = 1, pay = 1}
  for k, v in pairs(more or {}) do t[k] = v end
  T.emit("economy", t) T.wait(60)
end
local function day(n) for _ = 1, n or 1 do W.day = W.day + 1; T.need("calendar")() end end
local function world(mode, more)                   -- noon, a straight road to the north, on foot, nobody else switched on
  W = {x = 0.0, y = 0.0, h = 0.0, speed = 0.0, road = -1.0, stars = 0, ms = {}, day = 5}
  for k, v in pairs(more or {}) do W[k] = v end
  T.fakeVh("native", native)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return as(W.car) end)
  T.fake("ENTITY::GET_ENTITY_COORDS", place)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return W.stars end)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return W.day end) T.fake("CLOCK::GET_CLOCK_HOURS", 12)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return W.car ~= nil and W.car.boat == true end)
  for k, name in pairs(COUNTER) do T.fake(name, function() return W.ms[k] or 60000 end) end
  T.fakeVh("model_key", function(e) return type(e) == "table" and e.who and e.who.key or 77 end)
  T.fakeVh("model_name", function(key) return key == 77 and "Lucia" or W.names and W.names[key] or "Test car (testcar)" end)
  T.fakeVh("mission", function() return W.mission or false end)
  T.fakeVh("road_near", function(v) if W.noRoad then return nil end return {x = 0.0, y = v.y, z = 5.0}, 0.0 end)
  T.fakeVh("street", function() return "Ocean Drive", nil, "South Beach", "Vice City" end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("marker_add", function() W.mark = (W.mark or 0) + 1 return 900 + W.mark end) T.fakeVh("marker_remove", function() W.unmark = (W.unmark or 0) + 1 return true end)
  T.fakeVh("draw_arrow3d", function() W.arrows = (W.arrows or 0) + 1 end)
  T.fakeVh("spawn_ped", function() if W.noPeople then return nil end W.made = (W.made or 0) + 1 return as({name = "examiner"}) end)
  T.fakeVh("release", function() W.released = true return true end) T.fakeVh("delete", function() W.released = true return true end)
  T.keep(T.need("cfg"))
  T.set("known", {}) T.set("econAt", -1e9) T.set("policeAt", -1e9) T.set("recordAt", -1e9) T.set("fined", nil) T.set("recent", {}) T.set("died", false)
  T.set("cost", 1, "=stage") T.set("econAt", -1e9, "=stage")
  school.halt() school.quit()
  T.set("who", "lucia") T.set("my", T.need("fresh")())
  my().asked = true
  T.purse(20000, 0)
  T.later(function() school.halt() school.quit() T.set("my", nil) T.set("who", nil) vh.store.delete("who_lucia") end)
  if mode then T.need("choose")(mode, true) end
  T.wait(100) T.mark()
end
local CAR = {name = "your car", key = 1}

-- ---------------------------------------------------------------- the choice
T.case("not chosen yet: it keeps quiet and Economy goes on as before", function()
  world()
  T.emit("licence_ask", {}) T.set("toldAt", -1e9) T.wait(2200)
  T.ok("no answer at all", T.sent("licence") == nil or T.sent("licence") == 0, tostring((T.sent("licence"))))
  T.ok("its page says so", T.says("Your licence") == "not chosen yet" and T.says("Points") == "-", T.says("Your licence"))
  T.emit("points", {points = 3}) T.emit("forged", {what = "car"}) T.emit("licence_set", {suspend = 5}) T.wait(100)
  T.ok("and nothing is counted", my().points == 0 and not my().fake.car and H.heldFor("car") == 0)
end)

T.case("whoever has one in Economy keeps it without a question", function()
  world()
  my().asked = nil T.set("started", vh.ticks() - 20000)
  economy({licence = true, kind = "car", allowed = true, points = 4, gun = true}, {licences = {car = 3, boat = 4, gun = 5, points = 4, suspended = 0}})
  T.wait(2200)
  local v = told()
  T.ok("it has it, with the four points", my().mode == "have" and v.kinds.car == "valid" and v.points == 4 and v.limit == 12, vh.json.encode(v))
  T.ok("boat and weapon come along, what was never there does not", v.kinds.boat == "valid" and v.kinds.gun == "valid" and v.kinds.pilot == "none", vh.json.encode(v.kinds))
  T.ok("no question, one line", T.panel() == nil and T.told("nothing else changes"), T.notices())
  T.ok("a licence that never runs out", v.till == nil and not my().lic.car.left)
  day(3) T.ok("and it stays", H.status("car") == "valid")
  economy({licence = true, kind = "car", allowed = true, points = 0, gun = false})       -- an older Economy that does not say what is written down
  T.press("I have a licence already")
  T.ok("with an older Economy nobody loses anything", H.status("boat") == "valid" and H.status("pilot") == "valid" and H.status("gun") == "valid")
  T.emit("points", {points = 12}) T.wait(60)
  T.ok("points count here, too", H.status("car") == "suspended" and H.heldFor("car") == 7, tostring(H.heldFor("car")))
end)

T.case("the question, once, on foot and in a quiet moment", function()
  world()
  my().asked = nil T.set("started", vh.ticks() - 20000)
  W.car = CAR T.wait(2200)
  T.ok("never at the wheel", T.panel() == nil)
  W.car = nil W.stars = 1 T.wait(2200)
  T.ok("nor with the police behind you", T.panel() == nil)
  W.stars = 0
  T.ok("now it comes", T.till(5000, function() return T.panel() ~= nil end) and T.told("Do you have one, or do you want to earn it"), T.notices())
  T.ok("the others wait their turn", (T.sent("uninvited")) == 1)
  T.shot("the question")
  T.answer("earn") T.wait(100)
  T.ok("you start without one", my().mode == "earn" and told().kinds.car == "none" and told().allowed == true, vh.json.encode(told()))
  T.press("As before this mod") T.wait(100) T.mark()
  T.set("toldAt", -1e9) T.set("started", vh.ticks() - 20000) T.wait(2200)
  T.ok("back to before: quiet again, and not asked twice", my().mode == nil and (T.sent("licence") or 0) == 0 and T.panel() == nil)
  T.press("I want to earn my licence") T.ok("the row does the same", my().mode == "earn")
  T.press("I have a licence already") T.press("I want to earn my licence")
  T.ok("handing one in is asked", T.panel() ~= nil and T.told("is handed in"), T.notices())
  T.answer(nil, "closed") T.ok("and left alone", my().mode == "have")
  T.press("I want to earn my licence") T.answer("yes") T.ok("or done", my().mode == "earn")
end)

-- ---------------------------------------------------------------- the questions
T.case("every question is whole and fits", function()
  local data = T.need("DATA", "=school")
  local seen, bad = {}, {}
  for _, list in pairs(data) do
    for _, q in ipairs(list) do
      local a = q[1]
      if type(q.q) ~= "string" or #q.q > 255 or #q.why > 255 or #a ~= 3 or a[1] == a[2] or a[2] == a[3] or a[1] == a[3] or #a[1] > 70 or #a[2] > 70 or #a[3] > 70 or seen[q.q] then bad[#bad + 1] = tostring(q.q) end
      seen[q.q] = true
    end
  end
  T.ok("more than forty, none twice, none too long", #data.all >= 40 and #bad == 0, #data.all .. " questions, " .. table.concat(bad, "; "))
  T.value("questions", #data.all + #data.bike + #data.heavy)
  T.ok("chapters of the book", #school.book >= 9)
end)

local function answer(right)                       -- the place of the right answer, or of a wrong one
  local e = school.quiz().list[school.quiz().at]
  for i, a in ipairs(e.order) do if (a == 1) == right then return i end end
end
local function reply(right) local p = T.phone("wallet", "quiz") T.wait(320) p[2 + answer(right)].on() end
T.case("the theory test on the phone", function()
  world("earn")
  local p, words = T.phone("wallet", "class:car")
  local button
  for _, it in ipairs(p) do if it.text == "Take the test drive" then T.ok("no test drive without the theory", it.why == "Pass the theory first", it.why) elseif it.text == "Take the theory test" then button = it end end
  T.ok("the card says none", words:find("none", 1, true) ~= nil, words)
  button.on() T.wait(20)
  T.ok("it costs $20", vh.cash() == 19980 and #school.quiz().list == 10, tostring(vh.cash()))
  p, words = T.phone("wallet", "quiz")
  T.ok("question 1 of 10 with three answers", words:find("Question 1 of 10", 1, true) ~= nil and p[3].on ~= nil and p[5].on ~= nil and p[5].why == nil, words)
  T.shot("a question on the phone")
  local place_ = answer(true) p[2 + place_].on() p[2 + place_].on()
  T.ok("the same key press once more does not answer the next one", school.quiz().at == 2, tostring(school.quiz().at))
  for i = 2, 10 do reply(i > 4) end
  local r = school.result()
  T.ok("seven right are not enough", r and r.right == 7 and not r.ok and not my().theory.car and #r.wrong == 3, r and r.right .. " right")
  p, words = T.phone("wallet", "quiz")
  T.ok("afterwards every wrong one is explained", words:find("What would have been right", 1, true) ~= nil and words:find(r.wrong[1].why:sub(1, 30), 1, true) ~= nil and words:find("7 of 10", 1, true) ~= nil, words:sub(1, 300))
  T.shot("the result on the phone")
  T.ok("a second try", school.theory("car") == true) T.wait(400)
  for i = 1, 10 do reply(i > 2) end
  T.ok("eight right pass", my().theory.car ~= nil and T.told("Theory test passed"), T.notices())
  T.ok("nobody pays twice for what they have", school.theoryWhy("car") == "You have passed it")
  T.ok("a motorcycle has questions of its own", school.theory("bike") == true and (function() local c = 0 for _, e in ipairs(school.quiz().list) do if e.q.topic == "bike" then c = c + 1 end end return c end)() == 4)
end)

T.case("the same questions as panels, and one that waits", function()
  world("earn")
  T.choose("Licence", 1) T.press("Take the theory test") T.wait(100)
  local q = T.panel()
  T.ok("the first question is there", q ~= nil and #q.options == 3 and T.told("question 1 of 10"), T.notices())
  T.answer(nil, "closed") T.wait(100)
  T.ok("closed: it waits", school.quiz() ~= nil and T.panel() == nil and T.told("the questions wait for you"), T.notices())
  T.press("Go on with the questions") T.wait(60)
  for i = 1, 10 do T.answer(tostring(answer(i > 1))) T.wait(120) end
  T.ok("nine right", school.result().right == 9 and my().theory.car ~= nil, tostring(school.result().right))
  T.ok("the wrong one is explained", T.panel() ~= nil and T.told(school.result().wrong[1].why:sub(1, 40)), T.notices())
  T.answer("yes")
  school.practice() T.wait(400)
  local p = T.phone("wallet", "practice")
  p[1 + answer(false)].on()
  local _, words = T.phone("wallet", "practice")
  T.ok("practice: free, and explained at once", words:find("yours", 1, true) ~= nil and words:find(school.quiz().list[1].q.why:sub(1, 30), 1, true) ~= nil and vh.cash() == 19980, words)
end)

-- ---------------------------------------------------------------- driving
local STEP = 250
local function roll(speed, ms)                     -- the car drives on its heading for a while; brakes as a car can
  local left = ms or STEP
  while left > 0 do
    if W.speed > speed then W.speed = math.max(speed, W.speed - (W.brake or 6) * STEP / 1000) else W.speed = speed end
    W.x, W.y = W.x - math.sin(W.h) * W.speed * STEP / 1000, W.y + math.cos(W.h) * W.speed * STEP / 1000
    T.wait(STEP) left = left - STEP
  end
end
local function task() local r = school.run() return r and r.task end
local function untilTask(id) return T.till(7000, function() return not school.run() or task() ~= nil and task().id == id end) and task() ~= nil and task().id == id end
local function gate(t) W.x, W.y, W.h, W.speed = t.at.x, t.at.y, t.dir, 0.0 end      -- the test's car is there at once
local DO = {
  limit = function(t) roll(20, 1000) t.way = 480 roll(20, 1000) W.brake = 8 roll(0, 3000) W.brake = nil end,
  stop = function(t) gate(t) roll(0, 3600) end,
  turn = function() W.h = W.h + math.pi roll(5, 500) roll(0, 500) end,
  brake = function(t) roll(t.want + 0.5, 500) roll(0, 3500) end,
  drive = function(t) gate(t) roll(0, 500) end,
  park = function(t) gate(t) roll(0, 2300) end,
}
T.case("the whole test drive, without a mistake", function()
  world("earn", {car = CAR})
  my().theory.car = 0
  T.ok("it can begin", school.why("car", "test") == nil, school.why("car", "test"))
  T.press("Take the test drive") T.wait(200)
  T.ok("the fee, and the police leave you alone with the examiner", vh.cash() == 19952 and told().kinds.car == "valid" and told().lesson == true and told().allowed == true, vh.json.encode(told()))
  local done = {}
  for i, id in ipairs(school.PLAN.car) do
    if not untilTask(id) then T.fail("task " .. id, "never came: " .. T.notices()) return end
    T.wait(260)
    local line, l = T.task("licence")
    T.ok("the line says what to do: " .. id, line ~= nil and l.left == "Driving test, " .. i .. " of 6" and #l.mid > 5, line)
    if i == 1 then T.ok("the examiner sits in the car", W.made == 1 and W.seated == 1 and school.run().seat ~= nil) T.shot("the test drive") end
    if task().at then T.ok("a mark on the map and an arrow on the road: " .. id, W.mark ~= nil and (select(2, T.sent("guide_to"))).name == school.TASKS[id].name and (id == "park" or (W.arrows or 0) > 0)) end
    DO[id](task())
    done[#done + 1] = id
  end
  T.ok("passed", T.till(4000, function() return not school.run() end) and H.status("car") == "valid", T.notices())
  T.ok("no mistake was named", T.told("Mistake 1") == false, T.notices())
  T.ok("28 days, on probation, a paper until the card comes", my().lic.car.left == 28 and my().probation == 14 and my().card == "paper" and told().limit == 6 and told().till == S.day() + 28, vh.json.encode(my()))
  T.ok("the line and the marks are gone, the examiner gets out", T.till(3000, function() return W.released and W.left end) and T.task("licence") == nil and W.mark == W.unmark and (T.sent("guide_off")) >= 3)
  local _, words = T.phone("wallet", "sheet")
  T.ok("the sheet", words:find("Not a single mistake", 1, true) ~= nil and words:find("Park in the box; done", 1, true) ~= nil, words)
  T.shot("the sheet on the phone")
  T.ok("the office writes", (select(2, T.sent("mail"))).app == "licence.wallet")
  day(1) T.ok("the card is there the next day", my().card == "here")
  T.ok("no second test", school.why("car", "test") == "You have this licence")
end)

T.case("mistakes are named, the third one ends it", function()
  world("earn", {car = CAR, road = 13.4})
  my().theory.car = 0
  school.start("car", "test") untilTask("limit")
  roll(14.5, 4000) T.ok("a tenth over is let go", #school.run().wrong == 0, T.notices())
  roll(20, 3750) T.ok("three seconds of more are not", #school.run().wrong == 1 and T.told("Too fast for this road") and T.told("Mistake 1 of 3"), T.notices())
  roll(20, 2000) T.ok("named once", #school.run().wrong == 1)
  roll(12, 1500) W.ms.red = 100 roll(12, 750) T.ok("a red light", #school.run().wrong == 2 and T.told("a red light"), T.notices())
  W.ms.red = nil W.ms.pavement = 50 roll(12, 1500) T.ok("a moment on the pavement is nothing", #school.run().wrong == 2)
  roll(12, 1500)
  T.ok("two seconds are the third mistake", school.run() == nil and H.status("car") == "none" and T.told("Driving test failed") and T.told("Three mistakes"), T.notices())
  local _, words = T.phone("wallet", "sheet")
  T.ok("all three stand on the sheet", words:find("Too fast for this road", 1, true) and words:find("You are on the pavement", 1, true) and words:find("failed", 1, true) and true, words)
  T.ok("the next one costs again", my().credit.car == nil)
end)

T.case("what ends a test at once, and what is nobody's fault", function()
  world("earn", {car = CAR})
  my().theory.car = 0
  local function begin() W.speed, W.stars, W.mission, W.ms = 0.0, 0, false, {} W.car = CAR T.wait(300) T.mark() school.start("car", "test") untilTask("limit") roll(20, 750) end
  begin() W.speed = 8.0 T.wait(300) T.ok("a crash", school.run() == nil and T.told("That was a crash"), T.notices())
  begin() W.ms.hitped = 10 T.wait(800) T.ok("somebody hit", school.run() == nil and T.told("You have hit somebody"), T.notices())
  begin() W.stars = 1 T.wait(300) T.ok("the police", school.run() == nil and T.told("The police are after you"), T.notices())
  begin() W.car = nil T.wait(300) T.ok("out of the car", school.run() == nil and T.told("You left the vehicle") and not my().credit.car, T.notices())
  begin() W.brake = 9.5 roll(0, 2600) T.ok("a full stop is no crash", school.run() ~= nil, T.notices()) W.brake = nil
  W.mission = true T.wait(300) T.ok("a mission breaks it off, the next one is free", school.run() == nil and my().credit.car == true and T.told("The next one is free"), T.notices())
  local cash = vh.cash()
  begin() T.ok("free indeed", vh.cash() == cash and my().credit.car == nil)
  T.emit("player_spawned", {}) T.wait(100) T.ok("a load breaks it off, too", school.run() == nil and my().credit.car == true)
  begin() T.emit("stop_state", {id = "s1", state = "coming"}) T.wait(100) T.ok("an officer on the way does not", school.run() ~= nil)
  T.emit("stop_state", {id = "s1", state = "talk"}) T.wait(100) T.ok("one at the window does", school.run() == nil and my().credit.car == true and T.told("An officer has stopped you"), T.notices())
  my().credit.car = nil W.noRoad = true T.mark() W.speed = 0.0
  school.start("car", "test") untilTask("limit") DO.limit(task()) T.ok("no road for the places: broken off by itself", T.till(20000, function() if task() and DO[task().id] then DO[task().id](task()) end return not school.run() end) and my().credit.car == true and T.told("too few roads"), T.notices())
end)

T.case("lessons: one task, nobody fails", function()
  world("earn", {car = CAR})
  T.choose("Lesson", 4) T.press("Take this lesson") untilTask("brake")
  T.ok("without the theory, for $25", vh.cash() == 19975 and task() ~= nil and T.says("Now") == "a lesson", T.says("Now"))
  roll(13, 500) W.brake = 9.0 roll(0, 1900) W.brake = nil
  T.ok("braked too hard is said", T.told("You braked too hard"), T.notices())
  T.ok("the lesson is over", T.till(5000, function() return not school.run() end) and not my().lessons["car.brake"])
  school.start("car", "lesson", "brake") untilTask("brake") DO.brake(task())
  T.ok("and once more, well", T.till(5000, function() return not school.run() end) and my().lessons["car.brake"] == true and T.told("You can do this one"), T.notices())
  school.start("car", "lesson", "park") untilTask("park")
  local t = task()
  gate(t) W.x = W.x + 2.0 roll(0, 2000) T.ok("beside the box is not in it", task() ~= nil and not task().inside)
  gate(t) W.h = W.h + math.rad(40) roll(0, 2000) T.ok("nor across it", task() ~= nil and not task().inside)
  gate(t) W.h = W.h + math.pi roll(0, 2250) T.ok("backwards is", T.till(5000, function() return not school.run() end) and my().lessons["car.park"] == true, T.notices())
  school.start("car", "lesson", "stop") untilTask("stop") gate(task()) roll(0, 1500)
  T.press("Stop the test or the lesson") T.ok("stopped by you", school.run() == nil and T.task("licence") == nil)
  W.noPeople = true school.start("car", "lesson", "turn")
  T.ok("without an examiner it goes on all the same", untilTask("turn") and school.run().seat == nil) DO.turn()
  T.ok("turned round", T.till(5000, function() return not school.run() end) and my().lessons["car.turn"] == true, T.notices())
  W.speed = 0.0 W.noPeople = nil W.seated = nil T.toggle("An examiner sits beside you", false) school.start("car", "lesson", "limit") untilTask("limit")
  T.ok("nor when you want none", W.seated == nil)
end)

T.case("boat, aircraft, motorcycle, lorry: each its own", function()
  world("earn", {names = {[2] = "Sanchez (sanchez)", [3] = "Bus (bus2)", [4] = "BMX (bmx)", [5] = "Maverick (maverick)", [6] = "Burrito (burrito)"}})
  local function sit(key, more) W.car = {name = "v" .. key, key = key} for k, v in pairs(more or {}) do W.car[k] = v end T.set("known", {}) return select(2, H.wheel()) end
  T.ok("the names tell", sit(2) == "bike" and sit(3) == "heavy" and sit(4) == "free" and sit(5) == "pilot" and sit(6) == "car" and sit(7, {boat = true}) == "boat")
  sit(4) T.need("tell")() T.wait(50) T.ok("a bicycle needs none", told().allowed == true and told().need == "free")
  my().lic.car = {since = 0, left = 9}
  sit(2) T.need("tell")() T.wait(50)
  T.ok("the car licence is none for a motorcycle", told().kinds.car == "none" and told().classes.car == "valid" and told().allowed == false and told().need == "bike", vh.json.encode(told()))
  T.toggle("Classes for motorcycles and lorries", false) T.need("tell")() T.wait(50) T.ok("switched off it is", told().kinds.car == "valid" and told().allowed == true)
  T.toggle("Classes for motorcycles and lorries", true)
  W.passenger = true T.need("tell")() T.wait(50) T.ok("as a passenger nobody asks you", told().need == nil and told().allowed == true) W.passenger = nil
  T.ok("the wrong vehicle for a test", school.why("heavy", "lesson") == "Sit in a lorry or a bus first", school.why("heavy", "lesson"))
  sit(7, {boat = true}) T.ok("a boat needs no theory", school.start("boat", "test") == true and vh.cash() == 19940) untilTask("water")
  roll(20, 1000) task().way = 1190 roll(20, 1000) T.ok("the boating licence", T.till(4000, function() return not school.run() end) and H.status("boat") == "valid" and my().probation == 0, T.notices())
  sit(5) W.speed = 0.0 school.start("pilot", "test") untilTask("air") roll(60, 3000) T.ok("rolling on the ground does not count", task().way == 0, tostring(task().way))
  W.high = 60 roll(60, 1000) task().way = 4950 roll(60, 1500) T.ok("the pilot licence", T.till(4000, function() return not school.run() end) and H.status("pilot") == "valid", T.notices())
end)

-- ---------------------------------------------------------------- points
T.case("points, probation, suspension, and the way back", function()
  world("earn") my().lic.car = {since = 0, left = 90} my().probation = 14
  T.emit("points", {points = 3}) T.emit("licence_set", {points = 3, why = "speeding"}) T.wait(100)
  T.ok("the same three points come twice and count once", my().points == 3, tostring(my().points))
  T.wait(1600) T.emit("licence_set", {points = 2}) T.wait(60) T.ok("others count", my().points == 5)
  T.ok("a letter warns", T.sent("mail") == 1 and (select(2, T.sent("mail"))).subject == "Your points", vh.json.encode((select(2, T.sent("mail")))))
  T.wait(1600) T.emit("points", {points = 1}) T.wait(60)
  T.ok("six on probation: gone for a week", told().kinds.car == "suspended" and told().suspended == 7 and T.told("suspended for 7 days"), vh.json.encode(told()))
  T.wait(1600) T.emit("points", {points = 4}) T.wait(60) T.ok("nothing on top while it is gone", my().points == 6)
  T.shot("suspended")
  day(6) T.ok("still gone on the sixth day", H.status("car") == "suspended")
  day(1) T.ok("back on the seventh, at zero", H.status("car") == "valid" and my().points == 0 and T.told("counts again"), T.notices())
  day(7) T.ok("the probation is over", my().probation == 0 and H.limit() == 12 and T.told("probation is over"), T.notices())
  T.emit("points", {points = 6}) T.wait(60) T.ok("six are not enough any more", H.status("car") == "valid" and my().points == 6)
  day(6) T.ok("six days without a new one: nothing yet", my().points == 6) day(1) T.ok("the seventh takes one", my().points == 5)
  T.emit("points_gone", {points = 6}) T.wait(60) T.ok("the back room makes a mistake for you", my().points == 0)
  W.mission = true T.emit("points", {points = 6}) T.wait(60) T.ok("in a mission nothing counts", my().points == 0)
  my().hold.road = 3 T.need("tell")() T.wait(50) T.ok("and nobody minds a suspension there", told().kinds.car == "valid" and told().allowed == true)
end)

T.case("a driving course", function()
  world("earn") my().lic.car = {since = 0, left = 90}
  T.ok("not without points", H.courseWhy() == "You have no points")
  T.emit("points", {points = 9}) T.wait(60)
  T.press("Take the driving course") T.wait(60)
  T.ok("$120 and five questions", vh.cash() == 19880 and #school.quiz().list == 5, tostring(vh.cash()))
  for i = 1, 5 do T.answer(tostring(answer(i > 2))) T.wait(120) end
  T.ok("three right are too few, and the next try is free", my().points == 9 and my().courseOpen == true, tostring(my().points))
  while T.panel() do T.answer(nil, "closed") end
  T.press("Take the driving course") T.wait(60)
  for _ = 1, 5 do T.answer(tostring(answer(true))) T.wait(120) end
  T.ok("four points less, paid once", my().points == 5 and vh.cash() == 19880 and T.told("Driving course done"), T.notices())
  T.ok("the next one in 14 days", H.courseWhy() == "The next one in 14 days", H.courseWhy())
  T.emit("verdict", {id = "x", what = "speeding", result = "course", sum = 0}) T.wait(60)
  T.ok("the court can order one, whenever", my().course == 7 and H.courseWhy() == nil and (select(2, T.sent("date_add"))).id == "course")
  T.ok("that one costs nothing", H.courseFree() == true)
  T.emit("course_done", {from = "traffic-law", points = 4}) T.wait(60) T.ok("the exercises of Traffic rules settle it as well", my().course == nil and H.courseWhy() == "The next one in 14 days", tostring(H.courseWhy()))
  T.emit("verdict", {id = "x", what = "speeding", result = "course", sum = 0, days = 5}) T.wait(60)
  T.ok("the court's own time counts", my().course == 5)
  day(5) T.ok("not taken: the licence does not count", H.courseFree() == false and H.status("car") == "suspended" and #T.need("wallet").notes() == 1)
  school.course() for _ = 1, 5 do T.wait(320) school.pick(answer(true)) end
  T.wait(60) T.ok("taken: it does again", H.status("car") == "valid" and my().course == nil and (select(2, T.sent("course_done"))).from == "licence")
end)

T.case("what the court and the police decide", function()
  world("earn") my().lic.car = {since = 0, left = 90} my().lic.boat = {since = 0}
  T.emit("licence_set", {suspend = 10, kind = "car", why = "the court"}) T.emit("verdict", {result = "driving_ban", days = 10}) T.wait(1700)
  T.ok("ten days, not twice", H.heldFor("car") == 10 and H.status("boat") == "valid", tostring(H.heldFor("car")))
  day(10) T.emit("verdict", {result = "driving_ban", days = 4}) T.wait(1700) T.ok("a verdict alone counts, too", H.heldFor("car") == 4, tostring(H.heldFor("car")))
  T.emit("licence_set", {suspend = 5, kind = "boat"}) T.wait(60) T.ok("a boat on its own", H.status("boat") == "suspended" and H.status("pilot") == "none")
  T.emit("licence_set", {suspend = 500, kind = "submarine"}) T.emit("licence_set", "rubbish") T.emit("points", {points = "many"}) T.wait(60) T.ok("rubbish does nothing", my().points == 0 and my().hold.submarine == nil)
  T.ok("no test while suspended", school.why("car", "test") == "Suspended for 4 more days", school.why("car", "test"))
end)

-- ---------------------------------------------------------------- the cards
T.case("a licence runs out and is renewed", function()
  world("earn") T.choose("A new licence is valid for", 1) T.need("grant")("car")
  T.ok("14 days when you want it so", my().lic.car.left == 14)
  day(8) local _, words = T.phone("wallet", "class:car") T.ok("not renewed too early", words:find("Renew it", 1, true) ~= nil and (function() for _, it in ipairs((T.phone("wallet", "class:car"))) do if it.text == "Renew it" then return it.why ~= nil end end end)())
  day(3) T.ok("three days before the end a letter", T.told("runs out in 3 days") and (select(2, T.sent("mail"))).subject == "Your licence runs out", T.notices())
  T.ok("the calendar knows the day", (select(2, T.sent("date_add"))).day == S.day() + 3)
  day(3) T.ok("run out", H.status("car") == "expired" and told().kinds.car ~= nil and T.says("Your licence") == "run out", T.says("Your licence"))
  T.ok("no test for that", school.why("car", "test") == "Renew it, there is no test for that")
  H.renew("car") T.wait(60) T.ok("renewed for $25", H.status("car") == "valid" and my().lic.car.left == 14 and vh.cash() == 19975, tostring(vh.cash()))
  W.day = W.day + 9 T.need("calendar")() T.ok("another save is no nine days", my().lic.car.left == 14)
  T.choose("A new licence is valid for", 4) H.renew("car") T.ok("or for ever", my().lic.car.left == nil and told ~= nil)
end)

T.case("a lost card, a provisional paper, a new one", function()
  world("earn") my().lic.car = {since = 0, left = 90}
  T.set("LOSE", 1) T.later(function() T.set("LOSE", 6) end)
  T.emit("player_spawned", {}) T.wait(60) T.ok("a load costs no card", my().card == "here")
  T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(60)
  T.ok("a death can", my().card == "lost" and told().card == "lost" and told().kinds.car == "valid", vh.json.encode(told()))
  local p, words = T.phone("wallet", "lic")
  T.ok("the wallet says how to get a new one", words:find("Order a new card", 1, true) ~= nil, words)
  for _, it in ipairs(p) do if it.text == "Order a new card" then it.on() end end
  T.ok("a paper at once, $40", my().card == "paper" and vh.cash() == 19960 and told() ~= nil)
  day(3) T.ok("the card after three days", my().card == "here")
  T.toggle("The card can get lost", false) T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(60) T.ok("switched off: never", my().card == "here")
  world("have") T.set("LOSE", 1) T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(60) T.ok("nor for whoever had one already", my().card == "here")
end)

T.case("a forged card", function()
  world("earn")
  T.emit("forged", {what = "car"}) T.wait(60)
  T.ok("it is told as what it is", told().forged.car == true and told().kinds.car == "none", vh.json.encode(told()))
  local _, words = T.phone("wallet", "") T.ok("the card in the wallet looks real", words:find("Driving licence; Lucia; valid", 1, true) ~= nil, words)
  _, words = T.phone("wallet", "lic") T.ok("one page further you read the risk", words:find("This card is forged", 1, true) ~= nil, words)
  T.need("wallet").show("car") T.wait(60)
  local _, v = T.sent("paper_shown") T.ok("held out it says valid and forged", v.state == "valid" and v.forged == true and v.kind == "car", vh.json.encode(v))
  T.emit("points", {points = 3}) T.wait(60) T.ok("points go on it like on any other", my().points == 3)
  T.emit("forged_found", {what = "car"}) T.wait(60) T.ok("found: it is gone", not my().fake.car and told().forged.car == false and (select(2, T.sent("mail"))).subject == "A forged paper")
  T.emit("forged", {what = "gun"}) T.emit("forged", {what = "crown"}) T.wait(60) T.ok("a permit, too, and nothing else", my().fake.gun == true and my().fake.crown == nil)
end)

T.case("the gun permit takes a day", function()
  world("earn")
  T.emit("record", {open = 2, warrant = false}) T.wait(60) T.ok("not with open fines", H.gunWhy() == "Pay your fines first", H.gunWhy())
  T.emit("record", {open = 0, warrant = false}) W.stars = 1 T.wait(60) T.ok("not with the police behind you", H.gunWhy() == "Not while the police are after you") W.stars = 0
  H.applyGun() T.ok("$97 and a night", vh.cash() == 19903 and H.status("gun") == "none" and H.gunWhy() == "They are checking your past", tostring(vh.cash()))
  day(1) T.ok("there it is", H.status("gun") == "valid" and told().kinds.gun == "valid")
end)

T.case("fees are bills with Economy, and nothing is given for nothing", function()
  world("earn", {car = CAR}) economy({licence = false}, {cost = 2})
  T.ok("a bill, at its prices", school.theory("car") == true and vh.cash() == 20000 and (select(2, T.sent("bill"))).amount == 40, vh.json.encode((select(2, T.sent("bill")))))
  world("earn", {car = CAR}) T.purse(5, 0)
  T.ok("without Economy it is your wallet, and an empty one buys nothing", school.theory("car") == false and school.quiz() == nil and T.told("not paid"), T.notices())
end)

T.case("alone, without any police mod: a small fine", function()
  world("earn", {car = CAR})
  T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("$150, once a day", vh.cash() == 19850 and T.told("no valid licence"), T.notices())
  T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("not twice", vh.cash() == 19850)
  day(1) T.emit("police_supremacy", {}) T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("never beside Police Supremacy", vh.cash() == 19850)
  T.set("policeAt", -1e9) T.toggle("A fine without other police mods", false) T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("nor when switched off", vh.cash() == 19850)
end)

-- ---------------------------------------------------------------- the wallet
T.case("every page of the wallet, in every state", function()
  local PATHS = {"", "id", "lic", "points", "school", "quiz", "practice", "sheet", "book", "car", "slot:insurance", "slot:bank", "slot:health", "slot:tickets", "class:car", "class:bike", "class:heavy", "class:boat", "class:pilot", "class:gun", "nowhere"}
  for _, c in ipairs(school.book) do PATHS[#PATHS + 1] = "book:" .. c.id end
  local kinds = {row = 1, head = 1, section = 1, text = 1, button = 1, step = 1, bar = 1, chart = 1, card = 1}
  local bad, count = {}, 0
  local function look(state)
    for _, path in ipairs(PATHS) do
      local p = T.phone("wallet", path)
      if type(p) ~= "table" or type(p.title) ~= "string" or #p < 1 or #p > 80 then bad[#bad + 1] = state .. " " .. path else
        count = count + 1
        for _, it in ipairs(p) do
          local text, wide = it.text or "", it.kind == "text"
          if not kinds[it.kind or "row"] or #text < 1 or #text > (wide and 600 or 70) or #(it.sub or "") > 90 or #(it.right or "") > 40 or #(it.why or "") > 80 or #(it.confirm or "") > 200 or #(it.fields or {}) > 8 then bad[#bad + 1] = state .. " " .. path .. ": " .. text:sub(1, 50) end
        end
      end
    end
  end
  world() look("not chosen")
  world("have", {car = CAR}) look("have")
  world("earn", {car = CAR}) look("earn")
  my().lic = {car = {since = 0, left = 2}, bike = {since = 0, left = 0}, boat = {since = 0}} my().points = 11 my().card = "lost" my().fake.gun = true my().probation = 3 my().course = 0 look("much")
  T.ok("nothing is empty, too long or of a kind the phone does not have", #bad == 0, count .. " pages; " .. table.concat(bad, " | "):sub(1, 400))
  T.value("pages of the wallet looked at", count)
  local _, words = T.phone("wallet", "")
  T.ok("what runs out stands on top", words:find("Driving licence: 2 days left", 1, true) ~= nil and words:find("Motorcycle licence: run out", 1, true) ~= nil and words:find("Your licence card is lost", 1, true) ~= nil, words:sub(1, 300))
  T.shot("the wallet on the phone")
end)

T.case("what the other parts know about you", function()
  world("have", {car = {name = "c", key = 0xAB}})
  T.set("asked", -1e9, "=wallet") T.phone("wallet", "") T.wait(60) T.ok("it asks them", (T.sent("docs_ask")) == 1)
  T.phone("wallet", "") T.wait(60) T.ok("not every second", (T.sent("docs_ask")) == 1)
  T.emit("docs", {from = "economy", list = {{id = "account", group = "Money", name = "Account terms", items = {{kind = "card", text = "Account terms", sub = "Lucia", fields = {{"Bank", "Leonida account"}, {"Number", "A-1"}}}, {text = "End it", act = "end"}}},
    {id = "carins", group = "Insurance", name = "Car insurance", items = {{kind = "card", text = "Car insurance"}, "It pays."}}}})
  T.emit("docs", {from = "economy.cars", list = {{id = "car:AB", group = "Vehicles", name = "Registration", items = {{kind = "card", text = "Registration", sub = "Test car"}}}}})
  T.emit("docs", {from = "injuries", list = {{id = "report", group = "Health", name = "Medical report", items = {{kind = "card", text = "Medical report"}}}}})
  T.emit("docs", {from = "city-services", list = {{id = "daypass", group = "Tickets", name = "Day pass", items = {{kind = "card", text = "Day pass"}}}, {id = "broken"}, "rubbish"}}) T.wait(60)
  local _, words = T.phone("wallet", "slot:bank") T.ok("the bank card, without its buttons", words:find("Account terms; Lucia", 1, true) ~= nil and words:find("End it", 1, true) == nil, words)
  _, words = T.phone("wallet", "car") T.ok("the papers of this car", words:find("Registration; Test car", 1, true) ~= nil, words)
  _, words = T.phone("wallet", "slot:health") T.ok("the health card", words:find("Medical report", 1, true) ~= nil, words)
  _, words = T.phone("wallet", "slot:tickets") T.ok("a season ticket", words:find("Day pass", 1, true) ~= nil, words)
  _, words = T.phone("wallet", "") T.ok("one line for each", words:find("Insurance; 1", 1, true) ~= nil and words:find("Papers of this car; in order", 1, true) ~= nil, words)
  for _, g in pairs(T.need("papers", "=wallet")) do g.at = vh.ticks() - 31000 end _, words = T.phone("wallet", "slot:bank") T.ok("who is silent for half a minute has nothing", words:find("comes with Economy", 1, true) ~= nil, words)
end)

T.case("a name of your own, never the one of the computer", function()
  world("have")
  T.ok("the first name of the character", told().name == nil or told().name == "Lucia", tostring(told().name))
  H.rename("  Maria\n del Mar  ") T.wait(60) T.ok("cleaned", my().name == "Maria del Mar" and told().name == "Maria del Mar", tostring(my().name))
  H.rename(string.rep("ñ", 40)) T.ok("not too long, no half character", #my().name <= 28 and utf8.len(my().name) == 14, tostring(#my().name))
  local p = T.phone("wallet", "id") p[4].on() T.ok("picked from the list", my().name == "Alex Rivera", tostring(my().name))
  H.rename("") T.ok("and back", my().name == nil)
end)

T.case("Documents, Browser, Contacts and the morning news", function()
  world("earn") my().lic.car = {since = 0, left = 2}
  T.emit("docs_ask", {}) T.emit("web_ask", {}) T.emit("contacts_ask", {}) T.emit("day_ask", {}) T.wait(100)
  local _, d = T.sent("docs") T.ok("two documents", d.from == "licence" and #d.list == 2 and d.list[2].id == "licence" and d.list[2].items[1].kind == "card", vh.json.encode(d):sub(1, 300))
  local _, w = T.sent("web_site") T.ok("a page in the browser", w.id == "school" and #w.items == 4)
  local _, c = T.sent("contacts") T.ok("a number to call", c.list[1].name == "Driving school")
  local _, l = T.sent("day_line") T.ok("the morning says what runs out", l.text == "runs out in 2 days", l.text)
  local opened T.fakeVh("phone_open", function(app, path) opened = app .. "/" .. path return true end)
  T.emit("web_do", {from = "licence", act = "book"}) T.wait(60) T.ok("a choice there opens the wallet", opened == "wallet/book", tostring(opened))
  T.emit("contact_call", {from = "licence", id = "school", act = "school"}) T.wait(60) T.ok("so does the call", opened == "wallet/school")
  T.toggle("Wallet on the phone", false) T.ok("the app can be taken away", not pcall(T.phone, "wallet", "")) T.toggle("Wallet on the phone", true) T.ok("and comes back", (T.phone("wallet", "")) ~= nil)
end)

T.case("each character has papers of their own, kept in the store", function()
  world("earn") my().points = 0 my().lic.car = {since = 0, left = 20} H.save()
  T.fakeVh("model_name", function() return "Jason" end) T.need("enter")(ME) T.ok("somebody else", T.need("who") == "jason" and my().mode == nil)
  T.fakeVh("model_name", function() return "Lucia" end) T.need("enter")(ME) T.ok("and back, out of the store", T.need("who") == "lucia" and my().mode == "earn" and my().lic.car.left == 20)
  T.fakeVh("model_name", function() return "A dog" end) T.need("enter")(ME) T.ok("a costume is no new person", T.need("who") == "lucia")
  vh.store.delete("who_jason")
end)

T.case("in the game: a real examiner takes a real seat", function()
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local model = vh.find_model("Burrito (burrito)")
  if T.rehearsal or not model then return T.skip("only in the game") end
  local car = vh.spawn_vehicle(model, vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 3.0, y = 6.0, z = 0.5}), 0)
  if not car then return T.skip("no car was made") end
  T.later(function() vh.delete(car) end) T.wait(1200)
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", car, true)
  local q, why = S.person{model = T.need("LOOKS", "=school"), at = {x = at.x + 2.5, y = at.y, z = at.z}, name = "Examiner"}
  T.game("somebody of the office came", q ~= nil, tostring(why))
  if not q then return end
  T.later(function() S.leave(q, "test", "now") end)
  vh.native("PED::SET_PED_INTO_VEHICLE", q.ped, car, 0) T.wait(1500)
  T.game("they sit in the passenger seat", vh.native("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, 0) == q.ped) T.shot("the examiner in the car")
  T.value("the limit of the road here, m/s", vh.native("_UNNAMED::_0x0E2EAF351DD42328", car, false))
  local r, deg = vh.road_near(at) T.value("the next road, m away", r and S.far(r, at) or -1) T.value("its direction, degrees", deg or -1)
end)
