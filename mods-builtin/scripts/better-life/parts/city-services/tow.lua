-- City services, the tow service: it really takes a car away. Own work. In testing. The truck comes with a driver and one more (crew.lua), stops ahead of the
-- car, the car is pulled to the hook and fastened (hook.lua), and they drive off with it.
--   your car         to the nearest garage (mended there, ready an hour and a half later), to your home, or only made to run again on the spot (carhelp.lua).
--                    You ride along, a cab follows, or you stay. Far away from you the way is reckoned and the car stands there
--   somebody's car   only one that is broken: whoever it belongs to stands beside it, and the control room asks whether anybody is hurt. It costs nothing
--   the police       after an accident or an arrest they have the cars taken off the road that block it: two by truck, the others when nobody looks
--   the pound        your own car after your arrest, when it stood in the road (a switch that is off): locked at the police station until you pay
-- When the hook does not hold or shakes, the car is let go and taken away later, when nobody looks. Never before your eyes.
-- Whoever asks: "service_ask" of kind "tow" with
--   ask = true                    the tow service finds the car itself and asks the player what to do (the phone book)
--   car = tostring(car), to = "garage", "home", "pound", "away", {x, y, z, name} or "asker"      this car goes there; "asker": it is the business of
--                                 whoever asked, once "delivered" is said. lent = true: the car is held by whoever asks (vh.adopt), and allows it
--   clear = true, at = {x, y, z}  whatever blocks the road there
-- The answers are those of service.lua, and besides: "asking" (the player is asked), "waiting" (others come first), "towing" (it hangs at the hook),
-- "delivered". Without one of these fields a tow truck only comes, as before.
-- One truck at a time, three wait at most. A car that belongs to the story, to a mission or that another mod holds is left alone.
return function(vh, H)
  local n, S, cfg, crews, K, X = H.n, H.S, H.cfg, H.crews, H.hook, H.truck
  local function log(...) H.log("tow: " .. string.format(...)) end
  local T = {}
  local BASE, KM, MEND, SHARE, POUND = 120, 40, 250, 50, 180      -- dollars: the truck, each kilometre, the garage, what is yours when the insurance pays, the pound
  local WAITING, NEAR, SEEN = 3, 15, 120         -- who may wait; metres to a car you ask for; metres within which something in view counts as seen
  local READY = 90                               -- minutes of the game a garage needs
  local LOOK, OUT, HOLD = 4500, 9000, 14000      -- ms: they look at it; people get out of it; you may say how you get on
  local AWAY, HAUL, STUCK, RIDE = 150, 240000, 60000, 600000      -- metres off and out of sight: the rest is reckoned; ms on the way; ms without moving; ms with you in it
  local HELPERS = "police or medics are at work there"
  local BURNS = 180000                           -- ms a tow truck waits for the fire service at most
  local LATER, UNSEEN, MANY = 900000, 2500, 6    -- ms a car waits to be fetched; ms nobody looks at it; how many wait like that
  local GROUP, BLOCK = 240000, 45                -- ms the police wait for the truck; metres round an accident
  local KNOWN = 160                              -- metres: nearer than that the game knows its roads and has the ground there
  local run, line, later, kept, groups = nil, {}, {}, {}, {}
  local shops, homes, askedAt, count, dark = {}, {}, -99999, 0, false
  local policy, policyAt = nil, -99999

  local function there(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function try(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  local function speed(e) return tonumber((n("ENTITY::GET_ENTITY_SPEED", e))) or 0 end
  local function dead(e) return n("ENTITY::IS_ENTITY_DEAD", e) == true end
  local function foot(p) return n("PED::IS_PED_ON_FOOT", p) == true end
  local function story(p) return vh.has("story_person") and vh.story_person(p) == true end
  local function same(a, b) return a ~= nil and b ~= nil and tostring(a) == tostring(b) end
  local function cut(list, x) for i = #list, 1, -1 do if list[i] == x then table.remove(list, i) return true end end end
  local function onRoad(car, at, h)              -- on its wheels there
    n("ENTITY::SET_ENTITY_COORDS", car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", car, h or 0.0)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
  end

  -- ---------------------------------------------------------------- places
  function T.find()
    if vh.ticks() - askedAt < 30000 then return end
    askedAt = vh.ticks()
    vh.emit("place_find", {["for"] = H.ID .. ".garage", kinds = {"repair"}, from = 0, to = 8000, most = 12})
    vh.emit("places_ask", {})
    H.office({"Police"})
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= H.ID .. ".garage" or type(v.list) ~= "table" then return end
    shops = {}
    for _, s in ipairs(v.list) do
      if type(s) == "table" and tonumber(s.x) and tonumber(s.y) then shops[#shops + 1] = {name = tostring(s.name or "Garage"):sub(1, 40), x = s.x + 0.0, y = s.y + 0.0, z = tonumber(s.ground)} end
    end
  end)
  vh.on("places", function(_, v)
    if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
    homes = {}
    for _, h in ipairs(v.list) do
      if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homes[#homes + 1] = {name = tostring(h.name or "home"):sub(1, 40), x = h.x + 0.0, y = h.y + 0.0, z = tonumber(h.z)} end
    end
  end)
  vh.on("economy", function(_, v) policy, policyAt = type(v) == "table" and v or nil, vh.ticks() end)
  local function nearest(list, at)
    local best, far
    for _, p in ipairs(list) do local d = flat(p, at) if not far or d < far then best, far = p, d end end
    return best, far
  end
  function T.place(to, at)                       -- where that is, seen from the car; or nil and why
    if type(to) == "table" then
      if not tonumber(to.x) or not tonumber(to.y) then return nil, "nobody knows that place" end
      return {name = tostring(to.name or "the place"):sub(1, 40), x = to.x + 0.0, y = to.y + 0.0, z = tonumber(to.z)}
    end
    if to == "garage" then local p = nearest(shops, at) if p then return p end return nil, "No garage is known near you" end
    if to == "home" then local p = nearest(homes, at) if p then return p end return nil, "You have no home here" end
    if to == "pound" then
      local s = H.office({"Police", "Sheriff"})
      if s then return {name = s.name, x = s.x, y = s.y, z = s.ground} end
    end
    return nil, "nobody knows that place"
  end

  -- ---------------------------------------------------------------- the car
  function T.weight(car)                         -- what it costs more, by its size: 1, 1.3 or 2
    local b = K.box(car)
    local long, high = b.high.y - b.low.y, b.high.z - b.low.z
    return (long > 6.4 or high > 2.5) and 2 or (long > 5.5 or high > 1.95) and 1.3 or 1
  end
  function T.price(car, place)
    local far = place and flat(place, pos(car)) or 0
    return math.floor(S.cost(BASE * T.weight(car) + math.floor(far / 1000 + 0.5) * KM) / 5 + 0.5) * 5
  end
  local function covered(car)                    -- as at an accident: the policy says which cars it is for
    if vh.ticks() - policyAt > 10000 or type(policy) ~= "table" then return false end
    local p = type(policy.insured) == "table" and policy.insured or nil
    if p and p.every == true then return true end
    if p and type(p.cars) == "table" then return p.cars[string.format("%X", vh.model_key(car) or 0)] == true end
    if p then return p.car == true end
    return type(policy.papers) == "table" and policy.papers.insured == true
  end
  function T.yours(car, sum)                     -- what of it is yours to pay
    if covered(car) then return math.min(sum, S.cost(SHARE)), true end
    return sum, false
  end
  function T.broken(car)                         -- it does not go on by itself
    if dead(car) then return "a wreck" end
    local up = tonumber(try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car))
    if up and up < 0.45 then return "overturned" end
    if try("VEHICLE::IS_VEHICLE_DRIVEABLE", car, false, false) == false then return "broken down" end
    local engine = tonumber(try("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car))
    if engine and engine < 0.45 then return "broken down" end
    local flats = 0
    for w = 0, 5 do if try("VEHICLE::IS_VEHICLE_TYRE_BURST", car, w, false) == true then flats = flats + 1 end end
    if flats >= 2 then return "without tyres" end
  end
  local function long(car) local b = K.box(car) return b.high.y - b.low.y > 6.8 or b.high.z - b.low.z > 2.9 end      -- it does not fit onto the bed
  local function inside(car)                     -- who sits in it: the living, the dead
    local living, gone = {}, {}
    for seat = -1, math.min(8, tonumber((n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car))) or 3) - 1 do
      local p = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, seat)
      if p and p ~= 0 then if dead(p) then gone[#gone + 1] = p else living[#living + 1] = p end end
    end
    return living, gone
  end
  local function wheeled(car)                    -- a boat hangs on no hook, and nothing on two wheels either
    local key = vh.model_key(car)
    if key and (try("VEHICLE::IS_THIS_MODEL_A_BOAT", key) == true or try("VEHICLE::IS_THIS_MODEL_A_TRAIN", key) == true) then return false end
    local b = K.box(car)
    return b.high.x - b.low.x >= 1.25
  end
  function T.why(car, own)                       -- why this one cannot be towed, or nil
    if not there(car) then return "The car is gone" end
    if not wheeled(car) then return "That is nothing for a tow truck" end
    local b = K.box(car)
    if b.high.y - b.low.y > 8.6 or b.high.z - b.low.z > 3.7 then return "That is too big for the tow truck" end
    if try("ENTITY::IS_ENTITY_IN_WATER", car) == true then return "It lies in the water" end
    if speed(car) > 1 then return "Stop the car first" end
    local living, gone = inside(car)
    if #gone > 0 then return "Somebody still lies in it. They need a doctor first" end
    for _, p in ipairs(living) do if story(p) then return "Not this one" end end
    if own and long(car) then return "That is too big for the tow truck" end
    if own and dead(car) then return "It has burnt out. There is nothing left to mend" end
  end
  -- The game does not tidy it away while they are at it. Somebody else's: only one that nobody has a claim on.
  local function claim(j)
    if j.lent or j.held then return true end
    local ok, why = vh.adopt(j.car)
    if ok then j.held = true return true end
    if j.mine and (why == "taken" or why == "mission") then return true end      -- one that Market or the game keeps for you: it is only moved, and never given away
    log("not this one: %s", tostring(why))
    return false
  end
  local function giveBack(j)
    if j.held and there(j.car) then vh.release(j.car) end
    j.held = false
  end
  local function hidden(at, near)                -- nobody sees it: out of the picture, or far away
    local me = S.me()
    local far = me and flat(pos(me), at) or 9999
    return (not S.seen(at) or far > SEEN) and far > (near or 40), far
  end
  local function tell(j, state, text)
    if j.told == state then return end
    H.service.tell(j, state, text)
    if j.group and (state == "delivered" or state == "gone" or state == "none" or state == "waiting" and j.quiet) then j.group.open[j] = nil end      -- nobody waits for one that goes unseen
  end
  local function aside(j)                        -- it is fetched when nobody looks
    if #later >= MANY or not claim(j) then return false end
    j.lateAt, j.quiet = vh.ticks(), true
    later[#later + 1] = j
    return true
  end

  -- ---------------------------------------------------------------- where it stands in the end
  local function stand(car, place)               -- beside the road there; false: the game does not know the place yet
    local me = S.me()
    if not me or flat(pos(me), place) > KNOWN then return false end
    local spot, road = H.roadside(place, place.z or pos(me).z)
    if not spot or n("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", {x = road.x, y = road.y, z = road.z}) == false then return false end
    local _, deg = vh.road_near({x = road.x, y = road.y, z = road.z})
    n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
    onRoad(car, {x = spot.x, y = spot.y, z = road.z}, math.rad(deg or 0))
    try("PHYSICS::ACTIVATE_PHYSICS", car)
    return true
  end
  local function unmark(k)
    if k.mark then vh.marker_remove(k.mark) k.mark = nil end
    if k.prompt then vh.note_close(k.prompt) k.prompt = nil end
    if k.panel then vh.note_close(k.panel) k.panel = nil end
  end
  local function drop(k, why)                    -- the car is yours again and stands in order
    cut(kept, k)
    unmark(k)
    if there(k.car) then
      n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", k.car, 1)
      if k.held then vh.release(k.car) end
    end
    log("%s: %s", k.to, why)
  end
  local function told(k, paid)                   -- whoever keeps your cars hears where it is (as City traffic says it)
    vh.emit("car_towed", {from = H.ID, key = tostring(vh.model_key(k.car)), at = {x = k.place.x, y = k.place.y, z = k.place.z or 0}, name = k.place.name, fee = k.fee or 0, paid = paid})
  end
  local function charge(j)
    local sum, insured = T.yours(j.car, j.price or 0)
    if sum < 1 then return "" end
    local how, paid, why = H.bill("Tow truck", sum)
    return (insured and "Your insurance pays, $" .. sum .. " are yours. " or "$" .. sum .. ". ") .. H.billSay(how, paid, why)
  end
  local function keep(j, driven)                 -- driven: it hung at the hook to the end and stands on the road there
    local k = {car = j.car, held = j.held, to = j.to, place = j.place, since = vh.ticks(), aside = driven, fee = j.fee}
    k.set = driven or stand(j.car, j.place)
    if not k.set then
      n("ENTITY::FREEZE_ENTITY_POSITION", j.car, true)      -- there is no ground under it until you come near
      n("ENTITY::SET_ENTITY_COORDS", j.car, {x = j.place.x, y = j.place.y, z = (j.place.z or 0) + 1.0}, false, false, false, false, -1.0)
    end
    j.held = false
    kept[#kept + 1] = k
    if vh.has("marker_add") then
      k.mark = vh.marker_add({x = j.place.x, y = j.place.y, z = j.place.z or 0}, "objective")
      if k.mark and vh.has("marker_name") then vh.marker_name(k.mark, "Your towed car") end
    end
    if k.to == "garage" then k.ready = S.minute() + READY end
    if k.to == "garage" or k.to == "pound" then n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", k.car, 2) end
    if k.to == "pound" then told(k) end
    local text = charge(j)
    local where = k.to == "garage" and "They mend it at " .. k.place.name .. ". It is ready in an hour and a half." or k.to == "pound" and "The police had it taken to " .. k.place.name .. ". Getting it back costs $" .. k.fee .. "."
      or "It stands at " .. k.place.name .. "."
    vh.note{kind = "receipt", title = "Your car was towed", text = where .. (text ~= "" and " " .. text or "")}
    log("%s: at %s, %s", k.to, k.place.name, k.set and "on its wheels" or "frozen until you come near")
  end
  -- The end of the way, driven or reckoned.
  local function deliver(j, driven)
    if j.h then K.off(j.h) j.h = nil end
    if j.done then return end
    j.done = true
    if j.to == "asker" or j.to == "away" then
      if j.to == "away" and j.quiet and not j.lent then      -- nobody took it: it is put onto another road, out of sight, and is the game's again
        local me = pos(S.me())
        for i = 0, 7 do
          local a = i * math.pi / 4
          local r, deg = vh.road_near({x = me.x + math.cos(a) * 210, y = me.y + math.sin(a) * 210, z = me.z})
          if r and flat(r, me) > SEEN + 10 and not S.seen(r) then onRoad(j.car, r, math.rad(deg or 0)) break end
        end
      end
      giveBack(j)
    else keep(j, driven) end
    tell(j, "delivered", j.place and j.place.name)
  end

  -- ---------------------------------------------------------------- the truck
  local next_
  local function light() if dark then dark = false vh.dim(0, 600) end end
  local function put(j)                          -- down where it hangs, on its wheels; given back unless it is fetched later
    if j.h then K.off(j.h) j.h = nil
    elseif there(j.car) and j.step == "hooks" then
      n("ENTITY::FREEZE_ENTITY_POSITION", j.car, false)
      n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", j.car, true, 0, false)
    end
  end
  local function fails(j, why)                   -- the hook does not hold: later, when nobody looks
    put(j)
    log("without the hook: %s", tostring(why))
    if not j.done and there(j.car) and aside(j) and j.mine then H.say("your car did not hold on the truck. They fetch it later, when nobody is in the way") end
    if j.unit then crews.over(j.unit, why) end
  end
  local function ended(j)
    return function(u, why)
      X.ended(u)
      light()
      if j.lineOn then j.lineOn = nil vh.task_line("tow") end
      local me = S.me()
      if me and not dead(me) and there(u.car) and same(crews.carOf(me), u.car) then n("TASK::TASK_LEAVE_ANY_VEHICLE", me, 0, 0) end      -- you never stay in a pickup that drives off
      if j.panel then vh.note_close(j.panel) j.panel = nil end
      if j.prompt then vh.note_close(j.prompt) j.prompt = nil end
      j.over = true
      H.service.give(j)
      if run == j then run = nil end
      if not j.done and not j.quiet then
        put(j)
        if j.mine then H.say(j.was and "they had to turn back. It costs nothing" or "nobody can come now: " .. tostring(why or "nobody is free")) end
        if not (j.police and there(j.car) and aside(j)) then giveBack(j) end      -- the road has to be free all the same
      end
      if j.quiet and not j.done then tell(j, "waiting", "when nobody looks") elseif j.told == "coming" then tell(j, "none", why or "nobody is free") else tell(j, "gone", why) end
      vh.after(1500, function() next_() end)
    end
  end
  local function people(at, most)                -- somebody stands where the car goes
    local me = S.me()
    if me and flat(pos(me), at) < most and foot(me) then return true end
    for _, p in ipairs(vh.nearby_people(30, 12)) do
      if there(p) and flat(pos(p), at) < most and foot(p) and not (run and run.unit and same(p, run.unit.crew[1])) then return true end
    end
    return false
  end
  local function hookUp(j)                       -- in a timer of its own
    local u = j.unit
    local o = X.body(u)
    o.on = function() return run == j and u.state ~= "gone" and not j.over end
    if not o.on() then return end
    local side, far = K.side(u.car, j.car, o.deck)
    local ok, why
    if side == "behind" then
      local wide = K.box(j.car)
      local looked, free = -1e9, true
      o.clear = function(at) if vh.ticks() - looked > 400 then looked = vh.ticks() free = not people(at, (wide.high.x - wide.low.x) / 2 + 0.7) end return free end
      ok, why = K.draw(u.car, j.car, o)
    else                                         -- it stopped on the wrong side of it, or a street away
      if not (hidden(pos(j.car), 0) and hidden(pos(u.car), 0)) then
        dark = true
        vh.dim(1, 500, "They load it onto the truck ...")
        vh.wait(700)
        if not o.on() then return light() end
      end
      log("the truck stands %.0f m from it on the wrong side: it is put ahead of it", far)
      onRoad(u.car, j.ahead, j.way)
      vh.wait(300)
      if not o.on() then return light() end
      ok, why = K.put(u.car, j.car, o)
    end
    if ok and o.on() then
      j.h, why = K.on(u.car, j.car, o)
      if j.h then
        vh.wait(500)
        if j.h and o.on() and K.measure(j.h).on ~= true then K.off(j.h) j.h, why = nil, "it does not hang there" end
      end
    end
    light()
    if not o.on() then return put(j) end
    if not j.h then return fails(j, why or "it could not be fastened") end
    j.step = "hooked"
  end
  -- Whoever helps comes first: a car that burns is left to the fire service, one at an accident to police and medics as well (the player,
  -- 2026-12-31). The scene's own order to clear the road is given when they are done, so only a fire holds that one back.
  local function fire(j)
    if not there(j.car) then return nil end
    local p = pos(j.car)
    local why = H.fire and H.fire.at and H.fire.at(p, j.car)
    if why then return why end
    if j.group and tostring(j.group.id):find("incident:", 1, true) == 1 then return nil end
    if H.incident and H.incident.holds and H.incident.holds(p) or H.service.helps(p) then return HELPERS end
  end
  local function work(j)
    return function(u, now)
      if j.over or run ~= j or not there(j.car) then return true end
      local p = u.crew[1]
      if not j.begun then
        j.begun, j.was = now, true
        tell(j, "here")
        if crews.alive(p) then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, j.car, 1000, 0.0, 0.0, 0.0) end
        if j.owner and S.alive(j.owner) and flat(pos(j.owner), pos(j.car)) < 25 and vh.has("say") then vh.say(j.owner, "thanks") end
        return
      end
      local hot = not j.step and fire(j)         -- it began to burn while the truck was on its way
      if hot and hot ~= HELPERS then
        if hot == "it burns" and not (j.off and j.hotAt) then H.fire.hurry(pos(j.car), j.car) end
        j.hotAt = j.hotAt or now
      end
      if hot and (hot == HELPERS or now - j.hotAt < BURNS) then
        if not j.off then
          j.off = true
          log("the worker keeps away: %s", hot)
          local c, t = pos(j.car), pos(u.car)
          local d = math.max(1, flat(c, t))
          if crews.alive(p) then S.still(p) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = c.x + (t.x - c.x) / d * 18, y = c.y + (t.y - c.y) / d * 18, z = t.z}, 2.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
        end
        return
      elseif hot == "it burns" then T.callOff(j, "it burns on") return true
      elseif j.off then                          -- out: back to the car, then as if they had just come
        j.off, j.posed, j.begun = nil, nil, now + 6000
        log("the fire is out, on with the work")
        if crews.alive(p) then n("TASK::TASK_GO_TO_ENTITY", p, j.car, 6000, 2.5, 1.2) end
        return
      end
      if not j.posed and now - j.begun > 1200 then
        j.posed = true
        if crews.alive(p) then S.pose(p, "inspect") end
        tell(j, "working")
        for _, q in ipairs((inside(j.car))) do
          if same(q, S.me()) then H.say("get out, your car goes onto the truck") else n("TASK::TASK_LEAVE_ANY_VEHICLE", q, 0, 0) end
        end
      end
      if j.step == "hooked" then if crews.alive(p) then S.still(p) end return true end
      if j.step or now - j.begun < LOOK then return end
      local living, gone = inside(j.car)
      if #gone > 0 then return true end
      if #living > 0 then                        -- nobody sits in it on the hook
        local you = false
        for _, q in ipairs(living) do you = you or same(q, S.me()) end
        if now - j.begun < LOOK + OUT * (you and 3 or 1) then return end
        if you then log("you stay in it") return true end
        for _, q in ipairs(living) do n("PED::_WARP_PED_OUT_OF_VEHICLE", q) end
        return
      end
      j.step = "hooks"
      vh.after(0, function() hookUp(j) end)
    end
  end

  -- ---------------------------------------------------------------- on the way
  local function leave(j, u, now)                -- off they go with it
    j.step, j.hauled, j.stood = "haul", now, nil
    tell(j, "towing")
    if j.goal then crews.go(u, j.goal) else crews.wander(u) end
  end
  local function offer(j)                        -- how do you get on? The truck waits a moment
    local me, u = S.me(), j.unit
    j.pick = "stay"
    if not j.mine or j.to ~= "garage" and j.to ~= "home" or not me or not foot(me) or flat(pos(me), pos(u.car)) > 30 or not vh.has("decide") then return end
    local seat
    if not u.shell and (tonumber((n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", u.car))) or 0) >= 3 then      -- the worker sits in front
      for _, i in ipairs({1, 2}) do if not seat and n("VEHICLE::IS_VEHICLE_SEAT_FREE", u.car, i) == true then seat = i end end
    end
    local options = {}
    if seat then options[1] = {id = "ride", text = "I ride along"} end
    if H.runs("rides") then options[#options + 1] = {id = "cab", text = "A cab takes me there"} end
    if #options == 0 then return end
    options[#options + 1] = {id = "stay", text = "I stay here"}
    j.seat = seat
    j.panel = vh.decide{title = "Tow truck", text = "Your car is on the truck. How do you get on?", note = j.place.name, options = options, confirm = "Choose", cancel = "I stay here", seconds = HOLD // 1000 - 2,
      on_answer = function(id) j.panel = nil j.pick = id or "stay" end}
    if j.panel then j.pick = nil end
  end
  local function reckon(j, why)
    log("the rest of the way is reckoned: %s", why)
    deliver(j)
    if j.unit then crews.over(j.unit, why) end
  end
  local function haul(j, u, now)
    local me, p = S.me(), pos(j.car)
    local rides = me ~= nil and same(crews.carOf(me), u.car)
    if speed(u.car) > 1 then j.stood = nil else j.stood = j.stood or now end
    local away, far = hidden(p, 0)
    if j.goal then
      local d = flat(pos(u.car), j.goal)
      j.left = d
      if d < 350 and not j.sure then             -- near enough for the game to know the road there
        j.sure = true
        local r = vh.road_near({x = j.place.x, y = j.place.y, z = j.place.z or p.z}, 100)
        if r and flat(r, j.goal) > 8 then j.goal = {x = r.x, y = r.y, z = r.z} crews.go(u, j.goal) end
      end
      if d < 20 or j.brakes then
        crews.halt(u)
        j.brakes = j.brakes or now
        if speed(u.car) > 0.5 and now - j.brakes < 5000 then return end
        log("arrived after %.0f s", (now - j.hauled) / 1000)
        if j.h.plan.deck and not hidden(p, 0) then      -- let down before your eyes
          j.step = "unloads"
          vh.after(0, function()
            local wide, h = K.box(j.car), j.h
            local ok, why = K.ramp(u.car, j.car, {deck = h.plan.deck, on = function() return run == j and u.state ~= "gone" and not j.over end,
              clear = function(at) return not people(at, (wide.high.x - wide.low.x) / 2 + 0.7) end}, true, h.plan)
            if run ~= j or j.over then return end
            h.down = ok == true
            if not ok then log("not let down slowly: %s", tostring(why)) end
            deliver(j, true)
            crews.over(u, "delivered")
          end)
          return
        end
        deliver(j, true)
        return crews.over(u, "delivered")
      end
    end
    if rides then
      if not j.prompt and now - j.hauled > 3000 then
        j.prompt = vh.prompt{text = "Get off here", entity = u.car, radius = 12, on_use = function() if run == j then n("TASK::TASK_LEAVE_ANY_VEHICLE", S.me(), 0, 0) end end}
      end
      if not j.off and (j.stood and now - j.stood > STUCK * 0.7 or now - j.hauled > RIDE) then
        j.off = true
        H.say("the tow truck does not get through. Get off here, they bring the car there")
        n("TASK::TASK_LEAVE_ANY_VEHICLE", me, 0, 0)
      end
      return
    end
    if j.prompt then vh.note_close(j.prompt) j.prompt = nil end
    if far > AWAY and away then return reckon(j, "it is out of your sight") end
    if away then j.unseen = j.unseen or now else j.unseen = nil end
    if j.unseen and now - j.unseen > 8000 and far > 60 then return reckon(j, "nobody looks") end
    local still = j.stood and now - j.stood or 0
    if still > STUCK or now - j.hauled > HAUL then
      if away and far > 40 then return reckon(j, "it does not get through") end
      if still > STUCK * 1.5 or now - j.hauled > HAUL * 1.5 then fails(j, "it does not get through") end
    end
  end
  local function aboard(j)
    return function(u, now)
      if run ~= j or not j.h then return crews.over(u, j.done and "delivered" or "without it") end
      if j.step == "unloads" then return crews.halt(u) end
      local bad = K.look(j.h, now) or X.hit(u.shell) and "somebody hit the truck"
      if bad then return fails(j, bad) end
      if j.step == "hooked" then j.step, j.since = "asks", now crews.halt(u) return offer(j) end
      local me = S.me()
      if j.step == "asks" then
        crews.halt(u)
        if not j.pick and now - j.since < HOLD then return end
        if j.panel then vh.note_close(j.panel) j.panel = nil end
        if j.pick == "ride" and me and j.seat then
          j.step, j.since = "boards", now
          n("TASK::TASK_ENTER_VEHICLE", me, u.car, 12000, j.seat, 1.0, 1)
          return
        end
        if j.pick == "cab" then vh.emit("ride_ask", {name = j.place.name, x = j.place.x, y = j.place.y, z = j.place.z or 0}) end
        return leave(j, u, now)
      end
      if j.step == "boards" then
        crews.halt(u)
        if me and same(crews.carOf(me), u.car) then return leave(j, u, now) end
        if now - j.since > 9000 and not j.helped and me then j.helped = true n("PED::SET_PED_INTO_VEHICLE", me, u.car, j.seat) end      -- the door is blocked: put onto the seat, as in the bus
        if now - j.since > 14000 then return leave(j, u, now) end
        return
      end
      haul(j, u, now)
    end
  end

  local function burning(j)                      -- does it still wait for them? BURNS at the most: then it goes on, or is refused if it still burns
    local why = fire(j)
    if not why then j.hotAt = nil return false end      -- it is out: should it burn again when the truck is there, they come anew
    local clock = why == HELPERS and "helpAt" or "hotAt"      -- the time police and medics took is none of the fire's: after them it was refused at once
    if not j[clock] then
      j[clock] = vh.ticks()
      log("the tow truck waits: %s", why)
      if why == "it burns" then H.fire.hurry(pos(j.car), j.car) end
      if j.mine then if why == HELPERS then H.say("police and medics come first, then the tow truck") else H.say("your car burns: the tow truck comes when the fire is out") end end
      tell(j, "waiting", why)
    end
    return why == HELPERS or vh.ticks() - j.hotAt < BURNS      -- they end by themselves, a fire perhaps never
  end
  local function start(j)
    if not there(j.car) then return tell(j, "none", "the car is gone") end
    local p = pos(j.car)
    local no = H.busy() or H.service.whyNot("tow", j.police) or T.why(j.car, j.mine)
    if not no and flat(p, pos(S.me())) > 200 then no = "that is too far away" end
    local r, deg
    if not no then r, deg = vh.road_near({x = p.x, y = p.y, z = p.z}, 100) if not r then no = "no road leads there" end end
    if not no and fire(j) == "it burns" then no = "it burns on" end
    if not no and long(j.car) then no = "it is too big for the tow truck" end
    if not no and not claim(j) then no = "somebody else has a claim on that car" end
    if no then
      log("not towed: %s", no)
      if j.police and not T.why(j.car) and aside(j) then return tell(j, "waiting", "when nobody looks") end
      if j.mine then H.say("no tow truck: " .. no) end
      return tell(j, "none", no)
    end
    local way = math.rad(deg or 0)
    local far = {x = r.x - math.sin(way) * 17, y = r.y + math.cos(way) * 17, z = r.z}      -- it stops ahead of the car: the hook is at its rear
    local ahead, adeg = vh.road_near(far)
    if not ahead or flat(ahead, p) < 11 or flat(ahead, p) > 40 or math.abs(ahead.z - r.z) > 4 or math.cos(math.rad(adeg or 0) - way) < 0 then ahead, adeg = far, deg end
    j.ahead, j.way = {x = ahead.x, y = ahead.y, z = ahead.z}, math.rad(adeg or 0)
    if j.place then j.goal = {x = j.place.x, y = j.place.y, z = j.place.z or p.z} end
    local kind = H.service.KINDS.tow
    j.kind, j.look, j.at = kind, p, p
    j.own = function(why) T.callOff(j, why) end
    run = j
    H.service.take(j)
    tell(j, "coming")
    local size = K.box(j.car)
    j.unit = crews.send{name = kind.name, cars = X.cars(), dress = X.dress, people = kind.people, count = 1, near = 90, away = 200, park = 9, reach = 2.8, speed = 15.0, colour = kind.colour, siren = "off", calm = true,
      patience = 120, tries = 1, goal = function() return run == j and j.ahead or nil end,
      place = function() return there(j.car) and n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", j.car, {x = size.high.x + 0.9, y = 0.8, z = 0.0}) or nil end,
      work = work(j), aboard = aboard(j), ended = ended(j)}
    log("%s for %s, %s, %s", j.to, j.from, ({[1] = "light", [2] = "heavy"})[T.weight(j.car)] or "large", j.held and "held" or j.lent and "lent" or "not held")
  end
  local asks = false
  function next_()
    if run or #line == 0 then return end
    if H.service.job() then return vh.after(3000, function() next_() end) end      -- a mechanic is out: wait for them
    local first
    for i, x in ipairs(line) do if not burning(x) then first = i break end end
    if not first then                            -- each of them burns: asked again, by one clock only
      if not asks then asks = true vh.after(2000, function() asks = false next_() end) end
      return
    end
    start(table.remove(line, first))
    if not run and #line > 0 then vh.after(500, function() next_() end) end
  end
  local function has(car)
    for _, l in ipairs({{run or nil}, line, later}) do for _, x in ipairs(l) do if same(x.car, car) then return true end end end
    for _, k in ipairs(kept) do if same(k.car, car) then return true end end
    return false
  end
  local function queue(j)
    local no = has(j.car) and "it is being fetched already" or #line >= WAITING and "too many wait for one"
    if no then
      if j.mine then H.say("no tow truck: " .. no) end
      return tell(j, "none", no)
    end
    line[#line + 1] = j
    if run or #line > 1 or H.service.job() then
      tell(j, "waiting", tostring(#line - 1 + (run and 1 or 0)))
      if j.mine then H.say("the tow truck has something else to do first. It comes to you after that") end
    elseif not burning(j) and j.mine then H.say("a tow truck is on its way") end
    next_()
    return j
  end
  function T.callOff(j, why)
    if j.h and j.mine then return fails(j, why) end      -- it hangs at the hook already: it is put down here and fetched later
    if j.unit then return crews.over(j.unit, why) end
    if run == j then run = nil H.service.give(j) end
    cut(line, j)
    giveBack(j)
    tell(j, "none", why)
  end
  function T.cancel(id, why)                     -- "service_done" for one that only waits
    for _, l in ipairs({line, later}) do for i = #l, 1, -1 do local x = l[i] if x.id == id then table.remove(l, i) giveBack(x) x.done = true tell(x, "none", why or "called off") end end end
  end

  -- ---------------------------------------------------------------- who asks
  local function byName(key)
    if type(key) ~= "string" and type(key) ~= "number" then return key end
    local last = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    if last and last ~= 0 and tostring(last) == tostring(key) then return last end
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do if tostring(v) == tostring(key) then return v end end
  end
  local function isMine(car)
    local me = S.me()
    return same(car, n("PLAYER::GET_PLAYERS_LAST_VEHICLE")) or me ~= nil and same(car, S.car(me))
  end
  function T.stolen(car) return try("VEHICLE::IS_VEHICLE_STOLEN", car) == true end
  local OWNER = "The control room finds another owner for this car"
  function T.takes(v) return cfg.towing ~= false and type(v) == "table" and v.kind == "tow" and (v.car ~= nil or v.ask == true or v.clear == true) end
  function T.ask(v, hear)
    if v.clear then return T.clear(v, hear) end
    local j = {id = v.id, from = tostring(v.from or "a mod"):sub(1, 40), hear = hear, to = type(v.to) == "table" and "place" or v.to or "away", lent = v.lent == true, police = v.police == true, orders = {}}
    if v.ask then return T.dialog(j) end
    local function no(why) if j.mine then H.say("no tow truck: " .. why) end tell(j, "none", why) end
    j.car = byName(v.car)
    if not there(j.car) then return no("the car is gone") end
    j.mine = isMine(j.car) and not j.lent
    if j.to == "pound" and not j.mine then j.to = "away" end      -- somebody else's is nothing you could fetch: it only goes
    if j.mine and j.to == "away" then return no("that is your own car") end      -- never lost
    if not j.mine and not j.lent and (j.to == "garage" or j.to == "home" or j.to == "place") then return no("it is not your car") end      -- nobody has a car stolen for them
    if not j.mine and not j.lent and not j.police and not T.broken(j.car) then return no("it has not broken down") end
    if j.to ~= "away" and j.to ~= "asker" then
      local place, why = T.place(v.to, pos(j.car))
      if not place then return no(why) end
      j.place = place
    end
    if j.to == "pound" then j.fee, j.police = S.cost(POUND), true
    elseif j.mine and j.to ~= "asker" then
      if T.stolen(j.car) then return no(OWNER) end
      j.price = T.price(j.car, j.place)
    end
    return queue(j)
  end

  function T.near()                              -- a broken car of somebody else, near you
    local me = S.me()
    if not me then return end
    local best, far
    for _, v in ipairs(vh.nearby_vehicles(NEAR + 5, 16)) do
      local d = there(v) and flat(pos(v), pos(me))
      if d and d <= NEAR and (not far or d < far) and not isMine(v) and speed(v) < 0.5 and wheeled(v) and T.broken(v) then best, far = v, d end
    end
    return best
  end
  function T.offers()                            -- what they can do for you here: {id, text, sub, right, why}
    T.find()
    local list, car, me = {}, H.carhelp.car(), S.me()
    local no = H.busy()
    local truck = not run and not H.service.job() and H.service.whyNot("tow")
    no = no or truck and "Nobody can come: " .. truck or nil
    local ours = not car and "Your car has to be within " .. H.distText(NEAR) or T.stolen(car) and OWNER or T.why(car, true)
    for _, o in ipairs({{"garage", "Take it to a garage"}, {"home", "Take it to my home"}}) do
      local place, why = nil, nil
      if me then place, why = T.place(o[1], pos(me)) end
      list[#list + 1] = {id = o[1], text = o[2], sub = place and place.name .. ", " .. H.distText(flat(place, pos(me))) or nil, right = place and car and "$" .. (T.yours(car, T.price(car, place))) or nil, why = no or ours or why}
    end
    local other = T.near()
    list[#list + 1] = {id = "other", text = "Somebody else's car", sub = other and "It is " .. T.broken(other) or nil, right = "$0", why = no or not other and "Only for a car that has broken down, within " .. H.distText(NEAR) or T.why(other)}
    return list
  end
  local function owner(car)                      -- whose it is: at the wheel, or beside it
    local at = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1)
    if at and at ~= 0 and not story(at) and not same(at, S.me()) and S.alive(at) then return at end
    local best, far
    for _, p in ipairs(vh.nearby_people(30, 16)) do
      local d = S.alive(p) and not story(p) and flat(pos(p), pos(car))
      if d and d < 10 and (not far or d < far) then best, far = p, d end
    end
    return best
  end
  function T.report(j, car)                      -- somebody else's: is anybody hurt?
    j.car, j.to, j.mine = car, "away", false
    local function go(hurt)
      if not there(car) or not T.broken(car) then H.say("no tow truck: that car has not broken down") return tell(j, "none", "it has not broken down") end
      j.owner = owner(car)
      if hurt then
        H.service.send({id = tostring(j.id) .. ":hurt", from = "City services", kind = "ambulance", at = pos(car)})
        H.say("an ambulance comes first, then the tow truck")
        local since = vh.ticks()
        local function look()                    -- the tow truck waits until they have been looked after
          if H.service.job("ambulance") and vh.ticks() - since < 90000 then return vh.after(2000, look) end
          if j.told ~= "none" then queue(j) end
        end
        return vh.after(4000, look)
      end
      H.say("a tow truck comes for that car. It costs you nothing")
      if j.owner and S.car(j.owner) then n("TASK::TASK_LEAVE_ANY_VEHICLE", j.owner, 0, 0) end
      queue(j)
    end
    local id = vh.has("decide") and vh.decide{title = "Tow service", text = "It is " .. tostring(T.broken(car)) .. ". Is anybody hurt?", options = {{id = "no", text = "No, nobody is hurt"}, {id = "yes", text = "Yes, somebody is hurt"}},
      confirm = "Say it", cancel = "Never mind", seconds = 40, on_answer = function(pick) if pick then go(pick == "yes") else tell(j, "none", "you hung up") end end}
    if not id then go(false) end
  end
  local function fresh(j) count = count + 1 return j or {id = H.ID .. ":tow" .. count, from = "City services", orders = {}} end
  function T.choose(id, j)
    j = fresh(j)
    local function no(why) H.say("no tow truck: " .. why) return tell(j, "none", why) end
    if id == "run" then tell(j, "none", "it is made to run again") return H.carhelp.call("tow") end
    if id == "other" then
      local car = T.near()
      if not car then return no("no such car is near you") end
      if T.why(car) then return no(T.why(car)) end
      return T.report(j, car)
    end
    for _, o in ipairs(T.offers()) do
      if o.id == id then
        if o.why then return no(o.why) end
        j.car, j.to, j.mine = H.carhelp.car(), id, true
        j.place = T.place(id, pos(j.car))
        j.price = T.price(j.car, j.place)
        return queue(j)
      end
    end
  end
  function T.dialog(j)                           -- by phone: what is it about?
    j = fresh(j)
    tell(j, "asking")
    T.find()
    vh.after(700, function()                     -- Map markers and Homes answer a moment later
      local options, first = {}, nil
      for _, o in ipairs(T.offers()) do
        if o.why then first = first or o.why else options[#options + 1] = {id = o.id, text = o.text, right = o.right, sub = o.sub} end
      end
      if not H.carhelp.why("tow") then table.insert(options, math.min(#options + 1, 3), {id = "run", text = "Only make it run again", right = H.carhelp.price("tow")}) end
      if #options == 0 then
        H.say("no tow truck: " .. first)
        return tell(j, "none", first)
      end
      local id = vh.has("decide") and vh.decide{title = "Tow service", text = "What can we do for you?", options = options, confirm = "Send them", cancel = "Never mind", seconds = 60,
        on_answer = function(pick) if pick then T.choose(pick, j) else tell(j, "none", "you hung up") end end}
      if not id then tell(j, "none", "not just now") end
    end)
    return j
  end

  -- ---------------------------------------------------------------- the road has to be free
  local function inRoad(at)
    local r = vh.road_near({x = at.x, y = at.y, z = at.z})
    return r ~= nil and r ~= false and flat(r, at) < 5.0 and math.abs(r.z - at.z) < 4
  end
  function T.blocking(at)                        -- what stands in the road there and will not drive on by itself, the nearest first
    local list = {}
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do
      if there(v) and not isMine(v) and speed(v) < 0.5 and wheeled(v) and not has(v) then
        local p = pos(v)
        if flat(p, at) < BLOCK and math.abs(p.z - at.z) < 6 and T.broken(v) and inRoad(p) and not T.why(v) then list[#list + 1] = {car = v, far = flat(p, at)} end
      end
    end
    table.sort(list, function(a, b) return a.far < b.far end)
    return list
  end
  function T.clear(v, hear)                      -- the first two by truck, the others when nobody looks
    local g = {id = v.id, from = tostring(v.from or "a mod"):sub(1, 40), hear = hear, since = vh.ticks(), open = {}, orders = {}}
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and v.at or S.me() and pos(S.me())
    local no = cfg.roadclear == false and "it is switched off" or H.busy()
    local list = not no and at and T.blocking({x = at.x, y = at.y, z = tonumber(at.z) or 0}) or {}
    if #list == 0 then tell(g, "none", no or "nothing blocks the road") return end
    log("%d cars block the road", #list)
    groups[#groups + 1] = g
    for i, c in ipairs(list) do
      local j = {id = tostring(v.id) .. ":" .. i, from = g.from, car = c.car, to = "away", group = g, orders = {}, police = true}
      if i <= 2 then g.open[j] = true queue(j) elseif aside(j) then tell(j, "waiting", "when nobody looks") end
    end
    tell(g, "coming")
    return g
  end
  function T.clearing(g) return g ~= nil and not g.over end

  -- Your own car when they took you: it stands in the road, and nobody drives it away.
  local taken                                    -- {car}; false: there is none
  vh.on("own_arrest_state", function(_, v)
    if type(v) ~= "table" then return end
    if v.state ~= "over" and v.state ~= "refused" then
      if taken == nil then
        local car, me = n("PLAYER::GET_PLAYERS_LAST_VEHICLE"), S.me()
        taken = cfg.impound == true and me and there(car) and flat(pos(car), pos(me)) < 60 and not T.stolen(car) and {car = car} or false
      end
      return
    end
    local t = taken
    taken = nil
    if v.state ~= "over" or v.how ~= "done" or not t or cfg.impound ~= true or has(t.car) or T.why(t.car, true) or not inRoad(pos(t.car)) then return end
    local place = T.place("pound", pos(t.car))
    if place and aside({id = H.ID .. ":pound", from = "City services", car = t.car, to = "pound", mine = true, place = place, fee = S.cost(POUND), orders = {}, police = true, told = "waiting"}) then
      log("your car is taken to %s", place.name)      -- you are at the station: nobody sees them do it
    end
  end)

  -- ---------------------------------------------------------------- twice a second
  local function mended(k)
    local car = k.car
    n("VEHICLE::SET_VEHICLE_FIXED", car)
    n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", car, 1.0)
    for w = 0, 5 do try("VEHICLE::SET_VEHICLE_TYRE_FIXED", car, w) end
    local sum = S.cost(MEND)
    local how, paid, why = H.bill("Garage", sum)
    vh.emit("car_mended", {from = H.ID, key = tostring(vh.model_key(car)), car = tostring(car), at = {x = k.place.x, y = k.place.y, z = k.place.z or 0}, name = k.place.name, sum = sum})
    vh.note{kind = "receipt", title = "Your car is ready", text = "It stands at " .. k.place.name .. ". " .. H.billSay(how, paid, why), amount = "$" .. sum}
    k.to, k.ready = "home", nil                  -- from now on it only waits for you
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", car, 1)
    if k.panel then vh.note_close(k.panel) k.panel = nil end
  end
  local function waitThere(k, left)
    k.asked = true
    k.panel = vh.decide{title = k.place.name, text = "They still work on your car. It is ready in " .. math.ceil(left) .. " min.", options = {{id = "wait", text = "I wait for it"}, {id = "go", text = "I come back later"}}, confirm = "Choose", cancel = "Later", seconds = 30,
      on_answer = function(id)
        k.panel = nil
        if id ~= "wait" or H.busy() then return end
        vh.after(0, function()
          dark = true
          vh.dim(1, 700, "You wait until it is ready ...")
          vh.wait(1200)
          if dark and k.ready and not H.busy() then H.pass(math.max(1, math.ceil(k.ready - S.minute()))) end
          light()
        end)
      end}
  end
  local function look(k, me)                     -- one that stands somewhere for you
    if not there(k.car) then
      unmark(k)
      cut(kept, k)
      log("%s: the game took the car away", k.to)
      return H.say("your towed car is not there any more. You pay nothing more for it")
    end
    local at = pos(me)
    if not k.set and flat(at, k.place) < KNOWN and stand(k.car, k.place) then k.set = true log("%s: set beside the road", k.to) end
    if k.aside and hidden(pos(k.car)) and stand(k.car, k.place) then k.aside = nil end      -- it was left in the lane
    if same(S.car(me), k.car) then return drop(k, "you drive it") end
    local close = k.set and flat(at, pos(k.car)) or 9999
    if k.to == "garage" then
      local left = k.ready - S.minute()
      if left <= 0 then return mended(k) end
      if not k.asked and close < 12 and foot(me) and S.free() and vh.has("decide") then waitThere(k, left) end
    elseif k.to == "pound" then
      if k.set and not k.prompt then
        k.prompt = vh.prompt{text = "Get your car back", price = "$" .. k.fee, entity = k.car, radius = 5, on_use = function()
          local ok, why = vh.cash_take(k.fee)
          if not ok then return vh.notify("Not paid: " .. tostring(why)) end
          vh.emit("expense", {from = H.ID, what = "a towed car", sum = k.fee, t = S.minute()})
          vh.notify("The car is yours again")
          told(k, true)
          drop(k, "paid")
        end}
      end
    elseif close < 10 then drop(k, "you are there") end
  end
  function T.tick(now)
    local me = S.me()
    if not me or dead(me) then return end
    local j = run
    if j and not j.done then
      local scene = H.incident and H.incident.now()
      local why = H.busy() or not there(j.car) and "the car is gone" or not j.h and (j.mine and same(S.car(me), j.car) and speed(j.car) > 3 and "you drove off"
        or flat(pos(me), pos(j.car)) > 220 and "you are far away") or scene and scene.danger and flat(scene.at, pos(j.car)) < 60 and "it is dangerous there"      -- far away nothing is loaded: nobody can work there
      if why then T.callOff(j, why) end
    end
    j = run
    if j and j.told == "coming" and j.unit and (j.unit.state == "out" or j.unit.state == "walking") then tell(j, "near") end
    if j and now - (T.counted or -9e9) > 5000 then T.counted = now H.service.count() end      -- the other mods count these two as well
    if j and j.mine then
      j.lineOn = true
      vh.task_line("tow", {left = "Tow truck", mid = j.told == "coming" and "On its way" .. (j.unit and j.unit.far and ", " .. H.distText(j.unit.far) or "") or j.step == "haul" and j.left and j.place.name .. ", " .. H.distText(j.left)
        or j.step == "haul" and "They drive off with your car" or "They load your car onto the truck", right = j.price and "$" .. (T.yours(j.car, j.price)) or nil})
    end
    if not H.mission() then
      for i = #later, 1, -1 do
        local x = later[i]
        local function out(why) table.remove(later, i) giveBack(x) x.done = true tell(x, "gone", why) end
        if not there(x.car) then out("it is gone")
        elseif same(S.car(me), x.car) then out("you drive it")
        elseif now - x.lateAt > LATER then
          out("nobody could fetch it")
          if x.mine then H.say("nobody could fetch your car. It stays where it is and costs nothing") end
        else
          if hidden(pos(x.car)) then x.unseen = x.unseen or now else x.unseen = nil end
          if x.unseen and now - x.unseen > UNSEEN and not fire(x) then table.remove(later, i) deliver(x) end
        end
      end
      for i = #kept, 1, -1 do local k = kept[i] if k then look(k, me) end end
    end
    for i = #groups, 1, -1 do
      local g = groups[i]
      if not next(g.open) or now - g.since > GROUP then
        for w = #line, 1, -1 do                  -- they do not wait any longer: the rest goes when nobody looks
          local x = line[w]
          if x.group == g then table.remove(line, w) aside(x) end
        end
        g.over = true
        table.remove(groups, i)
        tell(g, "gone")
      end
    end
  end
  vh.every(500, function() if (run or #later > 0 or #kept > 0 or #groups > 0) and not (vh.has("paused") and vh.paused()) then T.tick(vh.ticks()) end end)

  -- ---------------------------------------------------------------- what the app and the page say
  function T.on() return run ~= nil and run.mine == true end
  function T.lines()                             -- what stands somewhere for you: {text, sub, right, place}
    local list = {}
    for _, k in ipairs(kept) do
      local left = k.ready and math.ceil(k.ready - S.minute())
      list[#list + 1] = {text = k.to == "garage" and "Your car is being mended" or k.to == "pound" and "Your car is with the police" or "Your towed car", sub = k.place.name, right = left and (left > 0 and "in " .. left .. " min" or "ready") or k.to == "pound" and "$" .. k.fee or nil, place = k.place}
    end
    return list
  end
  function T.text()
    if run then return (run.told == "coming" and "on its way" or run.step == "haul" and "drives off with a car" or "at work") .. (#line > 0 and ", " .. #line .. " more waiting" or "") end
    if #kept > 0 then return "your car is at " .. kept[1].place.name end
    if #later > 0 then return #later .. " still to be fetched" end
    return "not needed"
  end
  -- You are down, a load, another one is played: what is under way ends, what stands somewhere for you stays. all: the part itself ends.
  function T.stop(why, loaded, all)
    light()
    local waits = line
    line = {}
    for _, x in ipairs(waits) do tell(x, "none", why) end
    if run then T.callOff(run, why) end
    if loaded then
      for i = #later, 1, -1 do if not there(later[i].car) then table.remove(later, i) end end
      for i = #kept, 1, -1 do if not there(kept[i].car) then unmark(kept[i]) table.remove(kept, i) end end
    end
    if all then
      for _, x in ipairs(later) do giveBack(x) end
      later = {}
      for i = #kept, 1, -1 do
        local k = kept[i]
        if there(k.car) and not k.set then       -- it hangs far away where nothing is loaded: back to a road near you
          local me = S.me()
          local at, way = nil, nil
          if me then at, way = S.approach(pos(me), 30, 80) end
          n("ENTITY::FREEZE_ENTITY_POSITION", k.car, false)
          if at then onRoad(k.car, at, way) end
        end
        drop(k, why)
      end
      K.stop()
      X.stop()
    end
    for _, g in ipairs(groups) do g.over = true tell(g, "gone", why) end
    groups, taken = {}, nil
  end
  vh.on("slept", function() if run and run.h then reckon(run, "you slept") elseif run then T.callOff(run, "you slept") end end)
  return T
end
