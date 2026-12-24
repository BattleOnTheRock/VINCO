-- City services, your own arrest: you gave yourself up, and the patrol car fetches YOU. The car and its people are those of crew.lua, the
-- cuffs and the way into the car those of patrol.lua, the drive that of the part Rides. Police Supremacy asks for it once you have
-- stood still; what comes at the station (the fine, a sentence) is its business and that of the part Prison.
--   calling   the car is being placed; nothing has happened to you yet, so a "no" up to here leaves the old way whole
--   coming    hands up. The officer who saw you walks over and cuffs you, else the one of the car does
--   cuffed    you wait for the car
--   led       the officer walks you to it, a step behind you, opens the back door and shuts it (crews.lead); if you do not get in, you are put onto the seat
--   riding    the whole way, a short part of it, or none (Police Supremacy's setting); what does not get through ends in the dark, too
--   out       arrived without the part Prison: you get out in front of the station
--   dark      put down at the station: into its hall with the part Prison, else onto the road's edge
--   station   cuffs off, everything given back; waits for Police Supremacy to say what became of it
-- Events (docs/lua-api.md): "own_arrest" and "own_arrest_end", "own_arrest_stop" from Police Supremacy, "own_arrest_state" back to it.
-- Your controls are never taken away: run, shoot or get out, and it is over and the stars are back. The game's OWN arrest goes first when
-- it began before the cuffs: then this here steps aside. One that begins after them is called off. Seen in the game on 2026-12-22 and 23:
-- cuffs, the way to the car, the ride, the station. Each step is looked at, has a time limit and a way on, and tells the log of it.

return function(vh, H)
  local n, crews = H.n, H.crews
  local alive, there, pos, flat, road, carOf = crews.alive, crews.there, crews.pos, crews.flat, crews.road, crews.carOf
  local function log(...) H.log("own arrest: " .. string.format(...)) end
  local STATIONS = {                             -- the ones the part Prison can use; the place is in the hall (STATION in prison/main.lua)
    {name = "Hamlet police station", x = -2654.6, y = -3530.5, z = 10.4},
  }
  local ASK_MOST, COME_MOST, IN_MOST = 10000, 75000, 150000     -- until the car stands somewhere; until it is here; until you sit in it
  local CUFF = 1800                              -- after the cuffs, as in patrol.lua
  local PART, RIDE_MOST = 40000, 900000          -- a short part of the ride; the longest one
  local START_MOST, STAND_MOST, NO_NEARER = 20000, 90000, 240000       -- does not drive off; stands (a red light took over 30 s); comes no nearer
  local ANSWER_MOST = 75000                      -- the question at the station waits 45 s for you
  local ROAD_NEAR, ROAM, RUN = 60, 10, 8         -- metres: the road from you; steps you may take; away from the car while you are led
  local TAB, ROWS = "Wanted", {"Never wanted", "Police ignore you"}     -- as in Prison: nobody shoots at somebody who is led away
  local UNARMED = {[0x5595784F] = true, [0xA2719263] = true}
  local TALK = {
    cuffs = "Hands behind your back. You are coming with us.",
    come = "Come with me. Slowly.",
    car = "Get in. Mind your head.",
    there = "Here we are. Out you get.",
    ride = {"Good thing you stopped. Most of them never do.", "Sit back. This will take a moment.", "Take a good look at the city.", "Quiet back there? Fine by me."},
  }
  local a                                        -- the arrest that runs, or nil
  local owed                                     -- somebody we cuffed: looked at until the game says that the cuffs are off
  local fine                                     -- the game's own arrest was called off: the money you had, until it is all there again
  local timer, last
  local tick
  local F = {}

  local function clock() timer = timer or vh.every(250, tick) end
  local function me() return crews.me() end
  local function black() return n("CAM::IS_SCREEN_FADED_OUT") or n("CAM::IS_SCREEN_FADING_OUT") or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") end
  local function cuffsOn(p) return n("TASK::IS_PED_CUFFED", p) == true end
  local function send(state, more)
    local v = {state = state}
    for k, x in pairs(more or {}) do v[k] = x end
    vh.emit("own_arrest_state", v)
    return v
  end
  local function report(x, state, more) x.said, x.saidAt = send(state, more), vh.ticks() end
  local function speak(x, who, text)
    if x.talk and vh.has("talk") and alive(who) then vh.talk{ped = who, name = "Officer", text = text, seconds = 4} end
  end

  -- ---------------------------------------------------------------- giving back: works at once and never waits
  local function rowsOn(x)
    if not vh.has("row") or not vh.has("row_state") then return false end
    local mine = {}
    for _, r in ipairs(ROWS) do
      local ok, on = vh.row_state(TAB, r)
      if not ok then return false end
      if not on then mine[#mine + 1] = r end
    end
    x.rows = mine
    for _, r in ipairs(mine) do
      local ok, why = vh.row(TAB, r, true)
      if not ok then log("row %s: %s", r, tostring(why)) return false end
    end
    return true
  end
  local function rowsBack(x)
    for _, r in ipairs(x.rows or {}) do
      local ok, on = vh.row_state(TAB, r)
      if ok and on then vh.row(TAB, r, false) end
    end
    x.rows = nil
  end
  local function put(ped, at, h)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = at.x, y = at.y, z = at.z})
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = at.x, y = at.y, z = at.z}, false, false, false, 0.0)
    if h then n("ENTITY::SET_ENTITY_HEADING", ped, h) end
  end
  local function handsFree(ped)                  -- hands down, cuffs off
    n("TASK::CLEAR_PED_TASKS", ped, true, false)
    if owed or cuffsOn(ped) then n("TASK::UNCUFF_PED", ped) end
  end
  -- After the end: are they really off? Where the game took over (wait), it takes them off itself after some eight seconds (measured in
  -- its own arrest); only what is left then is ours.
  local function loosen(now)
    local ped = me()
    if not owed or now - owed.at > 180000 then owed = nil
    elseif owed.wait and (now - owed.at < 12000 or now - owed.at < 40000 and n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) == true) then return
    elseif alive(ped) and not black() then
      if not cuffsOn(ped) then
        log("cuffs off, seen %.1f s after the end", (now - owed.at) / 1000)
        owed = nil
      else
        owed.looks = owed.looks + 1
        if owed.looks % 4 == 1 then handsFree(ped) end
        if owed.looks == 40 then log("STILL CUFFED ten seconds after the end") end
      end
    end
    if not owed and not a and not fine and timer then vh.cancel(timer); timer = nil end
  end
  -- The game books the price of its own arrest at once ($15,000 on 2026-12-23), also of one that was called off. You are in our arrest, not
  -- in both: what went missing within 15 s goes back into the account, once.
  local function purse()                         -- nil while one of the two can't be read: that is no loss
    local c, b = vh.cash(), vh.has("bank") and vh.bank() or nil
    return c and b and c + b
  end
  local function refund(now, last)
    local f = fine
    if not f then return end
    local have = me() == f.ped and purse()
    if me() ~= f.ped then fine = nil
    elseif f.paid then
      if have and have >= f.money then log("the game's price is back, %.1f s later", (now - f.paid) / 1000) fine = nil
      elseif now - f.paid > 15000 then log("THE GAME'S PRICE IS NOT BACK after 15 s: %s of %d", tostring(have), f.money) fine = nil end
    elseif not have then return
    elseif have < f.money then
      local less = f.money - have
      if less ~= f.less then f.less, f.seen = less, now end
      if not last and now - f.seen < 1000 then return end      -- still being booked
      local ok, why = vh.bank_add(math.min(2000000, less))
      log("the game took $%d for its own arrest, back into the account: %s", less, tostring(why))
      if ok then
        f.paid = now
        vh.emit("untaxed", {amount = less, what = "the price of the game's own arrest"})
        vh.notify("Police: the game's own fine of $" .. less .. " comes back in a moment")
      else
        f.seen, f.tries = now + 2000, (f.tries or 0) + 1
        if f.tries >= 5 then fine = nil end
      end
    elseif now > f.till or not a and now - f.last > 1500 and n("PLAYER::IS_PLAYER_BEING_ARRESTED", f.ped, true) == true then fine = nil end      -- nothing taken, or arrested anew
  end
  local function dismiss(x)                      -- the officer who saw you goes back to work
    local c = x.cop
    x.cop = nil
    if not alive(c) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, false)
    n("TASK::TASK_WANDER_STANDARD", c, 10.0, 0)
  end
  local function seated(x) local u = x.unit; return u and there(u.car) and carOf(x.ped) == u.car end      -- or about to
  local function sits(x)
    if not seated(x) then return false end
    for seat = 2, 0, -1 do if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", x.unit.car, seat) == x.ped then return true end end
  end
  local function noPrompt(x) if x.prompt then vh.note_close(x.prompt); x.prompt = nil end end
  local function letCarGo(x, why)
    local u = x.unit
    x.unit = nil
    if u then crews.over(u, why) end
  end
  -- how: "game": its own arrest goes on, hands off you; "load": you are somewhere else now; home: back to where you gave up
  local function giveBack(x, how, why, home)
    noPrompt(x)
    vh.task_line("own_arrest")
    rowsBack(x)
    local ped = x.ped
    if there(ped) then
      if seated(x) then
        if (n("ENTITY::GET_ENTITY_SPEED", x.unit.car) or 0) > 0.3 then n("VEHICLE::BRING_VEHICLE_TO_HALT", x.unit.car, 5.0, 2, false, false) end
        n("PED::_WARP_PED_OUT_OF_VEHICLE", ped)
      end
      if (x.frozen or home) and how ~= "game" and how ~= "load" and me() == ped and alive(ped) then put(ped, x.home, x.home.h) end
      if x.frozen then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
      if how ~= "game" and alive(ped) then handsFree(ped) end      -- dead: loosen() waits until the game has brought you back
    end
    if owed then owed.at, owed.looks, owed.wait = vh.ticks(), 0, how == "game"; clock() end
    if x.dark then vh.dim(0, 500) end
    x.frozen, x.dark = false, false
    dismiss(x)
    letCarGo(x, why)
  end
  local function finish(how, why, home)
    local x = a
    if not x then return end
    a = nil
    last = why
    log("over in state %s: %s, %s; %.0f s, %.0f m driven", x.state, how, why, (vh.ticks() - x.start) / 1000, x.driven)
    giveBack(x, how, why, home)
    send("over", {how = how == "load" and "off" or how, text = why})
  end
  local function refuse(why)                     -- nothing has happened yet
    local x = a
    a = nil
    last = "not as a scene: " .. why
    log("%s", last)
    if x then giveBack(x, "refused", why) end
    send("refused", {text = why})
  end

  -- ---------------------------------------------------------------- why it can't be a scene
  local function whyNot(ped)
    if not crews.can() or not vh.has("row") then return "this needs a newer menu" end
    if not ped or not alive(ped) or black() then return "not now" end
    if not vh.has("mission") or vh.mission() ~= false then return "a mission runs" end
    if carOf(ped) or not n("PED::IS_PED_ON_FOOT", ped) then return "you are not on foot" end
    if n("ENTITY::IS_ENTITY_IN_WATER", ped) or n("PED::IS_PED_SWIMMING", ped) then return "you are in the water" end
    if n("ENTITY::IS_ENTITY_IN_AIR", ped) or n("PED::IS_PED_FALLING", ped) or n("PED::IS_PED_CLIMBING", ped) then return "you are not on the ground" end
    if (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0 then return "you are in a building" end
    local at = pos(ped)
    local r = road(at, ROAD_NEAR)
    if not r or math.abs(r.z - at.z) > 12 then return "no road is near you" end
  end

  -- ---------------------------------------------------------------- the cuffs, and into the car
  local function cuff(x, by)
    if not cuffsOn(x.ped) then n("TASK::CUFF_PED", x.ped) end
    owed = {at = vh.ticks(), looks = 0}
    x.cuffed, x.state = vh.ticks(), "cuffed"
    log("cuffed by %s after %.1f s", by, (x.cuffed - x.start) / 1000)
    report(x, "cuffed")
  end
  local function work(x)                         -- the officer of the car, as in patrol.lua
    return function(u, now)
      if a ~= x then return true end
      local p, cop = x.ped, u.crew[1]
      if sits(x) then
        crews.led(u, x.way or {})
        log("on the back seat, %.1f s after the cuffs%s", (now - x.cuffed) / 1000, x.helped and ", put there" or "")
        x.state = "seated"
        report(x, "seated")
        return true
      end
      if not x.entering and flat(pos(p), pos(cop)) > 4 then return "again" end
      if not x.cuffed then
        crews.face(u, 1, p)
        speak(x, cop, TALK.cuffs)
        return cuff(x, "the officer of the car")
      end
      if now - x.cuffed < CUFF then return end
      if not x.entering then
        x.entering, x.far, x.state, x.way = now, flat(pos(p), pos(u.car)), "led", {}
        log("you are led to the car, %.0f m, cuffed %s", x.far, tostring(cuffsOn(p)))
        speak(x, cop, TALK.come)
        dismiss(x)
        report(x, "led")
      end
      local step = x.way.step
      local no = crews.lead(u, 1, p, now, x.way)
      x.helped = x.way.helped
      if x.way.step == "in" and step ~= "in" then speak(x, cop, TALK.car) end
      if no then finish("broken", "you did not get into the car") return true end
    end
  end

  -- ---------------------------------------------------------------- at the station
  local function atStation(x, place)             -- everything is yours again before anybody asks you anything
    x.state, x.place, x.since = "station", place, vh.ticks()
    noPrompt(x)
    vh.task_line("own_arrest")
    rowsBack(x)
    handsFree(x.ped)
    if owed then owed.at, owed.looks = vh.ticks(), 0 end
    letCarGo(x, "arrived")
    local at = pos(x.ped)
    log("at the station (%s) %.1f, %.1f, %.1f after %.0f s, %.0f m driven, cuffed %s", place, at.x, at.y, at.z, (x.since - x.start) / 1000, x.driven, tostring(cuffsOn(x.ped)))
    report(x, "station", {place = place})
  end
  -- In the dark to the station: into its hall, or onto the edge of the road in front of it. The ground has to load first, and far away
  -- the roads are not known before you are there.
  local function carry(x, place)
    x.state, x.since = "dark", vh.ticks()
    noPrompt(x)
    vh.task_line("own_arrest")
    vh.after(0, function()
      local ped, to = x.ped, x.station
      local function on(ms) vh.wait(ms) return a == x and me() == ped and alive(ped) end
      local function ground()
        for i = 1, 40 do
          if not on(200) then return false end
          if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then return true end
        end
        log("the ground was not reported as loaded in 8 s")
        return true
      end
      if a ~= x then return end
      x.dark = true
      vh.dim(1, 700, to.name)
      if not on(900) then return end
      if seated(x) then
        n("PED::_WARP_PED_OUT_OF_VEHICLE", ped)
        if not on(150) then return end
      end
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      x.frozen = true
      letCarGo(x, "you are there")
      put(ped, to)
      if not ground() then return end
      if place == "street" then
        local r
        for _ = 1, 8 do
          r = road(to, 150)
          if r then break end
          if not on(600) then return end
        end
        if r then                                -- beside its middle, on the side of the station
          local d = math.max(1, flat(r, to))
          local at = {x = r.x + (to.x - r.x) / d * 4, y = r.y + (to.y - r.y) / d * 4, z = r.z + 1.0}
          put(ped, at, math.atan(at.x - r.x, r.y - at.y))      -- looking at the road
          if not ground() then return end
          put(ped, at)
        else
          log("no road is known at the station: you are put into its hall")
          place = "hall"
        end
      else put(ped, to) end
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
      x.frozen = false
      if x.leaving then                          -- the fine it was: that is all
        vh.dim(0, 800)
        x.dark = false
        return finish("done", "you are free to go")
      end
      atStation(x, place)
      if not on(700) then return end             -- Prison may not want to ask at all: then it stays dark on the way out
      if x.answer and place == "hall" then x.leaving = true return carry(x, "street") end
      if x.answer then return finish("done", "you are free to go") end      -- called off on the way
      vh.dim(0, 800)
      x.dark = false
    end)
  end
  local function arrive(x, how)
    local left = flat(pos(x.ped), x.station)
    log("the ride is over (%s): %.0f s, %.0f m driven, %.0f m left", how, (vh.ticks() - x.since) / 1000, x.driven, left)
    noPrompt(x)
    vh.task_line("own_arrest")
    local prison = vh.better and vh.better.running("prison")
    if how == "there" then speak(x, x.unit and x.unit.crew[1], TALK.there) end
    if how == "there" and not prison then
      x.state, x.since, x.leaves = "out", vh.ticks(), nil
      report(x, "arrived")
      return
    end
    carry(x, prison and "hall" or "street")
  end

  -- ---------------------------------------------------------------- the ride (crew.lua calls it four times a second)
  local function aboard(x)
    return function(u, now)
      if a ~= x then return end
      if x.state == "out" or x.state == "dark" then return crews.halt(u) end
      local here = pos(u.car)
      if x.state ~= "riding" then
        x.state, x.since, x.at, x.bestAt, x.stood = "riding", now, here, now, now
        pcall(n, "VEHICLE::SET_VEHICLE_DOORS_SHUT", u.car, false)
        x.to = road(x.station, 150)
        x.rough, x.to = x.to == nil, x.to or x.station
        crews.go(u, x.to)
        if x.ride ~= "skip" and vh.has("prompt") then
          x.prompt = vh.prompt{text = "Skip the ride", on_use = function() if a == x and x.state == "riding" then arrive(x, "skipped by you") end end}
        end
        log("the car takes you to %s, %.0f m, road there %s, ride %s", x.station.name, flat(here, x.to), x.rough and "not known yet" or "known", x.ride)
        report(x, "riding")
      end
      if x.rough and flat(here, x.station) < 600 and now - (x.lookAt or 0) > 3000 then      -- close enough: the map knows its roads now
        x.lookAt = now
        local r = road(x.station, 150)
        if r then x.to, x.rough = r, false; crews.go(u, r) end
      end
      local step, left = flat(here, x.at), flat(here, x.to)
      if step < 40 then x.driven = x.driven + step end
      x.at = here
      if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) > 1 then
        if not x.moved then
          x.moved = now
          log("the car moves, %.1f s after everybody sat in it", (now - x.since) / 1000)
          report(x, "moving")
        end
        x.stood = nil
      else x.stood = x.stood or now end
      if not x.best or left < x.best - 10 then x.best, x.bestAt = left, now end
      if left < 16 or x.heldAt then
        x.heldAt = x.heldAt or now
        crews.halt(u)
        if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) < 0.6 or now - x.heldAt > 5000 then arrive(x, "there") end
        return
      end
      if x.moved and x.ride == "skip" and now - x.moved > 3000 then return arrive(x, "no ride wanted") end
      if x.moved and x.ride ~= "whole" and now - x.moved > PART then return arrive(x, "a short part") end
      if not x.moved and now - x.since > START_MOST then return arrive(x, "it does not drive off") end
      if x.stood and now - x.stood > STAND_MOST or now - x.bestAt > NO_NEARER then return arrive(x, "stuck") end
      if now - x.since > RIDE_MOST then return arrive(x, "it takes too long") end
      if x.stood and now - x.stood > 12000 and now - (x.again or 0) > 12000 then x.again = now; crews.go(u, x.to) end
      if x.moved and x.lines < #TALK.ride and now - x.moved > 8000 + x.lines * 30000 then
        x.lines = x.lines + 1
        speak(x, u.crew[1], TALK.ride[x.lines])
      end
    end
  end

  -- ---------------------------------------------------------------- the clock
  local function hurtOne(x)                      -- an officer you hit since it began
    local u = x.unit
    for _, p in ipairs({x.cop or false, u and u.driver or false, u and u.crew[1] or false}) do
      if p and there(p) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, x.ped, true, true) and not x.before[tostring(p)] then return true end
    end
  end
  local function resists(x, now)                 -- what ends it: said the way the notice needs it
    local ped = x.ped
    if n("PED::IS_PED_SHOOTING", ped) then return "you opened fire" end
    if hurtOne(x) then return "you hurt an officer" end
    local w = vh.weapon(ped)
    if w and w ~= 0 and not UNARMED[w] then
      x.armed = x.armed or now
      if now - x.armed > 700 then return "you drew a weapon" end
    else x.armed = nil end
    local inside = seated(x)
    if x.state == "seated" or x.state == "riding" then
      x.gone = not inside and (x.gone or now) or nil
      return x.gone and now - x.gone > 700 and "you got out of the car" or nil
    end
    if inside or x.helped then return end
    if carOf(ped) then
      if x.unit and carOf(ped) ~= x.unit.car and x.state ~= "led" then return "you got into a car" end
      return
    end
    if x.entering then
      if flat(pos(ped), pos(x.unit.car)) > x.far + RUN then return "you ran" end
    elseif flat(pos(ped), x.home) > ROAM then return "you ran" end
  end
  local LINE = {coming = "Hands up, keep still", cuffed = "The patrol car is on its way", led = "The officer walks you to the car", seated = "The officer gets in"}
  local function line(x)
    local u, mid, far = x.unit, LINE[x.state], nil
    if x.state == "riding" then
      mid = "To the " .. x.station.name
      far = flat(pos(x.ped), x.station)
    elseif mid and u and u.state == "driving" then far = u.far end
    if mid then vh.task_line("own_arrest", {left = "Under arrest", mid = mid, right = far and H.distText(far) or nil}) end
  end
  local function coming(x, now)                  -- the officer who saw you comes over, while the car is on its way
    if not x.cuffed and now - (x.handsAt or -99999) > 25000 then
      x.handsAt = now
      n("TASK::TASK_HANDS_UP", x.ped, 30000, x.cop, -1, 0)
    end
    local c = x.cop
    if x.cuffed or not c then return end
    if not alive(c) or carOf(c) then x.cop = nil return end
    if not x.held then                           -- his own arrest of you ends here: beside you already, he went on with it and the game took you
      x.held = true
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, true)
      n("TASK::CLEAR_PED_TASKS", c, false, false)
    end
    if flat(pos(c), pos(x.ped)) <= 2.2 then
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c, x.ped, 1500, 0.0, 0.0, 0.0)
      speak(x, c, TALK.cuffs)
      return cuff(x, "the officer who saw you")
    end
    if now - (x.walkAt or -99999) > 4000 then
      x.walkAt = now
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, true)
      n("TASK::TASK_GO_TO_ENTITY", c, x.ped, -1, 1.2, 1.4)
    end
  end
  function tick()
    if vh.has("paused") and vh.paused() then return end
    local now, x = vh.ticks(), a
    refund(now)
    if not x then return loosen(now) end
    local ped = me()
    if ped ~= x.ped then return finish("off", "somebody else is played") end
    if not alive(ped) then return finish("off", "you are down") end
    if vh.mission() == true then return finish("off", "a mission began") end
    if now - (x.tellAt or -99999) > 3000 then
      x.tellAt = now
      vh.emit("event_running", {id = "city-services"})
      if x.said and now - x.saidAt > 2500 then vh.emit("own_arrest_state", x.said); x.saidAt = now end      -- still at it
    end
    if x.state == "calling" then
      if x.unit.state == "making" then
        if now - x.start > ASK_MOST then refuse("no car could be placed") end
        return
      end
      if x.unit.state == "gone" then return end      -- ended() has said it
      if not rowsOn(x) then return refuse("the menu's rows " .. table.concat(ROWS, " and ") .. " cannot be used") end
      x.state = "coming"
      log("hands up at %.1f, %.1f, %.1f; an officer beside you: %s", x.home.x, x.home.y, x.home.z, x.cop and string.format("%.0f m", flat(pos(x.cop), x.home)) or "none")
      report(x, "coming")
    end
    if x.state == "station" then
      if owed then loosen(now) end
      if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then return finish("done", "the police are after you again") end
      if now - x.since > ANSWER_MOST then F.answer({how = "nothing"}) end
      return
    end
    if x.state == "dark" then
      if now - x.since > 60000 then finish("broken", "the way to the station broke off") end
      return
    end
    -- the game's own arrest, or its dark screen: that is its business. Its arrest counts only before our cuffs, which may answer the same
    local own = n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) == true
    if x.cuffed and not x.measured and now - x.cuffed > 1000 then
      x.measured = true
      log("a second after the cuffs: IS_PED_CUFFED %s, IS_PLAYER_BEING_ARRESTED %s", tostring(cuffsOn(ped)), tostring(own))
    end
    -- Begun by an officer in the same moment as ours: called off as long as the screen is not dark. The log says whether that works.
    if own and x.cuffed and not black() and (x.resets or 0) < 6 and now - (x.resetAt or -99999) > 700 then
      x.resets, x.resetAt = (x.resets or 0) + 1, now
      log("the game arrests you as well, called off (%d)", x.resets)
      n("PLAYER::RESET_PLAYER_ARREST_STATE", ped)
      if not fine and x.money then fine = {ped = ped, money = x.money} end
      if fine then fine.last, fine.till = now, now + 15000 end
    elseif not own and x.resetAt then log("the game's own arrest is gone, %.1f s after it was called off", (now - x.resetAt) / 1000) x.resetAt = nil end
    if own and not x.cuffed or black() then return finish("game", own and not x.cuffed and "the game arrests you itself" or "the game went dark") end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then      -- they need a moment to go
      x.stars = x.stars or now
      if now - x.stars > 3000 then return finish("off", "the police are after you again") end
    else x.stars = nil end
    if x.state == "out" then
      if not carOf(ped) then return atStation(x, "street") end
      if now - x.since > 9000 then n("PED::_WARP_PED_OUT_OF_VEHICLE", ped)
      elseif now - (x.leaves or -99999) > 3000 then x.leaves = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0) end
      if now - x.since > 14000 then carry(x, "street") end
      return
    end
    local why = resists(x, now)
    if why then return finish("ran", why) end
    line(x)
    if x.state == "coming" or x.state == "cuffed" then
      coming(x, now)
      if now - x.start > COME_MOST and x.unit.state == "driving" then return finish("broken", "the patrol car did not get through") end
    end
    if x.state ~= "riding" and now - x.start > IN_MOST then finish("broken", "it took too long") end
  end

  -- ---------------------------------------------------------------- the events
  local function ended(x)                        -- crew.lua's last word: the car is lost, or it never came
    return function(_, why)
      if a ~= x or not x.unit then return end
      why = why or "the patrol car is gone"
      if x.state == "calling" then return refuse(why) end
      if hurtOne(x) then return finish("ran", "you hurt an officer") end
      finish("broken", why)
    end
  end
  local function find(who)                       -- each part gets objects of its own, only the text is the same
    for _, p in ipairs(vh.nearby_people(60, 48)) do if tostring(p) == who then return p end end
  end
  function F.ask(v)
    if type(v) ~= "table" or a then return end
    local ped = me()
    local no = whyNot(ped)
    if no then return refuse(no) end
    local at = pos(ped)
    local x = {ped = ped, state = "calling", start = vh.ticks(), home = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)}, ride = v.ride, talk = v.talk ~= false,
               driven = 0, lines = 0, before = {}, money = purse()}
    for _, s in ipairs(STATIONS) do if not x.station or flat(at, s) < flat(at, x.station) then x.station = s end end
    local c = type(v.officer) == "string" and find(v.officer) or nil
    if alive(c) and not carOf(c) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", c) then
      x.cop = c
      x.before[tostring(c)] = n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", c, ped, true, true) or nil
    end
    a = x
    report(x, "calling")
    -- 60 to 130 m: from 169 m away you stood in cuffs for 21 to 28 s and nothing seemed to happen (2026-12-22, 23:26)
    x.unit = crews.send{name = "Patrol car", cars = H.patrol.CARS, people = {H.patrol.COP}, count = 1, near = 60, away = 130, park = 13, reach = 2.2, speed = 18.0, colour = "light_blue",
      siren = "quiet", goal = function() return x.home end, place = function() return pos(x.ped), x.ped end, work = work(x), aboard = aboard(x), ended = ended(x)}
    clock()
  end
  function F.answer(v)                           -- what became of it at the station: a sentence (Prison has you now), or you are free
    local x = a
    if not x or x.state ~= "station" or x.answer then return end
    x.answer = type(v) == "table" and tostring(v.how) or "nothing"
    log("the station: %s", x.answer)
    if x.answer == "prison" or x.place == "street" then return finish("done", x.answer == "prison" and "Prison has you" or "you are free to go") end
    if x.dark then return end                    -- carry() goes on by itself
    if flat(pos(x.ped), x.station) > 25 then return finish("done", "you are free to go") end      -- walked out already
    x.leaving = true
    carry(x, "street")
  end
  vh.on("own_arrest", function(_, v) F.ask(v) end)
  vh.on("own_arrest_end", function(_, v) F.answer(v) end)
  vh.on("own_arrest_stop", function()            -- Police Supremacy was switched off
    if not a then return end
    if a.state == "station" then return F.answer({how = "nothing"}) end
    if a.state == "dark" then a.answer = "nothing" else finish("off", "it was called off") end      -- in the dark: to its end, then free
  end)

  function F.on() return a ~= nil end
  local SAY = {calling = "the patrol car is called", coming = "an officer is coming", cuffed = "in cuffs, the car is on its way", led = "you are led to the car", seated = "the officer gets in",
               riding = "on the way to the station", out = "you get out", dark = "on the way to the station", station = "at the station"}
  function F.text() return a and SAY[a.state] or last or "none" end
  -- everything back at once. A load brings you somewhere else: then your place is left alone
  function F.stop(why, load)                     -- where cuffs of ours are still on afterwards, loosen() looks after them
    if load then fine = nil else refund(vh.ticks(), true) end      -- a save has its own money
    if a then finish(load and "load" or "off", why, not load and a.state == "station" and a.place == "hall") end
  end
  return F
end
