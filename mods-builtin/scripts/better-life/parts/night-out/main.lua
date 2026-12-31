-- An evening out: about thirty real minutes with friends. Something to eat, a bar, a club, and the way home. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), a part of Better Life, off until you switch it on. In testing: not played through in the game yet.
--   where        real places from Map markers ("place_find"); without it a spot at the road 250 m away
--   who          whom Friends sends ("night_ask" -> "night_friends"); one of them comes along in person, the other one is talked about
--   the door     a doorman at the bar and the club: mask, uniform, dirt, blood, drink and your name. After five evenings he knows you
--   at a stop    table.lua: you eat and drink with your hands, your friend talks, once an evening somebody bumps into you
--   the money    every choice has its price, from your wallet, never more than the budget you set
--   the way home the last choice: Rides ("ride_ask"), on foot, or at the wheel. Drunk at the wheel is your own decision, and it has a price
--   what ends it hospital, a cell, a storm ("storm_state"), going home or to bed ("going_home"): nobody is led on to the next bar
--   your car     left at a stop, it stays there: the next morning you hear where it stands
-- Events: "night_on" {on, names} and "night_over" {from, names, good, what, excused} to Friends, "fed", "calm", "friend_add", "known_add", "with", "deed".

local ID = "night-out"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local page, cfg, build
local name = 50                                  -- what the streets think of you, 0 to 100 (event "reputation")
local D = load(vh.read_file("dance.lua"), "=dance")()(vh, S, load(vh.read_file("dances.lua"), "=dances")(), {      -- how one dances, and who joins in
  on = function() return cfg.join == true end, most = function() return cfg.join_most end, name = function() return name end})
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local my = {}                                    -- {evenings, last = day, best}: of the one who is played
local function mine()
  for k in pairs(my) do my[k] = nil end
  for k, v in pairs(whose.get("my", function() return {} end)) do my[k] = v end
  my.evenings = tonumber(my.evenings) or 0
end
mine()
local A                                          -- table.lua, further down
local night                                      -- the evening: see begin()
local friends, friendsAt = {}, -1e9              -- from Friends
local places, placesAt = {}, -1e9                -- from Map markers
local homes = {}
local body, bodyAt = {}, -1e9          -- from Needs and Street life
local rode, cabAt = nil, -1e9                    -- what Rides said last; when a cab drove you last
local storm                                      -- of Storm season: {at, with}
local atWheel                                    -- {e, x, y, z}: the car you drove last
local function long() return math.max(20, math.min(60, tonumber(cfg and cfg.long) or 30)) end      -- the setting: real minutes of an evening

local function n(name_, ...) return vh.native(name_, ...) end
local function log(...) vh.log("night out: " .. string.format(...)) end
local function say(text) vh.notify("Evening: " .. text) end
local function save() whose.set("my", my) end

-- text, price, how good it is, what it does; soft: also without alcohol
local STOPS = {
  {id = "food", kinds = {"food"}, name = "Something to eat", plain = "a small place at the road", ask = "What are we having?", options = {
    {id = "big", text = "The big menu for everybody", price = 45, mood = 10, fed = {food = 0.6, drink = 0.3}},
    {id = "share", text = "One plate, many forks", price = 20, mood = 7, fed = {food = 0.35, drink = 0.2}},
    {id = "small", text = "I am not that hungry", price = 8, mood = 2, fed = {food = 0.15, drink = 0.1}}}},
  {id = "bar", kinds = {"bar"}, name = "A bar", plain = "a bar without a sign", door = true, ask = "And to drink?", options = {
    {id = "round", text = "A round for everybody", price = 32, mood = 10, drinks = 2, fed = {drink = 0.2}},
    {id = "one", text = "Just one for me", price = 9, mood = 4, drinks = 1, fed = {drink = 0.1}},
    {id = "soft", text = "Something without alcohol", price = 6, mood = 6, fed = {drink = 0.35}}}},
  {id = "club", kinds = {"club", "fun"}, name = "A club", plain = "a yard with music", door = true, strict = true, ask = "The music is good. What now?", options = {
    {id = "dance", text = "Dance", price = 0, mood = 12, dance = true},
    {id = "table", text = "A table and something to drink", price = 80, mood = 10, drinks = 2, fed = {drink = 0.2}},
    {id = "watch", text = "Stand at the edge and watch", price = 0, mood = 2}}},
}

-- ---------------------------------------------------------------------------------------------------- what the others say
vh.on("night_friends", function(_, v) if type(v) == "table" and type(v.list) == "table" then friends, friendsAt = v.list, vh.ticks() end end)
vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then places, placesAt = v.list, vh.ticks() end end)
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
vh.on("reputation", function(_, v) if type(v) == "table" then name = tonumber(v.value) or name end end)
vh.on("ride", function(_, v)
  if type(v) ~= "table" then return end
  if rode == "riding" or v.state == "riding" then cabAt = vh.ticks() end
  rode = v.state
end)
local function inCab() return rode == "riding" or vh.ticks() - cabAt < 60000 end
-- It ends with "over", when Storm season is switched off, and at the latest an hour after its last word.
local function stormy()
  if storm and (vh.ticks() - storm.at > 3600000 or storm.with and not vh.better.running("storm")) then storm = nil end
  return cfg.storm ~= false and storm ~= nil
end
vh.on("places", function(_, v)
  if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
  homes = {}
  for _, h in ipairs(v.list) do if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homes[#homes + 1] = h end end
end)
local function needs() return vh.ticks() - bodyAt < 8000 end
local function drunk() return needs() and tonumber(body.drunk) or math.min(100, (night and night.drinks or 0) * 18) end

-- ---------------------------------------------------------------------------------------------------- the ones who come along
local function names() local t = {}; for _, f in ipairs(night and night.with or {}) do t[#t + 1] = f.name end return t end
local function tellWith()
  local here = night and night.mate and not night.mate.over
  vh.emit("with", {from = ID, kind = "friend", n = here and 1 or 0, seats = here and 1 or 0, names = {here and night.with[1].name or nil}})
end
local apartAt = -1e9                              -- you are where nobody can come along: an ambulance, a patrol car, the hall of a hospital
vh.on("apart", function(_, v) if type(v) == "table" then apartAt = v.on == true and vh.ticks() or -1e9 end end)
local function follow(now, me)
  local q = night.mate
  if not q or q.over or now - apartAt < 8000 or now < (night.task or 0) or night.dancing then return end
  local mine, theirs = S.car(me), S.car(q.ped)
  local far = S.far(S.pos(q.ped), S.pos(me))
  if night.refuses and mine then return end        -- not with a drunk driver
  if mine and not theirs then
    if far < 40 and n("ENTITY::GET_ENTITY_SPEED", mine) < 3 then
      for s = 0, 3 do
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", mine, s) then night.task = now + 9000; return n("TASK::TASK_ENTER_VEHICLE", q.ped, mine, 9000, s, 2.0, 1) end
      end
    end
  elseif not mine and theirs then night.task = now + 4000; n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0)
  elseif not mine then
    night.task = now + 6000
    if far > 90 then                               -- lost: behind you again
      local p, h = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
      n("ENTITY::SET_ENTITY_COORDS", q.ped, {x = p.x + math.sin(h) * 3, y = p.y - math.cos(h) * 3, z = p.z}, false, false, false, false, -1.0)
    end
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", q.ped, me, {x = 1.2, y = -0.8, z = 0}, far > 12 and 3.0 or 2.0, -1, 1.0, true, false, false, false, false)
  end
end
local function hitByYou(q) return S.there(q.ped) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q.ped, S.me(), true, false) == true end
local function bringMate(at)                       -- the friend waits at the first stop
  local f = night.with[1]
  if not f or night.mate or cfg.mate == false then return end
  local this = night
  this.mateAsked = true
  vh.after(0, function()
    local q, why = S.person{model = {f.model}, at = {x = at.x + 2.5, y = at.y + 2, z = at.z}, pose = "phone", guest = true, name = f.name, gone = function(how, o) o.dead = how == "dead" end}
    if night ~= this then if q then S.leave(q, "over") end return end
    if not q then return log("%s could not come in person: %s", f.name, tostring(why)) end
    this.mate = q
    tellWith()
  end)
end

-- ---------------------------------------------------------------------------------------------------- the end
local function closePanel() if night and night.panel then vh.note_close(night.panel); night.panel = nil end end
local function strike()                            -- the doorman and the dancers of this stop
  if night.guard then S.leave(night.guard, "over"); night.guard = nil end
  for _, q in ipairs(night.guests or {}) do S.leave(q, "over") end
  night.guests = nil
end
local function stopDance()
  if not night or not night.dancing then return end
  night.dancing = nil
  if night.stopPrompt then vh.note_close(night.stopPrompt); night.stopPrompt = nil end
  vh.emit("dancing", {from = ID, on = false})
  local me = S.me()
  if me then D.still(me) end
end
local function over(text, good, what, excused)    -- excused: not your fault, Friends holds nothing against you
  local e = night
  if not e then return end
  stopDance(); closePanel(); strike()
  if e.mark then vh.marker_remove(e.mark) end
  vh.emit("guide_off", {from = ID})
  vh.task_line(ID)
  if e.mate then S.leave(e.mate, "over") end
  local who = names()
  night = nil
  if e.stops > 0 then
    if e.stops >= 2 then my.evenings = my.evenings + 1 end
    my.last, my.best = S.day(), math.max(tonumber(my.best) or 0, e.mood)
    save()
  end
  vh.emit("night_on", {on = false, names = who})
  if cfg.news and e.stops >= 3 and e.mood >= 95 and good then S.news("Somebody had the night of their life in town last night", {kind = "people"}) end      -- City news may print it
  if e.stops > 0 or e.dead or e.hurt then vh.emit("night_over", {from = ID, names = who, good = good, what = what or "we were out until late", excused = excused, dead = e.dead, you = e.you, hurt = e.hurt}) end
  tellWith()
  log("over after %d stops, $%d, mood %d, %s", e.stops, e.spent, e.mood, text or "quietly")
  if text then say(text) end
  build()
end

-- ---------------------------------------------------------------------------------------------------- where to
local function findPlaces() vh.emit("place_find", {["for"] = ID, kinds = {"food", "bar", "club", "fun"}, from = 0, to = 2500, most = 40}) end      -- only Map markers answers
local function find() findPlaces(); vh.emit("places_ask", {}) end      -- and the homes for the way back: every mod with places answers, so once an evening
local function pick(stop)                          -- the nearest three of this kind with a road beside them, one of those
  local here, good = S.pos(S.me()), {}
  if placesAt > (night.begun or vh.ticks()) - 120000 then      -- the list of this evening. (It used to count only for two minutes, and was asked for
    for _, k in ipairs(stop.kinds) do                -- once: the second and third stop were never a real bar or club)
      for _, s in ipairs(places) do
        if s.kind == k and #good < 3 and not night.used[s.name] then
          local road = vh.road_near({x = s.x, y = s.y, z = tonumber(s.ground) or here.z})
          if road and S.far(road, s) < 70 then good[#good + 1] = {name = s.name, x = road.x, y = road.y, z = road.z} end
        end
      end
      if #good > 0 then break end
    end
  end
  if #good > 0 then return good[math.random(#good)] end
  for _ = 1, 10 do
    local a = math.random() * 2 * math.pi
    local r = vh.road_near({x = here.x + math.cos(a) * 250, y = here.y + math.sin(a) * 250, z = here.z})
    if r and S.far(r, here) > 100 and S.far(r, here) < 500 then return {name = stop.plain, x = r.x, y = r.y, z = r.z} end
  end
end
local function lead(to, text)
  if night.mark then vh.marker_remove(night.mark) end
  night.mark = vh.marker_add(to, "objective")
  vh.emit("guide_to", {name = text, x = to.x, y = to.y, z = to.z, from = ID})
end
local wayHome
local function nextStop()
  closePanel(); stopDance(); strike()
  night.at = night.at + 1
  local stop = STOPS[night.at]
  if not stop or vh.ticks() > night.till then return wayHome() end
  local to = pick(stop)
  if not to then return wayHome() end
  night.used[to.name] = true
  night.again, night.wait = nil, nil
  night.state, night.place, night.stop, night.since, night.let, night.asked, night.bribed = "way", to, stop, nil, nil, nil, nil
  lead(to, to.name)
  say(stop.name .. ": " .. to.name)
  build()
end

-- ---------------------------------------------------------------------------------------------------- at the door
local function why(stop)                           -- what the doorman does not like: the word for it, and whether money helps
  local p = S.me()
  local cloth = vh.outfit and vh.outfit(p) or {}
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 then return "Not with the police behind you", false end
  if cloth.mask then return "Take that mask off", false end
  if my.evenings >= 5 then return nil end          -- he knows you
  if cloth.uniform then return "No uniforms in here", true end
  if needs() then
    if (tonumber(body.blood) or 0) >= 40 then return "You are bleeding on my shoes", true end
    if (tonumber(body.look) or 100) < 30 then return "Have you seen yourself? Wash first", true end
  end
  if drunk() >= 75 then return "You have had enough for today", true end
  if stop.strict and name <= 20 then return "I know your face, and that is not good", true end
end
local choose
local function door()
  local stop, this = night.stop, night
  local reason, money = why(stop)
  if night.bribed or not reason then
    if stop.door then say(my.evenings >= 5 and "The doorman: \"Good to see you again. Go ahead\"" or "The doorman nods and lets you in") end
    night.let = true
    return choose()
  end
  if night.panel then return end
  local sum = S.cost(50)
  log("the doorman says no: %s", reason)
  night.panel = vh.talk{ped = night.guard and night.guard.ped, name = "The doorman", text = reason .. ".", seconds = 40, options = {
    {id = "money", text = "Look the other way", right = "$" .. sum, why = not money and "That does not help here" or night.spent + sum > cfg.budget and "Over your budget" or nil},
    {id = "back", text = "I'll be right back"}, {id = "next", text = "Then somewhere else"}}, on_answer = function(id)
    if night ~= this then return end
    night.panel = nil
    if id == "money" then
      local ok, no = vh.cash_take(sum)
      if not ok then night.again = vh.ticks() + 15000; return say("not paid: " .. tostring(no)) end
      vh.emit("expense", {from = ID, what = "the doorman", sum = sum})
      night.spent, night.bribed = night.spent + sum, true
      return door()
    elseif id == "next" then night.mood = math.max(0, night.mood - 8); return nextStop() end
    night.again = vh.ticks() + 20000
    say("come back to the door when that is settled")
  end}
end

-- ---------------------------------------------------------------------------------------------------- inside: one choice, then some time
local ACQUAINTED = {"You dance like somebody who has not slept. I like it", "Is this seat taken? It is now", "You two look like you have more fun than everybody else here"}
local function somebody()                          -- a new face, once an evening
  if night.met or cfg.people == false then return end
  local key = S.passer()
  if not key then return end
  night.met = true
  local this = night
  night.panel = vh.call{name = "Somebody new", text = ACQUAINTED[math.random(#ACQUAINTED)] .. ". Shall we swap numbers?", yes = "Sure", no = "Another time", seconds = 25, on_answer = function(id)
    if night == this then night.panel = nil end
    if id ~= "yes" then return end
    local model, who = string.format("0x%X", key), "night" .. vh.ticks()
    this.new = who
    vh.emit("friend_add", {name = "", model = model, who = who})
    vh.after(1500, function()
      if this.new == who then vh.emit("known_add", {from = ID, who = who, name = "Somebody from the bar", model = model, note = "met on an evening out"}); say("you have a number now") end
    end)
  end}
end
vh.on("friend_added", function(_, v) if type(v) == "table" and night and night.new == v.who and v.ok then night.new = nil end end)
local function dance(seconds)
  local me = S.me()
  if not me or S.car(me) then return end
  local this = night
  night.dancing = vh.ticks() + seconds * 1000
  local how = {style = ({"hiphop", "latin", "rock", "techno"})[cfg.dance] or "hiphop", strength = cfg.rise ~= true and 2 or night.mood < 55 and 1 or night.mood < 70 and 2 or night.mood < 85 and 3 or 4}
  night.how = how
  vh.emit("dancing", {from = ID, on = true, style = how.style, strength = how.strength})      -- before the first step: Street life leaves the passers-by to us
  if not D.start(me, how.style, how.strength) then D.start(me, "hiphop", 2) end      -- a style that does not work with this figure: the plain one
  if night.mate and not night.mate.over then D.start(night.mate.ped, how.style, how.strength) end
  night.stopPrompt = vh.prompt{text = "Stop dancing", on_use = function() if night == this then stopDance() end end}
end
function choose()
  local stop, this = night.stop, night
  local options = {}
  for i, o in ipairs(stop.options) do
    local price = o.price > 0 and S.cost(o.price * (o.id == "round" and #night.with > 1 and 1.4 or 1)) or 0
    if cfg.alcohol ~= false or not o.drinks or stop.id == "club" then
      options[#options + 1] = {id = o.id, text = (cfg.alcohol == false and o.id == "table") and "A table and lemonade" or o.text, right = price > 0 and "$" .. price or nil,
        why = night.spent + price > cfg.budget and "Over your budget" or price > (vh.cash() or 0) and "Not enough money with you" or nil, price = price, n = i}
    end
  end
  local plain = {}
  for i, o in ipairs(options) do plain[i] = {id = o.id, text = o.text, right = o.right, why = o.why} end
  night.panel = vh.talk{ped = night.mate and not night.mate.over and night.mate.ped or nil, name = night.with[1] and night.with[1].name or "You", text = stop.ask, seconds = 60, options = plain, on_answer = function(id)
    if night ~= this or night.stop ~= stop then return end
    night.panel = nil
    local o, price
    for _, x in ipairs(options) do if x.id == id then o, price = stop.options[x.n], x.price end end
    night.since, night.stops = vh.ticks(), night.stops + 1
    if not o then return say("you take it slowly") end
    if price > 0 then
      local ok, no = vh.cash_take(price)
      if not ok then return say("not paid: " .. tostring(no)) end
      vh.emit("expense", {from = ID, what = o.text or "a night out", sum = price})
      night.spent = night.spent + price
    end
    night.mood = math.min(100, night.mood + o.mood)
    local real = cfg.alcohol ~= false and o.drinks or 0
    night.drinks = night.drinks + real
    if o.fed then vh.emit("fed", {food = o.fed.food or 0, drink = o.fed.drink or 0, alcohol = real > 0 and math.min(0.5, real * 0.12) or nil}) end
    vh.emit("calm", {by = 0.12})
    if o.dance then dance(25) else A.show(o) end
    say(({"That was the right choice", "Good evening so far", "Everybody laughs"})[math.random(#night.with > 0 and 3 or 2)])
    build()
  end}
end
A = load(vh.read_file("table.lua"), "=table")()(vh, {S = S, night = function() return night end, cfg = function() return cfg end, say = say, log = log, next = nextStop, pay = function(sum, what)
  if not vh.cash_take(sum) then return false end
  vh.emit("expense", {from = ID, what = what, sum = sum})
  night.spent = night.spent + sum
  return true
end})
local leaveCar                                    -- below
local function arrive()
  local stop, this, at = night.stop, night, night.place
  night.state = "there"
  vh.emit("guide_off", {from = ID})
  if not my.car then leaveCar() end
  if stop.door or stop.id == "club" then
    vh.after(0, function()
      if night ~= this or night.stop ~= stop or n("ENTITY::IS_ENTITY_DEAD", S.me()) then return end
      if stop.door and not night.guard and S.room() > 0 then
        local q = S.person{model = {"s_m_m_aa_bouncerhigh_00", "s_m_x_aa_bouncerlow_00"}, at = {x = at.x + 4, y = at.y + 4, z = at.z}, pose = "guard", name = "The doorman"}
        if night ~= this or night.stop ~= stop then if q then S.leave(q, "over") end return end
        night.guard = q
      end
      if stop.id == "club" and cfg.guests ~= false then
        night.guests = {}
        for i = 1, 2 do
          vh.wait(1200)
          if night ~= this or night.stop ~= stop or S.room() == 0 then return end
          local q = S.person{model = S.passer() or "a_f_y_aa_nightlife_casual_mixed_mid_00", at = {x = at.x - 3 - i, y = at.y + 5 + i, z = at.z}, pose = i == 1 and "dance" or "dance_latin", name = "A guest"}
          if q then if night == this and night.guests then night.guests[#night.guests + 1] = q else S.leave(q, "over") end end
        end
      end
    end)
  end
end

-- ---------------------------------------------------------------------------------------------------- the car you left there
-- my.car = {place, x, y, z, at = minute, owned}: it stays where it is. Nothing is marked, nobody brings it; you are told once.
local parked                                      -- the car itself, as long as the game knows it
local function forgetCar(why)
  if not my.car then return end
  log("the car at %s: %s", tostring(my.car.place), why)
  my.car, parked = nil, nil
  save()
end
function leaveCar()                          -- at a stop: the car you came in, when it stands near
  if cfg.car == false or not atWheel or not S.there(atWheel.e) or S.far(atWheel, night.place) > 200 then return end
  parked = atWheel.e
  my.car = {place = night.place.name, x = atWheel.x, y = atWheel.y, z = atWheel.z, at = S.minute()}
  save()
  vh.emit("garage_ask", {from = ID})               -- is it one of yours? Market apps knows
end
vh.on("garage", function(_, v)
  if not my.car or not parked or type(v) ~= "table" or type(v.cars) ~= "table" or not S.there(parked) then return end
  local key = vh.model_key(parked)
  for _, c in ipairs(v.cars) do if type(c) == "table" and type(c.model) == "string" and vh.find_model(c.model) == key then my.car.owned = true save() return end end
end)
local function morningAfter(me)                    -- the next morning, on foot and with a moment of peace: where it stands, once
  local c, here = my.car, S.pos(me)
  local hour, passed = S.hour(), S.minute() - (tonumber(c.at) or 0)
  if passed < 0 then return forgetCar("an older save") end
  if passed > 2880 then return forgetCar("two days ago") end
  if passed < 240 or hour < 6 or hour >= 18 or night or S.car(me) or not S.mayCall() then return end
  if S.far(here, c) < 120 then return forgetCar("you are there") end
  S.called()
  local text = c.owned and "Your car still stands at " .. c.place .. "." or "You left the car at " .. c.place .. " last night. If it is still there."
  local panel = vh.talk{name = "The morning after", text = text, seconds = 40, options = {{id = "way", text = "Lead me there"}, {id = "ride", text = "A cab there"}, {id = "no", text = "Later"}}, on_answer = function(id)
    if id == "way" then vh.emit("guide_to", {name = "Your car, " .. c.place, x = c.x, y = c.y, z = c.z, from = ID .. "-car"})
    elseif id == "ride" then vh.emit("ride_ask", {name = c.place, x = c.x, y = c.y, z = c.z}) end
  end}
  if panel then log("told where the car stands") my.car = nil save() end
end
local function carStep(me)
  local car = S.car(me)
  if car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me then
    local p = S.pos(car)
    atWheel = {e = car, x = p.x, y = p.y, z = p.z}
    if my.car and car == parked then forgetCar("you drive it again") end
  end
  if not my.car then return end
  if parked and S.there(parked) and S.far(S.pos(parked), my.car) > 40 then return forgetCar("somebody moved it") end
  morningAfter(me)
end

-- ---------------------------------------------------------------------------------------------------- the way home
local WAY = {ride = "we took a cab home like grown-ups", walk = "we walked home and talked", drive = "somebody drove who should not have"}
function wayHome()
  closePanel(); stopDance(); strike()
  if night.mark then vh.marker_remove(night.mark); night.mark = nil end
  vh.emit("guide_off", {from = ID})
  night.state, night.stop = "home", nil
  local here, this, best = S.pos(S.me()), night, nil
  for _, h in ipairs(homes) do if not best or S.far(h, here) < S.far(best, here) then best = h end end
  night.goal = best and {x = best.x, y = best.y, z = tonumber(best.z) or here.z, name = best.name} or {x = night.from.x, y = night.from.y, z = night.from.z, name = "where the evening began"}
  build()
  local tipsy = drunk() >= 25
  night.panel = vh.decide{title = "The way home", text = "To: " .. night.goal.name .. "." .. (tipsy and " You have been drinking." or ""), options = {
    {id = "ride", text = "A cab", right = "Rides"}, {id = "walk", text = "On foot"}, {id = "drive", text = tipsy and "I can still drive" or "I'll drive"}}, confirm = "Let's go", cancel = "We part here", seconds = 60, on_answer = function(id)
    if night ~= this then return end
    night.panel = nil
    if not id then return over("a short goodbye in front of the door", night.mood >= 50) end
    night.way, night.homeTill = id, vh.ticks() + 720000
    lead(night.goal, night.goal.name)
    log("home: %s, drunk %d", id, drunk())
    if id == "ride" then
      rode = nil
      vh.emit("ride_ask", {name = night.goal.name, x = night.goal.x, y = night.goal.y, z = night.goal.z})
      vh.after(3000, function() if night == this and rode == nil then this.noRides = true; say("a cab from the street, then: wave one down or walk") end end)
    elseif id == "drive" and tipsy then
      night.refuses = true
      night.mood = math.max(0, night.mood - 10)
      if night.with[1] then say(night.with[1].name .. ": \"I am not getting in with you like that\"") end
    end
  end}
end
local function homeStep(now, here, me)
  if not night.way then if not night.panel then over(nil, night.mood >= 50) end return end
  local car = S.car(me)
  if night.way == "drive" and car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me and drunk() >= 25 and not night.drove then
    night.drove = true
    S.deed("drunk_driving", {points = -4, seen = "witness"})
  end
  if S.far(here, night.goal) < 45 then
    if night.way == "walk" then vh.emit("calm", {by = 0.2}) end
    local good = night.mood >= 50 and not night.drove
    return over(({ride = "home, safe and sound", walk = "home on foot, and the head is clear again", drive = night.drove and "home, with more luck than sense" or "home"})[night.way] .. string.format(". $%d for the evening", night.spent), good, WAY[night.way])
  end
  if rode == "off" and night.way == "ride" and not night.noRides then night.noRides = true; say("no cab then. Walk, or drive yourself") end
  if now > night.homeTill then over("the evening ends somewhere on the way", night.mood >= 50) end
end

-- ---------------------------------------------------------------------------------------------------- an evening begins
local function refuse()
  if night then return "you are out already" end
  if not S.free() then return vh.has("mission") and vh.mission() ~= false and "not now, a mission runs" or S.me() and vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) > 0 and "not now, the police are after you" or "not now" end
  local busy = S.engaged()
  if busy then return busy == "custody" and "not while the police hold you" or busy == "hospital" and "not while the hospital has you" or "first finish the job you are doing" end
  local h = S.hour()
  if h < 18 and h >= 3 then return "it is too early. From 18:00 on" end
  if stormy() then return "nothing is open in this storm" end
  if my.last == S.day() then return "one evening a day is enough" end
  if (vh.cash() or 0) < 30 then return "not without $30 in your pocket" end
  return nil
end
local function begin()
  local no = refuse()
  if no then return say(no) end
  friends = {}
  vh.emit("night_ask", {})
  find()
  vh.after(500, function()
    if refuse() then return end
    local p = S.pos(S.me())
    night = {state = "way", at = 0, stops = 0, spent = 0, drinks = 0, mood = 40, with = {}, used = {}, from = {x = p.x, y = p.y, z = p.z}, till = vh.ticks() + long() * 60000, since = nil, begun = vh.ticks()}
    for i = 1, math.min(2, #friends) do night.with[i] = friends[i] end
    if #night.with > 0 then night.mood = 50 end
    vh.emit("night_on", {on = true, names = names()})
    log("begins with %d friends, budget $%d", #night.with, cfg.budget)
    local span = long() == 30 and "Thirty minutes, three stops" or math.floor(long()) .. " minutes, three stops"      -- 30: the words of always
    say(#night.with > 0 and table.concat(names(), " and ") .. " will be there. " .. span or "you go alone tonight. " .. span)
    nextStop()
  end)
end

local function tick(now)
  if not night then return end
  local me = S.me()
  if not me then return end
  if not S.alive(me) then return over() end
  if vh.has("mission") and vh.mission() ~= false then return over("another time, you are busy") end
  local here = S.pos(me)
  local m, first = night.mate, night.with[1]
  if m and first and (m.dead or not m.over and S.alive(m.ped) and hitByYou(m)) then      -- the evening is over, and it was no good one
    if m.dead then
      night.dead, night.you = first.name, hitByYou(m)
      table.remove(night.with, 1)
      return over(first.name .. " is dead", false, "it ended badly")
    end
    night.hurt = first.name
    S.leave(m, "hurt", "flee")
    return over(first.name .. ": \"Are you out of your mind? Stay away from me\"", false, "you hit me")
  end
  if night.mate and night.mate.over then
    if not night.lost then
      night.lost = true
      if inCab() then say(night.with[1].name .. ": \"Your cab was gone before I had the door open. I take the next one home\"")      -- not your fault
      else say(night.with[1].name .. " has lost you and goes home"); night.mood = math.max(0, night.mood - 10) end
      tellWith()
    end
  end
  follow(now, me)
  if night.dancing and (now > night.dancing or S.car(me)) then stopDance() end
  local left = math.max(0, night.till - now)
  local function line(text, right)                 -- kept: the menu takes a line away a second after it was last told, so it is told again in between
    night.line = {left = text, mid = "$" .. math.max(0, math.floor(cfg.budget - night.spent)) .. " left", right = right, warn = left < 300000}
    vh.task_line(ID, night.line)
  end
  if night.state == "home" then line("The way home", night.goal.name:sub(1, 24)); return homeStep(now, here, me) end
  line(night.stop.name .. ": " .. night.place.name, math.ceil(left / 60000) .. " min")
  local far = S.far(here, night.place)
  if night.state == "way" then
    if not night.mateAsked and far < 60 then bringMate(night.place) end
    if far < 28 and not S.car(me) then arrive() elseif left == 0 then wayHome() end
    return
  end
  if not night.since then                          -- at the door, or in front of the choice
    if far > 60 then night.state = "way"; closePanel(); return lead(night.place, night.place.name) end
    if night.let then if not night.panel then night.since, night.stops = now, night.stops + 1 end return end
    night.wait = night.wait or now
    if now - night.wait > 1500 and not night.panel and now >= (night.again or 0) then night.wait = nil; door() end
    return
  end
  if now - night.since > 20000 then A.talk() end
  if now - night.since > 90000 then A.bump() end
  if now - night.since > 60000 and night and night.stop and night.stop.id ~= "food" and not night.panel then somebody() end
  if now - night.since > cfg.stay * 60000 and not night.panel or far > 90 then nextStop() end
end

-- ---------------------------------------------------------------------------------------------------- the page
page = vh.page("Night out")
cfg = {}
build = function()
  page:clear()
  page:section("Tonight")
  page:status("The evening", function()
    if not night then return refuse() or "whenever you like" end
    if night.state == "home" then return "on the way home" end
    return night.stop.name .. ": " .. night.place.name
  end)
  page:status("With you", function() local t = names(); return night and (#t > 0 and table.concat(t, ", ") or "nobody") or "-" end)
  page:status("Mood and money", function() return night and string.format("%d of 100, $%d spent", night.mood, night.spent) or "-" end)
  if night then
    page:action("Next stop", function() if night and night.state ~= "home" then nextStop() end end)
    page:help("Leave whenever you like. After the third stop comes the way home.")
    page:action("End the evening", function() over("a short goodbye", night and night.mood >= 50) end)
    page:help("Costs nothing.")
  else
    page:action("Go out tonight", begin)
    page:help("From 18:00 to 3:00, once a game day: something to eat, a bar, a club, the way home. About thirty real minutes.")
  end
  page:status("Evenings so far", function() return my.evenings .. (my.evenings >= 5 and ", the doormen know you" or "") end)
  cfg = page:settings({
    {id = "budget", label = "Budget for the evening", section = "Settings", min = 50, max = 1000, step = 50, default = 250, unit = "$", help = "What costs more is greyed out. It is not paid in advance."},
    {id = "stay", label = "How long at each stop", min = 2, max = 8, step = 1, default = 5, unit = "min"},
    {id = "long", label = "How long an evening is", min = 20, max = 60, step = 5, default = 30, unit = "min", help = "Real minutes until the way home begins."},
    {id = "alcohol", label = "Alcohol", default = true, help = "Off: nothing with alcohol is offered. With Needs on you feel the drinks."},
    {id = "mate", label = "A friend comes along in person", default = true, help = "Needs the part Friends and experimental spawning. Off: they are only talked about."},
    {id = "guests", label = "Guests dance in front of the club", default = true, help = "Two at most, and only when no other mod needs the room."},
    {id = "people", label = "New faces", default = true, help = "Once an evening somebody wants to swap numbers."},
    {id = "show", label = "You eat and drink with your hands", default = true, help = "In testing. For some seconds after you have ordered, your friend too."},
    {id = "talk", label = "Talk at the table", default = true, help = "In testing. Once at each stop: your friend, or whoever is behind the bar."},
    {id = "bump", label = "Somebody may bump into you", default = true, help = "In testing. Once an evening. Shove back and both of you are thrown out. Nobody is hurt."},
    {id = "home", label = "Going home ends the evening", default = true, help = "In testing. Go home or to bed in the middle of it, and your friends say good night. Off: the next stop waits for you."},
    {id = "storm", label = "A storm ends the evening", default = true, help = "In testing. With Storm season: the places close and everybody goes home."},
    {id = "news", label = "The city hears of your evening", default = true, help = "In testing. With City news: a shove that gets you thrown out, or the night of your life, may stand in the paper. No name is printed."},
    {id = "car", label = "Where you left the car", default = true, help = "In testing. The next morning you hear where it stands, and can be led there or take a cab. The car stays where it is."},
    {id = "dance", label = "How you dance", options = {"Hip-hop", "Latin", "Rock", "Techno"}, default = 1},
    {id = "rise", label = "The dancing gets livelier", default = false, help = "In testing. The better the evening, the wilder you and your friend dance."},
    {id = "join", label = "Passers-by join your dance", default = false, help = "In testing. While you dance at the club, some of the people around you may dance along. They go on with their own day afterwards, and at once when there is trouble."},
    {id = "join_most", label = "Passers-by at most", min = 2, max = 8, step = 1, default = 4},
  })
  page:info("In testing: the evening has not been played through in the game yet.")
end
build()
vh.every(1000, function()
  tick(vh.ticks())
  local me = S.me()
  if me and S.alive(me) and not (vh.has("mission") and vh.mission() ~= false) then carStep(me) end
end)
vh.every(500, function() D.tick(vh.ticks(), night and night.dancing and night.how or nil) end)
vh.every(400, function() if night and night.line then vh.task_line(ID, night.line) end end)
vh.every(10000, function() if night then tellWith() end end)
vh.every(60000, function() local h = S.hour(); if night and night.state ~= "home" or not night and (h >= 17 or h < 3) then findPlaces() end end)      -- what is near you now
vh.on("hospital_state", function(_, v)           -- an evening can end there, too
  if night and type(v) == "table" and v.who == "player" and (v.state == "driving" or v.state == "dark" or v.state == "arrived") then over("the evening ends in hospital", false, "you ended up in hospital", true) end
end)
vh.on("custody", function(_, v) if night and type(v) == "table" and v.on then over("the evening ends behind bars", false, "the police took you away", true) end end)
vh.on("going_home", function(_, v)
  if not night or type(v) ~= "table" or cfg.home == false then return end
  local good, with = night.mood >= 50, night.with[1]
  local text = with and with.name .. ": \"" .. (v.how == "sleep" and "Sleep well. That was enough for one night" or "Already? Then get home safe") .. "\"" or v.how == "sleep" and "enough for one night" or "home it is"
  over(text, good, night.state == "home" and night.way and WAY[night.way] or "we called it a night")
end)
vh.on("storm_state", function(_, v)
  if type(v) ~= "table" then return end
  if v.state == "warning" and night and cfg.storm ~= false then      -- once a night: Storm season says its state again when a part asks
    if not night.warned then night.warned = true say("they say a storm is coming. Not too late tonight") end
    return
  end
  storm = v.state == "on" and {at = vh.ticks(), with = vh.better ~= nil and vh.better.running("storm")} or nil
  if night and stormy() then over("they are closing. Get home before it gets worse", night.mood >= 50, "the storm sent us home") end
end)
whose.turn(function() parked, atWheel = nil, nil; if night then night.mate = nil over(nil, nil, "you had to go", true) end mine() build() end)
vh.on("with_ask", function() if night then tellWith() end end)
vh.on("day_ask", function()
  if my.last and my.last == S.day() - 1 then vh.emit("day_line", {from = "Night out", text = my.car and my.car.owned and "it got late, and your car still stands at " .. my.car.place or "it got late yesterday"}) end
end)
vh.on("player_spawned", function() parked, atWheel = nil, nil; if night then night.mate = nil; over() end end)
vh.on_stop(function() over() end)
