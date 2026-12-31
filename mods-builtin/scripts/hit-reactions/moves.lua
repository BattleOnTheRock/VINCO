-- Which movement belongs to which reaction. ONLY this table is changed after a measurement: the order, the clips, the times.
-- All names of clips are the game's own, out of our list of them (datamining, bewegungen.tsv). None has been seen in the game yet.
--
-- A reaction: rank    a running one is only broken off by one with a higher rank
--             steps   one after the other, and only one means at a time:
--   {play = <family>, ms}        a clip of the game while they are on their feet; loop = true: again and again
--   {loose = ms, most = ms, kind}  the game lets go of the body (vh.go_limp)
--   {rest = ms}                  the game has thrown them already (car, explosion): until the body lies still, at most so long
--   {stun = ms}                  the stun gun: the game does it, we wait until it is over, at most so long
--   {air = ms, play = <family>}  a clip in the air, until they land
--   {ground = <family>, ms}      a clip on the ground; left out when "On the ground" is off
--   {up = true}                  the game stands them up by itself
--             slow    how fast they may go afterwards (1 a walk, 2 a run, 3 no limit), and for how many ms
-- ms is what "How long" at 100 % means.

local M = {}

M.reactions = {
  flinch  = {rank = 1, steps = {{play = "impact", ms = 700}}},
  hold    = {rank = 1, steps = {{play = "reach", ms = 900}, {play = "hold", ms = 2500, loop = true}}, slow = {1.5, 6000}},
  arm     = {rank = 2, steps = {{play = "impact", ms = 600}, {play = "hold", ms = 3500, loop = true}}, slow = {2.0, 6000}},
  stagger = {rank = 2, steps = {{play = "recover", ms = 1500}, {play = "hold", ms = 1800, loop = true}}, slow = {1.2, 7000}},
  startle = {rank = 2, steps = {{play = "blastflinch", ms = 900}}},
  daze    = {rank = 3, steps = {{play = "recover", ms = 1300}, {play = "hold", ms = 2600, loop = true}}, slow = {0.9, 9000}},
  knees   = {rank = 3, steps = {{play = "knees", ms = 1300}, {loose = 500, most = 900}, {up = true}}, slow = {1.0, 8000}},
  trip    = {rank = 3, steps = {{play = "trip", ms = 700}, {loose = 900, most = 1600}, {up = true}}, slow = {1.2, 9000}},
  leg     = {rank = 4, steps = {{play = "impact", ms = 450}, {loose = 900, most = 1500}, {ground = "hurt", ms = 3500, loop = true}, {ground = "crawl", ms = 2500}, {up = true}}, slow = {0.8, 14000}},
  belly   = {rank = 4, steps = {{play = "impact", ms = 400}, {play = "hold", ms = 1400, loop = true}, {loose = 900, most = 1600}, {ground = "hurt", ms = 4500, loop = true}, {up = true}}, slow = {0.8, 14000}},
  head    = {rank = 5, steps = {{loose = 1400, most = 2400}, {ground = "hurt", ms = 4000, loop = true}, {up = true}}, slow = {0.8, 14000}},
  air     = {rank = 5, steps = {{air = 6000, play = "falling"}}},
  fall    = {rank = 6, steps = {{loose = 1300, most = 2200}, {ground = "hurt", ms = 3500, loop = true}, {up = true}}, slow = {0.8, 14000}},
  car     = {rank = 6, steps = {{rest = 5000}, {ground = "hurt", ms = 3500, loop = true}, {up = true}}, slow = {0.8, 14000}},
  blast   = {rank = 6, steps = {{rest = 5000}, {ground = "writhe", ms = 3500, loop = true}, {up = true}}, slow = {0.8, 12000}},
  fire    = {rank = 7, steps = {{play = "burning", ms = 1800, loop = true}, {loose = 700, most = 1200}, {ground = "burning_down", ms = 3500, loop = true}, {up = true}}, slow = {1.0, 9000}},
  stun    = {rank = 7, steps = {{stun = 8000}, {loose = 500, most = 900}, {ground = "hurt", ms = 1800, loop = true}, {up = true}}, slow = {1.0, 8000}},
}

-- ---------------------------------------------------------------- the families: h = {zone, side, from, gait} -> dictionary, clip
-- zone: head arm forearm chest belly leg    side: left right    from: front back left right    gait: idle walk run
local B, L = "gameplay@behaviors@", "gameplay@locomotion@male_generic@"
local function pick(rnd, least, most) return least + math.floor(rnd() * (most - least + 1)) end
local function place(h, side)                 -- the places the game's clips for hits know
  if h.zone == "leg" then return side .. "_leg" end
  if h.zone == "arm" or h.zone == "forearm" then return side .. "_shoulder" end
  return h.zone == "belly" and "torso_mid" or "torso_upper"
end
local function seen(h) return (h.from == "left" or h.from == "right") and h.from or h.side end   -- a hit from the left has only clips for the left
local function part(h) return ({head = "head", chest = "stomach", belly = "stomach"})[h.zone] or h.side .. (h.zone == "leg" and "_leg" or "_arm") end

M.families = {
  impact = function(h, rnd)
    local where = place(h, seen(h))
    if h.gait ~= "idle" and h.zone ~= "leg" and h.from ~= "back" then
      return B .. "bullet_impact@amb_m@unarmed@" .. h.gait .. "@high@fwd@" .. h.from .. "@normal", where .. "_0" .. pick(rnd, 1, 2)
    end
    if h.zone == "head" and h.from ~= "front" then
      return B .. "bullet_impact@amb_m@unarmed@idle@high@" .. h.from .. "@headshot", h.from .. "_00" .. pick(rnd, 1, 2)
    end
    return B .. "bullet_impact@amb_m@unarmed@idle@high@" .. h.from .. "@normal", where .. "_0" .. pick(rnd, 1, 2)
  end,
  recover = function(h, rnd)
    local from = h.from == "back" and "back_" .. h.side or h.from
    return B .. "recoveries@amb_m@unarmed@idle@high@" .. from .. "@normal", place(h, seen(h)) .. "_0" .. pick(rnd, 1, 2)
  end,
  knees = function(h, rnd)                    -- they go away from where it came
    local way = ({front = "back", back = "forward", left = "right", right = "left"})[h.from]
    return B .. "moving_recoveries@unarmed@stumble@knees@walk@bounding@" .. way, "stumble_00" .. pick(rnd, 1, 3)
  end,
  trip = function(_, rnd) return B .. "tripping@unarmed@run", "fwd_00" .. pick(rnd, 1, 4) end,
  reach = function(h)                         -- head and trunk have none that fits every hit: there the holding begins at once
    local clip
    if h.zone == "leg" then clip = "leg_" .. h.side .. (h.from == "back" and "_back_01" or "_front_01")
    elseif h.zone == "forearm" then clip = h.side .. "_arm_low_01"
    elseif h.zone == "arm" then clip = h.side .. "_arm_high_01"
    else return nil end
    return B .. "reach_for_injury@unarmed@both", clip
  end,
  hold = function(h, rnd)
    if h.zone == "leg" then return nil end    -- the game has none for a leg while standing
    local at = ({head = "head", chest = "chest", belly = "stomach"})[h.zone]
    if h.from == "back" and h.zone ~= "head" then at = at and "back_hold" end
    if h.zone == "arm" then at = h.side .. "_arm@upperarm" elseif h.zone == "forearm" then at = h.side .. "_arm@forearm" end
    return L .. "injured@standing@generic@hold_injury@" .. at .. "@var0" .. pick(rnd, 1, 2), "loop"
  end,
  hurt = function(h, rnd)
    local at = part(h)
    return L .. "downed@incap@" .. at .. "@idle@v0" .. pick(rnd, 1, ({head = 1, left_arm = 1, right_arm = 2})[at] or 3), "idle"
  end,
  crawl = function(h) return L .. "downed@incap@" .. part(h) .. "@reposition@v01", "moving_fwd_0_v01" end,
  writhe = function() return B .. "writhe@_legacy@base", "writhe_loop" end,
  falling = function() return B .. "falling@loops", "flat_down" end,
  blastflinch = function(h) return L .. "hit_reacts@explosion_flinch@standing@idle@stance_" .. h.side .. "_wide", "flinch_a" end,
  burning = function() return L .. "injured@on_fire@standing@idle@stance_left", "idle_high" end,
  burning_down = function() return L .. "injured@on_fire@ground@idle@stance_neutral", "idle" end,
}

-- Kept loaded while the mod is on, so that the first hit does not wait for them.
M.ready = {B .. "reach_for_injury@unarmed@both", B .. "tripping@unarmed@run"}
for _, from in ipairs({"front", "back", "left", "right"}) do M.ready[#M.ready + 1] = B .. "bullet_impact@amb_m@unarmed@idle@high@" .. from .. "@normal" end

-- ---------------------------------------------------------------- the bone -> zone, side
M.zones = {
  skel_head = {"head"}, skel_neck0 = {"head"}, skel_neck1 = {"head"}, skel_neck_1 = {"head"},
  skel_spine2 = {"chest"}, skel_spine3 = {"chest"}, skel_spine4 = {"chest"}, skel_spine5 = {"chest"}, skel_l_clavicle = {"chest", "left"}, skel_r_clavicle = {"chest", "right"},
  skel_root = {"belly"}, skel_pelvis = {"belly"}, skel_spine0 = {"belly"}, skel_spine1 = {"belly"},
  skel_l_upperarm = {"arm", "left"}, skel_r_upperarm = {"arm", "right"},
  skel_l_forearm = {"forearm", "left"}, skel_r_forearm = {"forearm", "right"}, skel_l_hand = {"forearm", "left"}, skel_r_hand = {"forearm", "right"},
  skel_l_thigh = {"leg", "left"}, skel_r_thigh = {"leg", "right"}, skel_l_calf = {"leg", "left"}, skel_r_calf = {"leg", "right"},
  skel_l_foot = {"leg", "left"}, skel_r_foot = {"leg", "right"}, skel_l_toe0 = {"leg", "left"}, skel_r_toe0 = {"leg", "right"},
}

-- ---------------------------------------------------------------- the hit -> the name of a reaction, or nil
-- h: {cause, zone, side, from, gait, share (of the most health), left (what is left of it), row (hits within 2.5 s)}
-- mood: 0.7 held back, 1 clear, 1.4 strong
function M.choose(h, mood)
  if h.cause == "fire" or h.cause == "stun" or h.cause == "car" or h.cause == "fall" or h.cause == "air" then return h.cause end
  local hard = h.share * mood
  local weak = 1 - h.left + hard
  if h.cause == "blast" then return hard >= 0.1 and "blast" or "startle" end
  if not h.zone then return nil end           -- mostly blows: those the game does by itself
  if h.zone == "head" then return (hard >= 0.3 or weak >= 0.8) and "head" or "daze" end
  if h.zone == "leg" then
    if h.gait == "run" then return "trip" end
    return (hard >= 0.12 or weak >= 0.6) and "leg" or "flinch"
  end
  if h.zone == "arm" or h.zone == "forearm" then return "arm" end
  if h.row >= 3 then return "knees" end
  if h.zone == "belly" then return (hard >= 0.2 or weak >= 0.7) and "belly" or "hold" end
  if hard >= 0.15 or weak >= 0.6 then return "stagger" end
  return h.row == 2 and "hold" or "flinch"
end

return M
