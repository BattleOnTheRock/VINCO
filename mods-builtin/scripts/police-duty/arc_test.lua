-- Test of arc.lua (docs/mod-tests.md): the word at the desk, the one of today, two calls at once, the last one, the end. test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local A, K, X, U, warp
  local function town()
    C.town()
    local H = T.need("H")
    A, K, X, U, warp = H.arc, H.known, T.need("X"), C.U(), 0
    local list = {}
    for i = #K.list, 1, -1 do list[i], K.list[i] = K.list[i], nil end
    T.later(function() A.over() X.over("the test is over") for i = #K.list, 1, -1 do K.list[i] = nil end for i, e in ipairs(list) do K.list[i] = e end end)
    T.toggle("A shift with a beginning and an end", true) T.toggle("Who got away stays on a list", true) T.toggle("Calls with a witness", false)
    T.toggle("A uniform for the shift", false) T.toggle("A duty car for the shift", false)
    local ticks, after = vh.ticks, vh.after
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 200000 and 1 or ms, fn) end)
  end
  local function text() return T.panel() and T.panel().text or "nothing" end

  C.outside("a shift with a beginning and an end", function()
    town()
    local s = U.stations[3] C.put(C.me(), s.x + 60, s.y)      -- not at the door: "End your shift" would be offered there in between
    U.begin(s) T.wait(40)
    local e = K.list[1]
    T.ok("a word on the district", text() == A.WORDS[1].text, text()) C.say("ok")
    T.ok("and one for today: name, look, area", e and e.today and e.tip and text():find("one for today: " .. e.name, 1, true) and text():find(X.look(e.look).clothes, 1, true), text()) C.say("ok")
    T.ok("the way there", K.next() == e and A.what() == "bag")
    A.told({what = {text = "a shoplifter running from a store"}}, "arrest") A.told({what = {text = "a car thief on foot"}}, "innocent")
    T.ok("a shift is not written down as being on duty: it ends with the game", vh.store.get("on_duty", nil) == false)
    T.mark() T.toggle("Calls with a witness", true) U.shift().since = vh.ticks() - 725000 A.tick(vh.ticks()) T.ok("near the end one last call", T.told("one more before you go in") and U.shift().last == true, T.notices())
    if T.panel() then C.say(nil) end X.over("enough") if C.call() then T.need("close")() end
    T.toggle("Calls with a witness", false) U.finish() T.wait(40)
    T.ok("what became of them", text():find("a shoplifter running from a store: sits in a cell. a car thief on foot: is free again", 1, true), text()) C.say("ok")
    T.ok("and the one of today is still out there", text():find(e.name .. ": got away", 1, true) and not A.on(), text()) C.say("ok")
  end)

  C.outside("two calls at once", function()
    town() T.toggle("Calls with a witness", true)
    U.begin() T.wait(40) C.say(nil) A.tick(vh.ticks())
    T.press("Call me now") T.ok("two calls, and you choose", T.panel() and T.panel().text:find("Two calls at once. First: somebody took a bag", 1, true), text())
    T.mark() local was = U.my.standing C.say("no") T.till(500, function() return X.on() ~= nil and T.told("the other unit") end)
    T.ok("the second one is yours, and the other unit has the first", X.on() and X.on().what.id ~= "bag" and T.told("the other unit has them") and U.my.standing == was, T.notices()) X.over("enough")
    T.press("Call me now") C.luck(.99) T.mark() C.say("yes") T.till(500, function() return T.told("the other unit") end) X.over("enough") T.ok("it can go wrong", T.told("the other unit found nobody") or T.told("came too late"), T.notices())
    C.luck(0) T.press("Call me now") T.mark() C.say(nil) T.ok("no answer: other units take both", X.on() == nil and C.call() == nil and T.told("other units take both") and U.my.standing == was, T.notices())
    T.press("Call me now") T.emit("player_spawned", {}) T.wait(20) T.ok("a load: no question, no shift", T.panel() == nil and not A.on())
    U.begin() T.wait(40) T.toggle("A shift with a beginning and an end", false) T.ok("switched off in the middle", not A.on() and T.panel() == nil and U.shift() ~= nil) U.finish() T.wait(20) T.ok("nobody says anything at the end", T.panel() == nil)
  end)

  C.outside("the court hears of it a day later", function()
    town()
    local minutes = 1000 T.fakeVh("cash_add", vh.cash_add) T.later(function() U.my.reports = {} end)
    local function report(a, b, c)
      U.my.reports = {} T.toggle("A report after an arrest", true)
      U.report{what = "somebody took a bag from a table", used = "words", armed = false, pay = 400, late = true, name = "J. Ortega", look = X.LOOKS[3].model, nature = "runs"} T.till(500, function() return T.panel() ~= nil end)
      C.say(a) C.say(b) C.say(c)
      return U.my.reports[1]
    end
    local r = report("a", "words", "no") T.ok("in, and the court has it tomorrow", r and r.at - T.need("S").minute() > 1430 and T.told("you hear it tomorrow"), T.notices())
    U.verdicts() T.ok("nothing the same day", #U.my.reports == 1) r.at = T.need("S").minute() T.mark() U.verdicts() T.ok("guilty, by name", T.told("J. Ortega: guilty"), T.notices())
    r = report("b", "gun", "yes") r.at = T.need("S").minute() T.mark() U.verdicts() T.ok("a report full of holes: out again, and on the list", T.told("J. Ortega: not guilty") and #K.list == 1 and K.list[1].name == "J. Ortega" and K.list[1].state == "open", T.notices())
  end)
end
