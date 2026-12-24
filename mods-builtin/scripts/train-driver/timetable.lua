-- Train driver: driving by a timetable between real stations (stations.txt, 29 of them). Nobody knows the lines of the game from outside, so
-- the next station is the nearest one ahead of the train, and what you have driven is remembered (store "links"): from the second time on the
-- timetable of a stretch is your own average. The time planned for a new one is worked out from the distance.
--   a stop        the train stands within STOP metres of the station's place. Counted: seconds against the timetable, metres between the middle
--                 of your car and the station's place along the track, how hard you braked
--   the wage      for each stop, weighed by Economy when it runs; paid at the end of the run or when you break it off at a station
--   signals       within 300 m of the next station the signal says slow, 60 kph
--   passengers    whoever really stands near the station gets on, in words. People who wait there because of the mod: a switch, off (in testing)
-- Not seen in the game yet: whether these places lie on the tracks of the trains you can drive. The log says how near each stop came.
return function(vh, R)
  local M, S, n, cfg = {}, R.S, R.n, R.cfg
  local STOP, SIGNAL, SLOW = 120, 300, 60 / 3.6
  local STAND = 12000                            -- ms the doors stay open
  local FARE = {stop = 70, early = 20, exact = 20, soft = 15, signal = -15, door = -15}
  local links = vh.store.get("links", {})        -- "A>B" -> {seconds, times}
  local best = vh.store.get("bestRun", nil)      -- {stops, off, metres}
  local runs = vh.store.get("runs", {count = 0, earned = 0})
  local stations = {}
  for line in ((vh.read_file("stations.txt") or "") .. "\n"):gmatch("([^\r\n]*)\r?\n") do
    local name, x, y, z = line:match("^([^#|][^|]*)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)%s*$")
    if tonumber(z) then stations[#stations + 1] = {name = name, x = tonumber(x), y = tonumber(y), z = tonumber(z)} end
  end
  M.stations = stations
  local run                                      -- {from, to, dep, due, state = ride or doors, stops = {}, want, hard, slow, closest, start, metres}
  local function log(...) vh.log("train driver: " .. string.format(...)) end
  local function say(text) vh.notify("Train driver: " .. text) end
  local function announce(text) if cfg().voice then vh.note{kind = "info", title = "Announcement", text = text} end end
  local function clock(s) s = math.max(0, math.floor(s + 0.5)) return string.format("%d:%02d", s // 60, s % 60) end
  local function distText(d)
    if R.imperial() then return d > 800 and string.format("%.1f mi", d / 1609.344) or string.format("%d yd", math.floor(d * 1.0936 / 10 + 0.5) * 10) end
    return d > 950 and string.format("%.1f km", d / 1000) or string.format("%d m", math.floor(d / 10 + 0.5) * 10)
  end
  local function short(name) return (name:gsub(" Station.*$", ""):gsub(" Stati$", ""):sub(1, 40)) end
  local function nearest(p, most)
    local s, d = nil, most or math.huge
    for _, t in ipairs(stations) do local far = S.far(t, p) if far < d then s, d = t, far end end
    return s, d
  end
  local function ahead(p, h)                     -- the next one: nearest in front, one you went to from here before counts as nearer
    local fx, fy, to, score = -math.sin(h), math.cos(h), nil, math.huge
    for _, t in ipairs(stations) do
      local far = S.far(t, p)
      if t ~= run.from and far > 1 and far < 9000 and ((t.x - p.x) * fx + (t.y - p.y) * fy) / far > 0.3 then
        local s = links[run.from and run.from.name .. ">" .. t.name or ""] and far * 0.4 or far
        if s < score then to, score = t, s end
      end
    end
    return to
  end
  local function planned(from, to, far)          -- seconds for this stretch
    local l = from and links[from.name .. ">" .. to.name]
    if l then return l[1] end
    return far * 1.25 / (math.min(R.max(), 25) * 0.75) + 30      -- the track is longer than the line through the air; starting and braking take time
  end

  -- ---------------------------------------------------------------- people on the platform
  local waiting = {}
  local function clear(how) for _, q in ipairs(waiting) do S.leave(q, how or "gone") end waiting = {} end
  local function populate(t)
    if not cfg().people or not vh.has("spawn_ped") or run.peopled == t or S.room() == 0 then return end
    run.peopled = t
    local k = math.min(2, S.room())
    for i = 1, k do
      vh.after(i * 700, function()
        if not run or run.to ~= t then return end
        local q, why = S.person{model = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}, at = {x = t.x + i * 1.5, y = t.y + 1, z = t.z}, heading = math.random() * 6.28, pose = i == 1 and "phone" or "arms"}
        log("somebody waits at %s: %s", t.name, q and "yes" or tostring(why))
        if q then waiting[#waiting + 1] = q end
      end)
    end
  end

  -- ---------------------------------------------------------------- a run
  local function rate(sec, metres, hard, slowed, tooEarly)    -- what a stop is worth, and the word for it
    local sum = FARE.stop
    local off = math.abs(sec)
    if off <= 15 then sum = sum + FARE.early elseif off > 60 then sum = sum - FARE.early end
    if metres <= 10 then sum = sum + FARE.exact elseif metres > 50 then sum = sum - FARE.exact end
    if hard <= 2.2 then sum = sum + FARE.soft elseif hard > 4 then sum = sum - FARE.soft end
    if not slowed then sum = sum + FARE.signal end
    if tooEarly then sum = sum + FARE.door end
    return math.max(10, sum)
  end
  M.rate = rate
  local function finish(why)
    local r = run
    run = nil
    clear("gone")
    if not r then return end
    local done, sum, off, metres = 0, 0, 0, 0
    for _, s in ipairs(r.stops) do if s.sec then done, sum, off, metres = done + 1, sum + s.sum, off + math.abs(s.sec), metres + s.metres end end
    local pay = done > 0 and math.min(5000, S.wage(sum)) or 0
    local good = why == "done"
    if done > 0 then
      off, metres = off / done, metres / done
      runs.count = runs.count + 1
      vh.after(0, function()
        local ok, no = vh.cash_add(pay)
        if not ok then return say(string.format("your wage of $%d does not fit into the wallet: %s", pay, tostring(no))) end
        runs.earned = runs.earned + pay
        vh.store.set("runs", runs)
        vh.emit("income", {from = "train-driver", what = "Train driver", sum = pay, kind = "wage"})
      end)
      local stars = math.max(1, math.min(5, 5 - (off > 15 and 1 or 0) - (off > 60 and 1 or 0) - (metres > 30 and 1 or 0) - (good and 0 or 1)))
      vh.emit("job_over", {from = "train-driver", id = "run", title = "Train by the timetable", pay = pay, good = good, stars = stars, minutes = math.floor((vh.ticks() - r.start) / 60000 + 0.5)})
      if good and (not best or done > best.stops or done == best.stops and off < best.off) then best = {stops = done, off = off, metres = metres}; vh.store.set("bestRun", best) end
      vh.note{kind = "info", title = good and "End of the run" or "The run ends here", text = string.format("%d stops, on average %d s and %d m off. Wage: $%d", done, math.floor(off + 0.5), math.floor(metres + 0.5), pay)}
      log("run over: %d stops, %.1f s and %.1f m off on average, $%d", done, off, metres, pay)
    else say(why == "off" and "you got off, the run is over" or "the run is over, no station was reached") end
  end
  local function depart(p, h)
    run.state, run.to, run.dep, run.look, run.hard, run.slow, run.closest = "ride", nil, vh.ticks(), 0, 0, true, math.huge
  end
  function M.start()
    if not R.train() then return say("get on a train first") end
    if vh.has("mission") and vh.mission() then return say("not during a mission") end
    if run then return say("a run is on already") end
    if #stations == 0 then return say("the list of stations is missing") end
    local p = S.pos(R.train())
    local s, d = nearest(p, 250)
    run = {from = s, stops = {}, want = cfg().run, start = vh.ticks()}
    depart()
    say(s and string.format("the run begins at %s, %d stops", s.name, run.want) or string.format("the run begins here, %d stops", run.want))
    log("run begins, %s", s and string.format("%s is %.0f m away", s.name, d) or "no station within 250 m")
  end
  function M.quit() if not run then return say("no run is on") end finish(run.state == "doors" and "ended" or "broken") end
  function M.running() return run ~= nil end
  function M.off() if run then finish("off") end end      -- you got off, or the mod stops
  local function stopped(p, h, now)              -- it stands near enough
    local t = run.to
    local along = math.abs((t.x - p.x) * -math.sin(h) + (t.y - p.y) * math.cos(h))
    local sec = (now - run.due) / 1000
    local s = {name = t.name, sec = sec, metres = along, hard = run.hard, sum = rate(sec, along, run.hard, run.slow, run.early)}
    run.stops[#run.stops + 1] = s
    log("stop at %s: %+.0f s, %.0f m along the track, %.0f m from its place, braked with %.1f m/s2, signal %s, $%d", t.name, sec, along, S.far(t, p), run.hard, run.slow and "kept" or "missed", s.sum)
    if run.from and run.from ~= t then
      local key, took = run.from.name .. ">" .. t.name, (now - run.dep) / 1000
      local l = links[key]
      links[key] = l and {l[1] + (took - l[1]) / math.min(5, l[2] + 1), l[2] + 1} or {took, 1}
      vh.store.set("links", links)
    end
    local people = vh.has("nearby_people") and #vh.nearby_people(40, 12) or 0
    say(string.format("%s: %s, %d m off, $%d", short(t.name), math.abs(sec) <= 15 and "on time" or sec > 0 and clock(sec) .. " late" or clock(-sec) .. " early", math.floor(along + 0.5), s.sum))
    announce(string.format("%s. %s", t.name, people > 1 and people .. " people get on." or people == 1 and "One passenger gets on." or "Nobody gets on."))
    clear("boarded")
    run.from, run.to, run.state, run.doors, run.early = t, nil, "doors", now + STAND, nil
    if #run.stops >= run.want then finish("done") end
  end
  local lead                                     -- {id, at}: a station on the map
  function M.unlead() if lead and lead.id then vh.marker_remove(lead.id) end lead = nil end
  vh.every(2000, function() if lead and S.me() and S.far(S.pos(S.me()), lead.at) < 60 then M.unlead() end end)
  local lastV, lastAt
  local function step()                          -- twice a second
    local t = R.train()
    if not t or not run then lastV = nil return end
    local now, p, h, v = vh.ticks(), S.pos(t), n("ENTITY::GET_ENTITY_HEADING", t), n("ENTITY::GET_ENTITY_SPEED", t)
    if lastV and now > lastAt then run.hard = math.max(run.hard or 0, math.min(12, (lastV - v) / ((now - lastAt) / 1000))) end
    lastV, lastAt = v, now
    if run.state == "doors" then
      if v > 0.5 then
        run.early = now < run.doors - 500
        if run.early then say("the doors were still open") end
        local early = run.early
        depart() run.early = early
      elseif now >= run.doors and not run.told then run.told = true; say("the doors are closed, off you go") end
      return
    end
    run.told = nil
    if not run.to or now >= run.look and run.far > 600 then
      run.look = now + 3000
      local to = v > 1 and ahead(p, h) or run.to
      if to ~= run.to then
        run.to, run.closest = to, math.huge
        if to then
          local plan = planned(run.from, to, S.far(to, run.from or p))
          run.due = run.dep + math.max(plan, (now - run.dep) / 1000 + S.far(to, p) / 25) * 1000
          log("next station: %s, %.0f m, planned %.0f s", to.name, S.far(to, p), plan)
          announce("Next stop: " .. to.name)
        end
      end
    end
    if not run.to then return end
    run.far = S.far(run.to, p)
    run.closest = math.min(run.closest, run.far)
    if run.far < SIGNAL and v > SLOW + 1.5 and run.slow then run.slow = false; say("the signal said slow") end
    if run.far < 280 then populate(run.to) end
    if run.far < STOP and v < 0.3 then return stopped(p, h, now) end
    if run.closest < STOP + 30 and run.far > run.closest + 150 and v > 3 then
      say("you ran through " .. short(run.to.name))
      log("ran through %s, %.0f m at the nearest", run.to.name, run.closest)
      run.stops[#run.stops + 1] = {name = run.to.name, missed = true}
      run.from = run.to
      clear("gone")
      if #run.stops >= run.want then return finish("done") end
      depart()
    end
  end
  vh.every(500, step)
  function M.line()                              -- for the bar at the top: what stands on the left; nil: no run
    if not run then return end
    if run.state == "doors" then
      local rest = (run.doors - vh.ticks()) / 1000
      return rest > 0 and string.format("%s  ·  doors open %d s", short(run.from.name), math.ceil(rest)) or "Leave the station"
    end
    if not run.to then return "Drive to the first station" end
    local rest = (run.due - vh.ticks()) / 1000
    return string.format("%s  ·  %s  ·  %s%s", short(run.to.name), distText(run.far or 0), rest >= 0 and "due in " .. clock(rest) or clock(-rest) .. " late", (run.far or 999) < SIGNAL and "  ·  signal: slow" or "")
  end
  function M.page(page)
    page:section("By the timetable (in testing)")
    page:action("Begin a run", M.start)
    page:action("End the run", M.quit)
    page:help("Real stations, one after the other. Paid for each stop: on time, at the right place, braked softly, slow at the signal before a station.")
    page:status("This trip", function()
      if not run then return "none" end
      return string.format("stop %d of %d%s", #run.stops + (run.state == "doors" and 0 or 1), run.want, run.to and ", next " .. short(run.to.name) or "")
    end)
    page:status("The last stop", function()
      local s = run and run.stops[#run.stops]
      return s and (s.missed and s.name .. ": run through" or string.format("%s: %+d s, %d m, $%d", short(s.name), math.floor(s.sec + 0.5), math.floor(s.metres + 0.5), s.sum)) or "-"
    end)
    page:status("Best trip", function() return best and string.format("%d stops, %d s and %d m off", best.stops, math.floor(best.off + 0.5), math.floor(best.metres + 0.5)) or "-" end)
    page:status("Runs and wages", function() return runs.count .. ", $" .. runs.earned end)
    page:status("Nearest station", function()
      local p = S.me() and S.pos(S.me())
      local s, d = nil, nil
      if p then s, d = nearest(p) end
      return s and s.name .. ", " .. distText(d) or "-"
    end)
    page:action("Lead me to the nearest station", function()
      local p = S.me() and S.pos(S.me())
      local s = p and nearest(p)
      if not s then return end
      M.unlead()
      lead = {id = vh.marker_add({x = s.x, y = s.y, z = s.z}, "objective"), at = s}
      if lead.id then vh.marker_name(lead.id, s.name) end
      say(s.name .. " is on your map")
    end)
  end
  return M
end
