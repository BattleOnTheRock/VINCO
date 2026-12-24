-- Injuries: what hits you leaves a wound that stays, with consequences down to death, and with something to do about each.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing. It uses nothing but vh and is meant
-- to become a part of Better Life once it is confirmed in the game.
-- A bandage costs $15 and halves the bleeding, inner bleeding needs more; stand still for five seconds and the blood clots.
--   what hit you    the health you lost since the last look (ENTITY::GET_ENTITY_HEALTH), put together over 150 ms
--   where           vh.hit_bone (PED::GET_PED_LAST_DAMAGE_BONE; GTA VI's bone ids are the hash of the bone's name)
--   with what       ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY for the people around you, then the weapon in their hand
--   falls, crashes  PED::IS_PED_FALLING just before; the vehicle's speed gone at once
--   consequences    health (ENTITY::SET_ENTITY_HEALTH), SET_PED_MOVE_RATE_OVERRIDE, the sprint control, _CHANGE_PED_STAMINA,
--                   SHAKE_GAMEPLAY_CAM with JOLT_SHAKE while you aim (Body feedback does it when it runs), _SET_PED_DRUNKNESS (dizzy), vh.dim
--   items           TASK::GET_ITEM_INTERACTION_ITEM_ID, or one less of them in your bag
--   clinics         clinics.txt, thirteen places from the GTA VI Landmarks Data of gtadb.org (CC BY 4.0). Close by the marker is moved
--                   to the road in front of the building, where you walk up to it
--   hospital bill   after dying, and for every treatment: a bill to the Economy mod (event "bill"), which collects it and keeps
--                   what you can't pay as a debt; without that mod vh.cash_take, and the rest is written off
--   documents       a medical report and the last invoices for the phone's Documents (events "docs_ask", "docs", "doc_do")
--   an ambulance    event "ambulance" (City services): every bleeding stops, a break is splinted, health is at least 60 %. The
--                   answer is "ambulance_done" {wounds, needs = how many a clinic has to treat}; the bill is the caller's.
--                   "critical" goes out while you are losing consciousness. "clinic_take" {from, fee}: they drive you to the nearest
--                   clinic, everything is treated there; the answer is "clinic_done" {ok, name, price}
--   a hospital      with the Hospital part: badly hurt, you are asked whether an ambulance shall come ("hospital_ask"). On
--                   "hospital_state" treated its cost goes the way of every other bill. care = "full" or "night", or none named:
--                   everything is healed. "dress": every wound is closed and splinted and heals by its own course from there
--   healing         Light heals in real minutes. Realistic and Hard count the game's clock: fresh, treated, healing, good. What a
--                   wound does to you fades on the way, running on a hurt leg sets it back. Never seen in the game yet
--   a follow-up     the day after surgery or a set bone, free: an appointment for the Planner (stage.lua)
--   others          somebody who lies unconscious in front of you: one of your bandages, by the prompt beside them
-- The "Blood" bar and the splints are the mod's own. A bandage is the game's item Gauze (vh.give_item, vh.take_item).

local function n(name, ...) return vh.native(name, ...) end
local S                                          -- the stage: the clock, the planner, postures. Without it the mod runs as it always did
do
  local make = vh.every and vh.has("read_file") and load(vh.read_file("stage.lua") or "", "=stage")
  make = make and make()
  S = make and make(vh, "injuries") or nil
end
local LEVELS = {"Light", "Realistic", "Hard"}
local RATE = {0.0030, 0.0055, 0.0090}            -- share of all health one open wound costs a second
local PAINKILLERS, ADRENALINE, FIRST_AID = 0x3ADCAB33, 0x11B52F05, 0xD2801C3F
local GAUZE, TRAUMA = 0xA059B91C, 0x5D2BDB2E      -- the game's own Gauze is the bandage; a Trauma Kit works like a First Aid Kit
local MAX_WOUNDS, MAX_SEVERE = 4, 2

-- ---------------------------------------------------------------------------------------------------- what is where
local PARTS = {
  head = {"skel_head", "skel_neck0", "skel_neck1", "skel_neck_1", "facial_facialroot"},
  chest = {"skel_spine1", "skel_spine2", "skel_spine3", "skel_spine4", "skel_l_clavicle", "skel_r_clavicle"},
  belly = {"skel_spine0", "skel_spine_root", "skel_pelvis", "skel_root"},
  arm = {"skel_l_upperarm", "skel_l_forearm", "skel_l_hand", "skel_l_finger00", "skel_r_upperarm", "skel_r_forearm", "skel_r_hand", "skel_r_finger00"},
  leg = {"skel_l_thigh", "skel_l_calf", "skel_l_foot", "skel_l_toe0", "skel_r_thigh", "skel_r_calf", "skel_r_foot", "skel_r_toe0"},
}
local BONE = {}
for part, names in pairs(PARTS) do for _, b in ipairs(names) do BONE[vh.joaat(b) & 0xFFFFFFFF] = part end end
local BLADES, BLUNT = {}, {[0x5595784F] = true}
for _, w in ipairs({0x8D6185FC, 0x98E79C22, 0xD5B28DE0, 0x4969611C, 0xEC26DA4A, 0xBB98E9A9, 0x1F1A340C, 0x6B992EEE, 0xED6E6008,
                    0xA17B7528, 0x3DEF9F33, 0x8A545EC9}) do BLADES[w] = true end
for _, w in ipairs({0xA856495A, 0x29E48687, 0x304358ED, 0xE9578D10, 0x3BB4EDF6, 0xF59F9D17, 0x573FE73A, 0x92B24A47, 0xD39BACD9,
                    0x72E7B75C, 0x2EDAFB4B, 0xDC972F17, 0x2ADA4BA0, 0x25DCBACC, 0xFB1F3128, 0x57DF654F, 0xCD41EFD4, 0x027DF103,
                    0x44B3E022, 0xC64CC482, 0x6531E559, 0xEBA4BBDE, 0x665A20B5, 0x300AEA9F, 0x0208AC5F, 0x2B14D923, 0x1D1EABBB,
                    0x6D3C24F6, 0x7B806ACE, 0xC35C9BF1}) do BLUNT[w] = true end
local WHERE = {head = "head", chest = "chest", belly = "belly", arm = "arm", leg = "leg"}

-- ---------------------------------------------------------------------------------------------------- state
local cfg
local wounds = {}            -- {kind, part, name, bleed, inner, severe, broken, splint, bandaged, at}
local stock = vh.store.get("stock", {bandage = 2, splint = 0})
stock = {bandage = tonumber(stock.bandage) or 0, splint = tonumber(stock.splint) or 0}
local last, lastPed, hit = nil, nil, nil   -- hit: {loss, first, inCar, ...}: losses close together are one hit
local fellAt, speedWas, crashAt = -9999, 0, -9999
local painUntil, adrenalineUntil, stillSince, pressing, busyUntil = 0, 0, nil, false, 0
local kept, lastModel = {}, nil                  -- the wounds of the other lead, while you play this one
local owed, dizzy, slowed, nextTick, nextJolt, nextDark, nextSave, lastTick = 0, false, false, 0, 0, 0, 0, 0
local hurtBy, counts, countPed, seenItem, seenAt, critical, dimmed = {}, {}, nil, nil, -99999, false, false

local function me() return n("PLAYER::PLAYER_PED_ID") end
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
local function bleeding()                     -- all open wounds together
  local sum = 0
  for _, w in ipairs(wounds) do sum = sum + w.bleed end
  return sum
end
local function has(what, open)                -- open: only when nothing eases it
  for _, w in ipairs(wounds) do if w[what] and not (open and w.splint) then return w end end
end
local function hurts(part)
  for _, w in ipairs(wounds) do if w.part == part and w.kind ~= "graze" then return w end end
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

local function away()                         -- a load, a scene, a dark screen: nothing bleeds
  return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT")
end
local function relax(ped)
  ped = ped or me()
  if ped and slowed then n("PED::SET_PED_MOVE_RATE_OVERRIDE", ped, 1.0) end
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
  local sig = #wounds .. ":" .. open .. ":" .. tostring(leg) .. ":" .. arm .. ":" .. tostring(spin) .. ":" .. tostring(newest and newest.at)
  if sig == woundsSig and now - woundsTold < 5000 then return end
  woundsSig, woundsTold = sig, now
  vh.emit("wounds", {count = #wounds, open = open, bleed = bleeding(), leg = leg, arm = arm, dizzy = spin, sway = spin and 0.35 * felt(has("dizzy")) or 0, kind = newest and newest.kind or "", at = newest and newest.at or 0})
end
local function show(share)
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
-- loss: share of all health the hit cost
local function wound(kind, part, loss)
  local where = WHERE[part] or "body"
  local w = {kind = kind, part = part, bleed = 0}
  if kind == "shot" then
    if loss < 0.08 and part ~= "head" and part ~= "chest" then
      w.kind, w.name, w.bleed = "graze", "Graze, " .. where, 0.3
    else
      w.name, w.bleed, w.severe = "Gunshot wound, " .. where, loss >= 0.25 and 1.6 or 1.0, true
      if part == "chest" then w.name, w.lung = "Gunshot wound, lung", true end
      if part == "belly" and loss >= 0.15 then w.name, w.inner, w.bleed = "Inner bleeding, belly", true, 0.8 end
      if (part == "leg" or part == "arm") and loss >= 0.25 then w.name, w.broken = "Shattered bone, " .. where, true end
    end
  elseif kind == "stab" then
    if loss < 0.04 then w.kind, w.name, w.bleed = "graze", "Cut, " .. where, 0.3
    else w.name, w.bleed, w.severe = "Stab wound, " .. where, loss >= 0.15 and 1.6 or 1.2, true end
    if part == "chest" and loss >= 0.15 then w.name, w.lung = "Stab wound, lung", true end
  elseif kind == "blow" then
    if part == "head" and loss >= 0.08 then w.name, w.severe, w.dizzy = "Concussion", true, true
    elseif (part == "arm" or part == "leg") and loss >= 0.20 then w.name, w.broken, w.severe = "Broken " .. where, true, true
    else return end                           -- a bruise: the game's own damage is enough
  elseif kind == "fall" then
    if loss < 0.10 then return end
    w.part = "leg"
    if loss >= 0.25 then w.name, w.broken, w.severe = "Broken leg", true, true
    else w.kind, w.name, w.sprain = "sprain", "Sprained ankle", true end
  elseif kind == "crash" then
    if loss < 0.10 then return end
    if loss >= 0.30 then w.part, w.name, w.broken, w.severe = "arm", "Broken arm", true, true
    else w.part, w.name, w.severe, w.dizzy = "head", "Concussion", true, true end
  else return end
  for _, o in ipairs(wounds) do               -- the same thing twice: worse, not a second line
    if o.name == w.name then o.bleed = math.min(2, o.bleed + w.bleed * 0.5); o.bandaged = nil; o.at = vh.ticks(); return end
  end
  add(w)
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
  if loss < 0.015 then return end             -- hunger, drowning, fire: they come in small steps
  local bone = vh.has("hit_bone") and vh.hit_bone(ped) or nil
  local part = bone and BONE[bone & 0xFFFFFFFF]
  local by = attacker(ped)
  local kind = "?"
  if by then
    local w = by.weapon and (by.weapon & 0xFFFFFFFF) or 0x5595784F
    if BLADES[w] then kind = by.d < 5 and "stab" or "?"
    elseif BLUNT[w] then kind = by.d < 5 and "blow" or "?"
    else kind = "shot" end
  end
  if kind == "?" or kind == "blow" then       -- nobody near enough: a fall or a crash
    if now - fellAt < 2000 then kind = "fall" elseif now - crashAt < 1500 then kind = "crash" end
  end
  vh.log(string.format("injuries: hit: %.0f %% of %d health, bone 0x%08X (%s), %s%s", loss * 100, h.max, (bone or 0) & 0xFFFFFFFF, part or "unknown", kind,
                       by and string.format(", weapon 0x%08X at %.0f m", (by.weapon or 0) & 0xFFFFFFFF, by.d) or ", nobody seen"))
  if cfg.measure then return end
  wound(kind, part or (loss >= 0.15 and "chest" or "arm"), loss)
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
    tell("painkillers: no limping and no shaking for three minutes")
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
local WATCH, watchAt = {PAINKILLERS, ADRENALINE, FIRST_AID, GAUZE, TRAUMA}, 1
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
    if counts[id] and c == counts[id] - 1 then used(id, "one less in your bag") end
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
local spots = vh.store.get("spots", {})          -- clinic -> {x, y, z, h}: where its marker stands, h: the way the road runs
if type(spots) ~= "table" then spots = {} end
local marks, inside, armed, nearest, nearestD, nextNear = {}, nil, true, nil, nil, 0
local markTries = 0
local died, moving = nil, false                  -- died: {x, y, z, wounds, mission, session, custody}
local jailedAt = -99999                          -- when Prison last said that you serve a sentence (every three seconds)
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, false) end
local function inMission() return vh.has("mission") and vh.mission() == true end
local function placeMark(c)
  if marks[c.id] then vh.marker_remove(marks[c.id]) end
  marks[c.id] = nil
  if not cfg.marks then return end
  local s = spots[c.id]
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
  for _, c in ipairs(CLINICS) do list[#list + 1] = {name = c.name, x = c.x, y = c.y} end
  vh.emit("places", {from = "Clinics", list = list})
end)
local function missingMark()                      -- one that the game refused (too early after a load): one try every half second
  if not cfg.marks then return end
  for _, c in ipairs(CLINICS) do if not marks[c.id] then return placeMark(c) end end
end
-- Between the road and the building: 6 m from the middle of the road, or half way when the building is closer.
local function findSpot(c, z)
  if spots[c.id] then return spots[c.id] end
  local road, h = vh.road_near({x = c.x, y = c.y, z = z})
  if not road then return end
  local d = flat(road, c)
  if d > 120 or d < 1 then return end
  local off = math.min(6, d / 2)
  local s = {x = road.x + (c.x - road.x) / d * off, y = road.y + (c.y - road.y) / d * off, z = road.z, h = h}
  spots[c.id] = s
  vh.store.set("spots", spots)
  vh.log(string.format("injuries: %s: marker at %.1f, %.1f, %.1f, %.0f m from the building", c.name, s.x, s.y, s.z, d - off))
  placeMark(c)
  return s
end
local function closest(p)                         -- -> clinic, metres; nothing when there is no list of clinics
  local best, bestD
  for _, c in ipairs(CLINICS) do
    local d = flat(p, spots[c.id] or c)
    if not bestD or d < bestD then best, bestD = c, d end
  end
  return best, bestD
end

-- Money. The Economy mod keeps bills you can't pay as debts and collects them; without it you pay what is in your wallet.
local econAt, econOwe = -99999, 0
vh.on("economy", function(_, v) econAt, econOwe = vh.ticks(), type(v) == "table" and tonumber(v.owe) or 0 end)
local function economy() return vh.ticks() - econAt < 10000 end
local invoices = vh.store.get("invoices", {})    -- the last five: {from, what, price}
if type(invoices) ~= "table" then invoices = {} end
local function charge(from, what, price)
  table.insert(invoices, 1, {from = from, what = what, price = price})
  invoices[6] = nil
  vh.store.set("invoices", invoices)
  vh.log("injuries: " .. from .. ": " .. what .. ", $" .. price)
  if economy() then
    vh.emit("bill", {from = from, what = what, amount = price, kind = "medical"})
    return vh.notify(from .. ": " .. what .. ", $" .. price .. " on a bill")
  end
  local part = math.floor(math.min(price, vh.cash() or 0))
  local ok = part > 0 and vh.cash_take(part)
  vh.notify(from .. ": " .. what .. (not ok and ", not charged: no money taken" or part < price and ", $" .. part .. ", the rest is written off" or ", $" .. price))
end
local follow = vh.store.get("follow", nil)       -- the appointment: {id, name, day, hour}
if type(follow) ~= "table" or not tonumber(follow.day) then follow = nil end
local function tellFollow()
  if not follow or not S then return end
  local at
  for _, c in ipairs(CLINICS) do if c.id == follow.id then at = spots[c.id] or {x = c.x, y = c.y, z = 5} end end
  S.date("follow", "Follow-up: " .. follow.name, follow.day, follow.hour, at)
end
local function bookFollow(c)
  if not S or not c or not cfg.follow then return end
  follow = {id = c.id, name = c.name, day = S.day() + 1, hour = 10}
  vh.store.set("follow", follow)
  tellFollow()
  vh.log("injuries: follow-up booked at " .. c.name)
  vh.notify("Injuries: a free follow-up at " .. c.name .. " tomorrow from 08:00, in " .. math.max(1, math.floor((follow.day * 1440 + 480 - S.minute()) * REAL)) .. " min of play")
end
local function dropFollow()
  follow = nil
  vh.store.set("follow", nil)
  if S then S.undate("follow") end
end
local function followNow(c) return follow ~= nil and S ~= nil and follow.id == c.id and S.minute() >= follow.day * 1440 + 480 end
if S then vh.on("date_ask", tellFollow) end
local function pay(price, what) charge(inside and inside.name or "Clinic", what, price) end

local CARE = {                                    -- id, name, price, which wounds, what happens
  {"dress", "Dress the wounds", 60, function(w) return w.bleed > 0 and not w.inner end, function(w) w.bleed, w.bandaged = 0, true end},
  {"surgery", "Surgery: bullets, stabs, lung, inner bleeding", 450, function(w) return w.kind ~= "graze" and (w.kind == "shot" or w.kind == "stab") end, true},
  {"bone", "Set a broken bone", 250, function(w) return w.broken or w.sprain end, true},
  {"head", "Treat a concussion", 120, function(w) return w.dizzy end, true},
}
local function open() if inside then return true end vh.notify("Injuries: only at a clinic. Walk into one of the red markers on the map"); return false end
local function care(c, free)
  local did = 0
  for i = #wounds, 1, -1 do
    if c[4](wounds[i]) then
      did = did + 1
      if c[5] == true then table.remove(wounds, i) else c[5](wounds[i]) end
    end
  end
  if did > 0 and not free then pay(c[3], c[2]); if c[1] == "surgery" or c[1] == "bone" then bookFollow(inside) end end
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
  return sum
end
local function fullCare()
  if not open() then return end
  local ped, sum = me(), estimate()
  if not ped then return end
  if sum == 0 then return vh.notify("Clinic: there is nothing to treat") end
  local _, max = health(ped)
  local heavy, where = severeCount() > 0, inside
  healAll("full treatment")
  n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
  last = max
  if cold then cold = false; vh.emit("medicine", {cold = 999}) end
  pay(sum, "full treatment")
  if heavy then bookFollow(where) end
end
local function followUp()                        -- free: full health, and what still heals is half done
  local ped, c = me(), inside
  if not c or not ped or not followNow(c) then return end
  dropFollow()
  local _, max = health(ped)
  n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
  last = max
  for _, w in ipairs(wounds) do
    local need = courseOf(w)
    if need and phase(w) ~= "fresh" then w.done = math.max(w.done or 0, 0) + need / 2 end
  end
  vh.log("injuries: follow-up done at " .. c.name)
  vh.notify("Clinic: the follow-up looks good. Full health, nothing to pay")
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
  vh.emit("expense", {from = "injuries", what = name, sum = price})
  if what == "bandage" then giveBandage() else stock[what] = stock[what] + 1; saveStock() end
  vh.notify(string.format("Clinic: %s for $%d", name, price))
end
local function injection()
  if not open() then return end
  painUntil = vh.ticks() + 300000
  pay(20, "pain injection, five minutes without pain")
end
local asked                                       -- the clinic's question on the screen
local function leave()
  inside = nil
  if asked then vh.note_close(asked); asked = nil end       -- nobody treats you from down the road
end
local function enter(c)
  inside, armed = c, false
  vh.log("injuries: entered " .. c.name)
  local cost, names, list = estimate(), {}, {}
  for _, w in ipairs(wounds) do names[#names + 1] = w.name end
  if cost > 0 then list[1] = {id = "all", text = "Full treatment", right = "$" .. cost} end
  if followNow(c) then list[#list + 1] = {id = "follow", text = "Your follow-up", right = "free"} end
  list[#list + 1] = {id = "rest", text = "Drip and rest: full health", right = "$100"}
  list[#list + 1] = {id = "pain", text = "Pain injection", right = "$20"}
  list[#list + 1] = {id = "page", text = "Everything the clinic offers"}
  local shown = vh.decide{title = c.name, text = #names > 0 and table.concat(names, ", ") or "No open wounds.", options = list, confirm = "Treat me", cancel = "Leave",
    on_answer = function(id)
      asked = nil
      if not inside then return end
      if id == "all" then fullCare() elseif id == "follow" then followUp() elseif id == "rest" then recover() elseif id == "pain" then injection() elseif id == "page" then vh.open_page("Clinic") end
    end}
  asked = shown
  if not shown and not vh.open_page("Clinic") then vh.notify(c.name .. ": open the Clinic page of Injuries") end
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
local function hospitalHere() return S ~= nil and vh.better ~= nil and vh.better.running("hospital") == true end
local function noRide(why)
  ride, deafUntil = nil, vh.ticks() + 120000
  vh.log("injuries: no ambulance of the hospital: " .. why)
  vh.notify("Injuries: no ambulance is free" .. (nearest and ". The nearest clinic is " .. nearest.name or ""))
end
local function callHospital()
  local ped = me()
  if ride or not ped or not S then return end
  if not hospitalHere() then return vh.notify("Injuries: the Hospital part is off. Walk into a red marker on the map") end
  local h, max = health(ped)
  rides = rides + 1
  local mine = {id = "injuries-" .. rides}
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
  local dressed = v.care == "dress"
  if v.state == "treated" and v.who == "player" and v.billed and not (ride and v.id == ride.id) then
    if dressed then return dressAll() end
    return healAll("treated at " .. tostring(v.place or "a hospital"))      -- not asked by us: the hospital heals, and sends its bill itself
  end
  if not ride or v.id ~= ride.id then return end
  ride.heard = true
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
local function offerRide(now)                     -- badly hurt: shall one come? At most every three minutes
  if ride or not cfg.ambulance or not hospitalHere() or now - askRideAt < 180000 or now < deafUntil or inside or not S.free() then return end
  askRideAt = now
  vh.call{name = "Injuries", text = "You are badly hurt. Shall an ambulance take you to a hospital?", yes = "Call it", no = "I manage", seconds = 20,
    on_answer = function(id) if id == "yes" then callHospital() end end}
end

local function clinics(ped, now)                  -- every frame
  if now >= nextNear then
    nextNear = now + 500
    local p = posOf(ped)
    nearest, nearestD = closest(p)
    if markTries < 40 then markTries = markTries + 1; missingMark() end
    if nearest and nearestD < 250 and not spots[nearest.id] then findSpot(nearest, p.z) end
  end
  local s = nearest and spots[nearest.id]
  if not s or nearestD > 80 or moving or ride then leave(); return end
  local p = posOf(ped)
  if cfg.marks then sign(nearest, s, p) end
  local d = flat(p, s)
  if d > LEAVE then leave(); armed = true
  elseif armed and d < ENTER and math.abs(p.z - s.z) < 3 and n("PED::IS_PED_ON_FOOT", ped) then
    if calm(ped) then enter(nearest) else armed = false; vh.notify("Clinic: not while somebody is after you") end
  end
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
      s = findSpot(c, 5)
    end
    if s then
      local a = math.rad(s.h or 0)
      put({x = s.x - math.sin(a) * ASIDE, y = s.y + math.cos(a) * ASIDE, z = s.z + 0.3})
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
    vh.after(4000, function() charge(from, "emergency room", price) end)
  end
  if cfg.wake and not d.mission then wakeUp(d) end
end

-- ---------------------------------------------------------------------------------------------------- help for others
-- Somebody who lies there unconscious, not a person of the story and nobody another mod looks after: one of your bandages.
local helping, lying, eventAt = nil, {}, -99999         -- helping: {ped, at}; lying: who lies there -> {ped, since, prompt}
if S then
  local function lies(p)
    if not S.alive(p) or not n("PED::IS_PED_HUMAN", p) or not n("PED::IS_PED_RAGDOLL", p) or n("PED::IS_PED_IN_COMBAT", p, me()) then return false end
    return n("PED::WAS_PED_KNOCKED_OUT", p) == true or health(p) <= select(2, health(p)) * 0.6
  end
  local function drop(key) if lying[key].prompt then vh.note_close(lying[key].prompt) end lying[key] = nil end
  local function help(l)
    local ped = me()
    if helping or not ped or not S.alive(l.ped) or S.far(posOf(l.ped), posOf(ped)) > 4 then return end
    if bandages() < 1 then return vh.notify("Injuries: no bandage left. Buy one at a clinic or find Gauze") end
    helping = {ped = l.ped, at = vh.ticks()}
    S.pose(ped, "inspect")
    vh.notify("Injuries: you bandage them ...")
    vh.after(4000, function()
      local h = helping
      helping = nil
      if me() == ped then S.still(ped) end
      if not h or not S.alive(h.ped) or S.far(posOf(h.ped), posOf(ped)) > 5 or not takeBandage() then return end
      local _, max = health(h.ped)
      n("ENTITY::SET_ENTITY_HEALTH", h.ped, math.floor(max * 0.8), nil, false, false)
      vh.say(h.ped, "thanks")
      S.deed("rescue", {points = 3, seen = "witness", who = tostring(h.ped)})
      vh.emit("aid", {from = "injuries", who = tostring(h.ped)})
      vh.log(string.format("injuries: helped somebody, their health now %d of %d", health(h.ped), max))
      vh.notify("Injuries: they come round. " .. bandages() .. " bandages left")
    end)
  end
  vh.on("event_running", function() eventAt = vh.ticks() end)      -- Street life looks after its own people
  vh.on("aid_taken", function(_, v) if type(v) == "table" and type(v.who) == "string" and lying[v.who] then drop(v.who) end end)
  vh.every(1000, function()
    local ped, now = me(), vh.ticks()
    if follow and S.day() > follow.day + 1 then dropFollow(); vh.notify("Injuries: the time for your follow-up is over. Nothing is lost") end
    local may = cfg.help and ped and not helping and now - eventAt > 10000 and S.free() and not S.car(ped)
    local near = {}
    if may then
      for _, p in ipairs(vh.nearby_people(6, 6)) do
        if not (vh.has("story_person") and vh.story_person(p)) and lies(p) then
          local key = tostring(p)
          near[key] = true
          lying[key] = lying[key] or {ped = p, since = now}
          local l = lying[key]
          if not l.prompt and now - l.since >= 2000 then l.prompt = vh.prompt{text = "Bandage them", entity = p, radius = 2.5, on_use = function() help(l) end} end
        end
      end
    end
    for key in pairs(lying) do if not near[key] then drop(key) end end
  end)
end

-- ---------------------------------------------------------------------------------------------------- consequences
local function setHealth(ped, to)
  n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false)
  last = to                                   -- our own change is no hit
end
local function bleed(ped, now, dt, health, max)
  local total = (inside or ride and ride.with) and 0 or bleeding()       -- in a clinic somebody looks after you
  if total > 0 then
    local rate = RATE[cfg.level] * math.min(total, 3) * (pressing and 0.35 or 1)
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
  local bad = total > 0 and share < 0.25 and now >= adrenalineUntil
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
local SPRINT, AIMED = vh.joaat("INPUT_SPRINT"), vh.joaat("JOLT_SHAKE")   -- the one name that moves the view on this build
local aimShake = false
vh.on_frame(function()
  local now = vh.ticks()
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then last, hit = nil, nil; return end
  if ped ~= lastPed then last, hit, lastPed, hurtBy = nil, nil, ped, {}; 
    local model = tostring(vh.model_key(ped))
    if lastModel and model ~= lastModel then      -- the other lead: each has wounds of their own
      kept[lastModel] = wounds
      local mine = kept[model] or {}
      healAll("another character")
      wounds = mine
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
    if aimShake then aimShake = false n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true) end
    return
  end
  clinics(ped, now)
  -- limping and no sprint have to be set every frame
  local free = eased(now)
  local leg = hurts("leg")
  if leg and not free and n("PED::IS_PED_ON_FOOT", ped) then
    slowed = true
    n("PED::SET_PED_MOVE_RATE_OVERRIDE", ped, 1 - (1 - (leg.broken and not leg.splint and 0.62 or leg.sprain and 0.85 or 0.75)) * felt(leg))
    if not leg.sprain and felt(leg) > 0.6 then n("PAD::DISABLE_CONTROL_ACTION", 0, SPRINT, true) end
  elseif slowed then
    slowed = false
    n("PED::SET_PED_MOVE_RATE_OVERRIDE", ped, 1.0)
  end
  if now < nextTick then return end
  nextTick = now + 100
  local dt = math.min(0.5, (now - lastTick) / 1000)
  lastTick = now
  -- falls and crashes leave no attacker: remember them
  if n("PED::IS_PED_FALLING", ped) then fellAt = now end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  local speed = car and car ~= 0 and n("ENTITY::GET_ENTITY_SPEED", car) or 0
  if speedWas - speed > 8 and speedWas > 10 then crashAt = now end
  speedWas = speed
  if away() then return end
  lookAtBag(ped)
  if #wounds == 0 then return end
  clot(ped, now)
  strain(ped, dt)
  local max = math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false))
  bleed(ped, now, dt, health, max)
  heal(now)
  -- a hurt arm: the view sways while you aim. Body feedback does it when it runs: one owner of the camera shake
  local arm = hurts("arm")
  local sway = arm and not free and not (vh.better and vh.better.running("body-feel"))
    and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) and true or false
  if sway then
    if not aimShake or now >= nextJolt then            -- a short jolt, given again; IS_GAMEPLAY_CAM_SHAKING always answers no
      nextJolt = now + 900
      n("CAM::SHAKE_GAMEPLAY_CAM", AIMED, (has("broken", true) and 1.2 or 0.6) * felt(arm))
    end
  elseif aimShake then n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true) end
  aimShake = sway
  -- a hit lung: no breath for running
  if has("lung") and not free and n("TASK::IS_PED_SPRINTING", ped) then n("PED::_CHANGE_PED_STAMINA", ped, -6.0 * dt) end
  local spin = has("dizzy") and not free and not (vh.better and vh.better.running("needs")) and true or false      -- else Needs does it
  local sways = spin and 0.35 * felt(has("dizzy")) or 0.0                  -- it fades as the head gets better
  if spin ~= dizzy or math.abs(sways - swaySet) > 0.05 then dizzy, swaySet = spin, sways; n("PED::_SET_PED_DRUNKNESS", ped, spin, sways) end
  if now >= nextSave then nextSave = now + 500; show(math.max(0, math.min(1, last / max))) end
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
vh.on("clinic_take", function(_, v)               -- the ambulance takes you on to the clinic
  local ped = me()
  if not ped or moving or n("ENTITY::IS_ENTITY_DEAD", ped) or inMission() then return vh.emit("clinic_done", {ok = false}) end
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
  local ped = me()
  local p = ped and posOf(ped)
  if p then died = {x = p.x, y = p.y, z = p.z, wounds = #wounds, mission = inMission(), custody = vh.ticks() - jailedAt < 5000, session = vh.has("session") and vh.session() or nil} end
  if #wounds > 0 then vh.log("injuries: died with " .. #wounds .. " wounds") end
  healAll("you died")
end)
vh.on("player_spawned", function()
  last, hit, lastPed, painUntil, adrenalineUntil, inside, markTries = nil, nil, nil, 0, 0, nil, 0
  ride, askRideAt = nil, -999999
  healAll("a new start")
  kept, lastModel = {}, nil
  if died then afterDeath() end
end)
vh.on_stop(function()
  relax()
  if aimShake then n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true); aimShake = false end
  if helping and S and me() then S.still(me()); helping = nil end
  show(1)
  local ped = me()
  if moving and ped then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false); vh.dim(0, 300) end
end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("Injuries")
page:section("How you are")
page:status("Wounds", function()
  local t = {}
  for _, w in ipairs(wounds) do t[#t + 1] = w.name .. (w.bleed > 0 and (w.bandaged and " (bleeding, bandaged)" or " (bleeding)") or w.splint and " (splinted)" or "") end
  return #t == 0 and "none" or table.concat(t, ", ")
end)
page:status("Bleeding", function()
  local b = bleeding()
  return b == 0 and "no" or b < 0.6 and "a little" or b < 1.3 and "strong" or "very strong"
end)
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
page:help("For a broken bone: the limp gets lighter and it begins to heal. Light: ten minutes. Realistic: half a day of the game. Hard: two days. Running on it sets it back.")
page:info("Painkillers, Adrenaline and a First Aid Kit from your bag work too. A sleep of five hours heals most wounds; on Hard it counts twice.")
page:action("Ask for an ambulance", callHospital)
page:help("With the Hospital part on: it fetches you, and you are treated there. Without it, the phone of City services has one that comes to you.")
page:section("Clinics")
page:status("Nearest", function() return nearest and nearest.name .. (nearestD < 1000 and string.format(", %d m", nearestD // 1) or string.format(", %.1f km", nearestD / 1000)) or "-" end)
page:status("Bills", function() return economy() and (econOwe > 0 and "$" .. econOwe .. " open" or "none open") or "Economy mod is off: no debts" end)
page:help("Bandages, splints and every treatment are at the clinics: the red markers on the map. Walk into one.")
local moved = page:action("Move the nearest clinic's marker here", function()
  local ped = me()
  if not ped or not nearest or nearestD > 200 then return vh.notify("Injuries: go to a clinic first (within 200 m)") end
  local p = posOf(ped)
  spots[nearest.id] = {x = p.x, y = p.y, z = p.z - 1, h = math.deg(n("ENTITY::GET_ENTITY_HEADING", ped))}   -- the game: radians; h: degrees, as vh.road_near gives them
  vh.store.set("spots", spots)
  placeMark(nearest)
  armed = false
  vh.notify("Injuries: " .. nearest.name .. " is here now. You wake up " .. ASIDE .. " m the way you are looking")
end)
local lastRow = moved
page:help("If a marker stands in a wall or on the road: go to a better place, look along the pavement, use this row.")
local LIST = {
  {id = "level", label = "How hard", section = "Settings", options = LEVELS, default = 2, help = "Light: bleeding never kills you. Realistic: one open gunshot wound kills in about three minutes. Hard: in less than two."},
  {id = "bar", label = "Blood bar while you are hurt", default = true, help = "In the Status widget, or in Mod meters."},
  {id = "tell", label = "Tell me about wounds", default = true},
  {id = "marks", label = "Clinics on the map", default = true},
  {id = "bill", label = "Hospital bill after dying", options = {"None", "$250", "$500", "$1,500"}, default = 3, help = "And $100 for each wound you had. With the Economy mod on, what you can't pay is a debt and is collected as soon as you have money."},
  {id = "wake", label = "Wake up at the nearest clinic", default = true, help = "Not when you die in a mission: the game's own retry decides there."},
  {id = "help", label = "Bandage others", default = true, help = "Somebody unconscious in front of you: a prompt, four seconds, one of your bandages. People you help remember it."},
  {id = "ambulance", label = "Offer me an ambulance when it is bad", default = true, help = "Only with the Hospital part. Under 35 % of your health with a heavy wound, at most every three minutes."},
  {id = "follow", label = "Follow-ups", default = true, help = "The day after surgery or a set bone the clinic sees you again, free. Miss it and nothing is lost."},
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
desk:status("You are at", function() return inside and inside.name or "no clinic: walk into a red marker" end)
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
  local s = spots[nearest.id]
  vh.emit("guide_to", {name = nearest.name, x = s and s.x or nearest.x, y = s and s.y or nearest.y, z = s and s.z or posOf(ped).z, from = "Injuries"})
  vh.notify("Injuries: " .. nearest.name .. string.format(", %.1f km", nearestD / 1000))
end
-- In the phone's Documents: a report on every wound, and what the clinics charged.
local function advice(w)
  if w.inner then return w.bleed > 0 and "Bleeds inside. Only surgery at a clinic stops it" or "Stable for now. It needs surgery at a clinic" end
  if w.bleed > 0 then return w.bleed <= 0.5 and "Stand still for five seconds and it clots" or "Press on it, then a bandage, a second one closes it" end
  if w.lung then return "No breath for running until a clinic operates" end
  if w.broken and not w.splint then return courseOf(w) and "Needs a splint, then it can heal" or "Needs a splint, then ten minutes" end
  if courseOf(w) then local name = phase(w); return (name == "good" and "Nearly good" or name == "healing" and "Healing" or "Treated") .. ", " .. toGo(w) .. (w.part == "leg" and ". Do not run on it" or "") end
  if w.broken then return "Splinted, it heals in ten minutes" end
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
vh.on("contacts_ask", function()
  if not nearest then return end
  vh.emit("contacts", {from = "injuries", list = {{id = "clinic", name = nearest.name, sub = string.format("The nearest clinic, %.1f km", nearestD / 1000), acts = {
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
