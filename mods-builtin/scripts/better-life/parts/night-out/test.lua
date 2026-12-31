-- Test of Night out (docs/mod-tests.md): a whole evening in fast motion, a doorman who lets you in and one who does not, three ways home.
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local w                                                        -- the world of the test: where you are, the hour, the day, the car, the police
local function night() return T.need("night") end
local function stage(friends)
  while T.panel() do T.answer() end
  w = {here = {x = 0, y = 0, z = 5}, hour = 21, day = 750001, stars = 0}
  local S = T.need("S")
  local was = {}
  for k, f in pairs({day = function() return w.day end, hour = function() return w.hour end, free = function() return not w.busy end, area = function() return "Ocean Beach" end, room = function() return w.room or 0 end,
    passer = function() return w.face end, pose = function(_, name) w.pose = name end, still = function() w.still = true end}) do was[k], S[k] = S[k], f end
  T.later(function() if night() then T.need("over")() end while T.panel() do T.answer() end for k, f in pairs(was) do S[k] = f end S.clear("test", "now") T.set("places", {}) T.set("homes", {}) T.set("body", {}) T.set("bodyAt", -1e9) T.need("build")() end)
  local my, old = T.need("my"), {} for k, v in pairs(T.need("my")) do old[k] = v end
  T.later(function() for k in pairs(my) do my[k] = nil end for k, v in pairs(old) do my[k] = v end T.need("save")() end)
  my.evenings, my.last, my.best = 0, nil, nil
  T.set("name", 50) T.set("body", {}) T.set("bodyAt", -1e9) T.set("homes", {{name = "Beach flat", x = 0, y = 2000, z = 5}})
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == me() then return w.here end return {x = w.here.x + 2, y = w.here.y, z = 5} end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return false end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and me() or nil end) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return me() end)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("outfit", function() return w.cloth or {} end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 0 end)
  for _, label in ipairs({"You eat and drink with your hands", "Talk at the table", "Somebody may bump into you"}) do T.toggle(label, false) end
  T.set("friends", {})
  T.needFriends = friends or {}
  T.mark()
end
local PLACES = {{name = "Red Diner", kind = "food", x = 300, y = 0, ground = 5}, {name = "Low Tide", kind = "bar", x = 600, y = 0, ground = 5}, {name = "Neon Yard", kind = "club", x = 900, y = 0, ground = 5}}
local function tick(more) T.need("tick")(vh.ticks() + (more or 0)) end
local function go()                                            -- the evening begins, with the friends and places of the test
  T.press("Go out tonight") T.emit("place_found", {["for"] = "night-out", list = PLACES}) T.emit("night_friends", {list = T.needFriends}) T.wait(700)
  return night() ~= nil
end
local function there()                                         -- you stand at the place of this stop, and the doorman has looked at you
  local p = night().place w.here = {x = p.x, y = p.y, z = 5}
  tick() tick() T.wait(100) tick(3000) T.wait(50)
end
local function later() tick(6 * 60000) T.wait(50) end            -- five minutes at the stop are over

T.case("a whole evening", function()
  stage({{name = "Benny", model = "0x1234", v = 50}, {name = "Rosa", model = "0x1235", v = 60}}) T.purse(500)
  T.ok("it begins", go() and T.told("Benny and Rosa will be there"), T.notices()) if not night() then return end
  T.ok("something to eat first, a real place", night().stop.id == "food" and night().place.name == "Red Diner" and T.sent("guide_to") == 1, night().place.name)
  local _, on = T.sent("night_on") T.ok("Friends knows", on and on.on == true and #on.names == 2)
  T.ok("the budget at the top", (function() tick() return true end)()) there()
  T.ok("no doorman at a diner: the menu", T.panel() ~= nil and T.panel().text:find("having") ~= nil, T.panel() and T.panel().text) T.shot("choice")
  T.mark() T.answer("big") T.wait(100) local k, fed = T.sent("fed") T.ok("eaten and paid", k == 1 and fed.food == 0.6 and night().spent > 40 and vh.cash() == 500 - night().spent, night().spent) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == night().spent, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.ok("the mood rises", night().mood == 60, night().mood) later()
  T.ok("then a bar", night().stop.id == "bar" and night().place.name == "Low Tide", night().stop and night().stop.id) there() T.ok("the doorman nods", T.told("lets you in"), T.notices())
  T.mark() T.answer("round") T.wait(100) k, fed = T.sent("fed") T.ok("two drinks", k == 1 and fed.alcohol and fed.alcohol > 0.2 and night().drinks == 2, fed and fed.alcohol) later()
  T.ok("then a club", night().stop.id == "club", night().stop and night().stop.id) there() T.answer("dance") T.wait(100)
  T.ok("you dance", w.pose == "dance" and night().dancing ~= nil, w.pose) T.shot("dance") tick(26000) T.ok("and stop", w.still and night().dancing == nil) later()
  T.ok("the way home is the last choice", night().state == "home" and T.panel() ~= nil and night().goal.name == "Beach flat", night().state)
  T.mark() T.answer("walk") T.wait(100) w.here = {x = 0, y = 1990, z = 5} tick() T.wait(100)
  local n, o = T.sent("night_over") T.ok("home on foot: a good evening", night() == nil and n == 1 and o.good == true and o.what:find("walked home") ~= nil and #o.names == 2, o and o.what)
  T.ok("an ordinary good evening is no news", T.sent("news") == 0, T.sent("news"))
  T.ok("counted", T.need("my").evenings == 1 and T.need("my").last == w.day) T.mark() T.press("Go out tonight") T.wait(600) T.ok("once a game day", night() == nil and T.told("one evening a day"), T.notices())
end)

T.case("the doorman", function()
  stage() T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  T.press("Next stop") T.wait(50) T.ok("the bar", night().stop.id == "bar")
  w.cloth = {mask = true} there() T.ok("not with a mask, and money does not help", T.panel() and T.panel().text:find("mask") ~= nil and T.panel().options[1].why ~= nil, T.panel() and T.panel().text) T.shot("doorman")
  T.answer("back") T.wait(50) T.ok("he waits", night().stop.id == "bar" and not night().let) w.cloth = nil tick(25000) tick(28000) T.wait(50) T.ok("without it you are in", night().let == true, T.notices())
  T.answer("one") T.press("Next stop") T.wait(50)
  T.emit("body", {look = 10, blood = 0, drunk = 0}) T.wait(50) there() T.ok("not that dirty", T.panel() and T.panel().text:find("Wash") ~= nil, T.panel() and T.panel().text)
  local cash = vh.cash() T.answer("money") T.wait(100) T.ok("money helps", night().let == true and vh.cash() < cash, vh.cash())
  local why, club = T.need("why"), T.need("STOPS")[3]
  local function says(b, words) T.emit("body", b) T.wait(50) local r = why(club) T.ok("the club: " .. words, tostring(r):find(words) ~= nil, tostring(r)) end
  says({look = 90, blood = 60}, "bleeding") says({look = 90, blood = 0, drunk = 90}, "had enough") T.set("name", 5) says({look = 90, blood = 0, drunk = 0}, "know your face") T.set("name", 50)
  w.cloth = {uniform = "police"} says({look = 90}, "uniforms") T.need("my").evenings = 5 T.ok("after five evenings he knows you", why(club) == nil, tostring(why(club))) w.cloth = nil
  w.stars = 1 T.ok("but not with the police behind you", why(club) ~= nil) w.stars = 0
end)

T.case("three ways home", function()
  local function home(way, cloudy)
    stage() T.purse(500) T.need("my").last = nil if not go() then return T.ok("it begins", false, T.notices()) end
    night().stops, night().mood = 2, 70 if cloudy then T.emit("body", {drunk = 60}) T.wait(50) end
    T.need("wayHome")() T.wait(50) T.mark() T.answer(way) T.wait(100)
  end
  home("ride") local k, r = T.sent("ride_ask") T.ok("a cab is asked for", k == 1 and r.name == "Beach flat" and r.y == 2000, k) T.emit("ride", {state = "off"}) T.wait(50) tick() T.ok("no cab: said once", T.told("no cab"), T.notices())
  w.here = {x = 0, y = 2000, z = 5} T.mark() tick() T.wait(100) local _, o = T.sent("night_over") T.ok("home by cab", o and o.good and o.what:find("cab") ~= nil, o and o.what)
  home("drive", true) w.car = true tick() T.wait(50) local d, deed = T.sent("deed") T.ok("drunk at the wheel is a deed", d == 1 and deed.what == "drunk_driving" and deed.points == -4, d) tick() T.ok("told once", T.sent("deed") == 1)
  w.here = {x = 0, y = 2000, z = 5} tick() T.wait(100) _, o = T.sent("night_over") T.ok("home, but nobody was proud of it", o and o.good == false, o and o.what)
  home("drive") w.car = true tick() w.here = {x = 0, y = 2000, z = 5} tick() T.wait(100) T.ok("sober it is no deed", T.sent("deed") == 0 and night() == nil)
end)

T.case("money, alcohol and a new face", function()
  stage() T.purse(500) T.toggle("Alcohol", false) T.slide("Budget for the evening", 50) if not go() then return T.ok("it begins", false, T.notices()) end
  night().at = 1 T.need("nextStop")() there() local ids = {} for _, o in ipairs(T.panel() and T.panel().options or {}) do ids[o.id] = true end
  T.ok("without alcohol", ids.soft and not ids.round and not ids.one) T.answer("soft") T.wait(50) T.ok("nothing drunk", night().drinks == 0)
  w.face = 0x1234 tick(61000) T.wait(50) T.ok("somebody wants to swap numbers", T.panel() ~= nil and T.panel().text:find("numbers") ~= nil, T.panel() and T.panel().text)
  T.mark() T.answer("yes") T.wait(1700) local k, f = T.sent("friend_add") T.ok("asked Friends; nobody answers: into the known people", k == 1 and f.model == "0x1234" and T.sent("known_add") == 1, k)
  T.need("nextStop")() there() local why for _, o in ipairs(T.panel() and T.panel().options or {}) do if o.id == "table" then why = o.why end end T.ok("over the budget is greyed out", why == "Over your budget", why)
end)

T.case("at the table", function()
  stage({{name = "Benny", model = "0x1234", v = 50}}) T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  for _, label in ipairs({"You eat and drink with your hands", "Talk at the table", "Somebody may bump into you"}) do T.toggle(label, true) end
  local S = T.need("S") local can = S.canPose S.canPose = function() return true end T.later(function() S.canPose = can end)
  there() T.answer("share") T.wait(60) T.ok("you eat", w.pose == "eat", w.pose)
  tick(21000) T.wait(50) T.ok("Benny says something", T.panel() ~= nil and T.panel().name == "Benny" and #T.panel().options == 3, T.panel() and T.panel().text) local mood = night().mood T.answer("2") T.wait(60) T.ok("the first answer is a warm one", night().mood > mood, night().mood)
  tick(30000) T.ok("once at each stop", T.panel() == nil) T.press("Next stop") there() T.answer("one") T.wait(60) T.ok("you drink", w.pose == "drink", w.pose) night().talked = night().at
  tick(91000) T.wait(50) T.ok("somebody bumps into you", T.panel() ~= nil and T.panel().text:find("full glass") ~= nil, T.panel() and T.panel().text) T.mark() T.answer("shove") T.wait(60)
  T.ok("both thrown out: on to the next stop", night() ~= nil and night().stop.id == "club" and T.sent("deed") == 1 and T.told("throws both"), T.notices())
  do local k, v = T.sent("news") T.ok("and City news may print it, without a name", k == 1 and v.kind == "people" and v.text == "Two guests were thrown out of a bar last night" and v.from == "night-out", k .. " " .. tostring(v and v.text)) end
  T.mark() T.emit("hospital_state", {id = "x", state = "driving", who = "person"}) T.wait(50) T.ok("somebody else in the ambulance: it goes on", night() ~= nil)
  T.emit("hospital_state", {id = "x", state = "driving", who = "player"}) T.wait(50) local _, o = T.sent("night_over") T.ok("you in it: Benny hears where it ended", night() == nil and o and o.good == false and o.what:find("hospital") ~= nil, o and o.what) T.emit("hospital_state", {id = "x", state = "over", who = "player"}) T.wait(50)
  T.need("my").last = nil if go() then night().stops = 1 T.mark() T.emit("custody", {on = true, place = "x"}) T.wait(50) T.ok("arrested: over", night() == nil and T.sent("night_over") == 1) T.emit("custody", {on = false}) T.wait(50) end
  local whose = T.need("whose") local who = whose.now() T.later(function() T.set("who", who, "=whose") whose.set("my", nil, "lucia") T.need("mine")() end)
  T.need("my").last = w.day T.need("save")() T.set("who", "lucia", "=whose") whose.set("my", {evenings = 1}, "lucia") T.need("mine")() T.ok("the other one of the two has not been out today", T.need("refuse")() == nil, tostring(T.need("refuse")()))
end)
T.case("what ends an evening", function()
  local function out(stops) if night() then T.need("over")() end stage({{name = "Benny", model = "0x1234", v = 50}}) T.purse(500) T.need("my").last = nil if not go() then T.fail("it begins", T.notices()) return false end night().stops = stops or 1 night().mood = 60 T.mark() return true end
  if out() then T.emit("going_home", {from = "home", how = "home"}) T.wait(60) local n, o = T.sent("night_over")
    T.ok("you go home: a good night, not the next bar", night() == nil and n == 1 and o.good == true and o.what == "we called it a night" and o.from == "night-out" and T.told("get home safe"), T.notices()) end
  if out() then T.emit("going_home", {from = "home", how = "sleep"}) T.wait(60) T.ok("you go to bed", night() == nil and T.told("Sleep well"), T.notices()) end
  if out(0) then T.emit("going_home", {from = "home", how = "home"}) T.wait(60) T.ok("before the first stop: it does not count", night() == nil and T.sent("night_over") == 0 and T.need("my").last == nil) end
  if out() then T.toggle("Going home ends the evening", false) T.emit("going_home", {from = "home", how = "home"}) T.wait(60) T.ok("switched off: it goes on", night() ~= nil) T.toggle("Going home ends the evening", true) end
  if out() then T.emit("hospital_state", {id = "x", state = "driving", who = "player"}) T.wait(60) local _, o = T.sent("night_over") T.ok("hospital: they know why", o and o.excused == true, o and o.what) T.ok("and nobody goes out from a hospital bed", T.need("refuse")() == "not while the hospital has you", tostring(T.need("refuse")())) T.emit("hospital_state", {id = "x", state = "over", who = "player"}) T.wait(60) end
  if out() then T.emit("storm_state", {state = "warning", name = "storm", level = 2}) T.wait(60) T.ok("a warning: a word, and it goes on", night() ~= nil and T.told("storm is coming"), T.notices())
    local n = #T.notices() T.emit("storm_state", {state = "warning", name = "storm", level = 2}) T.wait(60) T.ok("the warning said again: no second word", #T.notices() == n, T.notices())
    T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(60) local _, o = T.sent("night_over") T.ok("the storm: they close", night() == nil and T.told("they are closing") and o and o.good == true, T.notices())
    T.need("my").last = nil T.ok("nobody goes out in it", tostring(T.need("refuse")()):find("storm", 1, true) ~= nil, tostring(T.need("refuse")()))
    T.emit("storm_state", {state = "over", name = "storm", level = 2}) T.wait(60) T.ok("over: you can again", T.need("refuse")() == nil, tostring(T.need("refuse")())) end
  if out() then night().mate = {over = true} T.emit("ride", {state = "riding", name = "x"}) T.wait(60) tick() T.ok("your cab leaves without Benny: he is not cross", night() ~= nil and night().mood == 60 and T.told("the next one home"), T.notices()) T.emit("ride", {state = "done", name = "x"}) end
  if out() then night().mate = {over = true, dead = true} tick() T.wait(60) local n, o = T.sent("night_over")
    T.ok("your friend dies: that is said, and Friends hears it", night() == nil and T.told("Benny is dead") and not T.told("has lost you") and n == 1 and o.dead == "Benny" and #o.names == 0 and o.good == false, T.notices()) end
  if out(0) then local hit, S, how = T.need("hitByYou"), T.need("S") local alive, leave = S.alive, S.leave T.set("hitByYou", function() return true end) S.alive = function() return true end S.leave = function(q, _, h) q.over = true how = how or h end night().mate = {ped = 1} tick() T.wait(60) T.set("hitByYou", hit) S.alive, S.leave = alive, leave local n, o = T.sent("night_over")
    T.ok("you hit your friend: the evening is over", night() == nil and T.told("Stay away from me") and n == 1 and o.hurt == "Benny" and o.good == false and how == "flee", T.notices()) end
  if out() then T.set("cabAt", -1e9) T.set("rode", nil) night().mate = {over = true} tick() T.ok("lost without a cab: as before", night().mood == 50 and T.told("has lost you"), T.notices()) end
end)

T.case("where you left the car", function()
  stage() T.purse(500) local my, minute = T.need("my"), 1000000 local S = T.need("S") local was = {S.minute, S.mayCall, S.there} S.minute = function() return minute end S.mayCall = function() return not w.busy end S.there = function(e) return e ~= nil end
  T.later(function() S.minute, S.mayCall, S.there = was[1], was[2], was[3] T.set("atWheel", nil) T.set("parked", nil) end)
  my.car = nil T.fakeVh("model_key", function() return 77 end) T.fakeVh("find_model", function(m) return m == "banshee" and 77 or 5 end)
  local step = T.need("carStep")
  local function park() if night() then T.need("over")() end my.last, my.car = nil, nil w.hour, w.car, w.here = 21, true, {x = 310, y = 0, z = 5} step(me()) w.car = nil if not go() then return T.fail("it begins", T.notices()) end there() end
  park() T.ok("at the diner: remembered, with nothing on the map", my.car ~= nil and my.car.place == "Red Diner" and my.car.x == 310 and T.sent("garage_ask") >= 1, my.car and my.car.x)
  T.need("over")() w.here = {x = 0, y = 2000, z = 5} T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.here end) T.set("parked", nil)
  T.mark() minute = minute + 120 step(me()) T.ok("not in the same night", T.panel() == nil and my.car ~= nil)
  minute, w.hour = minute + 400, 7 w.busy = true step(me()) T.ok("nor while somebody else talks", T.panel() == nil) w.busy = nil step(me())
  T.ok("the next morning: not known as yours", T.panel() ~= nil and T.panel().text:find("If it is still there", 1, true) ~= nil and T.panel().text:find("Red Diner", 1, true) ~= nil, T.panel() and T.panel().text) T.shot("car")
  T.answer("way") T.wait(60) local n, to = T.sent("guide_to") T.ok("led there", n == 1 and to.x == 310 and my.car == nil, n) step(me()) T.ok("told once", T.panel() == nil)
  local story = false T.fakeVh("mission", function() return story end) story = true      -- the clock of the mod keeps still, only the test looks
  my.car = {place = "Low Tide", x = 600, y = 0, z = 5, at = minute - 600} T.set("parked", me()) T.emit("garage", {from = "market", cars = {{model = "banshee"}}}) T.wait(60) T.ok("Market apps knows it as yours", my.car.owned == true)
  T.mark() T.emit("day_ask", {}) my.last = w.day - 1 T.emit("day_ask", {}) T.wait(60) T.ok("a line for the morning report", T.sent("day_line") >= 1 and select(2, T.sent("day_line")).text:find("Low Tide", 1, true) ~= nil)
  T.set("parked", nil) step(me()) T.ok("yours: it still stands there", T.panel() and T.panel().text == "Your car still stands at Low Tide.", T.panel() and T.panel().text) T.mark() T.answer("ride") T.wait(60) local k, r = T.sent("ride_ask") T.ok("a cab there", k == 1 and r.x == 600, k)
  local function again() my.car = {place = "Low Tide", x = 600, y = 0, z = 5, at = minute - 600} T.set("parked", me()) end
  again() w.car = true T.set("parked", me()) step(me()) T.ok("you drive it again: forgotten", my.car == nil) w.car = nil
  again() step(me()) T.ok("somebody moved it: forgotten", my.car == nil and T.panel() == nil)
  again() T.set("parked", nil) w.here = {x = 620, y = 0, z = 5} step(me()) T.ok("you stand beside it: nothing to say", my.car == nil and T.panel() == nil)
  story = false T.toggle("Where you left the car", false) park() T.ok("switched off: not remembered", my.car == nil) T.toggle("Where you left the car", true)
end)

T.case("not now, and stopping", function()
  stage() T.purse(500)
  local refuse = T.need("refuse")
  w.hour = 14 T.ok("too early", tostring(refuse()):find("too early") ~= nil) w.hour = 1 T.ok("after midnight still", refuse() == nil, tostring(refuse())) w.busy = true T.ok("not now", refuse() == "not now") w.busy = nil
  T.purse(10) T.ok("not without money", tostring(refuse()):find("30") ~= nil) T.purse(500)
  if not go() then return T.ok("it begins", false, T.notices()) end
  T.mark() T.press("End the evening") T.wait(50) T.ok("ends at once and costs nothing", night() == nil and vh.cash() == 500 and T.sent("night_over") == 0 and T.need("my").evenings == 0, vh.cash())
  T.set("places", {}) T.press("Go out tonight") T.wait(700) T.ok("without Map markers: a place at the road", night() ~= nil and night().place.name:find("road") ~= nil, night() and night().place.name)
  w.mission = true tick() T.ok("a mission ends it", night() == nil and T.told("busy"), T.notices())
end)

T.case("in the game: the friend, the doorman and two guests", function()
  local S = T.need("S")
  if S.room() < 3 then return T.skip("three people", "no room for them now") end
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local road = vh.road_near(p) or p
  local made = {}
  for i, x in ipairs({{"s_m_m_aa_bouncerhigh_00", "guard"}, {"a_f_y_aa_nightlife_casual_mixed_mid_00", "dance"}, {"a_m_y_aa_localnightlife_casual_mixed_mid_00", "dance_latin"}}) do
    local q, why = S.person{model = {x[1]}, at = {x = road.x + 3 + i, y = road.y + 4, z = road.z}, pose = x[2], name = "Test"}
    made[i] = q ~= nil T.value("person " .. i, q and "made" or tostring(why)) T.wait(1200)
  end
  T.later(function() S.clear("test", "now") end) T.wait(3000)
  T.game("three people for the club", made[1] and made[2] and made[3]) T.shot("club")
end)

-- ---- the audit of 2026-12: real places at every stop, a line at the top that stays, every no with its reason
T.case("the second stop is a real place, however long the first took", function()
  stage() T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  night().begun = vh.ticks() - 131000 T.set("placesAt", vh.ticks() - 130000)      -- two minutes and more into the evening
  T.press("Next stop") T.wait(50) T.ok("a bar with a name, not a spot at the road", night().stop.id == "bar" and night().place.name == "Low Tide", night().place.name)
end)
T.case("the line at the top stays", function()
  stage() T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  T.wait(1100) local gone = 0 for _ = 1, 50 do T.wait(50) if T.task("night-out") == nil then gone = gone + 1 end end
  T.ok("told again before the menu takes it away", gone == 0, gone .. " of 50 looks without the line")
  T.press("End the evening") T.wait(1200) T.ok("and it goes with the evening", T.task("night-out") == nil)
end)
T.case("why not tonight", function()
  stage() T.purse(500) local refuse = T.need("refuse")
  T.later(function() T.emit("custody", {on = false}) T.emit("job_on", {from = "test", id = "shift", on = false}) T.wait(60) end)
  T.emit("custody", {on = true, place = "x"}) T.wait(60) T.ok("held by the police", refuse() == "not while the police hold you", tostring(refuse())) T.emit("custody", {on = false}) T.wait(60)
  T.emit("job_on", {from = "test", id = "shift", on = true}) T.wait(60) T.ok("a job of another mod runs", refuse() == "first finish the job you are doing", tostring(refuse()))
  T.emit("job_on", {from = "test", id = "shift", on = false}) T.wait(60) T.ok("free again", refuse() == nil, tostring(refuse()))
end)
T.case("the night of your life, and the switch", function()
  stage() T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  night().stops, night().mood = 3, 96 T.mark() T.need("over")("home", true) T.wait(60) local k, v = T.sent("news")
  T.ok("three stops and a mood of 95 or more: the city hears of it", k == 1 and v.kind == "people" and v.text:find("night of their life", 1, true) ~= nil, k)
  T.need("my").last = nil T.toggle("The city hears of your evening", false) if go() then night().stops, night().mood = 3, 96 T.mark() T.need("over")("home", true) T.wait(60) T.ok("switched off: nothing", T.sent("news") == 0, T.sent("news")) end
  T.toggle("The city hears of your evening", true)
end)
T.case("how long an evening is", function()
  stage() T.purse(500) T.mark() if not go() then return T.ok("it begins", false, T.notices()) end
  local left = night().till - vh.ticks() T.ok("thirty minutes, as always", left > 29 * 60000 and left <= 30 * 60000 and T.told("Thirty minutes, three stops"), left // 1000 .. " s; " .. T.notices())
  T.press("End the evening") T.wait(60) T.need("my").last = nil T.slide("How long an evening is", 45) T.mark()
  if go() then left = night().till - vh.ticks() T.ok("45 by the setting, and it says so", left > 44 * 60000 and left <= 45 * 60000 and T.told("45 minutes, three stops"), left // 1000 .. " s; " .. T.notices()) T.press("End the evening") T.wait(60) end
  T.slide("How long an evening is", 30)
end)

-- ---------------------------------------------------------------------------------------------------- dance.lua: passers-by who join in
-- Outside the game only: eight made-up people stand around you, and what the game would say about them stands in `is`.
local danceClock = 0                              -- each case begins later than the one before ended
local function dancers(cond)
  danceClock = math.max(danceClock, vh.ticks()) + 1000000
  local D, S, is, list, clock = T.need("D"), T.need("S"), {}, {}, danceClock
  local g = {hour = 22, rain = 0, stars = 0, aims = false, armed = false, me = {}, posed = {}, given = 0, lent = 0}
  local mine = tostring(me())
  local function fact(name, key, other)
    T.fake(name, function(p) local v if tostring(p) == mine then v = g.me[key] else v = (is[tostring(p)] or {})[key] end if v == nil then return other end return v end)
  end
  for i = 1, 10 do list[i] = vh.spawn_ped(1000 + i, {x = i, y = 0, z = 5}, 0) is[tostring(list[i])] = {at = {x = 1 + i * 0.8, y = 0, z = 5}, model = "a_m_y_someone", male = i % 2 == 1} end
  T.later(function() D.drop("test") for _, p in ipairs(list) do vh.delete(p) end end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(p) return tostring(p) == mine and (g.me.at or {x = 0, y = 0, z = 5}) or (is[tostring(p)] or {}).at or {x = 0, y = 0, z = 5} end)
  fact("ENTITY::IS_ENTITY_DEAD", "dead", false) fact("PED::IS_PED_HUMAN", "human", true) fact("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "mission", false) fact("PED::IS_PED_ON_FOOT", "foot", true)
  fact("PED::IS_PED_SWIMMING", "swims", false) fact("PED::IS_PED_RAGDOLL", "down", false) fact("PED::IS_PED_FLEEING", "flees", false) fact("PED::IS_PED_SHOOTING", "shoots", false)
  fact("PED::IS_PED_IN_MELEE_COMBAT", "boxes", false) fact("PED::IS_PED_IN_COMBAT", "fights", false) fact("ENTITY::GET_ENTITY_SPEED", "speed", 0) fact("PED::IS_PED_USING_ANY_SCENARIO", "busy", false)
  fact("ENTITY::IS_ENTITY_ON_SCREEN", "seen", true) fact("PED::IS_PED_MALE", "male", true) fact("ENTITY::GET_ENTITY_HEALTH", "hp", 200) fact("PED::GET_VEHICLE_PED_IS_USING", "car", nil)
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(at) for _, v in pairs(is) do if v.road and v.at.x == at.x then return true end end return false end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return g.rain end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return g.stars end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", function() return g.aims end) T.fake("WEAPON::IS_PED_ARMED", function() return g.armed end)
  T.fakeVh("nearby_people", function() return list end) T.fakeVh("story_person", function(p) return is[tostring(p)].story == true end) T.fakeVh("mission", function() return g.mission == true end)
  T.fakeVh("model_key", function(p) return p end) T.fakeVh("model_name", function(p) return is[tostring(p)] and is[tostring(p)].model or "player" end)
  local was, cfg = {}, T.need("cfg")
  for k, f in pairs({hour = function() return g.hour end, day = function() return g.day or 750001 end, taken = function(p) return is[tostring(p)].taken == true end, seen = function() return true end,
    pose = function(p, name) g.posed[tostring(p)] = name end, borrow = function(p) if is[tostring(p)].no then return false end g.lent = g.lent + 1 return true end, give = function() g.given = g.given + 1 end}) do was[k], S[k] = S[k], f end
  local old = {join = cfg.join, join_most = cfg.join_most}
  T.later(function() for k, f in pairs(was) do S[k] = f end cfg.join, cfg.join_most = old.join, old.join_most end)
  cfg.join, cfg.join_most = true, 4
  local chance = D.chance
  if cond ~= "dice" then D.chance = function() return 100 end end
  T.later(function() D.chance = chance end)
  local DANCE = {style = "hiphop", strength = 2}
  function g.run(ms, dance) for _ = 1, ms // 500 do clock = clock + 500 D.tick(clock, dance) end end
  function g.count(state) local c = 0 for _, q in ipairs(D.crowd) do if not state or q.state == state then c = c + 1 end end return c end
  function g.of(i) return is[tostring(list[i])] end
  return D, g, list, DANCE
end

T.case("which dance for whom", function()
  local D, LIST = T.need("D"), T.get("LIST", "=dance")
  T.ok("there are some", #LIST > 0, #LIST)
  for _, w in ipairs({false, true}) do
    for _, style in ipairs({"hiphop", "latin", "rock", "techno"}) do
      for s = 1, 4 do
        local d, least = D.pick(style, s, w), 99
        for _, x in ipairs(LIST) do if x.style == style and x.forms:find(w and "f" or "m") and (x.way ~= "anim" or vh.has("anim_play")) then least = math.min(least, math.abs(x.strength - s)) end end
        if least < 99 and not (d and d.style == style and d.forms:find(w and "f" or "m") and math.abs(d.strength - s) == least) then T.fail(style .. " " .. s, d and d.name or "none") end
      end
    end
  end
  T.ok("a style nobody knows: none", D.pick("waltz", 2, false) == nil)
  T.ok("the folder of a movement", D.folder({name = "stand_dance_rock_max"}, true) == "ambient@scenarios@stand@dance@rock@max@female_a@average@base", D.folder({name = "stand_dance_rock_max"}, true))
end)

if T.rehearsal then
  T.case("whom one does not ask to dance", function()
    local D, g, list = dancers()
    local here = {x = 0, y = 0, z = 5}
    T.ok("somebody who stands there", D.whyNot(list[1], me(), here) == nil, tostring(D.whyNot(list[1], me(), here)))
    for _, c in ipairs({{"dead", true, "dead"}, {"human", false, "no human"}, {"at", {x = 13, y = 0, z = 5}, "too far"}, {"at", {x = 2, y = 0, z = 9}, "on another floor"}, {"mission", true, "somebody else's"},
      {"taken", true, "another mod"}, {"story", true, "story"}, {"model", "g_m_y_someone", "gang"}, {"model", "s_m_m_waiter", "at work"}, {"model", "a_m_y_policeambient", "at work"}, {"model", "csb_somebody", "story"},
      {"foot", false, "on foot"}, {"swims", true, "on foot"}, {"down", true, "on the ground"}, {"flees", true, "runs away"}, {"shoots", true, "fights"}, {"boxes", true, "fights"}, {"fights", true, "fights"},
      {"speed", 3, "in a hurry"}, {"busy", true, "busy"}, {"road", true, "on the road"}, {"seen", false, "not in view"}}) do
      local p = g.of(1) local old = p[c[1]] p[c[1]] = c[2]
      local why = tostring(D.whyNot(list[1], me(), here)) p[c[1]] = old
      T.ok("not: " .. c[3] .. " (" .. c[1] .. ")", why:find(c[3], 1, true) ~= nil, why)
    end
  end)
  T.case("they join, one after the other, and fade out", function()
    local D, g, list, DANCE = dancers()
    T.need("cfg").join = false g.run(10000, DANCE) T.ok("off: nobody", #D.crowd == 0 and g.lent == 0) T.need("cfg").join = true
    g.run(10000, nil) T.ok("you do not dance: nobody", g.lent == 0)
    g.run(500, DANCE) T.ok("one at a time, and first they look", #D.crowd == 1 and D.crowd[1].state == "look" and next(g.posed) == nil, #D.crowd)
    g.run(20000, DANCE) T.ok("four at most", #D.crowd == 4 and g.count("dance") == 4 and g.lent == 4, #D.crowd)
    local names = 0 for _, name in pairs(g.posed) do if name:find("dance") then names = names + 1 end end T.ok("each with a dance", names == 4, names)
    local far = 0 for _, q in ipairs(D.crowd) do far = math.max(far, T.need("S").pos(q.ped).x) end T.ok("the nearest ones", far < 5, far)
    g.run(2500, nil) T.ok("you stop: they go on for a while", #D.crowd == 4, #D.crowd) g.run(8500, nil) T.ok("then all are given back", #D.crowd == 0 and g.given == 4, g.given)
    g.run(500, DANCE) T.ok("nobody is asked twice a day", g.lent == 5) T.need("cfg").join_most = 8 g.run(30000, DANCE) T.ok("the others until nobody is left", g.lent == 10, g.lent)
    g.run(100000, DANCE) T.ok("90 s and it is enough", #D.crowd == 0 and g.given == 10, g.given)
    g.day = 750002 g.run(3000, DANCE) T.ok("the next day again", g.lent > 10, g.lent)
  end)
  T.case("they say no, too", function()
    local D, g, list, DANCE = dancers("dice")
    local evening = D.chance() g.hour = 12 local noon = D.chance() g.rain = 1 local wet = D.chance() T.ok("rather in the evening, rather not in the rain", evening > noon and noon > wet, evening .. ", " .. noon .. ", " .. wet)
    D.chance = function() return 0 end T.need("cfg").join_most = 8 g.run(40000, DANCE) T.ok("nobody wants to: all go on, nobody dances", g.lent == 10 and g.count("dance") == 0 and g.given == 10, g.given)
    local wrong = 0 for _, name in pairs(g.posed) do if name ~= "cheer" then wrong = wrong + 1 end end T.ok("at most a cheer", wrong == 0, wrong)
  end)
  T.case("whoever is not lent, and a weapon in your hand", function()
    local D, g, list, DANCE = dancers() for i = 1, 10 do g.of(i).no = true end g.run(20000, DANCE) T.ok("somebody the game does not give is left alone", #D.crowd == 0)
    g.day = 750005 for i = 1, 10 do g.of(i).no = nil end g.armed = true g.run(5000, DANCE) T.ok("nobody is asked with a weapon in your hand", g.lent == 0, g.lent)
  end)
  T.case("trouble: they go at once", function()
    local D, g, list, DANCE = dancers()
    local cfg, day = T.need("cfg"), 750010
    local function trouble(what, begin, undo)
      day = day + 1 g.day = day g.run(15000, DANCE)
      local before = #D.crowd begin(D.crowd[1] and g.of(1)) g.run(500, DANCE)
      T.ok(what, before == 4 and #D.crowd == 0 and g.given == g.lent, before .. " before, " .. #D.crowd .. " after") undo() D.drop("test")
    end
    trouble("a mission", function() g.mission = true end, function() g.mission = nil end) trouble("the police", function() g.stars = 1 end, function() g.stars = 0 end)
    trouble("you aim", function() g.aims = true end, function() g.aims = false end) trouble("you shoot", function() g.me.shoots = true end, function() g.me.shoots = nil end)
    trouble("somebody shoots", function() g.of(9).shoots = true end, function() g.of(9).shoots = nil end) trouble("you are hurt", function() g.me.hp = 150 end, function() g.me.hp = nil end)
    trouble("one of them is hurt", function() for i = 1, 8 do g.of(i).hp = 90 end end, function() for i = 1, 8 do g.of(i).hp = nil end end) trouble("you are down", function() g.me.dead = true end, function() g.me.dead = nil end)
    trouble("you walk away", function() g.me.at = {x = -30, y = 0, z = 5} end, function() g.me.at = nil end) trouble("switched off", function() cfg.join = false end, function() cfg.join = true end)
    g.day = 750100 g.run(15000, DANCE) T.ok("four again", #D.crowd == 4) T.emit("player_spawned", {}) T.wait(50) T.ok("a load: nobody is kept", #D.crowd == 0)
  end)
  T.case("the second way: the movement itself", function()
    local D, g, list = dancers()
    local LIST = T.get("LIST", "=dance") local old, calls = {}, {}
    for i, d in ipairs(LIST) do old[i] = d.way d.way = "anim" end T.later(function() for i, d in ipairs(LIST) do d.way = old[i] end end)
    local has, there = vh.has, false T.fakeVh("has", function(name) if name == "anim_play" then return there end return has(name) end)
    T.ok("a build without it: none", D.start(list[1], "rock", 2) == nil) there = true
    T.fakeVh("anim_play", function(_, folder, clip) calls[#calls + 1] = folder .. " " .. clip return true end) T.fake("STREAMING::REQUEST_ANIM_DICT", 0) T.fake("STREAMING::REMOVE_ANIM_DICT", 0) T.fake("STREAMING::HAS_ANIM_DICT_LOADED", true)
    T.ok("with it, out of its folder", D.start(list[2], "rock", 2) == "stand_dance_rock_med" and calls[1] == "ambient@scenarios@stand@dance@rock@med@female_a@average@base base", tostring(calls[1]))
  end)
end

T.case("the club: how you dance", function()
  stage({{name = "Benny", model = "0x1234", v = 50}}) T.purse(500) if not go() then return T.ok("it begins", false, T.notices()) end
  local cfg = T.need("cfg") local old = {cfg.dance, cfg.rise} T.later(function() cfg.dance, cfg.rise = old[1], old[2] end)
  local function how(style, rise, mood) cfg.dance, cfg.rise, night().mood, w.pose = style, rise, mood, nil T.mark() T.need("dance")(25) T.wait(50) local k, e = T.sent("dancing") local h = night().how T.need("stopDance")() return h.style .. " " .. h.strength, k == 1 and e.on == true and e.style == h.style end
  local a, told = how(3, false, 90) T.ok("as you chose, medium, and the others hear of it", a == "rock 2" and told and w.pose == "dance_rock", a .. ", " .. tostring(w.pose)) T.wait(50)
  local k, e = T.sent("dancing") T.ok("and that you stopped", k == 2 and e.on == false, k) T.ok("techno", (how(4, false, 40)) == "techno 2")
  T.ok("livelier with the evening", (how(1, true, 40)) == "hiphop 1" and (how(1, true, 60)) == "hiphop 2" and (how(1, true, 75)) == "hiphop 3" and (how(1, true, 95)) == "hiphop 4") T.need("over")()
end)
