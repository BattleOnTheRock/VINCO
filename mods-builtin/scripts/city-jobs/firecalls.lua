-- City jobs, the calls of the fire service without a burning car. Each one is a story of firejob.lua: start(), step(), line(), and what your crew can do there.
--   trapped    after a crash: hold the car, battery, window, door, out. Which of them it needs is seen on the first look; the wrong order costs them
--   gas        a smell in the street: send people away, find it with the meter (the wind carries it off), the valve or the gas works
--   false      nothing burns, and somebody has to be told. The same place calls again; the third time it is true
--   shop       the alarm of a shop: ask, then decide. Now and then there is a fire behind it
--   tree       during a storm and an hour after it ("storm_state"): a tree or a sign on the road, now and then with a wire in it
-- Nothing here explodes and nobody dies. In testing: not seen in the game yet.

return function(vh, H, FJ)
  local S, n, W, C, B, STORY = H.S, H.n, FJ.W, FJ.C, FJ.B, FJ.STORY
  local LIMIT = 300000                           -- ms at the scene
  local function log(...) H.log("fire: " .. string.format(...)) end
  local function one(list) return list[math.random(#list)] end
  local function chance(p) return math.random(100) <= p end

  -- What all of them share: the way there, the arrival, the clock, driving off. True: you are at work there
  local function there(c, now, p, here, prepare)
    local d = S.far(here, c.at)
    if not c.ready then
      if d < 105 then
        H.lookAgain(d)
        c.ready = now
        C.arrive(W.along(12))
        prepare(c)
      elseif now > c.till then W.done("too late, others were there first") end
      return false
    end
    if not c.arrived then
      if d < 40 and not S.car(p) then
        c.arrived, c.limit, c.phase = now, now + LIMIT, "work"
        log("%s: at the scene after %.0f s", c.title, (now - c.began) / 1000)
        if c.greet then W.hint(c.greet, 9000) end
        if FJ.atScene then FJ.atScene(c, now) end
      elseif now > c.till + 60000 then W.other("you came too late, another crew is there") end
      return false
    end
    if d > 160 then W.done("you drove away from it") return false end
    if now > c.limit then W.other("it took too long, another crew takes over") return false end
    W.look(now, here)
    local car = H.lastCar()
    if c.gearCar ~= car then W.drop("gear") c.gearCar = car end
    W.offer("gear", c.gear and car ~= nil and S.there(car), "Equipment", car, FJ.equipment, 4.0)
    W.offer("cones", c.carries == true, "Put the cones down here", S.me(), function() c.carries = nil W.cones(S.pos(S.me())) end, 3.0)
    if STORY[c.story].orders then
      for i, m in ipairs(C.list()) do W.offer("mate" .. i, not m.order and not S.car(m.q.ped), "Give " .. m.name .. " an order", m.q.ped, function() FJ.askMate(m) end) end
    end
    return true
  end
  local function closedWhy() return W.now().closed and "It is closed already" or nil end

  -- ---------------------------------------------------------------- somebody cannot get out of a car
  local WORDS = {"\"My legs. I cannot move my legs.\"", "\"Is my phone somewhere? I have to call home.\"", "\"Please do not go away.\"", "\"It smells of petrol. Does it smell of petrol?\""}
  STORY.trapped = {}
  function STORY.trapped.start(o)                -- O: {id, at}: a scene of the city, its car and its people are not ours
    o = o or {}
    local c = W.open{story = "trapped", title = "Somebody is trapped", off = 3.5, car = not o.id, at = o.at, city = o.id, pay = 480, mark = "Trapped", text = "a car has crashed, and somebody cannot get out"}
    if not c then return end
    c.gear, c.condition, c.steps = true, 92 - math.random(0, 17), {}
    -- What is true this time; it is seen on the first look
    c.rolls, c.live, c.glass = chance(55), chance(60), chance(35)
    c.greet = "Walk round it before you touch anything"
  end
  function STORY.trapped.join(c)                 -- a scene of the city: its fire is out, and somebody still sits in there
    for id in pairs(c.prompts) do W.drop(id) end
    B.stop(c.blaze)
    c.story, c.phase, c.condition, c.steps, c.facts, c.fire_ = "trapped", "work", 70, {}, {}, nil
    c.rolls, c.live, c.glass = false, chance(60), chance(35)
    c.limit = vh.ticks() + LIMIT
    STORY.trapped.facts(c)
    W.hint("The fire is out. Now whoever sits in there", 8000)
  end
  local function crashed(c)
    local car = c.wreck
    if car then
      local q = W.room() >= 1 and H.person(W.along(-6)) or nil
      if q then W.add(q) n("ENTITY::SET_ENTITY_PROOFS", q, 0xFF, false) n("PED::SET_PED_INTO_VEHICLE", q, car, -1) c.who = q end
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, c.live, true, false)
      n("VEHICLE::SET_VEHICLE_TYRE_BURST", car, 0, true, 1000.0)
      n("VEHICLE::SET_VEHICLE_DOOR_OPEN", car, 4, false, false)
      if c.glass then n("VEHICLE::REMOVE_VEHICLE_WINDOW", car, 0) end
    end
    STORY.trapped.facts(c)
  end
  function STORY.trapped.facts(c)
    local f = c.facts
    f[1] = {id = "rolls", at = W.along(-2.5), text = c.rolls and "The wheels stand on a slope: it can roll" or "It stands firm"}
    f[2] = {id = "live", at = W.along(2.5), text = c.live and "The lights are still on" or "Everything electric is dead"}
    f[3] = {id = "glass", at = W.along(0, c.off - 2), text = c.glass and "The side window is gone already" or "The side window is whole, and they lean on it"}
  end
  local PLACE = {hold = -2.2, battery = 2.4, window = 0.3, door = 0.3, out = 0.3}      -- metres along the car
  local DOES = {hold = {3, "Chocks under the wheels", "It cannot roll any more"}, battery = {3, "The battery", "The battery is off"}, window = {3, "Tape on the glass, and in", "The window is out"},
    door = {5, "The spreader bites", "The door is open"}, out = {4, "Slowly, the head first", ""}}
  local function price(c, points, much, text) W.fault(points, text) c.condition = math.max(12, c.condition - much) W.hint(text, 6000) end
  local function freed(c)
    if c.who then
      local mine, who = c, c.who
      n("TASK::TASK_LEAVE_ANY_VEHICLE", who, 0, 0)
      vh.after(3500, function() if W.now() == mine and S.alive(who) and S.car(who) then n("PED::_WARP_PED_OUT_OF_VEHICLE", who) end end)
      vh.after(4500, function() if W.now() == mine and S.alive(who) then S.pose(who, "sit") end end)
      W.hospital(who, c.condition)
    end
    if c.incident then vh.emit("incident_done", {id = c.incident, from = H.ID, what = "trapped"}) end
    c.phase, c.freed = "over", vh.ticks()
    log("out, condition %.0f", c.condition)
  end
  local function choose(c, id)
    local s = c.steps
    if not id then return end
    if id == "talk" then
      c.calm = vh.ticks() + 30000
      return W.hint(one{"You hold their hand. They breathe more calmly", "You tell them each step before you do it", "You ask for their name, and they tell you"}, 5000)
    end
    if s[id] then return W.hint("That is done already") end
    if id == "door" then
      if c.rolls and not s.hold then s.hold = true return price(c, 14, 15, "The car rolled while you pulled at it") end
      if c.live and not s.battery then s.battery = true return price(c, 12, 12, "The airbag went off: the battery was still on") end
      if not c.glass and not s.window then s.window = true return price(c, 8, 8, "The window burst over them") end
    elseif id == "window" and c.rolls and not s.hold then return price(c, 6, 4, "It moved while you leaned on it")
    elseif id == "out" and not s.door then return W.hint("The door still holds them", 5000) end
    local d, spot = DOES[id], W.along(PLACE[id], c.off + 1.4)
    W.hands(d[1], d[2], spot, function()
      s[id] = true
      if id == "out" then return freed(c) end
      W.hint(d[3])
    end, id == "hold" and "inspect" or nil)
    if S.far(S.pos(S.me()), spot) > 3.4 then W.hint(PLACE[id] > 1 and "Go to the front of the car" or PLACE[id] < -1 and "Go to the back of the car" or "Go to their door", 5000) end
  end
  function STORY.trapped.orders()
    return "And me? What do I do?", {{id = "calm", text = "Talk to them, do not let them sleep"}, {id = "cones", text = "Close the road with cones", why = closedWhy()}}
  end
  function STORY.trapped.order(m, id)
    local mine = W.now()
    if id ~= "calm" then return FJ.order(m, "cones") end
    return C.order(m, {what = "calm", at = W.along(0.3, mine.off + 1.8), face = mine.at, work = function()
      if W.now() ~= mine or mine.phase == "over" then return true end
      mine.calm = vh.ticks() + 2000
      return false
    end})
  end
  function STORY.trapped.step(now, dt, p, here)
    local c = W.now()
    if not there(c, now, p, here, crashed) then return end
    if c.phase == "over" then
      if now - c.freed > 6000 then W.done("they are out of the car, condition " .. math.floor(c.condition) .. " %", 1) end
      return
    end
    c.condition = c.condition - dt * (c.calm and now < c.calm and 0.12 or 0.3)
    if c.condition < 12 then c.condition = 12 W.fault(30, "It took too long for them") end
    W.offer("next", not c.hands, "At the car: what next?", c.wreck or c.at, function()
      local seen = {}
      for _, f in ipairs(c.facts) do if f.seen then seen[#seen + 1] = f.text end end
      W.ask{ped = c.who, name = "At the car", side = math.floor(c.condition) .. " %", text = (#seen > 0 and table.concat(seen, ". ") .. ". " or "You have not looked round yet. ") .. one(WORDS), seconds = 30, options = {
        {id = "hold", text = "Chocks under the wheels"}, {id = "battery", text = "Disconnect the battery"}, {id = "window", text = "Take the window out"},
        {id = "door", text = "Force the door"}, {id = "out", text = "Lift them out"}, {id = "talk", text = "Talk to them"}}, fn = function(id) choose(c, id) end}
    end, 5.0)
    if not c.closed and now - c.arrived > 75000 then W.fault(5, "The road was still open") end
  end
  function STORY.trapped.line()
    local c = W.now()
    if c.phase == "way" then return end
    local seen = 0
    for _, f in ipairs(c.facts) do if f.seen then seen = seen + 1 end end
    return c.phase == "over" and "They are out" or seen < 3 and "First look: walk round it" or "Get them out", c.closed and "The road is closed" or "The road is open", "Person: " .. math.floor(c.condition) .. " %", c.condition < 35
  end

  -- ---------------------------------------------------------------- a smell of gas
  STORY.gas = {}
  function STORY.gas.start()
    local c = W.open{story = "gas", title = "Smell of gas", off = 5.0, pay = 420, mark = "Smell of gas", text = "somebody smells gas in the street"}
    if not c then return end
    c.gear, c.rust, c.greet, c.wrong, c.tried = true, chance(45), "Leave the engine off. Send people away, then look for it", 0, {}
  end
  local function leak(c)
    c.spots = {W.along(-13), W.along(2), W.along(16)}
    c.source = math.random(3)
    local list = {}
    for i, q in ipairs(c.spots) do list[i] = {model = {"prop_am_gasmeter_01a", "prop_am_gasmeter_01b"}, at = q, heading = c.r} end
    W.things("meters", list)
    local _, wind = B.weather()
    local to = W.upwind(-(3 + 5 * wind))         -- the cloud stands where the wind blows it
    local q = c.spots[c.source]
    c.cloud = {x = q.x + to.x - c.at.x, y = q.y + to.y - c.at.y}
    c.crowd = {}
    for i = 1, math.min(2, W.room()) do
      local ped = H.person(W.along(i * 7 - 9, c.off - 1.2))
      if ped then W.add(ped) S.pose(ped, i == 1 and "phone" or "smoke") c.crowd[#c.crowd + 1] = {ped = ped, smokes = i == 2} end
    end
  end
  function STORY.gas.reading(c, here) return math.floor(100 * math.exp(-S.far(c.cloud, here) / 9) + 0.5) end
  local function sendAway(q)
    if q.gone then return end
    q.gone = true
    S.still(q.ped)
    W.walk(q.ped, W.upwind(55), 1.8)
  end
  local function crowd(c) local left = 0 for _, q in ipairs(c.crowd or {}) do if not q.gone and S.alive(q.ped) then left = left + 1 end end return left end
  function STORY.gas.orders()
    return "What do I do?", {{id = "people", text = "Send the people away", why = crowd(W.now()) == 0 and "Nobody is here any more" or nil}, {id = "cones", text = "Close the road with cones", why = closedWhy()}}
  end
  function STORY.gas.order(m, id)
    local mine = W.now()
    if id ~= "people" then return FJ.order(m, "cones") end
    return C.order(m, {what = "people", at = W.along(0, mine.off - 1), seconds = 6, done = function()
      if W.now() ~= mine then return end
      for _, q in ipairs(mine.crowd) do sendAway(q) end
      W.hint(m.name .. " sends them away")
    end})
  end
  local function works(c)                        -- the gas works come; until then somebody walks into it
    local now = vh.ticks()
    c.phase, c.waitTill, c.guest = "wait", now + 36000, now + 9000
    W.hint("The gas works are on their way. Keep everybody away", 8000)
  end
  function STORY.gas.step(now, dt, p, here)
    local c = W.now()
    if not there(c, now, p, here, leak) then
      if W.now() == c and c.ready and not c.arrived and S.car(p) and S.far(c.spots[c.source], here) < 12 then W.fault(8, "You drove into the gas with the engine on") end
      return
    end
    c.read = STORY.gas.reading(c, here)
    for i, q in ipairs(c.crowd) do W.offer("go" .. i, not q.gone and S.alive(q.ped), q.smokes and "Put that out, and go!" or "Ask them to go", q.ped, function() sendAway(q) end, 3.5) end
    if c.phase == "wait" then
      local q = c.crowd[#c.crowd]
      if c.guest and now > c.guest and q and S.alive(q.ped) then
        c.guest, q.gone, c.back = nil, nil, now
        W.walk(q.ped, c.at, 1.4)
        W.hint("Somebody walks straight back into it", 6000)
      end
      if c.back and now - c.back > 17000 then
        c.back = nil
        if crowd(c) > 0 then W.fault(10, "Somebody walked into the gas") end
      end
      if now > c.waitTill then W.done("the gas works have closed the pipe", 1) end
      return
    end
    for i, q in ipairs(c.spots) do
      W.offer("spot" .. i, not c.found and not c.tried[i], "Hold the meter to it", q, function()
        W.hands(2, "The meter counts", q, function()
          c.tried[i] = true
          if i ~= c.source then
            c.wrong = c.wrong + 1
            if c.wrong == 2 then W.fault(6, "You looked at every place but the right one first") end
            return W.hint("Nothing here. The wind carries it: " .. B.windText(), 6000)
          end
          c.found = true
          W.hint("Here it is")
        end)
      end, 3.0)
    end
    W.offer("valve", c.found == true, "The valve", c.spots[c.source], function()
      W.ask{name = "The valve", text = c.rust and "Rust all over it. It does not move at the first try." or "It moves a little when you take hold of it.", seconds = 25,
        options = {{id = "turn", text = "Close it with all your strength"}, {id = "wait", text = "Leave it to the gas works, and keep people away"}}, fn = function(id)
        if crowd(c) > 0 then W.fault(12, "People still stood in the gas") end
        if id ~= "turn" then return works(c) end
        W.hands(3, "You turn it", c.spots[c.source], function()
          if c.rust then W.fault(14, "The rusty valve broke off") return works(c) end
          W.done("the valve is closed, the smell goes away", 1)
        end)
      end}
    end, 3.0)
  end
  function STORY.gas.line()
    local c = W.now()
    if c.phase == "way" or not c.read then return end
    local left = c.phase == "wait" and "Keep everybody away" or crowd(c) > 0 and "Send the people away" or not c.found and "Find where it comes from" or "Close the valve"
    return left, "Meter: " .. c.read .. " %", c.phase == "wait" and math.max(0, (c.waitTill - vh.ticks()) // 1000) .. " s" or nil, c.read > 60
  end

  -- ---------------------------------------------------------------- nothing burns: somebody has to be told
  local WHY = {                                  -- prank: they knew it; else a mistake. It shows in what they say, not in who they are
    {text = "\"The toast was black, and then everything beeped. I am so sorry.\""},
    {text = "\"The little one wanted to know what the red button does.\""},
    {text = "\"They drilled a hole upstairs. It must have been the dust.\""},
    {text = "\"I wanted to see how fast you are. Not bad!\"", prank = true},
    {text = "\"We had a bet. Four minutes, I said. You have cost me ten dollars.\"", prank = true},
  }
  local places = vh.store.get("false", {})       -- {at, n, day, told}: who called for nothing, five at most
  if type(places) ~= "table" then places = {} end
  FJ.places = places
  STORY["false"] = {}
  STORY["false"].start = function()
    local me, again = S.pos(S.me()), nil
    for i = #places, 1, -1 do
      local q = places[i]
      if type(q) ~= "table" or type(q.at) ~= "table" or S.day() - (q.day or 0) > 12 then table.remove(places, i)
      elseif S.far(q.at, me) > 200 and S.far(q.at, me) < 1200 and chance(q.told and 45 or 80) then again = again or q end
    end
    if again and again.n >= 2 then               -- the third time it is true
      for i = #places, 1, -1 do if places[i] == again then table.remove(places, i) end end
      vh.store.set("false", places)
      return FJ.fire(1, {fire = "rubbish", at = again.at, title = "The same place again", text = "the same place as twice before says it burns", again = "The same address as twice before. Let us go all the same."})
    end
    local c = W.open{story = "false", title = "Fire alarm", off = 4.5, at = again and again.at, pay = 260, mark = "Fire alarm", text = again and "a fire alarm, at the same place as last time" or "a fire alarm"}
    if not c then return end
    c.old, c.why, c.greet = again, one(WHY), again and "Here you were before. Look all the same" or "No smoke. Walk round and make sure"
  end
  local function caller(c)
    if W.room() >= 1 then
      local q = H.person(W.along(1, c.off + 0.5))
      if q then W.add(q) S.pose(q, "wait") c.who = q end
    end
  end
  STORY["false"].step = function(now, dt, p, here)
    local c = W.now()
    if not there(c, now, p, here, caller) then return end
    W.offer("tell", true, "Talk to them", c.who or c.at, function()
      W.ask{ped = c.who, name = "The caller", text = c.why.text, seconds = 25, options = {{id = "kind", text = "Explain it, and tell them to call again if in doubt"}, {id = "hard", text = "A written warning: this costs others their time"}}, fn = function(id)
        local good = id ~= nil and (id == "kind") == (not c.why.prank)
        if id == nil then W.fault(8, "Nobody was told anything")
        elseif good then W.good(5, "the right words")
        else W.fault(10, c.why.prank and "They laughed at you when you had gone" or "You were hard on somebody who made a mistake") end
        if c.seen < 3 then W.fault(12, "You did not look round, you only believed them") end
        local q = c.old or {at = {x = c.at.x, y = c.at.y, z = c.at.z}, n = 0}
        q.n, q.day, q.told = q.n + 1, S.day(), good      -- told well, they call for nothing less often
        if not c.old then places[#places + 1] = q while #places > 5 do table.remove(places, 1) end end
        vh.store.set("false", places)
        W.done("a false alarm", 1)
      end}
    end, 3.0)
  end
  STORY["false"].line = function()
    local c = W.now()
    if c.phase == "way" then return end
    return (c.seen or 0) < 3 and "Look round whether it burns" or "Nothing burns. Tell whoever called", (c.seen or 0) .. " of 4 sides"
  end

  -- ---------------------------------------------------------------- the alarm of a shop
  STORY.shop = {}
  function STORY.shop.start()
    local c = W.open{story = "shop", title = "Alarm in a shop", off = 4.5, pay = 340, mark = "Alarm in a shop", text = "the alarm of a shop does not stop"}
    if not c then return end
    c.real, c.asked, c.count, c.greet = chance(40), {}, 0, "Ask whoever has the keys"
  end
  local ANSWERS = {                              -- {it burns, it does not}
    smoke = {"\"Smoke? No. But the back door is warm, now that you say it.\"", "\"No. It smells of paint, they painted in here yesterday.\""},
    people = {"\"All of them are out. One of us was behind the house for a cigarette, at the bins.\"", "\"Nobody is inside. I was alone when it began.\""},
    panel = {"\"The panel says zone four. That is the yard, I think.\"", "\"The panel says zone one. That is where the painters were.\""},
  }
  local ASK = {smoke = "Do you smell or see anything?", people = "Is anybody still in there?", panel = "What does the panel say?"}
  local function yard(c, strong)                 -- it is true: the rest is a fire like any other
    for id in pairs(c.prompts) do W.drop(id) end
    c.story, c.fire_, c.victims, c.phase = "fire", "rubbish", {}, "work"
    c.blaze = B.new("rubbish", W.along(7, c.off + 1), math.deg(c.r), {strong = strong})
    c.at = c.blaze.at
    B.light(c.blaze)
    c.limit = vh.ticks() + LIMIT
    if c.mark then vh.marker_move(c.mark, c.at) end
    W.hint("There: the bins burn", 8000)
  end
  function STORY.shop.step(now, dt, p, here)
    local c = W.now()
    if not there(c, now, p, here, caller) then return end
    W.offer("tell", true, "Talk to the shopkeeper", c.who or c.at, function()
      local list = {}
      for _, id in ipairs({"smoke", "people", "panel"}) do if not c.asked[id] then list[#list + 1] = {id = id, text = ASK[id], why = c.count >= 2 and "There is no time for more questions" or nil} end end
      list[#list + 1] = {id = "back", text = "Look behind the house"}
      list[#list + 1] = {id = "reset", text = "Switch the alarm off and go"}
      W.ask{ped = c.who, name = "Shopkeeper", text = c.said or "\"It rings and rings, and I have customers! Can you make it stop?\"", seconds = 30, options = list, fn = function(id)
        if ASK[id] then c.asked[id], c.count = true, c.count + 1 c.said = ANSWERS[id][c.real and 1 or 2]
        elseif id == "back" then
          W.hands(3, "Round the corner", S.pos(S.me()), function()
            if c.real then W.good(5, "you looked behind the house") return yard(c, 0.4) end
            c.said = "\"And? Nothing, you see. It was the paint.\""
            W.hint("Nothing. Only paint tins and a cat")
          end)
        elseif id == "reset" and c.real then W.fault(18, "You switched off an alarm that was right") yard(c, 0.75)
        elseif id == "reset" then W.done("the alarm is off", 1) end
      end}
    end, 3.0)
  end
  function STORY.shop.line()
    local c = W.now()
    if c.phase == "way" then return end
    return "Find out whether it burns", "Questions: " .. c.count .. " of 2"
  end

  -- ---------------------------------------------------------------- after a storm
  local stormAt = -1e9
  vh.on("storm_state", function(_, v) if type(v) == "table" and (v.state == "on" or v.state == "over") then stormAt = vh.ticks() end end)
  STORY.tree = {}
  function STORY.tree.start()
    local sign = chance(30)
    local c = W.open{story = "tree", title = sign and "A sign on the road" or "A tree on the road", off = 0.0, pay = 380, mark = "Road blocked", text = sign and "the wind has put a sign onto the road" or "a tree lies across the road"}
    if not c then return end
    c.gear, c.sign, c.live, c.greet = true, sign, chance(35), "First look. Then close the road, then clear it"
  end
  local function fallen(c)
    local list, wood = {}, {"veg_debris_branch_med_01", "prop_am_log_01a", "veg_debris_palm_01", "veg_debris_branch_01"}
    if c.sign then wood = {"prop_am_sign_board_stop_01a", "prop_am_barrier_warning_board_01a", "veg_debris_branch_01"} end
    c.pieces = {}
    for i, m in ipairs(wood) do
      local at = W.along((i % 2) * 1.6 - 0.8, (i - 2) * 1.5)
      list[i] = {model = m, at = at, heading = c.r + i}
      c.pieces[i] = {at = at}
    end
    c.putAt = vh.ticks()
    W.things("tree", list)
    if c.live then c.facts[1] = {id = "wire", at = c.pieces[2].at, text = "A wire hangs in it, and it hums"} end
  end
  local function drag(c, i)                      -- one piece to the kerb
    local q, set = c.pieces[i], c.sets.tree
    if q.off then return end
    if not c.closed then W.fault(12, "You worked on an open road") end
    q.off = true
    local e = set and set[i]
    if e and S.there(e) then n("ENTITY::SET_ENTITY_COORDS", e, W.along(i * 1.2 - 2, 5.0), false, false, false, false, -1.0) end
  end
  local function lying(c) for i, q in ipairs(c.pieces) do if not q.off then return i end end end
  function STORY.tree.orders()
    return "What do I do?", {{id = "cones", text = "Close the road with cones", why = closedWhy()}, {id = "clear", text = "Clear the road with me"}}
  end
  function STORY.tree.order(m, id)
    local mine, since = W.now(), 0
    if id ~= "clear" then return FJ.order(m, "cones") end
    return C.order(m, {what = "clear", at = W.along(-2, 1.5), pose = "inspect", work = function(dt)
      if W.now() ~= mine or not lying(mine) then return true end
      if mine.live then
        if W.known("wire") then W.hint(m.name .. ": not while the wire hums") end
        return false
      end
      since = since + dt
      if since > 9 then since = 0 drag(mine, lying(mine)) end
      return false
    end})
  end
  function STORY.tree.step(now, dt, p, here)
    local c = W.now()
    if not there(c, now, p, here, fallen) then return end
    if not c.sets.tree and now - c.putAt > 5000 or c.sets.tree and #c.sets.tree == 0 then return W.done("somebody had cleared it already", 0.5) end
    W.offer("wire", c.live and W.known("wire") ~= nil and not c.called, "Have the power switched off", H.lastCar() or c.at, function()
      c.called = vh.ticks()
      W.hint("The power company switches it off, ten seconds", 9000)
    end, 5.0)
    if c.called and c.live and now - c.called > 10000 then c.live = false W.hint("The wire is dead") end
    for i, q in ipairs(c.pieces) do
      W.offer("piece" .. i, not q.off, "Drag it off the road", q.at, function()
        if c.live then
          W.fault(20, "You took hold of a wire under power")
          B.hurt(S.me(), 0.15)
          c.called = c.called or vh.ticks()
          for _, f in ipairs(c.facts) do f.seen = true end
          return W.hint("A shock! The power company switches it off, ten seconds", 9000)
        end
        W.hands(3, "You drag it to the side", q.at, function() drag(c, i) end)
      end, 2.6)
    end
    if not lying(c) then W.done("the road is free again", 1) end
  end
  function STORY.tree.line()
    local c = W.now()
    if c.phase == "way" or not c.pieces then return end
    local left = 0
    for _, q in ipairs(c.pieces) do if not q.off then left = left + 1 end end
    local wire = c.live and W.known("wire") ~= nil
    return not c.closed and "Close the road with cones" or "Clear the road, pieces left: " .. left, wire and "The wire is live" or c.closed and "The road is closed" or "The road is open", nil, wire
  end

  -- ---------------------------------------------------------------- which one comes next: nil means a fire
  local lastOne
  function FJ.other()
    if vh.ticks() - stormAt < 3600000 and chance(45) then return "tree" end
    if not chance(H.cfg().others or 0) then return nil end
    local list = {}
    for _, q in ipairs({{"trapped", 3}, {"gas", 2}, {"false", 2}, {"shop", 2}}) do if q[1] ~= lastOne then for _ = 1, q[2] do list[#list + 1] = q[1] end end end
    lastOne = one(list)
    return lastOne
  end
end
