-- Police duty, somebody in cuffs whom you take to the station yourself, in your own car.
--   offered     while they wait in their cuffs (arrest.lua) and your car stands within 40 m of them: a key beside them. The patrol car is on its
--               way all the same, and is called off when you press it. Is its officer with them already, it is too late
--   boarding    onto the back seat; after 14 s they are put there, for a cuffed one the game may not find the way in. With their hands on their
--               back they do not open or shut a door: it is opened for them once they are near, and shut when they sit (in testing)
--   riding      to the nearest station, with the way on the map. Now and then somebody offers you money to let them out
--   at the door within 45 m of the station, standing still: a key hands them over. An officer of ours comes and walks off with them
--   what it brings   a sum by the distance, standing, and a mark in the shift
-- Every way out goes through B.over(why, how):
--   "patrol"  the patrol car is asked again (given back on the page, no way onto the seat, a quarter of an hour)
--   "free"    they walk off (you let them go)       "ran"  they run (you left them)       "cut"  let go at once: a load, a cell, a stop
-- In testing: how somebody in cuffs gets into an ordinary car has not been seen in the game.
return function(vh, H, S, arrest)                  -- H: n, cfg, log, say, station(p), release(ped), judged(good, sum, text), standing(by), away(text), distance(m)
  local n, cfg, log, say = H.n, H.cfg, H.log, H.say
  local B = {}
  local CAR, BESIDE, DOOR = 40, 3, 45              -- metres: your car to them; the key; the station's point on the map is a little off
  local HELP, MOST, LEFT = 14000, 900000, 90      -- ms until they are put onto the seat; ms for all of it; metres from you to them
  local OFFICERS = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local DOOR_OF, OPEN_AT, SHUT_AFTER = {[0] = 1, [1] = 2, [2] = 3}, 4.5, 700      -- the seat's door; metres to the car; ms they sit before it is shut
  local KEEP_OPEN = 546                            -- the mark of a person who shuts no vehicle door behind them
  local wait, run, timer                           -- wait: {who, prompt}; run: {who, car, seat, to, state, since, start, from, mark, prompt, panel}
  local tick

  local function clock() if not timer then timer = vh.every(500, function() tick(vh.ticks()) end) end end
  local function rest() if timer and not wait and not run then vh.cancel(timer) timer = nil end end
  local function hide(x) for _, k in ipairs({"prompt", "panel"}) do if x[k] then vh.note_close(x[k]) x[k] = nil end end end
  local function noOffer() if wait then hide(wait) wait = nil end rest() end
  function B.busy() return run ~= nil end
  function B.word()                                -- for the page
    if not run then return end
    return run.state == "boarding" and "A prisoner gets into your car" or run.state == "door" and "An officer takes the prisoner" or "A prisoner for " .. run.to.name
  end
  local function mark(x) if x.mark then vh.marker_remove(x.mark) x.mark = nil end end

  local function open(x)                           -- the door of their seat, from outside. Without one, or broken off: they get in the way the game does it
    local d = DOOR_OF[x.seat]
    if x.door or not d or not S.there(x.car) then return end
    if n("VEHICLE::_IS_VEHICLE_DOOR_BROKEN", x.car, d) == true then return end
    x.door = d
    if not x.marked then x.marked = true n("PED::SET_PED_CONFIG_FLAG", x.who, KEEP_OPEN, true) end
    n("VEHICLE::SET_VEHICLE_DOOR_OPEN", x.car, d, false, false)
  end
  local function shut(x)
    if x.door and S.there(x.car) then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", x.car, x.door, false) end
    x.door, x.shutAt = nil, nil
  end
  local function unmark(x) if x.marked and S.there(x.who) then n("PED::SET_PED_CONFIG_FLAG", x.who, KEEP_OPEN, false) end x.marked = nil end

  function B.over(why, how)
    local x = run
    noOffer()
    if not x then return end
    run = nil
    hide(x)
    mark(x)
    shut(x)
    unmark(x)
    vh.task_line("prisoner")
    vh.emit("guide_off", {from = "police-duty"})
    rest()
    log("prisoner in your car: over in state %s, %s, %.0f s", x.state, why, (vh.ticks() - x.start) / 1000)
    if x.q then S.leave(x.q, why, how == "cut" and "now" or "walk") x.q = nil end
    if not S.there(x.who) then return end
    if how == "patrol" and S.alive(x.who) and arrest.take(x.who, {mine = true}) then return end
    if how == "ran" and S.alive(x.who) then
      if S.car(x.who) then n("TASK::TASK_LEAVE_ANY_VEHICLE", x.who, 0, 0) end
      if S.me() then n("TASK::TASK_FLEE_PED", x.who, S.me(), 0, 0) end
      return vh.release(x.who)
    end
    if how == "in" then return vh.release(x.who) end      -- handed over: the officer has them
    if S.alive(x.who) then
      if n("TASK::IS_PED_CUFFED", x.who) then n("TASK::UNCUFF_PED", x.who) end
      if arrest.cuffs then arrest.cuffs.off(x.who) end
      if how == "free" and S.car(x.who) then n("TASK::TASK_LEAVE_ANY_VEHICLE", x.who, 0, 0) return vh.release(x.who) end
    end
    H.release(x.who)
  end

  -- ---------------------------------------------------------------- your car, and the key beside them
  local function seatOf(car)                       -- the back seats first; a car with two seats takes them beside you
    local most = tonumber((n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car))) or 0
    for _, s in ipairs(most >= 3 and {2, 1, 0} or most >= 1 and {0} or {}) do
      if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) == true then return s end
    end
  end
  local function yours(who)
    local e = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    if not e or e == 0 or not S.there(e) or n("ENTITY::IS_ENTITY_DEAD", e) then return end
    if S.far(S.pos(e), S.pos(who)) > CAR or (n("ENTITY::GET_ENTITY_SPEED", e) or 0) > 1 or n("PED::IS_PED_ON_ANY_BIKE", S.me()) == true then return end
    local seat = seatOf(e)
    if seat then return e, seat end
  end
  local OPEN = {asked = true, waiting = true, coming = true, near = true, again = true}
  local function begin(who)
    noOffer()
    if run or not arrest.has(who) or arrest.state(who) == "here" then return end
    local car, seat = yours(who)
    local at = S.pos(who)
    local to = H.station(at)
    if not car or not to then return say("your car is not here any more") end
    for _, o in ipairs(arrest.give(who) or {}) do H.release(o) end
    run = {who = who, car = car, seat = seat, to = to, state = "boarding", start = vh.ticks(), since = vh.ticks(), from = S.far(at, to), helped = 0}
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true)
    n("TASK::CLEAR_PED_TASKS", who, false, false)
    n("TASK::TASK_ENTER_VEHICLE", who, car, HELP, seat, 1.0, 1)
    run.mark = vh.marker_add({x = to.x, y = to.y, z = to.z}, "objective")
    if run.mark then vh.marker_colour(run.mark, "light_blue") end
    vh.emit("guide_to", {name = to.name, x = to.x, y = to.y, z = to.z, from = "police-duty"})
    say("they get into your car. Take them to " .. to.name)
    log("prisoner in your car: seat %d, to %s, %.0f m", seat, to.name, run.from)
    clock()
  end
  function B.can(who) return cfg.bring and not run and arrest.state(who) ~= "here" and yours(who) ~= nil end      -- asks.lua: the same as a line in its window
  function B.take(who) begin(who) end
  function B.offer(who)                            -- they wait in their cuffs, and the patrol car is asked
    noOffer()
    if run or not cfg.bring then return end
    wait = {who = who}
    clock()
  end
  local function offering()
    local w, me = wait, S.me()
    local state = arrest.state(w.who)
    if not state or state == "here" or not cfg.bring or not S.alive(w.who) then return noOffer() end
    local car = OPEN[state] and me and not S.car(me) and yours(w.who)
    if car and not w.prompt then
      w.prompt = vh.prompt{text = "Take them in yourself", entity = w.who, radius = BESIDE, on_use = function() if wait == w then begin(w.who) end end}
    elseif not car and w.prompt then vh.note_close(w.prompt) w.prompt = nil end
  end

  -- ---------------------------------------------------------------- on the way
  local function bribe(x)                          -- one of four has something to offer, before you drive off
    x.asked = true
    if math.random(4) ~= 1 then return end
    local sum = math.random(3, 10) * 50
    x.panel = vh.talk{ped = x.who, name = "Your prisoner", text = string.format("Listen. I have $%d on me. You stop somewhere quiet, and nobody ever saw me.", sum), seconds = 20,
      options = {{id = "no", text = "Save it for the judge"}, {id = "take", text = "Take it and let them go", right = "$" .. sum, danger = true}},
      on_answer = function(id)
        x.panel = nil
        if run ~= x or id ~= "take" then return end
        local ok, why = vh.cash_add(sum)
        if not ok then return say("the money does not fit into your wallet: " .. tostring(why)) end
        vh.emit("income", {from = "police-duty", what = "looked away", sum = sum, kind = "dirty", t = S.minute()})
        local seen = math.random(3) == 1
        H.standing(seen and -25 or -10)
        say(seen and "somebody saw them walk off. Your standing drops by 25" or "they are gone, and the report has a hole. Your standing drops by 10")
        H.letGo(x.who)
        B.over("let go for money", "free")
      end}
  end
  local function deliver(x)                        -- an officer comes to the car and walks off with them
    hide(x)
    x.state, x.since = "door", vh.ticks()
    n("VEHICLE::BRING_VEHICLE_TO_HALT", x.car, 3.0, 2, false, false)
    vh.after(0, function()
      local c = S.pos(x.car)
      local d = math.max(1, S.far(c, x.to))
      local step = math.min(6, math.max(3, d))      -- from the side of the station
      local at = {x = c.x + (x.to.x - c.x) / d * step, y = c.y + (x.to.y - c.y) / d * step, z = c.z}
      local q, why = S.person{model = OFFICERS, at = at, heading = math.atan(at.x - c.x, c.y - at.y), name = "Officer", guest = true, stay = 60000}
      if run ~= x then S.leave(q, "nobody waits any more", "now") return end
      if not q then log("no officer at the station: %s", tostring(why)) end
      x.q = q
      open(x)
      n("TASK::TASK_LEAVE_ANY_VEHICLE", x.who, 0, 0)
    end)
  end
  local function handed(x)
    local q, who = x.q, x.who
    x.q = nil
    local sum = math.min(400, 100 + math.floor(x.from / 1000 * 60))
    if q then
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", q.ped, {x = x.to.x, y = x.to.y, z = x.to.z}, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
      n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", who, q.ped, {x = 0.7, y = 0.4, z = 0.0}, 1.2, -1, 1.0, true, false, false, false, false)
      n("PED::SET_PED_KEEP_TASK", who, true)
      vh.after(25000, function() S.leave(q, "inside", "stay") end)
    else n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", who, {x = x.to.x, y = x.to.y, z = x.to.z}, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
    B.over("handed over", "in")
    H.judged(true, sum, "the prisoner is in the station", who)
  end

  local STEP = {}
  function STEP.boarding(x, now)
    if S.car(x.who) == x.car then
      x.state, x.since, x.shutAt = "riding", now, now + SHUT_AFTER
      if x.door then log("prisoner in your car: door %d was opened for them, %s", x.door, n("VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", x.car, x.door) == true and "still open as they sit: we shut it" or "no longer open as they sit: they pulled it shut themselves") end
      log("prisoner in your car: seated after %.1f s%s", (now - x.start) / 1000, x.helped > 0 and ", put there" or "")
      return
    end
    vh.task_line("prisoner", {left = "Prisoner", mid = "They get into your car"})
    if S.far(S.pos(x.who), S.pos(x.car)) < OPEN_AT then open(x) end
    if now - x.since < HELP then return end
    x.helped, x.since = x.helped + 1, now
    if x.helped > 2 then
      say("they do not get into your car. A patrol car fetches them")
      return B.over("no way onto the seat", "patrol")
    end
    if S.far(S.pos(x.who), S.pos(x.car)) < 20 then
      local seat = seatOf(x.car) or x.seat
      if seat ~= x.seat then shut(x) end           -- another seat has another door
      x.seat = seat
      n("PED::SET_PED_INTO_VEHICLE", x.who, x.car, x.seat)
    end
    x.since = now - HELP + 2000                    -- is it so in two seconds?
  end
  function STEP.riding(x, now, me)
    if x.shutAt and now >= x.shutAt then shut(x) end
    if S.car(x.who) ~= x.car then
      shut(x)
      if S.far(S.pos(me), S.pos(x.who)) > 25 then return H.away("your prisoner got out and ran"), B.over("they got out", "ran") end
      x.state, x.since, x.helped = "boarding", now, 0
      return n("TASK::TASK_ENTER_VEHICLE", x.who, x.car, HELP, x.seat, 1.0, 1)
    end
    if not x.asked and S.car(me) == x.car then bribe(x) end
    if run ~= x then return end
    local d = S.far(S.pos(x.car), x.to)
    vh.task_line("prisoner", {left = "Prisoner", mid = "On the way to " .. x.to.name, right = H.distance(d), progress = math.max(0, math.min(1, 1 - d / math.max(50, x.from)))})
    local there = d < DOOR and (n("ENTITY::GET_ENTITY_SPEED", x.car) or 0) < 1
    if there and not x.prompt and not x.panel then
      x.prompt = vh.prompt{text = "Hand over the prisoner", entity = x.who, radius = 6, on_use = function() if run == x and x.state == "riding" then deliver(x) end end}
    elseif not there and x.prompt then vh.note_close(x.prompt) x.prompt = nil end
  end
  function STEP.door(x, now)
    vh.task_line("prisoner", {left = "Prisoner", mid = "An officer takes over"})
    if S.car(x.who) then
      if now - x.since > 8000 then n("PED::_WARP_PED_OUT_OF_VEHICLE", x.who) x.since = now end
      return
    end
    if now - x.start > 1000 and (x.q or now - x.since > 3000) then handed(x) end
  end
  tick = function(now)
    if vh.paused() then return end
    if wait then offering() end
    local x, me = run, S.me()
    if not x then return rest() end
    if not me or not S.alive(me) then return B.over("you are down", "free") end
    if vh.mission() == true then return B.over("a mission", "patrol") end
    if not S.there(x.who) then return B.over("they are gone", "cut") end
    if not S.alive(x.who) then
      H.judged(false, 0, "your prisoner died on the way. You had to look after them")
      return B.over("they died", "cut")
    end
    if not S.there(x.car) or n("ENTITY::IS_ENTITY_DEAD", x.car) then say("your car does not go on. A patrol car fetches them") return B.over("the car is gone", "patrol") end
    if S.far(S.pos(me), S.pos(x.who)) > LEFT then
      H.away("you left your prisoner alone, and they ran")
      return B.over("you left them", "ran")
    end
    if now - x.start > MOST then say("that takes too long. A patrol car fetches the prisoner") return B.over("a quarter of an hour", "patrol") end
    STEP[x.state](x, now, me)
  end
  return B
end
