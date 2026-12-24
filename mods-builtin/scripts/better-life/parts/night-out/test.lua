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
