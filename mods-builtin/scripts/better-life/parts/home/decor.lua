-- Furniture you place yourself, one by one: what there is, where it stands and what it costs. Part of parts/home (estate.lua loads it
-- and shares the table A). Placing it: decor_edit.lua. Layouts and files: decor_share.lua. VINCO (PolyForm Noncommercial 1.0.0), own work.
--   pieces    pieces.txt, a thing a line, more than three thousand of them: read when the first furniture is needed, a little in each picture.
--             A thing whose model does not load is left out and tried again later, the rest stands. Without experimental spawning nothing is tried
--   record    "decor_<home>" in the store, so every save has its own: things (they stand), stock (yours, put away), credit (money for you or
--             already paid), old (the last seven furnishings), sold (what things brought: that is what they cost should you go back), was (how it
--             was before the open bill, for a purchase an older save takes back). Places are metres from the point of the home
--   a thing   {n, id, x, y, z, rx, ry, rz, c, p}: n its number, c what it cost, p paid. Its price is never asked again
--   bill      what is not paid yet, less the credit. One booking when you are done; if it does not go through, the bill stays open: then
--             nothing that is paid can be sold, and nothing new comes. Moving things always works
--   standing  only the home you are near, a few things in one go, all of them away again when you leave, and put up anew after a load, a
--             death or a change of character. What should stand is a list
--             (D.live); the world is made equal to it, so whoever changes the list need not touch the things themselves
--   event     home_things {home, pets, seats, beds}, once they stand and every half minute
-- Nothing of this was seen in the game yet.
return function(vh, A)
  local H, D = A.H, {}
  local n = vh.native
  D.MOST, D.STOCK, D.OLD = 200, 400, 7
  local WALL, FLAT = 0.35, 0.7                     -- |nz| below: a wall; nz above: something to stand on
  local PULL, EDGE = 0.35, 0.15                    -- how near a wall or a neighbour pulls, in metres
  local DOOR = 1.0
  D.GROUPS = {"Beds", "Sofas and chairs", "Tables", "Storage", "Kitchen", "Bathroom", "Lamps", "Electronics", "Pictures and mirrors", "Plants", "Rugs", "Sport", "Decoration", "Garden", "Party and seasonal", "Pets"}
  local HOLDS = {floor = true, wall = true, ceiling = true, top = true}
  local function cfg() return H.cfg() or {} end
  local function mm(v) return math.floor(v * 1000 + 0.5) / 1000 end
  local function real(v, most) return type(v) == "number" and v == v and math.abs(v) <= most end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function half(a)                           -- an angle between minus and plus half a turn
    a = a % (2 * math.pi)
    return a > math.pi and a - 2 * math.pi or a
  end
  D.half, D.mm, D.real = half, mm, real

  -- ---------------------------------------------------------------- what there is
  function D.read(text, rest)                      -- -> list, by id, lines left out. rest: called every fifty lines, it may wait
    local list, by, bad, group, lines = {}, {}, 0, {}, 0
    for _, g in ipairs(D.GROUPS) do group[g] = true end
    for line in tostring(text or ""):gmatch("[^\r\n]+") do
      lines = lines + 1
      if rest and lines % 50 == 0 then rest() end
      if line:sub(1, 1) ~= "#" then
        local f = {}
        for v in (line .. "|"):gmatch("([^|]*)|") do f[#f + 1] = v end
        local w, d, h, low, price = tonumber(f[5]), tonumber(f[6]), tonumber(f[7]), tonumber(f[8]), tonumber(f[10])
        local key = (f[4] or ""):match("^0x%x+$") and #f[4] <= 18 and math.tointeger(tonumber(f[4]))
        if #f == 11 and f[1]:match("^[%w%-_]+$") and #f[1] <= 40 and not by[f[1]] and #f[3] > 0 and #f[3] <= 80 and key and key ~= 0 and HOLDS[f[9]]
          and real(w, 30) and real(d, 30) and real(h, 30) and real(low, 30) and w > 0 and d > 0 and h > 0 and real(price, 1e6) and price >= 0 then
          local p = {id = f[1], group = group[f[2]] and f[2] or "Decoration", name = f[3], key = key, w = w, d = d, h = h, low = low, hold = f[9], price = math.floor(price), marks = {}, back = 0}
          for m in f[11]:gmatch("[^,%s]+") do p.marks[m] = true p.seats = tonumber(m:match("^seats(%d+)$")) or p.seats end
          -- the side that belongs to the wall, as a turn of the model's own +y. Where nobody knows the front, +y is the back: in the rooms of
          -- the game 911 of 1,048 models stand that way
          p.back = p.marks["front+y"] and math.pi or p.marks["front-x"] and -math.pi / 2 or p.marks["front+x"] and math.pi / 2 or 0
          list[#list + 1], by[p.id] = p, p
        else bad = bad + 1 end
      end
    end
    return list, by, bad
  end
  local byId, badLines, loading = {}, 0, false
  D.pieces, D.ready = {}, false
  function D.need(fn)                              -- the list, if it is not there yet; fn() when it is, never at once
    if D.ready then if fn then vh.after(0, fn) end return end
    if fn then vh.after(0, function() for _ = 1, 400 do if D.ready then return fn() end vh.wait(25) end end) end
    if loading then return end
    loading = true
    vh.after(0, function()
      local begun, at, count = vh.ticks(), vh.clock(), 0
      local text = vh.has("read_file") and vh.read_file("pieces.txt") or ""
      vh.wait(1)
      local spent = vh.clock() - at
      at = vh.clock()
      local list, by, bad = D.read(text, function()
        local now = vh.clock()
        if now - at < 1.5 then return end          -- a millisecond and a half of a picture, no more
        spent, count = spent + now - at, count + 1
        vh.wait(1)
        at = vh.clock()
      end)
      if D.ready then return end
      D.pieces, byId, badLines, D.ready, loading = list, by, bad, true, false
      vh.log(string.format("home: %d pieces of furniture read, %d lines left out, %.1f ms of work in %d pictures, %d ms in all", #list, bad, spent + vh.clock() - at, count + 2, vh.ticks() - begun))
    end)
  end
  D.WAIT = "One moment, the list of furniture is being read"
  function D.piece(id) return byId[id] end
  function D.use(text)                             -- another list (tests); nil: the file again, when it is needed
    D.pieces, byId, badLines = D.read(text or "")
    D.ready, loading = text ~= nil, false
    return #D.pieces, badLines
  end
  -- Which side belongs to the wall: what the list says, and on top of it the quarters you turned this thing by (decor_edit.lua keeps them)
  function D.quarters() return 0 end
  function D.backOf(p) return half(p.back + D.quarters(p.id) * math.pi / 2) end
  function D.cost(id) return cfg().decor_cost ~= false and byId[id] and byId[id].price or 0 end

  local boxes = {}                                 -- key -> {low, high}: asked once
  function D.box(p)                                -- the corners of the model around its origin
    local b = boxes[p.key]
    if b then return b end
    local lo, hi
    if vh.has("model_size") then lo, hi = vh.model_size(p.key) end
    if lo and hi and hi.x - lo.x > 0.001 and hi.z - lo.z > 0.0001 and hi.x - lo.x < 40 and hi.y - lo.y < 40 then
      b = {x0 = lo.x, x1 = hi.x, y0 = lo.y, y1 = hi.y, z0 = lo.z, z1 = hi.z}
      boxes[p.key] = b
      return b
    end
    return {x0 = -p.w / 2, x1 = p.w / 2, y0 = -p.d / 2, y1 = p.d / 2, z0 = p.low, z1 = p.low + p.h}
  end

  -- ---------------------------------------------------------------- the reckoning: no call of the game in here
  -- Turned as the game does it with order 2: first about y, then x, then z.
  function D.turned(x, y, z, rx, ry, rz)
    local c1, s1, c2, s2 = math.cos(rx), math.sin(rx), math.cos(ry), math.sin(ry)
    local a, b, c = c2 * x + s2 * z, s1 * s2 * x + c1 * y - s1 * c2 * z, -c1 * s2 * x + s1 * y + c1 * c2 * z
    local cz, sz = math.cos(rz), math.sin(rz)
    return cz * a - sz * b, sz * a + cz * b, c
  end
  function D.around(b, rx, ry)                     -- the box around a tilted box
    if rx == 0 and ry == 0 then return b end
    local e = {x0 = 1e9, y0 = 1e9, z0 = 1e9, x1 = -1e9, y1 = -1e9, z1 = -1e9}
    for i = 0, 7 do
      local x, y, z = D.turned(i % 2 == 0 and b.x0 or b.x1, i // 2 % 2 == 0 and b.y0 or b.y1, i // 4 == 0 and b.z0 or b.z1, rx, ry, 0)
      e.x0, e.x1, e.y0, e.y1, e.z0, e.z1 = math.min(e.x0, x), math.max(e.x1, x), math.min(e.y0, y), math.max(e.y1, y), math.min(e.z0, z), math.max(e.z1, z)
    end
    return e
  end
  function D.middle(t, e)                          -- the middle of a thing, where t says place and turn
    local cx, cy = (e.x0 + e.x1) / 2, (e.y0 + e.y1) / 2
    local c, s = math.cos(t.rz), math.sin(t.rz)
    return {x = t.x + c * cx - s * cy, y = t.y + s * cx + c * cy, z = t.z + (e.z0 + e.z1) / 2}
  end
  function D.corners(t, e)
    local list, c, s = {}, math.cos(t.rz), math.sin(t.rz)
    for i = 0, 7 do
      local x, y, z = i % 2 == 0 and e.x0 or e.x1, i // 2 % 2 == 0 and e.y0 or e.y1, i // 4 == 0 and e.z0 or e.z1
      list[i + 1] = {x = t.x + c * x - s * y, y = t.y + s * x + c * y, z = t.z + z}
    end
    return list
  end
  local function reach(e, a)                       -- how far the box goes from its origin in the direction +y turned by a
    local dx, dy = -math.sin(a), math.cos(a)
    return math.max(dx * e.x0, dx * e.x1) + math.max(dy * e.y0, dy * e.y1)
  end
  function D.deep(e, a) return (reach(e, a) + reach(e, a + math.pi)) / 2 end      -- half its size that way
  function D.isWall(hit) return math.abs(hit.nz) < WALL end
  function D.wallTurn(hit, back) return half(math.atan(hit.nx, -hit.ny) - back) end      -- its back towards the wall
  function D.step(a, step) return step > 0 and half(math.floor(a / step + 0.5) * step) or half(a) end
  function D.onGrid(v, zero, grid) return grid > 0 and zero + math.floor((v - zero) / grid + 0.5) * grid or v end

  -- Where a thing goes. e: its box, hold: floor, top, wall, ceiling; hit: what the pointer meets {x, y, z, nx, ny, nz}.
  -- o: yaw, lift, back, hold, wall, edge (switches, false = off), grid, zero (the point the grid begins at),
  --    behind (what is behind its back, a hit), below (the floor under a wall that was hit), near (neighbours {x, y, z, rz, e}).
  -- -> {x, y, z, rz}, why not (nil: it holds), what it holds on ("wall", "edge", nil)
  function D.settle(e, hold, hit, o)
    local yaw, back, zero = half(o.yaw or 0), o.back or 0, o.zero or {x = 0, y = 0, z = 0}
    local grid, wall = o.grid or 0, D.isWall(hit)
    local at, why, on = {x = hit.x, y = hit.y, z = hit.z}, nil, nil
    local function centre()                        -- the middle of the box over the point, not its origin
      local c, s, cx, cy = math.cos(yaw), math.sin(yaw), (e.x0 + e.x1) / 2, (e.y0 + e.y1) / 2
      at.x, at.y = at.x - (c * cx - s * cy), at.y - (s * cx + c * cy)
    end
    local function lean(w)                         -- its back flush against a wall, along the wall where it was
      if o.wall ~= false then yaw = D.wallTurn(w, back) end
      local l = math.sqrt(w.nx ^ 2 + w.ny ^ 2)
      local nx, ny = w.nx / l, w.ny / l
      local tx, ty = -ny, nx
      local along = (hit.x - w.x) * tx + (hit.y - w.y) * ty
      along = D.onGrid(along + (w.x - zero.x) * tx + (w.y - zero.y) * ty, 0, grid) - ((w.x - zero.x) * tx + (w.y - zero.y) * ty)
      at.x, at.y = w.x + tx * along, w.y + ty * along
      centre()
      local out = 0                                -- how far the box reaches behind the wall now
      for _, c in ipairs(D.corners({x = at.x, y = at.y, z = 0, rz = yaw}, e)) do out = math.min(out, (c.x - w.x) * nx + (c.y - w.y) * ny) end
      at.x, at.y, on = at.x - nx * (out - 0.005), at.y - ny * (out - 0.005), "wall"
    end
    if o.hold == false then                        -- anywhere
      at.x, at.y = D.onGrid(at.x, zero.x, grid), D.onGrid(at.y, zero.y, grid)
      centre()
      at.z = hit.z - (wall and (e.z0 + e.z1) / 2 or hit.nz < -FLAT and e.z1 or e.z0)
    elseif hold == "wall" then
      if wall then lean(hit) at.z = D.onGrid(hit.z, zero.z, grid) - (e.z0 + e.z1) / 2
      else why = "It hangs on a wall" centre() at.z = hit.z - e.z0 end
    elseif hold == "ceiling" then
      at.x, at.y = D.onGrid(at.x, zero.x, grid), D.onGrid(at.y, zero.y, grid)
      centre()
      at.z = hit.z - e.z1
      if hit.nz > -FLAT then why = "It hangs from a ceiling" at.z = hit.z - e.z0 end
    else
      if wall then
        if o.below then at.z = o.below.z - e.z0 lean(hit) else why = "Nothing to stand on" lean(hit) at.z = hit.z - e.z0 end
      else
        at.x, at.y = D.onGrid(at.x, zero.x, grid), D.onGrid(at.y, zero.y, grid)
        local w = o.wall ~= false and o.behind
        if w and D.isWall(w) then lean(w) else centre() end
        at.z = hit.z - e.z0
        if hit.nz < FLAT then why = "Too steep to stand on" end
      end
    end
    local t = {x = at.x, y = at.y, z = at.z + (o.lift or 0), rz = yaw}
    if o.edge ~= false and hold ~= "wall" and o.near then
      local dx, dy = D.flush(t, e, o.near, on == "wall")
      if dx then t.x, t.y, on = t.x + dx, t.y + dy, on or "edge" end
    end
    t.x, t.y, t.z, t.rz = mm(t.x), mm(t.y), mm(t.z), half(yaw)
    return t, why, on
  end
  function D.flush(t, e, near, wall)               -- how far to the edge of a neighbour that stands the same way; nil: none is close
    local best, bx, by = EDGE, nil, nil
    for _, o in ipairs(near) do
      local turn = half(t.rz - o.rz)
      local quarter = math.floor(turn / (math.pi / 2) + 0.5)
      if math.abs(turn - quarter * math.pi / 2) < 0.05 and math.abs(t.z - o.z) < 1.2 then
        local c, s = math.cos(o.rz), math.sin(o.rz)
        local mx, my = (t.x - o.x) * c + (t.y - o.y) * s, -(t.x - o.x) * s + (t.y - o.y) * c      -- where I am, as the neighbour sees it
        local x0, x1, y0, y1 = 1e9, -1e9, 1e9, -1e9
        for _, p in ipairs(D.corners({x = mx, y = my, z = 0, rz = quarter * math.pi / 2}, e)) do x0, x1, y0, y1 = math.min(x0, p.x), math.max(x1, p.x), math.min(y0, p.y), math.max(y1, p.y) end
        local b = o.e
        local function try(gap, lies, line, across)      -- gap: to its side; line: to its front or back edge
          if lies and math.abs(gap) <= best then
            local also = math.abs(line[1]) <= math.abs(line[2]) and line[1] or line[2]
            if wall or math.abs(also) > EDGE then also = 0 end
            best = math.abs(gap)
            local gx, gy = across and gap or also, across and also or gap
            bx, by = c * gx - s * gy, s * gx + c * gy
          end
        end
        local side, front = y0 < b.y1 + EDGE and y1 > b.y0 - EDGE, x0 < b.x1 + EDGE and x1 > b.x0 - EDGE
        try(b.x1 - x0, side, {b.y0 - y0, b.y1 - y1}, true)
        try(b.x0 - x1, side, {b.y0 - y0, b.y1 - y1}, true)
        if not wall then
          try(b.y1 - y0, front, {b.x0 - x0, b.x1 - x1}, false)
          try(b.y0 - y1, front, {b.x0 - x0, b.x1 - x1}, false)
        end
      end
    end
    return bx, by
  end
  -- Which thing the pointer means: also a small one it only passes. from: the eye, way: a direction of length 1, far: where it hits something.
  -- tight: it hits a thing of ours already, so only a small one right on the line is meant instead.
  function D.pick(list, from, way, far, tight)     -- list {{n, m = middle, r = half its size}} -> n
    local best, got = 1e9, nil
    for _, t in ipairs(list) do
      local dx, dy, dz = t.m.x - from.x, t.m.y - from.y, t.m.z - from.z
      local along = dx * way.x + dy * way.y + dz * way.z
      if along > 0.2 and along < 40 and (not far or along <= far + 0.4 + t.r) and (not tight or t.r < 0.25) then
        local off = math.sqrt(math.max(0, dx * dx + dy * dy + dz * dz - along * along))
        local miss = off - math.min(t.r, 0.6) * 0.5 + 0.04 * along
        if off <= (tight and t.r + 0.04 or math.max(0.18 + 0.02 * along, t.r)) and miss < best then best, got = miss, t.n end
      end
    end
    return got
  end

  -- ---------------------------------------------------------------- homes
  local rooms = {}                                 -- home key -> {x, y, z, r, z0, z1, dir}: rooms somebody told us about
  function D.addRoom(k, room)                      -- a room: its middle, how far it goes, which way it looks, its floor. nil takes it back
    if room == nil then rooms[k] = nil return true end
    if type(room) ~= "table" or not real(room.x, 1e5) or not real(room.y, 1e5) or not real(room.z, 1e4) or not real(room.r, 100) or room.r < 1 then return false end
    rooms[k] = {x = room.x, y = room.y, z = room.z, r = room.r, dir = real(room.dir, 7) and room.dir or 0, floor = real(room.floor, 1e4) and room.floor or nil}
    return true
  end
  function D.area(h)                               -- where things may stand: a middle and how far
    local r = rooms[H.keyOf(h)]
    if r then return r end
    local m = A.furnish and A.furnish.HOUSES and h.id and A.furnish.HOUSES[h.id]
    if m then return {x = m.mid.x, y = m.mid.y, z = m.mid.z, r = 18, dir = 0} end
    local size = tonumber(h.size) or 0
    return {x = h.x, y = h.y, z = h.z, r = h.land and math.max(25, math.min(60, h.r or math.sqrt(size))) or math.max(15, math.min(30, 8 + math.sqrt(size)))}
  end
  if H.withRooms and H.withRooms.areas then H.withRooms.areas(D.addRoom) end      -- homes with rooms: from behind the door to the farthest one
  function D.inside(h, m)                          -- may the middle of a thing be here?
    local a = D.area(h)
    return flat(a, m) <= a.r and m.z > a.z - 8 and m.z < a.z + 12
  end
  function D.near(p)                               -- the home of yours you are at -> home, key
    local best, got = 1e9, nil
    for _, h in ipairs(H.all()) do
      local a = D.area(h)
      local d = math.min(flat(p, a), flat(p, h))
      if d <= a.r and d < best and math.abs(p.z - a.z) < 20 then best, got = d, h end
    end
    return got, got and H.keyOf(got)
  end
  local shopAt = -1e9                              -- in a flat with its own door (parts/shops): said every three seconds
  vh.on("apart", function(_, v) if type(v) == "table" and v.from == "shops.rooms" then shopAt = v.on == true and vh.ticks() or -1e9 end end)
  function D.inFlat() return vh.ticks() - shopAt < 10000 end
  D.FLAT = "A flat with its own door cannot be furnished yet"

  -- ---------------------------------------------------------------- the record of a home
  local records = {}
  local function clean(t, had, stock)              -- a thing out of a store: whole, or nil
    if type(t) ~= "table" or type(t.id) ~= "string" or #t.id > 40 or math.type(t.n) ~= "integer" or had[t.n] then return end
    if not stock then
      if not (real(t.x, 200) and real(t.y, 200) and real(t.z, 200)) then return end
      for _, a in ipairs({"rx", "ry", "rz"}) do if not real(t[a], 100) then t[a] = 0 end end
    end
    t.c = real(t.c, 1e6) and math.max(0, math.floor(t.c)) or 0
    t.p = t.p == true
    had[t.n] = true
    return t
  end
  function D.whole(r)                              -- whatever the store holds becomes a record
    r = type(r) == "table" and r or {}
    local out, had = {things = {}, stock = {}, old = {}, next = 1, credit = real(r.credit, 1e8) and math.floor(r.credit) or 0, wait = type(r.wait) == "number" and r.wait or nil}, {}
    for _, what in ipairs({"things", "stock"}) do
      for _, t in ipairs(type(r[what]) == "table" and r[what] or {}) do
        local got = clean(t, had, what == "stock")
        if got and #out[what] < (what == "stock" and D.STOCK or D.MOST) then out[what][#out[what] + 1] = got end
        if got then out.next = math.max(out.next, got.n + 1) end
      end
    end
    for _, o in ipairs(type(r.old) == "table" and r.old or {}) do if type(o) == "table" and type(o.text) == "string" and #out.old < D.OLD then out.old[#out.old + 1] = {text = o.text, when = tostring(o.when or "")} end end
    if math.type(r.next) == "integer" and r.next > out.next then out.next = r.next end
    out.sold = {}
    for _, s in ipairs(type(r.sold) == "table" and r.sold or {}) do if type(s) == "table" and math.type(s.n) == "integer" and real(s.b, 1e6) then out.sold[#out.sold + 1] = {n = s.n, b = math.max(0, math.floor(s.b))} end end
    out.was = type(r.was) == "string" and r.was or nil
    return out
  end
  function D.of(k)
    if not records[k] then records[k] = D.whole(vh.store.get("decor_" .. k)) end
    return records[k]
  end
  function D.keep(k)
    local r = D.of(k)
    if #r.things == 0 and #r.stock == 0 and #r.old == 0 and r.credit == 0 and not r.wait then vh.store.delete("decor_" .. k) records[k] = nil return end
    vh.store.set("decor_" .. k, r)
  end
  function D.has(k) return vh.store.get("decor_" .. k) ~= nil end
  -- All that stands and lies in the stock as one text, for a purchase or a sale that an older save takes back. Read without the list of
  -- pieces: a line a thing, "h" in the home, "s" in the stock, "c" the credit.
  function D.pack(r)
    local out = {string.format("c %d", r.credit)}
    for _, t in ipairs(r.things) do out[#out + 1] = string.format("h %d %s %d %d %.3f %.3f %.3f %.4f %.4f %.4f", t.n, t.id, t.c, t.p and 1 or 0, t.x, t.y, t.z, t.rx or 0, t.ry or 0, t.rz or 0) end
    for _, t in ipairs(r.stock) do out[#out + 1] = string.format("s %d %s %d %d", t.n, t.id, t.c, t.p and 1 or 0) end
    return table.concat(out, "\n")
  end
  function D.unpack(text)
    local r = {things = {}, stock = {}, credit = 0}
    for line in text:gmatch("[^\n]+") do
      local f = {}
      for v in line:gmatch("%S+") do f[#f + 1] = v end
      local t = {n = math.tointeger(tonumber(f[2])), id = f[3], c = tonumber(f[4]), p = f[5] == "1", x = tonumber(f[6]), y = tonumber(f[7]), z = tonumber(f[8]), rx = tonumber(f[9]), ry = tonumber(f[10]), rz = tonumber(f[11])}
      if f[1] == "c" then r.credit = tonumber(f[2]) or 0 elseif f[1] == "h" then r.things[#r.things + 1] = t elseif f[1] == "s" then r.stock[#r.stock + 1] = t end
    end
    return r
  end
  function D.mark(k) local r = D.of(k) if not r.was or not D.open(k) then r.was = D.pack(r) end end      -- before a change, unless a bill was open already
  function D.before(k) local r = D.of(k) return r.was or D.pack(r) end
  function D.snap(k) return D.has(k) and D.pack(D.of(k)) or "" end
  function D.bring(k, text)                        -- as it was then
    if text == "" and not D.has(k) then return end
    if D.ended then D.ended(k) end
    local now, r = D.of(k), D.whole(D.unpack(text))
    r.old, r.sold, r.next = now.old, now.sold, math.max(r.next, now.next)
    records[k] = r
    D.keep(k)
  end

  -- ---------------------------------------------------------------- money
  local function share() return math.max(0, math.min(100, tonumber(cfg().decor_back) or 50)) end
  function D.back(t) return t.p and math.floor(t.c * share() / 100) or 0 end      -- what a paid thing brings
  function D.sell(r, t, sum)                       -- a thing goes for good; what it brought is what it costs should you want it back
    sum = sum or D.back(t)
    r.credit = r.credit + sum
    r.sold[#r.sold + 1] = {n = t.n, b = sum}
    while #r.sold > 300 do table.remove(r.sold, 1) end
  end
  function D.bill(r)                               -- what is to pay; below 0: money for you
    local sum = -r.credit
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do if not t.p then sum = sum + t.c end end end
    return sum
  end
  function D.open(k)                               -- the bill stays open: what is paid is not sold, nothing new comes
    local r = D.of(k)
    return not r.wait and D.bill(r) > 0
  end
  local function paid(k)                           -- the credit covers it all: it is yours, what is over goes to you
    local r = D.of(k)
    local rest = D.bill(r)
    if rest > 0 then return false end
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do t.p = true end end
    r.credit, r.was = 0, nil
    if rest < 0 then A.owe(-rest, "Money back: furniture") end
    return true
  end
  function D.settleUp(k)                           -- one booking for everything -> why not, or nil
    local r, h = D.of(k), A.byKey(k)
    if r.wait or not h then return r.wait and "One moment, the bank is busy" or "This home is not yours any more" end
    local sum = D.bill(r)
    if sum <= 0 then paid(k) D.keep(k) return end
    if vh.has("mission") and vh.mission() == true then D.keep(k) return "Not during a mission" end
    r.wait = sum
    D.keep(k)
    local why = A.pay(sum, {kind = "decor", k = k, text = "Furniture: " .. A.short(h)})
    if why then r.wait = nil D.keep(k) end
    return why
  end
  function A.DONE.decor(d, ok)                     -- also when the bank took longer than anybody waited
    if not A.byKey(d.k) then return "back" end
    local r = D.of(d.k)
    r.wait = nil
    if ok then r.credit = r.credit + d.sum paid(d.k) end
    D.keep(d.k)
    if D.booked then D.booked(d.k) end             -- you may be furnishing again already
    if not ok then A.say("the furniture is not paid yet - the bank did not book it") end
  end
  function D.lost(k)                               -- sold or taken: nothing of it stays, you get your share
    if D.ended then D.ended(k) end                 -- also while the first things are being placed, when nothing is kept yet
    if not D.has(k) then return end
    local r, sum = D.of(k), 0
    sum = r.credit
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do sum = sum + D.back(t) end end
    if select(2, D.standing()) == k then D.clear() end
    records[k] = nil
    vh.store.delete("decor_" .. k)
    if sum > 0 then A.owe(sum, "Money back: furniture") end
  end

  -- ---------------------------------------------------------------- a furnishing as text: old ones, layouts, files
  -- A line a thing: id x y z rx ry rz, places in metres from the point of the home, turns in degrees. In a record also number and cost.
  function D.write(things, own)
    local out = {}
    for _, t in ipairs(things) do
      local line = string.format("%s %.3f %.3f %.3f %.1f %.1f %.1f", t.id, t.x, t.y, t.z, math.deg(half(t.rx or 0)), math.deg(half(t.ry or 0)), math.deg(half(t.rz or 0)))
      out[#out + 1] = own and string.format("%s %d %d", line, t.n, t.c) or line
    end
    return table.concat(out, "\n")
  end
  function D.parse(text, most)                     -- distrustful -> list, broken lines, unknown things
    local list, bad, strange, lines = {}, 0, 0, 0
    for line in text:gmatch("[^\r\n]+") do
      lines = lines + 1
      if lines > 2000 then bad = bad + 1 break end
      local f = {}
      if #line <= 200 then for v in line:gmatch("%S+") do f[#f + 1] = v end end
      local v, good = {}, (#f == 7 or #f == 9) and f[1]:match("^[%w%-_]+$") ~= nil and #f[1] <= 40
      for i = 2, #f do
        v[i] = good and f[i]:match("^%-?%d+%.?%d*$") and tonumber(f[i]) or nil
        good = good and v[i] ~= nil
      end
      if good then for i = 2, 4 do good = good and math.abs(v[i]) <= 150 end for i = 5, 7 do good = good and math.abs(v[i]) <= 360 end end
      if not good then bad = bad + 1
      elseif not byId[f[1]] then strange = strange + 1
      elseif #list >= (most or D.MOST) then bad = bad + 1
      else
        list[#list + 1] = {id = f[1], x = v[2] + 0.0, y = v[3] + 0.0, z = v[4] + 0.0, rx = half(math.rad(v[5])), ry = half(math.rad(v[6])), rz = half(math.rad(v[7])), n = v[8] and math.tointeger(v[8]), c = v[9] and math.tointeger(v[9])}
      end
    end
    return list, bad, strange
  end
  -- What stands and what lies in the stock, for another furnishing: the same thing is taken again, first the very same, then one like it.
  -- What is not in it goes into the stock. back: an older furnishing of this home. What you sold since then costs what it brought, what
  -- you never paid costs its price. without(id): such a thing is not bought.
  local function again(r, w)
    if cfg().decor_cost == false then return 0 end
    for i = #r.sold, 1, -1 do if r.sold[i].n == w.n then return r.sold[i].b end end
    return w.c or D.cost(w.id)
  end
  function D.change(r, list, back, without)        -- -> {things, stock, next}, how many are new, what they cost, how many are left out
    local all, byN, like = {}, {}, {}
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do all[#all + 1] = t byN[t.n] = t end end
    local out, used, new, cost, next, left = {things = {}, stock = {}}, {}, 0, 0, r.next, 0
    local function take(t, w) used[t.n] = true out.things[#out.things + 1] = {n = t.n, id = t.id, c = t.c, p = t.p, x = w.x, y = w.y, z = w.z, rx = w.rx, ry = w.ry, rz = w.rz} end
    local open = {}
    for _, w in ipairs(list) do
      local t = w.n and byN[w.n]
      if t and t.id == w.id and not used[t.n] then take(t, w) else open[#open + 1] = w end
    end
    for _, t in ipairs(all) do if not used[t.n] then like[t.id] = like[t.id] or {} table.insert(like[t.id], t) end end
    for _, w in ipairs(open) do
      local t = like[w.id] and table.remove(like[w.id], 1)
      if t then take(t, w)
      elseif without and without(w.id) then left = left + 1
      elseif #out.things < D.MOST then
        local c = back and again(r, w) or D.cost(w.id)
        take({n = next, id = w.id, c = c, p = c == 0}, w)
        next, new, cost = next + 1, new + 1, cost + c
      end
    end
    for _, t in ipairs(all) do if not used[t.n] then out.stock[#out.stock + 1] = {n = t.n, id = t.id, c = t.c, p = t.p} end end
    out.next = next
    return out, new, cost, left
  end
  local function when()
    return string.format("day %d, %02d:%02d", A.S.day(), n("CLOCK::GET_CLOCK_HOURS") or 0, n("CLOCK::GET_CLOCK_MINUTES") or 0)
  end
  function D.remember(k)                           -- before a change: the last seven, the newest first
    local r = D.of(k)
    D.mark(k)
    local text = D.write(r.things, true)
    if r.old[1] and r.old[1].text == text then return end
    table.insert(r.old, 1, {text = text, when = when()})
    while #r.old > D.OLD do table.remove(r.old) end
  end
  function D.count(text) local c = 0 for _ in text:gmatch("[^\n]+") do c = c + 1 end return c end
  local costs = {}                                 -- the page asks again and again: reckoned once for each state of things
  function D.backCost(k, i)                        -- what going back costs: for what you sold since then or never paid
    local r = D.of(k)
    local o = r.old[i]
    if not o or not D.ready then return 0 end
    local key = table.concat({k, i, r.next, #r.things, #r.stock, #r.sold, tostring(cfg().decor_cost), o.text}, "|")
    if costs[i] and costs[i].key == key then return costs[i].sum end
    local _, _, sum = D.change(r, (D.parse(o.text)), true)
    costs[i] = {key = key, sum = sum}
    return sum
  end
  function D.goBack(k, i)                          -- -> why not. What it costs is on the bill then: D.settleUp
    local r = D.of(k)
    local o = r.old[i]
    if not o then return "It is not there any more" end
    if r.wait then return "One moment, the bank is busy" end
    if not D.ready then D.need() return D.WAIT end
    if D.editing and D.editing() then return "Finish furnishing first" end
    if D.trying and D.trying() then return "Decide about the furnishing you try first" end
    local list = D.parse(o.text)
    local new, _, cost = D.change(r, list, true)
    if cost > 0 and D.open(k) then return "Pay the open bill first" end
    if cost > 0 and D.bill(r) + cost > A.have() then return "Not enough money" end
    if #new.stock > D.STOCK then return "Your stock is full: sell something out of it first" end
    table.remove(r.old, i)
    D.remember(k)
    r.things, r.stock, r.next = new.things, new.stock, new.next
    D.keep(k)
  end

  -- ---------------------------------------------------------------- what stands in the world
  local stand = nil                                -- {k, h, made = {n -> {e, x, y, z, rx, ry, rz}}, told}
  local broken = {}                                -- model key -> {till, c}: it did not load, c times; not asked for again before that
  local AGAIN = {2000, 30000, 300000}              -- the game says no now and then and yes the next time
  local working = false
  D.over = {}                                      -- home key -> things that stand there instead of the record: decor_edit, a trial
  function D.live(k) return D.over[k] or D.of(k).things end
  function D.broken(id) local b = byId[id] and broken[byId[id].key] return b ~= nil and b ~= false and vh.ticks() < b.till end
  function D.locked()                              -- the menu's own switch; only a clear "off" counts
    if not vh.has("row_state") then return false end
    local ok, yes = vh.row_state("Labs", "Enable experimental library spawning")
    return ok == true and yes == false
  end
  D.LOCKED = "First switch on SETTINGS > Labs > Enable experimental library spawning. Without it no furniture can come"
  function D.there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) ~= false end
  function D.entity(k, i) local m = stand and stand.k == k and stand.made[i] return m and m.e or nil end
  function D.number(k, e)                          -- which thing of ours this is
    if e and stand and stand.k == k then for i, m in pairs(stand.made) do if m.e == e then return i end end end
  end
  local function put(h, e, t)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, {x = h.x + t.x, y = h.y + t.y, z = h.z + t.z}, false, false, false, 0.0)
    n("ENTITY::SET_ENTITY_ROTATION", e, {x = (t.rx or 0) + 0.0, y = (t.ry or 0) + 0.0, z = (t.rz or 0) + 0.0}, 2, true)
  end
  D.put = put
  local function fetch(key, at)                    -- the game goes on meanwhile, and so does the camera; an older menu stands still for it
    if not vh.has("ask_object") then return vh.spawn_object(key, at) end
    local ticket, why = vh.ask_object(key, at)
    if not ticket then return nil, why end
    for _ = 1, 10000 do
      local e
      e, why = vh.asked_object(ticket)
      if e or why ~= "waiting" then return e, why end
      vh.wait(1)
    end
  end
  function D.make(id, at)                          -- one thing, in a function that may wait -> entity, or nil and why
    local p = byId[id]
    if not p or D.broken(id) then return nil, "no" end
    if D.locked() then return nil, "off" end
    local e, why = fetch(p.key, at)
    if not e then
      if why == "full" or why == "off" or why == "busy" then return nil, why end      -- not the fault of the model
      local b = broken[p.key] or {c = 0}
      b.c = b.c + 1
      b.till = vh.ticks() + AGAIN[math.min(b.c, #AGAIN)]
      broken[p.key] = b
      if b.c == 1 then vh.log("home: " .. id .. " does not load, it is left out for now") end
      return nil, "no"
    end
    broken[p.key] = nil
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
    return e
  end
  function D.adopt(k, i, e, t)                     -- a thing the editor made is one of the home now
    if not stand or stand.k ~= k then return vh.delete(e) end
    if stand.made[i] then vh.delete(stand.made[i].e) end
    stand.made[i] = {e = e, id = t.id, x = t.x, y = t.y, z = t.z, rx = t.rx, ry = t.ry, rz = t.rz}
  end
  local function roomOf(e)                         -- in testing: a thing in a room of the game belongs to it
    if cfg().decor_room ~= true then return end
    local me = A.me()
    local i = me and n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0
    if i ~= 0 and n("INTERIOR::GET_INTERIOR_FROM_ENTITY", e) ~= i then n("INTERIOR::FORCE_ROOM_FOR_ENTITY", e, i, n("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", me) or 0) end
  end
  local function tell(gone)
    local v = {home = stand.k, pets = {}, seats = {}, beds = {}}
    for _, t in ipairs(gone and {} or D.live(stand.k)) do
      local p, m = byId[t.id], stand.made[t.n]
      if p and m then
        local e = D.around(D.box(p), t.rx or 0, t.ry or 0)
        local c = D.middle({x = stand.h.x + t.x, y = stand.h.y + t.y, z = stand.h.z + t.z, rz = t.rz or 0}, e)
        for mark, list in pairs({pet = v.pets, seat = v.seats, bed = v.beds}) do
          if p.marks[mark] and #list < 24 then
            list[#list + 1] = {id = t.id, x = mm(c.x), y = mm(c.y), z = mm(stand.h.z + t.z + e.z0), h = mm(half((t.rz or 0) + D.backOf(p) + math.pi)), seats = mark == "seat" and (p.seats or 1) or nil, chair = mark == "seat" and math.min(p.w, p.d) < 0.75 or nil}
          end
        end
      end
    end
    vh.emit("home_things", v)
  end
  function D.clear()                               -- all of it away. After a load the game has thrown the things away itself, or it has not: whatever is there goes
    if not stand then return end
    for _, m in pairs(stand.made) do if D.there(m.e) then vh.delete(m.e) end end
    if stand.told then tell(true) end
    stand = nil
  end
  local function same(m, t) return m.x == t.x and m.y == t.y and m.z == t.z and m.rx == t.rx and m.ry == t.ry and m.rz == t.rz end
  function D.work()                                -- the world as the list says. One at a time: spawning waits for the model
    if working or not stand or not D.ready then return end
    local s, want, todo = stand, {}, {}
    local _, p = A.me()
    if not p then return end
    for _, t in ipairs(D.live(s.k)) do want[t.n] = t end
    for i, m in pairs(s.made) do
      local t = want[i]
      if not t or t.id ~= m.id then vh.delete(m.e) s.made[i] = nil s.told = nil
      elseif not same(m, t) and D.held ~= i then
        put(s.h, m.e, t)
        m.x, m.y, m.z, m.rx, m.ry, m.rz = t.x, t.y, t.z, t.rx, t.ry, t.rz
        s.told = nil
      end
    end
    if vh.has("mission") and vh.mission() == true then return end
    for i, t in pairs(want) do
      if not s.made[i] and i ~= D.held and byId[t.id] and not D.broken(t.id) then
        t.far = (s.h.x + t.x - p.x) ^ 2 + (s.h.y + t.y - p.y) ^ 2
        todo[#todo + 1] = t
      end
    end
    if #todo == 0 then
      if not s.told or vh.ticks() - s.told >= 30000 then s.told = vh.ticks() tell() end
      return
    end
    if D.locked() then for _, t in ipairs(todo) do t.far = nil end return end
    table.sort(todo, function(a, b) if a.far ~= b.far then return a.far < b.far end return a.n < b.n end)
    for _, t in ipairs(todo) do t.far = nil end
    working = vh.ticks()
    vh.after(0, function()
      for i = 1, math.min(3, #todo) do
        local t = todo[i]
        local e = stand == s and D.make(t.id, {x = s.h.x + t.x, y = s.h.y + t.y, z = s.h.z + t.z})
        if e then
          if stand ~= s or s.made[t.n] then vh.delete(e)
          else
            put(s.h, e, t)
            roomOf(e)
            s.made[t.n] = {e = e, id = t.id, x = t.x, y = t.y, z = t.z, rx = t.rx, ry = t.ry, rz = t.rz}
          end
        end
      end
      working = false
    end)
  end
  function D.look()                                -- which home, once a second
    local _, p = A.me()
    if not p then return end
    if working and vh.ticks() - working > 60000 then working = false end
    local far = math.max(40, math.min(200, tonumber(cfg().decor_far) or 80))
    if stand and (flat(p, stand.h) > far + 25 or not A.byKey(stand.k) or not D.has(stand.k) and not D.over[stand.k]) then D.clear() end
    if stand then return end
    local best, got = far, nil
    for _, h in ipairs(H.all()) do
      local k = H.keyOf(h)
      if flat(p, h) < best and (D.has(k) or D.over[k]) and #D.live(k) > 0 then best, got = flat(p, h), h end
    end
    if got and not D.ready then return D.need() end
    if got then stand = {k = H.keyOf(got), h = got, made = {}} end
  end
  function D.stand(h)                              -- now, for the editor
    local k = H.keyOf(h)
    if stand and stand.k ~= k then D.clear() end
    if not stand then stand = {k = k, h = h, made = {}} end
  end
  function D.standing() local c = 0 if stand then for _ in pairs(stand.made) do c = c + 1 end end return c, stand and stand.k end
  D.tick = D.look
  D.postpone = D.look
  vh.every(150, D.work)
  vh.on("player_spawned", function() D.clear() records = {} end)      -- a load: the store may be another one. A death, another character: the same home once more
  vh.on_stop(function() if stand then for _, m in pairs(stand.made) do vh.delete(m.e) end end end)
  return D
end
