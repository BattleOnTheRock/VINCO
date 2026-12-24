-- Police duty, the days without a hunt: calm calls, a traffic stop of your own, the report after an arrest, a shift from a station, and
-- what a rank opens. The hunt itself stays in main.lua.
--   standing       0 to 100, begins at 50. Right decisions lift it, mistakes cost. Under 30 the special tasks stay closed
--   a clean record without it no special task either: asked from the part that keeps it (event "record"); nobody keeps one: clean
--   calm calls     a quarrel (hear both, then decide), a shoplifter, somebody missing, a car parked wrong, somebody who needs help
--                  with your dog beside you (the mod Pet) a missing person is found by its nose: "dog_trail" out, "dog_trail_done" back
--   traffic stop   from rank 2: the car ahead is brought to a halt, you walk to the window and read the papers. Sometimes something is wrong
--                  with them: run out, for another car, or the radio knows of a warrant. The driver is somebody of the street, never of the story
--   the report     three questions about the arrest. Two game hours later the verdict: right answers bring four tenths more
--   a shift        begins and ends at a police station (stations.txt), fifteen real minutes, paid by the minute on top
--   ranks          2 traffic stops, 3 a case (event "case_open", the mod Cases), 4 your dog holds them (the mod Pet), 5 a checkpoint,
--                  6 another unit takes the call
--   in testing     the checkpoint and the siren on your own car: neither has been seen in the game, both are off until you want them

return function(vh, H, S)
  local n, cfg = H.n, H.cfg
  local U = {}
  local my = vh.store.get("duty", {})
  if type(my) ~= "table" then my = {} end
  my.standing = tonumber(my.standing) or 50
  my.reports = type(my.reports) == "table" and my.reports or {}
  my.calm = tonumber(my.calm) or 0
  U.my = my
  local function save() vh.store.set("duty", my) end
  U.save = save
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: " .. string.format(text, ...)) end
  local function driving() local p = S.me(); return p and S.car(p) ~= nil end
  function U.standing(by) my.standing = math.max(0, math.min(100, my.standing + by)); save() end

  -- ---------------------------------------------------------------- what is open to you
  local record, recordAt = nil, -1e9
  vh.on("record", function(_, v) if type(v) == "table" then record, recordAt = v, vh.ticks() end end)
  function U.clean() return vh.ticks() - recordAt > 15000 or not (record.warrant or (tonumber(record.open) or 0) > 0) end
  function U.why(rank)                            -- what is missing for a task of this rank, or nil
    if H.rank() < rank then return "This needs the rank " .. H.ranks[rank] end
    if not U.clean() then return "Your own record is not clean" end
    if my.standing < 30 then return "Your standing is too low. Calm calls lift it" end
  end
  local function free()
    if not S.free() then return false end
    return U.case == nil and U.stop == nil and H.call() == nil
  end
  -- Money for a decision: as the pay of an arrest, 10 % more for each rank.
  local shift
  function U.reward(sum, what)
    sum = math.max(1, math.min(5000, math.floor(S.wage(sum) * (1 + 0.1 * (H.rank() - 1)) * cfg.pay / 100)))
    local ok, why = vh.cash_add(sum)
    if ok then H.earn(sum); vh.emit("income", {from = "police-duty", what = "police work", sum = sum, kind = "wage"}) end
    say(ok and what .. ". $" .. sum or what .. ", not paid: " .. tostring(why))
    return ok and sum or 0
  end
  local function judged(good, sum, text)           -- good: true, false or nil (neither)
    if good == false then U.standing(-5) elseif good then U.standing(4) end
    if shift then local k = good == false and "bad" or "good"; shift[k] = shift[k] + 1 end
    if sum > 0 then U.reward(sum, text) else say(text) end
  end
  U.judged = judged

  -- ---------------------------------------------------------------- calm calls
  local PEOPLE = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00"}
  local QUARREL = {                               -- what each of them says, and who is right
    {what = "a dented door", "I parked here at noon. When I came back, my door was dented and they were getting out right beside it.", "I only just got here. My car? It has been standing here since this morning.", right = 1},
    {what = "a phone", "That is my phone. I have had it for years. The code? I would have to think.", "Ask it to call home. My mother's picture comes up, and the code is my birthday.", right = 2},
    {what = "a place in the queue", "I stood here first. They came from over there, ask anybody.", "I was only gone for a coffee. Half an hour or so. That is still my place.", right = 1},
    {what = "money", "I lent them two hundred. Here is the message where they say thank you.", "I never got anything. And if I did, it was a present.", right = 1},
  }
  local THIEF = {
    {"Two cans of soup. My wages come on Friday. It never happened before.", "The shop says the same: never seen before, $6.", right = "warn"},
    {"What? That was in my pocket the whole time.", "The shop has it on film: headphones, $80, and it is the second time.", right = "ticket"},
    {"Do you know who I am? I take what I want.", "The shop knows them: $400 in goods, and they pushed somebody over.", right = "take"},
  }
  local HELP = {
    {"My arm is numb, and I cannot breathe very well.", right = "ambulance"}, {"I am so dizzy. I have not had a drop to drink all day.", right = "water"}, {"I do not know this street. I live somewhere with a blue door.", right = "home"},
  }
  local KINDS = {
    {id = "quarrel", text = "two people quarrel about %s", people = 2, pay = 250}, {id = "thief", text = "a shop holds somebody who took something", people = 1, pay = 220},
    {id = "missing", text = "somebody is missing", people = 1, pay = 300}, {id = "parked", text = "a car stands where it must not", people = 0, pay = 150},
    {id = "help", text = "somebody on the street needs help", people = 1, pay = 240},
  }
  U.KINDS = KINDS
  local function mark(at, name) local id = vh.marker_add(at, "objective"); if id then vh.marker_colour(id, "light_blue"); vh.marker_name(id, name) end return id end
  function U.over(why)                            -- the call is over, whoever is left goes their way
    local c = U.case
    if not c then return end
    U.case = nil
    if c.mark then vh.marker_remove(c.mark) end
    if c.prompt then vh.note_close(c.prompt) end
    if c.panel then vh.note_close(c.panel) end
    for _, q in ipairs(c.people) do vh.after(2000, function() S.leave(q, "done") end) end
    log("calm call over: %s, %s", c.kind.id, why)
    H.schedule()
  end
  local function done(c, good, sum, text)
    if U.case ~= c then return end
    my.calm = my.calm + 1
    judged(good, sum, text)
    U.over(good == false and "a mistake" or "done")
  end
  local function talk(c, q, name, text, options, fn)
    if c.panel then return end
    c.panel = vh.talk{ped = q and q.ped, name = name, text = text, seconds = 45, options = options, on_answer = function(id) c.panel = nil; if U.case == c then fn(id) end end}
    if not c.panel then fn(nil) end
  end
  local TALK = {}
  function TALK.quarrel(c, q)
    c.heard = c.heard or {}
    local who = q.no
    if not (c.heard[1] and c.heard[2]) then
      return talk(c, q, "Person " .. who, c.of[who], {{id = "ok", text = "I have heard you"}}, function(id)
        if id then c.heard[who] = true; say(c.heard[1] and c.heard[2] and "you have heard both. Talk to one of them again to decide" or "now the other one") end
      end)
    end
    talk(c, q, "Your decision", "It is about " .. c.of.what .. ". Who is right?", {{id = "1", text = "The first one"}, {id = "2", text = "The second one"}, {id = "both", text = "Both go home"}}, function(id)
      if id == "both" then return done(c, nil, 120, "both go home, and nobody is happy") end
      local ok = tonumber(id) == c.of.right
      if id then done(c, ok, ok and c.kind.pay or 0, ok and "a fair decision" or "that was the wrong one. They will complain") end
    end)
  end
  function TALK.thief(c, q)
    if not c.asked then
      return talk(c, q, "Shoplifter", c.of[1], {{id = "shop", text = "Ask the shop"}, {id = "wait", text = "Wait here"}}, function(id) if id == "shop" then c.asked = true; say(c.of[2]) end end)
    end
    talk(c, q, "Your decision", c.of[2], {{id = "warn", text = "A warning"}, {id = "ticket", text = "A ticket"}, {id = "take", text = "Take them in"}}, function(id)
      if id then done(c, id == c.of.right, id == c.of.right and c.kind.pay or 0, id == c.of.right and "the shop agrees" or "the shop sees it differently, and your station too") end
    end)
  end
  function TALK.missing(c, q)
    talk(c, q, "The missing person", "Is my family looking for me? I only wanted to see the water. My battery is dead.", {{id = "call", text = "Call the family and wait"}, {id = "leave", text = "Leave them here"}}, function(id)
      if id == "call" then done(c, true, c.kind.pay, "the family is on the way") elseif id == "leave" then done(c, false, 0, "the family is still looking, and they heard of it") end
    end)
  end
  local function service(kind, at, text) vh.emit("service_ask", {id = "police-duty:" .. S.minute(), from = "police-duty", kind = kind, at = {x = at.x, y = at.y, z = at.z}, text = text}) end
  function TALK.help(c, q)
    talk(c, q, "Somebody who needs help", c.of[1], {{id = "ambulance", text = "Call an ambulance"}, {id = "water", text = "Something to drink, and shade"}, {id = "home", text = "Take care that they get home"}}, function(id)
      if not id then return end
      if id == "ambulance" then service("ambulance", S.pos(q.ped), "Somebody needs help") end
      if id == c.of.right then done(c, true, c.kind.pay, "that was the right thing")
      elseif id == "ambulance" then done(c, nil, 100, "they did not need it, but better so")
      else done(c, false, 0, "that did not help them. Somebody else had to come") end
    end)
  end
  local function parked()                         -- one that stands there, empty; found, not made
    local last = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    for _, car in ipairs(vh.nearby_vehicles(90, 24)) do
      if S.there(car) and car ~= last and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, -1) == true and S.far(S.pos(car), S.pos(S.me())) > 15 then return car end
    end
  end
  function TALK.parked(c)
    talk(c, nil, "A car on the wrong spot", "Nobody in it, no paper behind the glass. What do you do?", {{id = "ticket", text = "Write a ticket"}, {id = "tow", text = "Have it towed"}, {id = "leave", text = "Leave it"}}, function(id)
      if id == "ticket" then S.pose(S.me(), "notes"); vh.after(5000, function() local p = S.me(); if p then S.still(p) end done(c, true, c.kind.pay, "the ticket is behind the wiper") end)
      elseif id == "tow" then service("tow", c.at, "A car on the wrong spot"); done(c, nil, 100, "a tow truck is asked. A ticket would have done")
      elseif id == "leave" then done(c, false, 0, "it stands there tomorrow, too") end
    end)
  end
  -- Your dog, told by the mod Pet. While it follows a trail there is no answer either, so "with_ask" tells whether there is one at all.
  local pet, petAt = false, -1e9
  vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" then pet, petAt = (tonumber(v.n) or 0) > 0, vh.ticks() end end)
  local function nose(c)                          -- the prompt at the marker, once for each call
    c.nose = true
    c.prompt = vh.prompt{text = "Let your dog search", at = c.near, radius = 6, on_use = function()
      if U.case ~= c or c.trail then return end
      vh.note_close(c.prompt)
      c.prompt, c.trail = nil, vh.ticks()
      local p = S.pos(c.people[1].ped)
      vh.emit("with_ask", {})
      vh.emit("dog_trail", {x = p.x, y = p.y, z = p.z, from = "police-duty"})
      vh.after(2000, function() if U.case == c and c.trail and (petAt < c.trail or not pet) then c.trail = nil; say("there is no dog with you") end end)
    end}
  end
  vh.on("dog_trail_done", function(_, v)
    local c = U.case
    if type(v) ~= "table" or v.from ~= "police-duty" or not c or not c.trail then return end
    c.trail = nil
    say(v.ok == true and "your dog has found them" or "your dog does not search now")
    log("the dog's trail: %s", tostring(v.ok))
  end)
  local function some(list) return list[math.random(#list)] end
  -- A calm call; which: its id, or by chance. Call it from a timer. Answers whether one came.
  function U.calm(which)
    if not free() then return false end
    local kind
    for _, k in ipairs(KINDS) do if k.id == which then kind = k end end
    kind = kind or some(KINDS)
    local car = kind.id == "parked" and parked() or nil
    if kind.id == "parked" and not car then kind = KINDS[1] end
    if S.room() < kind.people then return false end
    local p = S.pos(S.me())
    local at = car and S.pos(car) or nil
    if not car then
      for _ = 1, 6 do                             -- beside a road, near, but not where you look
        local a = math.random() * 2 * math.pi
        local r = vh.road_near{x = p.x + math.cos(a) * 65, y = p.y + math.sin(a) * 65, z = p.z}
        if r and S.far(r, p) > 25 and S.far(r, p) < 105 and math.abs(r.z - p.z) < 20 and not S.seen(r) then at = {x = r.x + 5, y = r.y, z = r.z} break end
      end
    end
    if not at then return false end
    local c = {kind = kind, at = at, people = {}, since = vh.ticks(), of = kind.id == "quarrel" and some(QUARREL) or kind.id == "thief" and some(THIEF) or kind.id == "help" and some(HELP) or {}}
    U.case = c
    local pose = ({help = "ill", missing = "sit", quarrel = "arms"})[kind.id] or "wait"
    for i = 1, kind.people do
      local q = S.person{model = some(PEOPLE), at = {x = at.x + (i - 1) * 2.2, y = at.y, z = at.z}, heading = i == 1 and math.pi * 1.5 or math.pi / 2, pose = pose, text = kind.id == "quarrel" and "Person " .. i or "Talk", radius = 3,
        on_use = function(q) if U.case == c then TALK[kind.id](c, q) end end, gone = function(why) if U.case == c and why ~= "done" then say("they are gone"); U.over(why) end end}
      if not q then U.over("nobody could be placed"); return false end
      q.no = i
      c.people[i] = q
      vh.wait(400)
      if U.case ~= c then return false end
    end
    if car then c.prompt = vh.prompt{text = "Look at the car", at = {x = at.x, y = at.y, z = at.z}, radius = 4, on_use = function() if U.case == c then TALK.parked(c) end end} end
    -- somebody missing is somewhere around there, not on the spot
    c.near = kind.id == "missing" and {x = at.x + 12, y = at.y - 9, z = at.z} or nil
    if c.near then vh.emit("with_ask", {}) end
    c.mark = mark(c.near or at, kind.id == "missing" and "Seen around here" or "Call")
    vh.notify("Dispatch: " .. string.format(kind.text, c.of.what or "") .. (kind.id == "missing" and ". Seen last around the marker, sitting somewhere" or ". It is marked on the map"))
    log("calm call: %s", kind.id)
    return true
  end

  -- ---------------------------------------------------------------- a traffic stop of your own
  local NAMES = {"J. Ortega", "M. Whitfield", "R. Castellano", "D. Nguyen", "T. Baptiste", "K. Lindqvist", "S. Moreau", "L. Hargrove"}
  local FAULTS = {"none", "none", "expired", "car", "warrant"}
  local RIGHT = {none = "wave", expired = "ticket", car = "take", warrant = "take"}
  local function modelText(car)                   -- "Karin Sultan (sultan)" without the bracket; nil: the menu knows no name for it
    local name = vh.model_name(vh.model_key(car) or 0)
    return name and tostring(name):gsub(" %b()$", ""):sub(1, 40) or nil
  end
  local OTHERS = {"Sultan", "Buffalo", "Stanier", "Dominator", "Oracle"}
  function U.papers(car, fault)                   -- what is written on them
    local year = tonumber(n("CLOCK::GET_CLOCK_YEAR")) or 0
    local real, other = modelText(car) or "this car", OTHERS[1]
    for _, o in ipairs(OTHERS) do if not real:lower():find(o:lower(), 1, true) then other = o break end end
    return {name = some(NAMES), till = year + (fault == "expired" and -1 or math.random(1, 6)), year = year, car = fault == "car" and other or real, real = real, fault = fault}
  end
  local function story(who) return vh.has("story_person") and vh.story_person(who) == true end
  function U.ahead()                              -- the car in front of yours, with a driver who belongs to the street
    local ped = S.me()
    local mine = ped and S.car(ped)
    if not mine then return nil end
    local p, h = S.pos(mine), n("ENTITY::GET_ENTITY_HEADING", mine) or 0
    local best, far
    for _, car in ipairs(vh.nearby_vehicles(45, 24)) do
      if car ~= mine then
        local q = S.pos(car)
        local along = (q.x - p.x) * -math.sin(h) + (q.y - p.y) * math.cos(h)
        local side = math.abs((q.x - p.x) * math.cos(h) + (q.y - p.y) * math.sin(h))
        local who = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1)
        if along > 2 and along < 40 and side < 7 and who and who ~= 0 and who ~= ped and S.alive(who) and not story(who) and (not far or along < far) then best, far = {car = car, who = who}, along end
      end
    end
    return best
  end
  local function letGo(s)
    if S.there(s.car) then pcall(n, "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", s.car) end
    if S.alive(s.who) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s.who, false)
      if S.car(s.who) then n("TASK::TASK_VEHICLE_DRIVE_WANDER", s.who, s.car, 15.0, 786603, false) end
    end
    if S.there(s.who) then vh.release(s.who) end
    if S.there(s.car) then vh.release(s.car) end
  end
  function U.stopOver(why, keep)                  -- keep: the driver is somebody else's business now
    local s = U.stop
    if not s then return end
    U.stop = nil
    if s.mark then vh.marker_remove(s.mark) end
    if s.panel then vh.note_close(s.panel) end
    if not keep then letGo(s) elseif S.there(s.car) then vh.release(s.car) end
    log("traffic stop over: %s", why)
  end
  function U.flash(forced)                        -- forced: the checkpoint's car {car, who}
    if U.stop then return say("finish the traffic stop first") end
    if H.call() or U.case then return say("finish the current call first") end
    local why = U.why(2)
    if why then return say(why) end
    if not S.free() then return say("not now") end
    local a = forced or U.ahead()
    if not a then return say("no car ahead of you. Drive up behind one, within 40 m") end
    local s = {car = a.car, who = a.who, since = vh.ticks(), state = "stopping", fault = some(FAULTS)}
    if s.fault == "car" and not modelText(s.car) then s.fault = "none" end      -- nobody could see that the papers are for another one
    U.stop = s
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", s.car, true, true)
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", s.who, true, true)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s.who, true)
    n("VEHICLE::BRING_VEHICLE_TO_HALT", s.car, 10.0, 10, false, false)
    s.mark = vh.marker_add_for(s.car, "objective")
    if s.mark then vh.marker_colour(s.mark, "light_blue"); vh.marker_name(s.mark, "Traffic stop") end
    say("they pull over. Walk to the window")
    return true
  end
  local WHY = {none = "their papers were in order", expired = "their licence has run out", car = "the papers belong to another car", warrant = "there was a warrant for them"}
  local function decide(s, id)
    if id == "radio" then
      s.radio = true
      S.pose(S.me(), "phone")
      return vh.after(3000, function()
        local p = S.me()
        if p then S.still(p) end
        if U.stop ~= s then return end
        vh.notify("Dispatch: " .. (s.fault == "warrant" and s.papers.name .. " is wanted. There is a warrant" or "nothing on " .. s.papers.name))
        U.window(s)
      end)
    end
    if not id then return U.stopOver("no answer") end
    local good = RIGHT[s.fault] == id or s.fault == "expired" and id == "warn"
    my.stops = (my.stops or 0) + 1
    if id == "take" and good then
      U.stopOver("arrest", true)
      judged(true, 0, "right: " .. WHY[s.fault])
      return H.arrest(s.who, {text = s.fault == "car" and "somebody in a car that is not theirs" or "somebody with a warrant", pay = 450})
    end
    judged(good, good and (id == "ticket" and 200 or id == "warn" and 90 or 120) or 0, good and "right: " .. WHY[s.fault] or "a mistake: " .. WHY[s.fault])
    U.stopOver(id)
  end
  function U.window(s)                            -- the papers, and what you make of them
    if s.panel then return end
    local a = s.papers or U.papers(s.car, s.fault)
    s.papers = a
    local text = string.format("%s. Licence valid until the end of %d. The papers are for: %s.%s You see: %s, and it is %d.", a.name, a.till, a.car, s.radio and (s.fault == "warrant" and " The radio: a warrant." or " The radio: nothing.") or "", a.real, a.year)
    s.panel = vh.talk{ped = s.who, name = "Traffic stop", text = text, seconds = 60, options = {{id = "radio", text = "Ask the radio", why = s.radio and "You did" or nil}, {id = "wave", text = "All in order, drive on"}, {id = "warn", text = "A warning"}, {id = "ticket", text = "A ticket"}, {id = "take", text = "Arrest them"}},
      on_answer = function(id) s.panel = nil; if U.stop == s then decide(s, id) end end}
    if not s.panel then U.stopOver("no panel") end
  end
  local function stopTick(now)
    local s = U.stop
    if not s then return end
    if not S.there(s.car) or not S.alive(s.who) then return U.stopOver("they are gone", true) end
    local d = S.far(S.pos(s.car), S.pos(S.me()))
    if d > 150 or now - s.since > 240000 then say("the traffic stop is off, you were gone"); return U.stopOver("too far") end
    if s.state == "stopping" then
      if n("ENTITY::GET_ENTITY_SPEED", s.car) < 0.5 then s.state = "stopped"
      elseif now - s.since > 20000 then say("they do not stop. Let them go"); return U.stopOver("did not stop") end
    elseif s.state == "stopped" and d < 4.5 and not driving() then
      s.state = "window"
      U.window(s)
    end
  end

  -- ---------------------------------------------------------------- the report
  local report                                     -- {f, no, right, panel}
  function U.report(f)                            -- f: {what, car, armed, pay}
    if not cfg.report or report then return end
    vh.after(3500, function()
      if report or driving() or not S.free() or H.call() then return log("no report: not now") end
      report = {f = f, no = 0, right = 0}
      U.nextQuestion()
    end)
  end
  local WHAT = {"a shoplifter running from a store", "a pickpocket working the crowd", "an armed robbery suspect", "a mugger with a knife", "a car thief on foot"}
  function U.nextQuestion()
    local r = report
    if not r then return end
    r.no = r.no + 1
    if r.no > 3 then
      report = nil
      my.reports[#my.reports + 1] = {at = S.minute() + 120, right = r.right, pay = r.f.pay}
      save()
      return say("the report is in: the verdict comes in two hours of the game")
    end
    local q, options, right
    if r.no == 1 then
      local others = {}
      for _, w in ipairs(WHAT) do if w ~= r.f.what then others[#others + 1] = w end end
      q, right, options = "What were they wanted for?", "a", {{id = "a", text = r.f.what}, {id = "b", text = some(others)}}
      if math.random(2) == 1 then options[1], options[2] = options[2], options[1] end
    elseif r.no == 2 then q, right, options = "How did you get them?", r.f.car and "car" or "foot", {{id = "foot", text = "On foot the whole time"}, {id = "car", text = "After a car chase"}}
    else q, right, options = "Did they have a weapon?", r.f.armed and "yes" or "no", {{id = "yes", text = "Yes"}, {id = "no", text = "No"}} end
    options[#options + 1] = {id = "stop", text = "No report"}
    r.panel = vh.talk{name = "Your report", side = "Question " .. r.no .. " of 3", text = q, seconds = 40, options = options, on_answer = function(id)
      if report ~= r then return end
      r.panel = nil
      if not id or id == "stop" then report = nil; return say("no report. The arrest is paid all the same") end
      if id == right then r.right = r.right + 1 end
      U.nextQuestion()
    end}
    if not r.panel and report == r then report = nil end
  end
  function U.verdicts()                           -- what has come in: called once a second
    local now = S.minute()
    for i = #my.reports, 1, -1 do
      local r = my.reports[i]
      if r.at - now > 1440 then r.at = now + 120 end      -- an older save was loaded
      if now >= r.at then
        table.remove(my.reports, i)
        save()
        if r.right == 3 then U.standing(3); U.reward(math.floor((r.pay or 300) * 0.4), "guilty. Your report held")
        elseif r.right == 2 then say("guilty, but your report had a hole")
        else U.standing(-3); say("not guilty. Your report did not hold") end
      end
    end
  end

  -- ---------------------------------------------------------------- a shift
  local stations = {}
  for line in (vh.read_file("stations.txt") or ""):gmatch("[^\r\n]+") do
    local x, y, z, name = line:match("^police|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
    if x then stations[#stations + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
  end
  U.stations = stations
  local LONG = 15                                 -- real minutes
  function U.nearest(p, most) local best, d; for _, s in ipairs(stations) do local far = S.far(p, s); if far <= (most or 1e9) and (not d or far < d) then best, d = s, far end end return best, d end
  local prompt, promptAt, promptEnd
  local function hidePrompt() if prompt then vh.note_close(prompt) end prompt, promptAt = nil, nil end
  function U.shift() return shift end
  function U.begin()
    if shift then return say("you are on a shift") end
    if not U.clean() then return say("your own record is not clean. No shift for you") end
    shift = {since = vh.ticks(), good = 0, bad = 0, arrests = H.arrests()}
    U.taken = nil
    H.duty(true)
    say("the shift begins. " .. LONG .. " real minutes, then back to a station")
    log("shift begins")
  end
  function U.finish()
    local s = shift
    if not s then return end
    shift = nil
    H.duty(false)
    local minutes = math.min(LONG, (vh.ticks() - s.since) / 60000)
    local caught = H.arrests() - s.arrests
    local stars = math.max(0, math.min(5, 3 + math.min(2, (caught + s.good) // 2) - s.bad))
    if minutes < LONG * 0.8 then stars = math.min(stars, 2) end
    local sum, paid = math.floor(minutes * 40), 0
    if sum > 0 then paid = U.reward(sum, string.format("the shift is over: %d arrests, %d calls well done, %d mistakes", caught, s.good, s.bad)) else say("the shift is over") end
    vh.emit("job_over", {from = "police-duty", id = "shift", title = "A shift with the police", pay = paid, good = stars >= 3, stars = stars, minutes = math.floor(minutes)})
    log("shift over after %.1f min, %d stars", minutes, stars)
  end
  vh.on("job_ask", function()
    local p = S.me()
    local s = p and U.nearest(S.pos(p))
    if not s or vh.mission() == true then return end
    local why = shift and "You are on a shift" or not U.clean() and "Your own record is not clean" or nil
    vh.emit("job_offer", {from = "police-duty", id = "shift", title = "A shift with the police", pay = math.floor(S.wage(LONG * 40)), minutes = LONG, place = s.name, at = {x = s.x, y = s.y, z = s.z}, rank = H.rank(), ranks = #H.ranks, ok = why == nil, why = why})
  end)
  vh.on("job_take", function(_, v)
    if type(v) ~= "table" or v.from ~= "police-duty" or v.id ~= "shift" then return end
    local p = S.me()
    local s = p and U.nearest(S.pos(p))
    if not s then return end
    U.taken = true
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = "police-duty"})
    say("begin your shift at " .. s.name)
  end)
  local function shiftTick(now)
    if shift and now - shift.since > LONG * 60000 and not shift.told then shift.told = true; say("your shift is over. End it at a station, or on the page") end
    local at = S.pos(S.me())
    local s = not driving() and S.free() and not H.call() and (U.taken or shift or cfg.station) and U.nearest(at, 45) or nil
    if s ~= promptAt or s and promptEnd ~= (shift ~= nil) then
      hidePrompt()
      if s then
        promptAt, promptEnd = s, shift ~= nil
        prompt = vh.prompt{text = shift and "End your shift" or "Begin a shift", at = {x = s.x, y = s.y, z = at.z}, radius = 30, on_use = function() hidePrompt(); if shift then U.finish() else U.begin() end end}
      end
    end
  end

  -- ---------------------------------------------------------------- what a rank opens
  function U.investigate()
    local why = U.why(3)
    if why then return say(why) end
    if my.caseDay == S.day() then return say("one case a day. Tomorrow there is another") end
    my.caseDay = S.day()
    my.cases = (my.cases or 0) + 1
    save()
    vh.emit("case_open", {id = "duty-" .. my.cases, title = "A file from your station"})
    say("a file is on your desk. The mod Cases has it, if it is on")
  end
  function U.dog(d, c, now)                       -- true: the dog has them. d: metres to the suspect who runs
    if c.kind.armed or d > 25 or H.rank() < 4 or U.why(4) then return false end
    if now - (c.petAsked or -1e9) > 5000 then c.petAsked = now; vh.emit("with_ask", {}) end
    if not pet or now - petAt > 10000 then return false end
    c.dogSince = c.dogSince or now
    if now - c.dogSince < 4000 then return false end
    say("your dog has them. Walk up and cuff them")
    return true
  end
  function U.delegate()                           -- rank 6: another unit takes the call, for a third of its pay
    local why = U.why(6)
    if why then return say(why) end
    local c = H.call()
    if not c then return say("no call") end
    local sum = math.floor(c.kind.pay / 3)
    H.close("Police duty: another unit takes it")
    vh.after(20000, function() U.reward(sum, "the other unit has them") end)
  end

  -- ---------------------------------------------------------------- in testing: the siren on your own car, and a checkpoint
  local siren                                      -- {car, at}
  local function sound(car, on)
    for _, name in ipairs({"VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "VEHICLE::_0xBF8DB1700AE93DC1", "VEHICLE::_0x1B9107B9A2DDFF65"}) do pcall(n, name, car, on) end
    pcall(n, "VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", car, not on)
  end
  function U.siren(on)
    if siren then if S.there(siren.car) then sound(siren.car, false) end siren = nil end
    if not on then return end
    if not cfg.siren then return say("the siren is switched off on the page") end
    local ped = S.me()
    local car = ped and S.car(ped)
    if not car then return say("sit in a car first") end
    siren = {car = car, at = -1e9}
    log("siren asked for on %s", modelText(car) or "a car without a name")
  end
  function U.sirenOn() return siren ~= nil end
  local function sirenTick(now)
    if not siren then return end
    if not S.there(siren.car) or S.car(S.me()) ~= siren.car then return U.siren(false) end
    if now - siren.at < 2000 then return end
    siren.at = now
    sound(siren.car, true)
    if not siren.told then siren.told = true; log("siren: the game says %s", tostring(n("VEHICLE::IS_VEHICLE_SIREN_ON", siren.car))) end
  end
  local point                                      -- {at, set, mark, seen, count, till}
  function U.point() return point end
  function U.pointOver(why)
    local p = point
    if not p then return end
    point, p.over = nil, true
    if p.set then S.strike(p.set) end
    if p.mark then vh.marker_remove(p.mark) end
    log("checkpoint over: %s, %d cars", why, p.count)
  end
  function U.checkpoint()                         -- from a timer: it is built one by one
    if point then return U.pointOver("taken away") end
    if not cfg.checkpoint then return say("the checkpoint is switched off on the page") end
    local why = U.why(5)
    if why then return say(why) end
    if not free() then return say("not now") end
    if driving() then return say("get out first, and stand beside the road") end
    local p = S.pos(S.me())
    local at, h = vh.road_near{x = p.x, y = p.y, z = p.z}
    if not at or S.far(at, p) > 25 then return say("no road here") end
    h = math.rad(h or 0)
    local mine = {at = {x = at.x, y = at.y, z = at.z}, count = 0, seen = {}, till = vh.ticks() + 600000}
    point = mine
    local list = {}
    for i = 0, 3 do                               -- four cones along the edge, 3 m from the middle of the road
      local along = (i - 1.5) * 4
      list[#list + 1] = {model = {"prop_am_roadcone_01a", "prop_am_roadcone_01b"}, at = {x = at.x + math.cos(h) * 3 - math.sin(h) * along, y = at.y + math.sin(h) * 3 + math.cos(h) * along, z = at.z}, heading = h}
    end
    mine.mark = mark(mine.at, "Your checkpoint")
    mine.set = S.things(list)
    if mine.over then if mine.set then S.strike(mine.set) end return end
    say("the checkpoint stands. The next car stops, walk to its window. Press the row again to take it away")
    log("checkpoint: %d cones", mine.set and #mine.set or 0)
  end
  local function pointTick(now)
    local p = point
    if not p then return end
    if now > p.till then return U.pointOver("ten minutes") end
    if S.far(p.at, S.pos(S.me())) > 60 then return U.pointOver("you left") end
    if U.stop or U.case or H.call() or now < (p.next or 0) then return end
    for _, car in ipairs(vh.nearby_vehicles(30, 16)) do
      local who, key = S.there(car) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1), tostring(car)
      if who and who ~= 0 and who ~= S.me() and not p.seen[key] and S.alive(who) and S.far(S.pos(car), p.at) < 22 and not story(who) then
        p.seen[key], p.count, p.next = true, p.count + 1, now + 15000
        return U.flash({car = car, who = who})
      end
    end
  end

  -- ---------------------------------------------------------------- once a second
  function U.tick(now)
    local ped = S.me()
    if not ped or vh.paused() then return end
    if not S.alive(ped) or vh.mission() == true then
      U.over("not now"); U.stopOver("not now"); U.pointOver("not now"); U.siren(false); hidePrompt()
      return
    end
    local c = U.case
    if c then
      if c.near and c.mark and pet and not c.nose then nose(c) end
      if S.far(c.at, S.pos(ped)) > 160 then say("the call goes to another unit"); U.over("too far")
      elseif now - c.since > 420000 then say("the call timed out"); U.over("time") end
    end
    stopTick(now)
    shiftTick(now)
    sirenTick(now)
    pointTick(now)
    U.verdicts()
  end
  function U.halt()                               -- switched off, or a load
    if report and report.panel then vh.note_close(report.panel) end
    report, shift, U.taken = nil, nil, nil
    U.over("stopped"); U.stopOver("stopped"); U.pointOver("stopped"); U.siren(false); hidePrompt()
  end
  return U
end
