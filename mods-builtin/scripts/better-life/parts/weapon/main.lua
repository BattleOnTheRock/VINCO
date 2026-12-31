-- Weapon display and crosshair. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- The game draws its crosshair and its ammunition in the same layer as the rest of its HUD, so both go when that is
-- hidden. With VINCO's menu this part shows the menu's Weapon widget (name, class, calibre, magazine, spare rounds) and
-- the menu's crosshair, and puts both choices back when it goes off. Without the menu it draws a plain dot while aiming.
-- Whether the gun in your hand has its permit is known only where Gun permits runs ("gun_law" {list = {{key, state, why}}}).
-- How dirty your guns are is known only where Hardcore counts the shots ("gun_wear" {shots, risk}); the game tells it no mod.

local page = vh.page("Weapon display and crosshair")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local ROWS = {
  {id = "show", row = "Weapon widget", label = "Weapon display", options = {"Off", "While a gun is in hand", "Always"}, default = 2},
  {id = "cross", row = "Crosshair", label = "Crosshair", options = {"Off", "While the game's HUD is hidden", "Always"}, default = 2},
  {id = "look", row = "Crosshair look", label = "Crosshair look", options = {"Dot", "Cross", "Cross and dot", "Circle and dot"}, default = 2},
  {id = "size", row = "Crosshair size", label = "Crosshair size", options = {"Small", "Medium", "Large"}, default = 2},
}
local before = {}
local function apply(r)
  if not hosted then return end
  local ok, was = vh.row_state("View", r.row)
  if not ok then vh.log("weapon: " .. tostring(was)); return end
  if before[r.id] == nil then before[r.id] = was end
  if was ~= r.value then vh.row("View", r.row, r.value) end
end
-- What you chose here are settings: kept as "cfg.show" and so on, which a loaded save leaves alone ("show", "cross", "look", "size",
-- "papers" and "warn" until 2026-12-26, which went back to what they were in that save).
local function kept(id, default)
  local v = vh.store.get("cfg." .. id, nil)
  if v == nil then v = vh.store.get(id, default) end
  return v
end
for _, r in ipairs(ROWS) do
  r.value = kept(r.id, r.default)
  page:choice(r.label, r.options, r.value, function(i) r.value = i; vh.store.set("cfg." .. r.id, i); apply(r) end)
  apply(r)
end
if page.help then page:help("The crosshair shows while you aim and turns red over someone who fights you. Move the weapon display with Move widgets with the mouse.") end
if not hosted and vh.has("draw_rect") then
  vh.on_frame(function()
    if ROWS[2].value == 1 or not n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) then return end
    vh.draw_rect(0.4985, 0.4973, 0.003, 0.0054, 0x000000A0)
    vh.draw_rect(0.4990, 0.4982, 0.002, 0.0036, 0xF5F7FAFF)
  end)
end
-- The condition: heard from Hardcore, forgotten when it stops telling.
local wear                                         -- {shots, risk, at}
vh.on("gun_wear", function(_, v) if type(v) == "table" and tonumber(v.shots) then wear = {shots = math.max(0, tonumber(v.shots)), risk = tonumber(v.risk) or 0, at = vh.ticks()} end end)
local function condition()                         -- words, risk
  if not wear or vh.ticks() - wear.at > 20000 then return nil end
  return wear.risk <= 0 and "clean" or wear.risk < 2 and "dirty" or "very dirty: clean it", wear.risk
end
if page.status then
  page:status("Condition", function() return condition() or "only with Hardcore and its switch Guns can jam" end)
  page:status("Shots since the last cleaning", function() return condition() and wear.shots or "-" end)
end
-- The permit: heard from Gun permits, forgotten when it stops telling.
local law                                          -- {list = key -> entry, at}
vh.on("gun_law", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  law = v.off ~= true and {list = {}, at = vh.ticks()} or nil
  for _, g in ipairs(v.list) do if law and type(g) == "table" and math.tointeger(g.key) then law.list[math.tointeger(g.key)] = g end end
end)
local STATE = {free = "in order", waiting = "not released yet", locked = "no valid permit"}
local function papers()                            -- words, and whether something is wrong
  if not law or vh.ticks() - law.at > 25000 then return nil end
  local p = n("PLAYER::PLAYER_PED_ID")
  local key = p and vh.has("weapon") and vh.weapon(p)
  local g = math.type(key) == "integer" and law.list[key & 0xFFFFFFFF]
  if not g or not STATE[g.state] then return "none needed", false end
  return STATE[g.state], g.state ~= "free"
end
if page.status then page:status("Permit for the gun in your hand", function() return papers() or "only with Gun permits" end) end
local ask = kept("papers", false) == true
page:toggle("Say on the screen when its permit is missing", ask, function(on) ask = on; vh.store.set("cfg.papers", on) end)
local warn = kept("warn", false) == true
page:toggle("Say on the screen when it is dirty", warn, function(on) warn = on; vh.store.set("cfg.warn", on) end)
if vh.has("draw_text") then
  vh.on_frame(function()
    if not (warn and wear) and not (ask and law) or vh.has("paused") and vh.paused() then return end
    local words, risk = nil, 0
    if ask then local w, wrong = papers(); if wrong then words, risk = w, 1 end end
    if not words and warn then words, risk = condition() end      -- one line only: the permit comes first
    if not words or risk <= 0 then return end
    local p = n("PLAYER::PLAYER_PED_ID")
    if not p or not n("WEAPON::IS_PED_ARMED", p, 4) then return end      -- 4: a firearm
    local x, y, align = 0.985, 0.93, 2
    if vh.has("shown") then                        -- beside the menu's weapon widget; that corner is the speedometer's
      local on, at = vh.shown("ammunition")
      if on and at then x, y, align = at.x > 0.5 and at.x - 0.008 or at.x + at.w + 0.008, at.y + at.h / 2 - 0.010, at.x > 0.5 and 2 or 0 end
    end
    vh.draw_text((vh.translate("Your gun") or "Your gun") .. ": " .. (vh.translate(words) or words), x, y, 0.016, risk < 2 and 0xFFC26BFF or 0xFF6B6BFF, align)
  end)
end
if vh.has("on_stop") then
  vh.on_stop(function() for _, r in ipairs(ROWS) do if before[r.id] ~= nil then vh.row("View", r.row, before[r.id]) end end end)
end
