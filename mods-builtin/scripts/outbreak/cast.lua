-- People of ours who are no undead: survivors, the last patrol, a gang. One maker for all of them, a life of their own that is counted here,
-- and one way out. At most eight at a time, made one after the other.
return function(vh, H)
  local n, S, C = H.n, H.S, H.C
  local K = {list = {}}
  local MOST, FULL = 8, 1000
  local busy = false
  function K.of(ped) for _, a in ipairs(K.list) do if a.ped == ped then return a end end end
  function K.count(kind) local c = 0 for _, a in ipairs(K.list) do if a.kind == kind and not a.gone then c = c + 1 end end return c end
  function H.friend(ped) return K.of(ped) ~= nil end      -- nobody of them is ever turned

  -- o: models (names), at, kind, life, gun, inside. Call it from a timer. Answers the member, or nil.
  function K.make(o)
    local r = H.run
    if busy or not r or #K.list >= MOST then return nil end
    local key
    for _, name in ipairs(o.models) do key = vh.find_model(name) if key then break end end
    if not key then return nil end
    busy = true
    local ok, ped = pcall(vh.spawn_ped, key, {x = o.at.x, y = o.at.y, z = o.at.z + 0.3}, o.way or math.random() * 2 * math.pi)
    busy = false
    if not ok or not S.there(ped) then return nil end
    if H.run ~= r then vh.release(ped) return nil end
    if o.inside then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = o.at.x, y = o.at.y, z = o.at.z + 1.02}, false, false, false, 0.0)
    else
      n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", ped, true)
      if math.abs(S.pos(ped).z - o.at.z) > 3.5 then vh.release(ped) return nil end
    end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    n("PED::SET_PED_KEEP_TASK", ped, true)
    n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, FULL)
    n("ENTITY::SET_ENTITY_HEALTH", ped, FULL, nil, false, false)
    if o.gun then vh.give_weapon(ped, o.gun) end
    local a = {ped = ped, kind = o.kind, life = o.life or 100, health = FULL, at = S.pos(ped), gun = o.gun, inside = o.inside, person = o.person}
    K.list[#K.list + 1] = a
    return a
  end
  function K.leave(a)
    for i, x in ipairs(K.list) do if x == a then table.remove(K.list, i) break end end
    if a.prompt then vh.note_close(a.prompt) a.prompt = nil end
    if not S.there(a.ped) then return end
    if S.alive(a.ped) then                          -- nobody goes on fighting after the mode, least of all you
      n("PED::SET_PED_KEEP_TASK", a.ped, false)
      n("TASK::CLEAR_PED_TASKS", a.ped, true, false)
      if not a.inside then n("TASK::TASK_WANDER_STANDARD", a.ped, 10.0, 0) end
    end
    vh.release(a.ped)                               -- the menu takes them away when nobody looks
  end
  function K.clear(kind) for i = #K.list, 1, -1 do local a = K.list[i] if a and (not kind or a.kind == kind) then K.leave(a) end end end
  function K.fell(a)
    if a.gone then return end
    a.gone = H.now()
    if S.alive(a.ped) then n("ENTITY::SET_ENTITY_HEALTH", a.ped, 0, nil, false, false) end
    if a.onFell then a.onFell(a) end
  end
  function K.bitten(a, by)                          -- one of the undead has caught them: reckoned, like with you
    if a.gone or a.bittenAt and H.now() - a.bittenAt < H.C.pause then return end
    a.bittenAt = H.now()
    a.life = a.life - (by.kind == "tank" and 24 or 12) * ({0.6, 1, 1.4})[H.hard()]
    if a.life <= 0 then K.fell(a) end
  end
  function K.fight(a, reach)                        -- the nearest undead within reach; true: they are at it
    local best, far
    for _, m in ipairs(H.herd.list) do
      if m.up and m.at and not m.wait then local d = S.far(m.at, a.at) if d < reach and (not far or d < far) then best, far = m, d end end
    end
    if not best then a.foe = nil return false end
    if a.foe ~= best or H.now() - (a.foeAt or -1e9) > 6000 then a.foe, a.foeAt, a.task = best, H.now(), "fight" n("TASK::TASK_COMBAT_PED", a.ped, best.ped, 0, 0, 0, 0) end
    return true
  end
  local k = 0
  H.ticking[#H.ticking + 1] = function(r, me, here)
    k = k + 1
    if k % 5 ~= 0 then return end
    for i = #K.list, 1, -1 do
      local a = K.list[i]
      if not S.there(a.ped) then if not a.gone and a.onFell then a.onFell(a) end K.leave(a)
      elseif a.gone then if H.now() - a.gone > 30000 then K.leave(a) end
      elseif not S.alive(a.ped) then K.fell(a)
      else
        a.at = S.pos(a.ped)
        local lost = (a.kind == "rival" or a.kind == "patrol") and S.far(a.at, here) > 180      -- left behind: their place is free for others
        local now = n("ENTITY::GET_ENTITY_HEALTH", a.ped) or FULL
        if now < a.health then a.life = a.life - (a.health - now) * 0.5 a.hurt = H.now() end
        if now < FULL * 0.7 then n("ENTITY::SET_ENTITY_HEALTH", a.ped, FULL, nil, false, false) now = FULL end
        a.health = now
        if a.gun and n("PED::IS_PED_SHOOTING", a.ped) == true then H.senses.make(a.at, 90, 8, "their shots") end
        if lost then K.leave(a) if a.onLeft and not a.gone then a.onLeft() end elseif a.life <= 0 then K.fell(a) elseif a.step then a.step(a, r, me, here) end
      end
    end
  end
  H.closing[#H.closing + 1] = function() K.clear() end
  return K
end
