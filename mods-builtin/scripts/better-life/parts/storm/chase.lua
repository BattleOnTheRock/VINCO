-- Storm season, storm chasing: with a wind meter on the roof towards the worst of it, and away again in time.
--   the worst of it  the game does not say where a storm is strongest, so the place is ours: a point about a kilometre off that moves on
--                    slowly. How strong the wind is, is asked of the game (GET_WIND_SPEED) and only written down
--   measuring        from 600 m on. Nearer is better: from 350 m on three times as much. Under 150 m the wind takes the meter
--   it turns         once in every chase. Then there are 25 seconds to get 450 m away from it
--   pictures         Photo mode ("photo"), or stand still for a moment and use the prompt; three at most
--   afterwards       the weather office pays for numbers and warns the city with them; the television pays more for pictures
-- Only in a storm or its warning, only when you begin it, never in a mission. In a drill nobody pays.

return function(vh, H)
  local S, K = H.S, {}
  local PRICE, FAR, GOOD, NEAR, SAFE = 60, 600, 350, 150, 450
  local run                                      -- {at, way, data, shots, near, turnAt, turned, since, mark, drill}
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function money(v) return "$" .. whole(v) end
  local function length(m) if vh.units and vh.units() == "imperial" then return math.floor(m * 3.28084 / 100 + 0.5) * 100 .. " ft" end return math.floor(m / 10 + 0.5) * 10 .. " m" end
  K.dice = math.random
  function K.on() return run ~= nil end
  function K.meter() return H.st().meter == true end
  local function drop()
    if not run then return end
    if run.mark then vh.marker_remove(run.mark) end
    if run.prompt then vh.note_close(run.prompt) end
    if run.panel then vh.note_close(run.panel) end
    vh.task_line("storm-chase")
  end
  function K.why()                               -- why no chase can begin now, or nil
    local st = H.st()
    if H.cfg().chase == false then return "Storm chasing is switched off" end
    if st.phase ~= "storm" and st.phase ~= "warned" then return "There is no storm to chase" end
    if run then return "You are chasing it already" end
    if H.busy() then return "You are busy" end
    if S.engaged() == "work" then return "First finish the job you are doing" end
    if not S.me() or not S.free() then return "Not now" end
  end
  function K.start()
    local why = K.why()
    if why then return why end
    local here = S.pos(S.me())
    local at = H.around(380, 130)                -- the game knows roads about 400 m around you: it stands further on, where one leads to
    if not at then return "No road leads towards it from here" end
    if not K.meter() then
      local sum = S.cost(PRICE)
      if not vh.cash_take(sum) then return "A wind meter costs " .. money(sum) end
      vh.emit("expense", {from = "storm", what = "A wind meter", sum = sum})
      H.st().meter = true
      H.save()
    end
    local more = (800 + K.dice() * 500) / math.max(1, S.far(here, at))
    at = {x = here.x + (at.x - here.x) * more, y = here.y + (at.y - here.y) * more, z = at.z}
    local a = K.dice() * 2 * math.pi
    run = {at = {x = at.x, y = at.y, z = at.z}, way = {x = math.cos(a), y = math.sin(a)}, data = 0, shots = {}, zone = 0, since = vh.ticks(), last = vh.ticks(), drill = H.drill()}
    run.mark = vh.marker_add(run.at, "objective")
    H.log("chase begins, %d m, wind %s", whole(S.far(here, at)), tostring(vh.native("MISC::GET_WIND_SPEED")))
    vh.note{kind = "info", title = "Storm chasing", text = "The worst of it is marked. Measure from " .. length(FAR) .. " on, stay " .. length(NEAR) .. " away, and turn round when it does.", seconds = 10}
  end
  local function worth(what)                     -- what they pay: the office for numbers, the television for pictures
    local sum = 0
    if what == "office" then sum = run.data * 2.4 for _ in ipairs(run.shots) do sum = sum + 15 end
    else sum = run.data * 1.0 for _, s in ipairs(run.shots) do sum = sum + 40 + 25 * s end end
    return math.min(1500, whole(S.wage(sum)))
  end
  K.worth = worth
  local function sell(what)
    local st, sum = H.st(), worth(what)
    local r = run
    drop()
    run = nil
    if not what or sum < 1 then return end
    local paid = H.pay(sum, what == "office" and "Numbers for the weather office" or "Pictures for the television")      -- refused: it waits, and they have what you sold all the same
    st.chases = whole(st.chases) + 1
    H.save()
    if what == "office" then
      S.deed("storm_data", {points = 2, seen = "witness"})
      S.news("The weather office thanks somebody who measured the storm from close by", {kind = "weather"})
    else S.news("Pictures from the middle of the storm. The office asks everybody to stay at home", {kind = "weather"}) end
    if paid then vh.note{kind = "receipt", title = "Storm chasing", text = what == "office" and "The weather office has your numbers" or "It is on television tonight", amount = money(sum)} end
    vh.emit("diary_line", {from = "storm", text = r.near and "Drove right up to a storm, and got away" or "Chased a storm and measured it"})
    H.log("chase sold to the %s, data %d, %d pictures, $%d", what, whole(r.data), #r.shots, sum)
  end
  function K.finish(why)                         -- the chase is over: who gets it?
    local r = run
    if not r or r.over then return end
    r.over = true
    if r.mark then vh.marker_remove(r.mark) r.mark = nil end
    if r.prompt then vh.note_close(r.prompt) r.prompt = nil end
    vh.task_line("storm-chase")
    H.log("chase ends: %s", why)
    if r.drill or r.data < 5 and #r.shots == 0 then
      drop()
      run = nil
      return vh.notify(r.drill and "The drill is over. In a real storm somebody pays for that" or why .. ". There is nothing to sell")
    end
    r.panel = vh.talk{name = "Storm chasing", text = why .. ". " .. whole(r.data) .. " of 100 measured, " .. #r.shots .. " pictures. Who gets it?", seconds = 90, options = {
      {id = "office", text = "The weather office, they warn people with it", right = money(worth("office"))}, {id = "tv", text = "The television", right = money(worth("tv"))}, {id = "keep", text = "Nobody, that was for me"}}, on_answer = function(id)
      if run ~= r then return end
      r.panel = nil
      if id == "tv" or id == "office" or id == nil then sell(id or "office") else drop() run = nil end      -- no answer: nothing is lost, the office takes it
    end}
    if not r.panel then sell("office") end
  end
  function K.stop() if run then if run.over then return end K.finish("You turned back") end end
  function K.quit() drop() run = nil end         -- a mission, a load, the mod stops: gone without a word
  local function shoot(d)
    if not run or run.over or #run.shots >= 3 or d > FAR then return end
    if run.shotAt and vh.ticks() - run.shotAt < 15000 then return end
    run.shotAt = vh.ticks()
    run.shots[#run.shots + 1] = d < 250 and 3 or d < GOOD and 2 or 1
    vh.notify("A picture of the storm, " .. #run.shots .. " of 3")
  end
  vh.on("photo", function() if run and not run.over and S.me() then shoot(S.far(S.pos(S.me()), run.at)) end end)
  function K.tick(now)                           -- once a second
    local r = run
    if not r or r.over then return end
    local me = S.me()
    if not me or not S.alive(me) or vh.mission and vh.mission() == true then return K.quit() end
    local phase = H.st().phase
    if phase ~= "storm" and phase ~= "warned" then return K.finish("The storm is over") end
    if now - r.since > 1500000 then return K.finish("It has moved on") end
    local passed = math.max(0, math.min(3, (now - r.last) / 1000))
    r.last = now
    local here = S.pos(me)
    local d = S.far(here, r.at)
    if d > 4000 then return K.finish("You are too far away") end
    local way, pace = r.way, 4
    if r.turned and not r.away then              -- it comes to you, as fast as a bicycle
      way, pace = {x = (here.x - r.at.x) / math.max(1, d), y = (here.y - r.at.y) / math.max(1, d)}, 7
    end
    r.at = {x = r.at.x + way.x * pace * passed, y = r.at.y + way.y * pace * passed, z = r.at.z}
    if not r.markAt or now - r.markAt > 10000 then
      r.markAt = now
      if r.mark then vh.marker_remove(r.mark) end
      r.mark = vh.marker_add(r.at, "objective")
    end
    d = S.far(here, r.at)
    if d < FAR then
      r.zone = r.zone + passed
      if phase == "storm" or r.drill then r.data = math.min(100, r.data + passed * (d < GOOD and 1.2 or 0.4)) end
      r.turnAt = r.turnAt or 45 + K.dice() * 45
      if not r.turned and r.zone > r.turnAt then
        r.turned, r.till = now, now + 25000
        vh.note{kind = "alarm", title = "It turns", text = "It comes towards you. " .. length(SAFE) .. " away from it, in 25 seconds.", seconds = 8}
        H.log("chase: it turns, %d m", whole(d))
      end
    end
    if r.till then
      if d >= SAFE then
        r.till, r.away, r.near = nil, true, true
        r.data = math.min(100, r.data + 20)
        vh.notify("Away in time. Those are the best numbers of the day")
      elseif now > r.till then return K.lost("You stayed too long") end
    end
    if d < NEAR and not r.till then
      r.close = (r.close or 0) + passed
      if r.close > 6 then return K.lost("Too near") end
      if not r.said then r.said = true vh.notify("Too near. The meter does not hold that for long") end
    else r.close, r.said = nil, nil end
    local still = (vh.native("ENTITY::GET_ENTITY_SPEED", me) or 0) < 0.6
    if still and d < FAR and #r.shots < 3 and not r.prompt and now - (r.shotAt or -1e9) > 15000 then
      r.prompt = vh.prompt{text = "Take a picture of the storm", at = {x = here.x, y = here.y, z = here.z}, radius = 4, on_use = function()
        if run ~= r then return end
        vh.note_close(r.prompt) r.prompt = nil
        if S.me() then shoot(S.far(S.pos(S.me()), r.at)) end
      end}
    elseif not still and r.prompt then vh.note_close(r.prompt) r.prompt = nil end
    vh.task_line("storm-chase", {left = "Storm chasing", mid = length(d) .. (r.till and ", it comes towards you" or d < NEAR and ", too near" or d < FAR and ", measuring" or ""), right = r.till and math.max(0, math.ceil((r.till - now) / 1000)) .. " s" or whole(r.data) .. " of 100", progress = r.data / 100})
    if r.data >= 100 then return K.finish("The meter is full") end
  end
  function K.lost(why)                           -- the meter is gone, and half of the numbers
    run.data = run.data / 2
    if not run.drill then H.st().meter = nil H.save() end
    vh.emit("calm", {by = -0.15})
    vh.note{kind = "error", title = "Storm chasing", text = why .. ". The wind has taken the meter" .. (run.drill and ", in a real storm" or "") .. ". Half of the numbers were sent already.", seconds = 9}
    K.finish(why)
  end
  return K
end
