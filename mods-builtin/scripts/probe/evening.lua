-- The round with you: the few questions that need the player, one after the other. The line at the top says what to do; Y answers yes or
-- goes on, N answers no. It never saves and never loads by itself: once it asks you to, and goes on after the load. Where it stands is
-- kept in a file and not in the store, because the store follows the save you load.
-- Each answer is a line "measure: M<nr> yes|no|open ...", as in the other rounds.
return function(vh, S, R, shops, switch)
  local FILE = "with-you.txt"
  local APPLE, UNARMED = 0xF7680B7A, 0x5595784F    -- the apple of the game's bag
  local E = {now = nil}
  local function n(name, ...) return vh.native(name, ...) end
  local function try(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  local function log(fmt, ...) vh.log(R.begins .. string.format(fmt, ...)) end
  local keep = {}                                  -- what has to outlast a load: at (the step), and the marks
  local function save()
    local out = {"# Round with you: where it stands. Delete this file to begin from the start."}
    for k, v in pairs(keep) do out[#out + 1] = k .. "=" .. tostring(v) end
    table.sort(out)
    pcall(vh.write_file, FILE, table.concat(out, "\n") .. "\n")
  end
  local function read()
    keep = {}
    for k, v in (vh.read_file(FILE) or ""):gmatch("([%w_]+)=([^\r\n]*)") do keep[k] = tonumber(v) or v end
    if math.type(keep.at) == "float" then keep.at = math.tointeger(keep.at) end
  end
  local function yes(nr, ok, fmt, ...) R.answer(nr, ok and "yes" or "no", fmt, ...) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function pos() return S.pos(S.me()) end
  -- The apples the round put into your bag and has not taken back: the first is in the save, the second only until that save is loaded.
  local function applesBack()
    local count = (keep.gave == 1 and 1 or 0) + (keep.more == 1 and keep.loads == "wait" and 1 or 0)
    if count > 0 and vh.take_item then pcall(vh.take_item, APPLE, count) end
    keep.gave, keep.more = nil, nil
  end
  local function apples()
    local bag = try("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", S.me())
    return bag and bag ~= 0 and bag ~= -1 and tonumber(try("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", bag, APPLE, false)) or nil
  end
  local function clothes()                         -- one number for all you wear
    local sum = 0
    for i, w in ipairs(vh.wears(S.me()) or {}) do
      local id = type(w) == "table" and (w.hash or w.id or w.key) or w
      if math.type(id) == "integer" then sum = (sum * 31 + id + i) & 0x7FFFFFFF end
    end
    return sum
  end
  local function guns() local c = 0 for _, a in ipairs(R.arms) do if n("WEAPON::HAS_PED_GOT_WEAPON", S.me(), a.key, 0, false) == true then c = c + 1 end end return c end
  local function mark(name)                        -- what stands in the save now
    local p = pos()
    keep[name .. "_x"], keep[name .. "_y"] = math.floor(p.x), math.floor(p.y)
    keep[name .. "_apples"], keep[name .. "_clothes"], keep[name .. "_guns"] = apples() or -1, clothes(), guns()
    keep[name .. "_minute"], keep[name .. "_wallet"], keep[name .. "_bank"] = S.minute(), vh.cash() or -1, vh.bank() or -1
  end
  -- The six tow trucks that the game has put down for good, and what is read while you are at the wheel of one.
  local TOW = 0x3F0D910B190DB6FC
  local PARKED = {{-3342.9, 4442.6, 33.5}, {-2791.9, 593.7, 2.8}, {-1932.3, -86.6, 2.3}, {-1387.6, -218.5, 2.6}, {-1314.0, -658.1, 2.6}, {802.5, -525.2, 4.2}}
  local function towDrive(nr, which, ms)
    local t, car = E.tow, S.car(S.me())
    if car ~= t.car or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= S.me() then return end
    if not t.from then t.from, t.at, t.top, t.gas, t.brake, t.looks = pos(), ms, 0, 0, 0, 0 end
    local speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
    t.looks, t.top, t.far = t.looks + 1, math.max(t.top, speed), math.max(t.far or 0, flat(pos(), t.from))
    if try("PAD::IS_CONTROL_PRESSED", 0, vh.joaat("INPUT_VEH_ACCELERATE")) == true or try("PAD::IS_CONTROL_PRESSED", 0, vh.joaat("INPUT_VEH_CAR_ACCELERATE")) == true then t.gas = t.gas + 1 end
    if try("VEHICLE::_0x2BDACD959D4223F0", car) == true then t.brake = t.brake + 1 end
    if t.gas < 32 and ms - t.at < 60000 then return end      -- eight seconds of throttle, or a minute at the wheel
    yes(nr, t.far > 10, "tow truck, %s: %.0f m driven, at most %.1f m/s, throttle in %d of %d looks, handbrake on in %d, asleep %s, height %.2f", which, t.far, t.top, t.gas, t.looks, t.brake,
      tostring(try("ENTITY::IS_ENTITY_STATIC", car)), tonumber(try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false)) or -1)
    return true
  end
  local function parked()                          -- the car you left: known again by its model and its place
    if not keep.car_x then return nil end
    local at = {x = keep.car_x + 0.0, y = keep.car_y + 0.0}
    for _, v in ipairs(vh.nearby_vehicles(60, 32)) do
      if string.format("0x%X", vh.model_key(v) or 0) == keep.car_model and flat(S.pos(v), at) < 12 then return v, flat(S.pos(v), at) end
    end
  end

  -- say: the line at the top; begin(): once; look(ms, key): true when the step is over; most: seconds until it is left open; nr: its question
  local STEPS = {
    {nr = 22, most = 90, say = "Take cover behind a wall with a gun in your hand, then press Y", look = function(_, key) if key == "yes" then R.coverByHand(500) return true end end},
    {nr = 68, most = 90, say = "Get into a car and press the horn for a moment",
      look = function()
        local own, any = try("PAD::IS_CONTROL_PRESSED", 0, vh.joaat("INPUT_VEH_HORN")) == true, S.car(S.me()) ~= nil
        if any and own then yes(68, true, "the key of the horn was read at the wheel") return true end
      end},
    {nr = 73, most = 90, say = function() return E.honked and "Did the horn sound by itself just now? Y yes, N no" or "Stay in the car and listen, do not press the horn yourself" end,
      begin = function() E.horn, E.honked, E.pressed = vh.ticks(), false, false end, over = function() E.horn = nil end,
      look = function(ms, key)
        if key and E.honked then yes(73, key == "yes", key == "yes" and "you heard the horn a mod pressed" or "a mod pressed the horn, and you heard nothing") return true end
        E.honked = E.honked or ms > 4300 and E.pressed
      end},
    {nr = 67, most = 240, say = "Set a waypoint a few streets away and drive there for a minute, on your side of the road",
      begin = function() E.lane = {n = 0, sum = 0, far = 0} if switch then E.arrows = switch.running("route-arrows"); if not E.arrows then switch.switch("route-arrows", true) end end end,
      over = function() if switch and E.arrows == false then switch.switch("route-arrows", false) end E.arrows = nil end,
      look = function()
        local car, l = S.car(S.me()), E.lane
        local route = car and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 4 and vh.gps_route(30, 6)
        if route and route[1] and route[1].lx then
          local p, best, at = S.pos(car), 1e9, nil
          for _, q in ipairs(route) do local d = flat(p, {x = q.lx, y = q.ly}) if d < best then best, at = d, q end end
          if best < 12 then l.n, l.sum, l.far = l.n + 1, l.sum + best, l.far + flat(p, at) end
        end
        if l.n >= 120 then
          yes(67, l.sum / l.n < 2.2, "%d readings: you drove %.1f m from the lane VINCO draws on, %.1f m from the game's own line", l.n, l.sum / l.n, l.far / l.n)
          return true
        end
      end},
    {nr = 71, most = 420, say = function() return E.pads and string.format("On a straight road: faster than 90 km/h, then brake fully until you stand. %d of 4", #E.pads.stops + 1) or "Get into a car" end,
      begin = function() E.pads = nil if switch then E.care = switch.running("car-care"); if not E.care then switch.switch("car-care", true) end end end,
      over = function()                            -- your pads are as worn as they were
        if E.pads and E.pads.was then vh.emit("probe_brakes", {worn = E.pads.was}) end
        E.pads = nil
        if switch and E.care == false then switch.switch("car-care", false) end
        E.care = nil
      end,
      look = function(ms)
        local car = S.car(S.me())
        if not car then return end
        local b = E.pads
        if not b then E.pads = {stops = {}, asked = ms, worn = 0} vh.emit("probe_brakes", {worn = 0}) return end
        if not b.set then
          if ms - b.asked > 4000 then R.answer(71, "open", "Car care cannot set the brakes for a test in this package") return true end
          return
        end
        local speed, p = n("ENTITY::GET_ENTITY_SPEED", car) or 0, pos()
        if speed > 25 then b.from, b.at = p, ms
        elseif b.from and ms - b.at > 9000 then b.from = nil      -- rolled out, not braked
        elseif b.from and speed < 0.5 then
          b.stops[#b.stops + 1] = flat(b.from, p)
          b.from = nil
          if #b.stops == 2 then b.set, b.asked, b.worn = nil, ms, 1 vh.emit("probe_brakes", {worn = 1}) end
        end
        if #b.stops >= 4 then
          local new, old = (b.stops[1] + b.stops[2]) / 2, (b.stops[3] + b.stops[4]) / 2
          yes(71, old > new * 1.15, "from 90 km/h to a stop: %.0f and %.0f m with new pads, %.0f and %.0f m with worn ones", b.stops[1], b.stops[2], b.stops[3], b.stops[4])
          return true
        end
      end},
    -- The game's own tow truck never rolled with a driver of ours (2026-12-28). Does it with you? Once one we made, once one that stands in the street.
    -- Nothing presses a key for you, it only reads.
    {nr = 975, most = 150, say = function() return E.tow and E.tow.car and (S.car(S.me()) and "Press the throttle for ten seconds" or "Get into the tow truck beside you, at the wheel") or "A tow truck comes, wait a moment" end,
      begin = function()
        E.tow = {}
        local t = E.tow
        vh.after(0, function()
          local p = pos()
          local r, deg = vh.road_near({x = p.x, y = p.y, z = p.z}, 40)
          if not r or E.tow ~= t then t.none = true return end
          local car = vh.spawn_vehicle(TOW, {x = r.x, y = r.y, z = r.z + 0.6}, math.rad(deg or 0))
          if not car or car == 0 then t.none = true return end
          if E.tow ~= t then return vh.delete(car) end
          try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, 0x49B02A93)      -- TOWTRUCK_BED_TOW
          n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
          t.car, t.ours = car, true
        end)
      end,
      over = function() local t = E.tow E.tow = nil if t and t.car and S.there(t.car) then if S.car(S.me()) == t.car then vh.release(t.car) else vh.delete(t.car) end end end,
      look = function(ms)
        if E.tow.none then R.answer(975, "open", "no road within 40 m, or no tow truck could be made") return true end
        return E.tow.car and towDrive(975, "one we made", ms)
      end},
    {nr = 975, most = 420, say = function() return S.car(S.me()) and E.tow and E.tow.car and "Press the throttle for ten seconds" or "Follow the marker to a tow truck of the game and get in at the wheel" end,
      begin = function()
        E.tow = {}
        local p, best, far = pos(), nil, nil
        for _, q in ipairs(PARKED) do local d = flat(p, {x = q[1], y = q[2]}) if not far or d < far then best, far = q, d end end
        E.tow.mark = vh.marker_add({x = best[1], y = best[2], z = best[3]}, "objective")
      end,
      over = function() if E.tow and E.tow.mark then vh.marker_remove(E.tow.mark) end E.tow = nil end,
      look = function(ms)
        local car = S.car(S.me())
        if car and vh.model_key(car) == TOW then E.tow.car = car return towDrive(975, "one of the game", ms) end
        E.tow.car, E.tow.from = nil, nil
      end},
    {nr = 8, most = 420, say = function() return keep.car_x and not E.away and "Walk or drive 300 m away from it, then come back" or keep.car_x and "Go back to the car you left" or "Park a car at the roadside, get out and press Y" end,
      begin = function() keep.car_x, E.away = nil, nil end,
      look = function(_, key)
        if not keep.car_x then
          local car = try("PLAYER::GET_PLAYERS_LAST_VEHICLE")
          if key == "yes" and car and car ~= 0 and S.there(car) and not S.car(S.me()) then
            local p = S.pos(car)
            keep.car_x, keep.car_y, keep.car_model = math.floor(p.x * 10) / 10, math.floor(p.y * 10) / 10, string.format("0x%X", vh.model_key(car) or 0)
            save()
          end
          return
        end
        local d = flat(pos(), {x = keep.car_x, y = keep.car_y})
        if d > 300 then E.away = true end
        if E.away and d < 35 then
          E.back = (E.back or 0) + 1
          if E.back < 12 then return end           -- three seconds, until everything there is loaded
          E.back = nil
          local v, off = parked()
          yes(8, v ~= nil, "the car you parked is %s after you were 300 m away%s", v and "there" or "gone", v and string.format(", %.1f m from its place", off) or "")
          return true
        end
      end},
    {nr = 5, most = 600, say = "Save the game yourself, in a slot of your own, then press Y",
      begin = function()
        keep.gave = vh.give_item(APPLE, 1) and 1 or 0      -- the first apple: it is in the save you make now
        save()
      end,
      look = function(_, key)
        if key ~= "yes" then return end
        mark("save")
        keep.more = vh.give_item(APPLE, 1) and 1 or 0      -- the second one: only in this session
        keep.loads = "wait"
        save()
        return true
      end},
    {nr = 66, most = 900, say = function() return keep.loads == "wait" and "Now load the save you have just made. It goes on by itself" or "One moment, it compares" end,
      left = function() applesBack() keep.loads = nil save() end,      -- no load came, or you left it out: until 2026-12-26 both apples stayed in your bag
      look = function(ms)
        if keep.loads == "wait" then return end
        if not E.since then E.since = ms end
        if ms - E.since < 9000 then return end     -- until the bag and the clothes are there
        E.since = nil
        local st = vh.save_state and vh.save_state() or nil
        local have, was = apples() or -1, keep.save_apples or -1
        local far = flat(pos(), {x = keep.save_x or 0, y = keep.save_y or 0})
        yes(66, type(st) == "table" and st.matched == true, "after the load: the save was known again %s, from %s; %.0f m from where you saved, the clock %d minutes on, clothes the same %s, guns %d and %d, wallet %s and %s, account %s and %s",
          tostring(st and st.matched), tostring(st and st.from), far, S.minute() - (keep.save_minute or 0), tostring(clothes() == keep.save_clothes), keep.save_guns or -1, guns(), tostring(keep.save_wallet), tostring(vh.cash() or -1),
          tostring(keep.save_bank), tostring(vh.bank() or -1))
        if have < 0 or was < 0 or keep.gave ~= 1 or keep.more ~= 1 then R.answer(5, "open", "the apple could not be given or counted")
        else yes(5, have == was, "an apple given before saving is there after the load, one given after it is gone: %d when you saved, %d with the second, %d after the load", was, was + 1, have) end
        if keep.car_x and flat(pos(), {x = keep.car_x, y = keep.car_y}) < 55 then
          local v, off = parked()
          log("M8 after the load: the car you parked is %s", v and string.format("there, %.1f m from its place", off) or "gone")
        end
        if keep.gave == 1 and have > 0 then vh.take_item(APPLE, 1) end      -- yours is as many as before the round
        keep.gave, keep.more = nil, nil
        return true
      end},
    {nr = 4, most = 300, say = "Go into any building you can walk into, a shop, a hospital, a police station",
      look = function()
        local room = try("INTERIOR::GET_INTERIOR_FROM_ENTITY", S.me()) or 0
        if room == 0 then return end
        local p = pos()
        yes(4, true, "you stand in room %s at %.1f %.1f %.1f", tostring(room), p.x, p.y, p.z)
        return true
      end},
    {nr = 34, most = 900, say = function() return string.format("Walk through shops and buy one thing in each: %d kinds noted, %d prices. Y when you have had enough", #shops.kinds - #shops.missing(), shops.prices) end,
      begin = function() E.recorder = shops.on shops.on = true if switch then E.shops = switch.running("shops"); if not E.shops then switch.switch("shops", true) end end end,
      over = function() if E.recorder ~= nil then shops.on = E.recorder; E.recorder = nil end if switch and E.shops == false then switch.switch("shops", false) end E.shops = nil end,
      look = function(_, key)
        if key ~= "yes" then return end
        R.answer(34, #shops.missing() == 0 and "yes" or "open", "%d of %d kinds seen", #shops.kinds - #shops.missing(), #shops.kinds)
        R.answer(35, shops.prices >= 10 and "yes" or "open", "%d prices noted", shops.prices)
        return true
      end},
    {nr = 69, most = 120, say = "Did one of our own screens open in a shop, and did the game's screen go away with it? Y yes, N no",
      look = function(_, key) if key then yes(69, key == "yes", "said by you") return true end end},
    {nr = 70, most = 600, say = "Begin any mission of the story; as soon as you play it, wait a moment. You may leave it afterwards",
      look = function()
        if vh.has("mission") and vh.mission() == true then
          E.mission = (E.mission or 0) + 1
          if E.mission >= 8 then E.mission = nil yes(70, true, "a mission is known as one") return true end
        end
      end},
  }
  E.steps = STEPS
  local timer, began, key
  local function finish(why)
    if timer then vh.cancel(timer); timer = nil end
    local s = E.now and STEPS[E.now]
    if s and s.over then pcall(s.over) end
    E.now, key = nil, nil
    log("round with you: %s", why)
  end
  local function enter(i)
    E.now, began, key = i, vh.ticks(), nil
    keep.at = i
    save()
    local s = STEPS[i]
    log("round with you: step %d of %d, M%d", i, #STEPS, s.nr)
    if s.begin and not (s.nr == 8 and keep.car_x) then s.begin() end
  end
  local function onward()
    local s = STEPS[E.now]
    if s.over then pcall(s.over) end
    if E.now >= #STEPS then
      finish("through")
      keep = {}
      save()
      return vh.notify("Game probe: the round with you is done, thank you. You can switch Game probe off")
    end
    enter(E.now + 1)
  end
  local function tick()
    if not E.now or not S.me() or vh.paused() then return end
    local s, pressed = STEPS[E.now], key
    key = nil
    if (s.nr ~= 70) and vh.has("mission") and vh.mission() == true then began = began + 250 return end      -- it waits
    local ms = vh.ticks() - began
    local ok, over = pcall(s.look, ms, pressed)
    if not ok then R.answer(s.nr, "open", "broke off: %s", tostring(over)) over = true end
    local left = false
    if not over and pressed == "no" and s.nr ~= 69 and s.nr ~= 73 then R.answer(s.nr, "open", "you left it out") over, left = true, true end
    if not over and ms > s.most * 1000 then R.answer(s.nr, "open", "nothing came of it in %d minutes", s.most // 60) over, left = true, true end
    if left and s.left then pcall(s.left) end
    if over then vh.notify("Game probe: M" .. s.nr .. " is done") onward() end
  end
  function E.answer(what) key = what end
  function E.running() return E.now ~= nil end
  function E.stop() if E.now then finish("stopped by you, it goes on here the next time") end end
  function E.start(again)
    if E.now then return false, "the round with you is running" end
    if R.on then return false, "a measurement is running" end
    read()
    if again then applesBack() keep = {} end      -- from the beginning: what it gave you goes back first
    local at = math.type(keep.at) == "integer" and STEPS[keep.at] and keep.at or 1
    log("round with you: begun at step %d", at)
    enter(at)
    timer = vh.every(250, tick)
    vh.notify("Game probe: follow the line at the top. Y = yes or go on, N = no or leave it out")
    return true
  end
  vh.on("probe_brakes_set", function(_, e)          -- Car care has done it; was: how worn they were
    if E.pads and type(e) == "table" then E.pads.set, E.pads.was = true, E.pads.was or tonumber(e.was) end
  end)
  -- The load may end this part and start it again with the store of that save: the file knows that it was waiting.
  local function loaded()
    if keep.loads ~= "wait" then return end
    keep.loads = "came"
    if STEPS[keep.at or 0] and STEPS[keep.at].nr ~= 66 then keep.at = keep.at + 1 end
    save()
    began = vh.ticks()
    if not E.now then E.start() end
  end
  vh.on("save_loaded", function() if E.now or keep.loads then loaded() end end)
  vh.on_frame(function()
    local s = E.now and STEPS[E.now]
    if not s then return end
    if E.horn and S.car(S.me()) and (vh.ticks() - E.horn) % 4000 > 2500 then      -- 1.5 s of every four
      try("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_VEH_HORN"), 1.0)
      E.pressed = true
    end
    vh.task_line("with", {left = string.format("With you, %d of %d", E.now, #STEPS)})
    vh.task_line("todo", {mid = type(s.say) == "function" and s.say() or s.say})
  end)
  vh.on_stop(function() if E.now then local s = STEPS[E.now] if s.over then pcall(s.over) end end end)
  read()
  return E
end
