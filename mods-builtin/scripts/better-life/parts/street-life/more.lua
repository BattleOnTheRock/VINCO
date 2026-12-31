-- Eight more things that happen in the street. Part of Street life (main.lua loads it); each has two or three ways to end it.
-- Only people who are already there take part. The one exception is the runaway dog: streets have none, so stage.lua brings one.
return function(H)
  local vh, S, n, KINDS, STEP = H.vh, H.S, H.n, H.KINDS, H.STEP
  local pos, dist, alive, onFoot, finish, mark, hold, money = H.pos, H.dist, H.alive, H.onFoot, H.finish, H.mark, H.hold, H.money
  local function face(a, b) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", a, b, -1, 0.0, 0.0, 0.0) end
  local function gone(who, here, far)            -- dead or far behind you: the event is over
    if not alive(who) then finish("Nobody can help them any more", nil, H.byYou(who) and -5 or nil) return true end
    if dist(pos(who), here) > (far or 90) then finish() return true end
  end
  -- Beside them they ask, once; again when you went away and came back. Answers what was chosen; the key for yes takes the first.
  local function chosen(ev, p, here, who, spec)
    local d = dist(pos(who), here)
    if d < 3.5 and onFoot(p) then H.ask(spec) elseif d > 8 and not ev.panel then ev.told = nil end
    local pick = ev.pick or ev.yes and spec.options[1].id
    ev.pick, ev.yes = nil, nil
    if pick and d > 5 then ev.told = nil; vh.notify("Stand next to them") return nil end
    return pick
  end
  local function take(sum, what)                 -- money for something you should not have done
    local ok, why = vh.cash_add(sum)
    if ok then H.income(what, sum, "dirty") else vh.notify("Not taken: " .. tostring(why)) end
    return ok
  end
  local function lead(ev, p, who, name, from, to)      -- they follow you to a place of theirs
    local here, angle, far = pos(p), math.random() * 2 * math.pi, from + math.random() * (to - from)
    local goal = vh.has("road_near") and vh.road_near({x = here.x + math.cos(angle) * far, y = here.y + math.sin(angle) * far, z = here.z})
    if not goal or dist(goal, here) < 50 or dist(goal, here) > 320 then return false end
    S.still(who)
    ev.goal, ev.nextStep, ev.limit = goal, 0, math.max(ev.limit, 240 + (vh.ticks() - ev.started) // 1000)
    H.markSpot(goal, "yellow")
    vh.emit("guide_to", {name = name, x = goal.x, y = goal.y, z = goal.z, from = "street-life"})
    return true
  end
  local function walk(ev, p, here, now, who)      -- true when both are there
    local at = pos(who)
    if dist(at, here) > 60 then finish("You lost them on the way", nil, -1) return false end
    if now >= ev.nextStep then ev.nextStep = now + 3000; n("TASK::TASK_GO_TO_ENTITY", who, p, -1, 2.0, 2.0) end
    return dist(here, ev.goal) < 15 and dist(at, ev.goal) < 22
  end

  -- ---------------------------------------------------------------- a street musician
  KINDS.music = function(p)
    local m = H.candidates(8)[1]
    if not m or not onFoot(p) then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {m}, true, "A street musician plays: go and listen", "The musician packs up"
    hold(m); mark(m, "green")
    S.pose(m, "dance"); ev.posed = true
    return true
  end
  local MUSIC = {name = "Street musician", text = "\"One song, any coin. What do you say?\"", seconds = 25, options = {
    {id = "hat", text = "Put money in the hat", right = "$10"}, {id = "dance", text = "Dance along"}, {id = "steal", text = "Take the hat"}, {id = "no", text = "Not today"}}}
  STEP.music = function(p, here, now)
    local ev = H.ev()
    local m = ev.people[1]
    if gone(m, here) then return end
    if ev.dance then
      if H.stood(pos(m), here, 5, 8000, now) then finish("People stop and clap. Half of the hat is yours", money(20, 60), 4) end
      return
    end
    local pick = chosen(ev, p, here, m, MUSIC)
    if pick == "no" then return finish() end
    if pick == "hat" then
      if not vh.cash_take(10) then return finish("Your pockets are empty. The song is free") end
      vh.emit("expense", {from = "street-life", what = "music", sum = 10, kind = "fun", t = S.minute()})
      finish("The song goes on, louder than before", nil, 3)
    elseif pick == "dance" then ev.dance, ev.told, ev.line = true, true, "Dance along: stay close for 8 s"
    elseif pick == "steal" then
      local ok = take(money(20, 60), "a musician's hat")
      H.offence("theft", 1, 35)
      finish(ok and "You take the hat. Somebody shouts after you" or "The hat was empty", nil, -7)
    end
  end

  -- ---------------------------------------------------------------- a runaway dog
  local DOGS = {"crm_dog_retrieverlabrador_m_00", "crm_dog_collieborder_f_00", "crm_dog_boxer_f_00", "crm_dog_poodlestandard_f_00"}
  KINDS.dog = function(p)
    local list = H.candidates(6)
    if #list < 2 or not onFoot(p) or S.room() == 0 or not S.model(DOGS) then return false end
    local owner, spot = list[1], pos(list[#list])      -- the dog sits where somebody further away stands now
    if dist(spot, pos(owner)) < 20 then return false end
    local ev = H.ev()
    ev.people, ev.line, ev.late = {owner}, "A dog ran away: it is at the marker", "The dog went home by itself"
    ev.limit = math.max(ev.limit, 150)
    hold(owner); mark(owner, "green")
    ev.spotMark = H.markSpot(spot, "yellow")
    vh.after(300, function()                     -- making it takes the game a moment
      if H.ev() ~= ev then return end
      local first = math.random(#DOGS)
      ev.dog = S.person{model = {DOGS[first], table.unpack(DOGS)}, at = spot, pose = "dog_sniff", name = "Runaway dog", stay = 600000, gone = function(why) ev.dogDead = why == "dead" end}
      if not ev.dog then finish("The dog is back already") end
    end)
    ev.over = function() if ev.dog then S.leave(ev.dog, "home") end end
    return true
  end
  STEP.dog = function(p, here, now)
    local ev = H.ev()
    local owner, dog = ev.people[1], ev.dog
    if gone(owner, here, 220) or not dog then return end
    -- Whoever looks after the people of the mods may see it first: then the dog is let go already, and it had "found its own way home".
    local there = S.there(dog.ped)
    if (dog.over or not there) and not ev.dogDead then return finish("The dog found its own way home") end
    if ev.dogDead or not alive(dog.ped) then return finish("The dog is dead. The street will not forget that", nil, -9) end
    local at = pos(dog.ped)
    if not ev.found then
      if H.stood(at, here, 3.5, 2000, now) then
        ev.found, ev.can, ev.nextStep, ev.line = true, true, 0, "The dog follows you: bring it back"
        if ev.spotMark then vh.marker_remove(ev.spotMark) end
        S.still(dog.ped)
        H.question("call", {name = "The dog's owner", text = "\"You found my dog! Please bring it back.\"", yes = "Only for $100", no = "I'm on my way", seconds = 20})
      end
      return
    end
    if dist(at, here) > 70 then return finish("The dog ran off again", nil, -1) end
    if ev.yes and not ev.price then ev.price, ev.line = true, "The dog follows you: $100 are waiting" end
    if now >= ev.nextStep then ev.nextStep = now + 4000; n("TASK::TASK_GO_TO_ENTITY", dog.ped, p, -1, 1.5, 2.5) end
    if dist(pos(owner), here) < 4 then
      if ev.price then return finish("$100. The owner takes the dog and says nothing", 100, -3) end
      finish("The dog is home. Its owner thanks you", money(80, 200), 6)
    end
  end

  -- ---------------------------------------------------------------- somebody drunk, without a way home
  KINDS.drunk = function(p)
    local d = H.candidates(8)[1]
    if not d or not onFoot(p) then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {d}, true, "Somebody had too much to drink: talk to them", "They found a bench to sleep on"
    hold(d); mark(d, "green")
    S.pose(d, "drunk"); ev.posed = true
    return true
  end
  local DRUNK = {name = "Somebody drunk", text = "\"My home was... here. Yesterday it was here.\"", seconds = 25, options = {
    {id = "cab", text = "Pay them a cab", right = "$20"}, {id = "walk", text = "Walk them home"}, {id = "rob", text = "Take their wallet"}, {id = "no", text = "Not today"}}}
  STEP.drunk = function(p, here, now)
    local ev = H.ev()
    local d = ev.people[1]
    if gone(d, here, ev.goal and 1e9) then return end
    if ev.goal then
      if walk(ev, p, here, now, d) then finish("Home. They look for the key in the wrong pocket", money(50, 120), 6) end
      return
    end
    local pick = chosen(ev, p, here, d, DRUNK)
    if pick == "no" then return finish() end
    if pick == "cab" then
      local ok, why = vh.cash_take(20)
      if not ok then return finish("No cab: " .. tostring(why)) end
      vh.emit("expense", {from = "street-life", what = "a cab for somebody", sum = 20, t = S.minute()})
      finish("The cab is paid. They sleep in their own bed tonight", nil, 5)
    elseif pick == "walk" then
      if not lead(ev, p, d, "Their home", 90, 180) then return finish("They remember: it is right here") end
      ev.line = "Walk them home: to the marker"
    elseif pick == "rob" then
      local ok = take(money(30, 90), "a wallet")
      H.offence("robbery", 2, 40)
      finish(ok and "You take the wallet of somebody who can't stand" or "The wallet was empty", nil, -8)
    end
  end

  -- ---------------------------------------------------------------- an old person who does not know the way
  local function old(q) return string.lower(vh.model_name(vh.model_key(q) or 0) or ""):find("^a_[mf]_o_") ~= nil end
  KINDS.lost = function(p)
    local list = H.candidates(6)
    local who = list[1]
    for _, q in ipairs(list) do if old(q) then who = q break end end
    if not who or not onFoot(p) then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {who}, true, "Somebody looks confused: talk to them", "A neighbour took them home"
    hold(who); mark(who, "green")
    S.pose(who, "stressed"); ev.posed = true
    return true
  end
  local LOST = {name = "Somebody confused", text = "\"I only wanted bread. Where is my street?\"", seconds = 25, options = {
    {id = "call", text = "Call the family"}, {id = "walk", text = "Walk them home"}, {id = "bus", text = "Point to a bus stop"}}}
  STEP.lost = function(p, here, now)
    local ev = H.ev()
    local who = ev.people[1]
    if gone(who, here, ev.goal and 1e9) then return end
    if ev.goal then
      if walk(ev, p, here, now, who) then finish("The door opens, somebody cries. You brought them home", money(80, 200), 7) end
      return
    end
    if ev.wait then
      if H.stood(pos(who), here, 7, 15000, now) then finish("The family is here. They thank you", money(40, 100), 5) end
      return
    end
    local pick = chosen(ev, p, here, who, LOST)
    if pick == "call" then ev.wait, ev.line = true, "The family is coming: wait with them for 15 s"
    elseif pick == "walk" then
      if not lead(ev, p, who, "Their home", 90, 200) then return finish("They remember: it is this street", nil, 2) end
      ev.line = "Walk them home: to the marker"
    elseif pick == "bus" then finish("They walk off. It was the wrong way", nil, -2) end
  end

  -- ---------------------------------------------------------------- neighbours quarrel
  KINDS.quarrel = function()
    local list = H.candidates(6)
    local a = list[1]
    local b
    for i = 2, #list do if dist(pos(a), pos(list[i])) < 15 then b = list[i] break end end
    if not b then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {a, b}, true, "Two neighbours quarrel: go and listen", "They shout until it gets dark"
    hold(a); hold(b)
    face(a, b); face(b, a)
    vh.after(1500, function() if H.ev() == ev then S.pose(a, "stressed"); S.pose(b, "arms"); ev.posed = true end end)
    mark(a, "yellow")
    return true
  end
  local QUARREL = {name = "Two neighbours", text = "\"That's my parking space! Tell them whose it is!\"", seconds = 30, options = {
    {id = "share", text = "One week each"}, {id = "side", text = "It is yours"}, {id = "sell", text = "It is mine now", right = "$50"}, {id = "no", text = "Let them shout"}}}
  STEP.quarrel = function(p, here)
    local ev = H.ev()
    local a, b = ev.people[1], ev.people[2]
    if gone(a, here) or gone(b, here) then return end
    local pick = chosen(ev, p, here, dist(pos(b), here) < dist(pos(a), here) and b or a, QUARREL)
    if pick == "no" then finish()
    elseif pick == "share" then finish("One week each. Nobody is happy, so it must be fair", money(40, 100), 5)
    elseif pick == "side" then S.still(b); H.flee(b, a); finish("One of them thanks you. The other one won't forget it", money(60, 120), -1)
    elseif pick == "sell" then finish("They both pay you $25 to go away", 50, -4) end
  end

  -- ---------------------------------------------------------------- a collector whose charity does not exist
  KINDS.charity = function(p)
    local c = H.candidates(8)[1]
    if not c or not onFoot(p) then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {c}, true, "Somebody collects for a good cause: go and look", "The collector goes home with a full tin"
    hold(c); mark(c, "green")
    S.pose(c, "clipboard"); ev.posed = true
    return true
  end
  local CHARITY = {name = "Charity collector", text = "\"Twenty dollars for the poor sea turtles?\"", seconds = 25, options = {
    {id = "give", text = "Give something", right = "$20"}, {id = "papers", text = "Show me your papers"}, {id = "share", text = "Half of it for me"}, {id = "no", text = "Not today"}}}
  STEP.charity = function(p, here)
    local ev = H.ev()
    local c = ev.people[1]
    if not alive(c) then return finish("The collector is dead. Nobody wanted that", nil, -6) end
    local d = dist(pos(c), here)
    if ev.runs then
      if d > 200 then return finish("The collector got away with the tin") end
      if vh.ticks() > ev.runs and (d < 2.5 and onFoot(p) or d < 25 and n("PED::IS_PED_RAGDOLL", c)) then      -- 3 s ahead of you
        n("TASK::CLEAR_PED_TASKS", c, true, false)
        ev.back = {key = S.keep(c)}
        local given = H.handOver(c)
        finish(given and "The fake collector is caught, the police take over" or "You caught the fake collector", money(100, 250) + (given and 100 or 0), given and 6 or 5)
      end
      return
    end
    if d > 90 then return finish() end
    local pick = chosen(ev, p, here, c, CHARITY)
    if pick == "no" then finish()
    elseif pick == "give" then
      local ok, why = vh.cash_take(20)
      if not ok then return finish("Nothing given: " .. tostring(why)) end
      vh.emit("expense", {from = "street-life", what = "a donation", sum = 20, t = S.minute()})
      finish("The tin goes into a bag, the bag into a car. There were no turtles", nil, 1)
    elseif pick == "papers" then
      ev.runs, ev.told, ev.line, ev.can = vh.ticks() + 3000, true, "The fake collector runs: catch them on foot", nil
      S.still(c)
      n("TASK::TASK_FLEE_PED", c, p, 0, 0)
    elseif pick == "share" then
      local ok = take(100, "a share of a collection")
      finish(ok and "$100 from the tin. You both know what it was for" or "No share for you", nil, ok and -7 or -2)
    end
  end

  -- ---------------------------------------------------------------- a proposal, and somebody has to take the picture
  KINDS.proposal = function(p)
    local list = H.candidates(6)
    local a = list[1]
    local b
    for i = 2, #list do if dist(pos(a), pos(list[i])) < 12 then b = list[i] break end end
    if not b or not onFoot(p) then return false end
    local ev = H.ev()
    ev.people, ev.can, ev.line, ev.late = {a, b}, true, "Somebody is about to propose: go to them", "Somebody else took the picture"
    hold(a); hold(b)
    n("TASK::TASK_GO_TO_ENTITY", a, b, 6000, 1.5, 1.0)
    vh.after(4500, function() if H.ev() == ev and alive(a) and alive(b) then face(b, a); S.pose(a, "inspect"); ev.posed = true end end)
    mark(a, "green")
    return true
  end
  local PROPOSAL = {name = "A proposal", text = "\"Quick, could you take the picture? I'm about to ask!\"", seconds = 25, options = {
    {id = "photo", text = "Take the picture"}, {id = "shout", text = "Shout: say no!"}, {id = "no", text = "Not today"}}}
  STEP.proposal = function(p, here, now)
    local ev = H.ev()
    local a, b = ev.people[1], ev.people[2]
    if gone(a, here) or gone(b, here) then return end
    if ev.photo then
      if dist(pos(a), here) < 2.5 then ev.nearSince = nil return end      -- too close, nobody is in the picture
      if H.stood(pos(a), here, 8, 4000, now) then
        finish("The answer was yes, and you have the picture", money(60, 150), 5)
      end
      return
    end
    local pick = chosen(ev, p, here, a, PROPOSAL)
    if pick == "no" then finish()
    elseif pick == "photo" then
      ev.photo, ev.told, ev.line = true, true, "The picture: stand 3 to 8 m away for 4 s"
      S.pose(b, "cheer")
    elseif pick == "shout" then finish("They both look at you. The answer was no", nil, -4) end
  end

  -- ---------------------------------------------------------------- an open car with the key in it
  KINDS.key = function(p)
    if not onFoot(p) then return false end
    local car
    for _, v in ipairs(vh.nearby_vehicles(50, 16)) do
      if S.there(v) and dist(pos(v), pos(p)) > 5 and not H.some(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)) and n("ENTITY::GET_ENTITY_SPEED", v) < 0.5 and
        not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) and v ~= H.some(n("PLAYER::GET_PLAYERS_LAST_VEHICLE")) then car = v break end
    end
    if not car then return false end
    local owner                                  -- somebody a few steps further on, or there is nobody to look for
    for _, q in ipairs(H.candidates(6)) do local d = dist(pos(q), pos(car)); if d > 12 and d < 60 then owner = q end end
    if not owner then return false end
    local ev = H.ev()
    ev.people, ev.car, ev.can, ev.line, ev.late = {owner}, car, true, "A car stands open with the key in it: go and look", "The owner is back at the car"
    hold(owner)
    ev.carMark = mark(car, "yellow")
    return true
  end
  local KEY = {name = "An open car", text = "The key is in it, the window is down, and nobody is here.", seconds = 25, options = {
    {id = "owner", text = "Look for the owner"}, {id = "lock", text = "Shut it and hide the key"}, {id = "no", text = "Leave it"}}}
  STEP.key = function(p, here)
    local ev = H.ev()
    if not S.there(ev.car) then return finish("The car is gone") end
    if S.car(p) == ev.car then
      H.offence("car theft", 2, 45)
      return finish("You drive off in somebody else's car", nil, -8)
    end
    if gone(ev.people[1], here, 150) then return end
    if ev.look then
      if dist(pos(ev.people[1]), here) < 3 then finish("It was their car. They can't believe it is still there", money(120, 300), 6) end
      return
    end
    local pick = chosen(ev, p, here, ev.car, KEY)
    if pick == "no" then finish()
    elseif pick == "owner" then
      ev.look, ev.told, ev.line = true, true, "The car key: ask the marked person"
      if ev.carMark then vh.marker_remove(ev.carMark) end
      mark(ev.people[1], "green")
    elseif pick == "lock" then
      n("VEHICLE::SET_VEHICLE_DOORS_SHUT", ev.car, false)
      finish("The car is shut, the key lies on the tyre", nil, 3)
    end
  end
end
