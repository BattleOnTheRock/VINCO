-- City traffic, parking: your car left standing in the road gets a ticket. The car parks of Map markers (event "place_find") are safe.
--   a word      when you get out in the road, the first times
--   ticket      after some minutes there: an offence for Police Supremacy, else a bill (Economy) or money out of the wallet. Every third
--               one within a week is a point on the licence as well. The letter is in your mail
--   towed       behind a switch that is off: after twice that time a tow truck comes, and the car stands at the nearest car park, locked. Unlock
--               it there for a fee. What the game does with a car left behind is not touched; the log says when the game took it away

return function(vh, H)
  local n, S, cfg = H.n, H.S, H.cfg
  local function log(...) vh.log("city-traffic: " .. string.format(...)) end
  local ROAD, SAFE, FEE, TOW = 3.2, 45, 60, 120  -- metres from the middle of the road; metres round a car park; dollars; dollars
  local parks, asked = {}, -1e9
  local left                                     -- your car where you left it: {car, at, since, bad, ticket, towed}
  local towed                                    -- {car, at, prompt, mark}
  local tickets = {}                             -- the days of the last ones, for who is played
  local told = tonumber(vh.store.get("parking.told", 0)) or 0
  local F = {}

  local function findParks()
    if vh.ticks() - asked < 60000 then return end
    asked = vh.ticks()
    vh.emit("place_find", {["for"] = H.ID .. ".parking", kinds = {"parking"}, from = 0, to = 3000, most = 40})
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= H.ID .. ".parking" or type(v.list) ~= "table" then return end
    parks = {}
    for _, p in ipairs(v.list) do if type(p) == "table" and tonumber(p.x) and tonumber(p.y) then parks[#parks + 1] = {name = tostring(p.name or "Car park"), x = p.x + 0.0, y = p.y + 0.0, ground = tonumber(p.ground)} end end
  end)
  local function nearest(at)
    local best, far
    for _, p in ipairs(parks) do local d = S.far(p, at); if not far or d < far then best, far = p, d end end
    return best, far
  end
  local function inRoad(at)                      -- true: it stands where others drive
    local _, d = nearest(at)
    if d and d < SAFE then return false end
    local road = vh.has("road_near") and vh.road_near({x = at.x, y = at.y, z = at.z})
    return road ~= nil and road ~= false and S.far(road, at) < ROAD and math.abs(road.z - at.z) < 5
  end
  local function ticket(l)
    l.ticket = true
    local fine, area, day = S.cost(FEE), S.area(l.at), S.day()
    for i = #tickets, 1, -1 do if math.abs(day - tickets[i]) > 7 then table.remove(tickets, i) end end
    tickets[#tickets + 1] = day
    H.put("tickets", tickets)
    log("parking: a ticket in %s, $%d, number %d this week", area, fine, #tickets)
    if H.runs("police-supremacy") then H.offence("parking", 1, fine, l.at, area)
    elseif H.hasEconomy() then vh.emit("bill", {from = "Parking office", what = "parked in the road", amount = fine, kind = "fine", t = S.minute()})
    else H.take(fine, "a parking ticket", "fine") end
    if #tickets % 3 == 0 then vh.emit("points", {points = 1}) end
    local text = "Your car stood in the road in " .. area .. ". The ticket is $" .. fine .. (#tickets % 3 == 0 and ", and the third one in a week costs a point." or ".")
    if H.runs("phone") then vh.emit("mail", {from = H.ID, sender = "Parking office", subject = "Parking ticket", text = text})
    else vh.note{kind = "alarm", title = "Parking ticket", text = text, amount = "$" .. fine} end
  end

  -- ---------------------------------------------------------------- towed
  local function free(why)                       -- the car is yours again
    local t = towed
    towed = nil
    if not t then return end
    if t.prompt then vh.note_close(t.prompt) end
    if t.mark then vh.marker_remove(t.mark) end
    if S.there(t.car) then
      n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", t.car, 1)
      if t.ours then vh.release(t.car) end        -- until 2026-12-26 it stayed held for as long as the part ran
    end
    log("towed car: %s", why)
  end
  local function tow(l)
    l.towed = true
    local park, far = nearest(l.at)
    if towed or not park or far > 1500 then return log("towing: no car park within 1,500 m") end
    -- The tow service of City services hangs it at the hook and says "delivered" once nobody sees it any more; what comes then is done here (away).
    vh.emit("service_ask", {id = H.ID .. ":tow", from = "City traffic", kind = "tow", at = {x = l.at.x, y = l.at.y, z = l.at.z}, car = tostring(l.car), to = "asker"})
    l.towAt = l.towAt or vh.ticks() + 20000        -- without a truck to look at it goes then
  end
  vh.on("service_state", function(_, v)
    local l = left
    if type(v) ~= "table" or v.id ~= H.ID .. ":tow" or not l or not l.towed then return end
    if v.state == "delivered" then l.gone, l.towAt = true, vh.ticks()
    elseif v.state == "none" or v.state == "gone" then if not l.gone then l.towAt = vh.ticks() + 2000 end
    elseif v.hook then l.towAt = vh.ticks() + 300000 end      -- they are at it: hands off
  end)
  -- The game does not clear it off the street: true when it is ours to give back, false when another mod, a part of ours or a mission holds it.
  local function hold(e)
    if vh.has("adopt") then return vh.adopt(e) == true end
    if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", e) == true then return false end      -- a menu from before 2026-12-26
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
    return true
  end
  local function away(l)                         -- now it is moved: only while nobody looks
    local me = S.me()
    if not me or not S.there(l.car) or S.car(me) == l.car then return end
    local now = S.pos(l.car)
    if not l.gone and S.seen(l.at) and S.far(S.pos(me), l.at) < 120 or S.seen(now) and S.far(S.pos(me), now) < 120 then return end
    local park = nearest(l.at)
    local road, way
    if park then road, way = vh.road_near({x = park.x, y = park.y, z = park.ground or l.at.z}, 150) end
    if park and not road then                    -- roads are known only near you: the truck drives off, the car is moved when you are nearer
      if not l.wait then l.wait = true vh.emit("service_done", {id = H.ID .. ":tow"}) log("towing: the road at %s is not known yet", park.name) end
      l.towAt = vh.ticks() + 20000 return
    end
    if not road or S.far(road, park) > 80 then l.towAt = nil return log("towing: no road at %s", park and park.name or "no car park") end
    local d = math.max(0.1, S.far(road, park))
    local at = {x = road.x + (park.x - road.x) * math.min(1, 7 / d), y = road.y + (park.y - road.y) * math.min(1, 7 / d), z = road.z + 0.6}
    local ours = hold(l.car)
    n("ENTITY::SET_ENTITY_COORDS", l.car, at, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", l.car, math.rad(way or 0))
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", l.car, 2)
    vh.emit("service_done", {id = H.ID .. ":tow"})
    towed = {car = l.car, at = at, name = park.name, day = S.day(), ours = ours}
    left = nil
    local fee = S.cost(TOW)
    local key = vh.has("model_key") and vh.model_key(l.car) or nil
    -- One of yours from Market is put away and made again when you walk off: there it stays locked until this is paid.
    local function told_(paid) if key then vh.emit("car_towed", {from = H.ID, key = tostring(key), at = {x = at.x, y = at.y, z = at.z}, name = park.name, fee = fee, paid = paid}) end end
    told_()
    if vh.has("marker_add") then towed.mark = vh.marker_add(at, "objective") if towed.mark and vh.has("marker_name") then vh.marker_name(towed.mark, "Your towed car") end end
    towed.prompt = vh.prompt{text = "Get your car back", price = "$" .. fee, entity = l.car, radius = 5, on_use = function()
      local ok, why = vh.cash_take(fee)
      if not ok then return vh.notify("Not paid: " .. tostring(why)) end
      vh.emit("expense", {from = H.ID, what = "a towed car", sum = fee, t = S.minute()})
      vh.notify("The car is yours again")
      told_(true)
      free("paid")
    end}
    log("towed to %s, %.0f m", park.name, S.far(at, l.at))
    vh.note{kind = "alarm", title = "Your car was towed", text = "It stands at the car park " .. park.name .. ". Getting it back costs $" .. fee .. "."}
  end

  -- ---------------------------------------------------------------- once a second
  local mine                                     -- the car you drove a moment ago
  vh.every(1000, function()
    local now, me = vh.ticks(), S.me()
    if not me or vh.has("paused") and vh.paused() then return end
    if towed and not S.there(towed.car) then log("the game took the towed car away") free("gone") end
    local car = S.car(me)
    if car then
      if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me then mine = car; findParks() end
      if left and left.car == car then
        if left.ticket and not left.seen then vh.notify("There is a parking ticket behind the wiper") end
        left = nil
      end
      return
    end
    if mine then                                 -- you have just got out
      local c = mine
      mine = nil
      if not cfg.parking or H.mission() or not S.alive(c) or n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) ~= 0 or n("VEHICLE::IS_VEHICLE_SIREN_ON", c) then left = nil return end
      left = {car = c, at = S.pos(c), since = now}
      return
    end
    local l = left
    if not l then return end
    if not cfg.parking then left = nil return end
    if H.mission() or H.crash() then l.since = l.since + 1000 return end
    if not S.there(l.car) then log("parking: the game took your car away after %.0f s", (now - l.since) / 1000) left = nil return end
    if l.bad == nil and now - l.since > 5000 then
      l.at = S.pos(l.car)
      l.bad = inRoad(l.at)
      if l.bad and told < 4 then
        told = told + 1
        vh.store.set("parking.told", told)
        vh.notify("Your car stands in the road. In " .. math.floor(cfg.parkwait) .. " min there is a ticket on it")
      end
    end
    if not l.bad then return end
    if now % 5000 < 1000 and not l.towed and S.far(S.pos(l.car), l.at) > 6 then left = nil return end      -- somebody has moved it
    local wait = cfg.parkwait * 60000
    if not l.ticket and now - l.since > wait then ticket(l) end
    if cfg.tow and l.ticket and not l.towed and now - l.since > wait * 2 then tow(l) end
    if l.towAt and now > l.towAt then away(l) end
  end)
  function F.text()
    if towed then return "towed to " .. towed.name end
    local l = left
    if not l or l.bad == nil then return "nothing to say" end
    if not l.bad then return "stands well" end
    return l.ticket and "a ticket is on it" or string.format("in the road, ticket in %d min", math.max(1, math.ceil((cfg.parkwait * 60000 - (vh.ticks() - l.since)) / 60000)))
  end
  function F.turn(v, first)                      -- somebody else is played now: their tickets; the car the other one left is not theirs
    tickets = {}
    for _, d in ipairs(v) do if tonumber(d) then tickets[#tickets + 1] = tonumber(d) end end
    if not first then left, mine = nil, nil end
  end
  function F.stop(why) left, mine = nil, nil; free(why or "stopped") end
  return F
end
