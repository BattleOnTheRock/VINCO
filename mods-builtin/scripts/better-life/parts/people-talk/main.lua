-- People answer: passers-by say something that fits what happens to them or what they see of you. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- In testing. Only the game's own voices (vh.say); when a person has no recorded line for it, the same thing stands as a
-- short text beside them. Which lines the voices really have is learned as you play: a line that stayed silent eight times
-- without ever being heard is not asked for again.
--   at once   you run into them, aim at them, hold them up from close by, save them from an attacker, honk (a key of its own)
--   remarks   you are hurt, wanted, drive a fast car; it rains, it is deep in the night; they know you from before
--   more      what this part of town thinks of you (event "area_name"), the city news ("headlines"), your dog ("with"), new clothes,
--             a mask, a car in pieces
--   back      two keys of yours: a friendly or a cheeky word back, for eight seconds after they said something; they answer that.
--             Or a panel with five ways to say it, and one more round (tones.lua)
--   memory    who you bumped into, threatened, saved or talked to (talk menu, event "talked") remembers it for a while
--   deeds     a look at you (glance.lua), and hands up or running when you aim at them (cower.lua). In testing
-- Rare on purpose: a pause after each line, one person says something every minute and a half at most, never in a mission, in
-- the menu, in a pause or a fight. Nobody is made to do anything they would not do; for a remark they turn to you, if they
-- are not busy. In a quiet street that is about fourteen calls of the game a second.
-- Event for other mods: "person_said" {what, voice, mood, who}. From others: "talked" {what, mood, who}, "wounds" {bleed}.
-- With the part Conversations on, its lines are the written ones (event "talk_say"): it knows who they are.

local cfg = {often = 50, pause = 40, text = true}  -- filled below
local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end

-- For each situation: the lines to try, the best first (the last one is proven, where one fits), and what is written instead.
-- lift: what it does to the person's opinion of you.
local SAY = {
  bumped = {lines = {"bumped", "provoke_bumped_into", "insult"}, text = {"Watch it!", "Hey, eyes open!", "Do you mind?"}, lift = -1, now = true},
  aimed = {lines = {"beg", "scared_loud", "scared"}, text = {"Whoa, easy! Put that away!", "Please, don't!", "I don't want any trouble!"}, lift = -3, now = true},
  held = {lines = {"scared_loud", "beg", "shop_scared"}, text = {"Take what you want, just don't shoot!", "Okay, okay! I'm not moving!"}, lift = -1, now = true},
  saved = {lines = {"thanks"}, text = {"You saved me. Thank you!", "I owe you one!"}, lift = 4, now = true},
  honk = {lines = {"dodge", "out_of_my_way", "insult"}, text = {"Yes, yes, I heard you!", "Learn to drive!"}, lift = -1, now = true},
  hurt = {lines = {"shocked", "shocked_loud"}, text = {"You are bleeding! You need a doctor", "Are you all right? You look terrible"}},
  wanted = {lines = {"call_police", "scared", "shocked"}, text = {"They are looking for you!", "I didn't see anything. Really"}},
  car = {lines = {"nice_car", "nice_car_shout", "agree"}, text = {"Now that is a car!", "What did you pay for that one?"}},
  rain = {lines = {"curse"}, text = {"And I left the umbrella at home", "Lovely weather, isn't it?"}},
  night = {lines = {"greet_evening"}, text = {"Late, isn't it?", "Nobody sleeps in this city"}},
  friend = {lines = {"greet_friendly"}, text = {"Hey, good to see you again!"}, turn = true},
  foe = {lines = {"insult"}, text = {"You again. Stay away from me", "I haven't forgotten you"}, turn = true},
  admired = {lines = {"greet_friendly"}, text = {"Hey, you're the one who helps people around here!", "Good to have you around"}, turn = true, seldom = true},
  shunned = {lines = {"scared", "insult"}, text = {"That's the one. Don't look, just keep walking", "We know what you did here"}, seldom = true},
  news = {lines = {}, text = {}, seldom = true},   -- no voice can know the news: always written, with a line of City news
  dog = {lines = {}, text = {"What a good dog! Can I pet it?", "It doesn't bite, does it?"}, turn = true, seldom = true},
  clothes = {lines = {}, text = {"New clothes? They suit you", "Did you lose a bet?"}, seldom = true},
  masked = {lines = {"scared"}, text = {"Why the mask? Should I be worried?"}, seldom = true},
  wreck = {lines = {"shocked"}, text = {"Does that thing still drive?"}, seldom = true},
  bloody = {lines = {"shocked", "scared"}, text = {"Is that blood? Is that YOUR blood?"}, seldom = true},
  tipsy = {lines = {}, text = {"You've had a few, haven't you?"}, turn = true, seldom = true},
  filthy = {lines = {}, text = {"Did you sleep in a bin?"}, seldom = true},
  -- what they say to your word back
  kindly = {lines = {"thanks", "agree"}, text = {"You're nice. That's rare around here"}, lift = 1, now = true, back = true},
  cheeky = {lines = {"insult"}, text = {"Very funny. Keep walking"}, lift = -1, now = true, back = true},
}

-- ---------------------------------------------------------------------------------------------------- what they think of you
local minds, order = {}, {}                        -- by tostring(person): {mood = -4..4, at = last word, since = last change}
local function mind(p)
  local id = type(p) == "string" and p or tostring(p)
  local m = minds[id]
  if not m then
    m = {mood = 0, at = -999999, since = vh.ticks()}
    minds[id] = m
    order[#order + 1] = id
    if #order > 64 then minds[table.remove(order, 1)] = nil end
  end
  return m
end
local function lift(m, by)
  if not by or by == 0 then return end
  m.mood, m.since = math.max(-4, math.min(4, m.mood + by)), vh.ticks()
end
vh.on("talked", function(_, v)                     -- the talk menu keeps its own count and tells it
  if type(v) ~= "table" or type(v.who) ~= "string" or type(v.mood) ~= "number" then return end
  local m = mind(v.who)
  m.mood, m.since, m.at = math.max(-4, math.min(4, math.floor(v.mood))), vh.ticks(), vh.ticks()
end)

-- ---------------------------------------------------------------------------------------------------- what they know of you
local town = {value = 50, known = false, at = -999999}      -- how this part of town sees you, 0 to 100, 50 is a stranger (Street life)
local papers = {list = {}, at = -999999, next = 0} -- what City news writes
local pet, worn = 0, {at = -999999, changed = -999999}
vh.on("area_name", function(_, v) if type(v) == "table" and tonumber(v.value) then town.value, town.known, town.at = tonumber(v.value), v.known ~= false, vh.ticks() end end)
local function townSays()                          -- the borders are those of Street life's own titles: respected from 65, feared from 20 down
  if vh.ticks() - town.at > 60000 or not town.known then return nil end
  return town.value >= 65 and "admired" or town.value <= 25 and "shunned" or nil
end
vh.on("headlines", function(_, v) if type(v) == "table" and type(v.list) == "table" then papers.list, papers.at = v.list, vh.ticks() end end)
vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" then pet = tonumber(v.n) or 0 end end)
local taken = {}                                   -- people in a scene of another mod: they have something else to say
vh.on("person_held", function(_, v) if type(v) == "table" and type(v.who) == "string" then taken[v.who] = v.on == true and vh.ticks() or nil end end)
local body = {at = -999999}                        -- Needs: how you look, 0 to 100
vh.on("body", function(_, v) if type(v) == "table" then body = {blood = tonumber(v.blood) or 0, look = tonumber(v.look) or 100, drunk = tonumber(v.drunk) or 0, at = vh.ticks()} end end)
local function headline()                          -- the next one, or nil: old news is no news
  if #papers.list == 0 or vh.ticks() - papers.at > 180000 then return nil end
  for i = 0, #papers.list - 1 do                   -- a story about you is no small talk while they do not know that it is you
    local h = papers.list[(papers.next + i) % #papers.list + 1]
    if type(h) == "table" and type(h.text) == "string" and h.text ~= "" and ((tonumber(h.side) or 0) == 0 or (tonumber(h.step) or 0) >= 2) then
      papers.next = papers.next + i
      return h.text, (tonumber(h.side) or 0) ~= 0
    end
  end
end
SAY.news.text = function()
  local text, you = headline()
  papers.next = papers.next + 1
  if you then return {(vh.translate and vh.translate(text) or text) .. ". " .. (vh.translate and vh.translate("Wait, that was you?") or "Wait, that was you?")} end
  return {(vh.translate and vh.translate("Did you see the news?") or "Did you see the news?") .. " " .. (text and (vh.translate and vh.translate(text) or text) or "")}
end
local function wardrobe()                          -- looked at every ten seconds: other clothes than the last time?
  local o = vh.outfit and vh.outfit(me())
  if type(o) ~= "table" then return end
  local list, sign = vh.wears and vh.wears(me()), nil
  if type(list) == "table" then
    local t = {}
    for i, w in ipairs(list) do t[i] = tostring(type(w) == "table" and (w.id or w.hash or w.name or w.key) or w) end
    sign = #t > 0 and table.concat(t, ",") or nil
  end
  if sign and worn.sign and sign ~= worn.sign then worn.changed = vh.ticks() end
  worn.sign, worn.mask, worn.uniform = sign or worn.sign, o.mask and not o.uniform, o.uniform ~= nil
end

-- ---------------------------------------------------------------------------------------------------- saying it
local heard = vh.store.get("heard", {})            -- line -> {times heard, times silent}
local stats = {voice = 0, text = 0, last = "nothing yet"}
local nextWord, busy, turned, panel = 0, false, {}, nil
local function knows(line)
  local h = heard[line]
  return not (h and h[1] == 0 and h[2] >= 8)
end
local heardNew = false                             -- counted, not yet in the store: written every ten seconds and when the part stops,
local function count(line, i)                      -- not once for every line somebody tries to say
  local h = heard[line] or {0, 0}
  h[i] = math.min(999, h[i] + 1)
  heard[line] = h
  heardNew = true
end
local function keepHeard() if heardNew then heardNew = false; vh.store.set("heard", heard) end end
local function back(p)                             -- turned to you, now on their way again
  local is, how = nil, nil
  if alive(p) and vh.story_person then is, how = vh.story_person(p) end
  if is and how == "now" then return end           -- the game wants something of them by now: what it told them stays
  if alive(p) then n("TASK::CLEAR_PED_TASKS", p, false, false); n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
end
local function turn(p, ms)
  if #turned > 0 or n("PED::IS_PED_USING_ANY_SCENARIO", p, false) then return false end    -- sits, leans, phones: let them
  turned[1] = p
  ms = ms or 2500
  n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, me(), ms, 0.0, 0.0, 0.0)
  vh.after(ms + 500, function() if turned[1] == p then turned = {}; back(p) end end)
  return true
end
local open                                         -- you can still answer: {p, what, till}
local tones                                        -- your word back (tones.lua)
local function done(p, what, how, line)
  busy = false
  open = not SAY[what].back and {p = p, what = what, till = vh.ticks() + 8000} or nil
  stats[how] = stats[how] + 1
  stats.last = what .. (line and ", " .. line or ", written")
  vh.emit("person_said", {what = what, voice = line or nil, mood = mind(p).mood, who = tostring(p)})
  if open and cfg.offer and not panel and what ~= "aimed" and what ~= "held" and n("PED::IS_PED_ON_FOOT", me()) then tones.ask(open); open = nil end
end
local function write(p, what)
  if cfg.text and alive(p) and vh.better and vh.better.running("conversations") then
    vh.emit("talk_say", {who = tostring(p), moment = what})
  elseif cfg.text and not panel and alive(p) and vh.has("talk") then
    local list = SAY[what].text
    if type(list) == "function" then list = list() end
    panel = vh.talk{ped = p, name = "Passer-by", text = list[math.random(#list)], seconds = 3.5, on_answer = function() panel = nil end}
    local mine = panel
    vh.after(6000, function() if mine and panel == mine then vh.note_close(mine); panel = nil end end)   -- one that had to wait is old news
  end
  done(p, what, "text")
end
local function try(p, what, i, asked)
  local s = SAY[what]
  while s.lines[i] and not knows(s.lines[i]) do i = i + 1 end
  local line = s.lines[i]
  if not line or asked >= 2 or not alive(p) then return write(p, what) end
  if not vh.say(p, line) then count(line, 2); return try(p, what, i + 1, asked + 1) end
  if not vh.has("speaking") then return done(p, what, "voice", line) end
  vh.after(600, function()
    if alive(p) and vh.speaking(p) then count(line, 1); return done(p, what, "voice", line) end
    count(line, 2)
    try(p, what, i + 1, asked + 1)
  end)
end
-- The game's IS_PED_ON_FOOT also says no of somebody who only means to get into a car (2026-12-22): they can speak like anybody else.
local function afoot(p)
  return n("PED::IS_PED_ON_FOOT", p) or not (n("PED::IS_PED_SITTING_IN_ANY_VEHICLE", p) or n("PED::IS_PED_SWIMMING", p) or n("PED::IS_PED_CLIMBING", p))
end
-- Somebody who can say something: on foot, not one of the story's people (held by a script, or made for it), not fighting you.
local function fits(p)
  local held = taken[tostring(p)]
  return not (held and vh.ticks() - held < 60000) and alive(p) and n("PED::IS_PED_HUMAN", p) and afoot(p) and not n("PED::IS_PED_IN_COMBAT", p, me())
    and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and not (vh.story_person and vh.story_person(p))
end
local function utter(p, what, now)
  local s, m = SAY[what], mind(p)
  if busy or not s.back and (not cfg["on_" .. what] or now - m.at < (s.now and 12000 or 90000)) or not fits(p) then return false end
  if vh.has("speaking") and vh.speaking(p) then m.at = now; return false end   -- the game has them say something already
  busy, m.at = true, now
  nextWord = now + (s.now and 4000 or math.floor(cfg.pause * 1000 * (0.7 + math.random() * 0.6)))
  lift(m, s.lift)
  if s.turn then turn(p) end
  vh.log("people-talk: " .. what)
  try(p, what, 1, 0)
  return true
end

-- ---------------------------------------------------------------------------------------------------- what happens
local menuOpen, bleeding, bleedAt = false, 0, -99999
vh.on("menu_opened", function() menuOpen = true end)
vh.on("menu_closed", function() menuOpen = false end)
vh.on("wounds", function(_, v) if type(v) == "table" then bleeding, bleedAt = tonumber(v.bleed) or 0, vh.ticks() end end)
local people, peopleAt = {}, -99999                -- those near you, asked for once a second
local aimAt, aimSince, aimSaid = nil, 0, false
local attacks, pair = {}, 0                        -- attacker -> {victim, at}
local saidAttack, nextRemark = {}, 0
local riding = false                               -- at the wheel or beside it, at the last look

local function aimed(now)
  local p = vh.aimed_entity()
  if not p or not n("ENTITY::IS_ENTITY_A_PED", p) then aimAt = nil; return end
  if aimAt ~= p then aimAt, aimSince, aimSaid = p, now, false end
  if now - aimSince < 400 then return end          -- a look over the sights is not a threat
  if not aimSaid then aimSaid = true; if dist(pos(p), pos(me())) < 20 then return utter(p, "aimed", now) end return end
  if now - aimSince > 2500 and now - mind(p).at > 3000 and now - (mind(p).held or -999999) > 60000 and dist(pos(p), pos(me())) < 4 then
    mind(p).held, mind(p).at = now, -999999
    return utter(p, "held", now)
  end
end
-- Who attacks whom: one pair of the nearest five at a time. When the attacker goes down by your hand, the other one thanks you.
local function rescue(now)
  local k = math.min(#people, 5)
  if k >= 2 then
    pair = (pair + 1) % (k * (k - 1))
    local a, b = people[pair // (k - 1) + 1], nil
    b = people[(pair // (k - 1) + 1 + pair % (k - 1)) % k + 1]
    if n("PED::IS_PED_IN_COMBAT", a, b) then attacks[tostring(a)] = {by = a, on = b, at = now} end
  end
  for id, x in pairs(attacks) do
    if now - x.at > 30000 or not n("ENTITY::DOES_ENTITY_EXIST", x.by) then attacks[id] = nil
    elseif (n("ENTITY::IS_ENTITY_DEAD", x.by) or n("PED::IS_PED_RAGDOLL", x.by)) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", x.by, me(), true, false) then
      attacks[id] = nil
      mind(x.on).at = -999999
      return utter(x.on, "saved", now)
    end                                            -- all of them: they are few, and pairs() begins with the same one each time
  end
end
local function bumped(p, now)
  if n("ENTITY::GET_ENTITY_SPEED", p) < 1.5 then return end
  for i = 1, math.min(2, #people) do
    if n("ENTITY::IS_ENTITY_TOUCHING_ENTITY", people[i], p) then return utter(people[i], "bumped", now) end
  end
end
local lastOf, nextLook = {}, 0
local function more(car, now)                      -- the things that are true all the time: one of them, each only every four minutes
  local can = {}
  local function maybe(what, yes) if yes and cfg["on_" .. what] and now - (lastOf[what] or -999999) > 240000 then can[#can + 1] = what end end
  if car then maybe("wreck", (function() local h = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car) return type(h) == "number" and h > 0 and h < 0.55 end)())
  else
    if now - body.at < 8000 then maybe("bloody", body.blood >= 40) maybe("tipsy", body.drunk >= 30) maybe("filthy", body.blood < 40 and body.look < 35) end
    maybe("dog", pet > 0) maybe("masked", worn.mask) maybe("clothes", not worn.mask and now - worn.changed < 600000)
    maybe("news", headline() ~= nil and (cfg.text == true))
    local says = townSays()
    if says then maybe(says, true) end
  end
  return can[1] and can[math.random(#can)] or nil
end
local function also(q, car, now)
  local what = more(car, now)
  if what and utter(q, what, now) then lastOf[what] = now return true end
end
local scene                                        -- the last bad thing you did where somebody could see it: {x, y, z, till}
vh.on("deed", function(_, v)
  if type(v) ~= "table" or (tonumber(v.points) or 0) > -2 or v.seen ~= "witness" and v.seen ~= "officer" then return end
  local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and tonumber(v.at.z) and v.at or me() and pos(me())
  if at then scene = {x = at.x, y = at.y, z = at.z, till = vh.ticks() + 60000} end
end)
local function shaken(q, now)                      -- a minute after that, or after what you did to them, nobody talks to you about the weather
  if scene and now < scene.till and dist(pos(q), scene) < 40 then return true end
  return mind(q).mood < 0 and now - mind(q).since <= 60000
end
local function remark(p, now)                      -- what the nearest one could say about you: the first that is true
  local q = people[1]
  if not q or math.random(100) > cfg.often then return end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  local calm = not shaken(q, now)
  if car and car ~= 0 then
    if not calm then return end
    if n("ENTITY::GET_ENTITY_SPEED", car) < 3 and n("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", car) > cfg.fast and utter(q, "car", now) then return end
    if n("ENTITY::GET_ENTITY_SPEED", car) < 3 then also(q, car, now) end
    return
  end
  local mood = mind(q).mood
  if mood ~= 0 and now - mind(q).since > 60000 and (calm or mood < 0) then return utter(q, mood > 0 and "friend" or "foe", now) end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 1 then return utter(q, "wanted", now) end
  local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
  if now - bleedAt < 8000 and bleeding > 0 or most > 0 and n("ENTITY::GET_ENTITY_HEALTH", p) < most * 0.4 then return calm and utter(q, "hurt", now) end
  if not calm then return end
  if n("MISC::GET_RAIN_LEVEL") > 0.35 then return utter(q, "rain", now) end
  local hour = n("CLOCK::GET_CLOCK_HOURS")
  if hour >= 1 and hour < 5 and utter(q, "night", now) then return end
  also(q, nil, now)
end
local function quiet()                             -- nobody says anything now
  return menuOpen or busy or vh.has("paused") and vh.paused() or vh.has("mission") and vh.mission() == true
end
vh.every(400, function()
  if quiet() then return end
  local now, p = vh.ticks(), me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return end
  if now - peopleAt > 1000 then people, peopleAt = vh.nearby_people(9, 6), now end
  if cfg.on_saved then rescue(now) end
  if now < nextWord then
    if aimAt and vh.aimed_entity() ~= aimAt then aimAt = nil end
    if not aimAt then return end
  end
  aimed(now)
  if busy or now < nextWord or #people == 0 then return end
  local foot = n("PED::IS_PED_ON_FOOT", p)
  riding = not foot
  if foot and cfg.on_bumped then bumped(p, now) end
  if busy or now < nextRemark then return end
  nextRemark = now + 5000
  remark(p, now)
end)
local function honk()
  local p, now = me(), vh.ticks()
  if quiet() or now < nextWord or not p or n("PED::IS_PED_ON_FOOT", p) then return end
  for _, q in ipairs(vh.nearby_people(12, 4)) do if utter(q, "honk", now) then return end end
end
local function answer(what)                        -- your word back
  local o, now = open, vh.ticks()
  if vh.has("mission") and vh.mission() == true then return vh.notify("Not in a mission") end
  if quiet() or not o or now > o.till or not fits(o.p) or dist(pos(o.p), pos(me())) > 9 then
    return vh.notify("Nobody has said anything to you just now")
  end
  open = nil
  if panel then vh.note_close(panel); panel = nil end
  local m = mind(o.p)
  local mood = m.mood
  m.at = -999999
  if vh.speaking and vh.speaking(o.p) and vh.hush then vh.hush(o.p) end      -- their line is over when you speak
  if vh.say then vh.say(me(), what == "kindly" and "thanks" or "insult") end
  vh.log("people-talk: you answer " .. what .. " to " .. o.what)
  vh.after(1400, function()
    if not alive(o.p) then return end
    if utter(o.p, what, vh.ticks()) and what == "cheeky" and mood > 0 then m.mood = mood end      -- a friend takes a joke
    vh.emit("talked", {what = what, mood = m.mood, who = tostring(o.p)})
  end)
end
tones = load(vh.read_file("tones.lua"), "=tones")()({vh = vh, town = townSays, headline = headline, tr = function(t) return vh.translate and vh.translate(t) or t end,
  runs = function(part) return vh.better ~= nil and vh.better.running(part) == true end,
  fits = function(p) return fits(p) and dist(pos(p), pos(me())) < 12 end, mood = function(p) return mind(p).mood end, lift = function(p, by) lift(mind(p), by) mind(p).at = vh.ticks() end,
  voice = function(p, line) if line and vh.has("say") and knows(line) and alive(p) then vh.say(p, line) end end,
  mine = function(p, line)                         -- their line is over when you speak
    if vh.has("speaking") and vh.has("hush") and vh.speaking(p) then vh.hush(p) end
    if vh.has("say") then vh.say(me(), line) end
  end})
-- What they do and not only say: a look at you (glance.lua), and their hands or their heels when you aim at them (cower.lua).
local EMPTY = {[0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}      -- the empty hand has two names
local function armed(p) local w = vh.weapon(p) return type(w) == "number" and w ~= 0 and not EMPTY[w & 0xFFFFFFFF] end
local function story() return vh.has("mission") and vh.mission() == true end
local function paused() return menuOpen or vh.has("paused") and vh.paused() end
local glance = load(vh.read_file("glance.lua"), "=glance")()({n = n, me = me, pos = pos, dist = dist, armed = armed, fits = function(p) return fits(p) end, turn = function(p, ms) return turn(p, ms) end,
  on = function() return cfg.glance == true end, quiet = function() return quiet() end, people = function() return people end, dressed = function() return worn.mask or worn.uniform or false end})
local cower = load(vh.read_file("cower.lua"), "=cower")()({vh = vh, n = n, me = me, pos = pos, dist = dist, alive = alive, armed = armed, fits = function(p) return fits(p) end, mind = function(p) return mind(p) end, back = function(p) back(p) end, story = story, paused = paused,
  on = function() return cfg.cower == true end, taken = function(p) local held = taken[tostring(p)] return held and vh.ticks() - held < 60000 end,
  voice = function(p, line) if vh.has("say") and knows(line) and not (vh.has("speaking") and vh.speaking(p)) then vh.say(p, line) end end})
vh.every(1500, function() glance.tick(vh.ticks()) end)
vh.every(300, function() cower.tick(vh.ticks()) end)
local function words()                             -- the panel with the five ways to answer
  local o = open
  if vh.has("mission") and vh.mission() == true then return vh.notify("Not in a mission") end
  if quiet() or not o or vh.ticks() > o.till or not fits(o.p) or dist(pos(o.p), pos(me())) > 9 then return vh.notify("Nobody has said anything to you just now") end
  open = nil
  if panel then vh.note_close(panel); panel = nil end
  if not tones.ask(o) then vh.notify("Too many questions wait") end
end
-- The game's own horn (in testing): its control is asked ten times a second while you sit at the wheel. The key below stays the second way.
local HORN, hornDown = vh.joaat and vh.joaat("INPUT_VEH_HORN"), false
vh.every(100, function()
  if not HORN or not cfg.horn_own or not cfg.on_honk or #people == 0 or quiet() then return end
  if not riding then hornDown = false return end   -- on foot not one call of the game is spent on it
  local down = n("PAD::IS_CONTROL_PRESSED", 0, HORN) == true
  if down and not hornDown then honk() end
  hornDown = down
end)
vh.every(10000, function()
  keepHeard()
  if quiet() or #people == 0 then return end       -- nobody there to notice anything
  wardrobe()
  nextLook = nextLook + 1
  if nextLook % 3 == 1 then vh.emit("with_ask", {}) end
end)
vh.on_stop(function() cower.stop() keepHeard() if turned[1] then back(turned[1]) end if panel then vh.note_close(panel) end tones.close() end)
vh.on("player_spawned", function()                 -- after a load the game gives the same numbers to other people
  minds, order, attacks, turned, people, open, aimAt, taken, scene = {}, {}, {}, {}, {}, nil, nil, {}, nil
  if panel then vh.note_close(panel); panel = nil end
  tones.close() glance.forget() cower.forget()
end)

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("People answer")
page:section("Status")
page:status("Last one", function() return stats.last end)
page:status("Spoken / written", function() return stats.voice .. " / " .. stats.text end)
page:status("Lines the voices have", function()
  local yes, no = 0, 0
  for _, h in pairs(heard) do if h[1] > 0 then yes = yes + 1 elseif h[2] >= 8 then no = no + 1 end end
  return yes .. " heard, " .. no .. " never"
end)
page:help("Learned as you play. A line nobody ever said is not asked for again.")
page:status("Hands up / ran / stood there", function() return cower.hands .. " / " .. cower.ran .. " / " .. cower.stood end)
page:status("Looks at you", function() return glance.count end)
page:status("Your last answer", function() return tones.last() end)
page:action("Learn the lines anew", function() heard = {}; vh.store.set("heard", heard); vh.notify("People answer: every line is tried again") end)
page:action("Everybody forgets me", function() minds, order = {}, {}; vh.notify("People answer: nobody here knows you") end)
cfg = page:settings({
  {id = "often", label = "How talkative", section = "Settings", min = 10, max = 100, step = 10, default = 50, unit = "%", help = "The chance that somebody remarks on something, tried every five seconds after the pause."},
  {id = "pause", label = "Pause after a remark", min = 10, max = 180, step = 10, default = 40, unit = "s"},
  {id = "text", label = "Written when there is no voice", default = true, help = "A short text beside the person when the game has no recorded line for it."},
  {id = "fast", label = "A car worth a word from", min = 40, max = 90, step = 5, default = 55, unit = "m/s", help = "Its top speed. 55 m/s is 198 kph or 123 mph."},
  {id = "on_bumped", label = "You run into them", section = "What they answer to", default = true},
  {id = "on_aimed", label = "You aim at them", default = true},
  {id = "on_held", label = "You hold them up from close by", default = true},
  {id = "on_saved", label = "You save them from somebody", default = true},
  {id = "on_honk", label = "You honk at them", default = true, help = "The horn is read from the game's own control. Does nobody mind? Set your horn key below as well."},
  {id = "on_hurt", label = "You are hurt", default = true},
  {id = "on_wanted", label = "The police want you", default = true},
  {id = "on_car", label = "Your car is fast", default = true},
  {id = "on_rain", label = "It rains", default = true},
  {id = "on_night", label = "It is late", default = true},
  {id = "on_friend", label = "They like you", default = true},
  {id = "on_foe", label = "They do not like you", default = true},
  {id = "on_admired", label = "This part of town likes you", default = true, help = "Street life keeps count of it, for each part of town."},
  {id = "on_shunned", label = "This part of town fears you", default = true},
  {id = "on_news", label = "What City news writes", default = true},
  {id = "on_dog", label = "Your dog", default = true},
  {id = "on_clothes", label = "Your new clothes", default = true},
  {id = "on_masked", label = "Your mask", default = true},
  {id = "on_wreck", label = "Your car is falling apart", default = true},
  {id = "on_bloody", label = "Blood on you", default = true, help = "The part Needs knows how you look."},
  {id = "on_tipsy", label = "You have been drinking", default = true},
  {id = "on_filthy", label = "You are filthy", default = true},
  {id = "cower", label = "Hands up, or they run", section = "How they react", default = true, help = "In testing. Aim at somebody from less than 15 metres: some put their hands up, some run, a few stand there and scold. From close by it is always the hands. Lower the gun and they walk on."},
  {id = "glance", label = "They look at you", default = true, help = "In testing. Now and then somebody who stands in front of you turns to you for a moment. More often with a uniform, a mask, a gun in your hand or stars."},
  {id = "horn_own", label = "Hear the game's own horn", section = "In testing", default = true, help = "Not seen in the game yet. The log says people-talk: honk when it works."},
  {id = "offer", label = "Offer me answers at once", default = false, help = "What they say comes with your five answers on the panel. Off: only when you press the key below."},
})
page:section("Keys")
page:key("horn", "My horn key", nil, function() honk() end)
page:help("Set it to the key you honk with. The game still gets the key.")
page:key("words", "Answer them: choose what to say", nil, function() words() end)
page:help("Friendly, a joke, sorry, cheeky or cold, for eight seconds after somebody said something. They take it as they like you, and you can go on talking.")
page:key("kindly", "Answer them: friendly", nil, function() answer("kindly") end)
page:key("cheeky", "Answer them: cheeky", nil, function() answer("cheeky") end)
page:help("For eight seconds after somebody said something to you. A friendly word lifts what they think of you, a cheeky one does not.")
