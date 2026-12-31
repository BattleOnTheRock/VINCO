-- Enemy health bars: a thin red bar over the head of the people you fight. It empties with the health they lose, in
-- proportion to all they have. Armour lies over it in blue and is shot away first. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0). Only reads: ENTITY::GET_ENTITY_HEALTH and
-- GET_ENTITY_MAX_HEALTH, PED::IS_PED_IN_COMBAT, ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY.
-- Who gives up gets a pale bar: the status of the two tasks with raised hands says so (their numbers as in menu/ped_tasks_core.h).
-- And, only when you switch it on, the names of people another mod tells about: "marked_person" {who = tostring(ped), name, kind}, kind
-- "target", "hunter" or "rival" (Bounty sends the first two), every five seconds.

local cfg
local function n(name, ...) return vh.native(name, ...) end
local canDraw = vh.has("draw_rect") and vh.has("world_to_screen")
-- GTA VI's bone ids are the hash of the bone's name (joaat, in small letters). The first version of this mark hung on the
-- person's own place plus a guess and floated half a metre over the head (screenshot of 2026-12-21).
local HEAD = vh.joaat("skel_head")
local WHO = {"Who fights you", "Who fights you or was hurt by you", "Everyone near"}
local PALE = 0xDCE6F2F0                            -- somebody who gives up
local marked, nextScan, nextRead, logged = {}, 0, 0, false   -- marked: key -> {ped, now, late, max, gone}

-- The game often leaves killed people at 6 to 10 health without calling them dead; small animals have less from the start.
local function part(hp, max)
  if hp <= 0 or (hp <= 20 and max > 60) then return 0 end
  return math.min(1, hp / max)
end
-- Armour (2026-12-21): what the person wears, all slots together, as a part of what the slots can hold. The game keeps
-- it as "vitals" 0 to 5 (PED::VI_GET_PED_VITAL / VI_GET_PED_VITAL_MAX, the same values the menu's armour row fills).
local hasVital = true   -- false after the first call the game refuses
local function armourSlots(ped)   -- the slots that can hold anything, and their sum
  local slots, most = {}, 0
  if not hasVital then return slots, 0 end
  for slot = 0, 5 do
    local ok, max = pcall(n, "PED::VI_GET_PED_VITAL_MAX", ped, slot)
    if not ok then hasVital = false; vh.log("enemy bars: no armour values here (" .. tostring(max) .. ")"); return {}, 0 end
    if type(max) == "number" and max > 0 and max < 100000 then slots[#slots + 1] = slot; most = most + max end
  end
  return slots, most
end
local function armourNow(m)
  if not m.slots or #m.slots == 0 or m.armourMax <= 0 then return 0 end
  local sum = 0
  for _, slot in ipairs(m.slots) do
    local v = n("PED::VI_GET_PED_VITAL", m.ped, slot)
    if type(v) == "number" and v > 0 then sum = sum + v end
  end
  return math.min(1, sum / m.armourMax)
end
local HANDS_UP, AT_GUNPOINT, RUNS = 0x61, 0x6A, 1
local function givesUp(p) return n("TASK::GET_SCRIPT_TASK_STATUS", p, HANDS_UP, true) == RUNS or n("TASK::GET_SCRIPT_TASK_STATUS", p, AT_GUNPOINT, true) == RUNS end
local TINT = {target = 0xFFC26BFF, hunter = 0xFF8A7AFF, rival = 0xD6A8FFFF}
local named = {}                                   -- key -> {name, kind, at}
vh.on("marked_person", function(_, v)
  local now = vh.ticks()
  for key, w in pairs(named) do if now - w.at > 12000 then named[key] = nil end end      -- also while the names are off: the list never grows
  if type(v) == "table" and v.who and type(v.name) == "string" then named[tostring(v.who)] = {name = v.name:sub(1, 40), kind = v.kind, at = now} end
end)
local function nameOf(key)
  if not cfg.names then return nil end
  local w = named[key]
  if w and vh.ticks() - w.at > 12000 then named[key], w = nil, nil end
  return w
end
-- Who fights you: in Better Life the bundle looks once for all parts (vh.better.fighting); as a single mod this part asks the game itself.
local shared = vh.better and vh.better.fighting
local function scan(me, now)
  local seen, count = {}, 0
  local fights
  if shared then fights = select(2, shared(cfg.range, me)) end
  for _, p in ipairs(vh.nearby_people(cfg.range, 32)) do
    if count >= 12 then break end
    local key = tostring(p)
    local m = marked[key]
    local dead                                     -- asked only of those who have a bar or are to get one: a passer-by costs one question less
    if m then dead = n("ENTITY::IS_ENTITY_DEAD", p) end
    if m and not dead then m.up = givesUp(p) end
    local want = m ~= nil and (m.hurt or m.up) or nameOf(key) ~= nil
    if not dead and not want then
      want = cfg.who == 3
      if not want then if fights then want = fights[key] == true else want = n("PED::IS_PED_IN_COMBAT", p, me) end end
      if not want and cfg.who == 2 then want = n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, false) end
    end
    if want and dead == nil then dead = n("ENTITY::IS_ENTITY_DEAD", p) end
    if want and not dead then
      local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
      if type(max) == "number" and max > 0 then
        if not m then
          local v = part(n("ENTITY::GET_ENTITY_HEALTH", p), max)
          m = {ped = p, max = max, value = v, late = v, armour = 0}
          if v == 0 then m = nil
          else
            m.slots, m.armourMax = armourSlots(p)
            m.armour = armourNow(m)
            m.hadArmour = m.armour > 0.01
          end
        end
        if m then marked[key], seen[key], count = m, true, count + 1; m.max = math.max(max, 1) end
      end
    end
  end
  for key, m in pairs(marked) do
    if not seen[key] and not m.gone then m.gone = now + 500 end   -- dead or away: the empty bar stays half a second
    if seen[key] then m.gone = nil end
    if m.gone and now >= m.gone then marked[key] = nil end
  end
  if count > 0 and not logged then
    logged = true
    for _, m in pairs(marked) do vh.log(string.format("probe: %d bars, one at %.0f %% of %d health", count, m.value * 100, m.max)); break end
  end
end

if canDraw then
  local last = vh.ticks()
  vh.on_frame(function()
    local now = vh.ticks()
    if now < nextScan and next(marked) == nil then last = now return end      -- no bar and no look around due: the game is asked nothing
    local me = n("PLAYER::PLAYER_PED_ID")
    if not me then return end
    local dt = math.min(0.2, (now - last) / 1000)
    last = now
    if now >= nextScan then nextScan = now + 400; scan(me, now) end
    if next(marked) == nil then return end
    local read = now >= nextRead
    if read then nextRead = now + 100 end
    local mine = n("ENTITY::GET_ENTITY_COORDS", me, false)
    local items = {}
    for key, m in pairs(marked) do
      if not n("ENTITY::DOES_ENTITY_EXIST", m.ped) then marked[key] = nil
      else
        if read then
          local was, wasArmour = m.value, m.armour
          m.value = n("ENTITY::IS_ENTITY_DEAD", m.ped) and 0 or part(n("ENTITY::GET_ENTITY_HEALTH", m.ped), m.max)
          m.armour = m.value > 0 and armourNow(m) or 0
          if m.value < was or m.armour < wasArmour - 0.001 then m.hurt = true; m.hitAt = now end
        end
        if m.late > m.value then m.late = math.max(m.value, m.late - dt * 0.7) else m.late = m.value end
        if (cfg.full or m.value < 0.995 or m.hurt or m.up or nameOf(key)) and n("ENTITY::IS_ENTITY_ON_SCREEN", m.ped) then
          local at, up = n("PED::GET_PED_BONE_COORDS", m.ped, HEAD, {x = 0, y = 0, z = 0}), 0.27
          if not at or (at.x == 0 and at.y == 0) then at, up = n("ENTITY::GET_ENTITY_COORDS", m.ped, false), 0.5 end
          local d = math.sqrt((at.x - mine.x) ^ 2 + (at.y - mine.y) ^ 2 + (at.z - mine.z) ^ 2)
          local sx, sy = vh.world_to_screen(at.x, at.y, at.z + up)
          if sx then
            -- who comes first: the one nearest to the crosshair; a hit in the last second and a half counts as nearer
            local aim = math.sqrt(((sx - 0.5) * 16 / 9) ^ 2 + (sy - 0.5) ^ 2)
            if m.hitAt and now - m.hitAt < 1500 then aim = aim * 0.4 end
            items[#items + 1] = {m = m, name = nameOf(key), sx = sx, sy = sy, d = d, aim = aim}
          end
        end
      end
    end
    -- Many enemies (2026-12-21, reported: the bars lay over each other and could not be told apart). No stacking:
    -- the bars are handed out from the crosshair outwards. Whoever would cover a bar already drawn gets a small
    -- square over the head instead - red as full as the health, a blue edge while armour is left - and turns into a
    -- bar the moment you aim near it or hit it.
    table.sort(items, function(a, b) return a.aim < b.aim end)
    local taken = {}
    for _, it in ipairs(items) do
      local m = it.m
      local w = cfg.width / 1000 * math.max(0.45, math.min(1, 9 / math.max(it.d, 1)))
      local h, x, y = 0.0032, it.sx - w / 2, it.sy
      local free = true
      for _, r in ipairs(taken) do
        if x < r[1] + r[3] + 0.004 and r[1] < x + w + 0.004 and math.abs(y - r[2]) < 0.014 then free = false; break end
      end
      if free then
        taken[#taken + 1] = {x, y, w}
        local ax = 0.0005
        vh.draw_rect(x - ax, y - 0.0009, w + 2 * ax, h + 0.0018, 0x00000090)
        if m.late > m.value + 0.002 then vh.draw_rect(x + w * m.value, y, w * (m.late - m.value), h, 0xFFC9C9A0) end
        if m.value > 0.004 then vh.draw_rect(x, y, w * m.value, h, m.up and PALE or 0xE33434F0) end
        -- armour lies over the health in blue and goes first: the red shows from the right as it is shot away
        if m.armour > 0.004 then vh.draw_rect(x, y, w * m.armour, h, 0x3D8BFFF8) end
      else
        local s = 0.0052
        local sw = s * 9 / 16
        local dx, dy = it.sx - sw / 2, y - s / 2 + 0.0016
        vh.draw_rect(dx - 0.0006, dy - 0.0011, sw + 0.0012, s + 0.0022, m.armour > 0.004 and 0x3D8BFFE0 or 0x00000090)
        vh.draw_rect(dx, dy, sw, s, 0x2A0C0CE0)
        if m.value > 0.004 then vh.draw_rect(dx, dy + s * (1 - m.value), sw, s * m.value, m.up and PALE or 0xE33434F0) end
      end
      if it.name and vh.has("draw_text") then
        local w = it.name                         -- its words are looked up once: a new telling every five seconds brings a new entry
        w.words = w.words or vh.translate(w.name) or w.name
        vh.draw_text(w.words, it.sx, y - 0.021, 0.014, TINT[w.kind] or 0xF2F2F7FF, 1)
      end
    end
  end)
end

local page = vh.page("Enemy health bars")
local function count() local c = 0; for _ in pairs(marked) do c = c + 1 end; return c end
page:status("Bars right now", function() return count() == 0 and "none" or count() end)
page:status("Of them giving up", function() local c = 0 for _, m in pairs(marked) do if m.up then c = c + 1 end end return c == 0 and "nobody" or c end)
local LIST = {
  {id = "who", label = "Show over", section = "Settings", options = WHO, default = 2},
  {id = "range", label = "Range", min = 10, max = 100, step = 10, default = 50, unit = "m"},
  {id = "width", label = "Bar width", min = 20, max = 80, step = 5, default = 40},
  {id = "full", label = "Also over unhurt enemies", default = true, help = "OFF: the bar appears with the first hit."},
  {id = "names", label = "Names of targets and hunters", default = false, help = "Whom you hunt for the bail office, and who hunts you: with a name over the bar, before anybody fights."},
}
if page.settings then cfg = page:settings(LIST)
else cfg = {}; for _, e in ipairs(LIST) do cfg[e.id] = e.default end end
if not canDraw then page:info("This needs VINCO's menu: drawing on the screen is missing here.") end
