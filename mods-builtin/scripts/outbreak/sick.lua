-- Your own infection, 0 to 100. A hit brings 8 to 15, from then on it rises by itself. There is always a way out, and the display names it.
--   from 40  you sway     from 70  fever, the picture turns     100  the run is over
--   medicine takes 25 away and stops the rise for two minutes; the antidote (rare, a pharmacy or a practice) heals it completely
return function(vh, H)
  local n, S = H.n, H.S
  local K = {}
  local RISE = {0, 1 / 9, 1 / 5}                    -- points a second, by difficulty: from one hit to 100 that is a quarter of an hour, or seven minutes
  local HIT, REST = {8, 15}, 120000
  local METER = "outbreak_sick"
  local swaying                                     -- who sways because of us

  function K.on() return H.cfg.infect == true and H.hard() > 1 end
  function K.level() return H.run and H.run.sick or 0 end
  -- One hit or one stretch of time. Pure.
  function K.next(level, ms, hard, calm) return level <= 0 and 0 or math.min(100, level + (calm and 0 or RISE[hard] * ms / 1000)) end
  function K.text(level, has, cure)                 -- what it is like, and what helps
    if level <= 0 then return "healthy" end
    local how = level < 40 and "bitten" or level < 70 and "you sway" or "fever"
    return string.format("%d %%, %s. %s", math.floor(level + 0.5), how, cure and "Take the antidote" or has and "Take medicine" or "Look for medicine: pharmacy, practice, cars")
  end
  function K.hit(m)
    local r = H.run
    if not r or not K.on() then return end
    local was = r.sick or 0
    local by = math.random(HIT[1], HIT[2]) * (H.hard() == 3 and 1.3 or 1)
    if H.helped and H.helped("medic") then by = by * 0.6 end
    r.sick = math.min(100, was + by)
    if was <= 0 then vh.note{kind = "alarm", title = "Outbreak", seconds = 9, text = "You are infected. It rises slowly. Medicine lowers it, the antidote heals it"} end
  end
  function K.lower(by)                              -- false: nothing to treat
    local r = H.run
    if not r or (r.sick or 0) <= 0 then return false end
    r.sick, r.calm = math.max(0, r.sick - by), r.ms + REST
    return true
  end
  local function sway(on, strong)
    local me = S.me()
    if on and me then
      swaying = me
      n("PED::_SET_PED_DRUNKNESS", me, true, strong)
    elseif swaying then
      if S.there(swaying) then n("PED::_SET_PED_DRUNKNESS", swaying, false, 0.0) end      -- whoever it was: the other one may be played by now
      swaying = nil
    end
  end
  function K.fever() return K.level() >= 70 end
  local shown = 0
  H.ticking[#H.ticking + 1] = function(r, me, here, dt)
    if not r.sick or r.sick <= 0 then
      if r.sickShown then r.sickShown = nil vh.meter(METER) sway(false) end
      return
    end
    r.sick = K.next(r.sick, dt, H.hard(), r.calm ~= nil and r.ms < r.calm)
    if vh.ticks() - shown >= 500 or not r.sickShown then
      shown, r.sickShown = vh.ticks(), true
      vh.meter(METER, "Infection", r.sick / 100, "none")
      if r.sick >= 40 then sway(true, r.sick >= 70 and 0.55 or 0.3) else sway(false) end
      local step = r.sick >= 70 and 2 or r.sick >= 40 and 1 or 0
      if step > (r.sickTold or 0) then
        vh.note{kind = "alarm", title = "Outbreak", seconds = 9, text = step == 2 and "Fever. You need medicine now, or you turn into one of them" or "You begin to sway. Medicine lowers the infection"}
      end
      r.sickTold = step
    end
    if r.sick >= 100 then
      if r.mode.overwhelmed then r.mode.overwhelmed(r, "turned") else H.play.over("turned", "You are one of them now ...") end
    end
  end
  H.closing[#H.closing + 1] = function() vh.meter(METER) sway(false) end
  return K
end
