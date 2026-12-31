-- Injuries: now and then a passer-by helps. You stand still, one of your wounds bleeds badly, and somebody who walks by comes, kneels down and presses on
-- it. Less good than an officer (firstaid.lua, "passer"): one attempt for each wound, on the trunk they can only slow it down, and head and neck they
-- leave alone. One person at a time, on foot, in no hurry, no officer, nobody of the story, of another mod or in a fight.
-- They go again when officers or medics take over, when shots fall, when you have stars for more than a moment, walk off or go down, and after a minute. One exit: P.stop.
-- They get up first and are sent on their way once they stand: an order given while the posture still ends is lost, and they stood there (2026-12-30).
-- H: {S, n, F, aided, on = function, worst = function -> the wound, busy = function -> somebody else has you, log, tell}
return function(vh, H)
  local S, n = H.S, H.n
  local P, cur = {WILL = 0.3, PAUSE = 600000, STILL = 4000}, nil      -- WILL: how often somebody comes at all, rolled once for each wound
  local NEAR, TREAT, STAY, STARS = 18, 0.8, 60000, 3000      -- metres; metres beside you; ms on their knees; ms with stars until they go
  local isPolice = load(vh.read_file("police.lua"), "=police")()(vh, function(...) return n(...) end)
  local still, nextAt = nil, 0
  function P.roll() return math.random() end      -- a test puts its own numbers here
  function P.on() return cur ~= nil end
  local function calm(p)                         -- not running away, not fighting
    return n("PED::IS_PED_FLEEING", p) ~= true and n("PED::IS_PED_IN_COMBAT", p, S.me()) ~= true and n("PED::IS_PED_IN_MELEE_COMBAT", p) ~= true
  end
  local function shots(ped, at) return n("PED::IS_PED_SHOOTING", ped) == true or n("MISC::HAS_BULLET_IMPACTED_IN_AREA", at, 15.0, true, true) == true end
  local function fits(p, at)
    if not S.alive(p) or S.taken(p) or S.car(p) or S.far(S.pos(p), at) > NEAR or n("PED::IS_PED_HUMAN", p) ~= true then return false end
    if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) == true or vh.has("story_person") and vh.story_person(p) then return false end
    if isPolice(p) then return false end           -- officers have their own way
    if not calm(p) or n("TASK::IS_PED_RUNNING", p) == true or n("TASK::IS_PED_SPRINTING", p) == true then return false end
    return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, S.me(), true, false) == true
  end
  local leaving = {}                              -- those who get up: {ped, held, at}
  local UP, RISE = 1.35, 7000                     -- metres head over feet: they stand; ms, then they go whatever the height says
  local function away(c, load)                    -- load: another world, nobody is touched
    S.claim(c.ped, false)
    if c.held and S.there(c.ped) then vh.release(c.ped) end
    if load or not S.alive(c.ped) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, false)
    if not c.risen then S.still(c.ped) end
    n("TASK::TASK_WANDER_STANDARD", c.ped, 10.0, 0)
  end
  local function height(p)                        -- metres from the feet to the head, or nil
    local zero = {x = 0.0, y = 0.0, z = 0.0}
    local h, f = n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_head"), zero), n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_l_foot"), zero)
    return type(h) == "table" and type(f) == "table" and h.z - f.z or nil
  end
  function P.free(load)                           -- nobody is waited for any longer: the mod ends, or another world
    local list = leaving
    leaving = {}
    for _, c in ipairs(list) do away(c, load) end
  end
  local function rise(now)
    for i = #leaving, 1, -1 do
      local c = leaving[i]
      local up = S.alive(c.ped) and height(c.ped)
      if not up or now - c.at > RISE or now - c.at > 1000 and up > UP then
        table.remove(leaving, i)
        c.risen = up and up > UP
        away(c)
      end
    end
  end
  -- quick: they run from something, nobody waits until they stand
  function P.stop(why, load, quick)
    if load then P.free(true) end
    local c = cur
    if not c then return end
    cur, still, nextAt = nil, nil, vh.ticks() + P.PAUSE
    H.log("the passer-by goes: " .. why)
    if H.aided.by() == "passer" then if load then H.aided.drop() else H.aided.stop(why) end end
    if load or quick or not c.kneel or not S.alive(c.ped) or not height(c.ped) then return away(c, load) end
    S.still(c.ped)
    c.at = vh.ticks()
    leaving[#leaving + 1] = c
  end
  local function walk(d) return math.floor(8000 + d / 0.8 * 1000) end      -- ms for the way: they walk 1.3 m/s with a detour (measured), and 15 s for all were too few from 18 m (2026-12-30)
  local function begin(ped, now)
    local w, at = H.worst(), S.pos(ped)
    if not w or w.bleed < 1 or w.asked or w.passer or not H.F.may(w) or S.room() < 1 then return end
    for _, p in ipairs(vh.nearby_people(NEAR, 24)) do
      if fits(p, at) then
        w.asked = true                           -- somebody saw you: they come, or nobody does for this wound
        if P.roll() >= P.WILL then return H.log("a passer-by sees you and walks on") end
        local a = S.pos(p)
        local turn = math.atan(a.y - at.y, a.x - at.x)
        cur = {ped = p, me = ped, at = {x = at.x, y = at.y, z = at.z}, since = now, to = {x = at.x + math.cos(turn) * TREAT, y = at.y + math.sin(turn) * TREAT, z = at.z}}
        cur.walk = walk(S.far(a, cur.to))
        S.claim(p)
        cur.held = vh.has("adopt") and vh.adopt(p) == true      -- else the game may tidy them away on their way to you (2026-12-30)
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        n("TASK::CLEAR_PED_TASKS", p, true, false)
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, cur.to, 1.6, nil, false, 0, -1.0)
        H.log(string.format("a passer-by comes to help, %.0f m away", S.far(a, at)))
        return H.tell("somebody comes to help you, stand still")
      end
    end
  end
  local function go(ped, now)
    local c = cur
    if ped ~= c.me then return P.stop("somebody else is played") end
    if not S.alive(c.ped) then return P.stop("they are gone") end
    local at, p = S.pos(ped), S.pos(c.ped)
    if S.far(at, c.at) > 2.5 or S.car(ped) then return P.stop("you walk off") end
    if not calm(c.ped) then return P.stop("they are afraid", false, true) end
    if shots(ped, at) then return P.stop("shots", false, true) end
    if not c.kneel then
      if S.far(p, c.to) < 0.6 then
        c.kneel = now
        n("TASK::CLEAR_PED_TASKS", c.ped, true, false)
        n("ENTITY::SET_ENTITY_HEADING", c.ped, math.atan(p.x - at.x, at.y - p.y))
        S.pose(c.ped, "inspect")
      elseif now - c.since > c.walk then P.stop(string.format("they do not reach you, %.1f m are left", S.far(p, c.to)))
      elseif not c.again and now - c.since > 5000 and S.far(p, c.to) > 1.5 and (n("ENTITY::GET_ENTITY_SPEED", c.ped) or 0) < 0.2 then      -- they stand: told once more
        c.again = true
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS", c.ped, c.to, 1.6, nil, false, 0, -1.0)
      end
      return
    end
    if now - c.kneel > STAY then return P.stop("a minute is over") end
    H.aided.hear({from = "injuries", who = "player", skill = "passer"})
    if H.aided.by() ~= "passer" then return P.stop("somebody better looks after you") end
    local s = H.aided.state()
    if not c.thanked and (s == "held" or s == "slowed") then      -- one of the people you know from now on (Conversations)
      c.thanked = true
      vh.emit("known_add", {from = "injuries", who = tostring(c.ped), name = "Somebody who helped you", model = S.keep(c.ped), note = "pressed on your wound in the street"})
    elseif s == "failed" or s == "scene" then c.done = c.done or now if now - c.done > 5000 then P.stop("there is nothing more they can do") end end
  end
  function P.tick()                              -- twice a second
    if vh.paused() then return end
    local ped, now = S.me(), vh.ticks()
    rise(now)
    local why = not H.on() and "switched off" or S.whyNot() or H.busy()      -- a mission, stars, death; officers, medics, a clinic, on the ground
    if why and cur and vh.mission() == false and S.alive(ped) and H.on() and not H.busy() and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then
      cur.stars = cur.stars or now                -- stars that go again at once send nobody away; those that stay bring officers with weapons
      if now - cur.stars < STARS then return go(ped, now) end
    elseif cur then cur.stars = nil end
    if why then still = nil return P.stop(why) end
    if cur then return go(ped, now) end
    if now < nextAt then return end
    if S.car(ped) or (n("ENTITY::GET_ENTITY_SPEED", ped) or 9) > 0.3 or shots(ped, S.pos(ped)) then still = nil return end
    still = still or now
    if now - still >= P.STILL then begin(ped, now) end
  end
  function P.fresh() nextAt, still = 0, nil end      -- another world
  vh.every(500, P.tick)
  return P
end
