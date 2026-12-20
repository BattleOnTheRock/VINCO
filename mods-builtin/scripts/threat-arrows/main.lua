-- Threat arrows: arrows at the edge of the screen for people fighting you outside your view. Built-in mod of VINCO
-- (MIT), off until you switch it on in MODS > Built-in; in testing. Only the game's own state: the people come from the
-- menu's People scan (vh.nearby_people, every 400 ms), and a person counts when the game says it is in combat with you
-- (PED::IS_PED_IN_COMBAT). Idea after Riptide's off-screen threat arrows (MIT).

local RANGE = {30, 60, 120}
local SIZE = {0.035, 0.05, 0.07}
local cfg = vh.store.get("cfg", {range = 2, size = 2, dist = true, onScreen = false})
local function save() vh.store.set("cfg", cfg) end
local function n(name, ...) return vh.native(name, ...) end

local threats, nextScan, logged = {}, 0, false

local function scan(me)
  threats = {}
  for _, p in ipairs(vh.nearby_people(RANGE[cfg.range] or 60, 32)) do
    if #threats >= 12 then break end
    if not n("ENTITY::IS_ENTITY_DEAD", p) and n("PED::IS_PED_IN_COMBAT", p, me) then threats[#threats + 1] = p end
  end
  if #threats > 0 and not logged then
    logged = true
    vh.log(string.format("probe: %d people fighting you in %d m", #threats, RANGE[cfg.range] or 60))
  end
end

vh.on_frame(function()
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me then return end
  local now = vh.ticks()
  if now >= nextScan then nextScan = now + 400; scan(me) end
  if #threats == 0 then return end
  local mine = n("ENTITY::GET_ENTITY_COORDS", me, false)
  local yaw = n("CAM::GET_GAMEPLAY_CAM_ROT", 2).z
  local size = SIZE[cfg.size] or 0.05
  for _, p in ipairs(threats) do
    if n("ENTITY::DOES_ENTITY_EXIST", p) then
      local at = n("ENTITY::GET_ENTITY_COORDS", p, false)
      local dx, dy = at.x - mine.x, at.y - mine.y
      local d = math.sqrt(dx * dx + dy * dy)
      local seen = n("ENTITY::IS_ENTITY_ON_SCREEN", p)
      if not seen then
        -- bearing as the game counts it (0 north, growing to the left), then clockwise from up on the screen
        local rel = -(math.deg(math.atan(-dx, dy)) - yaw)
        local a = math.rad(rel)
        local x, y = 0.5 + math.sin(a) * 0.42, 0.5 - math.cos(a) * 0.40
        vh.draw_rect(x - size * 0.32, y - size * 0.55, size * 0.64, size * 1.1, 0xD0303070)
        vh.draw_arrow(x, y, size, rel, 1)
        if cfg.dist then vh.draw_text(string.format("%d m", math.floor(d + 0.5)), x, y + size * 0.6, 0.018, 0xFFFFFFE6, 1) end
      elseif cfg.onScreen then
        local sx, sy = vh.world_to_screen(at.x, at.y, at.z + 1.1)
        if sx then vh.draw_rect(sx - 0.004, sy - 0.007, 0.008, 0.014, 0xE03030E6) end
      end
    end
  end
end)

local page = vh.page("Threat arrows")
page:info("Arrows at the screen's edge point to people fighting you outside your view (in testing).")
page:choice("Range", {"30 m", "60 m", "120 m"}, cfg.range, function(i) cfg.range = i; save() end)
page:choice("Arrow size", {"Small", "Medium", "Large"}, cfg.size, function(i) cfg.size = i; save() end)
page:toggle("Show the distance", cfg.dist, function(on) cfg.dist = on; save() end)
page:toggle("Red dot over those you can see", cfg.onScreen, function(on) cfg.onScreen = on; save() end)
