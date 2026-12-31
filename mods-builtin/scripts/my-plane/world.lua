-- The planes in the world. One stands only while you are near, but always at the place where you left it: it is made while nobody looks and
-- given back while nobody looks. Nothing is made or moved in a mission. A new one gets a place on the grounds when you come near: a spot
-- is tried, looked at after a moment, and taken only when the plane stands level on it. The school plane is found a place the same way.
return function(vh, H)
  local S, n, log, say = H.S, H.n, H.log, H.say
  local W = {}
  local OUT, AWAY, SMALL, MANY = 350, 500, 180, 2      -- metres: made, given back, too far off to see it appear; planes at a time
  local ROOM = {heli = {9, 12, 15}, plane = {12, 17, 24}}
  local HALF_HOUR = 30 * 60000
  local out = {}                                 -- plane id -> {e, p, seat, savedAt}
  local school                                   -- {e, field, till, key}
  local busy, fresh, tryAt, sinks = false, vh.ticks() + 8000, {}, {}
  local marks = {}
  local making, round = nil, 0                   -- the one that is tried right now; grows with each load: who still waits then stops
  local left = {}                                -- plane id -> what stood in the world when you came back: gone after a load, still there after a death

  local function hidden(at, d) return d > SMALL or vh.ticks() < fresh or not S.seen(at) end
  local function drives(e) local p = S.me() return p ~= nil and S.there(e) and S.car(p) == e end
  function W.aboard(p) local w = out[p.id] return w ~= nil and drives(w.e) end
  function W.is(p) local w = out[p.id] return w ~= nil and S.there(w.e) end
  function W.entity(p) local w = out[p.id] return w and S.there(w.e) and w.e or nil end
  function W.owner(e)                            -- "mine", "school" or nil
    if school and school.e == e then return "school" end
    for _, w in pairs(out) do if w.e == e then return "mine" end end
  end
  function W.pilot()                             -- the plane of yours you are at the controls of, and the vehicle
    local me = S.me()
    local e = me and S.car(me)
    if not e or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", e, -1) ~= me then return nil end
    for _, w in pairs(out) do if w.e == e then return w.p, e end end
    if school and school.e == e then return "school", e end
  end

  -- ---------------------------------------------------------------- on the ground
  local function dry(e, k) return n("ENTITY::IS_ENTITY_IN_WATER", e) ~= true or k.floats == true end
  local function try(k, at, h, slack, mine)
    local key = S.model(k.model)
    if not key then return nil, "model" end
    local e = vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 1.0}, h or 0)
    if not S.there(e) then return nil, "spawn" end
    making = e
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
    for _ = 1, 16 do
      if n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", e) ~= false then break end
      vh.wait(250)
      if mine ~= round then return e, "over" end
      if not S.there(e) then return nil, "gone" end
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", e, false)
    if dry(e, k) and n("ENTITY::IS_ENTITY_IN_WATER", e) ~= true then n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", e, true, 0, false) end
    vh.wait(1500)
    if mine ~= round then return e, "over" end
    if not S.there(e) then return nil, "gone" end
    local p = S.pos(e)
    local why = math.abs(p.z - at.z) > slack and (p.z < at.z and "it fell" or "it stands too high") or S.far(p, at) > 8 and "it slid away" or (n("ENTITY::GET_ENTITY_UPRIGHT_VALUE", e) or 1) < 0.93 and "a slope" or not dry(e, k) and "water" or
      n("ENTITY::IS_ENTITY_DEAD", e) and "it broke"
    return e, why
  end
  local function put(k, at, h, slack)            -- waits; the plane standing there, or nil and why
    local mine = round
    local e, why = try(k, at, h, slack, mine)
    if mine == round then making = nil end
    if not why then return e end
    if S.there(e) then vh.delete(e) end
    return nil, why
  end
  local function clear(at, k) return H.free.wide(at, ROOM[k.heli and "heli" or "plane"][k.size]) end
  -- Places to try at F, the best first: the spots of a property, where one of yours stood before, before the hangars, round the middle, and
  -- the level ground that was measured.
  local function spots(f, k, no)
    local list = {}
    local function add(x, y, z, h, slack) list[#list + 1] = {x = x, y = y, z = z, h = h or 0, slack = slack} end
    for _, s in ipairs(f.spots or {}) do
      local fits = s.size == nil or s.size == "large" or s.size == "medium" and k.size <= 2 or k.size == 1
      if fits and tonumber(s.x) and tonumber(s.y) then add(s.x, s.y, tonumber(s.z) or f.z, tonumber(s.h), 6) end
    end
    if f.kind == "own" or f.kind == "pad" then add(f.x, f.y, f.z, f.h, 25) return list end
    local seen = H.get().spots[f.id]
    if seen and tonumber(seen.x) then add(seen.x, seen.y, seen.z, seen.h, 4) end
    local function ring(at, reaches)
      for _, d in ipairs(reaches) do
        for i = 0, 7 do
          local a = (i * 3 + no) % 8 * math.pi / 4 + d
          add(at.x + math.cos(a) * d, at.y + math.sin(a) * d, at.z, a, 12)
        end
      end
    end
    for _, a in ipairs(H.APRONS) do if a.name == f.id then ring(a, {35, 55}) end end
    ring(f, {60, 95, 140, 190, 240})
    if f.level and k.size <= f.level.size then add(f.level.x, f.level.y, f.level.z, 0, 4) list[#list].sure = true end      -- measured; on the runway, so it comes last
    return list
  end
  local function settle(f, k, no)                -- waits; a plane that stands somewhere at F, or nil and why
    local tries, last = 0, "no room"
    for _, at in ipairs(spots(f, k, no)) do
      local me = H.here()
      if not me then return nil, "gone" end
      local d = H.flat(at, me)
      local road = f.kind == "air" and vh.has("road_near") and vh.road_near(at)
      if (tries < 8 or at.sure) and d < OUT + 150 and d > 25 and hidden(at, d) and not (road and S.far(road, at) < 14) and clear(at, k) then
        tries = tries + 1
        local e, why = put(k, at, at.h, at.slack)
        if e then log("a place at %s for the %s: try %d, %.0f m from the middle", f.id, k.name, tries, H.flat(at, f)) return e end
        last = why
        log("%s, try %d at %.0f %.0f: %s", f.id, tries, at.x, at.y, why)
        if why == "spawn" or why == "model" or why == "over" then break end
      end
      vh.wait(20)
    end
    return nil, last, tries
  end

  -- ---------------------------------------------------------------- yours
  function W.lock(p)                             -- on the chain, or off it
    local w = out[p.id]
    if not w or not S.there(w.e) then return end
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", w.e, p.chained and 2 or 1)
    if p.chained or w.chained then n("ENTITY::FREEZE_ENTITY_POSITION", w.e, p.chained ~= nil) end
    w.chained = p.chained ~= nil
    if w.prompt then vh.note_close(w.prompt) w.prompt = nil end
    if p.chained and vh.has("prompt") then
      w.prompt = vh.prompt{text = "Chained: pay for the " .. H.kind(p).name, price = p.owed and H.money(p.owed) or nil, entity = w.e, radius = 8, on_use = function() if p.chained then H.settle(p) end end}
    end
  end
  local function hold(e)
    n("VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", e, true)
    n("VEHICLE::SET_VEHICLE_IS_STOLEN", e, false)
  end
  function W.note(p)                             -- where it stands and how it is
    local w = out[p.id]
    if not w or not S.there(w.e) then return end
    local at = S.pos(w.e)
    p.x, p.y, p.z, p.h = at.x, at.y, at.z, n("ENTITY::GET_ENTITY_HEADING", w.e) or p.h
    p.body, p.engine = H.share(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", w.e)), H.share(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", w.e))
    w.savedAt = vh.ticks()
    local at_, f = H.where(p)
    local was = p.own
    p.own = at_ == "own" and f.id or nil
    H.save()
    if p.own ~= was then H.guests() end
  end
  function W.fixed(p)
    local w = out[p.id]
    if not w or not S.there(w.e) then return end
    n("VEHICLE::SET_VEHICLE_FIXED", w.e)
    n("VEHICLE::SET_VEHICLE_BODY_HEALTH", w.e, 1.0)
    n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", w.e, 1.0)
  end
  local gone = {}                                -- "who/id" -> the entity as it was let go: see stands()
  local function letGo(w)
    if w.prompt then vh.note_close(w.prompt) w.prompt = nil end
    if w.chained and S.there(w.e) then n("ENTITY::FREEZE_ENTITY_POSITION", w.e, false) end
  end
  function W.drop(p, now, back)                  -- out of the world; now: at once; back: you only walked away, it is still yours
    local w = out[p.id]
    if not w then return end
    letGo(w)
    if S.there(w.e) then
      if back then gone[tostring(H.who()) .. "/" .. p.id] = w.e end      -- found again by stands(), should it not go
      if not (now and not drives(w.e) and vh.delete(w.e)) then vh.release(w.e) end      -- one the menu kept cannot be deleted
    end
    out[p.id] = nil
  end
  -- Let go is not gone: the menu takes a released plane away only when nobody looks (beyond 70 m and off the screen, or after four
  -- minutes off the screen). Comes the mod back to it before that (the other one was played for a moment, the mod was switched off and
  -- on), it is the same plane and no second one is put beside it, and the menu gives it back (vh.take_back). It does not when the mod ended
  -- in between, and an older menu never does: then vh.delete and vh.release answer false for it, the menu still takes it away as above, and
  -- it is made anew at its place like one the game took.
  local kept = vh.store.get("left", nil)         -- "who/id" -> tostring(entity): the ones that stood there when the mod ended last
  if type(kept) ~= "table" then kept = {} end
  if vh.store.get("left", nil) ~= nil then vh.store.set("left", nil) end      -- they count for this start only: after a load a number means nothing
  local function again(e)                        -- it is the mod's once more, for the menu too: it no longer waits to be taken away
    if not vh.has("take_back") then return e end
    local ok, why = vh.take_back(e)
    if not ok then log("the menu does not give it back: %s", tostring(why)) end
    return e
  end
  local function stands(p)                       -- -> the plane this mod let go of, when it still stands where it was
    local key, model = tostring(H.who()) .. "/" .. p.id, S.model(H.kind(p).model)
    local function it(e) return S.there(e) and vh.model_key(e) == model and not n("ENTITY::IS_ENTITY_DEAD", e) and H.flat(S.pos(e), p) < 30 end
    local e, id = gone[key], kept[key]
    gone[key], kept[key] = nil, nil
    if e and it(e) then return again(e) end
    if type(id) ~= "string" then return end
    for _, v in ipairs(vh.nearby_vehicles(120, 32) or {}) do if tostring(v) == id and it(v) then return again(v) end end
  end
  local function bring(p)                        -- waits; the plane where it stands, or where it is to stand
    local k, who = H.kind(p), H.who()
    local e, why, tries
    local mine = round
    local old = not p.waits and p.x and stands(p)
    if old then                                  -- it never went away: the same plane, as it stands
      busy = false
      out[p.id] = {e = old, p = p, savedAt = vh.ticks()}
      W.lock(p)
      return log("%s still stands there from before", p.id)
    end
    busy = true
    if p.waits then
      local f = H.field(p.waits)
      if f then e, why, tries = settle(f, k, tonumber(p.id:match("%d+")) or 1)
      elseif p.waits:find("^own:") and H.unheard() then tries = 0      -- the property has not been told yet: later
      else tries, p.waits, p.own = 0, H.nearest(p, k).id, nil p.field = p.waits log("%s: that ground is not yours any more, it waits at %s", p.id, p.waits) end
    else
      local at = {x = p.x, y = p.y, z = p.z or 0}
      e, why = nil, "taken"
      if clear(at, k) then e, why = put(k, at, p.h, 6) end
      if not e and why ~= "spawn" and why ~= "model" and why ~= "over" then      -- something stands there, or the ground is not what it was: as near as there is room
        sinks[p.id] = (sinks[p.id] or 0) + 1
        if sinks[p.id] >= 3 then
          for _, d in ipairs({20, 35, 50}) do
            for i = 0, 7 do
              local a = i * math.pi / 4
              local q = {x = at.x + math.cos(a) * d, y = at.y + math.sin(a) * d, z = at.z}
              local me = H.here()
              if not e and me and mine == round and hidden(q, H.flat(q, me)) and clear(q, k) and (i < 4 or d > 20) then e = put(k, q, p.h, 10) end
            end
            if e then break end
          end
        end
      end
    end
    if mine ~= round then return end             -- a save was loaded meanwhile
    busy = false
    if H.who() ~= who or H.plane(p.id) ~= p or vh.mission() ~= false then if e then vh.delete(e) end return end      -- the other one is played, it is sold, or a mission has begun
    if not e and tries == 0 then tryAt[p.id] = vh.ticks() + 5000 return end      -- no place in reach yet, or all in view: when you walk on
    if not e then
      tryAt[p.id] = vh.ticks() + (why == "taken" and (sinks[p.id] or 0) < 6 and 15000 or 60000)
      log("%s is not in the world: %s", p.id, tostring(why))
      if why == "spawn" and not W.saidSpawn then W.saidSpawn = true say("no plane could be made. Switch on experimental spawning in SETTINGS > Labs") end
      if why ~= "taken" then p.fails = (p.fails or 0) + 1 end      -- something stands on its spot just now: that is no reason to fetch it for a fee
      if (p.fails or 0) >= 6 and why ~= "taken" and why ~= "spawn" and why ~= "model" and not p.waits then      -- nobody gets to it there: there is a way back, for a fee
        local f = H.nearest(p, k)
        p.fails, p.waits, p.field, p.owed, p.own, p.open = 0, f.id, f.id, (p.owed or 0) + S.cost(math.max(500, k.price // 100)), nil, 0
        sinks[p.id] = nil
        H.chain(p, "recovered")
        H.told("Your plane was recovered", string.format("Nobody could get to the %s where it stood. It is at %s now, and the recovery is to be paid.", k.name, f.name))
      end
      H.save()
      return
    end
    local w = {e = e, p = p, savedAt = vh.ticks()}
    out[p.id] = w
    sinks[p.id], p.fails = nil, nil
    hold(e)
    S.body(e, H.share(p.body))
    S.engine(e, H.share(p.engine))
    local body, engine, was = p.body, p.engine, p.waits
    p.waits, p.new = nil, nil
    W.note(p)
    p.body, p.engine = body, engine              -- as it was, not as the game rounds it
    H.save()
    W.lock(p)
    log("%s stands at %.0f %.0f %.0f, body %.2f, engine %.2f%s", p.id, p.x, p.y, p.z, H.share(body), H.share(engine), was and ", for the first time at " .. was or "")
  end
  local function lost(p, w)
    letGo(w)
    if S.there(w.e) then vh.release(w.e) end
    out[p.id] = nil
    p.wreck = true
    H.save()
    log("%s is a wreck", p.id)
    local area = S.area(p)
    S.news("A small plane went down near " .. area, {kind = "traffic", big = true, area = area})
    say(string.format("the %s is a wreck. It can be rebuilt%s", H.kind(p).name, p.ins and ", the insurance pays most of it" or ""))
  end
  local function watch(p, w, me)
    if not S.there(w.e) then log("%s: the game took it away, it comes back at its place", p.id) letGo(w) out[p.id] = nil return end
    if n("ENTITY::IS_ENTITY_DEAD", w.e) then return lost(p, w) end
    if not H.kind(p).floats and n("ENTITY::IS_ENTITY_IN_WATER", w.e) == true and (n("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", w.e) or 0) > 0.95 then return lost(p, w) end
    local seat = drives(w.e)
    if w.seat and not seat then
      W.note(p)
      local still = (n("ENTITY::GET_ENTITY_SPEED", w.e) or 0) < 1
      local f = still and H.fieldAt(p)
      if f and f.kind == "air" and p.field == f.id then H.get().spots[f.id] = {x = p.x, y = p.y, z = p.z, h = p.h} H.save() end      -- a good place, seen with your own eyes
      if still and H.where(p) == "open" then log("%s left in the open at %.0f %.0f", p.id, p.x, p.y) say(string.format("the %s stays here. It has no stand, so look after it", H.kind(p).name))
      elseif still and H.where(p) == "field" then say(string.format("no stand is booked here for the %s. The app Hangar has one", H.kind(p).name)) end
    elseif vh.ticks() - w.savedAt > 10000 and (seat or H.flat(S.pos(w.e), p) > 1.5) then W.note(p) end
    w.seat = seat
    if H.flat(S.pos(w.e), me) > AWAY and not seat and vh.mission() == false then
      W.note(p)
      W.drop(p, not n("ENTITY::IS_ENTITY_ON_SCREEN", w.e), true)
    end
  end

  -- ---------------------------------------------------------------- the school plane
  function W.guest(f) return school ~= nil and S.there(school.e) and school.field == f.id end
  function W.back(why)
    if not school then return false end
    local s = school
    school = nil
    if s.mark then vh.marker_remove(s.mark) end
    if S.there(s.e) then if drives(s.e) or n("ENTITY::IS_ENTITY_ON_SCREEN", s.e) then vh.release(s.e) else vh.delete(s.e) end end
    log("the school plane is given back: %s", why or "by you")
    if why ~= "stop" then say("the school plane is given back") end
    H.gate.tell()
    return true
  end
  function W.whySchool()
    if not H.able() then return H.notNow() end
    if school then return "You have one already" end
    if H.storm() == "on" then return "No flying lessons in a storm" end
    if busy then return "One moment" end
    local me = H.here()
    local f = H.fieldAt(me, 250)
    if not f or f.kind ~= "air" then return "Go to an airfield first" end
  end
  function W.school(model)
    local why = W.whySchool()
    if why then say(why) return false end
    local f = H.fieldAt(H.here(), 250)
    vh.after(0, function()
      if busy then return end
      busy = true
      local k, mine = H.kind({model = model}), round
      local e, no = settle(f, k, 5)
      if mine ~= round then return end           -- a save was loaded meanwhile
      busy = false
      if not e then return say(no == "spawn" and "no plane could be made. Switch on experimental spawning in SETTINGS > Labs" or "there is no room for it here just now. Walk on a little and ask again") end
      if vh.mission() ~= false then vh.delete(e) return end
      hold(e)
      school = {e = e, field = f.id, till = vh.ticks() + HALF_HOUR}
      school.mark = vh.marker_add_for and vh.marker_add_for(e, "objective") or nil
      log("a school plane at %s: %s", f.id, model)
      say(string.format("the school %s stands %s from here. The pass for it lies at the gate", k.heli and "helicopter" or "plane", H.far(H.flat(S.pos(e), H.here()))))
      H.gate.tell()
    end)
    return true
  end
  local function lesson(me)
    local s = school
    if not s then return end
    if not S.there(s.e) or n("ENTITY::IS_ENTITY_DEAD", s.e) then W.back("it is gone")
    elseif not drives(s.e) and (vh.ticks() > s.till or H.flat(S.pos(s.e), me) > AWAY) then W.back("the time is up") end
  end

  -- ---------------------------------------------------------------- once a second
  local function onMap(list)
    local want = {}
    if H.cfg.mark then for _, p in ipairs(list) do if not p.wreck and not W.is(p) then local f = p.waits and H.field(p.waits) want[p.id] = {x = f and f.x or p.x, y = f and f.y or p.y, z = f and f.z or p.z or 0} end end end
    for id, m in pairs(marks) do if not want[id] or H.flat(m, want[id]) > 5 then vh.marker_remove(m.id) marks[id] = nil end end
    for id, at in pairs(want) do if not marks[id] then local m = vh.marker_add(at, "friendly") if m then marks[id] = {id = m, x = at.x, y = at.y} end end end
  end
  local function again()                         -- you died or were arrested: a plane that still stands there is still yours, and no second one beside it
    for id, w in pairs(left) do
      left[id] = nil
      local p = H.plane(id)
      if S.there(w.e) then
        if p and not p.wreck and not out[id] and vh.model_key(w.e) == S.model(H.kind(p).model) then
          out[id] = {e = w.e, p = p, savedAt = vh.ticks(), chained = w.chained}
          W.lock(p)
          log("%s still stands there", id)
        else letGo(w) vh.release(w.e) end          -- sold meanwhile, or the number belongs to something else now: then the menu leaves it alone
      end
    end
  end
  function W.tick()
    local me, d = H.here(), H.get()
    if not me then return end
    if next(left) then again() end
    onMap(d.list)
    lesson(me)
    local near, count = {}, 0
    for _, p in ipairs(d.list) do
      local w = out[p.id]
      if w then
        watch(p, w, me)
        if out[p.id] then count = count + 1 end
      elseif not p.wreck and vh.ticks() >= (tryAt[p.id] or 0) then
        local f = p.waits and H.field(p.waits)
        local at = f or p
        local away = at.x and H.flat(at, me) or 1e9
        if away < OUT + (f and f.r or 0) * 0.5 and (f or hidden({x = p.x, y = p.y, z = p.z or 0}, away)) then near[#near + 1] = {p = p, d = away} end
      end
    end
    if busy or count >= MANY or #near == 0 or not H.able() then return end
    table.sort(near, function(a, b) return a.d < b.d end)
    busy = true
    vh.after(0, function() bring(near[1].p) end)
  end
  local function stopMaking() round = round + 1 if S.there(making) then vh.delete(making) end making = nil end
  function W.forget()                            -- you are back: after a load nothing of it is there, after a death all of it
    stopMaking()
    if school then
      if school.mark then vh.marker_remove(school.mark) end
      if S.there(school.e) then vh.release(school.e) end      -- the lesson is over either way: nobody would give it back
    end
    for id, w in pairs(out) do
      if w.prompt then vh.note_close(w.prompt) w.prompt = nil end
      left[id] = w
    end
    out, school, busy, fresh, tryAt, sinks, marks = {}, nil, false, vh.ticks() + 8000, {}, {}, marks
  end
  function W.keep() for _, w in pairs(out) do W.note(w.p) end end      -- before another one is played, and at the end
  function W.clear(who)                          -- who: whose they are, when not the one who is played
    who = tostring(who or H.who())
    for id, w in pairs(out) do letGo(w) if S.there(w.e) then gone[who .. "/" .. id] = w.e vh.release(w.e) end out[id] = nil end      -- of the other one
    for id, w in pairs(left) do letGo(w) if S.there(w.e) then vh.release(w.e) end left[id] = nil end
    tryAt, sinks = {}, {}
    if school then W.back("stop") end
  end
  function W.stop()
    stopMaking()
    W.keep()
    local list, who = {}, tostring(H.who())
    for id, w in pairs(out) do if S.there(w.e) then list[who .. "/" .. id] = tostring(w.e) end end
    if next(list) then vh.store.set("left", list) end      -- for the next start: they stand there until nobody looks
    W.clear()
    for id, m in pairs(marks) do vh.marker_remove(m.id) marks[id] = nil end
  end
  return W
end
