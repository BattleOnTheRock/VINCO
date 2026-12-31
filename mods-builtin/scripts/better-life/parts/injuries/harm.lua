-- Injuries: where a hit sits, what it was, and what follows from it. Data and arithmetic only: nothing here touches the game or moves anybody.
--   H.of(bone)                  -> zone, side        the hash of a bone; nil when it is none we know
--   H.cause(weapon)             -> cause             "blade", "blunt", "rifle" ...; "shot" for a gun we do not know
--   H.make(kind, part, loss, x) -> wound or nil      x: {zone, side, cause}, or nothing: then the wound has the old coarse name and only certain effects
--   H.strike(kind, part, loss, x) -> wound, {extra, critical, death, drop}     the same with what chance adds
--                                  x: {level, armour (0 to 1), cause, zone, side, critical = may be, death = may be}
--   H.pace(w), H.sway(w)        what it does to walking and aiming
-- ZONES has what a pistol does at the level Realistic, CAUSES how much more or less of it the other kinds do. The product is the chance; it grows
-- with the health the hit cost. All numbers are reckoned, none is measured: 52-VERLETZUNGEN-UND-ERSTE-HILFE.md in the plans says from what.
-- What the game takes for a hit stays as it is: a head shot already costs most of your health there, so the head has no extra share.
return function(vh)
  local H = {}
  function H.roll() return math.random() end      -- one place for chance: a test puts its own numbers here

  -- extra: share of the hit added to it. heavy: an artery. crack: a bone breaks. critical, death: at once. least: the highest pace (3 sprints). sway: aiming.
  H.ZONES = {
    head      = {part = "head",  extra = 0,   heavy = .10, crack = 0,   critical = .30, death = .22},
    neck      = {part = "head",  extra = .30, heavy = .45, crack = 0,   critical = .25, death = .14},
    chest     = {part = "chest", extra = .15, heavy = .18, crack = 0,   critical = .14, death = .06, sway = .4},
    belly     = {part = "belly", extra = .10, heavy = .18, crack = 0,   critical = .08, death = .02, least = 2.0},
    upper_arm = {part = "arm",   extra = 0,   heavy = .12, crack = .22, critical = .02, death = 0,   sway = 1},
    forearm   = {part = "arm",   extra = 0,   heavy = .05, crack = .25, critical = 0,   death = 0,   sway = 1, drop = .35},
    hand      = {part = "arm",   extra = 0,   heavy = .01, crack = .35, critical = 0,   death = 0,   sway = 1.2, drop = .6},
    thigh     = {part = "leg",   extra = 0,   heavy = .20, crack = .18, critical = .05, death = 0,   least = 1.5},
    calf      = {part = "leg",   extra = 0,   heavy = .06, crack = .28, critical = 0,   death = 0,   least = 1.5},
    foot      = {part = "leg",   extra = 0,   heavy = .01, crack = .35, critical = 0,   death = 0,   least = 2.0},
  }
  -- noun: what a wound of it is called. bleed: factor on the bleeding. armour: how much of it a full vest keeps off the trunk
  H.CAUSES = {
    pistol    = {noun = "Gunshot wound",  extra = 1,   bleed = 1,   heavy = 1,   crack = 1,   critical = 1,   death = 1,   armour = .7},
    rifle     = {noun = "Gunshot wound",  extra = 1.5, bleed = 1.2, heavy = 1.5, crack = 1.7, critical = 1.6, death = 1.8, armour = .4},
    shotgun   = {noun = "Gunshot wound",  extra = 1.5, bleed = 1.3, heavy = 1.4, crack = 1.5, critical = 1.6, death = 1.7, armour = .6},
    shot      = {noun = "Gunshot wound",  extra = 1,   bleed = 1,   heavy = 1,   crack = 1,   critical = 1,   death = 1,   armour = .6},
    explosion = {noun = "Shrapnel wound", extra = 1.5, bleed = 1.2, heavy = 1.3, crack = 1.4, critical = 1.8, death = 2,   armour = .5},
    blade     = {noun = "Stab wound",     extra = .8,  bleed = 1,   heavy = 1.1, crack = 0,   critical = .7,  death = .5,  armour = .5},
    animal    = {noun = "Bite wound",     extra = .5,  bleed = 1,   heavy = .6,  crack = .3,  critical = .3,  death = .1,  armour = .6},
    blunt     = {noun = "Blow",           extra = .3,  bleed = 0,   heavy = 0,   crack = 1,   critical = .5,  death = .15, armour = .3},
    fall      = {noun = "Fall",           extra = 0,   bleed = 0,   heavy = 0,   crack = 1.4, critical = .5,  death = .15, armour = 0},
    crash     = {noun = "Crash",          extra = 0,   bleed = 0,   heavy = 0,   crack = 1,   critical = .6,  death = .25, armour = 0},
    fire      = {noun = "Burns",          extra = 0,   bleed = 0,   heavy = 0,   crack = 0,   critical = .3,  death = 0,   armour = 0},
  }
  local KIND = {pistol = "shot", rifle = "shot", shotgun = "shot", shot = "shot", explosion = "shot", blade = "stab", animal = "stab", blunt = "blow", fall = "fall", crash = "crash", fire = "burn"}
  local OLD = {shot = "shot", stab = "blade", blow = "blunt", fall = "fall", crash = "crash", burn = "fire"}      -- the cause of a wound that only has its kind
  local WORD = {upper_arm = "upper arm", calf = "lower leg"}
  local CHANCE = {0, 1, 1.5}                     -- Light: nothing is left to chance; Hard: half as much again
  H.KIND = KIND

  -- ---------------------------------------------------------------- bones and weapons
  local BONES = {
    head = {"skel_head", "facial_facialroot"}, neck = {"skel_neck0", "skel_neck1", "skel_neck_1"},
    chest = {"skel_spine1", "skel_spine2", "skel_spine3", "skel_spine4", "skel_l_clavicle", "skel_r_clavicle"},
    belly = {"skel_spine0", "skel_spine_root", "skel_pelvis", "skel_root"},
  }
  local LIMBS = {upper_arm = {"upperarm"}, forearm = {"forearm"}, hand = {"hand", "finger00"}, thigh = {"thigh"}, calf = {"calf"}, foot = {"foot", "toe0"}}
  local bones = {}
  for zone, names in pairs(BONES) do for _, b in ipairs(names) do bones[vh.joaat(b) & 0xFFFFFFFF] = {zone} end end
  for zone, names in pairs(LIMBS) do
    for _, b in ipairs(names) do
      bones[vh.joaat("skel_l_" .. b) & 0xFFFFFFFF] = {zone, "left"}
      bones[vh.joaat("skel_r_" .. b) & 0xFFFFFFFF] = {zone, "right"}
    end
  end
  function H.of(bone)
    local b = math.type(bone) == "integer" and bones[bone & 0xFFFFFFFF]
    if b then return b[1], b[2] end
  end
  local GUNS = {
    blade = {0x8D6185FC, 0x98E79C22, 0xD5B28DE0, 0x4969611C, 0xEC26DA4A, 0xBB98E9A9, 0x1F1A340C, 0x6B992EEE, 0xED6E6008, 0xA17B7528, 0x3DEF9F33, 0x8A545EC9},
    blunt = {0x5595784F, 0xA856495A, 0x29E48687, 0x304358ED, 0xE9578D10, 0x3BB4EDF6, 0xF59F9D17, 0x573FE73A, 0x92B24A47, 0xD39BACD9,
             0x72E7B75C, 0x2EDAFB4B, 0xDC972F17, 0x2ADA4BA0, 0x25DCBACC, 0xFB1F3128, 0x57DF654F, 0xCD41EFD4, 0x027DF103,
             0x44B3E022, 0xC64CC482, 0x6531E559, 0xEBA4BBDE, 0x665A20B5, 0x300AEA9F, 0x0208AC5F, 0x2B14D923, 0x1D1EABBB,
             0x6D3C24F6, 0x7B806ACE, 0xC35C9BF1},
    pistol = {0x63701876, 0x29EB8AE0, 0xB46F4EFE, 0x362C337E, 0x5875B5DC, 0x58A6DAA2, 0x7F0243FE, 0x9FCAD864, 0xA0F6D6A7, 0x63900E61, 0xB0942FB7, 0x796A1F2A,
              0xA96D4140, 0x40C2BFB8, 0x78F78BAD, 0x5EA6E528, 0x3B209582, 0x42A2194A, 0x9B877501, 0xEDDA1BF8, 0x241C85A2, 0x817F229B},
    rifle = {0xD20C3144, 0xA13BCF8E, 0x298D4E30, 0x1CDD313E, 0x01B42DD9, 0x5DD5E66D, 0xB371B958, 0xE685E32F, 0xACBF3E81, 0xCF339C0D, 0x77080F3E, 0x5694B416,
             0xF6F083A9, 0x2F824957, 0x13A8DC79, 0x3DB03763, 0xC4E9D4ED, 0xD1882243, 0xF2FB85F4},
    shotgun = {0x73C0E6BD, 0xF238661C, 0x2E40179C, 0xA4C51AAE, 0x218CBD7D, 0x8A47693C, 0x62315124, 0x6EE185AC, 0xDD26FA33, 0xE33BF980, 0x3A7F4DE1, 0xF6A49C8C},
    explosion = {0x9C7767FE, 0x7115D13A, 0x1FEF3CBD, 0x5DDF8E20, 0x9A605B86, 0xC24E18BF, 0x25EAE03C},
    animal = {0xF0C8AEDA, 0xCA18897A, 0xE55C5763},
    fire = {0x517AB3F0},
  }
  local arms = {}
  for cause, list in pairs(GUNS) do for _, w in ipairs(list) do arms[w] = cause end end
  function H.cause(weapon) return arms[(math.type(weapon) == "integer" and weapon or 0x5595784F) & 0xFFFFFFFF] or "shot" end

  -- ---------------------------------------------------------------- the certain part: which wound it is
  local function whereOf(zone, side) return (side and side .. " " or "") .. (WORD[zone] or zone) end
  function H.make(kind, part, loss, x)
    x = x or {}
    local zone = H.ZONES[x.zone] and x.zone or nil
    if zone then part = H.ZONES[zone].part end
    local side = zone and (part == "arm" or part == "leg") and x.side or nil
    local where = zone and whereOf(zone, side) or (part or "body")
    local cause = H.CAUSES[x.cause] and x.cause or OLD[kind]
    local c = H.CAUSES[cause]
    local w = {kind = kind, part = part, bleed = 0}
    if x.zone or x.cause then w.zone, w.side, w.cause = zone, side, cause end
    if not c then return end
    if kind == "shot" then
      if loss < 0.08 and part ~= "head" and part ~= "chest" then
        w.kind, w.name, w.bleed = "graze", "Graze, " .. where, 0.3
      else
        w.name, w.bleed, w.severe = c.noun .. ", " .. where, loss >= 0.25 and 1.6 or 1.0, true
        if part == "chest" then w.name, w.lung = c.noun .. ", lung", true end
        if part == "belly" and loss >= 0.15 then w.name, w.inner, w.bleed = "Inner bleeding, belly", true, 0.8 end
        if (part == "leg" or part == "arm") and loss >= 0.25 then w.name, w.broken = "Shattered bone, " .. where, true end
        w.bleed = w.bleed * c.bleed
      end
    elseif kind == "stab" then
      if loss < 0.04 then w.kind, w.name, w.bleed = "graze", (cause == "animal" and "Scratch, " or "Cut, ") .. where, 0.3
      else w.name, w.bleed, w.severe = c.noun .. ", " .. where, loss >= 0.15 and 1.6 or 1.2, true end
      if part == "chest" and loss >= 0.15 then w.name, w.lung = c.noun .. ", lung", true end
    elseif kind == "blow" then
      if part == "head" and loss >= 0.08 then w.name, w.severe, w.dizzy = "Concussion", true, true
      elseif (part == "arm" or part == "leg") and loss >= 0.20 then w.name, w.broken, w.severe = "Broken " .. where, true, true
      else return end                         -- a bruise: the game's own damage is enough
    elseif kind == "fall" then
      if loss < 0.10 then return end
      if part == "head" and zone then w.name, w.severe, w.dizzy = "Concussion", true, true
      elseif part == "arm" and zone and loss >= 0.25 then w.name, w.broken, w.severe = "Broken " .. where, true, true
      else
        if part ~= "leg" then w.zone, w.side, where = nil, nil, "leg" end      -- on your feet: what the game names then is where it ended
        w.part = "leg"
        if loss >= 0.25 then w.name, w.broken, w.severe = "Broken " .. where, true, true
        else w.kind, w.name, w.sprain = "sprain", "Sprained ankle", true end
      end
    elseif kind == "crash" then
      if loss < 0.10 then return end
      if loss >= 0.30 and not (zone and part == "head") then
        if not zone or part ~= "arm" and part ~= "leg" then w.part, w.zone, w.side, where = "arm", nil, nil, "arm" end
        w.name, w.broken, w.severe = "Broken " .. where, true, true
      else w.part, w.zone, w.side, w.name, w.severe, w.dizzy = "head", w.cause and "head" or nil, nil, "Concussion", true, true end
    elseif kind == "burn" then
      w.zone, w.side, w.part, w.name, w.burn, w.severe = nil, nil, "chest", "Burns", true, loss >= 0.20 or nil
    else return end
    return w
  end

  -- ---------------------------------------------------------------- the uncertain part
  -- The row of one zone and one kind: what a hit of 15 % of your health does at the level Realistic.
  function H.row(zone, cause)
    local z, c = H.ZONES[zone], H.CAUSES[cause] or H.CAUSES.shot
    if not z then return end
    return {extra = z.extra * c.extra, heavy = z.heavy * c.heavy, crack = z.crack * c.crack, critical = z.critical * c.critical, death = z.death * c.death}
  end
  function H.strike(kind, part, loss, x)
    x = x or {}
    local w, out = H.make(kind, part, loss, x), {extra = 0}
    local row = H.row(x.zone, x.cause)
    local much = CHANCE[x.level] or 0
    if not row or much == 0 or w and w.kind == "graze" then return w, out end
    local size = math.max(0.4, math.min(1.6, loss / 0.15))
    local vest = (H.ZONES[x.zone].part == "chest" or H.ZONES[x.zone].part == "belly") and 1 - (H.CAUSES[x.cause] or H.CAUSES.shot).armour * math.max(0, math.min(1, x.armour or 0)) or 1
    local function hits(chance) chance = math.min(0.9, chance * size * much * vest) return chance > 0 and H.roll() < chance end
    local limb = H.ZONES[x.zone].part == "arm" or H.ZONES[x.zone].part == "leg"
    if limb and kind ~= "shot" and kind ~= "stab" and loss >= 0.06 and not (w and w.broken) and hits(row.crack) then      -- a bone that broke though the hit was no hard one
      w = {kind = kind, part = H.ZONES[x.zone].part, zone = x.zone, side = x.side, cause = x.cause, bleed = 0, name = "Broken " .. whereOf(x.zone, x.side), broken = true, severe = true}
    end
    if not w then return nil, out end
    out.extra = math.min(0.15, loss * row.extra * much * vest)
    if hits(row.heavy) then w.heavy, w.bleed = true, 2 end
    if limb and w.kind == "shot" and not w.broken and hits(row.crack) then w.broken, w.name = true, "Shattered bone, " .. whereOf(w.zone, w.side) end
    if x.critical and hits(row.critical) then out.critical = true end
    if x.death and hits(row.death) then out.death = true end
    local drop = H.ZONES[x.zone].drop            -- a hand that is hit lets go of what it holds
    out.drop = drop ~= nil and w.side ~= "left" and hits(drop) or false
    return w, out
  end

  -- ---------------------------------------------------------------- what it does to you
  function H.pace(w)                             -- the highest number of the pace it allows, nil: all of it
    local z = H.ZONES[w.zone]
    if w.kind == "graze" then return end
    if w.burn then return 2.5 end
    return z and z.least or w.part == "leg" and 1.5 or nil
  end
  function H.sway(w) local z = H.ZONES[w.zone] return z and z.sway or w.part == "arm" and 1 or 0 end

  -- ---------------------------------------------------------------- small steps
  -- Fire costs a little many times: each step alone is no hit. Together they are a burn, once 6 % are gone; every further tenth makes it worse.
  local burnt, burntAt = 0, -99999
  function H.scorch(loss, now)
    if now - burntAt > 10000 then burnt = 0 end
    burnt, burntAt = burnt + loss, now
    if burnt < 0.06 then return end
    local sum = burnt
    burnt = 0
    return sum
  end
  -- A wound out of the store: a field that makes no sense goes, the wound stays.
  function H.clean(w)
    if not H.ZONES[w.zone] or H.ZONES[w.zone].part ~= w.part then w.zone, w.side = nil, nil end
    if w.side ~= "left" and w.side ~= "right" then w.side = nil end
    if not H.CAUSES[w.cause] then w.cause = nil end
    if w.part ~= "head" and w.part ~= "chest" and w.part ~= "belly" and w.part ~= "arm" and w.part ~= "leg" then w.part = "chest" end
    for _, k in ipairs({"inner", "severe", "broken", "splint", "lung", "dizzy", "sprain", "heavy", "burn"}) do w[k] = w[k] == true or nil end
    w.done = type(w.done) == "number" and w.done == w.done and math.max(0, w.done) or nil
    w.clock = nil
    return w
  end
  return H
end
