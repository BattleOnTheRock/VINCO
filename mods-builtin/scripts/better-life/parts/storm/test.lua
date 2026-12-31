-- Test of Storm season (docs/mod-tests.md): with staged weather every step from the warning to the bill, the height of the damage,
-- the windows at the door, the three call-outs, the cleaning, and that nothing happens under a clear sky. The weather is never set.
local s
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function person()                            -- somebody to send about; the player's own body when the game makes none
  local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 4, z = 0})
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), at, 0)
  if e then T.later(function() vh.delete(e) end) end
  return e or me()
end
local function begin()
  while T.panel() do T.answer(nil, "closed") end
  local w = {now = "Clear sky", next = "Clear sky", me = {x = 0, y = 0, z = 0}, day = 100}
  s = w
  for name, v in pairs({st = {secured = {}, damage = {}}, places = {}, seenWeather = {}}) do local was = T.need(name) T.set(name, v) T.later(function() T.set(name, was) T.need("save")() end) end
  for _, name in ipairs({"drill", "job", "work", "near", "lastAt", "economyAt", "dice"}) do local was = T.get(name) T.later(function() T.set(name, was) end) end
  T.later(function() T.need("letGo")() end)
  T.set("drill", nil) T.set("economyAt", -1e9) T.set("dice", function(k) return k and 1 or 0.5 end)
  local S, cfg = T.need("S"), T.need("cfg")
  local function is(name, fn) local was = S[name] S[name] = fn T.later(function() S[name] = was end) end
  is("day", function() return w.day end) is("area", function() return "Testville" end) is("cost", function(v) return math.floor(v + .5) end) is("wage", function(v) return v end)
  is("pos", function(e) if e ~= me() and w.q then return w.q end return w.me end) is("far", function(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end)
  is("free", function() return not w.mission end) is("mayCall", function() return w.calls == true end) is("car", function() return nil end) is("called", function() w.told = true end)
  is("pose", function(_, name) w.pose = name end) is("still", function() end) is("seen", function() return false end) is("passer", function() return 1 end) is("room", function() return w.full and 0 or 3 end)
  is("offer", function(q, text, fn) w.offer = fn and {text = text, fn = function() fn(q) end} or nil end)
  is("leave", function(q, why) q.over = true w.left = why end)
  is("person", function(o) local q = {ped = person(), o = o} w.person = q w.offer = {text = o.text, fn = function() o.on_use(q) end} return q end)
  for _, id in ipairs({"dark", "things"}) do local was = cfg[id] cfg[id] = false T.later(function() cfg[id] = was end) end
  for _, id in ipairs({"on", "from", "warn", "damage", "calls"}) do local was = cfg[id] T.later(function() cfg[id] = was end) if id == "from" then cfg[id] = 2 else cfg[id] = true end end
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("paused", function() return false end) T.fakeVh("translate", function(text) return text end)
  T.fakeVh("weather", function() return nil end) T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", function() return 1 end) T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", function() return 2 end)
  T.fakeVh("weather_name", function(h) return h == 1 and w.now or w.next end)
  T.fakeVh("prompt", function(o) w.id = (w.id or 0) + 1 w.prompt = o return w.id end) T.fakeVh("note_close", function() w.prompt = nil return true end)
  T.fakeVh("marker_add", function() return 1 end) T.fakeVh("marker_add_for", function() return 2 end) T.fakeVh("marker_remove", function() return true end)
  T.fakeVh("nearby_people", function() return {} end) T.fakeVh("road_near", function(v) return v end) T.fake("TASK::TASK_GO_TO_ENTITY", nil)
  T.mark()
  return w
end
local function look(minutes) if minutes then T.set("lastAt", vh.ticks() - minutes * 60000) end T.need("look")() end
local function home(name, x) T.need("places")[name] = {name = name, x = x or 0, y = 0, z = 0, from = "Test"} end      -- not from Homes: its own answer would take them away
local function works() local w = T.get("work") if not w then return false end w.at = -1e9 T.need("workTick")() return true end
local function storm(minutes)                      -- a storm that has raged for so long
  s.now = "Thunderstorm" look() look(1) look(1) T.wait(50)
  for _ = 1, minutes do look(1) end
end
local function calm() s.now, s.next = "Clear sky", "Clear sky" look(1) look(1) end
local function phase() return T.need("st").phase end

T.case("a clear sky: nothing at all", function()
  if not begin() then return end
  home("My flat") for _ = 1, 5 do look(1) end T.wait(1700)
  T.ok("no warning, no damage, nobody calls", phase() == nil and T.sent("news") == 0 and #T.need("st").damage == 0 and not s.person, tostring(phase()))
  s.now = "Shower" look(1) T.ok("a shower is no storm", phase() == nil) s.now = "Heavy rain" look(1) T.ok("nor is heavy rain", phase() == nil)
  T.need("cfg").from = 1 look(1) T.ok("unless you want it", phase() == "warned") T.need("st").phase = nil T.need("cfg").from = 2
  s.now, s.mission = "Thunderstorm", true look(1) T.ok("not during a mission", phase() == nil) s.mission, s.now = false, "Mission weather" look(1) T.ok("nor in the weather of one", phase() == nil)
  T.need("cfg").on, s.now = false, "Hurricane" look(1) T.ok("switched off", phase() == nil)
end)
T.case("how bad a weather is", function()
  if not begin() then return end
  for name, level in pairs({["Hurricane"] = 3, ["Tropical storm"] = 3, ["Thunderstorm"] = 2, ["Thunder and lightning"] = 2, ["Hail"] = 2, ["Sandstorm"] = 2, ["Heavy rain"] = 1, ["Heavy showers"] = 1, ["Rain"] = 0, ["Clear sky"] = 0, ["Mission weather"] = 0}) do
    T.ok(name .. " " .. level, T.need("levelOf")(name) == level, T.need("levelOf")(name))
  end
end)
T.case("the numbers of the weather now", function()  -- for whoever sets the scale one day: nobody has measured it yet
  T.value("weather", tostring(select(3, T.need("weather")())))
  T.value("rain", tostring(vh.native("MISC::GET_RAIN_LEVEL"))) T.value("wind", tostring(vh.native("MISC::GET_WIND_SPEED")))
  T.pass("noted")
end)
T.case("the warning", function()
  if not begin() then return end
  local function told() T.emit("places", {from = "Homes", list = {{name = "My flat", x = 1, y = 2, z = 3}, {name = "For sale: Villa", x = 9, y = 9, z = 9}}}) T.emit("places", {from = "Businesses", list = {{name = "Kiosk, $240", x = 5, y = 5, z = 5}}}) end
  told() T.emit("places", {from = "Gangs", list = {{name = "Den", x = 1, y = 1, z = 1}}}) T.wait(60)
  T.ok("your homes and shops, not what is for sale", T.need("count")(T.need("places")) == 2 and T.need("places")["Kiosk"] ~= nil, T.need("count")(T.need("places")))
  s.next = "Thunderstorm" look(1)
  local _, v = T.sent("news") T.ok("the next weather is a storm: it is in the news", phase() == "warned" and v and v.kind == "weather" and v.big == true, v and v.text)
  T.wait(1000) told() T.wait(700) T.ok("and on the screen, with the number of open windows", T.told("2 of your places"), T.notices()) T.shot("storm-warning")
  s.next = "Clear sky" for _ = 1, 7 do look(1) end T.ok("it passes by: nothing happened", phase() == nil and #T.need("st").damage == 0)
end)
T.case("securing the windows", function()
  if not begin() then return end
  home("My flat", 0) home("Kiosk", 500) s.next = "Thunderstorm" look(1) T.need("doors")()
  T.ok("a prompt at the door", s.prompt and s.prompt.text == "Secure the windows", s.prompt and s.prompt.text) if not s.prompt then return end
  s.prompt.on_use() T.ok("you work with your hands", T.get("work") ~= nil and s.pose == "glass", s.pose) T.need("doors")() T.ok("the prompt is gone meanwhile", s.prompt == nil)
  s.me = {x = 5, y = 0, z = 0} T.need("workTick")() T.ok("walking away ends it", T.get("work") == nil and not T.need("st").secured["My flat"], T.notices()) s.me = {x = 0, y = 0, z = 0}
  T.need("doors")() s.prompt.on_use() works() T.ok("done: that place is safe", T.need("st").secured["My flat"] == true and T.need("open")() == 1, T.says("Your places, still open"))
  T.need("doors")() T.ok("no second time", s.prompt == nil)
  T.purse(100, 0) T.press("Somebody secures all my windows") T.ok("by phone it costs money", T.told("That costs $120"), T.notices())
  T.purse(1000, 0) T.emit("contacts_ask", {}) T.wait(60) local _, c = T.sent("contacts") T.ok("the builder is in Contacts", c and c.list[1].acts[1].act == "secure" and c.list[1].acts[1].right == "$120", c and c.list[1].name)
  T.emit("contact_call", {from = "storm", id = "builder", act = "secure"}) T.wait(60) T.ok("$120 for the other one", T.purse() == 880 and T.need("open")() == 0, T.purse()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 120 and e.kind == "home", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)
T.case("the last minutes before it", function()
  if not begin() then return end
  local R, st = T.need("R"), T.need("st")
  local asked T.fakeVh("decide", function(o) asked = o return 77 end)
  local function why(id) for _, o in ipairs(asked and asked.options or {}) do if o.id == id then return o.why or "" end end end
  home("My flat", 0) s.next = "Thunderstorm" T.mark() look(1) T.wait(60) st = T.need("st")
  local k, v = T.sent("storm_state") T.ok("everybody hears of the warning", k == 1 and v.state == "warning" and v.level == 2 and v.name == "storm", v and v.state)
  T.need("doors")() s.prompt.on_use() works() T.ok("the windows are shut: how do you use the time?", asked ~= nil and why("bags") == "" and why("help") == "" and why("kit") == "")
  if not asked then return end
  asked.on_answer("bags") works() T.ok("sandbags: safer still", st.secured["My flat"] == "bags" and T.need("damageOf")(3, 20, "bags") < T.need("damageOf")(3, 20, true) / 2, T.need("damageOf")(3, 20, "bags"))
  R.door("My flat") T.ok("not twice", why("bags") == "They lie there already") T.mark() asked.on_answer("help") works() T.wait(60)
  local _, d = T.sent("deed") T.ok("the neighbours: a good deed", d and d.kind == "storm_help" or d and d.id == "storm_help" or d and d.what == "storm_help", d and tostring(d.kind or d.id or d.what))
  T.purse(30, 0) R.buy() T.ok("no money, no kit", R.kit() == 0 and T.purse() == 30) T.purse(100, 0) R.buy() T.ok("a storm kit for $45", R.kit() == 1 and T.purse() == 55, T.purse()) R.buy() T.ok("one is enough", T.purse() == 55)
end)
T.case("the power is out", function()
  if not begin() then return end
  local R, asked = T.need("R"), nil T.fakeVh("decide", function(o) asked = o return 77 end)
  home("My flat", 0) T.mark() storm(4) T.wait(60) local k, v = T.sent("storm_state") T.ok("warning, then on", k == 2 and v.state == "on", k)
  T.need("cfg").dark = true look(1) T.ok("not while others wait their turn", asked == nil) s.calls = true T.need("cfg").calls = false look(1)
  T.ok("the street is dark, once", asked ~= nil and asked.title == "The power is out") if not asked then return end
  T.ok("no kit, no lantern", asked.options[1].why == "You have no storm kit") T.mark() asked.on_answer("wait") T.wait(60) T.ok("in the dark: it frays the nerves", select(2, T.sent("calm")).by < 0)
  asked = nil look(1) T.ok("not a second time in this storm", asked == nil) T.need("st").dark, T.need("st").kit = nil, 1 look(1) T.mark() asked.on_answer("light") T.wait(60)
  T.ok("with the kit: a meal and a line in the diary, and it is used up", T.sent("fed") == 1 and T.sent("diary_line") == 1 and R.kit() == 0)
  s.me = {x = 900, y = 0, z = 0} asked = nil T.need("st").dark = nil look(1) T.ok("far from home nobody asks", asked == nil)
  T.mark() T.emit("talk_ready", {}) T.wait(60) T.ok("whoever comes later hears of it", T.sent("storm_state") == 1 and select(2, T.sent("storm_state")).state == "on")
  T.mark() calm() T.wait(60) T.ok("and over", select(2, T.sent("storm_state")).state == "over")
  T.need("st").phase = "storm" T.mark() T.need("cfg").on = false look(1) T.wait(60) T.need("cfg").on = true
  T.ok("switched off in the middle: over for everybody", T.sent("storm_state") == 1 and select(2, T.sent("storm_state")).state == "over" and phase() == nil, tostring(phase()))
end)
T.case("storm season", function()
  if not begin() then return end
  local was = T.get("season") T.later(function() T.set("season", was) end) T.set("season", false) s.now = "Heavy rain" look(1) T.ok("heavy rain is nothing", phase() == nil)
  T.emit("city_day", {day = 1, season = "storm"}) T.wait(50) look(1) T.ok("in the season it counts", phase() == "warned", tostring(phase()))
end)
T.case("an older save knows no damage", function()
  if not begin() then return end
  T.purse(1000, 0) T.need("st").damage = {{name = "Kiosk", x = 1, y = 0, z = 0, sum = 300, day = 104}} T.mark() look(1) T.ok("gone, and nobody pays", #T.need("st").damage == 0 and T.purse() == 1000 and T.sent("bill") == 0, T.purse())
end)
T.case("sandbags one can see", function()
  if not begin() then return end
  local R, S = T.need("R"), T.need("S") T.need("cfg").things = true
  if T.rehearsal then T.fakeVh("spawn_object", function() return me() end) T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true) T.fake("ENTITY::FREEZE_ENTITY_POSITION", function() end) T.fake("ENTITY::SET_ENTITY_HEADING", function() end) T.fakeVh("release", function() return true end) end
  for tag, set in pairs(R.sets) do for _, t in ipairs(set) do T.ok(tag .. ": " .. t[1], T.rehearsal or S.model(t[1]) ~= nil) end end
  local at = T.rehearsal and {x = 5, y = 0, z = 0} or vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 4, z = -0.9})
  s.me = {x = at.x, y = at.y - 4, z = at.z}      -- what stands further than 200 m from you is taken away
  R.things("heap", at) T.till(6000, function() return R.count("heap") > 0 end) T.wait(600) T.value("sandbags that stand", R.count("heap") .. " of 3") T.shot("storm-sandbags")
  T.ok("three lie there", R.count("heap") == 3, R.count("heap")) R.less("heap") T.ok("one carried away", R.count("heap") == 2) R.clear() T.ok("all gone", R.count("heap") == 0)
  T.need("cfg").things = false R.things("heap", at) T.wait(200) T.ok("switched off: none", R.count("heap") == 0)
end)
T.case("the height of the damage", function()
  if not begin() then return end
  local d = T.need("damageOf")
  T.ok("ten minutes of thunder: $400", d(2, 10, false) == 400, d(2, 10, false)) T.ok("heavy rain: $150", d(1, 10, false) == 150, d(1, 10, false)) T.ok("a hurricane: $900", d(3, 10, false) == 900, d(3, 10, false))
  T.ok("secured: nothing worth a bill", d(2, 10, true) == 0, d(2, 10, true)) T.ok("a hurricane gets through all the same", d(3, 10, true) == 90, d(3, 10, true))
  T.ok("one minute is none", d(2, 1, false) == 0, d(2, 1, false)) T.ok("after twenty minutes it grows no more", d(3, 20, false) == d(3, 200, false) and d(3, 200, false) == 1800, d(3, 200, false))
end)
T.case("a storm from the first word to the last bill", function()
  if not begin() then return end
  home("My flat", 0) home("Kiosk", 500) storm(0) T.ok("it is here", phase() == "storm", tostring(phase())) T.need("st").secured.Kiosk = true
  for _ = 1, 10 do look(1) end T.ok("ten minutes of it", math.abs(T.need("st").minutes - 10) < 0.2, T.need("st").minutes)
  T.need("st").minutes = 10 T.mark() s.now, s.next = "Clear sky", "Clear sky" look(0.5) T.ok("a short break is no end", phase() == "storm") look(1)
  local st = T.need("st") T.ok("over: the open one has damage, the secured one none", phase() == "after" and #st.damage == 1 and st.damage[1].name == "My flat" and st.damage[1].sum == 400, #st.damage .. ", $" .. tostring(st.damage[1] and st.damage[1].sum))
  if #st.damage == 0 then return end
  local _, m = T.sent("mail") T.ok("a letter says so, and the news", m and m.text:find("$400", 1, true) ~= nil and T.sent("news") == 1, m and m.text) T.ok("on the page too", T.says("Damage"):find("$400", 1, true) ~= nil, T.says("Damage"))
  T.purse(1000, 0) T.need("doors")() T.ok("at the door: a quarter of it", s.prompt and s.prompt.price == "$100", s.prompt and s.prompt.price) s.prompt.on_use() works() T.ok("repaired by hand for the material", #st.damage == 0 and T.purse() == 900, T.purse()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 100, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  local function broken(day) st.damage = {{name = "Kiosk", x = 500, y = 0, z = 0, sum = 300, day = day}} end
  T.set("economyAt", -1e9) broken(100) T.press("A builder repairs everything") T.ok("or a builder, from the wallet", #st.damage == 0 and T.purse() == 600, T.purse())
  broken(100) s.day = 101 look(1) T.ok("a day later it still waits for you", #st.damage == 1) s.day = 102 T.set("economyAt", vh.ticks()) T.mark() look(1)
  local _, b = T.sent("bill") T.ok("after two days the bill goes to Economy", #st.damage == 0 and b and b.amount == 300 and b.kind == "damage", b and b.amount)
  broken(102) T.set("economyAt", -1e9) T.purse(20, 0) T.press("A builder repairs everything") T.ok("no money: it stays broken, nothing else happens", #st.damage == 1 and T.purse() == 20, T.purse())
  st.damage, T.need("cfg").damage, st.phase = {}, false, nil storm(10) calm() T.ok("damage switched off: none", #T.need("st").damage == 0 and phase() == "after")
  for _ = 1, 42 do look(1) end T.ok("after forty minutes all is as before", phase() == nil, tostring(phase()))
end)
T.case("boards for a shop", function()
  if not begin() then return end
  T.purse(100, 0) storm(0) look(1) T.wait(300) T.ok("nobody calls while others wait their turn", s.person == nil) s.calls = true look(1) T.wait(300)
  T.ok("somebody needs help, one at a time", s.person ~= nil and T.need("job").kind == "boards" and s.told == true and T.told("Somebody needs help"), T.notices()) if not s.person then return end
  s.offer.fn() for _ = 1, 3 do T.ok("hold the boards", s.offer and s.offer.text == "Hold the boards", s.offer and s.offer.text) s.offer.fn() works() end
  local _, d = T.sent("deed") local _, i = T.sent("income") T.ok("paid, and a good deed", T.get("job") == nil and T.purse() == 210 and d and d.points == 3 and i and i.sum == 110 and i.kind == "wage", T.purse())
end)
T.case("sandbags", function()
  if not begin() then return end
  T.purse(100, 0) storm(0) T.ok("it can be asked for", T.need("call")("sandbags", true) == true) s.offer.fn()
  for _ = 1, 3 do for _, words in ipairs({"Take a sandbag", "Put it down"}) do T.ok(words, s.prompt and s.prompt.text == words, s.prompt and s.prompt.text) s.prompt.on_use() works() end end
  local _, o = T.sent("job_over") T.ok("taken as a job it ends as one", T.purse() == 210 and o and o.good == true and o.stars == 5 and o.pay == 110, o and o.stars)
end)
T.case("a way to a dry place", function()
  if not begin() then return end
  T.purse(100, 0) storm(0) T.need("call")("shelter") s.offer.fn() local j = T.need("job") T.ok("a goal some way off, and the map leads there", j.goal ~= nil and T.need("S").far(j.goal, s.me) > 80 and T.sent("guide_to") == 1, j.goal and T.need("S").far(j.goal, s.me))
  T.need("jobTick")() T.ok("they follow you", T.called("TASK::TASK_GO_TO_ENTITY") >= 1) s.me = j.goal s.q = {x = j.goal.x + 90, y = j.goal.y, z = 0} T.need("jobTick")() T.ok("alone you have not brought them", T.get("job") ~= nil)
  s.q = nil T.need("jobTick")() T.ok("both there: done", T.get("job") == nil and T.purse() == 140 and T.sent("guide_off") == 1, T.purse())
end)
T.case("a call-out goes wrong", function()
  if not begin() then return end
  storm(0) s.full = true T.ok("no room for another person", T.need("call")() == false) s.full = false T.need("call")("boards") s.person.o.gone("time") T.ok("nobody helped: they go, and nothing is lost", T.get("job") == nil and T.sent("deed") == 0)
  T.need("call")("boards") s.offer.fn() s.mission = true T.need("jobTick")() T.ok("a mission ends it", T.get("job") == nil) s.mission = false
  T.need("call")("boards") T.press("Stop helping") T.ok("so do you", T.get("job") == nil and s.left == "you stopped", s.left)
end)
T.case("cleaning up", function()
  if not begin() then return end
  local function offer() T.mark() T.emit("job_ask", {}) T.wait(60) local count, o = T.sent("job_offer") return o and o.from == "storm" and o or nil, count end
  T.purse(100, 0) T.ok("without a storm there is no work", offer() == nil) T.need("st").phase, T.need("st").left = "after", 40
  local o = offer() T.ok("offered to the planner", o and o.id == "cleanup" and o.ok == true and o.pay == 160, o and o.pay) T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300)
  T.ok("four places", T.get("job") and #T.need("job").spots == 4) if not T.get("job") then return end
  for _ = 1, 2 do s.prompt.on_use() works() end T.press("Stop helping") T.ok("stopped after two: two are paid", T.purse() == 180, T.purse())
  T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300) for _ = 1, 4 do s.prompt.on_use() works() end local _, v = T.sent("job_over") T.ok("all four: full marks", T.purse() == 340 and v and v.stars == 5 and v.pay == 160, T.purse())
end)
local function twister()                             -- tornado.lua with a clock of its own
  local w = begin() if not w then return end
  local M, H, S = T.need("tornado"), nil, T.need("S") M.stop("test") T.need("cfg").tornado = true T.later(function() M.stop("the test is over") T.need("cfg").tornado = false end)
  w.t, w.puffs, w.thrown, w.pushed, w.dice = vh.ticks(), 0, {}, {}, 0.5 local ticks = vh.ticks
  T.fakeVh("ticks", function() return w.t end) T.set("dice", function() return w.dice end) T.fakeVh("street", function() return "Test Street" end) T.fakeVh("world_to_screen", function(_, _, z) return .5, .5 - z * .01 end) T.fakeVh("draw_icon", function() w.puffs = w.puffs + 1 return true end)
  T.fakeVh("throw", function(e, x, y, z) if w.refuses == e then return false, "story" end w.thrown[#w.thrown + 1] = e return true end) T.fakeVh("story_person", function(e) return w.story == e end) T.fake("ENTITY::SET_ENTITY_VELOCITY", function(e) w.pushed[#w.pushed + 1] = e end)
  T.fakeVh("nearby_vehicles", function() return w.cars or {} end) T.fake("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", 1) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(e) return e == w.storyCar and w.story or nil end) T.fake("CAM::IS_SCREEN_FADED_OUT", function() return w.black == true end) T.fake("ENTITY::IS_ENTITY_DEAD", function() return w.dead == true end)
  T.need("st").phase, T.need("st").minutes, T.need("st").level = "storm", 3, 3
  function w.sec(k) for _ = 1, k do w.t = w.t + 1000 M.tick(w.t) end end
  function w.fly(k) local d = 1e9 for _ = 1, k * 5 do w.t = w.t + 200 M.frame() local r = M.now() if r and r.at then d, w.most = math.min(d, S.far(r.at, w.me)), math.max(w.most or 0, r.seen or 0) end end return d end
  return w, M
end
T.case("a tornado: when there is one", function()
  local w, M = twister() if not w then return end local st = T.need("st")
  T.ok("off until you switch it on", T.need("_ENV").vh.read_file("main.lua"):find('id = "tornado"[^\n]-default = false') ~= nil)
  local function roll(level, d, minutes) M.stop() M.fresh() st.level, st.minutes, w.dice = level, minutes or 3, d w.sec(1) w.dice = 0 w.sec(181) local on = M.on() M.stop() return on end
  T.ok("a hurricane: 19 of 100", roll(3, .19)) T.ok("not 20", not roll(3, .20)) T.ok("a storm: 5 of 100", roll(2, .05)) T.ok("not 6", not roll(2, .06)) T.ok("heavy rain: never", not roll(1, 0))
  T.ok("not before two minutes", not roll(3, 0, 1.9)) T.ok("then", roll(3, 0, 2)) st.level, st.minutes, w.dice = 3, 3, 0 w.sec(200) T.ok("one for each storm", not M.on())
  M.fresh() st.drill = true w.sec(200) T.ok("never in the drill", not M.on()) st.drill = nil M.fresh() T.need("cfg").tornado = false w.sec(200) T.ok("switched off: none", not M.on())
end)
T.case("a tornado: the warning, past you, the damage and the branches", function()
  local w, M = twister() if not w then return end local st, S = T.need("st"), T.need("S")
  T.ok("where it comes from", M.compass(0, 1) == "north" and M.compass(1, 0) == "east" and M.compass(-1, -1) == "south-west", M.compass(-1, -1))
  T.mark() M.begin() local _, v = T.sent("news") T.ok("in the news, with where and which street", v and v.kind == "weather" and v.big and T.told("comes from the west") and T.told("Test Street"), T.notices())
  w.sec(59) T.ok("a minute of warning", M.on() and M.now().at == nil) w.sec(1) T.ok("then it is there, 160 m away", M.now().at ~= nil and math.abs(S.far(M.now().at, w.me) - 160) < .5) T.ok("for a minute", (M.now().till - w.t) == 60000)
  home("My flat", -100) home("Kiosk", -100) home("Far", 5000) st.secured.Kiosk = true
  local near = w.fly(59) T.near("it passes at 45 m", near, 45, 1) T.ok("one can see it", w.puffs > 0, w.puffs) T.ok("and it says how much of it is in the picture", w.most and w.most > 0 and w.most <= M.PIECES, w.most) w.fly(2) T.ok("over", not M.on())
  T.ok("more damage near its way, half when secured, none far off", st.twist["My flat"] == 950 and st.twist.Kiosk == 480 and st.twist.Far == nil, tostring(st.twist["My flat"]) .. ", " .. tostring(st.twist.Kiosk))
  T.near("119 m from the way", M.near({x = 50, y = 119}, {x = 0, y = 0}, {x = 100, y = 0}), 119, .01) T.near("beyond its end", M.near({x = 103, y = 4}, {x = 0, y = 0}, {x = 100, y = 0}), 5, .01)
  st.minutes = 0 local put, count, kinds = T.need("city").put, 0, {} T.need("city").put = function(kind) count = count + 1 kinds[kind] = true return {} end T.later(function() T.need("city").put = put end)
  T.need("after")() local sum = {} for _, d in ipairs(st.damage) do sum[d.name] = d.sum end T.ok("on the bill of the storm", sum["My flat"] == 950 and sum.Kiosk == 480 and sum.Far == nil, tostring(sum["My flat"]))
  w.sec(3) T.ok("branches at three places, once", count == 3 and kinds.tornado and T.need("city").sets.tornado ~= nil, count)
  for _, from in ipairs({0, 1, 2.5, 4}) do for _, side in ipairs({1, -1}) do local at, dir = M.line({x = 0, y = 0, z = 0}, from, side) local d = 1e9 for i = 0, 80 do d = math.min(d, math.sqrt((at.x + math.cos(dir) * 6 * i) ^ 2 + (at.y + math.sin(dir) * 6 * i) ^ 2)) end T.near("from " .. from .. ", side " .. side, d, 45, 1) end end
end)
T.case("a tornado: who is thrown, and what ends it", function()
  local w, M = twister() if not w then return end local S = T.need("S")
  local x, y, z = M.speeds({x = 0, y = 0, z = 0}, {x = 31.9, y = 0, z = 0}) T.ok("32 m: it pulls", x and x < 0 and z == 3) T.ok("further not", M.speeds({x = 0, y = 0, z = 0}, {x = 32.1, y = 0, z = 0}) == nil) T.ok("at the top it lets go", select(3, M.speeds({x = 0, y = 0, z = 0}, {x = 5, y = 0, z = 29})) == -2)
  local a, b, c, mine, theirs = person(), person(), person(), person(), person() local function there(test) M.stop() M.begin(test) w.sec(60) return M.now() end
  local pos, car = S.pos, S.car S.pos = function(e) if e ~= me() and M.now() and M.now().at then return M.now().at end return pos(e) end S.car = function(e) return e == me() and mine or nil end T.later(function() S.pos, S.car = pos, car end)
  there() w.cars, w.story, w.storyCar = {b, mine, theirs}, c, theirs T.fakeVh("nearby_people", function() return {a, c} end) w.fly(1)
  local function has(list, e) for _, q in ipairs(list) do if q == e then return true end end return false end
  T.ok("somebody on foot and a car", has(w.thrown, a) and has(w.pushed, b)) T.ok("nobody of the story, not their car, not yours", not has(w.thrown, c) and not has(w.pushed, theirs) and not has(w.pushed, mine))
  w.refuses, w.thrown = a, {} there() w.fly(1) T.ok("whom the menu refuses is not asked again", M.now().spared[tostring(a)] == true and #w.thrown == 0)
  for _, k in ipairs({"mission", "black", "dead"}) do there() w[k] = true w.fly(1) T.ok(k .. ": over at once", not M.on()) w[k] = nil end
  there() T.need("st").phase = "after" w.sec(1) T.ok("the storm is over: so is it", not M.on()) T.need("st").phase = nil there(true) T.ok("the test row needs no storm", M.on() and M.now().at ~= nil) w.fly(61) T.ok("and costs nothing", not M.on() and T.need("st").twist == nil)
  there(true) T.need("letGo")() T.ok("a load ends it", not M.on()) M.begin(true) w.mission = true w.sec(1) T.ok("a mission ends the warning", not M.on()) T.ok("and none begins in one", M.begin(true) == nil) w.mission = nil
end)
T.case("in the game: a tornado", function()      -- the warning, how it passes, what lies there afterwards. The whole of it is real, only the phase is the test's
  if T.rehearsal then return T.skip("a tornado", "only in the game") end
  local M, S, was, cfg = T.need("tornado"), T.need("S"), T.need("st"), T.need("cfg")
  if T.get("job") or vh.mission() then return T.skip("a tornado", "something else runs") end
  local on, calls, sky = cfg.tornado, cfg.calls, T.need("weather") cfg.tornado, cfg.calls = true, false T.set("weather", function() return 3, 3, "Test" end) T.set("st", {secured = {}, damage = {}, phase = "storm", minutes = 1, level = 3, rolled = true, left = 40}) T.set("lastAt", vh.ticks())
  T.later(function() M.stop() T.need("letGo")() cfg.tornado, cfg.calls = on, calls T.set("weather", sky) T.set("st", was) T.need("save")() end)
  local before = vh.native("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME") vh.native("MISC::SET_WEATHER_TYPE", vh.joaat("thunder"), true, true, false, 0.0, 2, false)      -- dark, as when one comes; nobody of the mod sets it
  T.later(function() if before and before ~= 0 then vh.native("MISC::SET_WEATHER_TYPE", before, true, false, false, 0.0, false, false) else vh.native("MISC::CLEAR_WEATHER_TYPE_PERSIST") end end)
  T.ok("the warning", M.begin() == true) T.wait(1500) T.shot("tornado-warning") T.till(63000, function() return M.now() == nil or M.now().at ~= nil end)
  local r = M.now() if not r or not r.at then return T.game("it came", false) end
  local cars, from, near, shots, seen = vh.nearby_vehicles(110, 16), {}, 1e9, 0, 0 for i, v in ipairs(cars) do from[i] = S.pos(v) end
  -- Through the game's own camera, as you see it. A camera of the test's own is a scene to the menu, and in a scene no mod draws anything:
  -- so the pictures of 2026-12-27 could not show it.
  local function look(name)
    local q, eye, n = M.now(), S.pos(me()), vh.native
    n("ENTITY::SET_ENTITY_HEADING", me(), math.atan(eye.x - q.at.x, q.at.y - eye.y)) n("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.1) T.wait(700)
    q = M.now() if not q then return end
    local x, y = vh.world_to_screen(q.at.x, q.at.y, q.at.z + 16) seen = math.max(seen, q.seen or 0)
    T.value(name, string.format("%d of " .. M.PIECES .. " pieces in the picture; it stands at %.0f, %.0f, %.0f, %.0f m from you, on the screen at %s; own camera of the game %s", q.seen or -1, q.at.x, q.at.y, q.at.z, S.far(q.at, eye), x and string.format("%.2f %.2f", x, y) or "nowhere", tostring(n("CAM::IS_GAMEPLAY_CAM_RENDERING"))))
    T.shot(name)
  end
  T.till(78000, function() local q = M.now() if not q then return true end local d = S.far(q.at, S.pos(me())) near = math.min(near, d) if shots < 3 and d < 110 - shots * 25 then shots = shots + 1 look("tornado-" .. shots) end return false end)
  T.value("nearest to you", string.format("%.0f m", near)) local moved = 0 for i, v in ipairs(cars) do if S.there(v) and S.far(S.pos(v), from[i]) > 5 then moved = moved + 1 end end T.value("vehicles that are elsewhere now", moved .. " of " .. #cars)
  T.game("it was in the picture", seen >= 80, seen .. " of " .. M.PIECES .. " pieces at the most") T.value("the tornado: our own time", string.format("%.2f ms a picture, over %d pictures", M.cost())) T.game("it passed you, and did not cross the place", near > 30, near) T.need("st").phase = "after" T.wait(4000) T.value("places with branches", #T.need("city").spots()) T.shot("tornado-after")
end)
T.case("the drill", function()
  if not begin() then return end
  home("My flat") T.press("Storm drill") T.ok("a warning without a cloud", phase() == "warned" and T.sent("news") == 0, tostring(phase())) look(1) T.ok("then the storm", phase() == "storm") for _ = 1, 10 do look(1) end
  T.set("drill", 0) look(1) look(1) T.ok("no damage, no news", phase() == "after" and #T.need("st").damage == 0 and T.sent("news") == 0 and T.sent("mail") == 0, tostring(phase()))
  T.mark() T.emit("job_ask", {}) T.wait(60) T.ok("and no paid clean-up afterwards", T.sent("job_offer") == 0, T.sent("job_offer"))
  T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300) T.ok("not by asking for it either", T.get("job") == nil)
end)
T.case("somebody really stands there", function()  -- the only case with a real person of the part's own: for the picture
  local was, before = T.need("st"), T.get("job")
  if before then return T.skip("a call-out for the picture", "one is running") end
  T.set("st", {secured = {}, damage = {}, phase = "storm", minutes = 1, level = 2}) T.later(function() T.need("letGo")() T.set("st", was) T.need("save")() end)
  local ok, why = T.need("call")("boards")
  if not ok then return T.skip("a call-out for the picture", tostring(why)) end
  local q = T.need("job").q
  T.ok("made by the game, and counted", vh.native("ENTITY::DOES_ENTITY_EXIST", q.ped) == true and T.need("S").room() <= 2, T.need("S").room())
  T.wait(3000) T.value("posture", tostring(q.pose) .. (q.posed and "" or ", does not run")) T.shot("storm-call-out")
  T.need("endJob")("the test is over") T.ok("let go again", q.over == true and T.get("job") == nil)
end)
T.case("the weather itself is left alone", function()
  local text = T.need("_ENV").vh.read_file("main.lua")
  T.ok("no call that sets it", text ~= nil and not text:find("SET_WEATHER", 1, true) and not text:find("SET_RAIN", 1, true) and not text:find("SET_WIND", 1, true) and not text:find("OVERRIDE_WEATHER", 1, true))
end)
-- Stories over several parts: the others are switched on for them, and what they keep is borrowed and put back.
local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
local function with(...) for _, id in ipairs({...}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(100) end
local function lines() local r = T.get("rec", "=diary") return r and table.concat(r.lines, " | ") or "" end      -- the diary of today
T.case("story: the warning, the storm, the damage, who asks about it, and the paper", function()
  if not begin() then return end
  with("friends", "planner", "news", "two-lives")
  local f = {name = "Alma", model = "0x1234", v = 60, log = {}} borrow("friends", "=friends", {f}) borrow("news", "=friends-talks", nil) borrow("rec", "=diary", nil) T.keep(T.need("st", "=news")) T.need("st", "=news").items = {} T.keep(T.need("facts", "=two-lives"))
  home("My flat", 0) home("Kiosk", 500) s.now = "Thunderstorm" look() look(1) look(1) T.wait(60) local paper = function() local t = {} for _, it in ipairs(T.need("st", "=news").items) do t[#t + 1] = tostring(it.text) end return table.concat(t, " | ") end
  T.ok("the paper has the warning", paper():find("Storm warning", 1, true) ~= nil, paper()) T.ok("the diary has the storm", lines():find("A storm came over the city", 1, true) ~= nil, lines()) T.ok("whoever you do not play carries the chairs inside", T.need("facts", "=two-lives").storm == true)
  T.need("st").secured.Kiosk = true for _ = 1, 10 do look(1) end T.mark() calm() T.wait(60)
  local d = T.need("st").damage T.ok("the flat has damage, the kiosk none", #d == 1 and d[1].name == "My flat", #d) T.ok("the paper says it is over", paper():find("The storm is over", 1, true) ~= nil, paper()) T.ok("and the other one of the two, too", T.need("facts", "=two-lives").storm == nil)
  T.need("K", "=friends").phone(f) T.wait(200) T.ok("Alma asks how you got through it", T.panel() ~= nil and T.panel().text:find("Did the storm hit you", 1, true) ~= nil, T.panel() and T.panel().text) T.need("K", "=friends").stop()
  T.purse(1000, 0) T.need("doors")() if s.prompt then s.prompt.on_use() works() end T.wait(60) T.ok("repaired with your own hands, a quarter of the sum", #T.need("st").damage == 0 and T.purse() < 1000, "$" .. T.purse())
end)

T.case("chasing it: measure, a picture, away in time, sold", function()
  local w = begin() if not w then return end
  T.purse(1000) T.need("cfg").chase = true
  local K, st = T.need("chase"), T.need("st") local dice = K.dice K.dice = function() return 0 end T.later(function() K.dice = dice K.quit() end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed or 9 end) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("MISC::GET_WIND_SPEED", 8.0) T.fakeVh("units", function() return "metric" end)
  T.fakeVh("road_near", function(v) if math.sqrt((v.x - w.me.x) ^ 2 + (v.y - w.me.y) ^ 2) > 420 then return nil end return v end)      -- the game knows roads only near you
  T.ok("not under a clear sky", K.start() == "There is no storm to chase")
  storm(1) if T.get("job") then T.set("job", nil) end T.need("st").phase = "storm" T.mark()
  T.emit("job_ask", {}) T.wait(60) local n, o = T.sent("job_offer") T.ok("it is on the board", n >= 1, n)
  T.ok("with a meter", K.start() == nil and K.on() and vh.cash() == 940 and st.meter == true, vh.cash())
  local r = T.need("run", "=chase") local t = vh.ticks() local function pass(s) for _ = 1, s do t = t + 1000 K.tick(t) if not K.on() or r.over then return end end end
  local far = math.sqrt((r.at.x - w.me.x) ^ 2 + (r.at.y - w.me.y) ^ 2) T.ok("it stands about a kilometre away", far > 700 and far < 1500, far)
  r.at = {x = 5000, y = 0, z = 0} r.at.x = 700 w.me = {x = 0, y = 0, z = 0} r.way = {x = 0, y = 0} pass(5) T.ok("too far off to measure", r.data == 0)
  r.at.x = 500 pass(10) T.ok("from 600 m on a little", math.abs(r.data - 4) < 0.6, r.data) r.at.x = 300 pass(10) T.ok("nearer is better", math.abs(r.data - 16) < 1, r.data)
  T.emit("photo", {what = "sky"}) T.wait(60) T.ok("a picture", #r.shots == 1 and r.shots[1] == 2, #r.shots) T.emit("photo", {what = "sky"}) T.wait(60) T.ok("not two of the same moment", #r.shots == 1)
  do local d2 = {x = r.at.x} r.shotAt = -1e9 w.speed = 0 r.prompt = nil w.prompt = nil pass(1) local shown = w.prompt if shown then shown.on_use() end T.ok("the key for a picture was pressed: its hint goes", shown ~= nil and w.prompt == nil and r.prompt == nil) w.speed = nil r.at.x = d2.x r.data = 16 while #r.shots > 1 do table.remove(r.shots) end end
  pass(28) T.ok("it turns", r.turned ~= nil and T.told("It comes towards you"), T.notices()) local d = r.at.x pass(3) T.ok("and it comes", r.at.x < d, r.at.x) local before = r.data
  w.me = {x = -400, y = 0, z = 0} pass(1) T.ok("away in time: the best numbers", r.away == true and r.data > before + 19, r.data - before)
  K.stop() T.wait(60) T.ok("who gets it?", T.panel() ~= nil and #T.panel().options == 3) local office, tv = K.worth("office"), K.worth("tv") T.ok("numbers for the office, pictures for the television", office > 0 and tv > 0 and office ~= tv, office .. ", " .. tv)
  local cash = vh.cash() T.mark() T.answer("office") T.wait(60) T.ok("paid once, a good deed, and in the news", vh.cash() == cash + office and T.sent("income") == 1 and T.sent("deed") == 1 and not K.on() and st.chases == 1, vh.cash() - cash)
end)
T.case("a mode of its own has the sky", function()
  local mission = T.need("mission")
  T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  T.fakeVh("mission", function() return false end)
  T.emit("mode_on", {from = "test", on = true}) T.wait(60) T.ok("while it runs no storm begins or ends here", mission() == true)
  T.emit("mode_on", {from = "test", on = false}) T.wait(60) T.ok("afterwards the season goes on", mission() == false)
end)
T.case("chasing it: too near, a mission, a drill", function()
  local w = begin() if not w then return end
  T.purse(1000) T.need("cfg").chase = true
  local K, st = T.need("chase"), T.need("st") local dice = K.dice K.dice = function() return 1 end T.later(function() K.dice = dice K.quit() end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed or 9 end) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("MISC::GET_WIND_SPEED", 8.0)
  st.phase, st.meter = "storm", true T.ok("your own meter costs nothing", K.start() == nil and vh.cash() == 1000)
  local r = T.need("run", "=chase") r.at = {x = 100, y = 0, z = 0} r.way = {x = 0, y = 0} r.data = 40 local t = vh.ticks() for _ = 1, 12 do t = t + 1000 K.tick(t) if r.over then break end end
  T.ok("the wind takes the meter and half of it", r.over and st.meter == nil and r.data < 26 and T.told("taken the meter"), r.data) T.answer("tv") T.wait(60)
  st.meter = true K.start() r = T.need("run", "=chase") w.mission = true K.tick(vh.ticks() + 1000) T.ok("a mission: gone, without a word", not K.on()) w.mission = nil
  T.set("drill", vh.ticks() + 200000) st.phase = "storm" K.start() r = T.need("run", "=chase") r.at = {x = 100, y = 0, z = 0} r.way = {x = 0, y = 0} r.data = 50 local cash = vh.cash() t = vh.ticks() for _ = 1, 12 do t = t + 1000 K.tick(t) if not K.on() then break end end
  T.ok("a drill: nobody pays, and the meter stays", not K.on() and vh.cash() == cash and st.meter == true, vh.cash() - cash)
  T.need("cfg").chase = false T.ok("switched off", K.start() == "Storm chasing is switched off") T.need("cfg").chase = true
end)

-- ---------------------------------------------------------------- the streets before and after (city.lua)
local GO, WANDER, SCENES, CARS, RANDOM = "TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", "TASK::TASK_WANDER_STANDARD", "PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", "VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"
local STREETS = {"hurry", "empty", "litter", "lane", "sweepers"}
local function rows(...)                           -- these switches on, the others of the streets off, until the case is over
  local cfg, on = T.need("cfg"), {} for _, id in ipairs({...}) do on[id] = true end
  for _, id in ipairs(STREETS) do local was = cfg[id] T.later(function() cfg[id] = was end) cfg[id] = on[id] == true end
end
local function streets(...)                        -- begin(), and people, things and roads that only the test knows
  if not begin() then return end
  local C, S, c = T.need("city"), T.need("S"), {hour = 12, at = {}, crowd = {}, traits = {}, gone = {}, things = 0, people = {}, left = {}}
  rows(...)
  C.clear()
  T.set("sent", {}, "=storm-city") T.set("nextLook", 0, "=storm-city") T.set("nextSpot", 0, "=storm-city") T.set("nextWord", 0, "=storm-city") T.set("laneDone", false, "=storm-city") C.went = 0
  local function is(name, fn) local was = S[name] S[name] = fn T.later(function() S[name] = was end) end
  is("hour", function() return c.hour end) is("alive", function(e) return e ~= nil and c.traits[e] ~= "dead" end) is("there", function(e) return e ~= nil and not c.gone[e] end)
  is("pos", function(e) if e == me() then return s.me end return c.at[e] or s.me end) is("car", function(e) if e == me() then return c.car end return c.traits[e] == "car" and "car" or nil end)
  is("seen", function() return c.seen == true end) is("room", function() return c.room or 3 end)
  is("things", function(list) local set = {} for i, t in ipairs(list) do c.things = c.things + 1 local e = "thing" .. c.things set[i], c.at[e] = e, {x = t.at.x, y = t.at.y, z = c.fall == i and t.at.z - 9 or t.at.z} end c.list = list return set end)
  is("strike", function(set) if set then set.over = true end end)
  is("person", function(o) local q = {ped = "neighbour" .. #c.people + 1, o = o} c.people[#c.people + 1] = q c.at[q.ped] = o.at return q end)
  is("leave", function(q, why, how) q.over = true c.left[#c.left + 1] = tostring(why) if q.o.gone then q.o.gone(why, q) end end)
  is("offer", function(q, text, fn) c.offer = fn and {q = q, text = text, fn = fn} or nil end)
  local real, was = T.need("_ENV").vh, T.need("n", "=storm-city")      -- the walkers and things are only words: the native gets your own body, so its arguments are still checked
  T.set("n", function(name, e, ...) c.id = e if type(e) == "string" then e = me() end if e == nil then return real.native(name) end return real.native(name, e, ...) end, "=storm-city") T.later(function() T.set("n", was, "=storm-city") end)
  local function trait(word) return function() return c.traits[c.id] == word end end
  T.fakeVh("nearby_people", function() return c.crowd end) T.fakeVh("model_key", function(e) return e end) T.fakeVh("model_name", function(e) return c.traits[e] == "police" and "s_m_police_00" or c.traits[e] == "nameless" and "" or "a_m_y_genpop_00" end)
  T.fakeVh("story_person", function(e) return c.traits[e] == "story" end) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", trait("script")) T.fake("PED::IS_PED_HUMAN", function() return c.traits[c.id] ~= "dog" end)
  T.fake("PED::IS_PED_USING_ANY_SCENARIO", trait("bench")) T.fake("PED::IS_PED_FLEEING", trait("flees")) T.fake("PED::IS_PED_IN_COMBAT", trait("fights"))
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() if c.id == me() then return c.inside and 7 or 0 end return c.traits[c.id] == "indoors" and 7 or 0 end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return c.speed or 0 end) T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true) T.fakeVh("delete", function(e) c.gone[e] = true return true end)
  T.fake(GO, function(_, to, pace) c.goal, c.pace = to, pace end) T.fake(WANDER, nil) for _, d in ipairs({SCENES, CARS, RANDOM}) do T.fake(d, nil) end
  T.fakeVh("say", function(_, line) c.said = line return true end) T.fakeVh("lines", function() return {{say = "scared", heard = false}, {say = "bye", heard = true}} end)
  T.fakeVh("street", function() return "Test Street" end)
  T.fakeVh("road_near", function(v) return {x = math.max(-3.5, math.min(3.5, v.x)), y = v.y, z = 0}, 0 end)      -- a road from south to north, 7 m wide; the lanes count
  function c.walker(id, x, y, what) id = "walker" .. id c.crowd[#c.crowd + 1], c.at[id], c.traits[id] = id, {x = x, y = y, z = 0}, what return id end
  function c.tick(after) T.set("nextLook", 0, "=storm-city") T.set("nextSpot", 0, "=storm-city") C.tick(vh.ticks() + (after or 0)) end
  function c.phase(p) local st = T.need("st") st.phase, st.left, st.minutes, st.level = p, 40, 1, 2 T.set("lastAt", vh.ticks()) end
  T.later(function() C.clear() T.set("sent", {}, "=storm-city") end)      -- last in, first out: while the words still count as people
  T.mark()
  return C, c
end
T.case("the streets: all of it is off until you switch it on", function()
  local defaults = T.need("_ENV").vh.read_file("main.lua")
  for _, id in ipairs(STREETS) do T.ok(id .. " is off", defaults:find('id = "' .. id .. '"[^\n]-default = false') ~= nil) end
  local C, c = streets() if not C then return end
  c.walker(1, 10, 0) for _, p in ipairs({"warned", "storm", "after"}) do c.phase(p) c.tick() end T.wait(100)
  T.ok("nobody runs, nothing lies there, the density is the game's", T.called(GO) == 0 and #C.spots() == 0 and C.thin() == nil and T.called(SCENES) == 0, C.text())
end)
T.case("the streets: people hurry home", function()
  local C, c = streets("hurry") if not C then return end
  for i, what in ipairs({"story", "script", "police", "car", "dog", "bench", "indoors", "flees", "fights", "dead", "nameless"}) do c.walker(100 + i, 10, i, what) end
  c.walker(200, 2, 0) c.walker(201, 60, 0) c.phase("warned") c.tick() T.ok("never the story, a script's, the police, people in cars, indoors, sitting; nor right beside you or far off", T.called(GO) == 0, T.called(GO))
  for i = 1, 9 do c.walker(i, 8 + i, 0) end c.tick() T.ok("two at a look", T.called(GO) == 2 and C.went == 2, T.called(GO)) T.ok("to a road away from you, quickly", c.goal and c.goal.x == 3.5 and c.pace >= 1.5 and c.pace <= 2.0, c.pace)
  T.ok("one of them is heard, with a line somebody has heard before", c.said == "bye", c.said) c.tick() c.tick() c.tick() T.ok("six at a time", T.called(GO) == 6 and C.text() == "People hurrying home: 6", C.text())
  c.tick(41000) T.ok("after forty seconds they walk on, and others go", T.called(WANDER) == 6 and T.called(GO) == 8, T.called(WANDER) .. ", " .. T.called(GO)) c.phase("storm") c.tick(41000) T.ok("nobody is sent twice", T.called(GO) == 9, T.called(GO))
  local before = T.called(WANDER) s.mission = true c.tick() T.ok("a mission: they are let go at once", T.called(WANDER) == before + 3 and C.text() == "as always", T.called(WANDER) - before)
  s.mission = false c.inside = true T.set("sent", {}, "=storm-city") T.mark() c.tick() T.ok("nobody from inside a house", T.called(GO) == 0) c.inside = nil c.tick() T.ok("outside again", T.called(GO) == 2) T.need("cfg").hurry = false c.tick() T.ok("switched off: let go", T.called(WANDER) == 2)
  T.need("cfg").hurry = true T.set("sent", {}, "=storm-city") c.tick() T.mark() C.clear() T.ok("a load or the end of the mod, too", T.called(WANDER) == 2 and C.text() == "as always", T.called(WANDER))
end)
T.case("the streets: emptier", function()
  local C, c = streets("empty") if not C then return end
  local running = {} local v = T.need("_ENV").vh local was = rawget(v, "better") v.better = {running = function(id) return running[id] == true end} T.later(function() v.better = was end)
  c.phase("warned") c.tick() T.wait(100) T.ok("with the warning half of those who stand about", T.last(SCENES, 1) == 0.5 and T.last(CARS, 1) == 0.7 and T.last(RANDOM, 1) == 0.7, tostring(T.last(SCENES, 1)))
  c.phase("storm") c.tick() T.ok("in the storm a quarter", C.thin().people == 0.25 and C.thin().cars == 0.4, C.thin().people) c.hour = 2 c.tick() T.ok("at night never more than there would be", C.thin().people == 0.15, C.thin().people)
  running["city-traffic"] = true c.tick() T.ok("City traffic runs, its rush hour is off: the cars are still thinned here", C.thin().cars == 0.3 and C.thin().people ~= nil, tostring(C.thin().cars))
  T.emit("rush_hour", {from = "city-traffic", on = true}) T.wait(60) c.tick() T.ok("its rush hour is on: the cars are City traffic's", C.thin().cars == nil and C.thin().people ~= nil)
  T.emit("rush_hour", {from = "city-traffic", on = false}) T.wait(60) c.tick() T.ok("switched off again: given back at once", C.thin().cars == 0.3, tostring(C.thin().cars))
  T.emit("rush_hour", {from = "city-traffic", on = true}) T.wait(60) T.later(function() pcall(T.set, "rushAt", -1e9, "=storm-city") end) running["city-rhythm"] = true c.tick() T.mark() T.wait(100) T.ok("and City rhythm has both", T.called(SCENES) + T.called(CARS) == 0) running = {}
  c.tick() s.mission = true c.tick() T.mark() T.wait(100) T.ok("a mission has its crowds at once", C.thin() == nil and T.called(SCENES) == 0) s.mission = false c.tick() c.phase("after") c.tick() T.mark() T.wait(100) T.ok("over: given back", C.thin() == nil and T.called(SCENES) == 0)
  c.phase("storm") c.tick() T.need("cfg").empty = false c.tick() T.ok("switched off: given back", C.thin() == nil) T.need("cfg").empty = true c.tick() C.clear() T.ok("a load: given back", C.thin() == nil)
end)
T.case("the streets: branches and rubbish", function()
  local C, c = streets("litter") if not C then return end
  local names, S = {}, T.need("S") for _, kind in pairs(C.sets) do for _, set in ipairs(kind) do T.ok("eight things at most", #set <= 8, #set) for _, t in ipairs(set) do names[t[1]] = true end end end
  if not T.rehearsal then for name in pairs(names) do T.ok(name, S.model(name) ~= nil) end end
  local angle, dice = 0.25, T.get("dice") T.set("dice", function() return angle end) c.phase("after") c.tick() T.wait(100) local spot = C.spots()[1]
  T.ok("one lies there, 40 to 90 m away", spot and spot.set and #spot.set == 5 and S.far(spot.at, s.me) >= 40 and S.far(spot.at, s.me) <= 91, spot and S.far(spot.at, s.me)) if not spot then return end
  T.ok("beside the road, not on it", math.abs(spot.at.x) >= 8, spot.at.x) c.tick() T.wait(100) T.ok("not two at one place", #C.spots() == 1, #C.spots()) angle = 0.75 c.tick() T.wait(100) c.tick() T.wait(100) T.ok("two at most", #C.spots() == 2, #C.spots())
  s.me = {x = 0, y = -90, z = 0} c.speed = 30 c.tick() T.ok("far behind you: taken away", spot.over == true and spot.set.over == true and #C.spots() == 1, #C.spots())
  C.clear() s.me = {x = 0, y = 0, z = 0} c.tick() T.wait(100) T.ok("none while you race through", #C.spots() == 0) c.speed = 0 c.inside = true c.tick() T.ok("none while you are indoors", #C.spots() == 0) c.inside = nil
  c.fall = 2 c.tick() T.wait(100) spot = C.spots()[1] T.ok("what fell off a bridge is taken away", spot and #spot.set == 4, spot and #spot.set) c.fall = nil
  s.mission = true c.tick() T.ok("a mission: all gone", #C.spots() == 0) s.mission = false c.tick() T.wait(100) T.need("cfg").litter = false c.tick() T.ok("switched off: gone", #C.spots() == 0) T.need("cfg").litter = true
  c.tick() T.wait(100) T.ok("switched on again: there", #C.spots() == 1) c.phase(nil) c.tick() T.ok("the clearing up is over: gone", #C.spots() == 0) T.set("dice", dice)
end)
T.case("the streets: a closed lane", function()
  local C, c = streets("lane") if not C then return end
  local S = T.need("S") T.set("dice", function() return 0.25 end) c.phase("after") c.tick() T.wait(100) local spot = C.spots()[1]
  T.ok("barriers and cones", spot and spot.set and #spot.set == 7, spot and spot.set and #spot.set) if not spot then return end
  local free = true for i, t in ipairs(c.list) do if i <= 5 and t.at.x < 3 then free = false end end T.ok("at the kerb, the other lane stays free", free, spot.at.x) T.ok("you are told, with the street", T.told("One lane is closed") and T.told("Test Street"), T.notices())
  c.car, s.me = "car", {x = spot.at.x, y = spot.at.y - 12, z = 0} c.speed = 9 c.tick() c.tick(9000) T.ok("driving past changes nothing", not spot.over) c.speed = 0 c.tick() c.tick(5000) T.ok("a short stop neither", not spot.over) c.tick(9000) T.ok("you stand there: it is gone at once", spot.over == true and c.gone[spot.set[1]] == true)
  c.car, s.me = nil, {x = 0, y = 0, z = 0} c.tick() T.wait(100) T.ok("once after a storm", #C.spots() == 0) c.phase("warned") c.tick() c.phase("after") c.tick() T.wait(100) T.ok("after the next one again", #C.spots() == 1) s.mission = true c.tick() T.ok("never in a mission", #C.spots() == 0)
end)
T.case("the streets: helping the neighbours", function()
  local C, c = streets("litter", "sweepers") if not C then return end
  T.set("dice", function() return 0.25 end) T.purse(100, 0) T.need("st").helped = 0 c.phase("after") c.hour = 2 c.tick() T.wait(100) c.tick() T.wait(100) T.ok("nobody sweeps at night", #c.people == 0) c.hour, c.room = 12, 0 c.tick() T.wait(100) T.ok("nor when there are enough people", #c.people == 0) c.room = 3 c.tick() T.wait(100)
  local spot = C.spots()[1] T.ok("two with brooms at the spot", #c.people == 2 and c.people[1].o.pose == "sweep" and #spot.people == 2, #c.people) if #c.people < 2 then return end
  c.tick() T.ok("you can help", c.offer and c.offer.text == "Help them", c.offer and c.offer.text) if not c.offer then return end
  T.mark() c.offer.fn() T.ok("with your own hands", T.get("work") ~= nil and s.pose == "sweep") c.tick() T.ok("no prompt meanwhile", c.offer == nil) T.need("stopWork")() c.tick() T.ok("broken off: it can be done later", c.offer ~= nil and not spot.clean)
  local thing = spot.set[1] c.offer.fn() works() T.wait(60) local k, d = T.sent("deed") T.ok("the spot is clean", spot.clean == true and c.gone[thing] == true and #spot.set == 0) T.ok("a good deed, a little calm, a line in the diary, and no money", k == 1 and d.what == "storm_help" and T.sent("calm") == 1 and T.sent("diary_line") == 1 and T.sent("income") == 0 and T.purse() == 100 and T.need("st").helped == 1, k)
  T.wait(4200) T.ok("they go", #spot.people == 0) c.tick() T.wait(100) T.ok("not a second time at the same spot", c.offer == nil and #c.people == 2)
  C.clear() T.need("st").drill = true c.tick() T.wait(100) c.tick() T.wait(100) c.tick() T.ok("in a drill it is the same", c.offer ~= nil) T.mark() if c.offer then c.offer.fn() works() T.wait(60) end T.ok("but nobody hears of it", C.spots()[1].clean == true and T.sent("deed") + T.sent("calm") + T.sent("diary_line") == 0 and T.need("st").helped == 1)
  C.clear() T.need("st").drill = nil T.set("job", {kind = "cleanup", title = "x", at = vh.ticks(), spots = {}}) c.offer = nil c.tick() T.wait(100) c.tick() T.wait(100) T.ok("the paid job has its own places: nobody offers anything beside it", c.offer == nil) T.set("job", nil)
  c.tick() T.wait(100) c.tick() local left = #c.left T.need("cfg").sweepers = false c.tick() T.ok("switched off: they go, the branches stay", #c.left > left and #C.spots() == 1, #c.left - left)
end)
T.case("the streets: how it really looks", function()  -- in the game: numbers and pictures of all of it, with real people and things
  local was, C, S, vh = T.need("st"), T.need("city"), T.need("S"), T.need("_ENV").vh
  if T.get("job") then return T.skip("the streets for the picture", "a call-out is running") end
  if T.rehearsal then T.fakeVh("road_near", function(v) return {x = math.max(-3.5, math.min(3.5, v.x)), y = v.y, z = v.z}, 0 end) end      -- the small world without the game has no roads
  rows() T.fakeVh("mission", function() return false end) T.set("st", {secured = {}, damage = {}, phase = "storm", minutes = 1, level = 2, calm = 0, left = 40}) T.set("lastAt", vh.ticks())
  T.later(function() T.need("letGo")() T.set("st", was) T.need("save")() end)
  local cfg = T.need("cfg")
  local function crowd() return #vh.nearby_people(120, 48), #vh.nearby_vehicles(120, 32) end
  local people, cars = crowd() T.value("people and vehicles within 120 m before", people .. ", " .. cars) T.value("City rhythm or City traffic run", tostring(vh.better ~= nil and (vh.better.running("city-rhythm") or vh.better.running("city-traffic"))))
  C.went = 0 cfg.hurry, cfg.empty = true, true T.till(24000, function() return C.went > 0 end) T.wait(1500) local list = {} for _, r in ipairs(T.need("runners", "=storm-city")) do list[#list + 1] = {ped = r.ped, from = S.pos(r.ped)} end T.shot("storm-people-hurry") T.wait(5000)
  local far = {} for i, r in ipairs(list) do far[i] = S.there(r.ped) and string.format("%.1f m", S.far(S.pos(r.ped), r.from)) or "gone" end T.value("people sent home", C.went) T.value("how far they came in 5 s", table.concat(far, ", ")) T.game("somebody hurries home", C.went > 0, C.went)
  T.wait(12000) people, cars = crowd() T.value("people and vehicles within 120 m after 20 s of thinner streets", people .. ", " .. cars) cfg.hurry, cfg.empty = false, false T.wait(1200) T.ok("let go, and the density is the game's again", C.thin() == nil and #T.need("runners", "=storm-city") == 0)
  T.need("st").phase = "after"
  local r, degrees = vh.road_near(vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 14, z = 0})) if not r then return T.skip("things at a road", "no road near") end
  for _, kind in ipairs({"litter", "lane"}) do
    cfg[kind] = true T.set("nextSpot", vh.ticks() + 600000, "=storm-city") local spot = C.put(kind, r, math.rad(degrees or 0)) T.game(kind .. ": there is a roadside here", spot ~= nil)
    if spot then
      T.till(6000, function() return spot.set ~= nil or spot.over end) T.wait(700) local wanted = kind == "lane" and 7 or 5 T.value(kind .. ", things that stand", #(spot.set or {}) .. " of " .. wanted) T.game(kind .. ": all of them stand", spot.set ~= nil and #spot.set == wanted, #(spot.set or {}))
      for i, e in ipairs(spot.set or {}) do
        local at, ok, high = S.pos(e), pcall(vh.native, "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false) local q = vh.road_near({x = at.x, y = at.y, z = at.z})
        T.value(kind .. " " .. i .. ", " .. tostring(vh.model_name(vh.model_key(e) or 0)), string.format("above the ground %s m, against the road %.2f m, from the next lane %s m", ok and type(high) == "number" and string.format("%.2f", high) or "?", at.z - r.z, q and string.format("%.1f", S.far(q, at)) or "?"))
      end
      if kind == "litter" then cfg.sweepers = true C.invite(spot) T.wait(4500) for i, q in ipairs(spot.people) do T.value("neighbour " .. i, tostring(q.pose) .. (q.posed and "" or ", does not run")) end T.value("neighbours", #spot.people) end
      T.value(kind .. ", how far from you", string.format("%.1f m", S.far(spot.at, S.pos(me())))) T.shot("storm-street-" .. kind)
    end
    cfg[kind], cfg.sweepers = false, false T.wait(1200) T.ok(kind .. " switched off: gone", #C.spots() == 0, #C.spots())
  end
end)
T.case("paid work, with a full wallet", function()
  if not begin() then return end local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.ok("into the account", T.need("pay")(110, "x") == true and vh.bank() == bank + 110, vh.bank() - bank)
end)
T.case("money that is refused waits, a place swept is paid when it is done, one job at a time", function()
  if not begin() then return end
  local add, bank = vh.cash_add, vh.bank_add T.purse(100, 0)
  T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.ok("neither the wallet nor the account takes it: kept, and said", T.need("pay")(110, "x") == false and #(T.need("st").owed or {}) == 1 and T.told("your money waits"), T.notices())
  local function owed() return #(T.need("st").owed or {}) end
  look(1) T.ok("still refused: still kept", owed() == 1 and T.purse() == 100, T.purse())
  T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) T.mark() look(1) T.wait(60) T.ok("then it is paid, once", T.purse() == 210 and owed() == 0 and T.sent("income") == 1, T.purse())
  look(1) T.ok("and not again", T.purse() == 210, T.purse())
  T.need("st").phase, T.need("st").left = "after", 40 T.mark() T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300) if not T.get("job") then return T.fail("no cleaning") end
  T.wait(1100) local n, v = T.sent("job_on") T.ok("the job mods hear that you are at work", n == 1 and v.from == "storm" and v.id == "cleanup" and v.on == true, n)
  for _ = 1, 2 do s.prompt.on_use() works() end T.ok("two places swept: paid already", T.purse() == 290, T.purse())
  T.mark() T.emit("player_spawned", {}) T.wait(1200) n, v = T.sent("job_on") T.ok("down or arrested in the middle: what was earned stays, the job is over for everybody", T.get("job") == nil and T.purse() == 290 and n == 1 and v.on == false, T.purse())
  T.emit("job_on", {from = "taxi", id = "fare", on = true}) T.wait(60) T.mark() T.emit("job_ask", {}) T.wait(60) local _, o = T.sent("job_offer")
  T.ok("a fare elsewhere: the offer says what comes first", o and o.ok == false and o.why == "First finish the job you are doing", o and tostring(o.why))
  T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300) T.ok("and taking it says the same", T.get("job") == nil and T.told("First finish the job you are doing"), T.notices())
  T.need("st").phase = "storm" T.need("cfg").chase = true T.ok("no chase either", T.need("chase").why() == "First finish the job you are doing", tostring(T.need("chase").why())) T.need("st").phase = "after"
  T.emit("job_on", {from = "taxi", id = "fare", on = false}) T.wait(60) s.mission = true T.mark() T.emit("job_take", {from = "storm", id = "cleanup"}) T.wait(300) T.ok("not free: a no with a word", T.get("job") == nil and T.told("Not now"), T.notices()) s.mission = false
  T.need("st").phase, T.need("st").level = "storm", 2 pcall(T.set, "askedAt", -1e9) T.mark() T.emit("storm_ask", {}) T.emit("storm_ask", {}) T.emit("storm_ask", {}) T.wait(60) n, v = T.sent("storm_state") T.ok("three start in the middle of the storm and ask at once: it is said again, once", n == 1 and v.state == "on" and v.level == 2, n)
  pcall(T.set, "askedAt", -1e9)
  T.need("st").phase = nil T.mark() T.emit("storm_ask", {}) T.wait(60) n, v = T.sent("storm_state") T.ok("under a clear sky it says so: calm", n == 1 and v.state == "calm", n)
  pcall(T.set, "askedAt", -1e9) T.need("st").phase = "after" T.mark() T.emit("storm_ask", {}) T.wait(60) n, v = T.sent("storm_state") T.ok("while the cleaning up goes on: over", n >= 1 and v.state == "over", n)
  T.need("st").drill = true pcall(T.set, "askedAt", -1e9) T.mark() T.emit("storm_ask", {}) T.wait(60) n, v = T.sent("storm_state") T.ok("after a drill nobody hears of a storm that is over", T.sent("storm_state") == 0, T.sent("storm_state")) T.set("lastAt", vh.ticks()) T.need("st").left = 0 look() T.ok("and when the drill is done with, it is one no longer", phase() == nil and T.need("st").drill == nil)
  -- a clear sky is said again before an hour of silence is over, and after you came back from a hospital, a cell or another save
  calm() T.need("st").phase = nil
  pcall(T.set, "toldAt", vh.ticks() - 49 * 60000) T.mark() look() T.wait(60) T.ok("49 minutes after the last word: nothing yet", T.sent("storm_state") == 0, T.sent("storm_state"))
  pcall(T.set, "toldAt", vh.ticks() - 51 * 60000) T.mark() look() T.wait(60) n, v = T.sent("storm_state") T.ok("after 50 minutes of a clear sky: calm, so that nobody asks the weather by its name", n == 1 and v.state == "calm", n)
  T.mark() look() T.wait(60) T.ok("and not at every look", T.sent("storm_state") == 0, T.sent("storm_state"))
  T.need("st").phase, T.need("st").level = "storm", 2 T.mark() T.emit("player_spawned", {}) T.wait(3300) n, v = T.sent("storm_state") T.ok("back from a hospital or a cell in a storm: it is said again", n == 1 and v.state == "on", T.sent("storm_state"))
  T.need("st").phase = nil T.mark() T.emit("player_spawned", {}) T.wait(3300) n, v = T.sent("storm_state") T.ok("and under a clear sky as well", n == 1 and v.state == "calm", n)
  -- the minutes of a storm are written once a minute, not at every look
  T.need("st").phase, T.need("st").minutes = "storm", 1 s.now, s.next = "Thunderstorm", "Thunderstorm" pcall(T.set, "savedAt", -1e9) T.set("lastAt", vh.ticks())
  local own = T.need("_ENV").vh local writes, set = 0, own.store.set own.store.set = function(...) writes = writes + 1 return set(...) end T.later(function() own.store.set = set end)
  for _ = 1, 6 do look() end own.store.set = set T.ok("six looks at a storm that goes on: one write", writes == 1 and phase() == "storm", writes)
  T.need("st").phase = nil
end)
-- The part itself goes off and on again, as the switch on the mods page does it. Last in the file: what the lines above hold of the mod is of the one that ran before.
local BUNDLE = "@better-life/main.lua"
local function part(id, on) T.need("switchPart", BUNDLE)(id, on) T.till(3000, function() return (T.need("running", BUNDLE)[id] ~= nil) == on end) T.wait(300) end
T.case("switched off in the middle of a storm: over for everybody, and the storm goes on when it is on again", function()
  if not begin() then return end
  home("My flat", 0) storm(2) T.ok("a storm", phase() == "storm")
  T.mark() part("storm", false)
  local n, v = T.sent("storm_state")
  T.ok("off: everybody hears that it is over, once", n == 1 and v.state == "over", n)
  T.ok("nobody is paid or charged for it", T.sent("income") == 0 and T.sent("bill") == 0 and T.sent("job_on") == 0, T.sent("job_on"))
  T.mark() part("storm", true) T.wait(4500)
  n, v = T.sent("storm_state")
  T.ok("on again: the storm of the save is still there and is said again", T.need("st").phase == "storm" and n >= 1 and v.state == "on", tostring(T.need("st").phase) .. ", " .. n)
  T.need("st").phase = nil T.need("save")()
end)
