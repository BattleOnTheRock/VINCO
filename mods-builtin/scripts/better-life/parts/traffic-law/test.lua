-- Test of Traffic rules (docs/mod-tests.md): the limit of the road, every offence, its ticket and who gives it.
-- You sit in a car that exists only here, and the officer beside the road does, too: what the mod asks about them is answered
-- by this test. The six counters of the game show what a case needs.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local RAISE = "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local COUNTER = {wrongway = "PLAYER::_0x7BEA0023BBB4007C", redlight = "PLAYER::_0x1AD78A0216DC5A93", pavement = "PLAYER::_0x67F00F0822E9711A",
                 hitcar = "PLAYER::_0x344BA8917949F47F", hitped = "PLAYER::_0xA165B007F6008060", nearmiss = "PLAYER::_0x2914A92283CD0C67"}
local W                                                      -- the road of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end
local ASK = {
  GET_PED_IN_VEHICLE_SEAT = function() if W.passenger then return as({name = "somebody else"}) end return ME end,
  GET_ENTITY_SPEED = function() return W.speed end,
  _0x0E2EAF351DD42328 = function() return W.road end,
  HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function(e) return not e.blind end,
  GET_ENTITY_HEADING = function() return W.heading or 0 end,
}
local function native(name, ...)
  for i = 1, select("#", ...) do
    local a = select(i, ...)
    if type(a) == "table" and a.who then
      local answer = ASK[name:match("::(.*)")]
      if not answer then T.fail("a question this test does not know", name) return nil end
      return answer(a.who)
    end
  end
  return vh.native(name, ...)
end
local function tick(times) for _ = 1, times or 1 do T.set("nextTick", 0) T.wait(60) end end
local function fresh()                                       -- no ticket so far, the counters were quiet once
  for k, v in pairs({lastTicket = -99999, tickets = 0, economyAt = -99999, nextTell = 0, nextLine = 0, ticks = 0}) do T.set(k, v) end
  T.set("overSince", nil) T.set("recent", {}) T.set("since", {}) T.set("counts", {})
  W.speed, W.stars, W.drunk = 10.0, 0, 0.0
  for k in pairs(COUNTER) do W.ms[k] = 60000 end
  T.purse(5000)
  tick()
  T.mark()
end
local function road(more)
  W = {car = {name = "your car"}, speed = 10.0, road = 13.4, ms = {}, stars = 0, drunk = 0.0, logs = {}, rects = {}, texts = {}, officer = {name = "officer", metres = 30}}
  for k, v in pairs(more or {}) do W[k] = v end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return as(W.car) end)
  T.fake("PED::_GET_PED_DRUNKNESS", function() return W.drunk end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return W.stars end)
  T.fake(RAISE, function(_, n) W.stars = math.max(W.stars, n) end)
  for k, name in pairs(COUNTER) do T.fake(name, function() return W.ms[k] or 60000 end) end
  T.fakeVh("native", native)
  T.fakeVh("nearby_people", function(radius) return W.officer and W.officer.metres <= radius and {as(W.officer)} or {} end)
  T.fakeVh("model_key", function(e) return e.who.model or "s_m_x_vc_policeambient_00" end)
  T.fakeVh("model_name", function(key) return key, "ped" end)
  T.fakeVh("units", function() return W.units or "metric" end)
  T.fakeVh("better", {running = function(id) return id == "police-supremacy" and W.police or false end})
  T.fakeVh("log", function(text) W.logs[#W.logs + 1] = tostring(text) vh.log(text) end)
  T.fakeVh("draw_rect", function(x, y, w, h, colour) W.rects = {x = x, y = y, colour = colour, n = (W.rects.n or 0) + 1} vh.draw_rect(x, y, w, h, colour) end)
  T.fakeVh("draw_text", function(text, ...) W.texts[#W.texts + 1] = text vh.draw_text(text, ...) end)
  T.fakeVh("shown", function(v) return W.dial == true and v == "speed_limit" end)      -- the menu's speedometer with its own sign
  T.keep(T.need("cfg"))
  -- your own points, your mark and the letters on their way come back after the case
  local my, mark, letters = T.need("my"), T.need("style").my, T.need("cameras").letters
  local was, drove, waiting = {}, {}, {}
  for k, v in pairs(my) do was[k] = v end for k, v in pairs(mark) do drove[k] = v end for i, l in ipairs(letters) do waiting[i] = l end
  T.later(function()
    T.need("style").stop(nil)
    for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end vh.store.set("points", my)
    for k in pairs(mark) do mark[k] = nil end for k, v in pairs(drove) do mark[k] = v end T.need("style").save()
    for i = #letters, 1, -1 do letters[i] = nil end for i, l in ipairs(waiting) do letters[i] = l end vh.store.set("letters", letters)
    T.set("asked", nil) T.set("licence", nil) T.set("licenceAt", -99999) T.set("stopKnown", false) T.set("dayDone", nil)
  end)
  for i = #letters, 1, -1 do letters[i] = nil end
  my.points, my.course, my.last = 0, nil, nil
  mark.score, mark.minutes = 70, 0
  T.set("asked", nil) T.set("licenceAt", -99999) T.set("stopKnown", false)
  T.toggle("Write the readings to the log", false)
  T.later(function() fresh() T.set("tickets", 0) end)
  fresh()
end
local function paid() return 5000 - T.purse() end
local function over(ms) T.set("overSince", vh.ticks() - (ms or 3100)) tick() end   -- you have been over the limit that long
local function logged(text) for _, l in ipairs(W.logs) do if l:find(text, 1, true) then return true end end return false end

T.case("the limit of the road", function()
  road()
  for _, r in ipairs({{13.4, "48 kph"}, {22.35, "80 kph"}, {29.06, "105 kph"}}) do
    W.road = r[1] tick()
    T.ok("a road with " .. r[2], T.says("Limit here") == r[2] and T.says("The road's own limit") == r[2], T.says("Limit here"))
  end
  W.units = "imperial" W.road = 13.4 tick()
  T.ok("in miles", T.says("Limit here") == "30 mph", T.says("Limit here"))
  W.units = nil W.road = -1.0 tick()
  T.ok("a road without one: the fixed limit counts", T.says("Limit here") == "90 kph" and T.says("The road's own limit"):find("this road has none", 1, true) ~= nil, T.says("Limit here") .. "; " .. T.says("The road's own limit"))
  W.passenger = true tick()
  T.ok("as a passenger you are not driving", T.says("Limit here") == "you are not driving" and T.says("The road's own limit") == "-", T.says("Limit here"))
  W.passenger, W.car = nil, nil tick()
  T.ok("on foot neither", T.says("Limit here") == "you are not driving", T.says("Limit here"))
end)

T.case("who is police", function()
  road()
  local sees = T.need("copSees")
  for _, name in ipairs({"s_f_x_ca_policeambient_00", "s_m_x_vb_policebeach_00", "s_m_x_vd_policeairporttacticallight_00", "s_m_x_kc_tacticalheavy_00", "s_m_x_aa_armoredswat_00",
                         "s_m_x_aa_lightarmoredswat_00", "ci_up_mmcops_f_00", "ie_copsc_m_01", "cs_deputy_preci", "s_f_m_dirtycops_00"}) do
    W.officer.model = name T.ok(name, sees(ME))
  end
  for _, name in ipairs({"s_f_x_mc_policedispatch_00", "ex_discopa_m_00", "s_m_x_aa_coastguardtacticallight_00", "s_m_x_aa_armoredtruckdriver_00", "cs_fire_marshal", "a_m_y_beach_01", ""}) do
    W.officer.model = name T.ok("not " .. (name ~= "" and name or "a model without a name"), not sees(ME))
  end
  W.officer.model = nil T.ok("the officer again", sees(ME))
  W.officer.blind = true T.ok("who has to see you", not sees(ME))
end)

T.case("a fixed limit", function()
  road()
  T.choose("Limit from", "A fixed limit")
  local bad = {}
  for i, label in ipairs(T.row("Fixed limit").options) do
    T.choose("Fixed limit", i) tick()
    if label:match("/ (.*)") ~= T.says("Limit here") then bad[#bad + 1] = label .. " is " .. T.says("Limit here") end
  end
  T.ok("each step is the limit it names, whatever the road says", #bad == 0, #bad == 0 and "seven steps" or table.concat(bad, "; "))
end)

T.case("speeding", function()
  road()
  W.speed = 14.5 tick()
  T.ok("48 allowed, 52 driven: within the tolerance", T.get("overSince") == nil, "10 % are allowed")
  W.speed = 16.0
  local from = vh.ticks()
  T.till(6000, function() return T.get("tickets") > 0 end)
  local took = vh.ticks() - from
  T.ok("58 for three seconds: a ticket", paid() == 150 and took > 2400 and took < 4500, "$" .. paid() .. " after " .. took .. " ms, " .. T.notices())
  T.ok("it says how fast and what was allowed", T.told("speeding, 58 kph where 48 is the limit. $150"), T.notices())
  T.ok("counted", T.says("Tickets") == "1 this session", T.says("Tickets"))
  over() over()
  T.ok("not another one within a minute", paid() == 150, "$" .. paid())
  fresh() W.speed = 25.0 over()
  T.ok("speeding by far: $400", paid() == 400 and T.told("by far"), T.notices())
  fresh() W.speed = 14.0 T.slide("Tolerance", 0) over()
  T.ok("without tolerance 50 are too much", paid() == 150, "$" .. paid())
  fresh() W.speed = 16.0 T.slide("Tolerance", 30) tick()
  T.ok("with 30 % 58 are fine", T.get("overSince") == nil, "62 are allowed")
end)

T.case("every offence and its price", function()
  road()
  for _, o in ipairs({{"wrongway", "Against the traffic", 200, 2, "against the traffic", 3000}, {"redlight", "A red light", 250, 3, "a red light", 0}, {"pavement", "On the pavement", 150, 2, "on the pavement", 2000},
                      {"hitcar", "Hitting a vehicle", 250, 3, "hitting another vehicle", 0}, {"hitped", "Hitting a person", 500, 6, "hitting a person", 0}}) do
    fresh() W.ms[o[1]] = 100 tick()
    if o[6] > 0 then
      T.ok(o[2] .. ": a moment does not count", paid() == 0, "$" .. paid() .. " at once")
      T.get("since")[o[1]] = vh.ticks() - o[6] - 100 tick()
    end
    T.ok(o[2] .. ": $" .. o[3], paid() == o[3] and T.told(o[5]), "$" .. paid() .. ", " .. T.notices())
    T.ok(o[2] .. ": counted", T.says("Counted this session"):find(o[2]:lower() .. " 1", 1, true) ~= nil, T.says("Counted this session"))
    T.toggle(o[2], false) fresh() W.ms[o[1]] = 100 tick()
    if o[6] > 0 then T.get("since")[o[1]] = vh.ticks() - o[6] - 100 tick() end
    T.ok(o[2] .. ": switched off", paid() == 0, "$" .. paid())
  end
  fresh() W.ms.nearmiss = 100 tick(2)
  T.ok("a near miss is only counted", paid() == 0 and T.says("Counted this session"):find("near miss", 1, true) ~= nil, T.says("Counted this session"))
  fresh() W.speed = 2.0 W.ms.redlight = 100 tick(2)
  T.ok("standing at the light is no offence", paid() == 0, "$" .. paid())
end)

T.case("driving drunk", function()
  road()
  W.drunk = .39 tick(2)
  T.ok("just under what the game calls drunk", paid() == 0, "$" .. paid())
  W.drunk = .4 tick(2)
  T.ok("drunk: $600", paid() == 600 and T.told("driving drunk"), T.notices())
  T.toggle("Driving drunk", false) fresh() W.drunk = .8 tick(2)
  T.ok("switched off", paid() == 0, "$" .. paid())
end)

T.case("an officer has to see it", function()
  road()
  for _, o in ipairs({{"nobody there", function() W.officer = nil end}, {"behind a wall", function() W.officer = {name = "officer", metres = 30, blind = true} end}, {"60 m away", function() W.officer = {name = "officer", metres = 60} end},
                      {"only a passer-by", function() W.officer = {name = "somebody", metres = 10, model = "a_m_y_someone"} end}}) do
    fresh() o[2]() W.speed = 25.0 over()
    T.ok(o[1] .. ": no ticket", paid() == 0 and T.says("Tickets") == "0 this session", T.says("Tickets"))
  end
  W.officer = {name = "officer", metres = 50} fresh() W.speed = 25.0 over()
  T.ok("50 m away he sees it", paid() == 400, "$" .. paid())
  fresh() W.speed, W.stars = 25.0, 1 over()
  T.ok("with a star they have other things to do", paid() == 0, "$" .. paid())
end)

T.case("double, then a star", function()
  road()
  local function again() T.set("lastTicket", -99999) T.mark() W.speed = 16.0 over() end
  again() T.ok("the first: $150", paid() == 150, "$" .. paid())
  again() T.ok("the second in ten minutes: double", paid() == 450, "$" .. paid())
  again() T.ok("the third: a star, no money", paid() == 450 and W.stars == 1 and T.told("for the third time"), W.stars .. " star, " .. T.notices())
  W.stars = 0
  for i in ipairs(T.get("recent")) do T.get("recent")[i] = vh.ticks() - 601000 end
  again() T.ok("ten minutes later it begins again", paid() == 600 and W.stars == 0, "$" .. paid())
  fresh() T.purse(100) W.speed = 16.0 over()
  T.ok("$100 on you: they can't be paid, a star", T.purse() == 100 and W.stars == 1 and T.told("can't pay"), T.notices())
end)

T.case("with Economy", function()
  road()
  T.emit("economy", {owe = 0}) T.wait(60) W.speed = 25.0 over()
  local bills, bill = T.sent("bill")
  local _, points = T.sent("points")
  T.ok("a bill of $400 and four points, the wallet is left alone", bills == 1 and bill.amount == 400 and bill.kind == "fine" and points and points.points == 4 and paid() == 0, bill and "$" .. bill.amount .. ", " .. T.notices() or "no bill")
end)

T.case("with Police Supremacy", function()
  road({police = true})
  T.ok("the page says who deals with it", T.says("Who deals with it") == "Police Supremacy pulls you over", T.says("Who deals with it"))
  T.set("nextTell", 0) T.mark() W.ms.redlight = 100 W.speed = 25.0 over()
  local _, limit = T.sent("road_limit")
  T.near("it hears the limit with the tolerance", limit and limit.limit, 14.74, .01)
  local _, what = T.sent("traffic_offence")
  T.ok("and the offence", what and what.what == "redlight", what and tostring(what.what) or "nothing")
  tick(6)
  T.ok("once a second, not each time", T.sent("road_limit") <= 2, T.sent("road_limit") .. " times")
  T.ok("no ticket of its own", paid() == 0 and T.says("Tickets") == "0 this session", T.says("Tickets"))
  W.police, W.speed = false, 10.0 tick()
  T.ok("without it the ticket is from here", T.says("Who deals with it") == "a ticket from this part" and paid() == 250, "$" .. paid())
end)

T.case("the limit is told without the police, too", function()
  road()
  T.set("nextTell", 0) T.mark() W.ms.redlight = 100 W.speed = 25.0 over()
  local times, limit = T.sent("road_limit")
  T.near("others hear the limit with the tolerance", limit and limit.limit, 14.74, .01)
  T.ok("once a second at most", times >= 1 and times <= 6, times .. " times")
  T.ok("but no offence for officers who are not there", T.sent("traffic_offence") == 0)
  T.ok("the ticket is still from here", T.says("Who deals with it") == "a ticket from this part" and paid() > 0, "$" .. paid())
  W.car = nil tick() T.mark() tick(4)
  T.ok("on foot nothing is told", T.sent("road_limit") == 0, T.sent("road_limit") .. " times")
end)

T.case("a counter that never was quiet", function()
  road()
  T.need("quiet").redlight = nil
  W.ms.redlight = 100 tick(3)
  T.ok("is not believed", paid() == 0, "$" .. paid())
  W.ms.redlight = 60000 tick() W.ms.redlight = 100 tick()
  T.ok("until it was quiet once", paid() == 250, "$" .. paid())
end)

T.case("the sign", function()
  road()
  W.speed = 12.0 tick()
  T.ok("it shows the limit", W.texts[#W.texts] == "48" and W.texts[#W.texts - 1] == "LIMIT" and W.rects.colour == 0x101418C8, tostring(W.texts[#W.texts]))
  W.speed = 20.0 tick()
  T.ok("red while you are over it", W.rects.colour == 0xB02020E0, string.format("0x%08X", W.rects.colour))
  T.shot("limit-sign")
  local spots = {}
  for i, name in ipairs(T.row("Where").options) do
    T.choose("Where", i) T.wait(120)
    spots[i] = (W.rects.x > .5 and "right" or "left") .. (W.rects.y < .4 and " top" or " bottom")
    T.ok(name, name:lower():find(spots[i]:match(" (.*)"), 1, true) ~= nil and name:lower():find(spots[i]:match("^%a+"), 1, true) ~= nil, spots[i])
  end
  T.toggle("Show the limit while driving", false) T.wait(120)
  local n = W.rects.n T.wait(200)
  T.ok("switched off: gone", W.rects.n == n, W.rects.n - n .. " times drawn")
  T.toggle("Show the limit while driving", true) W.dial = true n = W.rects.n T.wait(200)
  T.ok("the menu's speedometer has the sign: never two", W.rects.n == n, W.rects.n - n .. " times drawn") W.dial = nil
  W.car = nil tick() n = W.rects.n T.wait(200)
  T.ok("on foot: gone", W.rects.n == n, W.rects.n - n .. " times drawn")
end)

T.case("the readings in the log", function()
  road()
  tick(2)
  T.ok("off: silent", not logged("road limit"), #W.logs .. " lines")
  T.toggle("Write the readings to the log", true) T.set("nextLine", 0) tick(3)
  local n = 0
  for _, l in ipairs(W.logs) do if l:find("road limit 13.4 m/s", 1, true) then n = n + 1 end end
  T.ok("one line in 30 seconds", n == 1, n .. " lines")
  W.ms.redlight = 100 tick()
  T.ok("and one for a counter that fires", logged("'A red light' fired"), W.logs[#W.logs])
end)

-- ---------------------------------------------------------------------------------------------------- since 0.4: cameras, points, the course
local clock
local function days()                                        -- a clock of the test's own
  clock = {d = 5, h = 12, m = 0}
  T.fake("CLOCK::GET_CLOCK_YEAR", 2030) T.fake("CLOCK::GET_CLOCK_MONTH", 4)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return clock.m end)
  T.set("dayDone", nil)
end
local function at(p) T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = p.x, y = p.y, z = p.z} end) end

T.case("a speed camera, and its letter", function()
  road() days() W.officer = nil
  T.fakeVh("road_near", function(p) return {x = p.x + 20, y = p.y, z = p.z}, 0 end)
  local cams = T.need("cameras")
  cams.today(T.need("S").day())
  local fixed, moving = cams.count()
  T.ok("30 that stay and three of today", fixed == 30 and moving == 3, fixed .. " and " .. moving)
  local c = cams.list[1] c.at, c.next = nil, nil
  T.later(function() for _, x in ipairs(cams.list) do x.at, x.next = nil, nil end end)
  at{x = c.x + 20, y = c.y + 5, z = c.z}
  W.speed = 14.7 tick()
  T.ok("just under what is allowed: nothing", #cams.letters == 0, "14.7 of 14.74 m/s")
  c.next = nil W.speed = 14.8 tick()
  T.ok("just over it: a flash and a letter on its way", #cams.letters == 1 and T.says("Letters on their way") == "1" and cams.flash(), #cams.letters)
  T.shot("flash")
  tick(3) T.ok("once each time you pass", #cams.letters == 1, #cams.letters)
  T.ok("it costs nothing yet", paid() == 0 and T.sent("offence") == 0, "$" .. paid())
  T.purse(5000, 5000) W.speed = 10.0 clock.h, clock.m = 13, 30 T.wait(1200)
  T.ok("90 minutes later: not yet", T.sent("mail") == 0)
  clock.m = 45 T.wait(1200)
  local n, mail = T.sent("mail") local _, o = T.sent("offence")
  T.ok("then the letter", n == 1 and mail.subject == "Speed camera" and mail.text:find("53 kph where 48 is the limit", 1, true) ~= nil and mail.text:find("$150", 1, true) ~= nil, mail and mail.text)
  T.ok("paid from the account", select(2, T.purse()) == 4850 and paid() == 0, "$" .. select(2, T.purse()))
  T.ok("an offence seen by a camera, with your photo by day", o and o.seen == "camera" and o.photo == true and o.evidence == 60 and o.fine == 150 and o.grade == 1, o and o.what)
  T.ok("three points", T.says("Your points") == "3" and select(2, T.sent("licence_set")).points == 3, T.says("Your points"))
  T.toggle("Speed cameras", false) c.next = nil W.speed = 25.0 tick()
  T.ok("switched off: no flash", #cams.letters == 0, #cams.letters)
end)

T.case("a camera by night, by far, with bills, and in a mission", function()
  road() days() W.officer = nil clock.h = 23
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
  local cams = T.need("cameras") local c = cams.list[2] c.at, c.next = nil, nil
  T.later(function() for _, x in ipairs(cams.list) do x.at, x.next = nil, nil end end)
  at(c)
  local mission = true T.fakeVh("mission", function() return mission end)
  W.speed = 25.0 tick() T.ok("in a mission nothing", #cams.letters == 0, #cams.letters)
  mission = false tick() T.ok("by far", #cams.letters == 1 and cams.letters[1].what == "fast" and cams.letters[1].photo == nil, #cams.letters)
  W.speed = 0 clock.d, clock.h = 6, 2 T.emit("economy", {owe = 0, points = 7}) T.wait(1200)
  local n, bill = T.sent("bill") T.ok("a bill of $400", n == 1 and bill.amount == 400 and bill.from == "Traffic office", bill and bill.amount)
  T.ok("the points of Economy are shown", T.says("Your points") == "7", T.says("Your points"))
  T.ok("no face on it at night", select(2, T.sent("offence")).photo == nil)
  local a = {} for i = 31, 33 do a[i] = cams.list[i].x end
  cams.today(1) cams.today(T.need("S").day())
  T.ok("the moving ones are the same all day", cams.list[31].x == a[31] and cams.list[33].x == a[33])
  cams.today(T.need("S").day() + 1) T.ok("and others tomorrow", cams.list[31].x ~= a[31] or cams.list[32].x ~= a[32])
end)

T.case("points go again", function()
  road() days()
  local my = T.need("my")
  my.points = 5 T.wait(1200) T.mark()
  clock.d = clock.d + 6 T.wait(1200) T.ok("six days: not yet", T.says("Your points") == "5" and T.says("Without an offence") == "6 of 7 days", T.says("Without an offence"))
  clock.d = clock.d + 1 T.wait(1200)
  local n, v = T.sent("points_gone") T.ok("seven clean days: three less", n == 1 and v.points == 3 and T.says("Your points") == "2", T.says("Your points"))
  clock.d = clock.d + 3 T.wait(1200) W.speed = 25.0 over()
  T.ok("an offence starts it anew", T.says("Without an offence") == "0 of 7 days", T.says("Without an offence"))
end)

local function exercise(p) return T.get("style").course() and T.get("style").course().no == p end
T.case("the course, passed", function()
  road() W.officer = nil
  local p = {x = 0, y = 0, z = 0} at(p)
  T.need("my").points = 6
  T.press("Start the driving course ($300)") T.wait(60) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 300, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.ok("$300, and the first exercise", paid() == 300 and exercise(1), "$" .. paid())
  local D = T.need("style")
  W.speed = 14.0 tick() D.course().fast = vh.ticks() - 2600 tick()
  T.ok("the word", D.course().go ~= nil and T.told("stop now"), T.notices())
  T.shot("course") p.y = 20 W.speed = 0.0 tick()
  T.ok("20 m from 14 m/s is enough", exercise(2), T.notices())
  W.speed = 12.0 D.course().held = 39.98 tick(2)
  T.ok("40 seconds at the limit", exercise(3), T.notices())
  W.speed = 0.0 tick() p.y = p.y - 6 W.speed = 2.0 tick() T.ok("six metres back: not yet", exercise(3))
  p.y = p.y - 6.5 tick()
  local n, v = T.sent("points_gone")
  T.ok("passed: four points less", D.course() == nil and n == 1 and v.points == 4 and T.says("Your points") == "2", T.says("Your points"))
end)

T.case("the course, failed and left", function()
  road() W.officer = nil
  local p = {x = 0, y = 0, z = 0} at(p)
  local D = T.need("style")
  T.press("Start the driving course ($300)") T.wait(60)
  for i = 1, 3 do
    W.speed = 14.0 tick() D.course().fast = vh.ticks() - 2600 tick()
    p.y = p.y + 60 W.speed = 0.0 tick()
    T.ok("60 m to stop: mistake " .. i, i < 3 and D.course() and D.course().mistakes == i or i == 3 and D.course() == nil, T.notices())
  end
  T.ok("three and it is failed: no points go", T.sent("points_gone") == 0 and T.sent("course_done") == 0)
  T.press("Try it: the course without fee and points") T.wait(60)
  T.ok("a trial costs nothing", paid() == 300 and exercise(1), "$" .. paid())
  D.course().no = 3 W.speed, W.heading = 0.0, 0 tick() W.heading = math.rad(20) W.speed = 2.0 tick()
  T.ok("backwards and not straight: a mistake", D.course().mistakes == 1, T.notices())
  T.press("Leave the driving course") T.wait(60) T.ok("left at once", D.course() == nil)
  T.emit("verdict", {id = "x", what = "speeding", result = "course", sum = 0, days = 5}) T.wait(60)
  T.ok("the court ordered one", T.says("Driving course"):find("ordered by the court", 1, true) ~= nil, T.says("Driving course"))
  T.press("Start the driving course ($300)") T.wait(60) T.ok("which is free", paid() == 300 and exercise(1), "$" .. paid())
  T.emit("player_spawned", {}) T.wait(60) T.ok("a load ends it", D.course() == nil and T.need("my").course ~= nil)
  W.car = nil tick() T.press("Start the driving course ($300)") T.ok("not on foot", D.course() == nil and T.told("sit at the wheel"), T.notices())
end)

T.case("how you drive, after ten minutes", function()
  road()
  local D = T.need("style")
  D.rest() for i = 1, 1200 do D.tick(vh.ticks(), .5, 12.0, false) end
  T.ok("ten clean minutes: 80", math.abs(D.my.score - 80) < .01 and math.abs(D.my.minutes - 10) < .01 and D.word() == "careful" and D.factor() == .8, D.my.score)
  for _ = 1, 10 do D.tick(vh.ticks(), .5, 20.0, true) end T.near("five seconds too fast: 2 less", D.my.score, 78, .01)
  D.rest() W.ms.nearmiss = 100 tick() T.near("a near miss: 1.5 less", D.my.score, 76.5, .3)
  D.rest() D.tick(vh.ticks(), .5, 20.0, false) D.tick(vh.ticks(), .5, 10.0, false) T.near("hard braking: half a point", D.my.score, 76, .3)
  D.down("hitped", 9) T.ok("never under 0", D.my.score == 0 and D.word() == "a danger to others", D.my.score)
  T.mark() D.tick(vh.ticks() + 20000, .1, 12.0, false) local n, v = T.sent("driving_style") T.ok("others hear it", n == 1 and v.score == 0, n)
  T.set("told", 0, "=style")
end)

T.case("Traffic stop comes to the window", function()
  road() T.fakeVh("better", {running = function(id) return id == "traffic-stop" end})
  W.speed = 25.0 over()
  local n, a = T.sent("stop_ask")
  T.ok("it is asked first", n == 1 and a.key == "fast" and a.fine == 400 and a.grade == 2 and paid() == 0, a and a.what)
  T.emit("stop_state", {id = a.id, state = "coming"}) T.wait(1500) tick()
  T.ok("it comes: no ticket from here", paid() == 0 and T.sent("offence") == 0)
  T.emit("stop_state", {id = a.id, state = "over", result = "ticket"}) T.wait(60)
  T.ok("over: counted, nothing charged twice", paid() == 0 and T.says("Tickets") == "1 this session" and T.sent("points") == 0, T.says("Tickets"))
  fresh() T.set("asked", nil) W.speed = 25.0 over()
  local _, b = T.sent("stop_ask") T.emit("stop_state", {id = b.id, state = "none"}) T.wait(60) tick()
  T.ok("it has no time: the ticket as before", paid() == 400, "$" .. paid())
  fresh() W.speed = 25.0 over() T.wait(1100) tick() T.ok("no answer in a second: the same", paid() == 400, "$" .. paid())
  fresh() W.speed = 25.0 over() local _, c = T.sent("stop_ask")
  T.emit("stop_state", {id = c.id, state = "over", result = "fled"}) T.wait(1700) T.ok("you drove off: a star", W.stars == 1 and paid() == 0, W.stars)
end)

T.case("without a valid licence", function()
  road()
  T.emit("licence", {kinds = {car = "suspended"}, points = 9}) T.wait(60) W.speed = 25.0 over()
  T.ok("$300 more, and the record says it", paid() == 700 and T.told("no valid licence") and select(2, T.sent("offence")).what:find("no valid licence", 1, true) ~= nil, "$" .. paid())
  fresh() T.emit("licence", {kinds = {car = "valid"}, points = 9}) T.wait(60) W.speed = 25.0 over()
  T.ok("with one: as always", paid() == 400 and T.says("Your points") == "9", "$" .. paid())
end)

T.case("with the part Licence: forged cards, points, courses", function()
  road() days()
  T.emit("licence", {kinds = {car = "none"}, forged = {car = true}, points = 9}) T.wait(60) W.speed = 25.0 over()
  T.ok("a forged card looks valid", paid() == 400 and not T.told("no valid licence"), "$" .. paid())
  fresh() T.emit("licence", {kinds = {car = "none"}, forged = {car = false}, points = 9}) T.wait(60) W.speed = 25.0 over()
  T.ok("none and nothing forged: $300 more", paid() == 700, "$" .. paid())
  for _, l in ipairs({{"suspended"}, {"expired"}, {"none", "lost"}}) do
    fresh() T.emit("licence", {kinds = {car = l[1]}, forged = {car = true}, card = l[2], points = 9}) T.wait(60) W.speed = 25.0 over()
    T.ok(l[1] .. (l[2] and ", card " .. l[2] or "") .. ": the forged card does not help", paid() == 700, "$" .. paid())
  end
  local my = T.need("my") W.speed = 0.0 my.points = 5 T.wait(1200) T.mark()
  clock.d = clock.d + 7 T.emit("licence", {kinds = {car = "valid"}, points = 9}) T.wait(1200)
  T.ok("seven clean days: that part takes them off, not both", T.sent("points_gone") == 0 and my.points == 2 and not T.told("seven days without"), T.sent("points_gone") .. " sent, " .. my.points .. " of our own")
  T.emit("verdict", {id = "x", what = "speeding", result = "course", sum = 0, days = 5}) T.wait(60)
  T.emit("course_done", {from = "licence", points = 4}) T.wait(60)
  T.ok("the course of the driving school settles the court", my.course == nil and T.sent("points_gone") == 0, T.says("Driving course"))
  clock.d = clock.d + 6 T.wait(1200) T.ok("and no fine for it later", not T.told("did not take the course"), T.notices())
end)

T.case("turning without an indicator", function()
  road() T.toggle("Turning without an indicator", true)
  local function bend() W.heading = 0 tick() W.heading = math.rad(40) tick() W.heading = math.rad(75) tick() end
  bend() T.ok("nobody tells what blinks: it does not count", paid() == 0, "$" .. paid())
  T.emit("indicators", {side = "left"}) T.wait(60) bend() T.ok("blinking: fine", paid() == 0, "$" .. paid())
  T.emit("indicators", {}) T.wait(60) T.set("turnFrom", nil) bend() T.ok("dark: $50", paid() == 50 and T.told("turning without an indicator"), "$" .. paid())
end)

T.case("a new start", function()
  road()
  W.speed = 16.0 tick()
  T.ok("over the limit", T.get("overSince") ~= nil, "since now")
  T.set("overSince", vh.ticks() - 9000)
  local car = W.car W.car = nil tick() W.car = car tick()
  T.ok("out of the car and in again: the three seconds begin anew", paid() == 0 and vh.ticks() - (T.get("overSince") or 0) < 1000, "$" .. paid())
  W.car = nil T.emit("player_spawned", {}) T.wait(60)
  T.ok("a load forgets it", T.get("overSince") == nil, "no ticket for what was before")
end)

T.case("the game's own counters", function()
  local player, all, quiet = vh.native("PLAYER::GET_PLAYER_INDEX"), {}, true
  for k, name in pairs(COUNTER) do
    local v = vh.native(name, player)
    all[#all + 1] = k .. " " .. tostring(v)
    if type(v) ~= "number" or v >= 0 and v < 1000 then quiet = false end
  end
  table.sort(all)
  -- one that is not quiet is not believed until it was (see above), so it is no failure, but worth a look
  if quiet or T.rehearsal then T.game("on foot all six are quiet", quiet, table.concat(all, ", ")) else T.look("on foot not all six are quiet", table.concat(all, ", ")) end
end)
