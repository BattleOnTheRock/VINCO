-- Test of steps.lua and sober.lua (docs/mod-tests.md): what you may do at a traffic stop before you decide, and what they do. test.lua runs it.
return function(T, C)
  local M, U, H, c, who, mine, hunted, chased, taken, frozen, plays, loads
  local function town(o)
    C.town(2)
    H, U = T.need("H"), C.U()
    M, frozen, plays, loads = U.steps, {}, {}, true
    T.toggle("Traffic stops in steps", true) T.toggle("Drivers may flee", true)
    U.my.stopHint, U.my.stopBroke = true, nil
    T.fakeVh("adopt", function() return true end) T.fakeVh("model_name", function() return "Karin Sultan (sultan)" end)
    T.fakeVh("anim_play", function(p, dict, clip) plays[#plays + 1] = {p, dict, clip} if loads == "refused" then return false, "not loaded" end return true end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) frozen[C.id(e)] = on end)
    T.fake("ENTITY::IS_ENTITY_PLAYING_ANIM", function() C.anim = (C.anim or 0) + 1 return loads == true and C.anim < 4 end)
    T.fake("STREAMING::REQUEST_ANIM_DICT", true) T.fake("STREAMING::REMOVE_ANIM_DICT", true) T.fake("STREAMING::HAS_ANIM_DICT_LOADED", function() return loads ~= false end)
    T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
    T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(p, to) C.put(p, to.x, to.y) end)
    T.fake("TASK::TASK_ENTER_VEHICLE", function(p, car) if C.goes ~= false then C.sit(p, car) end end) C.goes = nil
    T.fake("TASK::TASK_LEAVE_ANY_VEHICLE", function(p) if C.stays ~= true then C.sit(p, nil) end end) C.stays = nil
    hunted, chased, taken = nil, nil, nil
    local h, ch, a = H.hunt, H.chase, H.arrest
    H.hunt = function(w, k) hunted = {w, k} end H.chase = function(w, x, k) chased = {w, x, k, frozen[C.id(x)]} end H.arrest = function(w, k) taken = {w, k} end
    T.later(function() H.hunt, H.chase, H.arrest = h, ch, a if U.stop then U.stopOver("the test is over") end M.homes(0, true) end)
    mine = C.car()
  end
  local function turn(times) for _ = 1, times or 1 do if U.stop then local b = U.stop.busy if b and b.done and not b.wait then b.done(b, vh.ticks()) end if b then b.since, b.till = b.since - 20000, b.till - 20000 if b.wait then b.wait = 0 end if b.out then b.out = b.out - 20000 end end U.tick(vh.ticks()) end T.wait(20) end end
  local function pull(o)                          -- to the window. o: what is true of this stop
    if U.stop then U.stopOver("the next one") end
    hunted, chased, taken = nil, nil, nil
    C.W().cars = {} C.sit(C.me(), mine) C.put(C.me(), 0, 0) C.pace(12) c, who = C.traffic(1, 15) T.mark() T.press("Stop the car ahead")
    local s = U.stop
    s.fault, s.carries, s.nature, s.drunk, s.sign, s.smell, s.lose, s.risk, s.throw = "none", nil, "gives", 0, nil, nil, false, 0, 99
    for k, v in pairs(o or {}) do s[k] = v end
    C.pace(0) U.tick(vh.ticks()) U.tick(vh.ticks()) C.sit(C.me(), nil) C.put(C.me(), 2.5, 15) U.tick(vh.ticks()) T.wait(40)
    return s
  end
  local function has(id) local p = T.panel() for _, o in ipairs(p and p.options or {}) do if o.id == id then return o end end end
  local function say(...) for _, id in ipairs({...}) do C.say(id) turn(3) end end

  C.outside("patrol: a stop in steps, in any order", function()
    town()
    local s = pull({fault = "car", nature = "hides", carries = "goods"})
    T.ok("steps first, and every decision at once", has("radio") and has("ask") and has("out") and has("test") and has("wave") and has("take") and not has("search"), T.panel() and #T.panel().options)
    T.shot("steps") C.say("ask") T.ok("three questions", T.panel() and has("where") and has("whose") and has("things"))
    C.say("whose") T.ok("what they say does not fit", s.odd and has("whose").why == "You asked" and #T.panel().text > 10, T.panel().text) C.say("back")
    T.ok("it stands on the window", T.panel() and has("take"))
    s.obeys = {out = true} say("out") T.ok("they stand beside the car, away from the road", s.out == "there" and C.at(who).x > C.at(c).x and has("search"), C.at(who).x .. ", " .. C.at(c).x)
    say("search") C.say("look") T.ok("it takes a moment", s.busy ~= nil and T.panel() == nil) turn(2) T.ok("the car: stolen goods, and no word against you", s.found == "goods" and T.told("you find headphones") and not T.told("no reason"), T.notices())
    local was = C.paid() T.mark() C.say("take") T.ok("arrested, and they carry what you found", taken and taken[1] == who and taken[2].has[1] == "goods" and taken[2].proof and U.stop == nil, T.notices())
  end)

  C.outside("patrol: without a reason, and back into the car", function()
    town()
    local s = pull({nature = "gives", obeys = {out = true}})
    say("out", "search") T.ok("it is said before", T.panel().text:find("no reason yet", 1, true) ~= nil, T.panel().text)
    local was = U.my.standing C.say("pat") turn(2) T.ok("searched without a reason: noted once", U.my.standing == was - 5 and T.told("no reason for a search") and T.told("nothing on them"), T.notices())
    say("search") C.say("look") turn(2) T.ok("and not twice", U.my.standing == was - 5)
    C.goes = false T.mark() C.say("wave") T.ok("waved on: right, and they get in first", U.stop == nil and T.told("right: their papers were in order") and T.called("TASK::TASK_ENTER_VEHICLE") == 1 and T.called("TASK::TASK_VEHICLE_DRIVE_WANDER") == 0 and not C.given(who), T.effects())
    C.sit(who, c) C.goes = nil T.wait(700) T.ok("then they drive on and are given back", M.waits() == 0 and C.given(who) and C.given(c))
    C.goes = false s = pull({obeys = {out = true}}) say("out") C.say("wave") T.wait(400) T.ok("they do not get in: held no longer than", M.waits() == 1)
    C.W().mission = true U.tick(vh.ticks()) C.W().mission = nil T.ok("a mission: given back at once", M.waits() == 0 and C.given(who))
    C.goes, C.stays = nil, true s = pull({obeys = {out = true}}) C.say("out") turn(2) T.ok("the door does not open: the stop goes on", U.stop == s and s.out == nil and T.panel() and T.told("does not open"), T.notices())
  end)

  C.outside("patrol: they do not want to", function()
    town() C.luck(0)
    local s = pull({nature = "hides", obeys = {out = false}})
    C.say("out") T.ok("they say no", T.panel() and has("calm") and has("order") and has("leave") and s.out == nil, T.panel() and T.panel().text)
    C.say("leave") T.ok("you leave it: the stop goes on", has("take") and has("out") and U.stop == s)
    C.say("out") C.say("calm") turn(3) T.ok("explained, and they do it", s.out == "there" and hunted == nil, tostring(s.out))
    C.luck(0.99) s = pull({nature = "runs", obeys = {out = false}}) C.say("out") C.say("order") C.say("order") T.ok("nothing to lose: they grumble and do not run", hunted == nil and chased == nil and U.stop == s, T.notices())
    C.say("order") turn(3) T.ok("and the third time they do it", s.out == "there", tostring(s.out))
  end)

  C.outside("patrol: they flee", function()
    town()
    local s = pull({fault = "warrant", nature = "runs", lose = true, risk = 80, throw = 1, obeys = {out = true}})
    C.say("out") T.ok("they drive off: the fix is off the car first", chased and chased[1] == who and chased[2] == c and chased[4] == false and U.stop == nil and chased[3].warrant, T.notices())
    T.ok("the book knows", H.book.my.list[#H.book.my.list].how == "fled")
    U.my.stopBroke = nil s = pull({fault = "warrant", lose = true, risk = 80, throw = 1, obeys = {out = true}}) C.put(C.me(), 1, 20) C.say("out") T.ok("you stand before the car: they get out and run", chased == nil and s.breaking, T.notices()) turn(1)
    T.ok("on foot", hunted and hunted[1] == who and not hunted[2].armed and U.stop == nil)
    s = pull({fault = "warrant", carries = "knife", lose = true, risk = 80, throw = 60, obeys = {out = true}}) say("out") T.ok("not yet", s.out == "there")
    U.my.stopBroke = "run" s.throw = 3 say("search") C.say("pat") T.ok("a knife: said before it comes", hunted and hunted[2].armed == "weapon_knife" and T.told("watch out"), T.notices())
    s = pull({fault = "warrant", carries = "knife", lose = true, risk = 40, throw = 39, obeys = {out = true}}) C.say("take") T.ok("no step taken: all of it comes at the cuffs", chased and taken == nil, T.notices())
    s = pull({fault = "warrant", lose = true, risk = 40, throw = 12, radio = false}) C.say("radio") turn(1) T.ok("they hear the radio at the window: not enough yet", U.stop == s and T.told("There is a warrant") and T.panel()) U.stopOver("next")
        U.my.stopBroke = nil s = pull({fault = "warrant", lose = true, risk = 40, throw = 7}) C.say("radio") turn(1) T.ok("heard, and off they go", chased ~= nil)
    s = pull({fault = "warrant", lose = true, risk = 40, throw = 7}) C.say("radio") C.put(C.me(), 9, 15) turn(1) T.ok("some steps away they hear nothing, but nobody watched them", chased == nil and U.stop == s and s.turned and s.gone and not has("take"), tostring(chased) .. tostring(U.stop == s) .. tostring(s.turned) .. tostring(T.panel() and T.panel().text))
    C.put(C.me(), 2.5, 15) turn(1) C.use("Talk to the driver again") T.wait(40) T.ok("back at the window", T.panel() and has("radio").why, T.notices())
    T.toggle("Drivers may flee", false) s = pull() M.begin(s) T.ok("switched off: nobody does", M.chance(s, "cuffs") == 0)
  end)

  C.outside("patrol: sober or not", function()
    town()
    local s = pull({nature = "drunk", drunk = 0.5, smell = true, sign = "It smells of beer when the window comes down.", obeys = {out = true, test = true}})
    C.say("test") T.ok("in the car only the device", has("walk").why and has("leg").why and (has("blow").why or "") == "", tostring(has("walk") and has("walk").why) .. tostring(has("blow") and has("blow").why)) C.say("back")
    say("out") C.anim = 0 C.say("test") C.say("walk") T.wait(1500) T.ok("the scene of the game: the other one's half", plays[1] and plays[1][1] == who and plays[1][2]:find("walk_and_turn", 1, true) and plays[1][3] == "action_ped_01", plays[1] and plays[1][2])
    turn(3) T.ok("mistakes", s.test.walk and s.test.walk >= 2 and T.panel(), s.test.walk)
    loads = "refused" C.anim = 9 C.say("test") C.say("leg") T.wait(300) turn(3) T.ok("it does not play: in words, and it counts", s.test.leg and T.panel() and M.sober.bad("leg") ~= nil, tostring(M.sober.bad("leg")))
    C.say("ticket") T.ok("a ticket is too little", T.told("a mistake: they had been drinking"), T.notices())
    s = pull({nature = "drunk", drunk = 0.7, smell = true, obeys = {out = true, test = true}}) C.say("test") C.say("blow") T.wait(200) turn(3) T.ok("the device", s.test.blow == "far" and T.told("far too much"), T.notices())
    C.say("take") T.ok("arrested for it", taken and taken[2].text == "somebody who drove drunk" and T.told("right: they had been drinking"), T.notices())
    s = pull({drunk = 0, obeys = {test = true}}) C.say("test") C.say("blow") T.wait(200) turn(3) T.mark() C.say("take") T.ok("sober and arrested: a mistake", taken == nil and T.told("a mistake"), T.notices())
    s = pull({nature = "drunk", drunk = 0.4, obeys = {test = false}}) C.luck(0.99) C.say("test") C.say("blow") C.say("calm") C.say("leave") C.say("test") C.say("blow") T.ok("refused twice: it counts like a yes", s.test.blow == "refused" and T.told("counts like a yes"), T.notices())
    C.say("take") T.ok("and is enough", taken ~= nil, T.notices())
    local Z, bad, good = M.sober, 0, 0 for _ = 1, 400 do local function d(k) return math.random(k) end bad = bad + (Z.signs("walk", 0.5, d) >= 2 and 1 or 0) good = good + (Z.signs("walk", 0, d) == 0 and 1 or 0) end
    T.ok("the sums", Z.result({blow = "much"}) == "failed" and Z.result({walk = 3}) == "unclear" and Z.result({walk = 2, leg = 2}) == "failed" and Z.result({walk = 0, leg = 0}) == "passed" and Z.result({walk = 5, leg = 5, blow = "nothing"}) == "passed")
  end)

  C.outside("patrol: a sobriety scene to its end", function()
    town()
    local Z, SO = M.sober, "=sober"
    T.ok("none of them is broken off by us", T.need("LONG", SO) > Z.TAKES.walk and T.need("LONG", SO) > Z.TAKES.leg and T.need("LONG", SO) > Z.TAKES.blow and Z.MOST >= T.need("LONG", SO))
    local s = pull({drunk = 0, obeys = {out = true, test = true}}) say("out") C.say("test") C.say("walk")
    T.ok("the stop waits longer than the longest one", s.busy and s.busy.till - s.busy.since > Z.MOST and s.busy.bar < s.busy.ms, s.busy and s.busy.ms) U.stopOver("next")
    T.keep(T.need("bad", SO)) T.need("bad", SO).blow = nil      -- a case before this one let it fail
    local long, on, how, ms = T.need("LONG", SO), true, nil, nil T.later(function() T.set("LONG", long, SO) end)
    T.fake("ENTITY::IS_ENTITY_PLAYING_ANIM", function() return on end) loads = true
    local function play() how = nil Z.play(who, "blow", false, function(ok, h, t) how, ms = ok and h or "no", t end) end
    play() T.wait(900) on = false T.ok("over by itself: played", T.till(1500, function() return how ~= nil end) and how == "played" and ms > 500, tostring(how))
    on = true T.set("LONG", 600, SO) play() T.ok("broken off by us: said so", T.till(3000, function() return how ~= nil end) and how == "cut off", tostring(how))
  end)

  C.outside("patrol: every way out of a stop in steps", function()
    town()
    for _, e in ipairs({{"the driver is gone", function() C.dead(who) U.tick(vh.ticks()) C.dead(who, true) end}, {"a mission", function() C.W().mission = true U.tick(vh.ticks()) C.W().mission = nil end}, {"a load", function() T.emit("player_spawned", {}) end},
      {"too long", function() for _ = 1, 3 do if U.stop then U.stop.since = vh.ticks() - 250000 U.stop.busy = nil U.tick(vh.ticks()) end end end}, {"handed back", function() U.stopOver("handed back") end}}) do
      for _, at in ipairs({"window", "busy", "outside"}) do
        local s = pull({obeys = {out = true}})
        if at == "busy" then C.say("radio") elseif at == "outside" then say("out") if T.panel() then T.answer(nil, "closed") end end
        e[2]() M.homes(0, true) T.wait(20) T.ok(e[1] .. ", " .. at, U.stop == nil and s.busy == nil and s.again == nil and T.panel() == nil and C.given(c) and C.given(who) and frozen[C.id(c)] == false, T.notices())
      end
    end
    local s = pull() T.answer(nil, "closed") T.wait(40) T.ok("no answer: no decision", U.stop == s and not has("take"), tostring(T.panel() and T.panel().text)) turn(1) C.use("Talk to the driver again") T.wait(40) T.ok("again at the window", T.panel() ~= nil)
    C.say("ask") C.put(C.me(), 30, 15) C.say("back") C.say("radio") C.put(C.me(), 90, 15) U.tick(vh.ticks()) T.ok("you walked off: broken off, and they wait", U.stop == s and s.busy == nil and T.told("you walked away"), T.notices())
    C.put(C.me(), 900, 0) U.tick(vh.ticks()) T.ok("far away: over", U.stop == nil)
  end)
end
