-- Test of front.lua (docs/mod-tests.md): what happens right in front of you on duty. test.lua runs it.
return function(T, C)
  local U, H, F, W, crowd, cars, does, back
  local EV = "street-life"
  local function town()
    C.town(1) U, H, W = C.U(), T.need("H"), C.W() F = H.front crowd, cars, does, back = {}, {}, {}, {}
    T.toggle("Right in front of you", true) T.set("onDuty", true)
    for _, r in ipairs({"Thieves and muggers", "Fights and angry drivers", "Car thieves", "Shots", "Quarrels, and somebody who waves"}) do T.toggle(r, true) end
    T.toggle("Search whoever you arrest", false) T.toggle("A report after an arrest", false) T.toggle("Calls that turn out differently", false)
    T.fakeVh("nearby_people", function() return crowd end) T.fakeVh("nearby_vehicles", function() return cars end) T.fakeVh("adopt", function(e) if back.no then return false, "taken" end return true end)
    T.fake("PED::IS_PED_SHOOTING", function(p) return does[C.id(p)] == "shots" end) T.fake("PED::IS_PED_JACKING", function(p) return does[C.id(p)] == "jack" end)
    T.fake("PED::IS_PED_IN_MELEE_COMBAT", function(p) return does[C.id(p)] == "blows" end) T.fake("PED::IS_PED_IN_COMBAT", false) T.fake("PED::IS_PED_HUMAN", true) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(p) return does.mission == C.id(p) end)
    T.later(function() F.over("the test is over") if C.call() then T.need("close")() end T.set("onDuty", false) end)
  end
  local function fresh()
    if C.call() then T.need("close")() end
    F.over("the next one") C.sit(C.me(), nil) C.put(C.me(), 0, 0) crowd, does, back.no = {}, {}, nil
    T.set("nextAt", 0, "=front") T.set("quietTill", 0, "=front") T.set("lookAt", 0, "=front") T.mark()
  end
  local function somebody(m) local p = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 1, y = 1, z = 5}, 0) C.put(p, m or 15, 0) crowd[#crowd + 1] = p return p end
  local function event(kind, p, more) local v = {id = EV, kind = kind, at = {x = 15, y = 0, z = 5}, who = p and tostring(p) or nil} for k, x in pairs(more or {}) do v[k] = x end T.emit("event_running", v) T.wait(40) end
  local function given(kind, p, car) T.emit("event_given", {id = EV, kind = kind, who = tostring(p), car = car and tostring(car) or nil}) T.wait(40) end
  local function on() return T.get("at", "=front") end

  C.outside("patrol: a thief right in front of you", function()
    town() fresh()
    local p = somebody() event("snatch", p) T.ok("a question, and nobody is touched yet", on() and T.panel() and T.panel().text:find("Is it yours", 1, true) ~= nil and T.sent("event_take") == 0, T.notices())
    T.answer("yes") T.wait(40) local k, v = T.sent("event_take") T.ok("yes: the event is asked for them", k == 1 and v.id == EV and v.kind == "snatch" and v.from == "police-duty")
    given("snatch", p) local c = C.call() T.ok("they are yours, and they run", c and c.suspect == p and c.state == "running" and c.kind.act == "theft" and on() == nil, T.notices())
    C.arrest() T.ok("arrested as ever", T.need("arrest").has(p) or C.call() == nil) T.need("arrest").stop()
    fresh() T.set("nextAt", vh.ticks() + 60000, "=front") event("snatch", somebody()) T.ok("not again within the minutes", on() == nil and T.panel() == nil)
    fresh() event("snatch", somebody()) T.answer("no") T.wait(40) T.ok("no: it stays without you, and nothing is asked for", on() == nil and T.sent("event_take") == 0 and C.call() == nil and T.get("nextAt", "=front") > vh.ticks())
    fresh() event("snatch", somebody()) T.answer(nil, "time") T.wait(40) T.ok("no answer is a no", on() == nil and T.sent("event_take") == 0)
    fresh() p = somebody() event("fight", p) T.answer("yes") T.wait(40) back.no = true given("fight", p) T.ok("they cannot be taken over: said, and nothing begins", on() == nil and C.call() == nil and T.told("they are gone"), T.notices())
    fresh() p = somebody() event("fight", p) T.answer("yes") T.wait(40) on().taken = vh.ticks() - 4000 F.tick(vh.ticks()) T.ok("nobody answers: over after three seconds", on() == nil and T.told("they are gone"))
    fresh() p = somebody() event("fight", p) T.answer("yes") T.wait(40) crowd = {} given("fight", p) T.ok("they are nowhere: over", on() == nil and C.call() == nil)
    fresh() p = somebody() given("snatch", p) T.ok("somebody hands over what nobody asked for", C.call() == nil)
    fresh() event("wallet", somebody()) event("nonsense", nil, {at = "here"}) T.emit("event_running", {id = "arena"}) T.emit("event_running", "x") T.wait(40) T.ok("what is no police work is left alone", on() == nil)
    fresh() T.toggle("Thieves and muggers", false) event("snatch", somebody()) T.ok("switched off, this kind only", on() == nil) event("fight", somebody()) T.ok("the others go on", on() ~= nil)
  end)

  C.outside("patrol: a car thief right in front of you", function()
    town() fresh()
    local p, car = somebody(), C.car() C.sit(p, car) C.put(p, 20, 0) cars = {car}
    event("thief", p, {car = tostring(car)}) T.answer("yes") T.wait(40) given("thief", p, car) local c = C.call()
    T.ok("a car chase as every other one", c and c.suspect == p and c.kind.act == "cartheft" and T.told("After them"), T.notices())
  end)

  C.outside("patrol: every end of what is in front of you", function()
    town()
    local ends = {{"too far", function() C.put(C.me(), 300, 0) end}, {"three minutes", function() on().since = vh.ticks() - 200000 end}, {"the event is silent", function() on().seen = vh.ticks() - 10000 end},
      {"a mission", function() W.mission = true end}, {"off duty", function() T.set("onDuty", false) end}, {"a load", function() T.emit("player_spawned", {}) T.wait(60) end}, {"switched off", function() T.toggle("Right in front of you", false) end}}
    for _, e in ipairs(ends) do
      fresh() T.set("onDuty", true) event("snatch", somebody()) local was = on() ~= nil e[2]() F.tick(vh.ticks()) T.wait(40)
      T.ok(e[1] .. ": closed without a word", was and on() == nil and T.panel() == nil and C.call() == nil, tostring(was)) W.mission = nil T.toggle("Right in front of you", true)
    end
    T.set("onDuty", true) fresh() T.press("Call me now") F.tick(vh.ticks()) event("snatch", somebody()) T.ok("not beside a call, and not in the minute after", on() == nil and T.get("quietTill", "=front") > vh.ticks() + 50000)
  end)

  C.outside("patrol: what the people of the street do themselves", function()
    town()
    for _, what in ipairs({"shots", "jack", "blows"}) do
      fresh() local p = somebody() does[C.id(p)] = what F.tick(vh.ticks()) T.ok(what .. ": seen, and asked", on() and on().kind == what and T.panel() ~= nil and T.sent("event_take") == 0)
      T.answer("yes") T.wait(40) T.ok(what .. ": yours", C.call() and C.call().suspect == p and (what ~= "shots" or C.call().kind.armed ~= nil), T.notices())
    end
    fresh() local p = somebody() does[C.id(p)] = "jack" T.set("nextAt", vh.ticks() + 60000, "=front") F.tick(vh.ticks()) T.ok("a small thing waits for the minutes", on() == nil) does[C.id(p)] = "shots" T.set("lookAt", 0, "=front") F.tick(vh.ticks()) T.ok("shots do not", on() ~= nil)
    T.answer("no") T.wait(40) T.set("lookAt", 0, "=front") F.tick(vh.ticks()) T.ok("not yours: a minute of quiet", on() == nil)
    fresh() p = somebody() does[C.id(p)] = "shots" does.mission = C.id(p) F.tick(vh.ticks()) T.ok("nobody of a mission", on() == nil)
    fresh() p = somebody() does[C.id(p)] = "shots" T.fakeVh("story_person", function() return true end) F.tick(vh.ticks()) T.ok("nobody of the story", on() == nil) T.fakeVh("story_person", function() return false end)
    fresh() p = somebody() does[C.id(p)] = "blows" F.tick(vh.ticks()) C.dead(p) T.answer("yes") T.wait(40) T.ok("dead before you say yes", on() == nil and C.call() == nil and T.told("they are gone")) C.dead(p, true)
  end)

  C.outside("patrol: a quarrel, and somebody who waves", function()
    town() fresh()
    event("quarrel", somebody()) T.ok("a quarrel: a word, and no question", on() and on().settle and T.panel() == nil and T.told("quarrel in front of you"), T.notices())
    local was = U.my.standing T.emit("world_event_done", {kind = "quarrel"}) T.wait(40) T.ok("settled: it stands in your book", on() == nil and U.my.standing > was and H.book.my.list[#H.book.my.list].what:find("quarrel", 1, true) ~= nil, T.notices())
    T.emit("world_event_done", {kind = "quarrel"}) T.wait(40) T.ok("once", #H.book.my.list < 2 or H.book.my.list[#H.book.my.list - 1].what ~= H.book.my.list[#H.book.my.list].what)
    local S, gave = T.need("S"), 0 T.keep(S) S.borrow = function() return true end S.give = function() gave = gave + 1 end S.seen = function() return true end T.fake("ENTITY::GET_ENTITY_SPEED", 0) T.fake("PED::IS_PED_ON_FOOT", true)
    fresh() local p = somebody(18) C.luck(0) F.tick(vh.ticks()) T.ok("somebody waves", on() and on().kind == "wave" and T.told("waves at you") and C.uses()["What is it?"] ~= nil, T.notices())
    C.use("What is it?") T.answer("ok") T.wait(60) T.ok("they send you after somebody: a call", on() == nil and gave == 1 and (C.call() ~= nil or U.case ~= nil), T.notices())
    fresh() if U.case then T.press("Give up this call") end p = somebody(18) C.luck(0) F.tick(vh.ticks()) local w = on() C.luck(0.9) C.use("What is it?") was = U.my.standing T.answer("ok") T.wait(60) T.ok("or it is only a small thing", w and C.call() == nil and U.my.standing == was + 1 and gave == 2)
    fresh() p = somebody(18) C.luck(0) F.tick(vh.ticks()) w = on() on().since = vh.ticks() - 56000 F.tick(vh.ticks()) T.ok("you walk on: given back, no key stays", w and on() == nil and gave == 3 and T.panel() == nil, gave)
  end)
end
