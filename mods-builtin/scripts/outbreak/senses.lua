-- What the undead hear and see. The game cannot be told how far somebody hears, so every noise is kept here: a place, a reach and a time.
return function(vh, H)
  local n, S = H.n, H.S
  local N = {}
  local noises = {}                                 -- {x, y, z, reach, till, what, mine}
  local MOST = 12
  local you = {}                                    -- how loud you are just now: {reach, what}

  function N.clear() noises, you = {}, {} end
  function N.make(at, reach, seconds, what, mine)
    local now = H.now()
    for _, s in ipairs(noises) do                   -- the same noise again at the same place: it only lasts longer
      if s.what == what and S.far(s, at) < 12 then s.x, s.y, s.z, s.reach, s.till = at.x, at.y, at.z, math.max(reach, s.till > now and s.reach or 0), now + seconds * 1000 return s end
    end
    if #noises >= MOST then table.remove(noises, 1) end
    noises[#noises + 1] = {x = at.x, y = at.y, z = at.z, reach = reach, till = now + seconds * 1000, what = what, mine = mine}
    return noises[#noises]
  end

  -- What you do, as metres it is heard. Pure, so that the test can go through it.
  function N.loud(o)
    if o.shooting then return 120, "shot" end
    if o.car then
      if o.speed > 15 then return 80, "engine" elseif o.speed > 1 then return 45, "engine" end
      return 12, "engine"
    end
    if o.speed > 4.5 then return 28, "running" end
    if o.speed > 1.9 then return 14, "steps" end
    if o.speed > 0.4 then return 5, "steps" end
    return 0
  end
  function N.listen()
    local ped = S.me()
    if not ped then return end
    local now = H.now()
    for i = #noises, 1, -1 do if noises[i].till <= now then table.remove(noises, i) end end
    local car = S.car(ped)
    local reach, what = N.loud{shooting = n("PED::IS_PED_SHOOTING", ped) == true, car = car ~= nil and not H.pedals(car), speed = n("ENTITY::GET_ENTITY_SPEED", car or ped) or 0}
    reach = reach * (H.quiet or 1) * (H.storm or 1) * (H.tired or 1)      -- a storm swallows most of it, whoever is dead tired stumbles
    you.reach, you.what = reach, what
    if reach >= 5 then N.make(S.pos(ped), reach, what == "shot" and 12 or 3, what, true) end
  end
  function N.you() return you.reach or 0, you.what end
  function N.word() local v = you.reach or 0 return v <= 0 and "silent" or v < 12 and "quiet" or v < 40 and "you can be heard" or "loud" end

  function N.heard(p)                               -- the noise that counts most for somebody at p, or nil: near and loud before far and faint
    local now, best, most = H.now(), nil, 0
    for _, s in ipairs(noises) do
      local d = S.far(s, p)
      if s.till > now and d <= s.reach then
        local w = math.sqrt(s.reach) / (d + 4)
        if w > most then best, most = s, w end
      end
    end
    return best
  end

  -- Does somebody at p, looking along heading (radians), have `at` before them? The game is asked for walls only when the rest holds.
  function N.before(p, heading, at, reach)
    local d = S.far(p, at)
    if d > reach then return false end
    if d < 3 then return true end
    local ahead = (-math.sin(heading) * (at.x - p.x) + math.cos(heading) * (at.y - p.y)) / d
    return ahead > 0.35                             -- about 70 degrees to each side
  end
  function N.sees(m, p, ped, at)
    local reach = (H.dim or 1) * (m.kind == "runner" and 40 or 26)
    if not N.before(p, n("ENTITY::GET_ENTITY_HEADING", m.ped) or 0, at, reach) then return false end
    return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", m.ped, ped, true, false) == true
  end
  return N
end
