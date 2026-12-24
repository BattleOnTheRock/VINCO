-- Weather display. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- With VINCO's menu it can show the menu's weather card (vh.row, permission "menu") and puts that switch back as it
-- was when it goes off. Without that, or when you choose "Simple", it writes one line itself: the weather the game
-- is in now and the time of day. The weather comes from the game (MISC::GET_PREV_WEATHER_TYPE_HASH_NAME), its name from
-- the menu (vh.weather_name), in the menu's language.
-- And what to do about it: one piece of advice, on this page; on the screen only when you switch that on. Heard: "body" (Needs: wet, cold).

local page = vh.page("Weather display")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local canDraw = vh.has("draw_text")
local LOOKS = hosted and {"The menu's weather card", "Simple"} or {"Simple"}
local cfg = vh.store.get("cfg", {look = 1, place = 1, clock = true})
local function save() vh.store.set("cfg", cfg) end
local function simple() return not hosted or cfg.look == 2 end

local before
local function menuBack()
  if before ~= nil then vh.row("View", "Weather widget", before); before = nil end
end
local function apply()
  if simple() then return menuBack() end
  local ok, was = vh.row_state("View", "Weather widget")
  if not ok then vh.log("weather: View > Weather widget: " .. tostring(was)); return end
  if before == nil then before = was end
  if was == 1 or was == 3 then vh.row("View", "Weather widget", was + 1) end   -- 1 Off, 2 In game, 3 In the menu, 4 Both
end

local function words(text) return vh.translate and vh.translate(text) or text end
local function nameOf(hash)  -- nil: a kind of weather the menu has no name for
  local name = math.type(hash) == "integer" and vh.weather_name and vh.weather_name(hash)
  return name and words(name) or nil
end

-- What to do about it, out of the weather's name (always the English one), the hour and how wet and cold you are.
local ADVICE = {
  {{"hurricane", "tropical storm"}, "Stay inside until it is over"},
  {{"thunder", "lightning"}, "Get under a roof, not under a tree"},
  {{"hail"}, "Put your car under a roof"},
  {{"sandstorm"}, "Windows shut, and wait until you can see again"},
  {{"rain", "shower", "drizzle"}, "Take a jacket, and brake early: the roads are wet"},
  {{"fog", "mist"}, "Lights on, and keep your distance"},
  {{"cool"}, "Take a jacket"},
}
local HEAT = {"sunny", "high pressure", "clear", "hazy", "haze", "convection"}
local function advice(name, hour, body)
  if body and (tonumber(body.wet) or 0) >= 40 then return "You are wet: get into dry clothes" end
  if body and (tonumber(body.chill) or 0) >= 50 then return "You are cold: get inside or put something warm on" end
  local small = string.lower(name or "")
  if small == "" or small:find("mission", 1, true) or small:find("calibration", 1, true) then return nil end
  for _, a in ipairs(ADVICE) do for _, word in ipairs(a[1]) do if small:find(word, 1, true) then return a[2] end end end
  for _, word in ipairs(HEAT) do if small:find(word, 1, true) and hour >= 10 and hour < 18 then return "Drink water and look for some shade" end end
  return "Nothing to take along"
end
local body, bodyAt, tip, saidAt = nil, 0, nil, -1e9
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
local function think()
  local hash = n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")
  local name = math.type(hash) == "integer" and vh.weather_name and vh.weather_name(hash) or nil
  local was = tip
  tip = advice(name, n("CLOCK::GET_CLOCK_HOURS") or 12, body and vh.ticks() - bodyAt < 60000 and body or nil)
  -- with the menu's card there is no line of ours to put it under: a message when it changes, at most one in five minutes
  if cfg.advice and not simple() and tip and tip ~= was and was and vh.ticks() - saidAt > 300000 then saidAt = vh.ticks(); vh.notify(words(tip)) end
end

local line = ""
vh.every(2000, function()
  if not simple() then return end
  local text = nameOf(n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")) or words("Weather")
  if cfg.clock and not (vh.has("shown") and vh.shown("time")) then      -- the menu's clock or compass may have the time
    text = text .. string.format("   %02d:%02d", n("CLOCK::GET_CLOCK_HOURS") or 0, n("CLOCK::GET_CLOCK_MINUTES") or 0)
  end
  line = text
end)
vh.every(2000, think)

local PLACE = {{0.985, 0.03, 2}, {0.015, 0.03, 0}, {0.5, 0.03, 1}}   -- top right, top left, top centre
if canDraw then
  vh.on_frame(function()
    if not simple() or line == "" or vh.has("shown") and vh.shown("weather") then return end      -- the menu's card is on: never two
    local p = PLACE[cfg.place] or PLACE[1]
    vh.draw_text(line, p[1], p[2], 0.02, 0xF2F2F7FF, p[3])
    if cfg.advice and tip then vh.draw_text(words(tip), p[1], p[2] + 0.027, 0.015, 0xF2F2F7C0, p[3]) end
  end)
end

page:choice("Look", LOOKS, math.min(cfg.look, #LOOKS), function(i) cfg.look = hosted and i or 2; save(); apply() end)
if page.help then page:help("The menu's weather card has a symbol, an estimated temperature and the wind; its place and units are on ME > View. Simple is one line of text drawn by this part.") end
page:choice("Place (Simple)", {"Top right", "Top left", "Top centre"}, cfg.place, function(i) cfg.place = i; save() end)
page:toggle("Show the time (Simple)", cfg.clock, function(on) cfg.clock = on; save() end)
if page.status then page:status("Now", function() return line ~= "" and line or "-" end) end
if page.status then page:status("Advice", function() return tip or "-" end) end
page:toggle("Advice on the screen", cfg.advice == true, function(on) cfg.advice = on; save() end)
if page.help then page:help("What to take along and what to look out for. Under the line of Simple; with the menu's card it is a message when the weather changes.") end
if not canDraw and not hosted then page:info("This menu cannot draw for mods: the line is only shown on this page.") end

if not hosted then cfg.look = 2 end
apply()
if vh.has("on_stop") then vh.on_stop(menuBack) end
