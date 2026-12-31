-- Test of detective.lua and eyewitness.lua (docs/mod-tests.md): who asks, what a story is held against, and every way out. test.lua runs it
-- with its street of people who exist only here.
return function(T, C)
  local rule = C.rule                              -- in the game such a case is left out: "checked without the game"
  local W, D, E, S, book, day, hour, warp, luck, own      -- own: the vh of the part, with its clock and its store
  local function town(which)
    C.street()
    W, S, book, own = C.W(), T.need("S"), T.need("book"), T.need("_ENV").vh
    D, E = T.need("aft").detective, T.need("aft").eye
    day, hour, warp, luck = 20, 11, 0, 1
    T.keep(S)
    S.day, S.hour = function() return day end, function() return hour end
    S.minute = function() return day * 1440 + hour * 60 end
    S.mayCall = function() return C.may ~= false end
    S.engaged = function() return C.engaged end
    S.room = function() return 3 end
    C.may, C.engaged = nil, nil
    C.ask.IS_PED_USING_ANY_SCENARIO = function() return false end
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return W.inside or 0 end)
    local ticks, talk = vh.ticks, vh.talk
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("talk", function(o) local c = {} for k, v in pairs(o) do c[k] = v end c.ped = nil return talk(c) end)
    T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end) T.fakeVh("find_model", function() return 0x1234, "ped" end) T.fakeVh("world_to_screen", function() return nil end)
    T.fakeVh("spawn_ped", function(_, at) if W.nobody then return nil end W.spawned = C.person("detective", 0) W.spawned.at = {x = at.x, y = at.y, z = at.z} return C.as(W.spawned) end)
    T.fakeVh("release", function(e) if type(e) == "table" and e.who then W.gone = true return true end end) T.fakeVh("delete", function(e) if type(e) == "table" and e.who then e.who.gone, W.gone = true, true return true end end)
    for _, name in ipairs({"=detective", "=eyewitness"}) do      -- the dice of both files
      local env = T.need("_ENV", name)
      local real = math
      env.math = setmetatable({random = function(low, high) return high and (luck == 1 and low or high) or low and (luck == 1 and 1 or low) or luck == 1 and 0.0 or .99 end}, {__index = math})
      T.later(function() env.math = real end)
    end
    D.reset() E.reset()
    local my, later, was, days, theirs = T.need("my", "=detective"), T.need("later", "=eyewitness"), {}, {}, own.store.get("eyewitness.day", 0)
    for k, v in pairs(my) do was[k] = v end
    for i, v in ipairs(later) do days[i] = v end
    local function put(a, b)                      -- yours come back after the case
      for k in pairs(my) do my[k] = nil end
      for i = #later, 1, -1 do later[i] = nil end
      for k, v in pairs(a) do my[k] = v end
      for i, v in ipairs(b) do later[i] = v end
      own.store.set("detective", my) own.store.set("eyewitness", later)
    end
    own.store.set("eyewitness.day", 0)
    put({}, {})
    T.later(function() D.reset() E.reset() put(was, days) own.store.set("eyewitness.day", theirs) end)
    T.toggle(which, true)
    T.set("courtAt", vh.ticks() + 1e8)
    T.mark()
  end
  local function matter(grade, seen, evidence, more)
    local e = {what = "robbing a shop", grade = grade, seen = seen, evidence = evidence, state = "open", day = 19, area = "Ocean Beach"}
    for k, v in pairs(more or {}) do e[k] = v end
    return book.add(e)
  end
  local function second(times) for _ = 1, times or 1 do warp = warp + 1000 D.tick(own.ticks(), false) end T.wait(20) end
  local function text() return T.panel() and T.panel().text or "nobody asks" end
  local function comes(e)                         -- they stand before you and ask
    D.begin(e) T.wait(20)
    if W.spawned then W.spawned.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} end
    second()
    return T.panel() ~= nil
  end
  local function say(id) T.answer(id) T.wait(20) end

  rule("a detective comes the next day", function()
    town("A detective asks about open matters")
    local e = matter(2, "witness", 66)
    e.day = 20 second(60) T.ok("not on the same day", not D.on()) e.day = 19
    W.car = {name = "your car", model = "a car"} second(60) T.ok("not at the wheel", not D.on()) W.car = nil
    W.inside = 5 second(60) T.ok("not indoors", not D.on()) W.inside = nil
    hour = 22 second(60) T.ok("not at night", not D.on()) hour = 11
    C.may = false second(60) T.ok("not when somebody else was just there", not D.on()) C.may = nil
    W.inside = 5 second() W.inside = nil second(30) T.ok("not at once", not D.on()) second(31) T.ok("then they come, on foot", D.on() and T.told("a detective comes up to you") and C.did("TASK_GO_TO_ENTITY", "detective") == 1, T.notices())
    W.spawned.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} second()
    T.ok("what it is about, and how sure they are", text():find("It is about robbing a shop, Ocean Beach, yesterday. The witness thinks that it was you", 1, true), text())
    T.mark() say("silent") T.ok("nothing said: the matter goes on", not D.on() and book.find(e.id) and e.state == "open" and e.asked and T.sent("record_set") == 1 and W.gone, T.notices())
    second(70) T.ok("never twice", not D.on())
    local other = matter(3, "officer", 70) second(70) T.ok("and nobody else on the same day", not D.on() and D.matter() == other)
    T.press("Test: a detective comes now") T.wait(20) T.ok("the row for a test does it", D.on())
  end)

  rule("what you say to the detective", function()
    town("A detective asks about open matters")
    local e = matter(2, "witness", 50) T.ok("a witness who is not certain", comes(e) and text():find("The witness is not certain at all", 1, true), text())
    say("silent") local n, r = T.sent("record_set") T.ok("too little to go on: gone from the record", book.find(e.id) == nil and r.state == "closed" and T.told("too little to go on"), T.notices())
    e = matter(2, "officer", 80) T.mark() comes(e) say("admit") n, r = T.sent("record_set") T.ok("admitted: that counts", e.confessed and r.confessed == true and r.found == 20 and r.state == nil and e.state == "open" and T.told("That counts for you later"), T.notices())
    e = matter(2, "witness", 70) T.mark() comes(e) T.purse(1000) say("lawyer") T.ok("a lawyer: paid, and less evidence", T.purse() == 1000 - S.cost(300) and book.find(e.id) == nil, T.purse())
    e = matter(2, "witness", 90) comes(e) say(nil) T.ok("no answer is the same as silence", book.find(e.id) == e and e.evidence == 74 and not D.on(), e.evidence)
    e = matter(2, "officer", 90) comes(e) say("story") say("none") T.ok("a story that is never told, too", e.evidence == 74)
    e = matter(2, "officer", 90) comes(e) W.at = {x = W.at.x + 20, y = W.at.y, z = W.at.z} second() T.ok("walking away, too", e.evidence == 74 and not D.on() and T.panel() == nil)
  end)

  rule("a lawyer who is not paid does not come, and you are told", function()
    town("A detective asks about open matters")
    local e = matter(2, "witness", 90) comes(e) T.purse(1000) T.fakeVh("cash_take", function() return false, "not now" end) T.mark() say("lawyer")
    T.ok("it is said, nothing is taken, and it counts as silence", T.told("the lawyer was not paid") and T.purse() == 1000 and e.evidence == 74 and not D.on(), T.notices() .. ", evidence " .. tostring(e.evidence))
  end)

  rule("a story is held against the record", function()
    town("A detective asks about open matters")
    local e = matter(3, "officer", 80, {state = "court"})
    matter(1, "officer", 70, {what = "speeding", area = "Hamlet", state = "paid"})
    comes(e) say("story") T.ok("the place you were written down at", text():find("Where were you yesterday", 1, true) and T.panel().options[1].text == "In Hamlet, all day", text())
    say("place") T.ok("holds", text():find("did write you down in Hamlet", 1, true), text()) T.mark() say("ok") T.ok("and the hearing is off", book.find(e.id) == nil and T.sent("record_set") == 1 and T.told("The matter is closed"), T.notices())
    local ok, why = D.check(matter(2, "witness", 50), 40, "day") T.ok("the day: they know you were out", ok == false and why:find("not at home", 1, true), why)
    ok = D.check(matter(2, "officer", 70), 40, "other") T.ok("somebody else: not when an officer saw it", ok == false)
    ok = D.check(matter(2, "camera", 60), 40, "other") T.ok("nor with a picture", ok == false)
    local w = matter(2, "witness", 50, {day = 18}) T.ok("a witness who is not sure: it holds, and at home does, too", D.check(w, 60, "other") == true and D.check(w, 50, "day") == true and D.check(w, 70, "other") == false)
    T.need("mine", "=detective")().stories = 2 T.ok("after two stories your word counts for less", D.check(w, 50, "day") == false) T.need("mine", "=detective")().stories = 0
    e = matter(3, "officer", 95) T.mark() comes(e) say("story") say("other") say("ok") T.ok("severe, and the story fell apart: a warrant", book.book.warrant == true and book.find(e.id) == e and T.told("There is a warrant for you now"), T.notices())
    book.set{warrant = false} T.set("courtAt", -99999) e = matter(3, "officer", 95) comes(e) say("story") say("other") say("ok") T.ok("no court: no warrant that nobody could take back", not book.book.warrant and book.find(e.id) == e)
    e = matter(2, "officer", 70) T.ok("no court: the penalty order waits for the detective", D.holds(e) and #book.order(function(sum) return sum end, D.holds) >= 0 and e.due == 0)
    e.asked, e.confessed = true, true book.order(function(sum) return sum end, D.holds) T.ok("then it comes, and an honest word makes it cheaper", e.due == 420, e.due)
  end)

  rule("a detective who cannot ask", function()
    town("A detective asks about open matters")
    local e = matter(2, "officer", 70)
    local function on_the_way() W.gone = nil return D.begin(e) and (T.wait(20) or true) and D.on() end
    on_the_way() W.car = {name = "your car", model = "a car"} second() T.ok("you get into a car: another day", not D.on() and W.gone and not e.asked) W.car = nil
    on_the_way() W.stars = 1 second() T.ok("stars", not D.on() and W.gone) W.stars = 0
    on_the_way() C.engaged = "work" second() T.ok("your shift", not D.on() and W.gone) C.engaged = nil
    on_the_way() W.mission = true second() T.ok("a mission", not D.on() and W.gone) W.mission = false
    on_the_way() warp = warp + 61000 second() T.ok("they never reach you", not D.on() and W.gone)
    W.nobody = true D.begin(e) T.wait(20) T.ok("no person", not D.on()) W.nobody = nil
    comes(e) D.reset() T.ok("a load: no question, nobody left", T.panel() == nil and not D.on()) e.asked = nil
    on_the_way() T.toggle("A detective asks about open matters", false) second() T.ok("switched off", not D.on() and W.gone and not D.holds(e))
  end)

  rule("what you saw", function()
    town("Officers ask what you saw")
    local cop, thief = C.officer(4), C.person("thief", 5) W.did = {}
    local function look() warp = warp + 1000 E.tick(own.ticks(), false) T.wait(20) end
    local function again() own.store.set("eyewitness.day", 0) W.did = {} return E.offer("a fight", C.as(cop), {x = thief.at.x, y = thief.at.y, z = thief.at.z}) end
    C.may = false T.ok("not when somebody else was just there", not again()) C.may = nil
    T.ok("asked", again() and E.on() and T.told("wants to know what you saw")) T.ok("once a day", E.offer("a fight", C.as(cop), W.at) == false)
    look() T.ok("the card says what you saw", text():find("The one they hold hit first", 1, true), text())
    local f = T.need("beat").officer(C.as(cop)) f.bad = 2 T.mark() say("truth") local n, r = T.sent("deed")
    T.ok("the truth: this officer remembers it", f.bad == 1 and n == 1 and r.what == "witness" and r.points == 1 and T.told("That is what we needed"), T.notices())
    look() T.ok("no word on the same day", not T.told("Your word counted")) day = 21 look() T.ok("a day later you hear what came of it", T.told("Your word counted. They were found guilty"), T.notices())
    again() look() T.mark() say("away") T.ok("you looked away: nothing", not E.on() and T.sent("deed") == 0 and T.sent("offence") == 0)
    luck = 2 T.ok("not each time", not again()) luck = 1
    again() look() say("lie") T.ok("a lie: nothing yet", #book.list == 0) day = 22 T.mark() look() T.wait(40) T.ok("found out: a small matter with a fine", #book.list == 1 and book.list[1].what == "a false statement" and book.list[1].grade == 1 and T.told("was not true") and T.told("a fine of"), T.notices())
    again() look() say("lie") day, luck = 23, 2 T.mark() look() T.ok("or not", #book.list == 1 and T.told("nobody knows why"), T.notices()) luck = 1
    again() W.at = {x = W.at.x + 30, y = W.at.y, z = W.at.z} look() T.ok("far away: no question yet", E.on() and T.panel() == nil) warp = warp + 41000 look() T.ok("you do not come: nothing", not E.on())
    W.at = {x = W.at.x - 30, y = W.at.y, z = W.at.z} again() look() W.at = {x = W.at.x + 25, y = W.at.y, z = W.at.z} look() T.ok("you walk off in the middle", not E.on() and T.panel() == nil) W.at = {x = W.at.x - 25, y = W.at.y, z = W.at.z}
    again() W.mission = true look() T.ok("a mission", not E.on()) W.mission = false
    again() look() E.reset() T.ok("a load", not E.on() and T.panel() == nil)
    local function pointed() again() T.get("at", "=eyewitness").accused = true W.did = {} look() end
    T.toggle("They ask you to wait", false) pointed() T.ok("they point at you: your side, nothing, or somebody else", text():find("says it was you", 1, true) and #T.panel().options == 3, text()) T.mark() say("truth") T.ok("the truth: you can go", T.told("You can go") and #book.list == 1, T.notices())
    day = day + 1 T.mark() look() T.ok("a day later", T.told("Nobody says any more that it was you"), T.notices())
    pointed() T.mark() say("away") T.ok("saying nothing is your right, and nothing follows", T.told("That is your right") and T.sent("offence") == 0 and #T.need("later", "=eyewitness") == 0, T.notices())
    pointed() say("lie") day = day + 1 T.mark() look() T.wait(40) T.ok("pointing at somebody else is a lie like every other one", T.told("was not true"), T.notices())
    own.store.set("eyewitness.day", 0) T.set("cops", {C.as(cop)}) local crash = {id = "x1", kind = "crash", police = "here", at = {x = W.at.x + 6, y = W.at.y, z = W.at.z}}
    T.emit("incident_state", {id = "x0", kind = "crash", police = "here", mine = true, at = crash.at}) T.wait(20) T.ok("your own crash is not asked about here", not E.on())
    T.emit("incident_state", crash) T.wait(20) T.ok("a crash the police came to", E.on() and T.get("at", "=eyewitness").what == "crash") E.reset() own.store.set("eyewitness.day", 0)
    T.toggle("Officers ask what you saw", false) T.ok("switched off", not again())
  end)

  rule("an arrest near you brings the question", function()
    town("Officers ask what you saw")
    local cop, brawler = C.officer(3), C.person("brawler", 4)
    brawler.melee = true W.did = {}
    C.tick(2) T.ok("an officer deals with the fight", T.get("case") ~= nil, C.all())
    cop.at = {x = brawler.at.x + 1, y = brawler.at.y, z = brawler.at.z} C.tick(3)
    T.ok("cuffed, and you are asked", C.did("CUFF_PED") == 1 and E.on() and T.get("at", "=eyewitness").what == "a fight", C.all())
  end)

  T.case("stay here until they have compared it", function()
    if not T.rehearsal then return T.skip("stay here", "a made-up officer, checked without the game") end
    town("Officers ask what you saw") T.toggle("They ask you to wait", true)
    local cop = C.officer(4) local function waits() return T.get("stay", "=eyewitness") end
    local function held(what)
      own.store.set("eyewitness.day", 0) E.offer("a fight", C.as(cop), W.at) T.get("at", "=eyewitness").accused = true warp = warp + 1000 E.tick(own.ticks(), false) T.wait(20) T.mark() T.answer(what) T.wait(20) return waits()
    end
    local home = {x = W.at.x, y = W.at.y, z = W.at.z}
    local function look(ms) warp = warp + (ms or 500) E.waits(own.ticks(), false) T.wait(20) end
    held("truth") T.ok("told the truth: wait a moment", waits() and T.told("Stay here for a moment") and not T.told("You can go"), T.notices()) look(16000) T.ok("compared: you can go, and nothing is written down", not waits() and T.told("You can go") and T.sent("offence") == 0, T.notices())
    held("away") W.at = {x = home.x + 20, y = home.y, z = home.z} look() T.ok("you walk off: once more, first", waits() and T.told("Come back, please")) W.at = home look() T.ok("back again: forgotten", waits() and waits().told == nil)
    W.at = {x = home.x + 20, y = home.y, z = home.z} look() look(6500) T.wait(40) T.ok("and on: a small matter", not waits() and #book.list == 1 and book.list[1].what == "walking away from an officer" and book.list[1].grade == 1, T.notices()) W.at = home
    held("truth") E.waits(own.ticks(), true) T.ok("a mission or stars: off", not waits()) held("truth") E.reset() T.ok("a load: off", not waits()) held("lie") T.ok("who points at somebody else may go at once", not waits())
    held("truth") cop.gone = true look() T.ok("the officer is gone: off", not waits())
  end)

  T.case("asked in cuffs", function()
    if not T.rehearsal then return T.skip("asked in cuffs", "a made-up arrest, checked without the game") end
    town("They ask you in cuffs")
    local aft = T.need("aft") local A, now, dice = aft.asked, 0, 50
    local env = T.need("_ENV", "=incuffs") local real = env.math
    env.math = setmetatable({random = function() return dice end}, {__index = real}) T.later(function() env.math = real T.set("scene", nil) A.over("the test") end)
    local function arrest(how) A.over("the next") aft.how = how or "given" local s = {sum = 1000, state = "coming", till = vh.ticks() + 1e8, level = 1} T.set("scene", s) T.mark() A.tick(now) return s end
    local function second(ms) now = now + (ms or 1000) A.tick(now) T.wait(20) end
    local function cuffed(s) s.state = "cuffed" second() second(4000) return T.panel() end
    local s = arrest() second(9000) T.ok("nobody asks before the cuffs", T.panel() == nil)
    local p = cuffed(s) T.ok("then four answers", p and #p.options == 4, p and p.text) T.answer("talk") T.wait(20) T.ok("said how it was: a fifth less", s.sum == 800 and T.told("$800 instead of $1000"), T.notices()) s.state = "riding" second() second(20000) T.ok("and no second question", T.panel() == nil)
    s = arrest() cuffed(s) T.answer("silent") T.wait(20) T.ok("silence costs nothing", s.sum == 1000 and T.told("That is your right")) s.state = "riding" second() second(16000) T.ok("asked once more in the car", T.panel() ~= nil and T.panel().text:find("Last chance", 1, true) ~= nil) T.answer(nil, "time") T.wait(20) second(60000) T.ok("and then never again", T.panel() == nil and s.sum == 1000)
    s = arrest() cuffed(s) T.answer("lawyer") T.wait(20) s.state = "riding" second() second(16000) T.ok("a lawyer: a tenth less, and quiet", T.panel() == nil and s.sum == 900, s.sum)
    dice = 30 s = arrest() cuffed(s) T.answer("story") T.wait(20) T.ok("a story that holds", s.sum == 750, s.sum) s = arrest("held") cuffed(s) T.answer("story") T.wait(20) T.ok("held down before: not believed", s.sum == 1250 and T.told("does not fit"), s.sum)
    s = arrest() cuffed(s) T.set("scene", nil) second() T.ok("the arrest is over: so is the question", T.panel() == nil)
    s = arrest() T.set("scene", s) cuffed(s) T.answer("talk") s = arrest() s.sum = 0 cuffed(s) T.answer("talk") T.wait(20) T.ok("without a fine there is only a word", s.sum == 0 and not T.told("instead of"), T.notices())
    T.toggle("They ask you in cuffs", false) s = arrest() cuffed(s) T.ok("switched off", T.panel() == nil)
  end)

  T.case("an officer tells you what to do", function()
    if not T.rehearsal then return T.skip("an officer tells you what to do", "made-up stars, checked without the game") end
    town("An officer tells you what to do")
    local G, pursuit, stars, armed, cop, held, resisted = T.need("aft").gunpoint, 100, 1, false, nil, false, 0
    local H = T.need("H", "=gunpoint") local set = H.cfg T.later(function() H.cfg = set end) T.keep(H) H.since = function() return pursuit end H.wanted = function() return stars end H.armed = function() return armed end H.officer = function() return cop and C.as(cop) end H.busy = function() return W.mission end
    local resist = H.resisted H.resisted = function() resisted = resisted + 1 return resist() end
    T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return held end)
    local function look(ms) warp = warp + (ms or 500) G.tick(own.ticks()) T.wait(20) end
    local home = {x = W.at.x, y = W.at.y, z = W.at.z}
    local car = {name = "my car", at = home}
    local function begins(what) G.over("the next one") pursuit, stars, held, armed = pursuit + 1, 1, false, what == "gun" W.car, W.speed, W.walk, W.shoots, W.mission, W.at = what == "car" and car or nil, 0.0, 0.0, nil, false, {x = home.x, y = home.y, z = home.z} cop = cop or C.officer(8) cop.shoots = nil T.mark() warp = warp + 10000 look() look(1600) return G.on() end
    local function line() return T.get("at", "=gunpoint") end
    T.later(function() G.over("the test is over") W.car = nil end)
    T.ok("in a car, and an officer beside it: out", begins("car") and line().step == "car" and T.told("Do what I say"), T.notices()) W.car = nil armed = true look() T.ok("then the gun", G.on() and line().step == "gun") armed = false look() T.ok("then standing still", line().step == "still")
    look(20000) look(20000) T.ok("and you do: nobody warns you", G.on() and line().warned == nil and resisted == 0) T.emit("gave_up", {from = "police-supremacy", level = 1}) T.wait(20) T.ok("given up: main.lua goes on from here", not G.on() and resisted == 0)
    begins("car") W.speed = 8.0 look() T.ok("you drive off: a warning first", G.on() and line().warned and T.told("last warning") and resisted == 0, T.notices()) W.speed = 0.0 look(3000) T.ok("you stop again: nothing", G.on() and resisted == 0) W.car = nil look() T.ok("out after all: forgotten", line().step == "still" and line().warned == nil)
    begins("car") W.speed = 8.0 look() look(1000) T.ok("a moment to hear it", resisted == 0) look(2000) T.ok("and on: you resisted, once in the book", not G.on() and resisted == 1 and T.told("resisting") and #book.list == 1 and book.list[1].what == "resisting an arrest" and book.list[1].grade == 2, T.notices()) W.speed = 0.0 look() look(1600) T.ok("not again in this pursuit", not G.on())
    begins("gun") look(15000) T.ok("nothing done in time: a warning", G.on() and line().warned) look(8000) T.ok("and then it counts", not G.on() and resisted == 2)
    T.ok("on foot with empty hands: standing still is enough", not begins("still"))
    begins("car") W.shoots = true look() T.ok("shots: off, and nothing is held against you", not G.on() and resisted == 2) begins("car") cop.shoots = true look() T.ok("shots of theirs: off", not G.on()) cop.shoots = nil
    begins("car") held = true look() T.ok("the game arrests you itself: that goes first", not G.on()) begins("car") stars = 3 look() T.ok("three stars: no talking any more", not G.on()) begins("car") stars = 0 look() T.ok("no stars any more", not G.on())
    begins("car") W.mission = true look() T.ok("a mission", not G.on()) W.mission = false begins("car") T.emit("player_spawned", {}) T.wait(20) T.ok("a load", not G.on()) begins("car") cop = nil look() look(6000) T.ok("the officer is gone", not G.on() and resisted == 2)
    T.toggle("An officer tells you what to do", false) T.ok("switched off", not begins("car"))
  end)

  T.case("on your knees at gunpoint", function()
    if not T.rehearsal then return T.skip("on your knees at gunpoint", "made-up stars, checked without the game: 'for real: on your knees'") end
    town("On your knees")
    local G, stars, scene, down, takes = T.need("aft").gunpoint, 1, nil, false, true
    local H = T.need("H", "=gunpoint") local set = H.cfg T.later(function() H.cfg = set end) T.keep(H) H.since = function() return 77001 end H.wanted = function() return stars end H.armed = function() return false end H.busy = function() return scene ~= nil end H.scene = function() return scene end
    local cop = C.officer(8) H.officer = function() return C.as(cop) end
    local WAYS = T.need("WAYS", "=kneel") T.keep(WAYS) T.keep(T.need("failed", "=kneel")) WAYS[1].wait = 500
    T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", false)
    local up = 0
    local function hands() return (C.did("TASK_HANDS_UP")) end
    T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function() down = takes end)
    T.fake("TASK::CLEAR_PED_TASKS", function() up = up + 1 down = false end) T.fake("PED::IS_PED_RAGDOLL", false)
    T.fake("PED::GET_PED_BONE_COORDS", function(_, b) return {x = 0, y = 0, z = b == vh.joaat("skel_head") and (down and 0.9 or 1.6) or 0.1} end)
    W.car, W.speed, W.walk, W.key, W.shoots, W.mission = nil, 0.0, 0.0, nil, nil, false
    T.set("shotAt", -1e9, "=gunpoint")            -- shots of the case before this one
    T.later(function() G.over("the test is over") W.key = nil end)
    local function begins() G.over("the next one") scene, W.key = nil, nil T.set("at", {since = vh.ticks(), step = "still", stepAt = vh.ticks(), from = {x = W.at.x, y = W.at.y, z = W.at.z}}, "=gunpoint") T.mark() G.tick(vh.ticks()) end
    local function stand(ms) for _ = 1, ms // 100 do G.tick(vh.ticks()) T.wait(100) end end
    begins() stand(400) T.ok("standing still for a moment: nothing yet", not down) stand(1200) T.ok("then on your knees", G.kneels() and T.told("on your knees"), T.notices())
    up = 0 W.key = -1.0 T.wait(300) T.ok("one step and you are up at once", not down and not G.kneels() and up == 1, up) stand(1500) T.ok("and not down again while you walk", not down) W.key = nil stand(1700) T.ok("still once more: down once more", G.kneels())
    up = 0 scene = "asked" G.gaveUp() T.wait(700) T.ok("given up: you stay down until they have you", down and up == 0 and not G.on()) T.emit("own_arrest_state", {state = "coming"}) T.wait(200) T.ok("City services goes on with it", down and up == 0)
    down = false begins() stand(1700) scene = "asked" G.gaveUp() scene = nil T.emit("own_arrest_state", {state = "refused", text = "no road"}) T.wait(300) T.ok("no scene: up again", not down)
    begins() stand(1700) scene = nil G.gaveUp() T.wait(900) T.ok("nobody fetches you: up again", not down)
    begins() stand(1700) stars = 0 G.tick(vh.ticks()) T.wait(200) T.ok("no stars any more: up again", not down) stars = 1
    begins() stand(1700) W.mission = true T.fakeVh("mission", function() return true end) T.wait(300) T.ok("a mission: up again", not down) W.mission = false T.fakeVh("mission", function() return false end)
    takes = false begins() stand(3500) T.ok("the game does not play along: hands up, standing", hands() > 0 and not G.kneels() and not down, hands()) G.over("the next one")
    takes = true T.toggle("On your knees when you give up", false) local before = hands() begins() stand(1800) T.ok("switched off", not down and hands() == before, tostring(down) .. ", " .. hands() - before .. ", " .. T.notices())
  end)

  T.case("in the game: a detective comes up to you", function()
    if T.rehearsal then return end
    local s, aft = T.need("S"), T.need("aft")
    aft.turn()                                      -- the made-up street is gone, you are yourself again: now, not while they are on the way (243 on 2026-12-26)
    T.keep(s) s.mayCall = function() return false end s.called()
    if not s.free() or s.car(s.me()) then return T.skip("a detective", "on foot and without stars") end
    T.toggle("A detective asks about open matters", true)
    T.later(function() aft.detective.reset() end)
    local e = {what = "a trial matter", grade = 2, seen = "witness", evidence = 50, state = "open", due = 0, day = s.day() - 1, area = "the city", id = "trial"}
    aft.detective.begin(e)
    local v = T.get("at", "=detective")
    T.till(6000, function() return v.q ~= nil or not aft.detective.on() end)
    if not v.q then return T.game("somebody comes", false, "no place or no person") end
    local first = s.far(s.pos(v.q.ped), s.pos(s.me()))
    T.till(50000, function() return T.panel() ~= nil or not aft.detective.on() end)
    T.game("they walk up to you and ask", T.panel() ~= nil, string.format("from %.0f m", first))
  end)
end
