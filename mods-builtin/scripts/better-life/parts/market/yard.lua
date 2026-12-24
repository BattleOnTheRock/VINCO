-- Market apps, the cars in the world. At most one at a time: yours, or a used car that somebody shows you.
--   your cars     kept in the store: model, parts (the paint is one of them), state, miles, and where each stood last. The game's
--                 garages cannot be reached by a mod, so a car is made anew when you call it, like the one that went away
--   where         at the right-hand side of the nearest road (vh.road_near), out of sight if one is; or at your waypoint, where it
--                 is made when you come near
--   a viewing     the car and its seller stand near you: look it over, drive it for three minutes, bring it back
-- Everything is made from a timer. A car you walk away from is given back to the game and stays yours in the list.

return function(vh, H)
  local Y = {}
  local S, n = H.S, H.n
  local SPAWNS = "No car came. Is SETTINGS > Labs > experimental spawning ON?"
  local SIDE, NEAR, AWAY = 2.6, 140, 350         -- metres: from the middle of the lane to the side; made when you are this near; given back
  local cars = vh.store.get("cars", {})          -- {id, model, name, state, miles, faults, parts, at, ready, due, loan, lot, wreck, paid}
  if type(cars) ~= "table" then cars = {} end
  Y.cars = cars
  local out                                      -- {e, key, kind = "mine"/"view", car, marker, prompt, seller, home, test, last, ...}
  local making = false
  local tired, savedAt = 0, 0

  local function save() vh.store.set("cars", cars); savedAt = vh.ticks() end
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
    local car = a and vh.ticks() <= a.till and a.car or out and out.kind == "mine" and tostring(out.key) == key and out.car or nil
    if not car then return end
    if a and car == a.car or not car.life then car.life = {km = 0, crashes = 0, services = 0, before = now}; return save() end
    for _, k in ipairs(LIFE) do car.life[k] = math.max(0, now[k] - (car.life.before and car.life.before[k] or 0)) end
    H.log("%s: %d km, %d crashes, %d services since it is yours", car.model, car.life.km // 1, car.life.crashes // 1, car.life.services // 1)
    save()
  end)
  function Y.add(car)                            -- a car that is paid for; the same one never twice
    if Y.byId(car.id) then return end
    cars[#cars + 1] = car
    car.life = {km = 0, crashes = 0, services = 0}
    save()
    local key = vh.find_model(car.model)
    if key then asked[tostring(key)] = {car = car, till = vh.ticks() + 3000}; vh.emit("car_life_ask", {key = tostring(key)}) end
    return car
  end
  function Y.newId() local v = (tonumber(vh.store.get("no", 0)) or 0) + 1; vh.store.set("no", v); return v end
  function Y.out() return out end
  function Y.stands(car) return out ~= nil and out.car == car end
  function Y.inside() local p = S.me(); local v = p and S.car(p); return v and out and out.e == v and out or nil, v end

  -- ---------------------------------------------------------------- places
  local function road(p, most)
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z})
    if not r or S.far(r, p) > most then return end
    local h = math.rad(degrees or 0)
    return {x = r.x + math.cos(h) * SIDE, y = r.y + math.sin(h) * SIDE, z = r.z}, h
  end
  local function spot(p, near, far)              -- a piece of road between two distances, out of sight if there is one
    local best, way, score
    for _, d in ipairs({(near + far) / 2, far, near}) do
      for k = 0, 11 do
        local a = k * math.pi / 6
        local r, h = road({x = p.x - math.sin(a) * d, y = p.y + math.cos(a) * d, z = p.z}, 60)
        local away = r and S.far(r, p)
        if away and away > near * 0.4 and away < far * 1.6 and math.abs(r.z - p.z) < 25 then
          local s = math.abs(away - (near + far) / 2) + (S.seen(r) and 40 or 0)
          if not score or s < score then best, way, score = r, h, s end
        end
      end
    end
    return best, way
  end
  function Y.waypoint()
    if n("HUD::IS_WAYPOINT_ACTIVE") ~= true then return end
    local w = n("MAP::_GET_WAYPOINT_COORDS")
    return w and {x = w.x, y = w.y, z = w.z}
  end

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
  local function make(car, at, h)
    local key = S.model(car.model)
    if not key then return nil, "This game does not know that car" end
    local e = vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, h)
    if not e or e == 0 then return nil, SPAWNS end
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
    if s < 0.98 or faulty(car, "engine") then n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", e, engine * math.max(0.42, s * (faulty(car, "engine") and 0.55 or 1))) end
    local ok, ms = pcall(n, "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", e)
    H.log("%s made, %.0f mph as the game reckons, %s parts", car.model, (ok and tonumber(ms) or 0) * 2.237, car.parts and #car.parts or "its own")
    return e, key
  end
  local function unmark(o)
    if o.marker then vh.marker_remove(o.marker); o.marker = nil end
    if o.prompt then vh.note_close(o.prompt); o.prompt = nil end
    if o.test then vh.task_line("test"); o.test = nil end
  end
  local function place(o) local c, p = o.car, S.pos(o.e); c.at = {x = p.x, y = p.y, z = p.z, h = n("ENTITY::GET_ENTITY_HEADING", o.e) or 0} end
  local function readParts(o)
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
  local function letGo(o)                        -- given back to the game: away when nobody looks, or yours as long as you sit in it
    unmark(o)
    if S.there(o.e) then vh.release(o.e) end
  end
  function Y.putAway(why)
    local o = out
    if not o then return end
    out = nil
    if o.kind == "mine" then
      if S.there(o.e) and S.alive(o.e) then place(o); readParts(o); readHealth(o) end
      if why ~= "far" or not H.cfg.stays then o.car.due = false end
      save()
    elseif o.seller then S.leave(o.seller, "over") end
    letGo(o)
    H.log("%s given back: %s", o.car.model, why)
  end
  local function begin(kind, car, at, h, done)   -- from a timer; done(o) or done(nil, why)
    making = true
    vh.after(0, function()
      local e, key = make(car, at, h)
      making = false
      if not e then return done(nil, key) end
      local body, engine = health(e)
      local o = {e = e, key = key, kind = kind, car = car, since = vh.ticks(), last = S.pos(e), home = {x = at.x, y = at.y, z = at.z}}
      o.body, o.engine, o.fullBody = body, engine, math.max(0.001, body / math.max(0.3, H.clamp((car.state or 100) / 100, 0.05, 1)))
      o.marker = vh.marker_add_for(e, "friendly")
      if o.marker then vh.marker_colour(o.marker, kind == "mine" and "green" or "yellow") end
      out = o
      if kind == "mine" then vh.after(1500, function() if out == o and S.there(e) then readParts(o); save() end end) end
      done(o)
    end)
  end

  -- ---------------------------------------------------------------- your car
  function Y.whyNot(car)
    local p = S.me()
    if not vh.has("road_near") or not vh.has("spawn_vehicle") then return "This needs a newer menu" end
    if H.closed() then return H.closed() end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) ~= 0 then return "Not while the police are after you" end
    if making then return "One moment" end
    if out and out.kind == "view" then return "You are looking at another car" end
    if car.lot then return "It stands at the auction house" end
    if car.wreck then return "It has to be put right first" end
    if (car.ready or 0) > H.live() then return "It comes in " .. H.time(car.ready - H.live()) end
    if out and out.car ~= car and S.car(p) == out.e then return "Leave the car you sit in first" end
    if out and out.car == car and S.far(S.pos(out.e), S.pos(p)) < 60 then return "It stands right here" end
  end
  function Y.bring(car, fee, there)              -- there: at the waypoint. Answers why not
    local why = Y.whyNot(car)
    if why then return why end
    if fee > 0 and not H.book.funds(fee) then return "Not enough money" end
    local p = S.pos(S.me())
    local at, h
    if there then
      local w = Y.waypoint()
      if not w then return "Set a waypoint on the map first" end
      at, h = road(w, 90)
    else at, h = spot(p, 25, 60) end
    if not at then return "There is no road close enough" end
    if out then Y.putAway("another place") end
    for _, c in ipairs(cars) do c.due = false end
    car.at = {x = at.x, y = at.y, z = at.z, h = h}
    if there and S.far(at, p) > NEAR then
      car.due = true
      save()
      if fee > 0 then H.book.pay(fee, {kind = "bring", text = "Your car brought"}) end
      H.note("Forecourt", car.name .. " will stand at your waypoint, " .. S.area(at))
      return
    end
    begin("mine", car, at, h, function(o, no)
      if not o then return H.note("Forecourt", no, "error") end
      car.due = true
      save()
      if fee > 0 then H.book.pay(fee, {kind = "bring", text = "Your car brought"}) end
      H.note("Forecourt", car.name .. " stands " .. H.dist(S.far(at, S.pos(S.me()))) .. " from you")
    end)
  end
  H.book.DONE.bring = function() end
  function Y.key()                               -- the key and the row: the car you had last, else the first that can come
    local car
    for _, c in ipairs(cars) do if c.due and not c.lot then car = c end end
    for _, c in ipairs(cars) do if not car and not c.lot and not c.wreck and (c.ready or 0) <= H.live() then car = c end end
    if not car then return H.note("Forecourt", #cars == 0 and "You have no car yet: buy one with the app" or "None of your cars can come now") end
    local why = Y.bring(car, Y.fee(car))
    if why then H.note("Forecourt", car.name .. ": " .. why) end
  end
  function Y.fee(car) return car.at and S.cost(25) or 0 end      -- the first time it comes with the price
  function Y.take(car)                           -- it is sold or goes to the auction. Answers why not
    if not Y.stands(car) then return end
    if S.car(S.me()) == out.e then return "Get out of it first" end
    pcall(n, "VEHICLE::SET_VEHICLE_DOORS_LOCKED", out.e, 2)
    Y.putAway("sold")
  end
  function Y.remove(car)
    local _, i = Y.byId(car.id)
    if i then table.remove(cars, i); save() end
  end
  local function waits(p)                        -- a car that is due stands there when you come near
    if out or making or not S.free() then return end
    for _, c in ipairs(cars) do
      if c.due and c.at and not c.lot and not c.wreck then
        local d = S.far(c.at, p)
        if d > NEAR then tired = 0 return end
        tired = tired + 1
        if d < 8 or S.seen(c.at) and tired < 20 then return end      -- not before your eyes, unless you wait for it
        tired = 0
        begin("mine", c, c.at, c.at.h or 0, function(o, no) if not o then c.due = false; save(); H.note("Forecourt", no, "error") end end)
        return
      end
    end
  end
  local function mine(o, me, now)
    local c, p = o.car, S.pos(me)
    local inside = S.car(me) == o.e
    local at = S.pos(o.e)
    if not S.alive(o.e) then
      out = nil
      unmark(o)
      c.wreck, c.due, c.state = true, false, 5
      save()
      vh.release(o.e)
      return H.note("Forecourt", c.name .. " is a wreck. The app can have it put right.", "alarm")
    end
    if inside then
      local d = S.far(at, o.last)
      if d < 150 then c.miles = (c.miles or 0) + d / 1609.344 end
    end
    o.last = {x = at.x, y = at.y}
    readHealth(o)
    if o.was and not inside or now - savedAt > 20000 and inside then place(o); if o.was and not inside then readParts(o) end save() end
    o.was = inside
    if not inside and S.far(at, p) > AWAY then Y.putAway("far") end
  end

  -- ---------------------------------------------------------------- a viewing
  local function stand(o)                        -- the seller beside the car; made again when you come back, for nobody is kept beyond 120 m
    local h, at, seller = o.way, o.home, o.car.seller
    o.seller = S.person{model = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}, at = {x = at.x + math.cos(h) * 2.4, y = at.y + math.sin(h) * 2.4, z = at.z}, heading = h + math.pi / 2,
      pose = "wait", name = seller, text = "Talk to " .. seller, radius = 3, on_use = function() o.on.talk() end,
      gone = function(why) o.seller = nil; if why == "dead" or why == "lost" then o.alone = true end end}
  end
  -- ON: {looked(), talk(), driven(), over(why)}: why = "left", "kept", "back" or "off"
  function Y.view(car, seller, on)
    local why = H.closed() or making and "One moment" or out and out.kind == "view" and "You are looking at another car" or not S.free() and "Not now"
      or S.room() < 1 and "Too many people are about, try again in a minute" or S.car(S.me()) and "Get out of your car first"
    if why then return why end
    local at, h = spot(S.pos(S.me()), 20, 45)
    if not at then return "There is no road close enough" end
    if out then Y.putAway("a viewing") end
    begin("view", car, at, h, function(o, no)
      if not o then on.over("off"); return H.note("Forecourt", no, "error") end
      o.on = on
      o.prompt = vh.prompt{text = "Look the car over", entity = o.e, radius = 3.5, on_use = function() on.looked() end}
      o.way = h
      stand(o)
      H.note("Forecourt", seller .. " waits with the car, " .. H.dist(S.far(at, S.pos(S.me()))) .. " from you")
    end)
  end
  function Y.viewing(car) return out ~= nil and out.kind == "view" and out.car == car end
  function Y.testDrive()
    if not out or out.kind ~= "view" or out.test then return end
    out.test = {till = H.live() + 180, metres = 0}
    if out.prompt then vh.note_close(out.prompt); out.prompt = nil end
    H.note("Forecourt", "Three minutes. Bring it back to where " .. out.car.seller .. " waits.")
  end
  function Y.endView(why)
    if not out or out.kind ~= "view" then return end
    local on = out.on
    Y.putAway(why)
    if on then on.over(why) end
  end
  function Y.keep(car)                           -- the car of the viewing is yours now, right where it stands
    local o = out
    if not o or o.kind ~= "view" then return end
    unmark(o)
    if o.seller then S.leave(o.seller, "sold"); o.seller = nil end
    o.kind, o.car = "mine", car
    o.marker = vh.marker_add_for(o.e, "friendly")
    if o.marker then vh.marker_colour(o.marker, "green") end
    car.due = true
    place(o)
    readParts(o)
    save()
  end
  local function viewing(o, me)
    local p, at = S.pos(me), S.pos(o.e)
    local inside = S.car(me) == o.e
    if H.closed() or not S.alive(o.e) or o.alone then return Y.endView("off") end
    if not o.seller and not o.calling and S.far(p, o.home) < 100 and S.room() > 0 then
      o.calling = true
      vh.after(0, function() if out == o then stand(o) end o.calling = nil end)
    end
    local t = o.test
    if not t then
      if inside then return Y.testDrive() end      -- sitting down in it is the start of the drive
      if S.far(p, at) > 90 then Y.endView("left") end
      return
    end
    local d = S.far(at, o.last)
    if inside and d < 150 then t.metres = t.metres + d end
    o.last = {x = at.x, y = at.y}
    if t.metres > 400 and not t.felt then t.felt = true; o.on.driven() end
    local left, off = t.till - H.live(), S.far(at, o.home)
    if off < 45 and not inside and t.metres > 100 then
      vh.task_line("test")
      o.test = nil
      o.prompt = vh.prompt{text = "Look the car over", entity = o.e, radius = 3.5, on_use = function() o.on.looked() end}
      return H.note("Forecourt", "Back in one piece. " .. o.car.seller .. " wants to know what you think.")
    end
    if left < -90 or off > 1800 then
      if off < 150 then return Y.endView("left") end
      S.deed("theft", {points = -4, seen = "witness", who = o.car.seller})
      return Y.endView("kept")
    end
    vh.task_line("test", {left = "Test drive: " .. o.car.name, mid = left > 0 and "Bring it back in time" or "Bring it back now", right = left > 0 and H.time(left) or "too late", warn = left < 30, progress = H.clamp(left / 180, 0, 1)})
  end

  -- ---------------------------------------------------------------- once a second
  function Y.tick(now)
    local me = S.me()
    if not me then return end
    local o = out
    if not o then return waits(S.pos(me)) end
    if not S.there(o.e) or vh.has("model_key") and o.key and vh.model_key(o.e) ~= o.key and vh.model_key(o.e) then      -- a load took it, or the game did
      out = nil
      unmark(o)
      if o.kind == "view" then if o.seller then S.leave(o.seller, "over") end if o.on then o.on.over("off") end
      else o.car.due = H.cfg.stays == true and o.car.due; save() end
      return H.log("%s is not there any more", o.car.model)
    end
    if o.kind == "mine" then mine(o, me, now) elseif o.on then viewing(o, me) end
  end
  function Y.line()
    local p = S.me()
    if out and out.kind == "mine" and p then return out.car.name .. ", " .. H.dist(S.far(S.pos(out.e), S.pos(p))) end
    for _, c in ipairs(cars) do if c.due and c.at then return c.name .. ", " .. S.area(c.at) end end
    return #cars == 0 and "you have none yet" or "in store"
  end
  function Y.loaded() tired = 0 end              -- the next look finds out whether the car is still there
  function Y.stop() Y.putAway("the mod stops") end
  vh.on("places_ask", function()                 -- Map markers and Rides lead there
    local list = {}
    for _, c in ipairs(cars) do if (c.due or Y.stands(c)) and c.at then list[#list + 1] = {name = c.name, x = c.at.x, y = c.at.y, z = c.at.z} end end
    if #list > 0 then vh.emit("places", {from = "My cars", list = list}) end
  end)
  return Y
end
