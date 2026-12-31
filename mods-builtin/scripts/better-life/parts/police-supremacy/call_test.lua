-- Test of call.lua (docs/mod-tests.md): how long the police take, the talk with a witness, and when a stolen car is reported. test.lua runs it
-- with its street of people who exist only here.
return function(T, C)
  local rule = C.rule                              -- in the game such a case is left out: "checked without the game"
  local W, L, S, book, hour
  local function town(more)
    C.street(more)
    W, S, book, L = C.W(), T.need("S"), T.need("book"), T.need("aft").call
    hour = 12
    T.keep(S) S.hour = function() return hour end
    L.drop() L.forget()
    T.later(function() L.drop() L.forget() end)
    local env = T.need("_ENV", "=call")            -- its dice: the lower number of two, else W.dice
    local real = math
    env.math = setmetatable({random = function(low, high) return high and low or W.dice end}, {__index = math})
    T.later(function() env.math = real end)
    T.toggle("Police need time to arrive", true) T.toggle("Stolen cars are reported later", true)
    T.emit("reputation", {value = 50}) T.wait(40)
    T.mark()
  end
  local function deed(stars) W.stars = 0 C.tick() W.stars = stars C.tick() end
  local function through() T.get("held").till = 0 C.tick() end      -- the call got through
  local function crowd(many) for i = 1, many do C.person("passer-by " .. i, 30 + i, {blind = i > 1}) end end
  local function talk() W.prompt.on_use() T.wait(20) return T.panel() end
  local function answer(id) T.answer(id) T.wait(20) end
  local function left() return T.get("held") and T.get("held").till - vh.ticks() or 0 end

  rule("how long the police take", function()
    town()
    for _, r in ipairs({{12, 1, 12, 15}, {11, 1, 12, 30}, {4, 1, 12, 30}, {3, 1, 12, 60}, {12, 2, 12, 9}, {3, 2, 12, 36}, {3, 1, 4, 78}, {3, 1, 5, 60}}) do
      T.near(string.format("%d people, %d star(s), %d o'clock", r[1], r[2], r[3]), L.seconds(r[2], r[1], r[3], 100), r[4], .01)
    end
    T.near("a fifth less with luck", L.seconds(1, 12, 12, 80), 12, .01) T.near("a fifth more without", L.seconds(1, 12, 12, 120), 18, .01)
  end)

  rule("the call goes through and the patrol needs its time", function()
    town() crowd(5) deed(2) through()
    T.ok("no star yet, and you are told how long", W.stars == 0 and L.coming ~= nil and L.coming.level == 2 and L.coming.total == 14400 and T.told("They are about 15 s away"), T.notices())
    local line, task = T.task("arrival")
    T.ok("the line at the top counts", task and task.left == "The police are on their way" and task.mid:find("^1%d s$") and task.warn, tostring(line))
    T.ok("the row says it", T.says("Witness"):find("the police come in 1%d s") ~= nil, T.says("Witness"))
    L.coming.till = vh.ticks() + 5000 C.tick() T.ok("five seconds before: still none", W.stars == 0)
    L.coming.till = 0 C.tick()
    T.ok("they are here: both stars, and it is written down", W.stars == 2 and L.coming == nil and #book.list == 1 and book.list[1].seen == "witness", W.stars .. " stars, " .. #book.list .. " entries")
    C.tick(2) T.ok("and they stay", W.stars == 2 and T.get("held") == nil, W.stars)
  end)

  rule("gone before they come", function()
    town() local home = W.at.x
    crowd(1) deed(1) through() W.at.x = home + 249 L.coming.till = 0 C.tick()
    T.ok("249 m away: they find you", W.stars == 1, W.stars)
    W.at.x = home C.forget() T.mark() deed(1) through() W.at.x = home + 251 L.coming.till = 0 C.tick()
    T.ok("251 m away: no star, but it is written down", W.stars == 0 and #book.list == 1 and book.list[1].seen == "witness" and T.told("found nobody"), T.notices())
    W.at.x = home C.forget() T.mark() deed(1) through() W.at.x = home + 400 local cop = C.officer(50) C.tick() T.ok("an officer sees you go", L.coming ~= nil and L.coming.seen == true)
    cop.gone = true L.coming.till = 0 C.tick() T.ok("seen on the way: they come after you", W.stars == 1, W.stars) W.at.x = home
  end)

  rule("what calls the patrol off", function()
    town() crowd(1)
    deed(1) through() T.emit("made_good", {}) T.wait(60) T.ok("you stayed and helped", L.coming == nil and W.stars == 0 and T.told("takes it back") and #book.list == 0, T.notices())
    C.forget() deed(1) through() W.stars = 3 C.tick() T.ok("the game's own stars count", L.coming == nil and W.stars == 3 and T.get("held") == nil and #book.list == 1, W.stars)
    C.forget() deed(1) through() W.stars = 1 C.tick() T.ok("also a single one: no new witness is asked", L.coming == nil and W.stars == 1 and T.get("held") == nil, W.stars)
    C.forget() deed(1) through() W.mission = true C.tick() T.ok("a mission", L.coming == nil and W.stars == 0) W.mission = false
    C.forget() deed(1) through() W.dead = true C.tick() T.ok("your death", L.coming == nil) W.dead = nil
    C.forget() deed(1) through() T.emit("save_loaded", {}) T.wait(60) T.ok("a load", L.coming == nil and W.stars == 0)
    C.forget() deed(1) through() T.need("aft").turned() T.ok("somebody else is played", L.coming == nil and W.stars == 0)
    C.forget() deed(2) through() T.need("ended")("load") T.ok("the mod ends with a load: nothing comes", L.coming == nil and W.stars == 0)
    C.forget() deed(2) through() T.need("ended")("off") T.ok("switched off: the game gets its stars", L.coming == nil and W.stars == 2, W.stars)
    C.forget() deed(2) T.need("ended")("off") T.ok("also when the call was not through yet", W.stars == 2, W.stars)
    W.stars = 0 C.forget() T.toggle("Police need time to arrive", false) deed(1) through() T.ok("the row off: at once, as before", W.stars == 1 and L.coming == nil, W.stars)
  end)

  rule("talking to the witness", function()
    town() local who = C.person("witness", 30) deed(1)
    T.ok("a key beside them, within six metres", W.prompt and W.prompt.text == "Talk to the witness" and W.prompt.radius == 6 and C.is(W.prompt.entity, who), W.prompt and W.prompt.text)
    talk() T.ok("from afar nothing opens", T.panel() == nil)
    who.at.x = W.at.x + 3 local before = left() local p = talk()
    T.ok("they say what they saw", p and p.text:find("I saw that!", 1, true) ~= nil and #p.options == 4, p and p.text)
    T.wait(3000) T.near("the call waits meanwhile", left(), before, 700)
    answer("leave") T.ok("never mind: it goes on", T.get("held") ~= nil and W.stars == 0) T.near("where it stood", left(), before, 700)
    T.wait(1000) T.ok("and counts again", left() < before - 700, left())
    talk() local at = left() W.dice = 43 answer("please") T.ok("one over your chance (42 %): no", T.get("held") ~= nil and T.told("shakes their head")) T.near("and five seconds less", left(), at - 5000, 700)
    p = talk() T.ok("the same person is not asked twice", p and p.options[1].why ~= nil and p.options[3].why ~= nil and (p.options[2].why or "") == "") answer("leave")
    C.forget() T.mark() deed(1) talk() W.dice = 42 answer("please")
    T.ok("42 of 42: they put the phone away", T.get("held") == nil and T.told("puts the phone away") and W.stars == 0, T.notices())
    T.emit("reputation", {value = 100}) T.wait(40) T.near("a good name helps", L.chance(), 55, 0) T.emit("reputation", {value = 0}) T.wait(40) T.near("a bad one does not", L.chance(), 30, 0)
    T.set("deed", {rank = 2, at = 0, since = 0, place = {x = 0, y = 0, z = 0}}) T.near("after violence nobody listens", L.chance(), 0, 0) T.set("deed", nil)
  end)

  rule("pay or threaten the witness", function()
    town() C.person("witness", 3)
    deed(1) talk() answer("pay") T.ok("$100, and they saw nothing", C.paid() == 100 and T.get("held") == nil and W.stars == 0, "$" .. C.paid())
    C.forget() T.purse(99) deed(1) local p = talk() T.ok("with $99 it cannot be chosen", p and p.options[2].why ~= nil) answer("leave")
    C.forget() deed(1) T.mark() talk() W.dice = 60 answer("threat") local k, d = T.sent("deed")
    T.ok("60 of 60: they saw nothing, and it is a bad deed", T.get("held") == nil and k == 1 and d.what == "threat" and d.points == -2, k)
    C.forget() deed(1) talk() local at = left() W.dice = 61 answer("threat") T.ok("61: they go on", T.get("held") ~= nil and T.told("not afraid")) T.near("five seconds less", left(), at - 5000, 700)
    C.forget() deed(1) talk() T.get("held").talk.since = vh.ticks() - 15000 C.tick() T.ok("fifteen seconds are the most", T.get("held") ~= nil and T.get("held").talk == nil and T.panel() == nil)
    C.forget() deed(1) talk() T.emit("made_good", {}) T.wait(40) T.ok("the call is off: the talk is over, too", T.panel() == nil and T.get("held") == nil)
  end)

  rule("a stolen car is reported later", function()
    town({dice = 60}) C.officer(20).blind = true
    local function round() T.set("nextLook", 0, "=call") C.drive(10) C.tick() end
    W.car = {name = "a car", model = "a car", stolen = true} round()
    T.ok("nobody saw you: four minutes at least", #L.list == 1 and math.abs(L.list[1].due - vh.ticks() - 240000) < 1500, #L.list > 0 and L.list[1].due - vh.ticks())
    for _, e in ipairs(W.people) do e.blind = nil end round() T.ok("an officer passes: he does not know it yet", T.get("stop") == nil and T.says("Traffic stop") == "none", T.notices())
    L.list[1].due = 0 round() C.tick() T.ok("on the list: he does", T.get("stop") ~= nil and T.told("the car you drive is on the list now") and T.told("reported stolen"), T.notices())
    C.forget() L.forget() W.car.name = "another" C.person("neighbour", 40) round() T.near("somebody 40 m away saw you: one minute", (L.list[1].due - vh.ticks()) / 1000, 60, 1.5)
    W.people = {} L.forget() C.person("neighbour", 41) round() T.near("41 m: nobody", (L.list[1].due - vh.ticks()) / 1000, 240, 1.5)
    W.people = {} L.forget() for i = 1, 10 do W.car = {name = "car " .. i, model = "a car", stolen = true} round() end
    T.ok("eight cars at most, the newest", #L.list == 8 and L.list[8].key == "car 10" and L.list[1].key == "car 3", #L.list)
    L.forget() W.car = {name = "yours", model = "a car"} round() T.ok("your own car is no matter", #L.list == 0)
    W.car.stolen = true round() T.emit("save_loaded", {}) T.wait(60) T.ok("a load empties the list", #L.list == 0)
    T.toggle("Stolen cars are reported later", false) C.officer(20) T.set("checkedCar", nil) round() T.ok("the row off: known at once, as before", T.get("stop") ~= nil and T.told("reported stolen"), T.notices())
  end)
end
