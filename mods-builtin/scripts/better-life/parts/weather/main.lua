-- Weather display. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- With VINCO's menu it can show the menu's weather card (vh.row, permission "menu") and puts that switch back as it
-- was when it goes off. Without that, or when you choose "Simple", it writes one line itself: the weather the game
-- is in now and the time of day. The weather is the one you see (vh.weather; in an older menu MISC::GET_PREV_WEATHER_TYPE_HASH_NAME),
-- its name from the menu (vh.weather_name), in the menu's language. What falls and blows is measured: GET_RAIN_LEVEL, GET_WIND_SPEED.
-- And what to do about it: one piece of advice, on this page; on the screen only when you switch that on. Heard: "body" (Needs: wet, cold).

local page = vh.page("Weather display")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local canDraw = vh.has("draw_text")
local LOOKS = hosted and {"The menu's weather card", "Simple"} or {"Simple"}
local cfg = vh.store.get("cfg", {look = 1, place = 1, clock = true})
local function save() vh.store.set("cfg", cfg) end
local function simple() return not hosted or cfg.look == 2 end

-- It tells of the menu, not of a save: kept as "cfg.before", which a loaded save leaves alone ("before" until 2026-12-26).
local before = vh.store.get("cfg.before", nil)   -- how the row stood; kept, for when the game ends without a goodbye
if vh.store.get("before", nil) ~= nil then
  if before == nil then before = vh.store.get("before", nil); vh.store.set("cfg.before", before) end
  vh.store.delete("before")
end
local function menuBack()
  if before ~= nil then vh.row("View", "Weather widget", before); before = nil; vh.store.delete("cfg.before") end
end
local function apply()
  if simple() then return menuBack() end
  local ok, was = vh.row_state("View", "Weather widget")
  if not ok then vh.log("weather: View > Weather widget: " .. tostring(was)); return end
  if before == nil then before = was; vh.store.set("cfg.before", was) end
  if was == 1 or was == 3 then vh.row("View", "Weather widget", was + 1) end   -- 1 Off, 2 In game, 3 In the menu, 4 Both
end

local function words(text) return vh.translate and vh.translate(text) or text end
local function nameOf(hash)  -- nil: a kind of weather the menu has no name for
  local name = math.type(hash) == "integer" and vh.weather_name and vh.weather_name(hash)
  return name and words(name) or nil
end

local function seen()                            -- the hash of the weather one sees, the one that comes, and how far that is (0..0.5)
  local w = vh.has("weather") and vh.weather()
  if w then return w.hash, w.next, w.part end
  local now, next = n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME"), n("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME")
  return now, math.type(next) == "integer" and next ~= now and next or nil, nil
end
local rained = false                             -- the game has told of rain: from then on a dry shower is a dry one
local function air()                             -- rain 0..1, wind in m/s
  local rain, wind = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0, tonumber(n("MISC::GET_WIND_SPEED")) or 0
  if rain > 0.02 then rained = true end
  return rain, wind
end
local function has(name, list) for _, word in ipairs(list) do if name:find(word, 1, true) then return true end end return false end
local WET, STORMY = {"rain", "shower", "drizzle"}, {"hurricane", "tropical storm", "thunder", "lightning"}
local function notice(name, rain, wind)          -- what falls, what blows, how far one sees; nil: nothing worth a word
  local small, t = string.lower(name or ""), {}
  if rain >= 0.5 then t[1] = words("heavy rain") elseif rain >= 0.05 then t[1] = words("light rain")
  elseif rained and rain < 0.02 and has(small, WET) then t[1] = words("dry for the moment") end
  if wind >= 8 then t[#t + 1] = words("strong wind") elseif wind >= 4 then t[#t + 1] = words("a fresh breeze") end
  if small:find("patchy mist", 1, true) then t[#t + 1] = words("fog in patches")
  elseif has(small, {"fog", "mist"}) then t[#t + 1] = words("you see only a short way") end
  return #t > 0 and table.concat(t, ", ") or nil
end

-- What to do about it, out of the weather's name (always the English one), what really falls and blows, what comes next, the hour and how wet
-- and cold you are.
local ADVICE = {
  {{"hurricane", "tropical storm"}, "Stay inside until it is over"},
  {{"thunder", "lightning"}, "Get under a roof, not under a tree"},
  {{"hail"}, "Put your car under a roof"},
  {{"sandstorm"}, "Windows shut, and wait until you can see again"},
  {{"rain", "shower", "drizzle"}, "Take a jacket, and brake early: the roads are wet"},
  {{"patchy mist"}, "Fog in patches: be ready to brake"},
  {{"fog", "mist"}, "Lights on, and keep your distance"},
  {{"cool"}, "Take a jacket"},
}
local HEAT = {"sunny", "high pressure", "clear", "hazy", "haze"}
local function advice(name, hour, body, rain, wind, next)
  rain, wind = rain or 0, wind or 0
  if body and (tonumber(body.wet) or 0) >= 40 then return "You are wet: get into dry clothes" end
  if body and (tonumber(body.chill) or 0) >= 50 then return "You are cold: get inside or put something warm on" end
  local small = string.lower(name or "")
  if small == "" or small:find("mission", 1, true) or small:find("calibration", 1, true) then return nil end
  local storm, comes = has(small, STORMY), string.lower(next or "")
  if not storm and has(comes, STORMY) then return "A storm is coming: find a roof in good time" end
  if not storm and rain >= 0.5 then return "Heavy rain: lights on, and slow down" end
  if rained and rain < 0.02 and has(small, WET) and not storm then return "Dry for the moment, but the roads may still be wet" end
  if rain >= 0.05 and not storm then small = small .. " rain" end      -- it rains without the name saying so
  for _, a in ipairs(ADVICE) do for _, word in ipairs(a[1]) do if small:find(word, 1, true) then return a[2] end end end
  if has(comes, WET) then return "Rain is coming: take a jacket" end
  if wind >= 8 then return "Strong wind: hold on to the wheel" end
  if small:find("convection", 1, true) then return "Clouds are building up: a storm may come of it" end
  for _, word in ipairs(HEAT) do if small:find(word, 1, true) and hour >= 10 and hour < 18 then return "Drink water and look for some shade" end end
  return "Nothing to take along"
end
local body, bodyAt, tip, saidAt = nil, 0, nil, -1e9
local coming                                      -- the weather the game changes to next, nil: the same goes on
local felt                                        -- what falls and blows, in words
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
local function think()
  local hash, next, part = seen()
  local function english(h) return math.type(h) == "integer" and vh.weather_name and vh.weather_name(h) or nil end
  local name, rain, wind = english(hash), air()
  coming = next and nameOf(next) or nil
  if coming and part and part >= 0.05 then coming = string.format("%s  %d %%", coming, math.floor(part * 20 + 0.5) * 5) end
  felt = notice(name, rain, wind)
  local was = tip
  tip = advice(name, n("CLOCK::GET_CLOCK_HOURS") or 12, body and vh.ticks() - bodyAt < 60000 and body or nil, rain, wind, english(next))
  -- with the menu's card there is no line of ours to put it under: a message when it changes, at most one in five minutes
  if cfg.advice and not simple() and tip and tip ~= was and was and vh.ticks() - saidAt > 300000 then saidAt = vh.ticks(); vh.notify(words(tip)) end
end

local line = ""
vh.every(2000, function()
  if not simple() then return end
  local text = nameOf((seen())) or words("Weather")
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
if page.status then page:status("In the air", function() return felt or "nothing special" end) end
if page.status then page:status("Coming next", function() return coming or "it stays like this" end) end
if page.status then page:status("Advice", function() return tip or "-" end) end
page:toggle("Advice on the screen", cfg.advice == true, function(on) cfg.advice = on; save() end)
if page.help then page:help("What to take along and what to look out for. Under the line of Simple; with the menu's card it is a message when the weather changes.") end
if not canDraw and not hosted then page:info("This menu cannot draw for mods: the line is only shown on this page.") end

if not hosted then cfg.look = 2 end
apply()
if vh.has("on_stop") then vh.on_stop(menuBack) end
