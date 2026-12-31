-- One undead: how somebody turns into one, what they do, how they hurt and what stops them. At most one new order a second for each.
--   shambler   follows noises, slow. runner: runs only while they see you, and for ten seconds after
--   m.state    "down" bitten and on the ground; "up"; m.life: what is left of them, counted here, not by the game
return function(vh, H)
  local n, S, C, log = H.n, H.S, H.C, H.log
  local D = {}
  local LIFE = {shambler = {60, 120, 100}, runner = {40, 80, 80}, caller = {60, 120, 100}, tank = {260, 420, 300}, lying = {50, 100, 90}, swamp = {90, 160, 140}, beast = {30, 60, 60}}
  local HEAD = vh.joaat("skel_head") & 0xFFFFFFFF
  local MEMORY = {shambler = 6000, runner = 10000}
  local TOUCH = 1.8
  local noFight = 0                                 -- how often the game's fight made one of them run away
  local floor                                       -- below this share of your health a reckoned hit does not go

  function D.reset(share) noFight, floor = 0, share end

  -- ---------------------------------------------------------------- looks and gait
  function D.dress(m)
    local ped = m.ped
    if m.kind == "beast" then return end            -- blood and gait are made for people
    if m.kind == "swamp" then n("PED::SET_PED_WETNESS_HEIGHT", ped, 1.0) end      -- out of the reeds, wet through
    if H.cfg.blood > 1 and not m.arcade then
      n("PED::APPLY_PED_DAMAGE_PACK", ped, C.blood[math.random(#C.blood)], H.cfg.blood == 2 and 0.5 or 1.0, 1.0)
      m.bloody = true
    end
    if C.gait == "motion" then n("PED::_REQUEST_MOTION_TYPE_ASSET", C.style, ped) m.style = "asked"
    elseif C.gait == "drunk" then n("PED::_SET_PED_DRUNKNESS", ped, true, C.sway) m.sway = true end
  end
  function D.plain(m)                               -- everything D.dress and D.up did to somebody of the street
    local ped = m.ped
    if m.bloody then n("PED::CLEAR_PED_BLOOD_DAMAGE", ped) end
    if m.style == "on" then n("PED::_CLEAR_PED_DESIRED_LOCO_MOTION_TYPE", ped) end
    if m.style then n("PED::_REMOVE_MOTION_TYPE_ASSET", C.style, ped) end
    if m.sway then n("PED::_SET_PED_DRUNKNESS", ped, false, 0.0) end
    m.bloody, m.style, m.sway = nil, nil, nil
  end
  local function calm(ped)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    n("PED::SET_PED_KEEP_TASK", ped, true)
  end

  -- ---------------------------------------------------------------- turning
  function D.up(m)                                  -- from now on one of them
    local ped = m.ped
    calm(ped)
    n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, H.herd.FULL)
    n("ENTITY::SET_ENTITY_HEALTH", ped, H.herd.FULL, nil, false, false)
    n("TASK::CLEAR_PED_TASKS", ped, false, false)
    D.dress(m)
    m.state, m.up, m.health, m.next = "up", true, H.herd.FULL, H.now() + 300
    m.life = (LIFE[m.kind] or LIFE.shambler)[H.hard()]
    m.at = S.pos(ped)
    if m.prompt then vh.note_close(m.prompt) m.prompt = nil end
    H.count("turned")
  end
  -- Somebody goes down and gets up again as one of them after `ms`. Until then you can help.
  function D.fall(m, ms)
    local ped = m.ped
    m.state, m.due = "down", H.now() + ms
    calm(ped)
    local d = S.me() and S.far(S.pos(ped), S.pos(S.me())) or 999
    if C.fall == "knock" and d < 45 and not vh.paused() and n("PED::IS_PED_ON_FOOT", ped) == true and n("PED::IS_PED_RAGDOLL", ped) ~= true then n("TASK::TASK_KNOCKED_OUT", ped, 60000, false)
    else n("TASK::CLEAR_PED_TASKS", ped, true, false) end
    if vh.has("prompt") and d < 45 then
      m.prompt = vh.prompt{text = "Help them", entity = ped, radius = 2.2, on_use = function() D.save(m) end}
    end
  end
  function D.save(m)
    if m.state ~= "down" then return end
    H.count("saved")
    H.herd.leave(m)                                 -- lent: they walk on
    if S.alive(m.ped) and S.me() then n("TASK::TASK_FLEE_PED", m.ped, S.me(), 0, 0) end
    vh.notify("Outbreak: they are back on their feet and run")
  end
  function D.bite(ped, by)                          -- a passer-by is caught
    if H.cfg.spread ~= true or H.herd.count() + H.lying() >= H.herd.cap() then return end
    local kind = H.kindFor(true)
    local m = H.herd.lend(ped, kind)
    if not m then return end
    D.fall(m, 6000 + math.random(6000))
    if by then by.next = H.now() + 2500 n("TASK::CLEAR_PED_TASKS", by.ped, true, false) end      -- they let go: this one is theirs
    return m
  end

  -- ---------------------------------------------------------------- what stops them
  -- lost: what the game took off this one; head: was it the head; hard: 1 film, 2 normal, 3 hard. Answers what is left. Pure.
  function D.hurt(life, lost, head, hard, kind)
    local onlyHead = hard == 3 and kind ~= "beast" or kind == "tank"      -- the head of an animal is not a bone we know
    if head then return life - lost * (hard == 1 and 3 or 2) - (onlyHead and 30 or 0) end
    return onlyHead and life or life - lost
  end
  local function wounds(m)                          -- true: it is over with them
    local ped = m.ped
    if not S.alive(ped) then return true end
    local now = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0
    local lost = m.health - now
    if lost > 0 then
      local bone = vh.hit_bone(ped)
      m.life = D.hurt(m.life, lost, bone ~= nil and (bone & 0xFFFFFFFF) == HEAD, H.hard(), m.kind)
      if m.life <= 0 then n("ENTITY::SET_ENTITY_HEALTH", ped, 0, nil, false, false) return true end
      if now < H.herd.FULL * 0.7 then               -- the game lays people down who have little left: how much is ours to count
        n("ENTITY::SET_ENTITY_HEALTH", ped, H.herd.FULL, nil, false, false)
        now = H.herd.FULL
      end
      m.woke = H.now()                              -- hit: they know where it came from
    end
    m.health = now
    return false
  end
  function D.fell(m)
    if m.gone then return end
    m.up, m.state, m.gone, m.wait = false, "gone", H.now(), nil
    local me = S.me()
    if me and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", m.ped, me, true, false) == true then m.mine = true H.count("beaten") end
    if H.onFell then H.onFell(m) end
  end

  -- ---------------------------------------------------------------- hurting you
  local function reckoned(m, me)
    local most, now = n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) or 200, n("ENTITY::GET_ENTITY_HEALTH", me) or 0
    local bite = most * C.bite * (m.kind == "tank" and 2 or 1) * ({0.7, 1, 1.4})[H.hard()]
    local left = math.max(math.floor(most * floor * 0.9), math.floor(now - bite))      -- never dead by our own hand: overwhelmed comes before that
    if left < now then n("ENTITY::SET_ENTITY_HEALTH", me, left, nil, false, false) vh.emit("health_taken", {by = now - left}) end
  end
  local function attack(m, me, d, now)
    local ped = m.ped
    if C.attack ~= "reckoned" and noFight < 3 then
      if n("PED::IS_PED_FLEEING", ped) == true then
        noFight = noFight + 1
        n("TASK::CLEAR_PED_TASKS", ped, true, false)
        if noFight == 3 then log("the game's fight makes them run away: from now on hits are reckoned only") end
      elseif not m.fight or now - m.fight > 5000 then
        m.fight = now
        n("TASK::TASK_COMBAT_PED", ped, me, 0, 0, 0, 0)
      end
    elseif d > 1.2 then n("TASK::TASK_GO_TO_ENTITY", ped, me, -1, 0.9, C.speeds[m.kind] or 1.0) end
    if d < TOUCH then m.beside = m.beside or now else m.beside = nil end
    if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", me, ped, true, false) == true then
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", me)
      m.hitAt, m.beside = now, now
      H.count("hits")
      H.onHit(m)
    elseif C.attack ~= "fight" and m.beside and now - m.beside > C.patience and now - (m.hitAt or 0) > C.pause then
      m.hitAt = now
      reckoned(m, me)
      H.count("hits")
      H.reckoned = (H.reckoned or 0) + 1
      H.onHit(m)
    end
  end

  -- ---------------------------------------------------------------- the special ones
  function D.lie(m)                                 -- lies there like dead and waits
    D.up(m)
    m.wait, m.downAt = true, nil
  end
  -- Does one that lies there get up? near: metres; loud: a noise that reaches it; took: something was taken in its room. Pure.
  function D.wakes(near, loud, took) return near < 3.2 or took == true or loud == true and near < 25 end
  local function wake(m, d, p)                      -- true: it is awake
    local r = H.run
    if D.wakes(H.hidden(m) and 99 or d, H.senses.heard(p) ~= nil, m.inside and r.inside ~= nil and r.inside.took == true) or m.woke then
      m.wait = nil
      n("TASK::CLEAR_PED_TASKS", m.ped, true, false)
      return true
    end
    if (not m.downAt or H.now() - m.downAt > 50000) and n("PED::IS_PED_RAGDOLL", m.ped) ~= true and n("PED::IS_PED_ON_FOOT", m.ped) == true then
      m.downAt = H.now()
      n("TASK::TASK_KNOCKED_OUT", m.ped, 60000, false)
    end
  end
  -- A caller keeps away and calls: everybody in 90 metres comes to where it stands. True: that is all it does now.
  local function call(m, me, d, now)
    if not m.sees or d > 45 then return false end
    if not m.calledAt then vh.note{kind = "alarm", title = "Outbreak", seconds = 7, text = "A caller has seen you and brings the others. Stop it, or go"} end
    if not m.calledAt or now - m.calledAt > 12000 then
      m.calledAt = now
      H.sound("caller", m.at)
      H.senses.make(m.at, 90, 8, "caller")
      n("TASK::CLEAR_PED_TASKS", m.ped, true, false)
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", m.ped, me, 4000, 0, 0, 0)
    end
    return d > 3
  end

  -- ---------------------------------------------------------------- one look at one of them
  local function go(m, to, speed) m.goal = to n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", m.ped, {x = to.x, y = to.y, z = to.z}, speed, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
  local function some(p, d) local a = math.random() * 2 * math.pi return {x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = p.z} end
  -- Where to next? Pure but for the dice: "attack", "hunt", "victim", "noise" or "wander".
  function D.choose(o)
    if o.sees and o.d < 4 then return "attack" end
    if o.sees or o.remembers then return "hunt" end
    if o.victim then return "victim" end
    if o.noise then return "noise" end
    return "wander"
  end
  function D.step(m, me, here, people)
    local now, ped = H.now(), m.ped
    if m.gone then return end
    if m.state == "down" then
      if not S.alive(ped) then return D.fell(m) end
      if now >= m.due then D.up(m) end
      return
    end
    if m.state ~= "up" then return D.up(m) end
    if wounds(m) then return D.fell(m) end
    local p = S.pos(ped)
    m.at = p
    if m.style == "asked" and n("PED::HAS_MOTION_TYPE_ASSET_LOADED", C.style, ped) == true then m.style = "on" n("PED::_SET_PED_DESIRED_LOCO_MOTION_TYPE", ped, C.style) end
    local d = S.far(p, here)
    if now < m.next then
      if d < 4 and m.sees and math.abs(p.z - here.z) < 2.5 then attack(m, me, d, now) end
      return
    end
    m.next = now + 1000 + math.random(200)
    if m.wait and not wake(m, d, p) then return end
    m.sees = math.abs(p.z - here.z) < 6 and not H.hidden(m) and H.senses.sees(m, p, me, here) or m.woke ~= nil and now - m.woke < 3000 or false
    if H.cfg.tame then m.sees = false end
    if m.sees then m.seenAt, m.last = now, {x = here.x, y = here.y, z = here.z} end
    local remembers = m.horde and now < m.horde or m.seenAt and now - m.seenAt < (MEMORY[m.kind] or MEMORY.shambler)
    local victim
    if H.cfg.spread and not (m.sees and d < 12) then
      local best = 13
      for _, x in ipairs(people) do
        local v = S.far(p, x.at)
        if v < best and math.abs(x.at.z - p.z) < 3 then best, victim = v, x end
      end
      if victim and best < TOUCH then D.bite(victim.ped, m) return end
    end
    local noise = H.senses.heard(p)
    local what = D.choose{sees = m.sees, d = d, remembers = remembers, victim = victim, noise = noise}
    if m.kind == "caller" and call(m, me, d, now) then return end
    if not (m.sees and d < 5) and not m.inside then -- somebody of yours, or of another group, is nearer than you
      local best, far
      for _, a in ipairs(H.cast.list) do if not a.gone and not a.inside then local v = S.far(p, a.at) if v < 14 and (not far or v < far) then best, far = a, v end end end
      if best and (not m.sees or far < d) then
        m.fight, m.beside, m.does = nil, nil, "victim"
        if far < TOUCH then H.cast.bitten(best, m) m.next = now + C.pause return end
        return go(m, best.at, C.speeds[m.kind] or 1.0)
      end
    end
    m.does = what
    if what == "attack" then return attack(m, me, d, now) end
    m.fight, m.beside = nil, nil
    if what == "hunt" then
      local fast = m.sees or m.horde == nil
      return go(m, m.horde and here or m.last or here, m.kind == "runner" and not fast and 1.0 or C.speeds[m.kind] or 1.0)
    end
    if what == "victim" then return go(m, victim.at, C.speeds[m.kind] or 1.0) end
    if what == "noise" then
      if S.far(p, noise) < 4 then m.next = now + 3000 return end      -- nothing here
      return go(m, some(noise, 2), 1.0)
    end
    -- nothing to do: a short way, then they stand for a while
    if m.rests then m.rests = false m.next = now + 2000 + math.random(4000) return n("TASK::CLEAR_PED_TASKS", ped, true, false) end
    m.rests, m.next = true, now + 5000 + math.random(4000)
    go(m, some(p, 9), 1.0)
  end
  return D
end
