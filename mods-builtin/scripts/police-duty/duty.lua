-- Police duty, the days without a hunt: calm calls, a traffic stop of your own, the report after an arrest, a shift from a station, and
-- what a rank opens. The hunt itself stays in main.lua.
--   standing       0 to 100, begins at 50. Right decisions lift it, mistakes cost. Under 30 the special tasks stay closed
--   a clean record without it no special task either: the register is asked ("may_ask"), and it says why and what helps. Nobody
--                  keeps one: clean. An open matter, a conviction, sealed ones too, and probation speak against you as long as they last
--   calm calls     a quarrel (hear both, then decide), a shoplifter, somebody missing, a car parked wrong, somebody who needs help
--                  with your dog beside you (the mod Pet) a missing person is found by its nose: "dog_trail" out, "dog_trail_done" back
--   traffic stop   from rank 2: the car ahead is brought to a halt, you walk to the window and read the papers. Sometimes something is wrong
--                  with them: run out, for another car, or the radio knows of a warrant. The driver is somebody of the street, never of the story
--   the report     three questions about the arrest. Two game hours later the verdict: right answers bring four tenths more. Whoever was
--                  searched after the cuffs (search.lua) brings a fourth question, and then all right brings six tenths
--   the charges    (charges.lua, in testing) instead of the questions: what they are charged with and how each charge stands. What fits is
--                  chosen already. The verdict waits until no call runs, one at a time
--   the duty book  (book.lua) hears of every calm call, traffic stop, perfect report and shift from here, of arrests from main.lua
--   a shift        begins and ends at a police station (stations.txt), fifteen real minutes, paid by the minute on top
--                  It begins at a desk in the station, with an officer of ours (stationroom.lua, inside.lua; in testing). Only Hamlet has
--                  rooms, the other 19 borrow them. Does the game not let you in, it is outside. kit.lua: the uniform and the car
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
  -- The one place that knows is asked every 20 seconds and when something changes there; an answer older than 45 seconds counts no more.
  local answer, answerAt = nil, -1e9
  local function ask() vh.emit("may_ask", {id = "police-duty.badge", from = "police-duty", what = "Police work", need = {clean = true}}) end
  vh.on("may", function(_, v) if type(v) == "table" and v.id == "police-duty.badge" then answer, answerAt = v, vh.ticks() end end)
  vh.on("register_changed", function() vh.after(300, ask) end)
  vh.every(20000, function() if not vh.paused() then ask() end end)
  vh.after(1500, ask)
  function U.unclean()                            -- why the police do not take you: the reason and what helps in one text, or nil
    local off = H.inquiry and H.inquiry.off()
    if off then return off end
    if not answer or answer.ok ~= false or vh.ticks() - answerAt > 45000 then return nil end
    return (type(answer.why) == "string" and answer.why or "Your own record is not clean") .. (type(answer.help) == "string" and ". " .. answer.help or "")
  end
  function U.clean() return U.unclean() == nil end
  function U.why(rank)                            -- what is missing for a task of this rank, or nil
    if H.rank() < rank then return "This needs the rank " .. H.ranks[rank] end
    local past = U.unclean()
    if past then return past end
    if my.standing < 30 then return "Your standing is too low. Calm calls lift it" end
  end
  local R = load(vh.read_file("stationroom.lua"), "=stationroom")()(vh, {n = n, S = S, I = load(vh.read_file("inside.lua"), "=inside")(), id = "police-duty", log = function(text) log("%s", text) end})
  U.room = R
  local W = load(vh.read_file("window.lua"), "=window")()(vh)
  function U.ask(t) return W.talk(t) end          -- a question as a window, for the other files
  function U.unask(q) W.close(q) end
  local K                                          -- kit.lua, loaded with the shift below
  local function free()
    if not S.free() or R.here() or H.bringing() then return false end
    return U.case == nil and U.stop == nil and H.call() == nil and not (H.scene and H.scene.on()) and not (H.city and H.city.on())
  end
  U.free = free
  -- Money for a decision: as the pay of an arrest, 10 % more for each rank.
  local shift
  function U.reward(sum, what)
    sum = math.max(1, math.min(5000, math.floor(S.wage(sum) * (1 + 0.1 * (H.rank() - 1)) * cfg.pay / 100)))
    local ok, why = vh.cash_add(sum)
    if not ok then ok, why = vh.bank_add(sum) end      -- a full wallet
    if ok then H.earn(sum); vh.emit("income", {from = "police-duty", what = "police work", sum = sum, kind = "wage", t = S.minute()}) end
    say(ok and what .. ". $" .. sum or what .. ", not paid: " .. tostring(why))
    return ok and sum or 0
  end
  local function judged(good, sum, text)           -- good: true, false or nil (neither); -> what was paid
    if good == false then U.standing(-5) elseif good then U.standing(4) end
    if shift then local k = good == false and "bad" or "good"; shift[k] = shift[k] + 1 end
    if sum > 0 then return U.reward(sum, text) end
    say(text)
    return 0
  end
  U.judged = judged
  function U.wrong() U.standing(-5); if shift then shift.bad = shift.bad + 1 end end      -- a mistake that is no decision
  function U.alive() U.standing(2); if shift then shift.good = shift.good + 1 end end      -- somebody armed, brought in alive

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
  local more                                      -- more.lua: loud music and a drunk at a car
  local function mark(at, name) local id = vh.marker_add(at, "objective"); if id then vh.marker_colour(id, "light_blue"); vh.marker_name(id, name) end return id end
  function U.over(why)                            -- the call is over, whoever is left goes their way
    local c = U.case
    if not c then return end
    U.case = nil
    if c.mark then vh.marker_remove(c.mark) end
    if c.prompt then vh.note_close(c.prompt) end
    if c.panel then vh.note_close(c.panel) end
    for _, q in ipairs(c.people) do if q ~= c.keep then vh.after(2000, function() S.leave(q, "done") end) end end
    log("calm call over: %s, %s", c.kind.id, why)
    H.schedule()
  end
  local function done(c, good, sum, text)
    if U.case ~= c then return end
    my.calm = my.calm + 1
    local paid = judged(good, sum, text)
    H.book.add(string.format(c.kind.text, c.of.what or ""), good == false and "mistake" or good and "right" or "neither", paid)
    if good then H.book.count("calm") end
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
      return talk(c, q, "Shoplifter", c.of[1], {{id = "shop", text = "Ask the shop"}, {id = "wait", text = "Wait here"}}, function(id) if id == "shop" then c.asked = true; say(c.of[2]) elseif id == "wait" then say("they wait. Ask the shop what it saw") end end)
    end
    talk(c, q, "Your decision", c.of[2], {{id = "warn", text = "A warning"}, {id = "ticket", text = "A ticket"}, {id = "take", text = "Take them in"}}, function(id)
      if not id then return end
      local good = id == c.of.right
      local taken = good and id == "take" and S.alive(q.ped)
      if taken then c.keep = q end
      done(c, good, good and c.kind.pay or 0, good and "the shop agrees" or "the shop sees it differently, and your station too")
      if taken then                               -- until 2026-12-25 "take them in" let them walk away
        local ped = q.ped                         -- off the stage, but not given back to the game: main.lua does that when its call closes
        q.ped = nil; S.leave(q, "arrested", "stay"); q.ped = ped      -- (given back here, the menu takes them away once they are 70 m off and unseen)
        H.arrest(ped, {text = "somebody who took something from a shop", pay = 150, has = {"goods"}})
      end
    end)
  end
  function TALK.missing(c, q)
    talk(c, q, "The missing person", "Is my family looking for me? I only wanted to see the water. My battery is dead.", {{id = "call", text = "Call the family and wait"}, {id = "leave", text = "Leave them here"}}, function(id)
      if id == "call" then done(c, true, c.kind.pay, "the family is on the way") elseif id == "leave" then done(c, false, 0, "the family is still looking, and they heard of it") end
    end)
  end
  local asks = 0                                 -- the minute of the game alone gave two asks of one minute the same id
  local function service(kind, at, text) asks = asks + 1; vh.emit("service_ask", {id = "police-duty:" .. S.minute() .. ":" .. asks, from = "police-duty", kind = kind, at = {x = at.x, y = at.y, z = at.z}, text = text}) end
  -- The tow service of City services (tow.lua there): the car of somebody you arrested, once they are on their way, and the whole road by your order.
  function U.towAway(car)
    if not S.there(car) then return end
    local key, at = tostring(car), S.pos(car)
    vh.after(20000, function()
      local now = S.there(car) and S.pos(car)
      if not now or not at or n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, -1) ~= true or S.far(now, at) > 8 then return end
      asks = asks + 1
      vh.emit("service_ask", {id = "police-duty:car" .. asks, from = "police-duty", kind = "tow", car = key, to = "pound", police = true, at = {x = at.x, y = at.y, z = at.z}})
    end)
  end
  local order                                    -- the id of the one you asked for
  function U.orderTow()
    local p = S.me()
    if not p then return end
    if not H.onDuty() then return say("only on duty") end
    asks = asks + 1
    order = "police-duty:road" .. asks
    local mine, at = order, S.pos(p)
    vh.emit("service_ask", {id = mine, from = "police-duty", kind = "tow", clear = true, at = {x = at.x, y = at.y, z = at.z}})
    vh.after(1500, function() if order == mine then order = nil say("nobody answers. No tow truck is free") end end)
  end
  vh.on("service_state", function(_, v)
    if type(v) ~= "table" or not order or v.id ~= order then return end
    order = nil
    if v.state == "none" then say("control: no tow truck, " .. tostring(v.text)) else say("control: a tow truck is on its way. Broken cars around you go first") end
  end)
  local function ambulance(c, q)                  -- they stay until somebody is with them, not until two seconds after you called
    local at = S.pos(q.ped)
    c.keep = q
    local gone
    local function go(how, text)
      if gone then return end
      gone = true
      if text then say(text) end
      S.leave(q, "done", how)
    end
    H.medics(q.ped, 60, function(state)
      if gone then return end
      if state == "none" then                     -- without Hospital a paramedic of City services looks after them
        local id = "police-duty:help:" .. vh.ticks()
        U.help = {id = id, on = function(now) if now == "none" then go(nil, "no ambulance gets through. A friend picks them up") elseif now == "gone" then go() end end}
        vh.emit("service_ask", {id = id, from = "police-duty", kind = "ambulance", at = {x = at.x, y = at.y, z = at.z}, text = "Somebody needs help"})
        vh.after(1500, function() if U.help and U.help.id == id and not U.help.heard then U.help.on("none") end end)
      elseif state ~= "coming" then go("stay") end      -- the medics have them now
    end)
    vh.after(300000, function() go() end)
  end
  vh.on("service_state", function(_, v)
    local h = U.help
    if h and type(v) == "table" and v.id == h.id then h.heard = true; h.on(v.state) end
  end)
  function TALK.help(c, q)
    talk(c, q, "Somebody who needs help", c.of[1], {{id = "ambulance", text = "Call an ambulance"}, {id = "water", text = "Something to drink, and shade"}, {id = "home", text = "Take care that they get home"}}, function(id)
      if not id then return end
      if id == "ambulance" then ambulance(c, q) end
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
    talk(c, nil, "A car on the wrong spot", "Nobody in it, no paper behind the glass. What do you do?", {{id = "ticket", text = "Write a ticket"}, {id = "tow", text = "Have it towed", why = not (vh.better and vh.better.running("city-services")) and "No tow truck is free" or nil}, {id = "leave", text = "Leave it"}}, function(id)
      if id == "ticket" then S.pose(S.me(), "notes"); vh.after(5000, function() local p = S.me(); if p then S.still(p) end done(c, true, c.kind.pay, "the ticket is behind the wiper") end)
      elseif id == "tow" then service("tow", c.at, "A car on the wrong spot"); done(c, nil, 100, "a tow truck is asked. A ticket would have done")
      elseif id == "leave" then done(c, false, 0, "it stands there tomorrow, too") end
    end)
  end
  more = load(vh.read_file("more.lua"), "=more")()({S = S, KINDS = KINDS, TALK = TALK, talk = talk, done = done, say = say, arrest = function(ped, kind) H.arrest(ped, kind) end})
  U.more = more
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
  function U.spot(r, least, most)                 -- beside a road, about so far away, but not where you look; or nil
    -- On your level: on 2026-12-27 an officer on foot began 17 m above you, on the bridge over the street, and never came
    local p = S.pos(S.me())
    for _ = 1, 6 do
      local a = math.random() * 2 * math.pi
      local q, degrees = vh.road_near{x = p.x + math.cos(a) * r, y = p.y + math.sin(a) * r, z = p.z}
      if q and S.far(q, p) > least and S.far(q, p) < most and math.abs(q.z - p.z) < math.max(3, r / 10) and not S.seen(q) then return S.beside(q, nil, degrees, 5) end
    end
  end
  -- A calm call; which: its id, or by chance. Call it from a timer. Answers whether one came.
  function U.calm(which)
    if not free() or H.inquiry.off() then return false end
    local kind
    for _, k in ipairs(KINDS) do if k.id == which then kind = k end end
    if not kind then
      local list = {}
      for _, k in ipairs(KINDS) do if more.fits(k) then list[#list + 1] = k end end
      kind = some(list)
    end
    local car = (kind.id == "parked" or kind.id == "drunk") and parked() or nil
    if (kind.id == "parked" or kind.id == "drunk") and not car then kind = KINDS[1] end
    if S.room() < kind.people then return false end
    local at = kind.id == "drunk" and n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = -1.8, y = 0.2, z = 0.0}) or car and S.pos(car) or U.spot(65, 25, 105)
    if not at then return false end
    local c = {kind = kind, at = at, people = {}, since = vh.ticks(), of = kind.id == "quarrel" and some(QUARREL) or kind.id == "thief" and some(THIEF) or kind.id == "help" and some(HELP) or kind.id == "noise" and some(more.NOISE) or kind.id == "drunk" and some(more.DRUNK) or {}}
    U.case = c
    local pose = ({help = "ill", missing = "sit", quarrel = "arms", drunk = "stressed"})[kind.id] or "wait"
    for i = 1, kind.people do
      local q = S.person{model = some(PEOPLE), at = {x = at.x + (i - 1) * 2.2, y = at.y, z = at.z}, heading = i == 1 and math.pi * 1.5 or math.pi / 2, pose = pose, text = kind.id == "quarrel" and "Person " .. i or kind.id == "noise" and (i == 1 and "The one with the music" or "The neighbour") or "Talk", radius = 3,
        on_use = function(q) if U.case == c then TALK[kind.id](c, q) end end, gone = function(why) if U.case == c and why ~= "done" then say("they are gone"); U.over(why) end end}
      if not q then U.over("nobody could be placed"); return false end
      q.no = i
      c.people[i] = q
      vh.wait(400)
      if U.case ~= c then return false end
    end
    if car and kind.id == "parked" then c.prompt = vh.prompt{text = "Look at the car", at = {x = at.x, y = at.y, z = at.z}, radius = 4, on_use = function() if U.case == c then TALK.parked(c) end end} end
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
  local CARRY = {car = {"tools", "goods"}, warrant = {"pistol", "knife", "goods", "tools"}}      -- what a dog smells in their car; the search after the cuffs finds the same
  local RIGHT = {none = "wave", expired = "ticket", car = "take", warrant = "take", speed = "ticket"}
  local function modelText(car)                   -- "Karin Sultan (sultan)" without the bracket; nil: the menu knows no name for it
    local name = vh.model_name(vh.model_key(car) or 0)
    return name and tostring(name):gsub(" %b()$", ""):sub(1, 40) or nil
  end
  local OTHERS = {"Sultan", "Buffalo", "Stanier", "Dominator", "Oracle"}
  function U.papers(car, fault)                   -- what is written on them
    local year = tonumber(n("CLOCK::GET_CLOCK_YEAR")) or 0
    if year > 0 and year < 2000 then year = year + 56 end      -- the game counts from 1970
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
  local function loose(s)                         -- a car that is only brought to a halt creeps on after two seconds: it is fixed while you talk
    if s.fixed and S.there(s.car) then n("ENTITY::FREEZE_ENTITY_POSITION", s.car, false) end
    s.fixed = nil
  end
  local function letGo(s)
    if S.there(s.car) then pcall(n, "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", s.car) end
    if S.alive(s.who) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s.who, false)
      if S.car(s.who) then n("TASK::TASK_VEHICLE_DRIVE_WANDER", s.who, s.car, 15.0, H.drives.calm, false) end
    end
    vh.release(s.who) vh.release(s.car)          -- also of who is gone: the menu holds 64 for a mod and no more
  end
  -- For as long as the stop lasts the game clears neither of the two away. The car first: the menu calls a car one of the story as soon as a mod
  -- holds the driver. No: why, and nothing is held.
  local function claim(s)
    local ok, why = vh.adopt(s.car)
    if not ok then return false, why end
    ok, why = vh.adopt(s.who)
    if not ok then vh.release(s.car) return false, why end
    return true
  end
  local NOT = {story = "not this one, the story needs them", mission = "not this one, they have something else to do", taken = "not this one, they have something else to do", gone = "they are gone"}
  local steps = load(vh.read_file("steps.lua"), "=steps")()(vh, H, S, U)
  U.steps = steps
  local move = load(vh.read_file("move.lua"), "=move")()(vh, H, S, U)
  U.move = move
  function U.stopOver(why, keep)                  -- keep: the driver is somebody else's business now
    local s = U.stop
    if not s then return end
    U.stop = nil
    if s.mark then vh.marker_remove(s.mark) end
    if s.panel then W.close(s.panel) end
    move.over(s)
    loose(s)
    if steps.over(s, keep) then pcall(n, "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", s.car)      -- the driver goes back to the car first
    elseif not keep then letGo(s) else vh.release(s.car) end
    log("traffic stop over: %s", why)
  end
  function U.flash(forced)                        -- forced: the checkpoint's car {car, who}, or with said the one the radar has measured
    if U.stop then return say("finish the traffic stop first") end
    if H.call() or U.case or H.scene.on() then return say("finish the current call first") end
    local why = U.why(2)
    if why then return say(why) end
    if not S.free() then return say("not now") end
    local a = forced or U.ahead()
    if not a then return say("no car ahead of you. Drive up behind one, within 40 m") end
    local s = {car = a.car, who = a.who, since = vh.ticks(), state = "stopping", fault = some(FAULTS)}
    local filed = H.check.fault(s.car)            -- the radio has told you about this one already: they find the same
    if filed then s.fault = filed end
    if s.fault == "car" and not modelText(s.car) then s.fault = "none" end      -- nobody could see that the papers are for another one
    H.radar.slow()
    local ours, no = claim(s)
    if not ours then
      log("no traffic stop, the menu does not give us the car and the driver: %s", tostring(no))
      return (not forced or forced.said) and say(NOT[no] or "nobody more can be held now - try again in a moment") or nil      -- at your checkpoint the next one comes
    end
    s.pace = H.radar.take(s.car)                  -- measured by the radar: a reason of its own, unless their papers are worse
    if s.pace and s.fault == "none" then s.fault = "speed" end
    s.like = H.lookout.take(s.car)                -- it fits what the radio described: {text, right}
    if s.like then s.fault = s.like.right and (modelText(s.car) and "car" or "warrant") or s.fault == "expired" and "expired" or s.pace and "speed" or "none" end
    if filed and filed ~= "none" and not (s.like and s.like.right) then s.fault = filed end
    H.check.found(s.car, s.fault)
    steps.begin(s)
    U.stop = s
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s.who, true)
    n("VEHICLE::BRING_VEHICLE_TO_HALT", s.car, 10.0, 10, false, false)
    s.mark = vh.marker_add_for(s.car, "objective")
    if s.mark then vh.marker_colour(s.mark, "light_blue"); vh.marker_name(s.mark, "Traffic stop") end
    say("they pull over. Walk to the window")
    return true
  end
  -- What people keep of it: Street life has the one list of who comes back days later, and sends them. Without it nothing happens.
  -- how: ticket, arrest, hurt, dead or mercy; o: {name, what, fair, nature, kin}
  local HOT = {runs = true, shoots = true, drunk = true, knife = true}
  function U.remember(how, ped, o)
    if not S.there(ped) then return end
    vh.emit("duty_memory", {from = "police-duty", how = how, key = S.keep(ped), name = o.name, what = o.what, fair = o.fair ~= false, area = S.area(S.pos(ped)), kin = o.kin == true, hot = HOT[o.nature] or o.nature == nil and math.random(100) <= 30 or false})
  end
  local WHY = {none = "their papers were in order", expired = "their licence has run out", car = "the papers belong to another car", warrant = "there was a warrant for them", speed = "you measured it"}
  function U.heard(s)                             -- what the radio says about them
    if s.like and s.like.right then return "that is the car from the report. It belongs to somebody else" end
    return (s.fault == "warrant" and s.papers.name .. " is wanted. There is a warrant" or "nothing on " .. s.papers.name) .. (s.like and ". The car from the report is another one" or "")
  end
  local function decide(s, id)
    if steps.take(s, id) then return end
    if id == "radio" then
      s.radio = true
      S.pose(S.me(), "phone")
      return vh.after(3000, function()
        local p = S.me()
        if p then S.still(p) end
        if U.stop ~= s then return end
        vh.notify("Dispatch: " .. U.heard(s))
        U.window(s)
      end)
    end
    if id == "dog" then
      s.dog = true
      if not H.k9.order("sniff", s.car, s.carries ~= nil, function(ok, found)
        if U.stop ~= s then return end
        s.smelt = ok and (found and "growls" or "nothing") or nil
        say(not ok and "your dog does not work now" or found and "your dog growls at the car: there is something in it" or "your dog finds nothing")
        U.window(s)
      end) then say("there is no dog with you") U.window(s) end
      return
    end
    if not id then return U.stopOver("no answer") end
    local good = RIGHT[s.fault] == id or s.fault == "expired" and id == "warn" or s.fault == "speed" and id == "warn" and not H.radar.far(s.pace)
    local known, reason = steps.judge(s, id)      -- what your steps have shown counts before the papers
    if known ~= nil then good = known end
    reason = reason or WHY[s.fault]
    my.stops = (my.stops or 0) + 1
    if id == "take" and good then
      if steps.cuffs(s) then return end
      U.stopOver("arrest", true)
      judged(true, 0, "right: " .. reason)
      local kind = steps.kind(s) or {text = s.fault == "car" and "somebody in a car that is not theirs" or s.fault == "warrant" and "somebody with a warrant" or "somebody from a traffic stop", pay = 450}
      kind.has, kind.name, kind.proof = s.carries and {s.carries} or s.steps and {"nothing"} or nil, s.steps and s.papers.name or nil, s.found ~= nil or nil
      U.towAway(s.car)                             -- it stands there without anybody now
      return H.arrest(s.who, kind)
    end
    if id == "ticket" then U.remember("ticket", s.who, {name = s.papers.name, what = "a ticket", fair = good}) elseif id == "warn" and good then U.remember("mercy", s.who, {name = s.papers.name, what = "a warning"}) end
    local paid = judged(good, good and (id == "ticket" and 200 or id == "warn" and 90 or 120) or 0, good and "right: " .. reason or "a mistake: " .. reason)
    H.book.add("a traffic stop", good and "right" or "mistake", paid)
    U.stopOver(id)
  end
  function U.window(s)                            -- the papers, and what you make of them
    if s.panel then return end
    local a = s.papers or U.papers(s.car, s.fault)
    s.papers = a
    if s.carries == nil and CARRY[s.fault] then s.carries = some(CARRY[s.fault]) end      -- once: the dog, both searches and the one after the cuffs find the same
    local text = string.format("%s. Licence valid until the end of %d. The papers are for: %s.%s You see: %s, and it is %d.", a.name, a.till, a.car, s.radio and (s.like and s.like.right and " The radio: it is the car." or s.fault == "warrant" and " The radio: a warrant." or " The radio: nothing.") or "", a.real, a.year)
    local w = {icon = "card", says = false, sub = a.name, facts = {{"Licence until the end of", a.till}, {"The papers are for", a.car}, {"You see", a.real},
      {"The year", a.year}, {"The radio said", not s.radio and "not asked" or s.fault == "warrant" and "a warrant" or "nothing", tone = s.radio and s.fault == "warrant" and "bad" or nil}}}
    if s.like then
      table.insert(w.facts, 1, {"The radio looks for", s.like.text, tone = "warn"})
      if s.radio and s.like.right then w.facts[#w.facts][2], w.facts[#w.facts].tone = "it is the car", "bad" end
    end
    if s.pace then
      text = H.radar.tell(s.pace, text)
      table.insert(w.facts, 1, {"You measured", H.radar.words(s.pace), tone = "warn"})
    end
    if s.smelt then w.facts[#w.facts + 1] = {"Your dog", s.smelt, tone = s.smelt == "growls" and "bad" or nil} end
    steps.facts(s, w.facts)
    if s.reply then text, w.says, s.reply = s.reply .. " " .. text, s.reply, nil end
    local dog = H.k9.dog() and {id = "dog", text = "Let your dog sniff at the car", why = s.dog and "It did" or nil} or nil
    s.panel = W.talk{window = w, ped = s.who, name = "Traffic stop", text = text, seconds = 60, options = steps.options(s, {{id = "radio", text = "Ask the radio", why = s.radio and "You did" or nil}, {id = "wave", text = "All in order, drive on"}, {id = "warn", text = "A warning"}, {id = "ticket", text = "A ticket"}, {id = "take", text = "Arrest them"}, dog}),
      on_answer = function(id) s.panel = nil; if U.stop == s then decide(s, id) end end}
    if not s.panel then U.stopOver("no panel") end
  end
  local function stopTick(now)
    local s = U.stop
    if not s then return end
    if not S.there(s.car) or not S.alive(s.who) then return U.stopOver("they are gone") end
    local d = S.far(S.pos(s.car), S.pos(S.me()))
    if d > (s.move and 320 or 150) or now - s.since > 240000 then say("the traffic stop is off, you were gone"); return U.stopOver("too far") end
    if steps.tick(s, now, d) then return end
    if U.stop ~= s or move.tick(s, now) then return end
    if s.state == "stopping" then
      if n("ENTITY::GET_ENTITY_SPEED", s.car) < 0.5 then s.state, s.fixed = "stopped", true; n("ENTITY::FREEZE_ENTITY_POSITION", s.car, true)
      elseif now - s.since > 20000 then say("they do not stop. Let them go"); return U.stopOver("did not stop") end
    elseif s.state == "stopped" and d < 4.5 and not driving() and not s.place then
      s.state = "window"
      U.window(s)
    end
  end

  -- ---------------------------------------------------------------- the report
  local report                                     -- {f, no, right, panel}; with charges {f, offer, panel}
  local LAW = load(vh.read_file("charges.lua"), "=charges")()()
  for _, r in ipairs(my.reports) do if type(r) == "table" then r.charges = LAW.clean(r.charges) end end
  my.words = tonumber(my.words) or 0
  local function filed(r)
    report = nil
    local list = {}
    for _, x in ipairs(r.offer) do if x.pick then list[#list + 1] = {id = x.id, level = x.level} end end
    if #list == 0 then return say("no report. The arrest is paid all the same") end
    local f = r.f
    f.filed = {at = S.minute() + (f.late and 1440 or 120), charges = list, words = my.words, pay = f.pay, what = f.what, name = f.name, look = f.look, nature = f.nature, no = f.no}
    my.reports[#my.reports + 1] = f.filed
    my.words = LAW.words(list, my.words)
    save()
    log("%d charges filed, only your word so far: %d", #list, my.words)
    say(f.late and "the charges are filed. The court has the last word, and you hear it tomorrow" or "the charges are filed: the verdict comes in two hours of the game")
  end
  local TONE = {[0] = "bad", [1] = "warn", [2] = "good"}
  local function charge(r)                        -- the window: a click takes a charge in or out
    local options = {}
    for _, x in ipairs(r.offer) do
      local stands = vh.translate(LAW.LEVEL[x.level])
      options[#options + 1] = {id = x.id, text = vh.translate(x.text) .. ": " .. stands, short = x.text, sub = stands .. ". " .. vh.translate(x.why), right = x.pick and "charged" or nil, tone = x.pick and TONE[x.level] or nil}
    end
    options[#options + 1] = {id = "file", text = "File it like this"}
    options[#options + 1] = {id = "stop", text = "No report"}
    r.panel = W.talk{window = {icon = "note", paper = true}, name = "Your report", text = "What do you charge them with?", seconds = 60, options = options, on_answer = function(id)
      if report ~= r then return end
      r.panel = nil
      if id == "stop" then report = nil return say("no report. The arrest is paid all the same") end
      if not id or id == "file" then return filed(r) end      -- no answer: what is chosen by now
      for _, x in ipairs(r.offer) do if x.id == id then x.pick = not x.pick end end
      charge(r)
    end}
    if not r.panel and report == r then filed(r) end
  end
  local function court(r)                         -- the verdict about charges
    local v = LAW.verdict(r.charges, {words = r.words, before = r.no ~= nil}, function() return math.random(100) end)
    local function names(ids) local out = {} for _, id in ipairs(ids) do out[#out + 1] = vh.translate(LAW.get(id).text) end return table.concat(out, ", ") end
    local who = r.name or vh.translate(r.what or "somebody you arrested")
    if v.standing ~= 0 then U.standing(v.standing) end
    log("verdict: %d held, %d fell, %d days, standing %+d", #v.held, #v.fell, v.days, v.standing)
    if v.guilty then
      U.reward(math.floor((r.pay or 300) * v.share), string.format("%s, guilty of: %s. %d days", who, names(v.held), v.days))
      if #v.fell == 0 then H.book.count("reports") else vh.after(3000, function() say("the court dropped: " .. names(v.fell)) end) end
    else
      say(string.format("%s: not guilty, nothing of it held", who))
      H.known.free(r)
    end
  end
  function U.drop(f)                              -- they were let go: no report about them, not even one that is filed already
    f.letGo = true
    if report and report.f == f then
      local panel = report.panel
      report = nil
      if panel then W.close(panel) end
    end
    for i = #my.reports, 1, -1 do if f.filed ~= nil and my.reports[i] == f.filed then table.remove(my.reports, i) save() end end
  end
  function U.report(f)                            -- f: {what, car, armed, pay, found}; found: a thing of search.lua, nil when nobody searched them
    if not cfg.report or report then return end
    local function open()
      if f.letGo then return end
      if H.asks.holds() then return vh.after(2000, open) end      -- you still talk to them (asks.lua): what they say belongs into it
      if report or driving() or not S.free() or H.call() then return log("no report: not now") end
      if cfg.charges then report = {f = f, offer = LAW.offer(f)} return charge(report) end
      report = {f = f, no = 0, right = 0, of = f.found and 4 or 3}
      U.nextQuestion()
    end
    vh.after(3500, open)
  end
  local WHAT = {"a shoplifter running from a store", "a pickpocket working the crowd", "an armed robbery suspect", "a mugger with a knife", "a car thief on foot"}
  function U.nextQuestion()
    local r = report
    if not r then return end
    r.no = r.no + 1
    if r.no > r.of then
      report = nil
      r.f.filed = {at = S.minute() + (r.f.late and 1440 or 120), right = r.right, of = r.of, pay = r.f.pay, what = r.f.late and r.f.what or nil, name = r.f.name, look = r.f.late and r.f.look or nil, nature = r.f.late and r.f.nature or nil, no = r.f.no}
      my.reports[#my.reports + 1] = r.f.filed
      save()
      if r.f.late then return say("the report is in. The court has the last word, and you hear it tomorrow") end
      return say("the report is in: the verdict comes in two hours of the game")
    end
    local q, options, right
    if r.no == 1 then
      local others = {}
      for _, w in ipairs(WHAT) do if w ~= r.f.what then others[#others + 1] = w end end
      q, right, options = "What were they wanted for?", "a", {{id = "a", text = r.f.what}, {id = "b", text = some(others)}}
      if math.random(2) == 1 then options[1], options[2] = options[2], options[1] end
    elseif r.no == 2 and r.f.used then q, right, options = "What did you use?", r.f.used, {{id = "words", text = "Words were enough"}, {id = "run", text = "I ran after them"}, {id = "stun", text = "The stun gun"}, {id = "gun", text = "A gun"}}
    elseif r.no == 2 then q, right, options = "How did you get them?", r.f.car and "car" or "foot", {{id = "foot", text = "On foot the whole time"}, {id = "car", text = "After a car chase"}}
    elseif r.no == 3 then q, right, options = "Did they have a weapon?", r.f.armed and "yes" or "no", {{id = "yes", text = "Yes"}, {id = "no", text = "No"}}
    else                                          -- the thing itself among two others
      q, right, options = "What did you find on them?", r.f.found, {}
      local mine, others = nil, {}
      for _, t in ipairs(H.things) do if t.id == right then mine = t else others[#others + 1] = t end end
      for _ = 1, 2 do local t = table.remove(others, math.random(#others)); options[#options + 1] = {id = t.id, text = t.name} end
      table.insert(options, math.random(3), {id = right, text = mine and mine.name or "Nothing"})
    end
    options[#options + 1] = {id = "stop", text = "No report"}
    r.panel = W.talk{window = {icon = "note", paper = true, facts = {{kind = "bar", text = string.format("Question %d of %d", r.no, r.of), value = r.no / r.of}}}, name = "Your report", side = string.format("Question %d of %d", r.no, r.of), text = q, seconds = 40, options = options, on_answer = function(id)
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
      if now >= r.at and r.charges and type(r.charges) == "table" then
        if not H.call() and S.free() and not driving() then      -- in peace, and one at a time
          table.remove(my.reports, i)
          save()
          return court(r)
        end
      elseif now >= r.at then
        table.remove(my.reports, i)
        save()
        local of = tonumber(r.of) or 3            -- reports of an older version had three questions
        if r.right >= of then
          U.standing(3)
          U.reward(math.floor((r.pay or 300) * (of == 4 and 0.6 or 0.4)), r.name and string.format("%s: guilty. Your report held", r.name) or "guilty. Your report held")
          H.book.count("reports")
        elseif r.right >= 2 then say("guilty, but your report had a hole")
        else
          U.standing(-3)
          say(r.name and string.format("%s: not guilty. Your report did not hold", r.name) or "not guilty. Your report did not hold")
          H.known.free(r)                         -- out again, and they know you
        end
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
  function U.tired() return shift ~= nil and shift.told == true end      -- the time is up: no more calls, only the way back
  K = load(vh.read_file("kit.lua"), "=kit")()(vh, {n = n, cfg = cfg, log = log, say = say, wrong = function(text) U.wrong() say(text) end}, S, H.free)
  U.kit = K
  -- How you come to work ("body" of Needs, said every few seconds; what is switched off there is nil). In testing: not seen in the game yet.
  local body, bodyAt = nil, -1e9
  vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
  function U.drunk() return vh.ticks() - bodyAt < 30000 and (tonumber(body.drunk) or 0) >= 40 end
  function U.begin(s)                             -- s: the station it begins at
    if shift then return say("you are on a shift") end
    if U.drunk() then return say("you have been drinking. Sober up first") end
    if S.working() then return say("first finish the job you are doing") end      -- a job of another mod runs ("job_on")
    local past = U.unclean()
    if past then return say((past:gsub("^Your", "your")) .. ". No shift for you") end
    shift = {since = vh.ticks(), good = 0, bad = 0, arrests = H.arrests()}
    U.taken = nil
    H.duty(true)
    say("the shift begins. " .. LONG .. " real minutes, then back to a station")
    log("shift begins")
    if H.arc.started(s) then vh.after(5000, function() if shift and not H.call() and not H.scene.on() then H.arc.say(H.arc.word()) end end) end
    K.begin(s)
    if cfg.stun and not H.stun.failed then say("a stun gun is there for you. The mod's page or its key takes it") end
  end
  function U.ended(s, fell, other)                -- you were shot down, the game was loaded, or (other) another one is played: the shift is over, and you hear of it
    if other then log("shift over: another one is played") return say("somebody else is played now, so your shift is over. A new one begins at a station") end
    if not fell then log("shift over: a load") return say("your shift ended with the load. A new one begins at a station") end
    say("you were hurt, so your shift is over. The minutes are paid")
    U.finish(s)
  end
  function U.finish(old)                          -- old: a shift that was cut off
    local s = old or shift
    if not s then return end
    shift = nil
    local became = not old and H.arc.sum() or {}      -- what became of the people of today, when the desk has not said it already
    H.arc.over()
    if #became > 0 then vh.after(4000, function() if S.free() and not H.call() then H.arc.say(became) end end) end
    K.over("the shift is over")
    H.duty(false)
    local minutes = math.min(LONG, (vh.ticks() - s.since) / 60000)
    local caught = H.arrests() - s.arrests
    local stars = math.max(0, math.min(5, 3 + math.min(2, (caught + s.good) // 2) - s.bad))
    if minutes < LONG * 0.8 then stars = math.min(stars, 2) end
    local sum, paid = math.floor(minutes * 40), 0
    if sum > 0 then paid = U.reward(sum, string.format("the shift is over: %d arrests, %d calls well done, %d mistakes", caught, s.good, s.bad)) else say("the shift is over") end
    vh.emit("job_over", {from = "police-duty", id = "shift", title = "A shift with the police", pay = paid, good = stars >= 3, stars = stars, minutes = math.floor(minutes), why = old and "cut short" or nil})
    log("shift over after %.1f min, %d stars", minutes, stars)
    if stars == 5 then H.book.count("shifts") end
  end
  vh.on("job_ask", function()
    local p = S.me()
    local s = p and U.nearest(S.pos(p))
    if not s or vh.mission() == true then return end
    local why = shift and "You are on a shift" or U.unclean()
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
  local function desk(s)                          -- the prompt at a station: you go in, and without a way in it is done on the spot
    local function go() if shift then U.finish() else U.begin(s) end end
    if not cfg.inside or not R.at(s, true) or not shift and U.unclean() then return go() end
    local why = R.why()
    if why then log("desk: outside, %s", why) return go() end
    local mine = shift
    vh.after(0, function()
      local x, no = R.open{name = "Desk officer", caption = "Police station", window = W, way = "evidence", still = function() return cfg.inside and shift == mine and not H.call() end}
      if not x and no == R.STAYED then return say(mine and "you stay on your shift" or "no shift then") end
      if not x then if shift == mine and S.free() then go() end return end
      local id
      local paper = {title = "Your shift", icon = "shield", look = "counter", facts = function() return H.desk.facts(mine, LONG, math.floor(S.wage(LONG * 40))) end}
      if mine then
        paper.says = "Back again? Your book, please."
        id = R.ask(x, string.format("Back again? Your book, please. %d arrests, %d calls well done, %d mistakes.", H.arrests() - mine.arrests, mine.good, mine.bad), {{id = "go", text = "That is my shift"}, {id = "no", text = "I stay on for a while"}}, 40, paper)
        if id == "go" then for _, t in ipairs(H.arc.sum(true)) do if R.here() == x and not x.closing then R.ask(x, t, {{id = "ok", text = "I see"}}, 20) end end end
      else id = R.ask(x, "You are on the list. " .. LONG .. " minutes, and the radio finds you. Ready?", {{id = "go", text = "I'm ready"}, {id = "no", text = "Not today"}}, 40, paper)
        if id == "go" and H.arc.begin(s) then for _, t in ipairs(H.arc.word()) do if R.here() == x and not x.closing then R.ask(x, t, {{id = "ok", text = "I'll keep my eyes open"}}, 20) end end end
      end
      R.close(x)
      if shift ~= mine or H.call() or not S.alive(S.me()) or vh.mission() == true then return end
      if id == "go" or R.failed and id == nil then go() else say(mine and "you stay on your shift" or "no shift then") end
    end)
  end
  local function shiftTick(now)
    if shift and now - shift.since > LONG * 60000 and not shift.told then shift.told = true; say("your shift is over. End it at a station, or on the page") end
    local at = S.pos(S.me())
    local s = not driving() and S.free() and not R.here() and not H.call() and not H.scene.on() and not H.inquiry.talking() and not H.bringing() and (U.taken or shift or cfg.station) and U.nearest(at, 45) or nil
    local sorry = not shift and H.inquiry.canTalk()      -- off duty after a shot: no shift, but a talk
    if s ~= promptAt or s and promptEnd ~= (sorry and "talk" or shift ~= nil) then
      hidePrompt()
      if s then
        promptAt, promptEnd = s, sorry and "talk" or shift ~= nil
        prompt = vh.prompt{text = sorry and "Talk about what happened" or shift and "End your shift" or "Begin a shift", at = {x = s.x, y = s.y, z = at.z}, radius = 30, on_use = function() hidePrompt(); if sorry then H.inquiry.desk() else desk(s) end end}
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
  local DELEGATED = 20000                         -- ms until the other unit has them
  local loads = 0                                 -- another game, or another wallet. A death is neither, where the menu says that it was one
  vh.on("player_spawned", function(_, v) if type(v) ~= "table" or v.why ~= "death" then loads = loads + 1 end end)
  local handAt = -1e9                             -- when the last call was handed over
  local HAND = 600000                             -- ms: a call handed over again and again was money without end
  function U.delegate()                           -- rank 6: another unit takes the call, for a third of its pay
    local why = U.why(6)
    if why then return say(why) end
    local c = H.call()
    if not c then return say("no call") end
    if vh.ticks() - handAt < HAND then return say("the other units are busy. Take this one yourself") end
    handAt = vh.ticks()
    local sum = math.floor(c.kind.pay / 3)
    H.close("Police duty: another unit takes it")
    local mine, was = shift, loads               -- paid in the game it was earned in, and in the same shift: not after a load
    vh.after(DELEGATED, function() if shift == mine and loads == was then U.reward(sum, "the other unit has them") end end)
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
    local ped = S.me()
    local car = ped and S.car(ped)
    if not cfg.siren and not (car and car == K.car()) then return say("the siren is switched off on the page") end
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
      H.k9.stop(); U.over("not now"); H.scene.over("not now"); H.city.halt("not now"); U.stopOver("not now"); steps.homes(0, true); U.pointOver("not now"); U.siren(false); hidePrompt()
      if vh.mission() == true then K.over("a mission") end
      return
    end
    K.tick(ped)
    local c = U.case
    if c then
      if c.near and c.mark and pet and not c.nose and not c.panel then nose(c) end
      if S.far(c.at, S.pos(ped)) > 160 then say("the call goes to another unit"); U.over("too far")
      elseif now - c.since > 420000 then say("the call timed out"); U.over("time") end
    end
    H.k9.tick(now)
    H.scene.tick(now)
    H.known.tick(now)
    H.city.tick(now)
    H.inquiry.tick(now)
    H.arc.tick(now)
    stopTick(now)
    shiftTick(now)
    sirenTick(now)
    pointTick(now)
    U.verdicts()
  end
  function U.halt()                               -- switched off, or a load
    if report and report.panel then W.close(report.panel) end
    report, shift, U.taken = nil, nil, nil
    K.over("stopped")
    H.k9.stop(); U.over("stopped"); H.scene.over("stopped"); H.city.halt("stopped"); H.inquiry.over("stopped"); H.arc.over(); U.stopOver("stopped"); steps.homes(0, true); U.pointOver("stopped"); U.siren(false); hidePrompt()
  end
  return U
end
