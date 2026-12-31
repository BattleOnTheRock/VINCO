-- Who of them there is: lent from the street or made, how many at once, and how they go again. Nothing here decides what they do (dead.lua).
--   made       one after the other, never more than one on the way, out of your sight, beside a road and on the ground (no roofs, no bridges)
--   lent       passers-by the game made; they are given back alive, as they were
--   gone       two in one picture at most: many at once in one picture was followed by a crash (2026-12-25)
--   the picture is watched: with fewer frames than before the start, fewer of them come
return function(vh, H)
  local n, S, log, C = H.n, H.S, H.log, H.C
  local M = {list = {}}
  local BIN = {}                                    -- ours, waiting to be deleted
  local busy = false                                -- somebody is being made
  local cap, wanted = 0, 0                          -- how many the picture allows just now; how many the settings want
  local base, sum, frames, since = nil, 0, 0, 0
  local arcadeFails, madeFails = 0, 0
  local FULL = 1000                                 -- health of an undead for the game; what they really have left is m.life

  function M.count(kind)
    local c = 0
    for _, m in ipairs(M.list) do if m.up and (not kind or m.kind == kind) then c = c + 1 end end
    return c
  end
  function M.of(ped) for _, m in ipairs(M.list) do if m.ped == ped then return m end end end
  function M.cap() return cap end
  function M.want(k) wanted = math.min(k, C.most) cap = math.min(cap == 0 and wanted or cap, wanted) end

  -- ---------------------------------------------------------------- the picture
  function M.measure(ms)                            -- from a timer: frames a second before anything changes
    local t0, f0 = vh.ticks(), n("MISC::GET_FRAME_COUNT") or 0
    vh.wait(ms)
    local dt = (vh.ticks() - t0) / 1000
    base = dt > 0 and ((n("MISC::GET_FRAME_COUNT") or 0) - f0) / dt or 0
    if base < 1 then base = nil end
    log("before the start: %.0f frames a second", base or 0)
  end
  -- What the picture says about the number. Pure: frames a second now and before, how many are allowed, how many are wanted.
  function M.fewer(now, before, allowed, most)
    if not before or now <= 0 then return allowed end
    if now < before * C.keep_frames then return math.max(6, allowed - 2) end
    if now > before * (C.keep_frames + 0.08) then return math.min(most, allowed + 1) end
    return allowed
  end
  local lastCount, lastAt
  function M.watch()                                -- every five seconds of the mode
    local f, now = n("MISC::GET_FRAME_COUNT") or 0, vh.ticks()
    if lastCount and now - lastAt < 15000 and now > lastAt then
      local fps = (f - lastCount) / ((now - lastAt) / 1000)
      local new = M.fewer(fps, base, cap, wanted)
      if new ~= cap then log("%.0f frames a second instead of %.0f: %d at once instead of %d", fps, base or 0, new, cap) cap = new end
      M.fps = fps
    end
    lastCount, lastAt = f, now
  end
  function M.base() return base end

  -- ---------------------------------------------------------------- where
  -- A place beside a road, `turn` radians from north (or anywhere), between near and far metres from you, not in your picture.
  function M.place(near, far, turn)
    local ped = S.me()
    if not ped then return nil end
    local here = S.pos(ped)
    for _ = 1, 6 do
      local a = (turn or math.random() * 2 * math.pi) + (math.random() - 0.5) * (turn and 0.9 or 0)
      local d = near + math.random() * (far - near)
      local road, deg = vh.road_near({x = here.x - math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z})
      if road then
        local side = math.rad(deg or 0) + (math.random(2) == 1 and 0 or math.pi)
        local p = {x = road.x + math.cos(side) * 4.5, y = road.y + math.sin(side) * 4.5, z = road.z}
        local away = S.far(p, here)
        if away >= near * 0.8 and away <= far * 1.4 and math.abs(p.z - here.z) < 14 and (away > 80 or not S.seen(p)) then return p end
      end
    end
  end

  -- ---------------------------------------------------------------- made
  function M.look(kind)                             -- a model for this kind -> its key, true when it is one of the arcade figures
    local list, arcade = C.people, false
    if kind == "beast" then
      local key
      for _ = 1, 4 do key = key or vh.find_model(C.beasts[math.random(#C.beasts)]) end
      return key, false
    end
    if kind == "tank" then list = C.heavy
    elseif kind == "caller" or C.figures == "arcade" or C.figures == "mixed" and math.random(3) == 1 then
      if arcadeFails < 3 then list, arcade = C.arcade, true end
    elseif kind == "runner" then list = C.sporty end
    for _ = 1, 3 do
      local key = vh.find_model(list[math.random(#list)])
      if key then return key, arcade end
    end
    if arcade then arcadeFails = arcadeFails + 1 end
    return vh.find_model(C.people[1]), false
  end
  -- Call it from a timer: the game stands still for a moment. Answers the member, or nil and why.
  function M.make(kind, at, o)
    if busy then return nil, "busy" end
    if #M.list + #BIN >= C.most + 6 then return nil, "full" end
    local key, arcade = M.look(kind)
    if not key then return nil, "model" end
    busy = true
    local run = H.run
    local ok, ped, why = pcall(vh.spawn_ped, key, {x = at.x, y = at.y, z = at.z + 0.3}, math.random() * 2 * math.pi)
    busy = false
    if not ok or not S.there(ped) then
      if arcade then arcadeFails = arcadeFails + 1 end
      madeFails = madeFails + 1
      if madeFails == 5 then log("nobody can be made just now: %s", tostring(ok and why or ped)) end
      return nil, "spawn"
    end
    madeFails = 0
    if not H.run or H.run ~= run then BIN[#BIN + 1] = ped return nil, "over" end      -- it ended while the game made them
    if o and o.inside then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = at.x, y = at.y, z = at.z + 1.02}, false, false, false, 0.0)      -- the floor of a room is a block of ours
    else n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", ped, true) end
    local p = S.pos(ped)
    if not (o and o.inside) and math.abs(p.z - at.z) > 3.5 then BIN[#BIN + 1] = ped return nil, "height" end      -- a roof, or the ground was not there yet
    local m = {ped = ped, own = true, kind = kind, arcade = arcade}
    M.list[#M.list + 1] = m
    return m
  end
  function M.busy() return busy end

  -- ---------------------------------------------------------------- lent
  function M.may(ped)                               -- may this one be turned?
    return S.alive(ped) and n("PED::IS_PED_HUMAN", ped) == true and not M.of(ped) and not S.taken(ped) and not vh.story_person(ped) and not (H.friend and H.friend(ped))
      and n("PED::IS_PED_IN_ANY_VEHICLE", ped, false, false, false) ~= true
  end
  function M.lend(ped, kind)
    if not C.turn_strangers or not M.may(ped) then return nil, "not this one" end
    local ok, why = vh.adopt(ped)
    if ok ~= true then return nil, why end
    local m = {ped = ped, own = false, kind = kind, was = {most = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false), health = n("ENTITY::GET_ENTITY_HEALTH", ped)}}
    M.list[#M.list + 1] = m
    return m
  end
  M.FULL = FULL

  -- ---------------------------------------------------------------- away again
  local function drop(m) for i, x in ipairs(M.list) do if x == m then table.remove(M.list, i) return end end end
  function M.restore(m)                             -- somebody of the street, as they were
    local ped = m.ped
    if not S.there(ped) then return end
    if S.alive(ped) then
      H.dead.plain(m)
      if m.was and m.was.most then
        n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, m.was.most)
        n("ENTITY::SET_ENTITY_HEALTH", ped, m.was.health or m.was.most, nil, false, false)
      end
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, false)
      n("PED::SET_PED_KEEP_TASK", ped, false)
      n("TASK::CLEAR_PED_TASKS", ped, true, false)
      n("TASK::TASK_WANDER_STANDARD", ped, 10.0, 0)
    end
    vh.release(ped)
  end
  function M.leave(m)                               -- one of them is no longer needed
    drop(m)
    if m.prompt then vh.note_close(m.prompt) m.prompt = nil end
    if not S.there(m.ped) then return end
    if m.own then BIN[#BIN + 1] = m.ped else M.restore(m) end
  end
  function M.sweep()                                -- each picture: two of ours at most
    for _ = 1, 2 do
      local ped = table.remove(BIN)
      if not ped then return end
      if S.there(ped) then vh.delete(ped) end
    end
  end
  function M.left() return #BIN + #M.list end
  function M.tidy(here)                             -- who is far away or has lain dead for a while; twice a second
    for i = #M.list, 1, -1 do
      local m = M.list[i]
      if not S.there(m.ped) then drop(m)
      else
        local d = S.far(S.pos(m.ped), here)
        if m.gone and (H.now() - m.gone > 20000 and not S.seen(S.pos(m.ped)) or H.now() - m.gone > 60000) then drop(m) vh.release(m.ped)      -- the menu takes a body away once nobody looks
        elseif d > 130 and not m.keep or m.inside and S.pos(m.ped).z < here.z - 4 then M.leave(m) end      -- the second: it fell through the floor of a room
      end
    end
  end
  -- The mode ends in the middle of something and nobody can wait: lent people go back, ours are let go. The menu deletes them out of sight,
  -- so that not all of them vanish in one picture.
  function M.scatter()
    for i = #M.list, 1, -1 do
      local m = M.list[i]
      M.list[i] = nil
      if m.prompt then vh.note_close(m.prompt) end
      if m.own then
        if S.alive(m.ped) then n("ENTITY::SET_ENTITY_HEALTH", m.ped, 0, nil, false, false) end
        vh.release(m.ped)
      else pcall(M.restore, m) end
    end
    for i = #BIN, 1, -1 do vh.release(BIN[i]) BIN[i] = nil end
  end
  function M.reset() cap, wanted, base, lastCount, arcadeFails, madeFails = 0, 0, nil, nil, 0, 0 end
  return M
end
