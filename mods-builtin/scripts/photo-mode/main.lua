-- Photo mode: one key stops the world, hides everything VINCO draws (Clean recording mode), starts the free camera and
-- freezes the clock; the same key puts it all back as it was. Page Down steps through the screen filters while it is on.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. It drives the menu's own rows through
-- vh.row (ME > View: Clean recording mode, Freecam, Vision filter; WORLD > Time & weather: Stop the clock, Game speed), so
-- it does what those rows do and nothing more. Seen working in the game on 2026-12-21; if the free camera should ever stand
-- still with the world stopped (game speed 0), "Slow" is the way out.

-- The second key is the shutter (studio.lua): it looks at what is in the picture, gives a mark, fills the album and pays orders.

local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "photo-mode")
local P                                         -- studio.lua
local later = {}                                -- what there is to say while nothing of VINCO may be on the screen
local WORLD = {"Stop (test)", "Slow (x0.25)", "Keep running"}
local old = vh.store.get("cfg", {key = 1})
local cfg                                       -- the page's settings
local timerAt, shots = nil, vh.store.get("shots", 0)
local active, before, menuOpen = false, nil, false

local function row(tab, label, value)
  local ok, state = vh.row(tab, label, value)
  if not ok then vh.log("photo mode: " .. tab .. " > " .. label .. ": " .. tostring(state)) end
  return ok, state
end
local function state(tab, label)
  local ok, s = vh.row_state(tab, label)
  if ok then return s end
end

local function recover()                         -- what an earlier run could not give back
  local lent = vh.store.get("cfg.lent", nil)
  if active or lent == nil then return end
  if type(lent) == "table" then
    if type(lent.speed) == "number" then row("Time & weather", "Game speed", lent.speed) end
    if type(lent.clock) == "boolean" then row("Time & weather", "Stop the clock", lent.clock) end
    if type(lent.filter) == "number" then row("View", "Vision filter", lent.filter) end
  end
  vh.store.delete("cfg.lent")
end
vh.after(0, recover)

local function start()
  recover()
  before = {
    clean = state("View", "Clean recording mode"), freecam = state("View", "Freecam"),
    clock = state("Time & weather", "Stop the clock"), speed = state("Time & weather", "Game speed"),
    filter = state("View", "Vision filter"),
  }
  vh.store.set("cfg.lent", {clock = before.clock, speed = before.speed, filter = before.filter})      -- the menu keeps these three: should the game close now, the next start gives them back
  active, timerAt = true, nil                   -- a self-timer still running must not start it a second time
  shots = shots + 1
  vh.store.set("shots", shots)
  vh.emit("photo_on", {})
  if cfg.freecam then row("View", "Freecam", true) end
  if cfg.clock then row("Time & weather", "Stop the clock", true) end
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
  if b.clock ~= nil then row("Time & weather", "Stop the clock", b.clock) end
  if b.freecam ~= nil then row("View", "Freecam", b.freecam) end
  if b.filter then row("View", "Vision filter", b.filter) end
  if b.clean ~= nil then row("View", "Clean recording mode", b.clean) end
  vh.store.delete("cfg.lent")
  vh.log("photo mode: off")
  vh.notify("Photo mode off")
  for i = math.max(1, #later - 3), #later do vh.notify(later[i]) end
  later = {}
end
local function say(text)
  text = "Photo: " .. text
  if active then later[#later + 1] = text else vh.notify(text) end
end

local function toggle() if active then stop() else start() end end
local function nextFilter() if active then row("View", "Vision filter") end end
-- Self-timer: the world runs on for the time you set, then it stops: time to jump, drift or get into the picture.
local function timer()
  if active then return stop() end
  timerAt = vh.ticks() + cfg.timer * 1000
  vh.notify("Photo mode in " .. cfg.timer .. " seconds")
end

vh.on_frame(function()
  if timerAt and not active then
    local left = timerAt - vh.ticks()
    if left <= 0 then timerAt = nil; start()
    else vh.draw_text(tostring(math.ceil(left / 1000)), 0.5, 0.40, 0.09, 0xF2F2F7FF, 1) end
  end
  if not active then return end
  if cfg.world == 1 and not menuOpen then vh.native("MISC::SET_TIME_SCALE", 0.0) end  -- every frame: nothing else sets it back
end)
vh.on("player_died", function() timerAt = nil; stop() end)
-- A save loaded while it was on: the world of that save stood still, without anything of the menu on the screen, until the key was pressed.
vh.on("player_spawned", function() timerAt = nil; stop() end)
vh.on_stop(function(why) P.stop(why); stop() end)   -- switched off while it is on: the world runs again and every row is as before
vh.on("menu_opened", function()
  menuOpen = true
  if active and cfg.world == 1 then vh.native("MISC::SET_TIME_SCALE", 1.0) end  -- the menu needs a running game
end)
vh.on("menu_closed", function() menuOpen = false end)

local page = vh.page("Photo mode")
local studio = vh.page("Photo orders and album")
local function build()
  studio:clear()
  studio:section("Orders")
  studio:status("Your order", function() local j = P.job() return j and j.o.client .. ": " .. P.text(j.o) or "none" end)
  studio:status("Sold so far", function() local b = P.book() return b.count == 1 and "1 picture, $" .. b.sum or b.count .. " pictures, $" .. b.sum end)
  if P.job() then
    studio:action("Send the best one", function() if P.job() and P.job().best then P.hand() else say("take a picture first") end end)
    studio:action("Give the order back", P.drop)
  else
    for _, o in ipairs(P.offers()) do
      studio:action(o.client .. ": " .. o.title, function() P.take(o.id) end)
      studio:help(P.text(o) .. ". $150 to $900 by the mark. 25 minutes.")
    end
  end
  studio:info("The mark, 1 to 5, counts how large it is in the picture, whether it is in the middle and whether something hides it. Nobody of the story counts.")
  studio:section("Album")
  local album = P.album()
  if #album == 0 then studio:info("Empty. Press the shutter key when something is in front of you.") end
  for i = 1, math.min(12, #album) do
    local what = album[i].what
    studio:status(what, function() local a = P.album()[i] return a and P.line(a) or "-" end)
  end
  studio:section("Before and after")
  local again = P.again()
  if again then
    studio:status("Once more", function() local a = P.again() return a and a.what or "none" end)
    studio:action("Leave it", P.stopAgain)
  else
    for i = 1, math.min(5, #album) do studio:action("Once more: " .. i .. ". " .. album[i].what, function() P.goAgain(i) end) end
  end
  studio:info("The same place, the same view, three hours later, on another day or in the rain. The shutter tells you how far away you stand.")
  for _, p in ipairs(P.sides()) do studio:status(p.what .. ", " .. tostring(p.area), function() return P.side(p) end) end
end
P = load(vh.read_file("studio.lua"), "=photo-studio")()(vh, S, {say = say, build = function() build() end, active = function() return active end, free = function() return active and cfg.freecam end,
  seen = function() vh.after(200, build) end})
vh.every(1000, function() P.step(vh.ticks()) end)
vh.every(400, function() P.retell() end)        -- the lines at the top: the menu takes one away a second after it was told
page:section("Status")
page:status("Photo mode", function() return active and "ON" or timerAt and "in a moment" or "off" end)
page:status("Used", function() return shots .. " times" end)
page:section("Take a picture")
page:action("Photo mode on / off", toggle)
page:help("The world stops, everything VINCO draws goes and the free camera starts. Take the picture with your own screenshot key; the same key puts it all back.")
page:action("With the self-timer", timer)
page:help("The world runs on for a few seconds before it stops: time for a jump or a drift.")
cfg = page:settings({
  {id = "world", label = "The world while photographing", section = "Settings", options = WORLD, default = 1, was = old.world},
  {id = "freecam", label = "Start the free camera", default = true, was = old.freecam},
  {id = "clock", label = "Freeze the clock", default = true, was = old.clock},
  {id = "timer", label = "Self-timer", min = 2, max = 15, step = 1, default = 5, unit = "s"},
})
page:action("Take a picture: what is on it, and how well", P.shoot)
page:help("With or without photo mode. The list keeps place, hour, weather and mark; a real picture you take with your own screenshot key.")
page:link("Orders and album", studio)
page:section("Keys")
page:key("shoot", "Shutter", nil, P.shoot)
local photoKey = ({"HOME", "PAGEDOWN", "END"})[old.key] or "HOME"
page:key("photo", "Photo mode on / off", photoKey, toggle)
page:key("filter", "Next screen filter", photoKey == "PAGEDOWN" and "END" or "PAGEDOWN", nextFilter)
page:help("Only while photo mode is on; otherwise the key does nothing.")
page:key("timer", "Self-timer", nil, timer)
page:info("A moving picture? Film makes camera rides for clips: MODS > Library > Film.")
page:info("Everything goes back as it was when you press the key again or when you die. With the menu open the world runs.")
build()
vh.every(300000, build)                         -- the orders of a new day
