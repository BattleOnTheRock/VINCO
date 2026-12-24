-- Chaos, the storm evening: three to five disasters with pauses between them, each announced. A number makes the evening: the same
-- number brings the same ones again, in the same order, just as strong and as long. Points for each minute you live through it, half
-- of them while you and your car are left alone. Afterwards there is something to do: people who are hurt are reported to whoever looks
-- after them ("hospital_ask": City jobs, Hospital), and it is in the news.
return function(vh, S, H)                          -- H: start(plan), stop(), running(), cfg(), log(...), names
  local M = {}
  local WARN = 8000                                -- so long before each it is announced
  local ev                                         -- {number, list, i, phase = "pause"/"event", till, warned, since, survived}
  local best = vh.store.get("evening", {})
  best = {points = tonumber(best.points) or 0, number = tonumber(best.number) or 0}

  function M.plan(number)                          -- the events of an evening, out of its number alone
    local x = number * 7919 + 17
    local function roll(k) x = (x * 1103515245 + 12345) % 2147483648; return (x // 65536) % k + 1 end
    local list, last = {}, 0
    for i = 1, 2 + roll(3) do
      local kind = roll(4)
      if kind == last then kind = kind % 4 + 1 end      -- never the same twice in a row
      last = kind
      list[i] = {kind = kind, power = roll(3), seconds = 15 + roll(4) * 5, turn = (roll(8) - 1) * math.pi / 4, away = 30 + roll(5) * 10, pause = 10 + roll(4) * 5}
    end
    return list
  end
  local function points() return ev and math.floor((ev.survived / 60000 * 100 + (ev.i - 1) * 50) * (H.cfg().me and 1 or 0.5)) or 0 end
  M.points = points
  function M.running() return ev end
  function M.best() return best end

  local function after()                           -- what is left to do: at most two who are hurt, reported
    local told, me = 0, S.me()
    for _, p in ipairs(vh.nearby_people(100, 24)) do
      if told < 2 and p ~= me and S.alive(p) and not (vh.has("story_person") and vh.story_person(p)) then
        local health, most = vh.native("ENTITY::GET_ENTITY_HEALTH", p), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
        if most > 0 and health < most * 0.8 then
          told = told + 1
          local at = S.pos(p)
          vh.emit("hospital_ask", {id = "chaos" .. vh.ticks() .. told, from = "chaos", who = "person", ped = tostring(p), hurt = math.floor(100 - health / most * 100), at = {x = at.x, y = at.y, z = at.z}})
        end
      end
    end
    H.log("reported as hurt: %d", told)
    S.news("A wild storm evening: whole streets are being cleared up", {kind = "weather", big = true})
    return told
  end
  function M.finish(why)                           -- "done", "died", "stopped", "mission", "loaded"
    if not ev then return end
    if ev.phase == "event" and why == "done" then ev.i = ev.i + 1 end
    local got, number, hurt = points(), ev.number, 0
    local reached = ev.i - 1
    if why == "done" then hurt = after() end
    ev = nil
    H.stop()
    vh.task_line("chaos")
    H.log("storm evening %d: %s, %d events, %d points", number, why, reached, got)
    if why == "loaded" or why == "off" then return end
    local record = got > best.points
    if record then best = {points = got, number = number}; vh.store.set("evening", best) end
    vh.note{kind = record and "receipt" or "info", title = "Storm evening", amount = record and "Best mark" or nil, seconds = 12,
      text = string.format(why == "done" and "You are through it. Points: %d." or why == "died" and "It got you. Points: %d." or "It is over early. Points: %d.", got)}
    if hurt > 0 then vh.after(4000, function() vh.notify("Chaos: people are hurt. City jobs has something to do") end) end
  end
  function M.start(number)
    if ev then return vh.notify("Chaos: a storm evening is running already") end
    if H.running() then H.stop() end
    ev = {number = number, list = M.plan(number), i = 1, phase = "pause", till = vh.ticks() + WARN + 2000, since = vh.ticks(), survived = 0, last = vh.ticks()}
    H.log("storm evening %d: %d events", number, #ev.list)
    vh.notify("Chaos: storm evening " .. number .. ", " .. #ev.list .. " events")
  end
  function M.tick(now)                             -- twice a second
    if not ev then return end
    ev.survived = ev.survived + math.min(2000, now - ev.last)
    ev.last = now
    local e = ev.list[ev.i]
    if ev.phase == "pause" then
      if not ev.warned and ev.till - now <= WARN then
        ev.warned = true
        vh.notify("Chaos: " .. H.names[e.kind] .. " in a few seconds")
      end
      if now >= ev.till then
        ev.phase, ev.warned = "event", nil
        if not H.start(e) then return M.finish("mission") end
        ev.till = now + e.seconds * 1000
      end
    elseif not H.running() then                    -- this one is over
      if ev.i >= #ev.list then return M.finish("done") end
      ev.i, ev.phase, ev.till = ev.i + 1, "pause", now + e.pause * 1000
    end
    local left = math.max(0, ev.till - now) // 1000
    vh.task_line("chaos", {left = "Storm evening " .. ev.number, mid = string.format("%d of %d", ev.i, #ev.list), right = string.format("%d:%02d", left // 60, left % 60)})
  end
  return M
end
