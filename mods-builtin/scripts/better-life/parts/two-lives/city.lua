-- Two lives, the one you do not play is somewhere in the city, as a person. In testing, off until it is switched on: nobody has seen it in the game.
--   where       a real place of Map markers for the hour (coffee in the morning, a shop by day, a bar in the evening), within walking or driving
--               distance of you; asleep from one to seven. A new place every three hours of the game
--   there       come within 60 m and they stand beside the road there; the key beside them opens a talk
--   along       they walk with you, take a free seat in your car, and get out where they want to go. Ten minutes at most
--   never       in a mission, with the police after you, and never while you are changing over: then they are gone at once
--   clothes     a body the game gives no clothes is taken away unseen, and that is the end of it until the next start
-- C: {S, me, other, names, my, nearer, save, log, cfg, lines, tell(text)}
return function(vh, C)
  local S, M = C.S, {}
  local ID = "two-lives"
  local MODEL = {lucia = "player_story000_00", jason = "player_story000_01"}
  local HOURS = {                                 -- from, to, kinds of Map markers, what they do there
    {7, 11, {"food", "snack"}, "drink", "Had to get out. Coffee first"}, {11, 17, {"shop", "sight"}, "phone", "Just looking around"},
    {17, 21, {"food", "sight"}, "wait", "Hungry, and nobody cooks"}, {21, 25, {"bar", "fun"}, "smoke", "One drink. Maybe two"},
  }
  local NEAR, GONE, ALONG, PAUSE = 60, 90, 600000, 900000      -- m; m; ms together; ms until they show up again
  local plan, q, mark, panel, lift, along, broken      -- plan: {who, name, x, y, z, slot, day, pose, text}
  local askedAt, pauseTill, taskAt, spawning = -1e9, 0, 0, false
  M.model = MODEL
  local function n(name, ...) return vh.native(name, ...) end
  local function tr(t) return vh.translate and vh.translate(t) or t end

  function M.slot(hour) if hour < 1 then hour = hour + 24 end for i, h in ipairs(HOURS) do if hour >= h[1] and hour < h[2] then return i end end end
  function M.plan() return plan end
  function M.person() return q end
  local function shut() if panel then local p = panel panel = nil vh.note_close(p) end end
  local function unmark() if mark then vh.marker_remove(mark) mark = nil end end
  local function parted()                         -- no longer together: the others hear it, and the arrow goes
    if along or lift then vh.emit("with", {from = ID, kind = "friend", n = 0, seats = 0, names = {}}) end
    along = nil
    if lift then lift = nil vh.emit("guide_off", {from = ID}) end
  end
  function M.away(why, how)                       -- "walk": they turn round and are gone when you do not look; else at once
    shut() unmark() parted()
    if not q then return end
    pauseTill = vh.ticks() + PAUSE
    C.log("the other one goes: %s", why)
    local o = q
    if how ~= "walk" or not S.alive(o.ped) then q = nil S.leave(o, why, "now") return end
    S.offer(o, nil)
    o.far, o.stay, o.leaving = 40, nil, vh.ticks()
    if S.car(o.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", o.ped, 0, 0) vh.after(3000, function() if q == o and S.alive(o.ped) then n("TASK::TASK_WANDER_STANDARD", o.ped, 10.0, 0) end end)
    else S.still(o.ped) n("TASK::TASK_WANDER_STANDARD", o.ped, 10.0, 0) end
  end

  -- ---------------------------------------------------------------- where
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID or type(v.list) ~= "table" or q then return end
    local w, slot = C.me(), M.slot(S.hour())
    if not w or not slot then return end
    local good = {}
    for _, p in ipairs(v.list) do
      if type(p) == "table" and tonumber(p.x) and tonumber(p.y) and p.open ~= false then good[#good + 1] = p end
    end
    if #good == 0 then return end
    local p = good[(S.day() * 3 + slot) % math.min(6, #good) + 1]      -- not always the nearest
    plan = {who = C.other(), name = tostring(p.name or "a place"):sub(1, 40), x = p.x, y = p.y, z = tonumber(p.ground), slot = slot, day = S.day(), pose = HOURS[slot][4], text = HOURS[slot][5]}
    C.log("%s is at %s now", plan.who, plan.name)
    if M.lead then M.lead = nil M.where() end
  end)
  local function find()
    local slot = M.slot(S.hour())
    if not slot or vh.ticks() - askedAt < 20000 then return end
    askedAt = vh.ticks()
    vh.emit("place_find", {["for"] = ID, kinds = HOURS[slot][3], from = 150, to = 1200, most = 12})
  end
  function M.why()                                -- why nobody can be met now
    if not C.cfg().city then return "Switched off in the settings" end
    if broken then return broken end
    if not C.me() then return "The menu cannot tell whom you play" end
    if not S.free() then return C.notNow and C.notNow() or "Not now" end
    if along or lift then return "You are together" end
    if not M.slot(S.hour()) then return "Asleep. Try after seven" end
  end
  function M.where()                              -- "Where are you?"
    local no = M.why()
    if no then return vh.notify(no) end
    if not plan then M.lead = true askedAt = -1e9 find() vh.after(1500, function() if M.lead then M.lead = nil vh.notify("No answer. Try another part of town") end end) return end
    pauseTill = 0
    vh.notify(C.names[plan.who] .. ": \"" .. tr("Come by, I am here") .. ": " .. plan.name .. "\"")
    vh.emit("guide_to", {name = C.names[plan.who], x = plan.x, y = plan.y, z = plan.z or S.pos(S.me()).z, from = ID})
  end
  function M.text()
    if q and (along or lift) then return "with you" end
    local no = M.why()
    if no then return no end
    return plan and plan.name or "somewhere in the city"
  end

  -- ---------------------------------------------------------------- there
  local function dressed(ped)                     -- false only when the menu can read the clothes and there are none
    if not vh.has("outfit") then return true end
    local ok, o = pcall(vh.outfit, ped)
    local c = ok and type(o) == "table" and (type(o.pieces) == "table" and #o.pieces or tonumber(o.pieces))
    return c ~= 0
  end
  local talk
  function M.stand(p)                             -- p: where they stand; also for the test
    if q or spawning then return false end
    spawning = true
    local here = S.pos(S.me())
    local o, why = S.person{model = MODEL[p.who], at = p, heading = math.atan(-(here.x - p.x), here.y - p.y), pose = p.pose, name = C.names[p.who], text = "Talk", radius = 3, far = GONE,
      on_use = function() talk() end, gone = function(reason, o) q = nil pauseTill = math.max(pauseTill, vh.ticks() + PAUSE) if reason == "dead" then vh.after(20000, function() if S.there(o.ped) then vh.delete(o.ped) end end) end if reason ~= "over" then shut() unmark() parted() end end}
    spawning = false
    if not o then
      if why == "model" then broken = "Your game does not give them" end
      C.log("they cannot be put there: %s", tostring(why))
      pauseTill = vh.ticks() + 60000
      return false
    end
    q = o
    if not dressed(o.ped) then
      broken = "The game gives them no clothes"
      C.log("no clothes: taken away, off until the next start")
      M.away("no clothes", "now")
      return false
    end
    mark = vh.marker_add_for(o.ped, "friendly")
    if mark then vh.marker_name(mark, C.names[p.who]) end
    C.log("%s stands at %s", p.who, p.name)
    return true
  end
  local function beside(p)                        -- the road at the place, and six metres from its middle towards the place
    local r = vh.road_near and vh.road_near({x = p.x, y = p.y, z = p.z or S.pos(S.me()).z})
    if not r or S.far(r, p) > 80 then return end
    local d = math.max(0.1, S.far(r, p))
    local by = math.min(6, d)
    return {x = r.x + (p.x - r.x) / d * by, y = r.y + (p.y - r.y) / d * by, z = r.z}
  end

  -- ---------------------------------------------------------------- the talk
  local function say(text) if q and S.alive(q.ped) then vh.talk{ped = q.ped, name = C.names[plan and plan.who or C.other()], text = text, seconds = 8} end end
  local function join()                           -- walk with you
    along, taskAt = vh.ticks(), 0
    S.offer(q, "Talk", function() talk() end, nil, 3)
    q.far, q.stay = 200, nil
    S.still(q.ped)
    local names = {C.names[C.other()]}
    vh.emit("with", {from = ID, kind = "friend", n = 1, seats = 1, names = names})
  end
  local wants                                     -- who asked for a lift, until it is known where to
  local function off(goal)
    wants = nil
    join()
    lift = goal
    vh.emit("guide_to", {name = "Where they want to go", x = goal.x, y = goal.y, z = goal.z, from = ID})
    vh.notify("Take them there in your car")
  end
  local function drive()                          -- somewhere they want to go: a real place. Roads are known only about 400 m around you
    local mine = q
    wants = mine
    vh.emit("place_find", {["for"] = ID .. "-lift", kinds = {"food", "shop", "sight", "bar", "fun"}, from = 700, to = 1800, most = 12})
    vh.after(1200, function()
      if wants ~= mine then return end
      wants = nil
      if q ~= mine or not S.alive(mine.ped) or mine.leaving or not S.me() then return end
      local here = S.pos(S.me())
      for i = 1, 8 do
        local a = i * 0.785 + S.hour()
        local r = vh.road_near and vh.road_near({x = here.x + math.cos(a) * 380, y = here.y + math.sin(a) * 380, z = here.z})
        if r and S.far(r, here) > 250 then return off({x = r.x, y = r.y, z = r.z}) end
      end
      say("Forget it, I walk")
    end)
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID .. "-lift" or type(v.list) ~= "table" or not wants or wants ~= q or q.leaving or not S.alive(q.ped) then return end
    local good = {}
    for _, p in ipairs(v.list) do if type(p) == "table" and tonumber(p.x) and tonumber(p.y) and p.open ~= false then good[#good + 1] = p end end
    local p = good[(S.day() * 3 + S.hour()) % math.max(1, #good) + 1]
    if p then off({x = p.x, y = p.y, z = tonumber(p.ground) or S.pos(S.me()).z, open = true}) end      -- open: its road is looked for on the way there
  end)
  local function once(kind, by)                   -- a kindness counts once a day
    local my = C.my()
    if type(my.met) ~= "table" or my.met.on ~= S.day() then my.met = {on = S.day()} end
    if my.met[kind] then return false end
    my.met[kind] = true
    C.nearer(by) C.save()
    return true
  end
  M.once = once
  talk = function()
    if panel or not q or q.leaving then return end
    local my, w, o = C.my(), C.me(), C.other()
    local cool = my.near < 25
    local list = {{id = "day", text = "How was your day?"}}
    if along or lift then list[#list + 1] = {id = "bye", text = "Let us part here"}
    else
      list[#list + 1] = {id = "along", text = "Come along", why = cool and "Not after everything" or nil}
      list[#list + 1] = {id = "lift", text = "Can I take you somewhere?", why = cool and "Not after everything" or nil}
    end
    if my[w].owes > 0 then list[#list + 1] = {id = "back", text = "Give the money back", right = "$" .. math.floor(my[w].owes)} end
    list[#list + 1] = {id = "sorry", text = "I am sorry", why = my.near >= 45 and "There is nothing to be sorry for" or nil}
    list[#list + 1] = {id = "no", text = "See you"}
    if not (along or lift) then S.still(q.ped) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, S.me(), 3000, 0.0, 0.0, 0.0) end
    local mine = q
    panel = vh.talk{ped = q.ped, name = C.names[o], text = cool and "What do you want?" or plan and plan.text or "There you are", level = my.near >= 75 and 5 or my.near >= 45 and 4 or my.near >= 25 and 3 or 2, seconds = 30, options = list, on_answer = function(id)
      panel = nil
      if q ~= mine or not S.alive(mine.ped) then return end
      C.log("talk: %s", tostring(id))
      if id == "day" then once("day", 3) say(C.lines()[1] .. ".")
      elseif id == "along" then join() once("along", 3) say("All right. But I choose the music")
      elseif id == "lift" then drive()
      elseif id == "bye" then M.away("you part", "walk")
      elseif id == "back" then C.giveBack()
      elseif id == "sorry" then say(once("sorry", 8) and "Took you long enough. Forget it" or "You said that already")
      elseif id == "no" and not (along or lift) and not mine.leaving then S.pose(mine.ped, plan and plan.pose or "wait") end
    end}
  end
  M.talk = function() talk() end

  -- ---------------------------------------------------------------- once a second
  local function together(p, now)
    local car, theirs, d = S.car(p), S.car(q.ped), S.far(S.pos(p), S.pos(q.ped))
    if lift and lift.open and S.far(S.pos(p), lift) < 380 then      -- near enough to know its road
      local r = vh.road_near and vh.road_near({x = lift.x, y = lift.y, z = lift.z})
      if r and S.far(r, lift) < 150 then
        lift = {x = r.x, y = r.y, z = r.z}
        vh.emit("guide_to", {name = "Where they want to go", x = r.x, y = r.y, z = r.z, from = ID})
      end
    end
    if lift and theirs and S.far(S.pos(p), lift) < 25 and (n("ENTITY::GET_ENTITY_SPEED", car or p) or 0) < 2 then
      once("lift", 8)
      vh.emit("diary_line", {from = ID, text = "Gave " .. C.names[C.other()] .. " a lift"})
      say("This is it. Thank you for the ride")
      return M.away("they are there", "walk")
    end
    if now - along > ALONG then say("I have to go. See you at home") return M.away("ten minutes", "walk") end
    if d > 150 then vh.notify(C.names[C.other()] .. " lost sight of you") return M.away("left behind", "walk") end
    if now < taskAt then return end
    if car and not theirs then
      if d < 40 and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 3 then
        for s = 0, 3 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then taskAt = now + 9000 return n("TASK::TASK_ENTER_VEHICLE", q.ped, car, 9000, s, 2.0, 1) end end
      end
    elseif not car and theirs then taskAt = now + 4000 n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0)
    elseif not car then taskAt = now + 6000 n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", q.ped, p, {x = 1.2, y = -0.8, z = 0}, d > 12 and 3.0 or 2.0, -1, 1.0, true, false, false, false, false) end
  end
  function M.tick()
    local p, now = S.me(), vh.ticks()
    if q and (not p or not S.alive(p) or vh.mission and vh.mission() ~= false) then return M.away("a mission, or you are down", "now") end
    if not p then return end
    if q and q.leaving then                       -- they never stay in the world: taken away when nobody looks, after two minutes in any case
      local gone = now - q.leaving
      if gone > 120000 or gone > 20000 and not S.seen(S.pos(q.ped)) then M.away("out of sight", "now") end
      return
    end
    if not C.cfg().city then if q and not q.leaving then M.away("switched off", "walk") end return end
    if q and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 then vh.notify(C.names[C.other()] .. ": \"" .. tr("I was never here") .. "\"") return M.away("the police", "walk") end
    if q and along then return together(p, now) end
    if q or broken or not C.me() or not S.free() then return end
    local slot = M.slot(S.hour())
    if plan and (plan.slot ~= slot or plan.day ~= S.day() and slot ~= 4 or plan.who ~= C.other() or S.far(S.pos(p), plan) > 2500) then plan = nil end
    if not plan then return find() end
    if now < pauseTill or S.car(p) and (n("ENTITY::GET_ENTITY_SPEED", p) or 0) > 25 then return end
    if S.far(S.pos(p), plan) < NEAR then
      local at = beside(plan)
      if not at then plan = nil return end
      at.who, at.pose, at.name = plan.who, plan.pose, plan.name
      vh.after(0, function() M.stand(at) end)      -- not from here: the game stands still for a moment
    end
  end
  function M.turn() plan = nil M.away("you play them now", "now") pauseTill = vh.ticks() + 20000 end      -- never two of one
  function M.stop() M.away("the end", "now") end
  return M
end
