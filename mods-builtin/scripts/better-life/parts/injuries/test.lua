-- Test of Injuries (docs/mod-tests.md): each wound, what it does to you, and what helps against it.
local MOVE, LIFE, STAMINA, DRUNK, SHAKE = "PED::SET_PED_MOVE_RATE_OVERRIDE", "ENTITY::SET_ENTITY_HEALTH", "PED::_CHANGE_PED_STAMINA", "PED::_SET_PED_DRUNKNESS", "CAM::SHAKE_GAMEPLAY_CAM"
local cfg = T.need("cfg")
local wound = T.need("wound")
local function wounds() return T.need("wounds") end
local function list() return T.says("Wounds") end
local function healed()                                      -- a case begins and ends without a wound, a pain killer or a clinic
  T.need("healAll")("test")
  for _, k in ipairs({"painUntil", "adrenalineUntil", "busyUntil"}) do T.set(k, 0) end
  T.set("inside", nil)
  T.wait(300)
end
local function start() healed() T.keep(T.need("stock")) T.later(healed) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end

T.case("which hit makes which wound", function()
  start()
  for _, w in ipairs({{"shot", "arm", .05, "Graze, arm", .3}, {"shot", "leg", .12, "Gunshot wound, leg", 1}, {"shot", "leg", .30, "Shattered bone, leg", 1.6}, {"shot", "chest", .15, "Gunshot wound, lung", 1},
                      {"shot", "belly", .20, "Inner bleeding, belly", .8}, {"stab", "arm", .03, "Cut, arm", .3}, {"stab", "arm", .08, "Stab wound, arm", 1.2}, {"stab", "chest", .20, "Stab wound, lung", 1.6},
                      {"blow", "head", .10, "Concussion", 0}, {"blow", "arm", .25, "Broken arm", 0}, {"blow", "leg", .05, nil}, {"fall", "leg", .05, nil}, {"fall", "leg", .15, "Sprained ankle", 0},
                      {"fall", "leg", .30, "Broken leg", 0}, {"crash", "head", .15, "Concussion", 0}, {"crash", "head", .40, "Broken arm", 0}}) do
    healed()
    wound(w[1], w[2], w[3])
    local got = wounds()[1]
    local text = got and string.format("%s, bleeding %.1f", got.name, got.bleed) or "none"
    T.ok(string.format("%s, %s, %.0f %% of the health", w[1], w[2], w[3] * 100), (got and got.name) == w[4] and (not got or math.abs(got.bleed - w[5]) < .01), text)
  end
end)

T.case("with Bleeding out: down at its floor, and nothing goes on while you lie there", function()
  start()
  T.choose("How hard", 3)
  local life = 60
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return life end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  T.fake(LIFE, function(_, v) life = v end)
  T.fakeVh("dim", function() end)
  local heard = 0
  local id = vh.on("health_taken", function(_, v) heard = heard + v.by end)
  T.later(function() vh.off(id) T.emit("bleeding_out", {guard = false, floor = 0, down = false}) end)
  T.set("last", 60)
  wound("shot", "belly", .30) wound("shot", "leg", .30)
  local function told(down) T.emit("bleeding_out", {guard = true, floor = 20, down = down}) end
  T.mark()
  for _ = 1, 40 do told(false) T.wait(1000) if life <= 20 then break end end
  told(false) T.wait(1500)
  T.ok("the blood you lose ends at the floor", life == 20, life)
  T.near("every bit of it is told", heard, 40, 1)
  T.mark() told(true) T.wait(200) T.mark()
  life = 60 T.set("last", 60)
  for _ = 1, 3 do told(true) T.wait(1000) end
  T.ok("lying there you lose no more here", life == 60 and T.sent("critical") == 0, life)
end)

T.case("a gunshot wound in the leg", function()
  start()
  T.choose("How hard", 2)
  T.mark()
  T.press("Test: gunshot wound, leg") T.wait(400)
  T.ok("the panel names it", list():find("Gunshot wound, leg", 1, true) ~= nil and T.says("Bleeding") == "strong", list() .. "; " .. T.says("Bleeding"))
  T.ok("it says so", T.told("gunshot wound"), T.notices())
  T.game("you limp", T.called(MOVE) > 0 and math.abs((T.last(MOVE) or 1) - .75) < .01, "move rate " .. tostring(T.last(MOVE)))
  T.ok("no sprinting", T.called("PAD::DISABLE_CONTROL_ACTION") > 0, T.called("PAD::DISABLE_CONTROL_ACTION") .. " times")
  T.mark() T.wait(5000)
  local times, _ = T.called(LIFE)
  T.ok("it costs health", times >= 2 and times <= 14, times .. " times in 5 s, last to " .. tostring(T.last(LIFE, 2)))
  T.shot("leg-wound")
  local open, w = T.sent("wounds")
  T.ok("Needs and Body feedback hear of it", open >= 1 and type(w) == "table" and w.leg == true and w.open == 1, open .. " times")
  T.purse(100) T.need("stock").bandage = 3
  T.press("Put on a bandage") T.wait(4400)
  T.near("the first bandage halves the bleeding", wounds()[1] and wounds()[1].bleed, .5, .06)
  T.press("Put on a bandage") T.wait(4400)
  T.ok("the second one closes it", wounds()[1] and wounds()[1].bleed == 0 and T.says("Bleeding") == "no", T.says("Bleeding"))
  T.set("painUntil", vh.ticks() + 60000) T.wait(300)
  T.switch("a pain killer: you walk as always", MOVE, 1, 1)
end)

T.case("how hard: the same wound on every level", function()
  start()
  local cost = {}
  for level = 1, 3 do
    healed()
    T.choose("How hard", level)
    vh.native(LIFE, me(), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", me(), false), nil, false, false) T.wait(400)
    wound("shot", "leg", .12)
    local w = wounds()[1]
    local pressed = T.need("owed")
    T.mark() T.wait(8000)
    cost[level] = T.called(LIFE)
    T.value("times health was taken in 8 s, level " .. level, cost[level])
    if w.bleed < 1 then T.log("value", "it bled less at the end: " .. w.bleed .. " (was " .. tostring(pressed) .. ")") end
  end
  T.ok("harder costs more", cost[1] < cost[2] and cost[2] < cost[3], string.format("%d, %d and %d times", cost[1], cost[2], cost[3]))
end)

T.case("broken bones", function()
  start()
  T.press("Test: broken leg") T.wait(400)
  T.game("a broken leg: hardly a step", math.abs((T.last(MOVE) or 1) - .62) < .01, "move rate " .. tostring(T.last(MOVE)))
  T.need("stock").splint = 0 T.mark()
  T.press("Put on a splint")
  T.ok("no splint, no help", T.told("no splint"), T.notices())
  T.need("stock").splint = 1
  T.press("Put on a splint") T.wait(400)
  T.ok("the splint is on", list():find("splinted", 1, true) ~= nil and T.need("stock").splint == 0, list())
  T.game("with it you walk better", math.abs((T.last(MOVE) or 1) - .75) < .01, "move rate " .. tostring(T.last(MOVE)))
end)

T.case("a hurt arm: the view sways while you aim", function()
  start()
  T.press("Test: stab wound, arm")
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", true) T.wait(300) T.mark() T.wait(3600)
  local jolts = T.called(SHAKE)
  T.ok("the view jolts about every 0.9 s", jolts >= 3 and jolts <= 5 and math.abs(T.last(SHAKE) - .6) < .01, jolts .. " times in 3.6 s, " .. tostring(T.last(SHAKE)))
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false) T.wait(400) T.mark() T.wait(1200)
  T.ok("steady without aiming", T.called(SHAKE) == 0)
end)

T.case("a concussion", function()
  start()
  T.press("Test: concussion") T.wait(400)
  T.switch("you sway", DRUNK, .35, 0)
  local has = vh.native("PED::_GET_PED_DRUNKNESS", me())
  T.game("the game has it", type(has) == "number" and has > .3, "drunkness " .. tostring(has))
  T.set("adrenalineUntil", vh.ticks() + 60000) T.wait(300)
  T.switch("adrenaline: you feel nothing", DRUNK, 0, 0)
end)

T.case("inner bleeding needs a clinic", function()
  start()
  T.press("Test: inner bleeding") T.wait(200)
  T.need("stock").bandage = 2 T.mark()
  T.press("Put on a bandage")
  T.ok("a bandage does nothing", T.told("inner bleeding") and wounds()[1].bleed == .8, T.notices())
  T.need("used")(T.need("FIRST_AID"), "test") T.wait(200)
  T.near("a first aid kit slows it down", wounds()[1].bleed, .2, .01)
  T.purse(1000) T.mark()
  T.press("Surgery") T.wait(200)
  T.ok("no surgery outside a clinic", #wounds() == 1 and T.purse() == 1000, T.notices())
  T.set("inside", {id = "test", name = "Test clinic"})
  T.press("Surgery") T.wait(200)
  T.ok("surgery for $450", #wounds() == 0 and T.purse() == 550, list() .. ", $" .. T.purse() .. " left")
end)

T.case("the clinic's prices", function()
  start()
  T.set("cold", false)
  wound("shot", "leg", .12) wound("fall", "leg", .30)
  T.set("inside", {id = "test", name = "Test clinic"})
  local sum = T.need("estimate")()
  T.ok("the desk tells the price", T.says("All of it would cost") == "$" .. sum and sum >= 700, T.says("All of it would cost"))
  T.purse(2000)
  T.press("Full treatment") T.wait(200)
  T.ok("full treatment", #wounds() == 0 and T.purse() == 2000 - sum, "paid $" .. 2000 - T.purse())
  T.set("inside", {id = "test", name = "Test clinic"}) T.purse(100) T.need("stock").splint = 0
  T.press("Buy a splint ($40)") T.wait(200)
  T.ok("a splint to take away", T.need("stock").splint == 1 and T.purse() == 60, T.says("In your pockets")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 40, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

local at                                                     -- you, as far as this mod knows: a place and your health
local function clinic()                                      -- 20 m from the marker of the first clinic, everything at rest
  start()
  T.set("cold", false) T.set("econAt", -99999) T.later(function() T.set("econAt", -99999) end)
  local c = T.need("CLINICS")[1]
  T.keep(T.need("spots"))[c.id] = {x = c.x, y = c.y, z = 10.0, h = 0}
  at = {x = c.x + 20, y = c.y, z = 10.0, hp = 200, stars = 0}
  T.later(function() T.set("nextNear", 0) T.set("armed", true) end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = at.z} end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return at.hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, hp) at.hp = hp end)
  T.fake("PED::IS_PED_ON_FOOT", true) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return at.stars end)
  T.set("last", 200) T.set("nextNear", 0) T.wait(700)
  T.purse(2000) T.mark()
  return c
end
local function walk(metres) at.x = T.need("CLINICS")[1].x + metres T.wait(150) return T.panel() end
local function choices(p) local ids = {} for i, o in ipairs(p and p.options or {}) do ids[i] = o.id .. (o.right ~= "" and " " .. o.right or "") end return table.concat(ids, ", ") end
T.case("you walk into a clinic: it asks", function()
  local c = clinic()
  T.ok("two metres before the marker: not yet", walk(2) == nil)
  local p = walk(1)
  T.ok("on it: what may it be", p and p.kind == "decide" and p.name == c.name and choices(p) == "rest $100, pain $20, page", choices(p))
  T.ok("no wounds, no treatment to buy", p and p.text == "No open wounds.", p and p.text)
  T.answer(nil, "closed") T.wait(1000)
  T.ok("you leave: nothing paid, and it does not ask again while you stand there", T.purse() == 2000 and T.panel() == nil and T.notices():find("$", 1, true) == nil, T.notices())
  walk(5) T.ok("five metres on and back: neither", walk(1) == nil)
  walk(7) T.ok("seven: it does", walk(1) ~= nil)
  T.ok("walk away with the question open: it goes too", walk(7) == nil and T.purse() == 2000)
  T.ok("back again: it asks anew", walk(1) ~= nil)
  T.answer("rest")
  T.ok("rest with full health: nothing to pay", T.purse() == 2000 and T.told("full health"), T.notices())
  walk(7) walk(1) at.hp = 120 T.set("last", 120) T.answer("rest")
  T.ok("rest: full health for $100", at.hp == 200 and T.purse() == 1900, at.hp .. " health, $" .. T.purse())
  walk(7) walk(1) T.answer("pain")
  T.ok("the injection: five minutes, $20", math.abs(T.need("painUntil") - vh.ticks() - 300000) < 500 and T.purse() == 1880, "$" .. T.purse())
  local opened
  T.fakeVh("open_page", function(name) opened = name return true end)
  walk(7) walk(1) T.answer("page")
  T.ok("everything it offers: the page", opened == "Clinic" and T.purse() == 1880, tostring(opened))
  walk(7) at.stars = 1 T.mark()
  T.ok("not while somebody is after you", walk(1) == nil and T.told("not while somebody is after you"), T.notices())
  at.stars = 0 T.wait(300) T.ok("nor when they stop looking: walk in again", T.panel() == nil)
  walk(7) T.ok("then it asks", walk(1) ~= nil)
  T.answer(nil, "closed")
  opened = nil
  T.fakeVh("decide", function() return nil end)
  walk(7) walk(1)
  T.ok("no panel to be had: the page", opened == "Clinic", tostring(opened))
end)

T.case("a clinic treats all of it", function()
  local c = clinic()
  wound("shot", "leg", .12) wound("fall", "leg", .30)
  local bleed = wounds()[1].bleed
  local p = walk(1)
  T.ok("it names the wounds and the price: surgery $450, a bone $250", p and choices(p):find("^all $700, ") ~= nil and p.text:find("Gunshot wound, leg", 1, true) and p.text:find("Broken leg", 1, true) ~= nil, p and p.text .. ": " .. choices(p))
  T.answer(nil, "closed")
  T.ok("you leave: the wounds stay, the money, too", #wounds() == 2 and wounds()[1].bleed == bleed and T.purse() == 2000)
  walk(7) walk(1) T.answer(nil, "timeout")
  T.ok("no answer: the same", #wounds() == 2 and T.purse() == 2000)
  walk(7) walk(1)
  T.ok("you walk out while it asks: the question closes, nothing happens", walk(8) == nil and #wounds() == 2 and T.purse() == 2000, "$" .. T.purse())
  walk(1) at.hp = 150 T.set("last", 150) T.answer("all") T.wait(200)
  T.ok("full treatment, with the drip $800", #wounds() == 0 and at.hp == 200 and T.purse() == 1200, #wounds() .. " wounds, " .. at.hp .. " health, $" .. T.purse())
  walk(7) wound("shot", "leg", .12) T.purse(100) walk(1) T.answer("all")
  T.ok("without the money they take what you have", #wounds() == 0 and T.purse() == 0 and T.told("written off"), T.notices())
  walk(7) wound("shot", "leg", .12) T.purse(100) T.emit("economy", {owe = 0}) T.wait(150) T.mark() walk(1) T.answer("all") T.wait(150)
  local n, bill = T.sent("bill")
  T.ok("with Economy: a bill from this clinic", n == 1 and bill.amount == 450 and bill.kind == "medical" and bill.from == c.name and T.purse() == 100, n == 1 and "$" .. bill.amount .. " from " .. bill.from or n .. " bills")
end)

T.case("the clinics on the phone", function()
  local c = clinic()
  local function ask(event) T.mark() T.emit(event .. "_ask", {}) T.wait(150) return T.sent(event == "web" and "web_site" or event) end
  local n, v = ask("contacts")
  local a = v and v.list[1]
  T.ok("the nearest one is in Contacts", n == 1 and v.from == "injuries" and a.name == c.name and a.sub:find("0.0 km", 1, true) ~= nil and not a.acts[1].right, a and a.name .. ", " .. a.sub)
  wound("shot", "leg", .12) n, v = ask("contacts")
  T.ok("with what your wounds would cost", v.list[1].acts[1].right == "$450", tostring(v.list[1].acts[1].right))
  T.mark() T.emit("contact_call", {from = "injuries", id = "clinic", act = "way"}) T.wait(150)
  local k, to = T.sent("guide_to")
  T.ok("I am coming in: Map markers leads you there", k == 1 and to.name == c.name and math.abs(to.x - c.x) < .1 and to.z == 10 and T.told(c.name), T.notices())
  T.mark() T.emit("contact_call", {from = "friends", id = "Alma", act = "meet"}) T.emit("web_do", {from = "somebody else"}) T.wait(150)
  T.ok("a call for another mod: nothing", T.sent("guide_to") == 0)
  n, v = ask("web")
  local prices = {}
  for _, it in ipairs(v and v.items or {}) do prices[#prices + 1] = it.right or it.act end
  T.ok("the page in the browser: every price, as at the desk", n == 1 and table.concat(prices, " "):find("$60 $450 $250 $120 $100 way", 1, true) ~= nil and T.row("Dress the wounds ($60)") and T.row("Set a broken bone ($250)") ~= nil, table.concat(prices, " "))
  T.mark() T.emit("web_do", {from = "injuries", id = "clinic", act = "way"}) T.wait(150)
  T.ok("its button leads you there, too", T.sent("guide_to") == 1)
  T.set("nextNear", vh.ticks() + 60000) T.set("nearest", nil)
  T.ok("no clinic known yet: not in Contacts", ask("contacts") == 0)
  n, v = ask("web")
  T.ok("and the button is grey", n == 1 and v.items[#v.items].why ~= nil, n == 1 and tostring(v.items[#v.items].why))
end)

T.case("the bill after dying", function()
  start()
  T.toggle("Wake up at the nearest clinic", false)
  for i, price in ipairs({0, 250, 500, 1500}) do
    T.choose("Hospital bill after dying", i)
    healed() wound("shot", "leg", .12)
    T.purse(5000) T.mark()
    T.emit("player_died", {}) T.wait(300)
    T.emit("player_spawned", {}) T.wait(4500)
    local want = price > 0 and price + 100 or 0
    T.ok("bill $" .. price .. " and $100 for a wound", 5000 - T.purse() == want and #wounds() == 0, "paid $" .. 5000 - T.purse() .. ", wounds: " .. list())
  end
end)

T.case("the ambulance, and on to the clinic", function()
  start()
  wound("shot", "leg", .12) wound("shot", "belly", .2)
  T.mark() T.emit("ambulance", {}) T.wait(300)
  local _, a = T.sent("ambulance_done")
  T.ok("the bleeding stops, two of them need a clinic", a and a.needs == 2 and T.says("Bleeding") == "no", a and tostring(a.needs) .. ", bleeding " .. T.says("Bleeding") or "no answer")
  local c, price = T.need("CLINICS")[1], T.need("estimate")()
  local went
  local real = T.need("wakeUp")
  T.set("wakeUp", function(_, there) went = true there(true, c) end) T.later(function() T.set("wakeUp", real) end)      -- you stay where you are
  T.purse(5000)
  T.emit("clinic_take", {from = "City ambulance", fee = 120}) T.wait(300)
  local _, d = T.sent("clinic_done")
  T.ok("everything is treated there", went and #wounds() == 0 and d and d.ok and d.name == c.name, "wounds: " .. list())
  T.near("paid: the way and the treatment", 5000 - T.purse(), 120 + price, 0)
end)

T.case("without a list of clinics", function()
  local list, near, far = T.need("CLINICS"), T.need("nearest"), T.need("nearestD")
  T.later(function() T.set("CLINICS", list) T.set("nearest", near) T.set("nearestD", far) T.set("nextNear", 0) T.set("moving", false) end)
  T.set("CLINICS", {})
  start()
  T.set("nextNear", 0) T.wait(700)
  T.ok("it runs on and knows no clinic", T.says("Nearest") == "-", T.says("Nearest"))
  wound("shot", "leg", .12)
  T.ok("wounds as always", #wounds() == 1, #wounds() .. " wounds")
  T.mark() T.emit("clinic_take", {from = "City ambulance", fee = 120}) T.wait(300)
  local times, d = T.sent("clinic_done")
  T.ok("the ambulance hears that nobody takes you", times == 1 and d.ok == false and T.need("moving") == false, times .. " answers")
  T.toggle("Wake up at the nearest clinic", true) T.choose("Hospital bill after dying", 2)
  T.purse(5000) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(5000)
  T.ok("after dying: the bill, and you stay where you are", 5000 - T.purse() == 350 and T.told("Clinic: emergency room") and T.called("ENTITY::SET_ENTITY_COORDS") == 0, "paid $" .. 5000 - T.purse() .. "; " .. T.notices())
end)

T.case("death in custody", function()
  start()
  T.toggle("Wake up at the nearest clinic", false)
  T.choose("Hospital bill after dying", 3)
  T.purse(5000) T.mark()
  T.emit("custody", {on = true, place = "station"}) T.wait(300)
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(4500)
  T.ok("the prison's infirmary sends no bill", T.purse() == 5000 and T.sent("hospital_bill") == 0, "paid $" .. 5000 - T.purse())
  T.emit("custody", {on = false}) T.wait(300)
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(4500)
  T.ok("free again: the bill as always", 5000 - T.purse() == 500, "paid $" .. 5000 - T.purse())
end)

T.case("sleep and time heal", function()
  start()
  wound("shot", "leg", .12) wound("shot", "belly", .20)
  T.emit("slept", {hours = 7, place = "home"}) T.wait(300)
  T.ok("after a night only what needs a doctor is left", #wounds() == 1 and wounds()[1].inner == true, list())
  healed()
  wound("shot", "arm", .05)
  wounds()[1].bleed, wounds()[1].at = 0, vh.ticks() - 61000
  T.wait(500)
  T.ok("a graze is gone after a minute", #wounds() == 0, list())
end)


-- ---- 0.4.0: thirteen clinics, the course of a wound, the follow-up, help for others, the hospital, the rule book
local minute                                                 -- the game's clock of these cases, in minutes of the day
local function clock(at)
  minute = at
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return 3 + minute // 1440 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return minute // 60 % 24 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return minute % 60 end)
end
local function pass(minutes) minute = minute + minutes T.set("nextCourse", 0) T.wait(300) end
local function state() return T.says("Healing") end

T.case("thirteen clinics, each found from its own door", function()
  local all, ids, missed = T.need("CLINICS"), {}, {}
  local closest = T.need("closest")
  for _, c in ipairs(all) do
    ids[c.id] = true
    local got = closest({x = c.x + 3, y = c.y - 3, z = 0})
    if not got or got.id ~= c.id then missed[#missed + 1] = c.name end
  end
  local count = 0 for _ in pairs(ids) do count = count + 1 end
  T.ok("thirteen, each with a name of its own", #all == 13 and count == 13, #all .. " clinics, " .. count .. " ids")
  T.ok("each is the nearest one at its own place", #missed == 0, table.concat(missed, ", "))
  T.ok("the four that were missing", ids.dalton and ids.hamlet and ids.henderson and ids.lento, "Dalton Island, Hamlet, Henderson, Key Lento")
end)

T.case("a broken leg heals by the game's clock", function()
  start() clock(600)
  for _, l in ipairs({{2, 720}, {3, 2880}}) do
    healed() T.choose("How hard", l[1])
    wound("fall", "leg", .30) T.set("nextCourse", 0) T.wait(300)
    pass(300)
    T.ok("without a splint nothing heals", state():find("fresh", 1, true) ~= nil and (wounds()[1].done or 0) == 0, state())
    T.need("stock").splint = 1 T.press("Put on a splint") T.wait(300)
    local seen = {}
    for _, share in ipairs({.05, .3, .8}) do
      pass(math.floor(l[2] * share) - (wounds()[1].done or 0))
      local rate = T.last(MOVE)
      seen[#seen + 1] = state():match(": (%l+)") T.value("move rate at " .. share * 100 .. " % of " .. l[2] .. " min", rate)
      if share == .05 then T.near("treated: the limp is whole", rate, .75, .02) elseif share == .8 then T.ok("good: hardly a limp", rate > .94, tostring(rate)) end
    end
    T.ok("treated, healing, good", table.concat(seen, " ") == "treated healing good", table.concat(seen, ", "))
    pass(math.ceil(l[2] * .25))
    T.ok("level " .. l[1] .. ": healed after " .. l[2] .. " minutes of the game", #wounds() == 0, list())
  end
  healed() T.choose("How hard", 1)
  wound("fall", "leg", .30) wounds()[1].splint = true wounds()[1].at = vh.ticks() - 590000 pass(1000)
  T.ok("Light: the game's clock does not count", #wounds() == 1, list())
  wounds()[1].at = vh.ticks() - 601000 T.wait(300)
  T.ok("ten real minutes do", #wounds() == 0, list())
end)

T.case("running on it sets it back", function()
  start() clock(600) T.choose("How hard", 2)
  wound("fall", "leg", .30) wounds()[1].splint = true T.set("nextCourse", 0) T.wait(300) pass(400)
  local before = wounds()[1].done
  T.mark() T.fake("TASK::IS_PED_SPRINTING", true) T.wait(2500)
  T.ok("a few steps do no harm", wounds()[1].done == before, tostring(wounds()[1].done))
  T.wait(2200) T.fake("TASK::IS_PED_SPRINTING", false)
  T.near("four seconds cost a quarter", before - wounds()[1].done, 180, 1)
  T.ok("it says so", T.told("sets it back"), T.notices())
  T.shot("healing")
end)

T.case("Hard: sleep counts twice, the report shows how far it is", function()
  start() clock(600) T.choose("How hard", 3)
  wound("shot", "leg", .12) wounds()[1].bleed = 0 T.set("nextCourse", 0) T.wait(300)
  T.emit("slept", {hours = 8, place = "home"}) pass(480)
  T.near("eight hours of sleep are sixteen", wounds()[1] and wounds()[1].done, 960, 1)
  T.mark() T.emit("docs_ask", {}) T.wait(150)
  local _, d = T.sent("docs")
  local line
  for _, it in ipairs(d and d.list[1].items or {}) do if it.text == "Gunshot wound, leg" then line = it end end
  T.ok("the medical report", line and line.right == "healing" and line.sub:find("41 min to go", 1, true) ~= nil, line and line.right .. ", " .. line.sub)
end)

T.case("the follow-up", function()
  local c = clinic() clock(600)
  T.later(function() T.need("dropFollow")() end)
  wound("shot", "leg", .12) wound("fall", "leg", .30)
  walk(1) T.answer("all") T.wait(200)
  local k, d = T.sent("date_add")
  T.ok("after surgery: an appointment for the Planner", k == 1 and d.id == "follow" and d.hour == 10 and d.at.x == c.x and T.told("follow-up at " .. c.name), T.notices())
  T.ok("the panel names it", T.says("Follow-up"):find(c.name, 1, true) ~= nil, T.says("Follow-up"))
  T.mark() T.emit("date_ask", {}) T.wait(150) T.ok("the Planner asks: told again", T.sent("date_add") == 1)
  walk(7) T.ok("the same day: not yet", not choices(walk(1)):find("follow", 1, true))
  T.answer(nil, "closed") walk(7)
  minute = 1440 + 500 at.hp = 120 T.set("last", 120)
  T.purse(2000) T.mark()
  T.ok("the next morning: free", choices(walk(1)):find("follow free", 1, true) ~= nil)
  T.answer("follow") T.wait(100)
  T.ok("full health, nothing paid, the date is over", at.hp == 200 and T.purse() == 2000 and T.sent("date_drop") == 1 and T.says("Follow-up") == "none", at.hp .. " health, $" .. T.purse())
  T.need("bookFollow")(c) T.mark() minute = minute + 3 * 1440 T.wait(1300)
  T.ok("missed: it goes, and nothing is lost", T.says("Follow-up") == "none" and T.told("nothing is lost") and T.purse() == 2000, T.notices())
end)

T.case("a bandage for somebody else", function()
  start()
  local ped = vh.native("PLAYER::PLAYER_PED_ID")             -- stands in for the one on the ground: only this mod believes it
  local hp, low = 60, true
  T.fakeVh("nearby_people", function() return low and {ped} or {} end) T.fakeVh("story_person", function() return false end) T.fakeVh("mission", function() return false end)
  T.fake("PED::IS_PED_HUMAN", true) T.fake("PED::IS_PED_RAGDOLL", true) T.fake("PED::WAS_PED_KNOCKED_OUT", false) T.fake("PED::IS_PED_IN_COMBAT", false)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil) T.fake("TASK::CLEAR_PED_TASKS", nil)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) hp = v end)
  T.set("last", nil) T.set("eventAt", -99999) T.need("stock").bandage = 2 T.set("gauze", 0)
  T.wait(1200) T.ok("not at once: many only stumble", T.panel() == nil)
  T.wait(2500)
  local p = T.panel()
  T.ok("two seconds on the ground: the prompt", p and p.kind == "prompt" and p.text == "Bandage them", p and p.text)
  T.mark() T.answer("use") T.wait(4300)
  local k, d = T.sent("deed")
  T.ok("80 % of their health, one bandage less, a good deed", hp == 160 and T.need("stock").bandage == 1 and k == 1 and d.what == "rescue" and d.points == 3, hp .. " health, " .. T.need("stock").bandage .. " bandages")
  T.ok("the others hear who was helped", T.sent("aid") == 1)
  hp = 60 T.toggle("Bandage others", false) T.wait(1300) T.ok("switched off: no prompt", T.panel() == nil)
  T.toggle("Bandage others", true) T.wait(3600) T.ok("on again: it is back", T.panel() ~= nil)
  low = false T.wait(1300) T.ok("nobody there any more: gone", T.panel() == nil)
end)

T.case("badly hurt: the ambulance of the hospital", function()
  start() clock(600)
  local hp, here = 60, true
  local real = T.need("hospitalHere")
  T.set("hospitalHere", function() return here end) T.later(function() T.set("hospitalHere", real) T.set("ride", nil) T.set("deafUntil", 0) T.set("askRideAt", -999999) end)
  T.fakeVh("mission", function() return false end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) hp = v end)
  T.set("last", nil) T.set("askRideAt", -999999) T.set("deafUntil", 0) T.toggle("Follow-ups", false)
  T.mark() wound("shot", "leg", .12) T.wait(400)
  T.ok("under 35 %: shall one come", T.panel() and T.panel().kind == "call", T.panel() and T.panel().text)
  T.answer("no") T.wait(400) T.ok("no: nobody is called, and it does not ask again", T.sent("hospital_ask") == 0 and T.panel() == nil)
  T.set("askRideAt", -999999) T.wait(400) T.answer("yes") T.wait(150)
  local k, a = T.sent("hospital_ask")
  T.ok("yes: the hospital hears who and how badly", k == 1 and a.who == "player" and a.hurt >= 65 and a.at.x ~= nil, a and a.hurt .. " % hurt")
  T.wait(1600) T.ok("nobody answers: it says where the nearest clinic is", T.told("no ambulance is free") and #wounds() == 1, T.notices())
  T.set("askRideAt", -999999) T.set("deafUntil", 0) T.wait(400) T.answer("yes") T.wait(150)
  k, a = T.sent("hospital_ask")
  T.emit("hospital_state", {id = a.id, state = "coming"}) T.wait(1700)
  T.ok("it is coming: the wound stays", #wounds() == 1)
  T.emit("hospital_state", {id = a.id, state = "loading"}) T.wait(200)
  local then_ = hp T.wait(4000) T.ok("in the ambulance nothing bleeds", hp == then_, then_ .. " to " .. hp)
  T.purse(2000) T.mark()
  T.emit("hospital_state", {id = "somebody-else", state = "treated", cost = 900}) T.wait(150) T.ok("an answer for somebody else counts nothing", #wounds() == 1 and T.purse() == 2000)
  T.emit("hospital_state", {id = a.id, state = "treated", place = "Vice City Hospital", cost = 650}) T.wait(200)
  T.ok("treated: healed, and the bill", #wounds() == 0 and hp == 200 and T.purse() == 1350, #wounds() .. " wounds, " .. hp .. " health, $" .. T.purse())
  T.emit("hospital_state", {id = a.id, state = "over"}) T.wait(150) T.ok("and it is over", T.need("ride") == nil)
  here = false T.mark() T.press("Ask for an ambulance") T.wait(150)
  T.ok("without the Hospital part: as it was", T.sent("hospital_ask") == 0 and T.told("Hospital part is off"), T.notices())
end)

T.case("treated by the hospital without being asked by us", function()
  start() T.set("ride", nil)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::GET_ENTITY_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.mark() wound("shot", "leg", .12) wound("fall", "arm", .2) T.purse(2000) local had = #wounds()
  T.emit("hospital_state", {id = "hospital:1", state = "treated", who = "person", place = "St. Vitus", cost = 0, billed = true}) T.wait(150)
  T.ok("somebody else was treated: your wounds stay", had > 0 and #wounds() == had, #wounds() .. " of " .. had)
  T.emit("hospital_state", {id = "hospital:2", state = "arrived", who = "player", place = "St. Vitus"}) T.wait(150) T.ok("only there: they stay, too", #wounds() == had, tostring(#wounds()))
  T.emit("hospital_state", {id = "hospital:2", state = "treated", who = "player", place = "St. Vitus", cost = 900, billed = true}) T.wait(150)
  T.ok("you were treated: all healed, and no second bill", #wounds() == 0 and T.purse() == 2000 and T.sent("bill") == 0, #wounds() .. " wounds, $" .. T.purse())
end)

T.case("only dressed at the hospital", function()
  start() clock(600) T.set("ride", nil)
  local hp = 60
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake(LIFE, function(_, v) hp = v end)
  T.set("last", nil) T.toggle("Offer me an ambulance when it is bad", false)
  T.later(function() T.need("dropFollow")() end)
  T.choose("How hard", 2)
  local function hurt() healed() T.need("dropFollow")() wound("shot", "leg", .12) wound("blow", "arm", .25) end                     -- two heavy ones are the most this mod gives
  local function dressed(what)
    local open, splint = 0, 0
    for _, w in ipairs(wounds()) do if w.bleed > 0 or not w.bandaged then open = open + 1 end if w.broken and w.splint then splint = splint + 1 end end
    T.ok(what .. ": both stay, bandaged, the arm splinted", #wounds() == 2 and open == 0 and splint == 1, #wounds() .. " wounds, " .. open .. " open, " .. splint .. " splinted")
    T.ok(what .. ": it says what is left", T.told("still needs the full treatment"), T.notices())
    T.ok(what .. ": the clinic still has surgery and the bone to do", T.need("estimate")() >= 700, "$" .. T.need("estimate")())
  end
  hurt() T.purse(2000) T.mark()
  T.emit("hospital_state", {id = "hospital:3", state = "treated", who = "player", place = "St. Vitus", cost = 280, billed = true, care = "dress"}) T.wait(300)
  dressed("not asked by us") T.ok("and no second bill", T.purse() == 2000 and T.sent("bill") == 0, "$" .. T.purse())
  pass(10) pass(600)
  T.ok("both are on their way, not gone", #wounds() == 2 and wounds()[1].done >= 600 and wounds()[2].done >= 600, state())
  pass(200) T.ok("healed after half a day of the game, as with a bandage and a splint of your own", #wounds() == 0, list())
  healed() wound("shot", "chest", .15)
  T.emit("hospital_state", {id = "hospital:3", state = "treated", who = "player", place = "St. Vitus", cost = 280, billed = true, care = "dress"}) T.wait(300)
  pass(10) pass(900) T.ok("a lung never heals by a dressing", #wounds() == 1 and wounds()[1].bleed == 0 and (wounds()[1].done or 0) == 0, list())
  hurt() hp = 120 T.set("last", nil) T.set("ride", {id = "injuries-test", heard = true}) T.purse(2000) T.mark()
  T.emit("hospital_state", {id = "injuries-test", state = "treated", who = "player", place = "St. Vitus", cost = 400, care = "dress"}) T.wait(300)
  dressed("asked by us") T.ok("its bill once, your health as the hospital left it, no follow-up", T.purse() == 1600 and hp == 120 and T.need("follow") == nil, "$" .. T.purse() .. ", " .. hp .. " health")
  for _, care in ipairs({"full", "night"}) do
    hurt() T.emit("hospital_state", {id = "hospital:4", state = "treated", who = "player", place = "St. Vitus", cost = 900, billed = true, care = care}) T.wait(200)
    T.ok(care .. ": everything is healed", #wounds() == 0, #wounds() .. " wounds")
  end
end)

T.case("the rule book", function()
  T.choose("How hard", 2) T.choose("Hospital bill after dying", 3)
  for step, want in ipairs({{1, 2}, {2, 3}, {3, 4}, {3, 4}}) do
    T.emit("rules", {step = step}) T.wait(150)
    T.ok("step " .. step, T.row("How hard").value == want[1] and T.need("cfg").level == want[1] and T.row("Hospital bill after dying").value == want[2], T.row("How hard").value .. ", bill " .. T.row("Hospital bill after dying").value)
  end
  T.emit("rules", {step = 1, parts = {injuries = false}}) T.wait(150)
  T.ok("left out in the book: nothing changes", T.need("cfg").level == 3, "level " .. T.need("cfg").level)
end)
