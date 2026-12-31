-- The ambulance call with real cases (medic.lua, medic_cases.lua): what helps and what harms in each of them, looks and
-- treatments that take time, the bag, every decision, the ride and what happens on it. Loaded by test.lua, whose stage it uses: G.
return function(vh, T, G)
  local PATIENT = 2
  local CARE = "Real cases at the patient"
  local function long(name, fn) T.case(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end
  local function C() return T.need("C", "=medic") end
  local function call() return T.get("call") end
  local function id(e) return tostring(e) end
  local function pool()                                         -- outside the game the same few people and one car again and again: making them takes time there
    if not T.rehearsal then return end
    for name, many in pairs({spawn_ped = 3, spawn_vehicle = 1}) do
      local real, all, i = vh[name], {}, 0
      T.fakeVh(name, function(m, where, h) i = i % many + 1 if not all[i] then all[i] = real(m, where, h) else G.again(all[i], where) end return all[i] end)
    end
  end
  local function stage() G.stage() T.toggle(CARE, true) T.toggle("Drive patients to a hospital", true) T.toggle("The day after", false) T.toggle("Not everybody is easy", false) T.toggle("Unsafe places", false) T.keep(T.need("bag", "=medic")) T.set("bag", {}, "=medic") pool()
    T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", true) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true) end
  local function start(case, kind)                              -- a call with this case, and you are beside them
    G.free() T.set("nextCase", {id = case, kind = kind or 1}, "=medic")
    local c = G.work(PATIENT) G.off(2)
    return c, c.folk[1]
  end
  local GROUP = {} for _, g in ipairs({"hands", "wounds", "medicine", "measure"}) do GROUP[g] = true end
  local function group(what) for g in pairs(GROUP) do for _, one in ipairs(C().groups[g]) do if one == what then return g end end end end
  local function act(what)                                      -- choose it, and the time it takes goes by at once
    local c = call()
    if not T.panel() then c.quiet = 0 G.off(2) end
    local g = group(what)
    if g and T.panel().options[1].id ~= C().groups[g][1] then T.answer(g) end
    T.answer(what)
    if c.busy then c.busy.till = vh.ticks() end
    G.off(2)
    return T.panel() and T.panel().text or ""
  end
  local function choose(what) if not T.panel() then call().quiet = 0 G.off(2) end if T.panel().options[#T.panel().options].id == "end" then T.answer("end") end T.answer(what) end
  local function option(what) for _, o in ipairs(T.panel() and T.panel().options or {}) do if o.id == what then return o end end end
  local function ambulance(c) local a = G.car() T.set("lastCar", a) G.put(a, c.at.x + 8, c.at.y) return a end

  long("every condition: what helps, what harms", function()
    local E = C()
    T.ok("thirteen of them", #E.list == 13, #E.list)
    for _, k in ipairs(E.list) do
      local best = 0 for a, v in pairs(k.good) do best = best + v[2] if not E.acts[a] or k.bad[a] then T.fail(k.id .. ": " .. a, "helps and harms, or is nothing you can do") end end
      for a in pairs(k.bad) do if not E.acts[a] then T.fail(k.id .. ": " .. a, "is nothing you can do") end end
      for _, l in ipairs(k.like) do if not E.by[l] or l == k.id then T.fail(k.id .. ": like " .. l) end end
      for kind, v in ipairs(k.v) do
        local q, r = E.new{id = k.id, kind = kind}, E.new{id = k.id, kind = kind}
        r.condition = q.condition
        for _ = 1, 60 do E.step(q, 1) end
        T.ok(k.id .. " " .. kind .. ": left alone it gets worse", q.condition < r.condition and E.trend(r) ~= "getting better", string.format("%.0f, then %.0f", r.condition, q.condition))
        for a in pairs(k.good) do if a ~= "sugar" or r.awake then E.act(r, a) end end
        local at = r.condition for _ = 1, 60 do E.step(r, 1) end
        T.ok(k.id .. " " .. kind .. ": all that helps, and they hold on", r.condition > at - 4 and r.bads == 0 and r.condition <= math.max(k.cap, at) + 1, string.format("%.0f, a minute later %.0f, at most %d", at, r.condition, k.cap))
        if #v.said > 200 or #v.look > 200 or #v.told > 200 then T.fail(k.id .. ": a text is too long") end
      end
      for a in pairs(k.bad) do
        local q = E.new{id = k.id, kind = 1} q.awake = true local was = q.condition local text, how = E.act(q, a)
        T.ok(k.id .. ": " .. a .. " harms, and it is said why", how == "bad" and q.condition < was and q.wrong == a and #text < 220, text)
      end
      T.ok(k.id .. ": the doctor's choice has three", #E.like(E.new{id = k.id}) == 3, #E.like(E.new{id = k.id}))
    end
    for _ = 1, 40 do local q = E.new{drugs = false} if q.case.drugs then T.fail("alcohol and drugs are switched off", q.id) end end
    for _ = 1, 20 do local q = E.new{id = "head", drugs = false} if q.look:find("alcohol", 1, true) then T.fail("no smell of alcohol either", q.look) end end
  end)

  T.case("vital signs follow the condition", function()
    stage()
    local E = C()
    local q = E.new{id = "sugar", kind = 1}
    T.ok("low blood sugar reads low", E.value(q, "sugar") < 60 and E.look(q, "bloodsugar"):find("much too low", 1, true) ~= nil, E.look(q, "bloodsugar"))
    E.act(q, "sugar") for _ = 1, 60 do E.step(q, 1) end
    T.ok("a minute after the drink it is normal", E.look(q, "bloodsugar"):find("normal", 1, true) ~= nil and q.condition > 85, E.look(q, "bloodsugar"))
    q = E.new{id = "heat"} T.ok("heatstroke is hot, in your units", E.look(q, "temp"):find(vh.units() == "imperial" and "°F" or "°C", 1, true) ~= nil and E.look(q, "temp"):find("much too hot", 1, true) ~= nil, E.look(q, "temp"))
    q = E.new{id = "overdose"} T.ok("an overdose breathes too little", E.value(q, "breath") < 9 and E.look(q, "neuro"):find("pupils", 1, true) ~= nil, E.look(q, "breath"))
    q = E.new{id = "panic"} T.ok("panic has a good heart trace and enough oxygen", E.look(q, "ecg"):find("no heart attack", 1, true) ~= nil and E.value(q, "oxy") > 95, E.look(q, "ecg"))
    q = E.new{id = "overdose"} local _, how = E.act(q, "sugar") T.ok("nothing to drink for somebody who does not wake up", how == "bad", how)
    q = E.new{id = "heart"} q.condition = 14.1 T.ok("the heart stops", E.step(q, 1) == "arrest" and q.arrest and E.words(q) == "No heartbeat", E.words(q))
    _, how = E.act(q, "aspirin") T.ok("now a pill does nothing", how == "none", how)
    for _ = 1, 3 do E.act(q, "cpr") end T.ok("three rounds of heart massage bring it back", not q.arrest and q.condition >= 30, string.format("%.0f", q.condition))
    _, how = E.act(q, "cpr") T.ok("on a beating heart it hurts", how == "bad", how)
  end)

  T.case("a real case, from the call to the way home", function()
    stage() T.mark()
    local c, q = start("sugar")
    T.ok("the caller says something, and not the truth", T.told("a call,") and T.told("A drunk shouts at people."), T.notices())
    T.ok("beside them you are asked what you do", T.panel() and T.panel().name == "Patient" and #T.panel().options == 7, T.panel() and T.panel().text)
    T.shot("choices")
    T.answer("look") T.ok("a look takes its time", c.busy ~= nil and T.panel() == nil and c.busy.till - vh.ticks() >= 2500, "")
    T.wait(100) T.ok("the line at the top says what you do", select(2, T.task("call")) and select(2, T.task("call")).left == "Look at them from head to toe", T.task("call"))
    c.busy.till = vh.ticks() G.off(2)
    T.ok("you see what is there to see", T.panel() and T.panel().text:find("diabetic", 1, true) ~= nil and option("look") == nil, T.panel() and T.panel().text)
    T.ok("the blood sugar is low", act("bloodsugar"):find("much too low", 1, true) ~= nil, T.panel().text)
    T.answer("medicine") T.ok("the bag says how many are left", option("sugar") and option("sugar").right == "3 left" and #T.panel().options == 8, option("sugar") and option("sugar").right) T.answer("back")
    local was = q.condition T.ok("the drink helps", act("sugar"):find("helps a lot", 1, true) ~= nil and q.condition >= was + 14, T.panel().text)
    T.answer("medicine") T.ok("one less in the bag", option("sugar").right == "2 left", option("sugar").right) T.answer("back")
    q.condition = 90 T.purse(1000) T.mark() choose("free")
    T.ok("they go home, you are paid", call() == nil and T.purse() > 1000 and T.told("the patient can go home"), T.notices())
    local _, o = T.sent("job_over") T.ok("done very well", o and o.good and o.stars == 5, o and o.stars)
  end)

  long("you walk away, close the question or wait too long", function()
    stage()
    local c = start("leg")
    T.answer("look") G.off(6) T.ok("6 m away the look is broken off", c.busy == nil and T.told("too far away"), T.notices())
    c.quiet = 0 G.off(2) T.ok("back beside them it is asked again", T.panel() ~= nil, "")
    T.answer(nil, "closed") G.off(2) T.ok("closed: not again at once", T.panel() == nil, "") c.quiet = 0 G.off(2) T.ok("but soon", T.panel() ~= nil, "")
    G.off(9) T.ok("further off the question goes", T.panel() == nil and c.ask == nil, "")
    c.met = vh.ticks() - 481000 T.mark() G.off(9) T.ok("after eight minutes another crew takes over", call() == nil and T.told("another crew took over"), T.notices())
    G.free() T.set("nextCase", {id = "heart"}, "=medic") c = G.work(PATIENT) c.till = vh.ticks() - 1 T.mark() G.off(200) T.ok("too late: another ambulance", call() == nil and T.told("too late"), T.notices())
    c = start("bleeding") T.mark() T.need("clear")() T.ok("the end of a call takes the question away", T.panel() == nil and call() == nil, "")
  end)

  T.case("what happens with them", function()
    stage() local ENTER = "TASK::TASK_ENTER_VEHICLE"
    local c, q = start("heart") T.answer("end")
    T.ok("without your vehicle there is no ride", option("calm").why ~= "" and option("siren").why ~= "" and option("crew").why == "", option("calm").why) T.answer("back") T.ok("not yet: back to work", #T.panel().options == 7, "")
    ambulance(c) q.condition = 40 T.answer("end") T.ok("weak as they are they cannot walk home", option("free").why ~= "", option("free").why)
    T.mark() T.answer("ahead") T.ok("the hospital knows that you come", c.ahead and T.told("bed ready") and option("ahead") == nil and option("siren") ~= nil, T.notices())
    q.condition = 65 T.answer("siren") T.ok("they get in", c.state == "load" and c.fast == true and T.called(ENTER) == 1, c.state)
    c = start("leg") ambulance(c) T.mark() choose("free") T.ok("a broken leg sent home: the wrong decision", call() == nil and select(2, T.sent("job_over")).stars <= 3, select(2, T.sent("job_over")).stars)
    c, q = start("stroke") T.mark() choose("crew") local times, ev = T.sent("hospital_ask")
    T.ok("another ambulance: Hospital is asked", c.state == "handed" and times == 1 and ev.ours and ev.ped == id(q.ped) and ev.hurt == math.floor(100 - q.condition), c.state)
    T.emit("hospital_state", {id = q.ride, state = "coming"}) T.wait(50) q.since = q.since - 1800 G.tick() T.ok("it comes: you wait for it", call() == c, "")
    T.emit("hospital_state", {id = q.ride, state = "driving"}) T.wait(50) G.tick() T.ok("they take over, paid", call() == nil and T.told("another crew takes them"), T.notices())
    c = start("stroke") c = call() choose("crew") c.folk[1].since = c.folk[1].since - 1800 T.mark() G.tick() T.ok("nobody answers: it ends all the same, and they do not jump up", call() == nil and T.told("another crew takes them") and T.called("TASK::TASK_WANDER_STANDARD") == 0, T.notices())
    T.toggle("Drive patients to a hospital", false) start("leg") T.answer("end") T.ok("rides switched off: home or another ambulance", option("calm") == nil and option("ahead") == nil and option("crew") ~= nil, "")
  end)

  local function riding(case, how)
    local c, q = start(case) local a = ambulance(c) choose(how or "calm")
    G.sits(q.ped, a) G.sits(G.me(), a) G.tick() c.turnAt = nil
    return c, q, a
  end
  T.case("the ride with a real case", function()
    stage() T.mark()
    local c, q = riding("leg", "siren")
    T.ok("on the way", c.state == "ride" and T.told("with the siren") and T.says("Now") == "To the hospital", T.notices())
    T.wait(100) local _, line = T.task("call") T.ok("words at the top, no number", line and line.left == c.goal.name and not line.mid:find("%d"), T.task("call"))
    G.speed(15) G.tick() local was = q.condition for _ = 1, 10 do G.tick() end local loud = was - q.condition
    c.fast = false was = q.condition for _ = 1, 10 do G.tick() end T.ok("a broken leg wants a calm drive", loud > (was - q.condition) * 1.5, string.format("%.2f with the siren, %.2f without", loud, was - q.condition))
    q.condition = 71 G.speed(0) T.set("bag", {splint = 0}, "=medic") T.purse(1000) T.mark() G.tick() G.off(20)
    T.ok("handed over and paid", call() == nil and T.purse() > 1000 and T.told("handed over at " .. c.goal.name .. ": holding on"), T.notices())
    T.ok("the hospital filled your bag", T.says("Your bag") == "full", T.says("Your bag"))
    c, q = riding("bleeding") G.sits(q.ped, nil) T.mark() G.tick() T.ok("they get out on the way: it is over", call() == nil and T.told("can go home"), T.notices())
    c, q = start("leg") local a = ambulance(c) choose("calm") T.ok("they are getting in", c.state == "load", c.state)
    T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == a end) T.mark() G.tick()
    T.ok("the ambulance is wrecked meanwhile: another crew is asked for", c.state ~= "load" and q.over == "crew" and T.sent("hospital_ask") == 1, c.state .. " " .. tostring(q.over))
    T.till(4000, function() G.tick() return call() == nil end) T.ok("and the call ends", call() == nil and T.told("another crew takes them"), T.notices())
  end)

  local function doctor(c, what, gave) G.speed(0) G.tick() c.v = 0 G.off(20) T.answer(what) if T.panel() then T.answer(gave) end end
  T.case("the doctor at the door, and the day after", function()
    stage() T.toggle("The day after", true) T.fakeVh("dim", function(a) if a > 0 then T.value("dark", a) end end)
    local A = T.need("after", "=medic") T.set("list", {}, "=medic_after") T.set("lastDay", -1, "=medic_after")
    local c, q = riding("stroke") c.ahead = true G.speed(0) G.tick() c.v = 0 G.off(20)
    T.ok("the doctor asks what it is", c.state == "desk" and T.panel() and T.panel().name == "Doctor" and #T.panel().options == 4 and T.panel().text:find("bed is ready", 1, true) ~= nil, T.panel() and T.panel().text)
    T.answer("stroke") T.ok("then what you gave", T.panel() and option("all") ~= nil and #T.panel().options == 2, T.panel() and T.panel().text)
    T.answer("all") T.ok("true and complete brings them further", q.report == 26, q.report) T.wait(950)
    T.ok("taken in: paid, and out of the world", call() == nil and T.told("handed over at") and #A.list() == 1 and G.let(q.ped) == "delete", T.notices())
    c, q = riding("heart") q.bads, q.stars, q.wrong = 1, 5, "flat" doctor(c, "panic", "short") T.ok("the wrong name and a mistake kept quiet", q.report == -24 and q.hid and q.stars == 4, q.report) T.wait(950)
    T.ok("that comes back", A.list()[2].why == "hid", A.list()[2].why)
    c, q = riding("leg") doctor(c, nil) T.wait(950) T.ok("no answer: it goes on without one", call() == nil and #A.list() == 3, "")
    T.set("list", {}, "=medic_after") c, q = start("bleeding") choose("free") T.ok("sent home with a deep wound: that will be asked about", A.list()[1].why == "sent" and A.list()[1].out == "long", A.list()[1].out)
  end)

  T.case("you hear from them", function()
    stage() T.toggle("The day after", true) T.need("clear")() T.set("working", false)
    local S, A = T.need("S"), T.need("after", "=medic")
    T.keep(S) S.free, S.mayCall, S.room = function() return true end, function() return false end, function() return 3 end
    local now, walk = S.minute(), T.need("walk", "=medic_after")
    local function hear(e) for k, v in pairs({name = "Robin", case = "burn", out = "well", at = now - 10}) do if e[k] == nil then e[k] = v end end T.set("list", {e}, "=medic_after") T.set("lastDay", -1, "=medic_after") T.mark() A.tick() end
    hear{} local times, m = T.sent("mail") T.ok("a letter: thank you", times == 1 and m.sender == "Robin" and m.subject == "about the burn" and m.replies == nil and #A.list() == 0, m and m.text)
    T.ok("only one a day", (function() T.set("list", {{name = "Sam", case = "leg", out = "well", at = now - 5}}, "=medic_after") T.mark() A.tick() return T.sent("mail") == 0 end)(), "")
    hear{at = now + 60} T.ok("not before its time", T.sent("mail") == 0 and #A.list() == 1, "")
    hear{at = now - 6000} T.ok("after four days nobody writes any more", T.sent("mail") == 0 and #A.list() == 0, "")
    hear{out = "lost", case = "heart"} times, m = T.sent("mail") T.ok("a family asks", times == 1 and m.sender == "The family of Robin" and #m.replies == 3, m and m.text)
    T.mark() T.emit("mail_reply", {from = "city-jobs", id = m.id, reply = "truth"}) T.wait(60) times, m = T.sent("mail") T.ok("your answer is answered", times == 1 and m.text:find("easier", 1, true) ~= nil, m and m.text)
    T.mark() T.emit("mail_reply", {from = "city-jobs", id = "sheet", reply = "truth"}) T.emit("mail_reply", {from = "city-jobs", id = "medic.1", reply = "x"}) T.emit("mail_reply", 3) T.wait(60) T.ok("nothing else is", T.sent("mail") == 0, "")
    -- somebody walks up to you
    S.mayCall = function() return true end G.luck(0) G.put(G.me(), 0, 0)
    local other = vh.spawn_ped(vh.find_model("a_m_y_aa_tourist_casual_mixed_mid_00"), {x = 30, y = 0, z = 5}, 0) T.fakeVh("nearby_people", function() return {other} end) S.seen = function() return false end
    T.fakeVh("story_person", function() return false end)      -- the game holds the test's own people as it holds those of a story: no passer-by, so no family came
    T.fake("TASK::TASK_GO_TO_ENTITY", true) T.fake("TASK::TASK_TURN_PED_TO_FACE_ENTITY", true) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
    local function comes(e) e.key = S.keep(other) hear(e) local g = T.need("guest", "=medic_after") return g end
    local g = comes{} T.ok("they walk up to you, one of all who come unasked", g ~= nil and T.called("TASK::TASK_GO_TO_ENTITY") == 1 and T.sent("uninvited") == 1 and T.sent("mail") == 0, T.effects())
    walk() T.ok("30 m away nobody speaks", T.panel() == nil, "") G.put(g.q.ped, 2, 0) walk()
    T.ok("beside you they say thank you", T.panel() and T.panel().name == "Robin" and option("glad") ~= nil, T.panel() and T.panel().text) T.shot("thanks")
    T.mark() T.answer("glad") T.ok("it does you good, and they go", T.sent("calm") == 1 and T.get("guest", "=medic_after") == nil and T.sent("deed") == 1, T.effects())
    g = comes{why = "sent", out = "long"} G.put(g.q.ped, 2, 0) walk() T.ok("a family wants to know why", T.panel() and T.panel().name == "The family of Robin" and #T.panel().options == 3, T.panel() and T.panel().text)
    T.mark() T.answer("no") T.wait(60) T.ok("no answer has a price", T.sent("calm") == 1 and select(2, T.sent("calm")).by < 0 and T.told("somebody else will have to tell us"), T.notices())
    g = comes{} S.free = function() return false end T.mark() walk() T.ok("a bad moment: they write instead", T.get("guest", "=medic_after") == nil and T.sent("mail") == 1, T.effects())
    S.free = function() return true end g = comes{} T.mark() S.leave(g.q, "dead") T.ok("killed on the way to you: the dead do not write", T.get("guest", "=medic_after") == nil and T.sent("mail") == 0, T.effects())
    T.toggle("The day after", false) hear{} T.ok("switched off: nothing", T.sent("mail") == 0, "")
  end)

  long("something happens on the way", function()
    stage()
    local c, q = riding("asthma") G.speed(15) G.tick() q.condition = 60
    local TURNS = T.need("TURNS", "=medic") local ask = T.need("turnAsk", "=medic")
    ask(c, TURNS[1]) T.ok("you are asked at the wheel, yes or no", T.panel() and T.panel().text:find("Stop and look, or drive on?", 1, true) ~= nil and option("oxygen") == nil, T.panel() and T.panel().text)
    local was = q.condition T.answer("no") T.ok("driven on: it costs them", q.condition <= was - 5.9 and c.turn == nil, "")
    ask(c, TURNS[1]) T.answer("yes") G.tick() T.ok("first you have to stop", T.panel() == nil and c.turn ~= nil, "")
    G.speed(0) G.tick() c.v = 0 G.tick() T.ok("then you look after them", T.panel() and option("oxygen") ~= nil and #T.panel().options == 4, T.panel() and T.panel().text)
    was = q.condition T.answer("oxygen") T.ok("the right thing", q.condition >= was + 5 and c.turn == nil, "")
    ask(c, TURNS[1]) T.answer("yes") G.tick() was = q.condition T.answer("flat") T.ok("the wrong one", q.condition <= was - 4 and q.bads == 1, "")
    ask(c, TURNS[1]) T.answer(nil, "timeout") T.ok("no answer: you drive on", c.turn == nil and call() == c, "")
    c, q = riding("heart") q.stops, c.rideAt = true, vh.ticks() - 26000 G.tick()
    T.ok("a heart stops on the way", q.arrest and T.panel() and T.panel().text:find("heart has stopped", 1, true) ~= nil, T.panel() and T.panel().text)
    T.answer("yes") G.tick() for _ = 1, 3 do c.again = 0 G.tick() if T.panel() then T.answer("cpr") end end
    T.ok("three rounds bring it back", not q.arrest and call() == c and c.turn == nil, C().words(q))
    q.arrest, q.condition, c.ask, c.turn = true, 0, nil, nil T.mark() G.tick() T.ok("nobody helps: they do not make it", call() == nil and T.told("did not make it"), T.notices())
  end)

  T.case("somebody who does not want help, and somebody angry", function()
    stage() T.toggle("Not everybody is easy", true) G.luck(.5)
    local c, q = start("burn") q.temper = "refuse" T.need("clear")() c, q = start("burn") q.temper = "refuse" if T.panel() then T.answer(nil, "closed") end c.quiet = 0 G.off(2)
    T.ok("they do not want you", T.panel() and #T.panel().options == 4 and option("sign") ~= nil, T.panel() and T.panel().text) T.shot("refuse")
    T.answer("tell") T.ok("told what may happen, they nod", q.temper == nil and T.panel() and T.panel().text:find("nod", 1, true) ~= nil and option("measure") ~= nil, T.panel() and T.panel().text)
    q.temper, q.tried = "refuse", nil G.luck(.9) T.answer(nil, "closed") c.quiet = 0 G.off(2) T.answer("tell") G.off(2) T.ok("or they do not", q.temper == "refuse" and T.panel() ~= nil, q.temper)
    T.answer("listen") T.ok("listening takes a while", c.busy ~= nil, "") c.busy.till = vh.ticks() G.off(2) T.ok("and works", q.temper == nil and T.panel() ~= nil, "")
    q.temper = "refuse" T.answer(nil, "closed") c.quiet = 0 G.off(2) T.answer("push") G.off(2) T.ok("taken by the arm they get angry", q.temper == "angry" and q.bads == 1 and option("quiet") ~= nil, q.temper)
    T.answer("quiet") c.busy.till = vh.ticks() G.off(2) T.ok("a quiet voice helps", q.temper == nil, "")
    q.temper = "refuse" T.answer(nil, "closed") c.quiet = 0 G.off(2) T.purse(1000) T.mark() T.answer("sign") T.ok("they sign, and you may go", call() == nil and T.purse() > 1000 and select(2, T.sent("job_over")).stars >= 3, T.notices())
    c, q = start("drunk") T.ok("with the row on, a drunk is angry", q.temper == "angry" and option("hold") ~= nil, q.temper) local was = q.condition T.answer("hold") T.ok("held down: they get worse", q.temper == nil and q.bads == 1 and q.condition < was - 5, "")
    q.temper = "angry" T.answer(nil, "closed") c.quiet = 0 G.off(2) T.mark() T.answer("police") local times, ev = T.sent("service_ask") T.ok("a patrol car is asked for", times == 1 and ev.kind == "patrol" and c.patrol ~= nil, "")
    G.off(2) T.ok("until then you wait", T.panel() == nil and q.temper == "angry", "") T.emit("service_state", {id = c.patrol.id, state = "working"}) T.wait(50) G.off(2) G.off(2) T.ok("an officer is there: go on", q.temper == nil and c.patrol == nil and T.panel() ~= nil and T.sent("service_done") == 1, T.panel() and T.panel().text)
    q.temper = "angry" T.answer(nil, "closed") c.quiet = 0 G.off(2) T.answer("police") c.patrol.since = vh.ticks() - 9500 G.off(2) T.ok("nobody comes: they calm down by themselves", q.temper == nil and c.patrol == nil, "")
    c, q = start("overdose") T.ok("whoever does not wake up refuses nothing", q.temper == nil, "")
  end)

  long("a relative", function()
    stage() T.toggle("Not everybody is easy", true) G.luck(.5) local S = T.need("S") T.keep(S) S.room = function() return 3 end
    local function with() local c, q = start("asthma") c.wantsKin = true G.off(2) return c, q end
    local c, q = with() T.ok("somebody of the family stands there", c.kin ~= nil and q.company == true, "") act("oxygen") if T.panel() and option("job") == nil then T.answer(nil, "closed") end c.quiet = 0 G.off(2)
    T.ok("after the first thing you do they speak", T.panel() and T.panel().name == "Somebody of the family" and #T.panel().options == 3, T.panel() and T.panel().text)
    T.answer("job") T.ok("with something to do they help", c.slower == .75, c.slower) c.quiet = 0 G.off(2) T.answer("medicine") T.answer("spray") T.near("and it goes quicker", (c.busy.till - vh.ticks()) / 1000, 3, .3)
    T.need("clear")() T.ok("they go with the call", c.kin == nil, "")
    c = with() act("up") if option("away") == nil then T.answer(nil, "closed") end c.quiet = 0 G.off(2) T.answer("away") T.ok("sent away they make it harder", c.slower == 1.25, c.slower)
  end)

  long("the same person rings again", function()
    stage() T.toggle("Not everybody is easy", true) T.set("lonely", {n = 0, day = -5}, "=medic_scene") G.luck(0)
    local function ring() G.free() T.set("nextCase", nil, "=medic") T.need("lonely", "=medic_scene").day = -5 local c = G.work(PATIENT) G.off(2) return c, c.folk[1] end
    local c, q = ring() T.ok("somebody rings who is not ill", q.id == "lonely" and T.panel() and option("look") ~= nil, q.id) act("look")
    if T.panel() and option("stay") == nil then T.answer(nil, "closed") c.quiet = 0 G.off(2) end T.ok("two ways at first", option("stay") ~= nil and option("rule") ~= nil and option("help") == nil, T.panel() and T.panel().text)
    T.mark() T.answer("stay") c.busy.till = vh.ticks() G.tick() G.tick() T.ok("you sat with them: paid, and it did you good", call() == nil and T.sent("calm") == 1 and T.told("still it was good that you came"), T.notices())
    c, q = ring() T.ok("they ring again", q.said:find("It is me again", 1, true) == 1, q.said) act("told") if option("rule") == nil then T.answer(nil, "closed") c.quiet = 0 G.off(2) end T.ok("now there is a third way", option("help") ~= nil, "")
    T.answer("rule") G.tick() T.ok("sent off with a rule", call() == nil and T.need("lonely", "=medic_scene").sent == true, "")
    c, q = ring() T.ok("the next time it is real, and late", q.id == "heart" and q.condition < 52 and T.need("lonely", "=medic_scene").over, q.condition)
    T.set("lonely", {n = 2, day = -5}, "=medic_scene") c, q = ring() act("look") if option("help") == nil then T.answer(nil, "closed") c.quiet = 0 G.off(2) end T.mark() T.answer("help") G.tick() T.ok("somebody looks in on them from now on", call() == nil and T.sent("mail") == 1 and T.need("lonely", "=medic_scene").over, T.notices())
    c, q = ring() T.ok("and they do not ring again", q.id ~= "lonely", q.id)
  end)

  local function scene(luck) G.free() G.luck(luck) T.set("nextCase", {id = "leg"}, "=medic") local c = G.work(PATIENT) return c, c.folk[1] end
  T.case("a place that is not safe", function()
    stage() T.toggle("Unsafe places", true) T.mark()
    local c, q = scene(.2) local times, ev = T.sent("incident_open")
    T.ok("the others hear of it", times == 1 and ev.danger == true and ev.mine == true and ev.kind == "violence" and ev.id == c.incident and ev.hurt == 1, ev and ev.kind)
    G.off(40) T.ok("40 m away you are told, and asked", T.panel() and T.panel().name == "Control room" and #T.panel().options == 3, T.panel() and T.panel().text) T.answer("wait")
    T.wait(100) T.ok("the line says what to do", (T.task("call") or ""):find("Not safe yet", 1, true) ~= nil, T.task("call"))
    c.danger.till = vh.ticks() - 1 T.mark() G.off(40) T.ok("nobody answers: after a while it is safe", c.danger == nil and T.told("it is safe now"), T.notices()) G.off(2) T.ok("and you can begin", T.panel() and option("look") ~= nil, "")
    c = scene(.2) G.off(40) T.answer("wait") T.emit("incident_state", {id = c.incident, state = "open", danger = true, police = "coming"}) T.wait(50) c.danger.till = vh.ticks() - 1 G.off(40) T.ok("the police are on their way: you wait for them", c.danger ~= nil, "")
    T.emit("incident_state", {id = c.incident, state = "safe", danger = false}) T.wait(50) G.off(40) T.ok("they say it is safe", c.danger == nil, "")
    c, q = scene(.2) G.off(40) T.answer("in") local was = q.condition T.mark() G.off(10) T.ok("gone in all the same: it costs time and strength", c.danger == nil and c.slower == 1.3 and q.condition <= was - 5.9 and T.told("somebody pushes you"), T.notices())
    c, q = scene(.2) G.off(40) T.answer("talk") T.ok("calling out may be enough", c.danger == nil, "")
    c, q = scene(.2) G.off(40) T.answer(nil, "timeout") G.off(40) T.ok("no answer: you wait", c.danger ~= nil and call() == c, "") T.mark() T.need("clear")() T.ok("the call is gone: the scene is called off", T.sent("incident_over") == 1, "")
  end)

  long("several hurt", function()
    stage() T.toggle("Unsafe places", true) local S = T.need("S") T.keep(S) S.room = function() return 3 end
    local c, q = scene(.1) T.ok("two of them", #c.folk == 2 and #c.people == 2, #c.folk) local r = c.folk[2]
    local function at2(o) local w = o.ped G.put(G.me(), G.where(w).x + 1, G.where(w).y) c.quiet = 0 G.tick() end
    q.condition, r.condition = 80, 40 at2(q) T.ok("the first one: sort them", T.panel() and option("red") ~= nil and #T.panel().options == 4, T.panel() and T.panel().text)
    G.put(G.me(), 0, 0) T.answer("yellow") at2(r) T.answer("red") T.ok("both right", q.tag == "yellow" and r.tag == "red" and q.report == 4 and r.report == 4, tostring(q.report) .. ", " .. tostring(r.report))
    at2(r) T.ok("then you treat", T.panel() and option("measure") ~= nil, "") T.answer("end") T.ok("no ride while somebody else lies there", option("calm").why ~= "", option("calm").why) T.answer("crew") T.ok("one is looked after, the other waits", r.over == "crew" and call() == c and c.state == "help", c.state)
    at2(q) T.answer("end") T.mark() T.answer("crew") T.ok("both given to others", c.state == "handed", c.state) q.since, r.since = 0, 0 G.tick() T.ok("over", call() == nil and T.told("2 of 2 are looked after"), T.notices())
    c, q = scene(.1) r = c.folk[2] r.condition = 30 at2(r) G.put(G.me(), 0, 0) T.answer("green") T.ok("a red one sorted as green costs a star", r.mistag == true, "")
    at2(q) T.answer("none") at2(q) T.ok("or you begin at once", T.panel() and option("measure") ~= nil, "")
  end)

  long("a call of the city", function()
    stage() T.toggle("Unsafe places", true) G.luck(.5) local S = T.need("S") T.keep(S) S.free = function() return true end
    T.choose("Job", PATIENT) if not T.need("working") then T.press("Start work") end T.need("clear")() T.set("nextCall", vh.ticks() + 600000)
    local who = vh.spawn_ped(vh.find_model("a_m_y_aa_tourist_casual_mixed_mid_00"), {x = 300, y = 0, z = 5}, 0) G.put(who, 300, 0) T.fakeVh("nearby_people", function() return {who} end) T.fakeVh("story_person", function(p) return p == who end)
    local v = {id = "i1", kind = "crash", at = {x = 300, y = 0, z = 5}, state = "safe", danger = false, hurt = 1, medic = "none"}
    T.emit("incident_state", v) T.wait(50) T.ok("not your role: nothing", T.panel() == nil, "")
    v.medic = "you" T.emit("incident_state", v) T.wait(50) T.ok("your role: you are asked", T.panel() and T.panel().text:find("asking for an ambulance", 1, true) ~= nil, T.panel() and T.panel().text)
    T.answer("no") T.emit("incident_state", v) T.wait(50) T.ok("said no: not asked again", T.panel() == nil and call() == nil, "")
    v.id = "i2" T.emit("hospital_ask", {id = "x", from = "city-services", who = "person", ped = id(who), hurt = 60, incident = "i2", at = v.at}) T.emit("incident_state", v) T.wait(50) T.mark() T.answer("yes") local times, ev = T.sent("incident_take")
    local c = call() T.ok("taken, and the city knows", c and c.city == "i2" and times == 1 and ev.on == true and ev.role == "medic", T.notices())
    G.off(40) G.off(2) T.ok("their person is your patient", #c.folk == 1 and c.folk[1].ped == who and c.folk[1].given and #c.people == 0, #c.folk)
    c.quiet = 0 G.off(2) local q = c.folk[1] q.condition, q.hospital = 90, "no" T.mark() choose("free") times, ev = T.sent("incident_done")
    T.ok("done: the city hears of it, and nobody is taken away", call() == nil and times == 1 and ev.what == "hurt" and ev.id == "i2" and ev.n == 1 and G.let(who) == nil and T.sent("incident_take") == 0, T.effects())
    T.set("nextCall", vh.ticks() + 600000) v.id = "i3" T.emit("incident_state", v) T.wait(50) T.answer("yes") c = call() T.mark() T.need("clear")() times, ev = T.sent("incident_take") T.ok("handed on: the city gets it back", times == 1 and ev.on == false, "")
    T.set("nextCall", vh.ticks() + 600000) G.put(G.me(), 0, 0) v.id, v.danger, v.state = "i4", true, "open" T.emit("incident_state", v) T.wait(50) T.answer("yes") c = call() G.off(20) T.ok("not safe there: you wait", c.danger ~= nil and T.panel() == nil, tostring(c.danger) .. ", " .. (T.panel() and T.panel().text or "no question")) v.danger, v.state = false, "safe" T.emit("incident_state", v) T.wait(50) G.off(20) T.ok("until they say so", c.danger == nil, "")
    v.state = "over" T.mark() T.emit("incident_state", v) T.wait(50) T.ok("others were quicker: over, without a mark", call() == nil and T.told("others were there first") and T.sent("job_over") == 0, T.notices())
    T.fakeVh("nearby_people", function() return {} end) v.id, v.state = "i5", "safe" T.emit("incident_state", v) T.wait(50) T.answer("yes") c = call() G.off(10) c.there = vh.ticks() - 12500 T.mark() G.off(10) T.ok("nobody lies there: over", call() == nil and T.told("nobody is hurt here any more"), T.notices())
    local role = T.need("tellRole", "=medic_scene") T.toggle("Unsafe places", false) v.id = "i6" T.emit("incident_state", v) T.wait(50) T.ok("switched off: never", T.panel() == nil, "") T.emit("incident_state", {}) T.emit("incident_state", "x") T.wait(50)
    T.mark() role() times, ev = T.sent("duty_role") T.ok("your role is told", times >= 1 and ev.role == "medic" and ev.on == true and ev.from == "city-jobs", times) T.mark() T.press("End of shift") role() role() times, ev = T.sent("duty_role") T.ok("and that it ended, once", times == 1 and ev.on == false, times)
  end)

  -- A real case, and a ride with one, against every end that is not its own (the plain calls: test.lua, "every call ends cleanly").
  T.case("a real case ends cleanly, however it ends", function()
    stage()
    local on T.fakeVh("mission", function() return on == true end)
    local ENDS = {
      {"you die", function() G.kill(G.me()) G.tick() end, shift = false},
      {"a load", function() T.emit("player_spawned", {}) T.wait(60) end, shift = true},
      {"the end of the shift", function() T.press("End of shift") T.wait(60) end, shift = false},
      {"a cell", function() T.emit("custody", {on = true, place = "x"}) T.wait(60) end, shift = false},
      {"a mission", function() on = true G.tick() T.wait(60) on = nil end, shift = true},
      {"the mod is switched off", function() T.need("stopped")() T.wait(60) end},
    }
    for _, ride in ipairs({false, true}) do
      for _, e in ipairs(ENDS) do
        local name = (ride and "the ride, " or "at the patient, ") .. e[1]
        G.again(G.me(), {x = 0, y = 0, z = 5})
        local c, q, a
        if ride then c, q, a = riding("leg") else c, q = start("leg") end
        if not c or not q or (ride and c.state ~= "ride") then T.fail(name .. ": a case to end", T.notices()) else
          T.wait(60) T.mark() e[2]()
          local rooms, room = T.sent("stage_people")
          T.ok(name .. ": no call, no question, no line at the top", call() == nil and T.panel() == nil and T.task("call") == nil, T.panel() and T.panel().text or T.task("call"))
          T.ok(name .. ": the patient is given back to the game", G.let(q.ped) ~= nil, tostring(G.let(q.ped)))
          T.ok(name .. ": the others count nobody of it any more", rooms >= 1 and room.n == 0, rooms)
          if e.shift ~= nil then T.ok(name .. (e.shift and ": you stay on duty" or ": the shift is over"), T.need("working") == e.shift, tostring(T.need("working"))) end
        end
        T.set("working", false) T.set("onDuty", false) T.set("sheet", nil) T.need("clear")()
      end
    end
  end)

  T.case("the bag", function()
    stage() local function near() T.need("atHospital", "=medic")() end
    T.ok("full at first", T.says("Your bag") == "full", T.says("Your bag"))
    T.set("bag", {drip = 0, press = 2}, "=medic") T.ok("the page says what is gone", T.says("Your bag") == "empty: Put in a drip", T.says("Your bag"))
    start("bleeding") T.answer("medicine") T.ok("what is gone cannot be chosen", option("drip").why ~= "", option("drip").why) T.need("clear")()
    local h = T.need("HOSPITALS")[1]
    T.set("nextCall", vh.ticks() + 60000) G.put(G.me(), h.x + 20, h.y) near()
    T.ok("near a hospital: fill it up", T.panel() and T.panel().text == "Fill up the bag", T.panel() and T.panel().text)
    T.answer("use") T.wait(100) T.ok("full again, and the question is gone", T.says("Your bag") == "full" and T.panel() == nil, T.says("Your bag"))
    near() T.ok("it is not asked with a full bag", T.panel() == nil, "")
    T.set("bag", {drip = 0}, "=medic") near() G.put(G.me(), h.x + 200, h.y) near() T.ok("away from it the prompt goes", T.panel() == nil, "")
  end)
end
