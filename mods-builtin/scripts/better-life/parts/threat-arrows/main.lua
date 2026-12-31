-- Threat arrows: small red arrows round the middle of the screen for people fighting you outside your view. A mod of its
-- own until 2026-12-21, now a part of Better Life (VINCO, PolyForm Noncommercial 1.0.0). Only the game's own state: the people come from the menu's
-- People scan (vh.nearby_people, every 400 ms), and a person counts when the game says it is in combat with you
-- (PED::IS_PED_IN_COMBAT).
-- Three warnings before the first attack, all off until you want them, in amber instead of red: the bounty hunters of the mod Bounty as they
-- come ("marked_person", kind "hunter"), and your dog, when it is beside you ("with", kind "pet"): who comes near with a weapon in the hand.
-- The third is an officer who has seen the gun in your hand (kind "officer", from Gun permits).
-- 2026-12-21, reported as too big and clumsy: thin red darts (vh.draw_mark), one per direction, the far ones fainter.

local cfg
local function n(name, ...) return vh.native(name, ...) end
local hasMark = vh.has("draw_mark")
local function distText(d)   -- in the menu's units
  if vh.units() == "imperial" then return string.format("%d yd", math.floor(d * 1.0936 + 0.5)) end
  return string.format("%d m", math.floor(d + 0.5))
end
local threats, nextScan, logged = {}, 0, false
local early = {}                                   -- as threats, before they fight: {ped, why = "hunter"/"dog"/"officer"}
local hunters, officers, dogAt, askAt = {}, {}, nil, -1e9
vh.on("marked_person", function(_, v)
  local list = type(v) == "table" and v.who and (v.kind == "hunter" and hunters or v.kind == "officer" and officers)
  if not list then return end
  local now = vh.ticks()
  for k, t in pairs(list) do if now - t > 60000 then list[k] = nil end end      -- here, not only with the warnings on: the lists never grow
  list[tostring(v.who)] = now
end)
vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" then dogAt = (tonumber(v.n) or 0) > 0 and vh.ticks() or nil end end)
local function dog() return dogAt ~= nil and vh.ticks() - dogAt < 90000 end
local DOG = 25                                     -- metres a dog notices somebody
local function police(p)
  local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
  return name:find("police", 1, true) or name:find("cop", 1, true) or name:find("swat", 1, true) or name:find("guard", 1, true)
    or (n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p) or 0) & 0xFFFFFFFF == 0xA49E591C      -- the group COP: many officers have no such name
end
local function lookOut(me)                         -- before they fight
  early = {}
  if not cfg.hunters and not cfg.dog and not cfg.officers then return end
  local now = vh.ticks()
  for _, list in ipairs({hunters, officers}) do for k, t in pairs(list) do if now - t > 60000 then list[k] = nil end end end
  if now - askAt > 30000 then askAt = now; vh.emit("with_ask", {}) end      -- is the dog still there
  local mine = n("ENTITY::GET_ENTITY_COORDS", me, false)
  local side = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
  for _, p in ipairs(vh.nearby_people(120, 48)) do
    if #early >= 6 then break end
    if not n("ENTITY::IS_ENTITY_DEAD", p) and not n("PED::IS_PED_IN_COMBAT", p, me) then
      local told, cop = hunters[tostring(p)], officers[tostring(p)]
      if cfg.hunters and told and now - told < 12000 then early[#early + 1] = {ped = p, why = "hunter"}
      elseif cfg.officers and cop and now - cop < 3000 then early[#early + 1] = {ped = p, why = "officer"}
      elseif cfg.dog and dog() then
        local at = n("ENTITY::GET_ENTITY_COORDS", p, false)
        if (at.x - mine.x) ^ 2 + (at.y - mine.y) ^ 2 < DOG * DOG and n("WEAPON::IS_PED_ARMED", p, 7) == true and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p) ~= side and
          not (vh.has("story_person") and vh.story_person(p)) and not police(p) then early[#early + 1] = {ped = p, why = "dog"} end
      end
    end
  end
end

-- Who fights you: in Better Life the bundle looks once for all parts (vh.better.fighting); as a single mod this part asks the game itself.
local shared = vh.better and vh.better.fighting
local function scan(me)
  threats = {}
  if shared then
    for _, p in ipairs((shared(cfg.range, me))) do
      if #threats >= 12 then break end
      threats[#threats + 1] = p
    end
  else
    for _, p in ipairs(vh.nearby_people(cfg.range, 32)) do
      if #threats >= 12 then break end
      if n("PED::IS_PED_IN_COMBAT", p, me) and not n("ENTITY::IS_ENTITY_DEAD", p) then threats[#threats + 1] = p end      -- a passer-by: one question
    end
  end
  if #threats > 0 and not logged then
    logged = true
    vh.log(string.format("probe: %d people fighting you in %d m", #threats, math.floor(cfg.range)))
  end
end

vh.on_frame(function()
  local now = vh.ticks()
  if now < nextScan and #threats == 0 and #early == 0 then return end      -- nobody to point at and no look around due: the game is asked nothing
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me then return end
  if now >= nextScan then nextScan = now + 400; scan(me); lookOut(me) end
  if #threats == 0 and #early == 0 then return end
  local mine = n("ENTITY::GET_ENTITY_COORDS", me, false)
  -- Where the camera looks, on the ground plane. 2026-12-21, reported: arrows pointed in directions that made no
  -- sense. The camera's rotation value was trusted for that; now the direction is taken from where the camera stands
  -- (it looks at you from behind), and the rotation is only the fallback in first person.
  local fx, fy
  local cam = n("CAM::GET_GAMEPLAY_CAM_COORD")
  if type(cam) == "table" then
    local cx, cy = mine.x - cam.x, mine.y - cam.y
    local len = math.sqrt(cx * cx + cy * cy)
    if len > 0.6 then fx, fy = cx / len, cy / len end
  end
  if not fx then
    local yaw = n("CAM::GET_GAMEPLAY_CAM_ROT", 2).z   -- radians
    fx, fy = -math.sin(yaw), math.cos(yaw)
  end
  local list = {}
  local function add(p, before)
    if n("ENTITY::DOES_ENTITY_EXIST", p) and not n("ENTITY::IS_ENTITY_ON_SCREEN", p) then
      local at = n("ENTITY::GET_ENTITY_COORDS", p, false)
      local dx, dy = at.x - mine.x, at.y - mine.y
      -- clockwise from straight ahead: ahead = along the view, right = the view turned a quarter to the right
      list[#list + 1] = {early = before, d = math.sqrt(dx * dx + dy * dy), rel = math.deg(math.atan(dx * fy - dy * fx, dx * fx + dy * fy))}
    end
  end
  for _, p in ipairs(threats) do add(p, false) end
  for _, e in ipairs(early) do add(e.ped, true) end
  table.sort(list, function(a, b) if a.early ~= b.early then return b.early end return a.d < b.d end)      -- who fights already comes first
  local shown, size, out = {}, cfg.size / 1000, cfg.edge / 100
  for _, t in ipairs(list) do
    local free = true
    for _, r in ipairs(shown) do
      if math.abs((t.rel - r + 180) % 360 - 180) < 7 then free = false end   -- the nearer one already points there
    end
    if free then
      shown[#shown + 1] = t.rel
      local a = math.rad(t.rel)
      -- on the edge of the screen (2026-12-21, they stood in the middle of the picture): the point where the
      -- direction leaves a frame that keeps a small margin; "Distance from the middle" under 100 % pulls it inwards
      local hx, hy = 0.47 * out, 0.45 * out
      local vx, vy = math.sin(a) * 16 / 9, -math.cos(a)
      local k = math.min(hx * 16 / 9 / math.max(math.abs(vx), 1e-4), hy / math.max(math.abs(vy), 1e-4))
      local x, y = 0.5 + vx * k * 9 / 16, 0.5 + vy * k
      local near = 1 - math.min(1, t.d / (t.early and 120 or cfg.range))
      if hasMark then
        vh.draw_mark(x, y, size * (0.9 + 0.3 * near), t.rel, (t.early and 0xFFB23E00 or 0xF03A3A00) + math.floor((0.78 + 0.20 * near) * 255))
      else vh.draw_arrow(x, y, size, t.rel, 0.78 + 0.20 * near) end
      if cfg.dist then
        vh.draw_text(distText(t.d), x - math.sin(a) * 0.032 * 9 / 16, y + math.cos(a) * 0.032 - 0.006, 0.011, 0xFFFFFFB0, 1)
      end
    end
  end
end)

local page = vh.page("Threat arrows")
page:status("Fighting you right now", function() return #threats == 0 and "nobody" or #threats end)
page:status("Coming, not fighting yet", function() return #early == 0 and "nobody" or #early end)
if page.help then page:help("The game decides: it is asked for its own combat state. Nobody is marked who only looks dangerous.") end
local LIST = {
  {id = "range", label = "Range", section = "Settings", min = 20, max = 120, step = 10, default = 60, unit = "m"},
  {id = "size", label = "Arrow size", min = 10, max = 50, step = 2, default = 30},
  {id = "edge", label = "Distance from the middle", min = 30, max = 100, step = 5, default = 100, unit = "%", help = "At 100 % the arrows stand at the edge of the screen; less brings them closer to the middle."},
  {id = "dist", label = "Show the distance", default = false},
  {id = "hunters", label = "Bounty hunters as they come", default = false, help = "An amber arrow before they are with you. The mod Bounty sends them."},
  {id = "dog", label = "The dog warns you", default = false, help = "With your dog beside you: an amber arrow for somebody within 25 metres who carries a weapon in the hand. Not for police and guards."},
  {id = "officers", label = "Officers who see your gun", default = false, help = "An amber arrow to an officer who has seen the gun in your hand. It comes from Gun permits."},
}
if vh.has("page.settings") or page.settings then cfg = page:settings(LIST)
else cfg = {}; for _, e in ipairs(LIST) do cfg[e.id] = e.default end end
