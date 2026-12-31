-- Test of City services, the fire service: the order of the crew, what you tell them, what you lit yourself, false alarms and the part of the
-- shared scene (fire.lua). test.lua loads it with its own world: crews() puts its cardboard crew there, state() -> w, s; own(name, fn).
return function(T, W)
  local CAR, ONE, TWO = W.CAR, W.ONE, W.TWO
  local WRECK, SITS, SEES = 900071, 900072, 900073
  local w, s
  local function F() return T.need("fire") end
  local function job() return F().job() end
  local function world()
    F().stop()
    W.crews()
    w, s = W.state()
    T.set("LEAST", 5, "=fire") T.set("CLEAR", 200, "=fire")
    T.later(function() T.set("LEAST", 5, "=fire") T.set("CLEAR", 2500, "=fire") end)
    T.set("S", T.need("S"), "=fire") T.set("callAgain", 0, "=fire") F().alarms = 0 T.later(function() F().alarms = 0 vh.store.set("fire.alarms", nil) end) T.set("shot", nil, "=fire")
    w.at[SITS], w.at[SEES], w.out, w.talks = {x = 30, y = 0, z = 5}, {x = 22, y = 4, z = 5}, {}, {}
    w.people = {}
    T.fakeVh("nearby_people", function() return w.people end)
    T.fakeVh("talk", function(o) w.talks[#w.talks + 1] = o return 910000 + #w.talks end)
    T.fakeVh("note_close", function(id) w.closed = id end)
    W.own("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return w.blind ~= true end)
    W.own("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function() return false end)
    T.mark()
  end
  local function burns(x) w.burning = WRECK w.at[WRECK] = {x = x or 20, y = 0, z = 5} end
  local function asked(text) return function() for _, o in ipairs(w.talks) do if o.text:find(text, 1, true) then return o end end end end
  local function answer(text, id)
    local o
    T.till(15000, function() o = asked(text)() return o ~= nil or job() == nil end)
    if o and not o.given then o.given = true o.on_answer(id) end
    return o
  end
  local function working() return T.till(12000, function() return job() and job().unit and job().unit.state == "working" end) end
  local function over(free)                       -- they work, and then it is over: nobody waits here for the seconds they need
    return T.till(40000, function()
      local j = job()
      if j and j.unit and j.unit.state == "working" then
        if j.empty then if j.answer and j.answer.done then j.work = 30 end elseif j.work < 40 then j.work = math.max(j.work, 6) end
      end
      return j == nil or free and j.free ~= nil
    end)
  end

  T.case("the crew works in an order", function()
    world() burns()
    T.press("Call the fire service")
    if not T.ok("they work", working(), T.notices()) then return end
    T.till(8000, function() return w.poser ~= nil end)
    T.ok("the second one has the hose", w.poser == TWO, tostring(w.poser))
    T.ok("the first one walks round it", T.till(6000, function() return job() and job().round end) and w.at[ONE] and math.abs(math.sqrt((w.at[ONE].x - 20) ^ 2 + w.at[ONE].y ^ 2) - 7) < 0.5)
    w.people = {SEES} w.at[SEES] = {x = 23, y = 3, z = 5}
    if job() then job().work = 6 end
    T.ok("then keeps people back", T.till(9000, function() return w.at[SEES].x > 28 end), w.at[SEES].x)
    local before = F().count or 0
    T.ok("and it is out", over() and w.burning == nil and T.told("The fire is out"), T.notices())
    do
      local k, v = T.sent("news")
      T.ok("the paper hears that a fire was put out", k == 1 and v.kind == "city" and v.from == "city-services" and v.text:find("The fire service put out a", 1, true) == 1, k .. ": " .. tostring(v and v.text))
      T.ok("and the page counts it beside \"not called\"", (F().count or 0) == before + 1 and tostring(T.says("Fire service")):find((before + 1) .. " put out so far", 1, true) ~= nil, tostring(T.says("Fire service")))
    end
  end)
  T.case("what you tell the crew", function()
    world() burns(14) s.at = {x = 5, y = 0, z = 5}
    w.people, w.inside[SITS] = {SITS}, nil
    W.own("PED::GET_VEHICLE_PED_IS_USING", function(e) return e == SITS and not w.out[e] and WRECK or w.inside[e] and CAR or nil end)
    W.own("TASK::TASK_LEAVE_ANY_VEHICLE", function(e) w.out[e] = true w.inside[e] = nil w.at[e] = w.at[e] or {x = w.at[CAR].x, y = w.at[CAR].y, z = 5} end)
    T.press("Call the fire service")
    local o = answer("What burnt first", "car")
    T.ok("they ask what burnt first", o ~= nil and #o.options == 3, o and #o.options)
    T.ok("right: they know where to begin", job() and job().told == "right")
    T.ok("and whether somebody is in the car", answer("still in the car", "yes") ~= nil and w.out[SITS] == true)
    T.ok("that helped", over() and T.told("What you told them helped"), T.notices())
    world() burns(14) s.at = {x = 5, y = 0, z = 5}
    T.press("Call the fire service")
    answer("What burnt first", "ground")
    T.ok("wrong: it takes them longer", job() and job().told == "wrong")
    answer("still in the car", "yes")
    T.ok("an empty car searched first", over() and T.told("searched an empty car"), T.notices())
    world() burns(14) s.at = {x = 5, y = 0, z = 5}
    T.press("Call the fire service")
    answer("What burnt first", nil) answer("still in the car", nil)
    T.ok("no answer: no harm", job() and job().told == nil and T.sent("offence") == 0, T.notices())
  end)
  T.case("a fire you lit yourself", function()
    local function lit(blind, near)
      world() burns(14) s.at = {x = 5, y = 0, z = 5}
      w.blind, w.people = blind, {SEES}
      T.set("shot", {x = 5, y = 0, at = vh.ticks()}, "=fire") T.set("seen", nil, "=fire")
      if not near then s.at = {x = -8, y = 0, z = 5} end
      T.press("Call the fire service")
    end
    lit(false) over()
    local count, o = T.sent("offence")
    T.ok("somebody saw it: an offence with evidence", count == 1 and o.what == "arson" and o.grade == 2 and o.seen == "witness" and o.evidence == 50, o and tostring(o.evidence))
    lit(true) over()
    T.ok("nobody saw it: nothing", T.sent("offence") == 0 and T.told("Nothing to pay"), T.notices())
    lit(true, true) answer("What burnt first", "me") over()
    count, o = T.sent("offence")
    T.ok("you own up: a small one", count == 1 and o.grade == 1 and o.seen == "officer" and T.told("it counts for you"), T.notices())
  end)
  T.case("a false alarm", function()
    world()
    T.press("Call the fire service")
    T.ok("once is only a word", job() == nil and T.told("Nothing burns near you"), T.notices())
    T.press("Call the fire service")
    if not T.ok("twice, and they come", job() ~= nil and job().empty, T.notices()) then return end
    working() if job() then job().work = 5 end
    T.ok("they ask where it burns", answer("Where does it burn", "wrong") ~= nil)
    T.ok("the first time costs nothing", over() and T.sent("offence") == 0 and T.told("next time"), T.notices())
    T.mark() w.talks = {} w.spawned = 0
    T.press("Call the fire service") T.press("Call the fire service")
    working() if job() then job().work = 5 end answer("Where does it burn", "out") over()
    local count, o = T.sent("offence")
    T.ok("the second one is written down", count == 1 and o.what == "a false alarm" and o.grade == 1 and o.fine == 150 and o.evidence == 70, T.notices())
    T.ok("without the part Police Supremacy the city bills you itself", vh.cash() == 850 and T.told("The city bills you $150"), "$" .. vh.cash() .. ", " .. T.notices())
    do
      local cfg = T.need("cfg") T.later(function() cfg.alarmbill = true end)
      T.ok("that is a switch of the page, on at first", cfg.alarmbill == true and F().alarmBill() == 150, tostring(cfg.alarmbill))
      cfg.alarmbill = false T.ok("off: no bill, it is only written down", F().alarmBill() == nil)
      local police = true
      cfg.alarmbill = true T.fakeVh("better", {running = function(part) return police and part == "police-supremacy" end, level = function() end})
      T.ok("with Police Supremacy the fine is theirs: no bill of the city either", F().alarmBill() == nil) police = false
      T.ok("life is relaxed, as at first: the first false alarm is only a word", F().firstCounts() == false)
      T.emit("tone", {value = "strict", from = "a test", chosen = true}) T.wait(60) T.later(function() T.set("tone", "relaxed") end)
      T.ok("the player chose a strict life (event tone): the first one counts already", F().firstCounts() == true)
      T.emit("tone", {value = "relaxed", from = "a test", chosen = true}) T.wait(60)
      T.ok("and back", F().firstCounts() == false)
    end
    world()
    T.press("Call the fire service") T.press("Call the fire service")
    working() burns(12)
    T.ok("it burns after all: they put it out", over() and w.burning == nil and T.sent("offence") == 0 and T.told("The fire is out"), T.notices())
  end)
  T.case("the engine of a shared scene", function()
    local heard, safe, id = {}, true, 0
    local function hear(state) heard[#heard + 1] = state end
    local function said() return table.concat(heard, " ") end
    local function open(o)
      heard, id = {}, id + 1
      o.id, o.at, o.safe = "x:" .. id, o.at or {x = 20, y = 0, z = 5}, function() return safe end
      return F().incident(o, hear)
    end
    world() burns() safe = false
    T.ok("it comes", open{fire = true, trapped = 1} == true and said() == "coming", said())
    T.ok("not safe: it waits beside its engine", T.till(15000, function() return heard[#heard] == "waiting" end) and w.burning ~= nil and math.abs(w.at[ONE].x - w.at[CAR].x) < 3, said())
    T.wait(300) T.ok("and says it once", said() == "coming waiting", said())
    safe = true
    T.ok("safe: here, the fire first", over(true) and job() and w.burning == nil and said() == "coming waiting here", said())
    if job() then job().free = 19 end
    T.ok("then the trapped one, one done for both", over() and said() == "coming waiting here done", said())
    T.ok("its own notices are quiet", not T.told("The fire is out") and not T.told("on its way"), T.notices())
    world()
    open{fire = false, trapped = 1}
    working() T.wait(300)
    T.ok("somebody trapped, no fire: they kneel at the car", job() and job().free ~= nil and F().text(tostring) == "Freeing somebody", F().text(tostring))
    if job() then job().free = 19 end
    T.ok("about twenty seconds, and free", over() and said() == "coming here done", said())
    world() burns() safe = true
    open{fire = true, trapped = 0}
    T.ok("they work", working() and T.till(3000, function() return said() == "coming here" end), said())
    if job() then job().work = 0 end
    safe = false
    T.ok("shots begin: they stop and go back to their engine", T.till(12000, function() return job() and job().waits and job().unit.state == "working" end) and said() == "coming here waiting" and math.abs(w.at[ONE].x - w.at[CAR].x) < 3, said())
    safe = true
    T.ok("safe again: they go on, and it is out", over() and w.burning == nil and said() == "coming here waiting here done", said())
  end)
  T.case("the scene and an engine that is there already", function()
    local heard = {}
    local function hear(state, text) heard[#heard + 1] = state heard.text = text end
    world() burns() w.stuck = true
    T.press("Call the fire service") T.wait(300)
    local was = job()
    T.ok("within 45 m it is taken over", F().incident({id = "a", at = {x = 40, y = 0, z = 5}, fire = true, trapped = 0, safe = function() return true end}, hear) == true and job() == was and w.spawned <= 4, w.spawned)
    local ok, why = F().incident({id = "b", at = {x = 20, y = 0, z = 5}, fire = true}, hear)
    T.ok("one scene at a time", ok == false and type(why) == "string", tostring(why))
    F().incidentStop("b") T.ok("another scene stops nothing", job() == was)
    T.mark() heard = {} F().incidentStop("a")
    T.ok("called off: it drives home without a word", job() == nil and #heard == 0 and T.notices() == "", T.notices())
    world() burns() w.none = true
    F().incident({id = "c", at = {x = 20, y = 0, z = 5}, fire = true}, hear)
    T.ok("no engine: none, and why", T.till(20000, function() return heard[#heard] == "none" end) and type(heard.text) == "string" and not T.told("gets through"), table.concat(heard, " "))
    world() w.fire = {x = 30, y = 0, n = 2, forever = true} heard = {}
    F().incident({id = "d", at = {x = 30, y = 0, z = 5}, fire = true, safe = function() return true end}, hear)
    working() T.till(9000, function() return job() == nil or job().work > 1 end) if job() then job().work = 44.5 end
    T.ok("it burns on: none, and why", over() and heard[#heard] == "none" and heard.text == "it goes on burning", table.concat(heard, " "))
    world() burns() w.stuck = true heard = {}
    F().incident({id = "e", at = {x = 20, y = 0, z = 5}, fire = true}, hear) T.wait(300) F().stop("a mission begins")
    T.ok("a mission: the scene hears it", heard[#heard] == "none" and not T.told("a mission begins"), table.concat(heard, " "))
  end)
end
