-- Stamp book (its folder is still called passport: the real passport is a paper of Licence and wallet): stamps for the sights of the map, round trips, and tours you lead with guests who have wishes. Built-in mod of VINCO (PolyForm
-- Noncommercial 1.0.0), a part of Better Life, off until you switch it on. In testing: not seen in the game yet.
--   sights.txt   44 places of the map in eight round trips          words.lua  what the stamps say, and the guests
--   tour.lua     a tour from the kerb to the last stop               job.lua    ranks, wages and the board of the part Work, as in Harbour jobs
-- A stamp: on foot, within 70 m, standing still for two seconds, never in a mission. A round trip that is done brings a small sum once.
-- Jason and Lucia each have a passport of their own. A wage or a prize that neither the wallet nor the account takes is kept by job.lua (store
-- "job_owed") and paid by it later; souvenirs wait in the passport (my.owed) and are tried again every 20 s. One job at a time: no tour
-- while another job runs, and a tour is told to the job mods ("job_on"). A tour whose guests are all gone pays nothing. A tour ends by itself after 45 minutes of play (the guests take a cab, as when it is called off, at no cost).
-- Sent: "income", "expense", "job_offer", "job_over", "guide_to", "guide_off", "docs", "diary_line", "place_find".

local ID = "passport"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local W = load(vh.read_file("words.lua"), "=words")()
local cfg = {stamps = true, board = true}
local page = vh.page("Stamp book")
local fill
local function log(...) vh.log("passport: " .. string.format(...)) end
local function say(text) vh.notify("Stamp book: " .. text) end
local function n(name, ...) return vh.native(name, ...) end

local TRIP, SIGHTS = {}, {}
for _, t in ipairs(W.TRIPS) do t.sights = {}; TRIP[t.id] = t end
for line in (vh.read_file("sights.txt") or ""):gmatch("[^\r\n]+") do
  local id, x, y, z, name = line:match("^(%a+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if TRIP[id] then local s = {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name, trip = id}; SIGHTS[#SIGHTS + 1] = s; table.insert(TRIP[id].sights, s) end
end

local my, owner, dirty
local function fetch()
  owner = whose.now()
  my = whose.get("my", function() return {} end)
  if type(my) ~= "table" then my = {} end
  for _, k in ipairs({"stamps", "trips", "owed"}) do if type(my[k]) ~= "table" then my[k] = {} end end
  my.tours = tonumber(my.tours) or 0
  dirty = true
end
local function save() whose.set("my", my, owner) dirty = true end
fetch()
local J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {label = "Stamp book", count = function() return my.tours end, steps = {0, 3, 8, 16, 30},
  names = {"Holiday help", "Umbrella in the air", "Guide", "Guide with a badge", "Voice of Leonida"},
  opens = {"", "Three guests at a time", "Four stops a tour", "The office puts you on the poster", "They ask for you by name"}})
local function busy() return vh.has("mission") and vh.mission() == true end
local function count(t) local c = 0; for _, s in ipairs(t.sights) do if my.stamps[s.name] then c = c + 1 end end return c end
local function total() local c = 0; for _, s in ipairs(SIGHTS) do if my.stamps[s.name] then c = c + 1 end end return c end

-- Money for you. A wage or a prize goes through J.book: into the wallet, else into the account. Refused by both, job.lua keeps it itself
-- (store "job_owed") and pays it as soon as it can, with a line of its own: it is never kept here as well, or it would be paid twice.
-- What comes beside the pay, as it is (souvenirs), waits in the passport of whoever is played (my.owed).
local waitSaid = -1e9
local function waits(why)                         -- said once for what one moment refuses: the souvenirs and the wage of a tour come together
  log("not paid yet: %s", tostring(why))
  if vh.ticks() - waitSaid < 5000 then return end
  waitSaid = vh.ticks()
  say("your money waits until your wallet takes it")
end
local function owe(sum, what, kind, why)
  my.owed[#my.owed + 1] = {sum = sum, what = what, kind = kind or "wage"}
  while #my.owed > 8 do table.remove(my.owed, 1) end
  waits(why)
end
local function book(what, sum, kind)              -- -> paid now, the sum
  local ok, why, real = J.book(what, sum, kind)
  if not ok then waits(why) end
  return ok, real
end
local function extra(sum, what)                   -- beside the pay, as it is: souvenirs
  local ok, why = vh.cash_add(sum)
  if not ok then ok, why = vh.bank_add(sum) end
  if ok then vh.emit("income", {from = ID, what = what, sum = sum, kind = "gift", t = S.minute()}) else owe(sum, what, "gift", why) end
end
local owedAt = -1e9
local function payOwed()                          -- one at a time, every 20 s
  local o = my.owed[1]
  if not o or vh.ticks() - owedAt < 20000 then return end
  owedAt = vh.ticks()
  if not (tonumber(o.sum) and o.sum >= 1 and o.sum <= 5000) then table.remove(my.owed, 1) return end
  if not (vh.cash_add(o.sum) or vh.bank_add(o.sum)) then return end
  table.remove(my.owed, 1)
  vh.emit("income", {from = ID, what = tostring(o.what or "Stamp book"), sum = o.sum, kind = o.kind or "wage", t = S.minute()})
  vh.note{kind = "receipt", title = tostring(o.what or "Stamp book"), text = "The money that waited is yours now.", amount = "$" .. o.sum, seconds = 8}
  whose.set("my", my, owner) dirty = true
end

-- ---------------------------------------------------------------------------------------------------- stamps
local function stamp(s)
  my.stamps[s.name] = S.day()
  local t = TRIP[s.trip]
  local have = count(t)
  vh.note{kind = "receipt", title = s.name, text = W.SAY[s.name] or "", amount = have .. " of " .. #t.sights, seconds = 10}
  log("stamp %s, %d in all", s.name, total())
  if have == #t.sights and not my.trips[t.id] then
    my.trips[t.id] = S.day()
    local ok, sum = book(t.name, 60 * #t.sights, "prize")      -- booked at once, for whoever is played now; the letter comes after the stamp
    vh.after(9000, function()
      vh.note{kind = "receipt", title = t.name, text = t.letter, amount = ok and "$" .. sum or nil, seconds = 12}
    end)
    vh.emit("diary_line", {from = ID, text = "All stamps of a round trip: " .. t.name})
  end
  if total() == #SIGHTS then S.news("Somebody has every stamp there is. The tourist office is out of ink", {kind = "people", big = true}) end
  save()
end

-- ---------------------------------------------------------------------------------------------------- tours
local R = load(vh.read_file("tour.lua"), "=tour")()(vh, S, J, W, {log = log, say = say,
  done = function(stars, pay, tour)
    local before = J.rank()
    local ok, sum = book(tour.trip.name, pay)
    if stars >= 3 then my.tours = my.tours + 1 end
    my.best = math.max(my.best or 0, stars)
    vh.note{kind = "receipt", title = tour.trip.name, text = string.format("%d of 5 stars", stars), amount = ok and "$" .. sum or nil, seconds = 10}
    J.over{id = "tour:" .. tour.trip.id, title = "A tour: " .. tour.trip.name, pay = sum, good = stars >= 3, stars = stars, since = tour.since}      -- owed counts: it was earned
    J.grown(before)
    save()
  end,
  extra = function(sum, what) extra(sum, what) save() end,
  lost = function(tour)                           -- every guest is gone: nobody is left to pay for it
    say("the guests are gone. Nobody pays for a tour without guests")
    J.over{id = "tour:" .. tour.trip.id, title = "A tour: " .. tour.trip.name, pay = 0, good = false, stars = 1, since = tour.since}
  end})
local function knows(t) return count(t) >= math.min(3, #t.sights) end
local function lead(id)
  local t = TRIP[id]
  if not t then return false end
  if busy() then say("not during a mission. Come back afterwards") return false end
  if R.on then say("a tour is on its way") return false end
  if S.engaged() == "work" then say("first finish the job you are doing") return false end
  if not knows(t) then say("you do not know this trip well enough. Collect three of its stamps first") return false end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) or 0) > 0 then say("not with the police behind you") return false end
  vh.after(0, function()
    local known = {}
    for _, s in ipairs(t.sights) do if my.stamps[s.name] then known[#known + 1] = s end end
    local ok, why = R.start(t, known, J.rank())
    if not ok then say(why) end
    dirty = true
  end)
  return true
end
local function callOff()
  if not R.on then return say("no tour is running") end
  local cost = S.cost(40)
  if R.on.phase ~= "meet" and (vh.cash() or 0) >= cost and vh.cash_take(cost) then vh.emit("expense", {from = ID, what = "a cab for the guests", sum = cost, kind = "way"}) end
  J.over{id = "tour:" .. R.on.trip.id, title = "A tour: " .. R.on.trip.name, pay = 0, good = false, stars = 1, since = R.on.since}
  R.stop("called off")
  say("called off. The guests take a cab")
end
J.offers(function()
  if not cfg.board or R.on then return {} end
  local me = S.me()
  if not me then return {} end
  local here, best, far = S.pos(me), nil, nil
  for _, t in ipairs(W.TRIPS) do if knows(t) then local d = S.far(here, t.sights[1]); if not far or d < far then best, far = t, d end end end
  if not best then return {{id = "none", title = "A tour with guests", pay = 500, minutes = 10, ok = false, why = "Collect three stamps of a round trip first"}} end
  local taken = S.engaged() == "work"
  return {{id = "tour:" .. best.id, title = "A tour: " .. best.name, pay = 550, minutes = 10, place = best.sights[1].name, at = {x = best.sights[1].x, y = best.sights[1].y, z = best.sights[1].z},
    ok = not taken, why = taken and "First finish the job you are doing" or nil}}
end)
J.take(function(id) lead(id:match("^tour:(%a+)$") or "") end)

-- ---------------------------------------------------------------------------------------------------- the clock
local still, last, resumeAt = nil, nil, 0
local LONGEST = 45 * 60                           -- seconds of play a tour may take; a good one takes ten minutes
local long, longOf = 0, nil                       -- seconds the tour longOf has taken: counted here, a pause and a hospital bed do not count
local toldJob                                     -- the tour the job mods know of: one job at a time
local function tellJob(off)
  local id = not off and R.on and "tour:" .. R.on.trip.id or nil
  if id == toldJob then return end
  if toldJob then vh.emit("job_on", {from = ID, id = toldJob, on = false}) end
  toldJob = id
  if id then vh.emit("job_on", {from = ID, id = id, on = true}) end
end
vh.every(1000, function()
  tellJob()
  if dirty then dirty = false fill() end
  local me, now = S.me(), vh.ticks()
  if not me or vh.paused() or now < resumeAt then return end
  if busy() then still = nil if R.on then R.stop("a mission") say("a mission begins. The guests take a cab, and it costs nothing") end return end
  if not S.alive(me) then return end
  payOwed()
  if R.on ~= longOf then longOf, long = R.on, 0 end
  long = long + 1
  if R.on and long > LONGEST then                -- nobody waits for ever: the board is free again
    local t = R.on
    R.stop("too long")
    J.over{id = "tour:" .. t.trip.id, title = "A tour: " .. t.trip.name, pay = 0, good = false, stars = 1, since = t.since}
    say("the guests have waited long enough. They take a cab")
  end
  R.tick(now)
  tellJob()
  if not cfg.stamps or S.car(me) or (n("ENTITY::GET_ENTITY_SPEED", me) or 0) > 0.8 then still = nil return end
  local p, near = S.pos(me), nil
  for _, s in ipairs(SIGHTS) do if not my.stamps[s.name] and S.far(p, s) <= 70 and math.abs(p.z - s.z) < 60 then near = s break end end
  if not near then still = nil return end
  if last ~= near then last, still = near, nil end
  still = (still or 0) + 1
  if still >= 2 then still = nil stamp(near) end
end)

-- ---------------------------------------------------------------------------------------------------- the pages
local function nextOf(t)                          -- the nearest sight without a stamp
  local me = S.me()
  local here, best = me and S.pos(me), nil
  for _, s in ipairs(t.sights) do if not my.stamps[s.name] and here and (not best or S.far(here, s) < S.far(here, best)) then best = s end end
  return best
end
local function show(t)
  local s = nextOf(t)
  if not s then return say("you have all stamps of this trip") end
  vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = ID})
  say("the way leads to " .. s.name)
end
function fill()
  page:clear()
  page:section("Your stamp book")
  page:status("Stamps", function() return total() .. " of " .. #SIGHTS end)
  page:status("As a guide", function() return J.rankText() end)
  if R.on then page:status("Tour", function() return R.on and R.on.trip.name or "none" end) end
  page:action("Call the tour off", callOff)
  page:help("The guests take a cab, and you pay it.")
  for _, t in ipairs(W.TRIPS) do
    page:section(t.name)
    page:status("Stamps: " .. t.name, function() return count(t) .. " of " .. #t.sights end)
    page:action("The next one: " .. t.name, function() show(t) end)
    page:action("Lead a tour: " .. t.name, function() lead(t.id) end)
    page:help(knows(t) and "Guests wait at the next street. Take a car with enough seats." or "Collect three of its stamps first.")
  end
  page:section("Settings")
  cfg = page:settings({
    {id = "stamps", label = "Stamps", default = true, help = "On foot, near a sight, standing still for two seconds."},
    {id = "board", label = "Tours on the board of Work", default = true},
  })
end
vh.on("docs_ask", function()
  local items = {{kind = "head", text = "Stamp book", right = total() .. " of " .. #SIGHTS, sub = J.rankText()}}
  for _, t in ipairs(W.TRIPS) do
    items[#items + 1] = {kind = "section", text = t.name}
    for _, s in ipairs(t.sights) do items[#items + 1] = {text = s.name, sub = my.stamps[s.name] and W.SAY[s.name] or nil, right = my.stamps[s.name] and "stamped" or "-", tone = my.stamps[s.name] and "good" or "quiet"} end
  end
  vh.emit("docs", {from = "Stamp book", list = {{id = "stamps", name = "Stamp book", group = "Personal", sub = total() .. " of " .. #SIGHTS .. " stamps", items = items}}})
end)
fill()
whose.turn(function() R.stop("the other one") fetch() end)
vh.on("player_spawned", function() R.stop("the game was loaded") still, resumeAt = nil, vh.ticks() + 3000 end)
vh.on("save_loaded", function() R.stop("the game was loaded") fetch() end)
vh.on_stop(function() R.stop("the mod is off") tellJob(true) vh.emit("guide_off", {from = ID}) end)
