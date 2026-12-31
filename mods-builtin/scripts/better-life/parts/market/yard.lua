-- Market apps, the cars you own. Each stands where you left it, over nights, saves and loads; there is no garage and nobody brings one.
--   the papers     kept in the store: model, parts (the paint is one of them), state, miles, faults, and "at", the place it stands
--   in the world   made out of sight when you come near, at its place, and given back when you are far away: a place it never leaves by
--                  itself. The nearest three at a time. Something stands there: it waits a little, then stands as near as there is room
--   "pick"         a car you have not fetched yet: where it waits for you, {kind = "dealer", "seller", "auction", "repair" or "police", name, x, y, z}
--   Y.lives(car)   the one place that knows where a car lives. A bring service or the game's own garages would go in there and in Y.move
-- lost.lua: pick-up places, thefts, the recovery. show.lua: a car that somebody shows you. Everything is made from a timer, nothing in a mission.

return function(vh, H)
  local Y = {}
  local S, n = H.S, H.n
  local SPAWNS = "Your cars cannot be put on the road. Is SETTINGS > Labs > experimental spawning ON?"
  local BAY = 2.3                                -- metres between your parked car and the next one: a car park has narrow bays
  local SIDE, NEAR, SMALL, AWAY, MOST = 2.6, 150, 90, 350, 3      -- metres: from the lane to the side; made when you are this near; beyond
                                                 -- SMALL nobody sees it appear; given back; cars of yours at the same time
  local cars = vh.store.get("cars", {})          -- {id, model, name, state, miles, faults, parts, at, pick, ready, loan, lot, wreck, stolen, sunk, eyes, paid}
  if type(cars) ~= "table" then cars = {} end
  Y.cars = cars
  local live = {}                                -- {e, key, kind = "mine", car, base, last, was, ...}: those that stand in the world now
  local making, fresh = false, vh.ticks() + 8000 -- fresh: the world has just come up, nobody sees anything appear
  local savedAt, noSpawn, saidSpawn = 0, -1e9, false
  local let = {}                                 -- id -> {e, key}: one that was given back to the game and may still stand there
  local waits = {}                               -- id -> {n, fell, said}: why one does not stand there yet
  local free = H.free                            -- free.lua: does something stand there already
  local beside = H.stand                         -- stand.lua: upright beside the road
  local dirty = true

  local function save() vh.store.set("cars", cars); savedAt = vh.ticks(); dirty = true end
  Y.save = save
  function Y.byId(id) for i, c in ipairs(cars) do if c.id == id then return c, i end end end
  -- What a car goes through while it is yours, from Car care ("car_life"). That part knows a car by its model only, so what it had counted
  -- before you bought this one is asked for once and taken off. Without Car care nothing comes, and nothing changes.
  local asked = {}                               -- model key -> {car, till}
  local LIFE = {"km", "crashes", "services"}
  vh.on("car_life", function(_, v)
    if type(v) ~= "table" or v.key == nil then return end
    local key = tostring(v.key):match("^[^/]+")
    local a, now = asked[key], {}
    asked[key] = nil
    for _, k in ipairs(LIFE) do now[k] = math.max(0, tonumber(v[k]) or 0) end
    local car = a and vh.ticks() <= a.till and a.car or Y.byKey(key)
    if not car then return end
    if a and car == a.car or not car.life then car.life = {km = 0, crashes = 0, services = 0, before = now}; return save() end
    for _, k in ipairs(LIFE) do car.life[k] = math.max(0, now[k] - (car.life.before and car.life.before[k] or 0)) end
    H.log("%s: %d km, %d crashes, %d services since it is yours", car.model, car.life.km // 1, car.life.crashes // 1, car.life.services // 1)
    save()
  end)
  -- What a car of yours is like, for Car care ("car_owned"), which knows it by its model. why: "bought", "fixed" or "found"; what is hidden stays so.
  function Y.passOn(car, why, fuel)
    local key, faults = vh.find_model(car.model), {}
    if not key then return end
    for _, id in ipairs(car.faults or {}) do if not (car.hidden and car.hidden[id]) then faults[#faults + 1] = id end end
    vh.emit("car_owned", {from = "market", key = tostring(key), model = car.model, state = math.floor(car.state or 100), miles = math.floor(car.miles or 0), faults = faults, fuel = fuel, why = why})
  end
  local function fuelOf(car, key)                -- how full it is when you get it: a new one nearly, a used one as the seller left it
    local me = S.me()
    local e = me and S.car(me)
    if e and vh.has("model_key") and vh.model_key(e) == key then return nil end      -- you sit in it: it has what it has
    if (car.miles or 0) < 100 and (car.state or 100) >= 95 then return 0.9 end
    local leaks = false
    for _, id in ipairs(car.faults or {}) do leaks = leaks or id == "tank" end
    return (0.2 + 0.5 * H.dice((tonumber(car.id) or 1) * 613)()) * (leaks and 0.5 or 1)
  end
  function Y.add(car)                            -- a car that is paid for; the same one never twice
    if Y.byId(car.id) then return end
    cars[#cars + 1] = car
    car.who = car.who or H.who()
    car.life = {km = 0, crashes = 0, services = 0}
    if not car.at and not car.pick then car.pick = {kind = "dealer"} end
    save()
    local key = vh.find_model(car.model)
    if key then Y.passOn(car, "bought", fuelOf(car, key)) end      -- first that, then what it has counted: from now on it begins at nothing
    if key then asked[tostring(key)] = {car = car, till = vh.ticks() + 3000}; vh.emit("car_life_ask", {key = tostring(key)}) end
    return car
  end
  -- A workshop of Car care was at work on the car you sit in: what it put right is right here as well, and counts as money put into it.
  vh.on("car_fixed", function(_, v)
    if type(v) ~= "table" or type(v.faults) ~= "table" then return end
    local car, done = Y.byKey(tostring(v.key):match("^[^/]+")), 0
    if not car then return end
    for _, id in ipairs(v.faults) do if Y.mend(car, id) then done = done + 1 end end
    if done == 0 then return end
    car.spent = (car.spent or 0) + math.max(0, math.floor(tonumber(v.sum) or 0))
    H.log("%s: %d faults put right by a workshop", car.model, done)
    save()
  end)
  function Y.mend(car, id)                       -- one fault less. True when it had it
    for i, f in ipairs(car.faults or {}) do
      if f == id then
        table.remove(car.faults, i)
        if #car.faults == 0 then car.faults = nil end
        if car.hidden then car.hidden[id] = nil if not next(car.hidden) then car.hidden = nil end end
        return true
      end
    end
    return false
  end
  function Y.newId() local v = (tonumber(vh.store.get("no", 0)) or 0) + 1; vh.store.set("no", v); return v end
  local function of(car) for i, o in ipairs(live) do if o.car == car then return o, i end end end
  Y.of = of
  function Y.stands(car) return of(car) ~= nil end      -- is it made now
  function Y.near(car) local o, p = of(car), S.me() return o ~= nil and p ~= nil and S.far(S.pos(o.e), S.pos(p)) < 60 end
  function Y.inside()                            -- the car you sit in, when it is yours or shown to you; and the car itself
    local p = S.me()
    local v = p and S.car(p)
    if not v then return end
    for _, o in ipairs(live) do if o.e == v then return o, v end end
    local shown = Y.out and Y.out()
    return shown and shown.e == v and shown or nil, v
  end
  function Y.byKey(key)                          -- which of yours is meant by a model: the one you sit in, else one that stands near
    local o = Y.inside()
    if o and o.kind == "mine" and tostring(o.key) == key then return o.car end
    for _, l in ipairs(live) do if tostring(l.key) == key then return l.car end end
  end

  -- ---------------------------------------------------------------- places
  local function road(p, most)
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z})
    if not r or S.far(r, p) > most then return end
    local h = math.rad(degrees or 0)
    return {x = r.x + math.cos(h) * SIDE, y = r.y + math.sin(h) * SIDE, z = r.z}, h
  end
  Y.road = road
  -- A free piece of road between two distances, out of sight if there is one. Without any: was there a road at all? First only where we
  -- can tell for sure that nothing stands there (free.lua).
  local function spot(p, near, far)
    local found = {}
    for _, d in ipairs({(near + far) / 2, far, near}) do
      for k = 0, 11 do
        local a = k * math.pi / 6
        local r, h = road({x = p.x - math.sin(a) * d, y = p.y + math.cos(a) * d, z = p.z}, 60)
        local away = r and S.far(r, p)
        if away and away > near * 0.4 and away < far * 1.6 and math.abs(r.z - p.z) < 25 then
          local s = math.abs(away - (near + far) / 2) + (S.seen(r) and 40 or 0)
          found[#found + 1] = {at = r, h = h, s = s, i = #found}
        end
      end
    end
    table.sort(found, function(a, b) if a.s ~= b.s then return a.s < b.s end return a.i < b.i end)
    for _, sure in ipairs({true, false}) do
      for _, f in ipairs(found) do if free.at(f.at, sure) then return f.at, f.h end end
    end
    return nil, #found > 0 and "Every place near you is taken. Go on a little and try again" or "There is no road close enough"
  end
  Y.spot = spot

  -- ---------------------------------------------------------------- making one
  local function health(e)                       -- body and engine as shares of what this car had when it was new
    return n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e) or 0, n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e) or 0
  end
  local function fit(e, wanted)                  -- the parts it had: first what does not belong goes, for parts can exclude each other
    local want, has, lost = {}, {}, 0
    for _, id in ipairs(wanted) do want[id] = true end
    for _, id in ipairs(vh.vehicle_parts(e) or {}) do has[id] = true; if not want[id] then vh.remove_part(e, id) end end
    for _, id in ipairs(wanted) do if not has[id] and not vh.add_part(e, id) then lost = lost + 1 end end
    if lost > 0 then H.log("%d parts could not be put on again", lost) end
  end
  local PAINTS = {"paint1_colour", "paint2_colour", "paint3_colour"}
  function Y.paintOf(e)                          -- the paints of the car you sit in, as parts; nothing when they cannot be read
    local list = {}
    for _, name in ipairs(PAINTS) do
      local key = vh.joaat(name)
      local ok, id = pcall(n, "_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", e, key)
      id = ok and math.tointeger(id) or 0
      if id ~= 0 and id ~= -1 and id ~= key then list[#list + 1] = id end
    end
    return list
  end
  local function faulty(car, id) for _, f in ipairs(car.faults or {}) do if f == id then return true end end return false end
  function Y.make(car, at, h)
    local key = S.model(car.model)
    if not key then return nil, "This game does not know that car" end
    local e = vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, h)
    if not e or e == 0 then return nil, "No car came. Is SETTINGS > Labs > experimental spawning ON?" end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", e, true, 0, false)
    if car.parts then fit(e, car.parts) end
    for _, id in ipairs(car.paint or {}) do vh.add_part(e, id) end
    local body, engine = health(e)
    local s = H.clamp((car.state or 100) / 100, 0.05, 1)
    if s < 0.98 then
      n("VEHICLE::SET_VEHICLE_BODY_HEALTH", e, body * math.max(0.3, s))
      n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", e, (1 - s) * 0.8)
    end
    if s < 0.98 or faulty(car, "engine") then S.engine(e, engine * math.max(0.42, s * (faulty(car, "engine") and 0.55 or 1))) end
    local ok, ms = pcall(n, "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", e)
    H.log("%s made, %.0f mph as the game reckons, %s parts", car.model, (ok and tonumber(ms) or 0) * 2.237, car.parts and #car.parts or "its own")
    return e, key
  end
  local function readParts(o)
    if not S.there(o.e) then return end
    local list, whole = vh.vehicle_parts(o.e)
    if type(list) == "table" and whole and #list > 0 then o.car.parts, o.car.paint = list, nil end
  end
  local function readHealth(o)
    local body, engine = health(o.e)
    local c = o.car
    if o.body then
      local down = math.max(o.body - body, o.engine - engine) / math.max(o.fullBody, 0.001) * 100
      if down > 0.5 then c.state = math.max(5, c.state - down)
      elseif body > o.body + 0.05 * o.fullBody and body > 0.97 * o.fullBody then c.state = 100 end      -- a workshop of the game was at work
    end
    o.body, o.engine = body, engine
  end
  Y.health, Y.readParts, Y.readHealth = health, readParts, readHealth
  function Y.measure(o)                          -- what this one had when it was whole
    local body, engine = health(o.e)
    o.body, o.engine, o.fullBody = body, engine, math.max(0.001, body / math.max(0.3, H.clamp((o.car.state or 100) / 100, 0.05, 1)))
  end

  -- ---------------------------------------------------------------- where a car lives
  -- "you" at the wheel, "parked", "pickup", "coming" (not ready yet), "auction", "wreck", "stolen" (you know of it), "none" (its place is
  -- still looked for); and the place, when it has one. A theft you have not found yet does not show: its place is the last one you know.
  function Y.lives(car)
    if car.lot then return "auction" end
    if car.stolen and car.stolen.seen then return "stolen" end
    if car.wreck then return "wreck" end
    local o, p = of(car), S.me()
    if o and p and S.car(p) == o.e then return "you", S.pos(o.e) end
    if car.pick then
      if (car.ready or 0) > H.live() then return "coming", car.pick.x and car.pick or nil end
      if car.at or car.pick.x then return "pickup", car.at or car.pick end
      return "none"
    end
    if car.at then return "parked", car.at end
    return "none"
  end
  function Y.where(car)                          -- the same in words, for the papers: the part of town and no more
    local how, at = Y.lives(car)
    local name = car.pick and car.pick.name
    if how == "auction" then return "at the auction house" elseif how == "stolen" then return car.stolen.told and "stolen, the police look for it" or "stolen" elseif how == "wreck" then return "a wreck"
    elseif how == "you" then return "you sit in it" elseif how == "none" then return "its place comes in a moment"
    elseif how == "coming" then return "ready in " .. H.time(car.ready - H.live()) .. (name and ", " .. name or "")
    elseif how == "pickup" then return "waits for you, " .. (name and name .. ", " or "") .. S.area(at) end
    return (car.towed and "towed to the car park " .. tostring(car.towed.name) .. ", " or car.sunk and "in the water, " or "last parked in ") .. S.area(at)
  end
  local function drop(o)                         -- out of the world: away when nobody looks, or yours as long as you sit in it
    for i, l in ipairs(live) do if l == o then table.remove(live, i) break end end
    if o.prompt then vh.note_close(o.prompt) o.prompt = nil end
    if S.there(o.e) then
      n("ENTITY::FREEZE_ENTITY_POSITION", o.e, false)
      vh.release(o.e)
      if not o.dead then let[o.car.id] = {e = o.e, key = o.key} end
    end
  end
  local function place(o)                        -- it stands here from now on
    local c, p = o.car, S.pos(o.e)
    c.at = {x = p.x, y = p.y, z = p.z, h = n("ENTITY::GET_ENTITY_HEADING", o.e) or 0}
    c.pick, c.ready = nil, nil
    o.base = {x = p.x, y = p.y, z = p.z}
    c.sunk = (tonumber((n("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", o.e))) or 0) > 0.6 or nil
  end
  -- The menu takes a picture of a car of yours when you walk away from it, if you want that. It has to know which one this is: a word that no
  -- other car has, in no other save either, so not the number, which begins at 1 in each.
  function Y.meant(o)
    if o.meant or not vh.has("car_mine") then return end
    o.meant = true
    local c = o.car
    if not c.mark then c.mark = string.format("%s-%x-%x", tostring(c.id), os.time(), vh.ticks()) save() end
    vh.car_mine(o.e, c.mark)
  end
  function Y.picture(c) return c.mark and vh.has("car_picture") and vh.car_picture(c.mark) or nil end      -- its very own one, else nil
  function Y.putAway(o, why)
    if S.alive(o.e) and not o.dead then
      if o.was then place(o) end
      readParts(o)
      readHealth(o)
    end
    drop(o)
    save()
    H.log("%s given back: %s", o.car.model, why)
  end
  function Y.move(car, pick, seconds)            -- it is taken somewhere else: to a workshop, to the police. The only way a car moves without you
    local o = of(car)
    if o then o.was = nil Y.putAway(o, "taken away") end
    car.at, car.sunk, car.stolen, car.towed, car.pick = nil, nil, nil, nil, pick
    car.ready = seconds and H.live() + seconds or nil
    waits[car.id], let[car.id] = nil, nil
    save()
  end

  -- ---------------------------------------------------------------- in the world
  -- Set down once the ground is there, then looked at once more: the log says how far it stands from where it was left.
  local function measured(o, at, how)
    vh.after(1000, function()
      if not of(o.car) or not S.there(o.e) then return end
      local p = S.pos(o.e)
      local turned = math.abs(math.deg(((n("ENTITY::GET_ENTITY_HEADING", o.e) or 0) - (at.h or 0) + math.pi) % (2 * math.pi) - math.pi))
      if not o.was then o.base = {x = p.x, y = p.y, z = p.z} end
      o.set = true
      H.log("your %s stands: %.1f m from where it was left, %.1f m in height, %.0f degrees turned, %s, %d of yours here", o.car.model, S.far(p, at), p.z - at.z, turned, how, #live)
      if not o.car.parts then readParts(o) save() end
    end)
  end
  local function settle(o, at, how)
    local waited = 0
    local function ground()
      if not of(o.car) or not S.there(o.e) then return end
      waited = waited + 1
      if waited <= 16 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", o.e) == false then return vh.after(250, ground) end
      n("ENTITY::FREEZE_ENTITY_POSITION", o.e, false)
      if S.car(S.me()) ~= o.e then
        n("ENTITY::SET_ENTITY_COORDS", o.e, {x = at.x, y = at.y, z = at.z + 0.2}, false, false, false, false, -1.0)
        n("ENTITY::SET_ENTITY_HEADING", o.e, at.h or 0)
        n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", o.e, true, 0, false)
      end
      measured(o, at, how)
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", o.e, true)
    ground()
  end
  -- Towed for standing in the road (City traffic, "car_towed"): it stays locked until that is paid, also when it was gone in between.
  local function locked(o)
    local c = o.car
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", o.e, 2)
    o.prompt = vh.prompt{text = "Get your car back", price = "$" .. c.towed.fee, entity = o.e, radius = 5, on_use = function()
      local ok, why = vh.cash_take(c.towed.fee, "A towed car")
      if not ok then return H.note("Forecourt", "Not paid: " .. tostring(why), "error") end
      vh.emit("expense", {from = "market", what = "a towed car", sum = c.towed.fee, t = S.minute()})
      c.towed = nil
      if o.prompt then vh.note_close(o.prompt) o.prompt = nil end
      n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", o.e, 1)
      H.note("Forecourt", "Your " .. c.name .. " is yours again")
      save()
    end}
  end
  local function standsAt(key, at)               -- one of yours of that model, right there
    for _, o in ipairs(live) do if tostring(o.key) == tostring(key) and S.there(o.e) and S.far(S.pos(o.e), at) < 25 then return o end end
  end
  vh.on("car_towed", function(_, v)
    if type(v) ~= "table" or v.key == nil or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) then return end
    local o = standsAt(v.key, v.at)
    if not o then return end
    o.car.towed = not v.paid and {fee = math.max(0, math.floor(tonumber(v.fee) or 0)), name = tostring(v.name or "nearby"):sub(1, 40)} or nil
    place(o)
    H.log("%s %s", o.car.model, v.paid and "is paid for again" or "was towed, $" .. o.car.towed.fee)
    save()
  end)
  -- Handed over for good (a lost race for cars): it is on nobody's list any more. What is still open for it stays yours to pay.
  vh.on("car_lost", function(_, v)
    if type(v) ~= "table" or v.key == nil or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) then return end
    local o = standsAt(v.key, v.at)
    if not o then return end
    local c = o.car
    H.lost.gaveAway(c, tostring(v.to or "somebody"):sub(1, 24))
  end)
  local function begin(c, at, how, road, h)      -- road: beside that point of a road, for a car that waits to be fetched
    making = true
    vh.after(0, function()
      making = false
      if H.closed() or of(c) or not Y.byId(c.id) or c.stolen or c.lot or c.held then return end
      local e, key = Y.make(c, at, at.h or 0)
      if not e then
        noSpawn = vh.ticks()
        if not saidSpawn then saidSpawn = true H.note("Forecourt", vh.has("spawn_vehicle") and S.model(c.model) and SPAWNS or key, "error") end
        return
      end
      local o = {e = e, key = key, kind = "mine", car = c, since = vh.ticks(), last = S.pos(e), base = {x = at.x, y = at.y, z = at.z}}
      Y.measure(o)
      live[#live + 1] = o
      if c.towed then locked(o) end
      waits[c.id] = {n = 0, fell = waits[c.id] and waits[c.id].fell or 0}
      if not road then return settle(o, at, how) end
      beside(e, road, h, function(ok)
        if not ok or not of(c) then return end
        if not o.was then
          local pick, ready = c.pick, c.ready
          place(o)
          c.pick, c.ready = pick, ready
          save()
        end
        measured(o, c.at or at, how)
      end, free)
    end)
  end
  local function said(c, key, text) local w = waits[c.id] if w.said ~= key then w.said = key H.note("Forecourt", text) end end
  local function hidden(at, d) return d > SMALL or vh.ticks() < fresh or not S.seen(at) end      -- nobody sees it appear there
  -- You come back before the game has cleared the old one away: that one is yours again. Until 2026-12-26 a second one was made beside it,
  -- because "something stands there".
  local function again(c, at)
    local l = let[c.id]
    if not l then return false end
    if not S.there(l.e) or not S.alive(l.e) or vh.has("model_key") and l.key and vh.model_key(l.e) ~= l.key then let[c.id] = nil return false end
    local p = S.pos(l.e)
    if S.far(p, at) > 10 or not vh.has("take_back") then return false end
    let[c.id] = nil
    if vh.take_back(l.e) ~= true then return false end
    local o = {e = l.e, key = l.key, kind = "mine", car = c, since = vh.ticks(), last = p, base = {x = p.x, y = p.y, z = p.z}, set = true}
    Y.measure(o)
    live[#live + 1] = o
    if c.towed then locked(o) end
    waits[c.id] = nil
    H.log("your %s still stood there: taken back, %.1f m from its place", c.model, S.far(p, at))
    return true
  end
  local function try(c, at, d, p)                -- true: it is being made
    if again(c, at) then return true end
    local w = waits[c.id] or {n = 0, fell = 0}
    waits[c.id] = w
    if w.fell >= 3 or d < 4 or not hidden(at, d) then return false end
    if d > 40 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", {x = at.x, y = at.y, z = at.z}) == false then return false end
    if not c.at then                             -- never fetched: beside the road at the place where it waits
      local r, degrees = vh.road_near({x = at.x, y = at.y, z = at.z})
      local h, q, road = math.rad(degrees or 0), nil, nil
      if r and S.far(r, at) < 200 then q, h, road = free.near(r, h, 4.5, 40) end
      if not q then
        w.n = w.n + 1
        if w.n > 30 then H.log("%s: no room at %s, another place", c.model, tostring(at.name)) c.pick = {kind = "road", was = c.pick.kind} w.n = 0 save() end
        return false
      end
      if not hidden(q, S.far(q, p)) then return false end
      begin(c, {x = q.x, y = q.y, z = q.z, h = h}, "waiting for you at " .. tostring(at.name or "the road"), road, h)
      return true
    end
    if free.at(at, false, BAY) then begin(c, at, "at its place") return true end
    w.n = w.n + 1
    if w.n < 20 then return false end            -- something stands there: perhaps it drives on
    local q, why = free.line(at, at.h or 0, 21)
    local h = at.h or 0
    if not q then
      local r, degrees = vh.road_near({x = at.x, y = at.y, z = at.z})
      if r and S.far(r, at) < 60 then local lane q, h, lane, why = free.near(r, math.rad(degrees or 0), SIDE, 40) end
    end
    if not q then
      if w.said ~= "full" then H.log("%s: %s", c.model, tostring(why)) end
      said(c, "full", "Something stands where your " .. c.name .. " was. It is there again as soon as there is room")
      return false
    end
    if not hidden(q, S.far(q, p)) then return false end
    H.note("Forecourt", "Somebody took the place of your " .. c.name .. ". It stands " .. H.dist(math.max(1, S.far(q, at))) .. " further on")
    c.at = {x = q.x, y = q.y, z = q.z, h = h}
    save()
    begin(c, c.at, "beside its place")
    return true
  end
  local function stand(p)                        -- the nearest of yours that are not there yet
    if making or vh.ticks() - noSpawn < 60000 then return end
    local list = {}
    for _, c in ipairs(cars) do
      if not (c.lot or c.held or c.wreck or c.stolen or c.sunk or c.pick and (c.ready or 0) > H.live()) and not of(c) then
        local at = c.at or c.pick and c.pick.x and c.pick
        local d = at and S.far(at, p)
        if d and d < NEAR then list[#list + 1] = {c = c, at = at, d = d} end
      end
    end
    table.sort(list, function(a, b) if a.d ~= b.d then return a.d < b.d end return a.c.id < b.c.id end)
    for _, x in ipairs(list) do
      local far, most
      if #live >= MOST then
        for _, o in ipairs(live) do
          local at = S.pos(o.e)
          local d = S.far(at, p)
          if S.car(S.me()) ~= o.e and d > (most or x.d + 15) and hidden(at, d) then far, most = o, d end
        end
        if not far then return end
        Y.putAway(far, "a nearer one of yours")
      end
      if try(x.c, x.at, x.d, p) then return end
    end
  end
  local function fetched(o)                      -- you sit in it for the first time
    local c = o.car
    H.log("%s fetched, %s", c.model, tostring(c.pick.name or c.pick.kind))
    c.pick, c.ready = nil, nil
    save()
  end
  local function eyes() local c = 0 for _, e in ipairs(vh.nearby_people(40, 24)) do if e ~= S.me() then c = c + 1 end end return c end
  local function check(o, me, p, now)
    local c = o.car
    if o.dead then
      if H.lost.holds(o) or H.closed() then return end      -- the tow truck is still to come for it
      drop(o)
      H.note("Forecourt", c.name .. (c.claim and " is a wreck. The insurance has written to you." or " is a wreck. The app can have it put right."), "alarm")
      return
    end
    if not S.there(o.e) or vh.has("model_key") and o.key and vh.model_key(o.e) and vh.model_key(o.e) ~= o.key then      -- a load took it, or the game did
      for i, l in ipairs(live) do if l == o then table.remove(live, i) break end end
      return H.log("%s is not there any more, it is made again at its place", c.model)
    end
    if not S.alive(o.e) then
      local before = c.state or 100
      place(o)
      c.wreck, c.state, o.dead, c.towed = true, 5, true, nil
      H.lost.wrecked(c, before, o)
      return save()
    end
    local inside, at = S.car(me) == o.e, S.pos(o.e)
    if inside then
      Y.meant(o)
      if c.towed then c.towed = nil if o.prompt then vh.note_close(o.prompt) o.prompt = nil end end      -- somebody has opened it for you
      if c.pick then fetched(o) end
      local d = S.far(at, o.last)
      if d < 150 then c.miles = (c.miles or 0) + d / 1609.344 end
    end
    o.last = {x = at.x, y = at.y}
    readHealth(o)
    if inside then
      if now - savedAt > 10000 then place(o) save() end
    elseif o.was then                            -- you got out: here it stays
      place(o)
      readParts(o)
      c.eyes, waits[c.id] = eyes(), nil
      save()
      if c.sunk then H.note("Forecourt", c.name .. " stands in the water. The app can have it recovered.", "alarm") end
      H.log("%s left in %s%s, %d people about", c.model, S.area(c.at), H.lost.atHome(c.at) and ", at home" or "", c.eyes)
    elseif o.set then
      if at.z < o.base.z - 12 and now - o.since < 30000 then      -- through the ground, which was not there yet: not its place
        local w = waits[c.id] or {n = 0, fell = 0}
        waits[c.id] = w
        w.fell = w.fell + 1
        H.log("%s fell through the ground, try %d", c.model, w.fell)
        if w.fell == 3 then said(c, "fell", c.name .. " cannot be reached where it stands. The app can have it recovered") end
        return drop(o)
      end
      if S.far(at, o.base) > 1.5 and (tonumber((n("ENTITY::GET_ENTITY_SPEED", o.e))) or 0) < 0.5 then      -- somebody pushed it
        local pick, ready = c.pick, c.ready
        place(o)
        c.pick, c.ready = pick, ready
        save()
      end
    end
    o.was = inside
    if not inside and S.far(at, p) > AWAY and not H.closed() then Y.putAway(o, "far away") end
  end

  -- ---------------------------------------------------------------- it is not yours any more
  function Y.take(car)                           -- sold, or to the auction: they fetch it where it stands. Answers why not
    if car.stolen then return H.lost.missing(car) end
    local o = of(car)
    if not o then return end
    if S.car(S.me()) == o.e then return "Get out of it first" end
    pcall(n, "VEHICLE::SET_VEHICLE_DOORS_LOCKED", o.e, 2)
    Y.putAway(o, "taken away")
  end
  function Y.remove(car, why)                    -- why: sold, swapped, seized, missed, over, stolen; whoever sold it to you hears of it
    local _, i = Y.byId(car.id)
    if not i then return end
    local o = of(car)
    if o then drop(o) end
    table.remove(cars, i)
    save()
    if car.ref then vh.emit("garage_gone", {id = car.id, ref = car.ref, why = why or "sold"}) end
  end
  function Y.back(car)                           -- an older save: it was not sold after all
    if Y.byId(car.id) then return end
    car.lot, car.stolen = nil, nil
    if not car.at and not car.pick then car.pick = {kind = "dealer"} end
    cars[#cars + 1] = car
    save()
  end
  function Y.keep(car, o)                        -- it was shown to you and is yours now, right where it stands
    o.kind, o.car, o.set = "mine", car, true
    live[#live + 1] = o
    place(o)
    readParts(o)
    save()
  end
  function Y.renew(car)                          -- a mechanic was at work: the one that stands there looks like it as well
    local o = of(car)
    if not o then return end
    n("VEHICLE::SET_VEHICLE_FIXED", o.e)
    local body, engine = health(o.e)
    if faulty(car, "engine") then S.engine(o.e, engine * 0.55) end
    Y.measure(o)
  end

  -- ---------------------------------------------------------------- what others hear, and the map
  local marks, told, shown = {}, nil, nil                    -- id -> {m, x, y}
  local function map()                           -- only with the switch "Show my cars on the map", or for one you asked the way to
    for _, c in ipairs(cars) do
      local how, at = Y.lives(c)
      local on = at and (how == "pickup" and (H.cfg.show or c.pick.show) or how == "parked" and (H.cfg.show or H.tracker.marked(c)))
      local m = marks[c.id]
      if m and (not on or S.far(m, at) > 2) then vh.marker_remove(m.m) marks[c.id] = nil m = nil end
      if on and not m then
        local id = vh.marker_add({x = at.x, y = at.y, z = at.z}, "friendly")
        if id then vh.marker_colour(id, how == "pickup" and "yellow" or "green") marks[c.id] = {m = id, x = at.x, y = at.y} end
      end
    end
    for id, m in pairs(marks) do if not Y.byId(id) then vh.marker_remove(m.m) marks[id] = nil end end
  end
  local function tell(again)                     -- "my_cars": where each of them stands, for your homes
    local list, sign = {}, {}
    for i, c in ipairs(cars) do
      if i > 40 then break end
      local how, at = Y.lives(c)
      local r = {id = c.id, name = c.name, model = c.model, state = how, x = at and at.x, y = at and at.y, z = at and at.z, h = at and at.h, area = at and S.area(at) or nil, home = at and H.lost.atHome(at) or nil,
        marked = (H.cfg.show or how == "pickup" and c.pick.show or how == "parked" and H.tracker.marked(c)) and true or nil}      -- it has a mark of ours: nobody else needs to put one there
      list[i], sign[i] = r, string.format("%s %s %.0f %.0f %s", c.id, how, r.x or 0, r.y or 0, tostring(r.marked))
    end
    sign = table.concat(sign, ";")
    if again or sign ~= told then told = sign vh.emit("my_cars", {from = "market", list = list}) end
  end
  vh.on("my_cars_ask", function() tell(true) end)
  vh.on("places_ask", function()                 -- Map markers and Rides lead there: to those that wait for you, to the others only with the switch
    local list = {}
    for _, c in ipairs(cars) do
      local how, at = Y.lives(c)
      if at and (how == "pickup" or how == "parked" and H.cfg.show) and #list < 24 then list[#list + 1] = {name = c.name, x = at.x, y = at.y, z = at.z} end
    end
    vh.emit("places", {from = "My cars", list = list})
  end)

  -- ---------------------------------------------------------------- once a second
  function Y.tick(now)
    local me = S.me()
    if not me then return end
    local p = S.pos(me)
    for i = #live, 1, -1 do if live[i] then check(live[i], me, p, now) end end
    Y.showTick(me, now)
    if dirty or shown ~= H.cfg.show then dirty, shown = false, H.cfg.show tell() end
    map()
    if vh.paused() or H.closed() then return end      -- in a mission nothing is made
    if vh.has("road_near") and vh.has("spawn_vehicle") then stand(p) end
  end
  function Y.line()                              -- the nearest of them, by its part of town
    local p, best, far = S.me(), nil, nil
    for _, c in ipairs(cars) do
      local _, at = Y.lives(c)
      local d = at and p and S.far(at, S.pos(p))
      if d and (not far or d < far) then best, far = c, d end
    end
    return best and best.name .. ": " .. Y.where(best) or #cars == 0 and "you have none yet" or cars[1].name .. ": " .. Y.where(cars[1])
  end
  function Y.loaded() fresh = vh.ticks() + 8000 waits = {} end      -- the next look finds out which of them are still there
  function Y.stop()
    Y.endView("off")
    for i = #live, 1, -1 do if live[i] then Y.putAway(live[i], "the mod stops") end end
    for _, m in pairs(marks) do vh.marker_remove(m.m) end
    marks = {}
  end
  -- A store from before 0.5: one with a last place stands there, one without waits at a dealer's. One short word about it, once.
  do
    local old = false
    for _, c in ipairs(cars) do
      if c.due ~= nil or c.hand ~= nil or not c.at and not c.pick and not c.wreck and not c.lot then old = true end
      c.due, c.hand = nil, nil
      if not c.at and not c.pick then c.pick = {kind = "dealer"} end
    end
    if old then
      save()
      vh.after(4000, function() H.letter("Forecourt", "Your cars stand where you leave them", "Nobody brings a car any more. Each of yours stands where it stood last, and stays where you park it. One that had no place yet waits for you at a dealer's. The app says where.", "forecourt", "mine") end)
    end
  end
  return Y
end
