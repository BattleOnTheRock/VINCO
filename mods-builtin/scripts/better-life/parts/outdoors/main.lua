-- Camping: put up a tent far from the road, cook, sit by the fire, sleep, watch animals and move on in the morning. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), a part of Better Life, off until you switch it on. In testing: no camp has been seen in the game yet.
--   gear       three sets, bought once; every camp, rain and forgetting to pack wear them down
--   the place  on foot, in the open, at least 60 m from a road (vh.road_near: the points of the road network, not its edge) and from places
--              where people do business (Map markers, "place_find"); one camp at a time
--   the camp   up to eight things (S.things) set on the ground; the glow of the fire is a light of the game, drawn while you are near
--   nights     sleeping turns the clock on and tells "slept"; now and then somebody sneaks around the tent (switch)
--   fireside   talks by the fire, somebody on foot who asks for a seat, the first light: fireside.lua
--   a park     in an area whose name says park or preserve a ranger comes along
--   animals    whoever is around you and known by the name of the model: animals.lua. A list with place, hour, how often, and photo
--   hunting    seasons, a licence, rangers (switch, off): hunt.lua, course.lua. Without a shot: trail.lua. Camp sites, neighbours, a hike,
--              mosquitoes, fishing: site.lua. The phone: app.lua
-- Events: "slept", "fed", "calm", "offence", "bill", "hunt", "course_done"; hears "with" (company), "photo" (Photo mode), "place_found".

local ID = "outdoors"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local A = load(vh.read_file("animals.lua"), "=animals")()
local page, journal, cfg, build = nil, nil, {}, nil
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("outdoors: " .. string.format(...)) end
local function say(text) vh.notify("Camp: " .. text) end

local FIRE = {"prop_am_firepit_01a", "prop_am_firepit_03a", "prop_am_firepit_05a"}
-- price, how good an hour of sleep is, in rain, wear of one camp, and what stands there: right and ahead of you in metres
local GEAR = {
  {name = "Blanket and stove", price = 120, good = 0.7, rain = 0.4, wear = 14, things = {{FIRE, 0, 2.6}, {"prop_am_camping_stove_01a", 1.3, 2.0}}},
  {name = "Small tent and chair", price = 300, good = 0.95, rain = 0.85, wear = 9, things = {{"prop_am_camping_tent_s_01a", -2.4, 5.2}, {FIRE, 0, 2.6}, {"prop_am_camping_stove_01a", 1.3, 2.0}, {{"prop_am_chair_camping_01a", "prop_am_chair_camping_02a"}, 1.6, 3.6}}},
  {name = "The whole camp", price = 600, good = 1.1, rain = 1.0, wear = 6, things = {{"prop_am_camping_tent_l_01b", -3.0, 6.4}, {FIRE, 0, 2.6}, {"prop_am_camping_stove_01a", 1.3, 2.0}, {{"prop_am_chair_camping_01a", "prop_am_chair_camping_02a"}, 1.7, 3.6},
    {{"prop_am_chair_camping_02a", "prop_am_chair_camping_01a"}, -1.7, 3.2}, {"prop_am_ice_cooler_01a", 2.4, 2.6}, {"prop_am_lantern_01a", -0.9, 5.0}, {"prop_am_firewood_pile_01a", 2.6, 4.4}}},
}
local my = vh.store.get("my", {})                -- {gear, wear = 100 new .. 0 torn, food, nights}
my.wear, my.food, my.nights = tonumber(my.wear) or 100, tonumber(my.food) or 0, tonumber(my.nights) or 0
if not GEAR[my.gear] then my.gear = nil end
local seen = vh.store.get("seen", {})            -- [word] = {count, day, place, hour, photo = mark}
local camp                                       -- {at, set, fire, since, ...}: see pitch()
local company = {}                               -- [from] = {n, names, kind, at}
local shops, busy = {}, false
local restTill = 0                               -- until when you are in a short posture of ours away from the camp menu (coffee, a stretch, a seat on a hike)
local function save() vh.store.set("my", my) end
local hunt, course, trail, site          -- hunt.lua, course.lua, trail.lua, site.lua
local range                                      -- the nearest shooting range the map knows
local receipts                                    -- receipts.lua: an older save gives the money back, so what it paid for is asked about
local function raining() return (tonumber(n("MISC::GET_RAIN_LEVEL")) or 0) > 0.15 end
local function isNight() local h = S.hour() return h >= 21 or h < 5 end

vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then
  shops, range = {}, nil
  for _, s in ipairs(v.list) do if s.kind == "range" then range = range or s else shops[#shops + 1] = s end end
end end)
vh.on("with", function(_, v)
  if type(v) ~= "table" or type(v.from) ~= "string" or v.kind == "fare" then return end
  company[v.from] = (tonumber(v.n) or 0) > 0 and {n = v.n, names = type(v.names) == "table" and v.names or {}, kind = v.kind, at = vh.ticks()} or nil
end)
local function with()                            -- who is with you: how many, the first name, is there a dog
  local count, name, dog = 0, nil, false
  for _, c in pairs(company) do
    if vh.ticks() - c.at < 25000 then count = count + c.n; if c.kind == "pet" then dog = true else name = name or c.names[1] end end
  end
  return count, name, dog
end

-- ---------------------------------------------------------------------------------------------------- where a camp may stand
-- Why nothing of this part can begin now, in words (S.free says only no; "not now" stood here until 2026-12-26). nil: you are free.
local function held(capital)
  local me, why = S.me(), nil
  if not me or not S.alive(me) then why = "not while you are down"
  elseif vh.has("mission") and vh.mission() ~= false then why = "not during a mission"
  elseif (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) ~= 0 then why = "not while the police are after you"
  elseif vh.paused() then why = "not while the game is paused"
  elseif not S.free() then why = "not now" end
  return why and capital and (why:gsub("^%l", string.upper)) or why
end
local function where()                           -- nil: here; or the reason
  local me = S.me()
  if not my.gear then return "you have no gear yet" end
  if my.wear <= 0 then return "the gear is torn. Mend it or buy new" end
  local no = held()
  if no then return no end
  if S.car(me) then return "get out of the vehicle first" end
  if n("ENTITY::IS_ENTITY_IN_WATER", me) then return "not in the water" end
  if (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0 then return "not under a roof" end
  if site and site.storm() then return "not in this storm" end
  local p = S.pos(me)
  local road = vh.road_near(p)
  if site and site.at(p) then return road and S.far(road, p) < 12 and "that is the way in. A few steps further" or nil end      -- a camp site
  if road and S.far(road, p) < 60 then return string.format("too close to a road, %d m. It takes 60", math.floor(S.far(road, p))) end
  for _, s in ipairs(shops) do if S.far(s, p) < 120 then return "too close to the city: " .. tostring(s.name) end end
  return nil
end
local function park(at)
  local area = S.area(at)
  local low = area:lower()
  return (low:find("park", 1, true) or low:find("preserve", 1, true) or low:find("reserve", 1, true) or low:find("refuge", 1, true)) and area or nil
end

-- ---------------------------------------------------------------------------------------------------- the camp
local menu, F
local function strike(packed, text)              -- everything gone; left behind it costs gear
  local c = camp
  if not c then return end
  camp = nil
  if c.prompt then vh.note_close(c.prompt) end
  if c.panel then vh.note_close(c.panel) end
  if c.mark then vh.marker_remove(c.mark) end
  if c.flames then n("FIRE::STOP_FIRE_IN_RANGE", c.fireAt, 3.0) end
  if F then F.over(c) end
  if site then site.over(c) end
  if (c.sit or busy) and S.me() then S.still(S.me()) end      -- busy: you cook or sleep, and the timer that would get you up may never come
  for _, k in ipairs({"ranger", "thief"}) do if c[k] then S.leave(c[k], "over") end end
  if c.set then
    if packed then for _, e in ipairs(c.set) do if S.there(e) then vh.delete(e) end end end
    S.strike(c.set)
  end
  if not packed then my.wear = math.max(0, my.wear - 25) end
  save()
  log("struck, %s, gear %d", packed and "packed" or "left behind", my.wear)
  if text then say(text) end
  build()
end
local function light(on)
  camp.fire = on and vh.ticks() or nil
  if cfg.flames and on then camp.flames = true; n("FIRE::START_SCRIPT_FIRE", camp.fireAt, 1.0, 0, 1.0, 0)
  elseif camp.flames then camp.flames = nil; n("FIRE::STOP_FIRE_IN_RANGE", camp.fireAt, 3.0) end
end
local function pitch()
  if camp then return say("you have a camp already") end
  local no = where()
  if no then return say(no) end
  local me, g = S.me(), GEAR[my.gear]
  local p, h = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
  local list = {}
  for i, t in ipairs(g.things) do
    list[i] = {model = t[1], heading = h, at = {x = p.x + math.cos(h) * t[2] - math.sin(h) * t[3], y = p.y + math.sin(h) * t[2] + math.cos(h) * t[3], z = p.z - 0.9}}
    if t[1] == FIRE then list.fire = list[i].at end
  end
  camp = {at = {x = p.x, y = p.y, z = p.z}, h = h, fireAt = list.fire, since = vh.ticks(), park = park(p), building = true}
  local this = camp
  if camp.park and not site.permit() then say("this is " .. camp.park .. ". A ranger may come by") end
  vh.after(0, function()
    local set = S.things(list)
    if camp ~= this then                          -- struck while it went up
      for _, e in ipairs(set or {}) do if S.there(e) then vh.delete(e) end end
      return S.strike(set)
    end
    this.building = nil
    if not set or #set == 0 then this.set = set; log("nothing could be put up"); return strike(true, "nothing can be put up here. Is experimental spawning on?") end
    for _, e in ipairs(set) do n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e, true) end
    this.set = set
    my.wear = math.max(0, my.wear - g.wear)
    save()
    this.mark = vh.marker_add(this.at, "friendly")
    if not raining() then light(true) end
    this.prompt = vh.prompt{text = "At the camp", at = this.fireAt, radius = 3.5, on_use = function() menu() end}
    log("%s, %d of %d things, %s", g.name, #set, #list, S.area())
    say("your camp stands" .. (this.fire and ", the fire burns" or ". Too wet for a fire"))
    site.pitched(this)
    build()
  end)
  build()
end

-- ---------------------------------------------------------------------------------------------------- what you do there
local function near() return camp and not camp.building and S.me() and S.far(S.pos(S.me()), camp.at) < 12 end
local function threatened()
  for _, p in ipairs(vh.nearby_people(40, 24)) do if S.alive(p) and n("PED::IS_PED_IN_COMBAT", p, S.me()) then return true end end
  return false
end
local function cook()
  if not near() or busy then return end
  local game = hunt.portions() > 0
  if my.food <= 0 and not game then return say("nothing left to cook. Provisions are on the page") end
  if not camp.fire and raining() and my.gear < 3 then return say("too wet to cook") end
  local this, me = camp, S.me()
  busy = true
  S.pose(me, "squat")
  say("it takes a moment")
  vh.after(8000, function()
    busy = false
    local mine = S.me()
    if mine then S.still(mine) end
    if camp ~= this or not near() then return end
    local meat = hunt.eat()
    if not meat then my.food = math.max(0, my.food - 1) end
    save()
    vh.emit("fed", {food = meat and 0.7 or 0.55, drink = 0.2, what = meat})
    vh.emit("calm", {by = 0.1 + 0.05 * math.min(2, (with()))})
    say((meat and meat .. " in the pan, " or "") .. (camp.fire and "warm food from the fire" or "warm food from the stove"))
    build()
  end)
end
local function sit()
  if not near() then return end
  if camp.sit then camp.sit = nil return S.still(S.me()) end
  camp.sit = true
  S.pose(S.me(), "sit")
end
local STORIES = {"about the night the lights went out in the whole city", "about a fish that gets bigger every year", "about the first car, and the first dent", "about somebody who wanted to leave and never did",
  "about a storm that took the roof and left the cat", "about a job that was supposed to be easy", "about the sea, and what it brings back"}
local function story()
  if not near() then return end
  local count, name = with()
  if F.talk() then return end
  if count == 0 then return say("you tell the fire " .. STORIES[math.random(#STORIES)]) end
  if camp.told and vh.ticks() - camp.told < 300000 then return say("one story after the other") end
  camp.told = vh.ticks()
  vh.emit("calm", {by = 0.15})
  say((name or "Your dog") .. " listens: a story " .. STORIES[math.random(#STORIES)])
end
local function passTime(minutes)
  local before = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local want = (before + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") - want) % 1440
  if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
end
local thief
local function sleep()
  if not near() or busy then return end
  local me = S.me()
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 or threatened() then return say("not while somebody is after you") end
  if vh.has("mission") and vh.mission() ~= false then return say("not in a mission") end
  busy = true
  local this, g = camp, GEAR[my.gear]
  local hour = S.hour()
  local minutes = isNight() and ((6 - hour) % 24) * 60 or 120
  if minutes == 0 then minutes = 120 end
  local count, _, dog = with()
  local visit = isNight() and cfg.sneak ~= false and not this.watched and S.room() > 0 and math.random(100) <= (dog and 15 or 30)
  if visit then minutes = math.max(60, math.floor(minutes * (0.3 + math.random() * 0.4))) end
  if this.sit then this.sit = nil end
  S.pose(me, "sleep")
  vh.after(2500, function()
    vh.dim(1, 1500, "Sleeping at the camp ...")
    vh.wait(2500)
    if camp ~= this or not S.alive(S.me()) then vh.dim(0, 500); busy = false return end
    passTime(minutes)
    local wet = raining()
    local good = (wet and g.rain or g.good) + (count > 0 and 0.1 or 0)
    vh.emit("slept", {from = "outdoors", hours = minutes / 60 * good, good = good, place = wet and my.gear == 1 and "rain" or "camp"})      -- "rain": Needs knows what that does to you
    my.nights = my.nights + (minutes >= 180 and 1 or 0)
    save()
    log("slept %d minutes, good %.2f, visit %s", minutes, good, tostring(visit))
    vh.wait(1000)
    local mine = S.me()
    if mine then S.still(mine) end
    vh.dim(0, 1500)
    busy = false
    if visit then return thief(dog) end
    say(string.format("%d hours of sleep%s", math.floor(minutes / 60 + 0.5), wet and my.gear == 1 and ", wet to the bone" or ""))
    local friends = {}
    for _, c in pairs(company) do if c.kind == "friend" then for _, x in ipairs(c.names) do friends[#friends + 1] = x end end end
    if #friends > 0 and minutes >= 180 and not this.toldFriends then this.toldFriends = true; vh.emit("night_over", {names = friends, good = true, what = "we slept in a tent and nobody complained"}) end
    if minutes >= 180 then vh.wait(1500) if camp == this then F.morning(wet) end end
  end)
end
function menu()
  if not near() or camp.panel or busy then return end
  local options = {{id = "cook", text = "Cook something", right = my.food + hunt.portions() .. " left", why = my.food + hunt.portions() <= 0 and "Buy provisions on the page" or nil}, {id = "sit", text = camp.sit and "Get up" or "Sit by the fire"},
    {id = "story", text = (with()) > 0 and "Tell a story" or "Talk to the fire"}, {id = "sleep", text = isNight() and "Sleep until six" or "Lie down for two hours"}}
  if not camp.fire then options[#options + 1] = {id = "light", text = "Light the fire", why = raining() and "Not while it rains" or nil} end
  options[#options + 1] = {id = "pack", text = "Pack up"}
  options[#options + 1] = {id = "no", text = "Nothing"}
  camp.panel = vh.talk{name = "Camp", text = (camp.fire and "The fire crackles." or "The fire is out.") .. " What now?", options = options, seconds = 30, on_answer = function(id)
    if not camp then return end
    camp.panel = nil
    if id == "cook" then cook() elseif id == "sit" then sit() elseif id == "story" then story() elseif id == "sleep" then sleep()
    elseif id == "light" and not raining() then light(true) elseif id == "pack" then strike(true, "packed. Nothing is left behind") end
  end}
end

F = load(vh.read_file("fireside.lua"), "=fireside")()(vh, {S = S, n = n, camp = function() return camp end, with = with, near = near, say = say, log = log, food = function() return my.food end, rest = function(ms) restTill = vh.ticks() + ms end,
  eat = function() my.food = math.max(0, my.food - 1) save() build() end, cfg = function() return cfg end})

-- ---------------------------------------------------------------------------------------------------- hunting, tracks, sites
local economyAt = -1e9
vh.on("economy", function() economyAt = vh.ticks() end)
do
  local H = {S = S, n = n, A = A, cfg = function() return cfg end, say = say, log = log, held = held, camp = function() return camp end, near = near, park = park, shops = function() return shops end, range = function() return range end,
    seen = function() return seen end, saveSeen = function() vh.store.set("seen", seen) end, food = function() return my.food end, eat = function() my.food = math.max(0, my.food - 1) save() build() end,
    wear = function(by) my.wear = math.max(0, my.wear - by) save() build() end, rest = function(ms) restTill = vh.ticks() + ms end, receipts = function() return receipts end, busy = function() return busy or camp ~= nil and camp.panel ~= nil end,
    bill = function(what, sum, offence)          -- to Economy; without it from the wallet, as far as it goes
      if vh.ticks() - economyAt < 60000 then return vh.emit("bill", {from = "Rangers of Leonida", what = what, amount = sum, kind = "fine", offence = offence}) end
      local take = math.min(sum, math.floor(vh.cash() or 0))
      if take > 0 and vh.cash_take(take) then vh.emit("expense", {from = ID, what = what, sum = take, kind = "law"}) end
    end}
  local function file(name) return load(vh.read_file(name .. ".lua"), "=" .. name)()(vh, H) end
  hunt = file("hunt") H.hunt = hunt
  course = file("course") H.course = course
  trail = file("trail") H.trail = trail
  site = file("site") H.site = site
  H.app = file("app")
end

-- ---------------------------------------------------------------------------------------------------- who comes by
local function around(m) local a = math.random() * 2 * math.pi; return {x = camp.at.x + math.cos(a) * m, y = camp.at.y + math.sin(a) * m, z = camp.at.z} end
function thief(dog)                              -- somebody in the dark; called from a timer
  local this = camp
  if dog then
    this.barked = true
    say("the dog barks, and somebody runs off between the trees")
    log("a visitor, chased off by the dog")
    return
  end
  local q, why = S.person{model = S.passer() or "a_m_x_aa_camperrvpark_casual_mixed_mid_00", at = around(9), pose = "inspect", name = "Somebody", stay = 90000}
  if not q then return log("a visitor did not come: %s", tostring(why)) end
  if camp ~= this then return S.leave(q, "over") end
  this.thief = q
  log("a visitor at the tent")
  local answered
  this.panel = vh.talk{ped = q.ped, name = "Somebody at the tent", text = "Something rustles. Somebody goes through your things.", seconds = 25, options = {
    {id = "shout", text = "Hey! Get away from there"}, {id = "food", text = "Are you hungry? Take something", why = my.food <= 0 and "You have nothing left" or nil}, {id = "still", text = "Lie still and wait"}}, on_answer = function(id, why)
    if camp ~= this then return end
    answered, this.panel, this.thief = true, nil, nil
    if not id and why ~= "timeout" and why ~= "closed" then return S.leave(q, "over", "walk") end      -- a scene, or they are gone: no answer of yours
    if id == "shout" then S.leave(q, "over", "flee"); say("gone, faster than they came")
    elseif id == "food" then my.food = math.max(0, my.food - 1); S.leave(q, "over", "walk"); S.deed("shared_food", {points = 1, seen = "nobody"}); say("they thank you and walk off into the dark")
    else
      local sum = math.random(1, 4) * 10
      S.leave(q, "over", "walk")
      if vh.cash_take(sum) then say("they took $" .. sum); vh.emit("untaxed", {amount = -sum, what = "stolen"}); vh.emit("expense", {from = ID, what = "stolen from you", sum = sum, kind = "lost", free = true}) else say("there was nothing to take") end
    end
    save()
  end}
  if not this.panel and not answered then this.thief = nil; S.leave(q, "over") end
end
local function ranger()
  local this = camp
  if this.ranger or this.rangerDone or S.room() == 0 then return end
  this.rangerDone = true
  vh.after(0, function()
    local q, why = S.person{model = {"s_m_x_aa_parkranger_00", "s_f_x_aa_parkranger_00", "s_m_x_aa_wildernessranger_00"}, at = around(14), pose = "guard", name = "The ranger", stay = 240000}
    if not q then return log("no ranger: %s", tostring(why)) end
    if camp ~= this then return S.leave(q, "over") end
    this.ranger = q
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", q.ped, S.me(), {x = 0, y = 2.0, z = 0}, 1.2, -1, 1.5, true, false, false, false, false)
    log("the ranger comes")
    vh.wait(9000)
    if camp ~= this or q.over then return end
    if S.far(S.pos(S.me()), this.at) > 40 then S.leave(q, "over"); this.ranger = nil return end
    local permit = S.cost(tonumber(cfg.permit) or 40)
    this.panel = vh.talk{ped = q.ped, name = "The ranger", text = "Nice camp. This is " .. this.park:sub(1, 80) .. ", though. You need a permit for the night.", seconds = 60, options = {
      {id = "pay", text = "One night, please", right = "$" .. permit}, {id = "pack", text = "I'll pack up"}, {id = "no", text = "I am not moving"}}, on_answer = function(id, why)
      if camp ~= this then return end
      this.panel, this.ranger = nil, nil
      S.leave(q, "over", "walk")
      if not id and why ~= "timeout" and why ~= "closed" then return end      -- a scene, or the ranger is gone: you have refused nothing
      if id == "pay" then
        local ok, no = vh.cash_take(permit)
        if ok then vh.emit("expense", {from = ID, what = "a permit", sum = permit}); this.permit = true return say("the ranger wishes you a quiet night") end
        say("not paid: " .. tostring(no))
      end
      if id == "pay" or id == "pack" then this.leaveBy = vh.ticks() + 300000 return say("you have five minutes to pack up") end
      vh.emit("offence", {id = ID .. S.minute(), from = ID, what = "Camping without a permit", grade = 1, seen = "officer", evidence = 70, who = "you", fine = S.cost(120), area = S.area(), day = S.day()})
      this.leaveBy = vh.ticks() + 300000
      say("the ranger writes it down and gives you five minutes")
    end}
  end)
end

-- ---------------------------------------------------------------------------------------------------- animals
local count
local lastSeen = {}
local function note(a, photo)
  local e = seen[a[1]]
  local first = e == nil
  if first then e = {count = 0, day = S.day(), place = S.area(), hour = S.hour()}; seen[a[1]] = e end
  if photo then e.photo = math.max(tonumber(e.photo) or 0, photo)
  elseif not lastSeen[a[1]] or vh.ticks() - lastSeen[a[1]] > 300000 then
    lastSeen[a[1]] = vh.ticks()
    e.count, e.last, e.place, e.hour = (tonumber(e.count) or 0) + 1, S.day(), S.area(), S.hour()
  else return end
  vh.store.set("seen", seen)
  if first then
    log("first seen: %s", a[1])
    if cfg.tell ~= false then vh.notify("First seen: " .. a[2] .. ". " .. count() .. " of " .. #A.list) end
  end
end
function count() local c = 0; for _ in pairs(seen) do c = c + 1 end return c end
local function watch()
  if cfg.watch == false or not S.me() then return end
  local here = S.pos(S.me())
  for _, p in ipairs(vh.nearby_people(70, 48)) do
    if not n("PED::IS_PED_HUMAN", p) and S.alive(p) then
      local a = A.of(vh.model_name(vh.model_key(p) or 0))
      if a and S.far(S.pos(p), here) < 70 then note(a) trail.saw(p, a) end
    end
  end
end
vh.on("photo", function(_, v)
  if type(v) ~= "table" or v.what ~= "animal" then return end
  for _, a in ipairs(A.list) do if a[2] == v.name then trail.photo(v.mark) return note(a, tonumber(v.mark) or 1) end end
end)

-- ---------------------------------------------------------------------------------------------------- once a second
local wetSince, calmAt, watchAt, findAt = nil, 0, 0, -1e9
local function tick(now)
  local me = S.me()
  if not me then return end
  if now - watchAt > 6000 then watchAt = now; watch() end
  if (my.gear and not camp or cfg.hunt) and now - findAt > 60000 then findAt = now; vh.emit("place_find", {["for"] = ID, kinds = {"food", "shop", "bar", "gas", "hotel", "service", "snack", "range"}, from = 0, to = 200, most = 12}) end
  site.ask(now) hunt.tick(now) trail.tick(now) site.walk() site.neighbour() site.bites(now, raining())
  if not camp or camp.building then return end
  if vh.has("mission") and vh.mission() == true then return strike(true, "packed: you have something else to do") end
  local here, far = S.pos(me), 0
  far = S.far(here, camp.at)
  -- An arrest takes you away, and from the start that is "left standing" below: a quarter of the gear. With the setting the officers let
  -- you pack first, as a death does. Off unless you switch it on (the decision is yours, 2026-12-26).
  if cfg.arrest and vh.has("scene") and vh.scene() == "arrested" then return strike(true, "packed: the officers let you take your things") end
  if far > 150 then return strike(false, "you left it standing. Not everything was still there") end
  if not S.alive(me) then return strike(true) end
  if raining() then
    wetSince = wetSince or now
    if camp.fire and now - wetSince > 30000 then light(false); say("the rain has put the fire out"); my.wear = math.max(0, my.wear - 3); save() end
  else wetSince = nil end
  if camp.fire and now - camp.fire > 1200000 then light(false); say("the fire has burnt down") end
  if camp.sit and (far > 8 or S.car(me)) then camp.sit = nil end
  if camp.fire and far < 6 and not S.car(me) and now - calmAt > 60000 then
    calmAt = now
    vh.emit("calm", {by = 0.04 + 0.02 * math.min(3, (with()))})
  end
  if camp.park and not camp.permit and not camp.rangerDone and now - camp.since > 150000 and far < 25 and not busy and not camp.panel then ranger() end
  if not busy then F.hiker() end
  if camp.leaveBy and now > camp.leaveBy then
    my.wear = math.max(0, my.wear - 15)
    return strike(true, "the ranger had it cleared away. That was not good for the gear")
  end
end
local GLOW = 250                                 -- strength of the light
vh.on_frame(function()                           -- the glow of the fire
  local c = camp
  if not c or not c.fire or cfg.glow == false or not c.near then return end
  local t = vh.ticks() / 1000
  local f = 1 + 0.12 * math.sin(t * 9) + 0.08 * math.sin(t * 23)
  local power = GLOW * f                         -- measured at night on 2026-12-25: 3 is not to be seen, 300 is a fire, 30000 blinds
  if not vh.has("hold_lights") then return n("GRAPHICS::DRAW_LIGHT_WITH_RANGE", c.glow, 255, 140, 50, 7.0, power) end
  vh.hold_lights({{x = c.glow.x, y = c.glow.y, z = c.glow.z, r = 255, g = 140, b = 50, range = 7.0, intensity = power}}, 300)      -- also in the frames without a tick
end)

-- ---------------------------------------------------------------------------------------------------- the pages
local function buy(i)
  local g = GEAR[i]
  local sum = S.cost(g.price)
  local ok, no = vh.cash_take(sum)
  if not ok then return say("not bought: " .. tostring(no)) end
  vh.emit("expense", {from = ID, what = g.name, sum = sum})
  receipts.bought("gear", sum, g.name, {now = i, gear = my.gear, wear = my.wear})
  my.gear, my.wear = i, 100
  save()
  say(g.name .. " for $" .. sum)
  build()
end
receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  gear = {has = function(d) return my.gear ~= nil and my.gear == d.now end, undo = function(d)
    if camp then return false end                 -- it stands in it
    my.gear, my.wear = GEAR[d.gear] and d.gear or nil, tonumber(d.wear) or 0
    save(); build()
  end},
  course = {has = function() local m = hunt.my() return m.paid == true or m.course ~= nil end, undo = function() local m = hunt.my(); m.paid, m.theory, m.course = nil, nil, nil; hunt.save() end},
  food = {has = function() return my.food > 0 end, undo = function(d) my.food = math.max(0, my.food - (tonumber(d.meals) or 0)); save(); build() end},
})
page = vh.page("Outdoors")
journal = vh.page("Animals I have seen")
local priced                                     -- S.cost(1000) when the rows were written
build = function()
  priced = S.cost(1000)
  page:clear()
  page:section("Camp")
  page:status("Your camp", function() if camp then return camp.building and "going up" or camp.fire and "stands, the fire burns" or "stands, no fire" end return where() or "this is a good place" end)
  page:status("Your gear", function() return my.gear and string.format("%s, %d %%", GEAR[my.gear].name, my.wear) or "none" end)
  page:status("Provisions", function() return my.food == 1 and "1 meal" or my.food .. " meals" end)
  page:status("Nights outside", function() return tostring(my.nights) end)
  if camp then
    page:action("What to do at the camp", function() if near() then menu() else say("go back to the camp first") end end)
    page:action("Pack up", function() strike(true, "packed. Nothing is left behind") end)
    page:help("Everything goes back into the bag. Left standing, a quarter of the gear is gone.")
  else
    page:action("Put up the camp here", pitch)
    page:help("On foot, 60 m from any road and away from shops. Look where the tent should stand: it goes up a few metres ahead.")
  end
  page:section("Shop")
  for i, g in ipairs(GEAR) do
    if my.gear ~= i or my.wear < 100 then page:action("Buy: " .. g.name .. ", $" .. S.cost(g.price), function() buy(i) end) end
  end
  if my.gear and my.wear < 90 then
    page:action("Mend the gear", function()
      local sum = S.cost(math.max(5, math.ceil(GEAR[my.gear].price * (100 - my.wear) / 250)))
      local ok, no = vh.cash_take(sum)
      if not ok then return say("not mended: " .. tostring(no)) end
      vh.emit("expense", {from = ID, what = "mending the gear", sum = sum})
      receipts.bought("gear", sum, "Mending the gear", {now = my.gear, gear = my.gear, wear = my.wear})
      my.wear = 100; save(); say("as good as new for $" .. sum); build()
    end)
  end
  page:action("Provisions for three meals, $" .. S.cost(24), function()
    if my.food >= 9 then return say("the bag is full") end
    local ok, no = vh.cash_take(S.cost(24))
    if not ok then return say("not bought: " .. tostring(no)) end
    vh.emit("expense", {from = ID, what = "provisions", sum = S.cost(24), kind = "food"})
    receipts.bought("food", S.cost(24), "Provisions", {meals = 3})
    my.food = my.food + 3; save(); build()
  end)
  page:link("Animals I have seen", journal)
  cfg = page:settings({
    {id = "sneak", label = "Somebody may sneak around at night", section = "Settings", default = true, help = "Sometimes, only while you sleep at a camp at night. Nobody is violent. A dog chases them off."},
    {id = "hiker", label = "Somebody may ask for a seat at the fire", default = true, help = "In testing. Once a camp at most, while the fire burns and you are there. You can say no."},
    {id = "watch", label = "Keep a list of animals", default = true, help = "Wild animals within 70 m of you, camp or not."},
    {id = "neighbours", label = "Neighbours at a camp site", default = true, help = "In testing. Somebody at the next tent in the evening. They wait until you say hello."},
    {id = "bites", label = "Mosquitoes", default = true, help = "By water in the evening, when no fire burns. They only cost nerves (Needs)."},
    {id = "hunt", label = "Hunting has rules", default = false, help = "In testing. Seasons, a number a day, protected animals, a licence (class J of Gun permits, or the course of the rangers) and two rangers who remember you. Off: nobody asks you for anything. A kill that is not clearly yours is never held against you."},
    {id = "tell", label = "Say when an animal is new", default = true},
    {id = "glow", label = "The fire lights the camp", default = true},
    {id = "arrest", label = "An arrest packs the camp", default = false, help = "In testing. Off, as ever: the camp stays where it is when you are taken away, and that costs a quarter of the gear. On: it is packed, as when you die."},
    {id = "fee", label = "Fee at a camp site", min = 6, max = 90, step = 6, default = 18, unit = "$", help = "In testing. For one night, into the box at the post. The price level of Economy still counts on top."},
    {id = "permit", label = "Permit of the ranger for a night", min = 10, max = 200, step = 10, default = 40, unit = "$", help = "In testing. What a ranger asks for a night in a park."},
    {id = "flames", label = "Real flames (in testing)", default = false, help = "A real fire of the game. It can spread and burn you. Untried."},
  }, function() if camp and camp.flames and not cfg.flames then camp.flames = nil; n("FIRE::STOP_FIRE_IN_RANGE", camp.fireAt, 3.0) end end)
  page:info("In testing: no camp has been put up in the game yet. Tracks, the hike, hunting and the logbook are in the app Outdoors on the phone.")
  journal:clear()
  journal:status("Kinds seen", function() return count() .. " of " .. #A.list end)
  journal:section("Seen")
  local some
  for _, a in ipairs(A.list) do
    if seen[a[1]] then
      some = true
      journal:status(a[2], function()
        local e = seen[a[1]]
        if not e then return "-" end
        return string.format("%d times, last in %s at %02d:00%s", tonumber(e.count) or 0, tostring(e.place), tonumber(e.hour) or 0, e.photo and ", photo " .. e.photo .. " of 5" or "")
      end)
    end
  end
  if not some then journal:info("None yet. Wild animals within 70 m of you are written down by themselves.") end
  journal:section("Still missing")
  for _, a in ipairs(A.list) do if not seen[a[1]] then journal:info(string.format("%s: %s, best from %02d:00 to %02d:00", a[2], a[3], a[4], a[5])) end end
end
build()
-- Economy says what life costs, and that changes: a price on a row is written anew then, or the row says one sum and takes another
vh.every(1000, function() if S.cost(1000) ~= priced then build() end end)
vh.every(1000, function()
  tick(vh.ticks())
  if camp and S.me() then
    camp.near = S.far(S.pos(S.me()), camp.at) < 60
    camp.glow = camp.glow or {x = camp.fireAt.x, y = camp.fireAt.y, z = camp.fireAt.z + 0.7}
  end
end)
local shown = count()
vh.every(30000, function() if count() ~= shown then shown = count(); build() end end)
vh.on("day_ask", function() if camp then vh.emit("day_line", {from = "Outdoors", text = "you woke up at the camp"}) end end)
vh.every(200, function() hunt.shot() course.shot(vh.ticks()) end)
local function letGo() hunt.forget() course.stop() trail.over() site.stopHike() end
vh.on("player_spawned", function() if camp then strike(true) end busy, restTill = false, 0 letGo() end)
local function taken() if cfg.arrest and camp and not camp.building then strike(true, "packed: the officers let you take your things") end end      -- you gave up, or a cell door closes
vh.on("own_arrest", taken)
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then taken() end end)
-- Off: the dark goes, the camp is packed, and you get up. Until 2026-12-26 a part that went off while you cooked, slept, drank your coffee or
-- sat down on a hike left you in that posture: the timer that ends it went with the part.
vh.on_stop(function()
  if busy then vh.dim(0, 300) end
  local me = S.me()
  if me and (busy or vh.ticks() < restTill) then S.still(me) end
  strike(true) letGo()
end)
