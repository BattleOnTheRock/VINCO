-- Furnishings to choose from, for homes the game itself has several sets of furniture for. Part of parts/home (estate.lua loads it
-- and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   sets      such a house has things that always stand there and sets the game switches on and off by a number, without loading and
--             without a changed file. A furnishing is a list of them. Most lists are those the game uses in another house of the same
--             plan; "old" and "crystal" are ours, reckoned from where the things stand
--   loot      sets with cash and pills in them are never switched on: moving the furniture must not pay
--   kept      "look" and "looks" stand in the state of keep.lua, so a sale and the receipts know them. "house_was" is how the house was
--             before we first touched it. Whether the game saves its sets is not known: they are looked at whenever you come near
--   put back  sold, or the mod switched off: as it was before
--   gently    nobody shall stand in a sofa that appears: if you are inside, the screen goes dark and you stand at the door
--   which     GET_INTERIOR_AT_COORDS named another room than the one you stand in (2026-12-25: 514... instead of 521729): it took every order
--             and nothing was seen. So the right one is the one in which floors, walls or kitchen are on, and nothing is touched before
-- Seen in the game on 25 December 2026: fourteen sets of the house in Key Lento changed within 1.5 s and went back, the floor stayed.
return function(vh, A)
  local H, F = A.H, {}
  local n, money, short = vh.native, A.money, A.short
  local MOVERS = 250                              -- to change to something that is yours already
  local ALWAYS = {0x91CB497A, 0x8ABF9B13, 0xDFF8C222, 0x9C561616, 0x7AA45A39}      -- kitchen, floors, walls, lamps: every house of this plan has them
  local LOOT = {0x099C32FF, 0x9091EF7B, 0xB4878D8E, 0x52D7A86E, 0x6F28399C}
  local OTHERS = {0xC1EA589D, 0x2AF564E5, 0x70D41CE5, 0x96E6554E, 0xDFE14EC7}      -- plants, a hoard, a building site, moving boxes: only ever off, or as it was
  F.LOOKS = {                                     -- id, name, what stands there, price, its sets (nil: as it was)
    {"found", "As you found it", "Plants under lamps, crates and empty bottles", 0},
    {"empty", "Swept out", "Floors, lamps and kitchen cupboards, no fridge and no cooker", 400, {0x0AE34898}},
    {"old", "Old but good", "A flowered sofa, a drinks cabinet, a dining table and a china horse", 3900, {0x0AE34898, 0x35F3F391, 0xC197F1D9, 0x3B96C4C5, 0xA297DBA2}},
    {"plain", "Plain and tidy", "Two large beds without linen, a sofa, a TV and a washing machine", 4800, {0x0AE34898, 0x3B96C4C5, 0x485E5E50, 0x6954A040, 0xA297DBA2, 0xE44B6C15, 0xE652AA26}},
    {"artist", "Studio of an artist", "An easel, paintings on the walls and a green fridge", 8200, {0x2DF98810, 0x2FBE1B72, 0xA297DBA2, 0xC197F1D9, 0xE44B6C15}},
    {"family", "Family home", "Sofas, wicker chairs, a dining table and full shelves", 9800, {0x1CA9EC25, 0x6B90BCCA, 0x901F0EE8, 0x9DD5AA55, 0xA297DBA2, 0xC197F1D9, 0xD6D21C4D, 0xE44B6C15, 0xEC35C714}},
    {"crystal", "Crystals and candles", "The family home, with crystals, candles and dream catchers", 11500, {0xE8C7CD48, 0x1CA9EC25, 0x6B90BCCA, 0x901F0EE8, 0x9DD5AA55, 0xA297DBA2, 0xC197F1D9, 0xD6D21C4D, 0xE44B6C15, 0xEC35C714}},
  }
  local HOUSES = {                                -- home id -> a point in its rooms, a free one behind the door, and before the door: all stood on in the game
    sandbar = {mid = {x = -2682.8, y = -5942.66, z = 6.8}, deep = {x = -2690.14, y = -5941.34, z = 6.9}, inside = {x = -2682.33, y = -5941.82, z = 5.88}, out = {x = -2681.55, y = -5940.43, z = 5.9}},
  }
  F.HOUSES = HOUSES
  local LOOK, ALL, BAD = {}, {}, {}               -- by id; every set we look after; the loot
  do
    local seen = {}
    local function take(list) for _, s in ipairs(list or {}) do if not seen[s] then seen[s] = true; ALL[#ALL + 1] = s end end end
    take(ALWAYS) take(LOOT) take(OTHERS)
    for _, l in ipairs(F.LOOKS) do LOOK[l[1]] = l; take(l[5]) end
    for _, s in ipairs(LOOT) do BAD[s] = true end
  end
  -- home id -> {was = {the sets that were on}, i = the room of the game}. Under a key of its own: "rooms" belongs to people.lua since 1.0.0
  -- (furniture you can see), and for a while both kept their list there and each wrote over the other. What stood there of ours is
  -- taken over once.
  local rooms = vh.store.get("house_was")
  if type(rooms) ~= "table" then
    rooms = {}
    local old = vh.store.get("rooms", {})
    for id, r in pairs(type(old) == "table" and old or {}) do if type(r) == "table" and type(r.was) == "table" then rooms[id] = r end end
    if next(rooms) then vh.store.set("house_was", rooms) end
  end
  for id, r in pairs(rooms) do if type(r) ~= "table" or type(r.was) ~= "table" or #r.was == 0 then rooms[id] = nil end end      -- a house without a floor: the wrong room was read
  local seen = {}                                 -- home id -> {pins, i, next, tries, right}: this visit
  local due, working = nil, false                 -- chosen a moment ago, you are there: {k, till}; behind a dark screen
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function away(p, at) return math.max(flat(p, at), math.abs(p.z - at.z)) end

  function F.has(h) return h ~= nil and h.id ~= nil and HOUSES[h.id] ~= nil end
  local function state(h) return H.owned()[h.id] and A.keep.of(H.keyOf(h)) or nil end
  function F.at(h) local s = state(h); return s and LOOK[s.look] and s.look or "found" end
  function F.got(h, id) local s = state(h); return id == "found" or s ~= nil and type(s.looks) == "table" and s.looks[id] == true end
  function F.name(h) return LOOK[F.at(h)][2] end
  function F.worth(h)                             -- half of what was paid for them, as with all furniture
    local v = 0
    if F.has(h) then for _, l in ipairs(F.LOOKS) do if F.got(h, l[1]) then v = v + l[4] // 2 end end end
    return v
  end
  function F.cost(h, id) return F.got(h, id) and MOVERS or LOOK[id][4] end

  -- ---------------------------------------------------------------- choosing
  function F.why(h, id)
    local s = state(h)
    return not s and "This home is not yours any more" or F.at(h) == id and "It is like that already" or A.busy() or s.build and "The builders are at work" or A.have() < F.cost(h, id) and "Not enough money" or nil
  end
  function F.take(h, id)
    local why = F.why(h, id) or A.pay(F.cost(h, id), {kind = "furnish", k = H.keyOf(h), look = id, text = "Furnishing: " .. short(h)})
    if why then return A.say("not furnished - " .. why) end
  end
  function A.DONE.furnish(d, ok)
    local h = A.byKey(d.k)
    if not F.has(h) or not LOOK[d.look] then return "back" end
    if not ok then return A.say("not furnished - the bank did not book the payment") end
    local s = state(h)
    s.look, s.looks = d.look, type(s.looks) == "table" and s.looks or {}
    s.looks[d.look] = true
    A.keep.keepWorks()
    seen[h.id] = nil
    local _, p = A.me()
    if p and away(p, HOUSES[h.id].out) <= 40 then
      due = {k = h.id, till = vh.ticks() + 120000}
      A.say(H.phoneUp() and "the movers are at the door - put your phone away and they begin" or "the movers are at the door")
    else A.say(short(h) .. " - the movers have the key, it is done when you come") end
  end
  function F.page(k, h)
    local page = {title = "Furnishing", {kind = "head", text = short(h), right = F.name(h), tone = "good"},
      {kind = "text", text = "The movers bring everything and take the old things with them. What was yours once stays yours: to change back costs " .. money(MOVERS) .. "."}}
    for _, l in ipairs(F.LOOKS) do
      local now, got = F.at(h) == l[1], F.got(h, l[1])
      page[#page + 1] = {text = l[2], sub = l[3], right = now and "here now" or money(F.cost(h, l[1])), tone = now and "good" or got and "quiet" or nil,
        confirm = not now and "Have it changed for " .. money(F.cost(h, l[1])) .. "?" or nil, on = not now and function() F.take(h, l[1]) end or nil}
    end
    page[#page + 1] = {kind = "text", text = "If you are at home, it takes three hours."}
    return page
  end

  -- ---------------------------------------------------------------- the rooms of the game
  local function on(i, s) return n("INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE", i, s) == true end
  local function turn(i, s, yes)
    if yes then n("INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET", i, s, 0, true) else n("INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET", i, s, true) end
  end
  local function listed(list, clean) local t = {}; for _, s in ipairs(list) do if not (clean and BAD[s]) then t[s] = true end end return t end
  local function target(h)                        -- the sets that should be on; nil: we have nothing to do there
    local was = rooms[h.id] and rooms[h.id].was
    if not H.owned()[h.id] then return was and listed(was) end
    local l = LOOK[F.at(h)]
    if not l[5] then return was and listed(was, true) end
    local t = listed(ALWAYS)
    for _, s in ipairs(l[5]) do t[s] = true end
    return t
  end
  local function differ(i, want) local t = {}; for _, s in ipairs(ALL) do if on(i, s) ~= (want[s] == true) then t[#t + 1] = s end end return t end
  local function change(id, i, want)
    if not rooms[id] then                         -- the first time: how it was
      local was = {}
      for _, s in ipairs(ALL) do if on(i, s) then was[#was + 1] = s end end
      rooms[id] = {was = was, i = i}
      A.save("house_was", rooms)
    end
    for _, s in ipairs(differ(i, want)) do turn(i, s, want[s] == true) end
  end
  local function leave(id)
    local v = seen[id]
    if v then for i in pairs(v.pins) do n("INTERIOR::UNPIN_INTERIOR", i) end end
    seen[id] = nil
  end
  local function right(i)                         -- floors, walls, lamps, kitchen: in the rooms of the house some of them are always on
    if n("INTERIOR::IS_INTERIOR_READY", i) ~= true then return false end
    for _, s in ipairs(ALWAYS) do if on(i, s) then return true end end
    return false
  end
  local function find(id, v, ped, d)              -- the room of the game that is this house; nil: not there yet
    local R, list, had = HOUSES[id], {}, {}
    local function add(how, i) if i and i ~= 0 and not had[i] then had[i] = true; list[#list + 1] = {i, how} end end
    if d < 15 then add("where you stand", n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped)) end
    add("as before", rooms[id] and rooms[id].i)
    for _, k in ipairs({"mid", "deep", "inside"}) do add(k, n("INTERIOR::GET_INTERIOR_AT_COORDS", R[k])) end
    for _, c in ipairs(list) do if not v.pins[c[1]] then v.pins[c[1]] = true; n("INTERIOR::PIN_INTERIOR_IN_MEMORY", c[1]) end end
    for _, c in ipairs(list) do
      if right(c[1]) then
        if v.i ~= c[1] then v.i = c[1]; vh.log(string.format("home: %s is room %d (%s), %d m away", id, c[1], c[2], math.floor(d))) end
        return c[1]
      end
    end
    v.looks = (v.looks or 0) + 1
    if v.looks == 5 then
      local t = {}
      for _, c in ipairs(list) do t[#t + 1] = c[1] .. " " .. c[2] .. (n("INTERIOR::IS_INTERIOR_READY", c[1]) == true and " ready, but bare" or " not ready") end
      vh.log(string.format("home: %s, its rooms are not known yet, %d m away: %s", id, math.floor(d), #t > 0 and table.concat(t, "; ") or "no room named"))
    end
  end
  local function stand(p)                         -- let go a hand's breadth over the floor somebody stays in the air: the push brings them down
    H.putAt(p)
    local ped = A.me()
    if ped then n("PHYSICS::ACTIVATE_PHYSICS", ped); n("ENTITY::SET_ENTITY_VELOCITY", ped, {x = 0.0, y = 0.0, z = -0.5}) end
  end
  local function inside(ped, i) return (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) == i end
  local function free(ped) return not H.busy() and not H.wanted() and not H.phoneUp() and n("PED::IS_PED_ON_FOOT", ped) == true end
  local function carry(id, i, want, minutes)      -- behind a dark screen
    working = true
    H.labour(minutes > 0 and "The movers are at work ..." or H.owned()[id] and "Welcome home ..." or "One moment ...", minutes, function()
      local ped = A.me()
      if ped and inside(ped, i) then stand(HOUSES[id].inside) end
      change(id, i, want)
      for _ = 1, 15 do vh.wait(200); if #differ(i, want) == 0 then break end end
      working = false
    end)
  end
  local function visit(id, h, want, d, now, ped)
    local v = seen[id] or {next = 0, tries = 0, pins = {}}
    seen[id] = v
    local goal = H.owned()[id] and F.at(h) or "sold"
    if v.goal ~= goal then v.goal, v.tries, v.next = goal, 0, 0 end      -- something else is wanted: what did not follow before does not count
    if now < v.next then return end
    v.next = now + 1000
    local i = find(id, v, ped, d)
    if not i then return end
    local ask = due and due.k == id
    if ask and (now > due.till or d > 60 or n("PED::IS_PED_ON_FOOT", ped) ~= true) then due, ask = nil, false end
    local off = differ(i, want)
    if #off == 0 then
      if not v.right then v.right = true; vh.log(string.format("home: %s stands as wanted (%s), %d m away", id, H.owned()[id] and F.at(h) or "as it was", math.floor(d))) end
      if ask then due = nil end
      if not H.owned()[id] then rooms[id] = nil; A.save("house_was", rooms); return leave(id) end
      v.tries, v.next = 0, now + 8000
      return
    end
    if (ask or inside(ped, i)) and not free(ped) then return end      -- the phone in the hand, stars, a night's sleep: in a moment
    if v.tries >= 4 then
      local t = {}
      for _, s in ipairs(off) do t[#t + 1] = string.format("%08X %s", s, want[s] and "on" or "off") end
      vh.log("home: " .. id .. ", these sets do not follow: " .. table.concat(t, ", "))
      if ask then due = nil end
      v.tries, v.next = 0, now + 60000
      return
    end
    v.tries, v.right, v.next = v.tries + 1, false, now + 1500
    vh.log(string.format("home: %s, %d sets to change, %d m away", id, #off, math.floor(d)))
    if ask then due = nil; return carry(id, i, want, 180) end
    if inside(ped, i) then return carry(id, i, want, 0) end
    change(id, i, want)
  end
  function F.tick(now)                            -- once a second, never in a mission
    local ped, p = A.me()
    if not p or working then return end
    for id, R in pairs(HOUSES) do
      local h = A.byId(id)
      local want, d = h and target(h), away(p, R.mid)
      if not want or d > 130 then if seen[id] then leave(id) end
      elseif d <= 110 or seen[id] then visit(id, h, want, d, now, ped) end
    end
  end
  function F.again() for id in pairs(seen) do leave(id) end due, working = nil, false end      -- a load: the game has built the house anew
  vh.on_stop(function()
    for id, v in pairs(seen) do
      if v.i and rooms[id] and n("INTERIOR::IS_INTERIOR_READY", v.i) == true then change(id, v.i, listed(rooms[id].was)) end
    end
    F.again()
  end)

  -- ---------------------------------------------------------------- a door the game keeps shut
  function F.shut(h)                              -- the front door has a lock, and it stays locked
    if not F.has(h) or not vh.has("doors_near") then return false end
    local at = HOUSES[h.id].out
    for _, d in ipairs(vh.doors_near(at.x, at.y, at.z, 2.5) or {}) do if d.lockable and d.locked then return true end end
    return false
  end
  function F.within(h) local ped = A.me(); return ped ~= nil and F.has(h) and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0 end
  function F.through(h)
    if working or H.busy() then return end
    local R, out = HOUSES[h.id], F.within(h)
    H.labour(out and "Going out ..." or "Going in ...", 0, function() stand(out and R.out or R.inside) end)
  end
  return F
end
