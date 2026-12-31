-- Test of City services, the tow service (hook.lua, truck.lua, tow.lua). test.lua loads it with its own world: nothing is spawned, a car hangs where it is
-- told to. What only the game can answer, whether it really hangs still, is in tow_real_test.lua.
return function(T, W)
  local BAD, NEXT, THIRD, FOURTH, SHELL, HURT = 900201, 900202, 900203, 900204, 900210, 900211
  local DRIVE = "TASK::TASK_VEHICLE_DRIVE_TO_COORD"
  local GARAGE = {name = "A garage", x = 1200, y = 0, ground = 5}
  local SMALL, LARGE, BIKE, BUS = {{x = -0.9, y = -2.2, z = -0.6}, {x = 0.9, y = 2.2, z = 0.8}}, {{x = -1.2, y = -3.4, z = -1.1}, {x = 1.2, y = 3.4, z = 1.6}}, {{x = -0.4, y = -1.1, z = -0.5}, {x = 0.4, y = 1.1, z = 0.6}}, {{x = -1.3, y = -6, z = -1.5}, {x = 1.3, y = 6, z = 1.9}}
  local w, s
  local function P() return T.need("H", "=tow").tow end
  local function heard(id) return W.heard(id) end
  local function said(id, state) return (" " .. heard(id) .. " "):find(" " .. state .. " ", 1, true) ~= nil end
  local function world(o)
    o = o or {}
    P().stop("the next case", false, true)
    W.crews()
    w, s = W.state()
    local H = T.need("H", "=tow")
    w.at[BAD], w.at[NEXT], w.at[THIRD], w.at[FOURTH] = {x = 20, y = 0, z = 5}, {x = 22, y = 5, z = 5}, {x = 14, y = -6, z = 5}, {x = 30, y = -8, z = 5}
    w.engine, w.size, w.gone_, w.adopted, w.last, w.cars, w.turn = {[BAD] = 0.1, [NEXT] = 0.1, [THIRD] = 0.1, [FOURTH] = 0.1}, {}, {}, {}, BAD, {BAD}, {}
    w.hung, w.locks, w.fixed_, w.frozen_, w.sits, w.deleted = nil, {}, {}, {}, {}, {}
    local sizes = T.need("sizes", "=hook") for k in pairs(sizes) do sizes[k] = nil end
    local own = W.own
    local function at(e)
      if w.hung and w.hung[1] == e then local t = w.at[W.CAR] return {x = t.x + w.hung[3].x + (w.shake or 0), y = t.y + w.hung[3].y, z = t.z + w.hung[3].z} end
      if w.inside[e] then return w.at[W.CAR] end
      return w.at[e] or s.at
    end
    local function place(e, p) if e == W.ME() then s.at = {x = p.x, y = p.y, z = p.z} else w.at[e] = {x = p.x, y = p.y, z = p.z} end if e == W.CAR then w.puts = (w.puts or 0) + 1 end end
    own("ENTITY::GET_ENTITY_COORDS", function(e) return at(e) end)
    own("ENTITY::SET_ENTITY_COORDS", place) own("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", place)
    own("ENTITY::DOES_ENTITY_EXIST", function(e) return not w.gone_[e] end)
    own("ENTITY::GET_ENTITY_HEADING", function(e) return w.turn[e] or 0.0 end)
    own("ENTITY::GET_ENTITY_ROTATION", function() return {x = 0.0, y = w.rolled or 0.0, z = 0.0} end)
    own("ENTITY::SET_ENTITY_ROTATION", function(_, r) w.lies = r end)
    own("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function(e) return e == w.over_ and -0.9 or 1.0 end)
    own("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function(e) return e == W.CAR and w.high or nil end)
    own("ENTITY::GET_ENTITY_SPEED", function(e) return e == w.rolls and 9.0 or 0.0 end)
    own("ENTITY::IS_ENTITY_IN_WATER", function(e) return e == w.wet end)
    own("ENTITY::ATTACH_ENTITY_TO_ENTITY", function(e, to, _, off, r) w.hooks = (w.hooks or 0) + 1 if e == SHELL then w.worn = {off = off} return end if w.slips then return end w.hung = {e, to, off, r} end)
    own("ENTITY::DETACH_ENTITY", function(e) if w.hung and w.hung[1] == e then w.at[e] = at(e) w.hung = nil w.letGo = (w.letGo or 0) + 1 end end)
    own("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", function(e) return w.hung ~= nil and w.hung[1] == e end)
    own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) w.frozen_[e] = on end)
    own("ENTITY::SET_ENTITY_VISIBLE", function(e, on) w.hidden = w.hidden or {} w.hidden[e] = not on end) own("ENTITY::SET_ENTITY_COLLISION", function() end)
    own("ENTITY::GET_ENTITY_HEALTH", function(e) return e == SHELL and (w.shellHealth or 1000) or s.health end)
    own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function(e) return w.engine[e] or 1.0 end)
    own("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(e, v) w.engine[e] = v end)
    own("VEHICLE::IS_VEHICLE_DRIVEABLE", function() return true end) own("VEHICLE::IS_VEHICLE_TYRE_BURST", function() return false end)
    own("VEHICLE::SET_VEHICLE_FIXED", function(e) w.fixed_[e] = true end) own("VEHICLE::SET_VEHICLE_TYRE_FIXED", function() end)
    own("VEHICLE::SET_VEHICLE_DOORS_LOCKED", function(e, v) w.locks[e] = v end) own("VEHICLE::SET_VEHICLE_HANDBRAKE", function() end)
    own("VEHICLE::IS_VEHICLE_STOLEN", function(e) return e == w.hot end)
    own("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return false end) own("VEHICLE::IS_THIS_MODEL_A_TRAIN", function() return false end)
    own("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(car, seat) return seat == -1 and w.sits[car] or nil end)
    own("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return w.last end)
    own("PED::GET_VEHICLE_PED_IS_USING", function(e) if e == W.ME() then return w.mine end for car, p in pairs(w.sits) do if p == e then return car end end return w.inside[e] and W.CAR or nil end)
    own("PED::IS_PED_ON_FOOT", function(e) return e ~= W.ME() or w.mine == nil end) own("PED::IS_PED_IN_ANY_VEHICLE", function(e) return w.inside[e] == true end)
    own("PED::SET_PED_INTO_VEHICLE", function(e, car) if e == W.ME() then w.mine = car else w.inside[e] = true end end)
    own("TASK::TASK_ENTER_VEHICLE", function(e, car) if e == W.ME() then w.mine = car else w.inside[e] = true end end)
    own("TASK::TASK_LEAVE_ANY_VEHICLE", function(e)
      if e == W.ME() then w.mine = nil w.told_out = (w.told_out or 0) + 1 return end
      for car, p in pairs(w.sits) do if p == e then w.sits[car] = nil w.at[e] = {x = w.at[car].x + 2, y = w.at[car].y, z = 5} return end end
      w.inside[e] = nil w.at[e] = {x = w.at[W.CAR].x, y = w.at[W.CAR].y, z = 5}
    end)
    own(DRIVE, function(_, _, to) if w.stuck then return end w.at[W.CAR] = {x = to.x, y = to.y + (w.past or 2), z = to.z} w.goals = w.goals or {} w.goals[#w.goals + 1] = {x = to.x, y = to.y} end)
    own("TASK::TASK_VEHICLE_DRIVE_WANDER", function() w.wanders = (w.wanders or 0) + 1 local p = w.at[W.CAR] w.at[W.CAR] = {x = p.x, y = p.y + 170, z = p.z} end)
    own("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", function(e, to) w.at[e] = {x = to.x, y = to.y, z = 5} end) own("TASK::TASK_GO_TO_ENTITY", function(e) w.at[e] = {x = 21, y = 0.8, z = 5} end)
    T.fakeVh("road_near", function(p) if w.lost then return nil end return {x = w.kerb and p.x + w.kerb or p.x, y = p.y, z = 5}, 0 end)
    T.fakeVh("model_key", function(e) return math.type(e) == "integer" and e or 1 end)
    T.fakeVh("model_size", function(k) local z = w.size[k] or SMALL return z[1], z[2] end)
    T.fakeVh("adopt", function(e) if w.claimed == e then return false, "taken" end w.adopted[e] = true return true end)
    T.fakeVh("release", function(e) w.released = w.released + 1 w.adopted[e] = nil return true end)
    T.fakeVh("delete", function(e) w.deleted[e] = true return true end)
    T.fakeVh("nearby_vehicles", function() return w.cars end)
    T.fakeVh("world_to_screen", function() if w.view then return 0.5, 0.5 end return nil end)
    T.fakeVh("say", function() return true end)
    T.fakeVh("prompt", function(q) w.prompts = w.prompts or {} w.prompts[#w.prompts + 1] = q return 900100 + #w.prompts end)
    T.fakeVh("dim", function(a) w.dark = a return true end)
    T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({0, W.DRIVER, W.ONE})[w.spawned] or HURT end)
    T.emit("place_found", {["for"] = H.ID .. ".garage", list = {GARAGE, {name = "Another", x = -4000, y = 0, ground = 5}}})
    T.emit("places", {from = "Homes", list = {{name = "My flat", x = 0, y = 2020, z = 5}, {name = "For sale: a villa", x = 10, y = 10, z = 5}}})
    T.need("cfg").towing, T.need("cfg").roadclear, T.need("cfg").impound = true, true, o.impound == true
    T.later(function() P().stop("the test is over", false, true) end)
    T.purse(1000) T.mark()
    return H
  end
  local function ask(id, v) v = v or {} v.id, v.from, v.kind = id, "a test", "tow" T.emit("service_ask", v) T.wait(60) end
  local function till(ms, f) return T.till(ms, f) == true end
  local function near(a, b, most) return a ~= nil and b ~= nil and math.abs(a - b) <= (most or 0.02) end

  -- ---------------------------------------------------------------- where it hangs
  T.case("towing: where the car hangs", function()
    local K = T.need("K", "=hook")
    local t = {low = {x = -1.331, y = -3.292, z = -1.148}, high = {x = 1.331, y = 3.286, z = 0.821}, tall = 1.148}
    for name, z in pairs({small = SMALL, large = LARGE}) do
      local c = {low = z[1], high = z[2], tall = -z[1].z}
      for _, back in ipairs({false, true}) do
        local p = K.plan(t, c, back)
        local off, r = K.at(p, 0)
        local what = name .. (back and " by its rear" or " by its front") .. ": "
        T.ok(what .. "it stands clear of the pickup", off.y + c.high.y <= t.low.y - 0.2 and off.y + c.high.y > t.low.y - 0.6, string.format("%.2f", t.low.y - off.y - c.high.y))
        local deg = math.deg(math.abs(p.pitch)) T.ok(what .. "one end is lifted a little", deg >= 4 and deg <= 9 and (p.pitch < 0) == back, string.format("%.1f", deg))
        -- the axle that stays down: its wheels just over the road
        local down = p.z - 0.6 * (back and c.high.y or -c.low.y) * math.sin(math.abs(p.pitch)) - c.tall * math.cos(p.pitch) + t.tall
        T.ok(what .. "the other wheels are on the road", near(down, 0.03, 0.01), string.format("%.3f", down))
        T.ok(what .. "turned right", near(math.abs(r.z), back and math.pi or 0, 0.001))
      end
    end
    local p = K.plan(t, {low = SMALL[1], high = SMALL[2], tall = 0.6}, false)
    local a, b = K.at(p, 0), K.at(p, math.rad(30)) T.ok("in a bend it stays at the hook", near(math.sqrt(b.x ^ 2 + (b.y - p.hook) ^ 2), p.hook - a.y, 0.001) and b.x > 0)
    T.ok("never further than 55 degrees", near(K.at(p, 3).x, K.at(p, math.rad(55)).x, 0.001))
    local axle, head = K.pull({x = 0, y = -4}, {x = 0, y = 1}, 4) T.ok("it follows like a trailer: straight", near(axle.y, -3) and near(head, 0))
    axle, head = K.pull({x = 0, y = -4}, {x = -2, y = 0}, 4) T.ok("and to the left into a left bend", head > 0.3 and head < 0.6 and axle.x < 0, string.format("%.2f", head))
  end)

  -- ---------------------------------------------------------------- your car
  T.case("towing: your car to a garage, on the hook", function()
    local H = world() w.view = true w.asked = nil
    ask("a", {car = tostring(BAD), to = "garage"})
    T.ok("it comes", said("a", "coming") and T.told("a tow truck is on its way"), heard("a"))
    T.ok("it hangs at the hook", till(20000, function() return w.hung ~= nil end) and w.hung[1] == BAD and w.hung[2] == W.CAR, heard("a"))
    T.ok("you are asked how you get on", till(4000, function() return w.asked ~= nil end) and w.asked.options[1].id == "ride")
    if not w.asked then return end
    w.asked.on_answer("stay")
    T.ok("they drive off with it to the garage", till(6000, function() return said("a", "towing") end) and w.goals[#w.goals].x == 1200, heard("a"))
    T.ok("and it is delivered", till(9000, function() return said("a", "delivered") end) and w.hung == nil, heard("a"))
    T.ok("$160 are paid: the truck, one kilometre", vh.cash() == 840, vh.cash() .. " " .. T.notices())
    T.ok("locked while they mend it, nothing mended yet", w.locks[BAD] == 2 and not w.fixed_[BAD] and #P().lines() == 1 and P().lines()[1].right == "in 90 min", P().lines()[1] and P().lines()[1].right)
    s.clock = s.clock + 91 T.ok("an hour and a half later it is ready, for $250", till(4000, function() return w.fixed_[BAD] == true end) and vh.cash() == 590 and w.locks[BAD] == 1 and w.engine[BAD] == 1.0, tostring(vh.cash()))
    T.ok("Car care hears of it", T.sent("car_mended") == 1 and select(2, T.sent("car_mended")).key == tostring(BAD))
    s.at = {x = w.at[BAD].x + 3, y = w.at[BAD].y, z = 5} T.ok("you are there: it is yours, the marker goes", till(3000, function() return #P().lines() == 0 end) and w.adopted[BAD] == nil)
    T.ok("nothing of it is left", H.hook.count() == 0 and till(6000, function() return H.service.job() == nil end), tostring(H.hook.count()))
  end)
  T.case("towing: you ride along in the tow truck", function()
    world() w.view, w.stuck = true, false
    ask("a", {car = tostring(BAD), to = "home"})
    T.ok("asked", till(20000, function() return w.asked ~= nil end)) if not w.asked then return end
    W.own(DRIVE, function(_, _, to) w.goals[#w.goals + 1] = to end)      -- on its way now, and nowhere yet
    w.asked.on_answer("ride")
    T.ok("you sit in it", till(5000, function() return w.mine == W.CAR end) and till(5000, function() return said("a", "towing") end), heard("a"))
    T.ok("and may get off", till(6000, function() return w.prompts and w.prompts[#w.prompts].text == "Get off here" end))
    w.at[W.CAR] = {x = 0, y = 2015, z = 5} T.ok("there: you get out, and it stands at your home", till(6000, function() return said("a", "delivered") end) and till(5000, function() return w.mine == nil end) and P().lines()[1] ~= nil, heard("a"))
  end)
  T.case("towing: your car: far away the way is reckoned", function()
    world() ask("a", {car = tostring(BAD), to = "garage"})
    T.till(20000, function() return w.asked ~= nil end) if not w.asked then return T.ok("asked", false, heard("a")) end
    W.own(DRIVE, function() end) w.asked.on_answer("stay") T.till(5000, function() return said("a", "towing") end)
    w.view = true s.at = {x = 10, y = -100, z = 5} T.wait(800) T.ok("still in your picture: they drive", not said("a", "delivered"))
    w.view = false T.ok("out of sight: it stands there", till(5000, function() return said("a", "delivered") end) and w.at[BAD].x == 1200 and w.frozen_[BAD] == true, heard("a") .. " " .. w.at[BAD].x)
    s.at = {x = 1190, y = 30, z = 5} T.ok("you come near: on its wheels beside the road", till(4000, function() return w.frozen_[BAD] == false end))
  end)
  T.case("towing: your car: what is refused", function()
    local function no(what, v, text, set)
      world() if set then set() end
      ask("a", v or {car = tostring(BAD), to = "garage"}) T.wait(100)
      local last = w.service[#w.service] or {}
      T.ok(what, last.state == "none" and tostring(last.text):find(text, 1, true) ~= nil and w.spawned == 0 and vh.cash() == 1000, tostring(last.state) .. ", " .. tostring(last.text))
    end
    no("stolen", nil, "another owner", function() w.hot = BAD end)
    no("in the water", nil, "water", function() w.wet = BAD end)
    no("too big", nil, "too big", function() w.size[BAD] = BUS end)
    no("on two wheels", nil, "nothing for a tow truck", function() w.size[BAD] = BIKE end)
    no("it rolls", nil, "Stop the car", function() w.rolls = BAD end)
    no("no road", nil, "no road", function() w.lost = true end)
    no("in a mission", nil, "mission", function() s.mission = true end)
    no("with stars", nil, "olice", function() s.stars = 2 end)
    no("another mod has it", {car = tostring(NEXT), to = "away"}, "claim", function() w.cars = {NEXT} w.claimed = NEXT end)
    no("your own, when the game does not let us keep it", nil, "claim", function() T.fakeVh("adopt", function() return false, "full" end) end)
    no("not your car to your garage", {car = tostring(NEXT), to = "garage"}, "not your car", function() w.cars = {NEXT} end)
    no("somebody's car that drives", {car = tostring(NEXT), to = "away"}, "not broken down", function() w.cars, w.engine[NEXT] = {NEXT}, 1.0 end)
    no("your own is never taken away for good", {car = tostring(BAD), to = "away"}, "your own", nil)
    no("no such car", {car = "x", to = "garage"}, "gone", nil)
    world() T.need("cfg").towing = false ask("a", {car = tostring(BAD), to = "garage"}) T.ok("switched off: a truck comes as before, and no hook", P().text() == "not needed" and said("a", "coming"), heard("a"))
  end)
  T.case("towing: insurance, weight and money for the tow", function()
    world() local H = T.need("H", "=tow")
    T.ok("a small car, one kilometre: $160", P().price(BAD, {x = 1200, y = 0}) == 160, tostring(P().price(BAD, {x = 1200, y = 0})))
    w.size[NEXT] = LARGE T.ok("a large one costs more", P().weight(NEXT) > 1 and P().price(NEXT, {x = 1200, y = 0}) == 280, tostring(P().price(NEXT, {x = 1200, y = 0})))
    T.ok("without insurance all of it", P().yours(BAD, 160) == 160) T.emit("economy", {insured = {every = true}}) T.wait(60) T.ok("insured: $50 are yours", P().yours(BAD, 160) == 50) T.emit("economy", {insured = {cars = {}}}) T.wait(60) T.ok("but not for a car that is not on it", P().yours(BAD, 160) == 160)
    T.emit("economy", {}) T.ok("the shared bill does the rest", type(H.bill) == "function")
  end)

  -- ---------------------------------------------------------------- the hook that does not hold
  T.case("towing: a hook that does not hold", function()
    world() w.slips = true w.view = true
    ask("a", {car = tostring(BAD), to = "garage"})
    T.ok("it never hung: fetched later", till(25000, function() return said("a", "waiting") end) and P().text():find("still to be fetched", 1, true) ~= nil and w.adopted[BAD] == true, heard("a") .. ", " .. P().text())
    T.ok("while you look it stays", till(3000, function() return said("a", "delivered") end) == false and w.at[BAD].x < 100 and vh.cash() == 1000)
    w.view = false s.at = {x = 10, y = -100, z = 5} T.ok("nobody looks: it is at the garage, and paid", till(6000, function() return said("a", "delivered") end) and vh.cash() == 840, heard("a") .. " " .. vh.cash())
    world() w.view = true ask("a", {car = tostring(BAD), to = "garage"}) T.till(20000, function() return w.asked ~= nil end) if not w.asked then return T.ok("asked", false) end
    W.own(DRIVE, function() end) w.asked.on_answer("stay") T.till(4000, function() return said("a", "towing") end) w.shake = 2.5
    T.ok("it shakes on the way: let go on its wheels, fetched later", till(9000, function() return said("a", "waiting") end) and w.hung == nil and w.letGo == 1, heard("a")) T.ok("the menu says so", T.told("did not hold"))
    world() w.view = true ask("a", {car = tostring(BAD), to = "garage"}) T.till(20000, function() return w.asked ~= nil end) if w.asked then W.own(DRIVE, function() end) w.asked.on_answer("stay") end T.till(4000, function() return said("a", "towing") end) w.high = 3.5
    T.ok("the truck itself is thrown up: the same", till(9000, function() return said("a", "waiting") end) and w.hung == nil, heard("a"))
  end)
  T.case("towing: the car slides onto the bed, and something comes in between", function()
    local H = world() local K, solid = H.hook, {}
    local o = {deck = {rear = -5.2, front = 0.0, z = 0.30}}
    W.own("ENTITY::SET_ENTITY_COLLISION", function(e, on) solid[e] = on end)
    local function begin()
      w.at[W.CAR], w.gone_[W.CAR] = {x = 20, y = 12, z = 5}, nil
      vh.after(0, function() K.ramp(W.CAR, BAD, o, false) end)
      return T.till(3000, function() return solid[BAD] == false and w.frozen_[BAD] == true end)
    end
    T.ok("it touches nothing while it slides", begin()) T.ok("on the bed it is solid", till(9000, function() return solid[BAD] == true end))
    T.ok("once more", begin()) w.gone_[W.CAR] = true
    T.ok("the truck is gone: solid and loose, not through the road", till(1500, function() return solid[BAD] == true end) and w.frozen_[BAD] == false, tostring(solid[BAD]))
    T.ok("and once more", begin()) K.stop()
    T.ok("the part goes off: the same at once, nobody waits for a picture then", solid[BAD] == true and w.frozen_[BAD] == false, tostring(solid[BAD]))
    T.wait(7000)
  end)
  T.case("towing: the tow truck stops on the wrong side", function()
    world() w.past = -30 w.view = true ask("a", {car = tostring(BAD), to = "asker"})
    T.ok("put ahead of the car, behind a dark picture", till(25000, function() return w.hung ~= nil end) and w.dark ~= nil and w.at[W.CAR].y > w.at[BAD].y, heard("a"))
    T.ok("the picture is bright again", till(4000, function() return w.dark == 0 end))
  end)

  -- ---------------------------------------------------------------- what comes in between
  T.case("towing: a tow that is interrupted", function()
    local function broken(what, act, whenHung, state)
      world() w.view = true ask("a", {car = tostring(BAD), to = "garage"})
      if whenHung then T.till(20000, function() return w.asked ~= nil end) if w.asked then W.own(DRIVE, function() end) w.asked.on_answer("stay") end T.till(5000, function() return said("a", "towing") end)
      else W.own(DRIVE, function() end) T.till(6000, function() return w.spawned == 3 end) end
      act() local ok = till(8000, function() return said("a", state) end)
      T.ok(what, ok and T.need("H", "=hook").hook.count() == 0 and w.hung == nil and T.need("H", "=tow").service.job() == nil and vh.cash() == 1000 and (w.dark or 0) == 0, heard("a") .. ", " .. vh.cash())
    end
    broken("a mission begins before", function() s.mission = true end, false, "none") broken("a mission begins on the way", function() s.mission = true end, true, "waiting")
    broken("stars", function() s.stars = 2 end, false, "none") broken("you drive off with it", function() w.mine, w.rolls = BAD, BAD end, false, "none")
    broken("you go far away", function() s.at = {x = 0, y = 900, z = 5} end, false, "none") broken("the car is gone", function() w.gone_[BAD] = true end, false, "none")
    broken("called off", function() T.emit("service_done", {id = "a"}) end, false, "none") broken("you sleep before", function() T.emit("slept", {}) end, false, "none")
    broken("the part ends", function() P().stop("off", false, true) end, true, "waiting") T.ok("and everything is given back", w.adopted[BAD] == nil and P().text() == "not needed", P().text())
    broken("a load", function() w.gone_[BAD], w.hung = true, nil P().stop("a load", true) end, true, "gone") T.ok("what is gone is forgotten", P().text() == "not needed", P().text())
    world() ask("a", {car = tostring(BAD), to = "garage"}) T.till(20000, function() return w.asked ~= nil end) if w.asked then W.own(DRIVE, function() end) w.asked.on_answer("stay") end T.till(5000, function() return said("a", "towing") end) T.emit("slept", {})
    T.ok("you sleep on the way: it is there afterwards", till(3000, function() return said("a", "delivered") end) and w.at[BAD].x == 1200, heard("a"))
  end)

  -- ---------------------------------------------------------------- somebody else's
  T.case("towing: somebody else's broken car", function()
    world() w.last, w.cars, w.sits[NEXT] = nil, {NEXT}, HURT
    P().choose("other") T.ok("is anybody hurt?", w.asked ~= nil and w.asked.text:find("anybody hurt", 1, true) ~= nil, w.asked and w.asked.text) if not w.asked then return end
    w.asked.on_answer("no") T.ok("they come, and whoever sat in it gets out", T.told("costs you nothing") and w.sits[NEXT] == nil)
    T.ok("it goes with them", till(20000, function() return w.hung ~= nil and w.hung[1] == NEXT end)) T.ok("and you pay nothing", till(20000, function() return w.hung == nil end) and vh.cash() == 1000)
    world() w.last, w.cars, w.engine[NEXT] = nil, {NEXT}, 1.0 P().choose("other") T.ok("one that drives is not towed", w.asked == nil and T.told("no such car is near you") and w.spawned == 0, T.notices())
    world() w.last, w.cars = nil, {NEXT} P().choose("other") if w.asked then w.asked.on_answer(nil) end T.wait(300) T.ok("you hang up: nobody comes", w.spawned == 0)
    world() w.last, w.cars = nil, {NEXT} P().choose("other") if w.asked then w.asked.on_answer("yes") end T.wait(300) local out = T.get("out", "=service") T.ok("somebody is hurt: an ambulance first", out.ambulance ~= nil and P().text() == "not needed", P().text())
  end)
  T.case("towing: by phone: what can we do for you", function()
    world() ask("phone:1", {ask = true}) T.ok("you are asked", said("phone:1", "asking") and till(3000, function() return w.asked ~= nil end), heard("phone:1")) if not w.asked then return end
    local ids = {} for _, o in ipairs(w.asked.options) do ids[#ids + 1] = o.id end T.ok("a garage, your home, only make it run", table.concat(ids, " ") == "garage home run", table.concat(ids, " "))
    w.asked.on_answer("home") T.ok("and they come under the same number", till(3000, function() return said("phone:1", "coming") end), heard("phone:1"))
    world() w.last, w.cars = nil, {} ask("phone:1", {ask = true}) T.ok("nothing to do: it says why", till(3000, function() return said("phone:1", "none") end) and T.told("no tow truck"), heard("phone:1") .. " " .. T.notices())
  end)

  -- ---------------------------------------------------------------- the police
  T.case("towing: the road is cleared: two by truck, the others unseen", function()
    world() w.last, w.cars, w.view = nil, {BAD, NEXT, THIRD, FOURTH}, true w.engine[FOURTH] = 1.0
    ask("p", {clear = true, at = {x = 20, y = 0, z = 5}}) T.ok("the police hear that they come", said("p", "coming") and said("p:1", "coming") and said("p:2", "waiting") and said("p:3", "waiting"), heard("p:1") .. "; " .. heard("p:2") .. "; " .. heard("p:3"))
    T.ok("one that drives is left alone", heard("p:4") == "") T.ok("the first is on the hook", till(20000, function() return w.hung ~= nil end) and w.hung[1] == BAD)
    W.own(DRIVE, function(_, _, to) w.at[W.CAR] = {x = to.x, y = to.y + 2, z = 5} end) w.view = false s.at = {x = 10, y = -100, z = 5} T.ok("then the next", till(40000, function() return said("p:1", "delivered") and said("p:3", "delivered") end), heard("p:1") .. "; " .. heard("p:3"))
    world() w.last, w.cars = BAD, {BAD} ask("p", {clear = true, at = {x = 20, y = 0, z = 5}}) T.ok("your own is never cleared away", heard("p") == "none", heard("p"))
    world() w.last, w.cars, w.kerb = nil, {NEXT}, 9 ask("p", {clear = true, at = {x = 20, y = 0, z = 5}}) T.ok("nor one beside the road", heard("p") == "none", heard("p"))
    world() w.last, w.cars, T.need("cfg").roadclear = nil, {NEXT}, false ask("p", {clear = true, at = {x = 20, y = 0, z = 5}}) T.ok("nor when it is switched off", heard("p") == "none", heard("p"))
    world() w.last, w.cars = nil, {BAD, NEXT, THIRD, FOURTH, 900205} for i, c in ipairs(w.cars) do w.at[c], w.engine[c] = w.at[c] or {x = 40, y = i, z = 5}, 0.1 end for i, c in ipairs(w.cars) do ask("q" .. i, {car = tostring(c), to = "away"}) end
    T.ok("one truck, three wait, the fifth is refused", said("q1", "coming") and said("q2", "waiting") and said("q4", "waiting") and heard("q5") == "none", heard("q5")) T.emit("service_done", {id = "q2"}) T.wait(60) T.ok("one that waits can be called off", said("q2", "none"), heard("q2"))
  end)
  T.case("towing: your car after your arrest", function()
    local H = world{impound = true} local office = H.office H.office = function() return {name = "A station", x = 1500, y = 0, ground = 5} end T.later(function() H.office = office end)
    T.emit("own_arrest_state", {state = "on"}) T.wait(60) s.at = {x = 1500, y = 40, z = 5} T.emit("own_arrest_state", {state = "over", how = "done"})
    T.ok("it goes to the station unseen", till(5000, function() return w.locks[BAD] == 2 end) and P().lines()[1].right == "$180", P().text()) T.ok("nothing is taken for it yet", vh.cash() == 1000)
    T.ok("you can fetch it there", till(4000, function() return w.prompts ~= nil end) and w.prompts[#w.prompts].price == "$180") if not w.prompts then return end
    T.purse(100) w.prompts[#w.prompts].on_use() T.ok("not without the money", #P().lines() == 1 and vh.cash() == 100) T.purse(500) w.prompts[#w.prompts].on_use() T.ok("paid: it is yours and open", #P().lines() == 0 and vh.cash() == 320 and w.locks[BAD] == 1, tostring(vh.cash()))
    world() T.emit("own_arrest_state", {state = "on"}) T.wait(60) T.emit("own_arrest_state", {state = "over", how = "done"}) T.wait(600) T.ok("off by default: it stays where it is", P().text() == "not needed")
  end)

  -- ---------------------------------------------------------------- which vehicle comes
  T.case("towing: a car that burns is left to the fire service first", function()
    world()
    local F, hurried = T.need("H", "=tow").fire, 0
    local at, hurry = F.at, F.hurry
    F.at = function(_, car) return car == w.hot_ and (w.engineThere and "the fire service is at it" or "it burns") or nil end
    F.hurry = function() hurried = hurried + 1 return true end
    local ok, err = pcall(function()
      w.last, w.cars, w.view, w.hot_ = nil, {BAD, NEXT}, true, BAD
      T.emit("service_ask", {id = "hot:1", from = "a test", kind = "tow", car = tostring(BAD), to = "away"})
      T.wait(9000)
      T.ok("no truck while it burns, and the fire service is asked for once", said("hot:1", "waiting") and not said("hot:1", "coming") and hurried == 1, heard("hot:1") .. ", " .. hurried)
      w.engineThere = true T.wait(5000)
      T.ok("nor while they are at it", not said("hot:1", "coming"), heard("hot:1"))
      w.hot_ = nil
      T.ok("out: now it comes and takes the car", T.till(60000, function() return said("hot:1", "towing") end), heard("hot:1"))
      P().stop("the next case", false, true)
      world() w.last, w.cars, w.view, w.hot_, w.engineThere = nil, {NEXT}, true, nil, nil
      T.emit("service_ask", {id = "hot:2", from = "a test", kind = "tow", car = tostring(NEXT), to = "away"})
      T.till(60000, function() return said("hot:2", "here") end)
      w.hot_ = NEXT T.wait(12000)
      T.ok("it begins to burn while the truck stands there: not onto the hook", said("hot:2", "here") and not said("hot:2", "towing") and w.hung == nil and hurried == 2, heard("hot:2") .. ", " .. hurried)
      w.hot_ = nil
      T.ok("out: the work goes on", T.till(60000, function() return said("hot:2", "towing") end), heard("hot:2"))
    end)
    F.at, F.hurry = at, hurry
    P().stop("the next case", false, true)
    -- an accident: whoever helps first, then the truck. The scene's own order to clear the road is given when they are done
    local I, V = T.need("H", "=tow").incident, T.need("H", "=tow").service
    local holds, helps, busy, there_ = I.holds, V.helps, true, false
    I.holds, V.helps = function() return busy end, function() return there_ end
    local fine, wrong = pcall(function()
      world() w.last, w.cars, w.view = nil, {BAD, NEXT}, true
      T.set("BURNS", 4000, "=tow") ask("acc:1", {car = tostring(BAD), to = "away"}) T.wait(9000)
      T.ok("no truck while police or medics are at work, however long it takes", said("acc:1", "waiting") and not said("acc:1", "coming"), heard("acc:1"))
      busy, there_ = false, true T.wait(5000)
      T.ok("nor while an ambulance somebody called is there", not said("acc:1", "coming"), heard("acc:1"))
      there_ = false
      T.ok("they are done: now it comes", till(60000, function() return said("acc:1", "towing") end), heard("acc:1"))
      -- they are done after a long time, and then it burns: the fire service has all of its time, in the queue and at the car
      T.set("BURNS", 12000, "=tow")
      F.at, F.hurry = function() return w.hot_ and "it burns" or nil end, function() hurried = hurried + 1 return true end
      world() w.last, w.cars, w.view, busy, w.hot_, hurried = nil, {BAD}, true, true, nil, 0
      ask("acc:2", {car = tostring(BAD), to = "away"}) T.wait(15000)
      busy, w.hot_ = false, true T.wait(2500)
      T.ok("then it burns: the fire service is called, and nobody gives up", hurried == 1 and said("acc:2", "waiting") and not said("acc:2", "none") and not said("acc:2", "coming"), heard("acc:2") .. ", " .. hurried .. " " .. tostring((w.service[#w.service] or {}).text))
      w.hot_ = nil T.till(60000, function() return said("acc:2", "here") end)
      P().stop("the next case", false, true)
      world() w.last, w.cars, w.view, busy, w.hot_, hurried = nil, {BAD}, true, false, nil, 0
      ask("acc:3", {car = tostring(BAD), to = "away"}) T.till(60000, function() return said("acc:3", "here") end)
      busy = true T.wait(15000) busy, w.hot_ = false, true T.wait(2500)
      T.ok("the same with the truck there already", hurried == 1 and said("acc:3", "here") and not said("acc:3", "gone") and not said("acc:3", "towing"), heard("acc:3") .. ", " .. hurried)
      T.ok("but not for ever", till(60000, function() return said("acc:3", "gone") end), heard("acc:3"))
      F.at, F.hurry, w.hot_ = at, hurry, nil
      world() w.last, w.cars, w.view, busy = nil, {BAD}, true, true
      ask("incident:t9", {clear = true, at = {x = 20, y = 0, z = 5}})
      T.ok("the officers of the scene themselves can have the road cleared", said("incident:t9:1", "coming"), heard("incident:t9:1"))
    end)
    I.holds, V.helps = holds, helps T.set("BURNS", 180000, "=tow")
    P().stop("the next case", false, true)
    T.ok("this one too", fine, tostring(wrong))
    local was = T.get("it", "=incident")
    local function scene(v)
      T.set("it", {at = {x = 20, y = 0, z = 5}, danger = v.danger == true, fire = false, trapped = 0, hurt = v.hurt or 0, units = {police = {state = v.police or "none"}, fire = {state = "none"}, medic = {state = v.medic or "none"}}}, "=incident")
      return holds({x = 25, y = 3, z = 5}), holds({x = 125, y = 3, z = 5})
    end
    local a1, far = scene({hurt = 1, medic = "coming"}) local a2 = scene({police = "coming"}) local a3 = scene({medic = "done", police = "done"})
    T.set("it", was, "=incident")
    T.ok("held by somebody hurt, held by a patrol car on its way, free when all are done, and only near", a1 and a2 and not a3 and not far, tostring(a1) .. tostring(a2) .. tostring(a3) .. tostring(far))
    T.ok("the case ran to its end", ok, tostring(err))
  end)
  T.case("towing: which tow truck: one line decides", function()
    local X = T.need("X", "=truck") local was = X.USE T.later(function() X.USE = was end)
    T.ok("in use: the real one, no body is put on it", X.USE == "real" and X.cars()[1][1] == "towtruck" and X.cars()[1][2] == nil and X.way().shell == nil)
    T.ok("then the pickup", X.cars()[2][1] == "bison3800") X.USE = "nonsense" T.ok("a wrong word: the pickup", X.cars()[1][1] == "bison3800")
    world() X.USE = "carrier" T.fakeVh("spawn_vehicle", function() w.made = (w.made or 0) + 1 return w.made == 1 and W.CAR or SHELL end) T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({W.DRIVER, W.ONE})[w.spawned] or HURT end)
    local u = {car = W.CAR, crew = {W.ONE}, driver = W.DRIVER, state = "driving"} w.made = 1 w.inside[W.ONE] = true X.dress(u)
    T.ok("the carrier: the truck is seen, the pickup is not, and it is locked", u.shell ~= nil and w.hidden[W.CAR] == true and w.locks[SHELL] == 2 and X.body(u).body == SHELL) if not u.shell then return end
    T.ok("nobody hit it", X.hit(u.shell) == false) w.shellHealth = 700 T.ok("somebody hit it", X.hit(u.shell) == true)
    w.view = true X.ended(u) X.rolls(vh.ticks()) T.ok("it stands there then, and the pickup with its people is gone in the same moment", w.deleted[W.CAR] and w.deleted[W.DRIVER] and w.deleted[W.ONE] and not w.deleted[SHELL])
  end)
  T.case("towing: it comes as a closed box and gets the flat bed", function()
    local X, FLAT, BOX = T.need("X", "=truck"), 0xE5AD64B7, 0x68A0F7A2
    world()
    local on = {[BOX] = true, [0x26394F70] = true, [0x10E5910D] = true}
    T.fakeVh("model_key", function() return 77 end) T.fakeVh("find_model", function(name) return name == "towtruck" and 77 or 78 end)
    T.fakeVh("vehicle_parts", function() local list = {} for p in pairs(on) do list[#list + 1] = p end return list, true end)
    T.fakeVh("remove_part", function(_, p) on[p] = nil return true end) T.fakeVh("add_part", function(_, p) on[p] = true return true end)
    W.own("_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", function() return on[BOX] and BOX or on[FLAT] and FLAT or 0 end)
    T.ok("a box has no bed to stand on", X.deck(W.CAR) == nil)
    T.ok("its own parts are off, those of the flat bed on", X.bed(W.CAR) == true and not on[BOX] and not on[0x26394F70] and on[0x10E5910D] and on[FLAT] and X.deck(W.CAR) ~= nil)
    local calls = 0 T.fakeVh("add_part", function() calls = calls + 1 return true end) T.ok("with the bed on nothing is touched", X.bed(W.CAR) == true and calls == 0)
    on = {[BOX] = true} X.bed(W.CAR) T.ok("just changed: the game still says the old one, it counts as the bed", X.deck(W.CAR) ~= nil)
    on = {[BOX] = true} T.wait(3100) T.ok("it did not take: nothing is laid on a bed that is not there", X.deck(W.CAR) == nil)
    T.fakeVh("find_model", function() return 78 end) T.ok("another vehicle is left alone", X.bed(W.CAR) == false and X.deck(W.CAR) == nil)
  end)
end
