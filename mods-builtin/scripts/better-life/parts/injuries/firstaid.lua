-- First aid: how likely it holds a bleeding, by the wound, the blood already lost, how soon it began, and who gives it. The same file lies in Injuries
-- and in Bleeding out (tests/stage_copies_test.py). Arithmetic only.
--   local F = load(vh.read_file("firstaid.lua"), "=firstaid")()(vh)
--   F.odds(o)  -> hold, slow, fail (together 1)
--   F.try(o)   -> "held", "slowed" or "failed", and the chance to hold
--   F.may(o)   -> may somebody without training try it at all: never head and neck
--   F.PACE     how fast it goes on: held 0, slowed 0.4, failed 1
-- o = {zone, part, cause, heavy, inner, lost (0 to 1 of your health), after (s until help began), who = "medic", "officer", "lay" (you) or "passer", bandage, again}
-- What it stands on: tourniquets held 76 % (before the hospital) to 86 % of limb bleedings (Kragh 2008), and of those who died of a bleeding that
-- could have been survived two thirds bled in the trunk, a fifth at neck, armpit and groin, an eighth at the limbs (Eastridge 2012). So a limb holds
-- in four of five cases, and the trunk seldom: hands do not reach what bleeds inside. How the numbers go from there is reckoned, not measured.
return function(vh)
  local F = {PACE = {held = 0, slowed = 0.4, failed = 1}, TAKES = 8000, AGAIN = 12000}
  function F.roll() return math.random() end      -- a test puts its own numbers here
  F.HOLD = {head = .55, neck = .35, chest = .35, belly = .30, upper_arm = .80, forearm = .85, hand = .95, thigh = .75, calf = .85, foot = .95}
  local COARSE = {head = .55, chest = .35, belly = .30, arm = .85, leg = .80}
  local CAUSE = {blade = 1.1, blunt = 1.1, pistol = 1, shot = 1, animal = 1, rifle = .8, shotgun = .75, explosion = .7}
  local WHO = {medic = 1.15, officer = 1, lay = .75, passer = .5}      -- passer: somebody who walks by, with bare hands
  F.LIMB = {upper_arm = true, forearm = true, hand = true, thigh = true, calf = true, foot = true}
  function F.may(o) return o.zone ~= "head" and o.zone ~= "neck" and (F.LIMB[o.zone] ~= nil or o.part ~= "head") end
  local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end
  function F.odds(o)
    local p = F.HOLD[o.zone] or COARSE[o.part] or .6
    p = p * (CAUSE[o.cause] or 1) * (WHO[o.who] or WHO.lay)
    if o.heavy then p = p * .75 end
    p = p * (1 - .4 * clamp(tonumber(o.lost) or 0, 0, 1))
    p = p * clamp(1 - .08 * (math.max(0, tonumber(o.after) or 0) - 60) / 60, .6, 1)      -- eight of a hundred less for each minute after the first
    if o.bandage then p = p + .10 end
    if o.again then p = p * .7 end
    p = clamp(p, .03, o.inner and .15 or .97)
    local rest = 1 - p
    if o.who ~= "passer" then return p, rest * .6, rest * .4 end
    if F.LIMB[o.zone] or o.part == "arm" or o.part == "leg" then return p, rest * .35, rest * .65 end
    return 0, p + rest * .25, rest * .75         -- on the trunk they slow it down at best
  end
  function F.try(o)
    local hold, slow = F.odds(o)
    local r = F.roll()
    return r < hold and "held" or r < hold + slow and "slowed" or "failed", hold
  end
  return F
end
