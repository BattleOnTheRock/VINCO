-- Police Supremacy, what lies between a pursuit and an arrest:
--   out of the car       somebody who sits cannot be cuffed, and Prison asks nobody who sits: out first, by yourself or with a hand on your arm
--   they wait            shot down by them, or dead in a pursuit or in their hands: they have not forgotten it. First you are looked after; once
--                        you stand outside on your own feet, an officer waits. Until 2026-12-25 the hospital was the way out of every chase.
--                        With Hospital they stand behind you in the hall and take you along from there ("police_wait" out, "hospital_guard" in).
--                        In a car, or gone for a quarter of an hour: then it stays an open matter, and the court hears of it
--   what it costs        given up, held down or shot down: one place, A.price(). Giving up is the cheapest way out
--   how to give up       said in your first five pursuits, once an officer is near
--   an officer yourself  a gunman Police duty sent you after: fighting them is your work and no crime (event "duty_force")
-- Built and tested outside the game. H is open: main.lua adds what it defines further down (H.officer, H.busy, H.arrest).

return function(vh, H)
  local n, log = H.n, H.log
  local LONG = -99999
  local WAIT, NEVER, OUT, DROVE = 900000, 30000, 3000, 5000      -- ms: they wait so long; no hospital brought you back; outside; in a car
  local CARE = {coming = true, loading = true, lifting = true, dark = true, driving = true, arrived = true, waking = true}
  local A = {H = H}
  local care, careAt, apartAt, cellAt, downAt, aidAt = false, LONG, LONG, LONG, LONG, LONG
  local pulling = false

  -- ---------------------------------------------------------------- out of the car
  -- "Off, and it does not start by itself" lasts as long as the car: nobody but us takes it away again, and it stood dead for ever
  -- (2026-12-31). So it is off while you sit in it, and free for whoever gets in once you are out.
  function A.off(car)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
    local function free()
      if n("ENTITY::DOES_ENTITY_EXIST", car) ~= true then return end
      if H.carOf(H.me()) == car then return vh.after(1000, free) end
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, false)
    end
    vh.after(1000, free)
  end
  function A.out(go)
    local ped, car, tries = H.me(), H.carOf(H.me()), 0
    if not car then return go() end
    if pulling then return end
    pulling = true
    A.off(car)
    n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0)
    vh.notify("Police: out of the car, and keep your hands where we see them")
    local function look()
      if not pulling then return end
      if H.me() ~= ped or H.dead(ped) or H.inMission() or H.wanted() > 0 then pulling = false return log("the arrest at the car is off") end
      if not H.carOf(ped) then pulling = false return go() end
      tries = tries + 1
      if tries == 10 then n("PED::_WARP_PED_OUT_OF_VEHICLE", ped) log("you did not get out: taken out of the car") end
      if tries > 14 then pulling = false return go() end
      vh.after(500, look)
    end
    vh.after(500, look)
  end

  -- ---------------------------------------------------------------- the others stand down
  -- An officer who was sent to arrest you goes on with it, stars or not: the game's arrest came a second and a third time, $15,000 each (2026-12-29).
  -- While a scene of ours runs those near you drop it and wait. calm(): they go back to work.
  local calmed, seen, calmAt, busyCop = {}, {}, -99999, nil
  function A.calm(now, cop)
    if not now then
      for _, c in ipairs(calmed) do H.back(c) end
      if next(seen) then calmed, seen = {}, {} end
      busyCop = nil
      return
    end
    busyCop = cop and tostring(cop) or busyCop
    if not cop and now - calmAt < 1000 then return end
    calmAt = now
    local ped = H.me()
    for _, c in ipairs(H.cops(ped, 40)) do
      local key = tostring(c)
      if not seen[key] then
        seen[key] = true
        n("TASK::CLEAR_PED_TASKS", c, false, false)
        if key ~= busyCop then                   -- the one who comes to you is City services' from here on
          calmed[#calmed + 1] = c
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, true)
          n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c, ped, 3000, 0.0, 0.0, 0.0)
        end
      end
    end
  end

  -- ---------------------------------------------------------------- they wait
  A.waits = nil                                   -- {level, ids, at, died, woken, free, drove, old, how}; how: you had given up already, "given" or "held"; old: the stars you went down with still stand
  function A.wait(level, ids, died, how)
    if not H.cfg().hospital or level < 1 or H.inMission() then return end
    local was = A.waits
    A.waits = {level = math.max(level, was and was.level or 0), ids = ids or H.ofThis(), at = vh.ticks(), died = died == true or was and was.died or nil, old = H.wanted() > 0 or nil, how = how or was and was.how or nil}
    log("they wait for you at the hospital, " .. A.waits.level .. " star(s)")
  end
  function A.tick(now, level)
    local w, ped = A.waits, H.me()
    if not w then return end
    if level < 1 then w.old = nil elseif not w.old then A.waits = nil return end      -- new stars: they are after you as it is
    if now - w.at > WAIT or w.died and not w.woken and now - w.at > NEVER then A.waits = nil return log("nobody waits any more") end
    if now - (A.saidAt or LONG) > 2000 then A.saidAt = now vh.emit("police_wait", {on = true, level = w.level}) end      -- Hospital: two of them stand behind you
    if now - (A.guardAt or LONG) < 8000 then w.free, w.drove = nil, nil return end      -- they have you there
    if w.old then w.free, w.drove = nil, nil return end
    if w.died and not w.woken or care and now - careAt < 300000 or now - apartAt < 8000 or now - downAt < 5000 or now - cellAt < 6000
      or (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0 then w.free, w.drove = nil, nil return end
    if H.carOf(ped) then
      w.free, w.drove = nil, w.drove or now
      if now - w.drove > DROVE then A.waits = nil log("you drove off before they had you: it stays open") end
      return
    end
    w.free = w.free or now
    if now - w.free < OUT or H.busy() or not n("PED::IS_PED_ON_FOOT", ped) then return end
    A.waits = nil
    vh.notify("Police: they have not forgotten you. An officer waits for you outside the hospital")
    log("the police wait at the hospital: " .. w.level .. " star(s)")
    H.arrest(w.level, w.ids, H.officer(ped, 30), nil, w.how)
  end
  vh.on("hospital_state", function(_, v)
    if type(v) ~= "table" or v.who ~= "player" then return end
    care, careAt = CARE[v.state] == true, vh.ticks()
    if A.waits and v.state == "waking" then A.waits.woken = true end
  end)
  vh.on("hospital_guard", function(_, v)
    if type(v) ~= "table" then return end
    A.guardAt = vh.ticks()
    local w = A.waits
    if v.state ~= "out" or not w or H.busy() then return end
    A.waits, A.guardAt = nil, LONG
    log("the officers bring you out of the hospital: " .. w.level .. " star(s)")
    H.arrest(w.level, w.ids, nil, {officer = v.officer, lent = true, cuffed = true, waiting = true}, w.how)
  end)
  vh.on("apart", function(_, v) if type(v) == "table" then
    apartAt = v.on == true and vh.ticks() or LONG
    if v.from ~= "city-services.wounded" then return end
    aidAt = apartAt
    if v.on ~= true and A.waits and H.wanted() > 0 and H.wanted() < 4 then A.waits.old = true end      -- stars that came back while they helped you are no new ones
  end end)
  function A.aided(now) return now - aidAt < 8000 end      -- first aid after the arrest: nothing else of the police meanwhile
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then cellAt = vh.ticks() end end)
  vh.on("bleeding_out", function(_, v) if type(v) == "table" then downAt = v.down == true and vh.ticks() or LONG end end)
  vh.on("wanted_hurt", function(_, v) if type(v) == "table" and tonumber(v.level) then A.wait(math.floor(v.level), nil, v.died) end end)
  vh.on("player_died", function()
    local level = H.wanted()
    A.measure("dead")
    if level > 0 then return A.wait(level, nil, true) end
    if A.waits then A.waits.died, A.waits.woken, A.waits.at = true, nil, vh.ticks() end      -- on the ground with their stars, and nobody could save you
  end)
  function A.spawned()                            -- before main.lua forgets the pursuit
    pulling, care = false, false
    A.how = nil
    A.measured()
    A.last = H.chasing() and {ids = H.ofChase(), at = vh.ticks()} or A.last
    if A.waits and A.waits.died then A.waits.at = vh.ticks() else A.waits = nil end
  end

  -- ---------------------------------------------------------------- the last pursuit: a sentence after the game's own arrest settles it
  A.last = nil                                    -- {ids, at}
  function A.matters() local l = A.last; A.last = nil; return l and vh.ticks() - l.at < 300000 and l.ids or H.ofThis() end

  -- ---------------------------------------------------------------- what it costs: until 2026-12-30 all three ways cost the same
  -- how: "given" (hands up), "held" (they had to take hold of you), "shot". Kept until it is paid, for the question of Prison comes in between.
  -- The treatment is the hospital's bill, nobody pays two fines: an arrest after the hospital is "shot" and nothing else,
  -- unless you had given up before somebody saw that you were hurt (A.wait, how).
  local STARS, MORE = {250, 750, 1500}, {given = 1.0, held = 1.6, shot = 2.0}
  A.how, A.stood = nil, LONG                      -- stood: when you last stood still, unarmed, near an officer
  function A.fine(how, level) return math.floor(STARS[math.max(1, math.min(3, level))] * MORE[how] * H.cfg().fines / 100) end
  function A.price(how, level)
    A.how, A.level = how, level
    local sum = A.fine(how, level)
    log(string.format("the price: %s at %d star(s), $%d, given up it would be $%d", how, level, sum, A.fine("given", level)))
    return sum
  end
  -- They took hold of you: had you stood still for them already, it is giving up all the same.
  function A.taken(now) return now - A.stood < 3000 and "given" or "held" end
  function A.paid(sum)                            -- the notice; it says what the sum is for, the game takes money of its own
    local how, less = A.how, A.how and sum > 0 and A.how ~= "given" and A.fine("given", A.level)
    A.how = nil
    if less and how == "held" then return vh.notify("Police: they had to hold you down. Our fine: $" .. sum .. ". Hands up would have cost $" .. less) end
    if less then return vh.notify("Police: shot down instead of hands up. Our fine: $" .. sum .. ". Hands up would have cost $" .. less) end
    vh.notify("Police: you gave yourself up. Fine: $" .. sum)
  end
  local cash                                      -- for the log: what the game itself takes, dead or arrested
  function A.measure(what) if not cash then cash = {what = what, sum = vh.cash() or 0} end end
  function A.measured()
    local c = cash
    cash = nil
    if c then vh.after(4000, function() log(string.format("the game's own price, %s: $%d in hand before, $%d after", c.what, c.sum, vh.cash() or 0)) end) end
  end

  -- ---------------------------------------------------------------- how to give up
  local hinted
  function A.hint(now, level, from, ped)          -- from: when this pursuit began
    if level > 2 or not from or hinted == from or now - from < 4000 or not H.officer(ped, 30) then return end
    hinted = from
    local told = tonumber(vh.store.get("hint.giveup", 0)) or 0
    if told >= 5 then return end
    vh.store.set("hint.giveup", told + 1)
    vh.notify("Police: give up! Gun away, out of the car, and stand still near an officer")
    if told > 0 or H.cfg().fines <= 0 then return end
    vh.notify("Police: hands up is the cheapest. Held down costs $" .. A.fine("held", level) .. " instead of $" .. A.fine("given", level) .. ", shot down $" .. A.fine("shot", level))
  end

  -- ---------------------------------------------------------------- an officer yourself
  local duty, dutyAt = {}, LONG
  vh.on("duty_force", function(_, v)
    if type(v) == "table" and type(v.ped) == "string" then dutyAt = vh.ticks(); duty[v.ped] = dutyAt end
  end)
  function A.shots(now) return now - dutyAt < 6000 end      -- shots now belong to that fight
  function A.gunman(key, now) return duty[key] ~= nil and now - duty[key] < 20000 end
  return A
end
