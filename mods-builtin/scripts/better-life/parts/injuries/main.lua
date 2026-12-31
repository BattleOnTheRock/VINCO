-- Injuries: what hits you leaves a wound that stays, with consequences down to death, and with something to do about each.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing. It uses nothing but vh and is meant
-- to become a part of Better Life once it is confirmed in the game.
-- A bandage costs $15 and halves the bleeding, inner bleeding needs more; stand still for five seconds and the blood clots.
--   what hit you    the health you lost since the last look (ENTITY::GET_ENTITY_HEALTH), put together over 150 ms
--   where           vh.hit_bone (PED::GET_PED_LAST_DAMAGE_BONE; GTA VI's bone ids are the hash of the bone's name)
--   with what       ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY for the people around you, then the weapon in their hand
--   falls, crashes  the height drops (PED::IS_PED_FALLING comes about 1.5 s late); the vehicle's speed gone at once
--   consequences    health (ENTITY::SET_ENTITY_HEALTH), SET_PED_MAX_MOVE_BLEND_RATIO, _CHANGE_PED_STAMINA,
--                   the view sways while you aim (sway.lua; Body feedback does it when it runs), _SET_PED_DRUNKNESS (dizzy), vh.dim
--   items           TASK::GET_ITEM_INTERACTION_ITEM_ID, or one less of them in your bag
--   clinics         clinics.txt, twelve places from the GTA VI Landmarks Data of gtadb.org (CC BY 4.0). The marker
--                   stands before the door (doors.txt, our own reckoning), at a house without a known one beside the road
--   hospital bill   after dying, and for every treatment: a bill to the Economy mod (event "bill"), which collects it and keeps
--                   what you can't pay as a debt; without that mod bills.lua: wallet, else account, else the rest is written off
--   documents       a medical report and the last invoices for the phone's Documents (events "docs_ask", "docs", "doc_do")
--   an ambulance    event "ambulance" (City services): every bleeding stops, a break is splinted, health is at least 60 %. The
--                   answer is "ambulance_done" {wounds, needs = how many a clinic has to treat}; the bill is the caller's.
--                   "critical" goes out while you are losing consciousness. "clinic_take" {from, fee}: they drive you to the nearest
--                   clinic, everything is treated there; the answer is "clinic_done" {ok, name, price}
--                   While the Hospital part looks after you (any "hospital_state" of the player, from "loading" to "over") nobody here treats,
--                   moves or charges you as well, and nothing bleeds. After dying it says "waking" when it brings you to a hospital itself:
--                   then only the bill comes from here
--   a hospital      with the Hospital part: badly hurt, you are asked whether an ambulance shall come ("hospital_ask"). On
--                   "hospital_state" treated its cost goes the way of every other bill. care = "full" or "night", or none named:
--                   everything is healed. "dress": every wound is closed and splinted and heals by its own course from there
--   healing         Light heals in real minutes. Realistic and Hard count the game's clock: fresh, treated, healing, good. What a
--                   wound does to you fades on the way, running on a hurt leg sets it back. Never seen in the game yet
--   a follow-up     the day after surgery or a set bone, free: an appointment for the Planner (stage.lua)
--   the doctor      clinic.lua and doctor.lua: three questions, a treatment that takes its time, and wounds that are still there after a break
--   finer wounds    harm.lua: zone, side and cause of a hit, and what chance adds at Realistic and Hard: an artery, a break, critical or dead at once
--   a passer-by     passer.lua: now and then somebody of the street helps while you stand still
--   first aid       tended.lua, firstaid.lua: somebody kneels beside you ("first_aid"), and what comes of it ("first_aid_state")
--   others          somebody who lies unconscious in front of you: one of your bandages, by the prompt beside them
-- The "Blood" bar and the splints are the mod's own. A bandage is the game's item Gauze (vh.give_item, vh.take_item).

local function n(name, ...) return vh.native(name, ...) end
local S                                          -- the stage: the clock, the planner, postures. Without it the mod runs as it always did
do
  local make = vh.every and vh.has("read_file") and load(vh.read_file("stage.lua") or "", "=stage")
  make = make and make()
  S = make and make(vh, "injuries") or nil
end
local whose = S and load(vh.read_file("whose.lua"), "=whose")()(vh) or nil
local C                                          -- clinic.lua, further down
local LEVELS = {"Light", "Realistic", "Hard"}
local RATE = {0.0030, 0.0055, 0.0090}            -- share of all health one open wound costs a second
local PAINKILLERS, ADRENALINE, FIRST_AID = 0x3ADCAB33, 0x11B52F05, 0xD2801C3F
local GAUZE, TRAUMA = 0xA059B91C, 0x5D2BDB2E      -- the game's own Gauze is the bandage; a Trauma Kit works like a First Aid Kit
local MAX_WOUNDS, MAX_SEVERE = 4, 2

-- ---------------------------------------------------------------------------------------------------- what is where
-- harm.lua: bones, weapons, and the table of what each hit does. aided: the first aid of others (tended.lua). Without the files no hit leaves a wound.
local harm, aided
do
  local make = vh.has("read_file") and vh.read_file("harm.lua")
  harm = make and load(make, "=harm")()(vh) or nil
end

-- ---------------------------------------------------------------------------------------------------- state
local cfg
local wounds = {}            -- {kind, part, name, bleed, inner, severe, broken, splint, bandaged, at}
local stock = vh.store.get("stock", {bandage = 2, splint = 0})
stock = {bandage = tonumber(stock.bandage) or 0, splint = tonumber(stock.splint) or 0}
local last, lastPed, hit = nil, nil, nil   -- hit: {loss, first, inCar, ...}: losses close together are one hit
local fellAt, speedWas, crashAt = -9999, 0, -9999
local painUntil, adrenalineUntil, stillSince, pressing, busyUntil = 0, 0, nil, false, 0
local kept, lastModel = {}, nil                  -- the wounds of the other lead, while you play this one
local owed, dizzy, slowed, nextTick, nextDark, nextSave, lastTick = 0, false, false, 0, 0, 0, 0
local hurtBy, counts, countPed, seenItem, seenAt, critical, dimmed = {}, {}, nil, nil, -99999, false, false

local function me() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, false) end
-- The part Bleeding out: you go down at its floor instead of dying. So no health is taken below that, and what is taken is told: it is no hit.
local downAt, downFloor, isDown = -99999, 0, false
vh.on("bleeding_out", function(_, v)
  if type(v) == "table" then downAt, downFloor, isDown = vh.ticks(), v.guard and tonumber(v.floor) or 0, v.down == true end
end)
local function lowest() return vh.ticks() - downAt < 3000 and downFloor or 0 end
local function took(by) if by > 0 and lowest() > 0 then vh.emit("health_taken", {by = by}) end end
local function lies() return isDown and vh.ticks() - downAt < 3000 end      -- on the ground: nothing of this goes on meanwhile
local function tell(text) if cfg.tell then vh.notify("Injuries: " .. text) end end
local function saveStock() vh.store.set("stock", stock) end
local receipts = S and load(vh.read_file("receipts.lua"), "=receipts")()(vh, "injuries", S, {      -- an older save gives the money back
  stock = {has = function(d) return (stock[d.what] or 0) > 0 end, undo = function(d) stock[d.what] = math.max(0, (stock[d.what] or 0) - 1); saveStock() end},
}) or nil
local function bleeding()                     -- all open wounds together
  local sum = 0
  for _, w in ipairs(wounds) do sum = sum + w.bleed end
  return sum
end
local function has(what, open)                -- open: only when nothing eases it
  for _, w in ipairs(wounds) do if w[what] and not (open and w.splint) then return w end end
end
local function hurts(part)                       -- of two the one that is felt more
  local best
  for _, w in ipairs(wounds) do if w.part == part and w.kind ~= "graze" and (not best or w.broken and not w.splint and not (best.broken and not best.splint)) then best = w end end
  return best
end
local function worst()                           -- the one a helper sees first: what bleeds most, else a break, else any
  local best, most
  for _, w in ipairs(wounds) do
    local v = w.bleed * 10 + (w.inner and 3 or 0) + (w.broken and not w.splint and 2 or 0) + (w.severe and 1 or 0)
    if not best or v > most then best, most = w, v end
  end
  return best
end
local function eased(now) return now < painUntil or now < adrenalineUntil end

-- ---------------------------------------------------------------------------------------------------- the course of a wound
local COURSE = {                                 -- game minutes until it is good
  [2] = {flesh = 720, broken = 720, dizzy = 360, sprain = 360},
  [3] = {flesh = 1440, broken = 2880, dizzy = 1440, sprain = 1440},
}
local REAL = 123 / 1440                          -- real minutes in a minute of the game
local function courseOf(w)                       -- nil: it heals in real minutes, or not without a doctor
  local c = S and COURSE[cfg.level]
  if not c or w.kind == "graze" or w.lung or w.inner then return end
  return w.broken and c.broken or w.dizzy and c.dizzy or w.sprain and c.sprain or c.flesh
end
local function phase(w)                          -- fresh, treated, healing or good; and how far it is, 0 to 1
  local need = courseOf(w)
  if w.bleed > 0 or w.broken and not w.splint or not need and (w.lung or w.inner) then return "fresh", 0 end
  local share = need and math.min(1, (w.done or 0) / need) or 0
  return share < 0.15 and "treated" or share < 0.75 and "healing" or "good", share
end
local function felt(w)                           -- how much of its effect is left, 1 to 0.1
  local name, share = phase(w)
  return (name == "healing" or name == "good") and math.max(0.1, 1 - share) or 1
end
local function toGo(w)                           -- in words; nil without a course
  local need = courseOf(w)
  return need and string.format("about %d min to go", math.max(1, math.ceil((need - (w.done or 0)) * REAL)))
end

local away                                       -- a load, a scene, a dark screen: nothing bleeds
do
  local modeAt, wasAt = -99999, -99999            -- a mode with rules of its own (Outbreak), said every three seconds
  vh.on("mode_on", function(_, v) if type(v) == "table" then wasAt = vh.ticks() modeAt = v.on == true and wasAt or -99999 end end)
  -- "mode": such a mode runs. "lately": or it ended a moment ago; a death in it ends it, and the two are heard in any order
  function away(which)
    if which == "mode" then return vh.ticks() - modeAt < 10000 elseif which == "lately" then return vh.ticks() - wasAt < 10000 end
    return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT")
  end
end
-- The highest number of the pace: 3 sprints (6.9 m/s), 1 walks (1.7 m/s), 0.5 drags along (0.8 m/s). Measured in the game with question 522 on
-- 2026-12-27; what lies between with question 599. SET_PED_MOVE_RATE_OVERRIDE, used before, changed nothing at any pace.
local LEG = {native = "PED::SET_PED_MAX_MOVE_BLEND_RATIO", broken = 0.7, wound = 1.5, sprain = 2.0, dressed = 2.0}      -- dressed: the wound is closed, you can run again, a little slower
LEG.steps = {{0.7, 0.21}, {1.2, 0.28}, {1.5, 0.33}, {2.0, 0.83}, {2.5, 0.93}, {3.0, 1.0}}      -- the number, and how much of a sprint it leaves you
-- What the leg allows while it heals. Between 1.5 and 2.0 the game leaps from a jog to a sprint. With the number itself rising evenly a shot
-- leg sprinted again after a fifth of the healing. So the way you get in a second rises evenly, and over the gap you jog until the sprint is due.
function LEG.pace(least, left)                    -- left: how much of its effect is left, 1 to 0
  local function between(from, to, x)
    for i = 2, #LEG.steps do
      local a, b = LEG.steps[i - 1], LEG.steps[i]
      if x <= b[from] or i == #LEG.steps then return a[to] + (b[to] - a[to]) * (x - a[from]) / (b[from] - a[from]) end
    end
  end
  if left >= 1 then return least end
  local share = between(1, 2, least)
  share = share + (1 - share) * (1 - left)
  if share > 0.33 and share < 0.83 then return 1.5 end
  return between(2, 1, share)
end
local feltOn                                      -- the body the slow walk and the sway stand on
local function relax(ped)
  ped = ped or me()
  -- the other of the two is played, or the game made a new body: the one you left is let go, not the new one (it kept the limp and the sway)
  if feltOn and feltOn ~= ped and n("ENTITY::DOES_ENTITY_EXIST", feltOn) == true then ped = feltOn end
  feltOn = nil
  if ped and slowed then n(LEG.native, ped, 3.0) end
  if ped and dizzy then n("PED::_SET_PED_DRUNKNESS", ped, false, 0.0) end
  if dimmed then vh.dim(0, 300) end
  slowed, dizzy, dimmed = false, false, false
end
local woundsSig, woundsTold = nil, -99999          -- for the Body feedback part: event "wounds", when something changed and every 5 s
local function tellWounds()
  local open, leg, newest = 0, false, nil
  for _, w in ipairs(wounds) do
    if not w.bandaged then open = open + 1 end
    if w.part == "leg" and w.kind ~= "graze" and not w.splint then leg = true end
    if not newest or (w.at or 0) > (newest.at or 0) then newest = w end
  end
  local now = vh.ticks()
  local sore = hurts("arm")
  local arm = sore and felt(sore) > 0.4 and not eased(now) and (has("broken", true) and 2 or 1) or 0      -- for Body feedback: the aim sways
  local spin = has("dizzy") and not eased(now) and true or false                              -- for Needs: it owns the way you walk
  local bad, heavy = worst(), false
  for _, w in ipairs(wounds) do heavy = heavy or w.heavy == true and w.bleed > 0 end
  local sig = #wounds .. ":" .. tostring(heavy) .. ":" .. open .. ":" .. tostring(leg) .. ":" .. arm .. ":" .. tostring(spin) .. ":" .. tostring(newest and newest.at)
  if sig == woundsSig and now - woundsTold < 5000 then return end
  if C then
    local all = {[lastModel or whose.now() or "you"] = wounds}
    for who, list in pairs(kept) do all[who] = all[who] or list end
    C.save(all, sig ~= woundsSig)
  end
  woundsSig, woundsTold = sig, now
  vh.emit("wounds", {count = #wounds, open = open, bleed = bleeding(), leg = leg, arm = arm, dizzy = spin, sway = spin and 0.35 * felt(has("dizzy")) or 0, kind = newest and newest.kind or "", at = newest and newest.at or 0,
    name = bad and bad.name or nil, part = bad and bad.part or nil, zone = bad and bad.zone or nil, side = bad and bad.side or nil, cause = bad and bad.cause or nil,      -- the worst of them
    heavy = heavy, inner = has("inner") ~= nil, severe = bad ~= nil and has("severe") ~= nil, broken = has("broken", true) ~= nil,
    passer = bad ~= nil and bad.passer == true})      -- a passer-by has tried it already: nobody of them tries again
end
local shown                                        -- how many wounds the bar and the others were last told of
local function show(share)
  shown = #wounds
  tellWounds()
  if not vh.has("meter") then return end
  if #wounds == 0 or not cfg.bar then vh.meter("blood", nil) else vh.meter("blood", "Blood", share, "drink") end
end
local cold, COLD_PRICE = false, 60                 -- a cold from Needs (event "body"): the clinic treats it too
vh.on("body", function(_, v) cold = type(v) == "table" and (tonumber(v.cold) or 0) > 0 end)
local function healAll(why)
  if #wounds > 0 then vh.log("injuries: all wounds gone (" .. why .. ")") end
  wounds, owed, critical = {}, 0, false
  relax()
  show(1)
end

-- ---------------------------------------------------------------------------------------------------- a new wound
local function severeCount()
  local c = 0
  for _, w in ipairs(wounds) do if w.severe then c = c + 1 end end
  return c
end
local function add(w)
  if w.severe and severeCount() >= MAX_SEVERE or #wounds >= MAX_WOUNDS then
    -- no third heavy injury: the hit makes the worst open one worse instead
    local worst
    for _, o in ipairs(wounds) do if not worst or o.bleed > worst.bleed then worst = o end end
    if worst and w.bleed > 0 then worst.bleed = math.min(2, worst.bleed + w.bleed * 0.4) end
    return
  end
  w.at = vh.ticks()
  wounds[#wounds + 1] = w
  vh.log(string.format("injuries: new: %s (bleeding %.2f%s%s)", w.name, w.bleed, w.broken and ", broken" or "", w.inner and ", inner" or ""))
  tell(w.name .. (w.inner and ": only a clinic can stop this" or w.bleed >= 0.8 and ": you are bleeding, press on it or bandage it" or ""))
end
-- loss: share of all health the hit cost. x: what is known of it (harm.lua); without it the wound has only its part, and nothing is left to chance.
local wound
do                                                -- this file has all the local names Lua allows: these stay in here
local modeAt = -99999                            -- a mode with rules of its own runs (Outbreak), said every three seconds: what happens there leaves no wound
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -99999 end end)
local function same(w)                           -- the same thing twice: worse, not a second line
  for _, o in ipairs(wounds) do
    if o.name == w.name then
      o.bleed, o.bandaged, o.at = math.min(2, o.bleed + w.bleed * 0.5), nil, vh.ticks()
      if w.heavy then o.heavy, o.bleed = true, 2 end
      if w.broken and not o.broken then o.broken, o.splint = true, nil end
      return o
    end
  end
end
function wound(kind, part, loss, x)
  if not harm or vh.ticks() - modeAt < 10000 then return end
  local w, more = harm.strike(kind, part, loss, x)
  if w and not same(w) then add(w) end
  if x and harm.after then harm.after(more, w) end
  if aided then aided.hit() end
end
end

-- Who did it: somebody new among those who hurt you, else the nearest of them who fights you.
local function attacker(ped)
  local mine = n("ENTITY::GET_ENTITY_COORDS", ped, false)
  local best, bestScore
  for _, p in ipairs(vh.nearby_people(120, 48)) do
    if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", ped, p, true, false) then
      local at = n("ENTITY::GET_ENTITY_COORDS", p, false)
      local d = math.sqrt((at.x - mine.x) ^ 2 + (at.y - mine.y) ^ 2 + (at.z - mine.z) ^ 2)
      local key = tostring(p)
      local score = d + (hurtBy[key] and 200 or 0) + (n("PED::IS_PED_IN_COMBAT", p, ped) and 0 or 400)
      hurtBy[key] = true
      if not bestScore or score < bestScore then best, bestScore = {ped = p, d = d}, score end
    end
  end
  if best then best.weapon = vh.weapon(best.ped) end
  return best
end
local function judge(ped, now)                -- the losses of one hit are in: what was it?
  local h = hit
  hit = nil
  local loss = h.loss / h.max
  if not harm then return end
  local burns = n("FIRE::IS_ENTITY_ON_FIRE", ped) == true
  if loss < 0.015 then                        -- hunger, drowning, fire: they come in small steps. Those of a fire are put together
    local sum = burns and harm.scorch(loss, now)
    if sum and not cfg.measure then wound("burn", "chest", sum, {cause = "fire"}) end
    if not burns and aided and aided.on() and aided.factor() == 0 then      -- held by somebody's first aid: what trickles away otherwise is held as well
      local to = math.min(h.max, last + h.loss)
      n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false)
      last = to
    end
    return
  end
  local bone = vh.has("hit_bone") and vh.hit_bone(ped) or nil
  local zone, side = harm.of(bone)
  local part = zone and harm.ZONES[zone].part
  local by = attacker(ped)
  local kind, cause = "?", nil
  if by then
    cause = n("PED::IS_PED_HUMAN", by.ped) == false and "animal" or harm.cause(by.weapon)
    kind = harm.KIND[cause]
    if (kind == "stab" or kind == "blow") and by.d >= 5 then kind = "?" end
  end
  if kind == "?" or kind == "blow" then       -- nobody near enough: a fall or a crash
    if now - fellAt < 2000 then kind, cause = "fall", "fall" elseif now - crashAt < 1500 then kind, cause = "crash", "crash" end
  end
  if kind == "?" then                         -- nor that: something blew up beside you, or you burn
    if n("FIRE::IS_EXPLOSION_IN_SPHERE", -1, posOf(ped), 12.0) == true then kind, cause = "shot", "explosion"
    elseif burns then loss = harm.scorch(loss, now) or 0 kind, cause = loss > 0 and "burn" or "?", "fire" end
  end
  vh.log(string.format("injuries: hit: %.0f %% of %d health, bone 0x%08X (%s), %s%s", loss * 100, h.max, (bone or 0) & 0xFFFFFFFF, zone and (side and side .. " " or "") .. zone or "unknown", kind .. (cause and kind ~= "?" and " by " .. cause or ""),
                       by and string.format(", weapon 0x%08X at %.0f m", (by.weapon or 0) & 0xFFFFFFFF, by.d) or ", nobody seen"))
  if cfg.measure then return end
  -- In a mission the hit is only a wound, as it always was: no chance of more. The same when nobody can tell whether one runs.
  local open = vh.has("mission") and vh.mission() == false
  wound(kind, part or (loss >= 0.15 and "chest" or "arm"), loss, {zone = zone, side = side, cause = cause, armour = harm.vest or 0, level = open and cfg.level or nil,
    critical = open and cfg.level > 1 and cfg.critical == true, death = open and harm.deadly()})
end

-- ---------------------------------------------------------------------------------------------------- what helps
local function outer()                        -- the worst wound a bandage helps
  local best
  for _, w in ipairs(wounds) do
    if w.bleed > 0 and not w.inner and (not best or w.bleed > best.bleed) then best = w end
  end
  return best
end
-- The bandage is the game's own item Gauze in your bag, where the game takes it; what it refused is counted by the mod.
local gauze                                       -- how many are in the bag, as last seen
local function bandages() return stock.bandage + (gauze or 0) end
local function bagCount(ped, id)
  local inv = n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", ped)
  if not inv or inv == 0 then return nil end
  local c = n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, id, false)
  return c and c >= 0 and c or nil
end
local function giveBandage()
  local had = bagCount(me(), GAUZE)
  if not had or not vh.has("give_item") or not vh.give_item(GAUZE, 1) then
    stock.bandage = stock.bandage + 1
    return saveStock()
  end
  vh.after(2500, function()                       -- booked a moment later: look whether it came
    local now = bagCount(me(), GAUZE)
    vh.log("injuries: Gauze in the bag: " .. had .. " -> " .. tostring(now))
    if not now or now <= had then stock.bandage = stock.bandage + 1; saveStock() else gauze = now end
  end)
end
local quietUntil = 0                              -- our own taking of a Gauze is not "used from the bag"
local function takeBandage()
  if (gauze or 0) > 0 and vh.has("take_item") then
    quietUntil = vh.ticks() + 6000
    if vh.take_item(GAUZE, 1) then gauze = gauze - 1; return true end
  end
  if stock.bandage < 1 then return false end
  stock.bandage = stock.bandage - 1
  saveStock()
  return true
end
local function bandage(taken)
  local now = vh.ticks()
  if now < busyUntil then return end
  local w = outer()
  if not w then return vh.notify(has("inner") and "Injuries: a bandage does not stop inner bleeding, go to a clinic" or "Injuries: nothing to bandage") end
  if not taken and bandages() < 1 then return vh.notify("Injuries: no bandage left. Buy one at a clinic or find Gauze") end
  busyUntil = now + 4000
  vh.notify("Injuries: putting on a bandage ...")
  vh.after(4000, function()
    if w.bleed <= 0 or not taken and not takeBandage() then return end
    -- the first halves it, the second closes what is left
    w.bleed = w.bandaged and 0 or w.bleed / 2
    w.bandaged = true
    stillSince = nil                                  -- the five seconds until the blood clots begin now
    if w.bleed < 0.2 then w.bleed = 0 end
    vh.log(string.format("injuries: bandage on %s: bleeding %.2f, %d left", w.name, w.bleed, bandages()))
    tell(w.bleed == 0 and w.name .. ": the bleeding has stopped" or w.name .. ": the bleeding is halved, one more closes it")
  end)
end
local function splint()
  local w = has("broken", true)
  if not w then return vh.notify("Injuries: nothing is broken") end
  if stock.splint < 1 then return vh.notify("Injuries: no splint. Buy one on the mod's panel") end
  stock.splint = stock.splint - 1
  saveStock()
  w.splint, w.at = true, vh.ticks()
  vh.log("injuries: splint on " .. w.name)
  tell(w.name .. ": splinted, " .. (toGo(w) or "it heals in ten minutes"))
end
local function used(id, how)
  local now = vh.ticks()
  id = id & 0xFFFFFFFF
  if id == TRAUMA then id = FIRST_AID end
  if id == GAUZE and now < quietUntil then return end
  if id ~= PAINKILLERS and id ~= ADRENALINE and id ~= FIRST_AID and id ~= GAUZE then return end
  if seenItem == id and now - seenAt < 15000 then return end     -- seen both ways: counted once
  seenItem, seenAt = id, now
  vh.log(string.format("injuries: item 0x%08X used (%s)", id, how))
  if id == GAUZE then bandage(true)
  elseif id == PAINKILLERS then
    painUntil = now + 180000
    tell("painkillers: your leg carries you and nothing shakes for three minutes")
  elseif id == ADRENALINE then
    adrenalineUntil = now + 60000
    tell("adrenaline: you feel nothing for a minute. The bleeding goes on")
  else
    local inner = has("inner")
    for _, w in ipairs(wounds) do
      if w.inner then w.bleed = math.min(w.bleed, 0.2) else w.bleed, w.bandaged = 0, true end
    end
    tell("first aid kit: every outer wound is closed" .. (inner and ", the inner bleeding is slowed down: get to a clinic" or ""))
  end
end
local WATCH, watchAt = {PAINKILLERS, ADRENALINE, FIRST_AID, GAUZE, TRAUMA, leaves = {}}, 1
-- The part Inventory: it says before a count goes down that it does it ("item_leaves"), and "item_used" when one was really used. It shows the
-- splints and the bandages of our own among your things.
-- WATCH.leaves: hash -> until when its count means nothing. In a block of its own: this file is at the limit of 200 locals.
do
vh.on("item_leaves", function(_, v)
  local id = type(v) == "table" and math.tointeger(v.hash)
  if id then WATCH.leaves[id & 0xFFFFFFFF] = vh.ticks() + (v.n == 0 and 6000 or 130000) end
end)
vh.on("item_used", function(_, v)
  local id = type(v) == "table" and math.tointeger(v.hash)
  if id then seenItem = nil used(id, "in your inventory") end
end)
local function showStock()
  local open_, broken = not outer() and "Nothing to bandage" or nil, not has("broken", true) and "Nothing is broken" or nil
  local list = {}
  if stock.bandage > 0 then list[1] = {id = "bandage", name = "Clinic bandage", type = "Medicine", about = "Halves the bleeding of a wound, a second one closes it.", tab = "health", icon = "bandage", n = stock.bandage, stack = 10, main = "Put it on", why = open_} end
  if stock.splint > 0 then list[#list + 1] = {id = "splint", name = "Splint", type = "Medicine", about = "Holds a broken bone, so that it can heal.", tab = "health", icon = "medkit", picture = "good_splint", size = "medium", n = stock.splint, stack = 2, main = "Put it on", why = broken} end
  vh.emit("stock", {from = "injuries", list = list, uses = {
    {hash = GAUZE, word = "Put it on", icon = "bandage", why = open_}, {hash = PAINKILLERS, word = "Use it", icon = "pills"}, {hash = ADRENALINE, word = "Use it", icon = "pills"},
    {hash = FIRST_AID, word = "Use it", icon = "medkit"}, {hash = TRAUMA, word = "Use it", icon = "medkit"}}})
end
vh.on("stock_ask", showStock)
vh.on("stock_do", function(_, v)
  if type(v) ~= "table" or v.from ~= "injuries" then return end
  if v.id == "splint" then splint() elseif v.id == "bandage" then bandage() end
end)
end
local function lookAtBag(ped)
  if n("TASK::IS_PED_RUNNING_TASK_ITEM_INTERACTION", ped, true) then
    local id = n("TASK::GET_ITEM_INTERACTION_ITEM_ID", ped, true)
    if id and id ~= 0 then used(id, "in your hand") end
  end
  local inv = n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", ped)
  if not inv or inv == 0 then return end
  if countPed ~= ped then counts, countPed = {}, ped end
  local id = WATCH[watchAt]
  watchAt = watchAt % #WATCH + 1
  local c = n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, id, false)
  if c and c >= 0 then
    if counts[id] and c == counts[id] - 1 and vh.ticks() > (WATCH.leaves[id] or 0) then used(id, "one less in your bag") end
    counts[id] = c
    if id == GAUZE then gauze = c end
  end
end
local function calm(ped) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) == 0 and not n("PED::IS_PED_IN_MELEE_COMBAT", ped) end

-- ---------------------------------------------------------------------------------------------------- clinics
local CLINICS = {}                               -- {id, name, x, y}: the middle of the building; the marker goes to the road in front of it
for line in ((vh.has("read_file") and vh.read_file("clinics.txt")) or ""):gmatch("[^\r\n]+") do
  local id, name, x, y = line:match("^(%l+)|([^|]+)|(%-?[%d%.]+)|(%-?[%d%.]+)")
  x, y = tonumber(x), tonumber(y)
  if x and y then CLINICS[#CLINICS + 1] = {id = id, name = name, x = x, y = y} end
end
if #CLINICS == 0 then vh.log("injuries: clinics.txt is missing or empty: no clinic, wounds are treated with what is in your bag") end
local ENTER, LEAVE, ASIDE = 1.8, 6, 14            -- metres; ASIDE: how far from the marker you wake up
local spots = vh.store.get("spots_2", {})        -- clinic -> {x, y, z, h}: where its marker stands, h: the way the road runs; only where you moved it or no door is known
if type(spots) ~= "table" then spots = {} end
-- The doors, reckoned from the map (doors.txt, the same file as that of the part Hospital). Two metres before the door you wake up, and the
-- marker stands five metres further out: at the door itself is the question of the part Hospital.
for line in ((vh.has("read_file") and vh.read_file("doors.txt")) or ""):gmatch("[^\r\n]+") do
  local id, x, y, z, mx, my, mz = line:match("^(%l+)|%-?[%d%.]+|%-?[%d%.]+|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)")
  for _, c in ipairs(CLINICS) do
    if c.id == id then c.door = {x = tonumber(mx), y = tonumber(my), z = tonumber(mz), wake = {x = tonumber(x), y = tonumber(y), z = tonumber(z)}} end
  end
end
function CLINICS.spot(c) return spots[c.id] or c.door end
local marks, inside, armed, nearest, nearestD, nextNear = {}, nil, true, nil, nil, 0
local FAR = {say = function(d)                   -- a distance as the menu says it: yards and miles, or metres
  if vh.has("units") and vh.units() == "imperial" then return d < 1609 and string.format("%d yd", d * 1.0936 // 1) or string.format("%.1f mi", d / 1609) end
  return d < 1000 and string.format("%d m", d // 1) or string.format("%.1f km", d / 1000)
end}
local markTries = 0
local theirs                                     -- {id, state, at}: the Hospital part looks after you, whoever has asked it
local function cared()                           -- its last word is "over"; without that it counts for ten minutes, and never when the part is off
  if theirs and (vh.ticks() - theirs.at > 600000 or not (vh.better and vh.better.running("hospital"))) then theirs = nil end
  return theirs ~= nil
end
local died, moving = nil, false                  -- died: {x, y, z, wounds, mission, session, custody}
local jailedAt = -99999                          -- when Prison last said that you serve a sentence (every three seconds)
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function inMission() return vh.has("mission") and vh.mission() == true end
local function placeMark(c)
  if marks[c.id] then vh.marker_remove(marks[c.id]) end
  marks[c.id] = nil
  if not cfg.marks then return end
  local s = CLINICS.spot(c)
  local m = vh.marker_add(s and {x = s.x, y = s.y, z = s.z} or {x = c.x, y = c.y, z = 5}, "objective")
  if m then
    vh.marker_colour(m, "red")
    vh.marker_name(m, c.name)
    marks[c.id] = m
  end
end
local function placeMarks() for _, c in ipairs(CLINICS) do placeMark(c) end end
vh.on("places_ask", function()                   -- Map markers lists them and leads there
  local list = {}
  for _, c in ipairs(CLINICS) do local s = CLINICS.spot(c) or c list[#list + 1] = {name = c.name, x = s.x, y = s.y} end
  vh.emit("places", {from = "Clinics", list = list})
end)
local function missingMark()                      -- one that the game refused (too early after a load): one try every half second
  if not cfg.marks then return end
  for _, c in ipairs(CLINICS) do if not marks[c.id] then return placeMark(c) end end
end
-- Between the road and the building: 6 m from the middle of the road, or half way when the building is closer.
local function findSpot(c, z)
  if CLINICS.spot(c) then return CLINICS.spot(c) end
  local road, h = vh.road_near({x = c.x, y = c.y, z = z}, 120)
  if not road then return end
  local d = flat(road, c)
  if d > 120 or d < 1 then return end
  local s, off
  if S and S.beside then s, off = S.beside(road, c, h, 6); s.h = h      -- at the edge of the road: a fixed distance stood on the lanes of a wide one
  else off = math.min(6, d / 2); s = {x = road.x + (c.x - road.x) / d * off, y = road.y + (c.y - road.y) / d * off, z = road.z, h = h} end
  spots[c.id] = s
  vh.store.set("spots_2", spots)
  vh.log(string.format("injuries: %s: marker at %.1f, %.1f, %.1f, %.0f m from the building", c.name, s.x, s.y, s.z, d - off))
  placeMark(c)
  return s
end
local function closest(p)                         -- -> clinic, metres; nothing when there is no list of clinics
  local best, bestD
  for _, c in ipairs(CLINICS) do
    local d = flat(p, CLINICS.spot(c) or c)
    if not bestD or d < bestD then best, bestD = c, d end
  end
  return best, bestD
end

-- Money. The Economy mod keeps bills you can't pay as debts and collects them. Without it bills.lua takes the sum from your wallet, else from
-- your account; only when neither holds it you pay what is in the wallet and the rest is written off. A payment the game refuses waits.
local econAt, econOwe = -99999, 0
vh.on("economy", function(_, v) econAt, econOwe = vh.ticks(), type(v) == "table" and tonumber(v.owe) or 0 end)
local function economy() return vh.ticks() - econAt < 10000 end
local invoices = vh.store.get("invoices", {})    -- the last five: {from, what, price}
if type(invoices) ~= "table" then invoices = {} end
-- nil: main.lua alone, or a host that reads no files: then the wallet pays what it has, as it always was
local bills = vh.has("read_file") and vh.read_file("bills.lua") and vh.read_file("purse.lua") and vh.read_file("whose.lua")
  and load(vh.read_file("bills.lua"), "=bills")()(vh, "injuries", {economy = economy, kind = "medical", minute = function() return S and S.minute() or nil end,
    account = function() return cfg ~= nil and cfg.account == true end, whose = whose}) or nil
do                                                -- the first aid of others, and its odds
  local odds = harm and vh.read_file("firstaid.lua")
  if odds then
    harm.F = load(odds, "=firstaid")()(vh)
    aided = load(vh.read_file("tended.lua"), "=tended")()(vh, {F = harm.F, wounds = function() return wounds end, worst = worst, tell = tell,
      lost = function() local ped = me() return ped and 1 - n("ENTITY::GET_ENTITY_HEALTH", ped) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)) or 0 end,
      log = function(text) vh.log("injuries: " .. text) end})
  end
end
local function charge(from, what, price)
  table.insert(invoices, 1, {from = from, what = what, price = price})
  invoices[6] = nil
  vh.store.set("invoices", invoices)
  vh.log("injuries: " .. from .. ": " .. what .. ", $" .. price)
  if not bills then
    if economy() then
      vh.emit("bill", {from = from, what = what, amount = price, kind = "medical", t = S and S.minute() or nil})
      return vh.notify(from .. ": " .. what .. ", $" .. price .. " on a bill")
    end
    local part = math.floor(math.min(price, vh.cash() or 0))
    local ok = part > 0 and vh.cash_take(part)
    return vh.notify(from .. ": " .. what .. (not ok and ", not charged: no money taken" or part < price and ", $" .. part .. ", the rest is written off" or ", $" .. price))
  end
  local how, part, why = bills.charge(from, what, price)
  if how == "economy" then return vh.notify(from .. ": " .. what .. ", $" .. price .. " on a bill") end
  if how == "waits" then return vh.notify(from .. ": " .. what .. ", $" .. price .. ". The bill waits: " .. tostring(why)) end
  vh.notify(from .. ": " .. what .. ((how == "none" or how == "nothing") and ", not charged: no money taken" or how == "part" and ", $" .. part .. ", the rest is written off" or how == "account" and ", $" .. price .. " from your account" or ", $" .. price))
end
local follow                                     -- the appointment: {id, name, day, hour}, of the one who was treated
local function readFollow()
  follow = whose and whose.get("follow") or vh.store.get("follow", nil)
  if type(follow) ~= "table" or not tonumber(follow.day) then follow = nil end
  if follow and S and follow.day - S.day() > 1 then follow = nil end      -- an older save: that surgery did not happen
  local known = false
  for _, c in ipairs(CLINICS) do known = known or follow and c.id == follow.id end
  if #CLINICS > 0 and not known then follow = nil end                     -- that house is no clinic any more
end
readFollow()
local function keepFollow() if whose then whose.set("follow", follow) else vh.store.set("follow", follow) end end
C = S and load(vh.read_file("clinic.lua"), "=clinic")()(vh, {S = S, n = n, me = me, cfg = function() return cfg end, mission = function() return vh.has("mission") and vh.mission() == true end, clean = harm and harm.clean}) or nil
local function tellFollow()
  if not follow or not S then return end
  local at
  for _, c in ipairs(CLINICS) do if c.id == follow.id then at = CLINICS.spot(c) or {x = c.x, y = c.y, z = 5} end end
  S.date("follow", "Follow-up: " .. follow.name, follow.day, follow.hour, at)
end
local function bookFollow(c)
  if c and c.practice then c = nearest end        -- a doctor's practice sends you on to the nearest clinic for it
  if not S or not c or not cfg.follow then return end
  follow = {id = c.id, name = c.name, day = S.day() + 1, hour = 10}
  keepFollow()
  tellFollow()
  vh.log("injuries: follow-up booked at " .. c.name)
  vh.notify("Injuries: a free follow-up at " .. c.name .. " tomorrow from 08:00, in " .. math.max(1, math.floor((follow.day * 1440 + 480 - S.minute()) * REAL)) .. " min of play")
end
local function dropFollow()
  follow = nil
  keepFollow()
  if S then S.undate("follow") end
end
local function followNow(c) return follow ~= nil and S ~= nil and follow.id == c.id and S.minute() >= follow.day * 1440 + 480 end
if S then
  vh.on("date_ask", tellFollow)
  whose.turn(function() S.undate("follow") readFollow() tellFollow() end)
end
local function pay(price, what) charge(inside and inside.name or "Clinic", what, price) end

local CARE = {                                    -- id, name, price, which wounds, what happens
  {"dress", "Dress the wounds", 60, function(w) return w.bleed > 0 and not w.inner or w.burn == true and not w.bandaged end, function(w) w.bleed, w.bandaged = 0, true end, 20},
  {"surgery", "Surgery: bullets, stabs, lung, inner bleeding", 450, function(w) return w.kind ~= "graze" and (w.kind == "shot" or w.kind == "stab") end, true, 120},
  {"bone", "Set a broken bone", 250, function(w) return w.broken or w.sprain end, true, 60},
  {"head", "Treat a concussion", 120, function(w) return w.dizzy end, true, 30},
}
local function open() if inside then return true end vh.notify("Injuries: only at a clinic: the red markers on the map"); return false end
local function care(c, free)
  local did = 0
  for i = #wounds, 1, -1 do
    if c[4](wounds[i]) then
      did = did + 1
      if c[5] == true then table.remove(wounds, i) else c[5](wounds[i]) end
    end
  end
  if did > 0 and not free then if C then C.time(c[6], c[2]) end pay(c[3], c[2]); if c[1] == "surgery" or c[1] == "bone" then bookFollow(inside) end end
  return did
end
local function health(ped)
  local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
  return n("ENTITY::GET_ENTITY_HEALTH", ped), max
end
local function estimate()                         -- all that is needed now; surgery and bones close the wound as well
  local ped = me()
  if not ped then return 0 end
  local sum, seen = 0, {}
  for _, w in ipairs(wounds) do
    local by
    for i = 2, #CARE do if CARE[i][4](w) then by = CARE[i]; break end end
    if not by and CARE[1][4](w) then by = CARE[1] end
    if by and not seen[by] then seen[by] = true; sum = sum + by[3] end
  end
  local h, max = health(ped)
  if h < max * 0.98 then sum = sum + 100 end
  if cold then sum = sum + COLD_PRICE end
  return C and math.floor(sum * C.factor() + 0.5) or sum
end
local function minutes()                          -- how long all of it takes
  local most = 15
  for _, w in ipairs(wounds) do for _, c in ipairs(CARE) do if c[4](w) then most = math.max(most, c[6]) end end end
  return most
end
local function fullCare()
  if not open() then return end
  local ped, sum = me(), estimate()
  if not ped then return end
  if sum == 0 then return vh.notify("Clinic: there is nothing to treat") end
  local _, max = health(ped)
  local heavy, where = severeCount() > 0, inside
  if C then C.time(minutes(), severeCount() > 0 and "You are operated on" or "The doctor looks after you") end
  healAll("full treatment")
  n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
  last = max
  if cold then cold = false; vh.emit("medicine", {cold = 999}) end
  pay(sum, "full treatment")
  if heavy then bookFollow(where) end
end
local planMissed = 0                             -- the tablets of the hospital: how many of them you left out
vh.on("medicine_plan", function(_, v) if type(v) == "table" then planMissed = tonumber(v.missed) or 0 end end)
local function followUp()                        -- free: full health, and what still heals is half done
  local ped, c = me(), inside
  if not c or not ped or not followNow(c) then return end
  dropFollow()
  local missed = planMissed > 0
  local _, max = health(ped)
  n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
  last = max
  for _, w in ipairs(wounds) do
    local need = courseOf(w)
    if need and phase(w) ~= "fresh" then w.done = math.max(w.done or 0, 0) + need / (missed and 4 or 2) end
  end
  planMissed = 0
  vh.log("injuries: follow-up done at " .. c.name)
  vh.notify(missed and "Clinic: you left out some of your tablets, and it shows. It heals more slowly. Nothing to pay" or "Clinic: the follow-up looks good. Full health, nothing to pay")
end
local function recover()
  if not open() then return end
  local ped = me()
  local h, max = health(ped)
  if h >= max then return vh.notify("Clinic: you are at full health") end
  n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
  last = max
  pay(100, "drip and rest")
end
local function buy(what, name, price, most)
  if not open() then return end
  if (what == "bandage" and bandages() or stock[what]) >= most then return vh.notify("Clinic: you can carry " .. most) end
  local ok, why = vh.cash_take(price)              -- things to take away are not sold on credit
  if not ok then return vh.notify("Clinic: not paid - " .. tostring(why)) end
  vh.emit("expense", {from = "injuries", what = name, sum = price, t = S and S.minute() or nil})
  if what == "bandage" then giveBandage() else      -- the game's Gauze is in its own save
    stock[what] = stock[what] + 1
    saveStock()
    if receipts then receipts.bought("stock", price, name, {what = what}) end
  end
  vh.notify(string.format("Clinic: %s for $%d", name, price))
end
local function injection()
  if not open() then return end
  painUntil = vh.ticks() + 300000
  pay(20, "pain injection, five minutes without pain")
end
-- The clinic's question on the screen: a window (window.lua), or the panel where a mod cannot read its files. desk.asked: the one that is open
local desk = S and load(vh.read_file("window.lua"), "=window")()(vh) or {decide = function(t) return vh.decide(t) end, close = function(id) return vh.note_close(id) end}
function desk.unhint() if desk.hint then vh.note_close(desk.hint) desk.hint = nil end end
local function leave()
  inside = nil
  desk.unhint()
  if C then C.fresh() end
  if desk.asked then desk.close(desk.asked); desk.asked = nil end       -- nobody treats you from down the road
end
function desk.chart()                            -- on the window beside the question: your health, each wound and what it needs
  local ped, out = me(), {}
  if ped then
    local h, max = health(ped)
    local left = math.max(0, math.min(1, h / math.max(1, max)))
    out[1] = {kind = "bar", text = "Your health", value = left, tone = left <= .4 and "bad" or left <= .7 and "warn" or nil}
  end
  for _, w in ipairs(wounds) do
    local by
    for i = 2, #CARE do if CARE[i][4](w) then by = CARE[i]; break end end
    if not by and CARE[1][4](w) then by = CARE[1] end
    out[#out + 1] = {text = w.name, sub = by and by[2] or "Heals by itself", tone = by and "warn" or nil}
  end
  return out
end
local function reception(c)
  local cost, names, list = estimate(), {}, {}
  for _, w in ipairs(wounds) do names[#names + 1] = w.name end
  if cost > 0 then list[1] = {id = "all", text = "Full treatment", right = "$" .. cost} end
  if cost > 0 and C and not C.told and #wounds > 0 then list[#list + 1] = {id = "talk", text = "Tell the doctor how it happened", right = "free"} end
  if followNow(c) then list[#list + 1] = {id = "follow", text = "Your follow-up", right = "free"} end
  list[#list + 1] = {id = "rest", text = "Drip and rest: full health", right = "$100"}
  list[#list + 1] = {id = "pain", text = "Pain injection", right = "$20"}
  list[#list + 1] = {id = "page", text = "Everything the clinic offers"}
  local shown = desk.decide{window = {look = "counter", icon = "heart", sub = "Clinic", facts = desk.chart, says = #names > 0 and ((C and C.verdict() or ""):gsub("^%. ", "")) or nil}, title = c.name, text = #names > 0 and table.concat(names, ", ") .. (C and C.verdict() or "") or "No open wounds.", options = list, confirm = "Treat me", cancel = "Leave",
    on_answer = function(id)
      desk.asked = nil
      if not inside then return end
      if id == "talk" then
        local newest
        for _, w in ipairs(wounds) do if not newest or (w.at or 0) > (newest.at or 0) then newest = w end end
        return C.talk("Doctor", newest and newest.kind, function() vh.after(300, function() if inside == c and not desk.asked then reception(c) end end) end)
      end
      if id == "all" then fullCare() elseif id == "follow" then followUp() elseif id == "rest" then recover() elseif id == "pain" then injection() elseif id == "page" then vh.open_page("Clinic") end
    end}
  desk.asked = shown
  if not shown and not vh.open_page("Clinic") then vh.notify(c.name .. ": open the Clinic page of Injuries") end
end
local function enter(c)
  inside, armed = c, false
  vh.log("injuries: entered " .. c.name)
  if C then C.told = nil end
  reception(c)
end
local function sign(c, s, p)                      -- a red cross over the marker, seen from 60 m
  local d = flat(p, s)
  if d > 60 or not vh.has("world_to_screen") then return end
  local x, y = vh.world_to_screen(s.x, s.y, s.z + 1.7)
  if not x then return end
  local size = math.max(0.018, math.min(0.055, 0.5 / math.max(6, d)))
  local wide = size * 9 / 16
  vh.draw_rect(x - wide * 0.72, y - size * 0.72, wide * 1.44, size * 1.44, 0xF4F4F4E6)
  vh.draw_rect(x - wide * 0.16, y - size / 2, wide * 0.32, size, 0xD8262CFF)
  vh.draw_rect(x - wide / 2, y - size * 0.16, wide, size * 0.32, 0xD8262CFF)
  if d < 30 then vh.draw_text(c.name, x, y + size * 0.8, 0.018, 0xFFFFFFFF, 1) end
end
-- Hospital: its ambulance, its medics, its bill. It runs beside this mod or it does not; without it nothing here changes.
local ride, rides, askRideAt, deafUntil = nil, 0, -999999, 0       -- ride: {id, heard, with}
if S and aided and vh.read_file("passer.lua") then      -- now and then somebody who walks by
  aided.passer = load(vh.read_file("passer.lua"), "=passer")()(vh, {S = S, n = n, F = harm.F, aided = aided, worst = worst, tell = tell, log = function(text) vh.log("injuries: " .. text) end,
    on = function() return cfg and cfg.passer == true end,
    busy = function() return lies() and "you lie on the ground" or away("mode") and "a mode of its own runs" or (inside or ride and ride.with or cared()) and "somebody looks after you" or aided.on() and aided.by() ~= "passer" and "somebody better looks after you" or nil end})
end
local CARING = {loading = true, lifting = true, dark = true, driving = true, arrived = true, waking = true}
local function hospitalHere() return S ~= nil and vh.better ~= nil and vh.better.running("hospital") == true end
local function noRide(why)
  ride, deafUntil = nil, vh.ticks() + 120000
  vh.log("injuries: no ambulance of the hospital: " .. why)
  vh.notify("Injuries: no ambulance is free" .. (nearest and ". The nearest clinic is " .. nearest.name or ""))
end
local function callHospital()
  local ped = me()
  if ride or not ped or not S then return end
  if not hospitalHere() then return vh.notify("Injuries: the Hospital part is off. Go to a red marker on the map and talk to the nurse") end
  local h, max = health(ped)
  rides = rides + 1
  local mine = {id = "injuries-" .. rides, at = vh.ticks()}
  ride = mine
  vh.emit("hospital_ask", {id = mine.id, who = "player", ped = tostring(ped), hurt = math.floor((1 - h / math.max(1, max)) * 100 + 0.5), at = posOf(ped)})
  vh.after(1500, function() if ride == mine and not mine.heard then noRide("nobody answered") end end)
end
local function dressAll()                        -- the cheap treatment: nothing is gone, but each wound is on its way
  local now, needs = vh.ticks(), 0
  for _, w in ipairs(wounds) do
    w.bleed, w.bandaged = 0, true
    if w.broken and not w.splint then w.splint, w.at = true, now end
    if CARE[2][4](w) or w.broken or w.lung or w.inner then needs = needs + 1 end
  end
  owed, critical = 0, false
  vh.log(string.format("injuries: dressed at a hospital: %d wounds, %d still need the full treatment", #wounds, needs))
  if needs > 0 then tell("dressed and splinted. What a bullet, a blade or a break did still needs the full treatment")
  elseif #wounds > 0 then tell("dressed. The rest heals by itself") end
end
vh.on("hospital_state", function(_, v)
  if type(v) ~= "table" then return end
  if v.who == "player" and CARING[v.state] then theirs = {id = v.id, state = v.state, at = vh.ticks()}
  elseif theirs and v.id == theirs.id and (v.state == "over" or v.state == "none") then theirs = nil end
  local dressed = v.care == "dress"
  if v.state == "treated" and v.who == "player" and v.billed and not (ride and v.id == ride.id) then
    if dressed then return dressAll() end
    return healAll("treated at " .. tostring(v.place or "a hospital"))      -- not asked by us: the hospital heals, and sends its bill itself
  end
  if not ride or v.id ~= ride.id then return end
  ride.heard, ride.at = true, vh.ticks()
  if v.state == "none" then return noRide("none free") end
  if v.state == "loading" or v.state == "arrived" then ride.with = true end      -- somebody looks after you: nothing bleeds
  if v.state == "treated" then
    local ped = me()
    if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
    local place, cost = type(v.place) == "string" and v.place:sub(1, 40) or "Hospital", math.floor(tonumber(v.cost) or 0)
    local heavy, _, max = severeCount() > 0, health(ped)
    if dressed then dressAll()                    -- the hospital has set your health already
    else
      healAll("treated at " .. place)
      n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
      last = max
      if cold then cold = false; vh.emit("medicine", {cold = 999}) end
    end
    if cost > 0 and v.billed ~= true then charge(place, "ambulance and treatment", math.min(cost, 20000)) end
    if heavy and not dressed then bookFollow(closest(posOf(ped))) end
    ride.with = nil
  elseif v.state == "over" then ride = nil end
end)
local RIDE_SILENT = 900000                        -- ms without a word of the Hospital part: its ride is over for us
local function rideLost(now)                      -- the Hospital part was switched off or broke in the middle: nobody says "over" then
  if not ride or hospitalHere() and now - (ride.at or now) < RIDE_SILENT then return end
  vh.log("injuries: the ride of the hospital is over for us: " .. (hospitalHere() and "no word for a quarter of an hour" or "the Hospital part is off"))
  ride = nil
end
local function offerRide(now)                     -- badly hurt: shall one come? At most every three minutes
  if ride or not cfg.ambulance or not hospitalHere() or now - askRideAt < 180000 or now < deafUntil or inside or cared() or not S.free() then return end
  askRideAt = now
  vh.call{name = "Injuries", urgent = true, text = "You are badly hurt. Shall an ambulance take you to a hospital?", yes = "Call it", no = "I manage", seconds = 20,
    on_answer = function(id) if id == "yes" then callHospital() end end}
end

local function clinics(ped, now)                  -- every frame
  if now >= nextNear then
    nextNear = now + 500
    local p = posOf(ped)
    nearest, nearestD = closest(p)
    if markTries < 40 then markTries = markTries + 1; missingMark() end
    if nearest and nearestD < 250 and not CLINICS.spot(nearest) then findSpot(nearest, p.z) end
  end
  if inside and inside.practice then              -- in a doctor's practice of Shops and counters: until you walk away from the counter
    if flat(posOf(ped), inside) > 5 or moving or ride or cared() then leave() end
    return
  end
  local s = nearest and CLINICS.spot(nearest)
  if not s or nearestD > 80 or moving or ride or cared() then leave(); return end
  local p = posOf(ped)
  -- There you talk to the doctor in the hall: nothing opens by itself in front of the house (2026-12-30). Only your follow-up is still here.
  if hospitalHere() and not (nearest and followNow(nearest)) then return leave() end
  if cfg.marks then sign(nearest, s, p) end
  local d = flat(p, s)
  -- Only when you ask for it, on the key of the hint. Walking past opened it by itself (2026-12-30).
  if d > LEAVE then leave(); armed = true end
  local near = armed and d < ENTER and math.abs(p.z - s.z) < 3 and n("PED::IS_PED_ON_FOOT", ped)
  if near and not desk.hint then
    desk.hint = vh.prompt{text = "Talk to the nurse", on_use = function()
      desk.unhint()                                -- a prompt stays until it is closed
      local you = me()
      if not you or not nearest or inside then return end
      if calm(you) then enter(nearest) else armed = false; vh.notify("Clinic: not while somebody is after you") end
    end}
  elseif not near then desk.unhint() end
end

-- After dying: the bill, and you wake up in front of the nearest clinic, a few steps from its marker. Without a list of clinics you stay
-- where the game puts you; the bill comes all the same.
local BILL = {0, 250, 500, 1500}
local function wakeUp(at, there)                 -- there(ok, clinic): called while it is still dark
  if moving then return end
  local c = closest(at)
  if not c then return there and there(false) end
  moving = true
  vh.after(0, function()
    for _ = 1, 60 do                              -- the game's own way back first
      if not away() then break end
      vh.wait(500)
    end
    local ped = me()
    if not ped or inMission() then moving = false; return there and there(false) end
    local back = posOf(ped)
    vh.dim(1, 300, c.name)
    vh.wait(400)
    local function put(p)
      n("STREAMING::REQUEST_COLLISION_AT_COORD", p)
      n("ENTITY::SET_ENTITY_COORDS", ped, p, false, false, false, false, -1.0)
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      for _ = 1, 40 do
        vh.wait(200)
        if n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then break end
      end
    end
    local s = findSpot(c, back.z)
    if not s then
      put({x = c.x, y = c.y, z = 80})             -- far from its streets: go there first, then look for the road
      for _ = 1, 24 do                            -- the game does not know them at once there either (2026-12-25)
        s = findSpot(c, 5)
        if s then break end
        vh.wait(500)
      end
    end
    if s and s.wake then
      put({x = s.wake.x, y = s.wake.y, z = s.wake.z + 0.2})
      vh.log("injuries: woke up at the door of " .. c.name)
    elseif s then
      local a = math.rad(s.h or 0)
      put({x = s.x - math.sin(a) * ASIDE, y = s.y + math.cos(a) * ASIDE, z = s.z + 1.5})      -- the ground beside a road may be higher than the road
      vh.log("injuries: woke up at " .. c.name)
    else
      put(back)
      vh.log("injuries: no road found at " .. c.name .. ", you stay where the game put you")
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    if there then there(s ~= nil and me() == ped and not n("ENTITY::IS_ENTITY_DEAD", ped), c) end
    last, hit, armed = nil, nil, false            -- armed again once you are away from the marker
    vh.wait(500)
    vh.dim(0, 1200)
    moving = false
  end)
end
-- A save loaded while you lay dead: that death did not happen in it. vh.session() only changes with a start of the game, so the load itself
-- is heard ("save_loaded"), whichever of the two events comes first.
local loadedAt = -99999
local function loaded(d) if d.sure then return loadedAt >= d.sure end return vh.ticks() - loadedAt < 15000 end      -- d.sure: the menu said that this new body comes from a death: only a load after it counts
vh.on("save_loaded", function() loadedAt, died = vh.ticks(), nil end)
local function afterDeath()
  local d = died
  died = nil
  if d and d.custody then return vh.log("injuries: died in custody: the prison's infirmary takes care of it, no bill") end
  local ped = me()
  if not d or not ped or d.session ~= (vh.has("session") and vh.session() or nil) then return end   -- a save was loaded instead
  local price = BILL[cfg.bill] or 0
  if price > 0 then
    price = price + 100 * d.wounds
    vh.emit("hospital_bill", {amount = price})    -- Hardcore leaves its own bill out then
    local c = closest(d)
    local from = c and c.name or "Clinic"
    vh.after(4000, function() if not loaded(d) then charge(from, "emergency room", price) end end)
  end
  if not cfg.wake or d.mission then return end
  vh.after(700, function()                        -- the Hospital part says at once when it brings you there: nobody is moved twice
    if cared() and theirs.state == "waking" then return vh.log("injuries: after dying: the Hospital part brings you, no way to our clinic") end
    if d.session == (vh.has("session") and vh.session() or nil) and not loaded(d) then wakeUp(d) end
  end)
end

-- ---------------------------------------------------------------------------------------------------- help for others
-- Somebody who lies there unconscious, not a person of the story and nobody another mod looks after: one of your bandages.
local helping, lying, eventAt = nil, {list = {}, done = {}}, -99999         -- helping: {ped, at}; lying.list: who lies there -> {ped, since, prompt, tries}; done: who had your help
if S then
  local function lies(p)
    if not S.alive(p) or not n("PED::IS_PED_HUMAN", p) or not n("PED::IS_PED_RAGDOLL", p) or n("PED::IS_PED_IN_COMBAT", p, me()) then return false end
    return n("PED::WAS_PED_KNOCKED_OUT", p) == true or health(p) <= select(2, health(p)) * 0.6
  end
  local function drop(key) if lying.list[key].prompt then vh.note_close(lying.list[key].prompt) end lying.list[key] = nil end
  -- What comes of it is decided by firstaid.lua, with the same odds officers have for you, less for somebody without training. Two tries.
  -- held: they come round, as always; slowed: a little better, they stay down; failed: nothing changes. Nobody is worse off for your help.
  local function odds(l)
    if not harm or not harm.F then return "held" end
    local zone = harm.of(vh.has("hit_bone") and vh.hit_bone(l.ped) or nil)
    local h, max = health(l.ped)
    local state, chance = harm.F.try{zone = zone, part = zone and harm.ZONES[zone].part, cause = l.cause, lost = 1 - h / math.max(1, max), after = (vh.ticks() - l.since) / 1000, who = "lay", bandage = l.with, again = l.tries > 1}
    vh.log(string.format("injuries: your first aid, try %d, %s: %d %% to hold it: %s", l.tries, zone or "nobody knows where", math.floor(chance * 100 + 0.5), state))
    return state, chance
  end
  -- Who lies there because of you, by hand, weapon or car: helping them is putting it right, not a rescue (until 2026-12-31 knocking somebody
  -- down and dressing them brought the same three points and a friend as helping a stranger, as often as you liked).
  local function byYou(p)
    local car = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    return n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me(), true, false) == true or car ~= nil and car ~= 0 and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, car, true, false) == true
  end
  local function help(l)
    local ped = me()
    if helping or not ped or not S.alive(l.ped) or S.far(posOf(l.ped), posOf(ped)) > 4 then return end
    local mine = {ped = l.ped, at = vh.ticks()}
    if l.prompt then vh.note_close(l.prompt) end
    helping, l.with, l.prompt = mine, bandages() > 0, nil
    S.pose(ped, "inspect")
    vh.notify(l.with and "Injuries: you bandage them ..." or "Injuries: no bandage left: you press on the wound with your hands ...")
    vh.after(4000, function()
      if helping ~= mine then return end
      helping = nil
      if me() == ped then S.still(ped) end
      if not S.alive(l.ped) or S.far(posOf(l.ped), posOf(ped)) > 5 or l.with and not takeBandage() then return end
      l.tries = (l.tries or 0) + 1
      local state, chance = odds(l)
      local h, max = health(l.ped)
      vh.emit("first_aid_state", {who = tostring(l.ped), from = "injuries", state = state, again = state ~= "held" and l.tries < 2, chance = chance})
      if state ~= "held" then
        if state == "slowed" and h < max * 0.5 then n("ENTITY::SET_ENTITY_HEALTH", l.ped, math.floor(max * 0.5), nil, false, false) end
        if l.tries >= 2 then lying.done[tostring(l.ped)] = {at = vh.ticks(), health = health(l.ped)} end
        return vh.notify(state == "slowed" and "Injuries: it bleeds less. They need an ambulance" or l.tries < 2 and "Injuries: it does not hold. Try once more" or "Injuries: you cannot stop it. They need an ambulance")
      end
      n("ENTITY::SET_ENTITY_HEALTH", l.ped, math.max(h, math.floor(max * 0.8)), nil, false, false)
      lying.done[tostring(l.ped)] = {at = vh.ticks(), health = health(l.ped)}
      local yours = not l.asked and byYou(l.ped)
      if not yours then vh.say(l.ped, "thanks") end
      S.deed(yours and "made good" or "rescue", {points = yours and 1 or 3, seen = "witness", who = tostring(l.ped)})
      vh.emit("aid", {from = "injuries", who = tostring(l.ped)})
      vh.log(string.format("injuries: helped somebody, their health now %d of %d", health(l.ped), max))
      if l.asked then return vh.notify("Injuries: the bleeding stands. They hold on until the ambulance is there") end
      if yours then return vh.notify("Injuries: they come round, and they know who did it. " .. bandages() .. " bandages left") end
      vh.emit("known_add", {from = "injuries", who = tostring(l.ped), name = "Somebody you bandaged", model = S.keep(l.ped), note = "you bandaged them in the street"})
      vh.notify("Injuries: they come round. " .. bandages() .. " bandages left")
    end)
  end
  -- Somebody another part holds and lets you treat: the suspect you shot on duty ("first_aid_ask" {who, cause}), for a minute, lying or standing.
  local asked = {}
  vh.on("first_aid_ask", function(_, v)
    if type(v) == "table" and type(v.who) == "string" then asked[v.who] = {till = vh.ticks() + 60000, cause = harm and harm.CAUSES[v.cause] and v.cause or nil} end
  end)
  vh.on("event_running", function() eventAt = vh.ticks() end)      -- Street life looks after its own people
  vh.on("aid_taken", function(_, v) if type(v) == "table" and type(v.who) == "string" and lying.list[v.who] then drop(v.who) end end)
  vh.every(1000, function()
    local ped, now = me(), vh.ticks()
    if follow and S.day() > follow.day + 1 then dropFollow(); vh.notify("Injuries: the time for your follow-up is over. Nothing is lost") end
    local can = cfg.help and ped and not helping and not S.car(ped)
    local may = can and now - eventAt > 10000 and S.free()
    can = can and not inMission() and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) == 0
    local near = {}
    for key, a in pairs(asked) do if now > a.till then asked[key] = nil end end
    for key, d in pairs(lying.done) do if now - d.at > 600000 then lying.done[key] = nil end end
    if may or can and next(asked) then
      for _, p in ipairs(vh.nearby_people(6, 6)) do
        local key = tostring(p)
        local a = can and asked[key]
        local had = lying.done[key]
        if had and health(p) >= had.health then      -- had what you can do; hurt again it is another matter
        elseif a and S.alive(p) or may and not (vh.has("story_person") and vh.story_person(p)) and lies(p) then
          near[key] = true
          lying.list[key] = lying.list[key] or {ped = p, since = now}
          local l = lying.list[key]
          if a then l.asked, l.cause = true, a.cause end
          if not l.prompt and now - l.since >= (a and 0 or 2000) then l.prompt = vh.prompt{text = a and "Give first aid" or "Bandage them", entity = p, radius = 2.5, on_use = function() help(l) end} end
        end
      end
    end
    if helping then near[tostring(helping.ped)] = true end      -- under your hands: not forgotten meanwhile
    for key in pairs(lying.list) do if not near[key] then drop(key) end end
  end)
end

-- ---------------------------------------------------------------------------------------------------- consequences
local function setHealth(ped, to)
  n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false)
  last = to                                   -- our own change is no hit
end
-- What chance added to a hit (harm.lua). more: {extra: share of all health, critical, death, drop}. The hit itself never kills here unless it is
-- the instant death you allowed: the extra share ends at a twentieth of your health, or at the floor of Bleeding out.
if harm then
  function harm.after(more, w)
    local ped = me()
    if not ped or lies() or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
    local health, max = n("ENTITY::GET_ENTITY_HEALTH", ped), math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false))
    if health <= 0 then return end
    local name = w and w.name or "a hit"
    if w and w.heavy then vh.log("injuries: an artery is hit") tell(w.name .. ": an artery is hit, you lose blood fast") end
    if more.death then
      vh.log("injuries: instant death: " .. name)
      if cfg.tell then vh.notify("Injuries: that hit was deadly: " .. name) end
      return setHealth(ped, 0)
    end
    local to = health
    if more.extra > 0 then to = math.max(math.min(health, math.floor(max * 0.05)), lowest(), health - math.floor(more.extra * max)) end
    if more.critical then
      vh.log("injuries: critical at once: " .. name)
      if w and w.bleed > 0 then w.bleed, w.bandaged = math.max(w.bleed, 1.6), nil end
      if lowest() > 0 then return vh.emit("go_down", {from = "injuries", why = "a hit: " .. name}) end      -- Bleeding out: you are down
      to = math.min(to, math.floor(max * 0.12))
      if cfg.tell then vh.notify("Injuries: that hit nearly killed you. You need help now") end
    end
    if to < health then setHealth(ped, to) took(health - to) end
    if more.drop and n("PED::IS_PED_ON_FOOT", ped) then
      local gun = vh.has("weapon") and vh.weapon(ped)
      if gun and gun ~= 0 and gun & 0xFFFFFFFF ~= 0x5595784F then
        n("WEAPON::SET_CURRENT_PED_WEAPON", ped, 0x5595784F, true, 0, false, false, 0)
        tell("your hand is hit, you cannot hold the weapon")
      end
    end
  end
  -- Instant death: on by itself at Hard alone, at Realistic only when you switched it on, never at Light. Whoever leaves the switch alone gets what the level has.
  function harm.deadly() return cfg.level == 3 and cfg.kill ~= 2 or cfg.level == 2 and cfg.kill == 3 end
  harm.JUMP = vh.joaat("INPUT_JUMP")
  harm.HOLD = {vh.joaat("INPUT_AIM"), vh.joaat("INPUT_ATTACK")}
  -- What you wear, 0 to 1, as Enemy bars reads it: all slots together. Looked at twice a second, so at a hit it is what was there before it.
  function harm.wears(ped, now)
    if now < (harm.wearsAt or 0) or harm.noVest then return end
    harm.wearsAt = now + 500
    local sum, most = 0, 0
    for slot = 0, 5 do
      local ok, top = pcall(n, "PED::VI_GET_PED_VITAL_MAX", ped, slot)
      if not ok then harm.noVest, harm.vest = true, nil return end
      if type(top) == "number" and top > 0 and top < 100000 then
        local v = n("PED::VI_GET_PED_VITAL", ped, slot)
        sum, most = sum + (type(v) == "number" and math.max(0, v) or 0), most + top
      end
    end
    harm.vest = most > 0 and math.min(1, sum / most) or 0
  end
  -- Every picture: what a hurt leg or arm does not let you do
  function harm.hold(ped, leg, free)
    if free then return end
    if leg and felt(leg) >= 1 and (leg.broken and not leg.splint or leg.bleed > 0) and leg.zone ~= "foot" then n("PAD::DISABLE_CONTROL_ACTION", 0, harm.JUMP, true) end
    local arm = hurts("arm")
    if arm and arm.broken and not arm.splint and not n("PED::IS_PED_ON_FOOT", ped) then for _, k in ipairs(harm.HOLD) do n("PAD::DISABLE_CONTROL_ACTION", 0, k, true) end end      -- one arm for the wheel, none for the gun
  end
  function harm.swim(ped, dt)
    if n("PED::IS_PED_SWIMMING", ped) == true and (hurts("arm") or hurts("leg") or has("lung")) then n("PED::_CHANGE_PED_STAMINA", ped, -4.0 * dt) end
  end
end
local function bleed(ped, now, dt, health, max)
  local total = (inside or ride and ride.with or cared()) and 0 or bleeding()       -- in a clinic somebody looks after you
  if total > 0 then
    local rate = RATE[cfg.level] * math.min(total, 3) * (pressing and 0.35 or 1) * (aided and aided.factor() or 1)
    owed = owed + rate * max * dt
    local floor = math.max(cfg.level == 1 and math.floor(max * 0.15) or 0, lowest())
    local take = math.floor(owed)
    if take >= 1 then
      owed = owed - take
      if health > floor then
        local to = math.max(floor, health - take)
        setHealth(ped, to)
        took(health - to)
      end
    end
  end
  local share = health / max
  -- critical: under a quarter and still losing blood. The picture goes dark in beats, faster towards the end.
  local bad = total > 0 and (not aided or aided.factor() > 0) and share < 0.25 and now >= adrenalineUntil
  if bad and not critical then vh.log("injuries: critical"); if cfg.tell then vh.notify("Injuries: you are losing consciousness") end end
  critical = bad
  if share < 0.35 and (bad or severeCount() > 0) then offerRide(now) end
  if bad and now >= nextDark then
    if not hospitalHere() or now < deafUntil then vh.emit("critical", {}) end      -- City services offers its ambulance
    nextDark = now + (share < 0.12 and 1600 or 2800)
    dimmed = true
    vh.dim(share < 0.12 and 0.75 or 0.5, 300)
    vh.after(500, function() vh.dim(0, 600); dimmed = false end)
  end
end
local function clot(ped, now)                 -- stand still for five seconds: small wounds close, large ones a little
  local still = n("ENTITY::GET_ENTITY_SPEED", ped) < 0.3 and n("PED::IS_PED_ON_FOOT", ped) and not n("PED::IS_PED_SHOOTING", ped)
  if not still then stillSince, pressing = nil, false; return end
  stillSince = stillSince or now
  pressing = cfg.pressVk() ~= 0 and vh.key_down(cfg.pressVk()) or false
  if now - stillSince >= 5000 then
    stillSince = now
    for _, w in ipairs(wounds) do
      if w.bleed > 0 and not w.inner then
        if w.bleed <= 0.5 then w.bleed = 0; tell(w.name .. ": the blood has clotted")
        elseif pressing then w.bleed = math.max(0.4, w.bleed * 0.8) end
      end
    end
  end
end
local nextCourse, ranFor, swaySet = 0, 0, 0
local function strain(ped, dt)                    -- running on a hurt leg sets it back by a quarter
  local w = hurts("leg")
  local need = w and courseOf(w)
  if not need or (w.done or 0) <= 0 then ranFor = 0; return end
  ranFor = n("TASK::IS_PED_SPRINTING", ped) and ranFor + dt or math.max(0, ranFor - dt / 2)
  if ranFor < 4 then return end
  ranFor = 0
  w.done = math.max(0, w.done - need / 4)
  vh.log(string.format("injuries: ran on %s: back to %d of %d minutes", w.name, w.done // 1, need))
  tell(w.name .. ": you ran on it, that sets it back. " .. toGo(w))
end
local function heal(now)
  local minute = S and now >= nextCourse and S.minute() or nil      -- the game's clock, once a second
  if minute then nextCourse = now + 1000 end
  for i = #wounds, 1, -1 do
    local w = wounds[i]
    local age = (now - w.at) / 1000
    local gone
    local need = courseOf(w)
    if need then
      local before = phase(w)
      if minute then
        local passed = w.clock and minute - w.clock or 0
        w.clock = minute
        if passed > 0 and passed <= 4320 and before ~= "fresh" then w.done = (w.done or 0) + passed end
      end
      gone = before ~= "fresh" and (w.done or 0) >= need
      if not gone and before == "treated" and phase(w) == "healing" then tell(w.name .. ": it is healing, you feel it less. " .. toGo(w)) end
    elseif w.kind == "graze" then
      if age > 40 then w.bleed = 0 end
      gone = w.bleed == 0 and age > 60
    elseif w.sprain then gone = age > 120
    elseif w.dizzy then gone = age > 180
    elseif w.broken then gone = w.splint and w.bleed == 0 and age > 600
    elseif not w.lung and not w.inner then
      if w.bleed == 0 then w.closed = w.closed or now else w.closed = nil end
      gone = w.closed and now - w.closed > 300000
    end
    if gone then vh.log("injuries: healed: " .. w.name); tell(w.name .. ": healed"); table.remove(wounds, i) end
  end
end
local view = vh.has("read_file") and vh.read_file("sway.lua")
view = view and load(view, "=sway")()(vh) or {ask = function() end, frame = function() end, stop = function() end}
-- The game says "falling" only after about 1.5 s (measured), and by then one has dropped some eleven metres: below that no fall was ever
-- taken for one. So the height tells it: more than 5 m/s downwards, about 1.3 m of free fall; a jump on level ground stays under that.
-- (In the table and in a block: this file is at Lua's limit of 200 locals.)
do
  local was, at
  function view.sinking(ped, now, rides)
    local z = not rides and (posOf(ped) or {}).z or nil
    local before, dt = was, now - (at or now)
    was, at = z, now
    if not z or not before or dt < 30 or dt > 400 then return false end
    local drop = before - z
    return drop / dt * 1000 > 5 and drop < 12    -- more at once is no fall: somebody was put somewhere else
  end
end
vh.on_frame(function()
  local now = vh.ticks()
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then last, hit = nil, nil; return end
  if ped ~= lastPed then last, hit, lastPed, hurtBy = nil, nil, ped, {}; 
    if aided then if aided.passer then aided.passer.stop("somebody else is played") end aided.drop() end
    if feltOn and feltOn ~= ped then relax(ped) end
    local model = whose and whose.look() or tostring(vh.model_key(ped))      -- a costume is no other character
    if lastModel and model ~= lastModel then      -- the other lead: each has wounds of their own
      kept[lastModel] = wounds
      local mine = kept[model] or {}
      lastModel = model                           -- before the list is empty: what is kept for the one you left stays kept
      healAll("another character")
      wounds, woundsSig = mine, nil               -- told and kept at once
    end
    lastModel = model
  end
  local health = n("ENTITY::GET_ENTITY_HEALTH", ped)
  if last and health < last then
    hit = hit or {loss = 0, at = now, max = math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false))}
    hit.loss = hit.loss + (last - health)
  end
  last = health
  if hit and now - hit.at >= 150 then judge(ped, now) end
  if lies() then
    owed, critical = 0, false
    view.stop()
    return
  end
  if away("mode") then                            -- your wounds wait: no blood, no limp, no doctor
    if slowed or dizzy or dimmed then relax(ped) end
    view.stop()
    lastTick = now
    return
  end
  clinics(ped, now)
  -- the slow pace has to be set every frame
  local free = eased(now)
  local leg
  for _, w in ipairs(wounds) do                   -- the worst of them: a broken one, then one that bleeds
    if w.part == "leg" and w.kind ~= "graze" and (not leg or w.broken and not leg.broken or not leg.broken and w.bleed > 0 and leg.bleed <= 0) then leg = w end
  end
  local slow = leg
  if not leg and harm then for _, w in ipairs(wounds) do if harm.pace(w) and (not slow or harm.pace(w) < harm.pace(slow)) then slow = w end end end      -- the belly, burns
  if harm then harm.hold(ped, leg, free) end
  if slow and not free and n("PED::IS_PED_ON_FOOT", ped) then
    slowed, feltOn = true, ped
    local least
    if not leg then least, leg = slow.bleed > 0 and harm.pace(slow) or 2.5, slow
    else least = leg.broken and not leg.splint and (leg.zone == "foot" and 1.2 or LEG.broken) or leg.sprain and LEG.sprain or not leg.broken and leg.bleed <= 0 and LEG.dressed or harm and harm.pace(leg) or LEG.wound end
    if least < 2 and felt(leg) >= 1 and not leg.said then leg.said = true tell(leg.broken and "your leg is broken: no running until a clinic has set it" or "your leg is hit: no running until it is bandaged") end
    n(LEG.native, ped, LEG.pace(least, felt(leg)))
  elseif slowed then
    slowed = false
    n(LEG.native, ped, 3.0)
  end
  view.frame(now)
  if now < nextTick then return end
  nextTick = now + 100
  local dt = math.min(0.5, (now - lastTick) / 1000)
  lastTick = now
  if ride then rideLost(now) end
  -- falls and crashes leave no attacker: remember them
  local car = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  if n("PED::IS_PED_FALLING", ped) or view.sinking(ped, now, car and car ~= 0) then fellAt = now end
  local speed = car and car ~= 0 and n("ENTITY::GET_ENTITY_SPEED", car) or 0
  if speedWas - speed > 8 and speedWas > 10 then crashAt = now end
  speedWas = speed
  if away() then return end
  if harm then harm.wears(ped, now) end
  lookAtBag(ped)
  if #wounds == 0 then                             -- the last one went by a night's sleep or at the doctor's: say so once, and let go of the body
    if shown ~= 0 then relax(ped) show(1) end
    if aided then aided.tick(now) end
    return view.ask(0)
  end
  clot(ped, now)
  strain(ped, dt)
  if harm then harm.swim(ped, dt) end
  local max = math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false))
  bleed(ped, now, dt, health, max)
  if aided then aided.tick(now) end
  heal(now)
  -- a hurt arm: the view sways while you aim. Body feedback does it when it runs: one owner
  local arm = hurts("arm")
  local sway = arm and not free and not (vh.better and vh.better.running("body-feel"))
    and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) and true or false
  view.ask(sway and (has("broken", true) and 1.2 or 0.6) * felt(arm) * (harm and harm.sway(arm) or 1) or 0, 1500)
  -- a hit lung: no breath for running
  if has("lung") and not free and n("TASK::IS_PED_SPRINTING", ped) then n("PED::_CHANGE_PED_STAMINA", ped, -6.0 * dt) end
  local spin = has("dizzy") and not free and not (vh.better and vh.better.running("needs")) and true or false      -- else Needs does it
  local sways = spin and 0.35 * felt(has("dizzy")) or 0.0                  -- it fades as the head gets better
  if spin ~= dizzy or math.abs(sways - swaySet) > 0.05 then dizzy, swaySet = spin, sways; n("PED::_SET_PED_DRUNKNESS", ped, spin, sways); if spin then feltOn = ped end end
  if now >= nextSave then nextSave = now + 500; show(math.max(0, math.min(1, last / max))) end
end)
vh.on("officer_aid", function()                   -- the officer who cuffed you stops the bleeding: you live to see the station, no more
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
  for _, w in ipairs(wounds) do if w.bleed > 0 then w.bleed, w.bandaged = 0, true end end
  owed, critical = 0, false
  local health, max = n("ENTITY::GET_ENTITY_HEALTH", ped), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
  local least = math.floor(max * 0.4)
  if health < least then n("ENTITY::SET_ENTITY_HEALTH", ped, least, nil, false, false) last = least end
  vh.log(string.format("injuries: first aid of an officer: %d wounds, health %d of %d", #wounds, math.max(health, least), max))
end)
vh.on("ambulance", function()                     -- paramedics are with you
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
  local now = vh.ticks()
  for _, w in ipairs(wounds) do
    if w.bleed > 0 then w.bleed, w.bandaged = 0, true end
    if w.broken and not w.splint then w.splint, w.at = true, now end
  end
  painUntil, owed, critical = math.max(painUntil, now + 180000), 0, false
  local health, max = n("ENTITY::GET_ENTITY_HEALTH", ped), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
  local least = math.floor(max * 0.6)
  if health < least then setHealth(ped, least); health = least end
  vh.log(string.format("injuries: ambulance: %d wounds eased, health %d of %d", #wounds, health, max))
  tell(#wounds > 0 and "the paramedics have stabilised you. The rest is for a clinic" or "the paramedics found no wounds")
  local needs = 0
  for _, w in ipairs(wounds) do if CARE[2][4](w) or w.broken then needs = needs + 1 end end
  vh.emit("ambulance_done", {wounds = #wounds, needs = needs})
end)
vh.on("aid_line", function(_, v)                 -- on the line to the ambulance you did what the voice told you
  local what, helped = type(v) == "table" and v.what, 0
  for _, w in ipairs(wounds) do
    if what == "press" and w.bleed > 0 and not w.inner then
      w.bleed, helped = w.bleed <= 0.5 and 0 or math.max(0.3, w.bleed * 0.5), helped + 1
    elseif (what == "still" or what == "sit") and w.inner and w.bleed > 0 then w.bleed, helped = w.bleed * 0.8, helped + 1 end
  end
  if helped > 0 then vh.log(string.format("injuries: %s, as the emergency line said: %d wounds bleed less", what, helped)) end
  if helped > 0 and what == "press" then tell("you press on it, and it bleeds less") end
end)
vh.on("clinic_take", function(_, v)               -- the ambulance takes you on to the clinic
  local ped = me()
  if not ped or moving or cared() or n("ENTITY::IS_ENTITY_DEAD", ped) or inMission() then return vh.emit("clinic_done", {ok = false}) end
  local fee = type(v) == "table" and math.max(0, math.min(1000, math.floor(tonumber(v.fee) or 0))) or 0
  wakeUp(posOf(ped), function(ok, c)
    if not ok then return vh.emit("clinic_done", {ok = false}) end
    local price = estimate()
    local _, max = health(me())
    healAll("treated at " .. c.name)
    setHealth(me(), max)
    if cold then cold = false; vh.emit("medicine", {cold = 999}) end
    if fee > 0 then charge(type(v.from) == "string" and v.from:sub(1, 40) or "Ambulance", "the way to the clinic", fee) end
    if price > 0 then charge(c.name, "full treatment", price) end
    vh.emit("clinic_done", {ok = true, name = c.name, price = price + fee})
  end)
end)
vh.on("slept", function(_, v)
  if type(v) ~= "table" or (tonumber(v.hours) or 0) < 5 then return end
  if S and cfg.level == 3 then                    -- Hard: a night counts twice, no more
    for _, w in ipairs(wounds) do if courseOf(w) and phase(w) ~= "fresh" then w.done = (w.done or 0) + math.min(12, tonumber(v.hours)) * 60 end end
    return tell(#wounds > 0 and "a good sleep: your wounds are further on" or "a good sleep")
  end
  for i = #wounds, 1, -1 do
    local w = wounds[i]
    if not w.inner and not w.lung and not (w.broken and not w.splint) then table.remove(wounds, i) end
  end
  tell("a good sleep: only what needs a doctor is left")
end)
vh.on("day_ask", function()                       -- the morning report of Home and sleep (after "slept" healed what it can)
  local t = {}
  for i = 1, math.min(3, #wounds) do t[i] = wounds[i].name end
  vh.emit("day_line", {from = "Wounds", text = #wounds == 0 and "none" or table.concat(t, ", ") .. (#wounds > 3 and " and more" or "")})
end)
vh.on("custody", function(_, v)
  jailedAt = type(v) == "table" and v.on and vh.ticks() or -99999
end)
vh.on("player_died", function()
  if away("lately") then died = false return vh.log("injuries: that death was in a mode with rules of its own: no bill, and your wounds stay as they were") end
  local ped = me()
  local p = ped and posOf(ped)
  if p then died = {x = p.x, y = p.y, z = p.z, wounds = #wounds, mission = inMission(), custody = vh.ticks() - jailedAt < 5000, session = vh.has("session") and vh.session() or nil} end
  if #wounds > 0 then vh.log("injuries: died with " .. #wounds .. " wounds") end
  healAll("you died")
end)
vh.on("player_spawned", function(_, v)
  if aided and aided.passer then aided.passer.stop("a new start", true) aided.passer.fresh() end
  if aided then aided.drop() end
  local why = type(v) == "table" and v.why or nil      -- "load", "death" or "switch" (since 2026-12-26); without it afterDeath looks for a load itself
  if why == "load" or why == "switch" then died = nil elseif why == "death" and died then died.sure = vh.ticks() end
  if died == false then                           -- that death was in a mode with rules of its own: the wounds of before are still yours
    died, last, hit, lastPed, lastModel, inside = nil, nil, nil, nil, whose and whose.look() or nil, nil
    return
  end
  last, hit, lastPed, painUntil, adrenalineUntil, inside, markTries = nil, nil, nil, 0, 0, nil, 0
  ride, askRideAt = nil, -999999
  local back = C and not died and C.back() or nil
  healAll("a new start")
  kept, lastModel = {}, nil
  readFollow()
  if back then
    lastModel = whose.look()
    wounds, back[lastModel] = back[lastModel] or {}, nil
    kept = back
    if #wounds > 0 then vh.log("injuries: " .. #wounds .. " wounds from before the break") tell("your wounds are still there: " .. wounds[1].name .. (#wounds > 1 and " and more" or "")) end
  end
  if died then afterDeath() end
end)
vh.on_stop(function(how)
  if aided and aided.passer then aided.passer.stop("switched off", how == "load" or how == "undo" or how == "fresh") aided.passer.free(how == "load" or how == "undo" or how == "fresh") end
  relax()
  view.stop()
  if C then C.fresh() C.release() end
  if helping and S and me() then S.still(me()); helping = nil end
  if vh.has("meter") then vh.meter("blood", nil) end
  shown = 0                                      -- the wounds are kept for the next time; the others hear that nothing counts now
  vh.emit("wounds", {count = 0, open = 0, bleed = 0, leg = false, arm = 0, dizzy = false, sway = 0, kind = "", at = 0})
  local ped = me()
  if moving and ped then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false); vh.dim(0, 300) end
end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Injuries")
page:section("How you are")
page:status("Wounds", function()
  local t = {}
  for _, w in ipairs(wounds) do t[#t + 1] = w.name .. (w.bleed > 0 and (w.bandaged and " (bleeding, bandaged)" or w.heavy and " (bleeding heavily)" or " (bleeding)") or w.splint and " (splinted)" or "") end
  return #t == 0 and "none" or table.concat(t, ", ")
end)
page:status("Bleeding", function()
  local b = bleeding()
  return b == 0 and "no" or b < 0.6 and "a little" or b < 1.3 and "strong" or "very strong"
end)
page:status("Bills that wait (in testing)", function() return bills and bills.word() or "none" end)      -- in testing: a payment the game refused is kept and tried again
page:status("In your pockets", function() return bandages() .. " bandages, " .. stock.splint .. " splints" end)
page:status("Healing", function()
  local t = {}
  for _, w in ipairs(wounds) do
    local name = phase(w)
    t[#t + 1] = w.name .. ": " .. name .. (name ~= "fresh" and toGo(w) and ", " .. toGo(w) or "")
  end
  return #t == 0 and "nothing to heal" or table.concat(t, "; ")
end)
page:status("Follow-up", function() return follow and follow.name .. (S and S.minute() >= follow.day * 1440 + 480 and ": they expect you, free" or ": tomorrow from 08:00, free") or "none" end)
page:section("What to do")
page:action("Put on a bandage", function() bandage() end)
page:help("Takes four seconds and halves the bleeding of the worst wound; a second one closes it. No help against inner bleeding.")
page:action("Put on a splint", splint)
page:help("For a broken bone: you get around better and it begins to heal. Light: ten minutes. Realistic: half a day of the game. Hard: two days. Running on it sets it back.")
page:info("Painkillers, Adrenaline and a First Aid Kit from your bag work too. A sleep of five hours heals most wounds; on Hard it counts twice.")
page:action("Ask for an ambulance", callHospital)
page:help("With the Hospital part on: it fetches you, and you are treated there. Without it, the phone of City services has one that comes to you.")
page:section("Clinics")
page:status("Nearest", function() return nearest and nearestD and nearest.name .. ", " .. FAR.say(nearestD) or "-" end)
page:status("Bills", function() return economy() and (econOwe > 0 and "$" .. econOwe .. " open" or "none open") or "Economy mod is off: no debts" end)
page:help("Bandages, splints and every treatment are at the clinics: the red markers on the map. Go in and talk to the doctor or a nurse.")
local moved = page:action("Move the nearest clinic's marker here", function()
  local ped = me()
  if not ped or not nearest or nearestD > 200 then return vh.notify("Injuries: go to a clinic first (within 200 m)") end
  local p = posOf(ped)
  spots[nearest.id] = {x = p.x, y = p.y, z = p.z - 1, h = math.deg(n("ENTITY::GET_ENTITY_HEADING", ped))}   -- the game: radians; h: degrees, as vh.road_near gives them
  vh.store.set("spots_2", spots)
  placeMark(nearest)
  armed = false
  vh.notify("Injuries: " .. nearest.name .. " is here now. You wake up " .. ASIDE .. " m the way you are looking")
end)
local lastRow = moved
page:help("If a marker stands in a wall or on the road: go to a better place, look along the pavement, use this row.")
local LIST = {
  {id = "level", label = "How hard", section = "Settings", options = LEVELS, default = 2, help = "Light: bleeding never kills you. Realistic: one open gunshot wound kills in about three minutes. Hard: in less than two."},
  {id = "critical", label = "A hit can be critical at once", default = true, help = "Realistic and Hard: a hit in the head, the neck or the trunk may bring you close to death at once. With Bleeding out you go down. A vest helps. Never in missions, never on Light."},
  {id = "kill", label = "A hit can kill at once", options = {"As the level has it", "Off", "On"}, default = 1, help = "The level has it on only for Hard. On Realistic you may switch it on, on Light there is none. Mostly the head, rarely neck and chest. Never in missions."},
  {id = "bar", label = "Blood bar while you are hurt", default = true, help = "In the Status widget, or in Mod meters."},
  {id = "tell", label = "Tell me about wounds", default = true},
  {id = "marks", label = "Clinics on the map", default = true},
  {id = "bill", label = "Hospital bill after dying", options = {"None", "$250", "$500", "$1,500"}, default = 3, help = "And $100 for each wound you had. With the Economy mod on, what you can't pay is a debt and is collected as soon as you have money."},
  {id = "wake", label = "Wake up at the nearest clinic", default = true, help = "Not when you die in a mission: the game's own retry decides there."},
  {id = "help", label = "Bandage others", default = true, help = "Somebody unconscious in front of you: a prompt, four seconds, one of your bandages. People you help remember it."},
  {id = "passer", label = "A passer-by may help you", default = true, help = "In testing. Stand still with a wound that bleeds badly: now and then somebody comes and presses on it, once for each wound. Less good than an officer, and never at head and neck."},
  {id = "ambulance", label = "Offer me an ambulance when it is bad", default = true, help = "Only with the Hospital part. Under 35 % of your health with a heavy wound, at most every three minutes."},
  {id = "follow", label = "Follow-ups", default = true, help = "The day after surgery or a set bone the clinic sees you again, free. Miss it and nothing is lost."},
  {id = "time", label = "A treatment takes its time", default = true, help = "In testing. Dark for two seconds, and the game's clock moves on: 20 minutes for a dressing, two hours for surgery. Not in missions."},
  {id = "stay", label = "Wounds stay after a break", default = true, help = "In testing. Load your save and they are still there, dressed, and as far healed as the clock says. An older save knows nothing of them."},
  {id = "account", label = "Bills may be paid from the account", default = false, help = "In testing. On: a bill your wallet does not hold is booked from your account. Off: you pay what the wallet has and the rest is written off, as it was. With Economy on the bill goes there either way."},
  {id = "measure", label = "Only measure, no wounds", default = false, help = "Writes every hit to the log (bone, weapon, lost health) and does nothing else."},
}
cfg = page:settings(LIST, function(id) if id == "marks" then placeMarks() end end)
placeMarks()
local rowOf = {}                                 -- setting -> its row, for "rules": the settings follow each other, each heading is a row
for _, e in ipairs(LIST) do if lastRow then lastRow = lastRow + (e.section and 2 or 1); rowOf[e.id] = lastRow end end
local function put(id, v)
  cfg[id] = v
  vh.store.set("cfg." .. id, v)
  if rowOf[id] then page:set(rowOf[id], v) end
end
vh.on("rules", function(_, v)                    -- Hardcore's rule book: one step for all parts
  local step = type(v) == "table" and math.tointeger(v.step)
  if not step or step < 1 or step > 4 or type(v.parts) == "table" and v.parts.injuries == false then return end
  put("level", math.min(3, step))
  put("bill", step == 1 and 2 or step == 2 and 3 or 4)
  vh.log("injuries: rule book, step " .. step .. ": " .. LEVELS[cfg.level])
end)
page:section("Keys")
local pressKey = page:key("press", "Hold to press on the wound", "END", function() end)
cfg.pressVk = function() local v = vh.store.get("key.press", nil); return math.type(v) == "integer" and v or vh.key_code("END") end
page:key("bandage", "Put on a bandage", nil, function() bandage() end)
page:section("Try it")
page:action("Test: gunshot wound, leg", function() wound("shot", "leg", 0.12) end)
page:action("Test: stab wound, arm", function() wound("stab", "arm", 0.08) end)
page:action("Test: broken leg", function() wound("fall", "leg", 0.30) end)
page:action("Test: concussion", function() wound("blow", "head", 0.10) end)
page:action("Test: inner bleeding", function() wound("shot", "belly", 0.20) end)
page:action("Heal everything", function() healAll("by hand"); vh.notify("Injuries: all healed") end)
page:action("Test: open the clinic menu", function() if nearest then inside = nearest; vh.open_page("Clinic") end end)

local desk = vh.page("Clinic")
desk:section("Reception")
desk:status("You are at", function() return inside and inside.name or "no clinic: go to a red marker" end)
desk:status("Wounds", function()
  local t = {}
  for _, w in ipairs(wounds) do t[#t + 1] = w.name end
  return #t == 0 and "none" or table.concat(t, ", ")
end)
desk:status("All of it would cost", function() local e = estimate(); return e > 0 and "$" .. e or "nothing to treat" end)
desk:status("Bills", function() return economy() and (econOwe > 0 and "$" .. econOwe .. " open" or "none open") or "Economy mod is off: no debts" end)
desk:section("Treatment")
desk:action("Full treatment", fullCare)
desk:help("Everything you need and full health, at the price above. No money? With the Economy mod on it stays a debt.")
for _, c in ipairs(CARE) do
  desk:action(c[2] .. " ($" .. c[3] .. ")", function()
    if open() and care(c) == 0 then vh.notify("Clinic: you do not need that") end
  end)
end
desk:action("Drip and rest: full health ($100)", recover)
desk:action("Pain injection ($20)", injection)
desk:section("To take away")
desk:action("Buy a bandage ($15)", function() buy("bandage", "a bandage", 15, 6) end)
desk:action("Buy a splint ($40)", function() buy("splint", "a splint", 40, 2) end)
-- On the phone (Phone apps): the clinic nearest to you, and what it costs.
local function wayToClinic()
  local ped = me()
  if not nearest or not ped then return vh.notify("Injuries: no clinic is known yet") end
  local s = CLINICS.spot(nearest)
  vh.emit("guide_to", {name = nearest.name, x = s and s.x or nearest.x, y = s and s.y or nearest.y, z = s and s.z or posOf(ped).z, from = "Injuries"})
  vh.notify("Injuries: " .. nearest.name .. ", " .. FAR.say(nearestD))
end
-- In the phone's Documents: a report on every wound, and what the clinics charged.
local function advice(w)
  if w.inner then return w.bleed > 0 and "Bleeds inside. Only surgery at a clinic stops it" or "Stable for now. It needs surgery at a clinic" end
  if w.bleed > 0 and w.heavy then return "An artery is hit. Press on it at once and call an ambulance" end
  if w.bleed > 0 then return w.bleed <= 0.5 and "Stand still for five seconds and it clots" or "Press on it, then a bandage, a second one closes it" end
  if w.lung then return "No breath for running until a clinic operates" end
  if w.broken and not w.splint then return courseOf(w) and "Needs a splint, then it can heal" or "Needs a splint, then ten minutes" end
  if courseOf(w) then local name = phase(w); return (name == "good" and "Nearly good" or name == "healing" and "Healing" or "Treated") .. ", " .. toGo(w) .. (w.part == "leg" and ". Do not run on it" or "") end
  if w.broken then return "Splinted, it heals in ten minutes" end
  if w.burn then return "Cooled and covered it heals in five minutes" end
  if w.sprain then return "Heals by itself in two minutes" end
  if w.dizzy then return "Heals by itself in three minutes" end
  return w.kind == "graze" and "Closes by itself" or "Closed, it heals in five minutes"
end
vh.on("docs_ask", function()
  local ped = me()
  if not ped then return end
  local h, max = health(ped)
  local cost = estimate()
  local items = {{kind = "card", text = "Medical report", sub = "Leonida clinics", right = #wounds == 0 and "healthy" or #wounds == 1 and "1 wound" or #wounds .. " wounds", tone = bleeding() > 0 and "bad" or #wounds > 0 and "warn" or "good",
    fields = {{"Health", math.floor(h / math.max(1, max) * 100 + .5) .. " %"}, {"Bleeding", bleeding() > 0 and "yes" or "no"}, {"Cold", cold and "yes" or "no"}, {"Treatment", cost > 0 and "$" .. cost or "not needed"}}}}
  for _, w in ipairs(wounds) do items[#items + 1] = {text = w.name, sub = advice(w), right = S and phase(w) or nil, tone = w.bleed > 0 and "bad" or "warn"} end
  if #wounds == 0 then items[#items + 1] = {kind = "text", text = "No wounds. Nothing to treat."}
  else items[#items + 1] = {kind = "text", text = (cfg.level == 3 and "Sleep counts twice." or "Five hours of sleep heal all that needs no doctor.") .. " A clinic treats everything at once for the price above."} end
  if nearest then items[#items + 1] = {text = "Lead me to the nearest clinic", act = "way"} end
  local list = {{id = "report", group = "Health", name = "Medical report", sub = #wounds == 0 and "No wounds" or #wounds == 1 and wounds[1].name or #wounds .. " wounds", tone = items[1].tone, items = items}}
  if #invoices > 0 then
    local rows, sum = {}, 0
    for i, v in ipairs(invoices) do local price = math.floor(tonumber(v.price) or 0); sum = sum + price; rows[i] = {text = tostring(v.what), sub = tostring(v.from), right = "$" .. price, tone = "quiet"} end
    table.insert(rows, 1, {kind = "head", text = "The last invoices", right = "$" .. sum})
    rows[#rows + 1] = {kind = "text", text = "Full prices, before a health insurance pays its part. What is open is among your bills."}
    list[2] = {id = "invoices", group = "Health", name = "Clinic invoices", sub = "The last " .. #invoices .. ", $" .. sum, items = rows}
  end
  vh.emit("docs", {from = "injuries", list = list})
end)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == "injuries" then wayToClinic() end end)
-- A doctor's practice you walk into (Shops and counters, "counter_ask"): the same doctor, the same prices, without the way to a clinic.
vh.on("counter_ask", function(_, v)
  if type(v) ~= "table" or v.kind ~= "practice" or not me() then return end
  local items = {}
  for _, w in ipairs(wounds) do if #items < 8 then items[#items + 1] = {text = w.name, sub = advice(w), tone = w.bleed > 0 and "bad" or "warn"} end end
  if cold then items[#items + 1] = {text = "A cold", tone = "warn"} end
  if #items == 0 then items[1] = {kind = "text", text = "You look healthy to me. A drip or something against the pain I can still give you."} end
  items[#items + 1] = {kind = "button", text = "Let the doctor see you", right = estimate() > 0 and "$" .. estimate() or nil, act = "doctor", leave = true, why = (moving or ride or cared()) and "A hospital looks after you already" or not calm(me()) and "Not while somebody is after you" or nil}
  vh.emit("counter", {from = "injuries", kind = "practice", name = "Doctor's practice", items = items})
end)
vh.on("counter_do", function(_, v)
  local ped = me()
  if type(v) ~= "table" or v.from ~= "injuries" or v.act ~= "doctor" or not ped or moving or ride or cared() or not calm(ped) then return end
  local p = posOf(ped)
  enter({id = "practice", name = "Doctor's practice", x = p.x, y = p.y, z = p.z, practice = true})
end)
vh.on("contacts_ask", function()
  if not nearest then return end
  vh.emit("contacts", {from = "injuries", list = {{id = "clinic", name = nearest.name, sub = "The nearest clinic, " .. FAR.say(nearestD), acts = {
    {act = "way", text = "I am coming in", right = #wounds > 0 and "$" .. estimate() or nil}}}}})
end)
vh.on("contact_call", function(_, v) if type(v) == "table" and v.from == "injuries" then wayToClinic() end end)
vh.on("web_ask", function()
  local items = {{kind = "text", text = "What our clinics charge. Insured patients pay a fifth of it."}}
  for _, c in ipairs(CARE) do items[#items + 1] = {text = c[2], right = "$" .. c[3], tone = "quiet"} end
  items[#items + 1] = {text = "Drip and rest: full health", right = "$100", tone = "quiet"}
  items[#items + 1] = {text = "Lead me to the nearest clinic", act = "way", why = not nearest and "No clinic is known yet" or nil}
  vh.emit("web_site", {from = "injuries", id = "clinic", name = "Clinics of Leonida", about = "Treatment and prices", items = items})
end)
vh.on("web_do", function(_, v) if type(v) == "table" and v.from == "injuries" then wayToClinic() end end)
