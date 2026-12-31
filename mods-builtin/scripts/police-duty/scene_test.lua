-- Test of scene.lua and nature.lua (docs/mod-tests.md). test.lua runs it: load(vh.read_file("scene_test.lua"), "=scene_test.lua")()(T, C)
-- C: what test.lua has at hand: town, put, at, id, me, use, say, paid, luck, uses, U. All of it stands outside the game but the last case.
return function(T, C)
  local X, N, U
  local FLEE, FIGHT, HANDS = C.FLEE, C.FIGHT, C.HANDS
  local people, gun, sirens, warp
  local function town(rank)
    C.town(rank)
    X, U = T.need("X"), C.U()
    N = T.need("N", "=scene")
    people, gun, sirens, warp = {}, nil, false, 0
    X.over("again") T.need("S").clear("again", "now")
    T.toggle("Calls with a witness", true)
    local ticks, after = vh.ticks, vh.after
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 20000 and 1 or ms, fn) end)
    T.fakeVh("nearby_people", function() return people end)
    T.fakeVh("weapon", function() return gun end)
    T.fakeVh("outfit", function() return {} end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function() return C.speed end) C.speed = 0
    T.fake("VEHICLE::IS_VEHICLE_SIREN_ON", function() return sirens end)
    T.fake("PED::IS_PED_SHOOTING", function() return C.shoots == true end) C.shoots = nil
    T.later(function() X.over("the test is over") end)
  end
  local function tick(times) for _ = 1, times or 1 do X.tick(vh.ticks()) end end
  local function begin(o) people = {} X.over("again") T.need("S").clear("again", "now") if C.call() then T.need("close")() end T.need("arrest").stop() T.need("Q").over("again", true) warp = warp + 1000 C.speed = 0 gun = nil C.put(C.me(), 0, 0) X.begin(o) return X.on() end
  local function text() return T.panel() and T.panel().text or "no panel" end
  local function to(e, far) local p = C.at(e) C.put(C.me(), p.x + (far or 2), p.y) tick() end
  local function told(way)                       -- the witness has said what they know; then the search
    C.use("Ask what they saw") C.say("look") if way ~= false then C.say("way") end C.say("go") T.till(500, function() return not X.on() or X.on().man end) tick()
    return X.on() and X.on().man and X.on().man.ped
  end
  local function speak() C.use("Speak to them") end
  local function passer(x, y) local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0) C.put(e, x, y) return e end

  T.case("what words do to each kind of person", function()
    town()
    local ok, worst = true, ""
    for _, k in ipairs(N.KINDS) do
      for _, w in ipairs(N.WORDS) do
        for _, o in ipairs({{}, {gun = true}, {stun = true}, {mate = true, far = 12}, {rough = true, round = 3, out = true}}) do
          local c = N.chance(k, w, o)
          if c < 5 or c > 95 or N.next(k, w, o, c) ~= "up" or not ({again = 1, run = 1, draw = 1, shoot = 1, stab = 1, up = 1})[N.next(k, w, o, 100)] then ok, worst = false, k .. " " .. w end
        end
      end
      if #N.SIGNS[k] < 2 or not N.AGAIN[k] then ok, worst = false, k end
    end
    T.ok("every kind has an answer to every word", ok, worst)
    T.ok("a gun frightens those who are afraid", N.chance("afraid", "order", {gun = true}) < N.chance("afraid", "order", {}) and N.chance("knife", "warn", {gun = true}) > N.chance("knife", "warn", {}))
    T.ok("patience helps", N.chance("drunk", "calm", {round = 2}) > N.chance("drunk", "calm", {}))
    T.ok("the way you come counts", N.chance("runs", "order", {rough = true}) < N.chance("runs", "order", {mate = true}))
    T.ok("nobody talks for ever", N.next("drunk", "calm", {round = 3}, 100) == "up" and N.next("hides", "calm", {round = 3}, 100) == "run")
    T.ok("a hand in the pocket may be both", N.SIGNS.knife[1] == N.SIGNS.shoots[1])
  end)

  T.case("a call with a witness", function()
    town()
    T.mark()
    local c = begin{what = "bag", nature = "gives", wrong = false, innocent = false}
    T.ok("a witness and no suspect", c and c.caller and not c.man and T.told("somebody took a bag from a table") and C.call() == nil and T.says("Call") == "Speak to the witness", T.notices())
    C.use("Ask what they saw") T.ok("what they saw", text():find("My bag hung on the chair", 1, true), text())
    C.say("look") T.ok("man or woman, about how old, the clothes", text() == X.said(c) and text():find(c.look.clothes, 1, true) and text():find(X.person(c.look), 1, true), text())
    C.say("before") T.ok("seen before?", text():find("No, never", 1, true), text())
    C.say("way") T.ok("the way", text():find("went to the ", 1, true), text())
    C.say("go") T.till(500, function() return c.man end) tick()
    T.ok("a district and a line at the top, and nobody is marked", c.man and c.state == "search" and C.marks() == 1 and (T.task("scene") or ""):find(c.look.clothes, 1, true) and T.called(FLEE) == 0, tostring(T.task("scene")))
    to(c.man.ped, 6) T.ok("six metres off: no key", c.near == nil)
    to(c.man.ped, 2) T.ok("beside them: the same key as for everybody", c.near == c.man.ped) speak()
    C.say("ask") T.ok("they say no, and you notice something", text() == N.SIGNS.gives[1], text())
    C.say("you") T.ok("three words", #T.panel().options == 3 and X.on().state == "words", text())
    C.say("calm") T.ok("they talk", text() == c.what.lie, text())
    local s = c.man.ped
    T.mark() C.say("take")
    T.ok("hands up, and from here it is an arrest", X.on() == nil and C.call() and C.call().suspect == s and C.call().state == "hands up" and T.called(HANDS) >= 1 and T.task("scene") == nil, T.notices())
    T.ok("they stay ours while the call runs: the menu must not take them away 70 m off", not C.given(s) and c.man.over == true and c.man.ped == s, tostring(C.given(s)))
    T.toggle("A report after an arrest", true)
    C.arrest() T.ok("cuffed and paid", C.call() == nil and C.paid() == 380 and T.told("suspect arrested - $380"), T.notices())
    T.till(1500, function() return T.panel() and T.panel().name == "Your report" end) C.say("a")
    T.ok("the report asks what you used", text() == "What did you use?" and #T.panel().options == 5, text()) C.say("words")
    T.ok("and that was right", T.get("report", "=duty") and T.get("report", "=duty").right == 2, text()) C.say("stop") T.toggle("A report after an arrest", false)
  end)

  C.outside("casework: the circle", function()
    local A = load(vh.read_file("area.lua"), "=area")()(vh)
    local p, most, least = {x = 200, y = 300, z = 5}, 0, 1
    for _ = 1, 500 do local a = A.new(p, 0) local d = C.far(a.mid, p) / a.r most, least = math.max(most, d), math.min(least, d) end
    T.ok("always inside, never in the middle", most < 0.9 and least > 0.2, string.format("%.2f to %.2f", least, most))
    local a = A.new(p, 0, A.CAR) T.ok("a car: a bigger one", a.r > 2 * A.FOOT[1])
    a = A.new(p, 0) T.ok("who looks elsewhere hears sooner", A.due(a, A.OUTSIDE, {x = 900, y = 0}) and not A.due(a, A.OUTSIDE, a.mid) and A.due(a, A.INSIDE, a.mid))
    local r = a.r T.ok("out of it: a new circle, no smaller, and the way they went", A.word(a, {x = 200, y = 380, z = 5}, 1, false) == "north" and a.r == r and a.words == 0 and not A.out(a, {x = 200, y = 380}))
    for _ = 1, 9 do A.word(a, p, 2) end T.ok("it does not become a point", a.r == A.FOOT[2], a.r)
    T.ok("help comes well before the end of the call", A.WORDS * A.INSIDE < 480000 * 0.6)
    local rings = {}
    T.fakeVh("map_places", function(key, list) rings[key] = list return true end)
    town() C.luck(.99) begin{what = "bag", nature = "afraid", wrong = false} told()
    local c = X.on() T.ok("a ring on the map", rings.scene and #rings.scene > 9 and not c.marked)
    C.put(C.me(), c.mid.x, c.mid.y)
    T.mark() warp = warp + 71000 tick() T.ok("a word comes in by itself", c.area.words == 1 and c.area.r < 60 and T.told("The circle is smaller now"), T.notices())
    warp = warp + 71000 tick() warp = warp + 71000 T.mark() tick() T.ok("the third: somebody stays with them", c.marked and rings.scene == nil and T.told("They are marked"), T.notices())
    X.over("a load") T.ok("over: nothing stays on the map", rings.scene == nil and c.mark ~= nil and X.on() == nil)
    begin{what = "bag", nature = "afraid", wrong = false} told() c = X.on()
    T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return false end) local view = true T.fakeVh("world_to_screen", function() if view then return .5, .5 end end)
    to(c.man.ped, 12) tick(5) T.ok("behind a wall: not seen", not c.marked)
    T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return true end)
    T.mark() tick(4) T.ok("in plain view: marked", c.marked and T.told("that could be them"), T.notices())
    view = false begin{what = "bag", nature = "afraid", wrong = "clothes"} told() c = X.on() view = true to(c.man.ped, 12) tick(5) T.ok("with the wrong clothes in mind: not known", not c.marked)
    X.over("enough")
  end)

  C.outside("the witness is wrong in one thing", function()
    town()
    local c = begin{what = "bag", nature = "afraid", wrong = "age"}
    T.ok("they say I think", X.said(c):find("I think it was", 1, true) == 1 and not X.said(c):find(X.person(c.look), 1, true), X.said(c))
    c = begin{what = "bag", nature = "afraid", wrong = "way"} C.luck(.99) c = begin{what = "bag", nature = "afraid", wrong = "way", innocent = false} told()
    local w = c.mid
    T.ok("the marker lies wrong", c.astray and C.far(w, c.home) > 40, C.far(w, c.home))
    local p = passer(c.mid.x, c.mid.y) people = {p}
    to(p) speak() local was = U.my.standing C.say("you")
    T.ok("the wrong one: a little standing, and what they saw", U.my.standing == was - 1 and text():find("I have been at work since six", 1, true) and text():find("They went to the ", 1, true), text())
    T.ok("and the marker is right now", C.far(c.mid, c.home) <= c.area.r and c.area.r < 60 and not c.astray) C.say("ok")
    tick() speak() T.ok("nobody is asked twice", T.told("you asked them already"), T.notices())
    c = begin{what = "bag", nature = "afraid", wrong = "clothes"} told() p = passer(c.mid.x + 30, c.mid.y + 30) people = {p} to(p) speak() C.say("ask")
    T.ok("asked only: they came just now, and it costs nothing", text():find("only just came out", 1, true) and U.my.standing == was - 1, text()) C.say("ok")
    p = passer(c.mid.x + 30, c.mid.y - 30) people = {p} C.luck(0) to(p) speak() C.say("ask") T.ok("or they have seen the right clothes", text():find(c.look.clothes, 1, true) and not c.wrong, text()) C.say("ok")
    c = begin{what = "bag", nature = "afraid", wrong = "way"} told() C.put(C.me(), c.mid.x, c.mid.y) warp = warp + 76000 T.mark() tick()
    T.ok("nobody asked anybody: the radio moves the marker after a while", not c.astray and T.told("another caller has seen them"), T.notices())
    c = begin{what = "bag", nature = "afraid"} C.use("Ask what they saw") C.say("go") T.till(500, function() return c.man end) tick()
    T.ok("nobody asked the witness: nobody knows what they look like", (T.task("scene") or ""):find("somebody who was in a hurry", 1, true) and T.told("You do not know what they look like"), tostring(T.task("scene")))
  end)

  C.outside("somebody who did nothing", function()
    town()
    local c = begin{what = "blow", nature = "afraid", wrong = false, innocent = true} to(told()) speak() C.say("you") C.say("calm")
    T.ok("their side of it", text() == c.what.true_, text()) T.mark() local was = U.my.standing C.say("go")
    T.ok("let go, and rightly", X.on() == nil and C.call() == nil and C.paid() == 210 and U.my.standing == was + 4, T.notices())
    c = begin{what = "blow", nature = "afraid", wrong = false, innocent = true} to(told()) speak() C.say("you") C.say("calm") C.say("take") was = U.my.standing T.mark() C.arrest() T.wait(100)
    local A, held = T.need("H").asks, true local real = A.held A.held = function() return held end T.later(function() A.held = real end)
    warp = warp + 60000 T.wait(100) T.ok("in cuffs, searched or on the way: no verdict yet", not T.told("they did nothing") and U.my.standing == was, T.notices())
    held = false T.wait(100) T.ok("taken in all the same: a mistake, once", U.my.standing == was - 5 and T.told("they did nothing"), T.notices()) T.wait(200) T.ok("and only once", U.my.standing == was - 5) A.held = real
    c = begin{what = "blow", nature = "afraid", wrong = false, innocent = true} to(told()) speak() C.say("you") C.say("calm") C.say("take") local who = C.call().suspect C.arrest() T.ok("the arrest lasts while they stand there in cuffs", A.held(who) == true and A.wrong(who) == true)
    was = U.my.standing A.halt("a load") T.need("arrest").stop() T.wait(200) T.ok("a load: no verdict afterwards", U.my.standing == was, U.my.standing - was)
    c = begin{what = "bag", nature = "drunk", wrong = false, innocent = false} to(told()) speak() C.say("you") C.say("calm") was = U.my.standing C.say("go")
    T.ok("it was them, and you let them go", U.my.standing == was - 5 and T.told("and it was them"), T.notices())
  end)

  C.outside("words that do not work, and how you come", function()
    town()
    C.luck(.99)
    local function face(o) local c = begin(o) told() to(c.man.ped) speak() C.say("you") return c, c.man.ped end
    local c, s = face{what = "bag", nature = "runs", wrong = false}
    T.mark() C.say("order") T.ok("somebody who runs", C.call() and C.call().state == "running" and T.called(FLEE) == 1 and X.on() == nil and T.told("they run"), T.notices())
    c, s = face{what = "threat", nature = "knife", wrong = false} C.say("warn")
    T.ok("the knife comes out, and you may still talk", X.on() == c and c.out and C.armed(s) == "weapon_knife", text())
    T.mark() C.say("order") T.ok("not talked down: they come", C.call() and C.call().kind.armed == "weapon_knife" and T.called(FIGHT) == 1, T.effects())
    c, s = face{what = "threat", nature = "knife", wrong = false} C.say("warn") C.luck(0) C.say("calm") T.ok("talked down: hands up, and the knife is not forgotten", C.call() and C.call().state == "hands up" and C.call().kind.armed == "weapon_knife", T.notices()) C.luck(.99)
    c, s = face{what = "kiosk", nature = "shoots", wrong = false} T.mark() C.say("order") T.ok("one who shoots", C.call() and C.call().kind.armed == "weapon_pistol" and C.call().kind.began == true and C.call().kind.warned == true and T.called(FIGHT) == 1, T.effects())
    c, s = face{what = "blow", nature = "drunk", wrong = false, innocent = false} C.say("calm") T.ok("say it again", X.on() == c and c.round == 2 and text() == N.AGAIN.drunk[2], text())
    C.say(nil) T.ok("no word from you: they walk on, and nothing is lost", X.on() == c and c.state == "search" and T.told("they walk on"), T.notices())
    c = begin{what = "bag", nature = "runs", wrong = false} told() to(c.man.ped, 20) C.speed = 6 T.mark() tick(2) T.ok("a moment is not enough", X.on() == c) tick(2)
    T.ok("you come running: they are off", C.call() and T.told("they saw you running") and T.called(FLEE) == 1, T.notices())
    c = begin{what = "bag", nature = "hides", wrong = false} told() to(c.man.ped, 20) gun = 0x1234 T.mark() local old = c.home tick(3)
    T.ok("a gun: this one slips away, and somebody has seen where", X.on() == c and c.home ~= old and T.told("slipped away") and T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS") == 1, T.notices())
    c = begin{what = "bag", nature = "hides", wrong = false} told() to(c.man.ped, 25) c.area.words = 2 warp = warp + 71000 tick() local held = c.marked gun = 0x1234 tick(3)
    T.ok("marked already, and slips away: looked for again, and not a mark that stays behind", held == true and X.on() == c and c.moved == true and not c.marked, tostring(held) .. " " .. tostring(c.moved) .. " " .. tostring(c.marked))
    gun = nil warp = warp + 71000 tick() T.ok("and the next word marks them again", X.on() == c and c.marked == true)
    c = begin{what = "bag", nature = "gives", wrong = false} told() to(c.man.ped, 20) gun = 0x1234 tick(4) T.ok("one who gives up stays", X.on() == c and c.rough ~= nil)
  end)

  C.outside("every other end of a call with a witness", function()
    town()
    local c = begin{what = "bag", nature = "gives"}
    T.ok("nothing else meanwhile", not U.free() and C.radio() == nil and T.told("finish the current call first"), T.notices())
    T.press("Give up this call") T.ok("given back", X.on() == nil and C.marks() == 0 and T.told("call handed back"), T.notices())
    c = begin{} C.put(C.me(), 400, 0) tick() T.ok("too far away", X.on() == nil and T.told("goes to another unit"), T.notices())
    c = begin{} warp = warp + 481000 tick() T.ok("too late", X.on() == nil and T.told("timed out"), T.notices())
    begin{} C.W().mission = true U.tick(vh.ticks()) T.ok("a mission", X.on() == nil) C.W().mission = nil
    begin{} told() T.toggle("Calls with a witness", false) T.ok("switched off in the middle", X.on() == nil and T.task("scene") == nil and C.marks() == 0) T.toggle("Calls with a witness", true)
    begin{} T.emit("player_spawned", {}) T.wait(60) T.ok("a load", X.on() == nil and C.marks() == 0)
    begin{} T.emit("custody", {on = true, place = "station"}) T.wait(60) T.ok("a cell", X.on() == nil)
    c = begin{what = "bag", nature = "gives", wrong = false} local s = told() local was = U.my.standing T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(p) return p == s end) C.dead(s) T.need("S").leave(c.man, "dead", "stay") T.wait(20)
    T.ok("shot before anybody asked them", X.on() == nil and U.my.standing == was - 5 and T.told("nobody had asked them anything"), T.notices())
    c = begin{what = "bag", nature = "gives", wrong = false} told() T.press("Send backup (two officers)") T.till(500, function() return c.mate end)
    T.ok("an officer walks with you", c.mate and T.told("stays with you"), T.notices()) C.put(c.mate.ped, C.at(c.man.ped).x + 4, C.at(c.man.ped).y)
    to(c.man.ped) speak() C.say("you") C.say("calm") C.say("take") T.ok("and is there for the arrest", C.call().backup == true and #T.need("officers") == 1)
    T.need("close")() C.luck(0) T.press("Call me now") T.till(500, function() return X.on() end) T.ok("the radio sends such calls by itself", X.on() ~= nil and C.call() == nil, T.notices())
    c = begin{what = "bag", nature = "gives", wrong = false} told() T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 22}, 90 end)
    X.backup() T.ok("no officer from the bridge above you", c.mate == nil and T.told("nobody is free"), T.notices())
    T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end) X.backup() local GO = "TASK::TASK_GO_TO_ENTITY" local had = T.called(GO)
    if T.ok("on your level they come", c.mate ~= nil, T.notices()) then
      tick() T.ok("they are on the way: left alone", T.called(GO) == had) warp = warp + 6000 tick() T.ok("they stand: told once more", T.called(GO) == had + 1, tostring(T.called(GO)))
      C.put(c.mate.ped, C.at(C.me()).x + 3, C.at(C.me()).y) tick() warp = warp + 6000 tick() T.ok("beside you nobody is told anything", T.called(GO) == had + 1, tostring(T.called(GO)))
    end
    X.over("done")
  end)

  T.case("the end of a call lets everybody go", function()
    town()
    local function behind(c) if c.caller then local p = C.at(c.caller.ped) C.put(C.me(), p.x + 40, p.y) tick() end end      -- 40 m from the witness
    local c = begin{what = "bag", nature = "gives", wrong = false, innocent = false}
    local witness = c.caller told() behind(c)
    local man = c.man
    T.ok("the witness is left behind: they go", c.caller == nil and witness.over == true and X.on() == c and man ~= nil, tostring(c.caller))
    X.over("the test ends it") T.wait(100)
    T.ok("and the one you looked for goes too, though the witness is gone already", man.over == true and T.need("S").room() == 3, "over " .. tostring(man.over) .. ", room " .. T.need("S").room())
    c = begin{what = "bag", nature = "gives", wrong = false, innocent = false} told() T.press("Send backup (two officers)") T.till(500, function() return c.mate end)
    local mate = c.mate man = c.man behind(c)
    X.over("the test ends it") T.wait(100)
    T.ok("and the officer who walked with you", mate ~= nil and mate.over == true and man.over == true, "officer " .. tostring(mate and mate.over) .. ", the other " .. tostring(man.over))
    c = begin{what = "bag", nature = "gives", wrong = false, innocent = false} witness = c.caller
    T.ok("a witness waits, with a key", witness ~= nil and witness.prompt ~= nil)
    T.fakeVh("after", function() end) X.over("the test ends it")      -- the seconds in which they still stand there
    T.ok("the call is over: their key goes at once, they walk off a little later", witness.prompt == nil and not witness.over, tostring(witness.prompt))
    T.need("S").leave(witness, "done", "now")
  end)

  -- What only the game can say. Each stands alone, so that a run can ask for it by itself, and nobody of another mod comes along.
  local function real(name, fn)
    T.case(name, function()
      if T.rehearsal then return end
      X, U = T.need("X"), C.U() or T.need("U")
      local S = T.need("S")
      T.keep(S) S.mayCall = function() return false end S.called()
      if not U.free() then return T.skip(name, "not now") end
      T.later(function() X.over("the test is over") S.clear("the test is over", "now") end)
      fn(S)
    end)
  end
  local function begin2(o) local ok vh.after(0, function() ok = X.begin(o) end) T.till(3000, function() return ok ~= nil end) return X.on() end
  local function pos(e) return vh.native("ENTITY::GET_ENTITY_COORDS", e, true) end
  real("in the game: a witness waits", function()
    local c = begin2{what = "bag", nature = "afraid", wrong = false}
    T.game("a witness stands there", c ~= nil and c.caller ~= nil, T.notices())
    if not c or not c.caller then return end
    T.wait(3000) T.game("in a posture", c.caller and c.caller.posed == true, c.caller and tostring(c.caller.pose))
  end)
  real("in the game: the one who is looked for walks about", function(S)
    local c = begin2{what = "bag", nature = "runs", wrong = false}
    if not c then return T.skip("somebody to look for", T.notices()) end
    c.asked, c.knows = true, X.said(c)
    T.need("settle", "=scene")() T.till(2000, function() return c.man ~= nil end)
    T.game("placed in the district, out of sight", c.man ~= nil, T.notices())
    if not c.man then return end
    local from = pos(c.man.ped) T.wait(8000)
    T.game("and walks", X.on() == c and c.man ~= nil and S.far(pos(c.man.ped), from) > 3, c.man and string.format("%.1f m in 8 s", S.far(pos(c.man.ped), from)))
    T.value("look for them", string.format("%.0f m from the witness, kind %s", S.far(from, c.at), c.nature))
  end)
  real("in the game: an officer walks with you", function(S)
    local c = begin2{what = "bag", nature = "gives", wrong = false}
    if not c then return T.skip("an officer on foot", T.notices()) end
    vh.after(0, X.backup) T.till(2000, function() return c.mate ~= nil end)
    if not c.mate then return T.game("an officer on foot", false, T.notices()) end
    local first = S.far(pos(c.mate.ped), pos(C.me()))
    T.till(20000, function() return not c.mate or S.far(pos(c.mate.ped), pos(C.me())) < 5 end)
    T.game("an officer on foot reaches you", c.mate ~= nil and S.far(pos(c.mate.ped), pos(C.me())) < 5, string.format("from %.0f m", first))
  end)
end
