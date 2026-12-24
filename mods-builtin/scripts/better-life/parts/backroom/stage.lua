-- The stage: what the mods share to put somebody into the world and to tell each other what happened. The same file lies in every
-- mod that uses it, because a mod reads only its own folder (tests/stage_copies_test.py keeps the copies equal). Needs the
-- permissions files and natives; spawn as well for people and things.
--   local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "my-mod")
--   the day       S.day() counts days without a gap, S.hour(), S.minute() minutes since day 0, S.area([place]) the part of town
--   telling       S.deed(what, {points, seen, who, at}), S.news(text, {kind, big}), S.date(id, title, day, hour, place), S.undate(id)
--   quiet         S.free() may anything be offered now; S.mayCall() the same, and nobody came unasked for ten real minutes
--   money         S.wage(sum), S.cost(sum): as Economy weighs them; without Economy the sum itself
--   vehicles      S.approach(goal, near, far, last): where one begins so that its lane leads to the goal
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

  function S.day()                               -- days since a fixed one, so that "in two days" holds over the end of a month
    local y, m, d = n("CLOCK::GET_CLOCK_YEAR") or 0, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1
    if m <= 2 then y = y - 1 end                 -- the game counts months from 0
    local era = y // 400
    local yoe = y - era * 400
    local doy = (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
    return era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + doy
  end
  function S.hour() return n("CLOCK::GET_CLOCK_HOURS") or 12 end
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
  local calledAt = -1e9                          -- somebody, of whatever mod, came unasked
  vh.on("uninvited", function(_, v) if type(v) == "table" and v.from ~= ID then calledAt = vh.ticks() end end)
  function S.free()
    local p = S.me()
    if not p or vh.paused() or not S.alive(p) then return false end
    if vh.has("mission") and vh.mission() ~= false then return false end      -- nil: it cannot be told, so nothing is offered
    return n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) == 0
  end
  function S.mayCall(minutes) return vh.ticks() - calledAt >= (minutes or 10) * 60000 and S.free() end
  function S.called() calledAt = vh.ticks(); vh.emit("uninvited", {from = ID}) end      -- you came: the others wait their turn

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
    start(ped, name)
    local now = vh.ticks()
    asked[#asked + 1] = {ped = ped, name = name, at = now, till = now + (busy and 9000 or 5000), done = done}
    return name
  end
  function S.still(ped)                           -- out of the posture again
    for i = #asked, 1, -1 do if asked[i].ped == ped then table.remove(asked, i) end end
    if S.alive(ped) then n("TASK::CLEAR_PED_TASKS", ped, true, false) end
  end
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
  vh.on("player_spawned", function() S.clear("the game was loaded", "stay") end)
  vh.on_stop(function() S.clear("stopped") end)
  return S
end
