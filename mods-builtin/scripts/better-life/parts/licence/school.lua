-- The driving school: ten questions out of the rules, single lessons, and a test drive with an examiner in the passenger seat.
--   D.theory(class), D.pick(answer), D.ask()      the questions; the phone and the panels show the same ones
--   D.start(class, "test") or D.start(class, "lesson", task), D.stop()
-- A test is a row of small tasks. Everything counted is read from the game: the way driven, the speed, the road's own limit, and
-- the game's counters for red lights, the pavement, the wrong side and what was hit. Seen in the game: nothing of it yet.

return function(vh, S, H)
  local n, log, cfg, W = H.n, H.log, H.cfg, H.W
  local D = {}
  local DATA = load(vh.read_file("questions.lua"), "=questions")()
  D.book = load(vh.read_file("book.lua"), "=book")()
  local FLIGHT = load(vh.read_file("flight.lua"), "=flight")()(vh)
  DATA.pilot = FLIGHT.questions
  D.DRAWN, D.NEED, D.MOST = 10, 8, 3              -- questions, right ones, mistakes that end a test
  local COURSE, COURSE_NEED = 5, 4

  local function shuffle(t) for i = #t, 2, -1 do local j = math.random(i); t[i], t[j] = t[j], t[i] end return t end
  function D.count() return #DATA.all end

  -- ---------------------------------------------------------------- the questions
  local quiz                                      -- {kind = "theory", "course" or "practice", class, list, at, right}
  local result                                    -- of the last one: {kind, class, right, total, ok, wrong = {{q, answer, why}}}
  local function draw(count, class)
    local pool, out = {}, {}
    for i, q in ipairs(class == "pilot" and DATA.pilot or DATA.all) do pool[i] = q end      -- up there no rule of the road counts
    for _, q in ipairs(class ~= "pilot" and DATA[class] or {}) do out[#out + 1] = q end
    while #out < count and #pool > 0 do out[#out + 1] = table.remove(pool, math.random(#pool)) end
    shuffle(out)
    for i, q in ipairs(out) do out[i] = {q = q, order = shuffle({1, 2, 3})} end
    return out
  end
  function D.quiz() return quiz end
  function D.result() return result end
  function D.theoryWhy(class)                     -- why the theory cannot be taken now, or nil
    local my = H.my()
    if not my or not my.mode then return "First choose: have one, or earn it" end
    if H.status(class) == "valid" then return "You have this licence" end
    if quiz and quiz.kind ~= "practice" then return "One thing after the other" end
    if my.theory[class] then return "You have passed it" end
  end
  function D.theory(class)
    local why = D.theoryWhy(class)
    if why then return false, why end
    local my = H.my()
    if not my.sat[class] then                     -- paid: the ten questions are owed until they were answered or given up, also after a load
      if not H.pay(H.PRICE.theory, "theory test") then return false end
      my.sat[class] = true
      H.save()
    end
    result, quiz = nil, {kind = "theory", class = class, list = draw(D.DRAWN, class), at = 1, right = 0, need = D.NEED}
    return true
  end
  function D.course() result, quiz = nil, {kind = "course", list = draw(COURSE), at = 1, right = 0, need = COURSE_NEED} end
  function D.practice(class)                           -- one question after the other, free of charge, each explained at once
    if quiz and quiz.kind ~= "practice" then return end
    quiz = {kind = "practice", class = class, list = draw(1, class), at = 1, right = 0, need = 1}
  end
  function D.quit()
    if not quiz then return end
    if quiz.kind ~= "practice" then vh.notify("Driving school: broken off, that one is lost") end
    if quiz.kind == "theory" and H.my() and H.my().sat[quiz.class] then H.my().sat[quiz.class] = nil; H.save() end      -- given up is given up
    if quiz.panel then W.close(quiz.panel) end
    quiz = nil
  end
  local function finish()
    local z, wrong = quiz, {}
    quiz = nil
    for _, e in ipairs(z.list) do
      if e.given ~= 1 then wrong[#wrong + 1] = {q = e.q.q, answer = e.q[1][1], why = e.q.why} end
    end
    local ok = z.right >= z.need
    result = {kind = z.kind, class = z.class, right = z.right, total = #z.list, ok = ok, wrong = wrong}
    log("%s %s: %d of %d right, %s", z.kind, z.class or "", z.right, #z.list, ok and "passed" or "failed")
    if z.kind == "course" then H.courseDone(ok) else H.theoryDone(z.class, ok) end
  end
  local pickedAt = -1e9
  function D.pick(i)                              -- the answer that stands at place i
    local e = quiz and quiz.list[quiz.at]
    if not e or not e.order[i] or e.given or vh.ticks() - pickedAt < 300 then return end      -- 300 ms: the same key press once more
    pickedAt = vh.ticks()
    e.given = e.order[i]
    if e.given == 1 then quiz.right = quiz.right + 1 end
    if quiz.kind == "practice" then return end
    quiz.at = quiz.at + 1
    if quiz.at > #quiz.list then finish() end
  end
  local TITLE = {theory = "Theory test", course = "Driving course", practice = "Practice question"}
  function D.quizTitle() return quiz and (quiz.kind == "practice" and TITLE.practice or string.format("%s, question %d of %d", TITLE[quiz.kind], quiz.at, #quiz.list)) end
  -- The same questions as windows, for whoever plays without the phone.
  local function explain(list, i)                 -- what was wrong, one after the other
    local w = list[i]
    if not w then return end
    W.decide{title = "What would have been right", window = {icon = "card", sub = #list > 1 and i .. " of " .. #list or nil, facts = {{w.q, sub = w.answer, tone = "good"}, w.why}, says = false, note = false}, text = w.answer .. ". " .. w.why, note = w.q, confirm = "Next", cancel = "Enough", seconds = 60,
      on_answer = function(id) if id then vh.after(50, function() explain(list, i + 1) end) end end}
  end
  function D.ask()
    if not quiz or quiz.panel then return end
    local z = quiz
    local e, options = z.list[z.at], {}
    for i, a in ipairs(e.order) do options[i] = {id = tostring(i), text = e.q[1][a]} end
    -- The question, how far you are and how many were right. Which one was wrong stands at the end, as on the phone.
    local facts = {{kind = "text", text = e.q.q}}
    if z.kind ~= "practice" then facts[2] = {kind = "bar", text = string.format("Question %d of %d", z.at, #z.list), right = string.format("Right: %d", z.right), value = (z.at - 1) / #z.list} end
    z.panel = W.decide{title = D.quizTitle(), window = {title = TITLE[z.kind], sub = z.kind ~= "practice" and string.format("Right ones you need: %d", z.need) or nil, icon = "card", facts = facts, says = false}, text = e.q.q, options = options, confirm = "That is my answer", cancel = "Later", on_answer = function(id)
      z.panel = nil
      if quiz ~= z then return end
      if not id then return vh.notify("Driving school: the questions wait for you, here and on your phone") end
      pickedAt = -1e9
      D.pick(tonumber(id))
      vh.after(50, function() if quiz == z then D.ask() elseif result and #result.wrong > 0 then explain(result.wrong, 1) end end)
    end}
    if not z.panel then vh.notify("Driving school: the questions are on your phone") end
  end

  -- ---------------------------------------------------------------- reading the road
  local LIMIT = "_UNNAMED::_0x0E2EAF351DD42328"   -- the road's own limit in m/s, below 0 where it has none (as in Traffic rules)
  local COUNTERS = {                              -- ms since it last happened; how long it has to last; fatal: the test is over
    {id = "red", name = "PLAYER::_0x1AD78A0216DC5A93", text = "That was a red light", lasts = 0},
    {id = "pavement", name = "PLAYER::_0x67F00F0822E9711A", text = "You are on the pavement", lasts = 2000},
    {id = "wrongway", name = "PLAYER::_0x7BEA0023BBB4007C", text = "You are driving against the traffic", lasts = 3000},
    {id = "hitcar", name = "PLAYER::_0x344BA8917949F47F", text = "You have hit another car", lasts = 0},
    {id = "hitped", name = "PLAYER::_0xA165B007F6008060", text = "You have hit somebody", lasts = 0, fatal = true},
  }
  local function number(name, ...) local ok, v = pcall(n, name, ...); return ok and type(v) == "number" and v or nil end
  local function headingOf(v) return n("ENTITY::GET_ENTITY_HEADING", v) or 0 end
  local function turned(a, b) return math.abs((a - b + math.pi) % (2 * math.pi) - math.pi) end      -- radians, 0 to pi
  function D.metres(m)
    if vh.units() == "imperial" then return m < 300 and string.format("%d yd", math.floor(m * 1.0936 + 0.5)) or string.format("%.1f mi", m / 1609.344) end
    return m < 1000 and string.format("%d m", math.floor(m + 0.5)) or string.format("%.1f km", m / 1000)
  end
  function D.speed(v) return vh.units() == "imperial" and string.format("%d mph", math.floor(v * 2.23694 + 0.5)) or string.format("%d kph", math.floor(v * 3.6 + 0.5)) end

  -- The next point of the road, about 90 m on in the direction h, straight on before to the side. There has to be road half way, too:
  -- else the two points belong to different roads with houses or water between them.
  local function nextPoint(p, h)
    for _, turn in ipairs({0, 25, -25, 60, -60, 95, -95}) do
      local a = h + math.rad(turn)
      local probe = {x = p.x - math.sin(a) * 90, y = p.y + math.cos(a) * 90, z = p.z}
      local r, deg = vh.road_near(probe)
      if r and S.far(r, probe) < 35 and S.far(r, p) > 45 and math.abs(r.z - p.z) < 15 then
        local half = {x = (p.x + r.x) / 2, y = (p.y + r.y) / 2, z = (p.z + r.z) / 2}
        local m = vh.road_near(half)
        if m and S.far(m, half) < 25 then return r, math.atan(-(r.x - p.x), r.y - p.y), math.rad(deg or 0) end
      end
    end
  end
  local function ahead(car, metres)               -- a place on the road ahead: {x, y, z}, its direction as you come to it, the way there
    if not vh.has("road_near") then return nil end
    local p, h, gone, dir = S.pos(car), headingOf(car), 0, nil
    while gone < metres do
      local r, way, along = nextPoint(p, h)
      if not r then break end
      gone, dir = gone + S.far(p, r), turned(along, way) > math.pi / 2 and along + math.pi or along
      p, h = r, way
      vh.wait(20)                                 -- up to 14 questions to the game for each point: one point a tick
    end
    if not dir or gone < metres * 0.5 then return nil end
    return {x = p.x, y = p.y, z = p.z}, dir, gone
  end
  local function aside(p, dir, by) return {x = p.x + math.cos(dir) * by, y = p.y + math.sin(dir) * by, z = p.z} end      -- to the right

  -- ---------------------------------------------------------------- the tasks
  -- make(r) answers the task or nil when there is no room for it here; tick(r, t, s) answers "done", or "missed" and why.
  -- s: {speed, dt, pos, heading, far (to t.at)}. t.say: the words in the middle of the line; t.right: what stands on the right.
  local BOX = {car = {4.0, 7.5}, heavy = {5.0, 17.0}}
  local TASKS = {
    limit = {name = "Keep to the limit", make = function(r) return {say = "Drive on and keep to the limit", way = 0, metres = 500, time = 150} end,
      tick = function(_, t, s)
        t.way = t.way + s.speed * s.dt
        t.right, t.progress = D.metres(math.max(0, t.metres - t.way)), math.min(1, t.way / t.metres)
        return t.way >= t.metres and "done"
      end},
    stop = {name = "Stop and wait", make = function(r)
        local at, dir = ahead(r.car, 180)
        return at and {say = "Stop at the arrow and wait", at = at, dir = dir, held = 0, time = 120}
      end, tick = function(_, t, s)
        if s.far < 12 and s.speed < 0.5 then t.held = t.held + s.dt else t.held = 0 end
        t.say = t.held > 0 and "Wait" or "Stop at the arrow and wait"
        t.right, t.progress = t.held > 0 and string.format("%d s", math.max(0, math.ceil(3 - t.held))) or D.metres(s.far), nil
        return t.held >= 3 and "done"
      end},
    turn = {name = "Turn round", make = function(r) return {say = "Turn round when the road is clear", from = headingOf(r.car), time = 75} end,
      tick = function(_, t, s) return turned(s.heading, t.from) > math.rad(150) and s.speed > 2 and "done" end},
    brake = {name = "Brake smoothly", make = function(r) return {say = "Speed up to " .. D.speed(r.class == "heavy" and 10 or 12.5), want = r.class == "heavy" and 10 or 12.5, time = 90} end,
      tick = function(_, t, s)
        if not t.ready then
          t.right, t.progress = D.speed(s.speed), math.min(1, s.speed / t.want)
          if s.speed >= t.want then t.ready, t.say, t.right, t.progress = true, "Now brake smoothly until you stand", nil, nil end
          return
        end
        if t.braking or s.speed < t.want - 1 then t.braking = (t.braking or 0) + s.dt end
        t.hardest = math.max(t.hardest or 0, s.brake)
        if s.speed < 0.5 then                     -- over the whole way: whoever brakes with a key does it in short presses
          local mean = (t.want - 1) / math.max(0.25, t.braking or 0)
          log("braking: %.1f s, %.1f m/s2 on average, %.1f at the hardest", t.braking or 0, mean, t.hardest)
          if mean > 7 then return "missed", "You braked too hard" end
          return "done"
        end
        if (t.braking or 0) > 10 then return "missed", "That took too long to stop" end
      end},
    drive = {name = "Be there in time", make = function(r)
        local at, dir, way = ahead(r.car, 700)
        return at and {say = "Drive to the arrow", at = at, dir = dir, time = math.floor(35 + way / 8), clock = true}
      end, tick = function(_, _, s) return s.far < 15 and "done" end},
    park = {name = "Park in the box", make = function(r)
        local at, dir = ahead(r.car, 110)
        local box = BOX[r.class] or BOX.car
        return at and {say = "Park in the box, along the road", at = aside(at, dir, 3.5), dir = dir, box = box, held = 0, time = 120}
      end, tick = function(_, t, s)
        local dx, dy = s.pos.x - t.at.x, s.pos.y - t.at.y
        local along, side = -math.sin(t.dir) * dx + math.cos(t.dir) * dy, math.cos(t.dir) * dx + math.sin(t.dir) * dy
        local off = turned(s.heading, t.dir)
        off = math.min(off, math.pi - off)        -- backwards is parked, too
        t.inside = math.abs(along) < 2.2 and math.abs(side) < 1.3 and off < math.rad(15)
        t.held = t.inside and s.speed < 0.3 and t.held + s.dt or 0
        t.right = t.inside and "Now stand still" or D.metres(s.far)
        return t.held >= 1.5 and "done"
      end},
    water = {name = "On the water", make = function() return {say = "Cover the distance without a crash", way = 0, metres = 1200, time = 150, clock = true} end, tick = function(_, t, s)
        t.way = t.way + s.speed * s.dt
        t.progress = math.min(1, t.way / t.metres)
        return t.way >= t.metres and "done"
      end},
  }
  D.TASKS = TASKS
  D.PLAN = {car = {"limit", "stop", "turn", "brake", "drive", "park"}, bike = {"limit", "stop", "turn", "brake", "drive"}, heavy = {"limit", "stop", "brake", "drive", "park"}, boat = {"water"}, pilot = FLIGHT.PLAN}
  for id, t in pairs(FLIGHT.TASKS) do TASKS[id] = t end

  -- ---------------------------------------------------------------- a test or a lesson
  local run                                       -- {kind, class, car, plan, i, task, wrong = {}, sheet = {}, way, since, seat}
  function D.run() return run end
  function D.learning(v) return run ~= nil and v ~= nil and run.car == v end
  local SIT = {bike = "Sit on a motorcycle first", heavy = "Sit in a lorry or a bus first", boat = "Sit in a boat first", pilot = "Sit in an aircraft first"}
  function D.why(class, kind)                     -- why it cannot start now, or nil
    local my = H.my()
    if not my or not my.mode then return "First choose: have one, or earn it" end
    if run then return "One thing after the other" end
    if not S.me() then return "One moment ..." end
    if vh.has("mission") and vh.mission() ~= false then return "Not during a mission" end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) > 0 then return "Not while the police are after you" end
    if kind == "test" then
      if H.heldFor(class) > 0 then return string.format("Suspended for %d more days", H.heldFor(class)) end
      if H.status(class) == "valid" then return "You have this licence" end
      if my.lic[class] then return "Renew it, there is no test for that" end
      if H.THEORY[class] and not my.theory[class] then return "Pass the theory first" end
    end
    local v, need = H.wheel()
    if class == "pilot" and v and need ~= "boat" and need ~= "bike" then return FLIGHT.why(v) end      -- the game does not say what flies: the way in the air tells it
    if not v or need ~= class then return SIT[class] or "Sit at the wheel of a car first" end
    if n("ENTITY::GET_ENTITY_SPEED", v) > 1.5 and class ~= "boat" and class ~= "pilot" then return "Stand still first" end
  end

  local function clearMark(r)
    if r.mark then vh.marker_remove(r.mark); r.mark = nil; vh.emit("guide_off", {from = "licence"}) end
  end
  local function farewell(r)                      -- the examiner gets out once the car stands
    local q, since, timer = r.seat, vh.ticks(), nil
    if not q or q.over then return end
    timer = vh.every(500, function()
      if q.over or not S.there(q.ped) then return vh.cancel(timer) end
      if S.there(r.car) and n("ENTITY::GET_ENTITY_SPEED", r.car) > 1 and vh.ticks() - since < 60000 then return end
      vh.cancel(timer)
      S.leave(q, "done")
    end)
  end
  local function over(ok, why, broken)            -- broken: it ended through no fault of the player, the next one is free
    local r = run
    if not r then return end
    run = nil
    vh.cancel(r.timer)
    vh.task_line("licence")
    clearMark(r)
    farewell(r)
    log("%s %s over: %s, %s; %d mistakes, %d m in %d s", r.class, r.kind, broken and "broken off" or ok and "passed" or "failed", why or "-", #r.wrong, r.way // 1, (vh.ticks() - r.since) // 1000)
    H.driveDone(r, ok, why, broken)
  end
  local function mistake(r, text)
    r.wrong[#r.wrong + 1] = text
    vh.note{kind = "alarm", title = r.kind == "test" and string.format("Mistake %d of %d", #r.wrong, D.MOST) or "Mistake", text = text, seconds = 6}
    log("mistake: %s", text)
    if r.kind == "test" and #r.wrong >= D.MOST then over(false, "Three mistakes") end
  end
  local function nextTask(r)                      -- from a timer: it looks for places on the road
    clearMark(r)
    r.task, r.i = nil, r.i + 1
    local id = r.plan[r.i]
    if not id then return over(true, r.kind == "test" and (r.class == "pilot" and "Well flown" or "Well driven") or "The lesson is over") end
    r.making = true
    local t = TASKS[id].make(r)
    if run ~= r then return end                   -- over while it was looking
    r.making = nil
    if not t then                                 -- no road for it here
      r.left = r.left + 1
      log("no room for %s here", id)
      if r.left > 2 or #r.plan == 1 then return over(nil, "There are too few roads here", true) end
      return nextTask(r)
    end
    t.id, t.till = id, vh.ticks() + t.time * 1000
    r.task = t
    if t.at then
      r.mark = vh.marker_add(t.at, "objective")
      vh.emit("guide_to", {from = "licence", name = TASKS[id].name, x = t.at.x, y = t.at.y, z = t.at.z})
    end
    log("task %d of %d: %s", r.i, #r.plan, id)
  end
  local function sheet(r, id, how) r.sheet[#r.sheet + 1] = {TASKS[id].name, how} end
  local lane = load(vh.read_file("lane.lua"), "=lane")()(vh, "licence")
  local function counters(r, now)                 -- a counter has to be quiet once before it is believed
    local player = number("PLAYER::GET_PLAYER_INDEX")
    if not player then return end
    lane.look(r.car, now)
    for _, c in ipairs(COUNTERS) do
      local ago = number(c.name, player)
      if c.id == "wrongway" and ago then           -- the counter alone is not enough: the lane has to say so, too (lane.lua)
        if ago < 0 or ago >= 1000 then lane.calm()
        elseif r.quiet[c.id] and not lane.against(r.car, now) then ago = 1000 end
      end
      if not ago or ago < 0 or ago >= 1000 then r.quiet[c.id], r.seen[c.id] = true, nil
      elseif r.quiet[c.id] then
        r.seen[c.id] = r.seen[c.id] or now
        if r.seen[c.id] > 0 and now - r.seen[c.id] >= c.lasts then
          r.seen[c.id] = -1                       -- named once, until it was quiet again
          if c.fatal then return over(false, c.text) end
          mistake(r, c.text)
          if run ~= r then return end
        end
      end
    end
  end
  local function line(r, now)
    local t, right = r.task, nil
    if not t then return vh.task_line("licence", {left = r.title, mid = r.class == "pilot" and "Fly on calmly" or "Drive on calmly"}) end
    right = t.right or ""
    if t.clock or t.till - now < 20000 then right = string.format("%s%d s", t.at and t.right == nil and D.metres(r.far or 0) .. ", " or right ~= "" and right .. ", " or "", math.max(0, (t.till - now) // 1000)) end
    vh.task_line("licence", {left = #r.plan > 1 and string.format("%s, %d of %d", r.title, r.i, #r.plan) or r.title, mid = t.say, right = right, progress = t.progress, warn = t.till - now < 15000})
  end
  local function tick()                           -- four times a second while a test or a lesson runs
    local r, now, me = run, vh.ticks(), S.me()
    if not r then return end
    if not me or not S.alive(me) or not S.there(r.car) then return over(nil, "The game was loaded, or you were hurt", true) end
    if vh.has("mission") and vh.mission() then return over(nil, "A mission has begun", true) end
    if S.car(me) ~= r.car then return over(false, "You left the vehicle") end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return over(false, "The police are after you") end
    local speed, dt = n("ENTITY::GET_ENTITY_SPEED", r.car) or 0, math.min(1, math.max(0.05, (now - r.at) / 1000))
    local lost = r.speed - speed
    r.at, r.speed, r.way = now, speed, r.way + speed * dt
    if lost > math.max(4.5, 18 * dt) then         -- no brake does that: 10 m/s2 are a full stop
      log("crash: %.1f m/s lost in %.2f s", lost, dt)
      if r.kind == "test" then return over(false, "That was a crash") end
      mistake(r, "That was a crash")
    end
    if H.ROAD[r.class] then
      local limit = number(LIMIT, r.car, false)
      if limit and limit > 4 and limit < 70 and speed > limit * 1.1 + 1 then
        r.fast = r.fast + dt
        if r.fast >= 3 and not r.fastTold then r.fastTold = true; mistake(r, "Too fast for this road") end
      else r.fast, r.fastTold = 0, nil end
      if run == r and now - r.looked >= 500 then r.looked = now; counters(r, now) end
      if run ~= r then return end
    end
    local t = r.task
    if t then
      local pos = S.pos(r.car)
      r.far = t.at and S.far(pos, t.at) or 0
      local how, why = TASKS[t.id].tick(r, t, {speed = speed, dt = dt, pos = pos, heading = headingOf(r.car), far = r.far, brake = math.max(0, lost / dt)})
      if not how and now >= t.till then how, why = "missed", "Out of time" end
      if how then
        sheet(r, t.id, how == "done")
        clearMark(r)
        r.task = nil
        if how == "done" then vh.note{kind = "receipt", title = "Done", text = TASKS[t.id].name, seconds = 4}
        else
          mistake(r, why)
          if run == r and t.must and r.kind == "test" then return over(false, TASKS[t.id].name .. ": " .. why) end
        end
        if run ~= r then return end
        vh.after(how == "done" and 1500 or 3000, function() if run == r and not r.making then nextTask(r) end end)
      end
    end
    line(r, now)
  end

  local LOOKS = {"s_f_x_aa_officeworkermid_00", "s_m_x_aa_officeworkermid_00", "s_f_x_aa_officeworkercasual_00", "s_m_x_aa_officeworkercasual_00"}
  local function seat(r)                          -- the examiner; without one the line at the top and the notes do it all
    if not cfg.examiner or r.class ~= "car" and r.class ~= "heavy" then return end
    if not n("VEHICLE::IS_VEHICLE_SEAT_FREE", r.car, 0) then return log("the passenger seat is taken") end
    local p, h = S.pos(r.car), headingOf(r.car)
    local q, why = S.person{model = math.random(2) == 1 and LOOKS or {LOOKS[2], LOOKS[1]}, at = aside(p, h, 2.5), heading = h, name = "Examiner"}
    if not q then return log("no examiner: %s", why) end
    r.seat = q
    n("PED::SET_PED_INTO_VEHICLE", q.ped, r.car, 0)
    vh.wait(1200)
    local sits = S.there(q.ped) and S.car(q.ped) == r.car
    log("the examiner sits in the car: %s", tostring(sits))
    if not sits then S.leave(q, "no seat", "now"); r.seat = nil end
  end
  function D.start(class, kind, task)
    local why = D.why(class, kind)
    if why then return false, why end
    local my, v = H.my(), (H.wheel())
    local credit = kind == "test" and class or "lesson"
    local free = my.credit[credit]
    if not free and not H.pay(kind == "test" and H.PRICE[class] or H.PRICE.lesson, kind == "test" and (class == "pilot" and "flight test" or "driving test") or class == "pilot" and "flying lesson" or "driving lesson") then return false end
    if free then my.credit[credit] = nil; H.save() end
    local now = vh.ticks()
    local r = {kind = kind, class = class, car = v, plan = task and (class == "pilot" and FLIGHT.lesson(task) or {task}) or D.PLAN[class], base = S.pos(v), i = 0, left = 0, wrong = {}, sheet = {}, way = 0, since = now, at = now, speed = n("ENTITY::GET_ENTITY_SPEED", v) or 0,
               fast = 0, looked = 0, quiet = {}, seen = {}, title = kind ~= "test" and "Lesson" or class == "pilot" and "Flight test" or "Driving test"}
    run = r
    r.timer = vh.every(250, tick)
    H.tell()
    log("%s %s begins", class, kind)
    vh.after(300, function()
      if run ~= r then return end
      seat(r)
      if run ~= r then return end
      vh.note{kind = "info", title = r.title, text = kind == "test" and (class == "pilot" and "Fly calmly. The third mistake ends it, a crash at once." or "Drive as you always should. The third mistake ends it, a crash at once.") or "Take your time. Nobody fails a lesson.", seconds = 8}
      nextTask(r)
    end)
    return true
  end
  function D.stop() if run then over(false, "You stopped it") end end
  function D.cancel() if run then over(nil, "The game was loaded, or you were hurt", true) end end      -- a load, a new body
  vh.on("stop_state", function(_, v)               -- whether it was a check or your mistake: mistakes were written down already
    if run and type(v) == "table" and v.state == "talk" then over(nil, "An officer has stopped you", true) end
  end)
  function D.halt()                               -- the mod ends: the arrow goes, the fee is not lost
    local r = run
    if not r then return end
    run = nil
    vh.cancel(r.timer)
    vh.task_line("licence")
    clearMark(r)
    if r.seat then S.leave(r.seat, "done") end
    if H.my() then H.my().credit[r.kind == "test" and r.class or "lesson"] = true end
  end
  function D.leave()                              -- somebody else is played from now on: the drive ends as above, the questions wait for nobody
    D.halt()
    if quiz and quiz.panel then W.close(quiz.panel) end
    quiz, result = nil, nil
  end

  -- ---------------------------------------------------------------- the arrow and the box in the world
  vh.on_frame(function()
    local t = run and run.task
    if not t or not t.at or run.far and run.far > 250 then return end
    if not t.box then return vh.draw_arrow3d(t.at.x, t.at.y, t.at.z + 0.1, math.deg(t.dir), {size = 1.4, color = "mint"}) end
    local w, l = t.box[1] / 2, t.box[2] / 2
    local fx, fy, rx, ry = -math.sin(t.dir), math.cos(t.dir), math.cos(t.dir), math.sin(t.dir)
    local colour = t.inside and 0x57D9A3FF or 0xFFC24BFF
    local function dot(a, b)
      local x, y = vh.world_to_screen(t.at.x + fx * a + rx * b, t.at.y + fy * a + ry * b, t.at.z + 0.1)
      if x then vh.draw_rect(x - 0.002, y - 0.003, 0.006, 0.006, colour) end
    end
    for i = 0, 8 do local a = -l + l * i / 4; dot(a, -w); dot(a, w) end
    for i = 1, 3 do local b = -w + w * i / 2; dot(-l, b); dot(l, b) end
  end)
  return D
end
