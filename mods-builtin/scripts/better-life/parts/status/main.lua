-- Status display. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- With VINCO's menu it shows the menu's Status widget (health, stamina, focus, the needs' bars and marks for what is
-- bad or good) and puts that switch back as it was when it goes off. Without the menu it draws two plain bars itself:
-- health and stamina, read from the game.
-- "Only what is missing" puts the menu's widget away and draws a line only for what stands under 35 % (gone again at 45 %), and
-- signs for training, mood and probation: training and mood from Needs (event "body"), probation from the police or the court
-- (event "record"). Nothing is wrong: nothing is on the screen.

local page = vh.page("Status display")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local canDraw = vh.has("draw_rect") and vh.has("draw_text")
local LAYOUTS = {"Rows", "Compact", "Rings"}
local cfg = vh.store.get("cfg", {layout = 1, place = 1})
cfg.missing = cfg.missing == true
cfg.signs = cfg.signs ~= false
local function save() vh.store.set("cfg", cfg) end

-- It tells of the menu, not of a save: kept as "cfg.before", which a loaded save leaves alone ("before" until 2026-12-26).
local before = vh.store.get("cfg.before", nil) or vh.store.get("before", {})      -- how the rows stood; kept, for when the game ends without a goodbye
if type(before) ~= "table" then before = {} end
if vh.store.get("before", nil) ~= nil then vh.store.delete("before") if next(before) then vh.store.set("cfg.before", before) end end
local function menuRow(row, value)
  local ok, was = vh.row_state("View", row)
  if not ok then vh.log("status: View > " .. row .. ": " .. tostring(was)); return false end
  if before[row] == nil then before[row] = was; vh.store.set("cfg.before", before) end
  if was ~= value then vh.row("View", row, value) end
  return true
end
local function menuBack()
  for row, was in pairs(before) do vh.row("View", row, was) end
  before = {}
  vh.store.delete("cfg.before")
end
local widget = false
local function apply()
  if not hosted then return end
  if cfg.missing then menuRow("Status widget", false); widget = false; return end
  widget = menuRow("Status widget", true)
  if widget then menuRow("Status widget layout", cfg.layout) end
end

local health, stamina = 1, nil
vh.every(500, function()
  if widget and not cfg.missing then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or me == 0 then return end
  local hp, max = n("ENTITY::GET_ENTITY_HEALTH", me), n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false)
  if type(hp) == "number" and type(max) == "number" and max > 1 then health = math.max(0, math.min(1, hp / max)) end
  local s, m = n("PED::_GET_PED_STAMINA", me), n("PED::_GET_PED_MAX_STAMINA", me)
  stamina = (type(s) == "number" and type(m) == "number" and m > 0.01) and math.max(0, math.min(1, s / m)) or nil
end)

-- ---- only what is missing
local body, bodyAt, probation, told = {}, -99999, 0, {}      -- told: who keeps a record of you -> days of probation
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
vh.on("record", function(_, v)
  if type(v) ~= "table" then return end
  told[tostring(v.from)] = tonumber(v.probation) or 0
  probation = 0
  for _, days in pairs(told) do probation = math.max(probation, days) end
end)
local function ask() if cfg.missing and cfg.signs then vh.emit("record_ask", {from = "status"}) end end
local low = {}                                    -- id -> true: on the screen until it is well again
local lines = {}                                  -- what the frame draws: {label, share or nil, words, colour}
local RED, AMBER, GREEN = 0xFF6B6BFF, 0xFFC26BFF, 0x7CF0B4FF
local function signs()
  local out = {}
  if vh.ticks() - bodyAt < 15000 then
    local stress, sore = tonumber(body.stress) or 0, tonumber(body.sore) or 0
    if stress >= 80 then out[#out + 1] = {"Mood", nil, "at the end of your nerves", RED} elseif stress >= 55 then out[#out + 1] = {"Mood", nil, "nervous", AMBER} end
    if sore > 0 then out[#out + 1] = {"Training", nil, "sore, " .. math.floor(sore) .. " h", AMBER}
    elseif math.max(tonumber(body.power) or 0, tonumber(body.stamina) or 0, tonumber(body.lungs) or 0) >= 50 then out[#out + 1] = {"Training", nil, "in good shape", GREEN} end
  end
  if probation > 0 then out[#out + 1] = {"On probation", nil, probation == 1 and "1 day more" or math.floor(probation) .. " days more", AMBER} end
  return out
end
local function missing()
  local list = {}
  if vh.has("shown") then vh.shown("values", true) end                      -- these lines are the home of hunger, thirst and rest now
  local theirs = vh.has("shown") and vh.shown("health")                      -- somebody switched the menu's widget on again: it has the values
  local function value(id, label, v)
    if not v or theirs then low[id] = nil return end
    low[id] = v < 0.35 or low[id] and v < 0.45 or nil
    if low[id] then list[#list + 1] = {label, v, nil, v < 0.15 and RED or AMBER} end
  end
  value("health", "Health", health) value("stamina", "Stamina", stamina)
  local level = vh.better and vh.better.level
  for _, b in ipairs({{"food", "Food"}, {"drink", "Water"}, {"rest", "Rest"}}) do value(b[1], b[2], level and level(b[1]) or nil) end
  if cfg.signs then for _, s in ipairs(signs()) do list[#list + 1] = s end end
  lines = list
end
vh.every(60000, ask)
vh.on("player_spawned", function() told, probation = {}, 0; ask() end)
vh.every(500, function() if cfg.missing then missing() elseif #lines > 0 then lines = {} end end)

local PLACE = {{0.015, 0.93}, {0.015, 0.05}, {0.44, 0.95}}   -- bottom left, top left, bottom centre
if canDraw then
  vh.on_frame(function()
    if widget or not cfg.missing and vh.has("shown") and vh.shown("health") then return end
    local p = PLACE[cfg.place] or PLACE[1]
    if cfg.missing then
      local up = p[2] > 0.5 and #lines - 1 or 0      -- at the bottom the lines grow upwards
      for i, l in ipairs(lines) do
        local y = p[2] + (i - 1 - up) * 0.022
        vh.draw_text(l[1], p[1], y - 0.004, 0.013, 0xF2F5F8FF, 0)
        if l[2] then
          vh.draw_rect(p[1] + 0.045, y + 0.003, 0.075, 0.006, 0xFFFFFF30)
          if l[2] > 0.005 then vh.draw_rect(p[1] + 0.045, y + 0.003, 0.075 * l[2], 0.006, l[4]) end
        else vh.draw_text(l[3], p[1] + 0.045, y - 0.004, 0.013, l[4], 0) end
      end
      return
    end
    local function bar(row, label, v, rgba)
      local y = p[2] + row * 0.022
      vh.draw_text(label, p[1], y - 0.004, 0.013, 0xF2F5F8FF, 0)
      vh.draw_rect(p[1] + 0.045, y + 0.003, 0.075, 0.006, 0xFFFFFF30)
      if v > 0.005 then vh.draw_rect(p[1] + 0.045, y + 0.003, 0.075 * v, 0.006, v < 0.25 and 0xFF6B6BFF or rgba) end
    end
    bar(0, "Health", health, 0x7CF0B4FF)
    if stamina then bar(1, "Stamina", stamina, 0x6FB7FFFF) end
  end)
end

if hosted then
  page:choice("Layout", LAYOUTS, cfg.layout, function(i) cfg.layout = i; save(); apply() end)
  if page.help then page:help("The widget's look (four designs), size, opacity and place: Move widgets with the mouse on the Better Life panel, then click the Status widget. Switch Needs on as well and hunger, thirst and rest join the bars.") end
else
  page:choice("Place", {"Bottom left", "Top left", "Bottom centre"}, cfg.place, function(i) cfg.place = i; save() end)
  page:info("Without VINCO's menu this part draws two plain bars: health and stamina.")
end

if canDraw then
  page:toggle("Only what is missing", cfg.missing, function(v) cfg.missing = v; save(); low, lines = {}, {}; ask(); apply() end)
  if page.help then page:help("A line appears for what stands under 35 %, and goes again when it is well. All is well: nothing is on the screen. The menu's widget is put away meanwhile.") end
  page:toggle("Signs for training, mood and probation", cfg.signs, function(v) cfg.signs = v; save() end)
  if hosted then page:choice("Place of these lines", {"Bottom left", "Top left", "Bottom centre"}, cfg.place, function(i) cfg.place = i; save() end) end
end

apply()
if vh.has("on_stop") then vh.on_stop(function() if hosted then menuBack() end end) end
