-- City jobs, the fire itself: several seats with a strength each, what feeds them, and what you hold against them. The calls are in firejob.lua.
--   seats      at most five. Each has a strength of 0 to 1 and one fire of the game (FIRE::START_SCRIPT_FIRE, as the menu's fire gun starts it).
--              It grows, and a strong one lights the next. Without flames it still glows: what is left like that comes back
--   weather    MISC::GET_RAIN_LEVEL and GET_WIND_SPEED. Nobody has measured the scale of the wind yet, so it is cut off at 12 and written to the log.
--              The game does not tell where the wind comes from: that is ours, a new direction every three hours, the same one as in Outdoors
--   kinds      a car (its battery lights it again, its tank gets hot), rubbish, dry grass, a power box (water only once the power is off), spilt fuel
--              (water spreads it, foam puts it out)
--   means      an extinguisher that runs empty; the hose of a fire engine near you, water or foam out of its tank; a hydrant fills the tank
--              (OBJECT::GET_CLOSEST_OBJECT_OF_TYPE, never seen working), without one the engine has a reserve, once. No water is drawn: no way is known
--   real water of a fire engine you sit in counts as before: when the game says that a seat is out, it has lost a third
--   heat       too near, or in the smoke: it costs health, never the last half of it. The clothes of the fire service keep it off
-- In testing: not seen in the game yet.

return function(vh, H)                           -- H: S, n, log(text), storm(), engine(): your fire engine near you, dressed(), say(who, text)
  local S, n = H.S, H.n
  local B = {}
  local LIGHT, OUT, COUNT = "FIRE::START_SCRIPT_FIRE", "FIRE::STOP_FIRE_IN_RANGE", "FIRE::GET_NUMBER_OF_FIRES_IN_RANGE"
  local POWDER, TANK, FOAM = 16, 80, 40          -- seconds each lasts
  local HOSE = 45                                -- metres of hose from the engine
  local GLOW = {25000, 45000}                    -- ms until an ember is a flame again
  local WINDS = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"}
  -- seats: metres across the lane and along it, seen from the middle; begin: how many burn at first; grow: a second; dry: rain and sun count
  -- more; water, foam, powder: how well it works
  local KINDS = {
    car = {name = "Burning car", seats = {{0, 2.0}, {0, 0}, {0, -2.1}, {2.6, 0.6}}, names = {"the engine", "the seats", "the boot", "the verge"}, begin = 1, grow = 0.008, water = 1, foam = 1.2, powder = 1.2},
    rubbish = {name = "Burning rubbish", seats = {{0, 0}, {1.6, 1.8}, {-0.4, 2.6}, {1.2, -2.0}}, begin = 2, grow = 0.007, water = 1, foam = 0.9, powder = 0.5},
    grass = {name = "Grass fire", seats = {{0, 0}, {1.0, 4.0}, {0.5, -4.0}, {2.0, 8.0}, {1.5, -8.0}}, begin = 2, grow = 0.011, dry = true, water = 1.2, foam = 0.8, powder = 0.35},
    power = {name = "Power box on fire", seats = {{0, 0}, {1.6, 1.4}, {1.2, -1.8}}, begin = 1, grow = 0.007, live = true, water = 1, foam = 1, powder = 1.2},
    fuel = {name = "Fuel fire", seats = {{0, 0}, {1.4, 2.2}, {-0.6, -2.4}, {1.8, -0.6}}, begin = 2, grow = 0.010, water = -0.5, foam = 1.4, powder = 0.8},
  }
  B.KINDS = KINDS
  local gear = {powder = 1, bottles = 2, tank = 1, foam = 1, reserve = true}      -- what is left; it lasts from call to call
  B.gear = gear
  local tool, agent                              -- "powder" or "hose" in your hand; "water" or "foam"
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function log(...) H.log("fire: " .. string.format(...)) end

  -- ---------------------------------------------------------------- the weather
  local said
  function B.weather()                           -- rain 0 to 1, wind 0 to 1, where the wind comes from (a number of WINDS)
    local rain, raw = tonumber((n("MISC::GET_RAIN_LEVEL"))) or 0, tonumber((n("MISC::GET_WIND_SPEED"))) or 0
    local wind = clamp(raw / 12, 0, 1)
    if H.storm() then wind = math.max(wind, 0.8) end
    if not said then said = true log("the game says rain %.2f, wind %.2f", rain, raw) end
    return clamp(rain, 0, 1), wind, (S.day() * 5 + S.hour() // 3 * 3) % 8 + 1
  end
  function B.windText() local _, wind, from = B.weather() return (wind > 0.6 and "Strong wind" or wind > 0.2 and "Wind" or "Light wind") .. " from the " .. WINDS[from] end
  function B.smoke(at, p)                        -- 1: you stand where the smoke goes; -1: the wind is in your back
    local _, _, from = B.weather()
    local a, d = math.rad((from - 1) * 45), math.max(0.1, S.far(at, p))
    return -(math.sin(a) * (p.x - at.x) + math.cos(a) * (p.y - at.y)) / d
  end

  -- ---------------------------------------------------------------- a fire
  -- O: strong (0.3 to 0.8, how far it is), foreign (it burns already and belongs to somebody else: we light nothing)
  function B.new(kind, at, degrees, o)
    o = o or {}
    local K, r = KINDS[kind], math.rad(degrees or 0)
    local f = {kind = kind, K = K, at = {x = at.x, y = at.y, z = at.z}, seats = {}, live = K.live == true, battery = kind == "car", foreign = o.foreign, most = 0, since = vh.ticks()}
    for i, q in ipairs(o.foreign and {{0, 0}} or K.seats) do
      f.seats[i] = {x = at.x + math.cos(r) * q[1] - math.sin(r) * q[2], y = at.y + math.sin(r) * q[1] + math.cos(r) * q[2], z = at.z, name = K.names and K.names[i], s = i <= K.begin and (o.strong or 0.5) or 0,
                    state = i <= K.begin and "fire" or "cold", lit = 0}
    end
    if o.tank then f.tank = {heat = 0.25, seat = f.seats[3]} end
    return f
  end
  local function burn(f, q, now)                 -- the game's own fire at this seat
    q.litAt, q.lit = now, q.lit + 1
    if not f.foreign or q.lit > 1 then n(LIGHT, {x = q.x, y = q.y, z = q.z}, 25.0, 0, 1.0, 0) end
  end
  local function count(q, r) return tonumber((n(COUNT, {x = q.x, y = q.y, z = q.z}, r))) or 0 end
  local function glow(f, q, now)                 -- no flames any more
    n(OUT, {x = q.x, y = q.y, z = q.z}, f.foreign and 12.0 or 1.8)
    q.s, q.state, q.wet, q.back = 0, "ember", 0, now + GLOW[1] + math.random() * (GLOW[2] - GLOW[1])
  end
  function B.light(f) for _, q in ipairs(f.seats) do if q.state == "fire" then burn(f, q, vh.ticks()) end end f.burning = true end
  function B.flames(f) local c, sum = 0, 0 for _, q in ipairs(f.seats) do if q.state == "fire" then c, sum = c + 1, sum + q.s end end return c, sum end
  function B.embers(f) local c = 0 for _, q in ipairs(f.seats) do if q.state == "ember" then c = c + 1 end end return c end
  function B.near(f, p)                          -- the nearest seat that burns
    local best, d
    for _, q in ipairs(f.seats) do if q.state == "fire" then local m = S.far(q, p) if not d or m < d then best, d = q, m end end end
    return best, d
  end
  -- One look, a few times a second. IN_ENGINE: you sit in a fire engine beside it, so what goes out was its water. Answers what happened, once:
  -- "jump" (another seat), "back" (an ember), "tank" (it went up)
  function B.tick(f, now, dt, here, inEngine)
    if not f.burning then return end
    local rain, wind = B.weather()
    local grow = f.K.grow * (1 + wind * (f.K.dry and 1.8 or 1)) * (rain > 0.2 and (f.K.dry and 0.25 or 0.45) or f.K.dry and 1.3 or 1)
    local news
    for i, q in ipairs(f.seats) do
      if q.state == "fire" then
        q.s = math.min(1, q.s + grow * dt)
        if now >= (q.look or 0) then
          q.look = now + 1000
          if now - (q.litAt or 0) > 4000 and count(q, f.foreign and 9.0 or 1.6) == 0 then      -- the game has put it out: rain, a wet road, or real water
            if S.far(q, here) < 60 then q.s = q.s - (inEngine and 0.34 or 0.12) end
            if q.s > 0.05 and q.lit < 20 then burn(f, q, now) elseif S.far(q, here) < 60 or q.lit >= 20 then
              glow(f, q, now)
              if inEngine then q.state = "out" end      -- so much water: nothing glows any more
            end
          end
        end
        local after = f.seats[i % #f.seats + 1]
        if q.state == "fire" and q.s > 0.85 and #f.seats > 1 then
          q.hot = (q.hot or 0) + dt * (1 + wind)
          if q.hot > 14 and after.state == "cold" then
            q.hot, after.state, after.s = 0, "fire", 0.25
            burn(f, after, now)
            news = "jump"
          end
        end
      elseif q.state == "ember" and now >= q.back then
        q.state, q.s, q.wet, f.again = "fire", 0.3, 0, (f.again or 0) + 1
        burn(f, q, now)
        news = "back"
      end
    end
    local battery = f.battery and f.seats[1]
    if battery and battery.state == "ember" and battery.back - now > 12000 then battery.back = now + 12000 end      -- a battery that is still connected lights it sooner
    local t = f.tank
    if t and not t.over then
      local q = t.seat
      t.heat = math.max(0, t.heat + dt * 0.012 * (q.state == "fire" and 1 + q.s or select(1, B.flames(f)) > 0 and 0.6 or -1.5))
      if t.heat <= 0.02 then t.over = "cold"
      elseif t.heat >= 1 then
        t.over, news = "up", "tank"
        for _, s in ipairs(f.seats) do if s.state ~= "fire" then s.state = "fire" burn(f, s, now) end s.s = 1 end
      end
    end
    f.most = math.max(f.most, (B.flames(f)))
    return news
  end
  -- Something reaches a seat, or its embers: how much, in seconds of work. WHAT: "water", "foam" or "powder"
  function B.hit(f, q, seconds, what)
    local by, now = f.K[what] or 1, vh.ticks()
    if what ~= "powder" and f.live then return "shock" end
    if f.tank and not f.tank.over and q == f.tank.seat and what ~= "powder" then f.tank.heat = f.tank.heat - 0.12 * seconds end
    if q.state == "ember" then
      if what == "powder" then return "glows" end      -- powder takes the flames, not the heat
      q.wet = (q.wet or 0) + seconds
      if q.wet >= 2 then q.state = "out" end
      return "wet"
    elseif q.state ~= "fire" then return f.tank and not f.tank.over and "cool" or nil end
    if by < 0 then                               -- water on fuel: it floats away and burns on
      q.s = math.min(1, q.s - by * 0.13 * seconds)
      f.wrong = (f.wrong or 0) + seconds
      if f.wrong > 3 then
        f.wrong = 0
        for _, s in ipairs(f.seats) do if s.state == "cold" or s.state == "out" then s.state, s.s = "fire", 0.3 burn(f, s, now) break end end
      end
      return "worse"
    end
    q.s = q.s - 0.14 * by * seconds
    if q.s <= 0 then glow(f, q, now) end
    return "less"
  end
  function B.stop(f)                             -- on every way out: nothing of ours burns on
    if not f or f.stopped then return end
    f.stopped = true
    if f.burning then
      for _, q in ipairs(f.seats) do n(OUT, {x = q.x, y = q.y, z = q.z}, 3.0) end
      n(OUT, {x = f.at.x, y = f.at.y, z = f.at.z}, 12.0)
    end
  end

  -- ---------------------------------------------------------------- what you hold
  function B.tool() return tool, agent end
  function B.take(what, with)
    tool, agent = what, what == "hose" and (with or "water") or nil
    if what == "powder" and gear.powder <= 0 and gear.bottles > 0 then gear.bottles, gear.powder = gear.bottles - 1, 1 end
  end
  function B.fill(all)                           -- a hydrant: water. All: at the station, everything
    gear.tank = 1
    if all then gear.powder, gear.bottles, gear.foam, gear.reserve = 1, 2, 1, true end
  end
  function B.reserve() if not gear.reserve then return false end gear.reserve = false gear.tank = math.min(1, gear.tank + 0.5) return true end
  function B.left()                              -- 0 to 1 of what is in your hand
    if tool == "powder" then return gear.powder elseif tool == "hose" then return agent == "foam" and gear.foam or gear.tank end
    return 0
  end
  function B.empty() return gear.powder <= 0 and gear.bottles == 0 and (not H.engine() or gear.tank <= 0 and gear.foam <= 0 and not gear.reserve) end
  function B.gearText()
    return string.format("Extinguishers: %d, water %d %%, foam %d %%", gear.bottles + (gear.powder > 0 and 1 or 0), math.floor(gear.tank * 100 + 0.5), math.floor(gear.foam * 100 + 0.5))
  end
  -- The seat you point at. It goes by how you stand: a step nearer, a step round it, and it is another one.
  function B.target(f, here, heading)
    local near, far = tool == "hose" and 2.0 or 1.0, tool == "hose" and 11.0 or 4.5
    local best, least
    for _, q in ipairs(f.seats) do
      if q.state == "fire" or q.state == "ember" or q == (f.tank and not f.tank.over and f.tank.seat) then
        local d = S.far(q, here)
        if d >= near and d <= far then
          local off = math.abs((math.atan(-(q.x - here.x), q.y - here.y) - heading + math.pi) % (2 * math.pi) - math.pi)
          local score = off + (q.state == "ember" and 0.25 or 0) + (q.state == "cold" and 0.4 or 0)
          if off < 0.9 and (not least or score < least) then best, least = q, score end
        end
      end
    end
    return best
  end
  -- You at work, a few times a second. Answers what came of it, and the seat: "less", "wet", "worse", "shock", "glows", "empty", "far" (the hose
  -- does not reach), "smoke" (less, because you stand in it); nil: nothing in front of you
  function B.fight(f, dt, here, heading)
    if not tool then return end
    if tool == "hose" then
      local engine = H.engine()
      if not engine or S.far(S.pos(engine), here) > HOSE then tool, agent = nil, nil return "far" end
    end
    local q = B.target(f, here, heading)
    if not q then return end
    local what = tool == "powder" and "powder" or agent
    if B.left() <= 0 then
      if tool == "powder" and gear.bottles > 0 then gear.bottles, gear.powder = gear.bottles - 1, 1 return "next", q end
      return "empty", q
    end
    if tool == "powder" then gear.powder = math.max(0, gear.powder - dt / POWDER)
    elseif agent == "foam" then gear.foam = math.max(0, gear.foam - dt / FOAM)
    else gear.tank = math.max(0, gear.tank - dt / TANK) end
    local smoke = B.smoke(f.at, here) > 0.5
    local came = B.hit(f, q, smoke and dt * 0.5 or dt, what)
    return came == "less" and smoke and "smoke" or came, q
  end

  -- ---------------------------------------------------------------- what it does to you
  local breath, hurtAt = 0, 0
  local function hurt(p, part)                   -- never the last half of your health
    local most, has = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", p) or 0
    local to = math.max(math.floor(most * 0.5), math.floor(has - most * part))
    if most > 0 and has > to then n("ENTITY::SET_ENTITY_HEALTH", p, to, nil, false, false) return true end
  end
  B.hurt = hurt
  function B.harm(f, now, dt, p, here)           -- answers "smoke" or "heat" when it hurt you just now
    local dressed, _, d = H.dressed(), B.near(f, here)
    local _, sum = B.flames(f)
    if dressed and n("FIRE::IS_ENTITY_ON_FIRE", p) == true then n("FIRE::STOP_ENTITY_FIRE", p, false, false) end
    if not d then breath = 0 return end
    local hot = d < (dressed and 1.4 or 2.8)
    local smoke = not dressed and sum > 0.6 and S.far(f.at, here) < 9 and B.smoke(f.at, here) > 0.4
    breath = (hot or smoke) and breath + dt or math.max(0, breath - dt * 2)
    if not (hot or smoke) or breath < 2 or now - hurtAt < 2000 then return end
    hurtAt = now
    hurt(p, dressed and 0.02 or 0.04)
    return hot and "heat" or "smoke"
  end

  -- ---------------------------------------------------------------- a hydrant near you
  local HYDRANTS = {"prop_am_firehydrant_01a", "prop_am_firehydrant_02a", "prop_am_firehydrant_04a", "prop_am_firehydrant_nm_02e", "prop_am_firehydrant_tw3_02f"}
  local turn, found, foundAt, told = 0, nil, nil, {}
  function B.hydrant(here)                       -- one kind a call, so the game is asked little; a place, or nil
    if found and S.far(foundAt, here) < 30 and S.far(found, here) < 45 then return found end
    found = nil
    turn = turn % #HYDRANTS + 1
    local key = vh.find_model(HYDRANTS[turn])
    if not key then return end
    -- place, metres, the model's key of 64 bits: the table of an older menu has it otherwise, then it refuses and the reserve must do
    local ok, thing = pcall(n, "OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", {x = here.x, y = here.y, z = here.z}, 40.0, key, false, false, false)
    if not told[turn] then told[turn] = true log("hydrant: asked for %s: %s", HYDRANTS[turn], ok and (thing and "one is near" or "none near") or "the menu cannot ask: " .. tostring(thing):sub(1, 90)) end
    if ok and thing and S.there(thing) then
      local at = S.pos(thing)
      if at and S.far(at, here) < 45 then found, foundAt = at, {x = here.x, y = here.y} return found end
    end
  end
  function B.forget() found, tool, agent, breath, said = nil, nil, nil, 0, nil end
  return B
end
