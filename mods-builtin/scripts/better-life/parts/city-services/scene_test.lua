-- Test of City services, the shared scene and the emergency call (incident.lua, emergency.lua). test.lua loads it with its own world.
return function(T, W)
  local plain = T                                -- waiting for something: the scene looks ten times a second and not once, the same steps in less time
  T = setmetatable({till = function(ms, what) local look = plain.need("look", "=incident") return plain.till(ms, function() look() return what() end) end}, {__index = plain})
  local AT = {x = 24, y = 6, z = 5}
  local LEG, HEAD = 900061, 900062
  local w, s
  local function I() return T.need("incident") end
  local function E() return T.need("sos") end
  local function world(o)                         -- o: hurt = {ped = share}, shots, fire, police = true ...: what the services do is played here
    o = o or {}
    I().stop() E().stop()
    W.crews()
    w, s = W.state()
    T.set("QUIET", 2500, "=incident") T.later(function() T.set("QUIET", 8000, "=incident") end)
    T.need("cfg").incident, T.need("cfg").helpcall, T.need("cfg").report = true, o.offer == true, true
    T.set("readyAt", 0, "=emergency") T.set("asked", {}, "=emergency") T.set("letters", {}, "=emergency") T.set("alarms", 0, "=emergency") T.set("eventAt", -99999, "=emergency")
    T.later(function() T.set("letters", {}, "=emergency") T.set("alarms", 0, "=emergency") end)
    local saw = T.get("saw", "=report") for i = #saw, 1, -1 do saw[i] = nil end
    w.sent, w.over, w.states, w.hurt, w.max, w.hospital = {}, {}, {}, o.hurt or {}, 100, {}
    w.at[LEG], w.at[HEAD] = {x = 24, y = 6, z = 5}, {x = 27, y = 8, z = 5}
    local service, fire = T.need("service"), T.need("fire")
    local send, done, inc, stop = service.send, service.done, fire.incident, fire.incidentStop
    service.send = function(v, hear) w.sent[#w.sent + 1] = v v.hear = hear if o.none and (o.none == true or o.none[v.kind]) then return hear("none", "nobody is free") end hear("coming") end
    service.done = function(id) w.over[#w.over + 1] = id end
    fire.incident = function(v, hear) w.engine = v v.hear = hear if o.none and (o.none == true or o.none.fire) then return false, "nobody is free" end hear("coming") return true end
    fire.incidentStop = function(id) w.over[#w.over + 1] = id end
    T.later(function() service.send, service.done, fire.incident, fire.incidentStop = send, done, inc, stop end)
    W.own("ENTITY::GET_ENTITY_HEALTH", function(e) return w.hurt[e] and w.hurt[e] * 100 or 100 end)
    W.own("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 100 end)
    W.own("ENTITY::SET_ENTITY_HEALTH", function(e, v) w.hurt[e] = v / 100 end)
    W.own("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= w.vanished and not (e == W.CAR and w.gone) end)
    W.own("PED::IS_PED_HUMAN", function() return true end)
    W.own("PED::IS_PED_IN_COMBAT", function() return false end)
    W.own("PED::IS_PED_ON_FOOT", function() return true end)
    W.own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return w.wreck and 0.2 or 1.0 end)
    T.fakeVh("nearby_people", function() local l = {} for p in pairs(w.hurt) do l[#l + 1] = p end table.sort(l) return l end)
    T.fakeVh("nearby_vehicles", function() return w.wreck and {W.CAR} or {} end)
    T.fakeVh("talk", function(q) w.talk = q return 900012 end)
    T.fakeVh("prompt", function(q) w.prompts = w.prompts or {} w.prompts[#w.prompts + 1] = q return 900100 + #w.prompts end)
    w.panels, w.talk, w.vanished = 0, nil, nil
    T.emit("duty_role", {from = "a test", role = "police", on = false}) T.emit("duty_role", {from = "a test", role = "medic", on = false}) T.emit("duty_role", {from = "a test", role = "fire", on = false})
    T.mark()
  end
  local function open(v) v.id, v.from, v.at = v.id or "a", "a test", v.at or AT T.emit("incident_open", v) T.wait(60) end
  local function now() local _, v = T.sent("incident_state") return v or {} end
  local function kinds() local l = {} for _, v in ipairs(w.sent) do l[#l + 1] = v.kind end return table.concat(l, " ") end
  local function sent(kind, k) local c = 0 for _, v in ipairs(w.sent) do if v.kind == kind then c = c + 1 if c == (k or 1) then return v end end end end
  local function till(what) return T.till(6000, what) end
  local function units() local v = now() return table.concat({tostring(v.state), tostring(v.police), tostring(v.fire_crew), tostring(v.medic), tostring(v.hurt)}, " ") end
  local function hospital(state, k) local _, v = T.sent("hospital_ask") if v then T.emit("hospital_state", {id = v.id, who = "person", state = state}) T.wait(200) end return v end

  T.case("a scene: danger, fire, the trapped, the hurt, in this order", function()
    world{hurt = {[LEG] = .2, [HEAD] = .4}}
    open{kind = "crash", hurt = 2, trapped = 1, fire = true, danger = true, mine = true, who = {tostring(LEG), tostring(HEAD)}}
    T.ok("it is dangerous: police first, and the fire service", till(function() return sent("patrol") and w.engine end) and now().state == "open", units())
    T.ok("the fire service may not go in yet", w.engine and w.engine.safe() == false and w.engine.trapped == 1 and w.engine.fire == true)
    T.wait(1200)
    T.ok("three units at once would be too many people: the medics wait their turn", T.sent("hospital_ask") == 0 and now().medic == "none", units())
    T.ok("the page says how it stands", I().line():find("Keep away", 1, true) ~= nil and I().text():find("An accident", 1, true) ~= nil, I().text())
    T.ok("the line at the top says what to do", (T.task("incident") or ""):find("Keep away", 1, true) ~= nil, tostring(T.task("incident")))
    sent("patrol").hear("here", nil, W.ONE) sent("patrol").hear("working", nil, W.ONE)
    T.ok("the police are here and it is quiet: safe", T.till(20000, function() return now().state == "safe" end) and w.engine.safe() == true, units())
    w.engine.hear("here") w.engine.hear("done")
    T.ok("fire out, nobody trapped", till(function() return now().fire == false and now().trapped == 0 end), units())
    T.ok("now the medics: the worst one first, and only one at a time", till(function() return T.sent("hospital_ask") == 1 end) and select(2, T.sent("hospital_ask")).ped == tostring(LEG), units())
    hospital("coming") hospital("loading") T.ok("they are at work", now().medic == "here", units())
    hospital("driving")
    T.ok("one is on the way to hospital, the other one is next", now().hurt == 1 and till(function() return T.sent("hospital_ask") == 2 end) and select(2, T.sent("hospital_ask")).ped == tostring(HEAD), units())
    hospital("treated")
    T.ok("nobody needs help any more: the officer writes, then it is over", till(function() return now().state == "clear" end) and T.till(20000, function() return now().state == "over" end) and I().now() == nil, units())
    T.ok("the patrol car is sent home, the city hears of it", #w.over >= 1 and T.sent("news") == 1, #w.over .. ", " .. T.sent("news"))
    T.wait(1200) T.ok("the line is gone", T.task("incident") == nil)
  end)
  T.case("a scene far from you: nobody near you is asked whether they shoot", function()
    world{hurt = {[LEG] = .2, [HEAD] = .4}}
    local violent, scans, shoots = T.need("violent", "=incident"), 0, false
    W.own("PED::IS_PED_SHOOTING", function() return shoots end) W.own("PED::IS_PED_IN_MELEE_COMBAT", function() return false end)
    T.fakeVh("nearby_people", function() scans = scans + 1 return {LEG, HEAD} end)
    T.ok("at the place: the people around are looked at", violent(AT) == false and scans == 1, scans .. " looks")
    shoots = true
    T.ok("and somebody who shoots there is seen", violent(AT) == true and scans == 2, scans .. " looks")
    scans = 0
    T.ok("300 m from you: nobody the game names near you can be there, no look at all", violent({x = AT.x + 300, y = AT.y, z = AT.z}) == false and scans == 0, scans .. " looks")
    T.ok("120 m from you: still looked at, the people may stand between", violent({x = s.at.x + 120, y = s.at.y, z = AT.z}) == false and scans == 1, scans .. " looks")
  end)
  T.case("towing: the road is open again, whatever happens to the truck, the officer or you", function()
    local tow = T.need("H", "=tow").tow
    local clear, clearing = tow.clear, tow.clearing T.later(function() tow.clear, tow.clearing = clear, clearing end)
    tow.clear, tow.clearing = function() return {} end, function() return true end      -- one that never gets there and never says so
    T.set("TOWS", 1500, "=incident") T.set("AGAIN", 100, "=incident") T.set("WRITE", 500, "=incident")
    T.later(function() T.set("TOWS", 240000, "=incident") T.set("AGAIN", 20000, "=incident") T.set("WRITE", 9000, "=incident") end)
    local function cleared()                     -- the officer waits for it
      world() open{kind = "crash", hurt = 0, danger = false}
      till(function() return sent("patrol") ~= nil end) sent("patrol").hear("here", nil, W.ONE)
      return till(function() return T.told("the road is blocked") end)
    end
    local function over() return T.till(20000, function() return now().state == "over" end) and I().now() == nil and T.task("incident") == nil end
    T.ok("the truck never comes: the officer goes after a while", cleared() and over() and #w.over >= 1, units() .. ", " .. #w.over)
    cleared() T.need("service").send = function(v, hear) w.sent[#w.sent + 1] = v hear("none", "the police are after you") end
    sent("patrol").hear("gone", "somebody is dead")
    T.ok("the officer dies and nobody else can come, as with stars: over", over(), units() .. ", " .. kinds())
    cleared() local was = s.at s.at = {x = 900, y = 0, z = 5}
    T.ok("you leave: over, and nobody is left there", over() and #w.over >= 1, units()) s.at = was
  end)
  T.case("towing: the wrecks go before the police leave", function()
    local tow = T.need("H", "=tow").tow
    local clear, clearing = tow.clear, tow.clearing T.later(function() tow.clear, tow.clearing = clear, clearing end)
    local asked, busy = {}, true
    local function set(some) asked, busy = {}, true tow.clear = function(v) asked[#asked + 1] = v return some and {} or nil end tow.clearing = function() return busy end end
    world{} set(true) open{kind = "crash", hurt = 0, danger = true} till(function() return sent("patrol") end) if not sent("patrol") then return T.ok("police", false, units()) end
    sent("patrol").hear("here", nil, W.ONE) sent("patrol").hear("working", nil, W.ONE)
    T.ok("the police ask for a tow truck, once, for this place", T.till(40000, function() return #asked == 1 end) and asked[1].at.x == AT.x and T.told("the road is blocked"), units())
    T.wait(3000) T.ok("and stay until it has gone", #asked == 1 and now().state ~= "over" and I().line():find("tow truck", 1, true) ~= nil, I().line())
    busy = false T.ok("the road is free: they leave", T.till(30000, function() return now().state == "over" end) and #asked == 1, units())
    world{} set(false) open{kind = "crash", hurt = 0, danger = true} till(function() return sent("patrol") end) if sent("patrol") then sent("patrol").hear("here", nil, W.ONE) sent("patrol").hear("working", nil, W.ONE) end
    T.ok("nothing in the road: they leave as before", T.till(60000, function() return now().state == "over" end) and #asked == 1, units())
  end)
  T.case("a scene: nobody can come", function()
    world{hurt = {[LEG] = .3}, none = true}
    T.set("AGAIN", 500, "=incident") T.later(function() T.set("AGAIN", 20000, "=incident") end)
    open{kind = "crash", hurt = 1, trapped = 1, danger = true, who = {tostring(LEG)}}
    T.ok("it ends all the same: quiet, others help, somebody takes them to a doctor", T.till(60000, function() return now().state == "over" end), units())
    T.ok("three tries for the police, and once it is quiet three for the medics", kinds() == "patrol patrol patrol ambulance ambulance ambulance", kinds())
  end)
  T.case("a scene: who was hurt is gone before the medics can help", function()
    local function called(more)                  -- the ambulance of City services is on its way to LEG
      world{hurt = {[LEG] = .3}}

      open{kind = "collapse", hurt = 1, who = {tostring(LEG)}}
      till(function() return T.sent("hospital_ask") == 1 end) hospital("none")
      return T.till(9000, function() return sent("ambulance") ~= nil end)
    end
    T.ok("the ambulance comes", called(), kinds())
    sent("ambulance").hear("here") T.wait(1300)
    T.ok("they are there, and so is who is hurt: they stay", now().medic == "here" and #w.over == 0, units())
    w.vanished = LEG w.hurt[LEG] = nil
    T.ok("gone: the medics go home, and it is over", T.till(4000, function() return #w.over >= 1 and now().state == "over" end), units())
    T.ok("no second ambulance", #w.sent == 1, kinds())
    called() w.at[LEG] = {x = 60, y = 6, z = 5}
    T.ok("driven off while they are on the way: they turn round", T.till(4000, function() return #w.over >= 1 and now().state == "over" end), units())
    world{hurt = {[LEG] = .3}}
    open{kind = "crash", hurt = 1, trapped = 1, fire = true, who = {tostring(LEG)}} till(function() return w.engine ~= nil end)
    w.engine.hear("here") T.wait(1200) w.vanished = LEG w.hurt[LEG] = nil w.engine.hear("done")
    T.ok("gone while the fire service was at work: no medics are called", T.till(6000, function() return now().medic == "done" and now().hurt == 0 end) and T.sent("hospital_ask") == 0 and sent("ambulance") == nil, units() .. ", " .. kinds())
  end)
  T.case("a scene: somebody a mod made is hurt", function()      -- for the game they are one of the story's; the medics knelt before an empty place
    local function came(ours)
      world{hurt = {[LEG] = .3}} T.fakeVh("story_person", function(p) return p == LEG end)
      open{kind = "crash", hurt = 1, ours = ours, who = {tostring(LEG)}}
      T.till(3000, function() return T.sent("hospital_ask") > 0 or sent("ambulance") ~= nil end)
      return T.sent("hospital_ask")
    end
    T.ok("made by a mod that says so: the medics come for them", came(true) == 1, units() .. ", " .. kinds())
    T.ok("really one of the story: left alone", came(nil) == 0, units() .. ", " .. kinds())
  end)
  T.case("a scene: you are on duty", function()
    world{hurt = {[LEG] = .3}}
    T.emit("duty_role", {from = "a test", role = "medic", on = true})
    open{kind = "crash", hurt = 1, who = {tostring(LEG)}}
    T.ok("the hurt one is yours, the police are the city's", till(function() return now().medic == "you" and sent("patrol") ~= nil end) and T.sent("hospital_ask") == 0, units())
    T.emit("incident_take", {id = "a", from = "a test", role = "medic", on = true}) T.wait(60)
    T.emit("incident_done", {id = "a", from = "a test", what = "hurt", n = 1}) T.wait(200)
    T.ok("you did it", now().hurt == 0 and now().medic == "done" and now().state == "clear", units())
    world{hurt = {[LEG] = .3}}
    T.emit("duty_role", {from = "a test", role = "medic", on = true})
    open{kind = "collapse", hurt = 1, who = {tostring(LEG)}}
    till(function() return now().medic == "you" end)
    T.emit("incident_take", {id = "a", from = "a test", role = "medic", on = false})
    T.ok("you give it back: the city sends its own", till(function() return T.sent("hospital_ask") == 1 end), units())
    world{hurt = {[LEG] = .3}}
    T.set("HELP", 2000, "=incident") T.later(function() T.set("HELP", 240000, "=incident") end)
    T.emit("duty_role", {from = "a test", role = "medic", on = true})
    open{kind = "collapse", hurt = 1, who = {tostring(LEG)}}
    till(function() return now().medic == "you" end)
    T.emit("incident_take", {id = "a", from = "a test", role = "medic", on = true})
    T.ok("you take too long: a unit comes to help", till(function() return T.sent("hospital_ask") == 1 end) and T.told("comes to help"), units())
  end)
  T.case("a scene: it turns dangerous again, and a crime", function()
    world{hurt = {[LEG] = .3}}
    open{kind = "collapse", hurt = 1, who = {tostring(LEG)}}
    T.ok("no police for somebody who fell ill", till(function() return T.sent("hospital_ask") == 1 end) and sent("patrol") == nil, units())
    w.shoots = LEG
    T.ok("shots: not safe any more, and the police are called", till(function() return now().state == "open" and sent("patrol") ~= nil end), units())
    w.shoots = nil
    world{}
    open{kind = "fire", fire = true}
    T.ok("a fire: only the fire service", till(function() return w.engine ~= nil end) and #w.sent == 0, units())
    T.emit("incident_done", {id = "a", from = "a test", what = "cause", n = 1, text = "somebody set it"}) T.wait(60)
    w.engine.hear("done")
    T.ok("somebody set it: the police come for that", till(function() return sent("patrol") ~= nil end), units())
  end)
  T.case("a scene: not safe, and no hospital", function()      -- the ambulance of City services
    world{hurt = {[LEG] = .3}}
    T.set("AGAIN", 100, "=incident") T.later(function() T.set("AGAIN", 20000, "=incident") end)
    w.shoots = LEG
    open{kind = "violence", hurt = 1, danger = true, who = {tostring(LEG)}}
    till(function() return sent("patrol") ~= nil end)
    for k = 1, 5 do T.till(1000, function() return T.sent("hospital_ask") >= k end) hospital("none") end
    T.ok("nobody goes in while they shoot", sent("ambulance") == nil and now().state == "open", units())
    w.shoots = nil sent("patrol").hear("here", nil, W.ONE)
    T.till(20000, function() return now().state == "safe" end)
    T.ok("safe: the medics come, however long it took", T.till(6000, function() if T.sent("hospital_ask") > 0 then hospital("none") end return sent("ambulance") ~= nil end), units() .. ", " .. kinds())
    world{hurt = {[LEG] = .3}}
    open{kind = "collapse", hurt = 1, who = {tostring(LEG)}}
    till(function() return T.sent("hospital_ask") == 1 end) hospital("none")
    T.ok("at work", T.till(9000, function() return sent("ambulance") ~= nil end) and #w.over == 0, kinds())
    sent("ambulance").hear("here") T.wait(200) w.shoots = LEG
    T.ok("shots begin: they pull back", till(function() return now().state == "open" and #w.over >= 1 end) and now().medic ~= "here", units() .. ", " .. #w.over)
    w.shoots = nil
  end)
  T.case("a scene: why there is none, and two at one place", function()
    local function no(what, text, v) open(v or {kind = "crash", hurt = 1}) T.ok(what, now().state == "refused" and tostring(now().why):find(text, 1, true) ~= nil and I().now() == nil, tostring(now().why)) end
    world{} T.need("cfg").incident = false no("switched off", "switched off")
    world{} s.mission = true no("in a mission", "mission")
    world{} s.stars = 2 no("the police are after you", "after you")
    world{} no("too far away", "far away", {kind = "crash", hurt = 1, at = {x = 900, y = 0, z = 5}})
    world{} no("no such kind", "nobody knows", {kind = "dragon"})
    world{hurt = {[LEG] = .3}}
    open{kind = "crash", hurt = 1, who = {tostring(LEG)}}
    open{id = "b", kind = "fire", fire = true, at = {x = 34, y = 6, z = 5}}
    T.ok("a second one beside it belongs to it", I().now() ~= nil and I().now().ids.a and I().now().ids.b and I().now().fire == true)
    open{id = "c", kind = "fire", fire = true, at = {x = 150, y = 6, z = 5}}
    T.ok("a third one elsewhere has to do without", now().state == "refused" and now().id == "c", tostring(now().why))
    s.mission = true
    T.ok("a mission begins: everybody goes", till(function() return I().now() == nil end) and now().state == "over")
    world{hurt = {[LEG] = .3}}
    open{kind = "crash", hurt = 1, who = {tostring(LEG)}} s.at = {x = 900, y = 0, z = 5}
    T.ok("you drive away: over", till(function() return I().now() == nil end))
  end)

  -- ---------------------------------------------------------------- the emergency call
  local function say(id) local q = w.talk w.talk = nil if q then q.on_answer(id) T.wait(80) end return q end
  local function call(kind, hurt, danger) E().start() say(kind) say(hurt) return say(danger) end
  T.case("an emergency call: what you say decides who comes", function()
    world{hurt = {[LEG] = .3}}
    T.press("Report an emergency")
    T.ok("the control room asks", w.talk ~= nil and w.talk.name == "Control room" and #w.talk.options == 4)
    say("collapse") say("1") say("no")
    T.ok("the medics come, nobody else, and you hear what to do", till(function() return T.sent("hospital_ask") == 1 end) and #w.sent == 0 and T.told("keep them warm"), units() .. ", " .. T.notices())
    local p = w.prompts and w.prompts[#w.prompts]
    T.ok("you can talk to them until then", p and p.entity == LEG and p.text == "Talk to them")
    local before = #T.notices()                   -- what was said until now: an answer has to come after it
    if p then p.on_use() say("2") p.on_use() say("3") end
    local said = T.notices():sub(before + 1)
    T.ok("they answer, both times", select(2, said:gsub("\"[^\"]+\"", "")) == 2, said)
    hospital("coming") hospital("loading") hospital("driving")
    T.ok("over: you did the right thing", till(function() return I().now() == nil end) and T.told("the right thing") and select(2, T.sent("deed")).what == "called_help", T.notices())
    T.ok("a letter of thanks is on its way", #T.get("letters", "=emergency") == 1)
    local list = T.get("letters", "=emergency") if list[1] then list[1].day = -5 end
    s.clock = 600 E().thanks()
    T.ok("and comes the next day, once", T.told("until help came") and #T.get("letters", "=emergency") == 0, T.notices())
  end)
  T.case("an emergency call for a scene that is there by then", function()      -- City traffic opens one while you still answer the questions
    world{hurt = {[LEG] = .3}}
    E().start() say("collapse") say("1")
    open{kind = "crash", hurt = 1, who = {tostring(LEG)}}
    say("no")
    T.ok("it is one scene", I().now() ~= nil and I().now().ids.a and E().why() == "They know about it", tostring(E().why()))
    I().finish("a test", true)
    T.ok("over: you can call again", till(function() return I().now() == nil end) and E().why() ~= "They know about it", tostring(E().why()))
  end)
  T.case("an emergency call: said wrong", function()
    world{hurt = {[LEG] = .3, [HEAD] = .2}}
    call("crash", "0", "no")
    T.ok("nobody is hurt, you said: only the police come", till(function() return sent("patrol") ~= nil end) and T.sent("hospital_ask") == 0, units())
    sent("patrol").hear("here", nil, W.ONE)
    T.ok("they find two: the medics are called only now", till(function() return T.sent("hospital_ask") == 1 end) and now().hurt == 2 and T.told("more hurt than you said"), units())
    world{hurt = {[LEG] = .3}}
    call("collapse", "1", "no")
    till(function() return T.sent("hospital_ask") == 1 end)
    w.shoots = LEG
    T.ok("you did not say that somebody is armed", till(function() return T.told("somebody is armed") end) and now().state == "open", T.notices())
    w.shoots = nil
    world{hurt = {[LEG] = .3}}
    call("violence", "1", "armed")
    T.ok("armed: nobody goes in before the police", till(function() return sent("patrol") ~= nil end) and now().state == "open" and (not w.prompts or #w.prompts == 0), units())
  end)
  if T.in_phone then T.case("an emergency call: with the phone in the hand it is held there", function()
    world{hurt = {[LEG] = .3}}
    T.in_phone(true) E().start()
    for _, id in ipairs({"collapse", "1", "no"}) do
      local p = T.panel() T.ok("the control room is on the glass", p ~= nil and p.kind == "phone_call" and p.name == "Control room" and #p.options == 4 and w.talk == nil, p and p.text)
      if p then T.answer(id) T.wait(80) end
    end
    T.in_phone(false)
    T.ok("three answers, and help comes", till(function() return T.sent("hospital_ask") == 1 end), units())
  end) end
  T.case("an emergency call: a false alarm", function()
    world{}
    call("crash", "3", "no")
    till(function() return sent("patrol") ~= nil end) sent("patrol").hear("here", nil, W.ONE)
    T.ok("nothing there: a warning, free", till(function() return I().now() == nil end) and T.told("leave it at a warning") and vh.cash() == 1000, T.notices())
    T.ok("the line is busy for a minute", E().why() ~= nil, tostring(E().why()))
    T.set("readyAt", 0, "=emergency") w.sent = {}
    call("crash", "1", "no")
    till(function() return sent("patrol") ~= nil end) sent("patrol").hear("here", nil, W.ONE)
    T.ok("the second one costs $150", till(function() return I().now() == nil end) and vh.cash() == 850 and T.told("Another false alarm"), vh.cash() .. ", " .. T.notices())
    do                                             -- a strict life (event "tone"): the first one costs already. The control room's own function, no third call
      local falseAlarm = T.need("falseAlarm", "=emergency")
      T.set("alarms", 0, "=emergency") T.purse(1000) T.mark() falseAlarm("the city", AT) T.wait(60)
      T.ok("life is relaxed: the first one is a warning", vh.cash() == 1000 and T.told("leave it at a warning"), vh.cash() .. ", " .. T.notices())
      T.emit("tone", {value = "strict", from = "a test", chosen = true}) T.wait(60) T.later(function() T.set("tone", "relaxed") end)
      T.set("alarms", 0, "=emergency") T.mark() falseAlarm("the city", AT) T.wait(100)
      T.ok("life is strict: the first one costs already, and says so", vh.cash() == 850 and T.told("A false alarm. This one costs money"), vh.cash() .. ", " .. T.notices())
      T.emit("tone", {value = "relaxed", from = "a test", chosen = true}) T.wait(60)
      T.ok("the page counts them, and says what the next one does", tostring(T.says("False alarms")):find("emergency line 1", 1, true) ~= nil and tostring(T.says("False alarms")):find("the next one costs", 1, true) ~= nil, tostring(T.says("False alarms")))
    end
    world{}
    E().start() say(nil)
    T.ok("hung up: nothing happens", not E().busy() and I().now() == nil and #w.sent == 0)
    E().start() say("crash") say("end")
    T.ok("in the middle as well", not E().busy())
  end)
  T.case("one key beside somebody who is badly hurt", function()
    world{hurt = {[LEG] = .2}, offer = true}
    s.at = {x = 22, y = 6, z = 5}
    T.ok("it is offered", till(function() return w.prompts ~= nil and w.prompts[1].text == "Call for help" end))
    if w.prompts then w.prompts[1].on_use() end
    T.ok("the control room asks", w.talk ~= nil and w.talk.name == "Control room")
    world{hurt = {[LEG] = .2}, offer = true}
    s.at = {x = 22, y = 6, z = 5}
    T.emit("duty_role", {from = "a test", role = "police", on = true}) T.wait(2500)
    T.ok("not while you are on duty yourself", w.prompts == nil)
    world{hurt = {[LEG] = .8}, offer = true}
    s.at = {x = 22, y = 6, z = 5} T.wait(2500)
    T.ok("not for a scratch", w.prompts == nil)
    world{hurt = {[LEG] = .2}, offer = true}
    s.at = {x = 22, y = 6, z = 5}
    T.emit("event_running", {id = "street-life"}) T.wait(2500)
    T.ok("not beside an event of another mod: it asks by itself", w.prompts == nil)
    T.set("eventAt", -99999, "=emergency")
  end)

  -- Passers-by call for help (bystander.lua): the step is called with a clock of its own.
  local WIT = 900063
  local function street(o)
    T.need("helpers").bystander.stop()
    world(o)
    w.hurt[WIT], w.at[WIT] = 1, {x = 30, y = 6, z = 5}
    w.at[W.CAR] = {x = 20, y = 6, z = 5}
    w.sees, w.adopted, w.wreck = true, {}, o.wreck
    W.own("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function(a) return a == WIT and w.sees end)
    W.own("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return e == w.owned end)
    W.own("PED::IS_PED_FLEEING", function(e) return e == w.flees end)
    W.own("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return w.last end)
    T.fakeVh("adopt", function(e) w.adopted[#w.adopted + 1] = e return true end)
    T.need("fire").find = function() return nil end
    local B, clock = T.need("helpers").bystander, vh.ticks()
    T.set("offenceAt", -99999, "=bystander") T.set("eventAt", -99999, "=bystander") T.set("nextAt", 0, "=bystander") T.set("found", nil, "=bystander")
    T.later(function() T.need("cfg").bystander = false B.stop() end)
    B.calls = 0
    return function(ms) for _ = 1, ms // 1000 do clock = clock + 1000 T.need("cfg").bystander = o.off ~= true B.tick(clock) T.need("cfg").bystander = false end return #w.adopted, B.calls end
  end
  T.case("a passer-by calls for help", function()
    local find = T.need("fire").find T.later(function() T.need("fire").find = find end)
    local go = street{hurt = {[LEG] = .2}}
    T.ok("five seconds: nobody yet", go(6000) == 0) T.ok("after six somebody takes out the phone", go(1000) == 1 and w.adopted[1] == WIT, #w.adopted)
    local _, calls = go(7000) T.ok("seven seconds on the phone: not told yet", calls == 0 and I().now() == nil) _, calls = go(1000)
    local i = I().now() T.ok("then the control room knows: somebody lies there, and it is not your call", calls == 1 and i ~= nil and i.kind == "collapse" and i.hurt == 1 and i.mine == false and i.who[tostring(LEG)] == true and T.told("Somebody has called for help"), T.notices())
    I().stop() go(239000) T.ok("not again for four minutes", #w.adopted == 1) go(9000) T.ok("then somebody else may", #w.adopted == 2, #w.adopted)
    go = street{hurt = {[LEG] = .2}, wreck = true} go(16000) T.ok("a wreck and somebody hurt: an accident", I().now() ~= nil and I().now().kind == "crash", I().now() and I().now().kind)
    go = street{} T.need("fire").find = function() return {} end go(16000) T.ok("a fire", I().now() ~= nil and I().now().kind == "fire" and I().now().fire == true)
  end)
  T.case("when no passer-by calls", function()
    local find = T.need("fire").find T.later(function() T.need("fire").find = find end)
    local function none(what, o, set) local go = street(o) if set then set() end go(20000) T.ok(what, #w.adopted == 0 and I().now() == nil, #w.adopted .. " asked") end
    local HURT = {[LEG] = .2}
    none("nothing is there", {}) none("switched off", {hurt = {[LEG] = .2}, off = true}) none("nobody sees it", {hurt = {[LEG] = .2}}, function() w.sees = false end)
    none("25 m is too far", {hurt = {[LEG] = .2}}, function() w.at[WIT] = {x = 49.5, y = 6, z = 5} end) none("whoever runs away", {hurt = {[LEG] = .2}}, function() w.flees = WIT end)
    none("somebody of a mission", {hurt = {[LEG] = .2}}, function() w.owned = WIT end) none("you did it yourself", {hurt = {[LEG] = .2}}, function() T.set("offenceAt", vh.ticks() + 5000, "=bystander") end)
    none("in a mission", {hurt = {[LEG] = .2}}, function() s.mission = true end) none("the police are after you", {hurt = {[LEG] = .2}}, function() s.stars = 1 end)
    none("you are on duty", {hurt = {[LEG] = .2}}, function() T.emit("duty_role", {from = "a test", role = "medic", on = true}) T.wait(60) end)
    T.emit("duty_role", {from = "a test", role = "medic", on = false})
    none("your own dented car", {wreck = true}, function() w.last = W.CAR end)
    local go = street{hurt = {[LEG] = .2}} go(8000) T.ok("somebody is on the phone", #w.adopted == 1) w.hurt[LEG] = 1 go(10000) T.ok("the hurt one got up: nobody has to come", I().now() == nil)
    go = street{hurt = {[LEG] = .2}} go(8000) w.flees = WIT go(10000) T.ok("the caller runs: no call", I().now() == nil)
    go = street{hurt = {[LEG] = .2}} go(8000) T.need("stopAll")("a test", false, true) T.ok("a load in between: forgotten", T.get("caller", "=bystander") == nil and T.get("found", "=bystander") == nil)
  end)

  -- A mechanic and a tow truck from the app (carhelp.lua).
  local function broken(kind)
    world{} T.set("job", nil, "=carhelp") T.set("careAt", -99999, "=carhelp")
    w.last, w.engineIs, w.at[W.CAR], w.fixed = W.CAR, 0.1, {x = 14, y = 0, z = 5}, 0
    W.own("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return w.last end)
    W.own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return w.engineIs end) W.own("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(_, v) w.engineIs = v end)
    W.own("VEHICLE::SET_VEHICLE_TYRE_FIXED", function() w.fixed = w.fixed + 1 end)
    T.later(function() T.need("helpers").carhelp.stop() end)
    local C, clock = T.need("helpers").carhelp, vh.ticks()
    local function later(ms) C.tick(vh.ticks() + ms) end
    if kind then C.call(kind) end
    return C, later
  end
  T.case("a mechanic and a tow truck by phone", function()
    local C, later = broken("mechanic")
    T.ok("asked for in front of your car", #w.sent == 1 and w.sent[1].kind == "mechanic" and w.sent[1].at.x == 14 and w.sent[1].at.y == 3.2 and T.told("a mechanic is on the way"), T.notices())
    T.ok("the app says so", C.word("mechanic") == "coming" and C.word("tow") == "busy" and C.why("tow") == "Another one is on its way", C.word("mechanic") .. ", " .. C.word("tow"))
    w.sent[1].hear("near") w.sent[1].hear("here") w.sent[1].hear("working") T.ok("at work, nothing paid yet", C.word("mechanic") == "at work" and vh.cash() == 1000)
    later(8000) T.ok("eight seconds: not done", w.engineIs == 0.1) later(9500) T.ok("then engine and tyres are mended, and you pay", w.engineIs == 1.0 and w.fixed == 6 and vh.cash() == 750 and #w.over == 1 and not C.on(), vh.cash() .. ", " .. T.notices())
    C, later = broken("tow") w.sent[1].hear("working") later(9500) T.ok("the tow truck: it runs again, no more, for $120", w.sent[1].kind == "tow" and w.engineIs == 0.7 and w.fixed == 0 and vh.cash() == 880, w.engineIs .. ", " .. vh.cash())
    C, later = broken("tow") w.engineIs = 0.9 w.sent[1].hear("working") later(9500) T.ok("a better engine is not made worse", w.engineIs == 0.9)
    C, later = broken("mechanic") s.at = {x = 100, y = 0, z = 5} later(100) T.ok("you leave: it costs nothing", not C.on() and #w.over == 1 and vh.cash() == 1000 and T.told("It costs nothing"), T.notices())
    C, later = broken("mechanic") w.sent[1].hear("gone") T.ok("they turn back: nothing to pay", not C.on() and vh.cash() == 1000)
    C, later = broken("mechanic") later(241000) T.ok("four minutes and nobody there: over", not C.on() and vh.cash() == 1000)
    C = broken("mechanic") T.need("stopAll")("a test") T.ok("the part goes off: called off", not C.on() and #w.over == 1)
  end)
  T.case("why nobody comes for the car, and Car care does it", function()
    local C = broken() T.ok("the price stands in the app", C.word("mechanic") == "$250" and C.word("tow") == "$120" and C.why("mechanic") == nil, C.word("mechanic") .. " " .. C.word("tow") .. " " .. tostring(C.why("mechanic")))
    local page = T.phone("city", "emergency") local texts = {} for _, i in ipairs(page) do if type(i) == "table" then texts[tostring(i.text)] = i end end
    T.ok("both have a button", texts["Call a mechanic"] ~= nil and texts["Call a tow truck"] ~= nil and texts["Who can come"].fields[4][2] == "$120")
    w.at[W.CAR].x = 26 T.ok("16 m off: too far", tostring(C.why("mechanic")):find("has to be within", 1, true) ~= nil, tostring(C.why("mechanic"))) w.at[W.CAR].x = 25 T.ok("15 m: fine", C.why("mechanic") == nil, tostring(C.why("mechanic"))) w.last = nil T.ok("no car", C.why("tow") ~= nil)
    C = broken() s.mission = true T.ok("in a mission", C.why("tow") == "Not in a mission", tostring(C.why("tow"))) s.mission = false
    local function care(acts) T.emit("contacts", {from = "car-care", list = {{id = "service", name = "Roadside service", acts = acts}}}) T.wait(60) end
    C = broken() care({{act = "service", right = "$300"}, {act = "upright", why = "Not the car you drove last, or not now"}})
    T.ok("with Car care its price counts", C.word("mechanic") == "$300" and C.word("tow") == "$120", C.word("mechanic")) T.mark() C.call("mechanic") T.wait(60)
    local times, v = T.sent("contact_call") T.ok("and Car care sends its own", times == 1 and v.from == "car-care" and v.act == "service" and #w.sent == 0 and not C.on())
    care({{act = "service", right = "$300", why = "Sit at the wheel first"}, {act = "upright"}}) T.ok("its reason counts too", C.why("mechanic") == "Sit at the wheel first") T.mark() C.call("tow") T.wait(60)
    times, v = T.sent("contact_call") T.ok("a car on its roof: Car care's tow truck", times == 1 and v.act == "upright" and #w.sent == 0)
    T.set("careAt", -99999, "=carhelp")
  end)
  -- ---------------------------------------------------------------- only in the game: a whole scene, once with somebody on the road and once with a burning car
  local function whole(name, seconds, set)
    if T.rehearsal then return T.skip(name, "only in the game") end
    local cfg = T.need("cfg") cfg.crews, cfg.fire, cfg.incident, cfg.counter, cfg.report, cfg.helpcall, cfg.ask = true, true, true, false, false, false, false
    T.later(function() I().stop("the test is over") T.need("service").stop() T.need("fire").stop() for k in pairs(cfg) do cfg[k] = nil end end)
    T.part("hospital")
    local S = T.need("S") T.keep(S) S.mayCall = function() return false end S.called()      -- no visitor by chance walks into the scene
    local N, me = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
    local ahead = N("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 0.0, y = 16.0, z = 0.0})
    local road = vh.has("road_near") and vh.road_near(ahead) or ahead
    local v, p = set(N, me, road)
    if not v then return T.skip(name, "nobody could be placed here") end
    local began, was, seen, there = vh.ticks(), {}, {}, nil
    local function look()
      local _, o = T.sent("incident_state")
      if not o then return end
      for _, k in ipairs({"state", "police", "fire_crew", "medic"}) do
        if o[k] ~= was[k] then
          was[k] = o[k]
          seen[#seen + 1] = string.format("%s %s %.0f s", k, o[k], (vh.ticks() - began) / 1000)
          if k == "medic" and o[k] == "here" then there = N("ENTITY::DOES_ENTITY_EXIST", p) == true and T.need("S").far(T.need("S").pos(p), v.at) end
          if o[k] == "here" then vh.after(4000, function() T.shot("scene-" .. k) end) end
        end
      end
      return o.state == "over" or o.state == "refused"
    end
    T.mark()
    vh.emit("incident_open", v)
    local done = T.till(seconds * 1000, look)
    T.wait(4500)
    T.value(name .. ": who came and when", table.concat(seen, ", "))
    local _, o = T.sent("incident_state")
    if o and o.state == "refused" then return T.skip(name, tostring(o.why)) end
    T.game(name .. ": it comes to an end by itself", done, seen[#seen])
    T.game(name .. ": nobody is left hurt or stuck", o ~= nil and o.hurt == 0 and o.trapped == 0 and o.fire == false, o and o.hurt .. " hurt, " .. o.trapped .. " stuck, fire " .. tostring(o.fire))
    if there ~= nil then T.game(name .. ": the medics find who is hurt", there and there < 25, there and string.format("%.0f m from the place", there) or "gone") end
    T.look(name .. ": police and medics at one place, nobody in the other's way", "in the pictures")
  end
  local function hurt(N, at, car)
    local p = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = at.x, y = at.y, z = at.z + 0.5}, 0.0)
    if not p then return end
    T.later(function() if N("ENTITY::DOES_ENTITY_EXIST", p) then vh.delete(p) end end)
    T.wait(800)
    if car then                                  -- a healthy car and a fire beside it: the driver drove off, and the medics knelt before nobody (picture 019 of 2026-12-27)
      N("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
      N("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
      N("PED::SET_PED_INTO_VEHICLE", p, car, -1)
    else                                         -- left to themselves they got up and were 119 m away when the medics came (2026-12-27)
      N("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
      T.need("S").pose(p, "lie")
    end
    N("ENTITY::SET_ENTITY_HEALTH", p, math.floor((N("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 200) * 0.35), nil, false, false)
    return p
  end
  T.case("a real scene: somebody on the road", function()
    whole("an accident", 170, function(N, _, road)
      local p = hurt(N, road)
      return p and {id = "real1", from = "a test", kind = "crash", at = road, hurt = 1, mine = true, ours = true, who = {tostring(p)}}, p
    end)
  end)
  T.case("a real scene: somebody in a burning car", function()
    whole("a burning car", 220, function(N, _, road)
      local key = vh.find_model("sultan")
      local car = key and vh.spawn_vehicle(key, {x = road.x, y = road.y, z = road.z + 0.6}, 0.0)
      if not car then return end
      T.later(function() N("FIRE::STOP_FIRE_IN_RANGE", road, 15.0) if N("ENTITY::DOES_ENTITY_EXIST", car) then vh.delete(car) end end)
      T.wait(1200)
      local p = hurt(N, {x = road.x + 3, y = road.y, z = road.z}, car)
      N("FIRE::START_SCRIPT_FIRE", {x = road.x, y = road.y + 4.5, z = road.z}, 25.0, 0, 1.0, 0)
      return p and {id = "real2", from = "a test", kind = "crash", at = road, hurt = 1, trapped = 1, fire = true, mine = true, ours = true, who = {tostring(p)}}, p
    end)
  end)
end
