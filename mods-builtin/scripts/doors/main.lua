-- Doors: stand before a real door of the game and lock or unlock it. Doors the game keeps shut for good are asked, too, when the menu
-- can do that. A door that does not obey is left alone. Every lock is put back when you are away, in a mission, and when the mod
-- stops. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

local cfg                                    -- the page's settings
local mine = {}                              -- door id -> {id, x, y, z, was, want, proven, tries, since}: what you changed
local dead = {}                              -- door id -> true: it did not obey, no key is shown for it
local places = {}                            -- place id -> the same for a place the story keeps shut, opened with its door
local near                                   -- the door you stand at
local key                                    -- {id = of the prompt, sig = what it says}
local AWAY = 60                              -- metres after which a door gets its lock back

local function n(name, ...) return vh.native(name, ...) end
local function free()                        -- on foot, alive and in no mission: your place, else nil
  local p = n("PLAYER::PLAYER_PED_ID")
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) or n("CAM::IS_SCREEN_FADED_OUT") or vh.mission() ~= false then return end
  return n("ENTITY::GET_ENTITY_COORDS", p, true), n("PED::IS_PED_ON_FOOT", p) == true
end
-- A cell is a cell: while you serve a sentence (Prison says so every three seconds) no key works, and what you changed goes back. When
-- no word came for ten seconds it is over, so a Prison that was switched off in the middle does not keep your keys.
local cellAt = -1e9
local function inCell() return vh.ticks() - cellAt < 10000 end
vh.on("custody", function(_, v) if type(v) == "table" then cellAt = v.on == true and vh.ticks() or -1e9 end end)
local NO_CELL = "Doors: no key works while you are locked up"
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function around(p, r) return vh.has("doors_near") and vh.doors_near(p.x, p.y, p.z, r) or nil end
local function can(d)                        -- "fixed" is only told by a menu that can ask such a door as well
  return not dead[d.id] and (mine[d.id] ~= nil or d.lockable or cfg.all and d.fixed ~= nil)
end
local function shut(d) return math.abs(d.open) < 0.05 end
local function order(id, locked)
  local ok, why = vh.door_lock(id, locked, true)
  if not ok then vh.log(string.format("door %016X: %s", id, tostring(why))) end
  return ok
end

local function set(d, locked)                -- you want this door locked or not
  local m = mine[d.id] or {id = d.id, was = d.locked}
  m.x, m.y, m.z, m.want, m.proven, m.tries, m.since = d.x, d.y, d.z, locked, d.locked == locked, 0, vh.ticks()
  mine[d.id] = m
  vh.emit("door_set", {id = tostring(d.id), locked = locked})   -- so that Home and sleep does not open it again behind you
  if locked and not shut(d) then return "wait" end      -- it falls shut first, the round below locks it
  if d.locked ~= locked and not order(d.id, locked) then mine[d.id] = nil dead[d.id] = true return "no" end
  return "ok"
end
local function giveBack(m)
  mine[m.id] = nil
  if m.want ~= m.was or not m.proven then order(m.id, m.was) end
end
-- A shop or a flat can be shut by the story, whatever its door does. The game has a switch of its own for that, one place at a time;
-- the menu knows it (vh.places_near). It is asked for the place behind the door you unlock, and goes back like a lock. Which place
-- belongs to a door is told by the distance alone. Places of the story itself are left as they are.
local BEHIND, KEPT = 25, 260
local STORY = {{-5043, 1677}, {-2775, -2902}, {-2352, -5523}, {-4583, -2946}, {-4988, -3319}}     -- two prisons, Jason's house, Watson Bay twice
local function ofStory(q) for _, s in ipairs(STORY) do if flat(q, {x = s[1], y = s[2]}) < (s == STORY[1] and KEPT or 90) then return true end end return false end
-- The game may write an opened place into its save. So the list is kept in the store: after a new start of the game, or a load of that
-- save, the mod still knows what it opened and shuts it again. Until 2026-12-26 such a place stayed open for good.
local function keepPlaces()
  local list = {}
  for _, q in pairs(places) do list[#list + 1] = {id = q.id, x = q.x, y = q.y, z = q.z} end
  if #list > 0 then vh.store.set("opened", list) else vh.store.delete("opened") end
end
local known = false
local function knownPlaces()                 -- once, with the first look: what an earlier run left open
  known = true
  local list = vh.store.get("opened", nil)
  for _, q in ipairs(type(list) == "table" and list or {}) do
    if type(q) == "table" and math.type(q.id) == "integer" and tonumber(q.x) and tonumber(q.y) then places[q.id] = {id = q.id, x = q.x + 0.0, y = q.y + 0.0, z = (tonumber(q.z) or 0) + 0.0} end
  end
end
local function shutBack(q)
  places[q.id] = nil
  vh.place_open(q.id, false)
  keepPlaces()
end
local function openPlace(d)                  -- the nearest one that is shut -> did it have to be opened
  if not cfg.story or not vh.has("places_near") then return false end
  for _, q in ipairs(vh.places_near(d.x, d.y, d.z, BEHIND) or {}) do
    if q.shut and not places[q.id] and not ofStory(q) and math.abs(q.z - d.z) < 12 then
      local ok, why = vh.place_open(q.id, true)
      vh.log(string.format("place %08X, %.0f m from the door: the story kept it shut, %s", q.id, q.far, ok and "opened" or tostring(why)))
      if ok then places[q.id] = {id = q.id, x = q.x, y = q.y, z = q.z} keepPlaces() end
      return ok
    end
  end
  return false
end
local function giveAllBack()
  if not known then knownPlaces() end
  for _, m in pairs(mine) do giveBack(m) end
  for _, q in pairs(places) do shutBack(q) end
end
local function closeKey() if key then vh.note_close(key.id) key = nil end end

-- The door and its other wing: same height, same lock, less than 2.6 m beside it.
local function wings(d, list)
  local all = {d}
  for _, o in ipairs(list) do
    if o.id ~= d.id and can(o) and o.locked == d.locked and flat(o, d) < 2.6 and math.abs(o.z - d.z) < 0.5 then all[#all + 1] = o end
  end
  return all
end
local function turnKey(id)
  if inCell() then return vh.notify(NO_CELL) end
  local p = free()
  local list = p and around(p, 12) or {}
  local d
  for _, o in ipairs(list) do if o.id == id then d = o end end
  if not d or not can(d) then return vh.notify("Doors: this door is gone") end
  local locked, said = not (mine[id] and mine[id].want or not mine[id] and d.locked), "ok"
  for _, o in ipairs(wings(d, list)) do local s = set(o, locked) if s ~= "ok" and o.id == id then said = s end end
  local story = not locked and said ~= "no" and openPlace(d)
  vh.log(string.format("door %016X at %.1f %.1f %.1f: %s, %s, was %s%s", id, d.x, d.y, d.z, locked and "lock" or "unlock", said, d.locked and "locked" or "open", d.fixed and ", one the game keeps shut" or ""))
  vh.notify(said == "no" and "Doors: this door has no lock" or said == "wait" and "It is locked as soon as it is shut" or locked and "Locked" or story and "Unlocked, although the story kept it shut" or "Unlocked")
end

-- What you changed is looked after: a door that obeys once and is turned back by the game gets the order again for a while.
local function care(p, list)
  local seen = {}
  for _, d in ipairs(list) do seen[d.id] = d end
  for id, m in pairs(mine) do
    local d = seen[id]
    if flat(p, m) > AWAY then
      if cfg.back then giveBack(m) else mine[id] = nil end
    elseif d and d.locked == m.want then
      if not m.proven then vh.log(string.format("door %016X: it obeyed after %d ms", id, vh.ticks() - m.since)) end
      m.proven, m.tries = true, 0
    elseif d and (not m.want or shut(d)) then
      m.tries = m.tries + 1
      if m.tries > (m.proven and 40 or 6) then
        dead[id], mine[id] = true, nil
        if not m.proven then order(id, m.was) end
        vh.log(string.format("door %016X: %s", id, m.proven and "the game turns it back again and again, left to it" or "it did not obey"))
        vh.notify(m.proven and "Doors: the game wants this door as it was" or "Doors: this door does not obey")
      else order(id, m.want) end
    end
  end
end
local function look()
  if not known then knownPlaces() end
  local p, foot = free()
  if not p then
    near = nil closeKey()
    if vh.mission() == true then giveAllBack() end
    return
  end
  if inCell() then                             -- locked up: no key, and the doors are as the game had them
    near = nil closeKey()
    for _, m in pairs(mine) do giveBack(m) end
    return
  end
  -- "Give the lock back behind you" off: the place stays open and stays known, for a mission, "Give all locks back" and the switch of the mod
  if cfg.back then for _, q in pairs(places) do if flat(p, q) > AWAY + BEHIND then shutBack(q) end end end
  local list = around(p, next(mine) and AWAY + 5 or 6) or {}
  care(p, list)
  near = nil
  for _, d in ipairs(list) do
    if not near and foot and can(d) and flat(d, p) <= cfg.reach and math.abs(d.z - p.z) <= 2.5 then near = d end
  end
  if not near or not cfg.key then return closeKey() end
  local locked = near.locked
  if mine[near.id] then locked = mine[near.id].want end
  local sig = tostring(near.id) .. tostring(locked)
  if key and key.sig == sig then return end
  closeKey()
  local id = near.id
  local made = vh.prompt{text = locked and "Unlock the door" or "Lock the door", at = {x = near.x, y = near.y, z = p.z}, radius = cfg.reach + 1.5, on_use = function() turnKey(id) end}
  key = made and {id = made, sig = sig} or nil
end
vh.every(500, look)
vh.on("player_spawned", function() closeKey() giveAllBack() dead = {} end)
vh.on_stop(function() closeKey() giveAllBack() end)

local function all(locked)                   -- every door within 30 m
  if inCell() then return vh.notify(NO_CELL) end
  local p = free()
  if not p then return vh.notify(vh.mission() == true and "Doors: not during a mission" or "Doors: not now") end
  local done, no = 0, 0
  for _, d in ipairs(around(p, 30) or {}) do
    if d.locked ~= locked or mine[d.id] and mine[d.id].want ~= locked then
      if can(d) and set(d, locked) ~= "no" then done = done + 1 else no = no + 1 end
    end
  end
  vh.log(string.format("all within 30 m: %s, %d doors, %d not", locked and "lock" or "unlock", done, no))
  vh.notify(done == 0 and (locked and "Doors: none here to lock" or "Doors: none here to unlock") or (locked and "Doors locked: " or "Doors unlocked: ") .. done)
end

local page = vh.page("Doors")
page:section("Around you")
page:status("The next door", function()
  local p = free()
  if not p then return "Not now" end
  if inCell() then return "No key while you are locked up" end
  local d = (around(p, 30) or {})[1]
  return d and string.format("%.0f m, %s", d.far, d.locked and "locked" or "not locked") or "None within 30 m"
end)
page:status("Doors within 30 m", function()
  local p = free()
  local list, locked = p and around(p, 30), 0
  if not list then return "Not now" end
  for _, d in ipairs(list) do if d.locked then locked = locked + 1 end end
  return string.format("%d, %d of them locked", #list, locked)
end)
page:status("Changed by you", function() local c = 0 for _ in pairs(mine) do c = c + 1 end return tostring(c) end)
page:status("Place around you", function()
  local p = free()
  if not p then return "Not now" end
  local q = vh.has("places_near") and (vh.places_near(p.x, p.y, p.z, BEHIND) or {})[1]
  return not q and "None" or places[q.id] and "Opened by you" or q.shut and "Kept shut by the story" or "Open to the story"
end)
page:help("Shops, flats and halls the game has on its own list. The story opens some of them only later.")
page:action("Unlock all doors around you", function() all(false) end)
page:help("Every real door within 30 m.")
page:action("Lock all doors around you", function() all(true) end)
page:help("Every real door within 30 m. One that stands open is locked when it has fallen shut.")
page:action("Give all locks back", function() giveAllBack() dead = {} vh.notify("Every door has the lock it had") end)
cfg = page:settings({
  {id = "key", label = "Key at the door", section = "Settings", default = true, help = "Shows the key to lock or unlock when you stand before a door."},
  {id = "all", label = "Doors the game keeps shut, too", default = true, help = "Asks doors the game never opens by itself. Behind some of them is nothing."},
  {id = "story", label = "Places the story keeps shut, too", default = false, help = "In testing. With the door, the shop or flat behind it opens as well, before its time in the story. Not in missions, and not the places of the story itself."},
  {id = "reach", label = "How near you have to be", min = 1, max = 4, step = 0.5, default = 2, unit = "m"},
  {id = "back", label = "Give the lock back behind you", default = true, help = "60 m away each door is again as the game had it."},
})
page:section("Keys")
page:key("turn", "Lock or unlock the next door", nil, function()
  if near then return turnKey(near.id) end
  vh.notify(inCell() and NO_CELL or vh.mission() == true and "Doors: not during a mission" or "Doors: stand before a door first")
end)
page:info("Only real doors have a lock. Painted ones stay as they are, and in a mission nothing is changed.")
