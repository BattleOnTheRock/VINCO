-- Your name in each part of town. Part of Street life (main.lua loads it). The one number of older versions is where every part starts.
--   counted     only what somebody saw: a deed with seen = "nobody" changes nothing. A deed without the word (older mods) was seen.
--   neighbours  parts you went to straight from there, on foot or by car. A game day later they have heard a third of it.
-- The part you are in lies in H.name.value, as it always did, so everything that asks for your name asks for the one that counts here.
return function(H)
  local vh, S = H.vh, H.S
  local A = {}
  local box
  local function open()                          -- Jason's list or Lucia's (whose.lua)
    box = (H.get or vh.store.get)("areas") or {}
    if type(box) ~= "table" then box = {} end
    box.list = type(box.list) == "table" and box.list or {}
    box.base = tonumber(box.base) or H.name().value
  end
  open()
  local lastAt, lastTick                         -- where you were at the last look, to tell a way from a jump
  local function clamp(v) return math.max(0, math.min(100, v)) end
  local function save() (H.set or vh.store.set)("areas", box) end
  local function entry(area)
    local e = box.list[area]
    if type(e) ~= "table" or not tonumber(e.v) then e = {v = box.base, p = 0, next = {}}; box.list[area] = e end
    e.next, e.p = type(e.next) == "table" and e.next or {}, tonumber(e.p) or 0
    return e
  end
  local function keep() if box.here then entry(box.here).v = H.name().value end end      -- the number of here goes back into the list
  local function link(a, b)
    for _, x in ipairs({{a, b}, {b, a}}) do
      local list, has = entry(x[1]).next, false
      for _, name in ipairs(list) do has = has or name == x[2] end
      if not has and #list < 8 then list[#list + 1] = x[2] end
    end
  end
  local function newDay()                        -- word gets round
    local day = S.day()
    if box.day == day then return end
    local first = box.day == nil
    box.day = day
    if first then return save() end
    keep()
    local heard = {}
    for area, e in pairs(box.list) do
      local by = (e.p or 0) / 3
      by = by >= 0 and math.floor(by + 0.5) or -math.floor(-by + 0.5)
      if by ~= 0 then for _, to in ipairs(e.next or {}) do heard[to] = (heard[to] or 0) + by end end
      e.p = 0
    end
    for area, by in pairs(heard) do
      local e = entry(area)
      e.v, e.known = clamp(e.v + math.max(-10, math.min(10, by))), true
      vh.log(string.format("street-life: %s has heard of you, %+d, now %d", area, by, e.v))
    end
    if box.here then H.name().value = entry(box.here).v end
    save()
  end
  function A.look()                              -- every few seconds, and before a deed counts
    local p = S.me()
    if not p then return end
    newDay()
    local area, at = S.area(), S.pos(p)
    if area ~= box.here then
      if box.here then
        keep()
        entry(box.here).before = H.before()
        if lastAt and vh.ticks() - lastTick < 15000 and S.far(lastAt, at) < 900 then link(box.here, area) end
        local e = entry(area)
        H.name().value = e.v
        H.before(e.before or e.v)
        vh.log(string.format("street-life: now in %s, your name there %d", area, e.v))
      else entry(area).v = H.name().value end    -- the first look: the number you had is the one of here
      box.here = area
      save()
    end
    lastAt, lastTick = at, vh.ticks()
  end
  function A.jump() lastAt = nil end             -- a load or a teleport is no way between neighbours
  function A.turn()                              -- the other one of the two is played: their list, and their number for here
    open()
    lastAt = nil
    if box.here then H.name().value = entry(box.here).v end
    A.look()
  end
  -- A deed counts: true when it changed the name you have here; false when it was somewhere else, or nobody saw it.
  function A.deed(points, area, seen)
    if seen == "nobody" then return false end
    A.look()
    local here = box.here == nil or type(area) ~= "string" or area == box.here
    local e = entry(here and (box.here or S.area()) or area)
    e.p, e.known = math.max(-60, math.min(60, e.p + points)), true
    if not here then e.v = clamp(e.v + points) end
    save()
    return here
  end
  function A.changed() keep(); save() end
  function A.reset() box = {list = {}, base = 50, here = box.here, day = box.day}; save() end
  function A.here() return box.here or S.area() end
  function A.known() local e = box.list[A.here()]; return e ~= nil and e.known == true end
  function A.value(area) return area == box.here and H.name().value or entry(area).v end
  function A.others()                            -- for the page: the parts that think something else than here
    local list = {}
    for area, e in pairs(box.list) do if area ~= box.here and e.known then list[#list + 1] = area .. " " .. math.floor(e.v) end end
    table.sort(list)
    return #list > 0 and table.concat(list, ", ") or "nobody knows you there yet"
  end
  return A
end
