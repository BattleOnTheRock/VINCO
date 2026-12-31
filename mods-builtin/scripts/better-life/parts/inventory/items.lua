-- What you carry and where it lies: the data behind the inventory, without a window and without the game. main.lua draws from it and tells it
-- what the game says; test.lua plays with it alone.
--   local I = load(vh.read_file("items.lua"), "=items")()(host)
--   host   {get(key), set(key, value), now() ms, minute() of the game's clock, take(hash, n), give(hash, n) -> ok, why, count(hash) -> n or nil,
--           tell(event, value), here() -> {x, y, z} or nil}
--
-- Three kinds of truth, so that nothing is ever counted twice:
--   game    goods and guns of the game. The game's own count is what is true; here stands only in which place each of them lies.
--   stock   what another part of Better Life keeps (a splint, loot). That part counts, and it does what is asked; here only the place.
--   own     a thing of ours the game does not know. This list is what is true.
-- An entry: {id = "a7", kind = "g:0x...", n = 2, at = "pockets:3", cond = 0-100, till = minute it spoils, from, bill, hot = stolen, lock = the mod it
-- belongs to}. Left out is no: cond without a value is "does not wear".
--
-- Out of the bag and back goes by a record (I.book), because the game answers up to twenty seconds later: written before the game is asked,
-- the count read again until it moved, and only then the thing appears on the other side. If the game stops in between, the count decides at
-- the next start. In doubt something is there twice; it is never gone.

return function(host)
  local I = {kinds = {}, moving = nil}
  local SMALL, MEDIUM, LONG = 1, 2, 3
  I.SMALL, I.MEDIUM, I.LONG = SMALL, MEDIUM, LONG
  I.PLACES = {
    pockets = {slots = 12, largest = SMALL},
    pack = {slots = 12, largest = MEDIUM},
    quick = {slots = 6, largest = LONG, wants = {"side", "long", "long", "melee", "", ""}},
  }
  I.WAIT, I.GIVE_UP = 20000, 120000                -- when the player is told that it takes long, and when the count is taken as it is
  I.SPOTS, I.LIES, I.REACH = 10, 1440, 4           -- places on the ground, minutes of the game a thing lies there, metres
  I.WHY = {full = "There is no free place left", size = "It is too large for this place", locked = "This belongs to a story or a job", mission = "Not during a mission",
           busy = "Wait a moment, it is still on its way", game = "The game did not let it go", gone = "It is not there any more", place = "It cannot go there", most = "No more of that kind fits in there"}
  local my                                         -- {next, list, seat}: of the one who is played
  local ground                                     -- {{id, kind, about the kind, n, x, y, z, slot, till}}: for both
  local holds, uses, changedAt = {}, {}, nil

  local function whole(n) n = math.tointeger(tonumber(n)) return n and n > 0 and n or nil end
  local function split(at)
    local p, i = tostring(at or ""):match("^(%l+):(%d+)$")
    i = whole(i)
    if p and i and i <= 240 and (I.PLACES[p] or p == "ground") then return p, i end
  end
  local function kindOf(e) return I.kinds[e.kind] or {} end
  local function room(e) return kindOf(e).room or 1 end
  local function changed(at) changedAt = changedAt or host.now(); I.where = at end
  local function save() host.set("inv", my) end

  -- ---------------------------------------------------------------- kinds
  -- {name, about, type (words under the name), tab, icon, picture, size, stack, room, fits, source, hash, group, story, most, ...}
  -- most = {pack = 1, pockets = 0}: at most so many of its GROUP there. A whole change of clothes is {tab = "clothes", group = "outfit", size = MEDIUM,
  -- room = 2, most = {pack = 1, pockets = 0, quick = 0}}, a cap or glasses SMALL, a jacket MEDIUM: no other rule is needed for them.
  function I.define(kind, t)
    if type(kind) ~= "string" or type(t) ~= "table" or type(t.name) ~= "string" then return nil, "place" end
    t.size, t.stack, t.room = t.size or SMALL, math.max(1, whole(t.stack) or 1), math.min(4, whole(t.room) or 1)
    t.source = t.source or "own"
    I.kinds[kind] = t
    return t
  end

  -- ---------------------------------------------------------------- what is kept
  function I.load()
    my = host.get("inv")
    if type(my) ~= "table" then my = {} end
    my.next, my.list, my.seat = whole(my.next) or 1, type(my.list) == "table" and my.list or {}, type(my.seat) == "table" and my.seat or {}
    local good, seen = {}, {}
    for _, e in ipairs(my.list) do                 -- a file somebody wrote into: only what makes sense
      if type(e) == "table" and type(e.id) == "string" and not seen[e.id] and type(e.kind) == "string" and whole(e.n) and split(e.at) then
        seen[e.id], good[#good + 1] = true, e
        my.next = math.max(my.next, (whole(e.id:match("^a(%d+)$")) or 0) + 1)
      end
    end
    my.list = good
    ground = host.get("inv_ground", true)
    local lies = {}
    for _, g in ipairs(type(ground) == "table" and ground or {}) do
      if type(g) == "table" and type(g.kind) == "string" and type(g.what) == "table" and type(g.what.name) == "string" and whole(g.n) and tonumber(g.x) and tonumber(g.y) and tonumber(g.z) then lies[#lies + 1] = g end
    end
    ground = lies
    for _, g in ipairs(ground) do if not I.kinds[g.kind] then I.define(g.kind, g.what) end end
    holds = {}
    changed("all")
  end
  local function saveGround() host.set("inv_ground", ground, true) end
  local function new(kind, n, at, o)
    local e = {id = "a" .. my.next, kind = kind, n = n, at = at}
    my.next = my.next + 1
    for _, k in ipairs({"cond", "till", "from", "bill", "hot", "lock"}) do if o and o[k] ~= nil then e[k] = o[k] end end
    my.list[#my.list + 1] = e
    return e
  end
  local function remove(e) for i, x in ipairs(my.list) do if x == e then table.remove(my.list, i) return end end end
  function I.entry(id) for _, e in ipairs(my.list) do if e.id == id then return e end end end
  function I.lying(id) for i, g in ipairs(ground) do if g.id == id then return g, i end end end
  function I.at(place, index)                      -- who lies there; a wide one lies on the places behind it as well
    for _, e in ipairs(my.list) do
      local p, i = split(e.at)
      if p == place and index >= i and index < i + room(e) then return e end
    end
  end

  -- ---------------------------------------------------------------- where a thing may lie
  function I.fits(kind, place, index, but)         -- nil: yes. Else the reason. BUT: the entry that is on its way
    local p, k = I.PLACES[place], I.kinds[kind] or {}
    if not p then return "place" end
    if (k.size or SMALL) > p.largest then return "size" end
    local want = p.wants and p.wants[index]
    if p.wants and not want then return "place" end
    if want and want ~= "" and k.fits ~= want then return "size" end
    if want == "" and ((k.size or SMALL) > MEDIUM or (k.room or 1) > 1) then return "size" end
    local most = k.most and k.most[place]
    if most then
      for _, e in ipairs(my.list) do if e ~= but and kindOf(e).group == k.group and e.at:match("^%l+") == place then most = most - e.n end end
      if most < 1 then return "most" end
    end
  end
  local function empty(place, index, wide, but)
    for i = index, index + wide - 1 do local e = I.at(place, i) if e and e ~= but then return false end end
    return true
  end
  -- Where a new one goes: to its last place, else to the first free one that takes it, else on top of what is in the backpack. What the game
  -- gives you always arrives; only putting in more yourself is refused then.
  function I.seat(kind, soft)
    local k = I.kinds[kind] or {}
    local wide = k.room or 1
    local p, i = split(my.seat[kind])
    if p and p ~= "ground" and i + wide - 1 <= I.PLACES[p].slots and not I.fits(kind, p, i) and empty(p, i, wide) then return p .. ":" .. i end
    for _, place in ipairs(k.fits and k.fits ~= "" and {"quick", "pockets", "pack"} or {"pockets", "pack"}) do
      for n = 1, I.PLACES[place].slots - wide + 1 do
        if not (place == "quick" and I.PLACES.quick.wants[n] == "") and not I.fits(kind, place, n) and empty(place, n, wide) then return place .. ":" .. n end
      end
    end
    if soft then return nil end
    local n = I.PLACES.pack.slots + 1
    while not empty("pack", n, wide) do n = n + 1 end
    return "pack:" .. n
  end
  local function same(a, b)                        -- may they lie on one pile?
    if a.kind ~= b.kind or (kindOf(a).stack or 1) < 2 or a.hot ~= b.hot or a.lock ~= b.lock or a.bill ~= b.bill then return false end
    if (a.cond == nil) ~= (b.cond == nil) or a.cond and math.abs(a.cond - b.cond) > 10 then return false end
    if (a.till == nil) ~= (b.till == nil) or a.till and math.abs(a.till - b.till) > 600 then return false end
    return true
  end
  I.same = same
  local function worse(a, b)                       -- the pile is as good as the worse of the two
    if a.cond then a.cond = math.min(a.cond, b.cond) end
    if a.till then a.till = math.min(a.till, b.till) end
  end
  local function pile(e)                           -- room for more of the same
    for _, x in ipairs(my.list) do if x ~= e and x.id ~= (I.moving and I.moving.id) and same(x, e) and x.n < kindOf(x).stack then return x end end
  end
  local function put(kind, n, o)                   -- N more of it: onto piles first, then to places of their own
    local last
    while n > 0 do
      local probe = {kind = kind, n = n, hot = o and o.hot, lock = o and o.lock, bill = o and o.bill, cond = o and o.cond, till = o and o.till}
      local on = pile(probe)
      local k = math.min(n, (I.kinds[kind].stack or 1) - (on and on.n or 0))
      if on then worse(on, probe) on.n = on.n + k last = on else last = new(kind, k, I.seat(kind), o) end
      n = n - k
    end
    return last
  end
  local function away(kind, n)                     -- N fewer of it: from the small piles first, and from a quick place last
    local mine = {}
    for _, e in ipairs(my.list) do if e.kind == kind then mine[#mine + 1] = e end end
    table.sort(mine, function(a, b)
      local qa, qb = a.at:sub(1, 5) == "quick", b.at:sub(1, 5) == "quick"
      if qa ~= qb then return qb end
      if a.n ~= b.n then return a.n < b.n end
      return a.id > b.id
    end)
    for _, e in ipairs(mine) do
      local k = math.min(n, e.n)
      e.n, n = e.n - k, n - k
      if e.n < 1 then my.seat[kind] = e.at remove(e) end
      if n < 1 then return end
    end
  end

  -- ---------------------------------------------------------------- what the game and the other parts say
  function I.count(kind, place)
    local n = 0
    for _, e in ipairs(my.list) do if e.kind == kind and (not place or e.at:match("^%l+") == place) then n = n + e.n end end
    return n
  end
  -- SOURCE says how many it has: counts = {[kind] = n}, all of them. What is on its way just now is left alone. ONLY: just the kinds that begin so.
  function I.sync(source, counts, only)
    local moved, kinds = false, {}
    for _, e in ipairs(my.list) do kinds[e.kind] = true end
    for kind in pairs(counts) do kinds[kind] = true end
    local order = {}
    for kind in pairs(kinds) do
      local of = I.kinds[kind] and I.kinds[kind].source or kind:match("^[gw]:") and "game" or kind:match("^s:") and "stock" or "own"
      if of == source and (not only or kind:sub(1, #only) == only) then order[#order + 1] = kind end
    end
    table.sort(order, function(a, b)               -- the same order each time; a sidearm before a submachine gun, for the one place both want
      local x, y = I.kinds[a] or {}, I.kinds[b] or {}
      if (x.size or 1) ~= (y.size or 1) then return (x.size or 1) < (y.size or 1) end
      return a < b
    end)
    for _, kind in ipairs(order) do
      local is, has = counts[kind] or 0, I.count(kind)
      if is ~= has and not (I.moving and I.moving.kind == kind) then
        moved = true
        if is > has and I.kinds[kind] then put(kind, is - has) elseif is < has then away(kind, has - is) end
      end
    end
    if moved then
      local n = 0
      for _ in pairs(my.seat) do n = n + 1 end
      if n > 200 then my.seat = {} end             -- the places things had once: only a comfort
      save() changed("body")
    end
    return moved
  end

  -- ---------------------------------------------------------------- moving on the body: no count changes, so nothing is booked
  local function held(e)
    local n = 0
    for h, x in pairs(holds) do
      if host.now() - x.at > 60000 then holds[h] = nil elseif x.id == e.id then n = n + x.n end
    end
    return n
  end
  function I.move(id, at, n)                       -- true; or nil, why (a word of I.WHY)
    local e, place, index = I.entry(id), split(at)
    if not e then return nil, "gone" end
    if not place or place == "ground" then return nil, "place" end
    if I.moving and I.moving.id == id then return nil, "busy" end
    n = whole(n) or e.n
    if n > e.n then return nil, "gone" end
    if held(e) > e.n - n and n < e.n then return nil, "busy" end
    local why = I.fits(e.kind, place, index, e)
    if why then return nil, why end
    if e.at == place .. ":" .. index then return true end
    local there = I.at(place, index)
    if there and there ~= e and I.moving and I.moving.id == there.id then return nil, "busy" end
    if there and there ~= e and same(there, e) and there.n < kindOf(there).stack then
      local k = math.min(n, kindOf(there).stack - there.n)
      worse(there, e)
      there.n, e.n = there.n + k, e.n - k
      if e.n < 1 then remove(e) end
    elseif there and there ~= e then
      local was, i = split(e.at)
      if n < e.n or room(e) > 1 or room(there) > 1 then return nil, "full" end
      if was == "pack" and i > I.PLACES.pack.slots then return nil, "full" end      -- nobody puts more on top of too much
      if I.fits(there.kind, was, i, there) then return nil, "size" end
      there.at, e.at = e.at, place .. ":" .. index
      my.seat[there.kind] = there.at
    else
      if index + room(e) - 1 > I.PLACES[place].slots or not empty(place, index, room(e), n == e.n and e or nil) then return nil, "full" end
      if n < e.n then e.n = e.n - n new(e.kind, n, place .. ":" .. index, e) else e.at = place .. ":" .. index end
    end
    my.seat[e.kind] = place .. ":" .. index
    save() changed("body")
    host.tell("item_moved", {id = id, kind = e.kind, n = n, to = at})
    return true
  end
  function I.sort()                                -- pockets and backpack: piles together, by tab and name; the quick places stay
    if I.moving then return nil, "busy" end
    local mine, rest = {}, {}
    for _, e in ipairs(my.list) do if e.at:sub(1, 5) == "quick" then rest[#rest + 1] = e else mine[#mine + 1] = e end end
    local tabs = {food = 1, health = 2, tools = 3, clothes = 4, loot = 5, guns = 6}
    table.sort(mine, function(a, b)
      local x, y = kindOf(a), kindOf(b)
      if (x.size or 1) ~= (y.size or 1) then return (x.size or 1) < (y.size or 1) end
      if x.tab ~= y.tab then return (tabs[x.tab] or 9) < (tabs[y.tab] or 9) end
      if a.kind ~= b.kind then return tostring(x.name) .. a.kind < tostring(y.name) .. b.kind end
      if a.n ~= b.n then return a.n > b.n end
      return a.id < b.id
    end)
    my.list = rest
    for _, e in ipairs(mine) do
      for _, x in ipairs(my.list) do
        if x.at:sub(1, 5) ~= "quick" and same(x, e) and x.n < kindOf(x).stack then
          local k = math.min(e.n, kindOf(x).stack - x.n)
          worse(x, e)
          x.n, e.n = x.n + k, e.n - k
          if e.n < 1 then break end
        end
      end
      if e.n > 0 then
        local seats = my.seat
        my.seat = {}                               -- not to where it lay before
        local free
        for _, place in ipairs({"pockets", "pack"}) do
          for i = 1, I.PLACES[place].slots - room(e) + 1 do if not free and not I.fits(e.kind, place, i) and empty(place, i, room(e)) then free = place .. ":" .. i end end
        end
        local n = I.PLACES.pack.slots + 1
        while not free do if empty("pack", n, room(e)) then free = "pack:" .. n end n = n + 1 end
        my.seat = seats
        e.at = free
        my.list[#my.list + 1] = e
      end
    end
    save() changed("body")
    return true
  end

  -- ---------------------------------------------------------------- the ground
  local function apart(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
  function I.near(at, reach)                       -- what lies where you stand, and what else in this moment is to be known
    local out = {}
    for _, g in ipairs(ground) do if at and apart(g, at) <= (reach or I.REACH) then out[#out + 1] = g end end
    return out
  end
  function I.lies() return ground end
  local function spots()                           -- how many places there are: things within two metres are one
    local some = {}
    for _, g in ipairs(ground) do
      local new_ = true
      for _, s in ipairs(some) do if apart(s, g) <= 2 then new_ = false end end
      if new_ then some[#some + 1] = g end
    end
    return some
  end
  local function slotFree(at)
    local taken = {}
    for _, g in ipairs(I.near(at)) do taken[g.slot or 0] = true end
    for i = 1, 12 do if not taken[i] then return i end end
  end
  function I.mayDrop(at)
    if not at then return "place" end
    local list = spots()
    for _, s in ipairs(list) do if apart(s, at) <= 2 then return not slotFree(at) and "full" or nil end end
    return (#list >= I.SPOTS or not slotFree(at)) and "full" or nil
  end
  local function lay(kind, n, at, o, slot)
    local k = I.kinds[kind]
    for _, g in ipairs(I.near(at, 2)) do
      if same(g, {kind = kind, hot = o and o.hot, lock = o and o.lock, bill = o and o.bill, cond = o and o.cond, till = o and o.spoils}) and g.n + n <= (k.stack or 1) then
        g.n, g.ends = g.n + n, host.minute() + I.LIES
        return saveGround()
      end
    end
    local what = {}
    for _, f in ipairs({"name", "about", "type", "tab", "icon", "picture", "size", "stack", "room", "fits", "source", "hash", "group"}) do what[f] = k[f] end
    my.next = my.next + 1
    ground[#ground + 1] = {id = "d" .. my.next .. "_" .. host.minute() % 100000, kind = kind, what = what, n = n, x = at.x, y = at.y, z = at.z, slot = slot or slotFree(at) or 12, ends = host.minute() + I.LIES,
                           cond = o and o.cond, till = o and o.spoils, from = o and o.from, bill = o and o.bill, hot = o and o.hot}
    save() saveGround()
  end
  function I.pass()                                -- once a second: what lay too long is gone
    local now, gone = host.minute(), false
    for i = #ground, 1, -1 do
      local g = ground[i]
      if not tonumber(g.ends) or g.ends - now > I.LIES + 60 then g.ends = now + I.LIES end      -- an older save: the clock is behind
      if now >= g.ends and not (I.moving and I.moving.ground == g.id) then table.remove(ground, i) gone = true end
    end
    if gone then saveGround() changed("ground") end
    I.poll()
    if changedAt and host.now() - changedAt >= 250 then changedAt = nil host.tell("items_changed", {at = I.where or "all"}) end
  end

  -- ---------------------------------------------------------------- out of the game's bag and back
  -- One at a time. rec: {way = "out" or "in", kind, hash, n, had, why = "use", "drop" or "pick", id, ground, at, step}
  local done
  local function finish(rec, k)                    -- K of them really moved
    I.moving = nil
    if k > 0 then
      if rec.way == "out" then
        if rec.why == "drop" and rec.at then lay(rec.kind, k, rec.at, rec.props) end
        local e = I.entry(rec.id)
        if e and e.kind == rec.kind and e.n >= k then e.n = e.n - k if e.n < 1 then my.seat[rec.kind] = e.at remove(e) end else away(rec.kind, k) end
      else
        local g, i = I.lying(rec.ground)
        if g then g.n = g.n - k if g.n < 1 then table.remove(ground, i) end saveGround() end
        local p, at = split(rec.to)
        local there = p and p ~= "ground" and I.at(p, at)
        if p and p ~= "ground" and not there and not I.fits(rec.kind, p, at) then new(rec.kind, k, rec.to, rec.props) else put(rec.kind, k, rec.props) end
      end
    end
    save()
    host.set("inv_log", nil)
    host.tell("item_leaves", {hash = rec.hash, n = 0, why = rec.why})
    changed("all")
    local fn = done
    done = nil
    if k > 0 then host.tell(rec.way == "out" and "item_removed" or "item_added", {kind = rec.kind, n = k, why = rec.why}) end
    if fn then fn(k > 0, k > 0 and k or "game") end
  end
  local function settled(rec, last)                -- how many moved, by the game's count; nil: wait
    local is = host.count(rec.hash)
    if not is then return last and 0 or nil end
    local k = math.max(0, math.min(rec.n, rec.way == "out" and rec.had - is or is - rec.had))
    if k >= rec.n or last then return k end
  end
  function I.poll()
    local rec = I.moving
    if not rec then return end
    local waited = host.now() - rec.asked
    local k = settled(rec, waited >= I.GIVE_UP)
    if k then return finish(rec, k) end
    if waited >= I.WAIT and not rec.told then rec.told = true host.tell("late", {kind = rec.kind}) end
  end
  function I.book(rec, fn)                         -- true: under way, FN(ok, how many or why) later; nil, why
    if I.moving then return nil, "busy" end
    rec.had = host.count(rec.hash)
    if not rec.had or rec.way == "out" and rec.had < rec.n then return nil, "gone" end
    rec.step = 1
    host.set("inv_log", {way = rec.way, kind = rec.kind, what = I.kinds[rec.kind], hash = string.format("0x%08X", rec.hash), n = rec.n, had = rec.had, why = rec.why, id = rec.id, ground = rec.ground, at = rec.at, to = rec.to, props = rec.props})
    rec.asked, I.moving, done = host.now(), rec, fn
    host.tell("item_leaves", {hash = rec.hash, n = rec.way == "out" and -rec.n or rec.n, why = rec.why})
    local ok, why = (rec.way == "out" and host.take or host.give)(rec.hash, rec.n)
    if not ok then
      I.moving, done = nil, nil
      host.set("inv_log", nil)
      host.tell("item_leaves", {hash = rec.hash, n = 0, why = rec.why})
      return nil, "game", why
    end
    changed("all")
    return true
  end
  -- After a start, a load or a change of who is played: what a record says that was never finished. The count decides.
  function I.resume()
    if I.moving then return end                    -- it goes on by itself
    local rec = host.get("inv_log")
    if type(rec) ~= "table" then return end
    rec.hash = math.tointeger(tonumber(rec.hash))
    if not rec.hash or not whole(rec.n) or not tonumber(rec.had) or type(rec.kind) ~= "string" or type(rec.what) ~= "table" or type(rec.what.name) ~= "string" then return host.set("inv_log", nil) end
    if not host.count(rec.hash) then return false end      -- the bag cannot be read yet: ask again
    if not I.kinds[rec.kind] then I.define(rec.kind, rec.what) end
    finish(rec, settled(rec, true))
    return true
  end
  function I.leave()                               -- somebody else is played, or another save comes: what is under way stays in its record
    I.moving, done = nil, nil
  end

  -- ---------------------------------------------------------------- what a player and a mod may ask
  local function out(e, n, why, more, fn)
    local k = kindOf(e)
    n = math.min(whole(n) or 1, 10)
    if e.lock or k.story then return nil, "locked" end
    if n > e.n - held(e) then return nil, "busy" end
    if k.source == "game" then
      local rec = {way = "out", kind = e.kind, hash = k.hash, n = n, why = why, id = e.id, props = {cond = e.cond, spoils = e.till, from = e.from, bill = e.bill, hot = e.hot}}
      for key, v in pairs(more or {}) do rec[key] = v end
      return I.book(rec, fn)
    elseif k.source ~= "own" then return nil, "place" end
    e.n = e.n - n
    if e.n < 1 then my.seat[e.kind] = e.at remove(e) end
    if why == "drop" then lay(e.kind, n, more.at, {cond = e.cond, spoils = e.till, from = e.from, bill = e.bill, hot = e.hot}) end
    save() changed("all")
    host.tell("item_removed", {id = e.id, kind = e.kind, n = n, why = why})
    if fn then fn(true, n) end
    return true
  end
  function I.drop(id, n, fn)
    local e, at = I.entry(id), host.here()
    if not e then return nil, "gone" end
    local why = I.mayDrop(at)
    if why then return nil, why end
    return out(e, n or e.n, "drop", {at = {x = at.x, y = at.y, z = at.z}}, fn)
  end
  function I.pick(id, to, n, fn)                   -- off the ground
    local g = I.lying(id)
    if not g then return nil, "gone" end
    if I.moving then return nil, "busy" end
    n = math.min(whole(n) or g.n, g.n, 10)
    local k = I.kinds[g.kind]
    local p, i = split(to)
    if p and p ~= "ground" then
      local why, there = I.fits(g.kind, p, i), I.at(p, i)
      if why then return nil, why end
      if there and not (same(there, g) and there.n + n <= k.stack) or i > I.PLACES[p].slots then return nil, "full" end
    elseif not I.seat(g.kind, true) and not pile(g) then return nil, "full" end
    if k.source == "game" then return I.book({way = "in", kind = g.kind, hash = k.hash, n = n, why = "pick", ground = g.id, to = to, props = {cond = g.cond, till = g.till, from = g.from, bill = g.bill, hot = g.hot}}, fn) end
    local _, at = I.lying(id)
    g.n = g.n - n
    if g.n < 1 then table.remove(ground, at) end
    saveGround()
    if p and p ~= "ground" and not I.at(p, i) then new(g.kind, n, to, g) else put(g.kind, n, g) end
    save() changed("all")
    host.tell("item_added", {kind = g.kind, n = n, why = "pick"})
    if fn then fn(true, n) end
    return true
  end
  function I.shift(id, to)                         -- on the ground itself: only its place in the window
    local g, p, i = I.lying(id), split(to)
    if not g then return nil, "gone" end
    if p ~= "ground" or i > 12 then return nil, "place" end
    for _, x in ipairs(I.near(g)) do if x ~= g and x.slot == i then x.slot = g.slot end end
    g.slot = i
    saveGround() changed("ground")
    return true
  end
  function I.add(kind, n, o, fn)                   -- a mod gives something. A thing of the game is booked into the bag
    local k = I.kinds[kind]
    n = whole(n)
    if not k or not n then return nil, "place" end
    if k.source == "game" then return I.book({way = "in", kind = kind, hash = k.hash, n = math.min(n, 10), why = "add", props = o}, fn) end
    if k.source ~= "own" then return nil, "place" end
    if not (o and o.soft) and not I.seat(kind, true) then return nil, "full" end
    local e = put(kind, n, o)
    save() changed("body")
    host.tell("item_added", {id = e.id, kind = kind, n = n, at = e.at, why = o and o.from})
    if fn then fn(true, n) end
    return e.id
  end
  function I.take(kind, n, o, fn)                  -- a mod takes something, out of one pile
    n = whole(n) or 1
    for _, e in ipairs(my.list) do if e.kind == kind and e.n - held(e) >= n and not e.lock then return out(e, n, o and o.why or "take", o, fn) end end
    return nil, I.count(kind) > 0 and "busy" or "gone"
  end
  function I.list(o)
    local list = {}
    for _, e in ipairs(my.list) do
      if (not o or not o.kind or o.kind == e.kind) and (not o or not o.at or e.at:match("^%l+") == o.at) and (not o or not o.group or kindOf(e).group == o.group) then
        local c = {}
        for k, v in pairs(e) do c[k] = v end
        list[#list + 1] = c
      end
    end
    return list
  end
  function I.on_use(kind, fn) uses[kind] = fn end
  function I.usable(kind) return uses[kind] ~= nil end
  function I.use(id, fn)                           -- one of it. A thing of ours: what its mod says; a thing of the game: out of the bag, and then it is told
    local e = I.entry(id)
    if not e then return nil, "gone" end
    local k = kindOf(e)
    if k.source == "game" then
      return out(e, 1, "use", nil, function(ok, how)
        if ok then host.tell("item_used", {id = id, kind = e.kind, hash = k.hash, name = k.name}) end
        if fn then fn(ok, how) end
      end)
    end
    if not uses[e.kind] then return nil, "place" end
    if uses[e.kind](I.list{kind = e.kind}[1]) ~= true then return nil, "game" end
    host.tell("item_used", {id = id, kind = e.kind, name = k.name})
    return out(e, 1, "use", nil, fn)
  end
  function I.hold(id, n)                           -- put back for a deal: nobody takes them meanwhile, for a minute at most
    local e = I.entry(id)
    n = whole(n)
    if not e or not n or e.n - held(e) < n then return nil, e and "busy" or "gone" end
    local h = {}
    holds[h] = {id = id, n = n, at = host.now()}
    return h
  end
  function I.release(h) holds[h or {}] = nil end
  return I
end
