-- Traffic stop: a patrol car comes up behind you, you pull over, an officer walks to your window and wants to see your papers.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: the ways to drive, to walk and to turn are calls that other mods of
-- this menu use, but the whole scene has not been seen in the game yet. The log says how long each step took and where the officer stood.
--   why you are stopped   what the police saw (event "stop_ask" of Police Supremacy and others), a general check now and then, or, when
--                   you want it, a checkpoint at the side of the road. One general check in four is for a car like yours that was reported
--                   stolen (describe.lua: its real colour and kind; in testing): it is cleared up, unless yours is stolen. Never in a mission, with stars, or as a passenger
--   making > coming > signal > park > out > walk > face > talk > leave       and, for an arrest: arrest > leave
--   move          you stand in the middle of the road: the officer sends you on to a better place (aside.lua). There in time: they like it. If you
--                   stay, they come to you there, and it counts as late. Away with you: the last warning, as always. In testing
--   ahead (a checkpoint) takes the place of coming, signal and park
--   foot          between talk and talk: out of the car, a straight line, one leg (foot.lua, sober.lua). In testing
--   unit.lua        the patrol car and its two officers. People of ours: the game's own police are left alone
--   talk.lua        what is said, and what comes of it: a word, a warning, a ticket, the car stays, an arrest, a bribe
--   the papers      Licence (event "licence", nobody answers: valid) and Economy ("economy": registered, insured, forged, whose car).
--                   A car the game calls stolen and that is not yours is reported in half of all cases, else there is a doubt
--   what it costs   Economy's bill, or the wallet and then the account. The record: "offence". The points wait in the ticket file
--                   (tickets.lua) until it is over, and the ticket can be objected to; what you said at the window counts there
--   the officers    remember you for twenty days: the last stop, a lie, whether you were honest. A favour or a warning comes once
--   per person      what they know, the papers to show and the tickets are kept for Jason and for Lucia
--   others          gun law ("gun_law"), the tone of the town ("tone"), who sits with you ("with"), a car you just bought ("car_bought")
--   the car stays   until you are sober, have a licence or a new tyre, a day at most. Driven off before that: the next patrol knows ("left").
--                   How you get on: "ride_ask" (Rides) or "drive_me" (Partner). A search asks others: "search_ask" -> "search_find"
--   driving off     one more warning, then it is on your record. A star only when you switched that on
--   no licence      first a fine and an order to show one, then the car stays, the third time an arrest
--   an arrest       the scene of City services ("own_arrest"), then Prison's question ("prison_offer") or the fine. Your car stays where it is
-- Events told: "stop_state" {id, state = none / coming / talk / over, result, fled}, "event_running" while a stop runs. Who asked may give
-- a star for the result "fled". So with the star switched off a flight is told as "ticket" with fled = true.
-- What cannot be read: whether your lights are on. Tyres, windows and the body of the car can.

local ID = "traffic-stop"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local talk = load(vh.read_file("talk.lua"), "=talk")()(vh)
talk.about = load(vh.read_file("describe.lua"), "=describe")()(vh, function(name, ...) return vh.native(name, ...) end)
local W = load(vh.read_file("window.lua"), "=window")()(vh)
local cfg
local function n(name, ...) return vh.native(name, ...) end
local function log(text) vh.log("stop: " .. text) end
local function tr(text) return vh.translate(text) end
local unit = load(vh.read_file("unit.lua"), "=unit")()(vh, {n = function(...) return n(...) end, S = S, log = log})
local foot                                        -- foot.lua, loaded further down
local flat, pos = S.far, S.pos
local UNARMED = {[0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}
local HAMLET = {name = "Hamlet police station", x = -2654.6, y = -3530.5, z = 10.4}      -- the one that is known for sure (City services)
local PULL, LAST, MOVED, GONE = 18, 15, 6, 25     -- s to pull over; s after the last warning; m/s and m: that is driving off
local LINE = "traffic-stop"

local stop                                        -- the stop that runs
local timer, tick
local no = 0
local lastEnd, lastText = -1e9, "none yet"
local scene, offer                                -- an arrest goes on in City services; Prison asks what you want
local parked                                      -- your car, left where it is: {car, mark, till, tow, why, from, at}
local left                                        -- you drove it away all the same: {model, till}, until a patrol has spoken of it
local order                                       -- papers to be shown: {keys, till (minute), x, y, name, model}
local points, gonePoints                          -- below
local file = load(vh.read_file("tickets.lua"), "=tickets")()(vh, ID, S, {on = function() return cfg.object end, points = function(...) return points(...) end, gone = function(...) return gonePoints(...) end})
local whose                                       -- "jason", "lucia" or "you": what the police know is kept for each
local function put(name, v) if whose then vh.store.set(name .. "_" .. whose, v) end end
local function kept(name)                         -- before 0.4 both shared one: it goes to the one who is played first
  local v = vh.store.get(name .. "_" .. whose, nil)
  if v ~= nil then return v end
  v = vh.store.get(name, nil)
  if v == nil then return nil end
  vh.store.set(name, nil)
  put(name, v)
  return v
end

-- ---------------------------------------------------------------------------------------------------- what the officers know of today
local day
local nolic, officers, bought = 0, {}, {}         -- how often without a licence; name -> {manner, day, last, lied, honest, warned}; model -> the day you bought one
local REMEMBER, CREW = 20, 12                     -- days they know you; how many of them
local function today()
  if type(day) ~= "table" or day.no ~= S.day() or type(day.warned) ~= "table" or type(day.officers) ~= "table" then
    day = {no = S.day(), stops = 0, warnings = 0, tickets = 0, warned = {}, officers = {}}
  end
  return day
end
local function keep() put("day", day) put("officers", officers) end
local function memory(name)                       -- what this officer knows of you, or nil
  local m = officers[name]
  if type(m) ~= "table" or not tonumber(m.day) or S.day() - m.day > REMEMBER or m.day > S.day() then officers[name] = nil return nil end
  if type(m.warned) ~= "table" then m.warned = {} end
  return m
end
local function remember(name, more)               -- how it ended this time
  local m = memory(name) or {warned = {}}
  for k, v in pairs(more) do m[k] = v end
  m.day, officers[name] = S.day(), m
  local list = {}
  for k, v in pairs(officers) do list[#list + 1] = {k, type(v) == "table" and tonumber(v.day) or 0} end
  table.sort(list, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
  for i = CREW + 1, #list do if list[i][1] ~= name then officers[list[i][1]] = nil end end
end
local function who(name)                          -- the officer: {name, manner, again, past, warned}
  local d = today()
  name = type(name) == "string" and name:gsub("^Officer%s+", ""):sub(1, 24) or nil
  if not name or name == "" then
    local met = {}
    for k in pairs(d.officers) do met[#met + 1] = k end
    for k in pairs(officers) do if not d.officers[k] and memory(k) then met[#met + 1] = k end end
    table.sort(met)
    name = #met > 0 and math.random(100) <= 25 and met[math.random(#met)] or talk.NAMES[math.random(#talk.NAMES)]
  end
  local again, m = d.officers[name] ~= nil, memory(name)
  local known = d.officers[name] or m and m.manner
  local manner = talk.MANNERS[known] and known or talk.ORDER[math.random(#talk.ORDER)]
  if cfg.manner > 1 then manner = talk.ORDER[cfg.manner - 1] end
  d.officers[name] = manner
  keep()
  local warned = {}                               -- today by anybody, or ever by this one: a warning comes once
  for k in pairs(d.warned) do warned[k] = true end
  for k in pairs(m and m.warned or {}) do warned[k] = true end
  return {name = name, manner = manner, again = again, warned = warned, past = m and {days = S.day() - m.day, last = m.last, lied = m.lied == true, honest = m.honest == true} or nil}
end

-- ---------------------------------------------------------------------------------------------------- what the others say
local heard = {}                                  -- event -> {at, v}
for _, e in ipairs({"licence", "economy", "record", "body", "belt", "custody", "gun_law", "tone", "road_limit"}) do
  vh.on(e, function(_, v) if type(v) == "table" then heard[e] = {at = vh.ticks(), v = v} end end)
end
local function said(e, ms) local h = heard[e]; return h and vh.ticks() - h.at < ms and h.v or nil end
local with = {}                                    -- who is with you: from -> true, "partner" or "fare"
vh.on("with", function(_, v)
  if type(v) ~= "table" or type(v.from) ~= "string" or v.kind == "pet" then return end
  local many = tonumber(v.seats) or v.kind == "fare" and tonumber(v.n) or 0
  with[v.from] = many > 0 and ((v.kind == "partner" or v.kind == "fare") and v.kind or true) or nil
end)
local function has(kind) for _, k in pairs(with) do if k == kind then return true end end return false end
vh.on("car_bought", function(_, v)                -- from whoever sold you a car: the contract does as a paper for three days
  if type(v) ~= "table" or type(v.model) ~= "string" or v.model == "" or v.stolen == true then return end      -- a stolen one has no contract
  bought[v.model:lower():sub(1, 40)] = S.day()
  put("bought", bought)
end)
local function contract(car)
  local ok, name = pcall(function() return tostring(vh.model_name(vh.model_key(car) or 0) or ""):lower() end)
  local since = ok and tonumber(bought[name])
  return since ~= nil and S.day() - since >= 0 and S.day() - since <= 3
end
local function running(part) return vh.better and vh.better.running and vh.better.running(part) or false end
local function papers()
  local e = said("economy", 10000)
  local p = e and type(e.papers) == "table" and e.papers or {}
  local l = said("licence", 15000)
  local kinds = l and type(l.kinds) == "table" and l.kinds or nil
  local state = kinds and kinds.car or p.licence == false and (p.suspended and "suspended" or "none") or "valid"
  if state ~= "none" and state ~= "suspended" and state ~= "expired" then state = "valid" end
  local fake = l and type(l.forged) == "table" and l.forged or {car = p.forged, gun = p.forged_gun}
  -- A forged card says valid where there is none, until somebody looks closely (talk.lua). It helps nobody who is suspended, and not when
  -- the card is lost. real: what the register knows, for the police station. Economy alone calls a forged licence a licence.
  local card = not (l and l.card == "lost")
  local real = not kinds and fake.car == true and "none" or state
  local forged = fake.car == true and real == "none" and card
  local gun = p.gun ~= false
  if kinds and kinds.gun then gun = kinds.gun == "valid" end
  local forgedGun = fake.gun == true and not (kinds and kinds.gun == "valid")
  return {licence = forged and "valid" or real, real = real, card = card, registered = p.registered ~= false, insured = p.insured ~= false, forged = forged, forgedGun = forgedGun, mine = p.mine,
    gun = gun or forgedGun, known = e ~= nil}
end
local function drunk()                            -- 0 to 1
  local ok, v = pcall(n, "PED::_GET_PED_DRUNKNESS", S.me())
  local b = said("body", 10000)
  return math.max(ok and type(v) == "number" and v or 0, b and (tonumber(b.drunk) or 0) / 100 or 0)
end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) or 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function driving(ped)                       -- the car you drive, or nil and why it is none for a traffic stop
  local car = S.car(ped)
  if not car then return nil, "sit in a car first" end
  if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= ped then return nil, "you do not drive" end
  local ok, boat = pcall(n, "VEHICLE::IS_THIS_MODEL_A_BOAT", vh.model_key(car) or 0)
  local high, h = pcall(n, "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false)
  if ok and boat or n("ENTITY::IS_ENTITY_IN_WATER", car) or high and type(h) == "number" and h > 6 then return nil, "this is no road vehicle" end
  return car
end
local function whyNot()                           -- why nobody can be stopped now
  local ped = S.me()
  if not vh.has("road_near") or not vh.has("talk") or not vh.has("spawn_vehicle") then return "this needs a newer menu" end
  if not ped or not S.alive(ped) or vh.paused() then return "not now" end
  if stop then return "one stop at a time" end
  if scene or offer or (said("custody", 10000) or {}).on then return "they have you already" end
  if vh.has("mission") and vh.mission() ~= false then return "a mission runs" end
  if wanted() > 0 then return "the police are after you" end
  local car, why = driving(ped)
  if not car then return why end
  if S.room() < 1 then return "too many people of the mods are around" end
end

-- ---------------------------------------------------------------------------------------------------- money, points, the record
local function offend(what, o)                    -- on the record. o.due: what of the fine is still open, o.paid: what was paid at once; without both nobody has asked for it
  no = no + 1
  local id = ID .. ":" .. S.minute() .. ":" .. no
  vh.emit("offence", {id = id, from = ID, what = what, key = o.key, grade = o.grade or 1, seen = "officer", evidence = 70, who = o.who, fine = o.fine or 0, due = o.due, paid = o.paid, settled = o.settled, area = S.area(), day = S.day()})
  S.deed(o.deed or "traffic", {seen = "officer", who = o.who})
  return id
end
-- On the record with its fine: a bill, or the wallet and then the account. What neither of them gives stays open on the record
-- (due), as a fine of Police Supremacy does: whoever keeps the record asks for it. Answers the id, how, and how much of it was paid.
local function fined(sum, what, o)
  sum = math.floor(sum)
  o.fine, o.due, o.paid = math.max(0, sum), 0, 0
  if sum < 1 then return offend(what, o), "nothing", 0 end
  if said("economy", 10000) then
    o.due = sum
    local id = offend(what, o)
    vh.emit("bill", {from = "Police", what = what, amount = sum, kind = "fine", offence = id, t = S.minute()})
    return id, "bill", sum
  end
  local part = math.floor(math.min(sum, vh.cash() or 0))
  if part > 0 and not vh.cash_take(part, "A fine") then part = 0 end
  local rest = sum - part
  if rest > 0 and vh.has("bank") and (vh.bank() or 0) >= rest and vh.bank_take(rest, "A fine") then rest = 0 end
  if rest > 0 then log("$" .. rest .. " of $" .. sum .. " could not be paid: it stays open on the record") end
  if sum > rest then vh.emit("expense", {from = ID, what = "a fine, " .. what, sum = sum - rest, kind = "law", t = S.minute()}) end
  o.paid, o.due = sum - rest, rest
  return offend(what, o), rest > 0 and "part" or "paid", sum - rest
end
function points(count, why)
  if count < 1 then return end
  vh.emit("points", {points = count})
  vh.emit("licence_set", {points = count, why = why})
end
function gonePoints(count) vh.emit("points_gone", {points = count}) end
-- A star only when the player wants that. With an officer in view the game makes three of one: the most possible is held at the number
-- meant for a moment, as Police Supremacy does it.
local cap
local function capBack()
  if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == cap.level then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end
  cap = nil
end
local function star(level, always)                -- always: you ran out of an arrest, that is no driving off
  if not (cfg.stars or always) or mission() then return false end
  vh.emit("police_called", {from = ID})
  capBack()
  local most = n("PLAYER::GET_MAX_WANTED_LEVEL")
  if type(most) == "number" and most > level and wanted() < level then
    cap = {level = level, was = most}
    n("PLAYER::SET_MAX_WANTED_LEVEL", level)
    vh.after(2500, capBack)
  end
  n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", S.me(), level)
  return true
end

-- ---------------------------------------------------------------------------------------------------- papers to be shown within a day
local WHAT = {licence = "licence", card = "licence card", registered = "registration", insured = "insurance", wreck = "the car, mended"}
-- A window that is only rolled down reads as broken, too (measured on 2026-12-25). So glass counts only on a car that was hit.
local function hit(car) local ok, body = pcall(n, "VEHICLE::GET_VEHICLE_BODY_HEALTH", car) return ok and type(body) == "number" and (body > 1.5 and body / 1000 or body) < 0.97 end
local function broken(car)                        -- what an officer sees of it: {tyre, glass, body}
  local function read(name, ...) local ok, v = pcall(n, name, ...); if ok then return v end end      -- false is an answer, too
  local d = {}
  for _, w in ipairs({0, 1, 4, 5}) do d.tyre = d.tyre or read("VEHICLE::IS_VEHICLE_TYRE_BURST", car, w, false) == true end
  d.glass = hit(car) and (read("VEHICLE::IS_VEHICLE_WINDOW_INTACT", car, 0) == false or read("VEHICLE::IS_VEHICLE_WINDOW_INTACT", car, 1) == false)
  local body = read("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)
  d.body = type(body) == "number" and (body > 1.5 and body / 1000 or body) < 0.45
  return d
end
local place                                       -- the prompt at the police station
local function noPlace() if place then vh.note_close(place); place = nil end end
local function orderText()
  if not order then return "none" end
  local out = {}
  for i, k in ipairs(order.keys) do out[i] = tr(WHAT[k] or k) end
  return table.concat(out, ", ")
end
local function hoursLeft() return order and math.max(0, math.ceil((order.till - S.minute()) / 60)) or 0 end
local function dropOrder()
  noPlace()
  if order then S.undate("order") end
  order = nil
  put("order", nil)
end
local function dated()
  if not order then return end
  S.date("order", "Show your papers to the police", order.till // 1440, order.till % 1440 // 60, {x = order.x, y = order.y, z = order.z})
end
vh.on("place_found", function(_, v)               -- Map markers knows the police stations
  if type(v) ~= "table" or v["for"] ~= ID or not order or type(v.list) ~= "table" then return end
  for _, p in ipairs(v.list) do
    if p.kind == "police" and tonumber(p.x) and tonumber(p.y) then
      order.x, order.y, order.z, order.name = p.x, p.y, tonumber(p.ground) or 0, tostring(p.name or "Police station")
      put("order", order)
      log("papers to be shown at " .. order.name)
      return dated()
    end
  end
end)
local function setOrder(s, keys)
  local list = {}
  for _, k in ipairs(keys) do if WHAT[k] then list[#list + 1] = k end end
  if #list == 0 then return end
  dropOrder()
  order = {keys = list, till = S.minute() + 1440, x = HAMLET.x, y = HAMLET.y, z = HAMLET.z, name = HAMLET.name, model = S.keep(s.car)}
  put("order", order)
  dated()
  vh.emit("place_find", {["for"] = ID, kinds = {"police"}, from = 0, to = 100000, most = 3})
  log("papers to be shown within a day: " .. table.concat(list, ", "))
  vh.notify("Police: show your papers at a police station within a day. The way is in your documents")
end
local function showPapers(where)                  -- at the station, or sent by phone. true when that settles it
  if not order then vh.notify("Police: nobody waits for papers of yours") return false end
  local p = papers()
  local car = S.car(S.me())
  for _, k in ipairs(order.keys) do
    if k == "licence" then
      if p.real ~= "valid" then vh.notify("Police: you still have no valid licence") return false end
    elseif k == "card" then
      if not p.card then vh.notify("Police: you still have no licence card. The motor vehicle office makes a new one") return false end
    elseif k == "wreck" then
      if not car or S.keep(car) ~= order.model then vh.notify("Police: come in the car they stopped you in. They want to see it mended") return false end
      if where == "phone" then vh.notify("Police: they want to see the car itself. Bring it") return false end
      local d = broken(car)
      if d.glass then for side = 0, 1 do pcall(n, "VEHICLE::ROLL_UP_WINDOW", car, side) end end      -- only down? Then the next try goes through
      if d.tyre or d.glass or d.body then vh.notify("Police: the car is not mended yet") return false end
    elseif p.known and not (car and S.keep(car) == order.model) then
      vh.notify("Police: come in the car they stopped you in. It is about its papers") return false
    elseif not p[k] then
      vh.notify("Police: " .. (k == "insured" and "the car still has no insurance" or "the car is still not registered")) return false
    end
  end
  if where == "phone" and not vh.cash_take(20, "Papers sent to the police") then vh.notify("Police: sending them costs $20, and you do not have it on you") return false end
  if where == "phone" then vh.emit("expense", {from = ID, what = "papers sent", sum = 20, kind = "law", t = S.minute()}) end
  log("papers shown, " .. where)
  dropOrder()
  vh.notify("Police: thank you, that settles it")
  return true
end
local function tickOrder()                        -- every two seconds while there is one
  local busy = S.engaged()
  if mission() or busy == "custody" or busy == "hospital" then order.held = true return end      -- nobody can go to a station now: no fine for it, and nothing in a mission
  if order.held then                              -- free again: the usual quarter of an hour at least
    order.held = nil
    if order.till - S.minute() < 181 then order.till, order.told = S.minute() + 181, nil; put("order", order); dated() end
  end
  if S.minute() >= order.till then
    local sum = S.cost(math.floor(150 * cfg.fines / 100))
    dropOrder()
    fined(sum, "papers not shown", {})
    vh.note{kind = "alarm", title = "Police", text = "You did not show your papers in time.", amount = sum > 0 and "$" .. sum or nil}
    return
  end
  if order.till - S.minute() < 180 and not order.told then
    order.told = true
    put("order", order)
    vh.notify("Police: about fifteen minutes are left to show your papers")
  end
  local p = S.me()
  local at = p and pos(p)
  local near = at and flat(at, order) < 35 and not stop
  if near and not place then place = vh.prompt{text = "Show your papers", at = {x = at.x, y = at.y, z = at.z}, radius = 30, on_use = function() if showPapers("at the station") then noPlace() end end}
  elseif not near then noPlace() end
end

-- ---------------------------------------------------------------------------------------------------- the car stays where it is
local function unpark()
  if parked and parked.mark then vh.marker_remove(parked.mark) end
  parked = nil
end
local function roadside(car)                      -- next to the road on the right, or nil when it does not stand on it
  local at = pos(car)
  local r, way = unit.road(at, 25)
  if not r or not n("PATHFIND::IS_POINT_ON_ROAD", {x = at.x, y = at.y, z = at.z}, car) then return nil end
  if math.cos(way - unit.heading(car)) < 0 then way = way + math.pi end
  for side = 3, 12 do
    local p = {x = r.x + math.cos(way) * side, y = r.y + math.sin(way) * side, z = at.z}
    if not n("PATHFIND::IS_POINT_ON_ROAD", p, car) then
      return {x = r.x + math.cos(way) * (side + 1), y = r.y + math.sin(way) * (side + 1), z = at.z + 0.5}, way
    end
  end
end
local function aside(how)                         -- off the road, never away: it is your car
  local car = parked and parked.car
  if not car or not S.there(car) or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) then return end
  local to, way = roadside(car)
  if to then
    n("ENTITY::SET_ENTITY_COORDS", car, to, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", car, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    parked.place = to
  end
  log("the car: " .. how .. (to and ", put next to the road" or ", it does not stand on the road, so it stays"))
end
-- When may you drive it again? As soon as the reason is gone, and after a day in any case.
local WAIT = {drunk = "sober up first", refused = "wait six hours", licence = "get a valid licence first", tyre = "have the tyre mended first", stolen = "it is reported as stolen"}
local function mayDrive(p)
  local now = S.minute()
  if not p.why or not cfg.stays or now > p.till then return true end
  if p.why == "drunk" then return drunk() < 0.2 end
  if p.why == "refused" then return now - p.from >= 360 end
  if p.why == "licence" then return papers().real == "valid" end
  if p.why == "tyre" then return not broken(p.car).tyre end
  return false
end
local function keepHere(s, tow, why)
  unpark()
  local mark = vh.marker_add_for(s.car, "friendly")
  if mark then vh.marker_colour(mark, "yellow") end
  parked = {car = s.car, mark = mark, till = S.minute() + 1440, from = S.minute(), tow = tow and "wait" or nil, at = vh.ticks(), why = why, place = pos(s.car)}
end
vh.on("service_state", function(_, v)             -- the tow truck of City services
  if type(v) ~= "table" or v.id ~= ID .. ":tow" or not parked then return end
  parked.towAt = vh.ticks()
  if v.state == "none" then parked.tow = "alone"; log("no tow truck: " .. tostring(v.text))
  elseif v.state == "working" and parked.tow == "asked" then
    parked.tow = nil
    aside("the tow truck is here")
    vh.emit("service_done", {id = ID .. ":tow"})
  elseif v.state == "gone" and parked.tow == "asked" then parked.tow = "alone" end
end)
local function tickParked(now)
  local p, ped = parked, S.me()
  if not S.there(p.car) or S.minute() > p.till then return unpark() end
  if stop or not ped then return end
  if S.car(ped) == p.car then
    if mayDrive(p) or mission() then return unpark() end
    if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", p.car, -1) ~= ped then      -- somebody else drives: that is allowed, but not for every reason
      if unit.speed(p.car) > MOVED and (p.why == "drunk" or p.why == "refused" or p.why == "licence") then unpark() end
      return
    end
    if not p.warned then p.warned = true vh.notify("Police: this car stays here, " .. WAIT[p.why] .. ". Somebody else may drive it") end
    if unit.speed(p.car) > MOVED and flat(pos(p.car), p.place) > GONE then
      left = {model = S.keep(p.car), till = S.minute() + 1440}
      put("left", left)
      log("driven away although it had to stay (" .. p.why .. ")")
      S.deed("traffic", {seen = "nobody"})
      vh.notify("Police: you drove off with a car that had to stay. The next patrol knows it")
      unpark()
    end
    return
  end
  if p.tow == "wait" and now - p.at > 4000 and S.room() >= 2 then
    local at = pos(p.car)
    p.tow, p.towAt = "asked", now
    vh.emit("service_ask", {id = ID .. ":tow", from = ID, kind = "tow", at = {x = at.x, y = at.y, z = at.z}, text = "The police have your car taken off the road"})
  elseif p.tow == "asked" and now - p.towAt > 150000 or p.tow == "wait" and now - p.at > 120000 or p.tow == "asked" and now - p.towAt > 4000 and not running("city-services") then p.tow = "alone"
  elseif p.tow == "alone" and flat(pos(p.car), pos(ped)) > 30 and not S.seen(pos(p.car)) then      -- nobody comes for it: it is put aside when you do not look
    p.tow = nil
    aside("no truck came")
  end
end
-- How do you get on without it? A cab, or whoever sits beside you takes the wheel. Asked once, when the officers have gone.
local homes, onward, asks = {}, nil, nil           -- your homes; the panel; the question to your partner
vh.on("places", function(_, v)
  if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
  homes = {}
  for _, h in ipairs(v.list) do if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homes[#homes + 1] = h end end
end)
local function goal()                              -- your mark on the map, else your nearest home
  local ok, on = pcall(n, "HUD::IS_WAYPOINT_ACTIVE")
  local ok2, at = pcall(n, "MAP::_GET_WAYPOINT_COORDS")
  if ok and ok2 and on == true and type(at) == "table" and tonumber(at.x) then return {name = "your mark on the map", x = at.x, y = at.y, z = at.z or 0} end
  local p, best, d = pos(S.me()), nil, nil
  for _, h in ipairs(homes) do local far = flat(h, p) if not d or far < d then best, d = h, far end end
  return best and {name = tostring(best.name or "home"):sub(1, 40), x = best.x, y = best.y, z = tonumber(best.z) or 0}
end
local function closeOnward() asks = nil if onward then W.close(onward) onward = nil end end
local function wayOn(why, alone)                   -- alone: your partner has said no
  if not cfg.onward or not vh.has("decide") or stop or not parked or mission() or not S.alive(S.me()) then return end
  local to, options = running("rides") and goal() or nil, {}
  if to then options[1] = {id = "cab", text = "Call a cab", right = to.name} end
  if not alone and has("partner") and why ~= "tyre" and why ~= "stolen" then options[#options + 1] = {id = "partner", text = "Let your partner drive"} end
  if #options == 0 then return end
  onward = W.decide{title = "Police", window = {icon = "car"}, text = "Your car stays here. How do you get on?", options = options, confirm = "Choose", cancel = "I walk", seconds = 30, on_answer = function(id)
    onward = nil
    log("the way on: " .. tostring(id))
    if id == "cab" then vh.emit("ride_ask", to)
    elseif id == "partner" then
      local ask = {why = why}
      asks = ask
      vh.emit("drive_me", {from = ID, why = why == "licence" and "licence" or "drunk", agreed = true})      -- you have chosen it here already
      vh.after(1500, function() if asks == ask then asks = nil wayOn(why, true) end end)      -- nobody heard it
    end
  end}
end
vh.on("drive_me_state", function(_, v)
  local ask = asks
  if not ask or type(v) ~= "table" then return end
  asks = nil
  if v.ok ~= true then return wayOn(ask.why, true) end
  if parked and (parked.tow == "wait" or parked.tow == "alone") then parked.tow = nil end      -- it drives away in a moment, no truck is needed
end)
local slow
local function look()                             -- the slow clock: only while there is something to look after
  if slow then return end
  slow = vh.every(2000, function()
    if vh.paused() then return end
    if parked then tickParked(vh.ticks()) end
    if order then tickOrder() end
    if not parked and not order then vh.cancel(slow); slow = nil end
  end)
end

-- ---------------------------------------------------------------------------------------------------- the end of a stop
local function tell(s, state, result)
  if s.over then return end
  s.over, s.answered = state == "over" or state == "none", true
  local fled = result == "fled"
  vh.emit("stop_state", {id = s.id, state = state, result = fled and not cfg.stars and "ticket" or result, fled = fled or nil})
end
local function engine(s, on)
  if S.there(s.car) then n("VEHICLE::SET_VEHICLE_ENGINE_ON", s.car, on, on, false) end
end
local function giveBack(s)
  if s.panel then W.close(s.panel); s.panel = nil end
  vh.task_line(LINE)
  if s.window and S.there(s.car) then pcall(n, "VEHICLE::ROLL_UP_WINDOW", s.car, s.window) end
  s.window = nil
  foot.over(s)
  if s.goal then vh.marker_remove(s.goal) s.goal = nil end
  if s.engine and not s.stay then engine(s, true) end
  s.engine = nil
end
local function finish(s, why)                     -- nothing of it is left
  if stop ~= s then return end
  stop = nil
  giveBack(s)
  unit.over(s.u, why)
  tell(s, "over", s.result)
  vh.emit("stage_people", {from = ID, n = 0})
  lastEnd, lastText = vh.ticks(), s.word or why
  log(string.format("over: %s, result %s, %.0f s", why, tostring(s.result), (vh.ticks() - s.start) / 1000))
  if timer then vh.cancel(timer); timer = nil end
end
local function drop(s, why, text)                 -- it cannot go on: no harm done to you
  if s.state == "making" and not s.answered then tell(s, "none") end
  if text then vh.notify("Police: " .. text) end
  finish(s, why)
end
local function go(s, state) s.state, s.since = state, vh.ticks(); log(string.format("%s, %.1f s after the start", state, (s.since - s.start) / 1000)) end
local function leave(s, result)                   -- the officer goes back, both get in and drive off
  giveBack(s)
  s.result = result
  tell(s, "over", result)
  go(s, "leave")
end
local function flee(s, why, what)
  local d = today()
  d.fled = true
  remember(s.officer.name, {manner = s.officer.manner, last = "fled"})
  keep()
  s.stay, s.word = nil, "you drove off"
  offend(what or "driving away from a stop", {key = "fled", grade = 2, who = "Officer " .. s.officer.name, deed = "fled"})
  local starred = star(1)
  vh.notify("Police: " .. why .. (starred and ". Now they are after you" or ". That is on your record"))
  unit.light(s.u, "loud")
  leave(s, "fled")
end
local function attacked(s, why)
  s.u.angry, s.word = true, "you attacked an officer"
  today().fled = true
  remember(s.officer.name, {manner = s.officer.manner, last = "fled"})
  keep()
  offend("threatening an officer", {key = "threat", grade = 3, who = "Officer " .. s.officer.name, deed = "crime"})
  star(2)
  s.result = "fled"
  vh.notify("Police: " .. why .. ". That is on your record")
  finish(s, why)
end

-- ---------------------------------------------------------------------------------------------------- an arrest
local RIDE = {"whole", "part", "skip"}
local function settled(x, how)                    -- "fine" or "prison"
  if how == "fine" and x.sum > 0 then
    vh.note{kind = "receipt", title = "Police", text = tr("You were arrested, and it costs you:") .. " " .. x.said, amount = "$" .. x.sum}
  end
  fined(how == "fine" and x.sum or 0, x.what, {key = x.key, grade = 2, who = x.who, settled = true, deed = "arrest"})      -- served or paid: no judge after that
  if x.key == "warrant" then vh.emit("record_set", {warrant = false, arrest = true}) end
  if x.place then vh.emit("own_arrest_end", {how = how}) end
  S.news("The police arrested a driver at a traffic stop", {kind = "police"})
  log("arrest settled: " .. how)
end
local function settle(x)
  if running("prison") then                       -- its question comes; no answer in a minute: the fine
    offer = {x = x, till = vh.ticks() + 60000}
    vh.emit("prison_offer", {from = ID, fine = x.sum, home = x.home, how = "arrest"})
    vh.after(60500, function() if offer and offer.x == x then offer = nil; settled(x, "fine") end end)
    return
  end
  if x.place then return settled(x, "fine") end
  vh.dim(1, 800, "At the police station")         -- nobody can take you there: the picture goes dark for a moment, you stay where you are
  vh.after(3500, function() vh.dim(0, 900); settled(x, "fine") end)
end
vh.on("prison_answer", function(_, v)
  if not offer or type(v) ~= "table" then return end
  local x = offer.x
  offer = nil
  settled(x, v.yes == true and "prison" or "fine")
end)
vh.on("own_arrest_state", function(_, v)          -- said again every three seconds: still at it
  local x = scene
  if not x or type(v) ~= "table" then return end
  x.till = vh.ticks() + 10000
  if v.state == x.state then return end
  x.state = v.state
  log("arrest: " .. tostring(v.state) .. (v.text and ", " .. tostring(v.text) or ""))
  if v.state == "refused" then scene = nil; settle(x)
  elseif v.state == "station" then scene = nil; x.place = v.place or "street"; settle(x)
  elseif v.state == "over" then
    scene = nil
    if v.how == "broken" then return settle(x) end
    if v.down == true then return vh.emit("wanted_hurt", {from = ID, level = 1, died = true}) end      -- Police Supremacy: they wait at the hospital
    if v.how ~= "ran" then return end             -- a mission, a load, a switch: that is all
    today().fled = true
    keep()
    offend("running from an arrest", {key = "fled", grade = 2, who = x.who, deed = "fled"})
    vh.notify("Police: " .. tostring(v.text) .. (star(2, true) and ". Now they are after you" or ". That is on your record"))
  end
end)
local function tickScene()                        -- nobody says anything any more: City services was switched off
  if not scene then return end
  if vh.paused() then scene.till = vh.ticks() + 10000 end
  if vh.ticks() > scene.till then
    local x = scene
    scene = nil
    log("no word from City services in state " .. tostring(x.state))
    vh.emit("own_arrest_stop", {})
    return settle(x)
  end
  vh.after(1000, tickScene)
end
local function arrest(s)                          -- you stand outside: City services takes over, or it is settled here
  local at, v = pos(s.ped), s.c.verdict
  local x = {sum = S.cost(math.max(v.fine, math.floor(500 * cfg.fines / 100))), what = v.text, said = v.said, key = v.why, who = "Officer " .. s.officer.name, state = "asked", till = vh.ticks() + 3000,
             home = {x = at.x, y = at.y, z = at.z, h = unit.heading(s.ped)}}
  keepHere(s, s.c.aside == false)
  look()
  s.stay, s.word = true, "an arrest"
  local by = running("city-services") and S.car(s.ped) == nil
  if by then
    scene = x
    -- lent: he cuffs you and stays until the car of the station has you; then he is ours again
    vh.emit("own_arrest", {from = ID, level = 1, fine = x.sum, ride = RIDE[cfg.ride] or "part", talk = true, officer = S.alive(s.u.officer) and tostring(s.u.officer) or nil, lent = true})
    vh.after(1000, tickScene)
  else settle(x) end
  -- After the arrest was asked for: then Police Supremacy leaves it to us. Without City services and Prison nothing was asked, and it
  -- would arrest you a second time: then it hears of a ticket.
  tell(s, "over", (by or offer) and "arrest" or "ticket")
  s.result = "arrest"
  giveBack(s)
  go(s, "hand over")
end

-- ---------------------------------------------------------------------------------------------------- at the window
local function facts(s)
  local ped, car, p, d = s.ped, s.car, papers(), today()
  local inCar = S.car(ped) == car
  local function read(name, ...) local ok, v = pcall(n, name, ...); return ok and v or nil end
  local stolen = read("VEHICLE::IS_VEHICLE_STOLEN", car) == true and p.mine ~= true
  local damage, seat = broken(car), s.seat or {x = -0.4}
  damage.glass = s.glass == true                 -- read before the mod rolled that window down
  local gun = read("WEAPON::GET_BEST_PED_WEAPON", ped, false, false)
  local record, belt = said("record", 12000) or {}, said("belt", 10000)
  local law, tone = said("gun_law", 30000), (said("tone", 600000) or {}).value
  if law and law.off then law = nil end
  local own = law and type(law.now) == "table" and law.now or nil      -- Gun permits runs: it decides and books what a search finds
  local wrong = own and (type(own.hand) == "table" and own.hand.ok ~= true or type(own.carried) == "table" and own.carried.ok ~= true) or false
  local classes, legal = law and type(law.classes) == "table" and law.classes or nil, p.gun
  if classes then
    legal = p.forgedGun
    for _, v in pairs(classes) do legal = legal or v == "valid" end
  end
  local held = vh.weapon(ped)
  local carries = not own and math.type(gun) == "integer" and gun ~= 0 and not UNARMED[gun & 0xFFFFFFFF]
  local crew = inCar and own and math.max(0, math.floor(tonumber(own.crew) or 0)) or 0      -- how many with a gun sit in your car
  return {cause = s.cause, officer = s.officer, look = s.look, two = s.second and s.u.partner ~= nil and s.u.partner ~= s.u.officer or nil, warnBy = s.warnBy, armed = crew > 0 and crew or nil, held = held, papers = p, nolic = nolic, tone = tone == "relaxed" and 10 or tone == "strict" and -10 or 0, company = next(with) ~= nil and inCar, fare = inCar and has("fare") or nil,
    left = cfg.stays and left ~= nil and S.minute() < left.till and S.keep(car) == left.model or nil,
    contract = p.registered == false and contract(car), gunBan = carries and law ~= nil and type(law.ban) == "table", drunk = drunk(), belt = not belt or belt.on == true,
    alike = s.alike, stolen = stolen and ((s.alike or math.random(100) <= 50) and "reported" or "doubt") or nil, warrant = record.warrant == true, probation = record.probation and record.probation ~= 0 or false,
    gunLaw = own and (wrong and "wrong" or "fine") or nil, gun = carries and not legal, forgedGun = carries and p.forgedGun, inHand = held ~= nil and held ~= 0 and not UNARMED[held & 0xFFFFFFFF], damage = damage,
    fled = d.fled, rude = d.rude, bribed = d.bribed, late = s.warned == true, aside = s.aside, moved = s.obeyed, onFoot = not inCar, bike = math.abs(seat.x) < 0.15, hour = S.hour(), cash = vh.cash() or 0,
    bribes = cfg.bribes, breath = cfg.breath, foot = cfg.foot and s.aside ~= false or nil, arrests = cfg.arrests, fines = cfg.fines, price = S.cost}
end
local ACTS = {papers = {4000, "The officer reads your papers"}, breath = {3000, "The device counts"}, search = {7000, "The officer looks into your car"}}
local function act(s, what)                       -- what the officer does before the next sentence
  s.doing, s.doTill = what, vh.ticks() + ACTS[what][1]
  if what == "papers" then S.pose(s.u.officer, "notes") elseif what == "search" then S.still(s.u.officer); unit.toBoot(s.u, s.car) end
end
local function answered(s, id, why)
  if stop ~= s then return end
  s.panel = nil
  if why == "scene" then return drop(s, "a scene of the game began") end
  if why == "unseen" and s.unseen < 2 then s.unseen = s.unseen + 1 return end      -- it never came up: once more
  log(string.format("step %d: %s", s.step.no or 0, id or "no answer (" .. tostring(why) .. ")"))
  if id == "hands" or id == "polite" then
    local w = vh.weapon(s.ped)
    if w and w ~= 0 and not UNARMED[w & 0xFFFFFFFF] then n("WEAPON::SET_CURRENT_PED_WEAPON", s.ped, 0x5595784F, true, 0, false, false, 0) end      -- you put it away yourself
  end
  local looked = s.c.searched
  talk.answer(s.c, id)
  if s.c.searched and not looked and cfg.goods then      -- they look into the car: does another mod have something in there?
    s.findTill = vh.ticks() + 1000
    vh.emit("search_ask", {id = s.id})
  end
  if s.c.engineOff and not s.engine and S.car(s.ped) == s.car then s.engine = true; engine(s, false) end
  s.step = nil
  if s.c.flees then return flee(s, "you drove off at the window") end
  if s.c.footed == "going" then foot.begin(s, vh.ticks()) go(s, "foot") end
end
vh.on("paper_shown", function(_, v)                -- you hold your licence out in the wallet: that is an answer, too
  local s = stop
  if s and s.panel and s.step and s.step.no == 1 and type(v) == "table" and v.kind == "car" then
    W.close(s.panel)
    answered(s, "polite")
  end
end)
vh.on("search_find", function(_, v)
  local s = stop
  if not s or not s.findTill or type(v) ~= "table" or v.id ~= s.id then return end
  log("found in the car: " .. tostring(v.what) .. ", from " .. tostring(v.from))
  s.findTill = nil
  talk.find(s.c, v.what, v.grade)
end)
-- What stands on the window beside the talk: your own papers, and what the officer has found so far.
local LICENCE = {valid = "valid", expired = "run out", suspended = "suspended", none = "none"}
local function known(s)
  local c, out = s.c, {}
  local p = c.papers or {}
  if p.known then
    local licence = p.forged and "forged" or p.licence == "valid" and p.card == false and "card not with you" or LICENCE[p.licence] or "none"
    out[1] = {"Your licence", licence, tone = licence ~= "valid" and "warn" or nil}
    if c.read then                               -- what is wrong with the car stands under it
    elseif p.registered == false or p.insured == false then
      out[2] = {"Car", p.registered == false and "not registered" or "no insurance", tone = "warn"}
    else out[2] = {"Car", "registered and insured"} end
  end
  if c.alike then out[#out + 1] = {"Reported stolen", c.alike, tone = c.has.stolen and "bad" or not c.cleared and "warn" or nil} end
  if c.read then
    if c.cause and c.cause.pace then out[#out + 1] = {"Measured", c.cause.pace, tone = "warn"} end
    for i, key in ipairs(c.keys) do if i <= 5 and talk.WORD[key] then out[#out + 1] = {i == 1 and "Not in order" or "", talk.WORD[key], tone = "bad"} end end
  end
  return out
end
local function show(s, now)
  local u = s.u
  s.tries = (s.tries or 0) + 1
  s.panel = W.talk{urgent = true, window = {title = "Traffic stop", icon = "shield", facts = function() return known(s) end}, ped = u.officer, name = tr("Officer " .. s.officer.name), side = tr(talk.mood(s.c)), level = talk.level(s.c), text = s.step.text, options = s.step.options, seconds = 40,
    on_answer = function(id, why) answered(s, id, why) end}
  if s.panel then
    s.tries = 0
    if cfg.voice and vh.has("say") and (s.step.no == 1 or s.step.last == "word") then vh.say(u.officer, s.step.no == 1 and "greet" or "bye") end
  elseif s.tries > 60 then                        -- fifteen seconds: something else is in the way
    log("no panel can come now, taken as no answer")
    s.tries = 0
    answered(s, nil, "no panel")
  end
end
local function charge(s, v)
  local sum = S.cost(v.fine)
  if v.fine < 1 then sum = 0 end
  local who_ = "Officer " .. s.officer.name
  local id, how, paid = fined(sum, v.text, {key = v.keys[1], grade = v.grade, who = who_})
  local c = s.cause or {}
  file.add{id = id, key = v.keys[1], what = v.text, fine = paid, billed = how == "bill" or nil, points = v.points, grade = v.grade, officer = who_, place = c.place or file.place(pos(s.car)), speed = c.speed, limit = c.limit,
    dark = S.hour() >= 21 or S.hour() < 6, said = s.c.said}
  vh.note{kind = "receipt", title = "Police", text = v.said, amount = "$" .. sum}
  log(string.format("ticket: %s, $%d (%s), %d points", v.text, sum, how, v.points))
end
local function decide(s)                          -- the talk is over: do what the officer said
  local c, d = s.c, today()
  local v = c.verdict
  local said_ = {}
  for i, w in ipairs(v.words or {}) do said_[i] = tr(w) end
  v.said = table.concat(said_, ", ")
  if c.wasRude then d.rude = true end
  for _, what in ipairs({"car", "gun"}) do if c.fakes[what] then vh.emit("forged_found", {what = what}) end end
  if c.has.licence and c.papers.licence ~= "expired" then nolic = c.nolic + 1 elseif c.papers.real == "valid" then nolic = 0 end
  put("nolic", nolic)
  if c.has.stayed then left = nil put("left", nil) end      -- spoken of
  local m = memory(s.officer.name)
  remember(s.officer.name, {manner = s.officer.manner, last = v.kind, honest = c.honest == true})
  officers[s.officer.name].lied = c.said.lied or m ~= nil and m.lied and not c.honest or nil      -- the truth makes up for an old lie
  if v.warned then officers[s.officer.name].warned[v.warned] = true end
  log(string.format("verdict: %s, %s, patience %d, officer %s (%s)", v.kind, v.text or "nothing", c.patience, s.officer.name, s.officer.manner))
  if v.kind == "arrest" then keep(); s.resistTill = vh.ticks() + (c.resists and 9000 or 0) return go(s, "arrest") end
  s.word = v.kind == "word" and "everything was in order" or v.kind == "warning" and "a warning" or v.kind == "bribed" and "a bribe" or "a ticket"
  local result
  if v.kind == "warning" then
    d.warnings, result = d.warnings + 1, "warning"
    d.warned[v.warned] = true
  elseif v.kind == "bribed" then
    d.bribed, result = true, "bribed"
    if vh.cash_take(v.sum, "Settled at the roadside") then vh.emit("expense", {from = ID, what = "a bribe", sum = v.sum, kind = "dark", t = S.minute()}) else log("the bribe could not be taken from the wallet") end
    S.deed("bribe", {seen = "nobody"})
  elseif v.kind == "ticket" then
    d.tickets, result = d.tickets + 1, "ticket"
    charge(s, v)
  end
  keep()
  if v.order then setOrder(s, v.order) end
  if v.stay then
    s.stay = true
    engine(s, false)
    s.why = c.has.stolen and "stolen" or c.damage.tyre and "tyre" or c.has.drunk and "drunk" or c.has.refused and "refused" or c.has.licence and "licence" or nil
    keepHere(s, v.tow, s.why)
    vh.emit("places_ask", {from = ID})
    vh.notify("Police: your car stays here. It is marked on the map. Take a cab or walk")
  end
  if order or parked then look() end
  leave(s, result)
end

-- ---------------------------------------------------------------------------------------------------- step by step
local STEP = {}
local roomy = load(vh.read_file("aside.lua"), "=aside")()(vh, S)
local function standing(s, now, ms)               -- does your car stand, for so long
  if unit.speed(s.car) > 0.7 then s.stillAt = nil return false end
  s.stillAt = s.stillAt or now
  return now - s.stillAt >= ms
end
local function line(s, left, mid, right, progress, warn) vh.task_line(LINE, {left = left, mid = mid, right = right, progress = progress, warn = warn}) end
local function side(s)                            -- how far to the right of the middle of the road: false only when it is clearly in the way
  local at = pos(s.car)
  local r, way = unit.road(at, 25)
  if not r then return nil end
  if math.cos(way - unit.heading(s.car)) < 0 then way = way + math.pi end
  local right = (at.x - r.x) * math.cos(way) + (at.y - r.y) * math.sin(way)
  local on = n("PATHFIND::IS_POINT_ON_ROAD", {x = at.x, y = at.y, z = at.z}, s.car) == true
  log(string.format("you stand %.1f m to the right of the road's middle, %s", right, on and "on the road" or "beside it"))
  return not on or right >= 1.5
end
local function stands(s)                          -- you pulled over
  s.place, s.aside = pos(s.car), side(s)
  s.seat = unit.inside(s.car, pos(s.ped))
  vh.task_line(LINE)
end
function STEP.making(s, now)
  if s.u.state == "driving" then tell(s, "coming") return go(s, s.u.post and "ahead" or "coming") end
  if not s.answered and now - s.start > 750 then tell(s, "coming") end      -- the one who asks waits a second
end
function STEP.coming(s, now)
  local d = unit.tail(s.u, now, s.car)
  if d < 45 then
    vh.notify("Police: " .. (s.cause and s.cause.what .. ". Pull over and stop" or "a check. Pull over to the right and stop"))
    s.left, s.at = PULL, now
    return go(s, "signal")
  end
  if now - s.since > 75000 then drop(s, "no patrol car gets through to you") end
end
local function sendOn(s)                          -- in the way, and there is a better place: once for each stop
  if not cfg.better or s.sent or s.warned then return false end
  s.sent = true
  local at, far = roomy.find(s.car)
  if not at then log("a better place: none, " .. far) return false end
  s.better, s.standsAt, s.left, s.at = at, pos(s.car), 40, vh.ticks()
  s.goal = vh.marker_add(at, "objective")
  if s.goal then vh.marker_colour(s.goal, "green") end
  log(string.format("a better place: %.0f m ahead", far))
  vh.notify("Police: not here, you stand in the way. Drive on slowly to the green marker and stop there")
  go(s, "move")
  return true
end
function STEP.move(s, now)
  local d = flat(pos(s.car), s.better)
  local tail = unit.tail(s.u, now, s.car)
  unit.light(s.u, "quiet")
  s.left, s.at = s.left - math.min(0.6, (now - s.at) / 1000), now
  local function done(state)
    if s.goal then vh.marker_remove(s.goal) s.goal = nil end
    s.stillAt = nil
    log(string.format("a better place: %s, %.0f m from it, %.0f s left", state, d, s.left))
  end
  if tail > 200 or d > 170 then done("past") s.warned, s.left = true, LAST vh.notify("Police: last warning. Stop now") return go(s, "signal") end
  local moved = flat(pos(s.car), s.standsAt) > 8
  if moved and standing(s, now, 1500) then
    stands(s)
    if d < 15 or s.aside ~= false then
      s.aside, s.obeyed = true, true
      done("obeyed")
      vh.notify("Police: that is better, thank you")
      return go(s, "park")
    end
  end
  if s.left <= 0 then                             -- stayed, or stopped somewhere else in the way: they come to you there
    if unit.speed(s.car) > 2 then done("no-stop") s.warned, s.left = true, LAST vh.notify("Police: last warning. Stop now") return go(s, "signal") end
    done("stayed")
    stands(s)
    s.aside, s.warned = false, true
    vh.notify("Police: then here. That does not make it better")
    return go(s, "park")
  end
  if not s.urged and not moved and s.left < 20 then s.urged = true vh.notify("Police: move your car, please. Over there") end
  line(s, "Drive on slowly", "Stop at the green marker", math.ceil(s.left) .. " s", math.max(0, s.left / 40), s.left < 12)
end
function STEP.signal(s, now)
  local fast, u = unit.speed(s.car), s.u
  local d = unit.tail(u, now, s.car)
  unit.light(u, (s.warned or now - s.since < 1600) and "loud" or "quiet")
  s.left = s.left - math.min(0.6, (now - s.at) / 1000) * (fast > 4 and 1 or 0.35)      -- whoever slows down gets more time
  s.at = now
  if standing(s, now, 1500) then
    stands(s)
    if s.aside == false and sendOn(s) then return end
    return go(s, "park")
  end
  if d > 200 then
    if fast > 15 then return flee(s, "you got away") end      -- the car behind you did its best
    return drop(s, "the patrol car lost you")
  end
  if s.left <= 0 then
    if s.warned then return flee(s, "you did not stop") end
    s.warned, s.left = true, LAST
    vh.notify("Police: last warning. Stop now")
  end
  line(s, s.warned and "Last warning" or "Police behind you", "Stop at the side of the road", math.ceil(s.left) .. " s", math.max(0, math.min(1, s.left / (s.warned and LAST or PULL))), s.warned)
end
function STEP.park(s, now)
  unit.light(s.u, "quiet")
  if unit.speed(s.car) > 2 then                   -- on again: a better place, or away
    s.rolls = s.rolls or now
    if now - s.rolls > 1200 then
      s.moves, s.rolls = (s.moves or 0) + 1, nil
      s.left, s.at = s.moves > 2 and 5 or 12, now
      return go(s, "signal")
    end
  else s.rolls = nil end
  local r = unit.park(s.u, now, s.car)
  line(s, "Stay in the car", "The patrol car stops behind you", nil, nil)
  if r == "no" then return drop(s, "the patrol car does not get to you", "false alarm, drive on") end
  if r then
    s.place = pos(s.car)
    vh.notify("Police: stay in the car, an officer is coming")
    go(s, "out")
  end
end
function STEP.out(s, now)
  line(s, "Stay in the car", "An officer comes to your window", nil, nil)
  local r = unit.out(s.u, now)
  if r == "no" then return drop(s, "the officers do not get out", "you can drive on") end
  if r then go(s, "walk") end
end
function STEP.walk(s, now)
  line(s, "Stay in the car", "An officer comes to your window", nil, nil)
  unit.guard(s.u, now, s.ped)
  local r = unit.come(s.u, now, S.car(s.ped) == s.car and s.car or nil, s.ped)
  if r == "no" then return drop(s, "the officer does not get to you", "the officer waves you on. You can drive") end
  if r then go(s, "face") end
end
function STEP.face(s, now)
  unit.guard(s.u, now, s.ped)
  local a = unit.look(s.u, now, s.ped)
  if a > 25 and now - s.since < 4500 then return end
  s.stood, s.looks = unit.away(s.u, S.car(s.ped) == s.car and s.car or nil), a
  log(string.format("officer: stands %.2f m from your window and looks %.0f degrees past you, after %d turns", s.stood, a, s.u.turns or 0))
  if S.car(s.ped) == s.car and math.abs(s.seat.x) >= 0.15 then
    s.window = s.seat.x > 0.15 and 1 or 0
    local ok, whole = pcall(n, "VEHICLE::IS_VEHICLE_WINDOW_INTACT", s.car, s.window)      -- a window that is down may read as broken: so before
    s.glass = ok and whole == false and hit(s.car)
    pcall(n, "VEHICLE::ROLL_DOWN_WINDOW", s.car, s.window)
  end
  vh.task_line(LINE)
  s.c, s.unseen = talk.open(facts(s)), 0
  tell(s, "talk")
  go(s, "talk")
end
function STEP.talk(s, now)
  local u = s.u
  unit.guard(u, now, s.ped)
  if s.doing then
    local a = ACTS[s.doing]
    if now < s.doTill then return line(s, a[2], nil, nil, 1 - (s.doTill - now) / a[1]) end
    if s.doing == "search" then u.walk, s.back = nil, now end      -- and back to your window
    S.still(u.officer)
    s.doing = nil
    vh.task_line(LINE)
  end
  local target = S.car(s.ped) == s.car and s.car or nil
  if target then s.satAt = now end
  if not s.back and flat(pos(u.officer), pos(s.ped)) > 3.5 then u.walk, s.back = nil, now end      -- you got out, or rolled on
  if s.back then
    if unit.come(u, now, target, s.ped) == nil and now - s.back < 14000 then return end
    s.back = nil
  end
  unit.look(u, now, s.ped)
  if s.panel then return end
  if s.findTill then
    if now < s.findTill then return end
    s.findTill = nil
  end
  if not s.step then
    s.step = talk.step(s.c)
    if not s.step then return decide(s) end
    s.unseen = 0
    if s.step.act then return act(s, s.step.act) end
  end
  show(s, now)
end
function STEP.foot(s, now)                        -- you outside, and they watch how you walk
  unit.guard(s.u, now, s.ped)
  local r = foot.tick(s, now)
  if not r then return end
  vh.task_line(LINE)
  talk.walked(s.c, r)
  s.back = now                                    -- the officer comes to where you stand now
  go(s, "talk")
end
function STEP.arrest(s, now)                      -- you said yes, or were given nine seconds to think about it
  unit.look(s.u, now, s.ped)
  if S.car(s.ped) == nil then return arrest(s) end
  s.satAt = now
  if now < s.resistTill then return line(s, "You are under arrest", "Get out of the car", math.ceil((s.resistTill - now) / 1000) .. " s", nil, true) end
  if not s.outAt then
    s.outAt = now
    engine(s, false)
    n("TASK::TASK_LEAVE_ANY_VEHICLE", s.ped, 0, 0)
  elseif now - s.outAt > 7000 and not s.pulled then      -- who stays in his seat gets no arrest and no question of Prison: a hand on your arm then
    s.pulled = now
    log("you do not get out: taken out of the car")
    vh.notify("Police: he opens the door and takes you out")
    n("PED::_WARP_PED_OUT_OF_VEHICLE", s.ped)
  elseif s.pulled and now - s.pulled > 2500 then log("the door does not open: settled at the car") return arrest(s) end
end
STEP["hand over"] = function(s, now)              -- until the car of the station comes for you, never two patrol cars for long
  -- The one who arrested you cuffs you and waits with you for the car (seen by nobody before 2026-12-25: they drove off and left you with your
  -- hands up). City services moves him meanwhile, so nothing here does.
  local with = scene and (scene.state == "coming" or scene.state == "cuffed")
  if with and now - s.since < 90000 then return end
  local asked = scene and (scene.state == "asked" or scene.state == "calling")
  if asked then unit.look(s.u, now, s.ped) end
  if not asked or now - s.since > 12000 then go(s, "leave") end
end
function STEP.leave(s, now)
  if unit.back(s.u, now) then
    unit.light(s.u, "off")
    finish(s, s.word or "done")
    if s.stay and s.result == "ticket" then wayOn(s.why) end
  end
end
function STEP.ahead(s, now)                       -- a checkpoint
  local d, u = flat(pos(s.car), s.u.at), s.u
  unit.light(u, "quiet")
  s.least = math.min(s.least or d, d)
  if d < 40 and standing(s, now, 1000) then
    S.still(u.officer)
    stands(s)
    s.aside = nil                                 -- you stand where they want you
    vh.notify("Police: stay in the car, an officer is coming")
    return go(s, "walk")
  end
  if d < 160 and not s.told then s.told = true; vh.notify("Police: a checkpoint ahead. Stop beside the officer") end
  if s.least < 35 and d > s.least + 25 then       -- past it
    if not s.warned then s.warned, s.left, s.at = true, 10, now; vh.notify("Police: that was a checkpoint. Stop now") end
    s.left, s.at = s.left - (now - s.at) / 1000, now
    if s.left <= 0 or d > 130 then return flee(s, "you drove through a checkpoint", "driving through a checkpoint") end
    if standing(s, now, 1500) and d < 75 then stands(s) return go(s, "walk") end
    return line(s, "Last warning", "Stop at the side of the road", math.ceil(s.left) .. " s", math.max(0, s.left / 10), true)
  end
  if s.least >= 35 and d > s.least + 45 then      -- no crime, but they remember it
    today().turned = true
    keep()
    return drop(s, "you turned round before the checkpoint", "they saw you turn round before the checkpoint")
  end
  if now - s.since > 300000 then return drop(s, "you did not come") end
  if d < 160 then line(s, "Checkpoint ahead", "Stop beside the officer", nil, nil) end
end

local AT_CAR = {out = true, walk = true, face = true, talk = true, foot = true, arrest = true}
foot = load(vh.read_file("foot.lua"), "=foot")()(vh, {n = function(...) return n(...) end, S = S, unit = unit, log = log, line = line, engine = engine, drunk = drunk})
local function trouble(s)                         -- what ends it whatever the step: why, and what you are told
  local ped = S.me()
  if ped ~= s.ped or not S.alive(ped) then return "you are not there any more" end
  if mission() then return "a mission began" end
  if not S.there(s.car) then return "your car is gone" end
  if s.state == "leave" or s.state == "hand over" then return nil end
  if wanted() > 0 then return "the police want you for something else" end
  if not AT_CAR[s.state] and S.car(ped) ~= s.car and flat(pos(ped), pos(s.car)) > GONE then return "you walked away from the car", "they lost sight of you" end      -- before anybody was there
end
-- The game counts whatever your car touches as hurt by you. The officer stands half a metre from it: on 2026-12-27 a stop ended with "you
-- attacked an officer" while you sat there and talked. So from a car that stands, or just out of its door, only a weapon in your hand counts.
local function byAccident(s, p, now)
  local car = S.car(s.ped)
  if car and unit.speed(car) > 3 or not car and now - (s.satAt or -1e9) > 2500 then return false end
  local held = vh.weapon(s.ped)
  if held and held ~= 0 and not UNARMED[held & 0xFFFFFFFF] then return false end
  n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", p)
  if not s.touched then s.touched = true log("an officer was touched by your car, state " .. s.state .. ": no attack") end
  return true
end
local function violence(s, now)
  local ped, u = s.ped, s.u
  if not u.officer or u.state == "gone" then return nil end
  local index = n("PLAYER::GET_PLAYER_INDEX")
  for _, p in ipairs({u.officer, u.partner}) do
    local is = S.there(p)                         -- asked once for both questions
    if is and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, ped, true, true) and not byAccident(s, p, now) then return "you attacked an officer" end
    if is and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", index, p) then
      s.aims = s.aims or now
      return now - s.aims > 700 and "you aimed at an officer" or nil
    end
  end
  s.aims = nil
  if n("PED::IS_PED_SHOOTING", ped) then return "you opened fire" end
end
function tick()
  local s = stop
  if not s or vh.paused() then return end
  local now = vh.ticks()
  local why, text = trouble(s)
  if why then return drop(s, why, text) end
  why = violence(s, now)
  if why then return attacked(s, why) end
  why = unit.broken(s.u, now)
  if why then return drop(s, s.u.why or why, s.state ~= "making" and s.state ~= "coming" and s.state ~= "leave" and s.state ~= "hand over" and (why == "an officer is dead" and "an officer is down. The stop is over" or "the officer cannot go on. You are free to go") or nil) end
  if now - (s.saidAt or -9999) > 3000 then
    s.saidAt = now
    vh.emit("event_running", {id = ID})
    vh.emit("stage_people", {from = ID, n = unit.count(s.u)})
  end
  if AT_CAR[s.state] then
    if unit.speed(s.car) > MOVED and S.car(s.ped) == s.car or flat(pos(s.ped), s.place) > GONE then return flee(s, "you left before it was over") end
    unit.light(s.u, "quiet")
  elseif s.state == "leave" and s.stay and s.result ~= "arrest" and S.car(s.ped) == s.car and unit.speed(s.car) > MOVED then
    s.over = nil                                  -- you may not drive on, and they still stand there
    unpark()
    return flee(s, "you drove on although you may not")
  end
  STEP[s.state](s, now)
end

-- o: {id, from, cause, officer, test, post}. Answers the stop, or nil and why.
local function begin(o)
  local why = whyNot()
  if why then return nil, why end
  local ped = S.me()
  local car = S.car(ped)
  no = no + 1
  local s = {id = o.id or ID .. ":stop:" .. vh.ticks() .. ":" .. no, from = o.from or ID, cause = o.cause, look = o.look, second = o.second, alike = o.alike, warnBy = o.warnBy, ped = ped, car = car, state = "making", start = vh.ticks(), since = vh.ticks()}
  local u
  if o.post then
    if S.room() < 2 then return nil, "too many people of the mods are around" end
    u, why = unit.post(car)
    if not u then return nil, why end
  else u = unit.send(car, math.min(2, S.room())) end
  s.u, s.officer = u, who(o.officer)
  stop = s
  local d = today()
  d.stops = d.stops + 1
  keep()
  vh.emit("licence_ask", {})
  vh.emit("record_ask", {})
  vh.emit("gun_law_ask", {})
  vh.emit("tone_ask", {})
  log(string.format("%s, officer %s, %s", o.cause and "for " .. tostring(o.cause.key) or o.alike and "a description, " .. o.alike or o.post and "a checkpoint" or "a general check", s.officer.name, s.officer.manner))
  timer = timer or vh.every(250, tick)
  return s
end
local function stopThis()                         -- the row and the key: over, and nothing comes of it
  if not stop then return vh.notify("Police: nobody stops you right now") end
  stop.word, stop.result = "you ended it", stop.over and stop.result or nil
  finish(stop, "ended by you")
  vh.notify("Police: the stop is over, nothing comes of it")
end

vh.on("stop_ask", function(_, v)                  -- something the police saw
  if type(v) ~= "table" or v.id == nil then return end
  local id = v.id
  local function no_(state) vh.emit("stop_state", {id = id, state = state}) end
  if not cfg or not cfg.seen then return no_("none") end
  if stop and stop.id == id then return end
  if stop or scene or offer or vh.ticks() - lastEnd < 45000 then no_("coming") return no_("over") end      -- they deal with you already
  local key = type(v.key) == "string" and v.key or nil
  local fine = math.max(0, math.floor(tonumber(v.fine) or 0))
  local cause = (key or fine > 0) and {key = key or "other", what = type(v.what) == "string" and v.what:sub(1, 60) or talk.WORD[key] or "your driving", fine = fine, grade = math.max(1, math.min(3, math.floor(tonumber(v.grade) or 1)))} or nil
  if cause and (key == "speed" or key == "fast") then      -- the numbers for the ticket: from who asks, or measured now
    local car, l = S.me() and S.car(S.me()), said("road_limit", 3000)
    cause.speed, cause.limit = tonumber(v.speed), tonumber(v.limit)
    if not cause.speed and car and l and tonumber(l.road) and unit.speed(car) > l.road then cause.speed, cause.limit = unit.speed(car), l.road end
    if not cause.limit then cause.speed = nil end
    cause.pace = file.pace(cause.speed, cause.limit)
  end
  if cause then cause.place = type(v.place) == "string" and v.place:sub(1, 80) or nil end
  local s, why = begin{id = id, from = v.from, cause = cause, officer = v.officer, look = v.search == true, second = v.second == true, warnBy = tonumber(v.warn)}
  if not s then log("asked by " .. tostring(v.from) .. ", not now: " .. why) no_("none") end
end)

-- ---------------------------------------------------------------------------------------------------- a general check now and then
local OFTEN = {false, {gap = 40, chance = 15}, {gap = 15, chance = 30}}      -- minutes since the last one; per mille every five seconds
local born = vh.ticks()
local stormAt                                     -- a storm is on since then ("storm_state"): nobody stands at the roadside for papers
vh.on("storm_state", function(_, v)
  if type(v) ~= "table" then return end
  if v.state == "on" then stormAt = vh.ticks() elseif v.state == "over" then stormAt = nil end
end)
local function like(car, always)                  -- the words for your car, when a report about one like it comes now
  if not always and math.random(100) > (n("VEHICLE::IS_VEHICLE_STOLEN", car) == true and 50 or 25) then return nil end
  local d = talk.about.of(car)
  return d and d.text
end
local function perhaps()
  if not cfg or stop or cfg.general == 1 and not cfg.checkpoint or vh.paused() then return end
  local o = OFTEN[cfg.general] or OFTEN[2]
  local now = vh.ticks()
  local gap, chance = o.gap, o.chance
  if left and cfg.stays then gap, chance = 5, chance * 3 end      -- they look out for that car
  if now - lastEnd < gap * 60000 or now - born < 480000 or math.random(1000) > chance or not S.mayCall() then return end
  if cfg.storm and stormAt and now - stormAt < 5400000 then return log("no general check: a storm is on") end      -- an hour and a half at most, should nobody say that it is over
  if whyNot() or unit.speed(S.car(S.me())) < 5 then return end
  local post = cfg.checkpoint and (cfg.general == 1 or math.random(100) <= 35)
  -- One in four is for a description, and when the car really is stolen every second one. It is your own car they describe: without a colour
  -- or a name nothing is said, and it stays a general check.
  local alike = cfg.alike and not post and like(S.car(S.me()))
  local s, why = begin{post = post, alike = alike or nil}
  if not s and post and cfg.general > 1 then s, why = begin{} end
  if s then S.called() else log("no general check: " .. tostring(why)) end
end
vh.every(5000, function() perhaps() end)

-- ---------------------------------------------------------------------------------------------------- a load, and the end
local function forget()
  if stop then finish(stop, "the game was loaded") end
  scene, offer = nil, nil
  noPlace()
  closeOnward()
  unpark()
end
local function turn()                             -- somebody else is played now: what the police know of them
  local now = file.who()
  if not now or now == whose then return end
  noPlace()
  closeOnward()
  if whose then put("on", S.minute()) end         -- from this minute on the day they were given waits
  whose = now
  local function list(name) local v = kept(name); return type(v) == "table" and v or {} end
  day, nolic, officers, bought = kept("day"), math.max(0, math.floor(tonumber(kept("nolic")) or 0)), list("officers"), list("bought")
  for k, d in pairs(bought) do if not tonumber(d) or S.day() - d > 3 then bought[k] = nil end end
  -- So long nobody played this one, because the other one was played: nobody could show a paper then. Read once, then gone.
  local on = tonumber(vh.store.get("on_" .. whose, nil))
  local away = on and S.minute() - on or 0
  if on then put("on", nil) end
  if away < 1 or away > 3000000 then away = 0 end
  left = kept("left")
  if type(left) == "table" and tonumber(left.till) and away > 0 then left.till = left.till + away; put("left", left) end
  if type(left) ~= "table" or type(left.model) ~= "string" or not tonumber(left.till) or S.minute() > left.till or left.till > S.minute() + 1440 then left = nil end
  order = kept("order")
  if type(order) ~= "table" or type(order.keys) ~= "table" or not tonumber(order.till) or not tonumber(order.x) or not tonumber(order.y) then order = nil end
  if order and away > 0 then order.till = order.till + away; put("order", order); log("nobody played this one for " .. away .. " minutes: the papers to show waited") end
  if order then dated(); look() end
end
vh.every(2000, function()
  if vh.paused() or not S.me() then return end
  turn()
  if not mission() then file.tick() end
end)
turn()
vh.on("player_spawned", function() forget(); turn(); if order then if S.minute() < order.till - 1440 then dropOrder() else dated(); look() end end end)      -- an older save: the order is not of this day
vh.on("player_died", function() if stop then finish(stop, "you died") end end)
vh.on_stop(function()
  if stop then finish(stop, "switched off") end
  if scene or offer and offer.x.place then vh.emit("own_arrest_stop", {}) end
  noPlace()
  closeOnward()
  unpark()
  capBack()
end)

-- ---------------------------------------------------------------------------------------------------- the order as a paper on the phone
function file.changed()                           -- after each change of a ticket, too
  local list = {}
  if order then
    list[1] = {id = "order", group = "Police", name = "Show your papers", sub = "Hours left: " .. hoursLeft(), tone = "warn", items = {
      {kind = "text", text = "The police want to see these papers at a station: " .. orderText()},
      {kind = "text", text = "The nearest one: " .. order.name},
      {kind = "button", text = "Take me there", act = "way"},
      {kind = "button", text = "Send them by phone", right = "$20", act = "send", why = (vh.cash() or 0) < 20 and "You do not have that much on you" or nil},
    }}
  end
  file.docs(list)
  vh.emit("docs", {from = ID, list = list})
end
vh.on("docs_ask", function() file.changed() end)
local function takeMe()
  if not order then return vh.notify("Police: nobody waits for papers of yours") end
  vh.emit("guide_to", {name = order.name, x = order.x, y = order.y, z = order.z, from = ID, kind = "police"})
end
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if file.doc(v) then return end
  if v.act == "way" then takeMe() elseif v.act == "send" then showPapers("phone") end
end)

-- ---------------------------------------------------------------------------------------------------- page
local NOW = {making = "a patrol car sets off", coming = "a patrol car comes up behind you", signal = "pull over and stop", park = "the patrol car stops behind you", out = "the officers get out",
  walk = "an officer comes to your window", face = "an officer comes to your window", talk = "the officer talks to you", arrest = "you are under arrest", ["hand over"] = "you are under arrest",
  leave = "the officers drive away", ahead = "a checkpoint ahead"}
local page = vh.page("Traffic stop")
page:section("Now")
page:status("Traffic stop", function() return stop and NOW[stop.state] or "none" end)
page:status("Officer", function() return stop and stop.officer.name .. ", " .. tr(talk.LABEL[stop.officer.manner]) or "-" end)
page:status("Their patience", function() return stop and stop.c and talk.mood(stop.c) or "-" end)
page:action("Stop this", stopThis)
page:help("Ends the stop at once. The officers are gone, and nothing comes of it: no fine, no entry on your record.")
page:status("The last one", function() return lastText end)
page:status("Today", function() local d = today(); return d.stops .. " stops, " .. d.warnings .. " warnings, " .. d.tickets .. " tickets" end)
page:section("Papers to show")
page:status("Still to show", orderText)
page:status("Hours left", function() return order and hoursLeft() or "-" end)
page:action("Take me to the police station", takeMe)
page:action("Show my papers", function()
  if order and flat(pos(S.me()), order) > 60 then return vh.notify("Police: that works at the police station, or by phone in your documents") end
  showPapers("at the station")
end)
page:help("The police gave you a day of the game to show them. Get what is missing first: at the driving school, or in the app of the motor vehicle office.")
file.rows(page)
cfg = page:settings({
  {id = "seen", label = "Stops for what the police saw", section = "When you are stopped", default = true, help = "An officer saw you speed or worse: a patrol car comes, and an officer walks to your window. Off: Police Supremacy does it its own shorter way."},
  {id = "general", label = "General checks", options = {"Off", "Seldom", "Often"}, default = 2, help = "You did nothing wrong, they only want to see your papers. Never in a mission, with stars or as a passenger, and never within ten minutes of another mod's visit."},
  {id = "alike", label = "Your car fits a description", default = true, help = "In testing. One general check in four is about a car that was just reported, and yours has its colour and its kind. Show your papers and it is cleared up. If your car really is stolen, it is not. Needs General checks."},
  {id = "checkpoint", label = "Checkpoints at the roadside", default = false, help = "In testing. One patrol car and two officers stand at the side of the road ahead. Stop beside the officer."},
  {id = "better", label = "They send you to a better place", default = true, help = "In testing. When you stop in the middle of the road: drive on to the green marker, and the officer is friendlier. Stay, and it counts as if you had stopped late."},
  {id = "storm", label = "No general checks in a storm", default = true, help = "In testing. While a storm is on, nobody stands at the roadside to look at papers. What an officer sees you do is stopped as ever."},
  {id = "stars", label = "Driving off brings a star", default = false, help = "Off: driving off is an entry on your record, and the next officer knows. On: the game's police come after you as well."},
  {id = "manner", label = "The officer", options = {"Somebody else each time", "Always calm", "Always strict", "Always new on the job", "Always tired"}, section = "At the window", default = 1, help = "Calm ones leave it at a warning more often. Strict ones do not laugh. New ones overlook things. Tired ones want to go home."},
  {id = "breath", label = "Breath tests", default = true, help = "Only a test, nobody makes you drink. With too much in your blood the car stays here."},
  {id = "foot", label = "Walk a line for the officer", default = true, help = "In testing. Before the breath test they may ask you out: walk to a marker, straight and slowly, then stand still. You can take the device instead, or say no. Needs Breath tests."},
  {id = "bribes", label = "You can offer money", default = true, help = "Few take it. When one does not, it gets dearer."},
  {id = "arrests", label = "Arrests", default = true, help = "For a warrant, a stolen car or the third time without a licence. With City services a patrol car takes you to the station. Off: the car stays here, that is all."},
  {id = "ride", label = "The ride after an arrest", options = {"The whole way", "A short part", "Skip it"}, default = 2},
  {id = "fines", label = "Fines", min = 0, max = 300, step = 25, default = 100, unit = "%", help = "With Economy they become bills. A sum that Police Supremacy names is taken as it is."},
  {id = "object", label = "Tickets can be objected to", default = true, help = "In testing. The points of a ticket wait until you accept it, until the next day is over, or until your objection is lost. Off: they count at once."},
  {id = "stays", label = "A car that has to stay has to stay", default = true, help = "In testing. Sober up, get a licence, have the tyre mended, or wait a day of the game. Drive it off before that, and the next patrol knows: $200 and two points."},
  {id = "onward", label = "Offer a way on without the car", default = true, help = "In testing. A cab to your mark on the map or to your nearest home, or your partner takes the wheel. Needs Rides or Partner."},
  {id = "goods", label = "They find stolen goods in the car", default = true, help = "In testing. When you let them search the car. Such goods come from another part, Courier jobs for example."},
  {id = "voice", label = "The officer greets aloud", default = true, help = "With a line of the game's own voice. The rest is text on the panel."},
})
page:section("Keys")
page:key("stop", "Stop this", nil, stopThis)
page:section("Try it")
local function try_(o)
  local s, why = begin(o)
  if not s then vh.notify("Police: no stop: " .. why) end
end
page:action("Test: a general check", function() try_{} end)
page:help("On a road, at the wheel. A patrol car comes up behind you. Needs SETTINGS > Labs > experimental spawning.")
page:action("Test: stopped for speeding", function() try_{cause = {key = "speed", what = "speeding", fine = math.floor(150 * cfg.fines / 100), grade = 1}} end)
page:action("Test: your car fits a description", function()
  local car = S.car(S.me())
  local text = car and like(car, true)
  if car and not text then return vh.notify("Police: no stop: neither the colour nor the name of this car is known") end
  try_{alike = text}
end)
page:action("Test: a checkpoint ahead", function() try_{post = true} end)
page:action("Forget today", function() day, officers, nolic, left = nil, {}, 0, nil; today(); keep(); put("nolic", 0); put("left", nil); dropOrder(); vh.notify("Police: the officers know nothing of you any more") end)
page:help("Warnings, names and what they remember of you, also the papers you still have to show.")
page:info("In testing. Whether your lights are on cannot be read from the game, so nobody complains about them.")
