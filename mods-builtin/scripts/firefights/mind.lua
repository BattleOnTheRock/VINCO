-- Firefights, what goes on in the people who fight you. Part of the mod firefights (main.lua loads it after nerves.lua). VINCO (PolyForm
-- Noncommercial 1.0.0), own work.
--   a nerve     0 to 100 for each, thrown once: by kind (gang, guard, passer-by) and by what they carry, never by who they look like.
--               One in ten has a good deal more. The profile moves all of them a little: Film down, Serious up
--               down: hit, a gun held at them, a friend falls (passers-by most), the last one left, you out of their sight or in cover
--               up:   somebody joins, you are badly hurt
--   under 45    they fall back a few steps and fight from there; under 30 they cower for a while; after that, or under 15, they give up when
--               you are near or have them at gunpoint, else they run. Nobody does it twice in six seconds, and one of all of them a second
--   together    somebody shouts, and up to two of the same gang or the same guards come, if any are near; one keeps you busy while another
--               goes round you; one goes to a friend who sits there wounded, and the two get away; one runs to a parked car
-- Looked at twice a second for all of them. Only people of the street: q.ours (nerves.lua) leaves out story people, officers, medics and whoever
-- another mod made or holds.
-- What the game does with it: running (TASK_FLEE_PED), fighting (TASK_COMBAT_PED with 2), raised hands and SET_PED_COMBAT_MOVEMENT 1 (holds the
-- place) are known from other mods and the menu. TASK_COWER is new here: after 1.5 s the game is asked whether they cower, and after three times no
-- they squat instead. Whether a stranger gets into a parked car, and how far somebody gets who goes round you, is in the log.

return function(vh, H)
  local M, S, N, cfg = {}, H.S, H.N, H.cfg
  local function n(name, ...) return vh.native(name, ...) end
  local BLOCK = "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"
  local BASE = {gang = {60, 18}, guard = {66, 14}, passer = {52, 18}}      -- middle, and how far it goes either way
  local BY_PROFILE = {[2] = -10, [4] = 10}
  local DOWN = {gang = 8, guard = 10, passer = 20}      -- a friend falls
  local BACK, HIDE, LAST = 45, 30, 15
  local EVERY, EACH = 1000, 6000                  -- ms between two decisions of all of them, and of the same one
  local count = {back = 0, hide = 0, up = 0, ran = 0, shout = 0, round = 0, help = 0, car = 0}
  local cower = {no = 0}
  local nextStep, nextPlan, nextWord = 0, 0, 0
  M.count, M.cower = count, cower
  local function chance(c) return math.random(100) <= c end
  local function log(...) vh.log("firefights: " .. string.format(...)) end
  local function yes(v) return v ~= nil and v ~= false and v ~= 0 end
  local function far(a, b) return S.far(S.pos(a), S.pos(b)) end
  function M.say(q, line, now)                    -- one voice at a time, for all of them
    if now < nextWord or not vh.has("say") then return false end
    nextWord = now + 2500
    return vh.say(q.ped, line)
  end
  local function move(q, by, why)
    if not q.nerve then return end
    q.nerve = math.max(0, math.min(100, q.nerve + by))
    if by < 0 then q.why = why end
  end
  M.move = move
  -- Something that comes later, if they are still at the same thing by then.
  local function later(q, ms, fn)
    local state, step = q.state, (q.step or 0) + 1
    q.step = step
    vh.after(ms, function() if q.state == state and q.step == step and S.alive(q.ped) then fn() end end)
  end
  local function stay(q, on)                      -- they hold their place and do not come forward; what the game had is put back
    if on and q.moved == nil then
      local was = n("PED::GET_PED_COMBAT_MOVEMENT", q.ped)
      if math.type(was) == "integer" then q.moved = was n("PED::SET_PED_COMBAT_MOVEMENT", q.ped, 1) end
    elseif not on and q.moved ~= nil then
      if S.alive(q.ped) then n("PED::SET_PED_COMBAT_MOVEMENT", q.ped, q.moved) end
      q.moved = nil
    end
  end

  -- ---------------------------------------------------------------- the nerve, and what moves it
  function M.new(q, now)
    local b = BASE[q.kind]
    if not b or not S.me() then return end
    q.armed = n("WEAPON::IS_PED_ARMED", q.ped, 7) == true
    q.last, q.next = N.share(q.ped), now + 2000
    q.nerve = 50
    local carries = q.armed and 10 or n("WEAPON::IS_PED_ARMED", S.me(), 7) == true and -15 or 0      -- fists against fists, or against your gun
    move(q, b[1] - 50 + (math.random() + math.random() - 1) * b[2] + carries + (BY_PROFILE[cfg.profile] or 0))
    if chance(10) then move(q, 25) end            -- this one does not scare easily
  end
  function M.look(foes, now, fight)               -- every 1.5 s, with everybody who fights you now
    local me = S.me()
    if not me then return end
    local all = N.known()
    local now_ = #foes + N.hidden()
    if fight.were and now_ > fight.were then for _, f in ipairs(foes) do if all[f.key] then move(all[f.key], 5) end end end      -- somebody joins
    fight.were = now_
    if now_ == 1 and fight.peak >= 2 and not fight.alone then
      fight.alone = true
      move(all[foes[1].key], -15, "alone")
    end
    local health = N.share(me)
    for _, h in ipairs({{0.5, 8}, {0.25, 12}}) do
      if health > 0 and health < h[1] and not fight["you" .. h[2]] then
        fight["you" .. h[2]] = true
        for _, f in ipairs(foes) do if all[f.key] then move(all[f.key], h[2]) end end
      end
    end
    if not cfg.nerve then return end
    local covered = yes(n("PED::IS_PED_AIMING_FROM_COVER", me))
    for i = 1, math.min(4, #foes) do              -- they cannot get at you: that wears them down, twelve at most
      local q = all[foes[i].key]
      if q and q.ours and (covered or n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q.ped, me, true, false) ~= true) and (q.blind or 0) < 12 then
        q.blind = (q.blind or 0) + 2
        move(q, -2, "unseen")
      end
    end
  end
  local function fallen(q, fight)                 -- one of them is down: the others see it
    q.fell = true
    fight.blood = true
    for _, o in pairs(N.known()) do
      if o ~= q and o.nerve and (o.state == "fights" or H.AWAY[o.state]) and S.alive(o.ped) and far(o.ped, q.ped) < 40 then move(o, -DOWN[o.kind], "friend-down") end
    end
  end

  -- ---------------------------------------------------------------- what they do
  local function back(q, now, me)
    q.state, q.backAt = "back", now
    count.back = count.back + 1
    log("a %s falls back, nerve %d, %s", N.KINDS[q.kind].name, math.floor(q.nerve), q.why or "at-once")
    if chance(40) then M.say(q, "curse_loud", now) end
    stay(q, true)
    q.stays = now + 20000
    n("TASK::TASK_FLEE_PED", q.ped, me, 0, 0)
    later(q, 2500 + math.random(1500), function() N.fightOn(q) end)
  end
  local function last(q, now, me)                 -- no nerve left: near you or at gunpoint they give up, else they are gone
    local near = far(q.ped, me) < 15 or now - (q.heldAt or -1e9) < 3000
    local badly = N.share(q.ped) < 0.4
    if N.may("hands") and chance((near or badly) and 75 or 20) and N.giveUp(q, q.why or "no-nerve") then
      count.up = count.up + 1
      M.say(q, "beg", now)
      return
    end
    if N.may("runs") and not badly then
      count.ran = count.ran + 1
      M.say(q, "scared_loud", now)
      return N.run(q, q.why or "no-nerve")
    end
    q.nerve = 50                                  -- nowhere to go: they fight on
    N.fightOn(q)
  end
  function M.duck(ped, ms, still)                 -- still(): is it wanted when the game is asked? Also for who stands around (street.lua)
    local me = S.me()
    if cower.no >= 3 or not me then return S.pose(ped, "squat") end
    n("TASK::TASK_COWER", ped, ms, me, 0)
    vh.after(1500, function()
      if not still() or not S.alive(ped) then return end
      local ok = yes(n("PED::_IS_PED_COWERING", ped))
      log("they cower: %s", tostring(ok))
      if ok then cower.no = 0 else cower.no = cower.no + 1 S.pose(ped, "squat") end
    end)
  end
  local function hide(q, now, me)
    q.state, q.hid = "hides", true
    count.hide = count.hide + 1
    log("a %s hides, nerve %d, %s", N.KINDS[q.kind].name, math.floor(q.nerve), q.why or "at-once")
    M.say(q, "scared_loud", now)
    n(BLOCK, q.ped, true)
    local ms = 5000 + math.random(4000)
    M.duck(q.ped, ms, function() return q.state == "hides" end)
    later(q, ms, function()
      local t, you = vh.ticks(), S.me()
      if not you then return end
      n(BLOCK, q.ped, false)
      S.still(q.ped)
      move(q, 10)
      if q.nerve >= HIDE then N.fightOn(q) else last(q, t, you) end
    end)
  end
  local function decide(q, now, me)               -- true: something came of it
    if S.car(q.ped) then return false end         -- at the wheel it is the game's business
    if q.nerve >= HIDE then
      if now - (q.backAt or -1e9) < 20000 or far(q.ped, me) > 45 then return false end
      back(q, now, me)
    elseif q.nerve >= LAST and not q.hid then hide(q, now, me)
    else last(q, now, me) end
    return true
  end

  -- ---------------------------------------------------------------- several of them
  local function shout(q, now, me, fight)
    local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", q.ped)
    local come = 0
    count.shout = count.shout + 1
    M.say(q, "curse_loud", now)
    for _, p in ipairs(vh.nearby_people(50, 24)) do
      if come == 2 then break end
      if N.free(p) and N.kind(p) == q.kind and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p) == group and far(p, q.ped) < 40 then
        come = come + 1
        n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, q.ped, 1000, 0.0, 0.0, 0.0)      -- they look first
        vh.after(700 + come * 600, function()
          if N.fight() == fight and S.alive(p) and S.me() and not S.taken(p) then n("TASK::TASK_COMBAT_PED", p, S.me(), 0, 2, 0, 0) end
        end)
      end
    end
    log("a %s shouts for help, %d come", N.KINDS[q.kind].name, come)
  end
  local function goRound(a, b, now, me)           -- a keeps you busy, b takes the side
    local m, pa, pb = S.pos(me), S.pos(a.ped), S.pos(b.ped)
    local wa, wb = math.atan(pa.y - m.y, pa.x - m.x), math.atan(pb.y - m.y, pb.x - m.x)
    local side = math.sin(wb - wa) >= 0 and 1 or -1      -- the side b is on already
    local reach = math.max(10, math.min(18, S.far(pb, m) * 0.6))
    local to = {x = m.x + math.cos(wa + side * 1.6) * reach, y = m.y + math.sin(wa + side * 1.6) * reach, z = m.z}
    stay(a, true)
    a.stays = now + 12000
    b.state, b.to, b.till, b.beside = "round", to, now + 9000, wa
    count.round = count.round + 1
    n(BLOCK, b.ped, true)
    n("TASK::TASK_GO_TO_COORD_ANY_MEANS", b.ped, to, 3.0, nil, false, 0, -1.0)
    log("two of them: one stays at %.0f m, one goes round from %.0f m", S.far(pa, m), S.far(pb, m))
  end
  local function helpUp(w, f, now)                -- f goes to w, who sits there wounded
    count.help = count.help + 1
    f.state, f.with, f.till, f.knelt = "helps", w, now + 14000, nil
    n(BLOCK, f.ped, true)
    n("TASK::TASK_GO_TO_ENTITY", f.ped, w.ped, -1, 1.5, 3.0)
    log("one goes to a wounded friend, %.0f m", far(f.ped, w.ped))
  end
  local function plan(now, me, fight)             -- once a second, one thing at a time
    local able, wounded = {}, nil
    for _, q in pairs(N.known()) do
      if q.ours and q.nerve and S.alive(q.ped) then
        if q.state == "sits" and not q.helped then wounded = q
        elseif q.state == "fights" and not S.car(q.ped) then able[#able + 1] = {q = q, d = far(q.ped, me)} end
      end
    end
    if #able == 0 then return end
    table.sort(able, function(a, b) return a.d < b.d end)
    if fight.blood and not fight.shout then
      fight.shout = true
      for _, e in ipairs(able) do if e.q.kind ~= "passer" then if chance(40) then shout(e.q, now, me, fight) end break end end
      return
    end
    if wounded and not fight.help then
      for _, e in ipairs(able) do
        if e.q.kind == wounded.kind and e.q.nerve >= 35 and far(e.q.ped, wounded.ped) < 25 then
          fight.help, wounded.helped = true, true
          return chance(60) and helpUp(wounded, e.q, now) or nil
        end
      end
    end
    if #able >= 2 and now >= (fight.round or 0) then
      local a, b
      for _, e in ipairs(able) do
        if e.q.armed and e.q.nerve >= 50 and e.d > 12 and e.d < 60 and now - (e.q.hitAt or -1e9) > 2000 then if not a then a = e.q elseif not b then b = e.q end end
      end
      if a and b then
        fight.round = now + 15000
        goRound(a, b, now, me)
      end
    end
  end
  function M.ran(q)                               -- nerves.lua: this one runs. One of a fight may take a car that stands there
    local fight, me = N.fight(), S.me()
    if not cfg.together or not q.ours or not fight or fight.car or not me or not chance(50) then return end
    local at, you = S.pos(q.ped), S.pos(me)
    local yours = S.car(me) or n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    for _, v in ipairs(vh.nearby_vehicles(45, 16)) do
      local d = S.far(S.pos(v), at)
      if d < 22 and d < S.far(S.pos(v), you) and v ~= yours and not n("ENTITY::IS_ENTITY_DEAD", v) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) ~= true
        and n("VEHICLE::IS_VEHICLE_SEAT_FREE", v, -1) == true and (n("ENTITY::GET_ENTITY_SPEED", v) or 9) < 0.5 then
        fight.car, q.car, q.till = true, v, vh.ticks() + 15000
        vh.after(600, function()                  -- they look round for it first
          if q.car == v and q.state == "runs" and S.alive(q.ped) and S.there(v) then
            log("one runs to a car, %.0f m", d)
            n("TASK::TASK_ENTER_VEHICLE", q.ped, v, 12000, -1, 2.0, 1)
          end
        end)
        return
      end
    end
  end

  -- ---------------------------------------------------------------- twice a second
  local function away(q, now, me)                 -- those who are at something: is it done?
    if q.state == "round" then
      local left = S.far(S.pos(q.ped), q.to)
      if left < 4 or now > q.till or now - (q.hitAt or -1e9) < 600 then
        local m, p = S.pos(me), S.pos(q.ped)
        log("the one who went round: %.0f m short, %.0f degrees beside the other, after %.0f s", left, math.abs(math.deg(math.atan(math.sin(math.atan(p.y - m.y, p.x - m.x) - q.beside),
          math.cos(math.atan(p.y - m.y, p.x - m.x) - q.beside)))), (now - q.till + 9000) / 1000)
        N.fightOn(q)
      end
    elseif q.state == "helps" then
      local w = q.with
      if now > q.till or now - (q.hitAt or -1e9) < 600 or not S.alive(w.ped) or w.state ~= "sits" then S.still(q.ped) return N.fightOn(q) end
      if q.knelt then
        if now - q.knelt < 5000 then return end
        S.still(w.ped)                            -- up again, and away with the two of them
        S.claim(w.ped, false)
        n(BLOCK, w.ped, false)
        n(BLOCK, q.ped, false)
        S.still(q.ped)
        log("the two of them get away")
        N.run(w, "with-a-friend")
        N.run(q, "with-a-friend")
      elseif far(q.ped, w.ped) < 2.5 then
        q.knelt = now
        S.pose(q.ped, "inspect")
      end
    end
  end
  function M.tick(now)
    local me, fight = S.me(), N.fight()
    if not me or not fight then return end
    local aimed = cfg.nerve and vh.has("aimed_entity") and vh.aimed_entity(300) or nil
    local first
    for _, q in pairs(N.known()) do
      if q.ours and q.nerve then
        local alive = S.alive(q.ped)
        if not alive then if not q.fell and S.there(q.ped) then fallen(q, fight) end
        elseif q.state == "fights" or H.AWAY[q.state] then
          local s = N.share(q.ped)
          local loss = (q.last or s) - s
          q.last = s
          if loss > 0.01 then
            q.hitAt, fight.blood = now, true
            move(q, -math.max(6, loss * 70), "hit")
            if H.wounds then H.wounds.hit(q, loss) end
          end
          if aimed ~= nil and aimed == q.ped then
            q.heldAt = now
            if (q.held or 0) < 30 and far(q.ped, me) < 20 then q.held = (q.held or 0) + 5 move(q, -5, "gunpoint") end
          end
          if q.stays and now > q.stays then q.stays = nil stay(q, false) end
          if H.AWAY[q.state] then away(q, now, me)
          elseif cfg.nerve and q.nerve < BACK and now >= q.next and (not first or q.nerve < first.nerve) then first = q end
        elseif q.state == "runs" and q.car then
          if S.car(q.ped) == q.car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", q.car, -1) == q.ped then
            count.car = count.car + 1
            log("one got away in a car")
            n("TASK::TASK_VEHICLE_DRIVE_WANDER", q.ped, q.car, 28.0, 786603, false)
            q.car = nil
          elseif now > q.till then
            log("they did not get into the car")
            q.car = nil
            if not S.car(q.ped) then n("TASK::TASK_FLEE_PED", q.ped, me, 0, 0) end
          end
        elseif q.state == "gave up" and cfg.nerve and not q.thought and now - q.upAt > 5000 and far(q.ped, me) > 18 then      -- you walk off: some use it
          q.thought = true
          if chance(35) then log("one who gave up uses the moment") if H.after then H.after.ran() end N.let(q, "run") end
        end
      end
    end
    if first and now >= nextStep then
      first.next = now + EACH
      if decide(first, now, me) then nextStep = now + EVERY end
    end
    if cfg.together and now >= nextPlan then nextPlan = now + 1000 plan(now, me, fight) end
  end
  function M.loosen(q) q.stays = nil stay(q, false) end
  function M.let(q) M.loosen(q) end
  function M.stop() for _, q in pairs(N.known()) do M.loosen(q) end end
  function M.word()
    return string.format("%d fell back, %d hid, %d ran, %d gave up", count.back, count.hide, count.ran, count.up)
  end
  function M.groupWord()
    return string.format("%d shouts, %d went round you, %d helped, %d by car", count.shout, count.round, count.help, count.car)
  end
  return M
end
