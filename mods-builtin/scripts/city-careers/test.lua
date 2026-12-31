-- Test of City careers (docs/mod-tests.md): a whole shift of each career with the work made short, what interrupts one, what a decision brings
-- the next time, the school, helping, two characters. Where YOU stand is faked: you are always where the marker is.
local w
local function my() return T.need("my") end
local function R() return T.need("R") end
local function K(id) return T.need("K")[id] end
local function clear(id) vh.store.delete("who_" .. id) end
local function start()                            -- a stranger at ten in the morning, on foot; work takes a fiftieth of its time
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  w = {ped = ped, real = real, at = {x = real.x, y = real.y, z = real.z}, day = 10, hour = 10, key = 0xC3, body = 1.0, roll = 50, asked = {}, notes = {}}
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == ped then return w.at end return real end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == ped and w.dead == true end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car end) T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(_, h) w.pose = h end) T.fake("TASK::CLEAR_PED_TASKS", nil) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("paused", function() return false end) T.fakeVh("model_key", function(e) return e == ped and w.key or 0x11 end)
  T.fakeVh("road_near", function(p) if w.noRoad then return nil end return {x = p.x, y = p.y, z = p.z}, 0 end) T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  local random = math.random math.random = function(a, b) if not a then return random() end if a == 100 and not b then return w.roll end return b and random(a, b) or random(a) end
  T.keep(R()) R().pace = 0.01
  T.keep(T.need("cfg")) T.need("cfg").vehicle, T.need("cfg").people, T.need("cfg").long, T.need("cfg").resume = false, false, false, true
  T.later(function() R().stop("test") math.random = random T.set("who", nil) for _, k in ipairs({"C3", "C4"}) do clear(k) end end)
  T.set("may", {}) T.set("courses", {}) T.set("coursesAt", -1e9) T.set("steadyAt", -1e9) T.set("paperAt", -1e9) T.set("tone", "relaxed") T.set("held", nil) T.set("others", {}, "=stage") T.set("econAt", -1e9, "=stage")
  clear("C3") clear("C4") T.set("who", nil) T.need("load_")()
  T.purse(100, 50000) T.mark()
end
-- Which answer: the best one, or the one that WANT names (text of the option). Papers are read as an honest server would.
local function best(p)
  local id
  local function look(list) for _, s in ipairs(list or {}) do if s.text == p.text then local top for i, o in ipairs(s.options) do if w.want == o[1] then id = tostring(i) return end if not top or o[2] > top then top, id = o[2], tostring(i) end end end end end
  for _, k in pairs(T.need("K")) do
    look(k.scenes) look(k.choices)
    for _, c in ipairs(k.cases or {}) do
      if p.text == c[4] then id = "name" elseif p.text == c[5] then id = "clue" elseif p.text == c[6] then id = c[7] and "give" or "leave" end
    end
  end
  return id
end
local function step()                             -- one look at what is asked, and the answer
  local c = R().now()
  if not c then return false end
  if c.goal then w.at = {x = c.goal.x, y = c.goal.y, z = c.goal.z} end
  local p = T.panel()
  if p and p.kind == "prompt" then T.answer("use")
  elseif p and #p.options == 0 then T.answer(nil, "read")
  elseif p then
    local id = best(p)
    w.asked[#w.asked + 1] = p.text
    if not id then for _, o in ipairs(p.options) do if o.id == "right" or o.id == "yes" then id = o.id end end end
    T.answer(id or p.options[1].id)
  end
  T.wait(50)                                      -- one frame (two until 2026-12-26: the whole test has 300 s, and it took 291)
  return R().now() ~= nil
end
local function play(until_, most) for _ = 1, most or 1500 do if not step() then return true end if until_ and until_() then return true end end return false end
local function begin(id) T.need("start")(id) T.till(2500, function() return R().now() ~= nil end) return R().now() end
local function at(kind) local c = R().now() return c and c.data and c.data.plan[c.data.at] and c.data.plan[c.data.at][1] == kind end

for _, id in ipairs({"postal", "server", "guard", "refuse", "lorry"}) do
  T.case("a whole shift: " .. id, function()
    start()
    local k = K(id)
    local c = begin(id)
    T.ok("it begins", c ~= nil and T.sent("job_on") == 1 and select(2, T.sent("job_on")).on == true, T.notices())
    if not c then return end
    local plan, stops, scenes, choices = c.data.plan, 0, {}, 0
    for _, e in ipairs(plan) do if e[1] == "stop" then stops = stops + 1 elseif e[1] == "scene" then scenes[e[2]] = true elseif e[1] == "choice" then choices = choices + 1 end end
    local different = 0 for _ in pairs(scenes) do different = different + 1 end
    T.ok("its stops, three different things on the way, one decision", stops == k.count and different == 3 and choices == 1 and plan[1][1] == "start" and plan[#plan][1] == "back", #plan .. " steps")
    T.ok("played to the end", play(), tostring(c.data.at))
    local n, over = T.sent("job_over")
    T.ok("done well, once, with five stars", n == 1 and over.from == "city-careers" and over.id == id and over.good == true and over.stars == 5, n .. " times, " .. tostring(over and over.stars))
    local wallet = T.purse()
    local wage = math.floor(1333 * k.by + 0.5)
    T.ok("paid by its rank", over.pay >= wage and over.pay <= wage + 60 and wallet == 100 + over.pay, "$" .. tostring(over.pay))
    T.ok("a wage for Economy", select(2, T.sent("income")).kind == "wage", "")
    T.ok("it counts, and nothing waits", my().career[id].done == 1 and my().run == nil and R().now() == nil, "")
    T.ok("the marker, the line and the key are gone", T.panel() == nil and T.sent("guide_off") > 0, "")
  end)
end

T.case("no career pays more than a quarter above another", function()
  start()
  local low, high = 1e9, 0
  for _, id in ipairs(T.need("ORDER")) do local v = T.need("payOf")(id, false) low, high = math.min(low, v), math.max(high, v) end
  T.ok("the best against the worst", high <= low * 1.25, low .. " to " .. high)
end)

T.case("a decision is remembered", function()
  start() w.roll = 1                              -- it comes out
  my().career.postal.turn = 1                     -- the next one is Mr Haskell's letter
  w.want = "Monday, then" begin("postal") play()
  local e = my().career.postal.echo T.ok("your boss will hear of it", e ~= nil and e.trouble == "a letter held back", e and e.text or "nothing")
  T.set("who", nil) T.need("load_")() T.ok("a load does not change that", my().career.postal.echo ~= nil and my().career.postal.echo.trouble == "a letter held back", "")
  T.mark() w.want = "Keep the money" begin("postal") play(function() return T.sent("job_trouble") > 0 end)
  local n, v = T.sent("job_trouble") T.ok("told at the next shift, and to Work", n == 1 and v.id == "postal" and v.grade == 1 and T.told("registered letter needed four days"), T.notices())
  play() e = my().career.postal.echo T.ok("three hundred dollars out of an envelope: dirty money", e and e.back == 300, e and e.text or "nothing")
  T.purse(120, 0) T.mark() w.want = nil begin("postal") play()
  local _, over = T.sent("job_over") T.ok("you pay it back, the rest comes off the wage", T.sent("expense") == 1 and over.pay == math.floor(1917 + 0.5) - 180 or over.pay == 1333 - 180, "$" .. tostring(over and over.pay))
  start() w.roll = 100 w.want = "Seal it and report it" my().career.postal.turn = 0 begin("postal") play() T.ok("honest: a word of thanks and a tip next time", my().career.postal.echo and my().career.postal.echo.tip == 60 and not my().career.postal.echo.trouble, "")
end)

T.case("what came of a decision is not lost when something comes in between", function()
  start() T.purse(500, 0)
  my().career.postal.echo = {text = "The inspector was here about an envelope.", trouble = "money missing", back = 300, grade = 2}
  begin("postal") T.mark()
  T.ok("your boss begins with it", play(function() local p = T.panel() return p ~= nil and p.text == "The inspector was here about an envelope." end, 400) and R().now() ~= nil, T.panel() and T.panel().text or "no panel")
  w.story = true T.wait(900) w.story = false
  T.ok("a mission while they speak: it is still to come", R().now() == nil and my().run ~= nil and my().career.postal.echo ~= nil and T.sent("job_trouble") == 0, tostring(my().career.postal.echo))
  T.press("Go on with the shift") T.wait(100) play(function() return T.sent("job_trouble") > 0 end, 400)
  local n, v = T.sent("job_trouble")
  T.ok("and it comes when you go on, once", n == 1 and v.what == "money missing" and T.sent("expense") == 1 and my().career.postal.echo == nil, n)
end)

T.case("a mission in the middle, a load, a death", function()
  start()
  local c = begin("refuse") play(function() return c.data.at >= 5 end)
  local step_ = c.data.at w.story = true T.wait(900)
  T.ok("the mission has you: nothing of the shift is left standing", R().now() == nil and T.panel() == nil and T.sent("job_over") == 0, "") T.ok("it waits where you were", my().run ~= nil and my().run.at == step_, tostring(my().run and my().run.at))
  T.wait(12000) T.ok("and nobody asks while it runs", T.panel() == nil, "") T.ok("no offers either", (function() T.mark() T.emit("job_ask", {}) T.wait(80) return T.sent("job_offer") == 0 end)(), "")
  w.story = false T.till(14000, function() return T.panel() ~= nil end) local p = T.panel() T.ok("afterwards your boss asks", p ~= nil and p.text:find("Will you go on") ~= nil, p and p.text or "nothing") T.answer("yes") T.wait(200)
  T.ok("you go on at the same step", R().now() ~= nil and R().now().data.at == step_, "")
  play(function() return R().now().data.at >= step_ + 2 end) local marks = #R().now().data.marks
  T.emit("player_spawned", {}) T.wait(300) T.ok("a load: the same", R().now() == nil and my().run ~= nil, "")
  T.set("who", nil) T.need("load_")() T.ok("read from the store again", my().run ~= nil and my().run.at >= step_ + 2 and #my().run.marks >= marks, my().run and my().run.at)
  T.press("Go on with the shift") T.wait(100) w.dead = true T.wait(900) w.dead = false T.ok("a death, too", R().now() == nil and my().run ~= nil, "")
  T.press("Go on with the shift") T.ok("and in the end it is a whole shift", play() and select(2, T.sent("job_over")).good == true and my().career.refuse.done == 1, "")
  begin("refuse") play(function() return at("scene") end) w.story = true T.wait(900) w.story = false w.day = 13 T.mark() T.wait(2500)
  local n, v = T.sent("job_over") T.ok("two days later it is settled by what was done", n == 1 and my().run == nil and v.pay > 0 and v.pay < 700 and T.told("half shift is settled"), "$" .. tostring(v and v.pay))
  T.ok("and nobody holds it against you", v.why == "cut short" and my().career.refuse.bad == 0, tostring(v.why) .. ", " .. tostring(my().career.refuse.bad))
end)

T.case("a start that is refused says why", function()
  start() local function try() T.mark() T.need("start")("refuse") T.wait(1000) return R().now() == nil end
  w.story = true T.ok("a mission runs", try() and T.told("City careers: not during a mission"), T.notices())
  local p = T.need("offerOf")("refuse") T.ok("the offer on the board says the same", p.ok == false and p.why == "Not during a mission", tostring(p.why)) w.story = false
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 2) T.ok("the police look for you", try() and T.told("City careers: not while the police are looking for you"), T.notices()) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.mark() T.need("start")("refuse") w.story = true T.wait(1000) w.story = false
  T.ok("a mission begins while your papers are looked at: you hear that too", R().now() == nil and my().run == nil and T.told("not during a mission"), T.notices())
  T.mark() T.need("start")("refuse") T.need("start")("refuse") T.till(2500, function() return R().now() ~= nil end) T.wait(900)
  T.ok("pressed twice: one shift, and no word against the second", R().now() ~= nil and not T.told("one thing after the other"), T.notices())
  T.mark() T.need("start")("postal") T.wait(1000) T.ok("a shift runs: said", T.told("one thing after the other"), T.notices())
end)

T.case("breaking off, an arrest, never coming", function()
  start() begin("guard") play(function() return at("stop") end) T.mark() T.press("End the shift") T.wait(100)
  local n, v = T.sent("job_over") T.ok("broken off: no pay", n == 1 and v.good == false and v.pay == 0 and my().run == nil and my().career.guard.bad == 1, "")
  begin("guard") T.mark() T.emit("custody", {on = true, place = "x"}) T.wait(100) n, v = T.sent("job_over") T.ok("a cell ends it", n == 1 and v.good == false and R().now() == nil and T.told("you were arrested"), T.notices())
  begin("guard") w.at = {x = w.at.x + 900, y = w.at.y, z = w.at.z} T.wait(600) T.mark() T.till(1000, function() return false end) T.ok("while you are on the way nobody minds", R().now() ~= nil, "") R().stop("never came") T.wait(100) T.ok("and in the end they send somebody else", T.told("you never came"), T.notices())
end)

T.case("how you come to work", function()
  start() local function be(v) T.emit("body", v) T.wait(60) end
  T.later(function() T.set("body", nil) T.set("bedAt", -1e9) end)
  begin("refuse") be({drunk = 55, blood = 0, look = 100}) T.mark() play() local n, v = T.sent("job_over") T.ok("drunk: sent home, and that is no shift", n == 1 and v.good == false and v.why == "drunk" and v.pay == 0 and my().run == nil and my().career.refuse.bad == 1 and T.told("I can smell it from here"), T.notices())
  my().career.refuse.echo = {text = "A thank you.", tip = 60} be({drunk = 10, blood = 60, look = 40}) local c = begin("refuse") T.mark() play(function() return T.sent("job_trouble") > 0 end) n, v = T.sent("job_trouble") T.ok("blood: a remark, grade 0", n == 1 and v.grade == 0 and v.id == "refuse" and T.told("Is that blood") and c.data.foul == true and my().career.refuse.foul == T.need("S").day(), T.notices())
  R().stop("stopped") T.wait(60) T.set("who", nil) T.need("load_")() T.ok("remembered after a load", my().career.refuse.foul == T.need("S").day(), "") w.day = 12 be({drunk = 0, blood = 0, look = 20}) begin("refuse") T.mark() play(function() return T.sent("job_trouble") > 0 end) n, v = T.sent("job_trouble") T.ok("two days later again: trouble", v.grade == 1 and v.what == "filthy at work, for the second time" and my().career.refuse.foul == nil, v and v.what or "nothing") R().stop("stopped") T.wait(60)
  T.need("cfg").notice = false be({drunk = 90, blood = 90, look = 0}) begin("refuse") T.mark() T.ok("switched off: nobody says a word", play() and T.sent("job_trouble") == 0 and select(2, T.sent("job_over")).good == true, "") T.need("cfg").notice = true be({drunk = 0, blood = 0, look = 100})
  T.wait(200) begin("refuse") T.mark() T.ok("clean and sober: nothing either", play() and T.sent("job_trouble") == 0, "")
end)

T.case("one remark a shift, also when something came in between", function()
  start() local function be(v) T.emit("body", v) T.wait(60) end
  T.later(function() T.set("body", nil) T.set("bedAt", -1e9) end)
  be({drunk = 0, blood = 60, look = 40}) local c = begin("refuse") T.mark() play(function() return T.sent("job_trouble") > 0 end)
  local n, v = T.sent("job_trouble") T.ok("a remark while you report for work", n == 1 and v.grade == 0 and c.data.at == 1 and c.data.foul == true, n)
  w.story = true T.wait(900) w.story = false
  T.ok("a mission, before the first stop", R().now() == nil and my().run ~= nil and my().run.at == 1 and my().run.foul == true, tostring(my().run and my().run.at))
  be({drunk = 0, blood = 60, look = 40}) T.mark() T.press("Go on with the shift") T.wait(100)
  T.ok("you report for work once more", play(function() return R().now() and R().now().data.at >= 2 end) and R().now() ~= nil, "")
  n, v = T.sent("job_trouble")
  T.ok("and are not told a second time, nor does it go into your file", n == 0 and my().career.refuse.foul == T.need("S").day(), n .. " " .. tostring(v and v.what))
end)

T.case("the last shift is remembered", function()
  start() local function mem() return my().career.refuse.mem end local function morning(want, till) begin("refuse") T.mark() play(till or function() return at("stop") end) return T.notices() end
  begin("refuse") play() T.ok("five stars are kept", mem() and mem().kind == "best" and mem().day == T.need("S").day(), mem() and mem().kind) T.set("who", nil) T.need("load_")() T.ok("also after a load", mem() and mem().kind == "best", "")
  my().career.refuse.echo = nil w.day = 11 T.wait(200) T.ok("the next morning they begin with it", morning():find("Somebody rang about you yesterday", 1, true) ~= nil and not T.told("There you are") and mem() == nil, T.notices()) R().stop("stopped") T.wait(60) T.ok("walked off: that is kept, too", mem() and mem().kind == "left", "")
  w.day = 14 local c = begin("refuse") T.mark() play() T.ok("you give your word, and keep it: a little more", T.told("You walked off in the middle the last time") and c.data.word == true and T.told("and you kept it") and c.data.tips >= 40, tostring(c.data.tips))
  my().career.refuse.mem = {kind = "poor", day = T.need("S").day()} c = begin("refuse") T.mark() play(function() return at("back") end) for i = 1, #c.data.marks do c.data.marks[i] = .3 end play() local n, v = T.sent("job_trouble") T.ok("a word that was not kept: a remark", T.told("I would have liked to believe it") and n == 1 and v.grade == 0 and mem().kind == "poor", T.notices())
  my().career.refuse.mem = {kind = "best", day = T.need("S").day() - 11} T.ok("after ten days it is forgotten", not morning():find("Somebody rang", 1, true), "") R().stop("stopped") T.wait(60)
  for _, kind in ipairs({"good", "drunk", "arrested", "licence"}) do my().career.refuse.mem = {kind = kind, day = T.need("S").day()} T.ok("something to say: " .. kind, not morning():find("There you are", 1, true) and mem() == nil, "") R().stop("stopped") T.wait(60) end
  T.need("cfg").memory = false my().career.refuse.mem = nil T.ok("switched off: as always", not morning():find("You walked off", 1, true), "") R().stop("stopped") T.wait(60) T.ok("and nothing is kept", mem() == nil, "") T.need("cfg").memory = true
end)

T.case("in hospital, and without a licence, in the middle", function()
  start() T.later(function() T.set("bedAt", -1e9) T.set("licAt", -1e9, "=job") end)
  local c = begin("refuse") play(function() return c.data.at >= 4 end) w.dead = true T.wait(900) w.dead = false T.emit("hospital_state", {id = "x", who = "player", state = "waking"}) T.wait(12000) T.ok("nobody rings a bed", my().run ~= nil and T.panel() == nil, "") T.emit("hospital_state", {id = "x", who = "player", state = "over"}) T.till(14000, function() return T.panel() ~= nil end)
  T.ok("your boss knows where you were", T.panel() and T.panel().text:find("I heard about the hospital", 1, true) ~= nil, T.panel() and T.panel().text or "nothing") T.answer("yes") T.wait(200) T.ok("and you go on", R().now() ~= nil, "")
  T.mark() T.emit("licence", {kinds = {car = "suspended"}}) T.till(5000, function() return R().now() == nil end) T.wait(60) local n, v = T.sent("job_over") T.ok("the licence is gone: the shift ends, paid as far as you came", n == 1 and v.why == "licence" and v.pay > 0 and v.pay < 1333 and my().run == nil and T.panel() and T.panel().text:find("Come back when you have your licence", 1, true) ~= nil, T.notices()) if T.panel() then T.answer("yes") end
  T.emit("licence", {kinds = {car = "valid"}, classes = {car = "valid", heavy = "valid"}}) T.wait(60) begin("postal") T.emit("licence", {kinds = {car = "suspended"}}) T.wait(3000) T.ok("the post goes on foot", R().now() ~= nil, "") T.emit("licence", {kinds = {car = "valid"}, classes = {car = "valid", heavy = "valid"}}) T.wait(60)
end)

T.case("what a career asks for", function()
  start() local against = T.need("against")
  T.ok("nobody keeps papers: every door is open", not against("postal") and not against("guard") and not against("lorry"), "")
  T.mark() T.emit("job_ask", {}) T.wait(120) local n, v = T.sent("may_ask") T.ok("each asks the register for itself", n == 5 and v.need ~= nil and T.sent("course_ask") == 1 and T.sent("job_offer") == 5, n .. " questions, " .. T.sent("job_offer") .. " offers")
  T.emit("may", {id = "city-careers.postal", ok = false, why = "Convicted of robbery", help = "It ends in 12 days"}) T.wait(60) local why, help = against("postal") T.ok("no, with the reason and what helps", why == "Convicted of robbery" and help == "It ends in 12 days" and not against("refuse"), tostring(why))
  T.mark() T.need("start")("postal") T.wait(1000) T.ok("then no shift begins", R().now() == nil and T.told("Convicted of robbery. It ends in 12 days"), T.notices())
  T.emit("may", {id = "city-careers.postal", ok = true}) T.emit("courses", {who = "C3", list = {{id = "guard", name = "Guard", day = 1}}}) T.wait(60)
  T.ok("the courses at the job centre", not against("guard") and against("lorry") == "First the lorry course" and not against("postal"), tostring(against("lorry")))
  T.emit("licence", {kinds = {car = "suspended"}, classes = {car = "suspended", heavy = "none"}}) T.wait(60) T.ok("a licence for the lorry and the bins", against("refuse") == "Your licence is suspended" and not against("postal"), tostring(against("refuse")))
  T.emit("tone", {value = "strict"}) T.emit("job", {has = false}) T.wait(60) T.ok("strict: only with a contract", against("postal") == "Only with a contract", tostring(against("postal"))) T.emit("job", {has = true, id = "postal"}) T.wait(60) T.ok("with one it is fine", not against("postal") and against("guard") == "Only with a contract", "")
  T.emit("licence", {kinds = {car = "valid"}, classes = {car = "valid", heavy = "valid"}}) T.wait(60)      -- the cases after this one drive again
end)

T.case("ranks open something", function()
  start() local m = my().career.guard
  local function has(id) for _ = 1, 12 do for _, e in ipairs(T.need("plan")("guard")) do if e[2] == id then return true end end end return false end
  T.ok("rank 1: the hard one does not come", not has("alarm"), "") m.done = 2 T.ok("rank 2: it does", has("alarm"), "")
  T.need("cfg").long = true T.ok("no long tours yet", not T.need("longTour")("guard"), "") m.done = 5 local long, short = T.need("payOf")("guard", true), T.need("payOf")("guard", false) T.ok("rank 3: long tours, a third more", T.need("longTour")("guard") and math.abs(long / short - 4 / 3) < 0.01 and #T.need("plan")("guard", true) == #T.need("plan")("guard") + 2, short .. " and " .. long)
  local d = {id = "guard", marks = {1, 1, 1, 0}} T.near("rank 3: every mistake counts", T.need("average")(d), 0.75, 0.01) m.done = 10 T.near("rank 4: one is overlooked", T.need("average")(d), 1, 0.01)
  T.ok("no shift asks the same three things twice running", (function() T.need("plan")("guard") local a = table.concat(m.last, " ") T.need("plan")("guard") for _, id in ipairs(m.last) do if a:find(id, 1, true) then return false end end return true end)(), "")
  T.fakeVh("bank_add", function() return false, "the account is shut" end)
  my().owed = 700 local full, add = true, vh.cash_add T.fakeVh("cash_add", function(sum) if full then return false, "the wallet is full" end return add(sum) end) T.press("Fetch the wages") T.wait(200) T.ok("a full wallet: the wage is kept", my().owed == 700, T.notices()) full = false T.press("Fetch the wages") T.wait(200) T.ok("and fetched later", my().owed == 0 and T.purse() == 800, T.notices())
end)

T.case("a wage that nobody takes is kept once and paid once", function()
  start() local cash, bank = vh.cash_add, vh.bank_add
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.mark() T.need("book")("Postal worker", 400) T.wait(60) local owed = my().owed
  T.ok("both refuse: kept for you", owed > 0 and T.told("are kept for you") and T.sent("income") == 0, "$" .. owed) T.ok("in one place only", vh.store.get("job_owed", nil) == nil)
  T.fakeVh("cash_add", cash) T.fakeVh("bank_add", bank) T.need("fetch")(false) T.need("fetch")(false) T.wait(60)
  T.ok("paid once", T.purse() == 100 + owed and my().owed == 0 and T.sent("income") == 1, "$" .. T.purse() .. ", " .. T.sent("income") .. " times")
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) local k, had = vh.bank(), T.purse() T.need("book")("Postal worker", 400) T.wait(60) T.ok("a full wallet: into the account", my().owed == 0 and T.purse() == had and vh.bank() > k, "$" .. vh.bank() - k)
end)
T.case("the register's no runs out when nobody says it again", function()
  start() local against = T.need("against")
  T.emit("may", {id = "city-careers.postal", ok = false, why = "Convicted of robbery"}) T.wait(60) T.ok("a no", against("postal") == "Convicted of robbery", tostring(against("postal")))
  T.need("may").postal.at = vh.ticks() - 46000 T.ok("no answer any more: allowed", not against("postal"), "")
end)

-- The game knows roads only about 400 m around you, and people walk into nothing where there is none.
T.case("a road is known only near you", function()
  start()
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local asked = 0
  T.fakeVh("road_near", function(p) asked = asked + 1 if flat(p, w.at) > 420 then return nil end return {x = p.x, y = math.floor(p.y / 100 + 0.5) * 100, z = 3}, 90 end)      -- a street every 100 m, to the west
  local function beside(p) return math.abs(math.abs(p.y - math.floor(p.y / 100 + 0.5) * 100) - 5) < 0.6 end
  w.at = {x = 1431.5 - 1500, y = 1208.3, z = 2}      -- the post office is 1,500 m away
  local c = begin("lorry")
  T.ok("the shift begins", c ~= nil, T.notices()) if not c then return end
  local d = c.data.depot
  T.ok("the depot is far away", flat(d, w.at) > 420, string.format("%.0f m", flat(d, w.at)))
  w.at = {x = d.x + 200, y = d.y, z = d.z} T.wait(700)
  T.ok("on the way there it moves beside its road", c.goal and beside(c.goal) and beside(d) and c.data.depot.z == 3, c.goal and string.format("%.1f, %.1f", c.goal.x, c.goal.y) or "no goal")
  play(function() return at("stop") and c.goal end)
  T.wait(400)
  local far = flat(c.goal, w.at)
  T.ok("a stop is a drive away, not across the street", far > 230, string.format("%.0f m", far))
  local step_ = c.data.at
  w.at = {x = c.goal.x + 200, y = c.goal.y, z = 3} T.wait(700)
  T.ok("and it lies beside a road", c.data.at == step_ and beside(c.goal), string.format("%.1f, %.1f", c.goal.x, c.goal.y))
  T.ok("the whole shift can be played", play() and my().career.lorry.done == 1, "")
  local well, bad, sum = 0, 0, 0 for _, m in pairs(my().career) do well, bad, sum = well + m.done, bad + m.bad, sum + m.sum end
  T.ok("and the page says what all careers have counted", sum > 0 and T.says("All careers so far") == string.format("%d shifts, %d of them not well, $%d earned", well + bad, bad, sum), T.says("All careers so far"))
  local kept = my().career for _, m in pairs(kept) do T.keep(m) m.done, m.bad, m.sum = 0, 0, 0 end
  T.ok("before the first shift it says so", T.says("All careers so far") == "no shift yet", T.says("All careers so far"))
end)

T.case("the other character in the middle of a shift, without a load", function()
  start() local c = begin("refuse") play(function() return at("stop") end)
  local at_ = c.data.at
  w.key = 0xC4 T.wait(2600)
  T.ok("the shift is not hers", T.need("who") == "C4" and R().now() == nil and my().run == nil, tostring(R().now() ~= nil))
  T.wait(500) T.ok("nothing of it was written into her book", my().run == nil and my().career.refuse.done == 0, "")
  w.key = 0xC3 T.wait(2600) T.ok("it waits for him", my().run ~= nil and my().run.id == "refuse" and my().run.at >= at_, "")
end)

T.case("two characters", function()
  start() begin("postal") play() T.ok("Jason has done one", my().career.postal.done == 1, "")
  begin("refuse") play(function() return at("stop") end) w.key = 0xC4 T.emit("player_spawned", {}) T.wait(300)
  T.ok("Lucia knows nothing of it", T.need("who") == "C4" and my().career.postal.done == 0 and my().run == nil, tostring(T.need("who")))
  begin("lorry") play() T.ok("she drives for herself", my().career.lorry.done == 1, "")
  w.key = 0xC3 T.emit("player_spawned", {}) T.wait(300) T.ok("his shift still waits for him", my().run ~= nil and my().run.id == "refuse" and my().career.lorry.done == 0, "")
end)

T.case("the evening school", function()
  start() local s = T.get("school")
  T.press("Book-keeping") T.wait(100) T.ok("in the morning the school is closed", R().now() == nil and T.told("from six to ten"), T.notices())
  w.hour = 19 T.need("cfg").people = false
  for lesson = 1, 3 do T.mark() T.press("Book-keeping") T.wait(200) play() T.ok("lesson " .. lesson, my().school["school-1"] == lesson, tostring(my().school["school-1"])) if lesson == 1 then T.press("Book-keeping") T.wait(100) T.ok("one an evening", R().now() == nil and T.told("One lesson an evening"), T.notices()) end w.day = w.day + 1 end
  local n, v = T.sent("course_done") T.ok("finished: told as a course, no points", n == 1 and v.id == "school-1" and v.points == 0, tostring(v and v.id)) T.ok("three percent more pay", T.need("payOf")("postal") == math.floor(1333 * 1.03 + 0.5), T.need("payOf")("postal"))
  T.mark() T.emit("contacts_ask", {}) T.wait(80) n, v = T.sent("contacts") T.ok("on the phone", n == 1 and #v.list[1].acts >= 3, "") T.emit("contact_call", {from = "city-careers", id = "office", act = "school:2"}) T.wait(200) T.ok("a lesson from there", R().now() ~= nil and R().now().title == "Law for every day", "")
  w.story = true T.wait(900) w.story = false T.ok("a mission: the lesson is over and costs nothing", R().now() == nil and (my().school["school-2"] or 0) == 0 and my().lesson ~= w.day and T.told("costs nothing"), T.notices())
end)

-- A stand-in for Shops and counters: it has these rooms, brings you in and lets you go, as houses.txt has them, in metres around (x, y).
local function shops(rooms, x, y, move, where)
  local o, emit = {went = {}, x = x, y = y}, T.need("_ENV").vh.emit
  local function spot(q) return {x = x + q[1], y = y + q[2], z = 11.3 + (q[4] or 0), h = q[3]} end
  local function later(name, v) vh.after(30, function() T.emit(name, v) end) end
  T.fakeVh("emit", function(name, v)
    if name == "inside_ask" then local list = {} for id in pairs(rooms) do if not o.none then list[#list + 1] = id end end later("inside_state", {from = "shops", list = list})
    elseif name == "inside_go" then
      local spots = {} for id, q in pairs(rooms[v.id] or {}) do spots[id] = spot(q) end
      if o.no or not rooms[v.id] then later("inside_ready", {["for"] = v.from, id = v.id, ok = false, why = o.no or "no such room", spots = {}})
      else
        o.went[#o.went + 1], o.id, o.last, o.back = v.id, v.id, v, o.back or where()
        local at = spots[v.spot] or spot({0, 1, 0}) move({x = at.x, y = at.y, z = at.z + 1})
        later("inside_ready", {["for"] = v.from, id = v.id, ok = true, spots = spots})
      end
    elseif name == "inside_hold" then o.held = (o.held or 0) + 1
    elseif name == "inside_leave" and o.id then
      local id = o.id o.id = nil
      if not v.here then move(v.to and {x = v.to.x, y = v.to.y, z = v.to.z + 1} or o.back) end
      o.back, o.gone = nil, v.here and "drop" or "back"
      later("inside_left", {["for"] = v.from, id = id, why = "done"})
    end
    return emit(name, v)
  end)
  return o
end
T.case("the evening school in the classroom", function()
  start() w.hour = 19
  local o = shops({class = {row = {-0.45, 6.8, 0}, board = {0.9, 11.7, 0}}}, -2647, -3494, function(p) w.at = {x = p.x, y = p.y, z = p.z} end, function() return w.at end)
  T.press("Book-keeping") T.wait(200) play()
  T.ok("the lesson is in there", #o.went == 1 and o.went[1] == "class" and o.last.spot == "row", #o.went) T.ok("and it counts", my().school["school-1"] == 1, tostring(my().school["school-1"]))
  T.till(6000, function() return o.id == nil end) T.ok("then out again, where you went in", o.id == nil and o.gone == "back")
  w.day = w.day + 1 T.press("Book-keeping") T.till(9000, function() step() return o.id ~= nil end) T.wait(200) w.story = true T.wait(900) w.story = false T.ok("a mission in the middle: out of the room", R().now() == nil and o.id == nil)
  w.day = w.day + 1 T.press("Book-keeping") T.till(9000, function() step() return o.id ~= nil or #o.went == 3 end) R().stop("arrested") T.wait(3500)      -- called off while the picture is still dark
  T.ok("called off behind the dark picture: out of the room, no error", R().now() == nil and #o.went == 3 and o.id == nil, tostring(o.id))
  w.day, o.no = w.day + 1, "setup" T.press("Book-keeping") T.wait(200) play() T.ok("no room: at the door, as before", my().school["school-1"] == 2, tostring(my().school["school-1"]))
end)

T.case("helping", function()
  start()
  for i = 1, 3 do T.mark() T.press("Food bank") T.till(1500, function() return R().now() ~= nil end) play() w.day = w.day + 1 end
  local n, v = T.sent("volunteered") T.ok("without City rhythm it is ours", n == 1 and v.kind == "bank" and v.total == 3 and T.sent("income") == 0, tostring(v and v.total)) T.ok("the city hears of it", select(2, T.sent("deed")).what == "volunteer", "")
  T.mark() T.emit("vouch_ask", {id = "judge", ["for"] = "a pardon", n = 1}) T.wait(80) n, v = T.sent("vouch") T.ok("they speak up for you", n == 1 and v.id == "judge" and v.list[1].trust == 65, tostring(v and v.list[1].trust))
  w.day = w.day + 20 T.mark() T.emit("vouch_ask", {id = "late"}) T.wait(80) T.ok("not after two weeks of silence", T.sent("vouch") == 0, "")
  T.mark() T.press("Food bank") T.emit("contacts", {from = "city-rhythm", list = {{id = "volunteer", name = "Helping hands"}}}) T.till(1500, function() return T.sent("contact_call") > 0 end) n, v = T.sent("contact_call") T.ok("with City rhythm it is theirs", n == 1 and v.from == "city-rhythm" and v.act == "bank" and R().now() == nil, "")
end)

-- A career against every end that is not its own. With people and a vehicle, so that there is something to give back. Two of the five:
-- all of them run on round.lua and differ in their plan only, the test has 300 s, and each shift here costs nearly two of them. The guard
-- (broken off, a cell) and the refuse round (a mission, a load, a death) have these ends in the cases above.
T.case("every career ends cleanly, however it ends", function()
  start() T.need("cfg").people, T.need("cfg").vehicle = true, true
  local made, let, marks, ours = {}, {}, 0, 0
  local car, add, remove = vh.spawn_vehicle, vh.marker_add, vh.marker_remove
  T.fakeVh("spawn_vehicle", function(...) local e = car(...) if e then made[#made + 1] = e end return e end)
  for _, name in ipairs({"release", "delete"}) do T.fakeVh(name, function(e) let[tostring(e)] = true return true end) end
  T.fakeVh("marker_add", function(...) marks = marks + 1 return add(...) end) T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.later(function() for _, e in ipairs(made) do vh.delete(e) end end)
  local function have() local n = #T.get("people", "=stage") for _, x in ipairs(made) do if not let[tostring(x)] then n = n + 1 end end return n end
  local function gone() T.till(900, function() return R().now() == nil end) T.wait(50) end      -- as soon as the round has seen it
  local ENDS = {
    {"a mission", function() w.story = true gone() w.story = false end, kept = true},
    {"you die", function() w.dead = true gone() w.dead = false end, kept = true},
    {"a load", function() T.emit("player_spawned", {}) gone() end, kept = true},
    {"the mod is switched off", function() R().stop("switched off") gone() end, kept = true},      -- what round.lua does in vh.on_stop
    {"a cell", function() T.emit("custody", {on = true, place = "x"}) gone() T.emit("custody", {on = false}) end, why = "arrested"},
    {"broken off", function() T.press("End the shift") gone() end},
  }
  for _, id in ipairs({"server", "lorry"}) do
    for _, e in ipairs(ENDS) do
      local name = id .. ", " .. e[1]
      my().run = nil T.set("held", nil) T.set("starting", false)
      local c = begin(id)
      if c then play(function() return have() > 0 end, 40) end      -- until somebody or something of ours is there
      if not c or not R().now() then T.fail(name .. ": a shift on its way", T.notices()) else
        local had = have()
        ours = ours + had
        T.mark() e[2]()
        local left = 0 for _, x in ipairs(made) do if not let[tostring(x)] then left = left + 1 end end
        local jobs, job = T.sent("job_on") local overs, over = T.sent("job_over")
        T.ok(name .. ": nothing goes on, nothing is asked", R().now() == nil and T.panel() == nil and marks == 0, marks .. " markers")
        T.ok(name .. ": nobody and nothing stays ours", #T.get("people", "=stage") == 0 and #T.get("sets", "=stage") == 0 and left == 0, #T.get("people", "=stage") .. " people, " .. left .. " vehicles left of " .. had .. " people and vehicles")
        T.ok(name .. ": the others hear that you work no longer", jobs >= 1 and job.on == false and job.id == id, jobs)
        if e.kept then T.ok(name .. ": the shift waits for you, and Work hears of no end", my().run ~= nil and my().run.id == id and overs == 0, overs)
        else T.ok(name .. ": the shift is over, not well, and Work hears why", my().run == nil and overs == 1 and over.good == false and over.why == e.why, tostring(over and over.why)) end
      end
      R().stop("the next one") T.wait(50) T.set("held", nil)
    end
  end
  T.ok("and there was somebody or something to give back in most of them", ours >= 9, ours .. " people and vehicles in 12 shifts")
end)

T.case("people and a vehicle", function()
  start() T.need("cfg").people, T.need("cfg").vehicle = true, true
  local people, cars, gone = 0, 0, 0
  T.fakeVh("find_model", function(name) return name and 0x77 or nil end)
  T.fakeVh("spawn_ped", function() people = people + 1 return nil end) T.fakeVh("spawn_vehicle", function() cars = cars + 1 return nil end) T.fakeVh("spawn_object", function() gone = gone + 1 return nil end)
  begin("refuse") T.ok("nothing can be made: the shift goes on with voices and your own car", play() and my().career.refuse.done == 1 and cars == 1 and people > 0, people .. " people, " .. cars .. " car, " .. gone .. " things tried")
end)

T.case("everybody who came has gone again", function()
  start() T.need("cfg").people, T.need("cfg").vehicle = true, true
  local most = 0
  begin("server") for _ = 1, 1500 do if not step() then break end most = math.max(most, #T.get("people", "=stage")) end
  T.ok("never more than three people", most <= 3 and my().career.server.done == 1, most .. " at once") T.ok("nobody and nothing is left", #T.get("people", "=stage") == 0 and #T.get("sets", "=stage") == 0, "")
  T.need("cfg").people = false begin("postal") play(function() return at("stop") end) T.need("R").stop("switched off") T.wait(100) T.ok("switched off in between: the shift is kept", my().run ~= nil and T.panel() == nil, "")
end)
