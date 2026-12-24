-- Game HUD automatic. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- Better Life brings its own displays; this part takes the game's away while they are on and puts them back after.
--   The game's HUD (health, stamina, armour, weapon, wanted stars ...): hidden while the Status display is on.
--   The game's minimap: your choice - kept, hidden while Route arrows and the speedometer are both on and you drive,
--   or hidden all the time. The game draws it only together with its HUD: while that is hidden the map is gone as well.
-- It uses two rows of VINCO's menu (ME > View: "Hide the game's HUD", "Hide the game's minimap"), which skip the
-- game's drawing of that layer. The game has no way to hide single HUD parts from a mod yet: the layer goes as a
-- whole. Every row is put back as it was when the part goes off.
-- In a mission both come back: only the game shows the objective, its marks and whom you have to follow. The same while the game
-- does not say whether one runs.
-- Profiles (off until you want them): four situations, each with a choice of its own that goes before the two above.

local page = vh.page("Game HUD automatic")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local cfg = vh.store.get("cfg", {hud = 2, map = 1})
if cfg.missions == nil then cfg.missions = true end
local function save() vh.store.set("cfg", cfg) end
local HUD = {"Keep the game's HUD", "Hide it while the Status display is on", "Hide it always"}
local MAP = {"Keep the game's minimap", "Hide it while I drive by the arrows", "Hide it always"}
local ROW = {hud = "Hide the game's HUD", map = "Hide the game's minimap"}

local before, state, why = {}, {hud = false, map = false}, {}
local reason                                     -- why both are back, for the log
local function set(key, want)
  if not hosted then return end
  local ok, was = vh.row_state("View", ROW[key])
  if not ok then why[key] = tostring(was); return end
  if before[key] == nil then before[key] = was end
  if was ~= want then
    local done, err = vh.row("View", ROW[key], want)
    if not done then why[key] = tostring(err); return end
    vh.log("gamehud: " .. (key == "hud" and "HUD" or "minimap") .. (want and " away" or " back" .. (reason and ", " .. reason or "")))
  end
  why[key], state[key] = nil, want
end
local function back()
  if not hosted then return end
  for key, was in pairs(before) do vh.row("View", ROW[key], was) end
  before, state = {}, {hud = false, map = false}
end

local function driving()
  local me = n("PLAYER::PLAYER_PED_ID")
  local v = me and me ~= 0 and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  return v ~= nil and v ~= false and v ~= 0
end
local function wanted()
  local running = vh.better and vh.better.running or function() return false end
  local hud = cfg.hud == 3 or (cfg.hud == 2 and running("status"))
  local map = cfg.map == 3 or (cfg.map == 2 and running("route-arrows") and running("dashboard") and driving())
  return hud, map
end
-- ---------------------------------------------------------------- the four situations
local SITUATIONS = {{"foot", "On foot", 1}, {"fight", "In a fight", 2}, {"car", "At the wheel", 1}, {"photo", "Taking pictures", 5}}      -- id, words, default
local PROFILE = {"As set above", "Show both", "Hide the HUD", "Hide the minimap", "Hide both"}
if type(cfg.profile) ~= "table" then cfg.profile = {} end
local fightAt, now_ = -1e9, "foot"
local function situation()
  if hosted then                                   -- Photo mode and Clean recording mode: nothing of anybody belongs in the picture
    local ok, clean = vh.row_state("View", "Clean recording mode")
    if ok and clean == true then return "photo" end
  end
  local me = n("PLAYER::PLAYER_PED_ID")
  if me and me ~= 0 then
    local fight = (tonumber(n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)) or 0) > 0
    if not fight then for _, p in ipairs(vh.nearby_people(60, 16) or {}) do if n("PED::IS_PED_IN_COMBAT", p, me) == true then fight = true break end end end
    if fight then fightAt = vh.ticks() end
  end
  if vh.ticks() - fightAt < 8000 then return "fight" end      -- it goes on for eight seconds, so that nothing flickers
  return driving() and "car" or "foot"
end
local function profile(hud, map)
  if not cfg.profiles then return hud, map end
  local was = now_
  now_ = situation()
  if now_ ~= was then vh.log("gamehud: situation " .. now_) end
  local pick = 1
  for _, s in ipairs(SITUATIONS) do if s[1] == now_ then pick = cfg.profile[s[1]] or s[3] end end
  if pick == 1 then return hud, map end
  return pick == 3 or pick == 5, pick == 4 or pick == 5
end
local inMission, sure, unknown = false, true, nil -- they are back for it; whether the game says so; since when it does not
local function apply()
  local hud, map = profile(wanted())
  local mission = cfg.missions and (hud or map) and not (cfg.profiles and now_ == "photo") and vh.has("mission")
  if mission then
    local runs = vh.mission()
    if runs ~= nil or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") == true then unknown = nil else unknown = unknown or vh.ticks() end   -- loading: it cannot say yet
    sure = runs ~= nil
    if sure then mission = runs else mission = inMission or unknown ~= nil and vh.ticks() - unknown > 5000 end
  end
  inMission = mission
  reason = mission and (sure and "a mission" or "the game does not say whether a mission runs") or nil
  if mission then hud, map = false, false end
  if hud ~= state.hud or why.hud then set("hud", hud) end
  if map ~= state.map or why.map then set("map", map) end
end
vh.every(1000, apply)

local hudRow = page:choice("The game's HUD", HUD, cfg.hud, function(i) cfg.hud = i; save(); apply() end)
if page.help then page:help("Health, stamina, armour, the weapon and the stars of the game go as one layer, and its minimap goes with them: the game draws that only together with its HUD. It takes the crosshair along (Weapon display and crosshair brings one) and comes back by itself for the pause menu, the map, shops, the weapon wheel and scenes. Whether hints and subtitles during play go with it is not known yet: tell us what you see.") end
local mapRow = page:choice("The game's minimap", MAP, cfg.map, function(i) cfg.map = i; save(); apply() end)
page:toggle("Bring them back in missions", cfg.missions, function(on) cfg.missions = on; save(); apply() end)
page:help("In a mission only the game's own displays show the objective, its marks and whom you have to follow. Afterwards they go again. In testing.")
if page.status then
  local function now(key) return why[key] and ("not changed: " .. why[key]) or state[key] and "hidden" or key == "map" and state.hud and "hidden with the HUD" or inMission and (sure and "shown for the mission" or "shown: the game does not say whether a mission runs") or "shown" end
  page:status("HUD now", function() return now("hud") end)
  page:status("Minimap now", function() return now("map") end)
end
-- A set of displays was chosen that stands in for the game's (the setup, "The game's own displays away"): both go, always.
vh.on("gamehud_away", function()
  cfg.hud, cfg.map = 3, 3
  save()
  page:set(hudRow, 3)
  page:set(mapRow, 3)
  apply()
end)
page:section("Profiles")
page:toggle("A profile for each situation", cfg.profiles == true, function(on) cfg.profiles = on; if not on then fightAt = -1e9 end save(); apply() end)
page:help("The first that fits counts: taking pictures (Photo mode, Clean recording mode), a fight or stars, at the wheel, on foot.")
for _, s in ipairs(SITUATIONS) do
  page:choice(s[2], PROFILE, cfg.profile[s[1]] or s[3], function(i) cfg.profile[s[1]] = i; save(); apply() end)
end
if page.status then
  page:status("Situation now", function()
    if not cfg.profiles then return "-" end
    for _, s in ipairs(SITUATIONS) do if s[1] == now_ then return s[2] end end
  end)
end
if not hosted then page:info("This needs VINCO's menu: without it the game's HUD stays as it is.") end

apply()
if vh.has("on_stop") then vh.on_stop(back) end
