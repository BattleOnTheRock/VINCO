-- "What opens where": notes silently which screen of the game each kind of shop opens and what things cost there, while you walk
-- through the shops. It hears the event "game_screen" {name, open}; without it the word "shop" of vh.scene() has to do.
--   before   the wallet and the account are read once a second. The bag and the weapons are looked through a few at a time, so that
--            what you had is known when a screen opens; one round through everything takes about a minute
--   a visit  begins when a screen opens or money goes without one (a snack at a stand, petrol). It ends three seconds after the last
--            screen closed and the money stood still. Then everything is counted once more and the difference is written down
-- One line for each: "measure: data visit|kind|place|metres to it|screens|x y z|street|part of town|clock|wallet before>after|account
-- before>after|what came|seconds|by a mod or not" and "measure: data price|kind|place|thing|dollars" when exactly one thing came.
-- It also notes every car you get into (M8, M18, M33) and an animal near you whose state changes (M37).
return function(vh, S, places, arms, R, others)
  local KINDS = {                                  -- as in places.txt -> what the page calls them
    {"shop", "Shop"}, {"snack", "Snack stand"}, {"food", "Restaurant"}, {"bar", "Bar"}, {"clothes", "Clothes shop"}, {"hair", "Hairdresser"}, {"tattoo", "Tattoo studio"}, {"gun", "Gun shop"},
    {"pawn", "Pawn shop"}, {"electronics", "Electronics shop"}, {"gas", "Petrol station"}, {"charger", "Charger"}, {"wash", "Car wash"}, {"repair", "Repair shop"}, {"dealer", "Car dealer"},
    {"rental", "Car rental"}, {"atm", "Cash machine"}, {"bank", "Bank"}, {"hotel", "Hotel"}, {"pharmacy", "Pharmacy"}, {"hospital", "Hospital"}, {"gym", "Gym"},
  }
  local NO_SHOP = {pause_menu = true, map = true, settings_menu = true, saveload_menu = true, cellphone = true, cellphone_camera = true, photo_mode = true, progress = true, help_menu = true,
    hud_quick_select = true, credits = true, rockstar_store = true, read_overlay = true}
  local GROUPS = {"food", "health", "tools", "cards", "finds", "passes", "reading", "films", "valuables", "carry", "hunting", "loot", "vouchers", "other"}
  local NEAR, STILL, MOST = 60, 3000, 600000       -- metres to the place; ms the money has to stand still; the longest visit
  local P = {kinds = KINDS, places = places, on = true, visits = 0, prices = 0, seen = vh.store.get("shops", {}), changed = function() end, last = nil}
  local shopKind = {}
  for _, k in ipairs(KINDS) do shopKind[k[1]] = k[2] end
  local function n(name, ...) return vh.native(name, ...) end
  local function try(name, ...) local ok, v = pcall(n, name, ...); if ok then return v end end
  local function flat(text) return (tostring(text or "-"):gsub("[|\r\n\t]", " ")) end

  -- ---------------------------------------------------------------- places
  function P.nearest(at, kind)                     -- the nearest shop (of one kind), and how far
    local best, far = nil, 1e9
    for _, p in ipairs(places) do
      if (kind and p.kind == kind) or (not kind and shopKind[p.kind]) then
        local d = (p.x - at.x) ^ 2 + (p.y - at.y) ^ 2
        if d < far then best, far = p, d end
      end
    end
    return best, math.sqrt(far)
  end
  function P.missing()
    local out = {}
    for _, k in ipairs(KINDS) do if not P.seen[k[1]] then out[#out + 1] = k[1] end end
    return out
  end
  local marker
  local function noMarker() if marker then vh.marker_remove(marker); marker = nil end end
  function P.lead(kind)
    local me = S.me()
    local p = me and P.nearest(S.pos(me), kind)
    if not p then return vh.notify("Game probe: no such place is known") end
    noMarker()
    if others and others.running("map-markers") then vh.emit("guide_to", {name = p.name, x = p.x, y = p.y, z = p.z or 0, from = "Game probe"})
    else marker = vh.marker_add({x = p.x, y = p.y, z = p.z or 0}, "waypoint") end
    vh.notify("Game probe: " .. p.name .. " is marked on the map")
  end

  -- ---------------------------------------------------------------- what you have
  local have, things, at, wait_ = {}, nil, 1, 0    -- hash -> how many; the list of things to ask for, and where we are in it
  local whose                                      -- the character the counts belong to
  local function list()
    if things or vh.ticks() < wait_ then return things end
    wait_ = vh.ticks() + 5000
    local out = {}
    for _, a in ipairs(arms) do out[#out + 1] = {id = a.key, name = a.name, arm = true} end
    for _, g in ipairs(GROUPS) do
      local l = vh.goods and vh.goods(g)
      if not l then return end                     -- still being read
      for _, i in ipairs(l) do out[#out + 1] = {id = i.hash, name = i.name} end
    end
    things = out
    return out
  end
  local function count(t, ped, bag)
    if t.arm then return n("WEAPON::HAS_PED_GOT_WEAPON", ped, t.id, 0, false) == true and 1 or 0 end
    local c = bag and tonumber(n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", bag, t.id, false))
    return c and c >= 0 and c or 0
  end
  local function bagOf(ped) local b = n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", ped); return b and b ~= 0 and b ~= -1 and b or nil end
  local function look(ped, few)                    -- a few more; true when one round is through
    local l = list()
    if not l then return false end
    local bag = bagOf(ped)
    for _ = 1, few do
      local t = l[at]
      if t then have[t.id] = count(t, ped, bag) end
      at = at % #l + 1
      if at == 1 then return true end
    end
    return false
  end

  -- ---------------------------------------------------------------- a visit
  local open, visit, money, modPaid = {}, nil, nil, -1e9
  local full = false                               -- one round through everything is done: what came can be told
  local function purse() return {vh.cash and vh.cash() or 0, vh.bank and vh.bank() or 0} end
  local function begin(why)
    local me = S.me()
    if visit or not me or not money or R.on then return end
    local p = S.pos(me)
    local place, far = P.nearest(p)
    local road, _, area, region = vh.street(p)
    visit = {since = vh.ticks(), at = {x = p.x, y = p.y, z = p.z}, place = far <= NEAR and place or nil, far = far, near = place, road = road, area = area or region, money = money, screens = {}, had = full,
      clock = string.format("%02d:%02d", n("CLOCK::GET_CLOCK_HOURS") or 0, n("CLOCK::GET_CLOCK_MINUTES") or 0), why = why, ped = me, still = vh.ticks(), last = purse()}
  end
  local function finish(v)                         -- counts again, a part in each tick, and writes the difference
    vh.after(0, function()
      local came = {}
      local l = v.had and list()
      local bag = bagOf(v.ped)
      for i, t in ipairs(l or {}) do
        if i % 60 == 0 then vh.wait(0) end
        if S.me() ~= v.ped then P.busy = nil return end
        local now = count(t, v.ped, bag)
        local more = now - (have[t.id] or 0)
        have[t.id] = now
        if more ~= 0 then came[#came + 1] = {more, t.name, t.id} end
      end
      local now = purse()
      local kind = v.place and v.place.kind or "unknown"
      if v.screens.atm and kind ~= "bank" then kind = "atm" end      -- one stands beside many a shop
      local names = {}
      for name in pairs(v.screens) do names[#names + 1] = name end
      table.sort(names)
      local got = {}
      for i, c in ipairs(came) do if i <= 12 then got[i] = string.format("%+d %s (0x%08X)", c[1], flat(c[2]), c[3] & 0xFFFFFFFF) end end
      local paid = v.money[1] + v.money[2] - now[1] - now[2]
      local byMod = v.byMod and "a mod took money too" or "no mod"
      R.log("data visit|%s|%s|%.0f|%s|%.1f %.1f %.1f|%s|%s|%s|%d>%d|%d>%d|%s|%d|%s", kind, flat(v.near and v.near.name), v.far, #names > 0 and table.concat(names, " ") or "none", v.at.x, v.at.y, v.at.z,
        flat(v.road), flat(v.area), v.clock, v.money[1], now[1], v.money[2], now[2], not v.had and "not counted yet" or #got > 0 and table.concat(got, "; ") or "nothing", (vh.ticks() - v.since) // 1000, byMod)
      P.visits = P.visits + 1
      if #came == 1 and came[1][1] > 0 and paid > 0 and not v.byMod then
        P.prices = P.prices + 1
        R.log("data price|%s|%s|%s|%d", kind, flat(v.near and v.near.name), flat(came[1][2]) .. (came[1][1] > 1 and " x" .. came[1][1] or ""), paid)
        R.answer(35, P.prices >= 10 and "yes" or "open", "%d prices so far; the last: %s $%d", P.prices, came[1][2], paid)
      end
      P.paid = paid
      if shopKind[kind] and (#names > 0 or paid > 0) then
        local was = P.seen[kind]
        P.seen[kind] = #names > 0 and table.concat(names, " ") or was or "no screen"
        vh.store.set("shops", P.seen)
        local left = #P.missing()
        R.answer(34, left == 0 and "yes" or "open", "%d of %d kinds seen; %s: %s", #KINDS - left, #KINDS, shopKind[kind], P.seen[kind])
      end
      P.last = string.format("%s: %s", shopKind[kind] or "unknown place", #names > 0 and table.concat(names, " ") or "no screen")
      money = now
      P.busy = nil
      P.changed()
    end)
  end

  -- ---------------------------------------------------------------- hearing and looking
  local heard = false                              -- the event is there, so the scene is not needed
  local function screen(name, is)
    if NO_SHOP[name] then return end
    open[name] = is or nil
    if not P.on then return end
    if is and not visit then begin("screen") end
    if visit then visit.still = vh.ticks(); if is then visit.screens[name] = true end end
  end
  vh.on("game_screen", function(_, v) if type(v) == "table" and v.name then heard = true; screen(tostring(v.name), v.open == true) end end)
  local shopScene = false
  vh.on("expense", function() modPaid = vh.ticks(); if visit then visit.byMod = true end end)
  local car, beasts, tick = nil, {}, 0
  local function aCar(me)                          -- which car you got into, and what tells it apart
    local now = S.car(me)
    if now == car then return end
    car = now
    if not now or R.on then return end
    local p = S.pos(now)
    R.log("data car|%s|plate 0x%X|stolen %s|%.1f %.1f %.1f", flat(vh.model_name(vh.model_key(now) or 0)), try("VEHICLE::GET_VEHICLE_PLATE_TYPE", now) or 0,
      tostring(try("VEHICLE::IS_VEHICLE_STOLEN", now)), p.x, p.y, p.z)
  end
  local function animals()
    local keep = {}
    for _, e in ipairs(vh.nearby_people(8, 6)) do
      if not n("PED::IS_PED_HUMAN", e) then
        local key = tostring(e)
        local is = tostring(try("PED::_IS_ANIMAL_SKINNED", e)) .. " " .. tostring(try("ENTITY::_IS_ENTITY_FULLY_LOOTED", e))
        if beasts[key] and beasts[key] ~= is then R.answer(37, "yes", "%s: dressed and emptied were %s, now %s", vh.model_name(vh.model_key(e) or 0) or "?", beasts[key], is) end
        keep[key] = is
      end
    end
    beasts = keep
  end
  vh.every(1000, function()
    if not P.on or P.busy or R.on then return end
    local me = S.me()
    if not me then return end
    if me ~= whose then whose, have, at, full, visit, open, car = me, {}, 1, false, nil, {}, nil; money = purse() return end
    tick = tick + 1
    if not heard and vh.scene then
      local is = vh.scene() == "shop"
      if is ~= shopScene then shopScene = is; screen("shop", is) end
    end
    local now = purse()
    if visit then
      if now[1] ~= visit.last[1] or now[2] ~= visit.last[2] then visit.last, visit.still = now, vh.ticks() end
      if next(open) then visit.still = vh.ticks() end
      if vh.ticks() - visit.still >= STILL or vh.ticks() - visit.since > MOST then
        local v = visit
        visit, P.busy = nil, true
        finish(v)
      end
      return
    end
    if money and now[1] + now[2] < money[1] + money[2] then
      if vh.ticks() - modPaid < 3000 then money = now else begin("money") end
      return
    end
    money = now
    if look(me, 25) then full = true end
    if tick % 3 == 0 then aCar(me); animals() end
  end)
  vh.on("player_spawned", function() whose, visit, open = nil, nil, {} end)
  vh.on_stop(noMarker)
  function P.counting() return full and "what you carry is known" or "still looking through what you carry" end
  P.open = function() local out = {} for name in pairs(open) do out[#out + 1] = name end table.sort(out) return out end
  return P
end
