-- Test of Photo mode (docs/mod-tests.md): every row it switches, and that each one is back as it was. The menu's rows are the
-- test's own table but in the last case; the world never really stops (the test's own clock could stand with it).
local SCALE, SPEED, FREEZE = "MISC::SET_TIME_SCALE", "Time & weather/Game speed", "Time & weather/Stop the clock"
local CLEAN, CAMERA, FILTER = "View/Clean recording mode", "View/Freecam", "View/Vision filter"
local KEY, NEXT, TIMER, WORLD = "Photo mode on / off", "Next screen filter", "Self-timer", "The world while photographing"
local STOP, SLOW, RUN = 1, 2, 3
local rows, missing
local function text() return string.format("camera %s, clean %s, clock %s, speed %s, filter %s", rows[CAMERA], rows[CLEAN], rows[FREEZE], rows[SPEED], rows[FILTER]) end
local function are(camera, clean, clock, speed, filter)
  return rows[CAMERA] == camera and rows[CLEAN] == clean and rows[FREEZE] == clock and rows[SPEED] == speed and rows[FILTER] == filter
end
local function stage()
  rows, missing = {[CAMERA] = false, [CLEAN] = false, [FREEZE] = false, [SPEED] = 1, [FILTER] = 1}, nil
  T.fake(SCALE, nil)
  T.fakeVh("row_state", function(tab, label)
    local k = tab .. "/" .. label
    if rows[k] == nil then error("no row " .. k) end
    if k == missing then return nil, "a Lab row" end
    return true, rows[k]
  end)
  T.fakeVh("row", function(tab, label, value)
    local k = tab .. "/" .. label
    if rows[k] == nil then error("no row " .. k) end
    if k == missing then return nil, "a Lab row" end
    if value == nil then value = type(rows[k]) == "number" and rows[k] + 1 or not rows[k] end
    rows[k] = value
    return true, value
  end)
  T.set("menuOpen", false)
  T.later(function() if T.need("active") then T.key(KEY) end T.set("timerAt", nil) end)
end

T.case("on and off again", function()
  stage()
  local used = T.need("shots")
  T.ok("off at first", T.says("Photo mode") == "off", T.says("Photo mode"))
  T.key(KEY) T.wait(200)
  T.ok("camera, no VINCO on screen, the clock stands", are(true, true, true, 1, 1) and T.says("Photo mode") == "ON", text())
  T.switch("the world stands", SCALE, 0, 1)
  T.ok("it is counted and told to the guide", T.says("Used") == used + 1 .. " times" and T.sent("photo_on") == 1, T.says("Used"))
  T.mark() for _ = 1, 10 do T.wait(1) end                    -- by pictures, not by the clock
  T.ok("again each moment, so that nothing else starts it", T.called(SCALE) >= 10, T.called(SCALE) .. " times in ten pictures")
  T.mark() T.key(KEY) T.wait(200)
  T.ok("all back", are(false, false, false, 1, 1) and T.says("Photo mode") == "off" and T.told("photo mode off"), text())
  T.switch("the world runs", SCALE, 1, 1)
  T.key(KEY) T.wait(200) T.ok("on once more", T.says("Photo mode") == "ON", T.says("Photo mode"))
  T.need("P").stop() T.need("stop")() T.wait(100)
  T.ok("the mod is switched off while it is on: all back, the world runs", are(false, false, false, 1, 1) and T.says("Photo mode") == "off", text())
  T.switch("the clock of the world as well", SCALE, 1, 1)
end)

T.case("the game ended while it was on", function()
  stage()
  T.key(KEY) T.wait(200)
  local lent = vh.store.get("cfg.lent", nil)
  T.ok("what it borrowed is written down", type(lent) == "table" and lent.clock == false and lent.speed == 1 and lent.filter == 1)
  T.key(KEY) T.wait(200)
  T.ok("and forgotten when all is back", vh.store.get("cfg.lent", nil) == nil)
  rows[FREEZE], rows[SPEED], rows[FILTER] = true, 4, 5
  vh.store.set("cfg.lent", lent)
  T.need("recover")()
  T.ok("the next start gives it back", are(false, false, false, 1, 1) and vh.store.get("cfg.lent", nil) == nil, text())
  rows[FREEZE] = true
  T.need("recover")()
  T.ok("nothing borrowed: what you set yourself stays", rows[FREEZE] == true, text())
end)

T.case("back as it was, not simply off", function()
  stage()
  rows[CAMERA], rows[CLEAN], rows[FREEZE], rows[SPEED], rows[FILTER] = true, true, true, 3, 4
  T.press(KEY) T.key(NEXT) T.key(NEXT)
  T.ok("the filter key goes on", rows[FILTER] == 6, text())
  T.press(KEY)
  T.ok("everything you had on is on", are(true, true, true, 3, 4), text())
  T.key(NEXT)
  T.ok("without photo mode the filter key does nothing", rows[FILTER] == 4, text())
end)

T.case("your settings", function()
  stage()
  T.toggle("Start the free camera", false) T.toggle("Freeze the clock", false) T.choose(WORLD, RUN)
  T.mark() T.key(KEY) T.wait(200)
  T.ok("without camera and clock", are(false, true, false, 1, 1), text())
  T.ok("the world keeps running", T.called(SCALE) == 0, T.called(SCALE) .. " times")
  T.key(KEY)
  T.choose(WORLD, SLOW) T.mark() T.key(KEY) T.wait(200)
  T.ok("slow: the menu's own speed row, x0.25", rows[SPEED] == 4 and T.called(SCALE) == 0, text())
  T.key(KEY)
  T.ok("full speed again", rows[SPEED] == 1 and T.last(SCALE) == 1, text())
end)

T.case("the self-timer", function()
  stage()
  local shown = {}
  T.fakeVh("draw_text", function(t) shown[t] = true end)
  T.slide(TIMER, 2)
  T.mark() T.key(TIMER) T.wait(300)
  T.ok("it says so and waits", T.told("in 2 seconds") and T.says("Photo mode") == "in a moment" and rows[CAMERA] == false, T.says("Photo mode"))
  T.wait(1300)
  T.ok("still running", rows[CLEAN] == false)
  T.wait(700)
  T.ok("two seconds later it is on", T.says("Photo mode") == "ON" and are(true, true, true, 1, 1) and shown["2"] and shown["1"], text())
  T.press("With the self-timer") T.wait(200)
  T.ok("the same key ends it", T.says("Photo mode") == "off" and are(false, false, false, 1, 1), text())
  T.key(TIMER) T.emit("player_died", {}) T.wait(2400)
  T.ok("dead before the time is up: nothing", T.says("Photo mode") == "off" and rows[CLEAN] == false, T.says("Photo mode"))
  T.key(TIMER) T.wait(300) T.key(KEY)
  T.ok("the photo key does not wait for it", T.says("Photo mode") == "ON")
  T.wait(2200) T.key(KEY) T.wait(300)
  T.ok("and off is off, the timer is forgotten", T.says("Photo mode") == "off" and rows[CLEAN] == false, T.says("Photo mode") .. ", " .. text())
end)

T.case("the menu open, and dying", function()
  stage()
  T.key(KEY) T.wait(100)
  T.emit("menu_opened", {}) T.wait(300)
  T.switch("with the menu open the world runs", SCALE, 1, 1)
  T.emit("menu_closed", {}) T.wait(300)
  T.switch("closed: it stands again", SCALE, 0, 1)
  T.emit("player_died", {}) T.wait(300)
  T.ok("dead: everything back", T.says("Photo mode") == "off" and are(false, false, false, 1, 1), text())
  T.switch("dead: the world runs", SCALE, 1, 1)
  rows[FILTER] = 3 T.key(KEY) T.wait(100) T.key(NEXT) T.ok("on once more", T.says("Photo mode") == "ON" and are(true, true, true, 1, 4), text())
  T.mark() T.emit("player_spawned", {}) T.wait(300)
  T.ok("a save is loaded while it is on: everything back, and it is said", T.says("Photo mode") == "off" and are(false, false, false, 1, 3) and T.told("photo mode off"), text())
  T.switch("a load: the world runs", SCALE, 1, 1)
  T.mark() for _ = 1, 10 do T.wait(1) end T.ok("and nothing stops it again", T.called(SCALE) == 0, T.called(SCALE) .. " times in ten pictures")
  T.press("With the self-timer") T.ok("the self-timer runs", T.says("Photo mode") == "in a moment", T.says("Photo mode")) T.emit("player_spawned", {}) T.wait(100) T.ok("and is over with a load", T.says("Photo mode") == "off" and T.get("timerAt") == nil, T.says("Photo mode"))
end)

T.case("a row the menu refuses", function()
  stage()
  missing = CAMERA
  T.key(KEY) T.wait(100)
  T.ok("the rest works", are(false, true, true, 1, 1) and T.says("Photo mode") == "ON", text())
  T.key(KEY)
  T.ok("and goes back", are(false, false, false, 1, 1), text())
end)

-- The shutter (studio.lua). A camera of the test's own stands where the player stands and looks north; who stands where, the hour and the
-- rain are its word.
local FOLLOW = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY"
local at, who, people, cars, hour, rain, day, speed, hidden, health
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function studio()
  stage()
  at, who, people, cars, hour, rain, day, speed, hidden, health = {}, {}, {}, {}, 12, 0, 740001, 0, false, 1
  local S, P = T.need("S", "=photo-studio"), T.need("P")
  local was = {}
  for k, f in pairs({day = function() return day end, hour = function() return hour end, free = function() return true end, area = function() return "Ocean Beach" end, room = function() return 3 end}) do was[k], S[k] = S[k], f end
  T.later(function() P.drop() S.clear("test", "now") for k, f in pairs(was) do S[k] = f end T.set("spots", {}, "=photo-studio") T.need("build")() end)
  local album, book = T.need("album", "=photo-studio"), P.book()
  T.keep(book) T.later(function() vh.store.set("orders", book) end)
  T.set("album", {}, "=photo-studio") T.later(function() T.set("album", album, "=photo-studio") vh.store.set("album", album) end)
  book.done, book.count, book.sum = {}, 0, 0
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] or {x = 0, y = -50, z = 5} end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end) T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return who[id(e)] == "dead" end)
  T.fake("ENTITY::IS_ENTITY_OCCLUDED", function() return hidden end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("PED::IS_PED_HUMAN", function(e) return who[id(e)] ~= "deer" end) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("PED::IS_PED_IN_MELEE_COMBAT", function(e) return who[id(e)] == "fight" end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return health end) T.fake("MISC::GET_RAIN_LEVEL", function() return rain end)
  T.fake("CAM::GET_FINAL_RENDERED_CAM_COORD", function() return {x = 0, y = 0, z = 5} end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fakeVh("world_to_screen", function(x, y, z) if y <= .1 then return nil end return .5 + x / y * .9, .5 - (z - 5) / y * 1.6 end)
  T.fakeVh("nearby_people", function() return people end) T.fakeVh("nearby_vehicles", function() return cars end)
  T.fakeVh("story_person", function(e) return who[id(e)] == "story" end) T.fakeVh("mission", function() return false end)
  T.fakeVh("model_key", function(e) return e end) T.fakeVh("model_name", function(k) local w = who[id(k)] return w == "deer" and "crm_deer_whitetailed_m_00" or w == "car" and "sultan" or "a_m_y_someone" end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 5}, 0 end)
  return P, S
end
local made = 0
local function subject(kind, x, y)                             -- stands for somebody or something; the stage says where and what
  made = made + 1
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 100, y = 200 + made, z = 10}, 0)
  T.later(function() vh.delete(e) end)
  who[id(e)] = kind put(e, x, y)
  local list = (kind == "car") and cars or people list[#list + 1] = e
  return e
end
local function shoot() T.set("lastShot", -1e9, "=photo-studio") T.mark() T.press("Take a picture") T.wait(100) return T.sent("photo") end

T.case("three pictures: good, too small, not in it", function()
  local P = studio()
  local p = subject("person", 0, 6)
  local k, v = shoot() T.ok("head to toe in the middle: 5 of 5", k == 1 and v.what == "person" and v.mark == 5 and v.who == id(p) and v.area == "Ocean Beach" and v.near, v and v.mark)
  put(p, 0, 60) k, v = shoot() T.ok("60 m away: too small", v.mark == 1 and T.told("Too small"), v.mark)
  put(p, 0, 12) k, v = shoot() T.ok("12 m: a little small", v.mark == 3 or v.mark == 4, v.mark)
  put(p, 2.6, 6) k, v = shoot() T.ok("at the edge", v.mark == 3 and T.told("edge"), v.mark)
  put(p, 0, 6) hidden = true k, v = shoot() T.ok("behind a wall", v.mark == 3 and T.told("in front of it"), v.mark) hidden = false
  put(p, 0, 1.2) k, v = shoot() T.ok("much too close", v == nil or v.mark <= 3, v and v.mark)
  put(p, 0, -6) k = shoot() T.ok("behind you: nothing", k == 0 and T.told("nothing to see"), T.notices())
  T.ok("the album keeps them", #P.album() >= 5 and P.line(P.album()[1]):find("Ocean Beach, today, 12:00") ~= nil, P.line(P.album()[1]))
end)

T.case("what it is", function()
  local P = studio()
  local p = subject("story", 0, 6)
  T.ok("nobody of the story", shoot() == 0 and T.told("people of the story"), T.notices())
  who[id(p)] = "deer" put(p, 0, 5) local _, v = shoot() T.ok("a deer", v.what == "animal" and v.name == "Deer", v.what)
  who[id(p)] = "dead" put(p, 0, 4) _, v = shoot() T.ok("somebody on the ground", v.what == "body", v.what) who[id(p)] = "fight" put(p, 0, 6) _, v = shoot() T.ok("a fight", v.what == "fight", v.what)
  put(p, 0, -5) local c = subject("car", 0, 9) _, v = shoot() T.ok("a car, by name", v.what == "car" and v.name == "Sultan", v.name) health = .3 _, v = shoot() T.ok("a wreck is evidence", v.what == "crash", v.what)
  for i = 1, 40 do put(c, 0, 9) shoot() end T.ok("30 in the album at most", #P.album() == 30, #P.album())
  T.mark() T.emit("docs_ask", {}) T.wait(100) local k, d = T.sent("docs") T.ok("and in the phone's documents", k == 1 and #d.list[1].items == 20, k)
end)

T.case("an order from taking it to the money", function()
  local P = studio()
  T.purse(0)
  T.ok("three each day", #P.offers() == 3, #P.offers())
  local first = P.offers()[1].id day = day + 1 T.ok("others tomorrow", P.offers()[1].id ~= first, P.offers()[1].id)
  for i, sum in ipairs({150, 300, 450, 650, 900}) do T.ok(i .. " of 5: $" .. sum, P.pay[i] == sum) end
  P.take("night") T.ok("taken", P.job() ~= nil and T.says("Your order"):find("Vice Style") ~= nil, T.says("Your order"))
  local p = subject("person", 0, 6) shoot() T.ok("not by day", T.told("has to be night") and P.job().tries == 0, T.notices())
  hour = 22 put(p, 0, 12) shoot() local best = P.job().best T.ok("send it, or try again", T.panel() ~= nil and best and best < 5, T.panel() and T.panel().text) T.shot("order")
  T.answer("no") T.wait(100) put(p, 0, 6) T.mark() shoot() T.wait(200)
  local k, o = T.sent("job_over") local n, i = T.sent("income")
  T.ok("5 of 5 is sent at once: $900", vh.cash() == 900 and P.job() == nil and k == 1 and o.stars == 5 and o.good and n == 1 and i.sum == 900, vh.cash()) T.ok("the paper prints it", T.sent("news") == 1)
  T.ok("sold once a day", (function() for _, x in ipairs(P.offers()) do if x.id == "night" then return false end end return true end)())
  P.take("rain") shoot() T.ok("no rain, no picture", T.told("has to rain"), T.notices()) rain = .6 put(p, 0, 12) shoot() T.answer("yes") T.wait(200) T.ok("the best one sent", P.job() == nil and vh.cash() > 900, vh.cash()) rain = 0
  P.take("fast") local c = subject("car", 0, 9) shoot() T.ok("the car stands", T.told("too slow"), T.notices()) speed = 25 shoot() T.wait(200) T.ok("and now it does not", P.job() == nil or P.job().best ~= nil, T.notices()) P.drop() speed = 0 cars = {}
  T.emit("place_found", {["for"] = "photo-mode", list = {{name = "Hotel", kind = "hotel", x = 0, y = 40, ground = 5}}}) T.wait(100) T.mark() P.take("house") hour = 12
  T.ok("the house is on the map", T.sent("guide_to") == 1 and P.job().at.y == 40) shoot() T.wait(200) T.ok("the whole house by day", P.job() == nil or (P.job().best or 0) >= 3, T.notices())
  if P.job() then P.drop() end
end)

T.case("too late, given back, and the part Work", function()
  local P = studio()
  T.mark() T.emit("job_ask", {}) T.wait(100) local k, o = T.sent("job_offer") T.ok("offered to the part Work", k == 3 and o.from == "photo-mode" and o.pay == 650 and o.ok, k)
  T.emit("job_take", {from = "photo-mode", id = "street"}) T.wait(100) T.ok("taken there", P.job() and P.job().o.id == "street")
  T.mark() T.press("Give the order back") T.wait(100) k, o = T.sent("job_over") T.ok("given back: told", k == 1 and o.good == false and P.job() == nil, k)
  P.take("street") T.wait(1100)
  do local told, tell = 0, vh.task_line T.fakeVh("task_line", function(id, l) if id == "photo" and l then told = told + 1 end return tell(id, l) end) T.wait(2000) T.fakeVh("task_line", tell)
    T.ok("the line of the order is told again before the menu takes it away", told >= 4 and T.task("photo") ~= nil, told .. " times in two seconds") end
  P.job().till = vh.ticks() - 1 T.mark() P.step(vh.ticks()) T.ok("nobody waits for ever", P.job() == nil and T.told("did not wait"), T.notices())
  for _, w in ipairs({{"off", 1}, {"load", 0}, {"undo", 0}, {"fresh", 0}}) do
    P.take("street") T.wait(100) T.mark() P.stop(w[1]) T.wait(100)
    T.ok("the mod ends, " .. w[1] .. (w[2] == 1 and ": the part Work hears it" or ": nothing goes into the record of the loaded save"), P.job() == nil and T.sent("job_over") == w[2], T.sent("job_over"))
  end
  P.take("street") T.wait(200) T.ok("an order once more", P.job() ~= nil)
  T.fakeVh("mission", function() return true end) T.mark() T.emit("job_ask", {}) T.wait(100) T.ok("in a mission nothing is offered to the part Work", T.sent("job_offer") == 0, T.sent("job_offer"))
  P.shoot() T.ok("no picture in a mission, and it says so", T.told("not in a mission"), T.notices())
  T.mark() P.step(vh.ticks()) k, o = T.sent("job_over")
  T.ok("a mission begins: the order is over, unpaid, its line and its mark are gone", P.job() == nil and k == 1 and o.good == false and o.pay == 0 and T.task("photo") == nil and T.sent("guide_off") == 1, k)
  T.fakeVh("mission", function() return false end)
  T.wait(600) T.ok("and the line goes with the order", T.task("photo") == nil, tostring(T.task("photo")))
  local p = subject("person", 0, 6) P.take("street") T.key(KEY) shoot() T.ok("in photo mode nothing is shown", T.notices() == "", T.notices()) T.mark() T.key(KEY) T.wait(100) T.ok("afterwards it is", T.told("Photo"), T.notices())
end)

T.case("the famous one", function()
  local P, S = studio()
  T.purse(1000)
  local function begin()
    P.take("star") T.ok("somewhere near", P.star ~= nil and S.far(P.star.at, {x = 0, y = 0}) > 80, T.notices())
    P.star.at = {x = 0, y = 7, z = 5} P.step(vh.ticks()) T.wait(1500)
    local s = P.star T.ok("two people: the star and a bodyguard", s and s.q ~= nil and s.guard ~= nil, T.notices()) if not (s and s.q and s.guard) then return end
    put(s.q.ped, 0, 6) put(s.guard.ped, 1.5, 6) people = {s.q.ped, s.guard.ped} T.fakeVh("story_person", function() return false end)
    T.fakeVh("story_person", function(p) return p == s.q.ped or p == s.guard.ped end)      -- as in the game: whoever a script made
    shoot() T.ok("a picture of the star, not of the guard", s.got == 5 and T.told("get away"), s.got) return s
  end
  local s = begin() if not s then return end
  T.shot("star") P.step(vh.ticks()) T.ok("the bodyguard comes", T.called(FOLLOW) >= 1) put(s.guard.ped, 1, 1) P.step(vh.ticks()) T.ok("and wants it gone", T.panel() ~= nil and T.panel().text:find("Delete") ~= nil)
  T.answer("delete") T.wait(100) T.ok("deleted: nothing to sell", P.job() ~= nil and P.job().best == nil and s.got == nil)
  put(s.guard.ped, 1.5, 6) shoot() put(s.guard.ped, 1, 1) P.step(vh.ticks()) T.answer("no") T.wait(100) put(me(), 0, -60) P.step(vh.ticks()) T.wait(100)
  T.ok("50 m away it is yours: $900", vh.cash() == 1900 and P.job() == nil and P.star == nil, vh.cash())
  put(me(), 0, 0) S.clear("test", "now") P.book().done = {} s = begin() if not s then return end
  local take = vh.cash_take T.fakeVh("cash_take", function() return false, "save protection is on" end)
  put(s.guard.ped, 1, 1) P.step(vh.ticks()) T.mark() T.answer("pay") T.wait(100) T.fakeVh("cash_take", take)
  T.ok("the money cannot be taken: it says why, and the picture goes", T.told("not paid: save protection is on") and T.told("deleted") and s.got == nil and P.job() ~= nil, T.notices())
  put(s.guard.ped, 1.5, 6) shoot() put(s.guard.ped, 1, 1) P.step(vh.ticks()) T.answer("no") T.wait(100) put(me(), 0, -60)
  local add, bank = vh.cash_add, vh.bank_add T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "the bank does not answer" end)
  T.mark() for _ = 1, 4 do P.step(vh.ticks()) end T.wait(100)
  T.ok("away from him, but nobody books the money: said once, not every second", select(2, T.notices():gsub("not paid", "")) == 1 and P.job() ~= nil, T.notices())
  T.fakeVh("bank_add", bank) local had = vh.bank() P.job().handAt = 0 P.step(vh.ticks()) T.wait(100) T.fakeVh("cash_add", add)
  T.ok("a full wallet: it goes into the account", vh.bank() == had + 900 and P.job() == nil and P.star == nil, vh.bank())
  put(me(), 0, 0) S.clear("test", "now") P.book().done = {} T.purse(1900) s = begin() if not s then return end
  put(s.guard.ped, 1, 1) P.step(vh.ticks()) T.answer("pay") T.wait(100) T.ok("or $120 and he looks away", vh.cash() == 1900 - 120 + 900 and P.star == nil, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 120, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

T.case("before and after: the same picture once more", function()
  local P = studio()
  local had = P.sides() T.set("sides", {}, "=photo-studio") T.later(function() T.set("sides", had, "=photo-studio") vh.store.set("pairs", had) T.set("again", nil, "=photo-studio") vh.store.set("again", nil) end)
  local rot = 1.0 T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = rot} end)
  local cam = {x = 0, y = 0, z = 5} T.fake("CAM::GET_FINAL_RENDERED_CAM_COORD", function() return cam end)
  subject("person", 0, 6) shoot() T.ok("the album knows where you stood", P.album()[1].from ~= nil and math.abs(P.album()[1].from.look - math.deg(1)) < .1)
  P.goAgain(1) T.ok("the way back", T.sent("guide_to") == 1 and P.again() ~= nil)
  shoot() T.ok("at once nothing has changed", P.again() ~= nil and T.told("nothing has changed"), T.notices())
  hour = 21 rain = .5
  cam = {x = 20, y = 0, z = 5} shoot() T.ok("20 m off: it says how far", T.told("a little further"), T.notices())
  cam = {x = 2, y = 0, z = 5} rot = 3.0 shoot() T.ok("the wrong way", T.told("the other way"), T.notices())
  rot = 1.1 T.emit("save_loaded", {matched = true, older = false}) T.wait(60) T.ok("a load keeps it", P.again() ~= nil)
  shoot() T.ok("both side by side", #P.sides() == 1 and P.again() == nil and P.side(P.sides()[1]) == "12:00, clear | 21:00, rain, the same day", P.sides()[1] and P.side(P.sides()[1]))
  T.mark() T.emit("docs_ask", {}) T.wait(100) local _, d = T.sent("docs") T.ok("in the documents as well", d.list[1].items[#d.list[1].items].text:find("12:00, clear", 1, true) ~= nil)
  cam = {x = 900, y = 0, z = 5} P.goAgain(1) local k = shoot() T.ok("far away the shutter does what it always does", P.again() ~= nil and k == 0 or k == 1) P.stopAgain() T.ok("left", P.again() == nil)
end)

T.case("in the game: the menu's real rows", function()
  T.fake(SCALE, nil)
  T.later(function() if T.need("active") then T.key(KEY) end end)
  local was, now, off, seen = {}, {}, {}, {}
  local function look(into)
    for _, k in ipairs({CAMERA, CLEAN, FREEZE, SPEED, FILTER}) do
      local ok, s = vh.row_state(k:match("(.*)/(.*)"))
      if not ok then T.fail("the row " .. k, s) end
      into[#into + 1] = tostring(s)
    end
    return table.concat(into, ", ")
  end
  T.choose(WORLD, SLOW)
  local before = look(was)
  T.key(KEY) T.wait(1500)
  T.game("camera, clean, clock and a quarter of the speed", look(now) == "true, true, true, 4, " .. was[5], table.concat(now, ", "))
  T.shot("on")
  T.key(KEY) T.wait(500)
  T.ok("everything as before", look(off) == before, table.concat(off, ", ") .. ", before " .. before)
end)

T.case("in the game: a person in front of the camera", function()
  local P = T.need("P")
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 5, z = 0})
  local cam, p = vh.native("CAM::GET_GAMEPLAY_CAM_ROT", 2), vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)      -- before the camera, which does not look where the body does, and to its left: you stand at the right of the picture
  if type(cam) == "table" and cam.z and p then local side = cam.z + 0.25 ahead = {x = p.x - math.sin(side) * 5, y = p.y + math.cos(side) * 5, z = p.z} end
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), ahead, 0)
  if not e then return T.skip("somebody to photograph", "the game made nobody: experimental spawning is off") end
  P.made[tostring(e)] = true
  T.later(function() P.made[tostring(e)] = nil vh.delete(e) end)
  T.wait(2500)
  local found
  for _, x in ipairs(P.look()) do if x.e == e then found = x end end
  T.value("person 5 m ahead", found and string.format("size %.2f at %.2f, %.2f, %.1f m, hidden %s, mark %d", found.f.size, found.f.x, found.f.y, found.f.far, tostring(found.f.hidden), found.mark) or "not in the picture")
  T.game("the camera sees them, with a mark", found ~= nil and found.mark >= 2, found and found.mark)
  T.shot("subject")
end)
