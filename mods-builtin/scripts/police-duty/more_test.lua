-- Test of more.lua and k9.lua (docs/mod-tests.md): loud music, a drunk at a car, and your dog at work. The mod Pet is played here.
-- test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local U
  local function money() return T.purse() - 1000 end
  local function town(rank, hour)
    C.town(rank) U = C.U()
    local wait = vh.wait T.fakeVh("wait", function(ms) return wait((ms or 0) // 8) end)      -- between two people who are placed
    T.fake("CLOCK::GET_CLOCK_HOURS", hour or 23)
  end
  local function calm(which, no)                             -- the call, with the situation of this number
    T.need("S").clear("the test", "now")
    local c = C.calm(which)
    if c and no then c.of = T.need("more", "=duty")[which == "noise" and "NOISE" or "DRUNK"][no] end
    return c
  end
  local function hear() U.case.heard = {true, true} end
  local function hears() C.use("The one with the music") C.say("ok") C.use("The neighbour") C.say("ok") end

  T.case("loud music at night", function()
    town()
    local M = T.need("more", "=duty")
    for h, yes in pairs({[19] = false, [20] = true, [0] = true, [5] = true, [6] = false}) do T.ok(h .. " o'clock: " .. (yes and "it may come" or "not by chance"), M.night(h) == yes) end
    local c = calm("noise", 1) T.ok("two people", c and #c.people == 2 and T.told("loud music in the middle of the night"), T.notices())
    C.use("The one with the music") C.say("ok") C.use("The one with the music") T.ok("one side is not enough", #T.panel().options == 1) C.say("ok") C.use("The neighbour") C.say("ok") C.use("The neighbour")
    T.ok("then you decide, and nobody is taken in before you looked", #T.panel().options == 3 and T.panel().name == "Your decision", #T.panel().options) C.say("warn")
    T.ok("they see it: a warning, $180", money() == 180 and U.my.standing == 54 and U.case == nil, "$" .. money())
    calm("noise", 1) hear() C.use("The neighbour") C.say("ticket") T.ok("a ticket for a birthday: too hard", money() == 180 and U.my.standing == 49)
    calm("noise", 2) hears() C.use("The neighbour") C.say("ticket") T.ok("the third time: a ticket", money() == 360)
    calm("noise", 2) hear() C.use("The neighbour") C.say("look") T.ok("inside there is only a party", T.told("only a party")) C.use("The neighbour") T.ok("now you could take them in", #T.panel().options == 4 and T.panel().options[3].why ~= "") C.say("take") T.ok("over music: a mistake", money() == 360 and T.need("call") == nil)
    calm("noise", 3) hear() C.use("The neighbour") C.say("warn") T.ok("somebody screams, and you only warn: a mistake", T.told("you left them") and money() == 360, T.notices())
    c = calm("noise", 3) local host = c.people[1] C.put(C.me(), C.at(host.ped).x + 2, C.at(host.ped).y) hear() C.use("The neighbour") C.say("look") C.use("The neighbour") C.say("take") T.wait(100)
    T.ok("you looked and take them in: a real arrest", money() == 540 and T.get("call") ~= nil and T.get("call").suspect == host.ped, T.notices())
  end)
  T.case("a drunk at a car", function()
    town()
    T.ok("without a car there is none", (calm("drunk") or {kind = {}}).kind.id == "quarrel") U.over("the test")
    local v = C.car() C.put(v, 30, 0) C.W().cars = {v}
    T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(_, o) return {x = 30 + o.x, y = o.y, z = 5} end)
    local function decide(no, answer) local c = calm("drunk", no) if not c then return T.fail("no call") end c.asked, c.tested = true, true C.use("Talk") local before = money() C.say(answer) return money() - before, c end
    local c = calm("drunk", 4) T.ok("beside a car that stands there", c and #c.people == 1 and math.abs(C.at(c.people[1].ped).x - 28.2) < .1, c and C.at(c.people[1].ped).x)
    C.use("Talk") T.ok("no decision before the test", #T.panel().options == 2) C.say("ask") C.use("Talk") T.ok("they answer", T.panel().text == c.of[1] and #T.panel().options == 1, T.panel().text) C.say("test") T.ok("the device", T.told("the device says 1.1"), T.notices()) C.use("Talk") T.ok("three ways", #T.panel().options == 3 and T.panel().text:find("The limit is 0.8", 1, true) ~= nil) U.over("the test")
    for _, k in ipairs({{1, "drive", 260}, {1, "key", 100}, {1, "take", 0}, {2, "key", 260}, {2, "drive", 0}, {3, "take", 0}, {3, "key", 260}, {4, "key", 0}, {4, "drive", 0}, {5, "drive", 0}}) do local sum = decide(k[1], k[2]) T.ok("number " .. k[1] .. ", " .. k[2] .. ": $" .. k[3], sum == k[3], "$" .. tostring(sum)) end
    local sum, d = decide(4, "take") T.wait(100) T.ok("1.1: they come along, a real arrest", sum == 260 and T.get("call") ~= nil and T.get("call").suspect == d.people[1].ped, T.notices())
  end)

  local function dog(on) T.emit("with", {from = "pet", kind = "pet", n = on and 1 or 0}) T.wait(60) end
  local function second(times) for _ = 1, times or 1 do T.need("H").k9.tick(vh.ticks()) end T.wait(60) end
  local KEY, NOSE = "Send your dog", "Let your dog sniff at them"
  T.case("your dog holds somebody", function()
    town() local K = T.need("H").k9 K.stop() local uses = C.uses()
    dog(false) local c = C.radio() C.off(30) second() T.ok("no dog: nothing is offered", uses[KEY] == nil)
    dog(true) C.off(34) second() T.ok("34 m behind them: the key", uses[KEY] ~= nil) uses[KEY] = nil C.off(36) second() C.off(36) second() T.ok("36 m: not", uses[KEY] == nil) C.off(20) second()
    T.mark() C.use(KEY) local times, v = T.sent("dog_work") T.ok("Pet is asked", times == 1 and v.what == "hold" and v.who == tostring(c.suspect) and v.from == "police-duty", times)
    T.emit("dog_working", {from = "police-duty"}) T.wait(60) T.ok("they still run", c.state == "running") T.emit("dog_worked", {from = "somebody", what = "hold", ok = true}) T.wait(60) T.ok("another mod's dog is none of ours", not c.dogHas)
    T.emit("dog_worked", {from = "police-duty", what = "hold", ok = true}) T.wait(60) C.off(20) T.ok("it has them: hands up", c.state == "hands up" and T.told("your dog has them"), c.state)
    T.press("Give up this call") c = C.radio() C.off(20) second() T.mark() C.use(KEY) K.tick(vh.ticks() + 1600) T.wait(60) T.ok("nobody answers: no dog", not K.busy() and not K.dog() and c.state == "running" and T.told("does not get to them"), T.notices())
    dog(true) c.sent = nil c.kind = setmetatable({armed = "weapon_pistol"}, {__index = c.kind}) uses[KEY] = nil second() T.ok("never at somebody armed", uses[KEY] == nil)
    T.press("Give up this call") second() K.stop() dog(false)
  end)
  T.case("your dog sniffs", function()
    town(2) local K = T.need("H").k9 K.stop() local uses = C.uses() T.toggle("Search whoever you arrest", true)
    dog(true) local function caught(thing) uses[NOSE] = nil K.sniffed = nil local c = C.radio() c.kind = setmetatable({has = {thing}}, {__index = c.kind}) C.arrest() second() return T.need("Q").waits() end
    local who, thing = caught("goods") T.ok("somebody waits to be searched", who ~= nil and thing == "goods", tostring(thing)) T.ok("and the dog may go first", uses[NOSE] ~= nil) if not uses[NOSE] then return end
    T.mark() C.use(NOSE) local _, v = T.sent("dog_work") T.ok("there is something: it is told so", v ~= nil and v.what == "sniff" and v.there == true) T.emit("dog_worked", {from = "police-duty", what = "sniff", ok = true, found = true}) T.wait(60)
    T.ok("it growls, and you still have to look", T.told("they have something on them") and T.need("Q").waits() ~= nil, T.notices()) uses[NOSE] = nil second() T.ok("once for each", uses[NOSE] == nil)
    T.need("Q").over("the test") T.need("arrest").stop() caught("nothing") T.mark() C.use(NOSE) _, v = T.sent("dog_work") T.ok("nothing on them", v.there == false) T.emit("dog_worked", {from = "police-duty", what = "sniff", ok = true, found = false}) T.wait(60) T.ok("and it says so", T.told("finds nothing on them"), T.notices())
    T.need("Q").over("the test") T.need("arrest").stop() K.stop()
    -- at the window of a car
    local mine = C.car() local function pull(fault) C.sits(C.me(), mine) C.put(C.me(), 0, 0) C.pace(12) T.press("Stop the car ahead") U.stop.fault, U.stop.papers = fault, nil C.pace(0) U.tick(vh.ticks()) C.sits(C.me(), nil) C.put(C.me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60) return U.stop end
    C.W().cars = {} C.traffic(1, 15) dog(true) local s = pull("warrant") T.ok("one answer more with a dog", #T.panel().options == 6 and T.panel().options[6].id == "dog", #T.panel().options)
    T.mark() C.say("dog") _, v = T.sent("dog_work") T.ok("sent to the car, and there is something", v ~= nil and v.who == tostring(s.car) and v.there == true) T.emit("dog_worked", {from = "police-duty", what = "sniff", ok = true, found = true}) T.wait(60)
    T.ok("it growls, and the window is back", T.told("growls at the car") and T.panel().name == "Traffic stop" and T.panel().options[6].why == "It did", T.notices()) local carries = s.carries C.say("take") T.ok("the search finds what it smelt", T.get("call") ~= nil and T.need("Q").carry(T.get("call").kind) == carries, tostring(carries))
    U.halt() T.need("arrest").stop() if T.get("call") then T.need("close")() end C.W().cars = {} C.traffic(1, 15) dog(true) s = pull("expired") T.mark() C.say("dog") _, v = T.sent("dog_work") T.ok("papers run out: nothing in the car", v.there == false and s.carries == nil) K.stop() U.halt()
    dog(false) s = pull("none") T.ok("without a dog: five answers", #T.panel().options == 5) T.need("H").k9.stop() U.halt()
  end)
end
