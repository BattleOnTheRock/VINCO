-- Placing furniture yourself: a camera at your home, a list, a thing in front of you, one step after the other and back again. Part of
-- parts/home (estate.lua loads it and shares the table A; the rules are in decor.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   begins    only when you ask for it. You stand still, time goes on, the keys do not reach the game: the menu's own lent camera does that
--             (vh.hold_camera) and gives everything back half a second after this file stopped asking
--   ends      Enter, Esc or Backspace, always; and by itself when you are hurt, wanted, called into a mission, on the phone, or a load comes.
--             What stands then stays. The camera goes back when the key is up, so that the game does not hear it
--   hand      the thing you are placing: new, from the stock, or one that stood there. It follows the pointer and is see-through
--   steps     what changed in each thing, before and after; money is never moved by a step, it is reckoned from what is there at the end
--   rays      one for the pointer in each picture. Only when the thing moved: one for the wall behind it or the floor under it, and one of
--             four that look whether it stands in a wall
-- Nothing of this was seen in the game yet.
return function(vh, A)
  local H, D, F = A.H, A.decor, {}
  if not D then return F end
  local n, money, say, short = vh.native, A.money, A.say, A.short
  local STEPS, GRIDS, ANGLES = 100, {0, 0.05, 0.10, 0.25}, {0, 5, 15, 45, 90}
  F.STEPS = STEPS
  local ESC, BACK, ENTER, CTRL, LEFT, RIGHT = 0x1B, 0x08, 0x0D, 0x11, 0x01, 0x02
  local PAD = {A = 0xC3, B = 0xC4, X = 0xC5, Y = 0xC6, RB = 0xC7, LB = 0xC8, UP = 0xCB, DOWN = 0xCC, LEFT = 0xCD, RIGHT = 0xCE, MENU = 0xCF, VIEW = 0xD0, LS = 0xD1, RS = 0xD2}
  local s                                          -- the session: {k, h, all, next, steps, at, hand, …}
  local screen
  local set = vh.store.get("cfg.decor", {})        -- your choices: a setting, so no load changes them
  if type(set) ~= "table" then set = {} end
  set.grid = GRIDS[set.grid] and set.grid or 1
  set.angle = ANGLES[set.angle] and set.angle or 3
  for _, k in ipairs({"wall", "edge", "hold", "help"}) do if type(set[k]) ~= "boolean" then set[k] = true end end
  for _, k in ipairs({"fav", "last"}) do
    local t = type(set[k]) == "table" and set[k] or {}
    for i = #t, 1, -1 do if type(t[i]) ~= "string" then table.remove(t, i) end end
    set[k] = t
  end
  if type(set.face) ~= "table" then set.face = {} end      -- piece -> quarters: which side you put to the wall
  F.set = set
  function D.quarters(id) return tonumber(set.face[id]) or 0 end
  local function saveSet() vh.store.set("cfg.decor", set) end
  function F.session() return s end
  function D.editing() return s ~= nil end
  local function copy(t) if not t then return end local c = {} for k, v in pairs(t) do c[k] = v end return c end
  local function size(p)
    local e = D.box(p)
    local w, d, h = e.x1 - e.x0, e.y1 - e.y0, e.z1 - e.z0
    if vh.has("units") and vh.units() == "imperial" then return string.format("%.0f x %.0f x %.0f in", w * 39.37, d * 39.37, h * 39.37) end
    return string.format("%.2f x %.2f x %.2f m", w, d, h)
  end

  -- ---------------------------------------------------------------- the book of a session: no call of the game in here
  function F.book(r)                               -- from a record: every thing by its number. lies: nil in the home, "stock", "sold"
    local b = {all = {}, next = r.next, credit = r.credit, steps = {}, at = 0, due = {}, paid = {}}      -- due: number -> what is not paid; paid: what was, meanwhile
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do if not t.p then b.due[t.n] = t.c end end end
    for _, t in ipairs(r.things) do b.all[t.n] = copy(t) end
    for _, t in ipairs(r.stock) do local c = copy(t) c.lies = "stock" b.all[t.n] = c end
    return b
  end
  function F.sync(b, r)                            -- a booking that came late: the copies and the steps do not know of it, so it is kept beside them
    for _, what in ipairs({"things", "stock"}) do for _, t in ipairs(r[what]) do if t.p and b.due[t.n] then b.paid[t.n], b.due[t.n] = b.due[t.n], nil end end end
    b.credit, b.sum = r.credit, nil
  end
  function D.booked(k) if s and s.k == k then F.sync(s, D.of(k)) s.locked = D.open(k) end end
  function F.list(b, lies)                         -- in the order they came
    local list = {}
    for _, t in pairs(b.all) do if t.lies == lies then list[#list + 1] = t end end
    table.sort(list, function(x, y) return x.n < y.n end)
    return list
  end
  function F.count(b) if not b.count then b.count = #F.list(b) end return b.count end
  function F.bill(b)                               -- to pay at the end; below 0: for you. Asked in every picture: reckoned once a step
    if b.sum then return b.sum end
    local sum = -b.credit
    for _, t in pairs(b.all) do
      if t.lies == "sold" then sum = sum - D.back(t) elseif not t.p and not b.paid[t.n] then sum = sum + t.c end
    end
    for i, c in pairs(b.paid) do if not b.all[i] then sum = sum - c end end      -- taken back as not paid, and then it was
    b.sum = sum
    return sum
  end
  local function lay(b) b.sum, b.count = nil, nil if s == b then D.over[b.k] = F.list(b) s.fresh = nil end end      -- the world follows the list
  function F.step(b, text, changes)                -- changes {{n, after}}: done now, and written down
    local step = {text = text}
    for i, c in ipairs(changes) do
      step[i] = {c[1], copy(b.all[c[1]]), copy(c[2])}
      b.all[c[1]] = copy(c[2])
    end
    for i = #b.steps, b.at + 1, -1 do b.steps[i] = nil end
    b.steps[#b.steps + 1] = step
    if #b.steps > STEPS then table.remove(b.steps, 1) b.long = true end      -- the first one cannot be undone any more
    b.at = #b.steps
    lay(b)
  end
  function F.undo(b)                               -- -> what was undone
    local step = b.steps[b.at]
    if not step then return end
    for i = #step, 1, -1 do b.all[step[i][1]] = copy(step[i][2]) end
    b.at = b.at - 1
    lay(b)
    return step.text
  end
  function F.redo(b)
    local step = b.steps[b.at + 1]
    if not step then return end
    for _, c in ipairs(step) do b.all[c[1]] = copy(c[3]) end
    b.at = b.at + 1
    lay(b)
    return step.text
  end
  function F.away(b, i, sell)                      -- what a thing becomes when it goes -> after, why not
    local t = copy(b.all[i])
    if not t or t.lies == "sold" then return nil, "It is not there any more" end
    if not t.p and not b.paid[i] then return nil end      -- not paid yet: as if it never came
    t.p = true
    if sell and b.locked then return nil, "Pay the open bill first" end
    t.lies = sell and "sold" or "stock"
    for _, k in ipairs({"x", "y", "z", "rx", "ry", "rz"}) do t[k] = nil end
    return t
  end
  function F.remove(b, i, sell)                    -- -> why not
    if not b.all[i] then return "It is not there any more" end
    local after, why = F.away(b, i, sell)
    if why then return why end
    F.step(b, sell and "Sold" or "Put away", {{i, after}})
  end
  function F.empty(b)                              -- everything down, into the stock
    local list = {}
    for _, t in ipairs(F.list(b)) do list[#list + 1] = {t.n, (F.away(b, t.n))} end
    if #list > 0 then F.step(b, "Everything put away", list) end
    return #list
  end
  function F.can(b, id, new)                       -- may one more of these come? -> why not
    if F.count(b) >= D.MOST then return D.MOST .. " things are the most in one home" end
    if new and D.cost(id) > 0 then
      if b.locked then return "Pay the open bill first" end
      if F.bill(b) + D.cost(id) > A.have() then return "Not enough money" end
    end
  end
  function F.changed(b) return b.at > 0 or b.long == true end
  function F.finish(b, k)                          -- the book becomes the record; the booking is D.settleUp
    local r = D.of(k)
    if not F.changed(b) then return end
    F.sync(b, r)
    D.remember(k)
    r.things, r.stock, r.next = F.list(b), F.list(b, "stock"), b.next
    for _, t in ipairs(F.list(b, "sold")) do D.sell(r, t) end
    for i, c in pairs(b.paid) do if b.all[i] then b.all[i].p = true else D.sell(r, {n = i}, c) end end
    for _, t in ipairs(r.stock) do t.lies = nil end
    D.keep(k)
  end

  -- ---------------------------------------------------------------- beginning and ending
  function F.why(h)                                -- why it cannot begin; nil: it can
    if s then return "You are furnishing already" end
    if D.ready and #D.pieces == 0 then return "The list of furniture is missing" end
    if not (vh.has("hold_camera") and vh.has("ray") and vh.has("spawn_object") and vh.has("screen")) then return "This needs a newer VINCØ" end
    if D.locked() then return D.LOCKED end
    if D.inFlat() then return D.FLAT end
    local ped, p = A.me()
    if not ped then return "Not just now" end
    if not h then return "You are not at a home of yours" end
    if select(2, D.near(p)) ~= H.keyOf(h) then return "Go there first" end
    if n("PED::IS_PED_ON_FOOT", ped) ~= true then return "On foot only" end
    if D.of(H.keyOf(h)).wait then return "One moment, the bank is busy" end
    if A.decor_share and A.decor_share.trial() then return "Decide about the furnishing you try first" end
    return A.S.whyNot()
  end
  local function open(h, ped, p)
    local k = H.keyOf(h)
    s = F.book(D.of(k))
    s.k, s.h, s.area, s.locked, s.since = k, h, D.area(h), D.open(k), vh.ticks()
    s.health = n("ENTITY::GET_ENTITY_HEALTH", ped)
    s.down, s.held, s.turn = {}, {}, n("ENTITY::GET_ENTITY_HEADING", ped) or 0
    s.quiet = true                                 -- the key that began it is still down
    s.cam = {x = p.x, y = p.y, z = p.z + 0.7, pitch = -0.2, yaw = s.turn, lens = 55, middle = {x = s.area.x, y = s.area.y, z = s.area.z}, reach = math.min(200, s.area.r + 4), speed = 2.5}
    s.doors = {}
    for _, d in ipairs(vh.has("doors_near") and vh.doors_near(s.area.x, s.area.y, s.area.z, s.area.r) or {}) do if #s.doors < 60 then s.doors[#s.doors + 1] = {x = d.x, y = d.y, z = d.z} end end
    D.stand(h)
    lay(s)
    vh.log(string.format("home: furnishing %s: %d things, %d in the stock, %d doors, area %.0f m", k, #F.list(s), #F.list(s, "stock"), #s.doors, s.area.r))
  end
  function F.begin(h)                              -- -> why not. From the phone: as soon as it is put away
    local _, p = A.me()
    h = h or p and D.near(p)
    local why = F.why(h)
    if why then return why end
    if not H.phoneUp() and D.ready then return open(h, A.me()) end
    D.need()
    if H.phoneUp() then say("put your phone away and it begins") end
    vh.after(0, function()
      for _ = 1, 150 do
        vh.wait(100)
        if not H.phoneUp() and D.ready then
          local late = F.why(h)
          if late then return say(late) end
          return open(h, A.me())
        end
      end
    end)
  end
  local function see(e, on)                        -- see-through and without a body, or whole again
    if on then n("ENTITY::SET_ENTITY_ALPHA", e, 170, false) n("ENTITY::SET_ENTITY_COLLISION", e, false, false, false)
    else n("ENTITY::RESET_ENTITY_ALPHA", e) n("ENTITY::SET_ENTITY_COLLISION", e, true, false, false) end
  end
  local function drop()                            -- the hand is empty: a new thing is gone, an old one stands where it stood
    local o = s and s.hand
    if not o then return end
    s.hand, D.held = nil, nil
    if o.kind == "move" then
      if D.there(o.e) then see(o.e, false) D.put(s.h, o.e, s.all[o.n] or o) end
    elseif o.e then vh.delete(o.e) end
  end
  F.drop = drop
  function F.stop(why, quick)                      -- why: words for you, or nil. quick: nothing to wait for (the mod ends, a load)
    if not s or s.leaving then return end
    drop()
    local b = s
    if screen then vh.screen_close(screen) end
    if why ~= "load" then F.finish(b, b.k) end
    D.over[b.k] = nil
    if quick then s = nil vh.hold_camera(nil)
    else s.leaving, s.list = vh.ticks(), nil end
    if quick then return end
    local changed, open = F.changed(b), nil
    if changed then open = D.settleUp(b.k) end
    if why then say("furnishing ended - " .. why) end
    if open then say(short(b.h) .. " - the bill stays open: " .. open) elseif changed and not why then say(short(b.h) .. " - it stands") end
  end
  function D.ended(k) if s and s.k == k then drop() D.over[k] = nil s = nil vh.hold_camera(nil) end end      -- the home is gone
  vh.on("player_spawned", function(_, v)           -- a load: it is another save. After a death or a change of character what you placed still counts
    local same = type(v) == "table" and (v.why == "death" or v.why == "switch")
    if s and s.leaving then s = nil vh.hold_camera(nil) elseif s then F.stop(same and "off" or "load", true) end
  end)
  vh.on("menu_opened", function() if s then F.stop("the menu is open") end end)      -- its keys are not meant for a sofa
  vh.on_stop(function() if s and not s.leaving then F.stop("off", true) elseif s then vh.hold_camera(nil) end end)

  -- ---------------------------------------------------------------- the hand
  local function latest(id)
    for i = #set.last, 1, -1 do if set.last[i] == id then table.remove(set.last, i) end end
    table.insert(set.last, 1, id)
    while #set.last > 24 do table.remove(set.last) end
    saveSet()
  end
  local function hold(o)                           -- o {id, kind "new"|"stock"|"move", n, rz, rx, ry, lift}
    drop()
    local p = D.piece(o.id)
    if not p then return "It is not in the list any more" end
    o.p, o.rx, o.ry, o.rz, o.lift = p, o.rx or 0, o.ry or 0, o.rz or s.turn, o.lift or 0
    s.hand = o
    local at = s.eye or s.cam
    if o.kind == "move" then
      D.held, o.e = o.n, D.entity(s.k, o.n)
      if o.e then see(o.e, true) return end
      o.kind, D.held = "stock", nil                -- it does not stand yet: a new one of it, D.adopt takes the place of the old
    end
    vh.after(0, function()
      local e, no
      if s and s.hand == o then e, no = D.make(o.id, {x = at.x, y = at.y, z = at.z - 30}) end
      if not e then
        if s and s.hand == o then s.hand = nil say(p.name .. " - " .. (no == "off" and "experimental spawning is off" or no == "no" and "your game does not load it" or "there is no room for it just now")) end
        return
      end
      if not s or s.hand ~= o then return vh.delete(e) end
      o.e, o.seen = e, nil
      see(e, true)
    end)
  end
  function F.take(id)                              -- a new one, from the list
    local why = F.can(s, id, true)
    if why then return why end
    latest(id)
    if s.replace and s.all[s.replace] then return F.swap(s.replace, id) end
    return hold({id = id, kind = "new"})
  end
  function F.grab(i)                               -- one of yours: from the home or from the stock
    local t = s.all[i]
    if not t or t.lies == "sold" then return "It is not there any more" end
    if t.lies == "stock" then return F.can(s, t.id) or hold({id = t.id, kind = "stock", n = i}) end
    return hold({id = t.id, kind = "move", n = i, rx = t.rx, ry = t.ry, rz = t.rz})
  end
  function F.swap(i, id)                           -- another thing in the same place
    local t, p, was = s.all[i], D.piece(id), nil
    s.replace = nil
    was = t and D.piece(t.id)
    if not t or t.lies or not p then return "It is not there any more" end
    local a, b = D.around(D.box(p), t.rx, t.ry), was and D.around(D.box(was), t.rx, t.ry)
    local z = b and (p.hold == "wall" and t.z + (b.z0 + b.z1) / 2 - (a.z0 + a.z1) / 2 or p.hold == "ceiling" and t.z + b.z1 - a.z1 or t.z + b.z0 - a.z0) or t.z
    local m = b and D.middle(t, b) or t
    local c, sn, cx, cy = math.cos(t.rz), math.sin(t.rz), (a.x0 + a.x1) / 2, (a.y0 + a.y1) / 2
    local cost = D.cost(id)
    local new = {n = s.next, id = id, c = cost, p = cost == 0, x = D.mm(m.x - (c * cx - sn * cy)), y = D.mm(m.y - (sn * cx + c * cy)), z = D.mm(z), rx = t.rx, ry = t.ry, rz = t.rz}
    s.next = s.next + 1
    F.step(s, "Replaced", {{i, (F.away(s, i, not s.locked))}, {new.n, new}})
  end
  local function near(o)                           -- the others, for the edges
    local list = {}
    for _, t in ipairs(D.over[s.k] or {}) do
      local p = D.piece(t.id)
      if t.n ~= o.n and p and p.hold ~= "wall" and math.abs(t.x + s.h.x - o.hit.x) < 6 and math.abs(t.y + s.h.y - o.hit.y) < 6 then
        list[#list + 1] = {x = t.x + s.h.x, y = t.y + s.h.y, z = t.z + s.h.z, rz = t.rz, e = D.around(D.box(p), t.rx, t.ry)}
      end
    end
    return list
  end
  function F.blocks(e, t, doors)                   -- within a metre of a door? Flat things and things high up do not count
    if e.z1 - e.z0 < 0.06 then return false end
    local c, sn = math.cos(t.rz), math.sin(t.rz)
    for _, d in ipairs(doors) do
      local dx, dy = d.x - t.x, d.y - t.y
      local x, y = dx * c + dy * sn, -dx * sn + dy * c
      local ox, oy = math.max(e.x0 - x, 0, x - e.x1), math.max(e.y0 - y, 0, y - e.y1)
      if ox * ox + oy * oy < 1 and t.z + e.z0 < d.z + 1.2 and t.z + e.z1 > d.z - 1.2 then return true end      -- a door's place is about its middle or its foot
    end
    return false
  end
  local function ray(a, b, e, what) return vh.ray(a, b, {ignore = e, what = what}) end
  local function aim(eye, way)                     -- where the thing in the hand goes, this picture
    local o = s.hand
    local hit = s.hit
    local floating = not hit
    hit = hit or {x = eye.x + way.x * 3, y = eye.y + way.y * 3, z = eye.z + way.z * 3, nx = 0, ny = 0, nz = 1}
    o.hit = hit
    local e = D.around(D.box(o.p), o.rx, o.ry)
    local key = string.format("%.2f %.2f %.2f %.1f %.3f %.3f %.3f %.3f %.3f", hit.x, hit.y, hit.z, hit.nz, o.rz, o.lift, o.rx, o.ry, D.backOf(o.p))
    if key ~= o.seen then                          -- it moved
      o.seen, o.behind, o.below = key, nil, nil
      local back = D.backOf(o.p)
      if D.isWall(hit) and (o.p.hold == "floor" or o.p.hold == "top") then
        local g = ray({x = hit.x + hit.nx * 0.15, y = hit.y + hit.ny * 0.15, z = hit.z}, {x = hit.x + hit.nx * 0.15, y = hit.y + hit.ny * 0.15, z = hit.z - 4}, o.e, "world+things")
        o.below = g and g.nz > 0.7 and g or nil
      elseif set.wall and not floating and o.p.hold == "floor" and hit.nz > 0.7 then
        local a, deep = o.rz + back, D.deep(e, back)
        local from, far = {x = hit.x, y = hit.y, z = hit.z + math.max(0.15, math.min(1, (e.z1 - e.z0) / 2))}, deep + 0.35
        o.behind = ray(from, {x = from.x - math.sin(a) * far, y = from.y + math.cos(a) * far, z = from.z}, o.e, "world")
      end
      local t, why, on = D.settle(e, o.p.hold, hit, {yaw = o.rz, lift = o.lift, back = back, hold = set.hold, wall = set.wall, edge = set.edge, grid = GRIDS[set.grid],
        zero = s.h, behind = o.behind, below = o.below, near = set.edge and near(o) or nil})
      o.t, o.no, o.on, o.box = t, floating and set.hold and "Nothing to stand on" or why, on, e
      o.sides, o.stuck = 1, false
      if o.e then D.put({x = 0, y = 0, z = 0}, o.e, {x = t.x, y = t.y, z = t.z, rx = o.rx, ry = o.ry, rz = t.rz}) end
    elseif o.sides <= 4 then                       -- it rests: is it in a wall? One side a picture
      local m = D.middle(o.t, e)
      local dx, dy = ({(e.x1 - e.x0) / 2 - 0.03, 0, 0.03 - (e.x1 - e.x0) / 2, 0})[o.sides], ({0, (e.y1 - e.y0) / 2 - 0.03, 0, 0.03 - (e.y1 - e.y0) / 2})[o.sides]
      if math.abs(dx) + math.abs(dy) > 0.06 then
        local c, sn = math.cos(o.t.rz), math.sin(o.t.rz)
        o.stuck = o.stuck or ray(m, {x = m.x + c * dx - sn * dy, y = m.y + sn * dx + c * dy, z = m.z}, o.e, "world") ~= nil
      end
      o.sides = o.sides + 1
    end
    local m = D.middle(o.t, e)
    o.far = not D.inside(s.h, m)
    o.why = o.kind ~= "move" and F.can(s, o.id, o.kind == "new") or o.far and "Too far from your home" or o.no or F.blocks(e, o.t, s.doors) and "It is in the way of a door"
      or o.p.hold ~= "wall" and o.stuck and "It is in a wall" or nil
  end
  function F.place()                               -- put it down -> why not
    local o = s.hand
    if not o or not o.t then return end
    if o.far and o.kind == "move" then drop() return "Outside your home: it is back where it was" end
    if o.why then return o.why end
    if not o.e then return end
    if o.sides <= 4 then s.want = true return end      -- in a moment, when all four sides were looked at
    local t = {id = o.id, x = D.mm(o.t.x - s.h.x), y = D.mm(o.t.y - s.h.y), z = D.mm(o.t.z - s.h.z), rx = o.rx, ry = o.ry, rz = o.t.rz}
    local old = o.n and s.all[o.n]
    t.n = o.n or s.next
    if old then t.c, t.p = old.c, old.p else t.c = D.cost(o.id) t.p = t.c == 0 s.next = s.next + 1 end
    see(o.e, false)
    D.put(s.h, o.e, t)
    s.hand, D.held = nil, nil
    if o.kind ~= "move" then D.adopt(s.k, t.n, o.e, t) end
    s.turn = o.kind == "new" and o.rz or s.turn
    F.step(s, o.kind == "move" and "Moved" or "Placed", {{t.n, t}})
    if o.kind == "new" and not F.can(s, o.id, true) then hold({id = o.id, kind = "new", rx = o.rx, ry = o.ry, rz = o.rz, lift = o.lift}) end      -- and another one
  end
  function F.turnBy(o, dir, fine)
    local step = ANGLES[set.angle]
    if fine then o.rz = D.half(o.rz + dir * math.rad(1))
    elseif step == 0 then o.rz = D.half(o.rz + dir * math.rad(2))
    else o.rz = D.step(o.rz + dir * math.rad(step), math.rad(step)) end
  end

  -- ---------------------------------------------------------------- the list
  local PAGE = 40
  local function rowOf(p)
    local why = D.broken(p.id) and "Your game does not load it" or F.can(s, p.id, true)
    local cost = D.cost(p.id)
    return {text = p.name, sub = size(p), picture = p.key, price = cost > 0 and cost or "free", lock = why, on = not why and function()
      local no = F.take(p.id)
      if no then return false, no end
      vh.screen_close(screen)
    end or nil}
  end
  local found = {}                                 -- the last search or group, for the page is asked once a second
  function F.find(words)                           -- every word somewhere in the name or the group
    local list = {}
    words = words:lower()
    if found.words == words and found.from == D.pieces then return found.list end
    for _, p in ipairs(D.pieces) do
      local where, all = (p.name .. " " .. p.group):lower(), true
      for w in words:gmatch("%S+") do all = all and where:find(w, 1, true) ~= nil end
      if all then list[#list + 1] = p end
    end
    found = {words = words, from = D.pieces, list = list}
    return list
  end
  local function choices(page)                     -- how things are caught
    local function switch(text, k, sub) page[#page + 1] = {text = text, sub = sub, right = set[k] and "on" or "off", tone = set[k] and "good" or "quiet", on = function() set[k] = not set[k] saveSet() if s.hand then s.hand.seen = nil end end} end
    page[#page + 1] = {text = "Grid", sub = "Places go in steps", right = GRIDS[set.grid] == 0 and "off" or string.format("%.0f cm", GRIDS[set.grid] * 100), on = function() set.grid = set.grid % #GRIDS + 1 saveSet() if s.hand then s.hand.seen = nil end end}
    page[#page + 1] = {text = "Angle", sub = "Each press turns it by", right = ANGLES[set.angle] == 0 and "free" or ANGLES[set.angle] .. "°", on = function() set.angle = set.angle % #ANGLES + 1 saveSet() end}
    switch("Back to the wall", "wall", "Turns to a wall that is near, and stands against it")
    switch("Edge to edge", "edge", "Beside furniture that stands the same way")
    switch("Only where it holds", "hold", "Off: anywhere, also in the air")
    switch("Show the keys", "help")
  end
  local function view(path)
    if not s then return {title = "Furniture"} end
    local bill = F.bill(s)
    local page = {title = "Furniture", sub = #F.list(s) .. " of " .. D.MOST .. " things", right = bill < 0 and "+" .. money(-bill) or money(bill), groups = {}}
    local groups = {{"last", "Recently used"}, {"fav", "Favourites"}, {"mine", "My pieces"}, {"find", "Search"}, {"how", "Snapping"}}
    for i, g in ipairs(D.GROUPS) do groups[#groups + 1] = {"g" .. i, g} end
    local where, at = path:match("^(%w+)/(%d+)$")
    where, at = where or path, tonumber(at) or 1
    if where == "" then where = #set.last > 0 and "last" or "g1" end
    for i, g in ipairs(groups) do page.groups[i] = {id = g[1], text = g[2], open = g[1], on = g[1] == where} end
    local function many(list, empty)
      local pages = math.max(1, math.ceil(#list / PAGE))
      at = math.min(at, pages)
      if at > 1 then page[#page + 1] = {text = "Back", sub = "Page " .. at - 1 .. " of " .. pages, open = where .. "/" .. at - 1, tone = "quiet"} end
      for i = (at - 1) * PAGE + 1, math.min(#list, at * PAGE) do page[#page + 1] = list[i][1] and list[i] or rowOf(list[i]) end
      if at < pages then page[#page + 1] = {text = "More", sub = "Page " .. at + 1 .. " of " .. pages, open = where .. "/" .. at + 1} end
      if #list == 0 then page.empty = {text = empty} page[#page + 1] = {kind = "text", text = empty} end
    end
    if where == "last" or where == "fav" then
      local list = {}
      for _, id in ipairs(set[where]) do if D.piece(id) then list[#list + 1] = D.piece(id) end end
      many(list, where == "fav" and "Nothing yet. Press T with a thing in front of you" or "Nothing yet")
    elseif where == "mine" then
      page[#page + 1] = {text = "Take everything down", sub = "Into your stock, what is not paid goes back", tone = "warn", confirm = "Take all " .. #F.list(s) .. " things down?", on = function() if F.empty(s) == 0 then return false, "Nothing stands here yet" end end}
      if s.locked then page[#page + 1] = {kind = "text", text = "The bill is open: until it is paid nothing new comes and nothing paid is sold.", tone = "warn"} end
      local list = {}
      for _, lies in ipairs({"home", "stock"}) do
        for _, t in ipairs(F.list(s, lies == "stock" and "stock" or nil)) do
          local p = D.piece(t.id)
          list[#list + 1] = {true, text = p and p.name or t.id, sub = not p and "Not in the list any more" or D.broken(t.id) and "Your game does not load it" or lies == "stock" and "In your stock" or "In the home", picture = p and p.key or nil, on = function()
            local why = F.grab(t.n)
            if why then return false, why end
            vh.screen_close(screen)
          end}
        end
      end
      many(list, "Nothing yet")
      for _, x in ipairs(list) do x[1] = nil end
    elseif where == "find" then
      page[#page + 1] = {kind = "input", text = "Search", sub = "Such as lamp, or green sofa", value = s.words or "", max = 40, on = function(t) s.words = t vh.screen_refresh(screen) end}
      if (s.words or "") ~= "" then many(F.find(s.words), "Nothing with these words") end
    elseif where == "how" then choices(page)
    else
      local g, list = D.GROUPS[tonumber(where:match("^g(%d+)$"))], {}
      for _, p in ipairs(D.pieces) do if p.group == g then list[#list + 1] = p end end
      many(list, "Nothing here right now")
    end
    return page
  end
  local function list(path)
    screen = screen or vh.screen{id = "decor", name = "Furniture", look = "mirror", window = "card", icon = "home", view = view, on_close = function()
      if s then s.list, s.quiet, s.replace = nil, true, nil end
    end}
    if not screen then return "The list does not open" end
    local ok, why = vh.screen_open(screen, path or "")
    if ok == false then return tostring(why or "The list does not open just now") end
    s.list = true
  end
  F.openList = list

  -- ---------------------------------------------------------------- every picture
  local USED = {ESC, BACK, ENTER, LEFT, RIGHT, 0x2E, 0x45, 0x52, 0x46, 0x43, 0x47, 0x48, 0x54, 0x56, 0x58, 0x59, 0x5A, 0x21, 0x22, 0x24, 0x25, 0x26, 0x27, 0x28}
  for _, c in pairs(PAD) do USED[#USED + 1] = c end
  local function keys(now)                         -- what is down now, what was pressed, what repeats
    local any = false
    for _, c in ipairs(USED) do
      local on = vh.key_down(c) == true
      any = any or on
      if s.quiet then on = false end
      if on and not s.down[c] then s.down[c], s.held[c] = now, now + 350
      elseif not on then s.down[c], s.held[c] = nil, nil end
    end
    if s.quiet and not any then s.quiet = false end
  end
  local function pressed(now, ...) for _, c in ipairs({...}) do if s.down[c] == now then return true end end return false end
  local function again(now, c)                     -- pressed, and again and again while it is held
    if s.down[c] == now then return true end
    if s.held[c] and now >= s.held[c] then s.held[c] = now + 60 return true end
    return false
  end
  local function moving(now, fine, pad)            -- turn, lift, tilt
    local o = s.hand
    local tilt, lift = math.rad(fine and 1 or 5), fine and 0.01 or 0.05
    if again(now, 0x45) or again(now, PAD.LB) then F.turnBy(o, 1, fine) end
    if again(now, 0x52) or again(now, PAD.RB) then F.turnBy(o, -1, fine) end
    if again(now, 0x21) or not pad and again(now, PAD.UP) then o.lift = math.min(3, o.lift + lift) end
    if again(now, 0x22) or not pad and again(now, PAD.DOWN) then o.lift = math.max(-1, o.lift - lift) end
    if again(now, 0x26) or pad and again(now, PAD.UP) then o.rx = D.half(o.rx - tilt) end
    if again(now, 0x28) or pad and again(now, PAD.DOWN) then o.rx = D.half(o.rx + tilt) end
    if again(now, 0x25) or pad and again(now, PAD.LEFT) then o.ry = D.half(o.ry - tilt) end
    if again(now, 0x27) or pad and again(now, PAD.RIGHT) then o.ry = D.half(o.ry + tilt) end
    if pressed(now, 0x24) then o.rx, o.ry, o.lift = 0, 0, 0 end
    if pressed(now, 0x58, PAD.LS) then             -- another side to the wall, and it stays that way for this piece
      set.face[o.id] = ((tonumber(set.face[o.id]) or 0) + 1) % 4
      if set.face[o.id] == 0 then set.face[o.id] = nil end
      o.rz = D.half(o.rz - math.pi / 2)
      saveSet()
    end
  end
  local function favour(id)
    for i, v in ipairs(set.fav) do if v == id then table.remove(set.fav, i) saveSet() return say("no favourite any more") end end
    set.fav[#set.fav + 1] = id
    if #set.fav > 120 then table.remove(set.fav, 1) end
    saveSet()
    say("one of your favourites now")
  end
  local function act(now)                          -- the keys of this picture -> true: it is over
    if pressed(now, ESC, BACK, ENTER, PAD.MENU) or pressed(now, PAD.B) and not s.hand then F.stop() return true end
    local ctrl, pad = vh.key_down(CTRL) == true, vh.key_down(PAD.VIEW) == true
    local why
    if ctrl and pressed(now, 0x5A) or not pad and pressed(now, PAD.LEFT) then drop() local t = F.undo(s) s.said = {t and "Undone: " .. t or "Nothing to undo", now} return end
    if ctrl and pressed(now, 0x59) or not pad and pressed(now, PAD.RIGHT) then drop() local t = F.redo(s) s.said = {t and "Again: " .. t or "Nothing to do again", now} return end
    if pressed(now, 0x48) then set.help = not set.help saveSet() end
    if s.hand then
      if pressed(now, RIGHT, PAD.B) then drop()
      elseif pressed(now, LEFT, PAD.A) or s.want then s.want = nil why = F.place()
      elseif pressed(now, 0x54) then favour(s.hand.id)
      elseif pressed(now, 0x2E, PAD.Y) then
        local o = s.hand
        drop()
        if o.kind == "move" then why = F.remove(s, o.n, true) end
      else moving(now, ctrl or pad, pad) end
    elseif s.on and s.all[s.on] then
      local t = s.all[s.on]
      if pressed(now, LEFT, PAD.A) then why = F.grab(s.on)
      elseif pressed(now, 0x2E, PAD.Y) then why = F.remove(s, s.on, true)
      elseif pressed(now, 0x47) then why = F.remove(s, s.on, false)
      elseif pressed(now, 0x43, PAD.RS) and not ctrl then why = F.can(s, t.id, true) or hold({id = t.id, kind = "new", rx = t.rx, ry = t.ry, rz = t.rz})
      elseif pressed(now, 0x54) then favour(t.id)
      elseif pressed(now, 0x56) then s.replace = s.on why = list() if why then s.replace = nil end end
    end
    if pressed(now, 0x46, PAD.X) then why = list() end
    if why then s.said = {why, now} end
  end
  function F.edge(ped)                             -- a disturbance ends it -> why
    if vh.has("mission") and vh.mission() == true then return "a mission begins" end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) ~= 0 then return "the police are after you" end
    local health = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0
    if health < (s.health or 0) - 0.5 or not A.S.alive(ped) then return "you are hurt" end
    s.health = health
    if H.phoneUp() then return "your phone" end
    if D.inFlat() then return "you are somewhere else" end
  end
  local function catch(eye, way)                   -- which of yours the pointer means
    if not s.fresh then
      s.fresh = {}
      for _, t in ipairs(D.over[s.k] or {}) do
        local p = D.piece(t.id)
        if p then
          local e = D.around(D.box(p), t.rx, t.ry)
          s.fresh[#s.fresh + 1] = {n = t.n, m = D.middle({x = t.x + s.h.x, y = t.y + s.h.y, z = t.z + s.h.z, rz = t.rz}, e), r = math.min(1.2, math.max(e.x1 - e.x0, e.y1 - e.y0, e.z1 - e.z0) / 2)}
        end
      end
    end
    local direct = s.hit and D.number(s.k, s.hit.entity)
    s.on = D.pick(s.fresh, eye, way, s.hit and s.hit.far, direct ~= nil) or direct
  end
  local function frame(t, colour)                  -- a frame around a thing, wherever it is on the screen
    local x0, y0, x1, y1 = 2, 2, -1, -1
    for _, c in ipairs(D.corners(t.at, t.e)) do
      local x, y = vh.world_to_screen(c.x, c.y, c.z)
      if not x then return end
      x0, y0, x1, y1 = math.min(x0, x), math.min(y0, y), math.max(x1, x), math.max(y1, y)
    end
    x0, y0, x1, y1 = math.max(0, x0), math.max(0, y0), math.min(1, x1), math.min(1, y1)
    if x1 <= x0 or y1 <= y0 then return end
    vh.draw_rect(x0, y0, x1 - x0, 0.002, colour) vh.draw_rect(x0, y1 - 0.002, x1 - x0, 0.002, colour)
    vh.draw_rect(x0, y0, 0.0012, y1 - y0, colour) vh.draw_rect(x1 - 0.0012, y0, 0.0012, y1 - y0, colour)
  end
  local HELP = {{"F", "Furniture"}, {"Mouse left", "Take, put down"}, {"Mouse right", "Let go"}, {"E, R", "Turn"}, {"X", "Another side to the wall"}, {"Page Up, Page Down", "Higher, lower"}, {"Arrows", "Tilt"}, {"Home", "Straight again"}, {"Ctrl", "In small steps"},
    {"C", "Another one"}, {"V", "Replace"}, {"G", "Into the stock"}, {"Delete", "Sell"}, {"T", "Favourite"}, {"Ctrl+Z, Ctrl+Y", "Undo, again"}, {"H", "Hide the keys"}, {"Enter", "Done"}}
  local function draw(now)
    local tr = vh.translate
    vh.draw_as("warning")
    vh.draw_rect(0.4985, 0.4975, 0.003, 0.005, 0xFFFFFFC0)
    local o = s.hand
    local t = not o and s.on and s.all[s.on]
    local p = o and o.p or t and D.piece(t.id)
    vh.draw_rect(0.33, 0.865, 0.34, 0.10, 0x101418C8)
    if o and o.t and o.box then frame({at = o.t, e = o.box}, o.why and 0xFF6B5EFF or 0x6FE08CFF)
    elseif t and p then frame({at = {x = t.x + s.h.x, y = t.y + s.h.y, z = t.z + s.h.z, rz = t.rz}, e = D.around(D.box(p), t.rx, t.ry)}, 0xFFFFFFE0) end
    if p then
      vh.draw_text(tr(p.name), 0.5, 0.874, 0.021, 0xF2F2F7FF, 1)
      local cost = o and o.kind == "new" and D.cost(o.id) or nil
      vh.draw_text(size(p) .. (cost and "  ·  " .. (cost > 0 and money(cost) or tr("free")) or ""), 0.5, 0.900, 0.015, 0xB8BEC9FF, 1)
    else vh.draw_text(tr("Look at a thing of yours, or open the list with F"), 0.5, 0.884, 0.018, 0xF2F2F7FF, 1) end
    local line, colour
    if s.said and now - s.said[2] < 2500 then line, colour = s.said[1], 0xFFD27AFF
    elseif o and not o.e then line, colour = "One moment", 0xB8BEC9FF
    elseif o then line, colour = o.why and tr("Not here") .. ": " .. tr(o.why) or tr("It fits") .. (o.on == "wall" and ", " .. tr("at the wall") or o.on == "edge" and ", " .. tr("edge to edge") or ""), o.why and 0xFF6B5EFF or 0x6FE08CFF end
    if line then vh.draw_text(tr(line), 0.5, 0.920, 0.017, colour, 1) end
    local bill = F.bill(s)
    vh.draw_text(F.count(s) .. " / " .. D.MOST .. "  ·  " .. (bill < 0 and "+" .. money(-bill) or money(bill)), 0.5, 0.943, 0.014, F.count(s) >= D.MOST and 0xFFD27AFF or 0xB8BEC9FF, 1)
    if set.help then
      vh.draw_rect(0.015, 0.30, 0.192, 0.026 * #HELP + 0.016, 0x101418B0)  -- "Rückgängig, wiederholen" is the longest
      for i, l in ipairs(HELP) do vh.draw_text(l[1], 0.022, 0.282 + 0.026 * i, 0.014, 0x8FF0D0FF, 0) vh.draw_text(tr(l[2]), 0.105, 0.282 + 0.026 * i, 0.014, 0xF2F2F7FF, 0) end
    end
  end
  function F.picture()                             -- one picture of the session
    if not s then return end
    local now = vh.ticks()
    if s.leaving then                              -- the game must not hear the key that ended it
      local any = now - s.leaving < 1000 and (vh.key_down(ESC) or vh.key_down(BACK) or vh.key_down(ENTER) or vh.key_down(PAD.B) or vh.key_down(PAD.MENU))
      if any then s.cam.move, s.cam.turn = false, false if vh.hold_camera(s.cam, 200) then return end end
      s = nil
      vh.hold_camera(nil)
      return
    end
    local ped = A.me()
    if not ped then return F.stop("not just now") end
    local why = F.edge(ped)
    if why then return F.stop(why) end
    s.cam.move, s.cam.turn = not s.list, not s.list
    local c, no = vh.hold_camera(s.cam, 500)
    if not c then return F.stop(tostring(no or "the camera is not free")) end
    if not c.shown then if now - s.since > 4000 and not s.shown then F.stop("the camera does not come") end return end
    s.shown, s.eye = true, {x = c.x, y = c.y, z = c.z}
    s.cam.x, s.cam.y, s.cam.z, s.cam.pitch, s.cam.yaw, s.cam.lens = c.x, c.y, c.z, c.pitch, c.yaw, c.lens      -- should it have to begin again (the game hung), then here
    if s.list then return end
    keys(now)
    if act(now) or not s or s.leaving or s.list then return end
    local cp = math.cos(c.pitch)
    local way = {x = -math.sin(c.yaw) * cp, y = math.cos(c.yaw) * cp, z = math.sin(c.pitch)}
    s.hit = ray(s.eye, {x = c.x + way.x * 25, y = c.y + way.y * 25, z = c.z + way.z * 25}, s.hand and s.hand.e, "world+things")
    if s.hand then aim(s.eye, way) else catch(s.eye, way) end
    if vh.has("draw_rect") and vh.has("world_to_screen") then draw(now) end
  end
  vh.on_frame(function() if s then F.picture() end end)
  return F
end
