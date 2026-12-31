-- Crew, second file: what makes each of them somebody. A trade, loyalty from 0 to 100, a wage for the game days they worked, a personal
-- request that opens a second trade, talk on the way, and the car the driver brings.
--   local P = load(vh.read_file("people.lua"), "=crew-people")()(vh, S, C)      C: what main.lua hands over, see there
return function(vh, S, C)
  local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, "crew")      -- bookings of the account
  local P = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("crew: " .. string.format(...)) end
  local TRADES = {"Driver", "Medic", "Talker", "Shooter"}
  local DOES = {"brings a car and drives you", "stops a bleeding once in ten minutes", "talks one star away once a game day", "hits more often"}
  P.trades = TRADES
  local WAGE, SECOND = 200, 50                    -- $ for a game day with you, and for a second trade on top
  local BANDAGE_PAUSE = 600000
  local STYLES = {{13.0, 786603, 0.0}, {20.0, 786603, 0.3}, {40.0, 786468, 1.0}}      -- m/s, how they drive, how hard

  -- ---------------------------------------------------------------- who they are
  function P.fit(list)                            -- members from an older version, and new ones
    for i, m in ipairs(list) do
      if not TRADES[m.trade] then
        local taken = {}
        for _, o in ipairs(list) do if o.trade then taken[o.trade] = true end end
        m.trade = (i - 1) % #TRADES + 1
        for t = 1, #TRADES do if not taken[t] then m.trade = t break end end
      end
      if not TRADES[m.second] then m.second = nil end
      if m.done == true and not m.second then m.second = m.trade == 1 and 2 or 1 end      -- a save from the middle of the question
      m.loyal, m.owed = math.max(0, math.min(100, tonumber(m.loyal) or 50)), math.max(0, tonumber(m.owed) or 0)
    end
  end
  function P.has(m, trade) return m ~= nil and (m.trade == trade or m.second == trade) end
  function P.away(m) return (tonumber(m.away) or 0) > S.minute() end
  function P.with(trade)                          -- who of them has this trade, is here and willing
    for i, m in ipairs(C.members()) do
      local o = C.out()[i]
      if P.has(m, trade) and o and S.alive(o.ped) and m.loyal >= 25 then return i, m, o end
    end
  end
  function P.mind(v) return v >= 85 and "would do anything for you" or v >= 60 and "trusts you" or v >= 35 and "does the job" or v >= 15 and "is annoyed" or "is about to leave" end
  function P.trade(m) return TRADES[m.trade] .. (m.second and " and " .. TRADES[m.second]:lower() or "") end

  local function gone(i, m)                       -- nobody has to stay, and not everybody goes quietly
    C.remove(i)
    local how = m.owed > 0 and math.random(3) or 1
    log("%s leaves, way %d, %d days unpaid", m.name, how, m.owed)
    if how == 2 then
      local due = math.min(S.cost(WAGE) * m.owed, vh.cash() or 0, 2000)
      if due >= 1 and vh.cash_take(due) then vh.emit("expense", {from = "crew", what = "unpaid wages of " .. m.name, sum = due, t = S.minute()}) return C.say(m.name .. " leaves and takes the unpaid $" .. due .. " out of your wallet") end
    elseif how == 3 then
      S.deed("crew_unpaid", {points = -3, seen = "witness", who = m.name})
      return C.say(m.name .. " leaves and tells everybody that you do not pay")
    end
    C.say(m.name .. " has had enough and leaves")
  end
  function P.change(m, by)
    if not m then return end
    m.loyal = math.max(0, math.min(100, m.loyal + by))
    C.save()
    if m.loyal > 0 then return end
    for i, o in ipairs(C.members()) do if o == m then return gone(i, m) end end
  end
  function P.down(i)                              -- fell in a fight: a game day in hospital, and it leaves a mark
    local m = C.members()[i]
    if not m then return end
    if C.cfg.missing ~= false then m.away = S.minute() + 1440 end
    P.change(m, -8)
  end

  -- ---------------------------------------------------------------- the wage
  local function wage(m) return S.cost(WAGE + (m.second and SECOND or 0)) end
  function P.owed()
    local sum, names = 0, {}
    for _, m in ipairs(C.members()) do if m.owed > 0 then sum = sum + m.owed * wage(m); names[#names + 1] = m.name end end
    return sum, table.concat(names, ", ")
  end
  local econAt, asking, askAt = -1e9, nil, 0
  vh.on("economy", function() econAt = vh.ticks() end)
  local function settled()
    for _, m in ipairs(C.members()) do if m.owed > 0 then m.owed = 0; m.loyal = math.min(100, m.loyal + 6) end end
    C.save()
    S.undate("pay")
  end
  function P.pay(bill)                            -- bill: as a letter to your bank, where Economy runs
    local sum = P.owed()
    if sum == 0 then return C.say("nobody waits for money") end
    if bill then
      if vh.ticks() - econAt > 60000 then return C.say("a bill needs Better Life > Economy") end
      vh.emit("bill", {from = "Crew", what = "wages", amount = sum, kind = "wage", t = S.minute()})
      settled()
      return C.say("the wages are on a bill, $" .. sum)
    end
    local ok, why
    if sum <= 20000 and (vh.cash() or 0) >= sum then ok, why = vh.cash_take(sum) else ok, why = V.take(sum, "wages of your crew") end
    if not ok then return C.say("not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "crew", what = "wages of your crew", sum = sum, t = S.minute()})
    log("wages paid: $%d", sum)
    settled()
    C.say("wages paid, $" .. sum)
    return true
  end
  function P.shared(m) m.shared, m.worked = S.day(), nil end      -- a share of a big job is the pay of that day
  function P.worked(m)                            -- called today: this day counts, whatever they do
    if m.shared == S.day() then return end
    if m.worked ~= S.day() then
      m.worked = S.day()
      S.date("pay", "Crew: wages", S.day() + 1, 10)
    end
  end
  local function payday()
    local today, late = S.day(), false
    for _, m in ipairs(C.members()) do
      if m.worked and m.worked ~= today then
        late = late or m.owed > 0
        m.owed, m.worked = math.min(7, m.owed + 1), nil
        askAt = 0
      end
      if m.owed > 0 and m.mark ~= today then      -- another day without money
        if m.mark then P.change(m, -15) end
        m.mark = today
        C.save()
      elseif m.owed == 0 then m.mark = nil end
    end
    for i, o in pairs(C.out()) do if S.alive(o.ped) and C.members()[i] then P.worked(C.members()[i]) end end
    local sum, names = P.owed()
    if sum == 0 or asking or vh.ticks() < askAt then return end
    if C.cfg.autopay then askAt = vh.ticks() + 600000; return P.pay() end
    if S.hour() < 8 or not S.mayCall() then return end
    askAt = vh.ticks() + 1200000
    local panel
    panel = vh.call{name = names, text = "Pay day: we get $" .. sum .. " for our work.", yes = "Pay them", no = "Later", seconds = 30, on_answer = function(id)
      asking = nil
      if id == "yes" then if not P.pay() and vh.ticks() - econAt < 60000 then P.pay(true) end
      elseif id == "no" then C.say(late and "they do not like to wait again" or "they wait for their money") end
    end}
    if panel then asking = panel; S.called() end
  end

  -- ---------------------------------------------------------------- the medic and the talker
  local bleed, woundsAt, bandaged = 0, -1e9, -BANDAGE_PAUSE
  vh.on("wounds", function(_, v) if type(v) == "table" then bleed, woundsAt = tonumber(v.bleed) or 0, vh.ticks() end end)
  local function medic(now)
    if now - bandaged < BANDAGE_PAUSE then return end
    local me = S.me()
    local hurt = now - woundsAt < 60000 and bleed > 0
    local health, most = n("ENTITY::GET_ENTITY_HEALTH", me), n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false)
    if not hurt and (now - woundsAt < 60000 or most <= 0 or health >= most * 0.4) then return end
    local _, m, o = P.with(2)
    if not m or S.far(S.pos(o.ped), S.pos(me)) > 15 then return end
    bandaged = now
    S.pose(o.ped, "inspect")
    o.task, o.busyTill = "help", now + 6000
    log("the medic helps: bleeding %s, health %d of %d", tostring(hurt), health, most)
    C.say(m.name .. " bandages you")
    if hurt then
      vh.after(4000, function() vh.emit("ambulance", {}) end)      -- for Injuries that is somebody who knows how to do it: the bleeding stops
    else n("ENTITY::SET_ENTITY_HEALTH", me, math.floor(most * 0.6), nil, false, false) end
  end
  -- One star less. Taking all of them and giving back the rest showed none and then the old number again (measured on 2026-12-27, question 423);
  -- lowering the most possible for a moment made one of two at once, and it stayed.
  local cap                                       -- held now: {level, was}
  local function capBack()
    if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == cap.level then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end   -- somebody else set it meanwhile: theirs
    cap = nil
  end
  local function lower(me, level)
    capBack()
    if level < 1 then return n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
    local most = n("PLAYER::GET_MAX_WANTED_LEVEL")
    if type(most) ~= "number" or most <= level then return end
    local mine = {level = level, was = most}
    cap = mine
    n("PLAYER::SET_MAX_WANTED_LEVEL", level)
    vh.after(2500, function() if cap == mine then capBack() end end)
  end
  function P.talkDown()
    local me = S.me()
    local stars = me and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0
    if vh.has("mission") and vh.mission() ~= false then return C.say("not in a mission") end
    if stars == 0 then return C.say("the police want nothing from you") end
    local _, m = P.with(3)
    if not m then return C.say("nobody with you can talk to the police") end
    if m.talked == S.day() then return C.say(m.name .. " has used up the good words for today") end
    if stars > 3 then return C.say("with " .. stars .. " stars nobody listens any more") end
    m.talked = S.day()
    C.save()
    lower(me, stars - 1)
    log("the talker: %d stars before", stars)
    C.say(m.name .. " talks to the police: one star less")
  end

  -- ---------------------------------------------------------------- the driver
  local trip                                      -- {i, ped, car, state = "coming" | "here" | "driving", till, goal, mark, prompt}
  function P.trip() return trip end
  function P.style() return STYLES[STYLES[C.cfg.style] and C.cfg.style or 3] end
  local function handle(ped)                      -- the driving style, on whoever is at the wheel
    n("PED::SET_DRIVER_ABILITY", ped, 1.0)
    n("PED::SET_DRIVER_AGGRESSIVENESS", ped, P.style()[3])
  end
  P.handle = handle
  local function drive(t, to)
    handle(t.ped)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", t.ped, t.car, {x = to.x, y = to.y, z = to.z}, math.min(30.0, P.style()[1]), 1, 0, P.style()[2], 6.0, -1.0)
  end
  function P.endTrip(text)
    local t = trip
    if not t then return end
    trip = nil
    if t.mark then vh.marker_remove(t.mark) end
    if t.prompt then vh.note_close(t.prompt) end
    local o = C.out()[t.i]
    if o and o.ped == t.ped then o.busy, o.task = nil, nil end
    if t.brought and S.there(t.car) then vh.release(t.car) end
    if text then C.say(text) end
  end
  local function waypoint()
    local w = n("MAP::_GET_WAYPOINT_COORDS")
    if w and (w.x ~= 0 or w.y ~= 0) then return w end
  end
  function P.setOff()                             -- to your waypoint, with you in the car
    local t, w = trip, waypoint()
    if not t then return end
    if not w then return C.say("set a waypoint on the map first") end
    t.state, t.goal, t.till = "driving", {x = w.x, y = w.y}, vh.ticks() + 900000
    if t.prompt then vh.note_close(t.prompt); t.prompt = nil end
    drive(t, w)
    log("the driver sets off, %.0f m", S.far(S.pos(S.me()), w))
    C.say(C.members()[t.i].name .. " drives you to your waypoint")
  end
  function P.driveMe()
    if trip and trip.state == "here" and S.car(S.me()) == trip.car then return P.setOff() end
    if trip then return C.say("the car is on its way") end
    local i, _, o = P.with(1)
    if not i then return C.say("no driver is with you") end
    local me = S.me()
    local car = S.car(me)
    if not car then return C.say("get into a car first, or let the driver pick you up") end
    if not waypoint() then return C.say("set a waypoint on the map first") end
    if n("ENTITY::GET_ENTITY_SPEED", car) > 3 then return C.say("stop the car first") end
    local mine = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me
    vh.after(0, function()
      if mine then
        if S.car(o.ped) then n("PED::_WARP_PED_OUT_OF_VEHICLE", o.ped); vh.wait(150) end
        if not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, 0) then return C.say("the seat beside you is taken") end
        n("PED::SET_PED_INTO_VEHICLE", me, car, 0)
        vh.wait(150)
      end
      if not S.alive(o.ped) then return end
      n("PED::SET_PED_INTO_VEHICLE", o.ped, car, -1)
      o.busy, o.target = true, nil
      trip = {i = i, ped = o.ped, car = car, state = "here", till = vh.ticks() + 60000}
      P.setOff()
    end)
  end
  local function somewhere(here, far)             -- a point of a road about so far away
    for _ = 1, 10 do
      local a = math.random() * 2 * math.pi
      local spot = vh.road_near({x = here.x + math.cos(a) * far, y = here.y + math.sin(a) * far, z = here.z})
      if spot and S.far(spot, here) > far * 0.5 and S.far(spot, here) < far * 2 then return spot end
    end
  end
  local function place(here, near, far)           -- a free piece of a lane that leads to you -> place, direction, is it in view; or nil and why
    local last, full
    for _ = 1, 3 do
      local at, h, seen, how = S.approach(here, near, far, last)
      if not at then break end
      last = how
      local free, r, _, taken = C.room.near(at, h, 0, 32)
      if free then return free, r, seen end
      full = taken
    end
    if full then log("%s", full) end
    return nil, full and "every road near you is full of cars. Go to an open road" or "no road near you"
  end
  function P.pickUp()
    if trip then return C.say("the car is on its way") end
    if C.cell and C.cell() then return C.say("nobody comes along into a cell") end
    if not S.free() then return C.say("not now") end
    if S.car(S.me()) then return C.say("you sit in a car already") end
    local i
    for k, m in ipairs(C.members()) do if P.has(m, 1) and not P.away(m) then i = k break end end
    if not i then return C.say("nobody of them is a driver, or the driver is in hospital") end
    vh.after(0, function()
      local here = S.pos(S.me())
      local spot, h = place(here, 90, 150)
      if not spot then return C.say(h) end
      local car = vh.spawn_vehicle(S.model({C.lastCar() or "sultan", "sultan"}), {x = spot.x, y = spot.y, z = spot.z + 0.5}, h)
      if not car then return C.say("no car could be made - is SETTINGS > Labs > experimental spawning ON?") end
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
      vh.wait(200)
      if trip or not C.members()[i] then vh.release(car) return end
      local o = C.out()[i] or C.bringAt(i, {x = spot.x + 2, y = spot.y + 2, z = spot.z + 0.5}, h)
      if not o or not S.alive(o.ped) then vh.release(car) return C.say("the driver could not come") end
      n("PED::SET_PED_INTO_VEHICLE", o.ped, car, -1)
      o.busy, o.target = true, nil
      trip = {i = i, ped = o.ped, car = car, state = "coming", brought = true, till = vh.ticks() + 120000, since = vh.ticks(), mark = vh.marker_add_for(car, "friendly")}
      drive(trip, vh.road_near(here) or here)
      log("the driver comes from %.0f m", S.far(spot, here))
      C.say(C.members()[i].name .. " is on the way with a car")
    end)
  end
  local function arrived(t)
    t.state, t.till = "here", vh.ticks() + 180000
    n("VEHICLE::BRING_VEHICLE_TO_HALT", t.car, 6.0, 3, false, false)
    C.say(C.members()[t.i].name .. " is here")
    t.prompt = vh.prompt{text = "Get in", entity = t.car, radius = 6, on_use = function()
      local me = S.me()
      if not me or S.car(me) then return end
      for _, s in ipairs({0, 2, 1}) do
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", t.car, s) then
          n("TASK::TASK_ENTER_VEHICLE", me, t.car, 9000, s, 1.0, 1)
          vh.after(9500, function() if trip == t and S.alive(S.me()) and not S.car(S.me()) and n("VEHICLE::IS_VEHICLE_SEAT_FREE", t.car, s) and S.far(S.pos(S.me()), S.pos(t.car)) < 8 then n("PED::SET_PED_INTO_VEHICLE", S.me(), t.car, s) end end)
          return
        end
      end
    end}
  end
  local function tripStep(now)
    local t = trip
    if not S.alive(t.ped) or not S.there(t.car) then return P.endTrip("the ride is off") end
    local me = S.me()
    local here, at, inside = S.pos(me), S.pos(t.car), S.car(me) == t.car
    if t.state == "coming" then
      if S.far(here, at) < 16 then return arrived(t) end
      if now - t.since > 45000 and S.far(here, at) > 40 and not n("ENTITY::IS_ENTITY_ON_SCREEN", t.car) then      -- stuck somewhere: a road close by, out of sight
        t.since = now
        local spot, h, seen = place(here, 40, 70)
        if spot and not seen then
          n("ENTITY::SET_ENTITY_COORDS", t.car, spot, false, false, false, false, -1.0)
          n("ENTITY::SET_ENTITY_HEADING", t.car, h)
          n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", t.car, true, 0, false)
          drive(t, vh.road_near(here) or here)
        end
      end
      if now > t.till then P.endTrip("the driver did not get through") end
    elseif t.state == "here" then
      if inside and waypoint() then return P.setOff() end
      if inside and not t.told then t.told = true; C.say("set a waypoint on the map, then we go") end
      if now > t.till then P.endTrip("the car leaves again") end
    elseif not inside then P.endTrip("you got out")
    elseif S.far(here, t.goal) < 25 then
      n("VEHICLE::BRING_VEHICLE_TO_HALT", t.car, 6.0, 2, false, false)
      log("the driver arrived")
      P.endTrip("here we are")
    elseif now > t.till then P.endTrip("this takes too long, you had better drive") end
  end

  -- ---------------------------------------------------------------- what they want, and what they say
  local REQUESTS = {
    money = {ask = "My brother is in trouble. It would take $400 to get him out of it.", yes = "Here, take it", price = 400},
    visit = {ask = "There is somebody I have to see. Would you come along? It is not far.", yes = "Let's go"},
    quiet = {ask = "Can we have ten minutes without the police, just once?", yes = "I promise"},
  }
  local KINDS = {"money", "visit", "quiet"}
  P.requests = REQUESTS
  -- The mark of a visit, one for each of them. It was one for all: with two promises the first mark stayed on the map for good, and after
  -- a load there was none at all, though the promise is kept in the store.
  local wishMarks = setmetatable({}, {__mode = "k"})
  local function showWish(m)
    local w = m.wish
    if not w or w.kind ~= "visit" or not w.x or wishMarks[m] ~= nil then return end
    wishMarks[m] = vh.marker_add({x = w.x, y = w.y, z = w.z}, "objective") or false
    vh.emit("guide_to", {name = m.name .. "'s visit", x = w.x, y = w.y, z = w.z, from = "crew"})
  end
  function P.wants(m) return not m.done and not m.wish and m.loyal >= 60 end
  local function second(m)                        -- the request is done: a second trade opens
    m.wish, m.done = nil, true
    P.change(m, 20)
    local options = {}
    for t, name in ipairs(TRADES) do if t ~= m.trade then options[#options + 1] = {id = tostring(t), text = name, right = DOES[t]:sub(1, 24)} end end
    local first = tonumber(options[1].id)
    local function take(t) m.second = t; C.save(); C.build(); log("%s learns %s", m.name, TRADES[t]); C.say(m.name .. " can do more now: " .. TRADES[t]:lower()) end
    m.second = first                             -- it is earned now: a save, a load or the mod off while the question stands keeps it
    C.save()
    if not vh.decide{title = m.name .. " will not forget that", text = "What should " .. m.name .. " learn on top?", options = options, confirm = "That one", seconds = 60,
      on_answer = function(id) take(tonumber(id) or first) end} then take(first) end
  end
  function P.request(i, m)
    if not P.wants(m) then return end
    local kind = m.kind or KINDS[math.random(#KINDS)]
    m.kind = kind
    C.save()
    local r = REQUESTS[kind]
    local o = C.out()[i]
    -- the sum is part of what they say, so it is the same in every balance
    vh.talk{ped = o and o.ped, name = m.name, text = r.ask, seconds = 30, options = {{id = "yes", text = r.yes, right = r.price and "$" .. r.price or nil}, {id = "no", text = "Not now"}}, on_answer = function(id)
      if id ~= "yes" then return end
      if kind == "money" then
        local ok, why = vh.cash_take(r.price)
        if not ok then return C.say("not paid: " .. tostring(why)) end
        vh.emit("expense", {from = "crew", what = "for " .. m.name, sum = r.price, t = S.minute()})
        return second(m)
      end
      m.wish = {kind = kind, left = 600}
      if kind == "visit" then
        local spot = somewhere(S.pos(S.me()), 900) or somewhere(S.pos(S.me()), 380)      -- the game knows roads about 400 m around you
        if not spot then m.wish = nil return C.say("no road near you") end
        m.wish.x, m.wish.y, m.wish.z = spot.x, spot.y, spot.z
        showWish(m)
      end
      C.save()
    end}
  end
  function P.dropWish(m)
    if not m or not m.wish then return end
    if m.wish.kind == "visit" then
      vh.emit("guide_off", {from = "crew"})
      if wishMarks[m] then vh.marker_remove(wishMarks[m]) end
      wishMarks[m] = nil
    end
    m.wish = nil
    C.save()
  end
  local function wishes(here)                     -- once a second
    for i, m in ipairs(C.members()) do
      local o, w = C.out()[i], m.wish
      if w then showWish(m) end                   -- after a load: the place is on the map again
      if w and o and S.alive(o.ped) and S.far(S.pos(o.ped), here) < 40 then
        if w.kind == "quiet" then
          if n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) > 0 then w.left = 600 else w.left = w.left - 1 end
          if w.left <= 0 then second(m) end
        elseif w.kind == "visit" and w.x and S.far(here, w) < 25 then
          P.dropWish(m)
          C.say(m.name .. ": \"That was important to me. Thank you\"")
          second(m)
        end
      end
    end
  end
  local LINES = {
    {"I know a shortcut, but you would not like it", "Whoever drives like that never had a lesson", "Give me the wheel and we are there"},
    {"You should drink more water. Seriously", "I have seen worse. Not often", "If it bleeds, call me first"},
    {"Let me do the talking next time", "Everybody has a price. Mostly it is a compliment", "Smile, then they do not ask"},
    {"Quiet around here. I do not trust it", "I counted three exits. You?", "Breathe out, then pull. That is all"},
  }
  local EVERY = {"So what is the plan?", "Good money, good company", "Are we being followed, or is that only me?", "I could eat something", "Remember the last time? Me neither",
                 "If this goes well I buy a boat", "You are not so bad as a boss", "My feet are killing me"}
  local SOUR = {"I am still waiting for my money", "One more day like this and I am gone", "Others pay better", "Do you even know my name?"}
  local NIGHT = {"This city never sleeps, and neither do we", "At night everything looks cheaper"}
  local nextLine, lastLine = 0, ""
  function P.line(m)
    local from = m.loyal < 35 and SOUR or math.random(3) == 1 and LINES[m.trade] or m.second and math.random(4) == 1 and LINES[m.second] or (S.hour() >= 22 or S.hour() < 5) and math.random(3) == 1 and NIGHT or EVERY
    local text = from[math.random(#from)]
    if text == lastLine then text = from[text == from[1] and 2 or 1] end
    lastLine = text
    return text
  end
  local function chatter(now)
    if C.cfg.chat == false or now < nextLine then return end
    nextLine = now + math.random(240, 420) * 1000
    if not S.free() then return end
    local ready = {}
    for i, o in pairs(C.out()) do if S.alive(o.ped) and not o.target and C.members()[i] then ready[#ready + 1] = C.members()[i] end end
    if #ready == 0 then return end
    local m = ready[math.random(#ready)]
    C.say(m.name .. ": \"" .. P.line(m) .. "\"")
  end

  -- A heavy bump with somebody of them in your car: they say what they think of it (in testing: not yet seen in the game).
  local BUMPS = {{"Three metres to the left there was a road", "And you do not let me drive?"}, {"Everybody still has ten fingers? Good", "Watch your neck tomorrow. That comes later"},
    {"Nobody saw that. Nobody", "We tell the insurance it was a deer"}, {"Contact, front left", "If that was a tactic, tell me the next time"}}
  local BUMPED = {"That was the kerb. Was that the kerb?", "I had a coffee in my hand", "Slow is also a speed", "The car was nice. Before"}
  local SHAKEN = {"For this money I do not have to die", "Let me out at the next corner. No, I mean it"}
  local lastSpeed, lastCar, bumpAt = 0, nil, -1e9
  local function bump(now, me)
    local car = S.car(me)
    local speed = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
    local hit = car ~= nil and car == lastCar and lastSpeed - speed > 9      -- as with Partner: from 35 kph to nothing within a second
    local less = lastSpeed - speed
    lastSpeed, lastCar = speed, car
    if not hit or C.cfg.chat == false or now - bumpAt < 60000 then return end
    local ready = {}
    for i, o in pairs(C.out()) do if S.alive(o.ped) and C.members()[i] and n("PED::GET_VEHICLE_PED_IS_USING", o.ped, false) == car then ready[#ready + 1] = C.members()[i] end end
    if #ready == 0 then return end
    bumpAt = now
    local m = ready[math.random(#ready)]
    local from = m.loyal < 35 and SHAKEN or math.random(2) == 1 and BUMPS[m.trade] or BUMPED
    log("a bump: %.0f m/s less", less)
    C.say(m.name .. ": \"" .. from[math.random(#from)] .. "\"")
  end

  function P.bonus(m)
    if m.gift == S.day() then return C.say(m.name .. " got something today already") end
    local ok, why = vh.cash_take(100)
    if not ok then return C.say("not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "crew", what = "a bonus for " .. m.name, sum = 100, t = S.minute()})
    m.gift = S.day()
    P.change(m, 8)
    C.say(m.name .. " is pleased about $100")
  end
  function P.talk(i)                              -- the short right click on one of them
    local m, o = C.members()[i], C.out()[i]
    if not m or not o then return false end
    local options = {{id = "how", text = "How are you?"}, {id = "bonus", text = "This is for you", right = "$100", why = m.gift == S.day() and "Once a game day" or nil}}
    if P.wants(m) then options[#options + 1] = {id = "wish", text = "Is there something I can do for you?"} end
    if m.wish then options[#options + 1] = {id = "drop", text = "I can't keep my promise"} end
    if m.owed > 0 then options[#options + 1] = {id = "pay", text = "Here are the wages for all of you", right = "$" .. P.owed()} end
    options[#options + 1] = {id = "home", text = "Go home for today"}
    return vh.talk{ped = o.ped, name = m.name, side = P.trade(m):sub(1, 24), level = math.max(1, math.min(5, m.loyal // 20 + 1)), text = P.line(m), seconds = 30, options = options, on_answer = function(id)
      if id == "how" then C.say(m.name .. " " .. P.mind(m.loyal))
      elseif id == "bonus" then P.bonus(m)
      elseif id == "wish" then P.request(i, m)
      elseif id == "drop" then P.dropWish(m); P.change(m, -5)
      elseif id == "pay" then P.pay()
      elseif id == "home" then C.drop(i) end
    end} ~= nil
  end

  -- ---------------------------------------------------------------- once a second
  local together = 0
  function P.step(now)
    local me = S.me()
    if not me or not S.alive(me) then return end
    if trip then tripStep(now) end
    local mission = vh.has("mission") and vh.mission() ~= false
    if not mission then payday() end
    if not C.called() then return end
    if not mission then medic(now); wishes(S.pos(me)); bump(now, me); chatter(now) end
    together = together + 1
    if together >= 600 then                       -- ten minutes together
      together = 0
      for i, o in pairs(C.out()) do if S.alive(o.ped) then P.change(C.members()[i], 1) end end
    end
  end
  vh.on("date_ask", function() for _, m in ipairs(C.members()) do if m.worked or m.owed > 0 then S.date("pay", "Crew: wages", S.day() + 1, 10) return end end end)
  vh.on("day_ask", function()
    local sum = P.owed()
    if #C.members() > 0 then vh.emit("day_line", {from = "Crew", text = #C.members() .. (sum > 0 and ", wages open $" .. sum or "")}) end
  end)
  function P.stop() capBack() P.endTrip() for _, m in ipairs(C.members()) do if m.wish and m.wish.kind == "visit" then P.dropWish(m) end end end
  return P
end
