-- Market apps: four apps on the phone. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing.
--   Forecourt   new cars, used cars with a viewing and a test drive, your own cars, which are brought to you   forecourt.lua, yard.lua, cars.lua
--   Gavel       an auction house with bidders who have limits; also sells your cars                            gavel.lua
--   Conch       a made-up coin whose price nobody can foresee                                                  conch.lua
--   Larder      groceries for the kitchen, things for the bag, a standing order                                larder.lua
--   the money   book.lua: nothing is charged twice, also not when the game is loaded in between
-- Time: what lasts minutes counts seconds PLAYED (H.live), in no mission and not in a pause, so nothing runs out while the game is off.
-- Events of others: "car_offers" (Car trade), "headlines" (News), "economy", "places" (your homes), "service_state" (City services).
--   Ours: "car_wanted", "car_taken" {id}, "groceries", "bill", "mail", "income", "untaxed", "places" (your car), "day_line".
-- Needs SETTINGS > Labs > experimental spawning for the cars; without it the apps say so and take no money for a delivery.
-- HEADINGS: the game's are radians, vh.road_near gives degrees; yard.lua turns them in one place.

local ID = "market"
local function part(file) return load(assert(vh.read_file(file), file), "=" .. file:gsub("%.lua$", ""))() end
local S = part("stage.lua")(vh, ID)
local n = vh.native
local H = {S = S, n = n, cfg = {}}

-- ---------------------------------------------------------------------------------------------------- shared by the files
function H.log(...) vh.log("market: " .. string.format(...)) end
function H.clamp(v, a, b) return math.max(a, math.min(b, v)) end
function H.money(v)
  local s = tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return (v < -0.5 and "-$" or "$") .. s
end
function H.dist(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
function H.speed(mph)
  if vh.has("units") and vh.units() == "imperial" then return math.floor(mph + 0.5) .. " mph" end
  return math.floor(mph * 1.609 / 5 + 0.5) * 5 .. " kph"
end
function H.miles(v)
  if vh.has("units") and vh.units() == "imperial" then return H.money(v):sub(2) .. " mi" end
  return H.money(v * 1.609):sub(2) .. " km"
end
function H.time(s) s = math.max(0, math.ceil(s)); return s >= 90 and math.floor(s / 60 + 0.5) .. " min" or s .. " s" end
function H.dice(seed)                            -- the same numbers for the same seed, 0 to below 1
  local s = (math.floor(seed) * 2654435761 + 1013904223) % 4294967296
  return function()
    s = (s * 1664525 + 1013904223) % 4294967296
    local x = s ~ (s >> 15)
    return (x * 2246822519 % 4294967296) / 4294967296
  end
end
function H.note(app, text, kind) vh.note{kind = kind or "info", title = app, text = text} end
function H.letter(sender, subject, text, app, path) vh.emit("mail", {from = ID, sender = sender, subject = subject, text = text, app = "market." .. app, path = path}) end
function H.add(page, item) page[#page + 1] = item end
local econ, econAt = nil, -1e9                   -- what Economy says of you
vh.on("economy", function(_, v) if type(v) == "table" then econ, econAt = v, vh.ticks() end end)
function H.economy() return vh.ticks() - econAt < 12000 and econ or nil end
function H.closed()                              -- why the shops do nothing now
  if vh.has("mission") and vh.mission() ~= false then return "Not during a mission" end
  local p = S.me()
  if not p or not S.alive(p) then return "Not now" end
end

local live, liveSaved = tonumber(vh.store.get("live", 0)) or 0, 0
function H.live() return live end

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Market apps")
local cfg = page:settings({
  {id = "rider", section = "Settings", label = "Groceries come with a driver", default = true, help = "Needs City services. Nobody free: a box stands near you after a while."},
  {id = "news", label = "Tell me when the coin jumps", default = true, help = "Only while you hold coins."},
  {id = "outbid", label = "Tell me when I am outbid", default = true},
  {id = "stays", section = "In testing", label = "My car waits where I left it", default = false,
   help = "Come back and it stands there again. It is made anew out of sight. Off: call it with the app Forecourt."},
  {id = "paint", label = "Paint like the car I sit in", default = false, help = "Adds a choice when you buy a new car. The paint is read from the car you sit in then."},
})
H.cfg = cfg

H.cars = part("cars.lua")(vh, H)
H.book = part("book.lua")(vh, H)
H.yard = part("yard.lua")(vh, H)
H.forecourt = part("forecourt.lua")(vh, H)
H.gavel = part("gavel.lua")(vh, H)
H.conch = part("conch.lua")(vh, H)
H.larder = part("larder.lua")(vh, H)
local book, yard, forecourt, gavel, conch, larder = H.book, H.yard, H.forecourt, H.gavel, H.conch, H.larder

page:section("My car")
page:action("Bring my car here", function() yard.key() end)
page:key("bring", "Bring my car here", nil, function() yard.key() end)
page:status("My cars", function() return forecourt.line() end)
page:status("Where it is", function() return yard.line() end)
page:section("The apps")
page:status("Forecourt", function() return #H.cars.list .. " cars to choose from" end)
page:status("Gavel", function() return gavel.line() end)
page:status("Conch", function() return conch.line() end)
page:status("Larder", function() return larder.line() end)
page:status("Money for you", function() return book.owed() > 0 and H.money(book.owed()) .. " on its way" or "nothing waits" end)
page:help("The apps are on your phone, beside the game's own. Cars need SETTINGS > Labs > experimental spawning.")

-- ---------------------------------------------------------------------------------------------------- once a second
local lastDay
vh.every(1000, function()
  local now = vh.ticks()
  book.tick(now)
  yard.tick(now)
  if vh.paused() or H.closed() then return end
  live = live + 1
  if live - liveSaved >= 10 then liveSaved = live; vh.store.set("live", live) end
  local day = S.day()
  if day ~= lastDay then
    lastDay = day
    forecourt.day(day)
    gavel.day(day)
    conch.day(day)
  end
  forecourt.tick()
  gavel.tick()
  conch.tick()
  larder.tick(now)
end)
vh.on("day_ask", function()
  local parts = {}
  for _, t in ipairs({gavel.today(), larder.today()}) do parts[#parts + 1] = t end
  if #parts > 0 then vh.emit("day_line", {from = "Market", text = table.concat(parts, ", ")}) end
end)
vh.on("player_spawned", function() book.loaded(); yard.loaded(); larder.loaded() end)
vh.on_stop(function()
  vh.store.set("live", live)
  larder.stop()
  yard.stop()
end)
