-- Test of Licence and wallet (docs/mod-tests.md): the choice, theory, lessons, the test drive on a road that exists only here, points,
-- suspension, courses, the end of a licence, lost and forged cards, and every page of the wallet. The car, its place and its speed
-- are the test's own, so nothing on the street is touched. Only the last case puts a real examiner into a real car.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local school, S, H = T.need("school"), T.need("S"), T.need("H")
local COUNTER = {red = "PLAYER::_0x1AD78A0216DC5A93", pavement = "PLAYER::_0x67F00F0822E9711A", wrongway = "PLAYER::_0x7BEA0023BBB4007C", hitcar = "PLAYER::_0x344BA8917949F47F", hitped = "PLAYER::_0xA165B007F6008060"}
local W                                            -- the world of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end
local function place() return {x = W.x, y = W.y, z = W.z or 5.0} end
local ASK = {
  GET_PED_IN_VEHICLE_SEAT = function() return not W.passenger and ME or as({name = "somebody else"}) end,
  GET_ENTITY_SPEED = function() return W.speed end, GET_ENTITY_HEADING = function() return W.h end,
  GET_ENTITY_COORDS = place, DOES_ENTITY_EXIST = function(e) return not e.gone end, IS_ENTITY_DEAD = function() return false end,
  _0x0E2EAF351DD42328 = function() return W.road end, GET_ENTITY_HEIGHT_ABOVE_GROUND = function() return W.high or 0.5 end,
  IS_VEHICLE_SEAT_FREE = function() return not W.full end, SET_PED_INTO_VEHICLE = function() W.seated = (W.seated or 0) + 1 end,
  GET_VEHICLE_PED_IS_USING = function() return as(W.car) end, IS_ENTITY_ON_SCREEN = function() return true end,
  IS_ENTITY_IN_WATER = function() return false end, SET_ENTITY_AS_MISSION_ENTITY = function() end, SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = function() end, SET_PED_KEEP_TASK = function() end, TASK_LEAVE_ANY_VEHICLE = function() W.left = true end,
  IS_PED_HUMAN = function() return true end, IS_PED_USING_SCENARIO_HASH = function(e) return e.rod == true end, TASK_FOLLOW_TO_OFFSET_OF_ENTITY = function() W.followed = true end, IS_PED_USING_ANY_SCENARIO = function() return false end, TASK_START_SCENARIO_IN_PLACE_HASH = function() end,
  FREEZE_ENTITY_POSITION = function() end, SET_ENTITY_COLLISION = function() end, SET_ENTITY_HEADING = function() end, SET_ENTITY_COORDS_NO_OFFSET = function() end,      -- the wall of the picture
  CLEAR_PED_TASKS = function() end, TASK_WANDER_STANDARD = function() end,      -- an examiner who is out walks away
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
  T.keep(T.need("cfg")) T.need("cfg").theft = false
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
-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("not chosen yet: it keeps quiet and Economy goes on as before", function()
  world()
  T.emit("licence_ask", {}) T.set("toldAt", -1e9) T.wait(2200)
  T.ok("no answer at all", T.sent("licence") == nil or T.sent("licence") == 0, tostring((T.sent("licence"))))
  T.ok("its page says so", T.says("Your licence") == "not chosen yet" and T.says("Points") == "-", T.says("Your licence"))
  T.emit("points", {points = 3}) T.emit("forged", {what = "car"}) T.emit("licence_set", {suspend = 5}) T.wait(100)
  T.ok("and nothing is counted", my().points == 0 and not my().fake.car and H.heldFor("car") == 0)
end)

panelCase("whoever has one in Economy keeps it without a question", function()
  world()
  my().asked = nil T.set("started", vh.ticks() - 20000)
  economy({licence = true, kind = "car", allowed = true, points = 4, gun = true}, {licences = {car = 3, boat = 4, gun = 5, points = 4, suspended = 0}})
  T.till(4000, function() return my().mode == "have" end) T.wait(100)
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

panelCase("the question, once, on foot and in a quiet moment", function()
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
panelCase("every question is whole and fits", function()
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
  T.ok("fourteen of their own for the air", #data.pilot >= 14, #data.pilot)
  T.value("questions", #data.all + #data.bike + #data.heavy + #data.pilot)
  T.ok("chapters of the book", #school.book >= 10)
end)

local function answer(right)                       -- the place of the right answer, or of a wrong one
  local e = school.quiz().list[school.quiz().at]
  for i, a in ipairs(e.order) do if (a == 1) == right then return i end end
end
local function reply(right) local p = T.phone("wallet", "quiz") T.wait(320) p[2 + answer(right)].on() end
panelCase("the theory test on the phone", function()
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

panelCase("the same questions as panels, and one that waits", function()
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

windowCase("the same questions as windows", function()
  world("earn")
  local function words() return (select(2, T.screen(T.screen() or "none", ""))) or "" end
  local function press(i) local p = T.screen(T.screen() or "none", "") or {} local c = 0 for _, it in ipairs(p) do if it.on and it.kind ~= "bar" then c = c + 1 if c == i then it.on() T.wait(120) return true end end end end
  T.choose("Licence", 1) T.press("Take the theory test") T.wait(100) local s = words() T.shot("theory window")
  T.ok("the first question, no panel", T.panel() == nil and s:find("Question 1 of 10", 1, true) and s:find("Right: 0", 1, true) and s:find("Right ones you need: 8", 1, true) and s:find(school.quiz().list[1].q.q:sub(1, 20), 1, true), s)
  press(answer(false)) T.ok("a wrong one", school.quiz().at == 2 and school.quiz().right == 0) press(answer(true)) s = words() T.shot("theory window 3")
  T.ok("the third one, one right", s:find("Question 3 of 10", 1, true) and s:find("Right: 1", 1, true), s)
  T.screen_close("closed") T.wait(60) T.ok("closed: it waits", school.quiz() ~= nil and T.screen() == nil and T.panel() == nil and T.told("the questions wait for you"), T.notices())
  T.press("Go on with the questions") T.wait(60) T.screen_close("danger") T.ok("danger: the panel asks on", T.panel() ~= nil and T.screen() == nil and school.quiz().at == 3) T.answer(tostring(answer(true))) T.wait(120)
  for _ = 4, 10 do press(answer(true)) end
  T.ok("nine right: passed, and the wrong one is explained", school.result().right == 9 and my().theory.car ~= nil and words():find(school.result().wrong[1].why:sub(1, 30), 1, true) ~= nil, words()) T.shot("theory explained")
  T.screen_close("closed") T.ok("and gone", T.screen() == nil and T.panel() == nil)
  world() T.need("ask")() T.shot("licence first question") T.ok("have it or earn it", words():find("Nothing changes", 1, true) and words():find("Without one you can still drive", 1, true), words()) press(1) T.ok("I have one", my().mode == "have" and T.screen() == nil, my().mode)
end)

-- ---------------------------------------------------------------- driving
local STEP = 250
local function roll(speed, ms, t)                  -- the car drives on its heading for a while; brakes as a car can. t: only until this task is over
  local left = ms or STEP
  while left > 0 and (t == nil or school.run() and school.run().task == t) do                                -- by the time that really passed: a frame is never as long as the one before
    if W.speed < speed then W.speed = speed end
    local gone = vh.ticks() T.wait(50) gone = vh.ticks() - gone
    if W.speed > speed then W.speed = math.max(speed, W.speed - (W.brake or 6) * gone / 1000) end
    W.x, W.y = W.x - math.sin(W.h) * W.speed * gone / 1000, W.y + math.cos(W.h) * W.speed * gone / 1000
    left = left - gone
  end
end
local function task() local r = school.run() return r and r.task end
local function untilTask(id) return T.till(7000, function() return not school.run() or task() ~= nil and task().id == id end) and task() ~= nil and task().id == id end
local function gate(t) W.x, W.y, W.h, W.speed = t.at.x, t.at.y, t.dir, 0.0 end      -- the test's car is there at once
local DO = {
  limit = function(t) roll(20, 1000) t.way = 480 roll(20, 1000) W.brake = 8 roll(0, 3000) W.brake = nil end,
  stop = function(t) gate(t) roll(0, 3600, t) end,
  turn = function() W.h = W.h + math.pi roll(5, 500) roll(0, 500) end,
  brake = function(t) roll(t.want + 0.5, 500) roll(0, 3500, t) end,
  drive = function(t) gate(t) roll(0, 500) end,
  park = function(t) gate(t) roll(0, 2300, t) end,
}
panelCase("the whole test drive, without a mistake", function()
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

panelCase("mistakes are named, the third one ends it", function()
  world("earn", {car = CAR, road = 13.4})
  my().theory.car = 0
  school.start("car", "test") untilTask("limit")
  roll(14.5, 4000) T.ok("a tenth over is let go", #school.run().wrong == 0, T.notices())
  roll(20, 3750) T.ok("three seconds of more are not", #school.run().wrong == 1 and T.told("Too fast for this road") and T.told("Mistake 1 of 3"), T.notices())
  roll(20, 2000) T.ok("named once", #school.run().wrong == 1)
  roll(12, 1500) W.ms.red = 100 roll(12, 750) T.ok("a red light", #school.run().wrong == 2 and T.told("a red light"), T.notices())
  W.ms.red = nil W.ms.pavement = 50 roll(12, 1500) T.ok("a moment on the pavement is nothing", #school.run().wrong == 2)
  for _ = 1, 12 do if school.run() then roll(12, 250) end end      -- the examiner looks every half second to three quarters: it can take 3.5 s in all
  T.ok("two seconds are the third mistake", school.run() == nil and H.status("car") == "none" and T.told("Driving test failed") and T.told("Three mistakes"), T.notices())
  local _, words = T.phone("wallet", "sheet")
  T.ok("all three stand on the sheet", words:find("Too fast for this road", 1, true) and words:find("You are on the pavement", 1, true) and words:find("failed", 1, true) and true, words)
  T.ok("the next one costs again", my().credit.car == nil)
end)

panelCase("against the traffic: only when the road says so, too", function()
  world("earn", {car = CAR, road = 13.4})
  my().theory.car = 0
  school.start("car", "test") untilTask("limit") roll(12, 1500)
  W.ms.wrongway = 100 roll(12, 5000) T.ok("the counter alone, and you drive with the lane: no mistake", #school.run().wrong == 0, T.notices())
  W.ms.wrongway = nil roll(12, 750) T.fakeVh("road_near", function(v) return {x = 0.0, y = v.y, z = 5.0}, 180.0 end)
  W.ms.wrongway = 100 roll(12, 5000) T.ok("the lane runs against you as well: a mistake", #school.run().wrong == 1 and T.told("against the traffic"), T.notices())
end)

panelCase("what ends a test at once, and what is nobody's fault", function()
  world("earn", {car = CAR})
  my().theory.car = 0
  local function begin(ms) W.speed, W.stars, W.mission, W.ms = 0.0, 0, false, {} W.car = CAR T.wait(300) T.mark() school.start("car", "test") untilTask("limit") roll(20, ms or 250) end
  begin(750) W.speed = 8.0 T.wait(300) T.ok("a crash", school.run() == nil and T.told("That was a crash"), T.notices())
  begin() W.ms.hitped = 10 T.till(3000, function() return school.run() == nil end) T.ok("somebody hit", school.run() == nil and T.told("You have hit somebody"), T.notices())
  begin() W.stars = 1 T.wait(300) T.ok("the police", school.run() == nil and T.told("The police are after you"), T.notices())
  begin() W.car = nil T.wait(300) T.ok("out of the car", school.run() == nil and T.told("You left the vehicle") and not my().credit.car, T.notices())
  begin(750) W.brake = 9.5 roll(0, 2600) T.ok("a full stop is no crash", school.run() ~= nil, T.notices()) W.brake = nil
  W.mission = true T.wait(300) T.ok("a mission breaks it off, the next one is free", school.run() == nil and my().credit.car == true and T.told("The next one is free"), T.notices())
  local cash = vh.cash()
  begin() T.ok("free indeed", vh.cash() == cash and my().credit.car == nil)
  T.emit("player_spawned", {}) T.wait(100) T.ok("a load breaks it off, too", school.run() == nil and my().credit.car == true)
  begin() T.emit("stop_state", {id = "s1", state = "coming"}) T.wait(100) T.ok("an officer on the way does not", school.run() ~= nil)
  T.emit("stop_state", {id = "s1", state = "talk"}) T.wait(100) T.ok("one at the window does", school.run() == nil and my().credit.car == true and T.told("An officer has stopped you"), T.notices())
  my().credit.car = nil W.noRoad = true T.mark() W.speed = 0.0
  school.start("car", "test") untilTask("limit") DO.limit(task()) T.ok("no road for the places: broken off by itself", T.till(20000, function() if task() and DO[task().id] then DO[task().id](task()) end return not school.run() end) and my().credit.car == true and T.told("too few roads"), T.notices())
end)

panelCase("lessons: one task, nobody fails", function()
  world("earn", {car = CAR})
  T.choose("Lesson", 4) T.press("Take this lesson") untilTask("brake")
  T.ok("without the theory, for $25", vh.cash() == 19975 and task() ~= nil and T.says("Now") == "a lesson", T.says("Now"))
  roll(13, 500) W.brake = 10.5 roll(0, 1900) W.brake = nil
  T.ok("braked too hard is said", T.told("You braked too hard"), T.notices())
  T.ok("the lesson is over", T.till(5000, function() return not school.run() end) and not my().lessons["car.brake"])
  school.start("car", "lesson", "brake") untilTask("brake") DO.brake(task())
  T.ok("and once more, well", T.till(5000, function() return not school.run() end) and my().lessons["car.brake"] == true and T.told("You can do this one"), T.notices())
  school.start("car", "lesson", "park") untilTask("park")
  local t = task()
  gate(t) W.x = W.x + 2.0 roll(0, 1000) T.ok("beside the box is not in it", task() ~= nil and not task().inside)
  gate(t) W.h = W.h + math.rad(40) roll(0, 1000) T.ok("nor across it", task() ~= nil and not task().inside)
  gate(t) W.h = W.h + math.pi roll(0, 2250) T.ok("backwards is", T.till(5000, function() return not school.run() end) and my().lessons["car.park"] == true, T.notices())
  school.start("car", "lesson", "stop") untilTask("stop") gate(task()) roll(0, 1500)
  T.press("Stop the test or the lesson") T.ok("stopped by you", school.run() == nil and T.task("licence") == nil)
  W.noPeople = true school.start("car", "lesson", "turn")
  T.ok("without an examiner it goes on all the same", untilTask("turn") and school.run().seat == nil) DO.turn()
  T.ok("turned round", T.till(5000, function() return not school.run() end) and my().lessons["car.turn"] == true, T.notices())
  W.speed = 0.0 W.noPeople = nil W.seated = nil T.toggle("An examiner sits beside you", false) school.start("car", "lesson", "limit") untilTask("limit")
  T.ok("nor when you want none", W.seated == nil)
end)

panelCase("boat, aircraft, motorcycle, lorry: each its own", function()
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
end)

-- The way through the air: how high above the start, how fast, for how long.
local function fly(speed, z, ms)
  local from, all, flown = W.z or 5.0, ms or 1000, 0
  W.speed = speed
  while flown < all do
    local gone = vh.ticks() T.wait(50) gone = vh.ticks() - gone
    flown = flown + gone
    W.z = from + (z - from) * math.min(1, flown / all)
    W.x, W.y = W.x - math.sin(W.h) * speed * gone / 1000, W.y + math.cos(W.h) * speed * gone / 1000
  end
end
panelCase("the pilot licence: ten questions, up, round and down again", function()
  world("earn", {names = {[5] = "Maverick (maverick)"}})
  W.car = {name = "v5", key = 5}
  T.ok("the theory first", school.why("pilot", "test") == "Pass the theory first", school.why("pilot", "test"))
  local _, words = T.phone("wallet", "class:pilot") T.ok("the wallet offers it", words:find("Take the theory test", 1, true) ~= nil and words:find("Take the flight test", 1, true) ~= nil and words:find("Hold your height", 1, true) ~= nil, words)
  T.ok("it begins", school.theory("pilot") == true)
  local own = true for _, e in ipairs(school.quiz().list) do own = own and e.q.topic == "air" end
  T.ok("ten questions, all about flying", own and #school.quiz().list == 10)
  for i = 1, 10 do reply(i > 2) end
  T.ok("eight right", my().theory.pilot ~= nil and T.told("Now for the flight test"), T.notices())
  W.high = 60 T.ok("not in the air", school.why("pilot", "test") == "Land first", school.why("pilot", "test")) W.high = nil
  W.speed = 9 T.ok("nor while it rolls", school.why("pilot", "test") == "Stand still first") W.speed = 0
  T.mark() school.start("pilot", "test") T.ok("take off first", untilTask("takeoff"))
  T.wait(260) local _, l = T.task("licence") T.ok("the line says so", l and l.left == "Flight test, 1 of 5" and l.mid == "Take off", l and l.left)
  fly(40, 5, 1200) T.ok("rolling is not flying", task() ~= nil and task().id == "takeoff")
  fly(40, 25, 1000) T.ok("up", untilTask("climb")) T.shot("the flight test")
  fly(45, 110, 3000) T.ok("high enough", untilTask("level"))
  fly(45, 112, 3600) fly(45, 160, 1000) T.ok("a jump of 50 m: the seconds begin anew", task() ~= nil and (task().held or 99) < 3, task() and task().held)
  fly(45, 160, 1000) task().held = 17 fly(45, 160, 3000) T.ok("twenty seconds at one height", untilTask("back"))
  fly(45, 150, 500) W.h = W.h + math.pi / 2 fly(45, 150, 500) T.ok("a quarter is no turn", task() ~= nil and task().id == "back") W.h = W.h + math.pi / 2 fly(45, 150, 500)
  T.ok("round", untilTask("land"))
  W.x, W.y = 5000, 0 for v = 42, 2, -4 do W.speed = v T.wait(250) end W.speed, W.z = 0, 8 T.till(4000, function() return task() and task().say:find("not where", 1, true) ~= nil end) T.ok("down somewhere else does not count", task() ~= nil and task().id == "land" and task().say == "Down, but not where you took off", task() and task().say)
  W.x, W.y = 100, 300 for v = 4, 20, 4 do W.speed, W.z = v, 20 T.wait(250) end fly(20, 6, 2000) W.speed = 16 T.wait(250) W.speed = 12 T.wait(250) W.speed = 8 T.wait(250) W.speed = 4 T.wait(250) W.speed = 0
  T.ok("landed at home: the pilot licence", T.till(6000, function() return not school.run() end) and H.status("pilot") == "valid" and T.told("Flight test passed"), T.notices())
  local _, sheet = T.phone("wallet", "sheet") T.ok("the sheet names all five", sheet:find("Turn round in the air", 1, true) ~= nil and sheet:find("Land", 1, true) ~= nil, sheet)
end)
panelCase("a flight that does not end well", function()
  world("earn", {names = {[5] = "Maverick (maverick)"}}) W.car = {name = "v5", key = 5} my().theory.pilot = 0
  school.start("pilot", "test") untilTask("takeoff") T.wait(1000) task().till = vh.ticks() - 1 T.wait(600)
  T.ok("whoever does not take off has failed", school.run() == nil and T.told("Take off: Out of time"), T.notices())
  T.mark() school.start("pilot", "test") untilTask("takeoff") fly(40, 30, 2000) W.speed = 5 T.wait(300)
  T.ok("a crash ends it", school.run() == nil and T.told("That was a crash") and T.told("Flight test failed"), T.notices())
  W.speed, W.z = 0, 5.0 T.wait(300) T.mark()
  T.ok("a lesson begins with the take-off", school.start("pilot", "lesson", "back") == true and #school.run().plan == 2 and untilTask("takeoff"))
  fly(40, 40, 1500) T.ok("then what you chose", untilTask("back")) fly(40, 40, 500) W.h = W.h + math.pi fly(40, 40, 500)
  T.ok("and it is noted", T.till(4000, function() return not school.run() end) and my().lessons["pilot.back"] == true, T.notices())
end)

-- ---------------------------------------------------------------- points
panelCase("points, probation, suspension, and the way back", function()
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

panelCase("a driving course", function()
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

panelCase("what the court and the police decide", function()
  world("earn") my().lic.car = {since = 0, left = 90} my().lic.boat = {since = 0}
  T.emit("licence_set", {suspend = 10, kind = "car", why = "the court"}) T.emit("verdict", {result = "driving_ban", days = 10}) T.wait(1700)
  T.ok("ten days, not twice", H.heldFor("car") == 10 and H.status("boat") == "valid", tostring(H.heldFor("car")))
  day(10) T.emit("verdict", {result = "driving_ban", days = 4}) T.wait(1700) T.ok("a verdict alone counts, too", H.heldFor("car") == 4, tostring(H.heldFor("car")))
  T.emit("licence_set", {suspend = 5, kind = "boat"}) T.wait(60) T.ok("a boat on its own", H.status("boat") == "suspended" and H.status("pilot") == "none")
  T.emit("licence_set", {suspend = 500, kind = "submarine"}) T.emit("licence_set", "rubbish") T.emit("points", {points = "many"}) T.wait(60) T.ok("rubbish does nothing", my().points == 0 and my().hold.submarine == nil)
  T.ok("no test while suspended", school.why("car", "test") == "Suspended for 4 more days", school.why("car", "test"))
end)

-- ---------------------------------------------------------------- the cards
panelCase("a licence runs out and is renewed", function()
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

panelCase("a lost card, a provisional paper, a new one", function()
  world("earn") my().lic.car = {since = 0, left = 90}
  T.set("LOSE", 1) T.later(function() T.set("LOSE", 6) end)
  T.emit("player_spawned", {}) T.wait(60) T.ok("a load costs no card", my().card == "here")
  T.emit("player_died", {}) T.emit("player_spawned", {why = "load"}) T.wait(60) T.ok("nor does a save you load while you lie dead", my().card == "here", my().card)
  T.emit("player_died", {}) T.emit("player_spawned", {why = "death"}) T.wait(60)
  T.ok("a death can", my().card == "lost" and told().card == "lost" and told().kinds.car == "valid", vh.json.encode(told()))
  local p, words = T.phone("wallet", "lic")
  T.ok("the wallet says how to get a new one", words:find("Order a new card", 1, true) ~= nil, words)
  for _, it in ipairs(p) do if it.text == "Order a new card" then it.on() end end
  T.ok("a paper at once, $40", my().card == "paper" and vh.cash() == 19960 and told() ~= nil)
  day(3) T.ok("the card after three days", my().card == "here")
  T.toggle("The card can get lost", false) T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(60) T.ok("switched off: never", my().card == "here")
  world("have") T.set("LOSE", 1) T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(60) T.ok("nor for whoever had one already", my().card == "here")
end)

panelCase("a forged card", function()
  world("earn")
  T.emit("forged", {what = "car"}) T.wait(60)
  T.ok("it is told as what it is", told().forged.car == true and told().kinds.car == "none", vh.json.encode(told()))
  local _, words = T.phone("wallet", "") T.ok("your own wallet says what it is", words:find("Driving licence; Lucia; forged", 1, true) ~= nil, words)
  _, words = T.phone("wallet", "lic") T.ok("one page further you read the risk", words:find("This card is forged", 1, true) ~= nil, words)
  T.need("wallet").show("car") T.wait(60)
  local _, v = T.sent("paper_shown") T.ok("held out it says valid and forged", v.state == "valid" and v.forged == true and v.kind == "car", vh.json.encode(v))
  T.emit("points", {points = 3}) T.wait(60) T.ok("points go on it like on any other", my().points == 3)
  T.emit("forged_found", {what = "car"}) T.wait(60) T.ok("found: it is gone", not my().fake.car and told().forged.car == false and (select(2, T.sent("mail"))).subject == "A forged paper")
  T.emit("forged", {what = "gun"}) T.emit("forged", {what = "crown"}) T.wait(60) T.ok("a permit, too, and nothing else", my().fake.gun == true and my().fake.crown == nil)
end)

panelCase("the gun permit takes a day", function()
  world("earn")
  T.emit("record", {open = 2, warrant = false}) T.wait(60) T.ok("not with open fines", H.gunWhy() == "Pay your fines first", H.gunWhy())
  T.emit("record", {open = 0, warrant = false}) W.stars = 1 T.wait(60) T.ok("not with the police behind you", H.gunWhy() == "Not while the police are after you") W.stars = 0
  H.applyGun() T.ok("$97 and a night", vh.cash() == 19903 and H.status("gun") == "none" and H.gunWhy() == "They are checking your past", tostring(vh.cash()))
  day(1) T.ok("there it is", H.status("gun") == "valid" and told().kinds.gun == "valid")
end)

panelCase("a conviction and probation close the gun permit", function()
  world("earn")
  local function says(r, wanted, what) r.open = r.open or 0 T.emit("record", r) T.wait(60) T.ok(what, H.gunWhy() == wanted, tostring((H.gunWhy()))) end
  says({convicted = {what = "robbery", grade = 3, days = 12, violent = true}}, "Convicted: robbery. 12 more days", "a severe matter: the reason and the days")
  says({convicted = {what = "theft", grade = 2, days = 1}}, "Convicted: theft. 1 more day", "a middle one, too")
  says({convicted = {what = "a punch", grade = 1, days = 3, violent = true}}, "Convicted: a punch. 3 more days", "a small one with violence")
  says({convicted = {what = "speeding", grade = 1, days = 3}}, nil, "a small one without violence does not count")
  says({probation = 4}, "On probation: 4 more days", "on probation")
  says({who = "jason", convicted = {what = "robbery", grade = 3, days = 12}}, nil, "what Jason did is not hers")
  says({}, nil, "nothing left: open again")
  says({who = "lucia", convicted = {what = "robbery", grade = 3, days = 12}}, "Convicted: robbery. 12 more days", "what she did is")
  H.applyGun() T.ok("no fee for nothing", vh.cash() == 20000 and T.told("Convicted: robbery"), T.notices())
  says({}, nil, "clean") H.applyGun()
  T.emit("record", {open = 0, convicted = {what = "robbery", grade = 3, days = 12}}) T.wait(60) day(2)
  local _, words = T.phone("wallet", "class:gun") T.ok("found guilty in that night: the check waits and says why", my().gunDays == 1 and H.status("gun") == "none" and words:find("The check waits", 1, true) ~= nil and words:find("Convicted: robbery", 1, true) ~= nil, words)
  T.emit("record", {open = 0}) T.wait(60) day(1) T.ok("then it goes on, and the fee was not for nothing", H.status("gun") == "valid" and vh.cash() == 19903, tostring(vh.cash()))
end)

panelCase("the gun permit is withdrawn", function()
  world("have") T.ok("there is one", H.status("gun") == "valid")
  T.emit("licence_set", {suspend = 5, kind = "gun", why = "robbery"}) T.wait(60)
  T.ok("the others hear it", told().kinds.gun == "suspended" and told().kinds.car == "valid" and told().permit.hold == 5 and told().permit.who == "lucia", vh.json.encode(told()))
  local c, m = T.sent("mail") T.ok("one letter with the reason and the end", c == 1 and m.subject == "Your gun permit is withdrawn" and m.text:find("Robbery", 1, true) ~= nil and m.text:find("5 days", 1, true) ~= nil and m.path == "class:gun", m and m.text)
  local _, words = T.phone("wallet", "class:gun") T.ok("the wallet: days left and the reason", words:find("withdrawn, 5 days", 1, true) ~= nil and words:find("Reason: Robbery", 1, true) ~= nil and words:find("Apply for it", 1, true) == nil, words)
  _, words = T.phone("wallet", "") T.ok("and on top of the first page", words:find("Gun permit: withdrawn for 5 days", 1, true) ~= nil, words) T.shot("the gun permit withdrawn")
  T.emit("licence_set", {suspend = 5, kind = "gun", why = "robbery"}) T.emit("licence_set", {suspend = 3, kind = "gun"}) T.wait(60) T.ok("told twice: one letter, the longer time", T.sent("mail") == 1 and H.heldFor("gun") == 5, tostring(H.heldFor("gun")))
  T.press("I have a licence already") T.ok("choosing again gives it back to nobody", H.status("gun") == "suspended" and H.heldFor("gun") == 5, H.status("gun"))
  T.emit("forged", {what = "gun"}) T.wait(60) T.ok("a forged one can be shown meanwhile", told().forged.gun == true and told().kinds.gun == "suspended")
  day(4) T.ok("one day left", H.status("gun") == "suspended" and H.heldFor("gun") == 1, tostring(H.heldFor("gun")))
  T.mark() day(1) T.ok("over: valid again without a new application, the forged one is not needed", H.status("gun") == "valid" and not my().fake.gun and vh.cash() == 20000 and T.told("gun permit counts again") and (select(2, T.sent("mail"))).subject == "Your gun permit counts again", T.notices())
  world("earn") T.emit("licence_set", {suspend = 3, kind = "gun", why = "assault"}) T.wait(60)
  T.ok("without one: no letter, but nobody gives one so long", T.sent("mail") == 0 and H.status("gun") == "none" and H.gunWhy() == "Withdrawn for 3 days", tostring((H.gunWhy())))
  day(3) T.ok("then it can be applied for", H.gunWhy() == nil, tostring((H.gunWhy())))
  T.emit("licence_set", {suspend = 9, kind = "gun"}) T.emit("verdict", {result = "driving_ban", days = 4}) my().lic.car = {since = 0} T.till(5000, function() return H.heldFor("car") == 4 end) T.ok("it does not hide a driving ban", H.heldFor("car") == 4, tostring(H.heldFor("car")))
end)

-- Two parts, one permit: Economy itself runs beside this one.
local ECO = "=economy"
local function eco() return T.need("my", ECO) end
local function hers() T.till(5000, function() return T.get("my", ECO) ~= nil end) T.set("whose", "lucia", ECO) end      -- the stand-in here is Lucia
local function meet() T.need("tell")() T.need("say", ECO)() T.wait(120) T.need("tell")() T.need("say", ECO)() T.wait(120) end
local function both(what) local a, b = T.need("permit")(), T.need("permit", ECO)() T.ok(what, a.have == b.have and a.fake == b.fake and a.check == b.check and a.hold == b.hold and a.why == b.why, vh.json.encode(a) .. " " .. vh.json.encode(b)) return a end
panelCase("permits from before are put together, none is lost", function()
  world("earn") T.part("economy") hers()
  local function old(l, e)                         -- as the two parts had stored it before: without a count
    my().gunVer, my().lic.gun, my().fake.gun, my().gunDays, my().hold.gun, my().gunNote = nil, l.have and {since = 0} or nil, l.fake, l.check or 0, nil, nil
    eco().gunVer, eco().since.gun, eco().fake.gun, eco().gunDays, eco().gunHold, eco().gunNote, eco().gunReal = nil, (e.have or e.fake) and 0 or nil, e.fake, e.check or 0, nil, nil, nil
    meet()
  end
  old({}, {have = true}) T.ok("Economy's permit", both("the same in both 1").have)
  old({have = true}, {}) T.ok("the wallet's", both("the same in both 2").have)
  old({}, {check = 1}) T.ok("a check that runs in Economy", both("the same in both 3").check == 1) day(1) T.ok("it ends in the wallet, without a second fee", H.status("gun") == "valid" and vh.cash() == 20000, H.status("gun"))
  old({check = 1}, {have = true}) T.ok("a check here, a permit there: the permit", both("the same in both 4").have and my().gunDays == 0)
  old({have = true}, {fake = true}) T.ok("a real one beats a forged one", both("the same in both 5").have and not my().fake.gun)
  old({}, {fake = true}) T.ok("a forged one stays forged", both("the same in both 6").fake and H.status("gun") == "none")
  T.mark() T.emit("forged_found", {what = "gun"}) T.wait(120) meet() T.ok("found out: gone in both, one letter", T.need("P").empty(both("the same in both 7")) and T.sent("mail") == 1 and select(2, T.sent("mail")).subject == "A forged paper", tostring(T.sent("mail")))
  T.set("whose", "jason", ECO) eco().gunVer, eco().since.gun = nil, 1 meet() T.ok("Jason's permit is not Lucia's", H.status("gun") == "none", H.status("gun"))
end)

panelCase("fees are bills with Economy, and nothing is given for nothing", function()
  world("earn", {car = CAR}) economy({licence = false}, {cost = 2})
  T.ok("a bill, at its prices", school.theory("car") == true and vh.cash() == 20000 and (select(2, T.sent("bill"))).amount == 40, vh.json.encode((select(2, T.sent("bill")))))
  world("earn", {car = CAR}) T.purse(5, 0)
  T.ok("without Economy it is your wallet, and an empty one buys nothing", school.theory("car") == false and school.quiz() == nil and T.told("not paid"), T.notices())
end)

panelCase("alone, without any police mod: a small fine", function()
  world("earn", {car = CAR})
  T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("$150, once a day", vh.cash() == 19850 and T.told("no valid licence"), T.notices())
  T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("not twice", vh.cash() == 19850)
  day(1) T.emit("police_supremacy", {}) T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("never beside Police Supremacy", vh.cash() == 19850)
  T.set("policeAt", -1e9) T.toggle("A fine without other police mods", false) T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.ok("nor when switched off", vh.cash() == 19850)
end)

-- ---------------------------------------------------------------- the wallet
panelCase("every page of the wallet, in every state", function()
  local PATHS = {"", "id", "lic", "passport", "fishing", "hunting", "points", "school", "quiz", "practice", "sheet", "book", "car", "slot:insurance", "slot:bank", "slot:health", "slot:tickets", "class:car", "class:bike", "class:heavy", "class:boat", "class:pilot", "class:gun", "practice:pilot", "nowhere"}
  for _, c in ipairs(school.book) do PATHS[#PATHS + 1] = "book:" .. c.id end
  local kinds = {row = 1, head = 1, section = 1, text = 1, button = 1, step = 1, bar = 1, chart = 1, card = 1, input = 1}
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
  if vh.has("phone_call") then
    local field for _, it in ipairs(T.phone("wallet", "id")) do if it.kind == "input" then field = it end end
    local was = my().name T.ok("the name is written in the phone", field ~= nil and field.max == 28 and (field.value or "") == (was or ""), field and field.value) if field then field.on("  Kit Moreno ") T.ok("and stands on the papers", my().name == "Kit Moreno", tostring(my().name)) field.on(was or "") end
  end
  local _, words = T.phone("wallet", "")
  T.ok("what runs out stands on top", words:find("Driving licence: 2 days left", 1, true) ~= nil and words:find("Motorcycle licence: run out", 1, true) ~= nil and words:find("Your licence card is lost", 1, true) ~= nil, words:sub(1, 300))
  T.shot("the wallet on the phone")
end)

panelCase("what the other parts know about you", function()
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

panelCase("a name of your own, never the one of the computer", function()
  world("have")
  T.ok("the first name of the character", told().name == nil or told().name == "Lucia", tostring(told().name))
  H.rename("  Maria\n del Mar  ") T.wait(60) T.ok("cleaned", my().name == "Maria del Mar" and told().name == "Maria del Mar", tostring(my().name))
  H.rename(string.rep("ñ", 40)) T.ok("not too long, no half character", #my().name <= 28 and utf8.len(my().name) == 14, tostring(#my().name))
  for _, it in ipairs(T.phone("wallet", "id")) do if it.text == "Alex Rivera" and it.on then it.on() break end end T.ok("picked from the list", my().name == "Alex Rivera", tostring(my().name))
  H.rename("") T.ok("and back", my().name == nil)
end)

panelCase("Documents, Browser, Contacts and the morning news", function()
  world("earn") my().lic.car = {since = 0, left = 2}
  T.emit("docs_ask", {}) T.emit("web_ask", {}) T.emit("contacts_ask", {}) T.emit("day_ask", {}) T.wait(100)
  local _, d = T.sent("docs") T.ok("two documents and the citizen file", d.from == "licence" and #d.list == 3 and d.list[2].id == "licence" and d.list[2].items[1].kind == "card" and d.list[3].id == "file", vh.json.encode(d):sub(1, 300))
  local _, w = T.sent("web_site") T.ok("a page in the browser", w.id == "school" and #w.items == 4)
  local _, c = T.sent("contacts") T.ok("a number to call", c.list[1].name == "Driving school")
  local _, l = T.sent("day_line") T.ok("the morning says what runs out", l.text == "runs out in 2 days", l.text)
  local opened T.fakeVh("phone_open", function(app, path) opened = app .. "/" .. path return true end)
  T.emit("web_do", {from = "licence", act = "book"}) T.wait(60) T.ok("a choice there opens the wallet", opened == "wallet/book", tostring(opened))
  T.emit("contact_call", {from = "licence", id = "school", act = "school"}) T.wait(60) T.ok("so does the call", opened == "wallet/school")
  T.toggle("Wallet on the phone", false) T.ok("the app can be taken away", not pcall(T.phone, "wallet", "")) T.toggle("Wallet on the phone", true) T.ok("and comes back", (T.phone("wallet", "")) ~= nil)
end)

panelCase("each character has papers of their own, kept in the store", function()
  world("earn") my().points = 0 my().lic.car = {since = 0, left = 20} H.save()
  T.fakeVh("model_name", function() return "Jason" end) T.need("enter")(ME) T.ok("somebody else", T.need("who") == "jason" and my().mode == nil)
  T.fakeVh("model_name", function() return "Lucia" end) T.need("enter")(ME) T.ok("and back, out of the store", T.need("who") == "lucia" and my().mode == "earn" and my().lic.car.left == 20)
  T.fakeVh("model_name", function() return "A dog" end) T.need("enter")(ME) T.ok("a costume is no new person", T.need("who") == "lucia")
  vh.store.delete("who_jason")
end)

panelCase("in the game: a real examiner takes a real seat", function()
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

-- ---------------------------------------------------------------- the citizen file
panelCase("the citizen file says what the others say, and leaves out what nobody says", function()
  world("have")
  local C = T.need("H").citizen
  C.forget()
  T.set("askedAt", -1e9, "=citizen") T.set("nextVouch", -1e9, "=citizen")
  local h = T.need("heard", "=citizen") for k in pairs(h) do h[k] = nil end
  local function page()                             -- with the lines of the card, which T.phone leaves out
    local p, w = T.phone("wallet", "file")
    for _, it in ipairs(p) do for _, f in ipairs(it.fields or {}) do w = w .. "; " .. f[1] .. ": " .. f[2] end end
    return w
  end
  local words = page()
  T.ok("alone: name and licences, no empty lines", words:find("Name", 1, true) ~= nil and words:find("Register", 1, true) == nil and words:find("Credit", 1, true) == nil and words:find("Address", 1, true) == nil, words:sub(1, 400))
  T.wait(60)
  T.ok("it asks the register, the people and what is open", T.sent("register_ask") >= 1 and T.sent("vouch_ask") >= 1 and T.sent("may_ask") >= 5, tostring(T.sent("may_ask")))
  local day = S.day()
  T.emit("address", {from = "home", name = "Starlet Motel", area = "South Beach"}) T.emit("work", {reliability = 64, ranks = {}}) T.emit("job_over", {from = "taxi", title = "Taxi fares", pay = 100, good = true}) T.emit("economy", {score = 655, cost = 1, pay = 1})
  T.emit("register", {from = "police-supremacy", who = "lucia", entries = {{id = "a", what = "a brawl", level = "conviction", grade = 2, day = day, till = day + 6, state = "runs"}, {id = "b", what = "speeding", level = "record", grade = 1, day = day, till = day + 3, state = "paid"}}, worst = 2, convictions = 1, open = 0, clean_days = 3, standing = 51})
  T.emit("may", {id = "file:guard", ok = false, why = "Convicted: a brawl. 6 days to go", help = "What you can do stands in Documents, Register"}) T.emit("may", {id = "file:road", ok = true})
  T.emit("vouch", {id = "file:people", list = {{name = "Alma", from = "friends", trust = 80}, {name = "Alma", from = "friends"}, {name = "Mr Grant", from = "work"}, 5}}) T.wait(100)
  words = page()
  for _, x in ipairs({"Starlet Motel, South Beach", "Taxi fares", "64 of 100", "655", "51 of 100", "A brawl", "6 days", "Alma", "Mr Grant", "Drive a car", "Guard work", "Convicted: a brawl"}) do T.ok("it says: " .. x, words:find(x, 1, true) ~= nil, words:sub(1, 900)) end
  T.ok("Alma counts once", #C.people() == 2, #C.people())
  T.emit("docs_ask", {}) T.wait(60) local _, d = T.sent("docs") local f = d.list[#d.list]
  T.ok("the same as a document", f.id == "file" and #f.items > 8, f.id)
  T.emit("register", {from = "police-supremacy", who = "jason", entries = {}, worst = 0, convictions = 0, open = 0, clean_days = 40, standing = 90}) T.wait(60) words = page()
  T.ok("the register of the other one is not shown as yours", words:find("90 of 100", 1, true) == nil, words:sub(1, 300))
  T.ok("no gun ban, no line", words:find("Gun ban", 1, true) == nil)
  T.emit("gun_law", {mode = "consequences", classes = {}, ban = {till = "good", why = "killing an officer"}}) T.wait(60) T.ok("a ban for good says how it ends", page():find("Gun ban; until a pardon", 1, true) ~= nil, page():sub(1, 400))
  T.emit("gun_law", {mode = "consequences", classes = {}, ban = {till = 20, left = 9, why = "a robbery"}}) T.wait(60) T.ok("and one with days counts them", page():find("Gun ban; 9 days", 1, true) ~= nil)
  T.shot("citizen-file")
end)

-- ---------------------------------------------------------------- the papers of the offices
local P, F = H.papers, H.water
local function row(path, text) for _, it in ipairs(T.phone("wallet", path)) do if it.text == text and it.on then return it end end end
local function field(card, name) for _, f in ipairs(card and card.fields or {}) do if f[1] == name then return f[2] end end end
panelCase("one list of states for every card", function()
  world("have")
  local want = {{{}, "valid"}, {{left = 3}, "runs out soon"}, {{left = 0}, "run out"}, {{hold = 2, left = 9}, "withdrawn"}, {{card = "lost"}, "lost"}, {{card = "paper"}, "provisional"}, {{forged = true}, "forged"}, {{blocked = true}, "blocked"}, {{making = 2}, "being made"}, {nil, "none"}}
  for i = 1, 10 do local w = want[i] local c if i < 10 then c = w[1] end local _, word = P.state(c) T.ok("a card: " .. (w[2] or "none"), word == (w[2] or "none"), word) end
  my().lic.car.left = 2 T.ok("the driving licence says it like the others", T.phone("wallet", "lic")[1].right == "runs out soon") my().lic.car.left = nil
  my().card = "paper" T.ok("provisional", T.phone("wallet", "lic")[1].right == "provisional") my().card = "lost" T.ok("lost", T.phone("wallet", "lic")[1].right == "lost") my().card = "here"
  my().hold.road = 4 T.ok("withdrawn", T.phone("wallet", "lic")[1].right == "withdrawn") my().hold.road = nil
end)
panelCase("an identity card with everything on it", function()
  world("have")
  T.ok("a day has its date", P.date(S.day()) == "5 Jan 2026", P.date(S.day()))
  local wrong = 0 for d = 0, 1500 do T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 1 + d % 28) T.fake("CLOCK::GET_CLOCK_MONTH", d // 28 % 12) T.fake("CLOCK::GET_CLOCK_YEAR", 2023 + d // 336)
    if P.date(S.day()) ~= string.format("%d %s %d", 1 + d % 28, ({"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"})[d // 28 % 12 + 1], 2023 + d // 336) then wrong = wrong + 1 end end
  T.ok("every date there and back", wrong == 0, wrong)
  T.fake("CLOCK::GET_CLOCK_YEAR", 1970) T.fake("CLOCK::GET_CLOCK_MONTH", 3) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 15)
  T.ok("the game counts from 1970: 2026 is written, and you were born in this age", P.date(S.day()) == "15 Apr 2026" and P.date(S.day() - 30 * 365):find(" 1996$") ~= nil, P.date(S.day()) .. ", " .. P.date(S.day() - 30 * 365))
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return W.day end)
  H.rename("Alex Rivera") local card = T.phone("wallet", "id")[1]
  local all = {} for _, f in ipairs(card.fields) do all[#all + 1] = f[1] .. ": " .. f[2] end
  T.ok("eight lines, a place for a face, valid", #card.fields == 8 and (card.face == true or card.face == "lucia") and card.right == "valid" and card.sub == "Alex Rivera", table.concat(all, ", "))
  T.ok("the signature", field(card, "Signature") == "A. Rivera", field(card, "Signature")) T.ok("no home yet", field(card, "Address") == "no fixed address")
  local year = tonumber(field(card, "Born"):match("%d+$")) T.ok("grown up", 2026 - year >= 25 and 2026 - year <= 38, year)
  local born = field(card, "Born") T.ok("the same tomorrow", (function() day() return field(T.phone("wallet", "id")[1], "Born") end)() == born) row("id", "Date of birth").on() T.ok("another one if you like", field(T.phone("wallet", "id")[1], "Born") ~= born)
  T.emit("address", {from = "home", name = "Starlet Motel", area = "South Beach"}) T.wait(60) T.ok("your home", P.address() == "Starlet Motel, South Beach", P.address())
  T.emit("docs", {from = "city-services", list = {{id = "address", name = "Proof of address", sub = "Beach flat", items = {}}}}) T.wait(60) T.ok("what the town hall has written down comes first", P.address() == "Beach flat", P.address())
  T.emit("docs", {from = "city-services", list = {}}) T.wait(60) T.ok("and back", P.address() == "Starlet Motel, South Beach", P.address())
  local lic = T.phone("wallet", "lic") T.ok("the driving licence: the same lines, and a back", #lic[1].fields == 8 and field(lic[1], "Signature") == "A. Rivera" and field(lic[2], "Classes") == "D M C" and field(lic[2], "Probation") == "none" and field(lic[2], "Points") == "0 of 12", field(lic[2], "Classes"))
  P.own().id.left = 4 T.mark() day() T.ok("three days before the end a letter comes", (T.sent("mail")) == 1 and T.phone("wallet", "id")[1].right == "runs out soon", T.notices()) day(3) T.ok("run out", T.phone("wallet", "id")[1].right == "run out" and told().papers.id == "expired" and told().id_card == false)
  T.purse(100) row("id", "Renew it").on() T.wait(60) T.ok("renewed for $25", vh.cash() == 75 and P.own().id.left == 112 and told().id_card == true and field(T.phone("wallet", "id")[1], "Issued on") == P.date(S.day()), vh.cash())
  row("id", "I have lost my card").on() T.ok("lost", T.phone("wallet", "id")[1].right == "lost" and not P.known()) row("id", "Order a new card").on() T.ok("a provisional paper counts", T.phone("wallet", "id")[1].right == "provisional" and P.known()) day(3) T.ok("the card is there", T.phone("wallet", "id")[1].right == "valid")
  T.emit("name_set", {name = "Kit Moreno"}) T.wait(60) T.ok("a new name: a new card", field(T.phone("wallet", "id")[1], "Signature") == "K. Moreno" and P.own().id.card == "paper")
  local kept = P.own().born T.need("choose")("earn", true) T.ok("the driving school does not touch it", P.own().born == kept and P.own().id.card == "paper")
  T.shot("identity card")
end)
panelCase("begun at nothing: the card is from today", function()
  world() T.set("my", T.need("fresh")()) local env = T.need("vh", "=papers") T.keep(env) env.better = {fresh = function() return true end, running = function() return true end}
  local o = P.own() T.ok("new, all its days before it", o.id.since == 0 and o.id.left == 112 and o.passport == nil and o.fishing == nil, vh.json.encode(o)) T.ok("no passport, no fishing licence in the wallet", T.phone("wallet", "passport")[1].kind == "text" and T.phone("wallet", "fishing")[1].kind == "text")
  env.better = nil T.set("my", T.need("fresh")()) o = P.own() T.ok("an older save: had for a while", o.id.since < 0 and o.id.left < 112 and o.id.left > 60 and T.phone("wallet", "id")[1].right == "valid", vh.json.encode(o))
end)
panelCase("a real passport", function()
  world() T.purse(1000) P.own().id.card = "lost"
  T.ok("not while nobody knows who you are", row("passport", "Order it").why == "First put your identity card in order") P.own().id.card = "here"
  T.mark() row("passport", "Order it").on() T.wait(60) T.ok("ordered", vh.cash() == 870 and P.own().passport.making == 3 and T.told("It comes in three days"), vh.cash()) T.ok("nothing to show before it is there", not P.counts("passport") and T.phone("wallet", "passport")[1].right == "being made")
  day(3) local card = T.phone("wallet", "passport")[1] T.ok("there, with everything", card.right == "valid" and field(card, "Nationality") == "United States" and field(card, "Issued on") == P.date(S.day()) and field(card, "Valid until") == P.date(S.day() + 168) and field(card, "Number") ~= field(T.phone("wallet", "id")[1], "Number"), field(card, "Number"))
  P.own().id.card = "lost" T.ok("it says who you are while the card is away", P.known()) T.mark() row("passport", "Show it").on() T.wait(60) local _, e = T.sent("paper_shown") T.ok("held out: the others hear it", e ~= nil and e.kind == "passport" and e.state == "valid", e and e.kind)
  T.mark() T.emit("docs_ask", {}) T.wait(60) local _, d = T.sent("docs") T.ok("in Documents", d.list[2].id == "passport" and #d.list[2].items == 1, d.list[2].id)
end)
panelCase("a fishing licence", function()
  world() T.purse(100)
  row("fishing", "Order it").on() T.wait(60) local card = T.phone("wallet", "fishing")[1] T.ok("bought at once", vh.cash() == 83 and card.right == "valid" and card.face == nil and field(card, "Issued by") == "Wildlife office", vh.cash())
  day(28) T.ok("28 days", T.phone("wallet", "fishing")[1].right == "run out") T.need("cfg").papers = false T.ok("switched off: for ever", T.phone("wallet", "fishing")[1].right == "valid" and field(T.phone("wallet", "fishing")[1], "Valid until") == "never") T.need("cfg").papers = true
  row("fishing", "Renew it").on() T.ok("renewed", P.own().fishing.left == 28 and vh.cash() == 66, vh.cash())
  local _, words = T.phone("wallet", "hunting") T.ok("no hunting licence: where to get one", words:find("class J", 1, true) ~= nil, words) T.emit("docs", {from = "gun-law", list = {{id = "hunting", name = "Hunting licence", sub = "valid", tone = "good", items = {{kind = "card", text = "Hunting licence", right = "valid"}}}}}) T.wait(60)
  _, words = T.phone("wallet", "") T.ok("with one: in the wallet, too", words:find("Hunting licence; valid", 1, true) ~= nil, words)
end)
panelCase("a ranger looks at your fishing licence", function()
  world() T.purse(1000) local o = P.own()
  local text, sum = F.look() T.ok("the first time a warning", sum == 0 and text:find("warning") ~= nil and vh.cash() == 1000, text) text, sum = F.look() T.ok("then $50", sum == 50 and vh.cash() == 950, text) F.look() text = F.look() T.ok("the third fine: none for a week", o.water.ban == 7 and text:find("third time") ~= nil and P.whyNot("fishing") == "Nobody gives you one for 7 days", text)
  day(7) T.ok("the week is over", P.whyNot("fishing") == nil, tostring(P.whyNot("fishing"))) P.order("fishing") local cash = vh.cash() text, sum = F.look() T.ok("with one: a good word", sum == 0 and text:find("All in order") ~= nil and vh.cash() == cash, text)
  o.fishing.card = "lost" T.ok("lost: the register knows you", select(2, F.look()) == 0) o.fishing.card = "here" o.fishing.left = 0 T.ok("run out: that costs", select(2, F.look()) == 50) o.water.fines = 5 F.look() T.ok("three more: withdrawn", o.fishing.hold == 7 and T.phone("wallet", "fishing")[1].right == "withdrawn") o.fishing.left = 28 day(7) T.ok("and back by itself", T.phone("wallet", "fishing")[1].right == "valid")
  T.purse(20) o.fishing = nil F.look() T.ok("never more than you have", vh.cash() == 0, vh.cash()) T.purse(1000) economy({}) T.mark() F.look() T.wait(60) local _, b = T.sent("bill") T.ok("with Economy a bill", b ~= nil and b.kind == "fine" and b.amount == 50 and vh.cash() == 1000, b and b.amount)
  T.mark() F.walk() T.wait(60) local _, x = T.sent("offence") T.ok("walking away is written down, no stars", x ~= nil and x.grade == 1 and W.stars == 0, x and x.what)
end)
local function nobody()                           -- the people of this test exist only here: a panel does not ask for them
  local env = T.need("vh", "=water")
  for _, name in ipairs({"talk", "prompt"}) do
    local was = env[name]
    T.fakeVh(name, function(o) local c = {} for k, v in pairs(o) do c[k] = v end c.ped, c.entity = nil, nil if name == "prompt" then c.at = {x = 0, y = 0, z = 5} end return was(c) end)
  end
end
panelCase("the picture on the identity card: only when you ask", function()
  world("have")
  local env = T.need("vh", "=portrait") T.keep(env)
  local F = H.portrait
  local d = {asked = {}, made = 0, gone = 0, lights = 0, last = nil, cam = nil, power = 0, is = "none", says = {}}
  local WALL = {who = {}}
  env.has = function() return true end
  env.outfit = function() return d.worn end
  env.find_model = function(name) return name == "prop_am_whiteboard_01a" and 5 or nil end
  env.model_size = function() return {x = -1.0, y = -0.4, z = 0.0}, {x = 1.0, y = 0.4, z = 2.4} end
  env.ray = function(a, b) if d.behind and (b.x - a.x) ^ 2 + (b.y - a.y) ^ 2 < 1 then return {far = 0.3} end end
  env.spawn_object = function(_, p) d.made, d.at = d.made + 1, p return WALL end
  env.delete = function(e) if e == WALL then d.gone = d.gone + 1 end end
  env.hold_lights = function(list) d.lights = #list if list[1] then d.power = list[1].intensity end return true end
  env.hold_camera = function(c) d.cam = c if c then d.last = c return {shown = true} end end
  env.face_picture = function(who, what)
    if what then d.asked[#d.asked + 1] = who .. " " .. what end
    if what == "take" then d.is, d.looks = "busy", 0 return "busy" end
    if what == "delete" then d.is = "none" return "none" end
    if d.is == "busy" then d.looks = d.looks + 1 if d.looks > 2 then d.why = table.remove(d.says, 1) d.is = d.why and "none" or "there" end end
    return d.is, d.is ~= "busy" and d.why or nil
  end
  local S = T.need("S", "=portrait") T.keep(S)
  S.there = function(e) return e ~= nil end
  T.fake("PED::GET_PED_BONE_COORDS", function(_, bone) return bone == vh.joaat("skel_head") and {x = 10.0, y = 20.0, z = 6.0} or {x = 10.0, y = 20.2, z = (d.hands or 0) > 0 and 5.9 or 5.0} end) T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fake("PED::IS_PED_ON_FOOT", true) T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
  local calm = true T.fake("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", function(_, on) calm = on end)
  T.later(function() F.stop() end)
  local function press(says) d.says, d.asked, d.why = says or {}, {}, nil T.mark() local begun = F.take() T.till(30000, function() return not F.busy() end) return begun end
  local p, turn, deep = F.place({x = 0, y = 0, z = 6}, 0.0, {x = -1.0, y = -0.4, z = 0.0}, {x = 1.0, y = 0.4, z = 2.4})
  T.ok("the wall stands behind you, its middle at your head", math.abs(p.y + 0.85) < 0.001 and math.abs(p.x) < 0.001 and math.abs(p.z - 4.8) < 0.001 and turn == 0 and deep == 0.8, string.format("%.2f %.2f %.2f", p.x, p.y, p.z))
  p, turn = F.place({x = 0, y = 0, z = 6}, 0.0, {x = -0.4, y = -1.0, z = 0.0}, {x = 0.4, y = 1.0, z = 2.4})
  local q, about = F.place({x = 0, y = 0, z = 6}, 0.0, {x = -1.0, y = -0.1, z = 0.0}, {x = 1.0, y = 0.5, z = 2.4}, math.pi)
  T.ok("turned round, its middle is still behind your head", math.abs(about - math.pi) < 0.001 and math.abs(q.x) < 0.001 and math.abs(q.y + 0.55) < 0.001, string.format("%.2f %.2f", q.x, q.y))
  T.ok("one that is long the other way is turned", math.abs(turn - math.pi / 2) < 0.001 and math.abs(p.y + 0.85) < 0.001) T.ok("a small thing is no wall", F.place({x = 0, y = 0, z = 6}, 0.0, {x = -0.2, y = -0.2, z = 0}, {x = 0.2, y = 0.2, z = 1}) == nil)
  T.wait(2500) T.phone("wallet", "id") T.ok("never by itself", #d.asked == 0 and d.made == 0)
  T.ok("the card knows whose face it is", T.phone("wallet", "id")[1].face == "lucia") T.ok("nothing to delete yet", row("id", "Delete the picture") == nil)
  T.ok("the button on the page of the card", row("id", "Take a picture").on ~= nil and row("id", "Take a picture").why == nil)
  T.ok("taken once", press() and #d.asked == 1 and d.asked[1] == "lucia take" and T.told("as a placeholder"), T.notices())
  T.ok("the camera looks back at you from the front", math.abs(d.last.y - 21.3) < 0.001 and math.abs(d.last.yaw - math.pi) < 0.001 and d.last.move == false)
  T.ok("wall, light and camera are gone", d.made == 1 and d.gone == 1 and d.lights == 0 and d.cam == nil)
  T.ok("now it can be deleted, and it asks first", row("id", "Delete the picture").confirm ~= nil) local before = d.power
  press({"it is too dark"}) T.ok("too dark: once more with more light", #d.asked == 2 and d.power > before and T.told("as a placeholder"), d.power)
  press({"it is too bright"}) T.ok("too bright: with less", #d.asked == 2 and d.power < before, d.power)
  press({"there is no plain ground behind you"}) T.ok("no plain ground: none, and you read why", #d.asked == 1 and T.told("no picture, there is no plain ground behind you") and d.gone == d.made, T.notices())
  T.ok("you may move as always afterwards", calm == true)
  local shows = env.face_picture env.face_picture = function(who, what) local is, why = shows(who, what) if d.up and is == "there" then d.hands = d.up d.up = nil elseif what == "take" then d.hands = 0 end return is, why end
  d.up = 1 press() T.ok("a hand at the face: once more", #d.asked == 2 and T.told("as a placeholder"), #d.asked) env.face_picture = shows d.hands = 0
  d.behind = true press() T.ok("a house right behind you: none", T.told("no room behind you") and d.gone == d.made, T.notices()) d.behind = nil
  d.worn = {mask = true} T.ok("not with a mask", press() == false and #d.asked == 0 and T.told("take off your mask first"), T.notices()) d.worn = nil
  T.fake("PED::IS_PED_ON_FOOT", false) T.ok("not at the wheel", press() == false and #d.asked == 0) T.fake("PED::IS_PED_ON_FOOT", true)
  d.is = "there" row("id", "Delete the picture").on() T.ok("deleted, only this one", d.asked[#d.asked] == "lucia delete" and row("id", "Delete the picture") == nil)
  d.asked = {} F.take() T.wait(300) F.stop() T.wait(2500) T.ok("switched off in the middle: nothing stays", not F.busy() and d.gone == d.made and d.cam == nil and d.lights == 0)
end)
panelCase("when they come: a rod, a boat, never on Light", function()
  world() nobody() local rod, wet = false, false T.fakeVh("water_at", function(at) return wet and at.z - 1 or nil end) local new = true T.fakeVh("has", function(name) return new or name ~= "water_at" end) T.fakeVh("weapon", function() return rod and 0xCCCA787D or 1 end) T.later(function() F.stop() end)
  for _, name in ipairs({"told", "nextAt"}) do T.set(name, 0, "=water") end T.set("since", 0, "=water") T.set("due", nil, "=water")
  local now = vh.ticks() local function fish(seconds) for _ = 1, seconds // 2 do now = now + 2000 F.tick(now) end T.wait(100) end
  fish(400) T.ok("no rod, nobody", T.panel() == nil and not W.made) T.need("cfg").fishing = 1 rod = true fish(400) T.ok("on Light nobody", T.panel() == nil and not W.made) T.need("cfg").fishing = 2 W.mission = true fish(400) T.ok("nor in a mission", not W.made) W.mission = nil
  fish(400) T.ok("a rod in the city: nobody, without water", T.panel() == nil and not W.made and F.near(ME) == false) new = false fish(60) T.ok("a menu that cannot tell: the rod alone is not enough", not W.made and F.near(ME) == nil) new = true wet = true T.ok("water is beside you", F.near(ME) == true)
  fish(300) T.till(12000, function() return T.panel() ~= nil end) T.ok("with a rod in the hand somebody comes", W.made == 1 and W.followed and T.panel() ~= nil and T.told("Your fishing licence, please"), T.notices()) T.shot("the ranger asks")
  T.answer("show") T.wait(60) T.ok("looked at once, and gone", P.own().water.checks == 1 and F.now() == nil and W.released, T.notices()) fish(1200) T.ok("not again so soon", W.made == 1)
  T.set("nextAt", 0, "=water") rod = false T.emit("fishing", {from = "harbour", on = true, boat = true}) T.wait(60) T.ok("another part says that you fish", F.fishing(ME, vh.ticks())) T.mark() F.visit(true) T.ok("on the water their boat comes, nobody is made", T.panel() ~= nil and W.made == 1 and T.told("come alongside"), T.notices()) T.answer("walk") T.wait(60) T.ok("walked away", (T.sent("offence")) == 1 and F.now() == nil)
end)
panelCase("on duty: you ask the anglers", function()
  world() nobody() T.later(function() F.stop() end) T.set("asked", {}, "=water")
  local bob, eve = as({name = "bob", rod = true}), as({name = "eve"}) T.fakeVh("nearby_people", function() return {eve, bob} end) T.fakeVh("story_person", function() return false end)
  F.tick(vh.ticks()) T.ok("off duty nobody is asked", select(2, F.now()) == nil) T.emit("duty_role", {from = "police-duty", role = "police", on = true}) T.wait(60) F.tick(vh.ticks()) local _, stand = F.now()
  T.ok("the one with the rod, not the other", stand ~= nil and stand.ped == bob and T.panel() ~= nil, T.notices()) if not stand then return end
  T.answer("use") T.wait(60) T.ok("they show you something", T.panel() ~= nil and (T.told("Fishing licence") or T.told("No licence")), T.notices()) T.answer("warn") T.wait(60) T.ok("done", P.own().water.asked == 1 and select(2, F.now()) == nil, T.notices()) F.tick(vh.ticks()) T.ok("nobody twice", select(2, F.now()) == nil)
  local seen = {} for r = 1, 100 do local s = F.paper(r) seen[s] = (seen[s] or 0) + 1 end T.ok("two of three are in order", seen.valid == 66 and seen.expired == 12 and seen.none == 12 and seen.forged == 6 and seen.withdrawn == 4, vh.json.encode(seen))
  T.ok("a ticket for nothing falls back on you", F.verdict("valid", "fine"):find("nothing to write") ~= nil and P.own().water.wrote == nil) T.ok("one for a forged paper does not", F.verdict("forged", "fine"):find("ticket is written") ~= nil and P.own().water.wrote == 1)
  T.need("asked", "=water") T.set("asked", {}, "=water") T.need("cfg").fishing = 1 F.tick(vh.ticks()) T.ok("on Light no prompt", select(2, F.now()) == nil)
end)

local Q = H.theft
panelCase("somebody orders in your name: report, block, new papers", function()
  world("have") T.purse(5000, 5000)
  T.mark() T.ok("it begins", Q.start() and not Q.start()) T.wait(60) local o = Q.now().orders[1] local _, l = T.sent("letter")
  T.ok("a letter from a shop", l ~= nil and l.id == o.id and l.due == S.day() + 4 and #l.answers == 2 and l.sender == o.shop, l and l.text)
  T.emit("letter_answer", {from = "licence", id = o.id, answer = "no"}) T.wait(60) T.ok("the shop wants a report", o.state == "no" and T.told("number of a police report"), T.notices())
  T.mark() T.emit("office_ask", {}) T.wait(60) local _, c = T.sent("office_case") T.ok("the police counter knows of it", c.office == "police" and c.acts[1].act == "report")
  T.emit("office_do", {from = "licence", id = c.id, act = "report"}) T.wait(60) local _, a = T.sent("office_said") T.ok("reported at once: the shop lets go", a.ok and a.text:find("Report number %d%d%d%d") ~= nil and o.state == "off", a.text)
  T.ok("no new papers before the old ones are blocked", Q.whyNoPapers() ~= nil) Q.block() T.wait(60) T.ok("blocked: nothing to show", my().blocked and T.phone("wallet", "id")[1].right == "blocked") T.mark() H.changed() T.wait(60) T.ok("the others hear it as a lost card", told().card == "lost", tostring(told().card))
  T.mark() T.emit("office_ask", {}) T.wait(60) _, c = T.sent("office_case") T.ok("the town hall has new ones", c.office == "licence")
  local number, cash = T.phone("wallet", "id")[1].fields[2][2], vh.cash() T.emit("office_do", {from = "licence", id = c.id, act = "papers"}) T.wait(60)
  T.ok("other numbers, a provisional paper, and it is over", vh.cash() == cash - 40 and my().card == "paper" and my().blocked == nil and T.phone("wallet", "id")[1].fields[2][2] ~= number and Q.now() == nil and my().theftNext == S.day() + 20, number)
end)
panelCase("orders in your name that nobody stops", function()
  world("have") T.purse(5000, 5000) local env = T.need("_ENV", "=theft") local real = env.math env.math = setmetatable({random = function(a, b) return b and a or 50 end}, {__index = real}) T.later(function() env.math = real end)
  Q.start() local first = Q.now().orders[1] local was = vh.cash() Q.settle(first) T.ok("paid", first.state == "paid" and vh.cash() == was - first.sum)
  Q.day() local second = Q.now().orders[2] T.ok("so more comes, and dearer", second ~= nil and second.sum > first.sum, second and second.sum)
  Q.report(false) Q.dispute(second) T.ok("by phone the report counts from tomorrow", second.state == "no") W.day = W.day + 1 T.need("calendar")() T.ok("and then it does", second.state == "off", second.state)
  local parts = {["court-office"] = true} T.fakeVh("better", {running = function(id) return parts[id] == true end}) my().theft = nil Q.start() local o = Q.now().orders[1] T.mark() for _ = 1, 5 do W.day = W.day + 1 T.need("calendar")() end T.wait(60)
  local count, claim = T.sent("claim_open") T.ok("silence: small claims", o.state == "court" and claim ~= nil and claim.by == o.shop and claim.kind == "goods" and claim.proof == 60, count) T.ok("four at most", #Q.now().orders <= 4, #Q.now().orders)
  Q.block() local n = #Q.now().orders Q.day() T.ok("blocked: no more", #Q.now().orders == n) T.emit("save_loaded", {}) T.wait(60) W.day = 1 T.need("calendar")() T.ok("a load keeps it, an older one shortens it", Q.now() ~= nil and Q.now().orders[n].due <= S.day() + 4)
  my().theft = {orders = 5} Q.earlier() T.ok("a broken one is dropped", Q.now() == nil) my().theft, my().theftNext = nil, 0 T.need("cfg").theft = true env.math = setmetatable({random = function(a, b) return a end}, {__index = real}) env.math = setmetatable({random = function(a, b) return b and a or 1 end}, {__index = real}) Q.day() T.ok("it comes by itself, now and then", Q.now() ~= nil)
end)
panelCase("a new name from the town hall, and who speaks against you", function()
  world("have") T.emit("name_set", {from = "city-services", name = "Kit Moreno"}) T.wait(60) T.ok("the papers follow", H.holder() == "Kit Moreno" and my().card == "paper" and my().paper == 3, H.holder())
  my().card = "here" T.emit("name_set", {from = "city-services", name = "Kit Moreno"}) T.wait(60) T.ok("told again: nothing new", my().card == "here") H.rename("Al") T.emit("name_set", {from = "city-services", name = "Kit Moreno"}) T.wait(60) T.ok("your own word for the cards stays", H.holder() == "Al")
  local C = H.citizen C.forget() C.ask() T.emit("vouch", {id = "file:people", list = {{name = "Ana", from = "friends", trust = 80}, {name = "Mr Nash", from = "neighbours", trust = 12, against = true}}}) T.wait(60) local list = C.people() T.ok("against you stands last", list[1][1] == "Ana" and not list[1][3] and list[2][3] == true) C.forget()
end)

-- ---------------------------------------------------------------- what was paid for is never lost, and nobody gets what is the other one's
panelCase("a switch of character, a load and a mission in the middle", function()
  world("earn", {car = CAR}) my().theory.car = 0
  school.start("car", "test") untilTask("limit") T.ok("the questions for the motorcycle beside it", school.theory("bike") == true and my().sat.bike == true)
  T.fakeVh("model_name", function() return "Jason" end) T.need("enter")(ME)
  T.ok("somebody else is played: no drive and no questions run on", school.run() == nil and school.quiz() == nil and T.need("who") == "jason" and my().credit.car == nil and T.task("licence") == nil)
  T.fakeVh("model_name", function(key) return key == 77 and "Lucia" or "Test car (testcar)" end) T.need("enter")(ME)
  T.ok("back: her test drive is free, her questions are paid for", T.need("who") == "lucia" and my().credit.car == true and my().sat.bike == true, vh.json.encode(my().credit))
  local cash = vh.cash() T.ok("no second fee for them", school.theory("bike") == true and vh.cash() == cash, tostring(vh.cash()))
  T.set("quiz", nil, "=school") T.ok("nor after the game was left in the middle", school.theory("bike") == true and vh.cash() == cash, tostring(vh.cash()))
  school.quit() T.ok("given up is given up", my().sat.bike == nil and school.theory("bike") == true and vh.cash() == cash - 20, tostring(vh.cash()))
  for i = 1, 10 do T.wait(320) school.pick(answer(i > 1)) end T.ok("answered: nothing is owed any more", my().theory.bike ~= nil and my().sat.bike == nil)
  vh.store.delete("who_jason") my().credit.car = nil W.speed = 0.0 T.wait(300)
  cash = vh.cash() school.start("car", "lesson", "limit") untilTask("limit") T.mark() W.mission = true T.wait(300)
  T.ok("a mission breaks a lesson off: the next one is free", school.run() == nil and my().credit.lesson == true and T.told("Lesson broken off") and T.told("The next one is free"), T.notices())
  W.mission = false T.wait(300) T.ok("free indeed, once", school.start("car", "lesson", "limit") == true and vh.cash() == cash - 25 and my().credit.lesson == nil, tostring(vh.cash()))
  school.stop() T.ok("stopped by you: that one is paid", my().credit.lesson == nil)
end)
panelCase("a ban is not handed in with the licence, and what a shop takes is what it wrote", function()
  world("have") my().hold.road, my().points = 5, 9
  T.press("As before this mod") T.press("I have a licence already")
  T.ok("as before and back again: the ban is still there", H.heldFor("car") == 5 and H.status("car") == "suspended", tostring(H.heldFor("car")))
  T.press("I want to earn my licence") T.answer("yes") T.ok("handed in: no test before the ban is over", school.why("car", "test") == "Suspended for 5 more days", tostring(school.why("car", "test")))
  -- the thief is caught and the account says no
  world("have") T.purse(5000, 5000) local env = T.need("_ENV", "=theft") local real = env.math env.math = setmetatable({random = function(a, b) return b and a or 1 end}, {__index = real}) T.later(function() env.math = real end)
  T.fakeVh("better", {running = function() return false end})
  Q.start() local first = Q.now().orders[1] Q.settle(first) Q.report(true) Q.block() local bank = vh.bank()
  T.fakeVh("bank_add", function() return false, "busy" end) T.mark() Q.day()
  T.ok("caught, and the account refuses: half of it is written down", Q.now() ~= nil and Q.now().caught == true and my().back == first.sum // 2 and vh.bank() == bank and T.sent("untaxed") == 0, tostring(my().back))
  T.fakeVh("bank_add", function(sum, why) bank = bank + sum T.purse(vh.cash(), bank) return true end) T.wait(2300)
  T.ok("it comes as soon as it works, once", my().back == nil and vh.bank() == 5000 + first.sum // 2 and T.sent("untaxed") == 1, tostring(vh.bank())) T.wait(2300) T.ok("not twice", vh.bank() == 5000 + first.sum // 2)
  -- no court: the shop books what it wrote, at the prices of that day, and says so only when it got it
  world("have") T.purse(5000, 0) env.math = setmetatable({random = function(a, b) return b and a or 99 end}, {__index = real}) economy({licence = true}, {cost = 2})
  Q.start() local o = Q.now().orders[1] T.mark() for _ = 1, 5 do W.day = W.day + 1 economy({licence = true}, {cost = 2}) T.need("calendar")() end T.wait(60)
  local _, bill = T.sent("bill") T.ok("with Economy a bill from the shop over the sum of the letter, not the prices twice", o.state == "court" and bill ~= nil and bill.amount == o.sum and bill.from == o.shop, bill and bill.amount .. " of " .. o.sum)
  world("have") T.purse(5000, 0) env.math = setmetatable({random = function(a, b) return b and a or 99 end}, {__index = real})
  Q.start() o = Q.now().orders[1] T.mark() for _ = 1, 5 do W.day = W.day + 1 T.need("calendar")() end
  T.ok("alone: out of the pocket, the sum of the letter", o.state == "court" and vh.cash() == 5000 - o.sum and T.told("takes the money") and T.sent("expense") == 1, vh.cash() .. " of " .. o.sum)
  my().theft = nil Q.start() o = Q.now().orders[1] T.purse(3, 0) T.mark() for _ = 1, 5 do W.day = W.day + 1 T.need("calendar")() end
  T.ok("an empty pocket: nothing is taken, and nobody says it was", vh.cash() == 3 and T.told("finds nothing to take") and not T.told("takes the money") and not T.told("not paid"), T.notices())
end)

-- The last one: both parts are really switched off and on again, so nothing of an earlier run is looked at, only what they say and show.
panelCase("the counter of a driving school", function()
  world("earn")
  T.mark() T.emit("counter_ask", {kind = "practice"}) T.wait(60) T.ok("another counter is none of ours", T.sent("counter") == 0)
  T.emit("counter_ask", {kind = "school"}) T.wait(60)
  local _, c = T.sent("counter")
  local car for _, i in ipairs(c and c.items or {}) do if i.act == "theory:car" then car = i end end
  T.ok("the theory for a car, with its price", car ~= nil and car.right == "$20" and car.why == nil and car.leave == true, car and tostring(car.right) .. ", " .. tostring(car.why))
  T.emit("counter_do", {from = "licence", act = "theory:car"}) T.wait(100)
  local q = T.panel() T.ok("the first question is asked there", school.quiz() ~= nil and school.quiz().kind == "theory" and q ~= nil, q and q.text)
  T.emit("counter_ask", {kind = "school"}) T.wait(60) _, c = T.sent("counter") T.ok("an open sheet comes first", c.items[1].act == "go")
  T.answer(nil, "closed") school.quit() T.wait(60)
end)

panelCase("switched off in the middle of the test drive: the arrow goes, the fee is not lost", function()
  world("earn", {car = CAR})
  my().theory.car = 0
  T.press("Take the test drive") T.wait(200)
  local cash = vh.cash() local line = T.till(3000, function() return T.task("licence") end) T.ok("the fee is paid and the drive runs", cash == 19952 and told().lesson == true and line ~= nil, tostring(line))
  school.halt() T.need("save")() T.wait(100)      -- what a switch-off runs (main.lua, vh.on_stop)
  T.ok("no line at the top, and the fee is written down for the next time", T.task("licence") == nil and my().credit.car == true and vh.cash() == cash, tostring(my().credit.car))
  T.press("Take the test drive") T.wait(200)
  T.ok("the next test drive costs nothing", vh.cash() == cash and told().lesson == true and my().credit.car ~= true, vh.cash())
  school.halt()
end)

panelCase("the gun permit when a part is switched off and on again", function()
  world("earn")
  local real = T.need("real", "@better-life/main.lua")                -- for both parts, and for every new run of them
  for name, fn in pairs({model_key = function() return 77 end, model_name = function() return "Lucia" end, mission = function() return false end}) do
    local was = rawget(real, name) real[name] = fn T.later(function() real[name] = was end)
  end
  T.later(function() T.wait(100) vh.store.delete("who_lucia") end)
  local function wallet() local _, v = T.sent("licence") return v and v.permit or {} end
  local function bank() local _, v = T.sent("economy") return v and v.licences and v.licences.permit or {}, v and v.papers or {} end
  local function show(p) return vh.json.encode(p) end
  local hour = 12 T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  local bankOn = true
  local function talk()                            -- each has heard the other: Economy speaks every three seconds, or at once when something is new
    local said = T.sent("economy") T.emit("licence_ask", {}) T.wait(100)
    if bankOn then T.till(3400, function() return T.sent("economy") > said end) T.wait(60) end
    T.emit("licence_ask", {}) T.wait(150)
  end
  local function next_(n) T.mark() for _ = 1, n or 1 do hour, W.day = 0, W.day + 1 T.wait(1050) hour = 12 T.wait(1050) end talk() end      -- Economy looks at the clock once a second, the wallet every two
  local letters = 0 vh.on("mail", function(_, v) if tostring(v.subject):find("permit is withdrawn", 1, true) then letters = letters + 1 end end)      -- bills come in between
  T.part("economy") T.wait(3500) T.mark()
  H.applyGun() talk() T.till(4000, function() return bank().check == 1 end) T.ok("Economy knows of the check", bank().check == 1 and bank().who == "lucia", show(bank()))
  T.part("licence", false) T.wait(200) T.set("keptAt", vh.ticks() - 26000, "=economy") T.set("schoolAt", vh.ticks() - 26000, "=more") next_()      -- as if the wallet had said nothing for 26 seconds
  local b, papers = bank() T.ok("the wallet is off: the check goes on in Economy, the permit comes", b.have == true and b.check == 0 and papers.gun == true, show(b))
  T.mark() T.part("licence", true) T.till(4000, function() return T.sent("licence") > 0 end) talk() T.ok("the wallet is on again and has it", wallet().have == true and (select(2, T.sent("licence"))).kinds.gun == "valid", show(wallet()))
  T.mark() letters = 0 T.part("licence", false) T.emit("licence_set", {suspend = 5, kind = "gun", why = "robbery"}) T.till(20000, function() return letters > 0 end) T.wait(1500) T.ok("just switched off: Economy withdraws it, with one letter", bank().hold == 5 and letters == 1, letters .. " " .. show(bank()))
  next_() T.ok("a day later", bank().hold == 4, show(bank()))
  T.mark() T.part("licence", true) T.till(4000, function() return T.sent("licence") > 0 end) talk() local w = wallet() T.ok("the wallet goes on with four days and the reason", w.have == true and w.hold == 4 and w.why == "Robbery", show(w))
  T.part("economy", false) bankOn = false next_() bankOn = true T.ok("Economy off for a day", wallet().hold == 3, show(wallet()))
  T.mark() T.part("economy", true) talk() T.ok("and on again: three in both", bank().hold == 3 and wallet().hold == 3, show(bank()) .. " " .. show(wallet()))
  next_(3) T.ok("over in both, and nobody applied again", bank().have == true and bank().hold == 0 and wallet().have == true and wallet().hold == 0, show(bank()) .. " " .. show(wallet()))
end)
-- Cases of real_test.lua, only in the real game; named here because the menu looks for their names in this file:
--   T.case("for real: a picture for the identity card") T.case("for real: a rod away from water") T.case("for real: a rod beside water") T.case("for real: the ranger looks at your licence") T.case("for real: the picture on the identity card")
load(vh.read_file("better-life/parts/licence/real_test.lua") or vh.read_file("parts/licence/real_test.lua") or vh.read_file("real_test.lua"), "=real_test.lua")()(T)
