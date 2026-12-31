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
-- Only our displays (one switch, in testing, off until you want it): both away, and it goes before all the others. First it looks whether
-- ours are on - health, stars, weapon, the way - and goes on looking: is one of them missing, the game's stay or come back, and the page
-- says which. They also come back in a mission, after a death or an arrest for some seconds, and as long as you hold a key.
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

-- before: how the rows stood before this part. Kept: when the game ends without a goodbye, the next start still knows it. It tells of
-- the menu, not of a save: kept as "cfg.before", which a loaded save leaves alone ("before" until 2026-12-26, which came back with an
-- old save and then put the rows to what they had been long ago).
local before, state, why = vh.store.get("cfg.before", nil) or vh.store.get("before", {}), {hud = false, map = false}, {}
if type(before) ~= "table" then before = {} end
if vh.store.get("before", nil) ~= nil then vh.store.delete("before") if next(before) then vh.store.set("cfg.before", before) end end
local reason                                     -- why both are back, for the log
local function set(key, want)
  if not hosted then return end
  local ok, was = vh.row_state("View", ROW[key])
  if not ok then why[key] = tostring(was); return end
  if before[key] == nil then before[key] = was; vh.store.set("cfg.before", before) end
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
  vh.store.delete("cfg.before")
end
if vh.has("on_stop") then vh.on_stop(back) end  -- before the first row is touched

local function driving()                          -- at the wheel: as a passenger the arrows and the speedometer show nothing, so the minimap stays
  local me = n("PLAYER::PLAYER_PED_ID")
  local v = me and me ~= 0 and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  return v ~= nil and v ~= false and v ~= 0 and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == me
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
    if not fight and vh.better and vh.better.fighting then fight = #vh.better.fighting(60, me) > 0      -- in Better Life one look for all parts
    elseif not fight then for _, p in ipairs(vh.nearby_people(60, 16) or {}) do if n("PED::IS_PED_IN_COMBAT", p, me) == true then fight = true break end end end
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
-- ---------------------------------------------------------------- only our displays
-- What the game shows and who shows it instead: words, the value the menu is asked for (vh.shown), the parts of Better Life.
local OURS = {{"health", "health", "status"}, {"the stars", "stars", "wanted"}, {"the weapon", "ammunition", "weapon"}, {"the way", "turn", "route-arrows"}}
local AFTER = 15000                               -- ms the game's displays stay after a death or an arrest
local holding, badUntil = false, -1e9             -- the key is down; until when they stay for what happened to you
local function missing()                          -- the ones nobody of ours shows
  local out = {}
  for _, o in ipairs(OURS) do
    local ours = vh.has("shown") and vh.shown(o[2]) == true or vh.better and vh.better.running and vh.better.running(o[3])
    if not ours then out[#out + 1] = o end
  end
  return out
end
local function names(list) local t = {} for i, o in ipairs(list) do t[i] = o[1] end return table.concat(t, ", ") end
local function only()                             -- hud, map, why both are shown
  if holding then return false, false, "the key is held" end
  local gone = missing()
  if #gone > 0 then return false, false, "ours do not show: " .. names(gone) end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or me == 0 then return false, false, "nobody is there" end
  if n("ENTITY::IS_ENTITY_DEAD", me) == true or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true then badUntil = vh.ticks() + AFTER end
  if vh.ticks() < badUntil then return false, false, "a death or an arrest" end
  return true, true
end
vh.on("player_spawned", function() if cfg.only then badUntil = math.max(badUntil, vh.ticks() + 3000) end end)
local onlyWhy
local function apply()
  local hud, map = profile(wanted())
  onlyWhy = nil
  if cfg.only then hud, map, onlyWhy = only() end
  local mission = (cfg.missions or cfg.only) and (hud or map) and (cfg.only or not (cfg.profiles and now_ == "photo")) and vh.has("mission")
  if mission then
    local runs = vh.mission()
    if runs ~= nil or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") == true then unknown = nil else unknown = unknown or vh.ticks() end   -- loading: it cannot say yet
    sure = runs ~= nil
    if sure then mission = runs else mission = inMission or unknown ~= nil and vh.ticks() - unknown > 5000 end
  end
  inMission = mission
  reason = mission and (sure and "a mission" or "the game does not say whether a mission runs") or nil
  if mission then hud, map = false, false elseif onlyWhy then reason = onlyWhy end
  if hud ~= state.hud or why.hud then set("hud", hud) end
  if map ~= state.map or why.map then set("map", map) end
end
vh.every(1000, apply)

page:section("One switch for all")
page:toggle("Only our displays", cfg.only == true, function(on)
  local gone = missing()
  if on and #gone > 0 then vh.notify("Game HUD: not yet. Nobody of ours shows " .. names(gone) .. ". \"Switch ours on\" does it for you") end
  cfg.only = on
  if not on then badUntil = -1e9 end
  save()
  apply()
end)
page:help("In testing. Hides the game's HUD and minimap, whatever is set below, once ours show health, stars, the weapon and the way. In missions, after a death or an arrest and while you hold the key below the game's are back. Prices in shops and key prompts come from the game in any case.")
if page.status then
  page:status("Our displays", function() local gone = missing(); return #gone == 0 and "all there" or "missing: " .. names(gone) end)
  page:status("The game's displays", function() return not cfg.only and "as set below" or inMission and "shown: a mission" or onlyWhy and "shown: " .. onlyWhy or (why.hud or why.map) and "not changed: " .. tostring(why.hud or why.map) or "hidden" end)
end
page:action("Switch ours on", function()
  local gone = missing()
  if #gone == 0 then return vh.notify("Game HUD: ours are all on") end
  if not (vh.better and vh.better.switch) then return vh.notify("Game HUD: this needs Better Life") end
  for _, o in ipairs(gone) do vh.better.switch(o[3], true) end
  vh.after(500, apply)
end)
page:help("Switches on the parts of Better Life that show what is missing. The widgets of the menu count as well.")
if page.key then
  local watch                                     -- a timer only while the key is down: is it let go?
  page:key("gamehud_look", "Hold to see the game's", nil, function()
    if not cfg.only or holding then return end
    holding = true
    apply()
    watch = watch or vh.every(100, function()
      local key = vh.store.get("key.gamehud_look", nil)
      if holding and key and vh.key_down(key) == true then return end
      holding = false
      vh.cancel(watch)
      watch = nil
      apply()
    end)
  end)
  page:help("As long as you hold this key the game's own displays are there.")
end
page:section("Each by itself")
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
  save()      -- the switch above stays as it is: the set has seen to it that ours are there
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
