-- Test of truth.lua and stories.lua (docs/mod-tests.md): a call with two sides.
return function(T, C)
  C.outside("casework: every truth of every story", function()
    local Y = T.need("Y", "=truth")
    local bad, count = {}, 0
    for _, s in ipairs(Y.LIST) do
      local acts = T.need("LAW", "=duty").get(s.act)
      if not acts or #s.truths < 2 then bad[#bad + 1] = s.id end
      for i, t in ipairs(s.truths) do
        count = count + 1
        local name, traces, of = s.id .. " " .. i, Y.traces(t)
        if of < 1 or #t.place < 10 or #t.radio < 10 or #t.truth < 10 then bad[#bad + 1] = name .. " is thin" end
        if traces.look_caller and of < 2 then bad[#bad + 1] = name .. " is settled by the first one" end
        local all = {place = true, radio = true, look_caller = true, look_other = true}
        for _, r in ipairs(Y.ROLES) do
          if #t[r].says < 10 or #t[r].look < 10 then bad[#bad + 1] = name .. " " .. r end
          local a = Y.confront(t, r, all, false)
          if (t.who == r or t[r].hides == true) ~= (a == "yes") or a == "yes" and not t[r].yes then bad[#bad + 1] = name .. " " .. r .. ": " .. a end
          if Y.confront(t, r, {look_caller = true}, false) == "yes" then bad[#bad + 1] = name .. ": one look is enough" end
        end
        local right = Y.sum(t, t.right, all) if right.good ~= true or right.found ~= right.of then bad[#bad + 1] = name .. ": the right end is not right" end
      end
    end
    T.ok("five stories, each with several truths, and all of them can be solved", #Y.LIST == 5 and count >= 11 and #bad == 0, table.concat(bad, "; "))
    local one = Y.get("till").truths[1]
    T.ok("one trace is enough for a timid one only", Y.confront(one, "other", {place = true}, true) == "yes" and Y.confront(one, "other", {place = true}, false) == "no" and Y.confront(one, "caller", {place = true}, true) == "empty")
    T.ok("innocent and off all the same is no mistake of yours", Y.rate("go", "away") == "open" and Y.rate("go", "arrest") == "wrong" and Y.rate("arrest", "go") == "wrong" and Y.rate("ticket", "arrest") == "part")
    T.ok("a trace that is out of reach does not count", Y.sum(one, one.right, {place = true}, {radio = true}).of == 2)
    T.ok("not the last ones again", Y.pick({"till", "dent", "bike", "fall"}, function() return 1 end).id == "door")
  end)

  C.outside("casework: a call with two sides", function()
    C.town() local Q, X, U, S = T.need("H").truth, T.need("X"), C.U(), T.need("S")
    T.toggle("Calls with two sides", true) T.later(function() X.over("the test is over") end)
    local ticks, after, warp = vh.ticks, vh.after, 0
    T.fakeVh("ticks", function() return ticks() + warp end) T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 20000 and 1 or ms, fn) end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function() return 0 end)
    local function begin(o) X.over("again") if C.call() then T.need("close")() end T.need("arrest").stop() S.clear("again", "now") warp = warp + 1000 T.wait(20) C.put(C.me(), 0, 0) T.mark() Q.begin(o) return Q.on() end
    local function text() return T.panel() and T.panel().text or "no panel" end
    local function open(id) for _, o in ipairs(T.panel() and T.panel().options or {}) do if o.id == id then return not o.why or o.why == "" end end return false end
    local function key(c, r) C.key(c.people[r].prompt) end
    local function tick() X.tick(vh.ticks()) end
    local function to(c) C.put(C.me(), c.place.x, c.place.y) tick() end
    local function talk(c, r) T.get("talk", "=truth")(r) T.wait(20) end
    local function hear(c, r) talk(c, r) C.say("says") end
    local c = begin{story = "till", truth = 1, timid = {caller = false, other = false}}
    T.ok("two people, one marker, nobody hunted", c and c.people.caller and c.people.other and C.marks() == 1 and C.call() == nil and X.on() == c and not U.free() and T.told("Hear both of them"), T.notices())
    talk(c, "other") T.ok("first their side", not open("hold") and open("says")) C.say("says")
    T.ok("what they say", text() == c.truth.other.says, text()) C.say("says") T.ok("the same words each time", text() == c.truth.other.says) T.ok("nothing speaks against them yet", not open("hold")) C.say("look")
    T.ok("a closer look", text():find("One pocket", 1, true) and c.found.look_other and open("hold"), text()) C.say("hold")
    T.ok("one trace: they stick to it", not c.yes.other and text():find("not going to tell it differently", 1, true) and not open("hold"), text()) C.say(nil)
    to(c) T.ok("the key at the place", c.key ~= nil) C.use("Look at the place") C.say("look") T.till(500, function() return T.panel() ~= nil end)
    T.ok("what lies there", c.found.place and text():find("The cash box is open", 1, true) and not c.kneels, text()) C.say("radio") T.ok("and what the radio knows", text() == c.truth.radio) C.say("no")
    talk(c, "other") T.ok("something new: once more", open("hold")) C.say("hold") T.ok("enough: they admit it", c.yes.other == true and text() == c.truth.other.yes, text())
    C.say("decide") local who = c.people.other.ped C.say("arrest")
    T.ok("hands up, and the case is still open", C.call() and C.call().suspect == who and C.call().state == "hands up" and Q.on() == c and C.call().kind.confessed == true, T.notices())
    C.arrest() T.ok("in handcuffs: the other one is still there", c.done.other == "arrest" and Q.on() == c and Q.text() ~= nil, tostring(c.done.other))
    local had, was = C.paid(), U.my.standing talk(c, "caller") C.say("decide") C.say("go") T.mark() warp = warp + 5000 tick()
    T.ok("both decided: right, and all of it found", Q.on() == nil and c.sum.good == true and c.sum.found == 3 and c.sum.of == 3 and U.my.standing > was and C.paid() > had and T.told("you saw through it") and C.marks() == 0, T.notices())
    T.till(600, function() return T.panel() ~= nil end) T.ok("the card says what it was", text() == c.truth.truth, text()) C.say("ok")

    c = begin{story = "till", truth = 1} hear(c, "caller") C.say("decide") was = U.my.standing C.say("ticket") talk(c, "other") C.say("decide") C.say("go") warp = warp + 5000 T.mark() tick()
    T.ok("the wrong one", c.sum.good == false and U.my.standing == was - 5 and T.told("that was not how it was"), T.notices())
    c = begin{story = "bike", truth = 3, bolts = true, timid = {}} hear(c, "other") C.say("look") C.say("hold") T.ok("nervous for another reason: they run", C.call() and C.call().state == "running" and Q.on() == c, T.notices())
    warp = warp + 200000 tick() T.ok("while they run nobody is reminded of anything", not c.reminded and Q.on() == c)
    T.get("away")("they got away") T.ok("got away: not your mistake", c.done.other == "away") talk(c, "caller") C.say("decide") C.say("go") warp = warp + 5000 tick() T.ok("the card says so", c.sum.good ~= false and c.sum.marks.other == "part", tostring(c.sum.marks.other))
    c = begin{story = "fall", truth = 1} S.leave(c.people.other, "dead", "stay") T.wait(20) T.ok("somebody is gone: their traces do not count", c.done.other == "dead" and c.lost.look_other == true) Q.finish("a test") T.ok("out of reach", c.sum.of == 1)
    c = begin{story = "fall", truth = 2} C.put(C.me(), c.place.x + 20, c.place.y) tick() C.put(C.me(), c.place.x + 400, c.place.y) tick() warp = warp + 16000 T.mark() tick() T.ok("driven off for good: closed", Q.on() == nil and T.told("goes to another unit"), T.notices())
    c = begin{story = "fall", truth = 2} warp = warp + 181000 T.mark() tick() T.ok("nothing done: one reminder", c.reminded and Q.on() == c and T.told("still open"), T.notices()) warp = warp + 61000 tick() T.ok("and then it is closed", Q.on() == nil)
    c = begin{story = "dent", truth = 1} C.put(c.people.other.ped, c.place.x + 30, c.place.y) C.put(C.me(), c.place.x + 5, c.place.y) T.mark() tick() T.ok("frightened off a few steps: they come back", T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS") == 1)
    local person = S.person S.person = function(o) if o.name == "The neighbour" then return nil, "full" end return person(o) end T.later(function() S.person = person end)
    c = begin{story = "dent", truth = 1} T.wait(50) T.ok("no room for the second one: the radio reads their side", c and c.done.other == "gone" and T.told("we have it on tape"), T.notices()) S.person = person
    c = begin{story = "dent", truth = 2} T.emit("player_spawned", {}) T.wait(60) T.ok("a load: gone without a word", Q.on() == nil and C.marks() == 0 and T.panel() == nil and T.task("scene") == nil)
    c = begin{story = "till", truth = 1} to(c) talk(c, "other") C.say("says") C.say("look") C.say("decide") C.say("arrest") T.ok("a chase begins", C.call() ~= nil and Q.on() == c)
    C.put(C.me(), c.place.x + 900, c.place.y) tick() warp = warp + 3600000 tick() T.need("close")() tick() warp = warp + 16000 tick()
    T.ok("it led you far away and took long: the case waits for you all the same", Q.on() == c and not T.told("The case is closed"), T.notices()) X.over("again")
    c = begin{story = "dent", truth = 2} C.W().mission = true U.tick(vh.ticks()) C.W().mission = nil T.ok("a mission", Q.on() == nil and C.marks() == 0)
    c = begin{story = "dent", truth = 2} to(c) C.use("Look at the place") C.say("look") X.over("handed back") T.ok("over while you kneel: you stand up", c.kneels == nil and Q.on() == nil)
    c = begin{story = "dent", truth = 2} T.toggle("Calls with two sides", false) T.ok("switched off in the middle", Q.on() == nil)
  end)
end
