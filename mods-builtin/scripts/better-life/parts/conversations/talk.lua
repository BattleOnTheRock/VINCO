-- Talking to people, and how they react. VINCO, PolyForm Noncommercial 1.0.0. What is said stands in the text files (lines.lua explains them), who
-- somebody is comes from people.lua; this file keeps the conversation going and does what the lines ask for.
--   local talk = load(vh.read_file("talk.lua"), "=talk")()(vh, {lines = ..., people = ..., book = ..., set = the settings, dice = for a test, arrest = arrest.lua})
--   talk.open(ped)                 a conversation with this person begins -> true, or false and why not
--   talk.react(ped, "bumped")      one line of theirs from the moment @bumped, as a bubble; no answers
--   talk.mark(ped, "saved")        something happened to them: it is true for ten minutes ("saved" in the text files)
-- A person keeps what they think of you (mood, -4 to 4), how afraid they are (0 to 4), what you talked about and what you did.
-- Everything a line can do to the world is in ACT below. Whoever is held for a conversation gets their own life back, also when
-- the mod stops. People of the game's own story are never touched.
return function(vh, kit)
  local L, P = kit.lines, kit.people
  local function set(name) return kit.set and kit.set[name] end
  local function n(name, ...) return vh.native(name, ...) end
  local function me() return n("PLAYER::PLAYER_PED_ID") end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
  local function alive(p) return p and n("ENTITY::DOES_ENTITY_EXIST", p) and not n("ENTITY::IS_ENTITY_DEAD", p) end
  local function away(p) return dist(pos(p), pos(me())) end
  local function reach(p) return alive(p) and away(p) < 45 end      -- tasks only for people this near: further off the game may drop them
  local function runs(part) return vh.better and vh.better.running(part) end
  local function tr(text) return vh.translate and vh.translate(text) or text end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local logs = 0
  local function log(text) if logs < 400 then logs = logs + 1; vh.log("talk: " .. text) end end

  local talk = {}                                  -- what main.lua uses
  local open, along, first, calling                -- the conversation; who walks with you; who spoke to you first; who has the police on the phone
  local held = {}                                  -- key -> {p, till, after}: people who do something for us now
  local bubble                                     -- {id, key}: a line without answers on the screen
  local menuOpen = false
  local stats = {talks = 0, last = "nobody yet"}

  -- What can be asked of a moment, and how much it weighs. From 4 on it cannot wait (lines.lua).
  local WORDS = {
    -- who they are (people.lua)
    tourist = 2, beach = 2, party = 2, rich = 2, office = 2, street = 2, poor = 2, rural = 2, sport = 2, artist = 2, driver = 2.5, worker = 2, shop = 2.5, crook = 2.5,
    gang = 3, police = 3, guard = 3, medic = 3, fire = 3, soldier = 3, ["local"] = 1, works = 1, broke = 1, man = 1, woman = 1, old = 1.5, young = 1, cuban = 1.5,
    vain = 2, odd = 2.5, seller = 2.5, fan = 2, fisher = 3, biker = 3, music = 2, angry = 2.5,
    easy = 1, nervous = 1.5, hot = 1.5, chatty = 1, quiet = 1,
    -- what is between you
    new = 0.5, again = 1, named = 1, friend = 2, along = 3, likes = 2, dislikes = 2.5, scared = 3, mood = 2, fear = 2, turns = 1, met = 1, count = 1,
    -- what they were doing
    busy = 1, phoning = 2.5, filming = 3, smoking = 2.5, drinking = 2.5, eating = 2.5, sitting = 1.5, leaning = 1.5, fishing = 3, dancing = 3, sunbathing = 3, map = 3,
    -- what you did to them in the last ten minutes
    bumped = 5, aimed = 5.5, held = 6, saved = 6, honked = 4.5, insulted = 5, threatened = 6, robbed = 6, paid = 3, helped = 5, shaken = 4.2,
    -- you
    wanted = 4.5, stars = 4.5, bleeding = 4.5, hurt = 4, bloody = 4.5, dirty = 2.5, wet = 2, drunk = 3, badge = 3.5, masked = 3.5, famous = 3, feared = 3, cash = 0.5, lady = 0.5,
    -- the world
    rain = 2, morning = 1, day = 0.5, evening = 1, night = 1.5, late = 2, hour = 1, weekend = 1, crowd = 1.5, alone = 1, trouble = 3, road = 0, area = 0,
    -- what else is switched on
    way = 0, friends = 0, police_calls = 0, patrol = 0,
  }
  talk.words = WORDS

  -- ---------------------------------------------------------------------------------------------------- what they remember
  local minds, order = {}, {}
  local MARK, DEEDS = 600000, {"bumped", "aimed", "held", "honked", "insulted", "threatened", "robbed", "saw_bad"}      -- what can be forgiven
  local function mind(p)
    local key = type(p) == "string" and p or tostring(p)
    local m = minds[key]
    if not m then
      m = {key = key, mood = 0, fear = 0, met = 0, flags = {}, marks = {}, used = {}, done = {}, last = 0}
      minds[key], order[#order + 1] = m, key
      if #order > 80 then
        for i, k in ipairs(order) do               -- the oldest one that nobody needs just now
          if not held[k] and not (open and open.m.key == k) then minds[k] = nil; table.remove(order, i); break end
        end
      end
    end
    if type(p) ~= "string" and not m.who then
      local name = vh.model_name(vh.model_key(p))
      m.who = P.read(name, n("PED::IS_PED_MALE", p))
      m.nature, m.tongue = P.nature(key)
      m.name = P.name(key, m.who.woman)
      if kit.known then kit.known.adopt(p, m) end      -- somebody you know, back at their place
    end
    return m
  end
  local function lift(m, by)
    if not by or by == 0 then return end
    if by < 0 and m.nature == "hot" then by = by - 1 end
    m.mood = clamp(m.mood + by, -4, 4)
  end
  local function frighten(m, by)
    if not by or by == 0 then return end
    if by > 0 and m.nature == "nervous" then by = by + 1 end
    m.fear = clamp(m.fear + by, 0, 4)
  end
  local function settle(m)                         -- time heals: a step back to indifferent every ten minutes, fear goes faster
    local minutes = (vh.ticks() - m.last) / 60000
    if m.last == 0 then return end
    local steps = math.floor(minutes / 10)
    if m.mood > 0 then m.mood = math.max(math.min(m.mood, 1), m.mood - steps) elseif m.mood < 0 then m.mood = math.min(0, m.mood + steps) end
    m.fear = math.max(0, m.fear - math.floor(minutes / 2))
  end
  function talk.mark(p, what)
    local m = mind(p)
    m.marks[what] = vh.ticks()
    if m.last == 0 then m.last = vh.ticks() end
  end

  -- ---------------------------------------------------------------------------------------------------- what is true just now
  local body, wounds, name, trouble = {at = -99999}, {at = -99999}, 50, -99999
  local facts_of = {}                              -- what other mods say is true: name -> value
  local world, worldAt, cloth, clothAt = {}, -99999, {}, -99999
  local taken                                      -- under arrest: below
  local function around()
    local now = vh.ticks()
    if now - worldAt < 1000 then return world end
    worldAt = now
    local p, w = me(), {}
    local hour = n("CLOCK::GET_CLOCK_HOURS")
    w.hour = hour
    w.morning, w.day, w.evening = hour >= 5 and hour < 11, hour >= 11 and hour < 18, hour >= 18 and hour < 22
    w.night, w.late = hour >= 22 or hour < 5, hour >= 1 and hour < 5
    local weekday = n("CLOCK::GET_CLOCK_DAY_OF_WEEK")
    w.weekend = weekday == 0 or weekday == 6
    w.rain = n("MISC::GET_RAIN_LEVEL") > 0.15
    w.stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", p)
    w.wanted = w.stars > 0
    local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
    w.hurt = most > 0 and n("ENTITY::GET_ENTITY_HEALTH", p) < most * 0.4
    w.bleeding = now - wounds.at < 8000 and wounds.bleed > 0
    if now - body.at < 8000 then w.bloody, w.dirty, w.wet, w.drunk = body.blood >= 40, body.look < 35, body.wet >= 50, body.drunk >= 30 end
    w.famous, w.feared = name >= 75, name <= 25
    w.lady = not n("PED::IS_PED_MALE", p)
    w.cash = vh.cash and vh.cash() or 0
    if vh.outfit and now - clothAt > 5000 then
      clothAt, cloth = now, vh.outfit(p) or {}
    end
    w.masked = cloth.mask == true
    w.badge = cloth.uniform == "police" or cloth.uniform == "tactical"
    local near = vh.nearby_people(14, 10)
    w.crowd, w.alone = #near >= 5, #near <= 1
    w.trouble = now - trouble < 8000
    if vh.street then
      local road, _, area = vh.street(pos(p))
      w.road, w.area = road, area
    end
    w.way, w.friends, w.patrol = runs("map-markers"), runs("friends"), kit.arrest ~= nil and runs("city-services")
    w.police_calls = set("police") and not w.wanted
    w.cases = runs("cases")
    for k, v in pairs(facts_of) do w[k] = v end
    world = w
    return w
  end
  local function facts(t)
    local f, m, now = {}, t.m, vh.ticks()
    for k, v in pairs(around()) do f[k] = v end
    for k, v in pairs(m.who) do if v == true then f[k] = true end end
    f[m.who.kind] = true
    f[m.nature] = true
    if m.tongue then f[m.tongue] = true end
    f.mood, f.fear, f.met, f.turns = m.mood, m.fear, m.met, t.turns or 0
    f.likes, f.dislikes, f.scared = m.mood >= 2, m.mood <= -2, m.fear >= 2
    f.new, f.again, f.named, f.count = m.met == 0, m.met > 0, m.flags.named, t.count
    f.along = along ~= nil and along.key == m.key
    if t.doing then f[t.doing] = true end
    f.busy = t.sits
    for k in pairs(m.flags) do f[k] = true end
    for k, at in pairs(m.marks) do if now - at < MARK then f[k] = true end end
    if kit.known then kit.known.facts(m, f) end
    if kit.city then kit.city.facts(m, f) end
    f.shaken = (f.aimed or f.held or f.threatened or f.robbed or m.fear >= 3) and not taken(t.p) or false      -- frightened by you: no time for jokes
    return f
  end
  talk.facts = facts

  local function clock()
    local h, min = n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES")
    if vh.units and vh.units() == "imperial" then return string.format("%d:%02d %s", (h + 11) % 12 + 1, min, h < 12 and "am" or "pm") end
    return string.format("%d:%02d", h, min)
  end
  local function far(d)
    d = math.max(10, math.floor(d / 10 + 0.5) * 10)
    if vh.units and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 0.109 + 0.5) * 10) or string.format("%.1f mi", d / 1609.344) end
    return d < 1000 and string.format("%d m", d) or string.format("%.1f km", d / 1000)
  end
  local WHERE = {"to the east", "to the north-east", "to the north", "to the north-west", "to the west", "to the south-west", "to the south", "to the south-east"}
  local function bearing(a, b) return WHERE[math.floor((math.deg(math.atan(b.y - a.y, b.x - a.x)) % 360) / 45 + 0.5) % 8 + 1] end
  local FILL = {
    name = function(t) return t.m.name end,
    street = function() return around().road end,
    area = function() return around().area end,
    time = clock,
    place = function(t) return t.place and t.place.name end,
    far = function(t) return t.place and far(t.place.d) end,
    dir = function(t) return t.place and tr(t.place.dir) end,
    count = function(t) return t.count end,
    price = function(t) return t.price and "$" .. t.price end,
  }
  talk.fills = FILL
  local function fill(t, text)                     -- the menu's language first, then the names in it
    return (tr(text):gsub("{(%l+)}", function(k)
      local v = FILL[k] and FILL[k](t)
      return v ~= nil and v ~= false and tostring(v) or "..."
    end))
  end

  -- ---------------------------------------------------------------------------------------------------- people do something
  local function story(p)                          -- somebody of the game's own story: the talk with them is the game's
    if kit.known and kit.known.mine(p) then return false end
    if vh.story_person then return vh.story_person(p) end
    return n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p)
  end
  local function wanted(p)                         -- the game wants something of them just now, or its script holds them: what they do is no longer ours to end
    if kit.known and kit.known.mine(p) or not vh.story_person then return false end
    local is, how = vh.story_person(p)
    return is == true and how == "now"
  end
  local CAR = "PED::IS_PED_GETTING_INTO_A_VEHICLE"
  local function hold(p)
    local key = tostring(p)
    if not reach(p) or not held[key] and story(p) then return false end
    if not held[key] and n(CAR, p) then            -- on the way to a car: that ends here, or they walk off in the middle of a sentence
      n("TASK::CLEAR_PED_TASKS", p, false, false)
      vh.after(700, function()
        if not held[key] or not alive(p) then return end
        log("they were on the way to a car: " .. (n(CAR, p) and "still are" or "stopped") .. string.format(", %.1f m/s", n("ENTITY::GET_ENTITY_SPEED", p)))
      end)
    end
    held[key] = held[key] or {p = p}
    held[key].till, held[key].after = nil, nil
    if kit.stage then kit.stage.claim(p) end       -- the other mods leave them alone
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
    n("PED::SET_PED_KEEP_TASK", p, true)
    return true
  end
  local function free(p, walk)                     -- their own life again
    held[tostring(p)] = nil
    if kit.stage then kit.stage.claim(p, false) end
    if not alive(p) then return end
    if wanted(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) then return end      -- a script of the game says by now what they do
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)      -- however far they are: who was told to run is 45 m off long before this
    n("PED::SET_PED_KEEP_TASK", p, false)
    if not walk or not reach(p) or wanted(p) then return end    -- somebody who runs or fights: what comes next is theirs. Tasks only for people near
    n("TASK::CLEAR_PED_TASKS", p, false, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  local function later(p, ms, how)                 -- free in a while. how: "walk", "calm" or "flee"
    local h = held[tostring(p)]
    if h then h.till, h.after = vh.ticks() + ms, how or "walk" end
  end
  local function face(t)
    if t.sits or not reach(t.p) or not hold(t.p) then return end
    t.pose = nil
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", t.p, me(), 30000, 0.0, 0.0, 0.0)
  end
  local function voice(p, line, ms)
    if not set("voice") or not vh.say then return end
    vh.after(math.max(1, ms or 1), function() if alive(p) then vh.say(p, line) end end)
  end
  -- Told to run or to fight, somebody may just stand there (in the game on 2026-12-22, both times right after they had turned to
  -- you). So it is looked at, and said again up to three times; the last time whatever they are doing is ended first.
  -- The 2 of TASK_COMBAT_PED: fight whatever they carry. Without it unarmed people run (read in the game's file on 2026-12-22).
  local TOLD = {runs = {"PED::IS_PED_FLEEING", "TASK::TASK_FLEE_PED"}, fights = {"PED::IS_PED_IN_COMBAT", "TASK::TASK_COMBAT_PED"}}
  local function insist(p, what, try)
    vh.after(500, function()
      local h, you = held[tostring(p)], me()
      if not h or not h.till or h.after ~= "calm" or not alive(p) or not alive(you) or n("PED::IS_PED_RAGDOLL", p) then return end
      local does
      if what == "runs" then does = n(TOLD.runs[1], p) else does = n(TOLD.fights[1], p, you) end
      if does then if try > 1 then log(what .. " after being told " .. try .. " times") end return end
      if try > 3 then return log("does not do it: " .. what) end
      if try >= 2 then n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", p, false, false) end
      if what == "runs" then n(TOLD.runs[2], p, you, 0, 0) else n(TOLD.fights[2], p, you, 0, 2, 0, 0) end
      insist(p, what, try + 1)
    end)
  end
  local function flee(p)
    if not hold(p) then return end
    n("TASK::TASK_FLEE_PED", p, me(), 0, 0)
    later(p, 15000, "calm")
    insist(p, "runs", 1)
  end
  local function mission() return vh.mission ~= nil and vh.mission() == true end
  function taken(p) return kit.arrest ~= nil and p ~= nil and kit.arrest.has(p) end      -- under arrest: arrest.lua says what they do
  -- The game's IS_PED_ON_FOOT says no as soon as somebody means to get into a car, long before they are there (2026-12-22: at a petrol
  -- station it said so for two minutes of people who stood before you). They can be talked to like anybody else: hold() ends their way.
  local function afoot(p)
    return n("PED::IS_PED_ON_FOOT", p) or not (n("PED::IS_PED_SITTING_IN_ANY_VEHICLE", p) or n("PED::IS_PED_SWIMMING", p) or n("PED::IS_PED_CLIMBING", p))
  end
  kit.afoot = afoot
  -- Somebody a conversation can be had with: the same ones as in the menu's own talk menu.
  local function unfit(p)                          -- why not, in words for the log; nil: they fit
    if not alive(p) then return "dead or gone" end
    if taken(p) then return "under arrest" end
    if not n("PED::IS_PED_HUMAN", p) then return "no human" end
    if not afoot(p) then return "not on foot" end
    if n("PED::IS_PED_RAGDOLL", p) then return "falling" end
    if not held[tostring(p)] and story(p) then return "belongs to the game's story" end
    if not held[tostring(p)] and kit.stage and kit.stage.taken(p) then return "busy with another mod" end
    if n("PED::IS_PED_IN_COMBAT", p, me()) then return "fighting you" end
    if n("PED::IS_PED_FLEEING", p) then return "running away" end
  end
  local function fits(p) return unfit(p) == nil end
  local function near(key, range)
    for _, p in ipairs(vh.nearby_people(range or 25, 32)) do if tostring(p) == key then return p end end
  end
  local function hush()                            -- the bubble goes
    if bubble then vh.note_close(bubble.id); bubble = nil end
  end
  local function title(m)
    local kind = set("show") ~= false and tr(P.LABEL[m.who.kind] or "Local") or tr("Passer-by")
    if not m.flags.named then return kind end
    local both = m.name .. ", " .. kind            -- the head of the panel has room for about 20 letters beside the feeling
    return (utf8.len(both) or #both) <= 20 and both or m.name
  end
  local function say(t, text, more)                -- a text beside them without answers
    hush()
    local id
    id = vh.talk{ped = t.p, name = title(t.m), side = more and more.side, text = text, seconds = more and more.seconds or 0, on_answer = function(_, why)
      if bubble and bubble.id == id then bubble = nil end
      if more and more.read then more.read(why) end
    end}
    bubble = id and {id = id, key = t.m.key} or nil
    return id
  end

  -- ---------------------------------------------------------------------------------------------------- what a line can do: do=...
  local ACT = {}
  local POSE = {arms = 0x240964F6, phone = 0xA98783F1, film = 0xF7356024, cheer = 0x739EC644, stress = 0x151CCB19, flirt = 0x08F52994, map = 0xE7FE060B, tired = 0xCFC20DF1,
                notes = 0x34609DAC, guard = 0xAD5C9085}      -- the game's own scenarios
  local function pose(p, what)
    if not set("body") or not hold(p) then return false end
    n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, POSE[what], 0, true, 0, -1.0, false)
    return true
  end
  for what in pairs(POSE) do
    ACT[what] = function(t, _, done) if not t.sits and pose(t.p, what) then t.pose = what end done(true) end
  end
  function ACT.face(t, _, done) face(t) done(true) end
  function ACT.leave(t, _, done) t.gone = true; if along and along.key == t.m.key then along = nil end hold(t.p) later(t.p, 900) done(true) end
  function ACT.flee(t, _, done) t.gone = true; if along and along.key == t.m.key then along = nil end flee(t.p) done(true) end
  function ACT.fight(t, _, done)
    t.gone = true
    if along and along.key == t.m.key then along = nil end
    if hold(t.p) then n("TASK::TASK_COMBAT_PED", t.p, me(), 0, 2, 0, 0); later(t.p, 30000, "calm"); insist(t.p, "fights", 1) end
    done(true)
  end
  function ACT.hands_up(t, _, done)
    if hold(t.p) then t.gone, t.pose = true, "hands_up"; n("TASK::TASK_HANDS_UP", t.p, 8000, me(), -1, 0); later(t.p, 8000, "flee") end
    done(true)
  end
  function ACT.arrest(t, _, done)                  -- you are the police: the patrol car of City services fetches them (arrest.lua)
    if not kit.arrest or not hold(t.p) then return done(false) end
    if along and along.key == t.m.key then along = nil end
    t.gone, t.gun, t.sits = true, true, true
    n("TASK::TASK_HANDS_UP", t.p, 12000, me(), -1, 0)
    held[t.m.key] = nil                            -- arrest.lua looks after them from here on
    if kit.stage then kit.stage.claim(t.p, false) end
    local taken = kit.arrest.take(t.p, {refused = function(why)      -- no car can come: they are free to go, and you hear why
      vh.notify(tr("No patrol car can come, they are free to go") .. ": " .. tr(why))
      return true
    end})
    if taken then log("under arrest") return done(true) end
    free(t.p, true)
    done(false)
  end
  function ACT.release(_, _, done)                 -- whoever you arrested may go
    if kit.arrest then kit.arrest.stop("let go") end
    done(true)
  end
  function ACT.wait(t, _, done)                    -- stays here for a minute
    if along and along.key == t.m.key then along = nil end
    if hold(t.p) then t.gone = true; n("TASK::TASK_STAND_STILL", t.p, 60000); later(t.p, 60000) end
    done(true)
  end
  function ACT.follow(t, _, done)                  -- walks with you, as long as you are on foot
    if along and along.key ~= t.m.key then later(along.p, 1) end
    if not hold(t.p) then return done(false) end
    t.gone = true
    along = {p = t.p, key = t.m.key, at = 0, talks = vh.ticks() + 70000}
    done(true)
  end
  function ACT.part(t, _, done)                    -- no longer walks with you
    if along and along.key == t.m.key then along = nil end
    done(true)
  end
  function ACT.give(t, arg, done)                  -- money from you to them
    local sum = math.floor(tonumber(arg) or 20)
    if not vh.cash_take or (vh.cash() or 0) < sum then return done(false) end
    local ok, why = vh.cash_take(sum)
    if ok then talk.mark(t.p, "paid"); t.price = sum; vh.emit("expense", {from = "conversations", what = "money for somebody", sum = sum}) else log("give: " .. tostring(why)) end
    done(ok == true)
  end
  function ACT.take(t, arg, done)                  -- from them to you: take:5-40
    local a, b = tostring(arg):match("^(%d+)%-?(%d*)$")
    a = tonumber(a) or 10
    b = tonumber(b) or a
    t.price = math.random(a, math.max(a, b))
    local ok = vh.cash_add and vh.cash_add(t.price)
    if not ok and vh.bank_add then ok = vh.bank_add(t.price, "from somebody in the street") end      -- a full wallet
    if ok then vh.emit("income", {from = "conversations", what = "from somebody in the street", sum = t.price, kind = "gift"}) end
    done(ok == true)
  end
  local dials                                      -- {key, done}: Friends is asked whether there is room for one more
  function ACT.number(t, _, done)
    if not runs("friends") then return done(false) end
    local mine = {key = t.m.key, done = done}
    dials = mine
    vh.emit("friend_add", {name = t.m.name, model = string.format("0x%X", vh.model_key(t.p) or 0), who = t.m.key})
    vh.after(700, function() if dials == mine then dials = nil; done(false) end end)
  end
  vh.on("friend_added", function(_, v)
    if not dials or type(v) ~= "table" or v.who ~= dials.key then return end
    local mine = dials
    dials = nil
    mine.done(v.ok == true)
  end)
  function ACT.calm(_, arg, done) vh.emit("calm", {by = tonumber(arg) or 0.05}) done(true) end      -- your nerves (Needs)
  function ACT.here(_, _, done) worldAt = -99999; done(around().road ~= nil or around().area ~= nil) end
  local asked                                      -- {t, done}: a place is looked up
  function ACT.way(t, arg, done)
    if not runs("map-markers") then return done(false) end
    local kinds = {}
    for k in arg:gmatch("[^,]+") do kinds[#kinds + 1] = k end
    local mine = {t = t, done = done}
    asked = mine
    vh.emit("place_find", {["for"] = "talk", kinds = kinds, from = 0, to = 4000, most = 6})
    vh.after(700, function() if asked == mine then asked = nil; done(false) end end)      -- within 0.8 s the next panel stands in the same place
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= "talk" or not asked or type(v.list) ~= "table" then return end
    local a, here, best = asked, pos(me()), nil
    asked = nil
    for _, s in ipairs(v.list) do
      local d = math.sqrt((s.x - here.x) ^ 2 + (s.y - here.y) ^ 2)
      if s.name and not (a.t.place and a.t.place.name == s.name) and (not best or d < best.d) then
        best = {name = s.name, x = s.x, y = s.y, ground = s.ground, what = s.what or s.kind, d = d, dir = bearing(here, s)}
      end
    end
    if best then a.t.place = best end
    a.done(best ~= nil)
  end)
  function ACT.guide(t, _, done)                   -- Map markers' arrow leads to the place they named
    local s = t.place
    if s then vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.ground or pos(me()).z, kind = s.what, from = "Conversations"}) end
    done(s ~= nil)
  end
  function ACT.cops(t, _, done)                    -- how many of the police are around
    t.count = 0
    for _, q in ipairs(vh.nearby_people(90, 48)) do if tostring(q) ~= t.m.key and P.read(vh.model_name(vh.model_key(q)), true).kind == "police" then t.count = t.count + 1 end end
    done(t.count > 0)
  end
  function ACT.car(_, _, done)                     -- points out a parked car nearby
    if not vh.marker_add_for then return done(false) end
    for _, v in ipairs(vh.nearby_vehicles(70, 16)) do
      if not n("ENTITY::IS_ENTITY_DEAD", v) and n("VEHICLE::IS_VEHICLE_SEAT_FREE", v, -1) and n("ENTITY::GET_ENTITY_SPEED", v) < 0.5 and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) and away(v) > 8 then
        local id = vh.marker_add_for(v, "objective")
        if id then vh.after(90000, function() vh.marker_remove(id) end) end
        return done(id ~= nil)
      end
    end
    done(false)
  end
  local function star()                            -- the game gives the star; Police Supremacy is told that no witness is needed
    vh.emit("police_called", {})
    log("the police know")
    vh.after(1000, function()
      local p = me()
      if p and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) < 1 and not n("ENTITY::IS_ENTITY_DEAD", p) then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1) end
    end)
  end
  function ACT.star(_, _, done) star() done(true) end
  function ACT.call(t, _, done)                    -- rings the police: ten seconds in which you can still do something about it
    if set("police") and not calling and hold(t.p) then
      t.gone = true
      if not t.sits then n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", t.p, POSE.phone, 0, true, 0, -1.0, false) end
      calling = {p = t.p, key = t.m.key, till = vh.ticks() + 10000}
      later(t.p, 14000)
      log("somebody calls the police")
    end
    done(true)
  end
  function ACT.crowd(t, _, done)                   -- whoever stands around has seen it
    if set("crowd") then
      local k = 0
      for _, q in ipairs(vh.nearby_people(14, 12)) do
        local key = tostring(q)
        if k < 3 and key ~= t.m.key and not held[key] and fits(q) and not n("PED::IS_PED_USING_ANY_SCENARIO", q, false) then
          k = k + 1
          local m = mind(q)
          if m.nature == "nervous" then flee(q)
          elseif m.nature == "easy" then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q, me(), 1500, 0.0, 0.0, 0.0); vh.after(1600, function() if not held[key] and pose(q, "film") then later(q, 9000) end end)
          else vh.after(2600, function() if not open then talk.react(q, "bystander") end end) end
        end
      end
      if k > 0 then log(k .. " people around saw it") end
    end
    done(true)
  end
  talk.acts = ACT
  local function act(t, spec, done)                -- "car+give:50": one after the other, up to the first that does not work; done(true): all did
    local list = {}
    for one in (spec or ""):gmatch("[^+]+") do list[#list + 1] = one end
    local function step(i)
      if not list[i] then if done then done(true) end return end
      local what, arg = list[i]:match("^([%a_]+):?(.*)$")
      local f = ACT[what]
      if not f then return step(i + 1) end
      f(t, arg, function(good)
        if good ~= false then return step(i + 1) end
        if done then done(false) end
      end)
    end
    step(1)
  end

  -- ---------------------------------------------------------------------------------------------------- the conversation
  local said, count = {}, 0                        -- text -> the number of the line it was: nobody repeats what was just said
  local function ago(m)
    return function(line)
      local at = said[line.text]
      if at and (count - at < 90 or m.said and m.said[line.text]) then return count - at + 1 end
    end
  end
  local function remember(m, line)
    count = count + 1
    said[line.text] = count
    m.said = m.said or {}
    m.said[line.text] = true
  end
  local function tell(t, fx, text)                 -- what other mods hear of it
    local m = t.m
    if fx.what then
      local new = not m.done[fx.what]
      m.done[fx.what] = true
      vh.emit("talked", {what = fx.what == "rob" and "threaten" or fx.what, mood = m.mood, first = new, who = m.key, from = "conversations"})
      if fx.what == "insult" then talk.mark(t.p, "insulted") elseif fx.what == "threaten" then talk.mark(t.p, "threatened") elseif fx.what == "rob" then talk.mark(t.p, "robbed") end
    end
    if fx.event then vh.emit(fx.event, {who = m.key, name = m.name, kind = m.who.kind, mood = m.mood, text = text}) end
  end
  local function apply(t, fx)
    lift(t.m, fx.mood)
    frighten(t.m, fx.fear)
    if fx.patience and t.patience then t.patience = t.patience + fx.patience end
    for w in (fx.set or ""):gmatch("[^+]+") do
      t.m.flags[w] = true
      if kit.known then kit.known.flag(t.m, w) end
    end
    if fx.forgive then for _, w in ipairs(DEEDS) do t.m.marks[w] = nil end t.m.fear = math.min(t.m.fear, 1) end
  end
  local FEEL = {"Hates you", "Annoyed", "Neutral", "Friendly", "Likes you"}                          -- the words of the talk menu
  local function level(m) return m.mood <= -3 and 1 or m.mood < 0 and 2 or m.mood == 0 and 3 or m.mood < 3 and 4 or 5 end

  local function over(t, how, stays)               -- stays: their last words are still on the screen
    if t.over then return end
    t.over = how
    if open == t then open = nil end
    if t.panel and not stays then vh.note_close(t.panel) end
    t.panel = nil
    t.m.met, t.m.last = t.m.met + 1, vh.ticks()
    if kit.known then kit.known.over(t) end
    if not t.gone and held[t.m.key] then
      if along and along.key == t.m.key then along.at = 0 else later(t.p, stays and 2200 or 700) end
    end
    stats.last = title(t.m) .. ": " .. tr(FEEL[level(t.m)])
    log("over with " .. t.m.who.kind .. ", " .. how .. ", " .. t.turns .. " lines, mood " .. t.m.mood .. ", fear " .. t.m.fear)
    vh.emit("talk_over", {who = t.m.key, how = how, mood = t.m.mood, turns = t.turns})
  end
  local function given(t)                          -- to the game: the menu has let go of them, nothing of ours comes after it
    t.gone, held[t.m.key] = true, nil
    if along and along.key == t.m.key then along = nil end
    if calling and calling.key == t.m.key then calling = nil end
    if kit.stage then kit.stage.claim(t.p, false) end
    over(t, "game")
  end
  local enter
  local function chosen(t, a)
    local m, fx = t.m, a.fx
    m.used[a.text] = true
    log("you: " .. a.text)
    apply(t, fx)
    if fx.say then voice(me(), fx.say) end
    tell(t, fx, a.text)
    vh.emit("talk_choice", {who = m.key, text = a.text, at = t.at, to = fx.go})
    if fx["end"] then act(t, fx["do"]); return over(t, "done") end
    local to = kit.book.moments[fx.go or ""]       -- a list of answers is not a word yet: nobody loses their patience over it
    local tired = t.turns >= t.patience and not t.asks and not fx["do"] and to and #to.lines > 0 and fx.go ~= "bye" and not (along and along.key == m.key)
    act(t, fx["do"], function(ok)
      if t.over then return end
      enter(t, tired and "enough" or ok and fx.go or fx.other or fx.go)
    end)
  end
  local function show(t)
    local m, book = t.m, kit.book
    local own = t.line and #t.line.answers > 0 and t.line.answers or t.moment and #t.moment.answers > 0 and t.moment.answers or nil
    local menu = book.moments.menu and book.moments.menu.answers or {}
    local now, used = facts(t), function(a) return m.used[a.text] end
    if now.shaken then                             -- whoever you frightened a minute ago is not asked about aliens: a sorry comes first
      local few = {}
      for _, a in ipairs(menu) do if not a.some then few[#few + 1] = a end end
      if own == menu then own = nil end
      menu = few
    end
    local list = L.offer(own or menu, now, used, kit.dice)
    if #list == 0 and own then own = nil; list = L.offer(menu, now, used, kit.dice) end
    if #list == 0 then say(t, t.text); return over(t, "done", true) end
    t.asks = own ~= nil and own ~= menu and t.line ~= nil and #t.line.answers > 0      -- they wait for an answer from you
    local side = kit.known and t.turns <= 1 and kit.known.side(m) or tr(m.fear >= 3 and "Frightened" or FEEL[level(m)])
    local who, whose, text = t.p, m, t.text
    if t.third then who, whose, text, t.third = t.third.p, t.third.m, t.third.text, nil end      -- somebody beside you puts in a word
    local options = {}
    for i, a in ipairs(list) do
      local to = a.fx.go and book.moments[a.fx.go]
      options[i] = {id = tostring(i), text = fill(t, a.text), right = a.fx.right or to and #to.lines == 0 and a.fx.go ~= "menu" and a.text ~= "Back" and "\u{203A}" or nil, danger = a.fx.danger}
    end
    t.panel = vh.talk{ped = who, name = title(whose), side = whose == m and side or nil, level = level(whose), text = text, options = options, seconds = 25,
      game = whose == m,                           -- below: the game's own two answers, so that its events stay possible
      on_answer = function(id, why)
        t.panel = nil
        if t.over then return end
        if why == "game" then return given(t) end
        local a = id and list[tonumber(id)]
        if a then return chosen(t, a) end
        -- walked off, looked away, waited too long: leaving in the middle of their question is not nice
        if t.asks and (why == "closed" or why == "timeout") then lift(m, -1) end
        if (why == "closed" or why == "timeout") and t.turns > 0 and book.moments.left and alive(t.p) and (t.asks or math.random() < 0.5) then talk.react(t.p, "left", t) end
        over(t, why or "closed", true)
      end}
    if not t.panel then over(t, "too many questions wait") end
  end
  -- A gesture that goes with what they say (in testing: which posture a person takes while speaking has not been seen in the game).
  -- Joy lifts the arms for a moment, anger crosses them, fear makes them restless, and whoever explains a way looks at the map; a second later it is looked at whether the game does it, for the log.
  local gestures = 0
  local function gesture(t, fx)
    if not set("gestures") or t.sits or fx["do"] or fx["end"] or not reach(t.p) then return end
    local what = (fx.mood or 0) >= 1 and "cheer" or (fx.mood or 0) <= -1 and "arms" or (fx.fear or 0) >= 1 and "stress" or t.place and t.at and t.at:find("way", 1, true) and "map" or nil
    if not what or not pose(t.p, what) then return end
    t.pose = what
    local p = t.p
    vh.after(1200, function()
      if not alive(p) then return end
      if gestures < 20 then gestures = gestures + 1; log("gesture " .. what .. ": " .. (n("PED::IS_PED_USING_SCENARIO_HASH", p, POSE[what]) and "runs" or "does not run")) end
      if what ~= "arms" and not t.over and t.p == p and t.pose == what then face(t) end
    end)
  end
  -- Somebody who stands beside the two of you says something as well, once in a conversation. The answers stay the ones to T.
  local function thirdOne(t)
    local moment = kit.book.moments.third
    if t.hadThird or t.turns < 2 or not set("three") or not moment or t.asks or (kit.dice or math.random)() > 0.3 then return end
    for _, q in ipairs(vh.nearby_people(7, 8)) do
      local key = tostring(q)
      if key ~= t.m.key and not held[key] and fits(q) and dist(pos(q), pos(t.p)) < 5 then
        t.hadThird = true
        local o = {p = q, m = mind(q)}
        local line = L.pick(moment.lines, facts(o), ago(o.m), kit.dice)
        if not line then return end
        remember(o.m, line)
        hold(q) later(q, 9000)
        n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q, me(), 9000, 0.0, 0.0, 0.0)
        t.third = {p = q, m = o.m, text = fill(o, line.text)}
        log("a third one speaks: " .. o.m.who.kind)
        return
      end
    end
  end
  local function speak(t, line)
    local fx = line.fx
    remember(t.m, line)
    apply(t, fx)
    t.turns = t.turns + 1
    t.text = fill(t, line.text)
    if fx.say then voice(t.p, fx.say, 900) end
    tell(t, fx, line.text)
  end
  function enter(t, to)
    if t.over then return end
    if to == "end" then return over(t, "done") end
    if to == nil or to == "back" then to = "menu" end
    if to == "story" and kit.known then to = kit.known.moment(t.m, kit.book) or to end
    local moment = kit.book.moments[to]
    if not moment then return over(t, "done") end
    t.at = to
    local line = #moment.lines > 0 and L.pick(moment.lines, facts(t), ago(t.m), kit.dice) or nil
    t.moment, t.line = moment, line
    if not line and t.text == "" and to ~= "hello" then return enter(t, "hello") end          -- nothing fits them there, and nothing was said yet
    if not line then return show(t) end
    speak(t, line)
    local fx = line.fx
    if t.pose and not fx["do"] then face(t) end    -- the arms come down again
    gesture(t, fx)
    if not fx["end"] and not fx.go and #line.answers == 0 then thirdOne(t) end
    if fx["end"] then
      say(t, t.text)
      act(t, fx["do"])
      return over(t, "done", true)
    end
    if fx.go then                                  -- they go on talking by themselves
      return say(t, t.text, {read = function(why)
        if t.over then return end
        if why ~= "read" and why ~= "timeout" then return over(t, why or "closed") end
        act(t, fx["do"], function(ok) enter(t, ok and fx.go or fx.other or fx.go) end)
      end}) or over(t, "too many questions wait")
    end
    act(t, fx["do"], function() if not t.over then show(t) end end)
  end

  local DOING = {{"phoning", 0xA98783F1}, {"filming", 0xF7356024}, {"filming", 0x966B6182}, {"smoking", 0x53C5566F}, {"drinking", 0x68AA60CB}, {"drinking", 0x3F43F172}, {"eating", 0xA399EA23},
    {"map", 0xE7FE060B}, {"fishing", 0x9BD450A8}, {"sitting", 0x4867E9C3}, {"sitting", 0x780C425A}, {"sitting", 0x74A70E3A}, {"sitting", 0xCE2530B4}, {"smoking", 0x5ECF315D},
    {"leaning", 0xC5B2C76A}, {"leaning", 0xE947F606}, {"sunbathing", 0xB8843E57}, {"sunbathing", 0xC244946D}, {"dancing", 0x562CB17D}, {"dancing", 0x2D4B22B4}, {"dancing", 0x7785B0CE}, {"dancing", 0x6BDDE801}}
  local PATIENCE = {office = 5, rich = 5, police = 5, guard = 5, driver = 5, shop = 6, worker = 5, medic = 5, fire = 6, soldier = 4, gang = 5, crook = 6, tourist = 8, poor = 9, beach = 8, party = 7, rural = 8}
  local function sit(p)                            -- the table of one conversation
    local m = mind(p)
    settle(m)
    local t = {p = p, m = m, turns = 0, text = ""}
    t.sits = n("PED::IS_PED_USING_ANY_SCENARIO", p, false) and not held[m.key]
    if t.sits then for _, d in ipairs(DOING) do if n("PED::IS_PED_USING_SCENARIO_HASH", p, d[2]) then t.doing = d[1]; break end end end
    return t
  end
  -- MOMENT: where it begins (nil: @hello), LINE: they said this one already.
  function talk.open(p, moment, line)
    if mission() then return false, "a mission runs" end
    if not alive(me()) then return false, "not now" end
    local key = tostring(p)
    if open and open.m.key == key then return true end
    local cuffed = taken(p) and alive(p)
    if not fits(p) and not cuffed and not (along and along.key == key and alive(p)) then return false, "not somebody to talk to now: " .. tostring(unfit(p)) end
    if open then over(open, "closed") end
    local caught = calling and calling.key == key
    if first and first.key == key then
      moment, line = "first", first.line
      first = nil
    elseif first then
      if held[first.key] then later(first.p, 300) end
      first = nil
    end
    hush()
    local t = sit(p)
    moment = moment or kit.known and kit.known.moment(t.m, kit.book) or kit.city and kit.city.moment(t.m, kit.book) or nil
    open = t
    stats.talks = stats.talks + 1
    local m, base = t.m, PATIENCE[t.m.who.kind] or 6
    t.patience = math.max(2, math.floor((base + (m.tongue == "chatty" and 3 or m.tongue == "quiet" and -1 or 0) + (m.who.old and 1 or 0) + math.max(0, m.mood) + (along and along.key == key and 6 or 0)) * (set("patience") or 100) / 100 + 0.5))
    if cuffed then t.sits, t.gun = true, true end  -- hands off: they keep their hands up
    if not caught then face(t) end                 -- somebody sitting or leaning keeps doing it; others stop and turn to you
    log("with " .. m.who.kind .. " (" .. (m.who.model ~= "" and m.who.model or "no name") .. "), " .. m.nature .. (m.tongue and " " .. m.tongue or "") .. ", mood " .. m.mood .. ", " .. m.met .. " times before"
      .. (t.doing and ", " .. t.doing or t.sits and ", busy" or ""))
    vh.emit("talk_open", {who = key, name = m.flags.named and m.name or nil, kind = m.who.kind, mood = m.mood})
    if caught then calling = nil; t.sits = true; enter(t, kit.book.moments.interrupted and "interrupted" or "hello")
    elseif cuffed then enter(t, kit.book.moments.arrested and "arrested" or "hello")
    elseif line then
      t.at, t.moment, t.line = moment, kit.book.moments[moment], line
      t.text, t.turns = fill(t, line.text), 1
      apply(t, line.fx)
      show(t)
    else enter(t, kit.book.moments[moment or "hello"] and (moment or "hello")) end
    return true
  end
  function talk.close(how) if open then over(open, how or "stopped") end end
  -- One line without a conversation. T: their conversation, when it just ended.
  function talk.react(p, name, t)
    local moment = kit.book.moments[name]
    if not moment or not alive(p) or open and open ~= t or menuOpen or wanted(p) then return false end
    t = t or sit(p)
    local line = L.pick(moment.lines, facts(t), ago(t.m), kit.dice)
    if not line then return false end
    speak(t, line)
    if not say(t, t.text) then return false end
    act(t, line.fx["do"])
    return true
  end

  -- ---------------------------------------------------------------------------------------------------- somebody speaks to you first
  local OFTEN = {0, 240000, 90000}                 -- never, now and then, often: about so long in between
  local nextFirst = vh.ticks() + 45000
  local function ahead(p)                          -- in front of you, not behind your back
    local a, b, h = pos(me()), pos(p), n("ENTITY::GET_ENTITY_HEADING", me())       -- radians, 0 is north
    local dx, dy = b.x - a.x, b.y - a.y
    return (-math.sin(h) * dx + math.cos(h) * dy) > 0.35 * math.sqrt(dx * dx + dy * dy)
  end
  local function someone(now)
    local every, moment = OFTEN[set("first") or 1] or 0, kit.book.moments.first
    if every == 0 or not moment or now < nextFirst or facts_of.do_not_disturb or kit.stage and kit.stage.engaged() then return end      -- the last two: another mod asks for quiet; a shift, a cell, a hospital bed
    nextFirst = now + 6000                         -- looked again soon when nobody fits
    if vh.mission and vh.mission() ~= false then return end      -- nil: it cannot be told
    local you = me()
    if not alive(you) or not n("PED::IS_PED_ON_FOOT", you) or n("PLAYER::GET_PLAYER_WANTED_LEVEL", you) > 0 or n("WEAPON::IS_PED_ARMED", you, 7) then return end
    if n("ENTITY::GET_ENTITY_SPEED", you) > 4 or now - trouble < 8000 then return end
    local w = around()
    if w.masked or w.bloody then return end        -- nobody begins a chat with that
    for _, p in ipairs(vh.nearby_people(7, 6)) do
      local key = tostring(p)
      if not held[key] and fits(p) and mind(p).fear < 2 and mind(p).mood >= 0 and not mind(p).marks.saw_bad and ahead(p) and not n("PED::IS_PED_USING_ANY_SCENARIO", p, false) and mind(p).met == 0 and not mind(p).spoke then
        local t = sit(p)
        local line = L.pick(moment.lines, facts(t), ago(t.m), kit.dice)
        if line then
          t.m.spoke = true
          remember(t.m, line)
          face(t)
          if line.fx.say then voice(p, line.fx.say) end
          t.text = fill(t, line.text)
          if not say(t, t.text, {side = tr("Right click: answer"), seconds = 11}) then free(p, true) return end
          first = {p = p, key = key, line = line, till = now + 14000}
          later(p, 15000)
          nextFirst = now + math.floor(every * (0.6 + math.random() * 0.8))
          log("first: " .. t.m.who.kind .. ", line " .. line.number .. " of " .. line.from)
          return
        end
      end
    end
  end

  -- ---------------------------------------------------------------------------------------------------- what goes on meanwhile
  -- What happens beside somebody who is with you, X: their talk or whoever walks along. They hear nothing by themselves while we hold them.
  -- "hit": by your hand; "shots": near them; "after_you": more stars than a moment ago; nil: nothing
  local function startled(x, p)
    local you, was, stars = me(), x.life, x.stars
    x.life, x.stars = n("ENTITY::GET_ENTITY_HEALTH", p), n("PLAYER::GET_PLAYER_WANTED_LEVEL", you)
    if was and type(x.life) == "number" and x.life < was then return n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, you, true, false) == true and "hit" or "shots" end
    if n("PED::IS_PED_SHOOTING", you) == true or n("MISC::HAS_BULLET_IMPACTED_IN_AREA", pos(p), 15.0, true, true) == true then return "shots" end
    if stars and x.stars > stars then return "after_you" end
  end
  local function walkWith(now)                     -- the one who comes along
    local a = along
    if not alive(a.p) or away(a.p) > 40 then
      along = nil
      if alive(a.p) then free(a.p, true) else held[a.key] = nil end
      return vh.notify("Whoever walked with you is gone")
    end
    if open and open.m.key == a.key then return end
    if wanted(a.p) then
      along = nil
      free(a.p)
      return vh.notify("Whoever walked with you goes their own way: the game wants something of them")
    end
    if now - (a.looked or 0) > 600 then
      a.looked = now
      local what = not menuOpen and startled(a, a.p)
      if what then                                 -- they came along for a walk, not for this
        log("whoever walks with you has seen enough: " .. what)
        frighten(mind(a.p), what == "after_you" and 1 or 2)
        along = nil
        if not (kit.book.moments[what] and talk.react(a.p, what)) then flee(a.p) end
        return
      end
    end
    if now - a.at > 1500 then
      a.at = now
      local d = away(a.p)
      if d > 3 and n("PED::IS_PED_ON_FOOT", me()) then
        n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", a.p, me(), {x = 1.1, y = -1.0, z = 0}, d > 9 and 3.0 or 1.6, -1, 0.75, true, false, false, false, false)
      end
    end
    if now > a.talks and not open and not bubble and not menuOpen then
      a.talks = now + math.random(80000, 170000)
      talk.react(a.p, "walking")
    end
  end
  local function police(now)                       -- the call goes through, or it does not
    local c = calling
    if vh.has("aimed_entity") and vh.aimed_entity() == c.p and n("WEAPON::IS_PED_ARMED", me(), 7) then      -- a gun says it without a word: they hang up
      calling = nil
      log("the call to the police broke off: a gun")
      talk.mark(c.p, "threatened")
      frighten(mind(c.p), 3)
      if not (kit.book.moments.phone_threat and talk.react(c.p, "phone_threat")) then ACT.hands_up({p = c.p, m = mind(c.p)}, nil, function() end) end
      return
    end
    if not alive(c.p) or away(c.p) > 60 or n("PED::IS_PED_RAGDOLL", c.p) then calling = nil; return log("the call to the police broke off") end
    if now < c.till then return end
    calling = nil
    log("the call went through")
    star()
    if kit.book.moments.called then talk.react(c.p, "called") end
  end
  local function watch(t)                          -- things that do not wait for the next answer
    local you = me()
    local car = n("PED::GET_VEHICLE_PED_IS_USING", you, false)
    if car and car ~= 0 and n("ENTITY::GET_ENTITY_SPEED", car) > 3 then return over(t, "drove on") end      -- at the wheel nobody reads answers
    if not alive(t.p) then return over(t, "gone") end
    if n("PED::IS_PED_IN_COMBAT", t.p, you) or n("PED::IS_PED_FLEEING", t.p) then t.gone = true; return over(t, "gone") end
    if not t.panel and wanted(t.p) then hush(); free(t.p); return given(t) end      -- with a panel the menu itself closes it
    local what = not taken(t.p) and startled(t, t.p)
    if what and kit.book.moments[what] then
      if t.panel then vh.note_close(t.panel) end
      t.panel, t.gun = nil, true
      if what == "hit" then talk.mark(t.p, "threatened") end
      frighten(t.m, what == "after_you" and 1 or 2)
      log("in the middle of it: " .. what)
      return enter(t, what)
    end
    if t.panel and not t.gun and n("WEAPON::IS_PED_ARMED", you, 7) and kit.book.moments.gun then
      t.gun = true
      talk.mark(t.p, "aimed")
      vh.note_close(t.panel)
      t.panel = nil
      frighten(t.m, 2)
      return enter(t, "gun")
    end
  end
  local lastWatch = 0
  function talk.tick()                             -- about three times a second
    if not (open or along or first or calling or next(held)) and (set("first") or 1) < 2 then return end
    if menuOpen or vh.paused and vh.paused() then return end
    if mission() then                              -- the game's own now: nobody is talked to, walks with you or rings the police
      if open or along or first or calling or bubble or next(held) then log("a mission begins, everybody goes their way"); talk.stop() end
      return
    end
    local now = vh.ticks()
    if open and now - lastWatch > 600 then lastWatch = now; watch(open) end
    if first and now > first.till then
      if held[first.key] then later(first.p, 200) end
      first = nil
    end
    if calling then police(now) end
    if along then walkWith(now) end
    for key, h in pairs(held) do
      if h.till and now >= h.till and not (open and open.m.key == key) then
        if h.after == "flee" and not wanted(h.p) then flee(h.p) else free(h.p, h.after == "walk") end
        break                                      -- one at a time: the table changes under our hands
      end
    end
    if not open and not first and not bubble then someone(now) end
  end
  function talk.stop(loaded)                       -- the mod goes: nobody stays frozen, nobody follows. loaded: a load, a death, the other one
    if open then over(open, "stopped") end         -- of the two: the numbers may be other people's now, so nobody is given a task
    hush()
    along, first, calling = nil, nil, nil
    local all = {}
    for _, h in pairs(held) do all[#all + 1] = h.p end
    for _, p in ipairs(all) do if not (loaded and story(p)) then free(p, not loaded) end end
    held = {}
  end
  function talk.strangers() minds, order = {}, {} end      -- after a load the game gives the same numbers to other people
  function talk.forget() minds, order, said, count = {}, {}, {}, 0; if open then over(open, "stopped") end end
  function talk.status()
    if open then return title(open.m) .. ": " .. tr(FEEL[level(open.m)]) end
    return calling and tr("somebody calls the police") or along and title(mind(along.p)) .. ": " .. tr("walks with you") or tr("nobody talks")
  end
  function talk.last() return stats.talks == 0 and tr(stats.last) or stats.last end
  function talk.count() return stats.talks end
  function talk.busy() return open ~= nil end
  function talk.fact(name, value) facts_of[name], worldAt = value, -99999 end
  function talk.near(key, range) return near(key, range) end
  function talk.fits(p) return fits(p) end
  function talk.idle(p) return fits(p) and not held[tostring(p)] end      -- and nobody holds them, not even this mod
  function talk.story(p) return story(p) end       -- somebody of the game's own: left to its own talk options
  function talk.mind(p) return mind(p) end
  function talk.soon() nextFirst = 0 end           -- for the test: somebody speaks up as soon as one fits

  vh.on("menu_opened", function() menuOpen = true end)
  vh.on("menu_closed", function() menuOpen = false end)
  vh.on("wounds", function(_, v) if type(v) == "table" then wounds = {bleed = tonumber(v.bleed) or 0, at = vh.ticks()} end end)
  vh.on("body", function(_, v)
    if type(v) == "table" then body = {blood = tonumber(v.blood) or 0, look = tonumber(v.look) or 100, wet = tonumber(v.wet) or 0, drunk = tonumber(v.drunk) or 0, at = vh.ticks()} end
  end)
  vh.on("reputation", function(_, v) if type(v) == "table" then name = tonumber(v.value) or 50 end end)
  vh.on("event_running", function() trouble = vh.ticks() end)
  -- What happened outside of a conversation: the menu's own talk menu (in a mission) and People answer tell it.
  vh.on("talked", function(_, v)
    if type(v) ~= "table" or v.from == "conversations" or type(v.who) ~= "string" then return end
    local m = mind(v.who)
    m.mood, m.last = clamp(math.floor(tonumber(v.mood) or 0), -4, 4), vh.ticks()
    if v.what == "insult" then m.marks.insulted = vh.ticks() elseif v.what == "threaten" then m.marks.threatened = vh.ticks() elseif v.what == "give" then m.marks.paid = vh.ticks() end
  end)
  local MARKS = {bumped = "bumped", aimed = "aimed", held = "held", saved = "saved", honk = "honked"}
  vh.on("person_said", function(_, v)
    if type(v) ~= "table" or type(v.who) ~= "string" or not MARKS[v.what] then return end
    local m = mind(v.who)
    settle(m)
    if v.what == "aimed" then frighten(m, 2) elseif v.what == "held" then frighten(m, 3) end      -- a gun is no reason to be annoyed: they are afraid
    m.marks[MARKS[v.what]], m.last = vh.ticks(), vh.ticks()
    m.mood = clamp(math.floor(tonumber(v.mood) or m.mood), -4, 4)
  end)
  return talk
end
