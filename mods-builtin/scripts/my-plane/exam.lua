-- The examination of this mod itself: ten questions and a flight. Only for whoever plays without Licence and wallet and without Economy;
-- as soon as one of the two speaks, theirs counts. The questions and the tasks are in flight.lua, the same file as in the driving school.
return function(vh, H)
  local S, n, log, say = H.S, H.n, H.log, H.say
  local F = load(vh.read_file("flight.lua"), "=flight")()(vh)
  local E = {}
  local DRAWN, NEED, FEE_THEORY, FEE_FLIGHT = 10, 8, 20, 400
  local quiz, run, result                        -- {list, at, right, panel}; {car, i, task, base, at, speed, timer}; {right, wrong}
  E.FLIGHT = F

  -- ---------------------------------------------------------------- the questions
  local function shuffle(t) for i = #t, 2, -1 do local j = math.random(i) t[i], t[j] = t[j], t[i] end return t end
  function E.quiz() return quiz end
  function E.run() return run end
  function E.result() return result end
  function E.fee(what) return S.cost(what == "theory" and FEE_THEORY or FEE_FLIGHT) end
  local waits                                    -- the fee that is on its way since the game was loaded: "theory" or "flight"
  function E.paid(what)                          -- the account shows it. It stays yours when the test cannot begin now
    local x, go = H.get().exam, waits == what
    waits = nil
    if what == "theory" then x.asks = true else x.credit = true end
    H.save()
    if go and what == "theory" then E.theory() if E.after then E.after() end elseif go then E.fly() end
  end
  function E.theory()
    if quiz then return true end
    if H.get().exam.theory then say("you have passed the questions") return false end
    local x = H.get().exam
    if not x.asks then                            -- paid first; the questions begin when the money is there
      if H.busy() then say("your last payment is still on its way") return false end
      waits = "theory"
      if not H.pay(E.fee("theory"), "Pilot theory", "fee", {what = "theory"}) then waits = nil return false end
      return quiz ~= nil
    end
    x.asks = nil
    H.save()
    local pool, list = {}, {}
    for i, q in ipairs(F.questions) do pool[i] = q end
    shuffle(pool)
    for i = 1, DRAWN do list[i] = {q = pool[i], order = shuffle({1, 2, 3})} end
    quiz, result = {list = list, at = 1, right = 0}, nil
    return true
  end
  function E.pick(i)                             -- the answer that stands at place i
    local e = quiz and quiz.list[quiz.at]
    if not e or not e.order[i] then return end
    e.given = e.order[i]
    if e.given == 1 then quiz.right = quiz.right + 1 end
    quiz.at = quiz.at + 1
    if quiz.at <= #quiz.list then return end
    local wrong, z = {}, quiz
    for _, x in ipairs(z.list) do if x.given ~= 1 then wrong[#wrong + 1] = {q = x.q.q, answer = x.q[1][1], why = x.q.why} end end
    quiz, result = nil, {right = z.right, total = #z.list, ok = z.right >= NEED, wrong = wrong}
    if result.ok then H.get().exam.theory = S.day() H.save() end
    log("theory: %d of %d right", z.right, #z.list)
    vh.note{kind = result.ok and "receipt" or "alarm", title = result.ok and "Theory test passed" or "Theory test failed", text = string.format("%d of %d right.", z.right, #z.list) .. (result.ok and " Now for the flight test." or " Eight are needed. The app Hangar says what would have been right."), seconds = 8}
  end
  local function ask()                           -- the same questions as panels, for whoever plays without the phone
    local z = quiz
    if not z or z.panel then return end
    local e, options = z.list[z.at], {}
    for i, a in ipairs(e.order) do options[i] = {id = tostring(i), text = e.q[1][a]} end
    z.panel = vh.decide{title = string.format("Theory test, question %d of %d", z.at, #z.list), text = e.q.q, options = options, confirm = "That is my answer", cancel = "Later", on_answer = function(id)
      z.panel = nil
      if quiz ~= z then return end
      if not id then return say("the questions wait for you") end
      E.pick(tonumber(id))
      vh.after(50, function() if quiz == z then ask() end end)
    end}
    if not z.panel then say("the questions are in the app Hangar on your phone") end
  end

  -- ---------------------------------------------------------------- the flight
  local function over(ok, why, free)
    local r = run
    if not r then return end
    run = nil
    vh.cancel(r.timer)
    vh.task_line("exam")
    local x = H.get().exam
    log("flight test: %s, %s", ok and "passed" or "failed", why)
    if ok then x.passed, x.credit = S.day(), nil
    elseif free then x.credit = true end
    H.save()
    vh.note{kind = ok and "receipt" or "alarm", title = ok and "Flight test passed" or free and "Flight test broken off" or "Flight test failed", text = why .. (ok and ". You have your pilot licence." or free and ". The next one is free." or ". You can try again."), seconds = 10}
  end
  function E.why()                               -- why the flight cannot begin now, or nil
    if run then return "The flight test is running" end
    if not H.get().exam.theory then return "Pass the questions first" end
    if not S.free() then
      local p, why = S.me(), H.notNow()
      return why ~= "Not now" and why or p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 and "Not while the police are after you" or "Not now"
    end
    if H.storm() == "on" then return "Nobody is examined in a storm" end
    local p, e = H.world.pilot()
    if not p then return "Sit in the school plane first" end
    return F.why(e)
  end
  local function nextTask(r)
    r.i, r.task = r.i + 1, nil
    local id = F.PLAN[r.i]
    if not id then return over(true, "Well flown") end
    r.task = F.TASKS[id].make(r)
    r.task.id, r.task.till = id, vh.ticks() + r.task.time * 1000
  end
  local function tick()
    local r, me, now = run, S.me(), vh.ticks()
    if not r then return end
    if not me or not S.alive(me) or not S.there(r.car) then return over(false, "You were hurt, or the plane is gone", true) end
    if vh.mission() ~= false then return over(false, "A mission has begun", true) end
    if H.storm() == "on" then return over(false, "A storm has come up", true) end      -- not your fault: the next one is free
    if S.car(me) ~= r.car then return over(false, "You left the plane") end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return over(false, "The police are after you") end
    local speed, dt = n("ENTITY::GET_ENTITY_SPEED", r.car) or 0, math.min(1, math.max(0.05, (now - r.at) / 1000))
    local lost = r.speed - speed
    r.at, r.speed = now, speed
    if lost > math.max(4.5, 18 * dt) then return over(false, "That was a crash") end
    local t = r.task
    if not t then return end
    local how = F.TASKS[t.id].tick(r, t, {speed = speed, dt = dt, pos = S.pos(r.car), heading = n("ENTITY::GET_ENTITY_HEADING", r.car) or 0})
    if not how and now >= t.till then return over(false, F.TASKS[t.id].name .. ": out of time") end
    if how then
      vh.note{kind = "receipt", title = "Done", text = F.TASKS[t.id].name, seconds = 4}
      nextTask(r)
      t = run and run.task
      if not t then return end
    end
    vh.task_line("exam", {left = string.format("Flight test, %d of %d", r.i, #F.PLAN), mid = t.say, right = t.right, progress = t.progress, warn = t.till - now < 15000})
  end
  function E.fly()
    local why = E.why()
    if why then say(why) return false end
    local x, _, e = H.get().exam, H.world.pilot()
    if not x.credit then
      if H.busy() then say("your last payment is still on its way") return false end
      waits = "flight"
      if not H.pay(E.fee("flight"), "Pilot flight test", "fee", {what = "flight"}) then waits = nil return false end
      return run ~= nil
    end
    x.credit = nil
    H.save()
    run = {car = e, i = 0, base = S.pos(e), at = vh.ticks(), speed = n("ENTITY::GET_ENTITY_SPEED", e) or 0}
    run.timer = vh.every(250, tick)
    vh.note{kind = "info", title = "Flight test", text = "Fly calmly. The line at the top says what to do. A crash ends it.", seconds = 8}
    log("flight test begins")
    nextTask(run)
    return true
  end
  function E.go()                                -- the row of the page: whatever comes next
    if quiz then return ask() end
    if not H.get().exam.theory then
      return vh.decide{title = "Pilot licence", text = "Ten questions about flying, eight have to be right. Then a short flight.", confirm = H.get().exam.asks and "Begin, it is free" or "Pay " .. H.money(E.fee("theory")), on_answer = function(id)
        if not id then return end
        if E.theory() then vh.after(50, ask) elseif waits then E.after = function() E.after = nil vh.after(50, ask) end end
      end}
    end
    local why = E.why()
    if why then return say(why) end
    vh.decide{title = "Flight test", text = "You take off, climb, hold your height, turn round and land where you began.", confirm = H.get().exam.credit and "Begin, it is free" or "Pay " .. H.money(E.fee("flight")), on_answer = function(id) if id then E.fly() end end}
  end
  function E.quit() if run then over(false, "You stopped it") end end
  function E.stop()                              -- a load, another one is played, or the mod ends
    if quiz and quiz.panel then vh.note_close(quiz.panel) end
    quiz, waits, E.after = nil, nil, nil
    if run then vh.cancel(run.timer) run = nil vh.task_line("exam") end
  end
  return E
end
