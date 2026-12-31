-- Storm season, a tornado now and then. VINCO (PolyForm Noncommercial 1.0.0), own work: look and forces are those of our own mod Chaos,
-- and Chaos need not run. In testing, not seen in the game yet, so the switch is off.
--   when     in a real storm, looked at once two minutes after it began: 6 % in a thunderstorm, 20 % in a hurricane, then within three minutes.
--            One for each storm, never in the drill, never in a mission
--   warning  a minute before: where it comes from and which street, in the news, and a line at the top
--   itself   45 to 75 seconds. It begins 160 m from you and goes in a straight line, 6 m a second, past you at 45 m. Never over the place
--            where you were. Yours is the one car it does not lift, and nobody of the story, no mission and nobody of another mod is touched
--   after    your places within 120 m of its way have more damage (half of it when they were secured), and branches lie at three spots of it
return function(vh, H)                            -- H: S, st(), cfg(), save(), log(...), places(), dice(), city, mission(), tr(text)
  local S = H.S
  local F = load(vh.read_file("funnel.lua"), "=funnel")()(vh)      -- its look, shared with Chaos
  local M = {AWAY = 160, PAST = 45, SPEED = 6, WARN = 60000, REACH = 32, HARM = 120, CHANCE = {0, 0.06, 0.20}, sets = "tornado", PIECES = F.PIECES, cost = F.cost}
  local function n(name, ...) return vh.native(name, ...) end
  local FROM = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"}
  local run                                       -- {test, side, turn, from = angle, begins, at, dir, from_, till, last, next, spared}
  local due                                       -- the storm has one: when its warning comes
  local function say(text, seconds) vh.note{kind = "alarm", title = "Tornado", text = text, seconds = seconds or 8} end
  function M.on() return run ~= nil end
  function M.now() return run end
  function M.compass(dx, dy) return FROM[math.floor((math.deg(math.atan(dx, dy)) % 360) / 45 + 0.5) % 8 + 1] end      -- north is +y

  -- the line past HERE: from the angle FROM, SIDE 1 or -1 of you
  function M.line(here, from, side)
    local at = {x = here.x + math.cos(from) * M.AWAY, y = here.y + math.sin(from) * M.AWAY, z = here.z}
    return at, from + math.pi + side * math.asin(M.PAST / M.AWAY)
  end
  function M.near(p, a, b)                        -- metres from a point to the way from a to b
    local dx, dy = b.x - a.x, b.y - a.y
    local long = dx * dx + dy * dy
    local t = long > 0 and math.max(0, math.min(1, ((p.x - a.x) * dx + (p.y - a.y) * dy) / long)) or 0
    return math.sqrt((p.x - a.x - dx * t) ^ 2 + (p.y - a.y - dy * t) ^ 2)
  end
  local function ground(at)
    local road = vh.road_near and vh.road_near(at)
    if road and math.abs(road.z - at.z) < 15 then at.z = road.z end
  end

  -- ---------------------------------------------------------------- who is left alone, and the push
  local function story(who) return who ~= nil and who ~= 0 and vh.story_person ~= nil and vh.story_person(who) == true end
  local function spare(e, car)
    local k = tostring(e)
    local s = run.spared[k]
    if s == nil then
      s = false
      if car then
        for seat = -1, math.min(32, n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", e) or 0) - 1 do s = s or story(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", e, seat)) end
      else s = story(e) end
      run.spared[k] = s
    end
    return s
  end
  function M.speeds(c, q)                         -- what it does to something at q, or nil when that is too far
    local dx, dy = c.x - q.x, c.y - q.y
    local d = math.max(1.5, math.sqrt(dx * dx + dy * dy))
    if d > M.REACH then return end
    local pullIn, round, up = 7, 15 * (1 - d / M.REACH) + 4, d < 14 and 9 or 3
    if q.z - c.z > 28 then up, pullIn = -2, -8 end      -- thrown out at the top
    dx, dy = dx / d, dy / d
    return dx * pullIn - dy * round, dy * pullIn + dx * round, up
  end
  local function pull()                           -- five times a second
    local mine = S.car(S.me())
    for _, e in ipairs(vh.nearby_people(110, 20)) do
      if not S.car(e) then
        local x, y, z = M.speeds(run.at, S.pos(e))
        if x and not spare(e) then
          local ok, why = vh.throw(e, x, y, z)
          if not ok and why == "story" then run.spared[tostring(e)] = true end
        end
      end
    end
    for _, v in ipairs(vh.nearby_vehicles(110, 16)) do
      if v ~= mine then
        local x, y, z = M.speeds(run.at, S.pos(v))
        if x and not spare(v, true) then n("ENTITY::SET_ENTITY_VELOCITY", v, {x = x * 0.8, y = y * 0.8, z = z * 0.7}) end
      end
    end
  end

  -- ---------------------------------------------------------------- the look
  local function look(now)
    vh.draw_as("effect")                           -- part of the world: it does not fade like a display does when much stands on the screen
    run.seen = F.tornado(run.at, now / 1000)       -- how many of its pieces are inside the picture: the test writes it down
  end

  -- ---------------------------------------------------------------- from the warning to the end
  function M.quit(why)
    if not run then return end
    run = nil
    vh.task_line("storm-tornado")
    H.log("tornado: %s", why or "over")
  end
  local function harm(r)                          -- what it cost your places, added when the storm is over
    local st = H.st()
    if st.phase ~= "storm" or st.drill then return end
    st.twist, st.way = type(st.twist) == "table" and st.twist or {}, {{x = r.from.x, y = r.from.y, z = r.from.z}, {x = r.at.x, y = r.at.y, z = r.at.z}}
    if H.cfg().damage then
      for name, p in pairs(H.places()) do
        if M.near(p, r.from, r.at) <= M.HARM then
          local sum = S.cost(400 + H.dice() * 1100) * (st.secured[name] and 0.5 or 1)
          st.twist[name] = math.floor(sum / 10 + 0.5) * 10
        end
      end
    end
    H.save()
  end
  function M.extra(name) local t = H.st().twist return type(t) == "table" and tonumber(t[name]) or 0 end
  function M.begin(test)                          -- the warning; nil when it cannot be now
    local me = S.me()
    if run or not me or not S.alive(me) or H.mission() then return end
    local here, from, side = S.pos(me), H.dice() * 2 * math.pi, H.dice() < 0.5 and -1 or 1
    local dx, dy = math.cos(from), math.sin(from)
    run = {test = test, angle = from, side = side, begins = vh.ticks() + M.WARN, spared = {}}
    local street = vh.has("street") and vh.street({x = here.x + dx * M.PAST, y = here.y + dy * M.PAST, z = here.z}) or nil
    local where = M.compass(dx, dy)
    if not test then S.news("A tornado has been seen in " .. S.area() .. ". Get off the street", {kind = "weather", big = true}) end
    say(H.tr("It comes from the " .. where .. " in a minute. Keep away from it") .. (street and street ~= "" and ": " .. street or ""), 12)
    H.log("tornado: a warning, from the %s", where)
    return true
  end
  local function touchdown(now, here)
    run.at, run.dir = M.line(here, run.angle, run.side)
    ground(run.at)
    run.from = {x = run.at.x, y = run.at.y, z = run.at.z}
    run.till, run.last, run.next, run.level = now + 45000 + math.floor(H.dice() * 30000), now, 0, now + 1000
    H.log("tornado: it is there, for %d s", (run.till - now) // 1000)
  end
  function M.frame()
    if not run or not run.at then return end
    local me, now = S.me(), vh.ticks()
    if not me or not S.alive(me) or n("CAM::IS_SCREEN_FADED_OUT") or H.mission() then return M.quit("broken off") end
    if now >= run.till then
      local r = run
      M.quit()
      harm(r)
      return say(H.tr("It is over. Look out for what lies on the road"))
    end
    local dt = math.min(0.3, (now - run.last) / 1000)
    run.last = now
    run.at.x, run.at.y = run.at.x + math.cos(run.dir) * M.SPEED * dt, run.at.y + math.sin(run.dir) * M.SPEED * dt
    if now >= run.level then run.level = now + 1000 ground(run.at) end
    if now >= run.next then run.next = now + 200 pull() end
    look(now)
  end
  local function branches()                       -- the clean-up has begun: three spots along the way it took
    local st, city = H.st(), H.city
    local way = st.way
    st.way = nil
    if type(way) ~= "table" or type(way[1]) ~= "table" or type(way[2]) ~= "table" then return end
    city.sets[M.sets] = city.sets.litter
    local count = 0
    for i = 1, 3 do
      local part = i / 4
      local r, degrees = vh.road_near({x = way[1].x + (way[2].x - way[1].x) * part, y = way[1].y + (way[2].y - way[1].y) * part, z = way[1].z})
      if r and city.put(M.sets, r, math.rad(degrees or 0)) then count = count + 1 end
    end
    H.log("tornado: branches at %d places", count)
  end
  function M.fresh() local st = H.st() due, st.rolled, st.twist, st.way = nil, nil, nil, nil end      -- a new storm
  function M.tick(now)                            -- once a second
    local st, cfg, me = H.st(), H.cfg(), S.me()
    if not cfg.on or H.mission() or not me or not S.alive(me) then due = nil return M.quit("not now") end
    if run then
      if not run.test and (not cfg.tornado or st.phase ~= "storm") then return M.quit("the storm is over") end
      if run.at then vh.task_line("storm-tornado", {left = H.tr("Tornado"), right = math.max(0, (run.till - now) // 1000) .. " s", warn = true}) return end
      local left = run.begins - now
      if left <= 0 then return touchdown(now, S.pos(me)) end
      vh.task_line("storm-tornado", {left = H.tr("A tornado is coming"), right = math.ceil(left / 1000) .. " s", progress = 1 - left / M.WARN, warn = true})
      return
    end
    if st.phase == "after" and st.way then return branches() end
    if st.phase ~= "storm" or st.drill or not cfg.tornado then due = nil return end
    if due then if now >= due then due = nil M.begin() end return end
    if st.rolled or (tonumber(st.minutes) or 0) < 2 then return end
    st.rolled = true
    H.save()
    if H.dice() < (M.CHANCE[st.level] or 0) then due = now + math.floor(H.dice() * 180000) H.log("tornado: this storm has one") end
  end
  function M.stop(why) due = nil M.quit(why or "off") end
  return M
end
