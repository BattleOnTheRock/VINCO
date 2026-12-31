-- The picture shows how you are: the game's own picture looks, seen working in the game on 2026-12-26 (question 440, pictures 029 to 089).
--   hurt    Mission_RusWheel_JasonInjured    the edges go dark          dizzy   Mission_BilHouseAtt_Concussion   it bends and blurs
--   drunk   Player_DrunkLevelUp              a soft haze                cold    Temp_highControl_Freezing        bluish
--   hot     Temp_highControl_VeryHot         a little warmer
-- Two more use them, faintly: "Tint" (soaked, a cold, overheated) and the heartbeat, which lets the dark edges beat. Both were areas drawn by
-- the menu once. A coloured area over the whole picture is of no use on an HDR screen: it glows over everything dark (seen on 2026-12-27).
-- The game has one place for such a look. So: one at a time, the most serious; never over that of somebody else (the menu's night vision, a
-- room, a scene of the game), and taken away only while it is still ours. It comes and goes slowly.
return function(vh, call)
  local L = {}
  local PUT, STRONG, CLEAR, WHICH = "GRAPHICS::_0xDF6B189FEBC2F881", "GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH", "GRAPHICS::CLEAR_TIMECYCLE_MODIFIER", "GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX"
  L.LOOKS = {hurt = "Mission_RusWheel_JasonInjured", dizzy = "Mission_BilHouseAtt_Concussion", drunk = "Player_DrunkLevelUp", cold = "Temp_highControl_Freezing", hot = "Temp_highControl_VeryHot"}
  local STEP = 0.06                               -- four times a second: about four seconds from nothing to all of it
  local on, number, level, since, lost, given = nil, nil, 0, 0, 0, false      -- the look, the game's number for it, how strong, when it came, how often it was cleared, handed over
  local said = {}
  local function which() local v = call(WHICH) return type(v) == "number" and v or -1 end

  -- What it should be now: a state 0..1 for each; full strength would hide the street, so every look has its most.
  function L.pick(s)
    local function part(v, from, least, most) v = v or 0 if v < from then return 0 end return least + (most - least) * math.min(1, (v - from) / (100 - from)) end
    local hurt = s.hurt and s.hurt > 0 and 0.3 + 0.5 * math.min(1, s.hurt) or 0
    for _, q in ipairs({{"hurt", hurt}, {"dizzy", s.dizzy and 0.35 or 0}, {"drunk", part(s.drunk, 40, 0.12, 0.45)}, {"cold", part(s.chill, 60, 0.4, 1)}, {"hot", part(s.heat, 60, 0.4, 1)},
                      {"hurt", s.beats and 0.2 or 0}, {"cold", 0.4 * (s.wet or 0)}, {"hot", 0.5 * (s.spent or 0)}}) do
      if q[2] > 0 then return q[1], q[2] end
    end
  end
  local function forget() on, number, level, lost = nil, nil, 0, 0 end
  function L.stop()
    if on and (which() == number or not number) then call(CLEAR) end
    forget() given = false
  end
  function L.now() return on, level end
  -- Between the ticks, each picture: the heart beats, 0..1 on top of the dark edges. Only over our own.
  local beaten = 0
  function L.beat(more)
    if on ~= "hurt" or given or not number then beaten = 0 return end
    more = more * math.min(1, level / 0.2)        -- while it comes and goes the beat does, too
    if math.abs(more - beaten) < 0.02 and not (more == 0 and beaten > 0) or which() ~= number then return end
    beaten = more
    call(STRONG, math.min(1, level + more))
  end
  -- four times a second; free = false: somebody else has the picture for now
  function L.tick(now, state, strength, free)
    local want, much = nil, 0
    if free then want, much = L.pick(state) end
    much = math.min(1, (much or 0) * strength)
    if not on then
      if not want then return end
      if which() ~= -1 then return end            -- somebody has one on: wait
      call(PUT, vh.joaat(L.LOOKS[want])) call(STRONG, 0.0)
      on, number, level, since = want, nil, 0, now
    end
    if given then if not want then forget() given = false end return end
    local has = which()
    if has == -1 and now - since > 1500 then      -- cleared by somebody: a few tries, then it is theirs until you are well again
      lost = lost + 1
      if lost > 3 then if not given then vh.log("body-feel: the picture look " .. on .. " is cleared again and again: left alone") end given = true return end
      call(PUT, vh.joaat(L.LOOKS[on])) call(STRONG, level) since = now
      return
    end
    if has ~= -1 and not number then number = has
      if not said[on] then said[on] = true vh.log("body-feel: the picture look " .. L.LOOKS[on] .. " is on, the game's number " .. has) end
    elseif has ~= -1 and has ~= number then return forget() end      -- another one took the place: not ours to clear
    local to = want == on and much or 0           -- another state: this one goes first
    if level ~= to then                           -- the last bit in one go: 0.6 less ten times 0.06 is not 0, and it never ended (2026-12-27)
      level = math.abs(level - to) <= STEP + 0.001 and to or level < to and level + STEP or level - STEP
      call(STRONG, level)
    end
    if level <= 0 and to <= 0 then L.stop() end
  end
  return L
end
