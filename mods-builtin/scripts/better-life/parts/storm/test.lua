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
  for _, id in ipairs({"on", "from", "warn", "damage", "calls"}) do local was = cfg[id] T.later(function() cfg[id] = was end) if id == "from" then cfg[id] = 2 else cfg[id] = true end end
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("paused", function() return false end) T.fakeVh("translate", function(text) return text end)
  T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", function() return 1 end) T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", function() return 2 end)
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
T.case("the drill", function()
  if not begin() then return end
  home("My flat") T.press("Storm drill") T.ok("a warning without a cloud", phase() == "warned" and T.sent("news") == 0, tostring(phase())) look(1) T.ok("then the storm", phase() == "storm") for _ = 1, 10 do look(1) end
  T.set("drill", 0) look(1) look(1) T.ok("no damage, no news", phase() == "after" and #T.need("st").damage == 0 and T.sent("news") == 0 and T.sent("mail") == 0, tostring(phase()))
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
