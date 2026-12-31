-- Planned rides: the car drives by itself from stop to stop while you film. You sit at the wheel; a key for driving gives it back to you at once.
return function(R)
  local n, cfg, list = R.native, R.cfg, R.cfg.rides
  local function pace(kph) return vh.units() == "imperial" and math.floor(kph / 1.609 + 0.5) .. " mph" or kph .. " kph" end
  local M, run = {}, nil                        -- run: {ride, stop, car, asked, slow, from, films}
  local STYLE = 786603                          -- as the taxis and the partner drive: keeps to the rules, goes round what stands
  local KEYS = {"W", "A", "S", "D"}
  function M.runs() return run ~= nil end
  local function wheel()
    local me = n("PLAYER::PLAYER_PED_ID")
    local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    if car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me then return me, car end
  end
  local function away(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  function M.stop(why)
    local r = run
    if not r then return end
    run = nil
    local me = wheel()
    if me then n("TASK::CLEAR_PED_TASKS", me, false, false) end
    if r.films then R.stop() end
    vh.notify(why or "The ride is over")
  end
  local function send()
    local me = n("PLAYER::PLAYER_PED_ID")
    local ms, s = run.ride.kph / 3.6, run.ride.stops[run.stop]
    run.asked, run.slow = vh.ticks(), nil
    if s then n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", me, run.car, {x = s.x, y = s.y, z = s.z}, ms, 0, 0, STYLE, 8.0, 0.0)
    else n("TASK::TASK_VEHICLE_DRIVE_WANDER", me, run.car, ms, STYLE, false) end
  end
  function M.start(ride)
    local me, car = wheel()
    if not me then return vh.notify("Sit down at the wheel first") end
    if vh.has("mission") and vh.mission() then return vh.notify("Not during a mission") end
    run = {ride = ride, stop = 1, car = car, from = vh.ticks()}
    send()
    if ride.film and not R.films() then
      local ok, why = R.start()
      if ok == false then vh.notify(why) else run.films = true end
    end
  end
  vh.every(200, function()
    if not run then return end
    if not R.may() then run = nil return end
    local me, car = wheel()
    if not me or not (car == run.car) then return M.stop("You left the wheel: the ride is over") end
    if n("ENTITY::IS_ENTITY_DEAD", me) or vh.has("mission") and vh.mission() then return M.stop() end
    if vh.ticks() - run.from > 1500 and not R.menuOpen() and not R.panelOpen() then
      for _, k in ipairs(KEYS) do if vh.key_down(k) then return M.stop("The wheel is yours again") end end
    end
    local r, now = run.ride, vh.ticks()
    if r.minutes and now - run.from > r.minutes * 60000 then return M.stop() end
    local s = r.stops[run.stop]
    if s and away(n("ENTITY::GET_ENTITY_COORDS", car, true), s) < 14 then
      run.stop = run.stop + 1
      if run.stop > #r.stops then
        if not r.again then return M.stop("The ride is at its goal") end
        run.stop = 1
      end
      return send()
    end
    if (tonumber(n("ENTITY::GET_ENTITY_SPEED", car)) or 0) > 1 then run.slow = nil
    elseif not run.slow then run.slow = now
    elseif now - run.slow > 90000 then return M.stop("The car does not get on: the ride is over")
    elseif now - run.slow > 25000 and now - run.asked > 25000 then local since = run.slow send() run.slow = since end      -- it is told once more
  end)
  vh.on_stop(function() if run then run.films = false M.stop() end end)

  local function add(r, at, name)
    if #r.stops >= 12 then return vh.notify("There is room for 12 stops") end
    r.stops[#r.stops + 1] = {x = at.x, y = at.y, z = at.z or 0.0, name = name}
    R.save()
  end
  local function street(at)
    local ok, a = pcall(vh.street, {x = at.x, y = at.y, z = at.z or 0.0})
    return ok and type(a) == "string" and a ~= "" and a or string.format("%.0f, %.0f", at.x, at.y)
  end
  function M.running() return run and run.ride end
  M.pace = pace
  function M.new()
    if #list >= 20 then return false, "There is room for 20" end
    list[#list + 1] = {name = "Ride " .. (#list + 1), kph = 50, film = true, again = false, stops = {}}
    R.save()
    return #list
  end
  function M.addMark(r)
    local w = n("MAP::_GET_WAYPOINT_COORDS")
    if type(w) ~= "table" or (w.x or 0) == 0 and (w.y or 0) == 0 then return false, "Set a mark on the game's map first" end
    add(r, w, street(w))
  end
  function M.addHere(r)
    local at = n("ENTITY::GET_ENTITY_COORDS", n("PLAYER::PLAYER_PED_ID"), true)
    add(r, at, street(at))
  end
  function M.page(P, i)
    if run then P:row{kind = "button", text = "End the ride", danger = true, on = function() M.stop() end} end
    if not i then
      P.sub = run and run.ride.name .. " runs" or "The car drives, you film"
      P:row{kind = "button", text = "Drive about for a while", sub = "No goal, as the traffic does", why = run and "A ride runs" or nil, on = function()
        R.leave(function() M.start(cfg.about) end)
      end}
      P:step("Pace", pace(cfg.about.kph), function(way) cfg.about.kph = math.max(20, math.min(160, cfg.about.kph + way * 10)) end)
      P:step("For", cfg.about.minutes .. " min", function(way) cfg.about.minutes = math.max(1, math.min(30, cfg.about.minutes + way)) end)
      P:turn("Film it", cfg.about.film, function(v) cfg.about.film = v end)
      P:row{kind = "section", text = "While the car drives"}
      P:turn("Changing views round the car", cfg.views, function(v) cfg.views = v end)
      P:step("A new view every", cfg.viewS .. " s", function(way) cfg.viewS = math.max(3, math.min(30, cfg.viewS + way)) end)
      P:row{kind = "section", text = "Planned rides"}
      for k, r in ipairs(list) do P:row{text = r.name, sub = #r.stops .. " stops, " .. pace(r.kph), open = "rides/" .. k} end
      P:row{kind = "button", text = "Plan a new one", why = #list >= 20 and "There is room for 20" or nil, on = function()
        R.open("rides/" .. M.new())
      end}
      return
    end
    local r = list[i]
    if not r then return P:row{kind = "text", text = "This ride is gone."} end
    P.title = r.name
    P:row{kind = "button", text = "Start", why = run and "A ride runs" or #r.stops == 0 and "It needs a stop" or nil, on = function() R.leave(function() M.start(r) end) end}
    P:row{kind = "section", text = "Stops"}
    for k, s in ipairs(r.stops) do
      P:row{text = k .. ". " .. s.name, right = "take out", on = function() table.remove(r.stops, k) R.save() R.refresh() end}
    end
    P:row{kind = "button", text = "Add the mark on the map", on = function()
      local ok, why = M.addMark(r)
      if ok == false then return ok, why end
      R.refresh()
    end}
    P:row{kind = "button", text = "Add the place where you are", on = function()
      M.addHere(r) R.refresh()
    end}
    P:row{kind = "section", text = "How it drives"}
    P:step("Pace", pace(r.kph), function(way) r.kph = math.max(20, math.min(160, r.kph + way * 10)) end)
    P:turn("Film it", r.film, function(v) r.film = v end)
    P:turn("Begin again at the end", r.again, function(v) r.again = v end)
    P:row{kind = "button", text = "Name", right = r.name, on = function() R.ask("Name of the ride", r.name, function(t) if t ~= "" then r.name = t:sub(1, 40) R.save() end end, "rides/" .. i) end}
    P:row{kind = "button", text = "Delete this ride", danger = true, confirm = "Delete this ride?", on = function() table.remove(list, i) R.save() R.open("rides") end}
  end
  return M
end
