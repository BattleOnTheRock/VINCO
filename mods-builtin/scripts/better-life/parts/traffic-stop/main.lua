-- Traffic stop: a patrol car comes up behind you, you pull over, an officer walks to your window and wants to see your papers.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: the ways to drive, to walk and to turn are calls that other mods of
-- this menu use, but the whole scene has not been seen in the game yet. The log says how long each step took and where the officer stood.
--   why you are stopped   what the police saw (event "stop_ask" of Police Supremacy and others), a general check now and then, or, when
--                   you want it, a checkpoint at the side of the road. Never in a mission, with stars, or as a passenger
--   making > coming > signal > park > out > walk > face > talk > leave       and, for an arrest: arrest > leave
--   ahead (a checkpoint) takes the place of coming, signal and park
--   unit.lua        the patrol car and its two officers. People of ours: the game's own police are left alone
--   talk.lua        what is said, and what comes of it: a word, a warning, a ticket, the car stays, an arrest, a bribe
--   the papers      Licence (event "licence", nobody answers: valid) and Economy ("economy": registered, insured, forged, whose car).
--                   A car the game calls stolen and that is not yours is reported in half of all cases, else there is a doubt
--   what it costs   Economy's bill, or the wallet and then the account. Points: "points" and "licence_set". The record: "offence"
--   driving off     one more warning, then it is on your record. A star only when you switched that on
--   no licence      first a fine and an order to show one, then the car stays, the third time an arrest
--   an arrest       the scene of City services ("own_arrest"), then Prison's question ("prison_offer") or the fine. Your car stays where it is
-- Events told: "stop_state" {id, state = none / coming / talk / over, result, fled}, "event_running" while a stop runs. Who asked may give
-- a star for the result "fled". So with the star switched off a flight is told as "ticket" with fled = true.
-- What cannot be read: whether your lights are on. Tyres, windows and the body of the car can.

local ID = "traffic-stop"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local talk = load(vh.read_file("talk.lua"), "=talk")()(vh)
local cfg
local function n(name, ...) return vh.native(name, ...) end
local function log(text) vh.log("stop: " .. text) end
local function tr(text) return vh.translate(text) end
local unit = load(vh.read_file("unit.lua"), "=unit")()(vh, {n = function(...) return n(...) end, S = S, log = log})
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
local parked                                      -- your car, left where it is: {car, mark, till, tow}
local order = vh.store.get("order", nil)          -- papers to be shown: {keys, till (minute), x, y, name, model}
if type(order) ~= "table" or type(order.keys) ~= "table" or not tonumber(order.till) then order = nil end

-- ---------------------------------------------------------------------------------------------------- what the officers know of today
local day = vh.store.get("day", nil)
local function today()
  if type(day) ~= "table" or day.no ~= S.day() or type(day.warned) ~= "table" or type(day.officers) ~= "table" then
    day = {no = S.day(), stops = 0, warnings = 0, tickets = 0, warned = {}, officers = {}}
  end
  return day
end
local function keep() vh.store.set("day", day) end
local function who(name)                          -- the officer: {name, manner, again, warned}
  local d = today()
  name = type(name) == "string" and name:gsub("^Officer%s+", ""):sub(1, 24) or nil
  if not name or name == "" then
    local met = {}
    for k in pairs(d.officers) do met[#met + 1] = k end
    table.sort(met)
    name = #met > 0 and math.random(100) <= 25 and met[math.random(#met)] or talk.NAMES[math.random(#talk.NAMES)]
  end
  local again = d.officers[name] ~= nil
  local manner = again and talk.MANNERS[d.officers[name]] and d.officers[name] or talk.ORDER[math.random(#talk.ORDER)]
  if cfg.manner > 1 then manner = talk.ORDER[cfg.manner - 1] end
  d.officers[name] = manner
  keep()
  return {name = name, manner = manner, again = again, warned = d.warned}
end

-- ---------------------------------------------------------------------------------------------------- what the others say
local heard = {}                                  -- event -> {at, v}
for _, e in ipairs({"licence", "economy", "record", "body", "belt", "custody"}) do
  vh.on(e, function(_, v) if type(v) == "table" then heard[e] = {at = vh.ticks(), v = v} end end)
end
local function said(e, ms) local h = heard[e]; return h and vh.ticks() - h.at < ms and h.v or nil end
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
local function offend(what, o)                    -- on the record; settled at once when o.paid
  no = no + 1
  local id = ID .. ":" .. S.minute() .. ":" .. no
  vh.emit("offence", {id = id, from = ID, what = what, key = o.key, grade = o.grade or 1, seen = "officer", evidence = 70, who = o.who, fine = o.fine or 0, area = S.area(), day = S.day()})
  if o.paid then vh.emit("record_set", {id = id, state = "paid"}) end
  S.deed(o.deed or "traffic", {seen = "officer", who = o.who})
end
local function pay(sum, what)                     -- a bill, or the wallet and then the account. Answers how
  sum = math.floor(sum)
  if sum < 1 then return "nothing" end
  if said("economy", 10000) then
    vh.emit("bill", {from = "Police", what = what, amount = sum, kind = "fine"})
    return "bill"
  end
  local part = math.floor(math.min(sum, vh.cash() or 0))
  if part > 0 and not vh.cash_take(part) then part = 0 end
  local rest = sum - part
  if rest > 0 and vh.has("bank") and (vh.bank() or 0) >= rest and vh.bank_take(rest) then rest = 0 end
  if rest > 0 then log("$" .. rest .. " of $" .. sum .. " could not be paid, left at that") end
  return rest > 0 and "part" or "paid"
end
local function points(count, why)
  if count < 1 then return end
  vh.emit("points", {points = count})
  vh.emit("licence_set", {points = count, why = why})
end
-- A star only when the player wants that. With an officer in view the game makes three of one: the most possible is held at the number
-- meant for a moment, as Police Supremacy does it.
local cap
local function capBack()
  if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == cap.level then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end
  cap = nil
end
local function star(level)
  if not cfg.stars or mission() then return false end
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
local WHAT = {licence = "licence", card = "licence card", registered = "registration", insured = "insurance"}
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
  vh.store.set("order", nil)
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
      vh.store.set("order", order)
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
  vh.store.set("order", order)
  dated()
  vh.emit("place_find", {["for"] = ID, kinds = {"police"}, from = 0, to = 100000, most = 3})
  log("papers to be shown within a day: " .. table.concat(list, ", "))
  vh.notify("Police: show your papers at a police station within a day. The way is on the page Traffic stop and in your documents")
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
    elseif p.known and not (car and S.keep(car) == order.model) then
      vh.notify("Police: come in the car they stopped you in. It is about its papers") return false
    elseif not p[k] then
      vh.notify("Police: " .. (k == "insured" and "the car still has no insurance" or "the car is still not registered")) return false
    end
  end
  if where == "phone" and not vh.cash_take(20) then vh.notify("Police: sending them costs $20, and you do not have it on you") return false end
  if where == "phone" then vh.emit("expense", {from = ID, what = "papers sent", sum = 20}) end
  log("papers shown, " .. where)
  dropOrder()
  vh.notify("Police: thank you, that settles it")
  return true
end
local function tickOrder()                        -- every two seconds while there is one
  if S.minute() >= order.till then
    local sum = S.cost(math.floor(150 * cfg.fines / 100))
    dropOrder()
    if sum > 0 then pay(sum, "papers not shown") end
    offend("papers not shown", {fine = sum, paid = true})
    vh.note{kind = "alarm", title = "Police", text = "You did not show your papers in time.", amount = sum > 0 and "$" .. sum or nil}
    return
  end
  if order.till - S.minute() < 180 and not order.told then
    order.told = true
    vh.store.set("order", order)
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
  end
  log("the car: " .. how .. (to and ", put next to the road" or ", it does not stand on the road, so it stays"))
end
local function keepHere(s, tow)
  unpark()
  local mark = vh.marker_add_for(s.car, "friendly")
  if mark then vh.marker_colour(mark, "yellow") end
  parked = {car = s.car, mark = mark, till = S.minute() + 1440, tow = tow and "wait" or nil, at = vh.ticks()}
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
  if S.car(ped) == p.car then return unpark() end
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
  if s.panel then vh.note_close(s.panel); s.panel = nil end
  vh.task_line(LINE)
  if s.window and S.there(s.car) then pcall(n, "VEHICLE::ROLL_UP_WINDOW", s.car, s.window) end
  s.window = nil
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
    pay(x.sum, x.what)
    vh.note{kind = "receipt", title = "Police", text = tr("You were arrested, and it costs you:") .. " " .. x.said, amount = "$" .. x.sum}
  end
  offend(x.what, {key = x.key, grade = 2, who = x.who, fine = how == "fine" and x.sum or 0, paid = true, deed = "arrest"})
  if x.key == "warrant" then vh.emit("record_set", {warrant = false}) end
  if x.place then vh.emit("own_arrest_end", {how = how}) end
  S.news("The police arrested a driver at a traffic stop", {kind = "police"})
  log("arrest settled: " .. how)
end
local function settle(x)
  if running("prison") then                       -- its question comes; no answer in a minute: the fine
    offer = {x = x, till = vh.ticks() + 60000}
    vh.emit("prison_offer", {from = ID, fine = x.sum, home = x.home})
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
    if v.how ~= "ran" then return end             -- a mission, a load, death, a switch: that is all
    today().fled = true
    keep()
    offend("running from an arrest", {key = "fled", grade = 2, who = x.who, deed = "fled"})
    vh.notify("Police: " .. tostring(v.text) .. (star(2) and ". Now they are after you" or ". That is on your record"))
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
    vh.emit("own_arrest", {from = ID, level = 1, fine = x.sum, ride = RIDE[cfg.ride] or "part", talk = true})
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
  local damage, seat = {}, s.seat or {x = -0.4}
  for _, w in ipairs({0, 1, 4, 5}) do damage.tyre = damage.tyre or read("VEHICLE::IS_VEHICLE_TYRE_BURST", car, w, false) == true end
  local glass = seat.x > 0.15 and 1 or 0
  damage.glass = read("VEHICLE::IS_VEHICLE_WINDOW_INTACT", car, glass) == false and math.abs(seat.x) >= 0.15
  local body = read("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)
  damage.body = type(body) == "number" and (body > 1.5 and body / 1000 or body) < 0.45
  local gun = read("WEAPON::GET_BEST_PED_WEAPON", ped, false, false)
  local record, belt = said("record", 12000) or {}, said("belt", 10000)
  local held = vh.weapon(ped)
  local carries = math.type(gun) == "integer" and gun ~= 0 and not UNARMED[gun & 0xFFFFFFFF]
  return {cause = s.cause, officer = s.officer, papers = p, nolic = tonumber(vh.store.get("nolic", 0)) or 0, drunk = drunk(), belt = not belt or belt.on == true,
    stolen = stolen and (math.random(100) <= 50 and "reported" or "doubt") or nil, warrant = record.warrant == true, probation = record.probation and record.probation ~= 0 or false,
    gun = carries and not p.gun, forgedGun = carries and p.forgedGun, inHand = held ~= nil and held ~= 0 and not UNARMED[held & 0xFFFFFFFF], damage = damage,
    fled = d.fled, rude = d.rude, bribed = d.bribed, late = s.warned == true, aside = s.aside, onFoot = not inCar, bike = math.abs(seat.x) < 0.15, hour = S.hour(), cash = vh.cash() or 0,
    bribes = cfg.bribes, breath = cfg.breath, arrests = cfg.arrests, fines = cfg.fines, price = S.cost}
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
  talk.answer(s.c, id)
  if s.c.engineOff and not s.engine and S.car(s.ped) == s.car then s.engine = true; engine(s, false) end
  s.step = nil
end
vh.on("paper_shown", function(_, v)                -- you hold your licence out in the wallet: that is an answer, too
  local s = stop
  if s and s.panel and s.step and s.step.no == 1 and type(v) == "table" and v.kind == "car" then
    vh.note_close(s.panel)
    answered(s, "polite")
  end
end)
local function show(s, now)
  local u = s.u
  s.tries = (s.tries or 0) + 1
  s.panel = vh.talk{ped = u.officer, name = tr("Officer " .. s.officer.name), side = tr(talk.mood(s.c)), level = talk.level(s.c), text = s.step.text, options = s.step.options, seconds = 40,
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
  local how = pay(sum, v.text)
  points(v.points, v.text)
  offend(v.text, {key = v.keys[1], grade = v.grade, fine = sum, who = who_, paid = true})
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
  if c.has.licence and c.papers.licence ~= "expired" then vh.store.set("nolic", c.nolic + 1)
  elseif c.papers.real == "valid" then vh.store.set("nolic", 0) end
  log(string.format("verdict: %s, %s, patience %d, officer %s (%s)", v.kind, v.text or "nothing", c.patience, s.officer.name, s.officer.manner))
  if v.kind == "arrest" then keep(); s.resistTill = vh.ticks() + (c.resists and 9000 or 0) return go(s, "arrest") end
  s.word = v.kind == "word" and "everything was in order" or v.kind == "warning" and "a warning" or v.kind == "bribed" and "a bribe" or "a ticket"
  local result
  if v.kind == "warning" then
    d.warnings, result = d.warnings + 1, "warning"
    d.warned[v.warned] = true
  elseif v.kind == "bribed" then
    d.bribed, result = true, "bribed"
    if vh.cash_take(v.sum) then vh.emit("expense", {from = ID, what = "a bribe", sum = v.sum, kind = "dark"}) else log("the bribe could not be taken from the wallet") end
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
    keepHere(s, v.tow)
    vh.notify("Police: your car stays here. It is marked on the map. Take a cab or walk")
  end
  if order or parked then look() end
  leave(s, result)
end

-- ---------------------------------------------------------------------------------------------------- step by step
local STEP = {}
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
function STEP.signal(s, now)
  local fast, u = unit.speed(s.car), s.u
  local d = unit.tail(u, now, s.car)
  unit.light(u, (s.warned or now - s.since < 1600) and "loud" or "quiet")
  s.left = s.left - math.min(0.6, (now - s.at) / 1000) * (fast > 4 and 1 or 0.35)      -- whoever slows down gets more time
  s.at = now
  if standing(s, now, 1500) then stands(s) return go(s, "park") end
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
  if not s.back and flat(pos(u.officer), pos(s.ped)) > 3.5 then u.walk, s.back = nil, now end      -- you got out, or rolled on
  if s.back then
    if unit.come(u, now, target, s.ped) == nil and now - s.back < 14000 then return end
    s.back = nil
  end
  unit.look(u, now, s.ped)
  if s.panel then return end
  if not s.step then
    s.step = talk.step(s.c)
    if not s.step then return decide(s) end
    s.unseen = 0
    if s.step.act then return act(s, s.step.act) end
  end
  show(s, now)
end
function STEP.arrest(s, now)                      -- you said yes, or were given nine seconds to think about it
  unit.look(s.u, now, s.ped)
  if S.car(s.ped) == nil then return arrest(s) end
  if now < s.resistTill then return line(s, "You are under arrest", "Get out of the car", math.ceil((s.resistTill - now) / 1000) .. " s", nil, true) end
  if not s.outAt then
    s.outAt = now
    engine(s, false)
    n("TASK::TASK_LEAVE_ANY_VEHICLE", s.ped, 0, 0)
  elseif now - s.outAt > 9000 then log("you do not get out: settled at the car") return arrest(s) end
end
STEP["hand over"] = function(s, now)              -- until the car of the station comes for you, never two patrol cars for long
  unit.look(s.u, now, s.ped)
  local far = scene and (scene.state == "coming" or scene.state == "cuffed" or scene.state == "led")
  if not scene or far or now - s.since > 12000 then go(s, "leave") end
end
function STEP.leave(s, now)
  if unit.back(s.u, now) then
    unit.light(s.u, "off")
    finish(s, s.word or "done")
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

local AT_CAR = {out = true, walk = true, face = true, talk = true, arrest = true}
local function trouble(s)                         -- what ends it whatever the step: why, and what you are told
  local ped = S.me()
  if ped ~= s.ped or not S.alive(ped) then return "you are not there any more" end
  if mission() then return "a mission began" end
  if not S.there(s.car) then return "your car is gone" end
  if s.state == "leave" or s.state == "hand over" then return nil end
  if wanted() > 0 then return "the police want you for something else" end
  if not AT_CAR[s.state] and S.car(ped) ~= s.car and flat(pos(ped), pos(s.car)) > GONE then return "you walked away from the car", "they lost sight of you" end      -- before anybody was there
end
local function violence(s, now)
  local ped, u = s.ped, s.u
  if not u.officer or u.state == "gone" then return nil end
  local index = n("PLAYER::GET_PLAYER_INDEX")
  for _, p in ipairs({u.officer, u.partner}) do
    if S.there(p) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, ped, true, true) then return "you attacked an officer" end
    if S.there(p) and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", index, p) then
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
  if why then return drop(s, s.u.why or why, s.state ~= "making" and s.state ~= "coming" and s.state ~= "leave" and s.state ~= "hand over" and "the officer cannot go on. You are free to go" or nil) end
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
  local s = {id = o.id or ID .. ":stop:" .. vh.ticks() .. ":" .. no, from = o.from or ID, cause = o.cause, ped = ped, car = car, state = "making", start = vh.ticks(), since = vh.ticks()}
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
  log(string.format("%s, officer %s, %s", o.cause and "for " .. tostring(o.cause.key) or o.post and "a checkpoint" or "a general check", s.officer.name, s.officer.manner))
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
  local s, why = begin{id = id, from = v.from, cause = cause, officer = v.officer}
  if not s then log("asked by " .. tostring(v.from) .. ", not now: " .. why) no_("none") end
end)

-- ---------------------------------------------------------------------------------------------------- a general check now and then
local OFTEN = {false, {gap = 40, chance = 15}, {gap = 15, chance = 30}}      -- minutes since the last one; per mille every five seconds
local born = vh.ticks()
local function perhaps()
  if not cfg or stop or cfg.general == 1 and not cfg.checkpoint or vh.paused() then return end
  local o = OFTEN[cfg.general] or OFTEN[2]
  local now = vh.ticks()
  if now - lastEnd < o.gap * 60000 or now - born < 480000 or math.random(1000) > o.chance or not S.mayCall() then return end
  if whyNot() or unit.speed(S.car(S.me())) < 5 then return end
  local post = cfg.checkpoint and (cfg.general == 1 or math.random(100) <= 35)
  local s, why = begin{post = post}
  if not s and post and cfg.general > 1 then s, why = begin{} end
  if s then S.called() else log("no general check: " .. tostring(why)) end
end
vh.every(5000, function() perhaps() end)

-- ---------------------------------------------------------------------------------------------------- a load, and the end
local function forget()
  if stop then finish(stop, "the game was loaded") end
  scene, offer = nil, nil
  noPlace()
  unpark()
end
vh.on("player_spawned", function() forget(); if order then if S.minute() < order.till - 1440 then dropOrder() else dated(); look() end end end)      -- an older save: the order is not of this day
vh.on("player_died", function() if stop then finish(stop, "you died") end end)
vh.on_stop(function()
  if stop then finish(stop, "switched off") end
  if scene or offer and offer.x.place then vh.emit("own_arrest_stop", {}) end
  noPlace()
  unpark()
  capBack()
end)

-- ---------------------------------------------------------------------------------------------------- the order as a paper on the phone
vh.on("docs_ask", function()
  local list = {}
  if order then
    list[1] = {id = "order", group = "Police", name = "Show your papers", sub = "Hours left: " .. hoursLeft(), tone = "warn", items = {
      {kind = "text", text = "The police want to see these papers at a station: " .. orderText()},
      {kind = "text", text = "The nearest one: " .. order.name},
      {kind = "button", text = "Take me there", act = "way"},
      {kind = "button", text = "Send them by phone", right = "$20", act = "send", why = (vh.cash() or 0) < 20 and "You do not have that much on you" or nil},
    }}
  end
  vh.emit("docs", {from = ID, list = list})
end)
local function takeMe()
  if not order then return vh.notify("Police: nobody waits for papers of yours") end
  vh.emit("guide_to", {name = order.name, x = order.x, y = order.y, z = order.z, from = ID, kind = "police"})
end
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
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
cfg = page:settings({
  {id = "seen", label = "Stops for what the police saw", section = "When you are stopped", default = true, help = "An officer saw you speed or worse: a patrol car comes, and an officer walks to your window. Off: Police Supremacy does it its own shorter way."},
  {id = "general", label = "General checks", options = {"Off", "Seldom", "Often"}, default = 2, help = "You did nothing wrong, they only want to see your papers. Never in a mission, with stars or as a passenger, and never within ten minutes of another mod's visit."},
  {id = "checkpoint", label = "Checkpoints at the roadside", default = false, help = "In testing. One patrol car and two officers stand at the side of the road ahead. Stop beside the officer."},
  {id = "stars", label = "Driving off brings a star", default = false, help = "Off: driving off is an entry on your record, and the next officer knows. On: the game's police come after you as well."},
  {id = "manner", label = "The officer", options = {"Somebody else each time", "Always calm", "Always strict", "Always new on the job", "Always tired"}, section = "At the window", default = 1, help = "Calm ones leave it at a warning more often. Strict ones do not laugh. New ones overlook things. Tired ones want to go home."},
  {id = "breath", label = "Breath tests", default = true, help = "Only a test, nobody makes you drink. With too much in your blood the car stays here."},
  {id = "bribes", label = "You can offer money", default = true, help = "Few take it. When one does not, it gets dearer."},
  {id = "arrests", label = "Arrests", default = true, help = "For a warrant, a stolen car or the third time without a licence. With City services a patrol car takes you to the station. Off: the car stays here, that is all."},
  {id = "ride", label = "The ride after an arrest", options = {"The whole way", "A short part", "Skip it"}, default = 2},
  {id = "fines", label = "Fines", min = 0, max = 300, step = 25, default = 100, unit = "%", help = "With Economy they become bills. A sum that Police Supremacy names is taken as it is."},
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
page:action("Test: a checkpoint ahead", function() try_{post = true} end)
page:action("Forget today", function() day = nil; today(); keep(); vh.store.set("nolic", 0); dropOrder(); vh.notify("Police: the officers know nothing of you any more") end)
page:help("Warnings, names and what they remember of you, also the papers you still have to show.")
page:info("In testing. Whether your lights are on cannot be read from the game, so nobody complains about them.")
if order then look() end
