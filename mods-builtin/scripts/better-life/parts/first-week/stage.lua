-- The stage: what the mods share to put somebody into the world and to tell each other what happened. The same file lies in every
-- mod that uses it, because a mod reads only its own folder (tests/stage_copies_test.py keeps the copies equal). Needs the
-- permissions files and natives; spawn as well for people and things.
--   local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "my-mod")
--   the day       S.day() counts days without a gap, S.hour(), S.minute() minutes since day 0, S.area([place]) the part of town
--   telling       S.deed(what, {points, seen, who, at}), S.news(text, {kind, big}), S.date(id, title, day, hour, place), S.undate(id)
--   quiet         S.free() may anything be offered now; S.mayCall() the same, nobody came unasked for ten real minutes, and you are not in a
--                 shift, a cell or a hospital bed: S.engaged() says which. S.called() says that you came; whoever came last stands back a little
--                 longer than the others. S.mayHarm() the same for whoever means harm (a mugger, hunters), S.called(true) says that such a one came
--   passers-by    S.claim(ped) this one is in a scene of ours, S.claim(ped, false) no longer; S.taken(ped) another mod has them just now.
--                 S.borrow(ped, posture, ms) they stop, turn to you and do that for a moment, then walk on; S.give(ped) earlier.
--                 S.stuck(ped) they cannot leave their posture: do not choose them
--   money         S.wage(sum), S.cost(sum): as Economy weighs them; without Economy the sum itself
--   vehicles      S.engine(car, part): how good its engine is.
--   whose doing   S.byYou(ped): was it you who brought them down
--                 S.approach(goal, near, far, last): where one begins so that its lane leads to the goal
--   people        S.person{...} somebody stands at a place and does something; S.pose(ped, name); S.leave(person)
--   things        S.things(list): up to eight objects, gone with S.strike(set)
-- Everything it makes goes away by itself: 120 m off (or far, for a driver on the way to you) and out of sight, after a load, and when the mod stops.

return function(vh, ID)
  local S = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log(ID .. ": " .. string.format(...)) end
  local function some(e) return e ~= nil and e ~= 0 and e or nil end

  -- ---------------------------------------------------------------- the player and the clock
  function S.me() return some(n("PLAYER::PLAYER_PED_ID")) end
  function S.there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  function S.alive(e) return S.there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
  function S.pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  function S.car(p) return some(n("PED::GET_VEHICLE_PED_IS_USING", p, false)) end
  function S.far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end      -- on the map; heights differ under bridges
  -- Was it you who brought them down: with your hands, a weapon or the vehicle you sit in. Who is gone from the world was not killed by anybody.
  function S.byYou(ped)
    local p = S.me()
    if not p or not S.there(ped) then return false end
    local by = some(n("PED::GET_PED_SOURCE_OF_DEATH", ped))
    if by then return by == p or by == S.car(p) end
    return n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", ped, p, true, false) == true
  end
  -- The engine shall read `part` (0 to 1) afterwards. The game counts damage that is set five times: 0.9 reads 0.5, 0.85 reads 0.25,
  -- and from 0.8 down it is dead (measured on 2026-12-24 and 2026-12-25).
  function S.engine(e, part) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", e, 0.8 + 0.2 * math.max(0, math.min(1, part))) end
  -- The body likewise. It keeps a fifth whatever is set: 0.7 reads 0.76, 0.5 reads 0.6, 0.4 reads 0.52 (a boat, 2026-12-25).
  function S.body(e, part) n("VEHICLE::SET_VEHICLE_BODY_HEALTH", e, math.max(0, math.min(1, part * 1.25 - 0.25))) end
  -- Beside a road, where people stand: at its edge, towards a place, or to the right of the lane when that is too near or not given.
  -- r: a point of the road; to: the place; deg: the lane's direction as vh.road_near gives it; off: metres from the middle of the road when
  -- nothing is known of its edge. Seen on 2026-12-25: a fixed distance stands on the lanes of a wide road and in the hedge of a narrow one.
  function S.beside(r, to, deg, off)
    local d, x, y, most, far = to and S.far(r, to) or 0, nil, nil, 22, 34
    if d > 7 then
      x, y, most, far, off = (to.x - r.x) / d, (to.y - r.y) / d, math.min(22, d - 4), math.min(34, d - 4), math.min(off, d / 2)
    else local h = math.rad(deg or 0); x, y = math.cos(h), math.sin(h) end
    local function at(o) return {x = r.x + x * o, y = r.y + y * o, z = r.z} end
    local function lane(o) return n("PATHFIND::IS_POINT_ON_ROAD", at(o), nil) == true end
    local o = 0                                  -- the point of the road may lie between two carriageways
    while o < 8 and not lane(o) do o = o + 1 end
    while lane(o) do
      while o < most and (lane(o) or lane(o + 1)) do o = o + 0.5 end      -- a gap of a metre is a line between two lanes, not the edge
      if lane(o) then break end
      off = math.max(1.5, math.min(most, o + 1.5))
      local on = o + 1.5                         -- a strip of up to eight metres with lanes behind it lies in the middle of the road: go on over it
      while on < math.min(o + 8.5, far) and not lane(on) do on = on + 0.5 end
      if lane(on) then most = far end            -- the road goes on behind it, and its far edge lies further away
      o = on
    end
    return at(off), off
  end

  function S.day()                               -- days since a fixed one, so that "in two days" holds over the end of a month
    local y, m, d = n("CLOCK::GET_CLOCK_YEAR") or 0, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1
    if m <= 2 then y = y - 1 end                 -- the game counts months from 0
    local era = y // 400
    local yoe = y - era * 400
    local doy = (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
    return era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + doy
  end
  function S.hour() return n("CLOCK::GET_CLOCK_HOURS") or 12 end
  function S.who()                               -- who is played: "jason", "lucia" or "you" (a costume); nil while nobody is there
    local p = S.me()
    if not p then return nil end
    local ok, name = pcall(function() return tostring(vh.model_name(vh.model_key(p) or 0) or ""):lower() end)
    if not ok then return "you" end
    return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
  end
  function S.away(t)                             -- t: what is kept for one of them. The days nobody played them since t.on, and today goes into t.on
    local today = S.day()
    local away = tonumber(t.on) and today - t.on or 0
    t.on = today
    return away >= 1 and away <= 2000 and away or 0      -- 0 as well: an older save, or a clock that makes no sense
  end
  function S.minute() return S.day() * 1440 + S.hour() * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0) end
  function S.area(at)
    if not vh.has("street") then return "the city" end
    at = at or S.me() and S.pos(S.me())
    if not at then return "the city" end
    local _, _, area, region = vh.street(at)
    return area or region or "the city"
  end

  -- ---------------------------------------------------------------- where a vehicle begins that is to come to somebody
  -- On a road in two halves the nearest point of a road may lie on the other half, or its lane leads away: the driver then drives off
  -- and never gets through (seen in the game on 2026-12-24, US-82: a cab and a patrol car). So the lane has to lead towards the goal and
  -- to run as the lane at the goal does. last: what the first try got; the second then looks for another way and not beside it.
  -- Answers the place and the lane's heading in radians, whether it is in view, and a table to give as last; nil: no road round here.
  -- And nothing may stand there. Seen in the game on 2026-12-27: a patrol car and an ambulance for the same accident began on the very same
  -- point within 0.2 s, one on top of the other, and neither got away. So every mod tells the others where one of its vehicles begins, and
  -- the next one begins further back in the same lane.
  local begun, HELD, LONG, WIDE = {}, 20000, 9, 2.4      -- places given away; ms they stay taken; metres along the lane and beside it
  vh.on("stage_begins", function(_, v)
    local at = type(v) == "table" and v.from ~= ID and type(v.at) == "table" and v.at or nil
    if at and tonumber(at.x) and tonumber(at.y) then begun[#begun + 1] = {x = at.x, y = at.y, z = tonumber(at.z) or 0, t = vh.ticks()} end
  end)
  local function stands(p, way)                  -- does a vehicle stand there, or is one about to?
    local function on(q)
      local x, y = q.x - p.x, q.y - p.y
      return math.abs(q.z - p.z) < 5 and math.abs(-math.sin(way) * x + math.cos(way) * y) < LONG and math.abs(math.cos(way) * x + math.sin(way) * y) < WIDE
    end
    for i = #begun, 1, -1 do
      if vh.ticks() - begun[i].t > HELD then table.remove(begun, i) elseif on(begun[i]) then return true end
    end
    for _, v in ipairs(vh.has("nearby_vehicles") and vh.nearby_vehicles(120, 32) or {}) do
      local q = S.there(v) and S.pos(v)
      if q and on(q) then return true end
    end
    return false
  end
  local function clear(b, goal)                  -- the nearest free place in the same lane: behind it first
    if not stands(b.at, b.way) then return 0 end
    for _, d in ipairs({-12, 12, -24, 24, -36, 36, -48}) do
      local p = {x = b.at.x - math.sin(b.way) * d, y = b.at.y + math.cos(b.way) * d, z = b.at.z}
      local r, degrees = vh.road_near(p)
      local way = math.rad(degrees or 0)
      if r and S.far(r, p) < 6 and math.abs(r.z - b.at.z) < 5 and math.cos(way - b.way) > 0.7 and S.far(r, goal) > 25 and not stands(r, way) then
        local seen = vh.has("world_to_screen") and vh.world_to_screen(r.x, r.y, r.z + 1) ~= nil
        if b.seen or not seen then b.at, b.way, b.away, b.seen = {x = r.x, y = r.y, z = r.z}, way, S.far(r, goal), seen return d end
      end
    end
  end
  function S.approach(goal, near, far, last)
    local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
    local back, mid = (cam and cam.z or 0) + math.pi, (near + far) / 2
    local _, own = vh.road_near({x = goal.x, y = goal.y, z = goal.z})
    own = own and math.rad(own)
    local best, score, looks = nil, 1e9, 0
    for ring, d in ipairs({mid, near, far, near * 0.7}) do
      for i, turn in ipairs({0, 0.5, -0.5, 1, -1, 1.6, -1.6, 2.2, -2.2, 2.7, -2.7, math.pi}) do
        local a = back + turn
        local r, degrees = vh.road_near({x = goal.x - math.sin(a) * d, y = goal.y + math.cos(a) * d, z = goal.z})
        local away = r and S.far(r, goal)
        looks = looks + 1
        if away and away >= near * 0.4 and away <= far * 1.6 and math.abs(r.z - goal.z) < 40 then
          local way = math.rad(degrees or 0)
          local leads = (-math.sin(way) * (goal.x - r.x) + math.cos(way) * (goal.y - r.y)) / math.max(1, away)      -- 1: straight to the goal
          local seen = vh.has("world_to_screen") and vh.world_to_screen(r.x, r.y, r.z + 1) ~= nil
          local s = math.max(0, near - away, away - far) + math.abs(away - mid) * 0.2 + math.abs(turn) * 5 + (seen and 60 or 0)
          if leads < 0.15 then s = s + 200 end
          if own and math.cos(way - own) < -0.5 then s = s + 120 end                    -- the other half
          if last and math.cos(way - last.way) > 0.5 and leads * last.leads > 0 then s = s + 250 end
          if last and S.far(r, last.at) < 40 then s = s + 100 end
          if s < score then score, best = s, {at = {x = r.x, y = r.y, z = r.z}, way = way, seen = seen, leads = leads, away = away, half = own and math.cos(way - own) or 1} end
        end
      end
      if score < 60 then break end
    end
    if not best then log("no road for a vehicle, %d looks", looks) return nil end
    log("a vehicle begins %.0f m away, its lane leads %s, %s (%d looks)", best.away, best.leads < 0.15 and "away" or "here", best.half < -0.5 and "on the other half" or "on this half", looks)
    local moved = clear(best, goal)
    if moved ~= 0 then log(moved and "a vehicle stands there already: it begins %.0f m further along, %.0f m away" or "a vehicle stands there, and there is no other place in that lane", math.abs(moved or 0), best.away) end
    begun[#begun + 1] = {x = best.at.x, y = best.at.y, z = best.at.z, t = vh.ticks()}
    vh.emit("stage_begins", {from = ID, at = best.at})
    return best.at, best.way, best.seen, best
  end

  -- ---------------------------------------------------------------- what the other parts hear
  -- WHAT is a short word (theft, rescue, fare). points is what the reputation of Street life has always counted; seen: "officer",
  -- "witness", "camera" or "nobody".
  function S.deed(what, o)
    o = o or {}
    local p = S.me()
    local at = o.at or p and S.pos(p)
    vh.emit("deed", {what = what, points = o.points or 0, seen = o.seen or "nobody", who = o.who, from = ID, day = S.day(), hour = S.hour(),
                     area = o.area or S.area(at), at = at and {x = at.x, y = at.y, z = at.z} or nil})
  end
  function S.news(text, o)
    o = o or {}
    vh.emit("news", {text = text, kind = o.kind or "city", big = o.big == true, area = o.area or S.area(), from = ID, day = S.day(), hour = S.hour()})
  end
  function S.date(id, title, day, hour, at)      -- Planner reminds you and leads you there
    vh.emit("date_add", {from = ID, id = id, title = title, day = day, hour = hour, at = at and {x = at.x, y = at.y, z = at.z} or nil})
  end
  function S.undate(id) vh.emit("date_drop", {from = ID, id = id}) end

  -- ---------------------------------------------------------------- money: Economy says how much work brings and what life costs
  local pay, cost, econAt = 1, 1, -1e9
  vh.on("economy", function(_, v)
    if type(v) ~= "table" then return end
    pay, cost, econAt = type(v.pays) == "table" and tonumber(v.pays[ID]) or tonumber(v.pay) or 1, tonumber(v.cost) or 1, vh.ticks()      -- pays: a factor for each job
  end)
  local function weigh(sum, by) return vh.ticks() - econAt < 60000 and math.max(1, math.floor(sum * by + 0.5)) or math.floor(sum + 0.5) end
  function S.wage(sum) return weigh(sum, pay) end
  function S.cost(sum) return weigh(sum, cost) end

  -- ---------------------------------------------------------------- may something be offered now
  -- One gap for all mods, and whoever asked first after it had it: a friend who asks every second came again and again, and whoever asks once
  -- a minute or has a letter for one day never did. So the three mods that came last stand back for some minutes more (BACK), and a rare one
  -- gets its turn. Nothing comes right after a load, a death, an arrest, a hospital or a chase (REST), nor beside a scene of another mod (SCENE).
  local BACK, REST, HARM, SCENE = {300000, 150000, 60000}, 120000, 300000, 60000
  local calledAt = -1e9                          -- somebody, of whatever mod, came unasked
  local harmAt, restAt, sceneAt = -1e9, -1e9, -1e9      -- one who meant harm did; when it last got quiet round you; another mod's scene was running
  local turns = {}                               -- the mods that came last, the last one first
  local function came(id, harm)
    calledAt = vh.ticks()
    if harm then harmAt = calledAt end
    for i = #turns, 1, -1 do if turns[i] == id then table.remove(turns, i) end end
    table.insert(turns, 1, id)
    turns[#BACK + 1] = nil
  end
  vh.on("uninvited", function(_, v) if type(v) == "table" and v.from ~= ID then came(tostring(v.from), v.harm == true) end end)
  vh.on("event_running", function(_, v) if type(v) == "table" and v.id ~= ID then sceneAt = vh.ticks() end end)
  vh.on("wanted_changed", function(_, v) if type(v) == "table" and v.level == 0 and (tonumber(v.was) or 0) > 0 then restAt = vh.ticks() end end)
  function S.whyNot()                            -- nil: you are free. Else the reason, for the player
    local p = S.me()
    if not p or vh.paused() then return "Not just now" end
    if not S.alive(p) then return "Not while you are down" end
    if vh.has("mission") and vh.mission() ~= false then return "Not during a mission" end      -- nil: it cannot be told, so nothing is offered
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) ~= 0 then return "Not with the police behind you" end
  end
  function S.free() return S.whyNot() == nil end
  local led, floored = -1e9, -1e9                -- when City services last said that officers have you (every 2.5 s); when Bleeding out last said that you lie there (every second)
  local function rested(at) if at > -1e9 then restAt = vh.ticks() end return -1e9 end      -- that is over now
  vh.on("own_arrest_state", function(_, v) if type(v) == "table" then led = v.state ~= "over" and v.state ~= "refused" and vh.ticks() or rested(led) end end)
  vh.on("lies_down", function(_, v) if type(v) == "table" then floored = v.down == true and vh.ticks() or -1e9 end end)
  local shift, cell, bed = {}, -1e9, -1e9        -- whose job runs since when; when Prison last said that you sit (every 3 s); when the hospital last had you
  vh.on("job_on", function(_, v) if type(v) == "table" and v.from ~= ID then shift[tostring(v.from) .. "/" .. tostring(v.id)] = v.on == true and vh.ticks() or nil end end)
  vh.on("custody", function(_, v) if type(v) == "table" then cell = v.on == true and vh.ticks() or rested(cell) end end)
  vh.on("hospital_state", function(_, v)
    if type(v) ~= "table" or v.who ~= "player" then return end
    bed = (v.state == "treated" or v.state == "over" or v.state == "none") and rested(bed) or vh.ticks()
  end)
  vh.on("player_spawned", function(_, v)          -- Prison says it again within three seconds
    shift, cell, bed, led, floored = {}, -1e9, -1e9, -1e9, -1e9
    if type(v) ~= "table" or v.why ~= "switch" then restAt = vh.ticks() end
  end)
  vh.on("save_loaded", function() restAt = vh.ticks() end)      -- the start of the game sends no player_spawned, only this
  function S.working()                           -- the mod whose job runs, or nil; also in a cell and after a hospital bed. A mod that ended in the middle says no end
    for key, at in pairs(shift) do if vh.ticks() - at < 3600000 then return key:match("^(.-)/") end end
  end
  function S.engaged()                           -- "work", "custody" or "hospital": nobody drops in on you there; nil: you are your own master
    if vh.ticks() - led < 10000 then return "custody" end      -- under arrest, on the way to the station
    if vh.ticks() - cell < 20000 then return "custody" end      -- a Prison that ended in the middle says no end
    if vh.ticks() - bed < 600000 then return "hospital" end
    if S.working() then return "work" end
  end
  function S.down() return vh.ticks() - floored < 3000 end      -- you lie on the ground
  function S.settled(ms) return vh.ticks() - restAt >= (ms or REST) end      -- no load, death, arrest, hospital or chase just now
  function S.lately() return vh.ticks() - math.max(calledAt, sceneAt) end      -- ms since somebody came unasked, or a scene of another mod ran
  -- minutes: the gap, ten when left out; more for small talk. Below five it is about something that happens to you now: only the gap counts.
  -- beside: it belongs to a scene, so it may come while one runs.
  function S.mayCall(minutes, beside)
    local now, gap = vh.ticks(), (minutes or 10) * 60000
    if gap >= 600000 then for i, id in ipairs(turns) do if id == ID then gap = gap + BACK[i] end end end
    if now - calledAt < gap then return false end
    if gap >= 300000 and (not S.settled() or not beside and now - sceneAt < SCENE) then return false end
    return not S.engaged() and not S.down() and S.free()
  end
  -- Somebody who means harm: at most one of all mods in MINUTES (45), five minutes after anybody else and after the last trouble, and never when you are badly hurt.
  function S.mayHarm(minutes, beside)
    if vh.ticks() - harmAt < (minutes or 45) * 60000 or not S.settled(HARM) or not S.mayCall(5, beside) then return false end
    local p = S.me()
    local most = tonumber(n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)) or 0
    return most <= 0 or (tonumber(n("ENTITY::GET_ENTITY_HEALTH", p)) or most) >= most * 0.4
  end
  function S.called(harm)                         -- you came: the others wait their turn. harm: as one of those
    came(ID, harm == true)
    vh.emit("uninvited", {from = ID, harm = harm == true or nil})
  end

  -- ---------------------------------------------------------------- whose a passer-by is just now
  -- Several mods take people who are in the street already. Whoever takes one says so, and the others leave that person alone. It is said
  -- again every twenty seconds and holds for a minute, so nobody stays taken by a mod that has ended.
  local theirs, ours = {}, {}
  vh.on("person_held", function(_, v)
    if type(v) == "table" and v.from ~= ID and type(v.who) == "string" then theirs[v.who] = v.on == true and vh.ticks() or nil end
  end)
  function S.taken(ped)
    local at = theirs[tostring(ped)]
    return at ~= nil and vh.ticks() - at < 60000
  end
  function S.claim(ped, on)
    local key = tostring(ped)
    if on == false and not ours[key] then return end
    ours[key] = on ~= false and {ped = ped, at = vh.ticks()} or nil
    vh.emit("person_held", {who = key, from = ID, on = on ~= false})
  end
  local function sayAgain(now)
    for key, o in pairs(ours) do
      if not S.there(o.ped) then ours[key] = nil vh.emit("person_held", {who = key, from = ID, on = false}) break end
      if now - o.at > 20000 then o.at = now vh.emit("person_held", {who = key, from = ID, on = true}) end
    end
    for key, at in pairs(theirs) do if now - at >= 60000 then theirs[key] = nil end end
  end

  -- ---------------------------------------------------------------- postures
  -- A name of ours -> the game's own, and the one to take when the game does not start it. The ones without a second name have
  -- been seen in the game. The rest is known from the game's data only, so each is asked after 2.5 s whether it runs, and the
  -- answer is kept: a posture that failed three times is not tried again.
  local POSES = {
    arms = {"stand_armscrossed"}, wait = {"stand_wait"}, phone = {"stand_cellphone"}, photo = {"stand_cellphone_camera_selfie"}, smoke = {"stand_smoke"},
    drink = {"stand_drink"}, map = {"stand_checkmap"}, cheer = {"stand_cheer"}, guard = {"stand_guard_unarmed"}, stretch = {"stand_stretch"},
    squats = {"stand_squats"}, dance = {"stand_dance_hiphop_med"}, dance_latin = {"stand_dance_latin_med"}, dance_rock = {"stand_dance_rock_med"},
    sit = {"sit_ground"}, meditate = {"sit_ground_meditate"}, inspect = {"kneel_inspect_ground"}, squat = {"squat_ground"}, lie = {"lying_ground_onback"},
    counter = {"stand_counter_shopkeeper", "wait"}, shopkeeper = {"stand_shopkeeper", "wait"}, wipe = {"stand_clean_counter", "wait"}, glass = {"stand_clean_glass", "wait"},
    shelf = {"stand_browse_medshelf", "arms"}, browse = {"stand_browse_table", "arms"}, window = {"stand_browse_window", "arms"}, sweep = {"stand_sweep_withpushbroom", "wait"},
    mop = {"stand_mop_floor", "wait"}, clipboard = {"stand_clipboard_inventory", "phone"}, notes = {"stand_write_notebook", "phone"}, tablet = {"stand_tablet", "phone"},
    hood = {"vehicle_interact_car_inspectengine", "inspect"}, hood_light = {"vehicle_interact_car_inspectengine_withlight", "hood"}, rims = {"vehicle_exterior_car_clean_rims", "inspect"},
    windshield = {"vehicle_exterior_car_clean_windshield_left", "wait"}, on_hood = {"vehicle_exterior_car_sit_onhood", "arms"},
    out_cold = {"lying_ground_passedout", "lie"}, ill = {"stand_ill", "sit"}, vomit = {"kneel_vomit_drunk", "squat"}, wall = {"rsp_sit_ground_backonwall_generic", "sit"},
    pushups = {"kneel_pushups_ground", "squats"}, situps = {"lying_ground_situps", "squats"}, curls = {"stand_barbell_bicepcurls", "stretch"}, deadlift = {"stand_barbell_deadlift", "squats"},
    exhausted = {"stand_exhausted", "squat"}, stressed = {"stand_stressed", "wait"}, sleep = {"lying_ground_sleep_pillow", "lie"}, drunk = {"stand_drink_drunk", "drink"},
    police = {"stand_police_guard", "guard"}, rifle = {"stand_guard_rifle", "guard"}, flagger = {"stand_construction_flagger", "wait"}, eat = {"stand_eat_handheldfood", "drink"},
    box_up = {"carry_pickup_box_1", "inspect"}, box_down = {"carry_putdown_box_1", "inspect"}, camera = {"stand_camera_takephoto", "photo"}, workbench = {"stand_workbench_clean_carpart", "inspect"},
    rake = {"stand_rake", "sweep"}, leafblower = {"stand_leafblower", "sweep"}, trimmer = {"stand_weedwacker_ground", "sweep"},      -- these five with their tool in the hand: seen on 2026-12-26
    watering = {"stand_wateringcan_planters", "wait"}, litter = {"stand_grabberarm_pickup_trash", "sweep"},
    dog_sit = {"animal_dog_sit"}, dog_sleep = {"animal_dog_sleep"}, dog_beg = {"animal_dog_beg"}, dog_sniff = {"animal_dog_sniff_ground"}, dog_dig = {"animal_dog_digging"},
    dog_roll = {"animal_dog_roll_ground"}, dog_howl = {"animal_dog_howl"}, dog_eat = {"animal_dog_eat"}, dog_drink = {"animal_dog_drink"}, dog_rest = {"animal_dog_rest"},
    dog_bark = {"animal_dog_bark_ground"}, dog_growl = {"animal_dog_guard_growl"}, dog_hind = {"animal_dog_stand_hind_legs"},
    cat_sit = {"animal_cat_sit"}, cat_sleep = {"animal_cat_sleep"}, cat_groom = {"animal_cat_groom"}, cat_eat = {"animal_cat_eat"},
  }
  S.poses = POSES
  local failed = vh.store.get("stage.poses", {})  -- name -> how often it did not start
  local asked = {}                                -- {ped, name, at, done}
  local function start(ped, name) n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", ped, vh.joaat(POSES[name][1]), 0, true, 0, -1.0, false) end
  function S.runs(ped, name) return n("PED::IS_PED_USING_SCENARIO_HASH", ped, vh.joaat(POSES[name][1])) == true end
  function S.canPose(name) return POSES[name] ~= nil and (tonumber(failed[name]) or 0) < 3 end
  -- done(name, ok) is called once: with the posture that runs in the end, or ok = false.
  local posed                                     -- the posture you were put into yourself: nobody else ends it when the mod stops
  -- What a posture put into your hands stays there: a clipboard for the rest of the day, a broom (seen on 2026-12-26). It is laid down,
  -- but never what you had in your hands before.
  -- The game gives it to you only seconds after the posture ended (measured on 2026-12-27: nothing carried, and a moment later the broom),
  -- and what the postures of the game left there (prop_am_ped...) is not yours. So your hands are looked at for a while afterwards.
  -- A box from box_up or box_down is one of these too, but only for as long as your hands are looked at after such a posture: the same box
  -- lies about in the streets, and one you picked up yourself is yours (2026-12-27: it stayed in the hands after the work in the prison).
  -- It goes out of sight instead of falling before your feet (seen on 2026-12-30: broom and boxes lay about after every step of the work).
  -- S.still(you, ms) leaves it in your hands for so long, for the next step with the same thing.
  local had, watch, boxes
  local keep = 0                                  -- till then it stays in your hands
  local HANDY = {sweep = true, mop = true, rake = true, leafblower = true, trimmer = true, watering = true, litter = true, clipboard = true, notes = true, tablet = true, box_up = true, box_down = true}
  local TOOLS = {"clipboard", "broom", "mop", "brush", "rake", "leafblower", "weedwacker", "trimmer", "wateringcan", "grabber", "notebook", "notepad", "tablet"}
  local WAYS = {{false, true}, {true, true}, {false, false}}
  local function carried(me) local e = n("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", me) return e and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true and e or nil end
  local function tool(e)                          -- is it from a posture
    local name = vh.model_name and vh.model_key and vh.model_name(vh.model_key(e) or 0)
    if not name then return tostring(e) ~= had end
    name = tostring(name):lower()
    if name:find("prop_am_ped", 1, true) then return true, name end
    if tostring(e) == had then return false end
    if boxes and name:find("prop_am_box", 1, true) then return true, name end
    for _, word in ipairs(TOOLS) do if name:find(word, 1, true) then return true, name end end
    return false
  end
  -- What was laid down is the game's own thing: a mod cannot delete it, and the game would offer to pick every one of them up again.
  local function unseen(e)
    if not S.there(e) then return end
    n("ENTITY::SET_ENTITY_VISIBLE", e, false)
    n("ENTITY::SET_ENTITY_COLLISION", e, false, false, false)
  end
  local function notForYou(e)
    unseen(e)                                     -- letting go may have switched it on again
    vh.after(900, function() if S.there(e) and carried(S.me()) ~= e then n("TASK::MAKE_OBJECT_NOT_CARRIABLE", e) end end)
  end
  local function handsFree(way)                   -- -> the name of what was let go of
    local me, let = S.me(), nil
    if not me or not S.alive(me) then return end
    for _ = 1, 3 do
      local e = carried(me)
      if not e then return let end
      local is, name = tool(e)
      if not is then return let end
      let = name or "something"
      way = way or WAYS[1]
      unseen(e)
      n("PED::DETACH_CARRIABLE_ENTITY", e, way[1], way[2])
      notForYou(e)
    end
    return let
  end
  local function handsWatched()
    if watch then vh.cancel(watch) end
    local since, tries, me = math.max(vh.ticks(), keep), 0, S.me()
    watch = vh.every(500, function()
      if posed or vh.ticks() - since > 15000 then
        vh.cancel(watch) watch = nil
        if not posed then boxes = nil if S.alive(S.me()) then n("PED::DROP_AMBIENT_PROP", S.me()) end end      -- whatever could not be seen as carried
        return
      end
      if vh.ticks() < keep then return end
      local e = n("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", me)      -- one question a second while there is nothing
      local name = e and e ~= 0 and handsFree(WAYS[tries % #WAYS + 1])
      if not name then return end
      tries = tries + 1
      if tries <= 6 then log("hands: %s laid down %.1f s after the posture, way %d", name, (vh.ticks() - since) / 1000, (tries - 1) % #WAYS + 1) end
    end)
  end
  function S.pose(ped, name, done)
    if not S.alive(ped) then if done then done(name, false) end return end
    for _ = 1, 4 do                               -- down the line of second names, past what never works
      if S.canPose(name) or not POSES[name] or not POSES[name][2] then break end
      name = POSES[name][2]
    end
    if not POSES[name] then error("no posture " .. tostring(name), 2) end
    for i = #asked, 1, -1 do if asked[i].ped == ped then table.remove(asked, i) end end
    -- Somebody in another posture ends that one first, which takes seconds. Measured on 2026-12-24: a new one began up to 3 s later or more.
    local busy = n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true and not S.runs(ped, name)
    if busy and not S.seen(S.pos(ped)) then n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, true, false) busy = false end
    if ped == S.me() then
      if not posed and not watch then had = tostring(carried(ped)) end
      local brings = name == "box_down" and boxes and vh.ticks() < keep      -- the box you carried here is the one that is put down
      keep = 0
      if (posed or watch) and not brings then n("PED::DROP_AMBIENT_PROP", ped) end
      local let = not brings and handsFree()
      if let then log("hands: %s laid down before the next posture", let) end
      posed = name
      boxes = boxes or name == "box_up" or name == "box_down" or nil
    end
    start(ped, name)
    local now = vh.ticks()
    asked[#asked + 1] = {ped = ped, name = name, at = now, till = now + (busy and 9000 or 5000), done = done}
    return name
  end
  function S.still(ped, ms)                       -- out of the posture again; ms: what is in your hands stays there for so long
    if posed and ped == S.me() then
      if not HANDY[posed] then vh.after(1200, function() if not posed and S.alive(S.me()) then n("PED::DROP_AMBIENT_PROP", S.me()) end end) end
      posed, keep = nil, ms and vh.ticks() + ms or 0
      handsWatched()
    end
    for i = #asked, 1, -1 do if asked[i].ped == ped then table.remove(asked, i) end end
    if S.alive(ped) then n("TASK::CLEAR_PED_TASKS", ped, true, false) end
  end
  function S.letGo() if keep > 0 then keep = 0 if not posed then handsWatched() end end end      -- the next step does not come
  local function lookAtPoses(now)
    for i = #asked, 1, -1 do
      local a = asked[i]
      local alive = a and now - a.at >= 800 and S.alive(a.ped)
      local ok = alive and S.runs(a.ped, a.name)
      if a and now - a.at >= 800 and (ok or not alive or now >= a.till) then
        table.remove(asked, i)
        if ok and failed[a.name] then failed[a.name] = nil; vh.store.set("stage.poses", failed) end
        if alive and not ok then
          failed[a.name] = (tonumber(failed[a.name]) or 0) + 1
          vh.store.set("stage.poses", failed)
          log("posture %s did not start (%d)", a.name, failed[a.name])
          local second = POSES[a.name][2]
          if second then S.pose(a.ped, second, a.done) elseif a.done then a.done(a.name, false) end
        elseif a.done then a.done(a.name, ok) end
      elseif alive and not a.again and now >= a.till - 2500 then    -- nothing yet: asked once more
        a.again = true
        start(a.ped, a.name)
      end
    end
  end

  -- ---------------------------------------------------------------- a passer-by of the game, for a moment
  -- Some people cannot leave their posture: they slide off sitting or leaning and never lift a hand. The game says of them that they use a
  -- posture and are not active in it. No order frees them, so they are not chosen. At the beginning or the end of a posture the same may hold
  -- for a moment: a second look a second later says which it was, and until then the answer is "no time" as well. Never for people of ours.
  local stiff = {}                                -- tostring(ped) -> when they were first seen like that
  local function rigid(ped) return n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true and n("TASK::IS_PED_ACTIVE_IN_SCENARIO", ped, false) == false end
  function S.stuck(ped)
    local key, now = tostring(ped), vh.ticks()
    if not rigid(ped) then stiff[key] = nil return false end
    if stiff[key] then return true end
    for k, at in pairs(stiff) do if now - at > 120000 then stiff[k] = nil end end
    stiff[key] = now
    vh.after(1000, function()
      if stiff[key] ~= now then return end
      if S.alive(ped) and rigid(ped) then return log("somebody cannot leave their posture: left alone") end
      stiff[key] = nil
      log("somebody was only between two postures")
    end)
    return true
  end
  local lent = {}
  function S.give(ped)                            -- they walk on; who runs, fights or sits in a car by now goes on with that
    local key = tostring(ped)
    local l = lent[key]
    if not l then return end
    lent[key] = nil
    if l.held then vh.release(ped) end            -- the game's own again; what they do is told them below
    S.claim(ped, false)
    for i = #asked, 1, -1 do if asked[i].ped == ped then table.remove(asked, i) end end
    if not S.alive(ped) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, false)
    if S.car(ped) or n("PED::IS_PED_FLEEING", ped) == true or n("PED::IS_PED_IN_COMBAT", ped, S.me()) == true then return end
    local was = n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true
    n("TASK::CLEAR_PED_TASKS", ped, true, false)
    n("TASK::TASK_WANDER_STANDARD", ped, 10.0, 0)
    if was then                                   -- right after a posture an order gets lost: said once more, unless somebody else has them by then
      vh.after(900, function()
        if lent[key] or ours[key] or S.taken(ped) or not S.alive(ped) or S.car(ped) or vh.has("story_person") and vh.story_person(ped) then return end
        if n("PED::IS_PED_FLEEING", ped) ~= true and n("PED::IS_PED_IN_COMBAT", ped, S.me()) ~= true then n("TASK::TASK_WANDER_STANDARD", ped, 10.0, 0) end
      end)
    end
  end
  function S.borrow(ped, pose, ms)                -- pose: nil just stands and looks at you. False when somebody else has them
    local key, p = tostring(ped), S.me()
    if not p or not S.alive(ped) or S.car(ped) or S.taken(ped) or lent[key] or S.stuck(ped) then return false end
    local held = vh.has("adopt")                  -- the game does not tidy them away meanwhile, and nobody of the story is stopped
    if held then
      local ok, why = vh.adopt(ped)
      if not ok then vh.log("stage: not borrowed: " .. tostring(why)) return false end
    end
    lent[key] = {ped = ped, till = vh.ticks() + (ms or 8000), held = held}
    S.claim(ped)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, p, -1, 0.0, 0.0, 0.0)
    if not pose and n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true then      -- out of a posture first: the order may be lost
      vh.after(1000, function() if lent[key] and S.alive(ped) and S.me() then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, S.me(), -1, 0.0, 0.0, 0.0) end end)
    end
    if pose then vh.after(1200, function() if lent[key] and S.alive(ped) then S.pose(ped, pose) end end) end
    return true
  end
  local function giveBack(now)
    for _, l in pairs(lent) do if now >= l.till or not S.alive(l.ped) then S.give(l.ped) break end end
  end

  -- ---------------------------------------------------------------- people: at most three of all mods together
  local MOST = 3
  local people, sets = {}, {}
  local others = {}                               -- mod -> {n, at}
  vh.on("stage_people", function(_, v) if type(v) == "table" and v.from ~= ID then others[tostring(v.from)] = {n = tonumber(v.n) or 0, at = vh.ticks()} end end)
  local function count() local c = 0; for _, q in ipairs(people) do if not q.guest then c = c + 1 end end return c end
  local function tell() vh.emit("stage_people", {from = ID, n = count()}) end
  function S.room()
    local c = count()
    for _, o in pairs(others) do if vh.ticks() - o.at < 15000 then c = c + o.n end end
    return math.max(0, MOST - c)
  end
  function S.model(names)                         -- the first model of a list that this game knows; a key, or its text from the store
    for _, name in ipairs(type(names) == "table" and names or {names}) do
      local key = math.type(name) == "integer" and name or tostring(name):match("^0x%x+$") and math.tointeger(tonumber(name)) or vh.find_model(name)
      if key then return key end
    end
  end
  function S.keep(ped) return string.format("0x%X", vh.model_key(ped) or 0) end      -- the look of somebody, for the store
  function S.passer(radius)                       -- the look of an ordinary passer-by: whoever fits this street
    for _, p in ipairs(vh.nearby_people(radius or 80, 24)) do
      local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
      if S.alive(p) and n("PED::IS_PED_HUMAN", p) and not name:find("police") and not name:find("cop") and not name:find("swat") and not name:find("^g_") and not name:find("^cs") and
        not (vh.has("story_person") and vh.story_person(p)) then return vh.model_key(p) end
    end
  end
  function S.seen(at) return vh.has("world_to_screen") and vh.world_to_screen(at.x, at.y, at.z + 1) ~= nil end

  -- Somebody at a place: {model, at, heading, pose, name, text, price, radius, on_use, gone(why), stay, guest, health, far}.
  --   model   a name, a list of names or a key; pose one of ours; text and on_use: the prompt beside them
  --   stay    ms after which they go by themselves; guest: not counted (a companion of the player)
  -- Answers the person, or nil and why: "full", "model" or "spawn". Call it from a timer, the game stands still for a moment.
  function S.person(o)
    if not o.guest and S.room() == 0 then return nil, "full" end
    local key = S.model(o.model)
    if not key then return nil, "model" end
    local ped = some(vh.spawn_ped(key, {x = o.at.x, y = o.at.y, z = o.at.z + 0.3}, o.heading or 0))
    if not ped then return nil, "spawn" end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    n("PED::SET_PED_KEEP_TASK", ped, true)
    local q = {ped = ped, at = {x = o.at.x, y = o.at.y, z = o.at.z}, since = vh.ticks(), stay = o.stay, gone = o.gone, name = o.name, guest = o.guest, health = o.health, far = tonumber(o.far)}
    people[#people + 1] = q
    tell()
    if o.pose then q.pose = S.pose(ped, o.pose, function(name, ok) q.pose, q.posed = name, ok end) end
    if o.on_use and vh.has("prompt") then S.offer(q, o.text or o.name or "Talk", o.on_use, o.price, o.radius) end
    return q
  end
  function S.offer(q, text, fn, price, radius)     -- another prompt beside them; without fn it goes
    if q.prompt then vh.note_close(q.prompt); q.prompt = nil end
    if fn then q.prompt = vh.prompt{text = text, price = price, entity = q.ped, radius = radius or 2.5, on_use = function() if S.alive(q.ped) and not q.over then fn(q) end end} end
  end
  function S.leave(q, why, how)                    -- how: "walk" (when left out), "flee", "stay" (as they are, the game takes them), "now"
    if not q or q.over then return end
    q.over = true
    for i = #people, 1, -1 do if people[i] == q then table.remove(people, i) end end
    for i = #asked, 1, -1 do if asked[i].ped == q.ped then table.remove(asked, i) end end
    if q.prompt then vh.note_close(q.prompt); q.prompt = nil end
    if S.alive(q.ped) and how ~= "stay" and how ~= "now" then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      n("PED::SET_PED_KEEP_TASK", q.ped, false)
      if how == "flee" and S.me() then n("TASK::TASK_FLEE_PED", q.ped, S.me(), 0, 0)      -- the menu keeps them running
      elseif S.car(q.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0)
      else n("TASK::CLEAR_PED_TASKS", q.ped, true, false); n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end
    end
    if q.hidden and how ~= "now" and S.there(q.ped) then n("ENTITY::SET_ENTITY_VISIBLE", q.ped, true) end      -- indoors.lua hides somebody for a second: nobody is given back unseen
    if S.there(q.ped) then if how == "now" then vh.delete(q.ped) else vh.release(q.ped) end end
    tell()
    if q.gone then q.gone(why or "done", q) end
  end

  -- Things: {{model = name or key, at = {x, y, z}, heading = radians}, ...}; one every 150 ms, so call it from a timer.
  function S.things(list)
    local set = {}
    sets[#sets + 1] = set
    for i, t in ipairs(list) do
      if i > 8 or set.over then break end
      local key = S.model(t.model)
      local e = key and some(vh.spawn_object(key, t.at))
      if e then
        set[#set + 1] = e
        set.at = set.at or {x = t.at.x, y = t.at.y, z = t.at.z}
        if t.heading then n("ENTITY::SET_ENTITY_HEADING", e, t.heading) end
        n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
      end
      vh.wait(150)
    end
    if set.over then for _, e in ipairs(set) do if S.there(e) then vh.release(e) end end return nil end      -- struck while it was built
    return set
  end
  function S.strike(set)
    if not set or set.over then return end
    set.over = true
    for i = #sets, 1, -1 do if sets[i] == set then table.remove(sets, i) end end
    for _, e in ipairs(set) do if S.there(e) then vh.release(e) end end
  end
  function S.clear(why, how) for i = #people, 1, -1 do S.leave(people[i], why, how) end for i = #sets, 1, -1 do S.strike(sets[i]) end end

  -- ---------------------------------------------------------------- once a second
  local told = 0
  vh.every(1000, function()
    local now, p = vh.ticks(), S.me()
    lookAtPoses(now)
    if next(lent) then giveBack(now) end
    if next(ours) or next(theirs) then sayAgain(now) end
    if not p or #people + #sets == 0 then return end
    local here = S.pos(p)
    for i = #people, 1, -1 do
      local q = people[i]
      if q then
        if not S.there(q.ped) then S.leave(q, "lost", "stay")
        elseif not S.alive(q.ped) then S.leave(q, "dead", "stay")
        elseif q.stay and now - q.since > q.stay then S.leave(q, "time")
        elseif S.far(S.pos(q.ped), here) > (q.far or 120) and not n("ENTITY::IS_ENTITY_ON_SCREEN", q.ped) then S.leave(q, "far", "now") end
      end
    end
    for i = #sets, 1, -1 do local s = sets[i]; if s.at and S.far(s.at, here) > 200 then S.strike(s) end end
    if now - told > 5000 and #people > 0 then told = now; tell() end
  end)
  vh.on("player_spawned", function() S.clear("the game was loaded", "stay") for _, l in pairs(lent) do if l.held then vh.release(l.ped) end end ours, theirs, lent = {}, {}, {} end)
  vh.on_stop(function() S.clear("stopped") if posed and S.alive(S.me()) and S.runs(S.me(), posed) then S.still(S.me()) end while next(lent) do S.give(select(2, next(lent)).ped) end for key in pairs(ours) do vh.emit("person_held", {who = key, from = ID, on = false}) end ours = {} end)
  return S
end
