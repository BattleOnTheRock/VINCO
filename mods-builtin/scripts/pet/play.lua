-- Pet dog, third file: a dog with a life of its own.
--   the ball    you throw it (it flies when the game lets it, else it lies there), the dog runs, takes it into its mouth, brings it back and drops it
--               before you. The key beside the ball throws it again. An order of yours ends the game; five minutes without a throw do, too
--   its own     one switch, off, in testing: it runs to the car before it gets in, sits or sniffs while you stand around, rolls itself dry after
--               the rain, is frightened by shots as long as it does not trust you, and sleeps on its bed when you are at home at night.
--               With Needs: when your nerves are frayed ("body", stress from 60) and you stand around, it sits down beside you, and that calms
-- C: life.lua's C and {homeNear(p, far), need, save}
return function(vh, S, C)
  local P = {}
  local BALL, BED = "prop_am_baseball_ball_01a", "prop_am_dog_bed_01a"
  local MOUTH = {x = 0.0, y = 0.55, z = 0.25}
  P.models = {BALL, BED}
  local game                                      -- {e, state = "fly", "run", "back", "here", at, prompt, land}
  local wet, dried, stood, idleAt, fright, frightAt, bed, awake = 0, 0, nil, 0, nil, -1e9, nil, 0
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("pet: " .. string.format(...)) end
  local function own() return C.cfg().own == true end
  local nerves, nervesAt, leanAt = 0, -1e9, 0      -- what Needs says about your nerves, 0 to 100, and when; the next time it sits down beside you
  vh.on("body", function(_, v) if type(v) == "table" then nerves, nervesAt = tonumber(v.stress) or 0, vh.ticks() end end)

  -- ---------------------------------------------------------------- the ball
  local function endGame(why)
    local g = game
    if not g then return end
    game = nil
    if g.prompt then vh.note_close(g.prompt) end
    if S.there(g.e) then vh.delete(g.e) end
    if C.mode() == "ball" then C.heel() end
    log("the ball: %s, %d throws", why, g.throws)
  end
  P.endGame = endGame
  function P.playing() return game ~= nil end
  function P.state() return game and game.state end
  local function go(at) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", C.dog(), {x = at.x, y = at.y, z = at.z}, 3.0, nil, false, 0, -1.0) end
  local function fly(g)
    if g.prompt then vh.note_close(g.prompt) g.prompt = nil end
    local me = S.me()
    local p, h = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
    local fx, fy = -math.sin(h), math.cos(h)
    n("ENTITY::DETACH_ENTITY", g.e, true, true)
    n("ENTITY::SET_ENTITY_COORDS", g.e, {x = p.x + fx * 0.8, y = p.y + fy * 0.8, z = p.z + 0.9}, false, false, false, false, -1.0)
    n("ENTITY::FREEZE_ENTITY_POSITION", g.e, false)
    n("ENTITY::SET_ENTITY_COLLISION", g.e, true, true, false)
    n("ENTITY::SET_ENTITY_VELOCITY", g.e, {x = fx * 13, y = fy * 13, z = 6.0})
    g.from, g.dir, g.state, g.at, g.throws, g.checked = p, {x = fx, y = fy}, "fly", vh.ticks(), g.throws + 1, nil
    C.setMode("ball")
  end
  function P.throw()
    local dog = C.dog()
    if not dog then return C.say("Pet: no dog with you") end
    if S.car(S.me()) then return C.say("Pet: get out of the car first") end
    if game then
      if game.state == "here" then return fly(game) end
      return C.say("Pet: it has not brought the ball back yet")
    end
    if C.busy() or not S.free() then return C.say("Pet: not now") end
    if not C.heeds() then return end
    vh.after(0, function()
      local key, p = vh.find_model(BALL), S.pos(S.me())
      local e = key and C.dog() and vh.spawn_object(key, {x = p.x, y = p.y, z = p.z + 1.0}, 0)
      if not e then return C.say("Pet: the game makes no ball") end
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
      game = {e = e, throws = 0}
      fly(game)
      C.say(C.name() .. ": the ball!")
    end)
  end
  local function ball(now, dog, me)
    local g = game
    if C.mode() ~= "ball" and g.state ~= "here" then return endGame("another order") end
    if not S.there(g.e) then return endGame("the ball is gone") end
    if S.car(me) then return endGame("you drive") end
    local b, d, p = S.pos(g.e), S.pos(dog), S.pos(me)
    if g.state == "fly" then
      if now - g.at < 1200 then return end
      if S.far(b, g.from) < 4 then                -- it did not fly: it lies there
        local at = {x = g.from.x + g.dir.x * 16, y = g.from.y + g.dir.y * 16, z = g.from.z + 0.3}
        n("ENTITY::SET_ENTITY_COORDS", g.e, at, false, false, false, false, -1.0)
        n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", g.e, true, true)
        b = S.pos(g.e)
      end
      log("the ball lies %.0f m away", S.far(b, g.from))
      g.state, g.at = "run", now
      go(b)
    elseif g.state == "run" then
      if S.far(d, b) < 1.8 then
        n("ENTITY::SET_ENTITY_COLLISION", g.e, false, false, false)
        n("ENTITY::ATTACH_ENTITY_TO_ENTITY", g.e, dog, 0, MOUTH, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
        g.state, g.at, g.told = "back", now, now
        go(p)
      elseif now - g.at > 15000 then C.say(C.name() .. " cannot find the ball") return endGame("not reached")
      elseif now - (g.told or g.at) > 4000 then g.told = now go(b) end
    elseif g.state == "back" then
      if S.far(d, p) < 2.5 or now - g.at > 20000 then
        n("ENTITY::DETACH_ENTITY", g.e, true, true)
        n("ENTITY::SET_ENTITY_COLLISION", g.e, true, true, false)
        n("ENTITY::SET_ENTITY_COORDS", g.e, {x = p.x + (d.x - p.x) * 0.5, y = p.y + (d.y - p.y) * 0.5, z = p.z}, false, false, false, false, -1.0)
        n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", g.e, true, true)
        g.state, g.at = "here", now
        if g.throws <= 5 then C.closer(1) end
        C.need().walk = math.min(100, C.need().walk + 8)
        vh.emit("calm", {by = 0.03})
        C.heel()
        if S.canPose("dog_beg") then C.hold(5000) S.pose(dog, "dog_beg") end
        g.prompt = vh.prompt{text = "Throw the ball again", entity = g.e, radius = 3, on_use = function() if game == g and g.state == "here" then P.throw() end end}
      elseif now - g.told > 1500 then g.told = now go(p) end
    elseif now - g.at > 300000 or S.far(p, b) > 25 then endGame("over") end
  end

  -- ---------------------------------------------------------------- frightened
  local function shots(me)                        -- somebody shoots close by, or you do
    if n("PED::IS_PED_SHOOTING", me) == true then return S.pos(me) end
    for i, p in ipairs(vh.nearby_people(40, 8)) do if i <= 8 and p ~= C.dog() and n("PED::IS_PED_SHOOTING", p) == true then return S.pos(p) end end
  end
  local function scare(now, dog, me, at)
    frightAt = now
    local bond = C.bond()
    if bond >= 80 then if S.canPose("dog_growl") then C.hold(3000) S.pose(dog, "dog_growl") end return log("shots: it stays at your side") end
    if bond >= 50 then C.hold(6000) S.pose(dog, "dog_rest") C.say(C.name() .. " ducks and looks at you") return log("shots: it ducks") end
    local d = S.pos(dog)
    local far = math.max(0.1, S.far(d, at))
    local x, y = (d.x - at.x) / far, (d.y - at.y) / far
    if far < 0.5 then x, y = 1, 0 end
    fright = now + 12000
    C.hold(12000)
    S.still(dog)
    go({x = d.x + x * 25, y = d.y + y * 25, z = d.z})
    C.say(C.name() .. " is frightened and runs")
    log("shots: it runs")
  end
  local nextShot = 0
  function P.frame(now)
    if not own() or now < nextShot then return end
    nextShot = now + 200
    local dog, me = C.dog(), S.me()
    if not dog or not me or now - frightAt < 45000 or S.car(me) or game or C.mode() ~= "follow" or C.busy() then return end
    local at = shots(me)
    if at then scare(now, dog, me, at) end
  end

  -- ---------------------------------------------------------------- its own little ways
  local function toBed(show)
    if bed then S.strike(bed.set) bed = nil end
    if show then
      local b = {}
      bed = b
      vh.after(0, function()
        local set = S.things({{model = BED, at = show, heading = 0}})
        if bed ~= b then return S.strike(set) end
        b.set = set
        if set and set[1] then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", set[1], true, true) end
      end)
    end
  end
  function P.asleep() return bed ~= nil end
  local function ways(now, dog, me)
    local p, d = S.pos(me), S.pos(dog)
    local rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0
    local soaked = rain > 0.2 or n("ENTITY::IS_ENTITY_IN_WATER", dog) == true
    if soaked and not S.car(dog) then wet = math.min(60, wet + 1) dried = 0 elseif wet > 0 then dried = dried + 1 end
    if bed then                                   -- it sleeps until you go
      local hour = S.hour()
      if S.far(p, bed.at) > 12 or S.car(me) or hour >= 7 and hour < 21 then toBed() C.heel() log("it wakes up") return end
      if now >= awake then awake = now + 20000 C.hold(21000) if not S.canPose("dog_sleep") or not S.runs(dog, "dog_sleep") then S.pose(dog, "dog_sleep") end end
      return
    end
    if stood and stood.idle and C.mode() == "follow" and (S.car(me) or S.far(p, stood.at) > 1.5) then stood = nil S.still(dog) return C.heel() end      -- you go on
    if S.car(me) or C.mode() ~= "follow" then stood = nil return end
    if C.busy() then return end
    if wet >= 20 and dried >= 5 and S.far(p, d) < 12 then
      wet, dried = 0, 0
      C.hold(7000)
      S.pose(dog, "dog_roll")
      C.say(C.name() .. " rolls itself dry" .. (S.far(p, d) < 2.5 and ". Now you are wet, too" or ""))
      return log("it rolls itself dry")
    end
    if not stood or S.far(p, stood.at) > 1.5 then
      stood = {at = p, since = now}
      return
    end
    local hour = S.hour()
    if (hour >= 22 or hour < 6) and now - stood.since > 15000 and C.homeNear(p, 25) and S.canPose("dog_sleep") then
      stood = nil
      local at = {x = d.x, y = d.y, z = d.z}
      toBed(at)
      bed.at, awake = at, now + 20000
      C.hold(21000)
      S.pose(dog, "dog_sleep")
      C.say(C.name() .. " lies down and sleeps")
      return
    end
    if now - stood.since > 20000 and now >= idleAt then
      idleAt = now + 25000
      stood.idle = true
      if nerves >= 60 and now - nervesAt < 30000 and now >= leanAt and S.far(p, d) < 8 and S.canPose("dog_sit") then      -- it feels how you are
        leanAt = now + 300000
        C.hold(20000)
        S.pose(dog, "dog_sit")
        vh.emit("calm", {by = 0.05})
        C.say(C.name() .. " sits down beside you. You breathe out")
        return log("it sits down beside you, nerves %d", nerves)
      end
      local list = {}
      for _, x in ipairs({"dog_sit", "dog_sniff", "dog_rest", "dog_dig", "dog_bark"}) do if S.canPose(x) then list[#list + 1] = x end end
      if #list > 0 then
        C.hold(20000)
        S.pose(dog, list[(math.floor(now / 1000) % #list) + 1])
      end
    end
  end

  -- Getting into the car: it runs there first. true: it is on the way
  local boarding
  function P.board(car, dog)
    if not own() or (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 4 then boarding = nil return false end
    local now = vh.ticks()
    if not boarding or tostring(boarding.car) ~= tostring(car) then
      boarding = {car = car, since = now}
      n("TASK::TASK_GO_TO_ENTITY", dog, car, -1, 1.5, 3.0)
    end
    if S.far(S.pos(dog), S.pos(car)) < 3.2 or now - boarding.since > 6000 then boarding = nil return false end
    return true
  end

  function P.step(now, dog, me)                   -- once a second
    if not dog then if game then endGame("no dog") end if bed then toBed() end stood, fright = nil, nil return end
    if game then ball(now, dog, me) end
    if fright and now > fright then fright = nil C.heel() C.say(C.name() .. " comes back to you") end
    if own() and not fright and not game then ways(now, dog, me) elseif bed and not own() then toBed() C.heel() end
  end
  function P.stop() endGame("the end") toBed() stood, fright, boarding, leanAt = nil, nil, nil, 0 end
  return P
end
