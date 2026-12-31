-- Market apps: five apps on the phone. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing.
--   Forecourt   new cars, used cars with a viewing and a test drive, the papers of your own     forecourt.lua, cars.lua
--   your cars   stand where you left them, the nearest three at a time; a viewing; thefts, pick-up, recovery   yard.lua, show.lua, lost.lua
--   Gavel       an auction house with bidders who have limits; also sells your cars                            gavel.lua
--   Locator     where your cars stand, for those with a tracker; fitting one at a workshop                    tracker.lua
--   Conch       a made-up coin whose price nobody can foresee                                                  conch.lua
--   Larder      groceries for the kitchen, things for the bag, a standing order                                larder.lua
--   the desk    what a dealer asks of these papers: show a car, sell it, take one in part exchange              garage.lua
--   the people  bidders, drivers and sellers with names and a memory                                  faces.lua
--   the money   book.lua: nothing is charged twice, also not when the game is loaded in between
-- Time: what lasts minutes counts seconds PLAYED (H.live), in no mission and not in a pause, so nothing runs out while the game is off.
-- Events of others: "car_offers" (Car trade), "headlines" (News), "economy", "places" (your homes), "service_state" (City services), "car_towed" (City traffic), "car_lost" (Street race).
--   For the part Car dealers: "garage_ask", "garage_show", "garage_buy", "garage_do" (garage.lua). Workshops: "car_fixed" (Car care).
--   Where your cars stand: "my_cars" {list = {{id, name, model, state, x, y, z, h, area, home}, ...}}, asked for with "my_cars_ask".
--   Ours: "car_wanted", "car_taken" {id}, "car_theft" (answered by "car_theft_over"), "car_owned" (what a car of yours is like, for Car care), "car_claim", "service_ask", "ride_ask", "groceries", "bill", "mail", "income", "untaxed", "places" (your car), "day_line". Heard from others as well: "custody".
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

local live = tonumber(vh.store.get("live", 0)) or 0
local liveSaved = live
function H.live() return live end

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Market apps")
local cfg = page:settings({
  {id = "rider", section = "Settings", label = "Groceries come with a driver", default = true, help = "Needs City services. Nobody free: a box stands near you after a while."},
  {id = "news", label = "Tell me when the coin jumps", default = true, help = "Only while you hold coins."},
  {id = "outbid", label = "Tell me when I am outbid", default = true},
  {id = "people", section = "In testing", label = "Somebody with a word at each handover", default = true, help = "Who brings your shopping has a name and something to say. Off: it comes without."},
  {id = "show", label = "Show my cars on the map", default = false, help = "Off: you have to know where you parked. The app Forecourt names the part of town."},
  {id = "theft", label = "Parked cars can be stolen", default = true,
   help = "Seldom: more at night, near gangs, and when few people are about. Never within " .. (H.dist(40)) .. " of a home of yours. Police and insurance follow."},
  {id = "wreck", label = "Help with a wreck", default = true, help = "In testing. The insurance asks: put it right, and a share is yours, or pay it out. At the spot a tow truck and a cab home. Needs City services and Rides for those two."},
  {id = "paint", label = "Paint like the car I sit in", default = false, help = "Adds a choice when you buy a new car. The paint is read from the car you sit in then."},
})
H.cfg = cfg

local whoWas
function H.who()                                 -- which character: the cars belong to both, the purses do not
  local p = S.me()
  local key = p and vh.model_key(p)
  if key then whoWas = string.format("%X", math.type(key) == "integer" and key or 0) end
  return whoWas
end
H.cars = part("cars.lua")(vh, H)
H.book = part("book.lua")(vh, H)
H.faces = part("faces.lua")(vh, H)
H.free = part("free.lua")(vh, S)
H.stand = part("stand.lua")(vh, S, function(t) H.log("%s", t) end)
H.yard = part("yard.lua")(vh, H)
part("show.lua")(vh, H)
H.lost = part("lost.lua")(vh, H)
H.tracker = part("tracker.lua")(vh, H)
H.forecourt = part("forecourt.lua")(vh, H)
H.garage = part("garage.lua")(vh, H)
H.gavel = part("gavel.lua")(vh, H)
H.conch = part("conch.lua")(vh, H)
H.larder = part("larder.lua")(vh, H)
-- What each payment leaves behind, noted before it is done; and how an older save takes it back.
H.kept = {
  car = function(d) return {id = d.car.id, swap = d.swap and (H.yard.byId(d.swap)) or nil, ref = d.ref} end,
  fix = function(d) local c = H.yard.byId(d.id) return c and {id = c.id, state = c.state, faults = c.faults, wreck = c.wreck, spent = c.spent, at = c.at, pick = c.pick, claim = c.claim} end,
  payoff = function(d) local c = H.yard.byId(d.id) return c and (c.loan or c.lease) and {id = c.id, loan = c.loan, lease = c.lease} end,
  basket = function() return {no = H.larder.nextNo()} end,
  pass = function() return {} end,
  tracker = function(d) local c = H.yard.byId(d.id) return c and {id = c.id, fitted = d.fitted, before = c.fitted} end,
  coin = function(d) return {units = d.units, spent = d.sum} end,
}
do
  local function there(d) return H.yard.byId(d.id) ~= nil end
  local function out(car) if H.yard.stands(car) then return H.yard.take(car) ~= nil end end      -- true: you sit in it
  H.receipts = part("receipts.lua")(vh, ID, S, {
    car = {has = there, undo = function(d)
      local c = H.yard.byId(d.id)
      if not c then return end
      if out(c) then return false end
      H.book.forgive(function(o) return o.kind == "rate" and o.id == c.id end)
      H.gavel.withdraw(c)
      H.yard.remove(c, "undone")
      if type(d.swap) == "table" then d.swap.held = nil H.yard.back(d.swap) end      -- what you gave for it is yours again
    end},
    sold = {undo = function(d) if type(d.car) ~= "table" then return false end H.yard.back(d.car) end},
    fix = {has = there, undo = function(d)
      local c = H.yard.byId(d.id)
      if not c then return end
      if d.wreck and not c.wreck then H.yard.move(c, d.pick) c.at = d.at end
      c.state, c.faults, c.wreck, c.spent, c.claim, c.ready = d.state, d.faults, d.wreck, d.spent, d.claim, nil
      H.yard.save()
    end},
    payoff = {has = there, undo = function(d) local c = H.yard.byId(d.id) if c then c.loan, c.lease = d.loan, d.lease; H.yard.save() end end},
    basket = {has = function(d) return H.larder.order(d.no) ~= nil end, undo = function(d) H.larder.undo(d.no) end},      -- not here yet; what is in the kitchen or the bag stays
    pass = {has = function() return H.larder.passFor() end, undo = function() H.larder.passFor(-7) end},
    tracker = {has = function(d) local c = H.yard.byId(d.id) return c ~= nil and c.fitted == d.fitted end, undo = function(d) local c = H.yard.byId(d.id) if c then c.fitted = d.before H.yard.save() end end},
    coin = {undo = H.conch.undo},
  })
end
local book, yard, forecourt, gavel, conch, larder = H.book, H.yard, H.forecourt, H.gavel, H.conch, H.larder

page:section("My cars")
page:status("My cars", function() return forecourt.line() end)
page:status("The nearest", function() return yard.line() end)
page:section("The apps")
page:status("Forecourt", function() return #H.cars.list .. " cars to choose from" end)
page:status("Locator", function() return H.tracker.line() end)
page:status("Gavel", function() return gavel.line() end)
page:status("Conch", function() return conch.line() end)
page:status("Larder", function() return larder.line() end)
page:status("Money for you", function() return book.owed() > 0 and H.money(book.owed()) .. " on its way" or "nothing waits" end)
page:help("The apps are on your phone, beside the game's own. Your cars stand where you parked them. They need SETTINGS > Labs > experimental spawning.")

-- ---------------------------------------------------------------------------------------------------- once a second
local lastDay
vh.every(1000, function()
  local now = vh.ticks()
  book.tick(now)
  yard.tick(now)
  if vh.paused() or H.closed() then return end
  live = live + 1
  if live - liveSaved >= 60 then liveSaved = live; vh.store.set("live", live) end      -- each one is a write to disk; the end of the part writes it too
  local day = S.day()
  if day ~= lastDay then
    lastDay = day
    forecourt.day(day)
    gavel.day(day)
    conch.day(day)
  end
  H.lost.tick(now)
  H.tracker.tick(now)
  H.garage.tick()
  forecourt.turn()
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
vh.on("custody", function(_, v)                   -- in a cell nobody brings anything; the auctions go on
  if type(v) ~= "table" then return end
  H.locked = v.on == true
  if H.locked then yard.endView("off"); larder.loaded() end
end)
vh.on("player_spawned", function() H.lost.forget(); book.loaded(); yard.loaded(); larder.loaded() end)
vh.on_stop(function()
  vh.store.set("live", live)
  H.lost.forget()
  larder.stop()
  yard.stop()
end)
