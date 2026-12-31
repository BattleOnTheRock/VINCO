-- Test of known.lua (docs/mod-tests.md): who got away, how you meet again, and a chase that is broken off. test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local K, X, U, people, warp
  local function town()
    C.town()
    K, X, U, people, warp = T.need("H").known, T.need("X"), C.U(), {}, 0
    local list, day = {}, K.day
    for i, e in ipairs(K.list) do list[i] = e end
    for i = #K.list, 1, -1 do K.list[i] = nil end
    T.later(function() X.over("the test is over") for i = #K.list, 1, -1 do K.list[i] = nil end for i, e in ipairs(list) do K.list[i] = e end K.day = day end)
    T.toggle("Who got away stays on a list", true) T.toggle("The radio may break off a chase", true) T.toggle("Calls with a witness", false)
    local ticks, after = vh.ticks, vh.after
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 20000 and 1 or ms, fn) end)
    T.fakeVh("nearby_people", function() return people end)
    T.fakeVh("outfit", function() return {} end) T.fakeVh("weapon", function() return nil end)
    T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return C.day end) C.day = 10
    T.fake("CLOCK::GET_CLOCK_HOURS", 12)
    T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(p) return C.hurt == p end) C.hurt = nil
    T.set("onDuty", true) K.day = T.need("S").day()
  end
  local function frame() T.set("nextTick", 0) warp = warp + 1100 T.wait(20) end
  local function tick() warp = warp + 3100 K.tick(vh.ticks()) T.wait(20) end
  local function flee(near) local c = C.radio() if near then local p = C.at(c.suspect) C.put(C.me(), p.x + 15, p.y) frame() end local p = C.at(c.suspect) C.put(C.me(), p.x + 260, p.y) frame() T.wait(20) return c end

  C.outside("who got away stays on a list", function()
    town()
    flee(false) T.ok("never near them: nobody knows who it was", #K.list == 0 and T.told("got away"), T.notices())
    local c = flee(true) local e = K.list[1]
    T.ok("near enough: a name, what for, and where", #K.list == 1 and e.what == c.kind.text and e.state == "open" and T.told("that was " .. e.name) and T.says("Wanted 1"):find("last seen today", 1, true), T.says("Wanted 1"))
    T.press("Way to somebody who got away") T.ok("nobody has seen them yet", T.told("nobody has seen them yet") and T.sent("guide_to") == 0, T.notices())
    tick() T.ok("the same day the radio knows nothing", not e.tip)
    C.day = 11 T.mark() tick() T.ok("the next day they were seen", e.tip and T.told(e.name .. " was seen again"), T.notices())
    T.press("Way to somebody who got away") T.ok("the way there", select(2, T.sent("guide_to")).name == e.name, T.notices())
    C.put(C.me(), e.x + 70, e.y) tick() T.till(500, function() return X.on() and X.on().man end) local v = X.on()
    T.ok("there they are, and nothing marks them", v and v.man and v.name == e.name and v.state == "search" and C.call() == nil and (v.nature == "gives" or v.nature == "afraid"), T.notices())
    local p = C.at(v.man.ped) C.put(C.me(), p.x + 2, p.y) X.tick(vh.ticks()) C.use("Speak to them") C.say("you") C.say("calm")
    T.ok("they are tired of it", T.panel() and T.panel().text:find("tired of looking over my shoulder", 1, true), T.panel() and T.panel().text)
    local was = U.my.standing C.say("take") T.mark() C.arrest() T.wait(40)
    T.ok("no chase, and the file is closed", e.state == "caught" and U.my.standing == was + 2 and T.told("closes the file on " .. e.name) and T.says("Wanted 1"):find("caught", 1, true), T.notices())
  end)

  C.outside("casework: what people keep of your work", function()
    town()
    local c = C.radio() local p = C.at(c.suspect) C.put(C.me(), p.x + 2, p.y) T.set("officers", {}) T.mark()
    T.need("close")("Police duty: over", true) local _, v = T.sent("duty_memory")
    T.ok("an arrest: they will remember it", v and v.how == "arrest" and type(v.key) == "string" and v.fair == true and v.kin == false, v and v.how)
    c = C.radio() T.mark() T.need("close")() T.ok("a call without an arrest: nobody", T.sent("duty_memory") == 0)
    T.mark() T.emit("duty_hint", {name = "x"}) T.wait(40) T.ok("a hint, but nobody is on the list", T.told("the hint: nothing new"), T.notices())
    local e = K.add{name = "N. Aldana", what = "theft", at = {x = 400, y = 0, z = 5}} T.mark() T.emit("duty_hint", {name = "x"}) T.wait(40)
    T.ok("a hint: where one of them is", e.tip and T.told("the hint: N. Aldana was seen near"), T.notices())
  end)

  C.outside("somebody you know, and a full list", function()
    town()
    local e = K.add{what = "a car thief on foot", look = "a_m_y_aa_hiphop_casual_mixed_mid_00", nature = "runs", how = "hurt", at = {x = 10, y = 10, z = 5}}
    T.ok("a passer-by knows them, once", K.hear(e.area) == e.name and e.tip and K.hear(e.area) == nil)
    local b = K.again(100) T.ok("they turn up in a call", b and b.no == e.no and b.how == "hurt" and b.line:find(e.name, 1, true), b and b.line)
    X.begin{before = b, what = "bag", wrong = false} local c = X.on()
    C.use("Ask what they saw") C.say("before") T.ok("the witness knows the name", c.name == e.name and T.panel().text == b.line, T.panel().text) X.over("enough")
    for i = 1, 12 do K.add{what = "a car thief on foot", at = {x = i, y = 0, z = 0}} end
    T.ok("ten at most, and no name twice", #K.list == 10 and (function() local seen = {} for _, x in ipairs(K.list) do if seen[x.name] then return false end seen[x.name] = true end return true end)(), #K.list)
    T.toggle("Who got away stays on a list", false) T.ok("switched off: nobody turns up", K.again(100) == nil and K.hear(e.area) == nil and K.lost({kind = {scene = 1}}, "away") == nil)
  end)

  T.case("what the radio heard today is said once, also after a load", function()
    town()
    local today = T.need("S").day()
    K.add{name = "N. Aldana", what = "theft", at = {x = 400, y = 0, z = 5}} K.list[1].day = today - 1
    K.day = today - 1 T.fake("CLOCK::GET_CLOCK_HOURS", 12) T.mark() K.tick(vh.ticks())
    T.ok("they were seen again", T.told("was seen again") and K.day == today, T.notices())
    K.list[1].tip = nil K.save()
    K.day = nil                                  -- as when the mod starts: nothing in its head, and the list is read as a load reads it
    T.emit("player_spawned", {}) T.wait(60) T.mark() K.tick(vh.ticks())
    T.ok("read again, the day is still known: not once more", K.day == today and not T.told("was seen again"), tostring(K.day) .. " " .. T.notices())
    for i = #K.list, 1, -1 do K.list[i] = nil end K.save()
  end)

  T.case("breaking off a chase that hurts others", function()
    town()
    local function one(x) local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = 30, z = 5}, 0) C.put(e, x, 30) return e end
    local bystander, second = one(5), one(9) people = {bystander}
    local function chase() C.hurt = nil if C.call() then T.need("close")() end local c = C.radio() local p = C.at(c.suspect) C.put(C.me(), p.x + 15, p.y) c.near = true return c end
    local c = chase() frame() T.ok("nobody is hurt: no word", T.panel() == nil)
    C.hurt = bystander frame() T.ok("somebody is: the radio asks", T.panel() and T.panel().text:find("Break it off?", 1, true), T.notices())
    local was = U.my.standing T.mark() C.say("yes")
    T.ok("broken off: right, and a warrant is out", C.call() == nil and U.my.standing == was + 4 and #K.list == 1 and K.list[1].state == "warrant" and T.told("A warrant is out for " .. K.list[1].name) and T.says("Case 1"):find("broken off", 1, true), T.notices())
    c = chase() C.hurt = bystander frame() was = U.my.standing C.say("no") T.ok("you stay on them", C.call() == c and U.my.standing == was)
    frame() T.ok("the same one is not counted twice", U.my.standing == was)
    people = {second} C.hurt = second T.mark() frame() T.ok("the next one costs", U.my.standing == was - 5 and T.told("you had been asked"), T.notices())
    c = chase() people = {bystander} C.hurt = bystander frame() C.say(nil) people = {second} C.hurt = second was = U.my.standing frame() T.ok("no answer: nothing is held against you", C.call() == c and U.my.standing == was)
    c = chase() C.hurt = bystander people = {bystander} frame() T.need("close")() T.ok("the call ends: so does the question", T.panel() == nil)
    T.toggle("The radio may break off a chase", false) c = chase() C.hurt = bystander frame() T.ok("switched off: no question", T.panel() == nil and C.call() == c)
  end)
end
