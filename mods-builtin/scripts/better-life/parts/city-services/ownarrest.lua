-- City services, your own arrest: you gave yourself up, and the patrol car fetches YOU. The car and its people are those of crew.lua, the
-- cuffs and the way into the car those of patrol.lua, the drive that of the part Rides. Police Supremacy asks for it once you have
-- stood still; what comes at the station (the fine, a sentence) is its business and that of the part Prison.
--   calling   the car is being placed; nothing has happened to you yet, so a "no" up to here leaves the old way whole
--   coming    hands up. The officer who saw you walks over and cuffs you, else the one of the car does
--   cuffed    you wait for the car
--             With "kneel" in the event you go to your knees (kneel.lua, in testing), and get up for the cuffs once he is beside you
--             The officer who cuffed you stays beside you until the one of the car is there, and hands you over (asked for on 2026-12-29)
--   escort    at the station he opens your door, you get out and he walks you to the house; there the picture goes dark
--   station   you stand in its hall, still in cuffs, an officer beside you, until it is settled. A fine: the cuffs come off, and you are
--             let out. A sentence: he fetches you ("own_arrest_fetch" from Prison), and in the dark the cuffs come off (asked for on 2026-12-29)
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
  local GIVE = 2600                              -- the one who cuffed you hands you over
  local CUFF = 1800                              -- after the cuffs, as in patrol.lua
  local LOOK, TOGETHER = 1500, 0.26              -- ms until the hands must be there; metres from wrist to wrist
  local LH, RH, ZERO = vh.joaat("skel_l_hand"), vh.joaat("skel_r_hand"), {x = 0.0, y = 0.0, z = 0.0}
  local PART, RIDE_MOST = 40000, 900000          -- a short part of the ride; the longest one
  local OUT_MOST, WALK_MOST, NO_STEP, DOOR = 9000, 45000, 5000, 7      -- the escort: until you are out of the car; the way to the house; without a step nearer; metres from its hall
  local START_MOST, STAND_MOST, NO_NEARER = 45000, 90000, 240000       -- does not drive off; stands (a red light took over 30 s); comes no nearer
  local ANSWER_MOST = 75000                      -- the question at the station waits 45 s for you
  local WAITS, JUMPS = 15000, 4                  -- in a jam: ms until the ride goes on further along the road; how often
  local ROAD_NEAR, ROAM, RUN = 60, 10, 8         -- metres: the road from you; steps you may take; away from the car while you are led
  local TAB, ROWS = "Wanted", {"Never wanted", "Police ignore you"}     -- as in Prison: nobody shoots at somebody who is led away
  local UNARMED = {[0x5595784F] = true, [0xA2719263] = true}
  local TALK = {
    cuffs = "Hands behind your back. You are coming with us.",
    give = "All yours. No trouble so far.",
    take = "Thanks. I take it from here. Come with me, slowly.",
    come = "Come with me. Slowly.",
    car = "Get in. Mind your head.",
    there = "Here we are. Out you get.",
    free = "That is settled. Hold still, the cuffs come off. You are free to go.",
    fetch = "Come with me. Your cell is ready.",
    ride = {"Good thing you stopped. Most of them never do.", "Sit back. This will take a moment.", "Take a good look at the city.", "Quiet back there? Fine by me."},
  }
  local a                                        -- the arrest that runs, or nil
  local owed                                     -- somebody we cuffed: looked at until the game says that the cuffs are off
  local fine                                     -- the game's own arrest was called off: the money you had, until it is all there again
  local timer, last
  local tick
  local F = {}
  local knees = load(vh.read_file("kneel.lua"), "=kneel")()(vh, {n = n, alive = alive, log = function(t) H.log("own arrest: " .. t) end})

  local function clock() timer = timer or vh.every(250, tick) end
  local function me() return crews.me() end
  local function black() return n("CAM::IS_SCREEN_FADED_OUT") or n("CAM::IS_SCREEN_FADING_OUT") or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") end
  local function cuffsOn(p) return n("TASK::IS_PED_CUFFED", p) == true end
  local function apart(on) vh.emit("apart", {from = "city-services.arrest", on = on, why = "arrest"}) end      -- nobody can come along: your people wait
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
  local function rests(ped, on)                  -- may the game give this person a pose of rest: crossed arms and the like
    n("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", ped, on)
    n("PED::SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS", ped, on)
  end
  local function handsFree(ped)                  -- hands down, cuffs off
    knees.leave()                                -- the next line ends whatever you do
    n("TASK::CLEAR_PED_TASKS", ped, true, false)
    rests(ped, true)
    if owed and owed.tight then owed.tight = nil n("PED::SET_ENABLE_HANDCUFFS", ped, false, false) end
    if owed or cuffsOn(ped) then n("TASK::UNCUFF_PED", ped) end
  end
  -- Measured on 2026-12-25: on you CUFF_PED alone sets only the state. An idle pose (crossed arms) went on, the hands stayed in front, 20 cm apart.
  -- CLEAR_PED_TASKS did not end it (2026-12-26: 15 cm, in front, by both ways, in three pictures the same crossed arms): it is no task but the
  -- game's rest, so that is forbidden while you are bound, and what you do ends at once. If they are still in front after a moment, the game's other way is taken, which put them behind the back of a
  -- test figure. Neither has been seen on you yet: the log tells which one did it.
  local function hands(ped)                      -- metres from wrist to wrist, and are they in front; nil: not to be read
    local l, r, c, f = n("PED::GET_PED_BONE_COORDS", ped, LH, ZERO), n("PED::GET_PED_BONE_COORDS", ped, RH, ZERO), pos(ped), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
    if type(l) ~= "table" or type(r) ~= "table" or type(f) ~= "table" then return nil end
    local gap = math.sqrt((l.x - r.x) ^ 2 + (l.y - r.y) ^ 2 + (l.z - r.z) ^ 2)
    if gap < 0.02 or gap > 2 or flat(l, c) > 2 then return nil end
    return gap, (l.x + r.x - 2 * c.x) * f.x + (l.y + r.y - 2 * c.y) * f.y > 0
  end
  local function handsText(ped) local gap, front = hands(ped) return gap and string.format("%.0f cm apart, %s, cuffed %s", gap * 100, front and "in front" or "behind the back", tostring(cuffsOn(ped))) or "not to be read" end
  local function bind(ped)
    knees.leave()
    rests(ped, false)
    if carOf(ped) then n("TASK::CLEAR_PED_TASKS", ped, true, false)
    elseif n("PED::IS_PED_RAGDOLL", ped) ~= true then      -- brought down by an officer: the cuffs go on where you lie, and you get up in them
       n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, true, false)
    end
    if not cuffsOn(ped) then n("TASK::CUFF_PED", ped) end
    owed = {at = vh.ticks(), looks = 0, look = vh.ticks() + LOOK}
  end
  local function tighten(ped, now)               -- are the hands where they belong; looked at twice
    if not owed or not owed.look or now < owed.look or carOf(ped) then return end
    local gap, front = hands(ped)
    local good = gap == nil or gap <= TOGETHER and not front
    log("the hands: %s%s", handsText(ped), owed.tight and ", the second way" or "")
    owed.look = nil
    if good or owed.tight then return end
    owed.tight, owed.look = true, now + LOOK
    n("PED::SET_ENABLE_HANDCUFFS", ped, true, false)
  end
  -- After the end: are they really off? Where the game took over (wait), it takes them off itself after some eight seconds (measured in
  -- its own arrest); only what is left then is ours.
  local function loosen(now)
    local ped = me()
    if not owed or now - owed.at > 180000 then owed = nil
    elseif owed.wait and (now - owed.at < 12000 or now - owed.at < 40000 and n("PLAYER::IS_PLAYER_BEING_ARRESTED", ped, true) == true) then return
    elseif alive(ped) and not black() then
      if owed.tight then handsFree(ped) end      -- given back in any case, whatever the game says about the cuffs
      if not cuffsOn(ped) then
        log("cuffs off, seen %.1f s after the end", (now - owed.at) / 1000)
        rests(ped, true)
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
    if x.lent then return end                    -- Traffic stop has him back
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
    if u and x.jumping and there(u.car) then n("ENTITY::FREEZE_ENTITY_POSITION", u.car, false) end      -- switched off in the middle of the leap past a jam: it stood there for good
    if u then crews.over(u, why) end
  end
  -- how: "game": its own arrest goes on, hands off you; "load": you are somewhere else now; home: back to where you gave up
  local function giveBack(x, how, why, home)
    noPrompt(x)
    knees.leave()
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
    -- Prison goes on in the dark. But ours has to end as well: as long as one part keeps the picture dark, no other one can make it light, and
    -- on 2026-12-31 you did not see anything of the prison for 44 seconds.
    if x.dark and x.fetched and x.answer == "prison" then vh.after(1500, function() if not a then vh.dim(0, 500) end end)
    elseif x.dark then vh.dim(0, 500) end
    x.frozen, x.dark = false, false
    if x.guard then H.S.leave(x.guard, why, "now") x.guard = nil end
    dismiss(x)
    letCarGo(x, why)
    if x.apart then apart(false) end
  end
  -- Free again, and Hamlet is far from where they took you: a cab back, or the way on the map. After a sentence too, once Prison has let you out.
  local wish, back, backPanel, cellAt = nil, nil, nil, -99999      -- wish: the hospital knows a better place than where you were arrested (your car)
  vh.on("way_back", function(_, v)
    if type(v) == "table" and tonumber(v.x) and tonumber(v.y) and tonumber(v.z) then wish = {name = v.name, x = v.x, y = v.y, z = v.z, at = vh.ticks()} end
  end)
  vh.on("custody", function(_, v) if type(v) == "table" then cellAt = v.on == true and vh.ticks() or -99999 end end)
  local function offerBack(goal)
    if back ~= goal or backPanel then return end
    goal.tries = goal.tries + 1
    local p, now = me(), vh.ticks()
    local free = p and alive(p) and not a and not black() and vh.mission() == false and now - cellAt > 6000
    if goal.cell and now - goal.at < 5000 then free = false end      -- Prison begins in a moment
    if goal.tries > (goal.cell and 1800 or 40) or p and p ~= goal.ped then back = nil return end
    if free and flat(pos(p), goal) < 300 then back = nil return end      -- near enough, or you are back already
    if free and (carOf(p) or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0) then back = nil return end
    if not free or not H.S.free() then vh.after(2000, function() offerBack(goal) end) return end
    local far, options = H.distText(flat(pos(p), goal)), {}
    if H.runs("rides") then options[1] = {id = "cab", text = "A cab back", right = far} end
    if H.runs("map-markers") then options[#options + 1] = {id = "way", text = "Show me the way back", right = far} end
    if #options == 0 then back = nil return end
    backPanel = vh.decide{title = "Hamlet police station", text = "You are free to go. How do you get back?", note = goal.name, options = options, confirm = "Choose", cancel = "I walk on", seconds = 30, on_answer = function(id)
      backPanel = nil
      if back ~= goal then return end
      back = nil
      log("the way back: %s", tostring(id))
      if id == "cab" then vh.emit("ride_ask", {name = goal.name, x = goal.x, y = goal.y, z = goal.z})
      elseif id == "way" then vh.emit("guide_to", {name = goal.name, x = goal.x, y = goal.y, z = goal.z, from = "City services"}) end
    end}
    if not backPanel then vh.after(3000, function() offerBack(goal) end) end
  end
  local function noBack()
    back = nil
    if backPanel then vh.note_close(backPanel) backPanel = nil end
  end
  local function wayBack(x)
    noBack()
    local w = wish and vh.ticks() - wish.at < 1800000 and wish or nil
    wish = nil
    back = {name = w and w.name or "Where they arrested you", x = (w or x.home).x, y = (w or x.home).y, z = (w or x.home).z, at = vh.ticks(), tries = 0, ped = x.ped, cell = x.answer == "prison"}
    local goal = back
    vh.after(4000, function() offerBack(goal) end)
  end
  local function finish(how, why, home)
    local x = a
    if not x then return end
    a = nil
    last = why
    log("over in state %s: %s, %s; %.0f s, %.0f m driven", x.state, how, why, (vh.ticks() - x.start) / 1000, x.driven)
    giveBack(x, how, why, home)
    send("over", {how = how == "load" and "off" or how, text = why, down = how == "off" and why == "you are down" or nil})
    if how == "done" and x.answer and x.answer ~= "nothing" then wayBack(x) end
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
    bind(x.ped)
    x.cuffed, x.state = vh.ticks(), "cuffed"
    log("cuffed by %s after %.1f s", by, (x.cuffed - x.start) / 1000)
    report(x, "cuffed")
  end
  local function rises(x, now)                   -- from your knees first, then the cuffs: true while you are not up yet
    if knees.on() then
      local down = knees.down()
      x.kneltBy = x.kneltBy or now + 6500         -- going down takes the figure about four seconds: he waits for it, but not for ever
      if not down and knees.way() == "kneel" and now < x.kneltBy then return true end
      knees.over("for the cuffs")
      x.upAt = down and now or nil
    end
    if not x.upAt then return false end
    local up = knees.height(x.ped)
    return now - x.upAt < 700 or (up or 9) < 1.4 and now - x.upAt < 2500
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
        if rises(x, now) then return end
        crews.face(u, 1, p)
        speak(x, cop, TALK.cuffs)
        return cuff(x, "the officer of the car")
      end
      if now - x.cuffed < CUFF then return end
      local first = x.cop
      if not x.entering and not x.gaveAt and alive(first) and flat(pos(first), pos(p)) < 6 then
        x.gaveAt = now
        crews.face(u, 1, first)
        n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", first, cop, 2500, 0.0, 0.0, 0.0)
        speak(x, first, TALK.give)
        log("handed over by the officer who cuffed you, %.1f m from you", flat(pos(first), pos(p)))
        return
      end
      if x.gaveAt and now - x.gaveAt < GIVE then return end
      if not x.entering then
        x.entering, x.far, x.state, x.way = now, flat(pos(p), pos(u.car)), "led", {}
        log("you are led to the car, %.0f m, hands %s", x.far, handsText(p))
        speak(x, cop, x.gaveAt and TALK.take or TALK.come)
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
    if place == "hall" then                      -- in cuffs until it is settled
      x.kept = true
      if not cuffsOn(x.ped) then bind(x.ped) end
    else handsFree(x.ped) end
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
      if place == "hall" and not x.leaving and not x.guard and H.S.person then
        local h = n("ENTITY::GET_ENTITY_HEADING", ped) or 0
        x.guard = H.S.person{model = H.patrol.COP, at = {x = to.x + math.cos(h) * 1.3, y = to.y + math.sin(h) * 1.3, z = to.z - 1.0}, heading = h + math.pi / 2, guest = true, stay = 240000, name = "Officer"}
        if a ~= x then H.S.leave(x.guard, "over", "now") return end
      end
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
    if how == "there" and prison and x.unit and alive(x.unit.crew[1]) then
      x.state, x.since, x.go = "escort", vh.ticks(), {step = "out", at = vh.ticks()}
      report(x, "escort")
      return
    end
    if how == "there" and not prison then
      x.state, x.since, x.leaves = "out", vh.ticks(), nil
      report(x, "arrived")
      return
    end
    carry(x, prison and "hall" or "street")
  end

  -- Something stands in the way: on 2026-12-31 the car stood between a van and a bus after 14 m. A dark moment, and it goes on further along the road.
  -- The player saw it on 2026-12-31: the car hung in the air for a moment and then had to turn round. So it is put into a lane that leads where we
  -- want to go, and the light comes back only when it stands on the road, has turned as its way wants it and rolls straight on.
  local function lane(p, goal)                   -- a road runs both ways: the lane there that leads to the goal best. Its place, its heading, how well it leads
    local best, way, leads
    for _, o in ipairs({{0, 0}, {7, 0}, {-7, 0}, {0, 7}, {0, -7}, {14, 0}, {-14, 0}, {0, 14}, {0, -14}}) do
      local r, h = road({x = p.x + o[1], y = p.y + o[2], z = p.z}, 60)
      if r then
        local good = (-math.sin(h) * (goal.x - r.x) + math.cos(h) * (goal.y - r.y)) / math.max(1, flat(r, goal))
        if not best or good > leads + 0.1 then best, way, leads = r, h, good end
      end
    end
    return best, way, leads
  end
  local function rolling(u, from, ms)            -- until it drives on without turning; false: not within that time
    local till, straight, last = vh.ticks() + ms, nil, nil
    return function()
      local h = n("ENTITY::GET_ENTITY_HEADING", u.car) or 0
      local turned = last == nil or math.cos(h - last) < 0.998      -- more than 3.6 degrees since the last look
      last = h
      if turned or (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) < 4 or flat(pos(u.car), from) < 12 then straight = nil else straight = straight or vh.ticks() end
      return straight ~= nil and vh.ticks() - straight > 900 or vh.ticks() > till
    end
  end
  local function onward(x, u)
    x.jumps, x.jumping = (x.jumps or 0) + 1, true
    vh.after(0, function()
      local function on(ms) vh.wait(ms) return a == x and x.state == "riding" and me() == x.ped and alive(x.ped) and there(u.car) end
      local here, to, way, leads = pos(u.car), nil, nil, nil
      local d = math.max(1, flat(here, x.to))
      for _, far in ipairs({120, 170, 80, 230}) do
        if far < d - 30 then
          local p, h, good = lane({x = here.x + (x.to.x - here.x) / d * far, y = here.y + (x.to.y - here.y) / d * far, z = here.z}, x.to)
          local free = p ~= nil and flat(p, here) > 40
          for _, o in ipairs(free and vh.nearby_vehicles(120, 32) or {}) do if o ~= u.car and flat(pos(o), p) < 7 then free = false end end
          if free and (not to or good > leads) then to, way, leads = p, h, good end
          if to and leads > 0.3 then break end      -- else the next distance: perhaps a lane there leads better
        end
      end
      if not to then x.jumping = nil return log("in a jam, and no free road further on") end
      x.dark = true
      vh.dim(1, 400, "A little later")
      if not on(700) then return end
      n("ENTITY::SET_ENTITY_COORDS", u.car, {x = to.x, y = to.y, z = to.z + 0.5}, false, false, false, false, -1.0)
      n("ENTITY::SET_ENTITY_HEADING", u.car, way)
      n("ENTITY::FREEZE_ENTITY_POSITION", u.car, true)      -- until the ground is there, else it falls through
      crews.wheels.await(to, 5000, function() return a ~= x or not there(u.car) end)
      n("ENTITY::FREEZE_ENTITY_POSITION", u.car, false)
      if not on(50) then return end
      crews.wheels.down(u.car, to, way)
      crews.go(u, x.to)
      local since, done = vh.ticks(), rolling(u, to, 9000)
      while not done() do if not on(150) then return end end
      if not on(300) then return end
      log("in a jam: on again %.0f m further (%d), its lane leads there %.2f, %.1f s until it rolled straight on, turned by %.0f degrees", flat(here, to), x.jumps, leads, (vh.ticks() - since) / 1000,
        math.deg(math.acos(math.max(-1, math.min(1, math.cos((n("ENTITY::GET_ENTITY_HEADING", u.car) or way) - way))))))
      x.at, x.stood, x.again, x.jumping, x.dark = pos(u.car), nil, nil, nil, false
      -- The time in the jam counted as the short part: it was light for a moment and dark again at once (seen in the game on 2026-12-31).
      if x.moved then x.moved = math.max(x.moved, vh.ticks() - PART + 15000) end
      vh.dim(0, 900)
    end)
  end

  -- ---------------------------------------------------------------- the ride (crew.lua calls it four times a second)
  local function aboard(x)
    return function(u, now)
      if a ~= x then return end
      if x.state == "out" or x.state == "dark" or x.state == "escort" or x.state == "station" then return crews.halt(u) end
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
      if x.jumping then return end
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
      if now - (x.saidRide or 0) > 5000 then      -- for the log: how he drives
        x.saidRide = now
        log("the ride: %.0f m to go, %.1f m/s, %.0f m driven, at %.0f %.0f", left, n("ENTITY::GET_ENTITY_SPEED", u.car) or 0, x.driven, here.x, here.y)
      end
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
      if x.moved and x.stood and now - x.stood > WAITS and (x.jumps or 0) < JUMPS and now - (x.jumpAt or -99999) > WAITS then x.jumpAt = now return onward(x, u) end
      if x.stood and now - x.stood > 8000 and now - (x.again or 0) > 12000 then      -- the same order alone did not help an ambulance either
        x.again = now
        crews.go(u, x.to)
        n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", u.car, 4.0, false)
      end
      if x.moved and x.lines < #TALK.ride and now - x.moved > 8000 + x.lines * 30000 then
        x.lines = x.lines + 1
        speak(x, u.crew[1], TALK.ride[x.lines])
      end
    end
  end

  -- ---------------------------------------------------------------- the clock
  -- At the station: he gets out, opens your door, you get out, and he walks you to the house as far as it goes. Then dark, and you are in its hall.
  local function escort(x, now)
    local u, s, ped = x.unit, x.go, x.ped
    local cop = u and u.crew[1]
    if not alive(cop) then return carry(x, "hall") end
    local spent = now - s.at
    if s.step == "out" then
      if not s.told then s.told = true n("TASK::TASK_LEAVE_ANY_VEHICLE", cop, 0, 0) end
      if carOf(cop) and spent < 4500 then return end
      s.step, s.at = "door", now
      for seat = 1, 2 do if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", u.car, seat) == ped then s.seat = seat end end
      if not s.seat or carOf(cop) then return end
      n("TASK::TASK_OPEN_VEHICLE_DOOR", cop, u.car, 5000, s.seat, 1.4)
    elseif s.step == "door" then
      if s.seat and not n("VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", u.car, s.seat + 1) and spent < 6000 then return end
      if s.seat then n("VEHICLE::SET_VEHICLE_DOOR_OPEN", u.car, s.seat + 1, false, false) end
      s.step, s.at = "you", now
      n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0)
    elseif s.step == "you" then
      if carOf(ped) then
        if spent > OUT_MOST and not s.pulled then s.pulled = true n("PED::_WARP_PED_OUT_OF_VEHICLE", ped) end
        if spent < OUT_MOST + 2000 then return end
        return carry(x, "hall")
      end
      if spent < 1200 then return end
      if s.seat then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", u.car, s.seat + 1, false) end
      if not cuffsOn(ped) then bind(ped) end
      speak(x, cop, TALK.come)
      s.step, s.at, s.best, s.bestAt, s.from = "walk", now, flat(pos(ped), x.station), now, flat(pos(ped), x.station)
      crews.walk(u, 1, ped, x.station, now)
    else
      local left = flat(pos(ped), x.station)
      if left < s.best - 0.5 then s.best, s.bestAt = left, now end
      if left > DOOR and spent < WALK_MOST and now - s.bestAt < NO_STEP then return crews.walk(u, 1, ped, x.station, now) end
      log("he brought you to the house: %.0f m on foot in %.0f s, %.0f m from its hall", s.from - left, spent / 1000, left)
      crews.walked()
      carry(x, "hall")
    end
  end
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
    if x.state == "escort" then
      local cop = x.unit and x.unit.crew[1]
      return x.go.step == "walk" and alive(cop) and flat(pos(ped), pos(cop)) > RUN * 1.5 and (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 2.5 and "you ran" or nil      -- you, not he
    end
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
      -- The way round a wall leads away from the car at first, and the officer walks it with you: until 2026-12-31 that was "you ran", hands in cuffs
      local cop = x.unit.crew[1]
      if flat(pos(ped), pos(x.unit.car)) > x.far + RUN and not (alive(cop) and flat(pos(ped), pos(cop)) < RUN) then return "you ran" end
    elseif flat(pos(ped), x.home) > ROAM then return "you ran" end
  end
  local LINE = {coming = "Hands up, keep still", cuffed = "The patrol car is on its way", led = "The officer walks you to the car", seated = "The officer gets in", escort = "The officer walks you to the station"}
  local function line(x)
    local u, mid, far = x.unit, LINE[x.state], nil
    if x.state == "riding" then
      mid = "To the " .. x.station.name
      far = flat(pos(x.ped), x.station)
    elseif mid and u and u.state == "driving" then far = u.far end
    if mid then vh.task_line("own_arrest", {left = "Under arrest", mid = mid, right = far and H.distText(far) or nil}) end
  end
  local function coming(x, now)                  -- the officer who saw you comes over, while the car is on its way
    if not x.cuffed and not x.upAt and x.kneel then
      knees.begin(x.ped, x.cop)
      knees.tick(now)
    elseif not x.cuffed and not x.upAt and now - (x.handsAt or -99999) > 25000 then
      x.handsAt = now
      n("TASK::TASK_HANDS_UP", x.ped, 30000, x.cop, -1, 0)
    end
    local c = x.cop
    if not x.cuffed and x.taken and cuffsOn(x.ped) then return cuff(x, x.brought and "the officers in the hospital" or "the game's own arrest") end      -- theirs are on already: hands up on top of it made them jump (2026-12-29)
    if not c then return end
    if not alive(c) or carOf(c) then x.cop = nil return end
    if x.cuffed then                             -- he has hold of you until the car's officer is here; he strolled off (2026-12-29)
      if now - (x.guardAt or -99999) > 2500 then
        x.guardAt = now
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, true)
        if flat(pos(c), pos(x.ped)) > 2.0 then n("TASK::TASK_GO_TO_ENTITY", c, x.ped, -1, 1.2, 1.4) else n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c, x.ped, 3000, 0.0, 0.0, 0.0) end
      end
      return
    end
    if not x.held then                           -- his own arrest of you ends here: beside you already, he went on with it and the game took you
      x.held = true
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c, true)
      n("TASK::CLEAR_PED_TASKS", c, false, false)
    end
    if flat(pos(c), pos(x.ped)) <= 2.2 then
      if rises(x, now) then return end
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
  -- Under arrest you stand still: you could walk about freely, and ten metres later it said "you ran" (2026-12-29). Who really wants to run holds Shift.
  local STILL = {}
  for _, name in ipairs({"INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_SPRINT", "INPUT_JUMP", "INPUT_ENTER", "INPUT_ATTACK", "INPUT_AIM"}) do STILL[#STILL + 1] = vh.joaat(name) end
  STILL.enter = vh.joaat("INPUT_ENTER")
  local HELD, SHIFT, pressed, pictureAt = 1200, 0x10, 0, 0
  vh.on_frame(function()
    local now, x = vh.ticks(), a
    local dt = math.min(200, now - pictureAt)
    pictureAt = now
    if not x or vh.has("paused") and vh.paused() then pressed = 0 return end
    -- In cuffs you open no door and do not get out by yourself: the cuffs were gone then (2026-12-29)
    if x.state == "station" and x.kept then      -- in cuffs you stand there until it is settled
      for _, c in ipairs(STILL) do n("PAD::DISABLE_CONTROL_ACTION", 0, c, true) end
      pressed = 0
      return
    end
    if x.state == "seated" or x.state == "riding" then n("PAD::DISABLE_CONTROL_ACTION", 0, STILL.enter, true) end
    if x.state ~= "coming" and x.state ~= "cuffed" and x.state ~= "led" and x.state ~= "escort" and not (x.state == "calling" and x.cuffed) then pressed = 0 return end
    if carOf(x.ped) then n("PAD::DISABLE_CONTROL_ACTION", 0, STILL.enter, true) pressed = 0 return end
    for _, c in ipairs(STILL) do n("PAD::DISABLE_CONTROL_ACTION", 0, c, true) end
    pressed = vh.key_down(SHIFT) == true and pressed + dt or 0
    if pressed >= HELD then pressed = 0 finish("ran", "you ran") end
  end)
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
      if x.state ~= "calling" then x.apart = true apart(true) end
      if x.said and now - x.saidAt > 2500 then vh.emit("own_arrest_state", x.said); x.saidAt = now end      -- still at it
    end
    if x.state == "calling" then
      if x.cuffed then coming(x, now) end        -- whoever brought you down stays with you, car or no car yet
      if x.unit.state == "making" then
        if now - x.start > ASK_MOST then refuse("no car could be placed") end
        return
      end
      if x.unit.state == "gone" then return end      -- ended() has said it
      if not rowsOn(x) then return refuse("the menu's rows " .. table.concat(ROWS, " and ") .. " cannot be used") end
      x.state = x.cuffed and "cuffed" or "coming"
      log("%s at %.1f, %.1f, %.1f; an officer beside you: %s", x.cuffed and "in cuffs" or "hands up", x.home.x, x.home.y, x.home.z, x.cop and string.format("%.0f m", flat(pos(x.cop), x.home)) or "none")
      report(x, x.state)
      if not x.taken or not cuffsOn(ped) then vh.notify("Police: keep still. Hold Shift to run") end
    end
    if x.state == "station" then
      if owed and not x.kept then loosen(now) end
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
    if x.cuffed then tighten(ped, now) end
    -- Badly hurt: the officer looks after you first. On 2026-12-30 you bled to death in the cuffs before the car was there.
    if x.cuffed and now - x.cuffed > 2500 and now >= (x.aidAt or 0) and x.state ~= "station" and x.state ~= "dark" then
      x.aidAt = now + 5000
      local h, most = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) or 200)
      if h > 0 and h < most * 0.4 and (x.aids or 0) < 4 then
        x.aids = (x.aids or 0) + 1
        log("hurt in the cuffs, %d of %d: the officer stops the bleeding (%d)", h, most, x.aids)
        vh.emit("officer_aid", {from = "city-services"})
        if x.aids == 1 then vh.notify("Police: the officer stops the bleeding. You will make it to the station") end
      end
    end
    -- Begun by an officer in the same moment as ours: called off as long as the screen is not dark. The log says whether that works.
    if own and (x.cuffed or x.taken) and not black() and (x.resets or 0) < 6 and now - (x.resetAt or -99999) > 700 then
      x.resets, x.resetAt = (x.resets or 0) + 1, now
      log("the game arrests you as well, called off (%d)", x.resets)
      n("PLAYER::RESET_PLAYER_ARREST_STATE", ped)
      if not fine and x.money then fine = {ped = ped, money = x.money} end
      if fine then fine.last, fine.till = now, now + 15000 end
    elseif not own and x.resetAt then log("the game's own arrest is gone, %.1f s after it was called off", (now - x.resetAt) / 1000) x.resetAt, x.handsAt = nil, nil end
    -- its arrest puts you somewhere else, up to 15 m away: that is no running
    if x.taken and not x.entering then
      if own then x.ownAt = now end
      if now - (x.ownAt or x.start) < 3000 then local at = pos(ped) x.home.x, x.home.y, x.home.z = at.x, at.y, at.z end
    end
    if own and not (x.cuffed or x.taken) or black() then return finish("game", own and not x.cuffed and "the game arrests you itself" or "the game went dark") end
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
    if x.state == "escort" then return escort(x, now) end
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
      if x.state == "escort" then x.unit = nil return carry(x, "hall") end
      if x.state == "dark" then x.unit = nil return end      -- you are taken there without it already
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
    if no then
      if v.taken == true and ped and cuffsOn(ped) then owed = {at = vh.ticks(), looks = 0} handsFree(ped) clock() end      -- put on by Police Supremacy a moment ago
      return refuse(no)
    end
    if H.wounded and not H.wounded.whyNot(ped, v) then      -- hurt: wounded.lua, and the arrest comes after the hospital
      if v.taken == true and cuffsOn(ped) then owed = {at = vh.ticks(), looks = 0} handsFree(ped) clock() end
      if H.wounded.begin(ped, v, type(v.officer) == "string" and find(v.officer) or nil) then return send("over", {how = "off", hurt = true, text = "you are hurt, first aid comes first"}) end
    end
    local at = pos(ped)
    local x = {ped = ped, state = "calling", start = vh.ticks(), home = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)}, ride = v.ride, talk = v.talk ~= false,
               driven = 0, lines = 0, before = {}, money = purse(), taken = v.taken == true or v.cuffed == true, brought = v.cuffed == true, kneel = v.kneel == true}      -- taken: the game had begun, it was called off
    for _, s in ipairs(STATIONS) do if not x.station or flat(at, s) < flat(at, x.station) then x.station = s end end
    local c = type(v.officer) == "string" and find(v.officer) or nil
    if alive(c) and not carOf(c) and (v.lent == true or not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", c)) then
      x.cop, x.lent = c, v.lent == true
      x.before[tostring(c)] = n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", c, ped, true, true) or nil
    end
    a = x
    -- An officer had hold of you: the cuffs go on in this moment. Until 2026-12-29 the game's arrest was called off, you were free, and another one cuffed you seconds later.
    if v.taken == true and not x.brought then
      bind(ped)
      x.cuffed = vh.ticks()
      log("cuffed at once by the officer who had hold of you%s", x.cop and string.format(", %.1f m from you", flat(pos(x.cop), at)) or ": none is known by now")
      speak(x, x.cop, TALK.cuffs)
    end
    report(x, "calling")
    -- 60 to 130 m: from 169 m away you stood in cuffs for 21 to 28 s and nothing seemed to happen (2026-12-22, 23:26)
    local waits, r, way = nil, nil, nil          -- waiting: it stands in front of the house already (the hospital), nine metres on along the lane
    if v.waiting == true then r, way = vh.road_near(at, ROAD_NEAR) end
    if r then local k = math.rad(way or 0) waits = {x = r.x - math.sin(k) * 9, y = r.y + math.cos(k) * 9, z = r.z, h = way or 0} end
    x.unit = crews.send{name = "Patrol car", parked = waits, cars = H.patrol.CARS, people = {H.patrol.COP}, count = 1, near = 60, away = 130, park = 13, reach = 2.2, speed = 18.0, colour = "light_blue",
      siren = "quiet", goal = function() return x.home end, place = function() return pos(x.ped), x.ped end, work = work(x), aboard = aboard(x), ended = ended(x)}
    clock()
  end
  function F.answer(v)                           -- what became of it at the station: a sentence (Prison has you now), or you are free
    local x = a
    if not x or x.state ~= "station" or x.answer then return end
    x.answer = type(v) == "table" and tostring(v.how) or "nothing"
    log("the station: %s", x.answer)
    if x.answer == "prison" or x.place == "street" then return finish("done", x.answer == "prison" and "Prison has you" or "you are free to go") end
    if x.dark and not x.fetched then return end      -- carry() goes on by itself
    if flat(pos(x.ped), x.station) > 25 then return finish("done", "you are free to go") end      -- walked out already
    x.leaving = true
    if not x.kept then return carry(x, "street") end
    vh.after(0, function()                       -- the cuffs come off before your eyes, then you are let out
      local g = x.guard and x.guard.ped
      if alive(g) then n("TASK::TASK_GO_TO_ENTITY", g, x.ped, 4000, 0.9, 1.0) end
      speak(x, g, TALK.free)
      vh.wait(2600)
      if a ~= x then return end
      x.kept = nil
      handsFree(x.ped)
      vh.wait(1400)
      if a == x then carry(x, "street") end
    end)
  end
  -- Prison: you chose the sentence. He comes for you, and the picture goes dark; only there the cuffs come off, and Prison goes on.
  function F.fetch()
    local x = a
    if not x or x.state ~= "station" or x.answer or x.fetched then return end
    x.fetched, x.since = true, vh.ticks()
    vh.after(0, function()
      local function on(ms) vh.wait(ms) return a == x and me() == x.ped and alive(x.ped) end
      local g = x.guard and x.guard.ped
      if alive(g) then
        n("TASK::TASK_GO_TO_ENTITY", g, x.ped, 4000, 0.9, 1.0)
        speak(x, g, TALK.fetch)
        if not on(3000) then return end
      end
      x.dark = true
      vh.dim(1, 700, "Prison")
      if not on(900) then return end
      x.kept = nil
      handsFree(x.ped)
      log("fetched from the hall, the cuffs come off in the dark")
      report(x, "fetched")
    end)
  end
  vh.on("own_arrest_fetch", function() F.fetch() end)
  vh.on("own_arrest", function(_, v) F.ask(v) end)
  vh.on("own_arrest_end", function(_, v) F.answer(v) end)
  vh.on("custody", function(_, v)                -- Prison has you already, and whoever asked for the arrest did not say so
    if type(v) == "table" and v.on == true and a and a.fetched and a.state == "station" and not a.answer then F.answer({how = "prison"}) end
  end)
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
    noBack()
    if H.wounded then H.wounded.stop(why, load) end
    if load then fine = nil else refund(vh.ticks(), true) end      -- a save has its own money
    if a then finish(load and "load" or "off", why, not load and a.state == "station" and a.place == "hall")
    elseif owed and not owed.wait and alive(me()) then handsFree(me()) end      -- nobody looks after them once the mod is off
  end
  return F
end
