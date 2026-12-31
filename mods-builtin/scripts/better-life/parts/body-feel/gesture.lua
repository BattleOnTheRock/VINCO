-- Body feedback, what a stranger would see: you stand still for some seconds, and your character shows how you are.
--   G.tick(ped, now, st)   four times a second. st: {exertion 0..1, chill, stress, drunk: 0..100, ill: hours left, held: you lie on the
--                          ground, in a hospital bed or sit in a cell ("down", "hospital", "custody"): no posture there, and one that runs ends}
--   G.word(st, health)     how you are, in words, for the page
--   G.stop(ped)            out of the posture
-- It never keeps you: a key, the stick, aiming or a car ends it at once. Once a minute, on foot, not in a mission, not while wanted.
return function(vh, S)
  local n = vh.native
  local G = {}
  local LR, UD = vh.joaat("INPUT_MOVE_LR"), vh.joaat("INPUT_MOVE_UD")
  local WAIT, KEEP, AGAIN = 4000, 7000, 60000
  local still, active, last = nil, nil, -1e9
  local function moves()
    for _, c in ipairs({LR, UD}) do if math.abs(tonumber(n("PAD::GET_CONTROL_NORMAL", 0, c)) or 0) > 0.25 then return true end end
    return false
  end
  function G.which(st)                           -- the posture, or nil: the strongest first
    if (st.ill or 0) >= 1 then return "ill" end
    if (st.exertion or 0) >= 0.85 then return "exhausted" end
    if (st.drunk or 0) >= 70 then return "drunk" end
    if (st.chill or 0) >= 70 then return "arms" end
    if (st.stress or 0) >= 80 then return "stressed" end
  end
  function G.word(st, health)
    if health < 0.3 then return "badly hurt" end
    local w = G.which(st)
    return w == "ill" and "ill" or w == "exhausted" and "out of breath" or w == "drunk" and "drunk" or w == "arms" and "freezing" or w == "stressed" and "at the end of your nerves" or health < 0.6 and "sore" or "well"
  end
  function G.stop(ped)
    if active and ped then S.still(ped) end
    active, still = nil, nil
  end
  function G.tick(ped, now, st)
    local busy = st.held or S.car(ped) or moves() or n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true
    if active then
      if busy or now >= active then G.stop(ped) end
      return
    end
    if busy or (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 0.3 or not S.free() or n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true then still = nil return end
    still = still or now
    local pose = G.which(st)
    if not pose or now - still < WAIT or now - last < AGAIN or not S.canPose(pose) then return end
    last, active = now, now + KEEP
    S.pose(ped, pose)
  end
  function G.active() return active ~= nil end
  return G
end
