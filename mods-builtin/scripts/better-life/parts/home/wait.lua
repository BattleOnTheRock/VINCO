-- Waiting: one key, a small window, and the clock runs on fast in front of your eyes until the hour you chose. Part of Home and sleep
-- (VINCO, PolyForm Noncommercial 1.0.0). You stay as you are: standing, on a bench, in a parked car.
-- It is not sleep. The clock goes the same way as there (passTime of main.lua), but in steps of a few minutes, so that every other mod
-- counts them as time you lived through: hunger and tiredness go on, rent, bills and instalments come on their days. What asks for real
-- time of play (a day's rent, interest) still asks for it, and a business hears "waiting" and counts the hours like hours slept.
-- The same key, a step away, danger, a job, a mission or a hurt end it at once, and the clock stays where it is then.
-- H: passTime(minutes), passed(minutes) (the hours awake), fighting(ped), cell(), busy(), hold(on), cfg() -> the settings of the Sleep page
return function(vh, S, H)
  local M = {}
  local run                                        -- {left, all, rate, owe, at, clock, told, looked, p, life, till}
  local screen, up = nil, false                    -- the window, and whether it is open
  local lent = -1e9                                -- when a mode of its own (Outbreak) last said that the clock is its own
  local dates = {}                                 -- "from|id" -> {title, minute, place, part}
  local STEP, FASTEST = 8, 40                      -- minutes at once at the most (Needs believes 30 in a quarter of a second), and in a second
  local HOURS = {{"15 minutes", 15}, {"1 hour", 60}, {"3 hours", 180}, {"6 hours", 360}}
  local UNTIL = {{"Until morning", 7}, {"Until noon", 12}, {"Until evening", 20}, {"Until midnight", 0}}

  local function n(name, ...) return vh.native(name, ...) end
  local function ofDay() return (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0) end
  local function clock(m) m = m % 1440 return string.format("%02d:%02d", m // 60, m % 60) end
  function M.rate(minutes) return math.max(5, math.min(FASTEST, minutes / 6)) end      -- about six seconds, longer for a long time

  -- Why not now, in words; nil: nothing is in the way. `near`: also ask for somebody who fights you, which looks at everybody around.
  function M.why(near)
    local no = S.whyNot()
    if no then return no end
    local me, held = S.me(), S.engaged()
    if held == "custody" or H.cell() then return "Not while the police hold you" end
    if held == "hospital" then return "Not while you are in hospital" end
    if held == "work" then return "Not while a job runs" end
    if vh.ticks() - lent < 10000 then return "Not now: another mode has the clock" end
    local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    if car then
      if (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 1.0 then return "Stop the vehicle first" end
      if n("ENTITY::IS_ENTITY_IN_AIR", car) then return "Not in the air" end
    else
      if n("PED::IS_PED_SWIMMING", me) then return "Not in the water" end
      if n("ENTITY::IS_ENTITY_IN_AIR", me) or n("PED::IS_PED_FALLING", me) then return "Not in the air" end
    end
    if n("PED::IS_PED_SHOOTING", me) or n("PED::IS_PED_IN_MELEE_COMBAT", me) or near and H.fighting(me) then return "Not in a fight" end
  end

  -- ---------------------------------------------------------------- the clock runs
  local function finish(words)
    local r = run
    if not r then return end
    run = nil
    vh.cancel(r.timer)
    vh.task_line("wait")
    H.hold(false)
    vh.emit("waiting", {from = "home", on = false, left = r.left})
    if words then vh.notify(words) end
  end
  function M.stop(why)                             -- before its time
    if run then finish(why == nil and "Stopped waiting, it is " .. clock(ofDay()) or why ~= false and string.format("Stopped waiting at %s: %s", clock(ofDay()), why) or nil) end
  end
  local function tick()
    local r, now = run, vh.ticks()
    if not r then return end
    if vh.paused() then r.at = now return end
    local near = now - r.looked >= 500
    if near then r.looked = now end
    local why = M.why(near)
    if why then return M.stop(why) end
    local me = S.me()
    local p, life = S.pos(me), n("ENTITY::GET_ENTITY_HEALTH", me) or 0
    if life < r.life then return M.stop("you were hurt") end
    if (p.x - r.p.x) ^ 2 + (p.y - r.p.y) ^ 2 + (p.z - r.p.z) ^ 2 > 4 then return M.stop() end      -- two metres: you walked on
    r.life = life
    local is = ofDay()
    local went = (is - r.clock) % 1440              -- the game's own minutes since the last look
    if went > 30 then return M.stop("something else has set the clock") end
    r.left = r.left - went
    r.owe = math.min(STEP, r.owe + r.rate * math.min(now - r.at, 250) / 1000)      -- a hitch is not made up for
    r.at = now
    local step = math.min(math.floor(r.owe), r.left)
    if step >= 1 then
      H.passTime(step)
      r.owe, r.left = r.owe - step, r.left - step
    end
    r.clock = ofDay()
    if went + math.max(0, step) > 0 then H.passed(went + math.max(0, step)) end
    if r.left <= 0 then return finish("You waited, it is " .. clock(r.clock)) end
    if now - r.told >= 1000 then r.told = now vh.emit("waiting", {from = "home", on = true, left = r.left}) end
    vh.task_line("wait", {left = "Waiting", mid = clock(r.clock), right = "until " .. clock(r.till), progress = 1 - r.left / r.all})
  end
  function M.start(minutes)                        -- -> true; or false and why
    minutes = math.floor(minutes)
    if run or H.busy() then return false, "Not just now" end
    if minutes < 1 or minutes > 1440 then return false, "Not just now" end
    local why = M.why(true)
    if why then return false, why end
    local me, now = S.me(), vh.ticks()
    local is, at = ofDay(), S.pos(me)
    run = {left = minutes, all = minutes, rate = M.rate(minutes), owe = 0, at = now, clock = is, told = now, looked = now, p = {x = at.x, y = at.y, z = at.z}, life = n("ENTITY::GET_ENTITY_HEALTH", me) or 0, till = is + minutes}
    H.hold(true)
    vh.emit("waiting", {from = "home", on = true, left = minutes})
    run.timer = vh.every(100, tick)
    vh.notify("Waiting until " .. clock(is + minutes) .. ". Press the key again or walk away to stop")
    return true
  end
  function M.running() return run ~= nil end
  function M.till() return run and clock(run.till) end

  -- ---------------------------------------------------------------- dates of the mods
  local function partOn(id) return vh.better and vh.better.running and vh.better.running(id) == true end
  vh.on("date_add", function(_, v)
    if type(v) ~= "table" or type(v.title) ~= "string" or v.title == "" then return end
    local day, hour = math.tointeger(v.day), tonumber(v.hour)
    if not day or not hour or hour < 0 or hour > 24 then return end
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and {x = v.at.x, y = v.at.y} or nil
    dates[tostring(v.from) .. "|" .. tostring(v.id)] = {title = v.title, minute = day * 1440 + math.floor(hour * 60 + 0.5), place = at, from = v.from, part = partOn(v.from) or nil}
  end)
  vh.on("date_drop", function(_, v) if type(v) == "table" then dates[tostring(v.from) .. "|" .. tostring(v.id)] = nil end end)
  function M.date()                                -- the next one -> {title, minutes, early}; early: an hour before it, for the way there
    local now, best = S.minute(), nil
    for k, d in pairs(dates) do
      if d.minute < now - 1440 then dates[k] = nil
      elseif d.minute > now and (not d.part or partOn(d.from)) and (not best or d.minute < best.minute) then best = d end
    end
    if not best then return end
    local me = S.me()
    local p = me and best.place and S.pos(me)
    local early = p and (p.x - best.place.x) ^ 2 + (p.y - best.place.y) ^ 2 > 10000 or false
    return {title = best.title, minutes = best.minute - now - (early and 60 or 0), early = early}
  end

  -- ---------------------------------------------------------------- the window, and the same page on the phone
  local function page(phone)
    local is, why = ofDay(), M.why(true)
    local p = {title = "Wait", sub = "It is " .. clock(is) .. ". You stay where you are"}
    if run then
      p[1] = {kind = "bar", text = "Waiting until " .. clock(run.till), right = clock(is), value = 1 - run.left / run.all}
      p[2] = {kind = "button", text = "Stop waiting", on = function() M.stop() end}
      return p
    end
    local function add(text, minutes, sub)
      local no = why or minutes < 1 and "It is almost time" or minutes > 1440 and "More than a day away" or nil
      p[#p + 1] = {text = text, sub = sub, right = clock(is + minutes), why = no, on = function()
        local ok, reason = M.start(minutes)
        if not ok then
          if phone then vh.notify("Wait: " .. reason) end
          return false, reason
        end
        if not phone and screen then vh.screen_close(screen) end
      end}
    end
    if why then p[#p + 1] = {kind = "text", tone = "warn", text = why} end
    local d = M.date()                           -- first: it is the one you may not know of
    if d then add(d.early and "Until an hour before the next date" or "Until the next date", d.minutes, d.title) end
    for _, t in ipairs(HOURS) do add(t[1], t[2]) end
    for _, t in ipairs(UNTIL) do
      local left = (t[2] * 60 - is) % 1440
      if left == 0 then left = 1440 end
      add(t[1], left)
    end
    return p
  end
  M.page = page
  function M.open()
    local why = H.busy() and "Not just now" or M.why(true)
    if why then return vh.notify("Wait: " .. why) end
    vh.emit("date_ask", {})
    screen = screen or vh.screen{id = "wait", name = "Wait", look = "machine", window = "card", icon = "cup", view = function() return page(false) end, on_close = function() up = false end}
    local ok, no = false, "Not just now"
    if screen then ok, no = vh.screen_open(screen) end
    up = ok == true
    if not up then vh.notify("Wait: " .. tostring(no or "Not just now")) end
  end
  function M.key()                                 -- the key and the row: open, close, or stop
    if run then return M.stop() end
    if up and screen then up = false return vh.screen_close(screen) end
    M.open()
  end
  function M.app(on)                               -- "Wait" among the apps of the phone
    if not vh.has("phone_app") then return end
    if on then vh.phone_app{id = "wait", name = "Wait", icon = "cup", colour = 0x5B5F8A, view = function() return page(true) end}
    else vh.phone_remove("wait") end
  end

  vh.on("mode_on", function(_, v) if type(v) == "table" then lent = v.on == true and vh.ticks() or -1e9 end end)
  for _, e in ipairs({"player_spawned", "player_died", "own_arrest"}) do vh.on(e, function() M.stop(false) end) end
  vh.on_stop(function() M.stop(false) end)
  vh.after(5000, function() vh.emit("date_ask", {}) end)
  return M
end
