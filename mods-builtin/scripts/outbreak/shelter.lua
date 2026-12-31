-- Your shelter: one of your homes, a room, or your camper. Three things count: doors, windows, light. Material keeps them up. Nothing is built
-- into the world: how strong it is, is reckoned, because the undead walk round whatever stands there and many houses have no door the game knows.
return function(vh, H)
  local n, S = H.n, H.S
  local G = {}
  local STRONG = {home = {70, 60}, room = {55, 50}, camper = {45, 35}, camp = {15, 10}}      -- doors and windows to begin with
  local NAMES = {home = "home", room = "a room", camper = "your camper", camp = "a camp in the open"}
  local PATCH = 12                                  -- points for one material
  G.STRONG, G.PATCH = STRONG, PATCH
  local homes, camper = {}, nil
  vh.on("home_folk", function(_, v) if type(v) == "table" and type(v.list) == "table" then homes = v.list end end)
  vh.on("camper_near", function(_, v) if type(v) == "table" and tonumber(v.x) and tonumber(v.y) then camper = {x = v.x, y = v.y, at = vh.ticks()} end end)
  function G.ask() vh.emit("home_folk_ask", {}) end

  function G.clean(t)                               -- a shelter out of a file, or nil
    if type(t) ~= "table" or not STRONG[t.kind] or not (tonumber(t.x) and tonumber(t.y) and tonumber(t.z)) then return nil end
    local function share(v) return math.max(0, math.min(100, tonumber(v) or 0)) end
    return {kind = t.kind, name = tostring(t.name or NAMES[t.kind]):sub(1, 40), id = t.id and tostring(t.id) or nil, x = t.x, y = t.y, z = t.z, doors = share(t.doors), windows = share(t.windows), light = t.light == true}
  end
  -- The shelter there could be where you stand. A camp in the open only when nothing better is there.
  function G.here()
    local r, me = H.run, S.me()
    if not me then return nil end
    local p = S.pos(me)
    if r and r.inside then
      local d = r.from or p
      return {kind = "room", name = r.inside.name, id = r.inside.id, x = d.x, y = d.y, z = d.z}
    end
    for _, h in ipairs(homes) do
      if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and S.far(h, p) < 25 then return {kind = "home", name = tostring(h.name or "Your home"), x = p.x, y = p.y, z = p.z} end
    end
    if camper and vh.ticks() - camper.at < 4000 then return {kind = "camper", name = "Your camper", x = p.x, y = p.y, z = p.z} end
    return {kind = "camp", name = "Camp in the open", x = p.x, y = p.y, z = p.z}
  end
  function G.at()                                   -- are you there?
    local r, me = H.run, S.me()
    local s = r and r.shelter
    if not s or not me then return false end
    if r.inside then return s.id ~= nil and r.inside.id == s.id end
    return S.far(s, S.pos(me)) < 15 and math.abs(S.pos(me).z - s.z) < 8
  end
  function G.take()
    local r = H.run
    if not r or not r.camp then return vh.notify("Outbreak: only in the campaign") end
    local new = G.here()
    if not new then return end
    if r.shelter and G.at() then return vh.notify("Outbreak: this is your shelter already") end
    new.doors, new.windows, new.light = STRONG[new.kind][1], STRONG[new.kind][2], false
    r.shelter = G.clean(new)
    vh.note{kind = "receipt", title = "Your shelter", seconds = 8, text = string.format("%s. Doors %d, windows %d. What you had in store you bring along", r.shelter.name, new.doors, new.windows)}
    if H.changed then H.changed(true) end
  end
  function G.repair()
    local r = H.run
    if not r or not r.shelter or not G.at() then return vh.notify("Outbreak: go to your shelter first") end
    local s = r.shelter
    local what = s.doors <= s.windows and "doors" or "windows"
    if s[what] >= 100 then return vh.notify("Outbreak: nothing is broken") end
    local from = H.bag.count("material") > 0 and "bag" or (r.store.material or 0) > 0 and "store" or nil
    if not from then return vh.notify("Outbreak: you have no material. Tool shops have the most") end
    if r.search then return end
    H.loot.search{at = S.pos(S.me()), ms = 3000, reach = 20, name = "Repairing the " .. what, done = function()
      if not H.run or H.run ~= r then return end
      if from == "bag" then if not H.bag.take("material") then return end else r.store.material = math.max(0, r.store.material - 1) end
      s[what] = math.min(100, s[what] + PATCH + (H.helped and H.helped("builder") and 6 or 0))
      vh.notify(string.format("Outbreak: doors %d, windows %d", s.doors, s.windows))
      if H.changed then H.changed() end
    end}
  end
  function G.light()
    local r = H.run
    if not r or not r.shelter then return vh.notify("Outbreak: you have no shelter") end
    r.shelter.light = not r.shelter.light
    vh.notify(r.shelter.light and "Outbreak: light on. You sleep better, and they see it" or "Outbreak: light off")
    if H.changed then H.changed() end
  end
  -- The undead at your walls while you hold them: `count` of them for so many seconds. Doors first. Pure.
  function G.wear(s, count, seconds)
    local by = count * seconds * 0.12
    local doors = math.max(0, s.doors - by)
    return doors, math.max(0, s.windows - math.max(0, by - s.doors) - by * 0.3)
  end
  -- The night while you sleep. o: doors, windows, light, loud (0 to 100: the noise of the day), guards, day, hard, dice (0 to 1). Pure.
  -- Answers doors, windows, how much got in (0: nothing), and how strong it was.
  function G.night(o)
    local power = (8 + math.min(40, o.day * 1.2) + o.loud * 0.3) * (o.light and 1.3 or 1) * ({0.6, 1, 1.4})[o.hard] * (0.7 + 0.6 * o.dice) - (o.guards or 0) * 6
    if o.quiet then power = 0 end
    power = math.max(0, power)
    local doors, windows = o.doors - power * 0.6, o.windows - power * 0.4
    local inn = math.max(0, -doors) + math.max(0, -windows)
    return math.max(0, doors), math.max(0, windows), inn, power
  end
  function G.text()
    local s = H.run and H.run.shelter
    return not s and "none yet" or string.format("%s: doors %.0f, windows %.0f, light %s", s.name, s.doors, s.windows, s.light and "on" or "off")
  end

  -- ---------------------------------------------------------------- the store
  local WANT = {food = 2, water = 3, medicine = 2, material = 2, ammo = 3, fuel = 1, antidote = 1}
  local function there()
    local r = H.run
    if not r or not r.store then vh.notify("Outbreak: only in the campaign") return end
    if not r.shelter or not G.at() then vh.notify("Outbreak: go to your shelter first") return end
    return r
  end
  function G.put()
    local r = there() if not r then return end
    local c = 0
    for k in pairs(H.bag.NAMES) do local v = r.bag[k] or 0 r.store[k] = math.min(99, (r.store[k] or 0) + v) r.bag[k] = 0 c = c + v end
    vh.notify(c > 0 and "Outbreak: everything is in store" or "Outbreak: your bag is empty")
    if H.changed then H.changed() end
  end
  function G.fetch()                                -- what a day outside needs
    local r = there() if not r then return end
    local c = 0
    for k, want in pairs(WANT) do
      local v = math.min(r.store[k] or 0, math.max(0, want - (r.bag[k] or 0)))
      if v > 0 then local got = H.bag.give(k, v) r.store[k] = r.store[k] - got c = c + got end
    end
    vh.notify(c > 0 and "Outbreak: packed, " .. H.bag.text() or "Outbreak: there is nothing to pack")
  end
  function G.stored()
    local r, out = H.run, {}
    if not r or not r.store then return "only in the campaign" end
    for _, k in ipairs({"food", "water", "medicine", "material", "ammo", "fuel", "antidote"}) do if (r.store[k] or 0) > 0 then out[#out + 1] = string.format("%s %d", H.bag.NAMES[k], r.store[k]) end end
    return #out > 0 and table.concat(out, ", ") or "empty"
  end
  return G
end
