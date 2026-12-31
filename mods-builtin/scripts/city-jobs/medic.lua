-- The ambulance call of City jobs: from the alarm to the hand-over. main.lua gives it a call and asks it four times a second.
-- Two ways, chosen by the row "Real cases" (care):
--   off   as it was: five seconds beside them, three questions about blood, breathing and consciousness, the ride for whoever is badly off
--   on    in testing, not yet seen in the game: thirteen conditions (medic_cases.lua). The caller says something, not always right. You look,
--         ask and measure, which takes seconds while their state goes on, treat with your hands or out of a bag with a stock that a hospital
--         fills, and decide: let them go, take them along calmly or with the siren, or leave them to another ambulance. Calling ahead helps.
--         On the way something may happen: stop and act, or drive on. At the hospital the doctor asks what it was and what you gave, and the
--         next day you hear what became of them (medic_after.lua). People who are not easy, places that are not safe, several hurt and the calls
--         of the city: medic_scene.lua
-- A call of the new kind has folk = {q, ...}: the people of it, each a state out of medic_cases.lua with ped and over = "free", "crew", "ride" or "lost".
-- H: call(), set(call), cfg(), clear(), finish(text, pay, stars), noSpawn(), mark(at, name, colour), roadSpot(near, far), beside(at, h, side),
--    person(at), seconds(s), siren(on), kneel(on), layDown(ped, here), lastCar(), working(), job(), hospitals(), KNOWN, S, J, ID

return function(vh, H)
  local M = {}
  local S, J, ID = H.S, H.J, H.ID
  local function n(name, ...) return vh.native(name, ...) end
  local pos, flat, alive = S.pos, S.far, S.alive
  local function using(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
  local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
  local function log(...) vh.log("city-jobs: " .. string.format(...)) end
  local function say(text) vh.notify("Ambulance: " .. text) end
  local C = load(vh.read_file("medic_cases.lua"), "=medic_cases")()(vh)
  local after = load(vh.read_file("medic_after.lua"), "=medic_after")()(vh, H)
  local scene                                      -- medic_scene.lua, below
  local TOUCH, REACH = 2.6, 3.6                    -- beside them; and still beside them while you work

  -- ---------------------------------------------------------------- somebody another mod told us of
  local hurt                                       -- {ped = text, at, since}
  local function hurtNearby(p)
    if not hurt or vh.ticks() - hurt.since > 60000 or flat(p, hurt.at) > 900 then hurt = nil; return nil end
    for _, q in ipairs(vh.nearby_people(120, 48)) do
      if tostring(q) == hurt.ped and alive(q) and (hurt.ours or not (vh.has("story_person") and vh.story_person(q))) then hurt = nil; return q end
    end
  end

  -- ---------------------------------------------------------------- the bag
  local bag = vh.store.get("bag", {})
  local function stock(id) local most = C.acts[id].bag return most and C.clamp(math.floor(tonumber(bag[id]) or most), 0, most) end
  local function missing() local c = 0 for id, a in pairs(C.acts) do if a.bag then c = c + a.bag - stock(id) end end return c end
  local function fill() bag = {} vh.store.set("bag", bag) end
  local function use(id) local s = stock(id) if s then bag[id] = math.max(0, s - 1) vh.store.set("bag", bag) end end
  function M.bagText()
    local out = {}
    for _, group in ipairs({"wounds", "medicine"}) do for _, id in ipairs(C.groups[group]) do if stock(id) == 0 then out[#out + 1] = C.acts[id].text end end end
    return missing() == 0 and "full" or #out == 0 and "a few things used" or "empty: " .. table.concat(out, ", ")
  end
  local shelf                                      -- the prompt at a hospital: {id, at}
  local function shelfAway() if shelf then vh.note_close(shelf.id) shelf = nil end end
  local function atHospital()
    local p = S.me()
    local at = p and pos(p)
    if shelf and (not at or flat(at, shelf.at) > 8 or missing() == 0 or not H.working()) then shelfAway() end
    if shelf or not at or not H.working() or H.job() ~= 2 or H.call() or not H.cfg().care or missing() == 0 then return end
    local near = J.near(H.hospitals(), at, 0, 70)[1]
    local car = using(p)
    if not near or car and n("ENTITY::GET_ENTITY_SPEED", car) > 0.7 then return end
    local id = vh.prompt{text = "Fill up the bag", at = {x = at.x, y = at.y, z = at.z}, radius = 6, on_use = function() shelfAway() fill() say("the bag is full again") end}
    if id then shelf = {id = id, at = at} end
  end

  -- ---------------------------------------------------------------- the call
  local nextCase                                   -- tests: what the next one has, as for C.new
  local function newCase() local o = nextCase or {drugs = H.cfg().drugs} nextCase = nil return C.new(o) end
  function M.start()
    local cfg = H.cfg()
    local p = pos(S.me())
    local other = hurtNearby(p)
    local at, h, d
    if other then at = pos(other); d = flat(at, p) else at, h, d = H.roadSpot(200, 600) end
    if not at then return end
    local spot = other and at or H.beside(at, h, 5.0)
    local who = other or H.person(spot)
    if not who then return H.noSpawn() end
    n("TASK::TASK_STAND_STILL", who, -1)            -- they collapse as you come near
    local time = (60 + d / 9) * cfg.time / 100
    local call = {kind = 2, at = spot, till = H.seconds(time), held = 0, people = {who}, pay = 250 + d / 3, state = "help", condition = 60 + math.random(0, 35), need = 20}
    H.set(call)
    H.mark(spot, "Patient", "green")
    if not cfg.care then return vh.notify(string.format("Ambulance: someone collapsed %s away - be there in %d s", J.dist(d), math.floor(time))) end
    local q = not nextCase and not other and scene.case() or newCase()
    q.ped, q.given = who, other ~= nil
    call.folk, call.condition = {q}, q.condition
    if not other then scene.begin(call, at, h) elseif not cfg.people then q.temper = nil end
    say(string.format("a call, %s away - be there in %d s", J.dist(d), math.floor(time)))
    vh.note{kind = "info", title = "What the caller says", text = q.said, seconds = 9}
    log("ambulance call: %s, condition %.0f, hospital %s", q.id, q.condition, q.hospital)
  end

  -- ================================================================ as it was: five seconds, three questions
  local FINDINGS = {
    {cases = {{"Blood: a deep cut on the arm, it bleeds heavily.", "press"}, {"Blood: only a few scratches.", "on"}},
     options = {{id = "press", text = "Press on the wound"}, {id = "on", text = "Nothing to do here, go on"}, {id = "water", text = "Give them water"}}},
    {cases = {{"Breathing: no breath to feel.", "massage"}, {"Breathing: fast and shallow.", "sit"}, {"Breathing: calm and even.", "on"}},
     options = {{id = "massage", text = "Heart massage"}, {id = "sit", text = "Raise the upper body"}, {id = "on", text = "Nothing to do here, go on"}}},
    {cases = {{"Consciousness: no answer, the eyes stay closed.", "side"}, {"Consciousness: they answer, but slowly.", "talk"}},
     options = {{id = "side", text = "Recovery position"}, {id = "talk", text = "Keep talking to them"}, {id = "up", text = "Help them stand up"}}},
  }
  -- Three quick questions. All right: half the time. Each wrong one: 15 off their condition. No answer: neither.
  local function examine(i)
    local c = H.call()
    if i == 1 then c.finds = {math.random(2), math.random(3), 0}; c.finds[3] = c.finds[2] == 1 and 1 or math.random(2); c.right = 0 end
    local f = FINDINGS[i]
    if not f then
      c.ask = nil
      if c.right == 3 then c.need = 10; vh.notify("Ambulance: well done, they get better quickly")
      elseif c.wrong then vh.notify("Ambulance: that was not right, their condition is at " .. math.floor(c.condition) .. " %") end
      return
    end
    local case = f.cases[c.finds[i]]
    c.ask = vh.talk{ped = c.people[1], name = "Patient", text = case[1], side = math.floor(c.condition) .. " %", options = f.options, seconds = 15, on_answer = function(id)
      if H.call() ~= c then return end
      if id == case[2] then c.right = c.right + 1
      elseif id then c.wrong = true; c.condition = math.max(5, c.condition - 15) end
      examine(i + 1)
    end}
  end
  local function backOnFeet(now)
    local call = H.call()
    local left = math.max(0, call.till - now) / 1000
    return H.finish("Ambulance: the patient is back on their feet", call.pay + left * 2, math.max(3, math.ceil(call.condition / 20)))
  end
  local function carAndSeat(here)                  -- your vehicle within 40 m, a free seat in it, and the nearest hospital
    local car = H.lastCar()
    car = car and there(car) and flat(pos(car), here) < 40 and car or nil
    local goal = J.near(H.hospitals(), here, 0, 5000)[1]
    if not car or not goal then return end
    for i = 2, 0, -1 do if i < n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) then return car, i, goal end end
  end
  local function askHospital(who, condition, ours)       -- the part Hospital may send its own -> the id of the question
    local at, id = H.call().at, ID .. ":" .. vh.ticks() .. ":" .. tostring(who)
    vh.emit("hospital_ask", {id = id, from = ID, who = "person", ped = tostring(who), ours = ours ~= false, hurt = math.floor(100 - condition), at = {x = at.x, y = at.y, z = at.z}})
    return id
  end
  local function getIn(who, car, seat, goal, now)
    local call = H.call()
    call.state, call.car, call.seat, call.since, call.goal, call.way = "load", car, seat, now, goal[1], goal[2]
    n("TASK::TASK_ENTER_VEHICLE", who, car, 12000, seat, 1.0, 1)
  end
  local function treated(now, here)
    local call = H.call()
    local who = call.people[1]
    n("TASK::CLEAR_PED_TASKS", who, true, false)
    n("PED::REVIVE_INJURED_PED", who)
    H.kneel(false)
    if not H.cfg().hospital or call.condition >= 75 then return backOnFeet(now) end
    local car, seat, goal = carAndSeat(here)
    if car then
      getIn(who, car, seat, goal, now)
      return vh.notify("Ambulance: they need a hospital - they get in with you")
    end
    call.state, call.since = "handed", now         -- no seat for them
    call.ride = askHospital(who, call.condition)
  end
  local function jolts(here)                       -- calm driving helps, a crash and a hard stop do not -> speed, was it hard, how much it cost
    local call = H.call()
    if call.open and flat(here, call.at) < H.KNOWN then      -- the road before the hospital: from far away it was not known
      call.open, call.at = nil, J.kerb(call.goal, 0)
      if call.mark then vh.marker_move(call.mark, call.at) end
    end
    local v = n("ENTITY::GET_ENTITY_SPEED", call.car)
    local health = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", call.car) or 1.0
    if health <= 1.5 then health = health * 1000 end
    local jolt = math.abs(v - (call.v or v))
    local cost = (jolt > 6 and 3 or 0) + math.max(0, (call.health or health) - health) / 10
    call.v, call.health = v, health
    return v, jolt > 3 or v > 32, cost
  end
  local function ride(now, here)
    local call = H.call()
    if not using(call.people[1]) then return backOnFeet(now) end
    local v, hard, cost = jolts(here)
    call.condition = call.condition - (hard and 0.12 or 0.03) - cost
    if call.condition <= 0 then return H.finish("Ambulance: the patient did not make it") end
    if flat(here, call.at) < 30 and v < 0.7 then
      local c = math.floor(call.condition)
      return H.finish(string.format("Ambulance: handed over at %s, condition %d %%", call.goal.name, c), call.pay + call.way / 8 + c * 3, math.max(1, math.ceil(c / 20)))
    end
  end
  local function loading(now, who)                 -- they get in; -> true when the ride begins, "gone" when there is nothing to get into any more
    local call = H.call()
    if not there(call.car) or n("ENTITY::IS_ENTITY_DEAD", call.car) then return "gone" end      -- wrecked or taken away meanwhile: it waited for ever
    if using(who) then
      call.state = "ride"
      call.at, call.open = J.kerb(call.goal, 0), call.way > H.KNOWN
      call.till = now + 600000
      H.mark(call.at, call.goal.name, "green")
      return true
    end
    if now - call.since > 13000 then n("PED::SET_PED_INTO_VEHICLE", who, call.car, call.seat); call.since = now end      -- a door in the way: straight in
  end
  local function plain(now, p, here)
    local call = H.call()
    local who = call.people[1]
    if not alive(who) then return H.finish("Ambulance: the patient did not make it", nil, nil, not S.byYou(who)) end      -- somebody else, or the game took them away
    if call.state == "load" then
      local how = loading(now, who)
      if how == "gone" then return H.finish("Ambulance: another crew takes them to the hospital", call.pay, 4) end
      if how then vh.notify(string.format("Ambulance: to %s, %s - drive calmly, condition %d %%", call.goal.name, J.dist(call.way), math.floor(call.condition))) end
      return
    elseif call.state == "ride" then return ride(now, here)
    elseif call.state == "handed" then
      if call.taken and (call.taken == "over" or now - call.since > 90000) then
        return H.finish("Ambulance: another crew takes them to the hospital", call.pay, 4)
      elseif not call.taken and now - call.since > 1500 then return backOnFeet(now) end
      return
    end
    if call.ask then call.till = call.till + 250; return end      -- the clock waits while you look at them
    if now > call.till then return H.finish("Ambulance: too late - another ambulance took them") end
    if (call.nextDown or 0) < now then call.nextDown = now + (H.layDown(who, here) and 6000 or 1000) end   -- lies down as you come near
    if flat(here, pos(who)) < TOUCH and n("PED::IS_PED_ON_FOOT", p) then
      call.held = call.held + 1
      if call.held == 1 then
        vh.notify("Ambulance: stay with them")
        H.kneel(true)
        if H.cfg().findings and not call.asked then call.asked = true; examine(1) end
      end
      if call.held >= call.need then return treated(now, here) end
    elseif call.held > 0 then call.held = math.max(0, call.held - 2); if call.held == 0 then H.kneel(false) end end
  end

  -- ================================================================ real cases
  local decide, leave                              -- below
  local function open(c) local k = 0 for _, q in ipairs(c.folk) do if not q.over then k = k + 1 end end return k end
  local GROUPS = {{"measure", "Measure ..."}, {"wounds", "For wounds ..."}, {"medicine", "Medicine ..."}, {"hands", "With your hands ..."}}
  local function options(q, menu)
    local t = {}
    if C.groups[menu] then
      for _, id in ipairs(C.groups[menu]) do
        local a = C.acts[id] or C.looks[id]
        local left = C.acts[id] and stock(id)
        t[#t + 1] = {id = id, text = a.text, right = left and left .. " left" or nil, why = left == 0 and "None left. A hospital fills the bag" or nil}
      end
      t[#t + 1] = {id = "back", text = "Something else"}
      return t
    end
    for _, id in ipairs({"look", "told"}) do if not q.seen[id] then t[#t + 1] = {id = id, text = C.looks[id].text} end end
    for _, g in ipairs(GROUPS) do t[#t + 1] = {id = g[1], text = g[2]} end
    t[#t + 1] = {id = "end", text = "What happens with them now?"}
    return t
  end
  local function show(c, q, text, menu)
    if H.call() ~= c or c.busy or q.over or c.state ~= "help" then return end
    if c.ask then vh.note_close(c.ask) end
    c.last = text or c.last
    c.ask = vh.talk{ped = q.ped, name = "Patient", side = C.words(q), text = text or "What do you do?", options = options(q, menu), seconds = 60, on_answer = function(id)
      if H.call() ~= c then return end
      c.ask = nil
      if not id then c.quiet = vh.ticks() + 3000 return end      -- closed or not answered: nothing is done, and it is asked again
      if id == "back" then return show(c, q, text) end
      if id == "end" then return decide(c, q) end
      if C.groups[id] then return show(c, q, text, id) end
      local a = C.looks[id] or C.acts[id]
      local ms = a.time * 1000 * (c.slower or 1)
      c.busy = {q = q, id = id, look = C.looks[id] ~= nil, text = a.text, till = vh.ticks() + ms}
    end}
    if not c.ask then c.quiet = vh.ticks() + 1000 end
  end
  local function work(c, now, here)
    local b = c.busy
    if flat(here, pos(b.q.ped)) > REACH then
      c.busy = nil
      return say("too far away, you let go of it")
    end
    if now < b.till then return end
    c.busy = nil
    if b.done then return b.done() end             -- medic_scene.lua: listening, sitting with somebody
    if b.look then
      local text = C.look(b.q, b.id)
      c.looks = (c.looks or 0) + 1
      return show(c, b.q, text)
    end
    local text, how = C.act(b.q, b.id)
    if how ~= "none" or C.acts[b.id].bag then use(b.id) end
    local pose = C.acts[b.id].pose
    if pose and not b.q.given then S.pose(b.q.ped, pose) end
    log("%s: %s is %s, condition %.0f", b.q.id, b.id, how, b.q.condition)
    return show(c, b.q, text, b.id == "cpr" and b.q.arrest and "hands" or nil)
  end

  -- ---------------------------------------------------------------- what happens with them
  -- How well it was done, 1 to 5: harm, the wrong decision, nothing done at all
  local function stars(q, how)
    local s = 5 - math.min(2, q.bads) - (q.mistag and 1 or 0)
    if q.signed then return math.max(1, s - (q.hospital == "must" and 2 or 1)) end      -- they did not want it: that is not on you
    if how == "free" then
      if q.hospital == "must" or q.condition < 70 or q.case.alone and not q.company then q.wronged = true s = s - 2 end
    elseif q.goods == 0 and q.hospital ~= "no" then s = s - 1 end
    return math.max(1, s)
  end
  local HOW = {free = 0, crew = 0, ride = 4, lost = 0}
  local function worth(q)                          -- how it goes on for them, 0 to 100
    return C.clamp(q.condition + HOW[q.over] + (q.report or 0) + (q.wronged and -35 or q.signed and q.hospital ~= "no" and -25 or 0) + (q.hospital == "no" and 8 or 0), 0, 100)
  end
  local function settle(c)                         -- everybody is looked after: the end of it
    for _, q in ipairs(c.folk) do if q.id ~= "lonely" then after.add(q, q.over, worth(q)) end end
    if c.rushed then for _, q in ipairs(c.folk) do if q.stars then q.stars = math.max(1, q.stars - 1) end end end
    local sum, lost, all, spared = 0, 0, 0, true      -- spared: nobody died of what they had, or by you
    for _, q in ipairs(c.folk) do
      all, spared = all + 1, spared and q.spared == true
      if q.over == "lost" then lost = lost + 1 else sum = sum + (q.stars or 3) end
    end
    if lost == all then return H.finish("Ambulance: the patient did not make it", nil, nil, spared) end
    local s = math.max(1, math.floor(sum / all + 0.5))
    local crew = c.folk[#c.folk].over == "crew"
    H.finish(c.text or (all > 1 and string.format("Ambulance: %d of %d are looked after", all - lost, all) or crew and "Ambulance: another crew takes them to the hospital" or "Ambulance: the patient can go home"),
      c.pay + (c.extra or 0), s)
  end
  local function giveTo(c, q, now)                 -- another ambulance
    q.over, q.stars, q.since = "crew", stars(q, "crew"), now
    q.ride = askHospital(q.ped, q.condition, not q.given)
  end
  local function nextOne(c, now)
    for _, q in ipairs(c.folk) do if q.over and not q.counted then q.counted = true scene.over(c, q) end end
    if open(c) > 0 then c.last, c.quiet = nil, now + 1500 return end
    for _, q in ipairs(c.folk) do if q.over == "crew" then c.state, c.since = "handed", now return end end
    settle(c)
  end
  function leave(c, q, id, now)
    H.kneel(false)
    if id == "free" then
      q.over, q.stars = "free", q.quietly and q.stars or stars(q, "free")
      if not q.given then S.still(q.ped) n("PED::REVIVE_INJURED_PED", q.ped) end
      return nextOne(c, now)
    elseif id == "crew" then giveTo(c, q, now) return nextOne(c, now) end
    local car, seat, goal = carAndSeat(pos(S.me()))
    if not car then return show(c, q, "Your vehicle is not here any more.") end
    q.over, q.stars, c.fast, c.rider = "ride", stars(q, "ride"), id == "siren", q
    scene.over(c, q)
    S.still(q.ped)
    n("PED::REVIVE_INJURED_PED", q.ped)
    getIn(q.ped, car, seat, goal, now)
    say("they get in with you")
  end
  function decide(c, q)
    local car = carAndSeat(pos(S.me()))
    local more = open(c) > 1
    local no = more and "There is somebody else to look after first" or not car and "No vehicle of yours with a free seat is near" or nil
    local t = {{id = "free", text = "They can go home", why = (q.arrest or q.condition < 45 or not q.awake) and "They cannot stand" or nil}}
    if H.cfg().hospital then
      t[#t + 1] = {id = "calm", text = "To the hospital, calmly", why = no}
      t[#t + 1] = {id = "siren", text = "To the hospital, with the siren", why = no}
    end
    t[#t + 1] = {id = "crew", text = "Another ambulance takes them"}
    if not c.ahead and H.cfg().hospital then t[#t + 1] = {id = "ahead", text = "Tell the hospital that you are coming"} end
    t[#t + 1] = {id = "back", text = "Not yet, go on here"}
    c.ask = vh.talk{ped = q.ped, name = "Patient", side = C.words(q), text = "What happens with them now?", options = t, seconds = 45, on_answer = function(id)
      if H.call() ~= c then return end
      c.ask = nil
      if not id then c.quiet = vh.ticks() + 3000 return end
      if id == "back" then return show(c, q, c.last) end
      if id == "ahead" then c.ahead = true vh.note{kind = "info", title = "Hospital", text = "We get a bed ready and wait for you at the door.", seconds = 6} return decide(c, q) end
      leave(c, q, id, vh.ticks())
    end}
    if not c.ask then c.quiet = vh.ticks() + 1000 end
  end

  -- ---------------------------------------------------------------- on the way
  local TURNS = {
    {text = "The monitor beeps: the oxygen falls.", ask = "The monitor beeps: the oxygen falls. Stop and look, or drive on?", helps = "oxygen", other = {"warm", "flat"}},
    {text = "They gag and are about to be sick.", ask = "They gag and are about to be sick. Stop and look, or drive on?", helps = "side", other = {"sugar", "flat"}},
    {text = "They open the belt and want to get out.", ask = "They open the belt and want to get out. Stop and look, or drive on?", helps = "calm", other = {"drip", "cpr"}, awake = true},
  }
  local STOPPED = {text = "No pulse and no breath.", ask = "Their heart has stopped! Stop and press, or drive on?", helps = "cpr", other = {"oxygen", "pen"}}
  local function turnAsk(c, turn)
    c.turn, c.turnAt = turn, nil
    local shown = vh.call{name = "In the back", text = turn.ask, yes = "I stop", no = "Drive on", seconds = 12, on_answer = function(id)
      if H.call() ~= c or c.turn ~= turn then return end
      c.ask = nil
      if id == "yes" then c.stopBy = vh.ticks() + 45000 return end
      c.turn = nil
      if turn ~= STOPPED then c.rider.condition = math.max(2, c.rider.condition - 6) end
    end}
    c.ask = shown
    if not shown then c.turn = nil end
  end
  local function turnHelp(c)                       -- you stand: what do you do?
    local turn, q = c.turn, c.rider
    c.stopBy = nil
    local t = {{id = turn.other[1], text = C.acts[turn.other[1]].text}, {id = turn.helps, text = C.acts[turn.helps].text}, {id = turn.other[2], text = C.acts[turn.other[2]].text}, {id = "on", text = "Drive on"}}
    c.ask = vh.talk{name = "In the back", side = C.words(q), text = turn.text, options = t, seconds = 25, on_answer = function(id)
      if H.call() ~= c or c.turn ~= turn then return end
      c.ask = nil
      if not id or id == "on" then c.turn = nil return end
      if turn == STOPPED and id == "cpr" then
        local text = C.act(q, "cpr")
        if q.arrest then c.stopBy = vh.ticks() + 20000 c.again = vh.ticks() + 3000 else c.turn = nil end
        return say(text:sub(1, 1):lower() .. text:sub(2))
      end
      c.turn = nil
      local right = id == turn.helps
      q.condition = C.clamp(q.condition + (right and 6 or -5), 2, 100)
      if right then q.slow = q.slow + 0.02 else q.bads = q.bads + 1 end
      say(right and "that was right, on you go" or "that was not it, and it cost time")
    end}
    if not c.ask then c.turn = nil end
  end
  local function handOver(c, q)                    -- the end of the ride: they are taken in, and out of the world
    fill()
    c.state = "over"
    c.text, c.extra = string.format("Ambulance: handed over at %s: %s", c.goal.name, C.words(q):lower()), c.way / 8 + math.floor(q.condition) * 3
    if not H.cfg().after or not q.ped then return settle(c) end
    vh.dim(1, 500, "They are taken in")
    vh.after(900, function()
      if H.call() == c then
        settle(c)                                  -- counted while they are still there: their look is kept
        if not q.given and there(q.ped) then vh.delete(q.ped) end
      end
      vh.dim(0, 700)
    end)
  end
  -- The doctor at the door: what it was, and what you gave. True and complete brings the patient further
  local function report(c, q)
    if not H.cfg().after then return handOver(c, q) end
    c.state = "desk"
    if c.ahead then q.report = q.case.urgent and 8 or 3 end
    local function part2()
      local t = q.bads > 0 and {{id = "all", text = "Everything, and what went wrong"}, {id = "short", text = "What helped"}} or {{id = "all", text = "Everything, one after the other"}, {id = "short", text = "Only the main thing, I have to go"}}
      c.ask = vh.talk{name = "Doctor", text = "And what did you do and give?", options = t, seconds = 30, on_answer = function(id)
        if H.call() ~= c then return end
        c.ask = nil
        if id == "all" then q.report = (q.report or 0) + 8
        elseif id == "short" and q.bads > 0 then q.report, q.hid = (q.report or 0) - 12, true end
        handOver(c, q)
      end}
      if not c.ask then handOver(c, q) end
    end
    local t = C.like(q)
    t[#t + 1] = {id = "open", text = "I do not know. I tell you what I saw"}
    c.ask = vh.talk{name = "Doctor", text = c.ahead and "The bed is ready. What do you bring us?" or "Nobody told us that you were coming. What do you bring us?", options = t, seconds = 40, on_answer = function(id)
      if H.call() ~= c then return end
      c.ask = nil
      local right = id == q.id
      if id then q.report = (q.report or 0) + (right and 10 or id == "open" and 3 or -12) q.named = right end
      if id and not right and id ~= "open" then q.stars = math.max(1, q.stars - 1) end
      log("the doctor hears %s for %s", tostring(id), q.id)
      part2()
    end}
    if not c.ask then handOver(c, q) end
  end
  local function drive(c, now, here, s)
    local q = c.rider
    if not using(q.ped) then                       -- they got out, or somebody pulled them out
      q.over, q.stars = "free", 2
      return settle(c)
    end
    local v, hard, cost = jolts(here)
    local was = q.arrest
    if C.step(q, s) == "arrest" or q.arrest and not was then turnAsk(c, STOPPED) end
    local rough = cost + (hard and 0.12 or 0.02)
    if c.fast and q.case.calm then rough = rough + 0.08 end      -- a broken leg: every bend hurts, the siren does not help
    if c.fast and q.id == "panic" then rough = rough + 0.05 end
    q.condition = math.max(0, q.condition - rough * (c.fast and q.case.urgent and 0.7 or 1))
    c.condition = q.condition
    if q.lost or q.arrest and q.condition <= 0 then q.over = "lost" return settle(c) end
    if q.stops and not c.stopped and now - c.rideAt > 25000 then      -- some hearts stop on the way
      c.stopped, q.arrest, q.rounds, q.awake, q.condition = true, true, 0, false, math.max(18, math.min(q.condition, 30))
      return turnAsk(c, STOPPED)
    end
    if c.turnAt and now > c.turnAt and not c.turn and not c.ask and not q.arrest then
      local list = {}
      for _, t in ipairs(TURNS) do if not t.awake or q.awake then list[#list + 1] = t end end
      return turnAsk(c, list[math.random(#list)])
    end
    if flat(here, c.at) < 30 and v < 0.7 and not c.ask then return report(c, q) end
    if c.turn and c.stopBy and not c.ask then
      if v < 0.7 and now >= (c.again or 0) then return turnHelp(c) end
      if now > c.stopBy then c.turn, c.stopBy = nil, nil end
    end
    if q.arrest and not c.turn and not c.ask and now >= (c.again or 0) then c.again = now + 12000 turnAsk(c, STOPPED) end
  end

  -- ---------------------------------------------------------------- four times a second
  local function near(c, here)
    local best, far
    for _, q in ipairs(c.folk) do
      if not q.over and alive(q.ped) then local d = flat(here, pos(q.ped)) if not far or d < far then best, far = q, d end end
    end
    return best, far or 1e9
  end
  local function real(now, p, here)
    local c = H.call()
    local s = math.min(1, (now - (c.tick or now - 250)) / 1000)
    c.tick = now
    if c.state == "load" then
      local q = c.rider
      if not alive(q.ped) then q.over, q.spared = "lost", (q.condition or 0) > 0 and not S.byYou(q.ped) return settle(c) end
      local how = loading(now, q.ped)
      if how == "gone" then giveTo(c, q, now) return nextOne(c, now) end
      if how then
        c.rideAt = now
        if math.random(100) <= 55 and c.way > 500 then c.turnAt = now + math.random(18, 45) * 1000 end
        say(string.format("to %s, %s - %s", c.goal.name, J.dist(c.way), c.fast and "with the siren, but without a crash" or "calmly, they feel every bend"))
      end
      return
    elseif c.state == "ride" then return drive(c, now, here, s)
    elseif c.state == "desk" or c.state == "over" then return      -- the doctor asks; every question ends by itself
    elseif c.state == "handed" then
      for _, q in ipairs(c.folk) do
        if q.over == "crew" and not (q.taken == "over" or not q.taken and now - q.since > 1500 or now - q.since > 90000) then return end
      end
      for _, q in ipairs(c.folk) do                -- nobody of ours fetched them: they stay as they lie, and are gone once you are away
        if q.over == "crew" and not q.taken then for i = #c.people, 1, -1 do if c.people[i] == q.ped then table.remove(c.people, i) vh.release(q.ped) end end end
      end
      return settle(c)
    end
    if not c.met and now > c.till then return H.finish("Ambulance: too late - another ambulance took them") end
    if c.met and now > c.met + 480000 then return H.finish("Ambulance: another crew took over", c.pay * 0.4, 1) end
    if scene.city(c, now, here) then return end
    for _, q in ipairs(c.folk) do
      if not q.over then
        if not alive(q.ped) then q.over, q.spared = "lost", (q.condition or 0) > 0 and not S.byYou(q.ped)
        else
          if C.step(q, s, not c.met and 26 or nil) == "arrest" then
            say("their heart has stopped!")
            if c.busy and c.busy.q == q then c.busy = nil end
            if c.ask then vh.note_close(c.ask) c.ask = nil end
          end
          if q.lost then q.over = "lost" end
          if not q.down and not q.given and flat(here, pos(q.ped)) < 45 then q.down = true S.pose(q.ped, q.pose) end      -- as you come near: far away the game lets them sleep
        end
      end
    end
    if open(c) == 0 then
      if c.ask then vh.note_close(c.ask) c.ask = nil end
      c.busy = nil
      return nextOne(c, now)
    end
    local q, d = near(c, here)
    if not q then return end
    c.condition = q.condition
    if c.busy then return work(c, now, here) end
    local foot = n("PED::IS_PED_ON_FOOT", p)
    if d < TOUCH and foot and not c.met and not c.danger then c.met = now H.kneel(true) end
    if scene.first(c, q, d, now, here, foot) then return end
    if c.ask and (d > REACH + 2 or not foot) then vh.note_close(c.ask) c.ask = nil end
    if d < TOUCH and foot and not c.ask and now >= (c.quiet or 0) then
      show(c, q, q.arrest and "No pulse and no breath." or c.last and not q.fresh and c.last or "You kneel down beside them.", q.arrest and "hands" or nil)
    end
  end
  function M.step(now, p, here) if H.call().folk then return real(now, p, here) end return plain(now, p, here) end

  -- ---------------------------------------------------------------- what main.lua shows and asks
  function M.line(c)                               -- the line at the top once you are with them; before that main.lua shows its clock
    local wait = c.state == "help" and scene.line(c)
    if wait then return wait end
    if c.state == "handed" or c.state == "desk" or c.state == "over" then return nil end
    local q = c.rider or c.busy and c.busy.q or near(c, pos(S.me()))
    if not q then return nil end
    return {left = c.state == "ride" and c.goal.name or c.busy and c.busy.text or "Patient", mid = C.words(q) .. (q.arrest and "" or ", " .. C.trend(q)), right = C.monitor(q), warn = q.arrest or q.condition < 40}
  end
  function M.clear(c) if c.folk then scene.clear(c) end end
  function M.now(c) return c.state == "ride" and "To the hospital" or c.state == "handed" and "Another ambulance is on its way" or (c.state == "desk" or c.state == "over") and "With the doctor" or "A patient to help" end
  function M.siren(c) if c.folk and c.state == "ride" then return c.fast end end      -- true or false: you chose it; nil: as the row says
  function M.rows(page) page:status("Your bag", M.bagText) page:help("What you use is gone until a hospital fills the bag: after a hand-over by itself, else stop near one and press the key.") end
  vh.on("hospital_ask", function(_, v)             -- somebody hurt whom another mod reports: the next call of a paramedic
    if type(v) == "table" and v.who == "person" and v.incident ~= nil then return scene.hurt(v) end      -- it has its own call
    if type(v) == "table" and v.who == "person" and v.from ~= ID and type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) then
      hurt = {id = v.id, ped = tostring(v.ped), ours = v.ours == true, at = {x = v.at.x, y = v.at.y}, since = vh.ticks()}
    end
  end)
  vh.on("hospital_state", function(_, v)
    if type(v) ~= "table" then return end
    local call = H.call()
    local taken = (v.state == "driving" or v.state == "arrived" or v.state == "treated" or v.state == "over") and "over" or "coming"
    if call and call.ride and call.ride == v.id and v.state ~= "none" then call.taken = taken end
    for _, q in ipairs(call and call.folk or {}) do if q.ride and q.ride == v.id and v.state ~= "none" then q.taken = taken end end
    if hurt and hurt.id == v.id and v.state ~= "none" then hurt = nil end      -- the part Hospital looks after them
  end)
  scene = load(vh.read_file("medic_scene.lua"), "=medic_scene")()(vh, H, {C = C, TOUCH = TOUCH, log = log, say = say, show = function(...) return show(...) end, leave = function(...) return leave(...) end})
  vh.every(1500, function() if not vh.paused() then atHospital() end end)
  vh.on("player_spawned", shelfAway)
  vh.on_stop(shelfAway)
  return M
end
