-- The view sways (VINCO, PolyForm Noncommercial 1.0.0). In every part that uses it, the same file (tests/stage_copies_test.py).
-- The shakes of the game move the picture by a point at most on this build (twelve names, 2026-12-25). Turning the view does move it: ten
-- points at 0.01 radians, and 0.001 off afterwards (question 77, on foot). So the view is turned a little in every picture, and in the next
-- one exactly that is taken back: what your hand does in between stays, and two parts at the same time do not disturb each other.
-- Only on foot and with the game's usual view: in a car the camera follows by itself, and nobody has measured it there.
-- Never while you aim: turning the view in every picture took the hand off the mouse, the weapon froze and jumped (the player, 2026-12-30).
--   W.ask(strength, period)   1.0: about 18 points to each side; the period in ms. 0: it fades away
--   W.frame(now)              in every picture
--   W.stop()                  at once, and the view is where you left it
local HEADING, PITCH, TURN = "CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING", "CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH", "CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH"
return function(vh)
  local n, W = vh.native, {FULL = 0.018}
  local size, want, period, phase, last = 0, 0, 2400, 0, nil
  local ox, oy = 0, 0                             -- what of the view's direction is ours

  local function free()
    local ped = n("PLAYER::PLAYER_PED_ID")
    return ped and ped ~= 0 and n("PED::IS_PED_ON_FOOT", ped) and n("CAM::IS_GAMEPLAY_CAM_RENDERING") and true or false
  end
  local function turn(x, y)
    local h, p = n(HEADING), n(PITCH)
    if type(h) ~= "number" or type(p) ~= "number" then return end
    h = h - ox + x
    if h > math.pi then h = h - 2 * math.pi elseif h < -math.pi then h = h + 2 * math.pi end
    n(TURN, h + 0.0, p - oy + y + 0.0)
    ox, oy = x, y
  end
  function W.ask(strength, ms) want, period = strength > 0.03 and strength or 0, ms or period end
  function W.size() return size end
  function W.stop()
    if (ox ~= 0 or oy ~= 0) and free() then turn(0, 0) end
    size, want, ox, oy = 0, 0, 0, 0
  end
  function W.frame(now)
    local dt = last and math.min(0.25, (now - last) / 1000) or 0
    last = now
    if want == 0 and size == 0 then return end
    if not free() then size, ox, oy = 0, 0, 0 return end      -- another camera: ours is gone with the old one
    if n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) then size, ox, oy = 0, 0, 0 return end      -- the view is yours; what is left of ours stays where it is
    size = size < want and math.min(want, size + dt * 1.5) or math.max(want, size - dt * 1.5)
    if size == 0 then return turn(0, 0) end
    phase = (phase + dt * 1000 / period * 2 * math.pi) % (200 * math.pi)
    turn(math.sin(phase * 0.62) * size * W.FULL, math.sin(phase) * size * W.FULL * 0.7)
  end
  return W
end
