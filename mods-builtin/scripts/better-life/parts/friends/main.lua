-- Friends: people you meet in the street, call, meet up with and lose again when you never have time. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing.
--   getting to know  a person on foot next to you; name (the mod's), look (their model) and friendship 0 to 100 are kept
--   meeting          at a road 150 to 350 m away (vh.road_near): the friend waits there (vh.spawn_ped, needs experimental
--                    spawning), comes along on foot or in your car, and goes home after some minutes
--   friendship       grows with time together, sinks a little each day of the clock without it, and more when you do not turn up
--                    or the police come along. At 0 the number is gone
--   where            with Map markers on: a real place nearby (its places.txt), else a road. What you do there counts: eating
--                    together feeds you, going out and the sights are good for the nerves
--   on the phone     a chat once a day for each friend; needs no spawning
--   who they are     nature, job, likes, birthday, favours, memories, decisions at a meeting, crew: who.lua
-- Events: "calm" {by} for the nerves of Needs, "fed", "place_find", "guide_to", "day_line"; "friend_add" from other mods
-- (Conversations: somebody gave you their number). Follow calls as the Crew mod uses them.

local ID = "friends"
local MOST = 6
local NAMES = {"Alma", "Benny", "Cruz", "Dana", "Eddie", "Flo", "Gio", "Hazel", "Ines", "Joey", "Kim", "Luz", "Marlon", "Nadia", "Omar", "Pepe", "Quinn",
               "Rosa", "Sal", "Tess", "Uri", "Vera", "Wes", "Yoli", "Zane"}
local HELLO = {"Good to see you", "There you are", "I was about to leave", "What a day. Come on"}
local BYE = {"That was good. See you", "I have to go. Call me", "Let's do that again"}
local friends = vh.store.get("friends", {})      -- {name, model, v = 0..100, day, times, lent}
local cfg, page, build
local pick = 1
local meet                                       -- {f, spot, till, ped, mark, since, lastTask, state = "way" | "here"}
local call                                       -- {f, till}: a friend rings
local nextCall, nextTick, lastDay = 0, 0, nil
local met = {}                                   -- people you asked in this session
local spots, spotsAt, nextFind = {}, -99999, 0   -- real places nearby, from Map markers
local spawns                                     -- true or false once the game made a friend or refused to
-- what a meeting at such a place is: said at the start, food, drink, for the nerves (once, when you are there together)
local DO = {
  food = {ask = "Hungry? I know a place", there = "I'm buying", food = 0.45, drink = 0.4, calm = 0.1},
  fun = {ask = "Let's go out", there = "This is fun. Next round is on me", food = 0, drink = 0.15, calm = 0.25, alcohol = 0.24},   -- two beers: how do you get home
  sight = {ask = "I want to see something else than these streets", there = "Look at that", food = 0, drink = 0, calm = 0.3},
}

local S, W                                       -- stage.lua, and who.lua: who they are
do
  local make = vh.every and vh.has("read_file") and load(vh.read_file("stage.lua") or "", "=stage")
  make = make and make()
  S = make and make(vh, ID) or nil
end
local want = 1                                   -- what to do when you meet: WANT
local WANT = {{"Whatever is near"}, {"Eat something", "food"}, {"Go out", "fun"}, {"See something", "sight"}, {"The shooting range", "range"}, {"Watch a race or a match", "stadium"}}

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function carOf(p) local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and v or nil end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) > 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function day() return n("CLOCK::GET_CLOCK_DAY_OF_MONTH") end
local function save() vh.store.set("friends", friends) end
local function say(text) vh.notify("Friends: " .. text) end
local function voice(ped, what) if ped and vh.has("say") then vh.say(ped, what) end end      -- the game's own street lines
local function bond(v) return v >= 80 and "best friends" or v >= 60 and "good friends" or v >= 35 and "friends" or "you know each other" end

local function index(f) for i, x in ipairs(friends) do if x == f then return i end end end
local function forget(f, why)
  local i = index(f)
  if not i then return end
  table.remove(friends, i)
  pick = math.max(1, math.min(pick, #friends))
  save()
  if why then say(f.name .. " " .. why) end
  build()
end
local function grow(f, by)
  local was = bond(f.v)
  f.v = math.max(0, math.min(100, f.v + by))
  if f.v <= 0 then return forget(f, "does not want to hear from you any more") end
  if by > 0 and bond(f.v) ~= was then say("you and " .. f.name .. ": " .. bond(f.v)) end
  save()
end

vh.on("place_found", function(_, v)
  if type(v) ~= "table" or v["for"] ~= ID or type(v.list) ~= "table" then return end
  spots, spotsAt = v.list, vh.ticks()
end)

-- ---------------------------------------------------------------------------------------------------- getting to know
local copModel = {}
local function police(p)
  local key = vh.model_key(p)
  if key == nil then return true end
  if copModel[key] == nil then
    local name = string.lower(vh.model_name(key) or "")
    copModel[key] = name:find("police") ~= nil or name:find("cop") ~= nil or name:find("swat") ~= nil or name:find("_animal") ~= nil
  end
  return copModel[key]
end
local function freeName()
  local free = {}
  for _, name in ipairs(NAMES) do
    local used = false
    for _, f in ipairs(friends) do used = used or f.name == name end
    if not used then free[#free + 1] = name end
  end
  return free[math.random(#free)]
end
local function know()
  local p = me()
  if not p or wanted() or mission() then return say("not now") end
  if carOf(p) then return say("get out of the car first") end
  if #friends >= MOST then return say("six are enough: nobody has time for more") end
  local here = pos(p)
  for _, q in ipairs(vh.nearby_people(6, 12)) do
    if alive(q) and dist(pos(q), here) <= 4 and not carOf(q) and n("PED::IS_PED_HUMAN", q) and not police(q) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q)
      and not (meet and meet.ped == q) then
      if met[tostring(q)] then return say("you just asked them") end
      met[tostring(q)] = true
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q, p, 4000, 0.0, 0.0, 0.0)
      if math.random(100) > cfg.luck then voice(q, "bye"); return say("they have no time for you") end
      voice(q, "greet_friendly")
      local f = {name = freeName(), model = string.format("0x%X", vh.model_key(q)), v = 25, day = day(), times = 0}
      friends[#friends + 1] = f
      pick = #friends
      save(); build()
      return say("you have " .. f.name .. "'s number now")
    end
  end
  say("stand next to somebody on foot")
end

-- Another mod introduces somebody: "friend_add" {name, model, who}; the answer is "friend_added" {who, ok}.
vh.on("friend_add", function(_, v)
  if type(v) ~= "table" or type(v.model) ~= "string" then return end
  local room = #friends < MOST
  if room then
    local taken = type(v.name) ~= "string" or v.name == ""
    for _, f in ipairs(friends) do taken = taken or f.name == v.name end
    local f = {name = taken and freeName() or v.name:sub(1, 24), model = v.model, v = 25, day = day(), times = 0}
    friends[#friends + 1] = f
    pick = #friends
    if type(v.who) == "string" then met[v.who] = true end
    save(); build()
    say("you have " .. f.name .. "'s number now")
  end
  vh.emit("friend_added", {who = v.who, ok = room})
end)

-- ---------------------------------------------------------------------------------------------------- meeting up
local function part(text, stays)                 -- the end of a meeting
  local m = meet
  if not m then return end
  meet = nil
  if m.mark then vh.marker_remove(m.mark) end
  if m.panel then vh.note_close(m.panel); m.panel = nil end
  if m.errand and m.met then vh.emit("guide_off", {from = ID .. "-to"}) end
  vh.emit("guide_off", {from = ID})
  if alive(m.ped) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", m.ped, false)
    n("PED::SET_PED_KEEP_TASK", m.ped, false)
    if carOf(m.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", m.ped, 0, 0) else n("TASK::TASK_WANDER_STANDARD", m.ped, 10.0, 0) end
  end
  if there(m.ped) and vh.has("release") then vh.release(m.ped) end
  nextCall = vh.ticks() + cfg.calls * 60000
  if text then say(text) end
end
local function goMeet(f)
  if meet then return say("you are meeting " .. meet.f.name .. " already") end
  if wanted() or mission() then return say("not now") end
  if not vh.has("road_near") then return say("this needs a newer menu") end
  local here = pos(me())
  local function wait(spot, place)
    meet = {f = f, spot = {x = spot.x, y = spot.y, z = spot.z}, till = vh.ticks() + 480000, state = "way", task = 0, place = place}
    meet.mark = vh.marker_add(meet.spot, "objective")
    if meet.mark and vh.has("marker_colour") then vh.marker_colour(meet.mark, "green") end
    vh.emit("guide_to", {name = f.name .. (place and ", " .. place.name or ""), x = spot.x, y = spot.y, z = spot.z, from = ID})
    say(place and string.format("%s: \"%s\". %s, eight minutes", f.name, DO[place.kind].ask, place.name) or f.name .. " waits for you at the marker, eight minutes")
    return true
  end
  local kind = WANT[want] and WANT[want][2]
  local more = W and (kind == "range" or kind == "stadium") and W.more or nil
  if cfg.places and (more or vh.ticks() - spotsAt < 60000) then        -- a real place, if there is a road next to it
    local good = {}
    for _, s in ipairs(more or spots) do
      if DO[s.kind] and (not kind or kind == s.kind) and (s.name ~= f.last or more) then
        local road = vh.road_near({x = s.x, y = s.y, z = here.z})
        if road and math.sqrt((road.x - s.x) ^ 2 + (road.y - s.y) ^ 2) < 70 and dist(road, here) > 60 then good[#good + 1] = {road, s} end
      end
    end
    if #good > 0 then
      local g = good[math.random(#good)]
      f.last = g[2].name
      return wait(g[1], g[2])
    end
  end
  for _ = 1, 8 do
    local a, far = math.random() * 2 * math.pi, 150 + math.random() * 200
    local spot = vh.road_near({x = here.x + math.cos(a) * far, y = here.y + math.sin(a) * far, z = here.z})
    if spot and dist(spot, here) > 100 and dist(spot, here) < 500 then
      return wait(spot)
    end
  end
  say("no place to meet around here")
end
local function arrive(m, now)
  local key = math.tointeger(tonumber(m.f.model))
  local at = {x = m.spot.x + 3, y = m.spot.y + 3, z = m.spot.z + 0.5}
  local ped = key and vh.spawn_ped(key, at, 0)
  if meet ~= m then return end                    -- called off while the game made them
  if not ped then
    m.fails, spawns = (m.fails or 0) + 1, false
    if m.fails >= 3 then part(m.f.name .. " did not come. Is SETTINGS > Labs > experimental spawning ON?") end
    m.busy = nil
    return
  end
  m.ped, m.state, m.since, m.busy, spawns = ped, "here", now, nil, true
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
  n("PED::SET_PED_KEEP_TASK", ped, true)
  if m.mark then vh.marker_remove(m.mark) end
  m.mark = vh.marker_add_for(ped, "friendly")
  if m.mark and vh.has("marker_name") then vh.marker_name(m.mark, m.f.name) end
  vh.emit("guide_off", {from = ID})
end
local function together(m, now, p, here)
  local f, ped = m.f, m.ped
  if not alive(ped) then
    local gone = not there(ped)
    part()
    if gone then return end                      -- the game took them away (a load, a teleport): nobody's fault
    return forget(f, "is dead")
  end
  if wanted() then part(f.name .. " wants nothing to do with the police"); return grow(f, -8) end
  local d = dist(pos(ped), here)
  if d > 120 then part("you left " .. f.name .. " standing"); return grow(f, -6) end
  if not m.met then
    if d > 12 then return end
    m.met, m.since, m.minute = true, now, now
    voice(ped, "greet_friendly")
    say(f.name .. ": \"" .. HELLO[math.random(#HELLO)] .. "\"")
    if W then W.with() end
  end
  if m.errand then if W.errand(m, p, here, now) then return end m.since = now
  elseif W and not m.recalled and now - m.since > 30000 then W.memoryLine(m) end
  local what = m.place and DO[m.place.kind]
  if what and not m.did and now - m.since > 45000 and dist(here, m.spot) < 60 then      -- you stayed a while at the place itself
    m.did = true
    say(f.name .. ": \"" .. what.there .. "\"")
    if what.food + what.drink > 0 then vh.emit("fed", {food = what.food, drink = what.drink, alcohol = what.alcohol}) end
    vh.emit("calm", {by = what.calm})
    grow(f, 3)
    if W then W.decide(m, 1); m.next = now + 60000 end
  end
  if m.next and now >= m.next and not m.panel then m.next = nil; W.decide(m, 2) end
  if now - m.minute >= 60000 then
    m.minute = now
    vh.emit("calm", {by = 0.1})
    grow(f, 3)
    if not meet then return end
  end
  if now - m.since >= cfg.length * 60000 then
    f.day, f.times = day(), (f.times or 0) + 1
    voice(ped, "bye")
    grow(f, 4)
    vh.emit("fed", {food = 0.1, drink = 0.1})
    if W then
      W.remember(f, m.did and m.place and "we were at " .. m.place.name or "we walked around together")
      W.introduce(f)
    end
    return part(f.name .. ": \"" .. BYE[math.random(#BYE)] .. "\"")
  end
  local mine, theirs = carOf(p), carOf(ped)
  if now < m.task then return end
  if mine and not theirs then
    if d < 40 and n("ENTITY::GET_ENTITY_SPEED", mine) < 3 then
      for s = 0, 3 do
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", mine, s) then
          m.task = now + 9000
          return n("TASK::TASK_ENTER_VEHICLE", ped, mine, 9000, s, 2.0, 1)
        end
      end
    end
  elseif not mine and theirs then
    m.task = now + 4000
    n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0)
  elseif not mine then
    m.task = now + 6000
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", ped, p, {x = 1.2, y = -0.8, z = 0}, d > 12 and 3.0 or 2.0, -1, 1.0, true, false, false, false, false)
  end
end
local function tickMeet(now, p)
  local m, here = meet, pos(p)
  if m.state == "here" then return together(m, now, p, here) end
  if wanted() and dist(here, m.spot) < 80 then part(m.f.name .. " saw the police and left"); return grow(m.f, -4) end
  if now > m.till then
    part(m.f.name .. " waited for nothing")
    if W then W.remember(m.f, "you did not come") end
    if m.errand then return W.failed(m.f) end
    return grow(m.f, -10)
  end
  if dist(here, m.spot) < 60 and not m.busy then
    m.busy = true
    vh.after(0, function() arrive(m, vh.ticks()) end)
  end
end

-- ---------------------------------------------------------------------------------------------------- they call you
local function answer()
  if not call then return end
  local f = call.f
  if call.panel then vh.note_close(call.panel) end
  call, nextCall = nil, vh.ticks() + cfg.calls * 60000    -- also when there is no place to meet: not again at once
  if index(f) then goMeet(f) end
end
local function ring(now)
  if call then
    if now > call.till then
      local f, unseen = call.f, call.panel       -- a panel still open now waited behind a scene or the menu: not missed
      if unseen then vh.note_close(unseen) end
      call = nil
      nextCall = now + cfg.calls * 60000
      if index(f) and not unseen then grow(f, -1) end
    end
    return
  end
  if nextCall == 0 then nextCall = now + cfg.calls * 60000 end
  if W and W.night() then return end
  if cfg.calls == 0 or now < nextCall or meet or #friends == 0 or wanted() or mission() then return end
  local hour = n("CLOCK::GET_CLOCK_HOURS")
  if hour < 9 then nextCall = now + 60000; return end
  local this = {f = friends[math.random(#friends)], till = now + 60000}   -- the call rings 20 s, but may have to wait for a scene
  call = this
  this.panel = vh.call{name = this.f.name, text = "Do you have time? We could meet.", yes = "Let's meet", no = "Not today", seconds = 20, on_answer = function(id, why)
    if call ~= this then return end
    this.panel = nil
    if id == "yes" then return answer() end
    call, nextCall = nil, vh.ticks() + cfg.calls * 60000
    if id == "no" then say(this.f.name .. ": \"Another time, then\"") elseif why == "timeout" and index(this.f) then grow(this.f, -1) end      -- only a call you let ring
  end}
  if not this.panel then this.till = now + 20000; say(this.f.name .. " calls: \"Do you have time?\" Press the key for yes") end
end
local function newDay(d)                         -- a day of the clock without them
  if lastDay and d ~= lastDay then
    for i = #friends, 1, -1 do
      local f = friends[i]
      if f.day ~= d and f.day ~= lastDay and not (meet and meet.f == f) then
        f.v = f.v - 1
        if f.v <= 0 then forget(f, "has not heard from you for too long. The number is gone") end
      end
    end
    save()
  end
  lastDay = d
end
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 500
  local p = me()
  if not p or not cfg or n("CAM::IS_SCREEN_FADED_OUT") then return end
  if n("ENTITY::IS_ENTITY_DEAD", p) then if meet then part() end return end
  if meet and mission() then part("another time, you are busy") end
  if meet then tickMeet(now, p) end
  if cfg.places and #friends > 0 and now >= nextFind then nextFind = now + 25000; vh.emit("place_find", {["for"] = ID, kinds = {"food", "fun", "sight"}, from = 90, to = 800}) end
  ring(now)
  newDay(day())
end)

-- ---------------------------------------------------------------------------------------------------- the rows
local function chosen() local f = friends[pick]; if not f then say("you have none yet") end return f end
local function lend()
  local f = chosen()
  if not f then return end
  if f.v < 60 then return say(f.name .. " does not know you well enough (60 of 100)") end
  if f.lent == day() then return say(f.name .. ": \"Again? Tomorrow maybe\"") end
  local sum = f.v >= 80 and 400 or 200
  if S then sum = S.wage(sum) end                 -- as much as a day's pay buys, by Economy's money balance
  local ok, why = vh.cash_add(sum)
  if not ok then return say("not paid: " .. tostring(why)) end
  vh.emit("income", {from = ID, what = "from " .. f.name, sum = sum, kind = "gift"})
  f.lent = day()
  say(f.name .. " gives you $" .. sum)
  grow(f, -6)
end
local function chat()                            -- no spawning needed: a talk on the phone
  local f = chosen()
  if not f then return end
  if wanted() or mission() then return say("not now") end
  if meet and meet.f == f then return say(f.name .. " is on the way to you") end
  if f.chat == day() then return say("you talked today already") end
  f.chat, f.day = day(), day()
  vh.emit("calm", {by = 0.08})
  say("a good talk with " .. f.name)
  local old = W and W.memory(f)
  if old then say(f.name .. ": \"" .. old .. ". Do you remember?\"") end
  grow(f, 2)
end
local function present()
  local f = chosen()
  if not f then return end
  if f.gift == day() then return say("one present a day is enough") end
  local ok, why = vh.cash_take(50)
  if not ok then return say("not sent: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "a present for " .. f.name, sum = 50})
  f.gift, f.day = day(), day()
  say(f.name .. " likes the present, $50")
  grow(f, 4 + (W and W.present(f) or 0))
end
vh.on("day_ask", function()                      -- the morning report of Home and sleep
  if #friends == 0 then return end
  local worst
  for _, f in ipairs(friends) do if not worst or f.v < worst.v then worst = f end end
  vh.emit("day_line", {from = "Friends", text = #friends .. (worst.v < 20 and ", " .. worst.name .. " misses you" or "")})
end)
vh.on("player_spawned", function() if meet and meet.ped and not there(meet.ped) then part() end end)
vh.on_stop(function() part() end)

if S then
  local make = load(vh.read_file("who.lua"), "=friends-who")()
  W = make(vh, S, {
    friends = function() return friends end, meet = function() return meet end, calling = function() return call ~= nil end, cfg = function() return cfg or {} end,
    save = save, say = say, grow = grow, forget = forget, index = index, part = part, day = day, freeName = freeName,
    mark = function(to, name)
      if meet and meet.mark then vh.marker_remove(meet.mark) end
      if meet then meet.mark = vh.marker_add(to, "objective") end
      vh.emit("guide_to", {name = name, x = to.x, y = to.y, z = to.z, from = ID .. "-to"})
    end,
    add = function(model, v)
      if #friends >= MOST then return false end
      local f = {name = freeName(), model = model, v = v, day = day(), times = 0}
      friends[#friends + 1] = f
      save(); build()
      say("you have " .. f.name .. "'s number now")
      return true
    end,
    start = function(f, spot, place, errand, time)     -- an errand, or somebody who comes to you: a meeting at a place that is given
      if meet then return end
      meet = {f = f, spot = {x = spot.x, y = spot.y, z = spot.z}, till = vh.ticks() + time, state = "way", task = 0, errand = errand}
      meet.mark = vh.marker_add(meet.spot, "objective")
      vh.emit("guide_to", {name = f.name .. (place and ", " .. place or ""), x = spot.x, y = spot.y, z = spot.z, from = ID})
      say(errand and f.name .. " waits for you at the marker, ten minutes" or f.name .. " is on the way to you")
    end,
  })
  for k, v in pairs(W.EXTRA) do DO[k] = v end
  vh.every(1000, function() W.step(vh.ticks()) end)
  vh.every(10000, function() if meet then W.with() end end)
  vh.every(120000, function() if #friends > 0 then W.look() end end)
  if type(vh.on_talk) == "function" then vh.on_talk(function(ped)   -- a short right click on them while you are together
    local m = meet
    if not m or m.ped ~= ped or m.panel then return false end
    local f = m.f
    return vh.talk{ped = ped, name = f.name, side = W.JOBS[W.fit(f).job][1], level = math.max(1, math.min(5, f.v // 20 + 1)), text = W.memory(f) or "It is good to see you.", seconds = 30, options = {
      {id = "who", text = "Tell me about yourself"}, {id = "favour", text = "Can you help me with something?", why = f.v < 35 and "You do not know each other well enough" or nil},
      {id = "hire", text = "Do you want to work for me?", why = f.v < 75 and "From 75 of 100" or nil}, {id = "bye", text = "I have to go"}}, on_answer = function(id)
        if id == "who" then say(f.name .. ": " .. W.about(f)) elseif id == "favour" then W.favour(f) elseif id == "hire" then if meet == m then part() end W.hire(f) elseif id == "bye" then part("see you, " .. f.name) end
      end} ~= nil
  end) end
end

page = vh.page("Friends")
build = function()
  page:clear()
  page:section("Now")
  page:status("Meeting", function()
    if call then return call.f.name .. " is calling" end
    if not meet then return "nobody" end
    return meet.f.name .. (meet.state == "way" and " waits for you" or meet.met and " is with you" or " is there")
  end)
  page:status("Can friends come", function()
    if spawns then return "yes" end
    return spawns == false and "no, spawning is off" or "not tried yet"
  end)
  page:help("Meetings need SETTINGS > Labs > experimental spawning. Without it you can still talk on the phone.")
  page:action("Answer the call: yes", answer)
  page:action("Get to know the person next to me", know)
  page:help("Somebody on foot, within a few steps. Not everybody has time for you.")
  page:action("End the meeting", function() if meet then part("see you, " .. meet.f.name) end end)
  page:section("Your friends")
  if #friends == 0 then page:info("Nobody yet. Talk to people.") end
  for i, f in ipairs(friends) do page:status(f.name, function() local x = friends[i]; return x and string.format("%s (%d), met %d times", bond(x.v), x.v, x.times or 0) or "-" end) end
  if #friends > 0 then
    page:section("Call somebody")
    local names = {}
    for i, f in ipairs(friends) do names[i] = f.name end
    page:choice("Friend", names, math.min(pick, #friends), function(i) pick = i end)
    if W then
      page:status("Who they are", function() local f = friends[pick]; return f and W.about(f) or "-" end)
      page:status("Last time", function() local f = friends[pick]; local x = f and W.fit(f).log[1]; return x and x.text or "nothing yet" end)
      local texts = {}
      for i, w in ipairs(WANT) do texts[i] = w[1] end
      page:choice("What to do", texts, want, function(i) want = i end)
      page:help("Where you meet. The range and the track can be far away. What they like counts for more.")
    end
    page:action("Meet up", function() local f = chosen(); if f then goMeet(f) end end)
    page:help("They wait for eight minutes: with Map markers on at a cafe, a bar or a sight nearby, else at the road. On foot they walk with you, in your car they get in. Needs experimental spawning.")
    page:action("Talk on the phone", chat)
    page:help("Once a day for each friend. Good for the friendship and your nerves.")
    page:action("Send a present ($50)", present)
    page:action("Ask for money", lend)
    page:help("From 60 of 100: $200, from 80: $400, once a day; less while Economy balances the money. It costs a little friendship.")
    if W then
      page:action("Ask for a favour", function() local f = chosen(); if f then W.favour(f) end end)
      page:help("From 35 of 100, once in three game days. A mechanic repairs your car, a nurse patches you up, a barkeeper listens, a paralegal writes a letter, a cook cooks, a teacher calms you.")
      page:action("Ask them to work for you", function() local f = chosen(); if f then W.hire(f) end end)
      page:help("From 75 of 100. Needs the mod Crew. They are an employee then and no longer in this list.")
    end
    page:action("Delete the number", function() local f = chosen(); if f and not (meet and meet.f == f) then forget(f, "is out of your phone") end end)
  end
  cfg = page:settings({
    {id = "length", label = "How long you meet", section = "Settings", min = 1, max = 15, step = 1, default = 4, unit = "min"},
    {id = "calls", label = "They call about every", min = 0, max = 60, step = 5, default = 20, unit = "min", help = "0: they never call by themselves."},
    {id = "places", label = "Meet at real places", default = true, help = "Needs the part Map markers. Off, or none nearby: at the road."},
    {id = "asks", label = "They ask me for favours", default = true, help = "From the police station, a ride, a move, a little money. Ten real minutes for it. About every half hour at most."},
    {id = "content", label = "Small questions at a meeting", default = true, help = "Two at a real place. No answer costs nothing."},
    {id = "luck", label = "People give me their number", min = 10, max = 100, step = 10, default = 60, unit = "%"},
  }, function(id) if id == "calls" then nextCall = 0 end end)
  page:section("Keys")
  page:key("answer", "Yes, let's meet", nil, answer)
  page:help("A call shows its own keys (J and N, or yours under ME > View). This one is only for a second key.")
  page:key("know", "Get to know somebody", nil, know)
end
build()
-- In the phone's Contacts (Phone apps).
vh.on("contacts_ask", function()
  local list = {}
  for i, f in ipairs(friends) do
    if i <= 12 then
      local with = meet and meet.f == f
      list[i] = {id = f.name, name = f.name, sub = bond(f.v) .. ", " .. f.v // 1 .. " of 100", acts = {
        {act = "meet", text = "Meet up", why = meet and "You are meeting somebody already" or nil},
        {act = "chat", text = "Talk for a while", why = f.chat == day() and "You talked today already" or with and "They are on the way to you" or nil},
        {act = "present", text = "Send a present", right = "$50", confirm = "Send a present for $50?", why = f.gift == day() and "One present a day is enough" or nil},
        {act = "lend", text = "Ask for money", why = f.v < 60 and "They do not know you well enough" or f.lent == day() and "Tomorrow maybe" or nil}}}
    end
  end
  if #list > 0 then vh.emit("contacts", {from = ID, list = list}) end
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  for i, f in ipairs(friends) do
    if f.name == v.id then
      pick = i
      if v.act == "meet" then goMeet(f) elseif v.act == "chat" then chat() elseif v.act == "present" then present() elseif v.act == "lend" then lend() elseif v.act == "favour" and W then W.favour(f) end
      return
    end
  end
end)
