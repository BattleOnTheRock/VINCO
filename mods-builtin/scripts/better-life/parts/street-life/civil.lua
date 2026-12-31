-- Street life, you stand there when it happens (in testing). A purse snatcher or a fight in front of you, and you are no officer on duty:
--   call the police   a patrol car comes (City services, "service_ask"). Are they still there when it does, they take whoever did it, and you get a
--                     thank you. Are they gone, the officer writes down what you saw. Does nobody come, you hear it, and it is yours again
--   see to it         the event as it always was
--   walk on           it ends for you without a word and costs nothing. No answer is as if nobody had asked
--   robbed            a mugger took your money: tell the police or let it be. Two days later you hear whether some of it was found
-- Asked at most every five minutes, never while the police look for you, at work, in a car or in an event you started yourself.
-- The end: over(ev), called by every end of the event; it closes the question and sends the car home.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local C = {}
  local AFTER, AGAIN, MORE = 1500, 300000, 75000  -- ms: into the event; until the next question; more time for an event whose police are on their way
  local WHAT = {snatch = "Somebody runs off with a purse.", fight = "Two people hit each other."}
  local askedAt, no, calls = -1e9, 0, {}          -- calls: id -> the event it was for, or "late" when that is over
  local dutyAt = -1e9
  vh.on("duty_role", function(_, v) if type(v) == "table" and v.role == "police" then dutyAt = v.on ~= false and vh.ticks() or -1e9 end end)
  local function say(text) vh.note{kind = "info", title = "Street life", text = text} end
  local function log(text) vh.log("street-life: you there: " .. text) end
  local function done(id) calls[id] = nil vh.emit("service_done", {id = id}) end

  function C.over(ev)
    if ev.asks then vh.note_close(ev.asks) ev.asks = nil end
    if ev.calls and calls[ev.calls] then calls[ev.calls] = "late" end      -- they are on their way, and find nobody
  end
  local function call(ev)
    no = no + 1
    local id, at = "street-life:call:" .. no, H.pos(ev.people[1] or S.me())
    ev.calls, calls[id] = id, ev
    ev.limit, ev.line = ev.limit + MORE // 1000, "The police are on their way: stay near"
    log("called for " .. ev.kind)
    vh.emit("service_ask", {id = id, from = "street-life", kind = "patrol", at = {x = at.x, y = at.y, z = at.z}, text = "The police you called", stay = 20})
    vh.after(3000, function() if calls[id] == ev and not ev.answered then calls[id] = nil if H.ev() == ev then ev.calls = nil say("Nobody can come just now. It is up to you") end end end)
  end
  vh.on("service_state", function(_, v)
    local ev = type(v) == "table" and calls[v.id]
    if not ev then return end
    if ev ~= "late" then ev.answered = true end
    if v.state == "none" or v.state == "gone" then
      calls[v.id] = nil
      if ev ~= "late" and H.ev() == ev then ev.calls = nil say("Nobody can come just now. It is up to you") end
    elseif v.state == "here" or v.state == "working" then
      if ev == "late" or H.ev() ~= ev then
        done(v.id)
        return say("The officer finds nobody here any more, and writes down what you saw")
      end
      local who = ev.people[1]
      calls[v.id], ev.calls = nil, nil
      if not H.alive(who) or S.far(H.pos(who), S.pos(S.me())) > 120 then
        vh.emit("service_done", {id = v.id})
        return H.finish("They got away before the police came. The officer writes down what you saw", nil, 1)
      end
      n("TASK::CLEAR_PED_TASKS", who, true, false)
      local given = H.officerNear(who) ~= nil
      if given then table.remove(ev.people, 1) H.arrested(who) end
      vh.emit("service_done", {id = v.id})
      H.finish("The police take over. They thank you for the call", nil, 3)
    end
  end)
  function C.tick(now)                            -- true: the event is over
    local ev = H.ev()
    if ev.civil or not WHAT[ev.kind] or not H.cfg().civil or ev.wished then return false end
    if now - ev.started < AFTER then return false end
    ev.civil = true
    if now - askedAt < AGAIN or now - dutyAt < 10000 or S.engaged() or S.car(S.me()) or not vh.better or not vh.better.running or not vh.better.running("city-services") then return false end
    askedAt = now
    ev.asks = vh.talk{name = "In front of you", text = WHAT[ev.kind], seconds = 12, options = {{id = "call", text = "Call the police"}, {id = "self", text = "See to it myself"}, {id = "walk", text = "Walk on"}}, on_answer = function(id)
      ev.asks = nil
      if H.ev() ~= ev then return end
      if id == "call" then call(ev) elseif id == "walk" then log("walked on") H.finish() end
    end}
    return false
  end

  -- ---------------------------------------------------------------- robbed: you may report it, and hear of it later
  function C.robbed(sum)
    if not H.cfg().civil or vh.ticks() - dutyAt < 10000 then return end
    vh.after(3000, function()
      if H.ev() or not S.free() then return end
      vh.talk{name = "You were robbed", text = "Do you want to report it to the police?", seconds = 15, options = {{id = "yes", text = "Report it"}, {id = "no", text = "Let it be"}}, on_answer = function(id)
        if id ~= "yes" then return end
        H.set("robbed", {sum = sum, day = S.day() + 2})
        log("a robbery reported, $" .. sum)
        say("They write it down. You hear from them in two days")
      end}
    end)
  end
  function C.hear()                               -- twice a minute
    local r = H.get("robbed")
    if type(r) ~= "table" or not tonumber(r.sum) or not tonumber(r.day) then return end
    if r.day > S.day() + 2 then return H.set("robbed", nil) end      -- an older save was loaded
    if S.day() < r.day or H.ev() or not S.free() or S.engaged() then return end
    H.set("robbed", nil)
    local back = math.random(100) <= 40 and math.max(1, math.min(500, r.sum // 2)) or 0
    if back > 0 and vh.cash_add(back) then
      H.income("found again by the police", back, "refund")
      return vh.note{title = "Police", text = "They have the one who robbed you. Half of your money was still there", amount = "+ $" .. back}
    end
    vh.note{kind = "info", title = "Police", text = "Nobody was found for the robbery. The file stays open"}
  end
  vh.every(30000, function() if not vh.paused() then C.hear() end end)
  vh.on("player_spawned", function() for id in pairs(calls) do done(id) end askedAt = vh.ticks() end)
  vh.on_stop(function() for id in pairs(calls) do done(id) end end)
  return C
end
