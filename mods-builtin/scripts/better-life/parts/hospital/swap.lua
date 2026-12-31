-- swap.lua: door for door. A door of the game that cannot be opened is hidden, and leaves of the same model, made while the game runs, take
-- its place: they open when you come near and close behind you. No file of the game is touched. For any mod that needs a way in:
--   local W = load(vh.read_file("swap.lua"), "=swap")()(vh, {n = n, log = log})      n(name, ...) calls a native, log(format, ...) writes a line
--   W.take(door)       true: ours are in place; else false and why, and the game's own door is as it was
--   W.look(at)         four times a second: at = where you are ({x, y, z}, a metre over the floor)
--   W.back(why)        the game's own again, at once. Call it when you go, in a mission, at a load and when the mod stops
--   W.live()           the door that is ours now, or nil; W.part(): 0 shut to 1 open
-- door = {what (for the log), x, y, z of the floor in the middle, open, close: metres, leaves = {{model, x, y, z, h, slide = metres or turn = degrees}, ...}}
--   h: -2 * atan2(q.z, q.w) of the map, radians. slide: along the leaf.
-- Measured in the game on 2026-12-30 at three doors: a shut leaf holds what is pushed at it, an open one lets it through, you walk in and out
-- on your own feet, no stars, and the game's own door is there again afterwards. Take a door into a mod only when it was measured like that.
return function(vh, H)
  local n, W = H.n, {}
  local TIME, STAY = 900, 700                     -- ms from shut to open; ms you are gone before it closes
  local d, part, want, awayAt, run = nil, 0, 0, nil, 0
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function lay()                            -- the leaves as far open as part says
    for _, l in ipairs(d.leaves) do
      if l.slide then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", l.e, {x = l.x + math.cos(l.h) * l.slide * part, y = l.y + math.sin(l.h) * l.slide * part, z = l.z}, false, false, false, 0) end
      if l.turn then n("ENTITY::SET_ENTITY_HEADING", l.e, l.h + math.rad(l.turn) * part) end
    end
  end
  function W.live() return d end
  function W.part() return part end
  function W.back(why)
    local was = d
    d, part, want, awayAt, run = nil, 0, 0, nil, run + 1
    if not was then return end
    for _, l in ipairs(was.leaves) do             -- first the game's own, whatever becomes of ours
      if l.hidden then n("ENTITY::REMOVE_MODEL_HIDE", {x = l.x, y = l.y, z = l.z}, 0.5, l.key, false) l.hidden = nil end
      if there(l.e) then vh.delete(l.e) end
      l.e = nil
    end
    H.log("%s: the game's own door again, %s", was.what, why)
  end
  function W.take(door)
    if d then return d == door, "another one" end
    if not (vh.has("find_model") and vh.has("spawn_object")) then return false, "this menu cannot do it" end
    for _, l in ipairs(door.leaves) do l.key = l.key or vh.find_model(l.model) if not l.key then return false, "no such model" end end
    d, part, want = door, 0, 0
    for _, l in ipairs(door.leaves) do            -- first ours, then hide: when the game makes none there is never a hole
      l.e = vh.spawn_object(l.key, {x = l.x, y = l.y, z = l.z})
      if not l.e then W.back("no leaf was made") return false, "no leaf was made" end
      n("ENTITY::FREEZE_ENTITY_POSITION", l.e, true)
    end
    for _, l in ipairs(door.leaves) do
      local p = {x = l.x, y = l.y, z = l.z}
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", l.e, p, false, false, false, 0) n("ENTITY::SET_ENTITY_HEADING", l.e, l.h)
      n("ENTITY::SET_ENTITY_COLLISION", l.e, true, true, false)
      n("ENTITY::CREATE_MODEL_HIDE_EXCLUDING_SCRIPT_OBJECTS", p, 0.5, l.key, false) l.hidden = true
    end
    H.log("%s: %d leaves of ours in place", door.what, #door.leaves)
    return true
  end
  local moving
  local function move()                           -- one runner; it follows want, also when that changes on the way
    if moving == run then return end
    local mine = run
    moving = mine
    vh.after(0, function()
      local last = vh.ticks()
      while mine == run and d and part ~= want do
        vh.wait(1)
        if mine ~= run or not d then return end
        for _, l in ipairs(d.leaves) do if not there(l.e) then return W.back("a leaf was gone") end end
        local step = (vh.ticks() - last) / TIME
        last = vh.ticks()
        part = want > part and math.min(want, part + step) or math.max(want, part - step)
        lay()
      end
      if moving == mine then moving = nil end
    end)
  end
  local function blocked()                        -- somebody stands in the way in: it does not close on them
    for _, q in ipairs(vh.has("nearby_people") and vh.nearby_people(12) or {}) do
      local p = there(q) and n("ENTITY::GET_ENTITY_COORDS", q, true)
      if p and far(p, d) < 1.4 and math.abs(p.z - 1.0 - d.z) < 2 then return true end
    end
    return false
  end
  function W.look(at)
    if not d or not at then return end
    local gap, level = far(at, d), math.abs(at.z - 1.0 - d.z) < 3
    if level and gap < d.open then want, awayAt = 1, nil
    elseif want == 1 and (gap > d.close or not level) then
      awayAt = awayAt or vh.ticks()
      if vh.ticks() - awayAt > STAY and not blocked() then want, awayAt = 0, nil end
    end
    if part ~= want then move() end
  end
  return W
end
