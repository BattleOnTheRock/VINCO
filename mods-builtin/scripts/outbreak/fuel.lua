-- Fuel in the campaign. The game has no tank that a mod could read, so this one is counted here: every car you get into has some, driving takes it,
-- and an empty one does not run. Nothing of the car is changed for good: at the end its engine is free again.
return function(vh, H)
  local n, S = H.n, H.S
  local F = {}
  F.FAR = 6000                                      -- metres a full tank lasts
  F.IDLE = 0.02                                     -- per cent a second that a standing engine takes
  local held                                        -- the car whose engine we keep off

  function F.need(ms, seconds) return ms * seconds / F.FAR * 100 + F.IDLE * seconds end      -- per cent for this stretch. Pure
  local function free()
    local me = S.me()
    if held and S.there(held) then n("VEHICLE::SET_VEHICLE_ENGINE_ON", held, me ~= nil and S.car(me) == held, true, false) end      -- it starts by itself again; only the one you sit in runs at once
    held = nil
  end
  function F.fill()                                 -- one can of fuel; answers why not
    local r, me = H.run, S.me()
    if not r or not r.tanks or not me then return "Only the campaign needs that" end
    local car = S.car(me)
    if not car then for _, c in ipairs(vh.nearby_vehicles(6, 4) or {}) do if S.there(c) and not H.pedals(c) then car = c break end end end
    if not car or H.pedals(car) then return "Stand beside a car" end
    local key = tostring(car)
    if (r.tanks[key] or 0) > 80 then return "The tank is full" end
    r.tanks[key] = math.min(100, (r.tanks[key] or math.random(10, 50)) + 40)
    if held == car then free() end
  end
  function F.text()
    local r, me = H.run, S.me()
    local car = r and r.tanks and me and S.car(me)
    return not car and "you are on foot" or H.pedals(car) and "needs none" or string.format("%.0f %%", r.tanks[tostring(car)] or 0)
  end
  local last, held_, shown = 0, 0, false
  H.ticking[#H.ticking + 1] = function(r, me)
    if not r.tanks then return end
    local car = S.car(me)
    if not car or H.pedals(car) or not H.cfg.fuel then
      if shown then shown = false vh.meter("outbreak_fuel") end
      if held then free() end
      last = r.ms
      return
    end
    if r.ms - last < 500 then return end
    local seconds = math.min(2, (r.ms - last) / 1000)
    last = r.ms
    local key = tostring(car)
    if not r.tanks[key] then r.tanks[key] = math.random(12, 60) end
    local save = H.helped and H.helped("mechanic") and 0.6 or 1
    r.tanks[key] = math.max(0, r.tanks[key] - F.need(n("ENTITY::GET_ENTITY_SPEED", car) or 0, seconds) * save)
    shown = vh.meter("outbreak_fuel", "Fuel", r.tanks[key] / 100, "none") or shown
    if r.tanks[key] <= 0 then
      if held ~= car then held = car vh.notify("Outbreak: the tank is empty. Search cars and tool shops for fuel, or go on by foot or bicycle") end
      if vh.ticks() - held_ > 900 then held_ = vh.ticks() n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true) end
    elseif held then free() end
  end
  H.closing[#H.closing + 1] = function() free() if shown then shown = false vh.meter("outbreak_fuel") end end
  return F
end
