-- Test of twist.lua and asks.lua (docs/mod-tests.md): calls that turn out differently, and questions in cuffs. test.lua runs it.
return function(T, C)
  local U, H, W, tick
  local function town()
    C.town(1) U, H = C.U(), T.need("H") W = C.W()
    T.toggle("Calls that turn out differently", true) T.toggle("Nobody there, or a mistake", true) T.toggle("An unexpected knife", true) T.toggle("Questions in cuffs", true) T.toggle("Search whoever you arrest", false) T.toggle("A report after an arrest", false)
    T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return C.sees ~= false end) C.sees = nil
    T.fake("TASK::TASK_STAND_STILL", true)
    T.later(function() H.twist.over("the test is over") H.asks.halt("the test is over") if C.call() then T.need("close")() end end)
  end
  local function begin(id)                        -- a call with this turn
    if C.call() then T.need("close")() end
    H.asks.halt("the next one") T.need("arrest").stop() C.put(C.me(), 0, 0) T.mark()
    local roll = H.twist.roll H.twist.roll = function() return id end T.press("Call me now") H.twist.roll = roll
    return C.call()
  end
  local function near(m) C.off(m) end

  C.outside("patrol: what a turn is, in numbers", function()
    town()
    local V, got, same, n = H.twist, {}, 0, 0
    for d = 1, 100 do local id = V.pick(V.FOOT, function() return true end, nil, d) got[id or "as ever"] = (got[id or "as ever"] or 0) + 1 end
    T.ok("most go as ever", got["as ever"] >= 40 and got.gives == 12 and got.knife == 6 and got.gone == 6, got["as ever"])
    T.ok("never the one from before, and never what is switched off", V.pick(V.FOOT, function() return true end, "gives", 3) == nil and V.pick(V.FOOT, function() return false end, nil, 3) == nil)
    T.slide("Armed suspects", 0) local real, before = math.random, nil math.random = real
    local knife, twice = 0, 0
    for _ = 1, 300 do local k = V.kind({{text = "a"}, {text = "b"}}) if before == k.text then twice = twice + 1 end before = k.text if V.roll(k) == "knife" then knife = knife + 1 end end
    T.ok("the kind changes every time, and no knife at 0 % armed", twice == 0 and knife == 0, twice .. ", " .. knife)
    T.ok("a warrant is no mistake of the caller", (function() for d = 1, 100 do C.luck((d - 1) / 100) if V.roll({text = "x" .. d, warrant = true}) == "alarm" then return false end end return true end)())
    T.ok("somebody armed has no turn", V.roll({text = "y", armed = "weapon_knife"}) == nil)
  end)

  C.outside("patrol: they do something else than run", function()
    town()
    local c = begin("gives") C.sees = false near(20) T.ok("not while you do not see it", c.state == "running" and c.turn == "gives") C.sees = nil near(20)
    T.ok("they give up when they see you", c.state == "hands up" and T.told("they see you and give up"), T.notices())
    c = begin("stops") near(16) T.ok("they stop", c.standsTill ~= nil and T.told("they stop and look at you") and c.state == "running") c.standsTill = vh.ticks() - 1 T.mark() near(16) T.ok("and run after all", T.told("they run after all") and T.called(C.FLEE) == 1 and c.state == "running", T.notices())
    near(2) T.ok("caught as ever", c.state == "hands up")
    c = begin("stops") near(16) near(2) T.ok("caught while they stand there: no turn any more", c.state == "hands up" and c.standsTill == nil)
    c = begin("knife") near(16) T.ok("a warning first", T.told("watch out, they have a knife") and not C.armed(c.suspect) and c.kind.armed == nil, T.notices()) c.standsTill = vh.ticks() - 1 near(12) T.ok("then the knife", C.armed(c.suspect) == "weapon_knife" and T.called(C.FIGHT) == 1 and c.kind.act == "threat", T.effects())
    local pay = c.kind.pay begin(nil) local k = C.call().kind T.ok("the next call has nothing of it", k.armed == nil and k.pay < 551, k.pay .. ", " .. pay)
    c = begin("drops") near(16) T.ok("something is thrown away", T.told("they throw something away") and c.kind.has[1] == "nothing" and C.uses()["Pick up what they threw away"] ~= nil, T.notices())
    C.use("Pick up what they threw away") T.ok("picked up: it counts", c.kind.proof == true and T.told("you pick up"), T.notices())
    c = begin("drops") near(16) H.twist.look(vh.ticks() + 91000) T.ok("nobody picks it up: gone after a while", T.get("thing", "=twist") == nil)
    c = begin("drops") near(16) T.emit("player_spawned", {}) T.wait(60) T.ok("a load: gone", T.get("thing", "=twist") == nil and C.call() == nil)
  end)

  C.outside("patrol: after a chase they have no breath left", function()
    town() local s = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 1, y = 1, z = 5}, 0) local car = C.car()
    local function chase(turn, armed) C.put(s, 10, 0) C.sit(s, car) H.chase(s, car, {text = "a stolen car refusing to stop", pay = 900, act = "cartheft", armed = armed}) C.call().turn = turn C.sit(s, nil) local k = C.call() C.off(20) return C.call() or T.fail("the chase goes on", T.notices()) or k end
    T.fakeVh("adopt", function() return true end)
    local c = chase("tired") T.ok("out of the car, hands up", c.state == "hands up" and T.told("out of breath"), T.notices()) T.need("close")()
    c = chase(nil) T.ok("else they run", c.state == "running" and T.told("out of the car and run"), T.notices()) T.need("close")()
    T.mark() c = chase(nil, "weapon_pistol") T.ok("somebody armed fights, and that is what you read", c.state == "running" and T.told("they are armed, and they fight") and not T.told("out of the car and run"), T.notices())
  end)

  C.outside("patrol: nobody there, and a mistake", function()
    town()
    for _, id in ipairs({"gone", "alarm"}) do
      begin(id) local v, was = U.case, C.paid()
      T.ok(id .. ": it sounds like every other call", C.call() == nil and v and T.told("marked on the map") and T.told("dispatch: " .. v.kind.text), T.notices())
      C.put(C.me(), v.at.x, v.at.y) C.use("Look around") T.wait(500) T.ok(id .. ": over with one word, one line in the book, and a little money", U.case == nil and C.paid() > was and H.book.my.list[#H.book.my.list].how == id, T.notices())
    end
    begin("gone") T.press("Give up this call") T.ok("handed back", U.case == nil and T.told("handed back"))
    begin("alarm") C.use("Look around") T.emit("player_spawned", {}) T.wait(500) T.ok("a load in the middle", U.case == nil and not T.told("it was a mistake"), T.notices())
  end)

  -- ---------------------------------------------------------------- questions in cuffs
  local function caught(o)                        -- somebody in cuffs. o: nature, innocent, armed
    local c = begin(nil) for k, v in pairs(o or {}) do c.kind[k] = v end
    local s = c.suspect C.arrest() C.put(C.me(), C.at(s).x + 1, C.at(s).y)
    return s, T.get("run", "=asks")
  end
  C.outside("patrol: questions in cuffs", function()
    town() local A = H.asks
    local real = C.call local s, r = caught{nature = "gives", act = "theft"}
    T.ok("a key beside them, and the car is on its way all the same", r and r.who == s and T.sent("suspect_ready") == 1 and C.uses()["Talk to them"] ~= nil)
    C.use("Talk to them") local p = T.panel() T.ok("three questions, letting go, and nothing more", p and #p.options == 5, p and #p.options) C.luck(0)
    C.say("did") T.ok("it was them", r.facts.confessed == true and T.panel() and T.panel().options[1].why == "You asked", T.panel() and T.panel().text)
    C.say("where") local spot = T.get("spot", "=asks") T.ok("a place near by", spot and C.far(spot.at, C.at(s)) < 60) C.use("Look here") T.ok("there it is", r.facts.proof == true and T.told("here it is") and T.get("spot", "=asks") == nil, T.notices())
    C.say("with") T.ok("a name", T.panel() and T.panel().text:find("Dez", 1, true) ~= nil, T.panel() and T.panel().text) T.ok("the report waits for it", A.holds())
    C.say("close") T.ok("done", T.panel() == nil and not A.holds() and T.need("arrest").has(s))
    s, r = caught{nature = "shoots", act = "theft"} C.use("Talk to them") C.luck(0.3) C.say("where") T.ok("a lie names a place as well", T.get("spot", "=asks") ~= nil) C.use("Look here") T.ok("and nothing is there", T.told("That was not true") and not r.facts.proof, T.notices())
    T.emit("suspect_state", {who = T.sent("suspect_ready") and select(2, T.sent("suspect_ready")).who, state = "here"}) T.wait(600) T.ok("the car is here: the talk closes", T.panel() == nil and T.get("run", "=asks") == nil, T.says("Last arrest"))
    s, r = caught() C.use("Talk to them") C.put(C.me(), 500, 0) T.wait(600) T.ok("you leave: closed", T.panel() == nil and T.get("run", "=asks") == nil)
    s, r = caught() C.use("Talk to them") W.mission = true T.wait(600) W.mission = nil T.ok("a mission: closed", T.panel() == nil and T.get("run", "=asks") == nil)
    s, r = caught() C.use("Talk to them") C.dead(s) T.wait(900) T.ok("they die: closed", T.panel() == nil and T.get("run", "=asks") == nil)
    local was s, r = caught() was = U.my.standing C.use("Talk to them") C.say("free") T.ok("let go: a little standing, and nobody keeps them", U.my.standing == was - 3 and not T.need("arrest").has(s) and C.given(s), U.my.standing - was)
    s, r = caught() local f, had = r.facts, C.paid() f.filed = {at = 1e9, right = 3, of = 3} U.my.reports[#U.my.reports + 1] = f.filed local open = #U.my.reports C.use("Talk to them") T.mark() C.say("free")
    T.ok("nobody is charged who was let go", f.letGo == true and #U.my.reports == open - 1, #U.my.reports) T.ok("and the pay for the arrest goes back", f.got > 0 and C.paid() == had - f.got and T.told("goes back: $" .. f.got), C.paid() .. ", " .. had)
    T.toggle("A report after an arrest", true) T.mark() local after, later = vh.after, nil T.fakeVh("after", function(_, fn) later = fn end) U.report(f) T.fakeVh("after", after) later() T.ok("nor does the report open later", T.get("report", "=duty") == nil and T.panel() == nil, T.notices()) T.toggle("A report after an arrest", false)
    s, r = caught{scene = {innocent = true}} C.use("Talk to them") C.say("did") T.ok("the wrong one shows it", T.panel() and T.panel().text:find("same jacket", 1, true) ~= nil, T.panel() and T.panel().text) was = U.my.standing C.say("free") T.ok("seen in time: no mistake", U.my.standing == was and T.told("you saw it in time"), T.notices())
    T.toggle("Questions in cuffs", false) s, r = caught() T.ok("switched off: as before", r == nil and T.need("arrest").has(s))
  end)
  C.outside("patrol: every answer in a calm call does something", function()
    town() local TALK, was = T.need("TALK", "=duty"), U.case T.later(function() U.case = was end)
    local c = {of = {"I was hungry.", "The shop says: $6.", right = "warn"}, kind = {pay = 100}, at = C.at(C.me()), people = {}, since = vh.ticks()} U.case = c
    TALK.thief(c) T.mark() C.say("wait") T.ok("wait here: you hear what comes next", not c.asked and T.told("Ask the shop what it saw"), T.notices())
    local function tow() TALK.parked(c) local why for _, o in ipairs(T.panel().options) do if o.id == "tow" then why = o.why end end C.say(nil) c.panel = nil return why end
    local there = false T.fakeVh("better", {running = function(id) return id == "city-services" and there end, level = function() end}) T.ok("without City services no tow truck is promised", tow() == "No tow truck is free")
    there = true T.ok("with it there is one", (tow() or "") == "")
  end)
  C.outside("patrol: what they say, in numbers", function()
    town() local A = H.asks
    local function share(nature, o, what) local n = 0 for d = 1, 100 do if A.reply(nature, o, d) == what then n = n + 1 end end return n end
    T.ok("who is talked to well says more", share("gives", {}, "admit") == 70 and share("gives", {rough = true}, "admit") == 35 and share("shoots", {}, "admit") == 20, share("gives", {}, "admit"))
    T.ok("what you hold helps, and what you hold up helps more", share("hides", {holds = true}, "admit") == 45 and share("hides", {holds = true, shown = true}, "admit") == 70)
    T.ok("everybody may lie or keep quiet", share("hides", {}, "lie") > 10 and share("hides", {}, "silent") > 5 and share("hides", {}, "round") > 10) T.ok("the wrong one never admits it", share("gives", {innocent = true}, "clear") == 100)
  end)
end
