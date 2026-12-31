-- Car care, the life of a car: what it went through, its single parts, the workshops and the mechanic who comes in person.
--   history    each record of main.lua also counts crashes, services and starts, and keeps the last eight things that happened with the
--              distance at which they did. From it follows the worth, 0.3 to 1 of a new one. Other parts hear about it with
--              "car_life" {key, km, crashes, services, worth, model} when you get out, crash, or have something done; "car_life_ask" {key} asks
--   parts      brakes (distance and hard braking), oil (distance; old oil wears the engine half as fast again) and the battery (every start).
--              A flat battery needs three tries: VEHICLE::SET_VEHICLE_ENGINE_ON off for two seconds after you sit down. Worn brakes count
--              for the worth; that they brake worse is road.lua's, with a switch of its own
--   workshops  the 41 of Map markers ("place_find", kind "repair"). Their name decides how good and how dear they are, always the same
--   rain tyres hold on a wet road for as long as they are not bald, and wear a third faster
--   mechanic   City services is asked for one ("service_ask"). Nobody within a second, or nobody free: the work is done at once, as ever
--   identity   a car is known by its model. The game has no function that reads a number plate, only its kind (VEHICLE::
--              GET_VEHICLE_PLATE_TYPE): a switch, off, tells two cars of one model apart by it when it differs. Measured on 2026-12-25: four cars of one model all had kind 0, so it rarely helps

return function(vh, H)
  local n, cfg = H.n, H.cfg
  local F = {}
  local ID = "car-care"
  local PARTS = {"brakes", "oil", "battery"}
  local NEAR, FIND = 30, 60000                    -- m to a workshop; ms between two questions for them
  local JOBS = {                                  -- what a workshop does: id, text, price of an ordinary one, what it calls it, the parts
    {"oil", "Oil change", 60, "an oil change", {"oil"}},
    {"brakes", "New brake pads", 140, "new brake pads", {"brakes"}},
    {"battery", "New battery", 110, "a new battery", {"battery"}},
    {"tyres", "New tyres", 160, "new tyres", {"tyres"}},
    {"rain", "Rain tyres", 220, "rain tyres", {"tyres"}},
    {"all", "Everything, and the engine", 480, "a full service", {"oil", "brakes", "battery", "tyres", "wear"}},
  }
  local QUALITY = {                               -- factor of the price, what is left worn after the work
    {name = "cheap", price = .75, left = .15}, {name = "ordinary", price = 1, left = .05}, {name = "first-class", price = 1.35, left = 0},
  }
  local function clamp(v, a, b) return v < a and a or v > b and b or v end
  local function call(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end

  -- ---------------------------------------------------------------- the record
  function F.fill(r)                              -- records of an older version have none of these
    for _, p in ipairs(PARTS) do if type(r[p]) ~= "number" then r[p] = math.random() * 0.3 end end
    r.crashes, r.services, r.starts, r.seen = r.crashes or 0, r.services or 0, r.starts or 0, type(r.seen) == "table" and r.seen or {}
    return r
  end
  local function note(r, what)
    table.insert(r.seen, 1, {math.floor((r.km or 0) + 0.5), what})
    r.seen[9] = nil
  end
  F.note = note
  function F.worth(r)                             -- share of a new one
    local worn = 0.15 * (r.wear or 0) + 0.05 * (r.tyres or 0)
    for _, p in ipairs(PARTS) do worn = worn + 0.04 * (r[p] or 0) end
    return clamp(1 - worn - math.min(0.25, (r.km or 0) / 4000) - math.min(0.3, 0.05 * (r.crashes or 0)) + math.min(0.06, 0.01 * (r.services or 0)), 0.3, 1)
  end
  function F.tell(key, r, model)
    vh.emit("car_life", {key = key, km = r.km or 0, crashes = r.crashes or 0, services = r.services or 0, worth = F.worth(r), model = model})
  end
  vh.on("car_life_ask", function(_, v)
    local key = type(v) == "table" and v.key ~= nil and tostring(v.key)
    if key and H.cars[key] then F.tell(key, F.fill(H.cars[key])) end
  end)

  -- ---------------------------------------------------------------- driving
  local WORDS = {brakes = "the brakes squeal: they need new pads", oil = "the oil is old: the engine wears faster", battery = "the battery is weak"}
  function F.drive(c, km, brake, speed)           -- c: the car you drive, brake: how much slower than half a second ago
    if not cfg.parts then return end
    local r = c.rec
    r.brakes = clamp(r.brakes + km / 160 + (brake > 4 and 0.002 or 0), 0, 1)
    r.oil = clamp(r.oil + km / 110 * (speed > 38 and 1.5 or 1), 0, 1)
    c.word = c.word or {}
    for _, p in ipairs(PARTS) do
      if r[p] >= 0.85 and not c.word[p] then c.word[p] = true; H.say(WORDS[p]) elseif r[p] < 0.8 then c.word[p] = nil end
    end
  end
  function F.oil(r) return cfg.parts and r.oil >= 0.85 and 1.5 or 1 end
  function F.tyre(r) return r.rain and 1.33 or 1 end
  function F.start(c)                             -- you sit down at the wheel
    local r = c.rec
    r.starts = r.starts + 1
    if not cfg.parts then return end
    r.battery = clamp(r.battery + 0.006, 0, 1)
    if H.start(c) then return end                 -- road.lua has it turn over
    if r.battery >= 0.95 and c.speed < 1 and r.fuel > 0 then
      c.flat = vh.ticks() + 2000
      H.say("the battery is nearly flat, the engine takes a moment")
      vh.log("car-care: a flat battery, the engine is held off for two seconds (VEHICLE::SET_VEHICLE_ENGINE_ON)")
    end
  end
  function F.hold(c, now)                         -- each tick: the engine of a flat battery
    if not c.flat then return end
    if now < c.flat then n("VEHICLE::SET_VEHICLE_ENGINE_ON", c.car, false, true, false)
    else c.flat = nil; n("VEHICLE::SET_VEHICLE_ENGINE_ON", c.car, true, false, false) end
  end
  function F.crash(c)
    c.rec.crashes = c.rec.crashes + 1
    note(c.rec, "crash")
    F.tell(c.key, c.rec, c.model)
  end
  function F.served(c, what, left)
    left = left or 0
    c.rec.services = c.rec.services + 1
    c.rec.oil, c.rec.brakes, c.rec.battery = math.min(c.rec.oil, left), math.min(c.rec.brakes, left), math.min(c.rec.battery, left)
    note(c.rec, what)
    F.tell(c.key, c.rec, c.model)
  end

  -- ---------------------------------------------------------------- which car it is
  function F.key(car)
    local model = tostring(vh.model_key(car))
    if not cfg.plate then return model end
    local plate = call("VEHICLE::GET_VEHICLE_PLATE_TYPE", car)
    if not plate or plate == 0 then return model end
    local key = model .. "/" .. tostring(plate)
    if not H.cars[key] and H.cars[model] then local r = {} for k, v in pairs(H.cars[model]) do r[k] = v end r.seen = nil H.cars[key] = r end
    return key
  end
  function F.plate(car, when)                     -- for the log: does the kind of plate stay the same for one car?
    vh.log(string.format("car-care: plate type of %s when you %s: %s (VEHICLE::GET_VEHICLE_PLATE_TYPE)", tostring(vh.model_name(vh.model_key(car)) or "?"), when,
      tostring(call("VEHICLE::GET_VEHICLE_PLATE_TYPE", car))))
  end

  -- ---------------------------------------------------------------- workshops
  local shops, shopsAt, prompt, promptOf = {}, 0, nil, nil
  function F.quality(name)                        -- by the letters of its name, so it is always the same
    if name:find("Pay 'n' Spray", 1, true) or name:find("Salvage", 1, true) then return QUALITY[1] end
    local sum = 0
    for i = 1, #name do sum = (sum * 31 + name:byte(i)) % 1009 end
    return QUALITY[sum % 3 + 1]
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID .. ".shop" or type(v.list) ~= "table" then return end
    shops = {}
    for _, s in ipairs(v.list) do
      if type(s) == "table" and type(s.x) == "number" and type(s.y) == "number" then
        local name = tostring(s.name or "Workshop"):sub(1, 40)
        shops[#shops + 1] = {name = name, x = s.x, y = s.y, z = tonumber(s.ground), quality = F.quality(name)}
      end
    end
  end)
  function F.nearest()
    local c = H.cur()
    if not c or #shops == 0 then return end
    local p, best, far = H.pos(c.car), nil, nil
    for _, s in ipairs(shops) do
      local d = math.sqrt((s.x - p.x) ^ 2 + (s.y - p.y) ^ 2)
      if not far or d < far then best, far = s, d end
    end
    return best, far, p
  end
  local function price(job, s) return math.max(5, math.floor(H.price(job[3]) * s.quality.price / 5 + 0.5) * 5) end      -- H.price: the price level of the page
  -- What a workshop put right that is also written down as a fault where your cars are kept (Market apps). Only the tyres: a tired engine or a
  -- bent frame is more than an oil change, and costs what it costs there.
  function F.fixed(key, faults, sum) vh.emit("car_fixed", {from = ID, key = tostring(key), faults = faults, sum = sum}) end
  function F.work(id, s)                          -- the work itself: paid, then done
    local c, job = H.cur(), nil
    for _, j in ipairs(JOBS) do if j[1] == id then job = j end end
    if not c or not job then return end
    if not H.still() then return vh.notify("Car care: stop the car first") end
    if not H.pay(price(job, s), job[4]) then return end
    for _, p in ipairs(job[5]) do c.rec[p] = math.min(c.rec[p] or 0, s.quality.left) end
    if id == "rain" then c.rec.rain = true elseif id == "tyres" then c.rec.rain = nil end
    if id == "tyres" or id == "rain" or id == "all" then for wheel = 0, 5 do call("VEHICLE::SET_VEHICLE_TYRE_FIXED", c.car, wheel) end end
    if id == "all" then n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c.car, 1.0); H.drivable(); H.fixed(c.car) end
    c.rec.services = c.rec.services + 1
    note(c.rec, job[1])
    H.undo(c.car); H.keep()
    F.tell(c.key, c.rec, c.model)
    if id == "tyres" or id == "rain" or id == "all" then F.fixed(c.key, {"tyres"}, price(job, s)) end
    vh.log(string.format("car-care: %s at %s (%s), worth %d %%", job[4], s.name, s.quality.name, math.floor(F.worth(c.rec) * 100 + 0.5)))
    vh.notify("Car care: " .. job[4] .. " at " .. s.name .. " ($" .. price(job, s) .. ")")
  end
  local function state(c)                         -- for the window: how worn each part is, what the car is worth, what was done last
    local out = {}
    if (c.model or "") ~= "" then out[1] = {"Your car", (c.model:gsub("^%l", string.upper))} end
    for _, p in ipairs({{"tyres", "Tyres"}, {"brakes", "Brakes"}, {"oil", "Oil"}, {"battery", "Battery"}, {"wear", "Engine"}}) do
      local worn = clamp(c.rec[p[1]] or 0, 0, 1)
      out[#out + 1] = {kind = "bar", text = p[2], value = 1 - worn, tone = worn >= .85 and "bad" or worn >= .6 and "warn" or nil}
    end
    out[#out + 1] = {"Worth of a new one", math.floor(F.worth(c.rec) * 100 + 0.5) .. " %"}
    if #c.rec.seen > 0 then out[#out + 1] = {"Last done", F.seen(c.rec)} end
    return out
  end
  local function ask(s)
    local c = H.cur()
    if not c or not vh.has("decide") then return end
    local options = {}
    for i, j in ipairs(JOBS) do
      local worn = 0
      for _, p in ipairs(j[5]) do worn = math.max(worn, c.rec[p] or 0) end
      local new = worn <= s.quality.left + 0.01 and not (j[1] == "rain" and not c.rec.rain) and not (j[1] == "tyres" and c.rec.rain)
      options[i] = {id = j[1], short = j[2], sub = worn > 0 and string.format("%d %% worn", math.floor(worn * 100 + 0.5)) or nil, text = j[2] .. (worn > 0 and string.format(", %d %% worn", math.floor(worn * 100 + 0.5)) or ""), right = "$" .. price(j, s), why = new and "As good as this workshop makes it" or nil}
    end
    H.W.decide{window = {look = "counter", icon = "gear", sub = "Workshop", facts = state(c)}, title = s.name, text = s.quality.name == "cheap" and "Quick and cheap work. Parts are not quite new afterwards." or s.quality.name == "first-class" and "First-class work, and it has its price." or "Honest work for an honest price.",
      options = options, confirm = "Do it", cancel = "Not now", seconds = 60, on_answer = function(id) if id then F.work(id, s) end end}
  end
  function F.ask() local s, d = F.nearest() if s and d <= NEAR then ask(s) else vh.notify("Car care: drive to a workshop first") end end
  function F.near(c, now, speed, taken)           -- twice a second: one key at a workshop; taken: the pump has it
    if cfg.wear and now >= shopsAt and vh.better and vh.better.running("map-markers") then
      shopsAt = now + FIND
      vh.emit("place_find", {["for"] = ID .. ".shop", kinds = {"repair"}, from = 0, to = 5000, most = 12})
    end
    local s, d = F.nearest()
    local here = cfg.wear and not taken and s and d <= NEAR and speed < 3 and s or nil
    if here ~= promptOf then
      if prompt then vh.note_close(prompt) end
      promptOf, prompt = here, here and vh.prompt{text = "Have something done here", on_use = function() ask(here) end} or nil
    end
  end
  function F.wait(now) shopsAt = math.max(shopsAt, now + 6000) end        -- the fuel stations are asked for just now: one question at a time

  -- ---------------------------------------------------------------- the mechanic in person
  local help, count                               -- help: {id, state, at, since, done, told}
  local function away(why)
    if not help then return end
    vh.emit("service_done", {id = help.id})
    vh.cancel(help.timer)
    vh.task_line("car-care")
    if why then vh.log("car-care: the mechanic, " .. why) end
    help = nil
  end
  local function finish(why) local h = help away(why) if h then h.done(h.c) end end
  vh.on("service_state", function(_, v)
    if not help or type(v) ~= "table" or v.id ~= help.id then return end
    help.state = v.state
    if v.state == "none" then finish("nobody: " .. tostring(v.text or "nobody is free"))
    elseif v.state == "working" then help.at = vh.ticks()
    elseif v.state == "gone" then finish("they are gone") end
  end)
  -- true: somebody comes, done(car) when the work is over; false: do it now. o: for the car you got out of: {c, kind, price, coming, here, works}
  function F.helper(done, o)
    o = o or {kind = "mechanic", price = H.price(H.SERVICE), coming = "A mechanic is on the way", here = "The mechanic is here", works = "The mechanic looks into the engine bay"}
    local c = o.c or H.cur()
    if help then vh.notify("Car care: the mechanic is on the way already"); return true end
    if not c or not cfg.person or not (vh.better and vh.better.running("city-services")) then return false end
    local at = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", c.car, {x = 0.0, y = 3.2, z = 0.0})
    if not at then return false end
    count = (count or 0) + 1
    help = {id = "car-care-" .. count .. "-" .. vh.ticks(), since = vh.ticks(), state = "asked", done = done, c = c, car = c.car}
    help.timer = vh.every(500, function()
      local now, h = vh.ticks(), help
      if not h then return end
      if not n("ENTITY::DOES_ENTITY_EXIST", h.car) then return away("the car is gone") end
      local me = H.me()
      local p = me and H.pos(me)
      local q = H.pos(h.car)
      if p and math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) > 80 then vh.notify("Car care: you left, the mechanic drives home") return away("you left") end
      if h.state == "asked" and now - h.since > 1000 then return finish("nobody answers") end
      if (n("ENTITY::GET_ENTITY_SPEED", h.car) or 0) > 3 then vh.notify("Car care: you drive off, the mechanic drives home") return away("the car drives") end
      if h.at and now - h.at > 9000 then return finish("done") end
      if now - h.since > 240000 then return finish("too late: it is done without them") end
      vh.task_line("car-care", {left = h.at and o.works or h.state == "here" and o.here or o.coming, mid = "Stay with the car",
        right = "$" .. o.price, progress = h.at and clamp((now - h.at) / 9000, 0, 1) or nil})
    end)
    vh.emit("service_ask", {id = help.id, from = ID, kind = o.kind, at = {x = at.x, y = at.y, z = at.z}, text = o.kind == "tow" and "Tow truck" or "Mechanic"})
    return true
  end
  function F.helping() return help ~= nil end
  function F.text()
    if not help then return "nobody" end
    return help.at and "at work" or help.state == "here" and "is here" or "on the way"
  end

  -- ---------------------------------------------------------------- the end
  function F.leave()                              -- you got out
    if prompt then vh.note_close(prompt) end
    prompt, promptOf = nil, nil
  end
  function F.stop() F.leave() away() end

  local HAPPENED = {crash = "crash", service = "roadside service", oil = "oil change", brakes = "brake pads", battery = "battery", tyres = "tyres", rain = "rain tyres", all = "full service", storm = "storm damage"}
  function F.seen(r)
    local out = {}
    for i = 1, math.min(3, #r.seen) do out[i] = HAPPENED[r.seen[i][2]] or tostring(r.seen[i][2]) end
    return #out > 0 and table.concat(out, ", ") or "nothing yet"
  end
  return F
end
