-- indoors.lua: somebody of ours in a house whose doors are open, for places of the map where only the door is known. The same file lies in every mod
-- that uses it (tests/stage_copies_test.py), beside stage.lua and inside.lua.
--   local D = load(vh.read_file("indoors.lua"), "=indoors")()(vh, {S = S, I = I, log = log})      I: inside.lua, log(text)
--   D.add(id, {name, x, y, z})      a place, with the entrance the map gives
--   D.look(id, person)              asked again and again while somebody should be there: the person who stands inside, or nil. person: for S.person,
--                                   with text and on_use; the key comes when it is sure that they stand well
--   D.host(id, person, o)           the whole of it, asked again and again while you are near: o.inside: may they stand in the house; o.outside: may
--                                   somebody stand in front of it; and at the entrance always the key, o.radius metres. Answers the person, if any
--   D.outside(p)                    where somebody stands who waits in front: between the road and the place -> place, heading
--   D.drop(id, how), D.stop()       they go again; stop: all of them, and the rooms are given back
-- The player is never moved. A spot is looked for only while they stand in the house themselves: a few metres further in, away from the door, first where
-- they do not look. Somebody is put there unseen, and shown when they hold on the floor, in the same house and with nothing between them and the player.
-- The spot is kept until the menu ends: the next time somebody stands there already when you come. It is not written down anywhere.
return function(vh, H)
  local S, I = H.S, H.I
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) H.log("indoors: " .. string.format(...)) end
  local NEAR, REACH, UNSURE = 45, 35, 20         -- metres to the entrance: somebody is put at a known spot; the house may be so large; and when the game
  local TRIES, PAUSE, AGAIN = 4, 6000, 60        --   does not say which house that is. Spots tried in one visit; ms between two looks; m away: a new visit
  local M, places = {}, {}                       -- id -> {name, x, y, z, spot, q, busy, tries, next}

  function M.add(id, p)
    places[id] = {name = p.name, x = p.x, y = p.y, z = p.z or 0, tries = 0, next = 0}
    I.add(id, {name = p.name, door = {x = p.x, y = p.y, z = p.z or 0}, reach = REACH})
  end
  -- Does the player stand in that very house? A neighbour's room is another one, when the game says which one the place belongs to.
  function M.inside(id)
    local h, p = places[id], S.me()
    local room = h and p and I.room(p) or 0
    if room == 0 then return false end
    local far = S.far(S.pos(p), h)
    if far > REACH then return false end
    local there = vh.native("INTERIOR::GET_INTERIOR_AT_COORDS", {x = h.x, y = h.y, z = h.z + 1.0}) or 0
    if there ~= 0 then return there == room end
    return far < UNSURE
  end
  function M.outside(p)
    local r = vh.has("road_near") and vh.road_near({x = p.x, y = p.y, z = p.z}, 80)
    local d = r and S.far(r, p)
    if not d or d > 80 or d < 7 then return {x = p.x, y = p.y, z = p.z}, 0 end
    local k = math.min(7, d * 0.6) / d           -- 7 m off the middle of the lane at most, on the side of the house
    return {x = r.x + (p.x - r.x) * k, y = r.y + (p.y - r.y) * k, z = r.z}, math.atan(p.x - r.x, r.y - p.y)      -- looking at the road
  end

  local function candidates()                    -- places on the player's floor, further in than they are
    local me = S.me()
    local p, turn = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me) or 0
    local wx, wy, far = -math.sin(turn), math.cos(turn), nil
    local doors = vh.has("doors_near") and vh.doors_near(p.x, p.y, p.z, 20) or {}
    for _, o in ipairs(doors) do
      local d = S.far(o, p)
      if d > 0.3 and math.abs(o.z - p.z) < 2.5 and (not far or d < far) then far = d wx, wy = (p.x - o.x) / d, (p.y - o.y) / d end
    end
    local list, people = {}, vh.nearby_people(12, 24)
    for i, c in ipairs({{3.5, 0}, {3.5, 40}, {3.5, -40}, {5, 0}, {2.5, 70}, {2.5, -70}, {5, 30}, {5, -30}, {2.2, 0}}) do
      local a = math.rad(c[2])
      local x, y = wx * math.cos(a) - wy * math.sin(a), wx * math.sin(a) + wy * math.cos(a)
      local q = {x = p.x + x * c[1], y = p.y + y * c[1], z = p.z - 1.0, h = math.atan(x, -y), no = i}      -- they look at you; p is a metre above the floor
      local free = true
      for _, o in ipairs(doors) do if S.far(o, q) < 1.2 then free = false end end
      for _, e in ipairs(people) do if S.there(e) and math.abs(S.pos(e).z - p.z) < 2 and S.far(S.pos(e), q) < 1.0 then free = false end end
      if free then q.seen = S.seen(q) list[#list + 1] = q end
    end
    table.sort(list, function(a, b) if a.seen ~= b.seen then return b.seen end return a.no < b.no end)
    return list
  end
  local function look(q, on) if S.there(q.ped) then n("ENTITY::SET_ENTITY_VISIBLE", q.ped, on) q.hidden = not on end end
  -- One spot. Answers the person, or nil and why. sight: the player is in the house and has to see them.
  local function try(h, at, person, on, sight)
    local o = {}
    for k, v in pairs(person) do o[k] = v end
    o.at, o.heading, o.on_use, o.text = at, at.h, nil, nil
    local gone
    o.gone = function(why, q) if h.q == q then h.q = nil end if gone then gone(why, q) end end
    local q, why = S.person(o)
    if not q then return nil, why end
    if sight then look(q, false) end
    local fine = on(1300) and not q.over
    local me = S.me()
    if fine and not (I.holds(q.ped, at) and math.abs(S.pos(q.ped).z - at.z - 1.0) < 0.5) then fine, why = false, "no floor" end
    if fine and sight and (not me or I.room(q.ped) ~= I.room(me)) then fine, why = false, "another house" end
    if fine and sight and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", me, q.ped, true, false) ~= true then fine, why = false, "behind a wall" end
    if not fine then S.leave(q, "no place", "now") return nil, why or "stopped" end
    for _ = 1, 10 do if not sight or not S.seen(at) or not on(200) then break end end      -- better when you look elsewhere; two seconds at most
    if q.over then return nil, "stopped" end
    look(q, true)
    gone = person.gone
    if person.on_use then S.offer(q, person.text or person.name or "Talk", person.on_use, person.price, person.radius) end
    return q
  end
  local function work(h, id, person, mine)
    local function on(ms) vh.wait(ms) return h.busy == mine and S.free() end
    local q, why
    if h.spot then
      local here = M.inside(id)
      if not here and not I.load(h.spot, on, 4000) then why = "not loaded" else q, why = try(h, h.spot, person, on, here) end
      if not q and why ~= "stopped" and why ~= "full" then log("%s: the spot of before does not hold now: %s", h.name, tostring(why)) h.spot = nil end
    else
      for _, at in ipairs(candidates()) do
        if h.tries >= TRIES or h.busy ~= mine or not M.inside(id) then break end
        h.tries = h.tries + 1
        q, why = try(h, at, person, on, true)
        log("%s, spot %d at %.1f %.1f %.1f: %s", h.name, h.tries, at.x, at.y, at.z, q and "somebody stands there" or tostring(why))
        if q then h.spot = {x = at.x, y = at.y, z = at.z, h = at.h} break end
        if why == "full" or why == "model" or why == "spawn" or why == "stopped" then break end
      end
    end
    if h.busy ~= mine then if q then S.leave(q, "stopped", "now") end return end
    h.q, h.busy, h.next = q, nil, vh.ticks() + PAUSE
    if not q then M.rest() end
  end
  function M.rest()                              -- nobody stands in any house: the rooms are the game's again
    for _, h in pairs(places) do if h.q or h.busy then return end end
    I.unload()
  end
  function M.look(id, person)
    local h, p = places[id], S.me()
    if not h or not p then return nil end
    if h.q then if not h.q.over and S.alive(h.q.ped) then return h.q end h.q = nil M.rest() end
    local far, now = S.far(S.pos(p), h), vh.ticks()
    if far > AGAIN then h.tries, h.next = 0, 0 end
    if h.busy or now < h.next or far > NEAR or not S.free() or S.room() == 0 then return nil end
    if not h.spot and (h.tries >= TRIES or not M.inside(id)) then return nil end
    local mine = {}
    h.busy, h.next = mine, now + PAUSE
    vh.after(0, function() if h.busy == mine then work(h, id, person, mine) end end)
  end
  function M.busy(id) return places[id] ~= nil and places[id].busy ~= nil end
  function M.knows(id) return places[id] ~= nil and places[id].spot ~= nil end
  local function key(h, person, radius)          -- at the entrance, as long as nobody of ours is in the same room with you
    if radius and not h.key then
      h.key = vh.prompt{text = person.text, price = person.price, at = {x = h.x, y = h.y, z = h.z}, radius = radius, on_use = function() person.on_use(h.out or h.q) end}
    elseif not radius and h.key then vh.note_close(h.key) h.key = nil end
  end
  local function before(h, person, radius)       -- somebody in front of the house
    local at, way = M.outside(h)
    if S.far(S.pos(S.me()), at) < 12 and S.seen(at) then return end      -- not out of thin air
    h.tried = true
    vh.after(0, function()
      if h.out or h.q or not h.tried then return end
      local o = {}
      for k, v in pairs(person) do o[k] = v end
      o.at, o.heading, o.gone = at, way, function(why, q) if h.out == q then h.out = nil end if person.gone then person.gone(why, q) end end
      if S.far(at, h) < radius then o.on_use = nil end      -- the key at the entrance reaches as far
      local q, why = S.person(o)
      h.out = q
      log("%s: %s", h.name, q and "somebody stands in front" or "nobody in front: " .. tostring(why))
    end)
  end
  function M.host(id, person, o)
    local h = places[id]
    if not h or not S.me() then return nil end
    local q, radius = o.inside and M.look(id, person) or nil, o.radius or 14
    if q and h.out then local out = h.out h.out = nil S.leave(out, "inside now") end
    if not q and not h.out and not h.tried and not h.busy and o.outside and S.room() > 0 then before(h, person, radius) end
    key(h, person, not (q and M.inside(id)) and radius or nil)
    return q or h.out
  end
  local function clear(h, why, how)
    local q, out = h.q, h.out
    h.q, h.out, h.busy, h.tried, h.tries, h.next = nil, nil, nil, nil, 0, 0
    key(h)
    if q then S.leave(q, why, how) end
    if out then S.leave(out, why, how) end
  end
  function M.drop(id, how)
    local h = places[id]
    if not h then return end
    clear(h, "over", how or "stay")
    M.rest()
  end
  function M.stop()
    for _, h in pairs(places) do clear(h, "stopped", "stay") end
    I.unload()
  end
  return M
end
