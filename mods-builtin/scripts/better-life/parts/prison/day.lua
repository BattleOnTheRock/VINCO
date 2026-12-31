-- Prison, the day in there: ten real minutes from roll call to lock-up, on a clock of the prison's own. The game's clock is not touched.
--   the parts      roll call 1, breakfast 1, work 2.5, yard 2.5, dinner 1, lock-up 2 minutes; 06:00 to 22:00 by the prison's clock. A
--                  sentence of up to five minutes begins in the last minute of the work, so that the yard is in it
--   the rooms      cell, canteen and workshop, three rooms of the prison that Shops and counters makes walkable (house.lua). Without them
--                  everything indoors is the hall of the police station: eight places there whose floor was measured in the game
--   work           three things to do with several steps each: walk there, use it, a few seconds of the posture. Wage and time off
--   conduct        0 to 100, begins at 50. From 60 on every part of the day takes ten seconds off. All time off together: a third at most
--   respect        0 to 100, begins at 30, among the inmates
--   the guard      one with a round of measured points. What he does not see did not happen, but for the roll call
--   the alarm      1 a warning, 2 out of the yard, 3 everybody in until the next day. One step less after a minute
--   inmates        four kinds, drawn for each sentence: the quiet one, the dealer, the old hand, the bully. Two at a time, with the guard
--                  that is the three people all mods share. More of them: a switch of its own, off, because nobody has measured it (M3)
--   the bully      looks, comes, asks for money. Always four ways: call the guard, pay, stand firm, walk away. Money and shoving, nothing
--                  else, and nobody gets hurt. Once a day at most, never in the first minute
--   a way out      four of them, behind a switch, off. Whoever takes one is asked first: a warrant and three stars follow

return function(vh, H, S)
  local n, cfg, PLACES = H.n, H.cfg, H.places
  local D = {}
  local PARTS = {
    {id = "rollcall", name = "Roll call", ms = 60000, place = "station"},
    {id = "breakfast", name = "Breakfast", ms = 60000, place = "station"},
    {id = "work", name = "Work", ms = 150000, place = "station"},
    {id = "yard", name = "Yard", ms = 150000, place = "yard"},
    {id = "dinner", name = "Dinner", ms = 60000, place = "station"},
    {id = "lockup", name = "Lock-up", ms = 120000, place = "station"},
  }
  local DAY = 0
  for _, p in ipairs(PARTS) do p.from = DAY; DAY = DAY + p.ms end
  D.PARTS, D.DAY = PARTS, DAY
  local HALL = {}                                -- the measured places, by the names main.lua gives them
  for _, list in pairs(H.jobs) do for _, j in ipairs(list) do HALL[j.id] = {x = j.x, y = j.y, z = j.z} end end
  HALL.hall, HALL.middle = PLACES.station, PLACES.yard
  -- In a room of the prison the same names mean other places: spots of that room (houses.txt of Shops and counters).
  local ROOMS = {
    cell = {name = "Your cell", statement = "door", hall = "bed", floor = "bed", forms = "door"},
    canteen = {name = "The canteen", statement = "guard", hall = "other", floor = "other", forms = "table"},
    work = {name = "The workshop", statement = "boxes", hall = "board", floor = "mat", forms = "window"},
  }
  local INDOORS = {rollcall = "cell", breakfast = "canteen", work = "work", dinner = "canteen"}
  D.ROOMS = ROOMS
  local AT = setmetatable({}, {__index = function(_, name)
    local r = H.room()
    local s = r and ROOMS[r.id] and r.spots[ROOMS[r.id][name] or name]
    return s and {x = s.x, y = s.y, z = s.z + 1.0, h = s.h} or HALL[name]      -- the places are as high as the middle of a person
  end})
  local JOBS = {
    rollcall = {{id = "line", text = "Stand in line", doing = "Roll call", icon = "person", steps = {{"statement", "arms", 8000}}, conduct = 6}},
    breakfast = {{id = "breakfast", text = "Have breakfast", doing = "Breakfast", icon = "food", steps = {{"forms", "eat", 9000}}, food = 0.3}},
    work = {
      {id = "mop", text = "Mop the hall", doing = "Mopping the hall", icon = "drop", steps = {{"floor", "mop", 6000}, {"hall", "mop", 6000}, {"forms", "mop", 6000}}, wage = 45, off = 30000, conduct = 3},
      {id = "boxes", text = "Carry the boxes", doing = "Carrying boxes", icon = "bag", steps = {{"statement", "box_up", 4000}, {"forms", "box_down", 4000}, {"statement", "box_up", 4000}, {"forms", "box_down", 4000}}, wage = 60, off = 30000, conduct = 3},
      {id = "lists", text = "Write the lists", doing = "Writing the lists", icon = "note", steps = {{"forms", "notes", 8000}, {"hall", "clipboard", 6000}}, wage = 35, off = 20000, conduct = 3},
    },
    yard = {
      {id = "sweep", text = "Sweep the yard", doing = "Sweeping the yard", icon = "star", steps = {{"benches", "sweep", 6000}, {"middle", "sweep", 6000}, {"litter", "litter", 6000}}, wage = 40, off = 20000, conduct = 3},
      {id = "train", text = "Train", doing = "Training", icon = "dumbbell", steps = {{"workout", "pushups", 7000}, {"workout", "situps", 7000}, {"workout", "curls", 7000}}, respect = 5},
    },
    dinner = {{id = "dinner", text = "Have dinner", doing = "Dinner", icon = "food", steps = {{"forms", "eat", 9000}}, food = 0.4}},
    lockup = {{id = "rest", text = "Rest", doing = "Resting", icon = "bed", steps = {{"floor", "sit", 15000}}, conduct = 3, calm = 0.1}},
  }
  D.JOBS = JOBS
  local KINDS = {
    quiet = {title = "The quiet one", names = {"Benny", "Marlon", "Eli", "Teo"}, pose = "wait"},
    dealer = {title = "The dealer", names = {"Smiley", "Rudy", "Cash", "Lenny"}, pose = "arms"},
    oldhand = {title = "The old hand", names = {"Pops", "Big Walt", "Deacon", "Moses"}, pose = "smoke"},
    bully = {title = "The bully", names = {"Brick", "Tank", "Duke", "Rocco"}, pose = "curls"},
  }
  local TIPS = {"The guard walks the same round all day. Between the benches and the bars he sees nothing.", "Work first, talk later. Good conduct takes time off with every part of the day.",
                "Never pay twice. Whoever pays is asked again.", "Stand in line in the morning. They count, and they remember."}
  local INMATE, GUARD = {"s_m_x_aa_prisoner_00", "s_f_x_aa_prisoner_00"}, {"s_m_x_aa_securityguardprison_00", "s_f_x_aa_securityguardprison_00", "s_m_m_guard_prison_00"}
  local GAUZE = 0xA059B91C                       -- the bandage of Injuries

  local d                                         -- the day of the sentence that runs
  local talkOpen                                  -- the panel that is open: one at a time
  function D.now() return d end
  local function me() return S.me() end
  local function log(text, ...) vh.log("prison: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Prison: " .. text) end
  local function clamp(v) return math.max(0, math.min(100, v)) end
  function D.conduct(by) d.conduct = clamp(d.conduct + by) end
  function D.respect(by) d.respect = clamp(d.respect + by) end
  function D.off(c, ms)                           -- time off, a third of the sentence at most
    local got = math.max(0, math.min(ms, c.total // 3 - d.offs))
    d.offs = d.offs + got
    c.left = c.left - got
    return got
  end
  local function between(a, b, part) return {x = a.x + (b.x - a.x) * part, y = a.y + (b.y - a.y) * part, z = a.z} end

  -- ---------------------------------------------------------------- the clock
  function D.partAt(ms)
    local t = ms % DAY
    for i = #PARTS, 1, -1 do if t >= PARTS[i].from then return PARTS[i], PARTS[i].from + PARTS[i].ms - t end end
  end
  function D.clock(ms) local m = 360 + (ms % DAY) * 960 // DAY; return string.format("%02d:%02d", m // 60, m % 60) end
  function D.dayNo() return d and d.elapsed // DAY - d.first // DAY + 1 or 0 end
  function D.begin(c)
    local kinds = {"quiet", "dealer", "oldhand", "bully"}
    d = {elapsed = c.total <= 300000 and PARTS[3].from + PARTS[3].ms - 60000 or 0, conduct = 50, respect = 30, offs = 0, wage = 0, done = {}, alarm = 0, alarmAt = 0, since = vh.ticks(), people = {}, cast = {}, met = {},
         harassed = 0, calls = 0, log = {}}
    d.first = d.elapsed
    for i, k in ipairs(kinds) do d.cast[i] = {kind = k, name = KINDS[k].names[math.random(#KINDS[k].names)], model = INMATE[math.random(#INMATE)]} end
    c.day = d
    vh.emit("with_ask", {}); vh.emit("known_ask", {}); vh.emit("record_ask", {})      -- who could visit, and is a matter open
    return d
  end
  function D.place() return d.alarm >= 3 and "station" or d.part and d.part.place or D.partAt(d.elapsed).place end
  function D.room() return d.alarm < 3 and INDOORS[(d.part or D.partAt(d.elapsed)).id] or "cell" end      -- which room, when you belong indoors
  function D.words() return D.clock(d.elapsed) .. " " .. (d.part or D.partAt(d.elapsed)).name end

  -- What stands on the plan of the day: its parts with the time each begins, how you behave, what you earned. w: the window, whose head
  -- says the time as well.
  function D.plan(w)
    if not d then return {} end
    local now, out = d.part or D.partAt(d.elapsed), {}
    w.right = D.clock(d.elapsed)
    out[#out + 1] = {kind = "bar", text = "Conduct", right = d.conduct .. " of 100", value = d.conduct / 100, tone = d.conduct >= 60 and "good" or d.conduct < 30 and "warn" or nil}
    out[#out + 1] = {kind = "bar", text = "Respect", right = d.respect .. " of 100", value = d.respect / 100}
    for _, p in ipairs(PARTS) do out[#out + 1] = {D.clock(p.from), p.name, tone = p == now and "good" or p.from < now.from and "quiet" or nil} end
    if d.wage > 0 then out[#out + 1] = {"Earned in there", "$" .. d.wage} end
    if d.offs > 0 then out[#out + 1] = {"Time off so far", d.offs // 1000 .. " s"} end
    if d.alarm > 0 then out[#out + 1] = {"The alarm", ({"a warning", "a search", "everybody in"})[d.alarm], tone = "warn"} end
    return out
  end

  -- ---------------------------------------------------------------- things to do, step by step
  local job                                       -- {of, step, till: while the posture runs}
  local prompts = {}
  function D.hide() for k, id in pairs(prompts) do vh.note_close(id); prompts[k] = nil end end
  local function still() local p = me(); if p and job and job.till then S.still(p) end end
  function D.drop() still(); S.letGo(); job = nil; D.hide() end
  local function finished(c, j)
    d.done[j.id] = true
    log("done: %s at %s", j.id, D.clock(d.elapsed))
    if j.conduct then D.conduct(j.conduct) end
    if j.respect then D.respect(j.respect); S.deed("training") end
    if j.food then vh.emit("fed", {food = j.food, drink = 0.3, what = "prison food"}) end
    if j.calm then vh.emit("calm", {by = j.calm}) end
    c.count = c.count + 1
    if not j.wage then return end
    local wage, off = S.wage(j.wage), D.off(c, j.off or 0)
    d.wage = d.wage + wage
    say(string.format("$%d wage%s", wage, off > 0 and " and " .. off // 1000 .. " seconds less" or ""))
  end
  local function use(c, j)
    if job and job.till then return end
    if not job or job.of ~= j then job = {of = j, step = 1} end
    local step = j.steps[job.step]
    job.till = vh.ticks() + step[3]
    D.hide()
    S.pose(me(), step[2])
  end
  function D.jobs() return d and d.part and d.alarm < 3 and JOBS[d.part.id] or {} end
  function D.points()                             -- where the symbols stand: {x, y, z, icon}
    local out = {}
    if job and job.till then return out end
    for _, j in ipairs(D.jobs()) do
      if not d.done[j.id] and (not job or job.of == j) then
        local at = AT[j.steps[job and job.step or 1][1]]
        out[#out + 1] = {x = at.x, y = at.y, z = at.z, icon = j.icon}
      end
    end
    return out
  end
  local function jobTick(c, at, now)
    if job and job.till then
      local spot = AT[job.of.steps[job.step][1]]
      if S.far(at, spot) > 4 then D.drop(); return say("you walked away: it does not count") end
      if now < job.till then return end
      local was, to = job.of.steps[job.step][2], job.of.steps[job.step + 1]
      if to and (to[2] == was or was == "box_up" and to[2] == "box_down") then S.still(me(), 60000) else still() end      -- broom and box go with you
      job.till, job.step = nil, job.step + 1
      if job.step > #job.of.steps then local j = job.of; job = nil; finished(c, j) end
      return
    end
    if talkOpen then return end                    -- one question at a time
    for _, j in ipairs(D.jobs()) do
      if not d.done[j.id] and not prompts[j.id] and (not job or job.of == j) then
        local step = job and job.step or 1
        local to = AT[j.steps[step][1]]
        prompts[j.id] = vh.prompt{text = step > 1 and j.text .. ", step " .. step .. " of " .. #j.steps or j.text, price = j.wage and step == 1 and "$" .. S.wage(j.wage) or nil, at = {x = to.x, y = to.y, z = to.z}, radius = 2.5, on_use = function() use(c, j) end}
      end
    end
  end

  -- ---------------------------------------------------------------- the guard, and the alarm
  local ROUND = {station = {"hall", "floor", "statement", "forms"}, yard = {"benches", "middle", "workout", "litter"}}
  local function walk(ped, to) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", ped, {x = to.x, y = to.y, z = to.z}, 1.0, nil, false, 0, -1.0) end
  local function guardOf() for _, q in ipairs(d.people) do if q.guard and not q.over then return q end end end
  function D.seen()                               -- does the guard see you
    local g, p = guardOf(), me()
    if not g or not p or not S.alive(g.ped) then return false end
    return S.far(S.pos(g.ped), S.pos(p)) < 30 and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", g.ped, p, true, false) == true
  end
  function D.guardAway(far)                       -- nobody within so many metres, or none that sees you
    local g, p = guardOf(), me()
    return not g or not p or S.far(S.pos(g.ped), S.pos(p)) > far or not D.seen()
  end
  local function round(q, now)
    if now < (q.busy or 0) or H.room() then return end      -- in a small room the guard stays at the wall
    local at = S.pos(q.ped)
    if q.to and S.far(at, q.to) > 2 and now - q.went < 25000 then return end
    if q.to and not q.stood then                  -- arrived, or stuck: stand and look
      q.stood, q.busy = true, now + 5000 + math.random(5) * 1000
      S.pose(q.ped, "guard")
      return
    end
    local points = ROUND[d.where] or ROUND.station
    q.no = (q.no or math.random(#points)) % #points + 1
    q.to, q.went, q.stood = AT[points[q.no]], now, nil
    n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
    walk(q.ped, q.to)
  end
  local WHAT = {"The guard: careful. That was the first warning", "Search: out of the yard, and against the wall", "Alarm: everybody in until the next day"}
  function D.raise(step, why)
    if not d or step <= d.alarm then return end
    d.alarm, d.alarmAt = step, vh.ticks()
    D.conduct(step == 1 and -5 or step == 2 and -15 or -40)
    log("alarm %d at %s: %s", step, D.clock(d.elapsed), why)
    say(WHAT[step])
    local g, p = guardOf(), me()
    if g and p then g.busy = vh.ticks() + 8000; walk(g.ped, S.pos(p)) end
    if step >= 2 then D.drop(); if d.where == "yard" then d.inside = true end end
  end
  local function alarmTick(now, ped)
    if now - (d.lookAt or 0) < 500 then return end
    d.lookAt = now
    if n("PED::IS_PED_SHOOTING", ped) then D.raise(3, "a shot")
    elseif n("PED::IS_PED_IN_MELEE_COMBAT", ped) and now - (d.foughtAt or -1e9) > 20000 then d.foughtAt = now; D.raise(D.seen() and 2 or 1, "a fight") end
    if d.alarm > 0 and d.alarm < 3 and now - d.alarmAt > 60000 then d.alarm, d.alarmAt = d.alarm - 1, now; log("alarm down to %d", d.alarm) end
  end

  -- ---------------------------------------------------------------- the four of them
  local function met(o, how, note)                -- how: friend, dealer, enemy
    d.met[o.kind] = {name = o.name, model = o.look or o.model, how = how, note = note}
  end
  local function canPay(sum) return (vh.cash() or 0) >= sum end
  local function price(sum) return d.try and 0 or S.cost(sum) end
  local function pay(sum)
    if sum == 0 then return true end
    if not canPay(sum) or not vh.cash_take(sum, "A deal inside") then return false end
    vh.emit("expense", {from = "prison", what = "a deal inside", sum = sum, kind = "dark", t = S.minute()})
    return true
  end
  local function talk(q, o, text, options, fn)
    if talkOpen then return end
    local mine = d
    talkOpen = vh.talk{ped = q.ped, name = o.name, side = KINDS[o.kind].title, text = text, seconds = 30, options = options, on_answer = function(id) talkOpen = nil; if d == mine then fn(id) end end}
    if not talkOpen then fn(nil) end
  end
  function D.quiet(q, o)
    talk(q, o, d.told and "Quiet day. That is how I like it." or "First time? Sit down. I will tell you something.", {{id = "listen", text = "Listen"}, {id = "share", text = "Share your food", why = d.shared and "You did that today" or nil}, {id = "bye", text = "Leave them alone"}}, function(id)
      if id == "listen" then d.told = (d.told or 0) % #TIPS + 1; vh.notify(o.name .. ": " .. TIPS[d.told]); D.conduct(1)
      elseif id == "share" then d.shared = true; D.respect(6); met(o, "friend", "shared your food in Hamlet"); vh.notify(o.name .. ": I will not forget that") end
    end)
  end
  function D.dealer(q, o)
    local gauze, phone = price(60), price(20)
    talk(q, o, "Keep your voice down. What do you need?", {
      {id = "gauze", text = "A bandage", right = "$" .. gauze, why = not canPay(gauze) and "Not enough cash" or not vh.has("give_item") and "He has none" or nil},
      {id = "phone", text = "One more call today", right = "$" .. phone, why = not canPay(phone) and "Not enough cash" or nil},
      {id = "bye", text = "Nothing"}}, function(id)
      if id == "gauze" then
        if d.try then return say("only a try: he shows you a bandage") end
        if pay(gauze) then local ok, why = vh.give_item(GAUZE, 1); if not ok then vh.cash_add(gauze, "Money back"); vh.emit("untaxed", {amount = gauze, what = "money back", t = S.minute()}); return say("he has none after all: " .. tostring(why)) end met(o, "dealer", "sold you things in Hamlet") end
      elseif id == "phone" and pay(phone) then d.calls = d.calls - 1; met(o, "dealer", "sold you things in Hamlet"); say("one more call today") end
    end)
  end
  function D.oldhand(q, o)
    local job_ = d.favour
    if job_ == "carry" then return talk(q, o, "The note is not for me. Take it to the bars.", {{id = "bye", text = "All right"}}, function() end) end
    talk(q, o, job_ == "done" and "You did well. Nobody will bother you here." or "You want to be somebody in here? Take this note to the bars. Do not let the guard see it.",
      {{id = "yes", text = "Take the note", why = job_ == "done" and "You did it already" or d.respect < 30 and "He does not trust you yet" or nil}, {id = "bye", text = "No"}}, function(id)
      if id == "yes" then d.favour = "carry"; vh.notify(o.name .. ": to the bars, at the other end of the yard") end
    end)
    d.oldhand = o
  end
  local function favourTick(at)
    if d.favour ~= "carry" or d.where ~= "yard" or S.far(at, AT.workout) > 4 then return end
    d.favour = "done"
    if D.seen() then D.raise(1, "a note was seen") end
    D.respect(15)
    met(d.oldhand, "friend", "trusts you since Hamlet")
    say("the note has arrived. They respect you more")
  end
  -- The bully: step 1 looks, 2 comes, 3 asks. Four ways out, always; and walking off is one of them, too.
  function D.firm() return math.floor(25 + d.respect / 2) end
  local function bullyOver(how)
    local h = d.harass
    d.harass = nil
    if h and S.alive(h.q.ped) then S.pose(h.q.ped, KINDS.bully.pose); h.q.busy = nil end
    log("the bully: %s, respect %d", how, d.respect)
  end
  function D.ask()
    local h = d.harass
    if not h then return end
    h.step = 3
    local sum = price(40)
    talk(h.q, h.o, h.tries > 0 and "Still here? I asked you something. Forty, and I am gone." or "New shoes, new face. In here that costs. Forty, now.", {
      {id = "guard", text = "Call the guard"}, {id = "pay", text = "Pay him", right = "$" .. sum, why = not canPay(sum) and "Not enough cash" or nil},
      {id = "firm", text = "Stand firm", right = D.firm() .. " %"}, {id = "away", text = "Walk away"}}, function(id)
      if not d.harass then return end
      if id == "guard" then D.respect(-5); D.conduct(3); met(h.o, "enemy", "you called the guard on them"); say("the guard steps in, and it is over"); bullyOver("the guard")
      elseif id == "pay" and pay(sum) then D.respect(-8); d.paid = true; say("he takes the money and goes"); bullyOver("paid " .. sum)
      elseif id == "firm" then
        if math.random(100) <= D.firm() then D.respect(12); d.harassed = 99; met(h.o, "enemy", "backed down from you in Hamlet"); say("he looks at you, and then he goes. That is over for good"); bullyOver("stood firm")
        else
          D.respect(-4)
          h.tries = h.tries + 1
          if h.tries >= 2 then met(h.o, "enemy", "shoved you in Hamlet"); say("he shoves you. The guard has seen it and pulls him away"); bullyOver("the guard saw it")
          else say("he shoves you and does not go"); h.step, h.at = 2, vh.ticks() end
        end
      else D.respect(-2); say("you walk away. He laughs and stays where he is"); bullyOver("walked away") end
    end)
  end
  function D.harass(q, o)                         -- the first step; answers whether it began
    if d.harass or talkOpen or not S.alive(q.ped) then return false end
    d.harassed = d.harassed + 1
    d.harass = {q = q, o = o, step = 1, at = vh.ticks(), tries = 0}
    q.busy = vh.ticks() + 600000
    n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, me(), -1, 0.0, 0.0, 0.0)
    log("the bully looks at you, at %s", D.clock(d.elapsed))
    say(o.name .. " keeps looking at you")
    return true
  end
  local HOW_OFTEN = {0, 1, 2}                     -- off, rarely, ordinary: times a day
  local function harassTick(now, at)
    local h = d.harass
    if not h then
      if d.where ~= "yard" or job or talkOpen or d.elapsed - d.first < 60000 or d.harassed >= HOW_OFTEN[cfg.bully] or now - (d.whereAt or now) < 30000 then return end
      for _, q in ipairs(d.people) do if q.o and q.o.kind == "bully" and not q.over and S.far(S.pos(q.ped), at) < 45 then return D.harass(q, q.o) end end
      return
    end
    if not S.alive(h.q.ped) or h.q.over or d.where ~= "yard" then d.harass = nil; return end
    if h.step == 1 and now - h.at > 7000 then
      h.step, h.at, h.from = 2, now, at
      n("TASK::TASK_GO_TO_ENTITY", h.q.ped, me(), -1, 1.4, 1.2)
    elseif h.step == 2 then
      if h.from and S.far(at, h.from) > 15 then D.respect(-2); return bullyOver("you were gone before he came") end
      if S.far(S.pos(h.q.ped), at) < 3 or now - h.at > 15000 then D.ask() end
    end
  end

  -- ---------------------------------------------------------------- telephone and visits
  local crowd = {}                                -- from the event "with": kind -> name; who could call or visit
  vh.on("with", function(_, v) if type(v) == "table" and type(v.kind) == "string" then crowd[v.kind] = type(v.names) == "table" and v.names[1] or crowd[v.kind] end end)
  local known                                      -- the first friend of Conversations' list
  vh.on("known", function(_, v) if type(v) == "table" and type(v.list) == "table" and type(v.list[1]) == "table" then known = tostring(v.list[1].name) end end)
  local court                                      -- {at}: the court has something open against you
  vh.on("record", function(_, v) if type(v) == "table" then court = (tonumber(v.open) or 0) > 0 end end)
  local WHO = {
    friend = {"Your friend", "Hang in there. The door is open when you get out."}, partner = {"Your partner", "I miss you. Come home in one piece, will you?"},
    lawyer = {"Your lawyer", "Keep your head down and work. I talk to them about the rest."},
  }
  local function who(kind) return kind == "friend" and (crowd.friend or known) or kind == "partner" and crowd.partner or WHO[kind][1] end
  local function heard(c, kind, visit)             -- what a call or a visit does
    local text, less = WHO[kind][2], ""
    D.conduct(3)
    vh.emit("calm", {by = visit and 0.25 or 0.15})
    S.deed(visit and "visit" or "call", {who = who(kind)})
    if kind == "lawyer" and d.conduct >= 50 then local off = D.off(c, visit and 45000 or 30000); if off > 0 then less = " " .. off // 1000 .. " seconds less already." end end
    vh.notify(who(kind) .. ": " .. text .. less)
    log("%s with %s", visit and "a visit" or "a call", kind)
  end
  function D.phone(c)
    if d.calls >= 1 then return say("one call a day, and you have had it") end
    if talkOpen then return end
    local mine = d
    local w = {icon = "call"}
    w.facts = function() return D.plan(w) end
    talkOpen = H.windows.talk{window = w, name = "The telephone", text = "One call a day. Who is it going to be?", seconds = 30, options = {{id = "partner", text = who("partner")}, {id = "friend", text = who("friend")}, {id = "lawyer", text = "Your lawyer", right = court and "a matter is open" or nil}, {id = "bye", text = "Nobody"}},
      on_answer = function(id) talkOpen = nil; if d ~= mine or not WHO[id] then return end d.calls = d.calls + 1; S.pose(me(), "phone"); d.phoneTill = vh.ticks() + 6000; heard(c, id, false) end}
  end
  local VISIT = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
  function D.visit(c, kind)
    if d.visitor or d.visited == D.dayNo() then return false end
    d.visited = D.dayNo()
    local at = between(AT.hall, AT.forms, 0.5)
    if H.room() then at.z = at.z - 1.0 end
    local q = S.person{model = kind == "lawyer" and {"s_m_x_aa_officeworkermid_00", "s_f_x_aa_officeworkermid_00"} or VISIT, at = at, heading = 0, pose = "wait", name = who(kind), text = "Talk to " .. who(kind), radius = 3, stay = 50000, guest = cfg.crowd,
      gone = function() if d then d.visitor = nil end end,
      on_use = function(p) if d and d.visitor == p and not p.done then p.done = true; heard(c, kind, true); vh.after(6000, function() S.leave(p, "done", "now") end) end end}
    if not q then log("nobody could come to visit"); return false end
    d.visitor = q
    say("a visit for you: " .. who(kind))
    return true
  end

  -- ---------------------------------------------------------------- four ways out, off until somebody wants them
  local WAYS = {
    fence = {text = "Over the fence", at = "workout", ms = 12000, need = "Wait until the guard is far away", pose = "stretch"},
    van = {text = "Hide in the laundry van", at = "forms", ms = 8000, need = "Carry the boxes first, then you know the way", pose = "box_down"},
    door = {text = "Pay for an open door", at = "hall", ms = 6000, cost = 2500, need = "It costs $2,500 in cash", pose = "wait"},
    ill = {text = "Slip out of the infirmary", ms = 9000, need = "Only from the infirmary", pose = "ill"},
  }
  D.WAYS = WAYS
  local wayPrompt, wayAt
  local function wayHide() if wayPrompt then vh.note_close(wayPrompt); wayPrompt, wayAt = nil, nil end end
  function D.wayNow(c)                            -- which one is open at this moment
    if not cfg.escape or d.alarm > 0 then return nil end
    if c.place == "infirmary" then return "ill" end
    local part = d.part and d.part.id
    return part == "yard" and d.where == "yard" and "fence" or part == "work" and "van" or part == "lockup" and "door" or nil
  end
  function D.wayWhy(c, id)                        -- what is missing, or nil
    if id == "fence" and not D.guardAway(20) or id == "van" and not d.done.boxes or id == "door" and not canPay(price(WAYS.door.cost)) or id == "ill" and c.place ~= "infirmary" then return WAYS[id].need end
  end
  function D.flee(c, id)
    if talkOpen or d.way then return end
    local why = D.wayWhy(c, id)
    if why then return say(why) end
    local mine = d
    talkOpen = H.decide{title = "Out of here", text = WAYS[id].text .. "? If it works, there is a warrant for you and the police come with three stars. If not, the time you earned is gone.", note = "Stop it takes you home without any of that.",
      options = {{id = "go", text = "Do it", danger = true}, {id = "no", text = "Stay"}}, confirm = "Confirm", cancel = "Stay", seconds = 30,
      on_answer = function(yes)
        talkOpen = nil
        if d ~= mine or yes ~= "go" or D.wayWhy(c, id) then return end
        D.drop()
        d.way = {id = id, till = vh.ticks() + WAYS[id].ms, from = S.pos(me())}
        S.pose(me(), WAYS[id].pose)
        log("a way out begins: %s", id)
      end}
  end
  local function wayTick(c, at, now)
    local w = d.way
    if w then
      if S.far(at, w.from) > 5 then d.way = nil; S.still(me()); return say("you turned back") end
      if w.id == "fence" and not D.guardAway(12) then return D.caught(c) end
      if now < w.till then return end
      d.way = nil
      S.still(me())
      -- the door is paid when it opens: whoever turns back, dies or is fetched before that has paid nothing
      if WAYS[w.id].cost and not pay(price(WAYS[w.id].cost)) then return say("the door stays shut: he wants his $" .. price(WAYS[w.id].cost) .. " first") end
      if w.id == "van" and math.random(100) > 60 + d.respect // 5 then return D.caught(c) end
      log("out: %s", w.id)
      return H.escaped(w.id)
    end
    local id = D.wayNow(c)
    if id ~= wayAt and not (id and talkOpen) then
      wayHide()
      if id then
        local to = WAYS[id].at and AT[WAYS[id].at] or PLACES.infirmary
        wayPrompt, wayAt = vh.prompt{text = WAYS[id].text, at = {x = to.x + (WAYS[id].at == "forms" and 0 or 1.5), y = to.y, z = to.z}, radius = 2, on_use = function() if d then D.flee(c, id) end end}, id
      end
    end
  end
  function D.caught(c)
    d.way = nil
    S.still(me())
    c.left = math.min(c.total, c.left + d.offs)
    d.offs = 0
    D.raise(3, "a way out that failed")
    say("they caught you. The time you earned is gone")
  end

  -- ---------------------------------------------------------------- people come and go with the rooms
  local function clearPeople()
    for i = #d.people, 1, -1 do S.leave(d.people[i], "moved", "now") end
    d.people, d.harass, d.visitor = {}, nil, nil
    if talkOpen then H.windows.close(talkOpen); talkOpen = nil end      -- whoever asked is not there any more
  end
  function D.moved()                              -- before every way: nobody stays behind
    if not d then return end
    D.drop()
    wayHide()
    d.way = nil
    if d.phonePrompt then vh.note_close(d.phonePrompt); d.phonePrompt = nil end
    clearPeople()
    d.where, d.building = nil, nil
  end
  function D.arrived(where)
    if not d then return end
    d.where, d.whereAt = where, vh.ticks()
    if where == "infirmary" or not cfg.people then return end
    local mine, build = d, {}
    d.building = build
    vh.after(1500, function()
      local function on() return d == mine and mine.building == build and mine.where == where end
      local points = ROUND[where]
      if not on() then return end
      local room = H.room()
      if room and not room.spots.guard then return end      -- alone in the cell
      local at = room and AT.guard or between(AT[points[2]], AT[points[1]], 0.5)
      local g = S.person{model = GUARD, at = {x = at.x, y = at.y, z = at.z - (room and 1.0 or 0)}, heading = at.h, pose = room and "arms" or "guard", name = "Guard", guest = cfg.crowd}
      if g then g.guard = true; mine.people[#mine.people + 1] = g end
      if room and room.spots.mate then            -- one of the four eats or works beside you
        local o, m = mine.cast[D.dayNo() % 3 + 1], AT.mate
        local q = S.person{model = o.model, at = {x = m.x, y = m.y, z = m.z - 1.0}, heading = m.h, pose = room.id == "canteen" and "eat" or "notes", name = o.name, guest = cfg.crowd, text = "Talk to " .. o.name,
          on_use = function(p) if d and not d.harass and not job then D[o.kind](p, o) end end}
        if q then q.o, o.look = o, S.keep(q.ped); mine.people[#mine.people + 1] = q end
      end
      if where ~= "yard" then return end
      -- two of the four, others every day; the bully is among them every time he may come
      local today, order = D.dayNo(), {}
      if cfg.bully > 1 then order[1] = mine.cast[4] end
      for i = 0, 2 do order[#order + 1] = mine.cast[(today + i) % 3 + 1] end
      local most = cfg.crowd and math.floor(cfg.crowd_n) - 1 or 2
      for i = 1, most do
        vh.wait(cfg.crowd and 700 or 400)
        if not on() then return end
        local o = order[i]
        local spot = AT[({"litter", "benches", "workout", "middle"})[(i - 1) % 4 + 1]]
        local at = between(spot, spot == AT.middle and AT.litter or AT.middle, math.min(0.6, 0.2 + 0.12 * ((i - 1) // 4)))      -- on the way between two measured places, never on one
        local q = S.person{model = o and o.model or INMATE[i % 2 + 1], at = at, heading = math.random() * 6.28, pose = o and KINDS[o.kind].pose or ({"wait", "sit", "smoke", "pushups"})[i % 4 + 1], name = o and o.name, guest = cfg.crowd,
          text = o and "Talk to " .. o.name, on_use = o and function(p) if not d or d.harass or job then return end if o.kind == "bully" then return D.harass(p, o) end D[o.kind](p, o) end or nil}
        if not q then break end
        if o then q.o, o.look = o, S.keep(q.ped) end
        mine.people[#mine.people + 1] = q
      end
      log("%d people of ours in the %s", #mine.people, where)
    end)
  end

  -- ---------------------------------------------------------------- four times a second
  local function newPart(c, part)
    local before = d.part
    d.part = part
    d.log[#d.log + 1] = D.clock(d.elapsed) .. " " .. part.name
    log("%s: %s, conduct %d, respect %d, %d s left", D.clock(d.elapsed), part.name, d.conduct, d.respect, c.left // 1000)
    if before then
      if before.id == "rollcall" and not d.done.line then D.raise(1, "missing at the roll call") end
      if d.conduct >= 60 then local off = D.off(c, 10000); if off > 0 then say("good conduct, " .. off // 1000 .. " seconds less") end end
      D.drop()
    end
    if part.id == "rollcall" and before then      -- a new day
      d.done, d.calls, d.shared, d.alarm, d.inside = {}, 0, nil, 0, nil
      if d.harassed < 99 then d.harassed = 0 end
    end
    if part.id ~= "yard" then d.inside = nil end
    vh.notify("Prison, " .. D.clock(d.elapsed) .. ": " .. part.name)
  end
  function D.wants(c)                             -- where you belong now, for main.lua
    if d.alarm >= 3 or d.inside or c.yardShut or not c.yard then return "station" end
    return D.place()
  end
  function D.busy() return job ~= nil and job.till ~= nil or d.way ~= nil end
  function D.tick(c, at, now, step)
    d.elapsed = d.elapsed + step
    d.try = c.try
    local part = D.partAt(d.elapsed)
    if part ~= d.part then newPart(c, part) end
    if d.phoneTill and now > d.phoneTill then d.phoneTill = nil; S.still(me()) end
    alarmTick(now, me())
    if c.place == "infirmary" then return wayTick(c, at, now) end
    if not d.way then jobTick(c, at, now) end
    favourTick(at)
    harassTick(now, at)
    for _, q in ipairs(d.people) do if q.guard and S.alive(q.ped) then round(q, now) end end
    if part.id == "dinner" and c.total >= 600000 and d.elapsed % DAY > part.from + 15000 and d.visited ~= D.dayNo() and cfg.people then
      local kind = ({"partner", "friend", "lawyer"})[D.dayNo() % 3 + 1]
      vh.after(0, function() if d and c.day == d then D.visit(c, kind) end end)
    end
    local calls = (part.id == "lockup" or part.id == "dinner") and d.where == "station"
    if calls and not d.phonePrompt and not talkOpen then d.phonePrompt = vh.prompt{text = "Telephone", at = {x = AT.statement.x, y = AT.statement.y, z = AT.statement.z}, radius = 2.5, on_use = function() if d and not (job and job.till) then D.phone(c) end end}
    elseif not calls and d.phonePrompt then vh.note_close(d.phonePrompt); d.phonePrompt = nil end
    wayTick(c, at, now)
  end
  function D.line(c, now)                         -- left, middle, warn; nil: main.lua's own words
    if not d.part then return end
    if d.way then return WAYS[d.way.id].text, math.max(1, math.ceil((d.way.till - now) / 1000)) .. " s, stay here", true end
    if job and job.till then return job.of.doing, math.max(1, math.ceil((job.till - now) / 1000)) .. " s, stay here", false end
    local _, rest = D.partAt(d.elapsed)
    local mid = job and "Step " .. job.step .. " of " .. #job.of.steps .. ": walk to the symbol" or d.alarm >= 3 and "Everybody in until the next day" or d.favour == "carry" and "Take the note to the bars" or "Another " .. math.ceil(rest / 1000) .. " s of it"
    return D.words(), mid, d.alarm > 0
  end
  function D.over()                               -- the sentence is over; answers what of it goes on outside
    if not d then return end
    D.moved()
    local was = d
    d, job, talkOpen = nil, nil, nil
    return was
  end
  return D
end
