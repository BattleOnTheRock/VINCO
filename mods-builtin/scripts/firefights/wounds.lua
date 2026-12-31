-- Firefights, the wounded on the other side. Part of the mod firefights (main.lua loads it after nerves.lua). VINCO (PolyForm Noncommercial 1.0.0),
-- own work.
--   a leg       they limp (PED::_FAKE_SET_PED_LOCO_INJURED, true and 1.0 as the game's own scripts give it); so does everybody under 45 %
--   an arm      the aim gets worse: half of what it was, and that is put back
--   badly hurt  under 30 % and with little nerve they sit down at a wall and are out of it. The game lets many of them lie down by itself: they stay
--               as they are. Then nerves.lua offers you to look after them, and after.lua an ambulance
--   calling     one of them at a time, every 9 to 16 seconds, in the game's own voices. With your gun on them they beg
-- Where somebody was hit: vh.hit_bone. In testing: the limp of others has not been seen in the game yet.

return function(vh, H)
  local W, S, N, cfg = {}, H.S, H.N, H.cfg
  local function n(name, ...) return vh.native(name, ...) end
  local PARTS = {
    arm = {"skel_l_upperarm", "skel_l_forearm", "skel_l_hand", "skel_l_finger00", "skel_r_upperarm", "skel_r_forearm", "skel_r_hand", "skel_r_finger00"},
    leg = {"skel_l_thigh", "skel_l_calf", "skel_l_foot", "skel_l_toe0", "skel_r_thigh", "skel_r_calf", "skel_r_foot", "skel_r_toe0"},
  }
  local BONE = {}
  for part, names in pairs(PARTS) do for _, b in ipairs(names) do BONE[vh.joaat(b) & 0xFFFFFFFF] = part end end
  local LIMP = "PED::_FAKE_SET_PED_LOCO_INJURED"
  local count = {limp = 0, arm = 0, sat = 0, calls = 0}
  local nextCall = 0
  W.count = count
  local function log(...) vh.log("firefights: " .. string.format(...)) end

  local function limp(q)
    if q.limp then return end
    q.limp = true
    count.limp = count.limp + 1
    n(LIMP, q.ped, true, 1.0)
    log("a %s limps, %d %% left", N.KINDS[q.kind].name, math.floor(N.share(q.ped) * 100 + 0.5))
  end
  function W.hit(q)
    if not cfg.wounds then return end
    local bone = vh.has("hit_bone") and vh.hit_bone(q.ped) or nil
    local part = bone and BONE[bone & 0xFFFFFFFF]
    if part == "leg" or N.share(q.ped) < 0.45 then limp(q) end
    if part == "arm" and not q.aim then
      local was = n("PED::GET_PED_ACCURACY", q.ped)
      if math.type(was) == "integer" and was > 1 then
        q.aim = was
        count.arm = count.arm + 1
        n("PED::SET_PED_ACCURACY", q.ped, was // 2)
        log("hit in the arm: aim %d, before %d", was // 2, was)
      end
    end
  end
  local function down(p) return n("PED::IS_PED_RAGDOLL", p) == true or n("TASK::IS_PED_IN_WRITHE", p) == true end
  local function sit(q, now)
    q.state, q.upAt, q.hurt, q.sat = "sits", now, true, true
    S.claim(q.ped)
    count.sat = count.sat + 1
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, true)
    n("WEAPON::SET_CURRENT_PED_WEAPON", q.ped, 0x5595784F, true, 0, false, false, 0)      -- empty hands
    S.pose(q.ped, "wall", function(name, ok)
      log("a badly wounded %s sits down: %s, %s", N.KINDS[q.kind].name, name, tostring(ok))
      if not ok and q.state == "sits" and S.alive(q.ped) and not down(q.ped) then N.giveUp(q, "badly-wounded") end      -- nobody just stands there
    end)
  end
  function W.tick(now)
    if not cfg.wounds then return end
    local me, voice, voiceD = S.me(), nil, 30
    if not me then return end
    local here = S.pos(me)
    for _, q in pairs(N.known()) do
      if q.ours and q.state ~= "over" and q.state ~= "runs" and S.alive(q.ped) then
        local s = N.share(q.ped)
        if s < 0.45 then
          local lies = down(q.ped)
          if q.state == "fights" and s < 0.3 and not q.sat and not lies and (q.nerve or 40) < 50 and not S.car(q.ped) then
            q.sat = true
            if math.random(100) <= 60 then sit(q, now) end
          end
          local d = S.far(S.pos(q.ped), here)
          if (lies or H.STILL[q.state]) and d < voiceD then voice, voiceD = q, d end
        end
      end
    end
    if voice and now >= nextCall and vh.has("say") then
      nextCall = now + 9000 + math.random(7000)
      count.calls = count.calls + 1
      local aimed = vh.has("aimed_entity") and vh.aimed_entity(500)
      vh.say(voice.ped, (aimed ~= nil and aimed == voice.ped or math.random(3) == 3) and "beg" or "scared_loud")
    end
  end
  function W.aimBack(q) if q.aim then if S.alive(q.ped) then n("PED::SET_PED_ACCURACY", q.ped, q.aim) end q.aim = nil end end
  local function loosen(q)
    if q.limp then if S.alive(q.ped) then n(LIMP, q.ped, false, 0.0) end q.limp = nil end
    W.aimBack(q)
  end
  W.loosen = loosen
  function W.healed(q) loosen(q) end
  function W.stop() for _, q in pairs(N.known()) do loosen(q) end end
  function W.word() return string.format("%d limped, %d hit in the arm, %d sat down, %d calls", count.limp, count.arm, count.sat, count.calls) end
  return W
end
