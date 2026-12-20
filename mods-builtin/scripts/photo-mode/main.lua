-- Photo mode: one key stops the world, hides everything VINCO draws (Clean recording mode), starts the free camera and
-- freezes the clock; the same key puts it all back as it was. Page Down steps through the screen filters while it is on.
-- Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. It drives the menu's own rows through
-- vh.row (ME > View: Clean recording mode, Freecam, Vision filter; WORLD > Time & weather: Freeze clock, Game speed), so
-- it does what those rows do and nothing more. In testing: whether the free camera still moves with the world stopped
-- (game speed 0) is not known yet - "Slow" is the fallback.

local KEYS = {"HOME", "PAGEDOWN", "END"}
local WORLD = {"Stop (test)", "Slow (x0.25)", "Keep running"}
local cfg = vh.store.get("cfg", {key = 1, world = 1, freecam = true, clock = true})
local active, before, filterKeyWas, menuOpen = false, nil, false, false

local function row(tab, label, value)
  local ok, state = vh.row(tab, label, value)
  if not ok then vh.log("photo mode: " .. tab .. " > " .. label .. ": " .. tostring(state)) end
  return ok, state
end
local function state(tab, label)
  local ok, s = vh.row_state(tab, label)
  if ok then return s end
end

local function start()
  before = {
    clean = state("View", "Clean recording mode"), freecam = state("View", "Freecam"),
    clock = state("Time & weather", "Freeze clock"), speed = state("Time & weather", "Game speed"),
    filter = state("View", "Vision filter"),
  }
  active = true
  if cfg.freecam then row("View", "Freecam", true) end
  if cfg.clock then row("Time & weather", "Freeze clock", true) end
  if cfg.world == 2 then row("Time & weather", "Game speed", 4) end
  row("View", "Clean recording mode", true)
  vh.log("photo mode: on")
end

local function stop()
  if not active then return end
  active = false
  vh.native("MISC::SET_TIME_SCALE", 1.0)
  local b = before or {}
  if b.speed then row("Time & weather", "Game speed", b.speed) end
  if b.clock ~= nil then row("Time & weather", "Freeze clock", b.clock) end
  if b.freecam ~= nil then row("View", "Freecam", b.freecam) end
  if b.filter then row("View", "Vision filter", b.filter) end
  if b.clean ~= nil then row("View", "Clean recording mode", b.clean) end
  vh.log("photo mode: off")
  vh.notify("Photo mode off")
end

local function toggle() if active then stop() else start() end end
local function bindKey()
  for _, k in ipairs(KEYS) do vh.hotkey(k, nil) end
  vh.hotkey(KEYS[cfg.key] or "HOME", toggle)
end
bindKey()

vh.on_frame(function()
  if not active then return end
  if cfg.world == 1 and not menuOpen then vh.native("MISC::SET_TIME_SCALE", 0.0) end  -- every frame: nothing else sets it back
  local down = vh.key_down(cfg.key == 2 and "END" or "PAGEDOWN")  -- the filter key is never the photo key
  if down and not filterKeyWas then row("View", "Vision filter") end
  filterKeyWas = down
end)
vh.on("player_died", function() stop() end)
vh.on("menu_opened", function()
  menuOpen = true
  if active and cfg.world == 1 then vh.native("MISC::SET_TIME_SCALE", 1.0) end  -- the menu needs a running game
end)
vh.on("menu_closed", function() menuOpen = false end)

local page = vh.page("Photo mode")
page:action("Photo mode on / off", toggle)
page:section("Settings")
page:choice("Key", KEYS, cfg.key, function(i) cfg.key = i; vh.store.set("cfg", cfg); bindKey() end)
page:choice("The world while photographing", WORLD, cfg.world, function(i) cfg.world = i; vh.store.set("cfg", cfg) end)
page:toggle("Start the free camera", cfg.freecam, function(on) cfg.freecam = on; vh.store.set("cfg", cfg) end)
page:toggle("Freeze the clock", cfg.clock, function(on) cfg.clock = on; vh.store.set("cfg", cfg) end)
page:info("While it is on: Page Down (End when Page Down is the photo key) steps through the screen filters.")
page:info("Everything goes back as it was when you press the key again or when you die. With the menu open the world runs.")
