-- Test of Injuries (docs/mod-tests.md): each wound, what it does to you, and what helps against it.
local MOVE, LIFE, STAMINA, DRUNK = "PED::SET_PED_MAX_MOVE_BLEND_RATIO", "ENTITY::SET_ENTITY_HEALTH", "PED::_CHANGE_PED_STAMINA", "PED::_SET_PED_DRUNKNESS"
local cfg = T.need("cfg")
local wound = T.need("wound")
local function wounds() return T.need("wounds") end
local function list() return T.says("Wounds") end
local function healed(last)                                    -- a case begins and ends without a wound, a pain killer or a clinic
  T.need("healAll")("test")
  for _, k in ipairs({"painUntil", "adrenalineUntil", "busyUntil"}) do T.set(k, 0) end
  T.set("inside", nil)
  if not last then T.wait(110) end              -- one round of the clock
end
local function start() cfg.time = false T.later(function() cfg.time = true end) healed() T.keep(T.need("stock")) T.later(function() healed(true) end) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function soon() T.fakeVh("after", function(ms, fn) return vh.after(ms == 4000 and 300 or ms, fn) end) end      -- the bill of a death comes after 0.3 seconds instead of four

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("which hit makes which wound", function()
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

panelCase("with Bleeding out: down at its floor, and nothing goes on while you lie there", function()
  start()
  T.choose("How hard", 3)
  local life = 34
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return life end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  T.fake(LIFE, function(_, v) life = v end)
  T.fakeVh("dim", function() end)
  local heard = 0
  local id = vh.on("health_taken", function(_, v) heard = heard + v.by end)
  T.later(function() vh.off(id) T.emit("bleeding_out", {guard = false, floor = 0, down = false}) end)
  T.set("last", 34)
  wound("shot", "belly", .30) wound("shot", "leg", .30)
  local function told(down) T.emit("bleeding_out", {guard = true, floor = 20, down = down}) end
  T.mark()
  for _ = 1, 40 do told(false) T.wait(1000) if life <= 20 then break end end
  told(false) T.wait(1200)
  T.ok("the blood you lose ends at the floor", life == 20, life)
  T.near("every bit of it is told", heard, 14, 1)
  T.mark() told(true) T.wait(200) T.mark()
  life = 60 T.set("last", 60)
  for _ = 1, 2 do told(true) T.wait(1000) end
  T.ok("lying there you lose no more here", life == 60 and T.sent("critical") == 0, life)
end)

panelCase("a gunshot wound in the leg", function()
  start()
  T.choose("How hard", 2)
  T.mark()
  T.press("Test: gunshot wound, leg") T.wait(400)
  T.ok("the panel names it", list():find("Gunshot wound, leg", 1, true) ~= nil and T.says("Bleeding") == "strong", list() .. "; " .. T.says("Bleeding"))
  T.ok("it says so", T.told("gunshot wound"), T.notices())
  T.game("you are slower", T.called(MOVE) > 0 and math.abs((T.last(MOVE) or 3) - 1.5) < .01, "highest pace " .. tostring(T.last(MOVE)))
  T.mark() T.set("woundsSig", nil) T.wait(3500)
  local times, _ = T.called(LIFE)
  T.ok("it costs health", times >= 2 and times <= 10, times .. " times in 3.5 s, last to " .. tostring(T.last(LIFE, 2)))
  T.shot("leg-wound")
  local open, w = T.sent("wounds")
  T.ok("Needs and Body feedback hear of it", open >= 1 and type(w) == "table" and w.leg == true and w.open == 1, open .. " times")
  T.purse(100) T.need("stock").bandage = 3 soon()
  T.press("Put on a bandage") T.wait(1200) T.set("busyUntil", 0)
  T.near("the first bandage halves the bleeding", wounds()[1] and wounds()[1].bleed, .5, .06)
  T.press("Put on a bandage") T.wait(1200)
  T.ok("the second one closes it", wounds()[1] and wounds()[1].bleed == 0 and T.says("Bleeding") == "no", T.says("Bleeding"))
  T.set("painUntil", vh.ticks() + 60000) T.wait(300)
  T.switch("a pain killer: you walk as always", MOVE, 3, 3)
end)

panelCase("how hard: the same wound on every level", function()
  start()
  local cost = {}
  for level = 1, 3 do
    healed()
    T.choose("How hard", level)
    vh.native(LIFE, me(), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", me(), false), nil, false, false) T.wait(400)
    wound("shot", "leg", .12)
    local w = wounds()[1]
    local pressed = T.need("owed")
    T.mark() T.wait(2400)
    cost[level] = T.called(LIFE)
    T.value("times health was taken in 2.4 s, level " .. level, cost[level])
    if w.bleed < 1 then T.log("value", "it bled less at the end: " .. w.bleed .. " (was " .. tostring(pressed) .. ")") end
  end
  T.ok("harder costs more", cost[1] < cost[2] and cost[2] < cost[3], string.format("%d, %d and %d times", cost[1], cost[2], cost[3]))
end)

panelCase("broken bones", function()
  start()
  T.press("Test: broken leg") T.wait(400)
  T.game("a broken leg: hardly a step", math.abs((T.last(MOVE) or 3) - .7) < .01, "highest pace " .. tostring(T.last(MOVE)))
  T.need("stock").splint = 0 T.mark()
  T.press("Put on a splint")
  T.ok("no splint, no help", T.told("no splint"), T.notices())
  T.need("stock").splint = 1
  T.press("Put on a splint") T.wait(400)
  T.ok("the splint is on", list():find("splinted", 1, true) ~= nil and T.need("stock").splint == 0, list())
  T.game("with it you walk better", math.abs((T.last(MOVE) or 3) - 1.5) < .01, "highest pace " .. tostring(T.last(MOVE)))
end)

panelCase("a hurt arm: the view stays yours while you aim", function()
  start()
  T.press("Test: stab wound, arm")
  local look, far = {0.3, -0.1}, 0                           -- where you look: around, up
  T.fake("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING", function() return look[1] end) T.fake("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH", function() return look[2] end)
  T.fake("CAM::IS_GAMEPLAY_CAM_RENDERING", true) T.fake("PED::IS_PED_ON_FOOT", true)
  T.fake("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", function(h, p) look[1], look[2] = h, p far = math.max(far, math.abs(h - 0.3), math.abs(p + 0.1)) end)
  T.wait(900) T.ok("steady without aiming", far == 0, far)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", true) T.wait(3600)
  T.ok("while you aim the view is yours alone", far == 0, string.format("%.4f", far))
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false)
  T.ok("and rests where you looked", T.till(3000, function() return T.need("view").size() == 0 and math.abs(look[1] - 0.3) < 1e-6 and math.abs(look[2] + 0.1) < 1e-6 end), string.format("%.6f", look[1] - 0.3))
end)

panelCase("the other one is played: the body you leave walks as the game made it", function()
  start()
  T.choose("How hard", 2)
  T.press("Test: gunshot wound, leg") T.press("Test: concussion") T.wait(400)
  T.ok("you limp and sway", T.get("slowed") == true and T.get("dizzy") == true)
  local old, back = "the one you left", {}                   -- a second body that exists only here
  local real = T.need("n") T.later(function() T.set("n", real) if T.has("feltOn") then T.set("feltOn", nil) end end)
  local function body(e) if T.has("feltOn") then T.set("feltOn", e) end end
  T.set("n", function(name, ...)
    local e, v = ...
    if e == old then if name == "ENTITY::DOES_ENTITY_EXIST" then return true end back[name] = v return end
    return real(name, ...)
  end)
  body(old) T.set("lastPed", old) T.wait(60)                 -- the next frame finds another body than the one it knew
  T.ok("you are another one: the pace and the walk of the one you left are the game's again", back[MOVE] == 3 and back[DRUNK] == false, vh.json.encode({pace = tostring(back[MOVE]), sway = tostring(back[DRUNK])}))
end)
panelCase("a concussion", function()
  start()
  T.press("Test: concussion") T.wait(400)
  T.switch("you sway", DRUNK, .35, 0)
  local has = vh.native("PED::_GET_PED_DRUNKNESS", me())
  T.game("the game has it", type(has) == "number" and has > .3, "drunkness " .. tostring(has))
  T.set("adrenalineUntil", vh.ticks() + 60000) T.wait(300)
  T.switch("adrenaline: you feel nothing", DRUNK, 0, 0)
end)

panelCase("inner bleeding needs a clinic", function()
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

panelCase("the clinic's prices", function()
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
  do
    local R = T.need("receipts") local e = R.list[#R.list] T.ok("written down, should an older save bring the money back", e and e.kind == "stock" and e.sum == 40, tostring(e and e.what))
    for _, x in ipairs(R.list) do x.open, x.unpaid = nil, nil end e.open, e.unpaid = true, true T.emit("purchases_answer", {how = "undo"}) T.wait(100) T.ok("undone: the splint is gone", T.need("stock").splint == 0, T.need("stock").splint)
    T.need("stock").splint = 1
  end
  T.ok("a splint to take away", T.need("stock").splint == 1 and T.purse() == 60, T.says("In your pockets")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 40, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

local at                                                     -- you, as far as this mod knows: a place and your health
local hint                                        -- what the mod shows as a hint on the screen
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
  T.set("last", 200) T.set("nextNear", 0) hint = nil
  T.fakeVh("prompt", function(o) hint = o return 900012 end)
  T.wait(700)
  T.purse(2000) T.mark()
  return c
end
local function walk(metres)                          -- to so many metres from the marker; the key of the hint, when there is one
  at.x = T.need("CLINICS")[1].x + metres T.wait(150)
  if hint then local h = hint hint = nil h.on_use() T.wait(150) end
  return T.panel()
end
local function choices(p) local ids = {} for i, o in ipairs(p and p.options or {}) do ids[i] = o.id .. (o.right ~= "" and " " .. o.right or "") end return table.concat(ids, ", ") end
panelCase("a fall is told by the height, not by the game's late word", function()
  clinic()
  T.fake("PED::IS_PED_FALLING", false) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  local function sink(speed, ms)                             -- m/s downwards for so long
    T.set("fellAt", -9999) at.z = 60.0 T.wait(250)
    local from = vh.ticks()
    T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = 60.0 - speed * math.min(ms, vh.ticks() - from) / 1000} end)
    T.wait(ms) local fell = vh.ticks() - T.need("fellAt") < 400
    T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = at.z} end)
    return fell
  end
  T.ok("stairs, 2 m/s: no fall", not sink(2, 700))
  T.ok("the landing of a jump, 4 m/s: no fall", not sink(4, 700))
  T.ok("three metres down, 7 m/s: a fall", sink(7, 700))
  T.set("fellAt", -9999) at.z = 60.0 T.wait(300) at.z = 10.0 T.wait(300) T.ok("put 50 m lower at once: no fall", vh.ticks() - T.need("fellAt") > 5000)
  at.z = 10.0 T.wait(200)
end)

panelCase("at a clinic you talk to the nurse: it asks", function()
  local c = clinic()
  at.x = T.need("CLINICS")[1].x + 1 T.wait(300)
  T.ok("nothing opens by itself, a hint shows the key", T.panel() == nil and T.get("inside") == nil and hint ~= nil and hint.text == "Talk to the nurse", tostring(hint and hint.text))
  local closed, close = nil, vh.note_close T.fakeVh("note_close", function(id) if id == 900012 then closed = id else return close(id) end end) hint.on_use() T.ok("the key was pressed: its hint goes", closed == 900012, tostring(closed)) T.answer(nil, "closed") T.wait(100)
  at.x = T.need("CLINICS")[1].x + 9 T.wait(300) hint = nil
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

panelCase("the doctor asks, and a treatment takes its time", function()
  clinic()
  T.later(function() T.set("drankAt", nil, "=doctor") end) T.set("drankAt", nil, "=doctor")
  wound("shot", "leg", .12)
  T.ok("a row to tell it", choices(walk(1)):find("^all $450, talk free") ~= nil, choices(T.panel()))
  local function says(how, faint, drink) T.answer("talk") T.wait(100) T.answer(how) T.wait(200) T.answer(faint) T.wait(200) T.answer(drink) T.wait(300) return T.panel() end
  local p = says("shot", "no", "no")
  T.ok("the truth: a tenth less, asked once", p and choices(p):find("^all $405, rest") ~= nil and p.text:find("knows where to look", 1, true) ~= nil, p and p.text .. " " .. choices(p))
  local clock, dark, held = 0, 0, nil
  cfg.time = true
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) clock = clock + h * 60 + m end) T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) held = on end) T.fakeVh("dim", function(v) dark = v end)
  T.answer("all") T.wait(700)
  T.ok("dark, and you lie still", dark == 1 and held == true and T.purse() == 2000 - 405, "$" .. T.purse())
  T.wait(1800) T.ok("two hours of surgery, then it is bright again", clock == 120 and dark == 0 and held == false, clock)
  cfg.time = false
  walk(7) wound("shot", "leg", .12) walk(1) T.mark() p = says("fall", "no", "no")
  T.ok("the wound says something else: the full price", p and choices(p):find("^all $450") ~= nil and p.text:find("does not believe", 1, true) ~= nil, p and p.text)
  walk(7) T.emit("fed", {alcohol = .4}) walk(1) T.mark() p = says("shot", "no", "no")
  T.ok("the drink you did not tell of", p and p.text:find("smells the drink", 1, true) ~= nil and T.sent("calm") == 1, p and p.text)
  walk(7) walk(1) T.answer("talk") T.wait(100) walk(8)
  T.ok("you walk away: the question goes with you", T.panel() == nil)
end)
local function key(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(100) return true end end end
windowCase("the clinic as a window", function()
  clinic() T.later(function() T.set("drankAt", nil, "=doctor") end) wound("shot", "leg", .12) at.hp = 80 T.set("last", 80)
  walk(1) local page, words = T.screen(T.screen(), "") T.shot("clinic window")
  T.ok("the window comes, not the panel", page ~= nil and T.panel() == nil, words)
  T.ok("your health, and what each wound needs", page[1].kind == "bar" and math.abs(page[1].value - .4) < .01 and words:find("Surgery: bullets, stabs, lung, inner bleeding", 1, true), words)
  T.ok("the price at the treatment", words:find("Full treatment; $" .. T.need("estimate")(), 1, true) ~= nil and words:find("Drip and rest: full health; $100", 1, true) ~= nil, words)
  T.ok("the injection costs what it did", key("Pain injection") and T.purse() == 1980 and T.screen() == nil, "$" .. T.purse())
  walk(7) walk(1) T.ok("walk away: it goes with you", T.screen() ~= nil and walk(7) == nil and T.screen() == nil)
  walk(1) T.screen_close("danger") T.ok("danger: the panel asks, nothing is paid", T.screen() == nil and T.panel() ~= nil and T.purse() == 1980) T.answer(nil, "closed")
  walk(7) walk(1) local due = T.need("estimate")() T.ok("the full treatment", key("Full treatment") and T.purse() == 1980 - due, "$" .. T.purse())
end)
panelCase("a clinic treats all of it", function()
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
  walk(7) wound("shot", "leg", .12) T.purse(100, 0) walk(1) T.answer("all")      -- nothing in the account either: bills.lua asks there first
  T.ok("without the money they take what you have", #wounds() == 0 and T.purse() == 0 and T.told("written off"), T.notices())
  walk(7) wound("shot", "leg", .12) T.purse(100) T.emit("economy", {owe = 0}) T.wait(150) T.mark() walk(1) T.answer("all") T.wait(150)
  local n, bill = T.sent("bill")
  T.ok("with Economy: a bill from this clinic", n == 1 and bill.amount == 450 and bill.kind == "medical" and bill.from == c.name and T.purse() == 100, n == 1 and "$" .. bill.amount .. " from " .. bill.from or n .. " bills")
end)

panelCase("the clinics on the phone", function()
  local c = clinic()
  local function ask(event) T.mark() T.emit(event .. "_ask", {}) T.wait(150) return T.sent(event == "web" and "web_site" or event) end
  local n, v = ask("contacts")
  local a = v and v.list[1]
  T.ok("the nearest one is in Contacts", n == 1 and v.from == "injuries" and a.name == c.name and a.sub:find("^The nearest clinic, %d+ [my]d?$") ~= nil and not a.acts[1].right, a and a.name .. ", " .. a.sub)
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

panelCase("the bill after dying", function()
  start() soon()
  T.toggle("Wake up at the nearest clinic", false)
  for i, price in ipairs({0, 250, 500, 1500}) do
    T.choose("Hospital bill after dying", i)
    healed() wound("shot", "leg", .12)
    T.purse(5000) T.mark()
    T.emit("player_died", {}) T.wait(300)
    T.emit("player_spawned", {}) T.wait(700)
    local want = price > 0 and price + 100 or 0
    T.ok("bill $" .. price .. " and $100 for a wound", 5000 - T.purse() == want and #wounds() == 0, "paid $" .. 5000 - T.purse() .. ", wounds: " .. list())
  end
end)

panelCase("the ambulance, and on to the clinic", function()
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

panelCase("without a list of clinics", function()
  local list, near, far = T.need("CLINICS"), T.need("nearest"), T.need("nearestD")
  T.later(function() T.set("CLINICS", list) T.set("nearest", near) T.set("nearestD", far) T.set("nextNear", 0) T.set("moving", false) end)
  T.set("CLINICS", setmetatable({}, {__index = function(_, k) if type(k) == "string" then return list[k] end end}))     -- empty, but what it can do stays: a frame may come in between
  start() soon()
  T.set("nextNear", 0) T.wait(700)
  T.ok("it runs on and knows no clinic", T.says("Nearest") == "-", T.says("Nearest"))
  wound("shot", "leg", .12)
  T.ok("wounds as always", #wounds() == 1, #wounds() .. " wounds")
  T.mark() T.emit("clinic_take", {from = "City ambulance", fee = 120}) T.wait(300)
  local times, d = T.sent("clinic_done")
  T.ok("the ambulance hears that nobody takes you", times == 1 and d.ok == false and T.need("moving") == false, times .. " answers")
  T.toggle("Wake up at the nearest clinic", true) T.choose("Hospital bill after dying", 2)
  T.purse(5000) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(1300)
  T.ok("after dying: the bill, and you stay where you are", 5000 - T.purse() == 350 and T.told("Clinic: emergency room") and T.called("ENTITY::SET_ENTITY_COORDS") == 0, "paid $" .. 5000 - T.purse() .. "; " .. T.notices())
end)

panelCase("death in custody", function()
  start() soon()
  T.toggle("Wake up at the nearest clinic", false)
  T.choose("Hospital bill after dying", 3)
  T.purse(5000) T.mark()
  T.emit("custody", {on = true, place = "station"}) T.wait(300)
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(700)
  T.ok("the prison's infirmary sends no bill", T.purse() == 5000 and T.sent("hospital_bill") == 0, "paid $" .. 5000 - T.purse())
  T.emit("custody", {on = false}) T.wait(300)
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(700)
  T.ok("free again: the bill as always", 5000 - T.purse() == 500, "paid $" .. 5000 - T.purse())
end)

panelCase("sleep and time heal", function()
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


-- ---- 0.4.0: twelve clinics, the course of a wound, the follow-up, help for others, the hospital, the rule book
local minute                                                 -- the game's clock of these cases, in minutes of the day
local function clock(at)
  minute = at
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return 3 + minute // 1440 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return minute // 60 % 24 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return minute % 60 end)
end
local function pass(minutes)
  minute = minute + minutes T.set("nextCourse", 0) T.wait(200)
  T.till(2000, function() return T.need("nextCourse") > 0 end) T.wait(60)      -- the clock was looked at, and in that frame the way you walk was set
end
local function state() return T.says("Healing") end

panelCase("twelve clinics, each found from its own door", function()
  local all, ids, missed = T.need("CLINICS"), {}, {}
  local closest = T.need("closest")
  for _, c in ipairs(all) do
    ids[c.id] = true
    local got = closest({x = c.x + 3, y = c.y - 3, z = 0})
    if not got or got.id ~= c.id then missed[#missed + 1] = c.name end
  end
  local count = 0 for _ in pairs(ids) do count = count + 1 end
  T.ok("twelve, each with a name of its own", #all == 12 and count == 12, #all .. " clinics, " .. count .. " ids")
  T.ok("each is the nearest one at its own place", #missed == 0, table.concat(missed, ", "))
  T.ok("the four that were missing", ids.dalton and ids.hamlet and ids.henderson and ids.lento, "Dalton Island, Hamlet, Henderson, Key Lento")
end)

panelCase("the pace of a leg comes back evenly", function()      -- by the way you get in ten seconds, question 599
  local L = T.need("LEG")
  for _, least in ipairs({L.broken, L.wound, L.sprain}) do
    local before, good, seen = 0, true, {}
    for left = 100, 0, -5 do
      local x = L.pace(least, left / 100)
      good = good and x >= before - 1e-9 and x <= 3.0001 and (x <= 1.5 or x >= 2 - 1e-9)
      before, seen[#seen + 1] = x, string.format("%.2f", x)
    end
    T.ok("from " .. least .. " up to 3, never between a jog and a sprint", good and L.pace(least, 1) == least and math.abs(before - 3) < 1e-6, table.concat(seen, " "))
  end
  T.ok("a shot leg: a jog until a quarter is left, then a sprint", L.pace(L.wound, .27) == 1.5 and L.pace(L.wound, .24) >= 2, L.pace(L.wound, .24))
end)

panelCase("a broken leg heals by the game's clock", function()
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
      seen[#seen + 1] = state():match(": (%l+)") T.value("highest pace at " .. share * 100 .. " % of " .. l[2] .. " min", rate)
      if share == .05 then T.near("treated: still as slow as at first", rate, 1.5, .1) elseif share == .3 then T.near("healing: you still jog", rate, 1.5, .01) else T.ok("good: you sprint, a little slower", rate > 2 and rate < 3, tostring(rate)) end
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

panelCase("running on it sets it back", function()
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

panelCase("Hard: sleep counts twice, the report shows how far it is", function()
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

panelCase("wounds after a break", function()
  clinic() clock(600)
  T.keep(T.need("wounds"))
  local C, whose = T.need("C"), T.need("whose")
  wound("fall", "leg", .30) wound("shot", "arm", .12) wounds()[1].splint, wounds()[2].bleed = true, 0 T.wait(600)
  local kept = (C.back() or {})[whose.look()] T.ok("they are written down", kept ~= nil and #kept == 2, kept and #kept)
  local name = wounds()[1].name
  T.emit("player_spawned", {}) T.wait(700)
  T.ok("a save is loaded: still there, and nothing bleeds", #wounds() == 2 and wounds()[1].name == name and wounds()[1].splint == true and wounds()[2].bleed == 0, list())
  T.set("nextSave", vh.ticks() + 400) clock(300) T.emit("player_spawned", {}) T.wait(300)      -- the clock and the event of a load come in one moment: nothing is written down between them
  T.ok("an older save knows nothing of them", #wounds() == 0, list())
  clock(600) wound("fall", "leg", .30) T.wait(600) cfg.stay = false T.emit("player_spawned", {}) T.wait(300)
  T.ok("switched off: a new start", #wounds() == 0, list()) cfg.stay = true
  T.need("dropFollow")() T.set("follow", {id = "x", name = "x", day = T.need("S").day() + 5, hour = 10}) T.need("keepFollow")() T.need("readFollow")()
  T.ok("nor of the follow-up", T.get("follow") == nil) T.need("dropFollow")()
end)
panelCase("the follow-up", function()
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
  local here = T.need("hospitalHere") T.later(function() T.set("hospitalHere", here) end) T.set("hospitalHere", function() return true end)
  walk(7) T.ok("also with the Hospital part on: that appointment is kept here", choices(walk(1)):find("follow free", 1, true) ~= nil)
  T.answer("follow") T.wait(100)
  T.ok("full health, nothing paid, the date is over", at.hp == 200 and T.purse() == 2000 and T.sent("date_drop") == 1 and T.says("Follow-up") == "none", at.hp .. " health, $" .. T.purse())
  T.set("inside", c) T.set("follow", {id = c.id, name = c.name, day = T.need("S").day() - 1, hour = 10}) T.emit("medicine_plan", {from = "hospital", left = 0, missed = 2, done = true}) T.wait(40) T.mark()
  T.need("followUp")() T.ok("tablets left out: it shows, still free", T.told("left out some of your tablets") and T.get("follow") == nil and T.purse() == 2000, T.notices()) T.set("inside", nil)
  T.need("bookFollow")(c) T.mark() minute = minute + 3 * 1440 T.wait(1300)
  T.ok("missed: it goes, and nothing is lost", T.says("Follow-up") == "none" and T.told("nothing is lost") and T.purse() == 2000, T.notices())
end)

panelCase("a bandage for somebody else", function()
  start()
  local ped = vh.native("PLAYER::PLAYER_PED_ID")             -- stands in for the one on the ground: only this mod believes it
  local hp, low = 60, true
  T.fakeVh("nearby_people", function() return low and {ped} or {} end) T.fakeVh("story_person", function() return false end) T.fakeVh("mission", function() return false end)
  T.fake("PED::IS_PED_HUMAN", true) T.fake("PED::IS_PED_RAGDOLL", true) T.fake("PED::WAS_PED_KNOCKED_OUT", false) T.fake("PED::IS_PED_IN_COMBAT", false)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil) T.fake("TASK::CLEAR_PED_TASKS", nil)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) hp = v end)
  T.set("last", nil) T.set("eventAt", -99999) T.need("stock").bandage = 2 T.set("gauze", 0)
  local F = T.need("harm").F local odds = F.roll F.roll = function() return 0 end T.later(function() F.roll = odds end)      -- the aid works; what chance does is a case of its own
  soon() T.wait(1200) T.ok("not at once: many only stumble", T.panel() == nil)
  T.till(6000, function() return T.panel() ~= nil end)
  local p = T.panel()
  T.ok("two seconds on the ground: the prompt", p and p.kind == "prompt" and p.text == "Bandage them", p and p.text)
  T.mark() T.answer("use") T.till(8000, function() return T.sent("aid") > 0 end)
  local k, d = T.sent("deed")
  T.ok("80 % of their health, one bandage less, a good deed", hp == 160 and T.need("stock").bandage == 1 and k == 1 and d.what == "rescue" and d.points == 3, hp .. " health, " .. T.need("stock").bandage .. " bandages")
  T.ok("the others hear who was helped, and you know them now", T.sent("aid") == 1 and T.sent("known_add") == 1)
  local yours = true T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function() return yours end) T.need("stock").bandage = 2
  hp = 60 T.till(8000, function() return T.panel() ~= nil end) T.mark() T.answer("use") T.till(8000, function() return T.sent("aid") > 0 end)
  k, d = T.sent("deed")
  T.ok("you knocked them down yourself: put right, no rescue and no new friend", hp == 160 and k == 1 and d.what == "made good" and d.points == 1 and T.sent("known_add") == 0 and T.told("they know who did it"), (d and d.what .. " " .. d.points or "no deed") .. ", " .. T.notices())
  yours = false
  hp = 60 T.toggle("Bandage others", false) T.wait(1300) T.ok("switched off: no prompt", T.panel() == nil)
  T.toggle("Bandage others", true) T.till(8000, function() return T.panel() ~= nil end) T.ok("on again: it is back", T.panel() ~= nil)
  low = false T.wait(1300) T.ok("nobody there any more: gone", T.panel() == nil)
end)

panelCase("badly hurt: the ambulance of the hospital", function()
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
  local then_ = hp T.wait(1800) T.ok("in the ambulance nothing bleeds", hp == then_, then_ .. " to " .. hp)
  T.purse(2000) T.mark()
  T.emit("hospital_state", {id = "somebody-else", state = "treated", cost = 900}) T.wait(150) T.ok("an answer for somebody else counts nothing", #wounds() == 1 and T.purse() == 2000)
  T.emit("hospital_state", {id = a.id, state = "treated", place = "Vice City Hospital", cost = 650}) T.wait(200)
  T.ok("treated: healed, and the bill", #wounds() == 0 and hp == 200 and T.purse() == 1350, #wounds() .. " wounds, " .. hp .. " health, $" .. T.purse())
  T.emit("hospital_state", {id = a.id, state = "over"}) T.wait(150) T.ok("and it is over", T.need("ride") == nil)
  here = false T.mark() T.press("Ask for an ambulance") T.wait(150)
  T.ok("without the Hospital part: as it was", T.sent("hospital_ask") == 0 and T.told("Hospital part is off"), T.notices())
end)

panelCase("treated by the hospital without being asked by us", function()
  start() T.set("ride", nil)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::GET_ENTITY_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.mark() wound("shot", "leg", .12) wound("fall", "arm", .2) T.purse(2000) local had = #wounds()
  T.emit("hospital_state", {id = "hospital:1", state = "treated", who = "person", place = "St. Vitus", cost = 0, billed = true}) T.wait(150)
  T.ok("somebody else was treated: your wounds stay", had > 0 and #wounds() == had, #wounds() .. " of " .. had)
  T.emit("hospital_state", {id = "hospital:2", state = "arrived", who = "player", place = "St. Vitus"}) T.wait(150) T.ok("only there: they stay, too", #wounds() == had, tostring(#wounds()))
  T.emit("hospital_state", {id = "hospital:2", state = "treated", who = "player", place = "St. Vitus", cost = 900, billed = true}) T.wait(150)
  T.ok("you were treated: all healed, and no second bill", #wounds() == 0 and T.purse() == 2000 and T.sent("bill") == 0, #wounds() .. " wounds, $" .. T.purse())
end)

panelCase("the hospital looks after you: nobody else does", function()
  start() soon() T.set("ride", nil) T.set("theirs", nil)
  local better, moves, wake = vh.better, 0, T.need("wakeUp")
  T.fakeVh("better", {running = function(part) return part == "hospital" end}) T.later(function() T.set("theirs", nil) vh.better = better end)
  T.set("wakeUp", function(_, there) moves = moves + 1 if there then there(true, T.need("CLINICS")[1]) end end) T.later(function() T.set("wakeUp", wake) end)
  local hp = 200
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake(LIFE, function(_, v) hp = v end)
  wound("shot", "leg", .12) T.purse(5000)
  T.emit("hospital_state", {id = "h:1", state = "coming", who = "player"}) T.wait(100) T.ok("still on its way: you bleed", not T.need("cared")())
  T.emit("hospital_state", {id = "h:1", state = "arrived", who = "player"}) T.wait(200)
  local before = hp T.wait(1800) T.ok("with the doctor nothing bleeds", hp == before, before .. " to " .. hp)
  T.mark() T.emit("clinic_take", {from = "City ambulance", fee = 120}) T.wait(300)
  local k, d = T.sent("clinic_done")
  T.ok("nobody takes you on to a clinic as well", k == 1 and d.ok == false and moves == 0 and T.purse() == 5000 and #wounds() == 1, moves .. " moves, $" .. T.purse())
  local spots, near, far = T.need("spots"), T.need("nearest"), T.need("nearestD") local c = T.need("CLINICS")[1]
  local here, was = T.need("posOf")(T.need("me")()), spots[c.id]
  spots[c.id] = {x = here.x, y = here.y, z = here.z, h = 0} T.set("nearest", c) T.set("nearestD", 1) T.set("nextNear", vh.ticks() + 60000) T.set("armed", true)
  T.later(function() spots[c.id] = was T.set("nearest", near) T.set("nearestD", far) T.set("nextNear", 0) T.set("armed", false) end)
  T.wait(300) T.ok("and the clinic's marker asks nothing meanwhile", T.need("inside") == nil and T.panel() == nil)
  T.emit("hospital_state", {id = "h:2", state = "over", who = "player"}) T.wait(100) T.ok("somebody else's end changes nothing", T.need("cared")())
  T.emit("hospital_state", {id = "h:1", state = "over", who = "player"}) T.wait(100) T.ok("over: the clinic is there again", not T.need("cared")())
  T.emit("hospital_state", {id = "h:3", state = "arrived", who = "player"}) T.wait(100) T.fakeVh("better", {running = function() return false end})
  T.ok("the part Hospital goes off: it does not count any more", not T.need("cared")())
end)

panelCase("after dying: one of the two brings you", function()
  start() soon() T.set("ride", nil) T.set("theirs", nil)
  local better, moves, wake = vh.better, 0, T.need("wakeUp")
  T.fakeVh("better", {running = function(part) return part == "hospital" end}) T.later(function() T.set("theirs", nil) vh.better = better end)
  T.set("wakeUp", function() moves = moves + 1 end) T.later(function() T.set("wakeUp", wake) end)
  T.toggle("Wake up at the nearest clinic", true) T.choose("Hospital bill after dying", 2)
  local function die(answer)
    moves = 0 T.purse(5000) T.mark() healed() T.emit("player_died", {}) T.wait(200) T.emit("player_spawned", {})
    if answer then T.emit("hospital_state", {id = "h:4", state = "waking", who = "player"}) end
    T.wait(1700)
  end
  die(true) T.ok("the hospital does: no way to the clinic, one bill", moves == 0 and 5000 - T.purse() == 250 and T.sent("hospital_bill") == 1, moves .. " moves, paid $" .. 5000 - T.purse())
  T.emit("hospital_state", {id = "h:4", state = "over", who = "player"}) T.wait(100)
  die() T.ok("the hospital says nothing: to the clinic, as ever", moves == 1 and 5000 - T.purse() == 250, moves .. " moves, paid $" .. 5000 - T.purse())
  T.toggle("Wake up at the nearest clinic", false) die() T.ok("switched off here and nothing said: nobody moves you", moves == 0)
end)

panelCase("only dressed at the hospital", function()
  start() clock(600) T.set("ride", nil)
  do local real = T.need("hospitalHere") T.set("hospitalHere", function() return true end) T.later(function() T.set("hospitalHere", real) end) end      -- a ride of the Hospital part counts only while that part runs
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

panelCase("the voice on the emergency line", function()
  start()
  wound("stab", "arm", .03) wound("shot", "leg", .12) wound("shot", "belly", .20)
  T.set("stillSince", nil)                                      -- five seconds of standing still close a small wound by themselves
  local small, leg, inner = wounds()[1], wounds()[2], wounds()[3]
  T.emit("aid_line", {id = "injuries-1", what = "press"}) T.wait(80)
  T.ok("pressing: the small one stops, the big one bleeds half as much", small.bleed == 0 and math.abs(leg.bleed - .5) < .01, small.bleed .. ", " .. leg.bleed)
  T.ok("not the one inside", inner.inner and math.abs(inner.bleed - .8) < .01, inner.bleed)
  T.emit("aid_line", {id = "injuries-1", what = "sit"}) T.wait(80)
  T.ok("keeping still helps that one a little", math.abs(inner.bleed - .64) < .01, inner.bleed)
  T.emit("aid_line", {id = "injuries-1", what = "talk"}) T.emit("aid_line", "nonsense") T.wait(80)
  T.ok("talking changes no wound", math.abs(leg.bleed - .5) < .01 and #wounds() == 3, leg.bleed .. ", " .. #wounds() .. " wounds")
end)
panelCase("the rule book", function()
  T.choose("How hard", 2) T.choose("Hospital bill after dying", 3)
  for step, want in ipairs({{1, 2}, {2, 3}, {3, 4}, {3, 4}}) do
    T.emit("rules", {step = step}) T.wait(150)
    T.ok("step " .. step, T.row("How hard").value == want[1] and T.need("cfg").level == want[1] and T.row("Hospital bill after dying").value == want[2], T.row("How hard").value .. ", bill " .. T.row("Hospital bill after dying").value)
  end
  T.emit("rules", {step = 1, parts = {injuries = false}}) T.wait(150)
  T.ok("left out in the book: nothing changes", T.need("cfg").level == 3, "level " .. T.need("cfg").level)
end)

panelCase("a doctor's practice you walk into", function()
  start() T.set("ride", nil)
  local x = 0
  local p = T.need("posOf")(me())
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = p.x + x, y = p.y, z = p.z} end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.mark() T.emit("counter_ask", {kind = "insurance"}) T.wait(60) T.ok("another counter is none of ours", T.sent("counter") == 0)
  wound("stab", "arm", .08)
  T.emit("counter_ask", {kind = "practice"}) T.wait(60)
  local _, c = T.sent("counter")
  local last = c and c.items[#c.items]
  T.ok("the counter knows your wound and its price", c ~= nil and c.kind == "practice" and c.items[1].text == "Stab wound, arm" and last.act == "doctor" and last.right ~= nil and last.why == nil, c and c.items[1].text .. ", " .. tostring(last.right) .. ", " .. tostring(last.why))
  T.emit("counter_do", {from = "injuries", act = "doctor"}) T.wait(100)
  local q = T.panel() T.ok("the doctor asks as in a clinic", q ~= nil and T.get("inside") ~= nil and T.get("inside").practice == true, q and q.name)
  T.answer("all") T.wait(400) T.ok("treated", #wounds() == 0, list())
  x = 9 T.wait(400) T.ok("a few steps away it is over", T.get("inside") == nil)
end)

-- ---- the audit, part 2: what ends, and the money
panelCase("the last wound goes in a night: the others hear it, and the body is let go", function()
  start()
  T.press("Test: concussion") T.wait(400)
  T.switch("you sway", DRUNK, .35, 0)
  T.mark()
  T.emit("slept", {hours = 7, place = "home"}) T.wait(700)
  local k, v = T.sent("wounds")
  T.ok("nothing is left", #wounds() == 0, list())
  T.ok("the others are told that none is left", k > 0 and v.count == 0 and v.dizzy == false, k .. " times, count " .. tostring(v and v.count))
  T.switch("and you do not sway on", DRUNK, 0, 0)
end)
panelCase("the hospital falls silent in the middle of its ride", function()
  start() clock(600)
  local hp, here = 60, true
  local real = T.need("hospitalHere")
  T.set("hospitalHere", function() return here end) T.later(function() T.set("hospitalHere", real) T.set("ride", nil) T.set("deafUntil", 0) T.set("askRideAt", -999999) end)
  T.fakeVh("mission", function() return false end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) hp = v end)
  T.set("last", nil) T.set("ride", nil) T.set("deafUntil", 0) T.toggle("Offer me an ambulance when it is bad", false)
  local function called()
    T.mark() T.press("Ask for an ambulance") T.wait(150)
    local k, a = T.sent("hospital_ask")
    if k ~= 1 then return false end
    T.emit("hospital_state", {id = a.id, state = "loading"}) T.wait(300)
    return T.get("ride") ~= nil and T.get("ride").with == true
  end
  wound("shot", "leg", .12)
  T.ok("it has you", called())
  here = false T.wait(400)
  T.ok("the Hospital part is switched off in the middle: its ride is over for us", T.get("ride") == nil, tostring(T.get("ride") and T.get("ride").id))
  here = true
  T.ok("the next one has you", called())
  T.get("ride").at = vh.ticks() - 899000 T.wait(400)
  T.ok("a quarter of an hour is not over yet: it still counts", T.get("ride") ~= nil)
  T.get("ride").at = vh.ticks() - 901000 T.wait(400)
  T.ok("no word for a quarter of an hour: over as well", T.get("ride") == nil)
end)
panelCase("a bill: the wallet, the account, and one the game refuses", function()
  start()
  local charge, B = T.need("charge"), T.need("bills")
  local store = T.need("_ENV").vh.store
  local function bank() return select(2, T.purse()) end
  T.set("econAt", -99999)
  T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end store.set("bills", nil) end)
  T.purse(1000, 0) T.mark() charge("Test clinic", "surgery", 450) T.wait(100)
  T.ok("from the wallet", T.purse() == 550 and B.open() == 0, "$" .. T.purse())
  T.ok("the account may pay only when its switch says so, and that is off at first", cfg.account == false, tostring(cfg.account))
  T.purse(100, 5000) T.mark() charge("Test clinic", "surgery", 450) T.wait(1200)
  T.ok("the switch is off: what the wallet has, the rest is written off, and the account is left alone", T.purse() == 0 and bank() == 5000 and T.told("written off") and B.open() == 0, "$" .. T.purse() .. " and $" .. tostring(bank()))
  cfg.account = true T.later(function() cfg.account = false end)
  T.purse(100, 5000) T.mark() charge("Test clinic", "surgery", 450)
  T.till(4000, function() return bank() == 4550 end) T.wait(1200)
  T.ok("the wallet does not hold it: from the account, once, and the wallet is left alone", T.purse() == 100 and bank() == 4550 and T.told("from your account") and B.open() == 0, "$" .. T.purse() .. " and $" .. tostring(bank()))
  T.purse(100, 200) T.mark() charge("Test clinic", "surgery", 450) T.wait(100)
  T.ok("neither holds it: what the wallet has, the rest is written off, as it was", T.purse() == 0 and bank() == 200 and T.told("written off") and B.open() == 0, "$" .. T.purse() .. " and $" .. tostring(bank()))
  local refuse = true
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  T.purse(1000, 0) T.mark() charge("Test clinic", "surgery", 450) T.wait(100)
  local kept = store.get("bills", {})
  T.ok("the game refuses the payment: nothing is taken, nothing is written off, the bill waits", T.purse() == 1000 and B.open() == 1 and T.told("The bill waits: the save is protected"), T.notices())
  T.ok("and it is written down, for a load or a crash", #kept == 1 and kept[1].sum == 450 and kept[1].from == "Test clinic", vh.json.encode(kept))
  T.ok("the page shows it", T.says("Bills that wait (in testing)") == "1, $450: the save is protected", T.says("Bills that wait (in testing)"))
  -- the wallet has a part of it, and the game refuses that part: nothing was taken, so nothing is written off
  T.purse(40, 0) local how = B.charge("Test clinic", "a part", 90) local l = B.list()
  T.ok("the part the wallet has is refused: all of it waits", how == "waits" and T.purse() == 40 and #l == 2 and l[2].sum == 90, tostring(how) .. ", $" .. T.purse()) l[2] = nil T.purse(1000, 0)
  B.tick(vh.ticks() + 61000) T.wait(100)
  T.ok("a minute later it is still refused: it waits on", T.purse() == 1000 and B.open() == 1)
  refuse = false T.mark()
  B.tick(vh.ticks() + 200000) T.wait(100)
  T.ok("then it goes through: paid once, and it says so", T.purse() == 550 and B.open() == 0 and T.told("The bill that waited is paid") and #store.get("bills", {}) == 0, "$" .. T.purse() .. ", " .. T.notices())
  B.tick(vh.ticks() + 400000) T.wait(100)
  T.ok("and never a second time", T.purse() == 550)
end)
-- purse.lua (the shared file, the lead's text of 2026-12-26): a booking of the account is asked for and comes later, or never. Here the bank
-- of the test only takes the order; the test says when the money leaves the account.
panelCase("a bill through the account: the booking never comes, or comes late, and the second try with the same sum", function()
  start()
  local charge, B = T.need("charge"), T.need("bills")
  local store = T.need("_ENV").vh.store
  local function bank() return select(2, T.purse()) end
  local function book(sum) local w, b = T.purse() T.purse(w, b + sum) end      -- the bank books: the money leaves the account, or comes back
  local asked, back = 0, 0
  local function receipts() return select(2, T.notices():gsub("The bill that waited is paid", "")) end      -- since begin()
  T.set("econAt", -99999) cfg.account = true T.later(function() cfg.account = false end)
  T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end store.set("bills", nil) T.set("deal", nil, "=purse") T.set("late", nil, "=purse") end)
  T.fakeVh("bank_take", function() asked = asked + 1 return true, "asked" end)
  T.fakeVh("bank_add", function(sum) back = back + sum book(sum) return true, "asked" end)      -- a booking turned back: here it is on the account at once
  local function begin(between)                   -- a bill of $450, the wallet has $100, the account $5,000: asked of the account, and it never comes
    asked, back = 0, 0
    T.set("deal", nil, "=purse") T.set("late", nil, "=purse")
    T.purse(100, 5000) T.mark() charge("Test clinic", "surgery", 450)
    local t = vh.ticks()
    B.tick(t + 16000)                             -- purse.lua waits fifteen seconds for the account
    T.ok("the booking never comes: the bill waits, nothing is taken", asked == 1 and bank() == 5000 and B.open() == 1 and T.told("The bank did not book $450"), asked .. " asked, $" .. bank() .. ", " .. T.notices())
    if between then between(t) end
    B.tick(t + 77000)                             -- a minute later: the same sum once more
    T.ok("a minute later it is tried again, with the same sum", asked == 2 and B.open() == 0 and bank() == 5000, asked .. " asked")
    return t
  end
  -- 1. the first booking never comes, the second does
  local t = begin()
  book(-450) B.tick(t + 78000) T.wait(60)
  T.ok("the second booking comes: the bill is paid", bank() == 4550 and B.open() == 0 and T.told("The bill that waited is paid"), "$" .. bank() .. ", " .. T.notices())
  for s = 79, 84 do B.tick(t + s * 1000) end T.wait(60)
  T.ok("and it is not turned back for the first one that never came: paid once, $450 gone and no more", bank() == 4550 and back == 0 and asked == 2, "$" .. bank() .. ", turned back $" .. back)
  B.tick(t + 300000) T.wait(60)
  T.ok("nothing is owed afterwards, and nothing is asked a third time", B.open() == 0 and #store.get("bills", {}) == 0 and asked == 2 and bank() == 4550 and receipts() == 1, B.open() .. " wait, " .. asked .. " asked, " .. receipts() .. " receipts")
  -- 2. the first booking comes late, after the second try was made; then the second comes as well
  t = begin()
  book(-450) B.tick(t + 78000) T.wait(60)
  T.ok("the first booking comes late, while the second is on its way: the bill is paid with it", bank() == 4550 and B.open() == 0 and T.told("The bill that waited is paid"), "$" .. bank() .. ", " .. T.notices())
  B.tick(t + 79000) B.tick(t + 80000)
  T.ok("what paid the bill stays paid: nothing is turned back yet", bank() == 4550 and back == 0, "$" .. bank() .. ", turned back $" .. back)
  book(-450) B.tick(t + 81000) T.wait(60)
  T.ok("the second booking comes as well: that one is turned back, so the bill is paid once", bank() == 4550 and back == 450, "$" .. bank() .. ", turned back $" .. back)
  for s = 82, 90 do B.tick(t + s * 1000) end B.tick(t + 300000) T.wait(60)
  T.ok("once, and nothing more happens: $450 gone, one receipt, nothing waits", bank() == 4550 and back == 450 and asked == 2 and B.open() == 0 and receipts() == 1, "$" .. bank() .. ", turned back $" .. back .. ", " .. receipts() .. " receipts")
  -- 3. the first booking comes late, before the second try: it is turned back, and the second try pays
  t = begin(function(t)
    book(-450) B.tick(t + 21000)
    T.ok("the first booking comes late, before the second try: it is turned back at once, the bill still waits", bank() == 5000 and back == 450 and B.open() == 1, "$" .. bank() .. ", turned back $" .. back .. ", " .. B.open() .. " wait")
  end)
  book(-450) B.tick(t + 78000) T.wait(60)
  for s = 79, 90 do B.tick(t + s * 1000) end B.tick(t + 300000) T.wait(60)
  T.ok("the second try pays it: once, and that one stays", bank() == 4550 and back == 450 and asked == 2 and B.open() == 0 and receipts() == 1, "$" .. bank() .. ", turned back $" .. back .. ", " .. receipts() .. " receipts")
end)
panelCase("a bill of the one who is not played waits for them: the other one never pays it", function()
  start()
  local charge, B, whose = T.need("charge"), T.need("bills"), T.need("whose")
  local store = T.need("_ENV").vh.store
  local function bank() return select(2, T.purse()) end
  local who, refuse = "jason", true
  T.fakeVh("model_name", function() return "player_" .. who, "ped" end) whose.check()
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  T.set("econAt", -99999)
  cfg.account = true
  T.later(function() cfg.account = false local l = B.list() for i = #l, 1, -1 do l[i] = nil end store.set("bills", nil) end)
  T.purse(1000, 5000) T.mark() charge("Test clinic", "surgery", 450) T.wait(100)
  local k, e = T.sent("bills_waiting")
  T.ok("Jason's bill waits, with his name on it", B.open() == 1 and B.list()[1].who == "jason", vh.json.encode(B.list()))
  T.ok("and the others hear how many wait", k == 1 and e.from == "injuries" and e.count == 1 and e.sum == 450, k .. " times, " .. vh.json.encode(e or {}))
  refuse, who = false, "lucia" whose.check()
  T.purse(2000, 9000) T.mark()
  B.tick(vh.ticks() + 61000) T.wait(100) B.tick(vh.ticks() + 200000) T.wait(700) B.tick(vh.ticks() + 400000) T.wait(700)
  T.ok("Lucia is played, with money in the wallet and in the account: she pays nothing of it", T.purse() == 2000 and bank() == 9000 and B.open() == 1, "$" .. T.purse() .. " and $" .. tostring(bank()))
  T.ok("the page says for whom it waits", T.says("Bills that wait (in testing)") == "1, $450: they wait for Jason", T.says("Bills that wait (in testing)"))
  T.emit("bills_waiting", {from = "hospital", count = 2, sum = 670}) T.emit("bills_waiting", {from = "injuries", count = 9, sum = 9}) T.wait(60)
  T.ok("its own bill comes first: the row stays", T.says("Bills that wait (in testing)") == "1, $450: they wait for Jason", T.says("Bills that wait (in testing)"))
  do
    local list = T.need("bills").list() local was = {} for i, b in ipairs(list) do was[i] = b end
    for i = #list, 1, -1 do list[i] = nil end T.later(function() for i = #list, 1, -1 do list[i] = nil end for i, b in ipairs(was) do list[i] = b end end)
    T.ok("none of its own: it says what waits in the other parts (their event), and never counts itself", T.says("Bills that wait (in testing)") == "none here, 2 in other parts ($670)", T.says("Bills that wait (in testing)"))
    T.emit("bills_waiting", {from = "hospital", count = 0, sum = 0}) T.wait(60)
    T.ok("paid there: none", T.says("Bills that wait (in testing)") == "none", T.says("Bills that wait (in testing)"))
    for i, b in ipairs(was) do list[i] = b end
  end
  T.ok("nothing is told as paid", not T.told("is paid") and T.sent("expense") == 0 and T.sent("bill") == 0, T.notices())
  who = "jason" whose.check()
  T.purse(1000, 5000) T.mark()
  B.tick(vh.ticks() + 600000) T.wait(100)
  k, e = T.sent("bills_waiting")
  T.ok("Jason is back: he pays it, once", T.purse() == 550 and bank() == 5000 and B.open() == 0 and T.told("The bill that waited is paid"), "$" .. T.purse() .. ", " .. T.notices())
  T.ok("and the others hear that none waits any more", k == 1 and e.count == 0 and e.sum == 0, k .. " times, " .. vh.json.encode(e or {}))
  who = "lucia" whose.check() who = "in_a_costume" whose.check()
  refuse = true
  T.purse(1000, 5000) T.mark() charge("Test clinic", "a dressing", 120) T.wait(100)
  T.ok("a bill got in a costume belongs to the one under it", B.open() == 1 and B.list()[1].who == "lucia", vh.json.encode(B.list()))
  refuse, who = false, "jason" whose.check()
  B.tick(vh.ticks() + 800000) T.wait(100) B.tick(vh.ticks() + 1000000) T.wait(700)
  T.ok("and Jason does not pay it either", T.purse() == 1000 and bank() == 5000 and B.open() == 1, "$" .. T.purse() .. " and $" .. tostring(bank()))
end)
panelCase("you die and load a save instead: no bill for a death that did not happen", function()
  start() soon()
  T.toggle("Wake up at the nearest clinic", false) T.choose("Hospital bill after dying", 2) T.set("loadedAt", -99999)
  T.later(function() T.set("loadedAt", -99999) end)
  local function dies() healed() wound("shot", "leg", .12) T.purse(5000, 0) T.mark() T.emit("player_died", {}) T.wait(300) end
  dies() T.emit("player_spawned", {}) T.wait(700)
  T.ok("you come back by yourself: the bill", T.purse() == 5000 - 350, "$" .. T.purse())
  dies() T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(100) T.emit("player_spawned", {}) T.wait(700)
  T.ok("a save is loaded, heard before you stand again: nothing to pay", T.purse() == 5000, "$" .. T.purse())
  T.set("loadedAt", -99999)
  dies() T.emit("player_spawned", {}) T.wait(300) T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(700)
  T.ok("heard a moment after: nothing to pay either", T.purse() == 5000, "$" .. T.purse())
  -- since 2026-12-26 the menu says why there is a new body
  T.set("loadedAt", -99999) dies() T.emit("player_spawned", {why = "load"}) T.wait(700)
  T.ok("the menu says it was a load: nothing to pay, whoever else is silent", T.purse() == 5000, "$" .. T.purse())
  T.set("loadedAt", vh.ticks()) dies() T.emit("player_spawned", {why = "death"}) T.wait(700)
  T.ok("it says a death, some seconds after a load: the bill", T.purse() == 5000 - 350, "$" .. T.purse())
end)

T.case("a mode of its own leaves no wound", function()
  start() T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  T.emit("mode_on", {from = "test", on = true}) T.wait(100) wound("shot", "leg", .30) T.ok("while it runs", #wounds() == 0, #wounds())
  T.emit("mode_on", {from = "test", on = false}) T.wait(100) wound("shot", "leg", .30) T.ok("after it", #wounds() == 1, #wounds())
end)
panelCase("X10 death in Outbreak", function()
  start() soon() T.toggle("Wake up at the nearest clinic", false) T.choose("Hospital bill after dying", 2) T.set("loadedAt", -99999) T.later(function() T.set("loadedAt", -99999) end)
  healed() T.purse(5000, 0) wound("shot", "arm", .12) local had = #wounds()
  T.emit("mode_on", {from = "outbreak", on = true}) T.wait(300) T.emit("player_died", {}) T.wait(300) T.emit("mode_on", {from = "outbreak", on = false})
  T.emit("player_spawned", {why = "death"}) T.wait(1000)
  T.ok("X10 the wounds of before are as they were", #wounds() == had, #wounds())
  T.ok("X10 nothing is paid", T.purse() == 5000, "$" .. T.purse())
end)
panelCase("open wounds wait while a mode of its own runs", function()
  start() T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  local ped, life = me(), 150
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", function() return life end) T.fake("ENTITY::SET_ENTITY_HEALTH", function(e, v) if e == ped then life = v end end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", false) T.fake("CAM::IS_SCREEN_FADED_OUT", false) T.fake("PED::IS_PED_RAGDOLL", false)
  wound("shot", "leg", .30) T.set("owed", 0) T.wait(800)
  local lost = T.get("owed") + 150 - life
  T.ok("before it you bleed", lost > 0, lost)
  T.emit("mode_on", {from = "test", on = true}) T.wait(200)
  local owed, had = T.get("owed"), life T.wait(1800)
  T.ok("while it runs nothing is lost, and you do not limp", T.get("owed") == owed and life == had and T.get("slowed") == false, T.get("owed"))
  T.emit("mode_on", {from = "test", on = false}) T.wait(900)
  T.ok("afterwards it goes on", T.get("owed") ~= owed or life < had)
end)

-- ---------------------------------------------------------------- the finer wounds (harm.lua)
local function chance(of, ...)                      -- chance says these numbers, one after the other, the last one from then on
  local list, i, real = {...}, 0, of.roll
  of.roll = function() i = math.min(i + 1, #list) return list[i] end
  T.later(function() of.roll = real end)
end
local function luck(...) chance(T.need("harm"), ...) end
T.case("each zone, each kind: a name, a part, and a row that makes sense", function()
  local H = T.need("harm")
  local zones, causes, wrong, all = 0, 0, {}, 0
  for zone, z in pairs(H.ZONES) do
    zones = zones + 1
    for cause in pairs(H.CAUSES) do
      local kind = H.KIND[cause]
      for _, side in ipairs({"left", "right"}) do
        for _, loss in ipairs({.02, .10, .35}) do
          all = all + 1
          local w = H.make(kind, nil, loss, {zone = zone, side = side, cause = cause})
          local limb = z.part == "arm" or z.part == "leg"
          if w then
            if not w.name or w.name:find("nil") then wrong[#wrong + 1] = zone .. "/" .. cause .. ": " .. tostring(w.name) end
            if kind ~= "fall" and kind ~= "crash" and kind ~= "burn" and (w.part ~= z.part or w.zone ~= zone or w.side ~= (limb and side or nil)) then wrong[#wrong + 1] = zone .. "/" .. cause .. ": part " .. tostring(w.part) end
            if w.cause ~= cause then wrong[#wrong + 1] = cause .. " got " .. tostring(w.cause) end
            if limb and w.zone and w.zone ~= "head" and w.kind ~= "sprain" and not w.name:find(side, 1, true) then wrong[#wrong + 1] = "no side: " .. w.name end
          elseif loss == .35 and kind ~= "blow" then wrong[#wrong + 1] = zone .. "/" .. cause .. ": no wound of a heavy hit" end
        end
      end
      local row = H.row(zone, cause)
      for k, v in pairs(row) do if v < 0 or v > 1 then wrong[#wrong + 1] = zone .. "/" .. cause .. "." .. k .. " = " .. v end end
    end
  end
  for _ in pairs(H.CAUSES) do causes = causes + 1 end
  T.ok(zones .. " zones, " .. causes .. " kinds, " .. all .. " hits", #wrong == 0 and zones == 10 and causes == 11, table.concat(wrong, "; "):sub(1, 400))
  local r = H.row
  T.ok("the neck bleeds more often than the hand, the head kills more often than the belly", r("neck", "pistol").heavy > r("hand", "pistol").heavy * 10 and r("head", "pistol").death > r("belly", "pistol").death * 5)
  T.ok("a rifle is worse than a pistol, a fist breaks no artery, no limb kills at once", r("chest", "rifle").death > r("chest", "pistol").death and r("neck", "blunt").heavy == 0 and r("thigh", "rifle").death == 0 and r("hand", "explosion").death == 0)
  T.ok("the head has no extra share: the game takes that itself", r("head", "rifle").extra == 0 and r("neck", "pistol").extra > 0)
end)
T.case("bones and weapons", function()
  local H = T.need("harm")
  local function is(bone, zone, side) local z, s = H.of(vh.joaat(bone)) return z == zone and s == side end
  T.ok("head and neck, trunk, limbs with their side", is("skel_head", "head") and is("skel_neck_1", "neck") and is("skel_spine3", "chest") and is("skel_pelvis", "belly") and is("skel_l_upperarm", "upper_arm", "left")
    and is("skel_r_forearm", "forearm", "right") and is("skel_r_hand", "hand", "right") and is("skel_l_thigh", "thigh", "left") and is("skel_r_calf", "calf", "right") and is("skel_l_toe0", "foot", "left"))
  T.ok("a bone nobody knows, or none", H.of(12345) == nil and H.of(nil) == nil and H.of("x") == nil)
  T.ok("weapons", H.cause(0x5875B5DC) == "pistol" and H.cause(0xD20C3144) == "rifle" and H.cause(0xE33BF980) == "shotgun" and H.cause(0x4969611C) == "blade" and H.cause(0xA856495A) == "blunt" and H.cause(0xC24E18BF) == "explosion"
    and H.cause(0xF0C8AEDA) == "animal" and H.cause(0x12345678) == "shot" and H.cause(nil) == "blunt" and H.cause(0x5875B5DC - 0x100000000) == "pistol")
end)
T.case("what chance adds: the level, the vest, and nothing without a zone", function()
  local H = T.need("harm")
  local function hit(level, more) local x = {zone = "chest", cause = "pistol", level = level, critical = true, death = true} for k, v in pairs(more or {}) do x[k] = v end return H.strike("shot", nil, .15, x) end
  luck(0)
  local w, out = hit(1)
  T.ok("Light: only the wound", w and not w.heavy and out.extra == 0 and not out.critical and not out.death)
  w, out = hit(2)
  T.ok("Realistic, bad luck: an artery, critical, deadly, and some more health", w.heavy and w.bleed == 2 and out.critical and out.death and out.extra > 0, tostring(out.extra))
  local _, hard = hit(3) T.ok("Hard costs more", hard.extra > out.extra, hard.extra .. " and " .. out.extra)
  local _, vest = hit(2, {armour = 1}) T.ok("a vest takes the edge off", vest.extra < out.extra * .5, vest.extra)
  _, out = hit(2, {critical = false, death = false}) T.ok("both switches off: neither", not out.critical and not out.death)
  _, out = hit(2, {zone = false}) T.ok("no zone known: nothing is left to chance", out.extra == 0 and not out.death)
  _, out = hit(nil) T.ok("in a mission: the wound alone", out.extra == 0 and not out.critical and not out.death)
  luck(.999) w, out = hit(3) T.ok("good luck: as it always was", not w.heavy and not out.critical and not out.death)
  luck(0) w = H.strike("blow", nil, .10, {zone = "forearm", side = "left", cause = "blunt", level = 2}) T.ok("a blow that breaks a bone", w and w.broken and w.name == "Broken left forearm", w and w.name)
  luck(.999) T.ok("or leaves only a bruise", H.strike("blow", nil, .10, {zone = "forearm", side = "left", cause = "blunt", level = 2}) == nil)
  -- the odds as they are said in the notes: many hits with real chance
  local n = {heavy = 0, death = 0, critical = 0} local seed = 7
  H.roll = function() seed = (seed * 16807) % 2147483647 return seed / 2147483647 end
  for _ = 1, 4000 do local a, b = H.strike("shot", nil, .15, {zone = "head", cause = "pistol", level = 2, critical = true, death = true}) if a.heavy then n.heavy = n.heavy + 1 end if b.death then n.death = n.death + 1 end if b.critical then n.critical = n.critical + 1 end end
  T.near("a pistol in the head, Realistic: deadly at once, of 100", n.death / 40, 22, 3) T.near("critical, of 100", n.critical / 40, 30, 3)
end)

local function gunman(o)                             -- a pretended hit: who, with what, where; you have 200
  local g = {hp = 200, foe = true, bone = "skel_l_thigh", weapon = 0x5875B5DC, d = 10, mission = false}
  for k, v in pairs(o or {}) do g[k] = v end
  T.fakeVh("mission", function() return g.mission end) T.fakeVh("hit_bone", function() return g.bone and vh.joaat(g.bone) end)
  local ped, real = me(), T.need("attacker")         -- who did it is said here: a foe of flesh and blood there is only in the game
  T.set("attacker", function() return g.foe and {ped = ped, d = g.d, weapon = g.weapon} or nil end) T.later(function() T.set("attacker", real) end)
  T.fakeVh("nearby_people", function() return {} end) T.fake("ENTITY::GET_ENTITY_COORDS", {x = 0, y = 0, z = 0})
  T.fake("PED::IS_PED_HUMAN", function() return g.beast ~= true end) T.fake("PED::IS_PED_IN_COMBAT", true)
  T.fake("FIRE::IS_ENTITY_ON_FIRE", function() return g.fire == true end) T.fake("FIRE::IS_EXPLOSION_IN_SPHERE", function() return g.boom == true end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return g.hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) g.hp = v end) T.fake("ENTITY::IS_ENTITY_DEAD", function() return g.hp <= 0 end)
  T.fake("PED::IS_PED_FALLING", false) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.set("last", nil) T.set("hit", nil) T.set("fellAt", -9999) T.set("crashAt", -9999)
  T.need("cfg").ambulance = false T.later(function() T.need("cfg").ambulance = true end)
  function g.hurt(by) T.wait(40) g.hp = g.hp - by T.wait(220) return wounds()[#wounds()] end
  return g
end
T.case("a hit is read: who, with what, where", function()
  start() T.choose("How hard", 2) luck(.999)
  for _, c in ipairs({
    {"a pistol in the thigh", {}, 24, "Gunshot wound, left thigh", "pistol"},
    {"a rifle in the forearm", {bone = "skel_r_forearm", weapon = 0xD20C3144}, 60, "Shattered bone, right forearm", "rifle"},
    {"a shotgun in the chest", {bone = "skel_spine3", weapon = 0xE33BF980}, 30, "Gunshot wound, lung", "shotgun"},
    {"the neck", {bone = "skel_neck_1"}, 24, "Gunshot wound, neck", "pistol"},
    {"a knife in the hand", {bone = "skel_l_hand", weapon = 0x4969611C, d = 1}, 20, "Stab wound, left hand", "blade"},
    {"a bat on the head", {bone = "skel_head", weapon = 0xA856495A, d = 1}, 24, "Concussion", "blunt"},
    {"a dog", {bone = "skel_r_calf", weapon = 0x5595784F, d = 1, beast = true}, 20, "Bite wound, right lower leg", "animal"},
    {"a blast with nobody near", {foe = false, boom = true, bone = "skel_pelvis"}, 24, "Shrapnel wound, belly", "explosion"},
    {"a bone nobody knows, a hard hit", {bone = false}, 40, "Gunshot wound, lung", "pistol"},
    {"and a light one", {bone = false}, 20, "Gunshot wound, arm", "pistol"}}) do
    healed() local g = gunman(c[2]) for _, k in ipairs({"foe", "bone"}) do if c[2][k] == false then g[k] = nil end end
    local w = g.hurt(c[3])
    T.ok(c[1], w and w.name == c[4] and w.cause == c[5], w and w.name .. ", " .. tostring(w.cause) or "none")
  end
  healed()
  local g = gunman() g.foe = nil g.bone = "skel_r_foot" T.set("fellAt", vh.ticks()) local w = g.hurt(60)
  T.ok("a deep fall: the bone the game names", w and w.name == "Broken right foot" and w.cause == "fall", w and w.name)
  healed() g = gunman({}) g.foe = nil g.fire = true
  for _ = 1, 8 do g.hurt(2) end
  T.ok("fire comes in small steps, together they are a burn", #wounds() == 1 and wounds()[1].name == "Burns", list())
end)
T.case("what a hit does beyond the wound", function()
  start() T.choose("How hard", 2) local cfg = T.need("cfg")
  T.keep(cfg).critical = true cfg.kill = 2
  luck(0) local g = gunman({bone = "skel_spine3"}) T.mark() g.hurt(30)
  T.ok("critical at once: an eighth is left", g.hp > 0 and g.hp <= 24 and T.told("nearly killed"), g.hp)
  T.ok("and it bleeds hard", wounds()[1] and wounds()[1].bleed >= 1.6 and wounds()[1].heavy == true, list())
  healed() g = gunman({bone = "skel_spine3"}) cfg.critical = false g.hurt(30)
  T.ok("switched off: hurt, not critical, and never dead by the extra share", g.hp > 140 and g.hp < 170, g.hp)
  healed() g = gunman({bone = "skel_neck_1", hp = 20}) g.hurt(8) T.ok("the extra share ends before death", g.hp >= 5, g.hp)
  healed() g = gunman({bone = "skel_head"}) cfg.kill = 3 g.hurt(30) T.ok("allowed: dead at once", g.hp == 0, g.hp)
  healed() g = gunman({bone = "skel_head", mission = true}) g.hurt(30) T.ok("in a mission: neither", g.hp > 150 and #wounds() == 1, g.hp)
  healed() g = gunman({bone = "skel_head"}) T.fakeVh("mission", function() return nil end) g.hurt(30) T.ok("nor when nobody can tell", g.hp > 150, g.hp)
  T.choose("How hard", 1) cfg.kill, cfg.critical = 3, true healed() g = gunman({bone = "skel_head"}) g.hurt(30) T.ok("nor on Light, whatever the switch says", g.hp > 150, g.hp)
end)
T.case("with Bleeding out a critical hit puts you down", function()
  start() T.choose("How hard", 2) luck(0) local cfg = T.need("cfg") T.keep(cfg).critical = true cfg.kill = 2
  local g = gunman({bone = "skel_spine3"}) T.emit("bleeding_out", {guard = true, floor = 20, down = false}) T.later(function() T.emit("bleeding_out", {guard = false, floor = 0, down = false}) end)
  T.mark() g.hurt(30) local k, v = T.sent("go_down")
  T.ok("told once, by us", k == 1 and v.from == "injuries" and v.why:find("lung", 1, true) ~= nil, k .. " " .. tostring(v and v.why))
end)
T.case("the switch for instant death follows the level until you touch it", function()
  start() local H, cfg = T.need("harm"), T.need("cfg")
  T.later(function() T.choose("A hit can kill at once", 1) T.choose("How hard", 2) end)
  local function at(level) T.choose("How hard", level) return H.deadly() end
  T.ok("left alone: only on Hard", not at(1) and not at(2) and at(3))
  T.choose("A hit can kill at once", 3) T.ok("switched on: on Realistic as well, never on Light", not at(1) and at(2) and at(3))
  T.choose("A hit can kill at once", 2) T.ok("switched off: nowhere", not at(1) and not at(2) and not at(3))
  T.press("Back to the defaults") T.ok("back to the defaults: it follows the level again", cfg.level == 2 and not H.deadly() and at(3))
  T.emit("rules", {step = 2}) T.wait(50) T.ok("the rule book of Hardcore counts as the level", cfg.level == 2 and not H.deadly())
end)
T.case("what each zone does to you", function()
  start() T.choose("How hard", 2)
  T.fake("PED::IS_PED_ON_FOOT", true) T.fake("ENTITY::GET_ENTITY_SPEED", 2.0)
  local function pace(kind, zone, side, loss, cause) healed() wound(kind, nil, loss, {zone = zone, side = side, cause = cause}) T.wait(200) return T.last(MOVE) end
  T.near("thigh", pace("shot", "thigh", "left", .12, "pistol"), 1.5, .01)
  T.near("foot", pace("shot", "foot", "left", .12, "pistol"), 2.0, .01)
  T.near("a broken foot", pace("shot", "foot", "left", .30, "rifle"), 1.2, .01)
  T.near("a broken thigh", pace("shot", "thigh", "left", .30, "rifle"), .7, .01)
  T.near("the belly", pace("stab", "belly", nil, .10, "blade"), 2.0, .01)
  T.near("burns", pace("burn", nil, nil, .10, "fire"), 2.5, .01)
  pace("shot", "thigh", "left", .12, "pistol") T.mark() T.wait(200) T.ok("no jumping on a leg that bleeds", T.called("PAD::DISABLE_CONTROL_ACTION") > 0)
  pace("shot", "hand", "left", .12, "pistol") T.mark() T.wait(200) T.ok("a hand does not stop you", T.called("PAD::DISABLE_CONTROL_ACTION") == 0 and T.called(MOVE) == 0)
  T.fake("PED::IS_PED_SWIMMING", true) T.mark() T.wait(400) T.ok("swimming with it costs breath", T.called(STAMINA) > 0) T.fake("PED::IS_PED_SWIMMING", false)
  T.set("painUntil", vh.ticks() + 60000) pace("shot", "thigh", "left", .12, "pistol") T.set("painUntil", vh.ticks() + 60000) T.wait(100) T.mark() T.wait(200) T.ok("a pain killer: you jump and run", T.called("PAD::DISABLE_CONTROL_ACTION") == 0)
end)
T.case("the others hear zone, side and cause", function()
  start() wound("shot", nil, .12, {zone = "thigh", side = "right", cause = "rifle"}) T.set("woundsSig", nil) T.mark() T.wait(700)
  local k, v = T.sent("wounds")
  T.ok("the new fields, and the old ones as they were", k > 0 and v.zone == "thigh" and v.side == "right" and v.cause == "rifle" and v.heavy == false and v.severe == true and v.kind == "shot" and v.leg == true and v.open == 1 and v.count == 1, vh.json.encode(v or {}))
  T.mark() T.emit("docs_ask", {}) T.wait(50) local _, d = T.sent("docs") local text = d and vh.json.encode(d.list[1]) or ""
  T.ok("the medical report names it", text:find("Gunshot wound, right thigh", 1, true) ~= nil, text:sub(1, 200))
end)
T.case("wounds of before are read on, and damaged ones break nothing", function()
  start() local C = T.need("C") local S = T.need("S")
  vh.store.set("injuries.course", {minute = S.minute(), lists = {a = {
    {kind = "shot", part = "leg", name = "Gunshot wound, leg", bleed = 1, severe = true, bandaged = true, done = 100},
    {kind = "shot", part = "arm", name = "Shattered bone, left forearm", bleed = 0, zone = "forearm", side = "left", cause = "rifle", broken = true, heavy = true},
    {kind = "shot", part = "leg", name = "Gunshot wound, leg", bleed = "x", zone = "tail", side = 7, cause = {}, done = "many", broken = "yes"},
    {kind = "blow", part = 5, name = "Concussion", dizzy = true},
    {kind = 4, name = "nothing"}, "no wound", 17}, b = "nothing"}})
  local back = C.back() local l = back and back.a or {}
  T.ok("the old one as it was", l[1] and l[1].name == "Gunshot wound, leg" and l[1].part == "leg" and l[1].zone == nil and l[1].done == 100 and l[1].bleed == 0, vh.json.encode(l[1] or {}))
  T.ok("the new fields come back", l[2] and l[2].zone == "forearm" and l[2].side == "left" and l[2].cause == "rifle" and l[2].broken == true)
  T.ok("what makes no sense goes, the wound stays", l[3] and l[3].zone == nil and l[3].side == nil and l[3].cause == nil and l[3].done == nil and l[3].broken == nil and l[4] and l[4].part == "chest" and #l == 4, #l)
  local wounds0 = T.need("wounds") T.set("wounds", l) T.mark() T.wait(1200)
  T.ok("and the part runs on with them", T.says("Wounds"):find("Gunshot wound, leg", 1, true) ~= nil and T.sent("wounds") > 0, T.says("Wounds")) T.set("wounds", wounds0)
  vh.store.set("injuries.course", {minute = "x", lists = 5}) T.ok("a store that is none", C.back() == nil) vh.store.set("injuries.course", nil)
end)

-- ---------------------------------------------------------------- first aid (firstaid.lua, tended.lua)
T.case("the odds of first aid", function()
  local F = T.need("harm").F
  local function p(o) local hold, slow, fail = F.odds(o) return hold, math.abs(hold + slow + fail - 1) < 1e-9 end
  local arm = {zone = "forearm", part = "arm", cause = "pistol", who = "officer", lost = 0, after = 10}
  local function with(o) local t = {} for k, v in pairs(arm) do t[k] = v end for k, v in pairs(o) do t[k] = v end return t end
  local base, whole = p(arm)
  T.ok("a forearm holds in four of five cases", base > .8 and base < .9 and whole, base)
  T.ok("chest and belly seldom", p(with{zone = "chest"}) < .4 and p(with{zone = "belly"}) < .4)
  T.ok("an artery, a rifle, much blood lost, help that came late: each makes it worse", p(with{heavy = true}) < base and p(with{cause = "rifle"}) < base and p(with{lost = .7}) < base and p(with{after = 300}) < base)
  T.ok("a bandage helps, a passer-by knows less than an officer, a medic more", p(with{bandage = true}) > base and p(with{who = "lay"}) < base and p(with{who = "medic"}) > base)
  T.ok("the second try is worse, and inside no hand reaches", p(with{again = true}) < base and p(with{zone = "belly", inner = true, bandage = true}) <= .15)
  T.ok("nonsense gives a chance, no fault", select(2, p({})) and select(2, p({zone = 5, lost = "x", after = "y", who = 7})))
end)
local function aidCase(name, rolls, fn)
  T.case(name, function()
    start() T.choose("How hard", 2) T.fake("ENTITY::GET_ENTITY_SPEED", 2.0)
    local g = gunman() local F = T.need("harm").F chance(F, table.unpack(rolls))
    local takes, again = F.TAKES, F.AGAIN F.TAKES, F.AGAIN = 400, 600 T.later(function() F.TAKES, F.AGAIN = takes, again end)      -- the same course, sooner
    local on = true local id = vh.every(500, function() if on then vh.emit("first_aid", {from = "test", who = "player", skill = "officer"}) end end)
    T.later(function() on = false vh.cancel(id) T.emit("first_aid", {from = "test", on = false}) end)
    fn(g, function(v) on = v end, function() local _, v = T.sent("first_aid_state") return v and v.state end)
  end)
end
aidCase("first aid that holds", {0}, function(g, on, state)
  wound("shot", nil, .12, {zone = "thigh", side = "left", cause = "pistol"}) T.mark()
  T.ok("it begins", T.till(3000, function() return state() == "begins" end)) T.ok("and holds", T.till(12000, function() return state() == "held" end), tostring(state()))
  local h = g.hp T.wait(1800) T.ok("no more blood is lost", g.hp == h, h .. " and " .. g.hp)
  g.foe = nil g.hp = g.hp - 1 T.wait(400) T.ok("nor what trickles away otherwise", g.hp == h, g.hp)
  T.mark() wound("stab", nil, .10, {zone = "forearm", side = "left", cause = "blade"}) T.ok("hit again: it all begins anew", T.till(1000, function() return state() == "begins" end))
  T.till(12000, function() return state() == "held" end) on(false) T.ok("they go: over", T.till(5000, function() return state() == "over" end))
  T.ok("the dressing stays on", T.need("bleeding")() == 0, T.need("bleeding")())
end)
aidCase("first aid that only slows it", {.9}, function(g, _, state)
  wound("shot", nil, .12, {zone = "thigh", side = "left", cause = "pistol"}) local w = wounds()[1] T.mark()
  T.till(12000, function() return state() == "slowed" end) T.ok("slowed", state() == "slowed", tostring(state()))
  T.near("less than half as fast", T.need("aided").factor(), .4, .001) T.ok("the wound is still open", w.bleed > 0)
end)
aidCase("first aid that fails, once more, and it goes on", {.999}, function(g, _, state)
  wound("shot", nil, .12, {zone = "thigh", side = "left", cause = "pistol"}) T.mark()
  T.till(12000, function() return state() == "failed" end) local _, v = T.sent("first_aid_state") T.ok("failed, one more try is said", v.state == "failed" and v.again == true)
  T.till(16000, function() local _, x = T.sent("first_aid_state") return x.state == "failed" and x.again == false end) _, v = T.sent("first_aid_state") T.ok("the second fails, too, and there is no third", v.again == false)
  local h = g.hp T.wait(1800) T.ok("the blood goes on", g.hp < h, h .. " and " .. g.hp)
end)
aidCase("first aid without a wound that bleeds is a picture", {0}, function(g, _, state)
  wound("fall", nil, .30, {zone = "calf", side = "left", cause = "fall"}) T.mark() local h = g.hp T.wait(1500)
  T.ok("scene", state() == "scene", tostring(state())) T.ok("no value changes", g.hp == h and #wounds() == 1 and not wounds()[1].splint)
end)
aidCase("first aid ends with a load and with another body", {0}, function(g, on)
  wound("shot", nil, .12, {zone = "thigh", side = "left", cause = "pistol"}) T.wait(1500) T.ok("it runs", T.need("aided").on()) on(false)
  T.emit("player_spawned", {why = "load"}) T.wait(60) T.ok("a load: gone", not T.need("aided").on())
  T.emit("first_aid", {from = "test"}) T.wait(50) T.set("lastPed", "another") T.wait(200) T.ok("another body: gone", not T.need("aided").on())
end)
-- A passer-by helps (passer.lua): the people of the street are pretended in its own file, you are the test's.
local ANNA, BEN = 920001, 920002
local function street(o)
  start() T.choose("How hard", 2) local g = gunman() local PA, F = T.need("aided").passer, T.need("harm").F
  local q = {at = {[ANNA] = {x = 6, y = 0, z = 0}, [BEN] = {x = 9, y = 2, z = 0}}, pose = {}, free = {}, stars = 0, speed = 0.0, folk = {ANNA, BEN}} for k, v in pairs(o or {}) do q[k] = v end
  local mine = {["ENTITY::GET_ENTITY_COORDS"] = function(e) return q.at[e] or q.you or {x = 0, y = 0, z = 0} end, ["ENTITY::DOES_ENTITY_EXIST"] = function() return true end, ["ENTITY::IS_ENTITY_DEAD"] = function(e) return q.dead == e end,
    ["ENTITY::GET_ENTITY_SPEED"] = function() return q.speed end, ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() return true end, ["ENTITY::IS_ENTITY_A_MISSION_ENTITY"] = function(e) return q.theirs == e end,
    ["PED::IS_PED_HUMAN"] = function() return true end, ["PED::GET_VEHICLE_PED_IS_USING"] = function(e) return q.car == e and 5 or nil end, ["PED::GET_PED_RELATIONSHIP_GROUP_HASH"] = function(e) return q.cop == e and vh.joaat("COP") or 1 end,
    ["PED::IS_PED_FLEEING"] = function(e) return q.flees == e end, ["PED::IS_PED_IN_COMBAT"] = function(e) return q.foe == e end, ["PED::IS_PED_IN_MELEE_COMBAT"] = function() return false end, ["PED::IS_PED_SHOOTING"] = function() return false end,
    ["TASK::IS_PED_RUNNING"] = function(e) return q.runs == e end, ["TASK::IS_PED_SPRINTING"] = function() return false end, ["MISC::HAS_BULLET_IMPACTED_IN_AREA"] = function() return q.shots == true end,
    ["PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = function(e, on) q.free[e] = not on end, ["ENTITY::SET_ENTITY_HEADING"] = function() end, ["TASK::TASK_WANDER_STANDARD"] = function(e) q.walks = e end,
    ["TASK::TASK_GO_TO_COORD_ANY_MEANS"] = function(e, to) q.at[e] = to end, ["TASK::CLEAR_PED_TASKS"] = function(e) q.pose[e] = nil end, ["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = function(e, h) q.pose[e] = h end,
    ["PED::IS_PED_USING_SCENARIO_HASH"] = function(e, h) return q.pose[e] == h end, ["PED::IS_PED_USING_ANY_SCENARIO"] = function(e) return q.pose[e] ~= nil end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return q.stars end,
    ["PED::GET_PED_BONE_COORDS"] = function(e, bone) return q.head and {x = 0, y = 0, z = bone == vh.joaat("skel_head") and q.head or 0} or nil end}
  for _, from in ipairs({"=passer", "=stage"}) do
    local real = T.need("n", from) T.set("n", function(name, ...) local f = mine[name] if f then return f(...) end return real(name, ...) end, from) T.later(function() T.set("n", real, from) end)
  end
  T.fakeVh("nearby_people", function(far, most) return far == 18 and most == 24 and q.folk or {} end) T.fakeVh("story_person", function(e) return q.story == e end) T.fakeVh("adopt", function() q.kept = (q.kept or 0) + 1 return true end) T.fakeVh("release", function() q.kept = (q.kept or 0) - 1 return true end) T.fakeVh("model_key", function() return 7 end)
  local roll, pause, will, takes = PA.roll, PA.PAUSE, PA.STILL, F.TAKES PA.roll, PA.PAUSE, PA.STILL, F.TAKES = function() return q.no and 1 or 0 end, 0, 0, 400
  T.later(function() PA.stop("the case is over", true) PA.fresh() local l = T.need("asked", "=stage") for i = #l, 1, -1 do l[i] = nil end PA.roll, PA.PAUSE, PA.STILL, F.TAKES = roll, pause, will, takes end)
  chance(F, q.roll or 0) PA.stop("a new case", true) PA.fresh() T.mark()
  q.PA, q.g = PA, g return q
end
local function shot(zone, loss) wound("shot", nil, loss or .12, {zone = zone or "thigh", side = "left", cause = "pistol"}) return wounds()[#wounds()] end
local function gone(q) return not q.PA.on() and not T.need("aided").on() and q.free[ANNA] ~= false and q.pose[ANNA] == nil end
T.case("a passer-by helps you: one of them, once", function()
  local q = street() local w = shot() T.ok("somebody comes", T.till(1500, q.PA.on) and T.told("somebody comes to help"), T.notices())
  T.till(3000, function() return w.passer end) T.wait(100) local _, v = T.sent("first_aid_state")
  T.ok("they kneel and hold it", q.pose[ANNA] == vh.joaat("kneel_inspect_ground") and q.pose[BEN] == nil and v.state == "held" and v.again == false and T.need("aided").factor() == 0, v and v.state)
  T.wait(600) T.ok("you remember them", T.sent("known_add") == 1)
  vh.emit("first_aid", {from = "test", who = "player", skill = "officer"}) T.wait(650) T.ok("an officer kneels down: they give way", not q.PA.on() and q.free[ANNA] == true and q.walks == ANNA and T.need("aided").by() == "officer", tostring(T.need("aided").by()))
  T.ok("the dressing stays on", w.bleed == 0) T.emit("first_aid", {on = false}) T.wait(60) w.bleed = 1.0 T.wait(1200) T.ok("nobody tries this wound again", not q.PA.on())
end)
T.case("the other of the two is played: the wounds of the one you left stay kept", function()
  start() local W = T.need("whose") local look, kept, lead = W.look, T.get("kept"), T.get("lastModel") local who = "player_jason"
  T.later(function() W.look = look T.set("kept", kept or {}) T.set("lastModel", lead) T.set("lastPed", nil) vh.store.set("injuries.course", nil) end)
  W.look = function() return who end T.set("kept", {}) T.set("lastModel", who) T.set("lastPed", vh.native("PLAYER::PLAYER_PED_ID")) T.wait(60)
  local w = shot("thigh") T.wait(300)
  local function saved(name) local v = vh.store.get("injuries.course", nil) return v and v.lists and v.lists[name] and #v.lists[name] or 0 end
  T.ok("written down at once", saved("player_jason") == 1, saved("player_jason"))
  who = "player_lucia" T.set("lastPed", nil) T.wait(300)
  T.ok("the other one has none, and what is written down still knows yours", #wounds() == 0 and saved("player_jason") == 1, #wounds() .. ", " .. saved("player_jason"))
  who = "player_jason" T.set("lastPed", nil) T.wait(300) T.ok("back again: there it is", wounds()[1] == w and saved("player_jason") == 1)
end)
T.case("a passer-by helps you: hit once more under their hands", function()
  local q = street() local w = shot() T.till(3000, function() return w.passer end) T.wait(100) T.ok("they hold it", T.need("aided").state() == "held" and T.need("aided").factor() == 0)
  local new = shot("chest") T.wait(60)
  T.ok("the old one keeps its dressing, the new one bleeds", w.bleed == 0 and new ~= w and new.bleed > 0 and T.need("aided").factor() == 1, w.bleed .. ", " .. new.bleed .. ", " .. T.need("aided").factor())
  T.need("aided").stop("the test") T.ok("and goes on bleeding when they leave", new.bleed > 0)
end)
T.case("a passer-by helps you: the trunk only slower, and it may fail", function()
  local q = street() local w = shot("chest") T.till(4000, function() return w.passer end) T.wait(60) T.near("slowed at best", T.need("aided").factor(), .4, .001)
  q = street({roll = .999}) w = shot() T.till(4000, function() return w.passer end) T.wait(60) local _, v = T.sent("first_aid_state") T.ok("failed, and no second try", v.state == "failed" and v.again == false and T.need("aided").factor() == 1, v.state)
end)
T.case("a passer-by helps you: who does not come", function()
  local q = street() local cfg = T.need("cfg") T.set("nextTick", 0)
  local function comes(what, field, value, zone, loss) healed() q.PA.fresh() if field then q[field] = value end shot(zone, loss) q.PA.tick() q.PA.tick() local on = q.PA.on() T.ok(what, not on) q.PA.stop("next") if field then q[field] = nil end end
  q.folk = {ANNA} comes("an officer", "cop", ANNA) comes("the story", "story", ANNA) comes("another mod's", "theirs", ANNA) comes("in a car", "car", ANNA) comes("in a fight", "foe", ANNA) comes("in a hurry", "runs", ANNA) comes("running away", "flees", ANNA) comes("most of them", "no", true)
  comes("for a neck", nil, nil, "neck") comes("for a graze", nil, nil, "calf", .05) comes("shots", "shots", true) q.stars = 2 comes("with stars") q.stars = 0 q.speed = 2.0 comes("while you walk") q.speed = 0.0 cfg.passer = false comes("switched off") cfg.passer = true
  healed() q.PA.fresh() shot() q.PA.tick() q.PA.tick() T.ok("but else they do", q.PA.on())
end)
T.case("a passer-by helps you: every way out gives them back", function()
  for _, e in ipairs({{"shots", function(q) q.shots = true end}, {"stars", function(q) q.stars = 1 q.PA.tick() T.get("cur", "=passer").stars = vh.ticks() - 3100 end}, {"you walk off", function(q) q.you = {x = 5, y = 5, z = 0} end}, {"they are afraid", function(q) q.flees = ANNA end}, {"they die", function(q) q.dead = ANNA end},
    {"a mission", function(q) q.g.mission = true end}, {"you go down", function() T.emit("bleeding_out", {down = true, guard = true, floor = 20}) T.wait(60) end}, {"a minute", function(q) T.get("cur", "=passer").kneel = vh.ticks() - 60500 end}, {"a load", function() T.emit("player_spawned", {why = "load"}) T.wait(60) end}}) do
    local q = street() shot() q.PA.tick() q.PA.tick() q.PA.tick() q.PA.tick() local on = q.PA.on() and T.need("aided").by() == "passer"
    e[2](q) if e[1] ~= "a load" then q.PA.tick() end
    T.ok(e[1], on and not q.PA.on() and not T.need("aided").on() and (e[1] == "they die" or e[1] == "a load" or q.free[ANNA] == true and q.pose[ANNA] == nil), tostring(on)) T.emit("bleeding_out", {down = false, guard = false, floor = 0}) T.wait(30)
  end
end)
T.case("a passer-by helps you: the way to you, and stars for a moment", function()
  local q = street() q.at[ANNA] = {x = 17, y = 0, z = 0} q.folk = {ANNA} local sent = 0
  local real = T.need("n", "=passer") T.set("n", function(name, ...) if name == "TASK::TASK_GO_TO_COORD_ANY_MEANS" then sent = sent + 1 return end return real(name, ...) end, "=passer") T.later(function() T.set("n", real, "=passer") end)
  shot() q.PA.tick() q.PA.tick() local cur = T.get("cur", "=passer")
  T.ok("from 17 m they have 28 s, not 15", cur ~= nil and cur.walk > 27000 and cur.walk < 30000, cur and cur.walk) if not cur then return end
  cur.since = vh.ticks() - 16000 q.PA.tick() q.PA.tick() T.ok("they stand after a while: told once more, and only once", q.PA.on() and sent == 2, sent)
  q.stars = 2 q.PA.tick() q.stars = 0 q.PA.tick() T.ok("stars that go again at once: they still come", q.PA.on() and cur.stars == nil)
  cur.since = vh.ticks() - 31000 q.PA.tick() T.ok("too long: they go", not q.PA.on())
end)
T.case("a passer-by helps you: up first, and then on their way", function()
  local function helped() local q = street({head = .8}) shot() for _ = 1, 4 do q.PA.tick() end q.walks = nil return q, T.get("cur", "=passer").kneel ~= nil end
  local q, on = helped() q.PA.stop("a minute is over")
  T.ok("out of the posture, still held while they get up", on and q.pose[ANNA] == nil and q.kept == 1 and q.walks == nil and q.free[ANNA] == false)
  T.wait(1300) T.ok("on their knees: no order yet", q.walks == nil and q.kept == 1) q.head = 1.55 T.wait(700) T.ok("they stand: given back, and they walk on", q.walks == ANNA and q.kept == 0 and q.free[ANNA] == true)
  q = helped() q.PA.stop("a minute is over") T.set("RISE", 1200, "=passer") T.wait(1900) T.set("RISE", 7000, "=passer") T.ok("they never seem to stand: let go all the same", q.walks == ANNA and q.kept == 0)
  q = helped() q.shots = true q.PA.tick() T.ok("shots: at once", q.walks == ANNA and q.kept == 0)
  q = helped() q.PA.stop("a minute is over") q.PA.free() T.ok("the mod stops meanwhile: let go at once", q.kept == 0 and q.free[ANNA] == true)
  q = helped() q.PA.stop("a minute is over") q.PA.stop("a new start", true) T.ok("a load meanwhile: given back, no order", q.kept == 0 and q.walks == nil)
end)
local function patient(rolls)                        -- somebody hurt before you; more(): what they have
  start() local ped, p = vh.native("PLAYER::PLAYER_PED_ID"), {hp = 60, lies = true, there = true}
  T.fakeVh("nearby_people", function() return p.there and {ped} or {} end) T.fakeVh("story_person", function() return false end) T.fakeVh("mission", function() return p.mission == true end) T.fakeVh("hit_bone", function() return vh.joaat("skel_l_forearm") end)
  T.fake("PED::IS_PED_HUMAN", true) T.fake("PED::IS_PED_RAGDOLL", function() return p.lies end) T.fake("PED::WAS_PED_KNOCKED_OUT", false) T.fake("PED::IS_PED_IN_COMBAT", false)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil) T.fake("TASK::CLEAR_PED_TASKS", nil)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return p.hp end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake(LIFE, function(_, v) p.hp = v end)
  T.set("last", nil) T.set("eventAt", -99999) T.need("stock").bandage = 1 T.set("gauze", 0) T.need("lying").done, T.need("lying").list = {}, {}
  chance(T.need("harm").F, table.unpack(rolls)) T.fakeVh("after", function(ms, fn) return vh.after(math.min(ms, 200), fn) end)
  p.key = tostring(ped) T.mark() return p
end
T.case("your help for others fails once, and holds the second time", function()
  local p = patient({.999, 0}) T.till(8000, function() return T.panel() ~= nil end) T.answer("use") T.till(8000, function() return T.told("does not hold") end)
  T.ok("nobody is worse off, a bandage is gone", p.hp == 60 and T.need("stock").bandage == 0 and T.sent("aid") == 0, p.hp)
  T.ok("one more try", T.till(8000, function() return T.panel() ~= nil end)) T.answer("use") T.ok("with bare hands", T.told("with your hands"), T.notices()) T.till(8000, function() return T.sent("aid") > 0 end)
  T.ok("they come round", p.hp == 160, p.hp)
end)
T.case("your help for others fails twice: then an ambulance", function()
  local p = patient({.999}) for _ = 1, 2 do T.till(8000, function() return T.panel() ~= nil end) T.answer("use") T.wait(400) end
  T.ok("said so, and nothing taken from them", p.hp == 60 and T.told("cannot stop it"), T.notices()) T.wait(2400) T.ok("no third try", T.panel() == nil)
end)
T.case("the suspect you shot: first aid until the ambulance is there", function()
  local p = patient({0}) p.lies = false T.wait(2600) T.ok("somebody who stands is not asked about", T.panel() == nil)
  T.emit("first_aid_ask", {from = "police-duty", who = p.key, cause = "pistol"}) T.till(3000, function() return T.panel() ~= nil end)
  T.ok("the hint", T.panel() and T.panel().text == "Give first aid", T.panel() and T.panel().text) T.answer("use") T.till(8000, function() return T.sent("aid") > 0 end)
  T.ok("held, and no friend for life", p.hp == 160 and T.told("until the ambulance is there") and T.sent("known_add") == 0, T.notices())
  p = patient({0}) p.lies, p.mission = false, true T.emit("first_aid_ask", {who = p.key}) T.wait(1200) T.ok("not in a mission", T.panel() == nil)
end)
-- Cases of real_test.lua, only in the real game; named here because the menu looks for their names in this file:
--   T.case("for real: you lie and somebody kneels")
--   T.case("for real: where a shot hits you")
--   T.case("for real: what you wear")
--   T.case("for real: a dressed leg, sprint and aim")
--   T.case("for real: a passer-by and your blood")
load(vh.read_file("better-life/parts/injuries/real_test.lua") or vh.read_file("parts/injuries/real_test.lua") or vh.read_file("real_test.lua"), "=real_test.lua")()(T)
