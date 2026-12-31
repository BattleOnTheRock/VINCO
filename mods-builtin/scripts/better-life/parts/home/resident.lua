-- The other one lives with you: play Jason, and Lucia has a key, or the other way round. Part of parts/home (estate.lua loads it with the
-- files of the app and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing: nobody has seen it in the game yet.
--   who        whoever of the two you do not play, at one home of yours, chosen there ("Who lives here"). Nobody, until you choose it
--   the day    slots of the clock: asleep, in the kitchen, on the sofa, outside, or out, with a note on the door
--   seen       "Show them in the house" is off: then there are only notes and words through the door, and a talk from the page. Switched on, a
--              body of ours with their look stands there, walks between two or three places, sits where "home_things" names seats, looks at you
--   together   a chat, a meal, a film, some quiet, the place to yourself for today; every few days they ask for something
--   good for   the nerves (event "calm", for Needs), and burglars come half as often
-- The real one of the game is never touched, moved or read beyond where they stand. When anything is in doubt nobody is there: hard() ends it
-- at once (a mission, a change of character, the real one or a second body of theirs near by), soft reasons let them walk off, and they are
-- taken away only where you do not look. They come only where you do not look, too, and never in the first 30 s after a load, a mission or
-- a change. Nothing is said about the story, and nothing at a place that belongs to it.
return function(vh, A)
  local R = {}
  local H, S, P = A.H, A.S, A.P
  local MODEL = {lucia = "player_story000_00", jason = "player_story000_01"}
  local NAMES = {jason = "Jason", lucia = "Lucia"}
  local CALM, REAL, LEFT, GONE = 30000, 120, 60, 100      -- ms of quiet after a load, a mission, a change; m to the real one; m until they go in; m until they are gone
  -- Places of the story: Jason's house, Watson Bay twice, Raul's houseboat, the safehouse room of the Starlet, two prisons
  local STORY = {{-2352, -5523}, {-4583, -2946}, {-4988, -3319}, {-785, -1985}, {-5363, 3483}, {-5043, 1677}, {-2775, -2902}}
  local UNARMED = 0x5595784F
  local BAG = {{id = "bread", name = "bread", n = 2}, {id = "potatoes", name = "potatoes", n = 2}, {id = "snacks", name = "snacks", n = 2}}
  S.poses.on_sofa = {"sit_sofa_middle", "wait"}   -- names from the map's own seats (read, not seen)
  S.poses.on_chair = {"sit_chair", "wait"}

  local my = vh.store.get("resident", {})         -- {k, off = day, quiet = minute, wish = {id, day, n}, wished = day, did = {what = day}, told = {what = day}, i, played = {jason = true}}
  if type(my) ~= "table" then my = {} end
  for _, f in ipairs({"did", "told", "played"}) do if type(my[f]) ~= "table" then my[f] = {} end end
  local q                                         -- the person: {ped, ...} of stage.lua, and step, till, turned, leaving
  local quietTill = vh.ticks() + CALM             -- nobody comes before that
  local lastWho, broken, making, panel, shutAt
  local nextLook, nextTry, alone = 0, 0, nil      -- alone: what the last look for a second one of them said
  local things = {}                               -- home key -> {seats = {...}, beds = {...}, pets}, as "home_things" told
  local badSeat = 0                               -- how often a seat did not work
  local visit                                     -- the visit that runs: {at, told, greeted}
  local fact = {}                                 -- what happened lately, for the talk: word -> day
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("home: resident: " .. string.format(...)) end
  local function save() vh.store.set("resident", my) end
  local function tr(t) return vh.translate and vh.translate(t) or t end
  local function cfg() return H.cfg() end
  local function say(t) vh.notify("Homes: " .. t) end

  -- ---------------------------------------------------------------- who and where
  function R.me() local w = S.who() return NAMES[w] and w or nil end
  function R.other() local w = R.me() return w == "jason" and "lucia" or w == "lucia" and "jason" or nil end
  local function name() return NAMES[R.other()] or "The other one" end
  function R.home() return my.k and A.byKey(my.k) or nil end
  function R.lives(h) return h ~= nil and my.k ~= nil and H.keyOf(h) == my.k end
  function R.ofStory(p) for _, s in ipairs(STORY) do if A.flat(p, {x = s[1], y = s[2]}) < 120 then return true end end return false end
  local function here() local h = H.at and H.at() return R.lives(h) and h or nil end      -- you are at the home you share
  local function asked(what, ...)                 -- a native that says yes or no: true also when it cannot be asked, because then it is in doubt
    local ok, v = pcall(n, what, ...)
    return not ok or v ~= false
  end

  -- What ends it at once, wherever you look. nil: nothing.
  function R.hard()
    local ped = S.me()
    if not ped or not S.alive(ped) then return "you are down" end
    if not vh.has("mission") or vh.mission() ~= false then return "a mission" end
    if asked("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") then return "a change of character" end
    if asked("CAM::IS_SCREEN_FADED_OUT") and not H.busy() then return "a dark screen" end
  end
  -- The real one, or a second body with their look (Two lives has one of its own), near you or the home. nil: nobody.
  function R.second()
    local o, p = R.other(), S.me()
    if not o or not p then return "it is not known who you are" end
    local at, h = S.pos(p), R.home()
    local ok, real = pcall(n, "PLAYER::VI_GET_SECONDARY_PLAYER_PED")
    if not ok then return "it is not known where the real one is" end
    if q and real == q.ped then                   -- the game takes ours for its own: never again until the next start
      broken = "The game mixes them up with its own"
      return "taken for the real one"
    end
    if real and real ~= 0 and S.there(real) then
      local there = S.pos(real)
      if not there or S.far(there, at) < REAL or h and S.far(there, H.door(h) or h) < REAL then return "the real one is near" end
    end
    local key = S.model(MODEL[o])
    for _, e in ipairs(vh.nearby_people(120, 48)) do
      if not (q and e == q.ped) and vh.model_key(e) == key then return "there is one of them already" end
    end
  end
  -- Why they do not live here just now, in words for the page. nil: they do.
  function R.why()
    local h, o = R.home(), R.other()
    if not h then return "Nobody" end
    if not o then return "The menu cannot tell whom you play" end
    if not my.played.jason or not my.played.lucia then return "Play " .. NAMES[o] .. " once first" end      -- the story may keep them away: only whom you could play is known to be free
    if R.ofStory(h) then return "This place belongs to the story" end
    if P.tenant(my.k) then return "A tenant lives here" end
    if R.hard() then return "Not just now" end
  end

  -- ---------------------------------------------------------------- their day
  local SLOTS = {{6, 10, "kitchen", 25}, {10, 14, "outside", 45}, {14, 17, "sofa", 50}, {17, 20, "kitchen", 10}, {20, 23, "sofa", 15}}      -- from, to, where, % out
  function R.slot(hour) for i, s in ipairs(SLOTS) do if hour >= s[1] and hour < s[2] then return i, s end end return 0 end
  function R.place(day, hour, wet)                -- "bed", "kitchen", "sofa", "outside" or "out": always the same for the same hours of a day
    if my.off == day then return "out" end
    local i, s = R.slot(hour)
    if i == 0 then return "bed" end
    local where = s[3]
    if fact.storm ~= S.day() and (day * 37 + i * 53) % 100 < s[4] then return "out" end
    if where ~= "outside" and (day + i) % 4 == 0 then where = "outside" end
    if where == "outside" and wet then where = "sofa" end
    return where
  end
  local function wet() return fact.storm == S.day() or (tonumber(n("MISC::GET_RAIN_LEVEL")) or 0) > 0.15 end
  function R.now() return R.place(S.day(), S.hour(), wet()) end
  local DOES = {bed = "asleep", kitchen = "in the kitchen", sofa = "on the sofa", outside = "outside", out = "not at home"}
  function R.text()
    local no = R.why()
    if no then return no end
    return NAMES[R.other()] .. ", " .. tr(DOES[R.now()])
  end

  vh.on("home_things", function(_, v)             -- the furniture you placed: {home, pets, seats, beds}, places {x, y, z, h, chair}
    if type(v) ~= "table" or type(v.home) ~= "string" then return end
    local function places(list)
      local to = {}
      for _, t in ipairs(type(list) == "table" and list or {}) do
        if #to < 12 and type(t) == "table" and tonumber(t.x) and tonumber(t.y) and tonumber(t.z) then
          to[#to + 1] = {x = t.x + 0.0, y = t.y + 0.0, z = t.z + 0.0, h = tonumber(t.h or t.heading), chair = t.chair == true}
        end
      end
      return to
    end
    local pets = v.pets
    things[v.home] = {seats = places(v.seats), beds = places(v.beds), pets = type(pets) == "table" and next(pets) ~= nil or type(pets) == "number" and pets > 0 or pets == true}
  end)

  -- Beside the spot where you arrive, away from where a neighbour or the builders stand.
  local SPOTS = {
    kitchen = {{1.6, 1.4, "drink"}, {-1.4, 1.2, "eat"}}, sofa = {{-1.8, 0.8, "phone"}, {0.8, 2.4, "drink"}},
    outside = {{2.6, -1.4, "phone"}, {-2.6, -1.0, "watering"}, {0.4, 3.0, "stretch"}},
  }
  function R.spots(h, where)                      -- {at, pose, seat, bed, h}; none: there is nowhere for them
    local d, t, list = H.door(h), things[H.keyOf(h)] or {}, {}
    if not d then return list end
    local function near(p) return A.flat(p, d) < 40 and math.abs(p.z - d.z) < 12 end
    if where == "bed" then
      for _, b in ipairs(t.beds or {}) do if near(b) then return {{at = b, pose = "sleep", bed = true, h = b.h}} end end
      return list                                 -- nobody sleeps on their feet: then they are heard, not seen
    end
    if where == "sofa" and badSeat < 2 then
      for _, s in ipairs(t.seats or {}) do if #list < 2 and near(s) then list[#list + 1] = {at = s, pose = s.chair and "on_chair" or "on_sofa", seat = true, h = s.h} end end
    end
    for _, s in ipairs(SPOTS[where] or {}) do if #list < 3 then list[#list + 1] = {at = {x = d.x + s[1], y = d.y + s[2], z = d.z}, pose = s[3]} end end
    return list
  end

  -- ---------------------------------------------------------------- seen or not
  function R.visible(p)                           -- would you see somebody who stands there? In doubt: yes
    if not vh.has("world_to_screen") then return true end
    for _, by in ipairs({{0, 0, 0}, {0, 0, 0.9}, {0, 0, -0.9}, {0.7, 0, 0}, {-0.7, 0, 0}, {0, 0.7, 0}, {0, -0.7, 0}}) do
      if vh.world_to_screen(p.x + by[1], p.y + by[2], p.z + by[3]) ~= nil then return true end
    end
    return false
  end
  local function bodySeen() return R.visible(S.pos(q.ped)) or asked("ENTITY::IS_ENTITY_ON_SCREEN", q.ped) end
  local function shutPanel() if panel then local p = panel panel = nil vh.note_close(p) end end
  local function vanish(why)                      -- at once
    shutPanel()
    local o = q
    if not o then return end
    q = nil
    S.claim(o.ped, false)
    S.leave(o, why, "now")
    log("gone: %s", why)
  end
  function R.go(why)                              -- they walk off, and are taken away where you do not look
    if not q or q.leaving then return end
    shutPanel()
    S.offer(q, nil)
    q.leaving, q.wander = why, 0
    log("they go: %s", why)
  end
  local function leaving(now)
    if not bodySeen() then return vanish(q.leaving) end
    if now < q.wander then return end
    q.wander = now + 20000
    S.still(q.ped)
    n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0)
  end
  local function dressed(ped)                     -- false only when the menu can read the clothes and there are none
    if not vh.has("outfit") then return true end
    local ok, o = pcall(vh.outfit, ped)
    local c = ok and type(o) == "table" and (type(o.pieces) == "table" and #o.pieces or tonumber(o.pieces))
    return c ~= 0
  end
  local function harmless(ped)                    -- nothing happens to them, and they hurt nobody
    n("ENTITY::SET_ENTITY_INVINCIBLE", ped, true)
    n("WEAPON::SET_CURRENT_PED_WEAPON", ped, UNARMED, true, 0, false, false, 0)
    n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", ped)
  end
  R.harmless = harmless
  local function begin(spot)                      -- there: the posture of the place
    local ped = q.ped
    if spot.seat or spot.bed then
      local way = spot.h or n("ENTITY::GET_ENTITY_HEADING", ped) or 0
      n("TASK::TASK_START_SCENARIO_AT_POSITION", ped, vh.joaat(S.poses[spot.pose][1]), {x = spot.at.x, y = spot.at.y, z = spot.at.z}, way, 0, true, false, 0, -1.0, false)
      q.proof = vh.ticks() + 7000
    else S.pose(ped, spot.pose) end
  end
  local function shutByStory(h)                   -- the game keeps a place here closed, or does not say. Asked once a visit
    if shutAt and shutAt.k == my.k then return shutAt.shut end
    local d = H.door(h)
    local ok, list = pcall(vh.places_near, d.x, d.y, d.z, 15)
    local shut = not ok or type(list) ~= "table"
    for _, p in ipairs(not shut and list or {}) do if p.shut then shut = true end end
    shutAt = {k = my.k, shut = shut}
    if shut then log("the story keeps a place here closed, or the game does not say: nobody is shown") end
    return shut
  end
  R.talk = nil
  local function appear(h, where)                 -- from a timer: the game stands still for a moment
    making = nil
    if q or R.hard() or R.second() or not here() or S.room() == 0 then return end
    local me = S.pos(S.me())
    for i, spot in ipairs(R.spots(h, where)) do
      if not R.visible(spot.at) and A.flat(me, spot.at) >= 3 then
        local o = R.other()
        local made, why = S.person{model = MODEL[o], at = spot.at, heading = spot.h or math.atan(-(me.x - spot.at.x), me.y - spot.at.y), name = NAMES[o], text = "Talk", radius = 3, far = GONE,
          on_use = function() R.talk() end,
          gone = function(reason, w)              -- stage.lua let them go (a load, the end, too far): this look never stays behind in the world
            if q ~= w then return end
            q = nil
            shutPanel()
            if S.there(w.ped) then pcall(vh.take_back, w.ped) vh.delete(w.ped) end
            log("no longer ours: %s", reason)
          end}
        if not made then
          if why == "model" then broken = "Your game does not give them" end
          nextTry = vh.ticks() + 60000
          return log("they cannot be put there: %s", tostring(why))
        end
        q = made
        harmless(q.ped)
        S.claim(q.ped)
        if not dressed(q.ped) then
          broken = "The game gives them no clothes"
          return vanish("no clothes: off until the next start")
        end
        if not spot.seat and not spot.bed then n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true) end
        q.home, q.who, q.where, q.i, q.till = my.k, o, where, i, vh.ticks() + 40000 + math.random(30000)
        begin(spot)
        return log("%s is at %s, %s", o, my.k, where)
      end
    end
  end
  function R.whyNotShown()                        -- why there are only words, for the page. nil: they can be seen
    if not cfg().mate then return "Only notes and messages: switched off in the settings" end
    if cfg().people == false then return "Only notes and messages: people at your homes are switched off" end
    return broken
  end

  local function attacked(now)                    -- only what you do counts, not a stranger who bumps into them
    local me = S.me()
    if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q.ped, me, true, true) == true then return true end
    if n("PED::IS_PED_IN_MELEE_COMBAT", me) == true and A.flat(S.pos(me), S.pos(q.ped)) < 2 then return true end
    return n("PED::IS_PED_SHOOTING", me) == true and vh.has("aimed_entity") and vh.aimed_entity(500) == q.ped
  end
  local function live(h, now)                     -- they are there: walk, stand, look
    local ped, p = q.ped, S.pos(S.me())
    local at, door = S.pos(ped), H.door(h)
    if attacked(now) then
      my.off = S.day() save()
      vh.notify(name() .. ": \"" .. tr("Really? I am out for today") .. "\"")
      return R.go("you attacked them")
    end
    if not door or A.flat(at, door) > 45 or at.z < door.z - 15 then return R.go("too far from the home") end
    if q.proof and now >= q.proof then            -- does the seat hold them?
      q.proof = nil
      local spot = R.spots(h, q.where)[q.i]
      if spot and (spot.seat or spot.bed) and not S.runs(ped, spot.pose) then
        badSeat = badSeat + 1
        log("a seat did not work (%d)", badSeat)
        S.pose(ped, "wait")
      end
    end
    local where = R.now()
    if where == "out" then return R.go("they have something to do") end
    local spots = R.spots(h, where)
    if #spots == 0 then return R.go("they go to bed") end
    local quiet = (tonumber(my.quiet) or 0) > S.minute()
    local lies = spots[1].bed == true
    if where ~= q.where then q.where, q.i, q.till = where, 0, now end
    if q.walk then
      local spot = spots[q.i]
      if not spot then q.walk, q.till = nil, now
      elseif A.flat(at, spot.at) < 1.1 or now > q.walk then
        q.walk = nil
        q.till = now + 40000 + math.random(30000)
        if A.flat(at, spot.at) < 2.5 then begin(spot) else S.pose(ped, "wait") end      -- no way there: they stay where they came to
      end
      return
    end
    local d = A.flat(at, p)
    local sits = spots[q.i] and (spots[q.i].seat or spots[q.i].bed)
    if panel or q.till > now and (quiet or lies) then return end
    if q.facing then                              -- they looked at you; back to what they did
      if now >= q.facing then q.facing = nil if spots[q.i] then begin(spots[q.i]) end end
      return
    end
    if d < 3.5 and not q.near and not sits and not quiet then
      q.near, q.facing = true, now + 6000
      S.still(ped)
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, S.me(), 5000, 0.0, 0.0, 0.0)
      if visit and not visit.greeted then visit.greeted = true vh.notify(name() .. ": \"" .. tr(R.hello()) .. "\"") end
      return
    elseif d > 6 then q.near = nil end
    if now >= q.till and #spots > 0 then
      if #spots == 1 and q.i == 1 then q.till = now + 60000 return end
      q.i = q.i % #spots + 1
      local to = spots[q.i].at
      S.still(ped)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", ped, {x = to.x, y = to.y, z = to.z}, 1.0, nil, false, 0, -1.0)
      q.walk = now + 20000
    end
  end

  -- ---------------------------------------------------------------- what they say
  local HELLO = {
    jason = {morning = "Morning. Coffee is hot, the milk is a gamble", day = "There you are. I was about to eat your half", evening = "Long day? Sit down before you fall down", night = "You walk like a burglar. A bad one"},
    lucia = {morning = "Good morning. I have been up for two hours, just so you know", day = "Look who found the door", evening = "Shoes off. I cleaned. Well, I moved things", night = "Do you know what time it is? I do"},
  }
  local function part(hour) return hour >= 5 and hour < 11 and "morning" or hour >= 11 and hour < 17 and "day" or hour >= 17 and hour < 23 and "evening" or "night" end
  function R.hello() return HELLO[R.other() or "jason"][part(S.hour())] end
  local DOOR = {                                  -- heard, not seen
    kitchen = {jason = "In the kitchen! Do not ask what it is going to be", lucia = "I am in the kitchen. Wash your hands first"},
    sofa = {jason = "Back here. I am not asleep, I am thinking", lucia = "In here! And no, I will not move over"},
    outside = {jason = "I am out the back. Bring something cold", lucia = "I am outside, getting some air. The plants say hello"},
    bed = {jason = "Quiet. Some of us are asleep", lucia = "I am asleep. Whatever it is, tomorrow"},
  }
  local NOTE = {
    jason = {"Gone fishing. If I catch nothing, I was never fishing", "Out for a drive. There is half a sandwich, and it is the good half", "Helping somebody with an engine. Back when it runs, or when it does not"},
    lucia = {"Out running. If I am not back by dark, I found a better sofa", "Gone to see somebody about nothing special. Do not touch my leftovers", "At the beach. You could have come. You were not here"},
  }
  local LINES = {                                 -- when it fits, once a day each; the ones without a reason take turns
    jason = {
      storm = "I took the chairs in. One of them fought back", rain = "I like the rain on the roof. I like the roof more", holiday = "A day off. I plan to do nothing, and I am behind already",
      verdict = "I heard how it went in court. You are still here, that is what counts", party = "Next time you have people over, hide my records first", rescue = "They say you helped somebody out there. Good. I will not tell anyone you are nice",
      trouble = "People talk about you out there. I said I had never heard of you", street = "You slept outside? We have a perfectly bad bed right here", job = "You smell like work. Sit down, I will find you something cold",
      pets = "The animal likes me better. I do not make the rules, I just have the snacks", kitchen = "Did you know this kitchen has a drawer that opens? I fixed it. By accident", gym = "I used the training corner. As a coat rack, but still",
      bare = "Nice place. It echoes. We could own a chair, just an idea", alarm = "I learned the code for the alarm. The third time it went off", safe = "I did not count what is in the safe. Twice", friendly = "The one next door waved at me. I waved back. This is how it starts",
      angry = "The neighbours are not happy with us. I tried smiling. It made it worse",
      morning = {"I made toast. We do not have to call it that", "The sun was up before me. Show-off"}, day = {"I have been looking at that wall. It is not straight. Now you will see it, too", "Quiet out there today. I do not trust it, but I enjoy it"},
      evening = {"This is the best hour. Nothing works any more and nobody minds", "I had a whole plan for tonight. Then I sat down"}, night = {"Cannot sleep. The fridge hums, and it knows only one song", "Go to bed. I will watch the street, with my eyes shut"},
    },
    lucia = {
      storm = "I have candles, water and an opinion about the windows", rain = "If this goes on I will teach the street to swim", holiday = "A holiday. I gave myself the whole day and already want it back",
      verdict = "I know what the judge said. Eat something first, then be angry", party = "Your guests left a shoe. One. I have so many questions", rescue = "I heard you did something kind. Are you ill?",
      trouble = "Three people described you to me today. All of them got the hair wrong", street = "You slept in the street? We have a door. It even has a key", job = "Work is written all over you. Shower, then you tell me",
      pets = "We have talked, the animal and I. You are third in this house", kitchen = "I put the kitchen in order. You will never find anything again", gym = "I beat your record in the training corner. There was no record? There is now",
      bare = "I like empty rooms. But this one could at least offer me a chair", alarm = "The alarm and I had words. It lost", safe = "A safe. Very grown up. Try not to say the number out loud when you open it", friendly = "Next door asked if we need anything. I said no. I meant sugar",
      angry = "Next door does not greet any more. Whatever you did, do less of it",
      morning = {"I did fifty push-ups. You did what, blink?", "Coffee first, then words. That was already too many"}, day = {"I found your list of things to do. I added sleep", "I could get used to a day where nobody shouts"},
      evening = {"Look at that light. For ten minutes this town looks innocent", "Tell me something good. It can be small"}, night = {"I counted the cracks in the ceiling. We have nine. Ten, if you slam the door", "You are awake, too? Then at least we are both wrong"},
    },
  }
  R.LINES = LINES
  local ORDER = {"storm", "verdict", "street", "trouble", "rescue", "party", "job", "holiday", "rain", "angry", "bare", "pets", "friendly", "kitchen", "gym", "alarm", "safe"}
  local function true_(what, h)                   -- is there a reason to say it?
    local today = S.day()
    if what == "rain" then return wet() and fact.storm ~= today end
    if what == "pets" then return (things[my.k] or {}).pets == true or H.dog and H.dog() end
    if what == "bare" then return R.count(h) < 2 end
    if what == "kitchen" or what == "gym" or what == "alarm" or what == "safe" then return H.has(h, what) end
    if what == "friendly" or what == "angry" then
      local _, a = P.neighbour(my.k, 1)
      if what == "friendly" then return a >= 70 end
      return a < 25
    end
    local d = fact[what]
    return d ~= nil and today - d >= 0 and today - d <= 1
  end
  function R.chat(h)                              -- the next thing they have to say
    local mine, today = LINES[R.other()], S.day()
    for _, what in ipairs(ORDER) do
      if my.told[what] ~= today and true_(what, h) then
        local again = what ~= "storm" and what ~= "rain" and not fact[what] and my.told[what] and today - my.told[what] >= 0 and today - my.told[what] < 6      -- the kitchen is no news every day
        if not again then my.told[what] = today save() return mine[what] end
      end
    end
    my.i = (tonumber(my.i) or 0) + 1
    save()
    local list = mine[part(S.hour())]
    return list[my.i % #list + 1]
  end
  vh.on("storm_state", function(_, v) if type(v) == "table" then fact.storm = v.state == "on" and S.day() or nil end end)
  vh.on("city_day", function(_, v) if type(v) == "table" then fact.holiday = v.holiday and S.day() or nil end end)
  vh.on("verdict", function() fact.verdict = S.day() end)
  vh.on("home_party", function(_, v) if type(v) == "table" and v.k == my.k then fact.party = S.day() end end)
  vh.on("job_over", function() fact.job = S.day() end)
  vh.on("slept", function(_, v) if type(v) == "table" and (v.place == "street" or v.place == "rain") then fact.street = S.day() end end)
  vh.on("deed", function(_, v)                    -- what nobody saw nobody tells them
    if type(v) ~= "table" or v.seen == nil or v.seen == "nobody" then return end
    local points = tonumber(v.points) or 0
    if points >= 2 then fact.rescue = S.day() elseif points <= -3 then fact.trouble = S.day() end
  end)

  -- ---------------------------------------------------------------- what they ask for
  local EVERY, WAITS = 3, 4                       -- days between two wishes, and how long one stands
  local WISH = {
    shop = {jason = "We are out of everything but mustard. Can you bring something to eat?", lucia = "The fridge is a lamp with a door. Can you do the shopping?"},
    furniture = {jason = "Could we get something for the living room? I am tired of the floor", lucia = "This room needs something. Anything. Surprise me, but not with a plant"},
  }
  local DONE = {shop = {jason = "You went shopping. I take back half of what I said", lucia = "Real food! Come here, you hero of the checkout"}, furniture = {jason = "Now that is a room. I may never leave it", lucia = "Look at that. We live somewhere now"}}
  function R.count(h)                             -- what stands in the home
    local t = things[H.keyOf(h)] or {}
    local c = #(t.seats or {}) + #(t.beds or {})
    for _, e in ipairs(H.extras) do if H.has(h, e[1]) then c = c + 1 end end
    return c
  end
  function R.once(what, by)                       -- a kindness counts once a day
    if my.did[what] == S.day() then return false end
    my.did[what] = S.day()
    save()
    if by then vh.emit("calm", {by = by}) end
    return true
  end
  local function speak(text)                      -- beside them when they are there, else a line in the corner
    if q and not q.leaving and S.alive(q.ped) then vh.talk{ped = q.ped, name = name(), text = text, seconds = 8}
    else vh.notify(name() .. ": \"" .. tr(text) .. "\"") end
  end
  local function fulfil(id)
    if not my.wish or my.wish.id ~= id or not R.other() then return end
    my.wish = nil
    my.wished = S.day()
    save()
    vh.emit("calm", {by = 0.12})
    vh.emit("diary_line", {from = "home", text = id == "shop" and "Did the shopping for the two of us" or "Something new for our living room"})
    vh.notify(name() .. ": \"" .. tr(DONE[id][R.other()]) .. "\"")
  end
  vh.on("groceries", function(_, v) if type(v) == "table" and v.where == "home" and R.home() then fulfil("shop") end end)
  local function needs() return vh.has("better.running") and vh.better.running("needs") == true end      -- without that part nobody keeps a kitchen
  local function wishes(h)                        -- at home, once a visit
    local today, w = S.day(), my.wish
    if w and (today < w.day or today - w.day > WAITS) then      -- an older save, or you never did: they saw to it, without a word
      my.wish, my.wished = nil, today
      save()
      w = nil
    end
    if w then if w.id == "furniture" and R.count(h) > (tonumber(w.n) or 0) then fulfil("furniture") end return end
    if my.wished and today >= my.wished and today - my.wished < EVERY then return end
    if not my.wished or today < my.wished then my.wished = today save() return end      -- they have only just moved in
    local id = (today % 2 == 0 or not needs()) and R.count(h) < 6 and "furniture" or "shop"
    if id == "shop" and not needs() then return end      -- nobody keeps a kitchen
    my.wish = {id = id, day = today, n = R.count(h)}
    save()
    return WISH[id][R.other()]
  end

  -- ---------------------------------------------------------------- together
  function R.whyNoTalk()
    local no = R.why()
    if no then return no end
    if not here() then return "You are not at home" end
    if not S.free() then return "Not now" end
    local where = R.now()
    if where == "out" then return "Not at home" elseif where == "bed" then return "Asleep. Try after six" end
  end
  local function eat(h)
    H.larder(function(a)
      if here() ~= h or R.whyNoTalk() then return end
      if a and not a.ok then return H.toast(h) end
      R.once("eat", 0.12)
      local what = a and type(a.what) == "string" and a.what:sub(1, 40) or nil
      if q and not q.leaving and not q.walk then S.pose(q.ped, "eat") q.till = vh.ticks() + 20000 end
      vh.emit("fed", {food = 0.6, drink = 0.4, kind = "cooked", what = what or "dinner for two"})
      if what then vh.emit("cooked", {from = "home", what = what}) end
      speak(R.other() == "lucia" and "It is good. Do not look so surprised" or "I would order this. I would even tip")
    end)
  end
  local function film()
    if H.busy() then return say("not now") end
    R.once("film")
    H.labour("A film for two ...", 110, function()
      vh.emit("calm", {by = 0.2})
      vh.emit("diary_line", {from = "home", text = "Watched a film at home, the two of us"})
      vh.after(2500, function() if R.other() and here() then speak(R.other() == "lucia" and "I knew it was the uncle. It is always the uncle" or "I was not asleep. I listened to the film") end end)
    end)
  end
  R.ACTS = {
    chat = function(h) speak(R.chat(h)) if R.once("chat", 0.06) then log("a talk") end end,
    eat = eat, film = film,
    quiet = function()
      my.quiet = S.minute() + 180
      save()
      speak(R.other() == "lucia" and "Fine. I will be loud on the inside" or "Say no more. I was never here")
    end,
    shop = function()                             -- they go, you pay
      if not needs() then return say("switch on the part Needs, it keeps the kitchen") end
      local price = S.cost(40)
      local ok, why = vh.cash_take(price)
      if not ok then return say("not paid - " .. tostring(why)) end
      vh.emit("expense", {from = "home", what = "groceries", sum = price, kind = "food"})
      vh.emit("groceries", {list = BAG, where = "home"})
      fulfil("shop")
    end,
    off = function()
      my.off = S.day()
      save()
      speak(R.other() == "lucia" and "The whole place for you? Do not get used to it" or "I will find something to do. Something always finds me")
      vh.after(4000, function() R.go("sent away for today") end)
    end,
  }
  function R.options(h)
    local today, list = S.day(), {{id = "chat", text = "How are things?"}}
    list[2] = {id = "eat", text = "Let us eat something", why = not H.has(h, "kitchen") and "There is no kitchen here" or my.did.eat == today and "You had your meal together today" or nil}
    list[3] = {id = "film", text = "A film, the two of us", why = my.did.film == today and "One film a day is enough" or nil}
    if my.wish and my.wish.id == "shop" then list[#list + 1] = {id = "shop", text = "Here is money for the shopping", right = "$" .. S.cost(40), why = not needs() and "Switch on the part Needs, it keeps the kitchen" or nil} end
    list[#list + 1] = {id = "quiet", text = "I need some quiet", why = (tonumber(my.quiet) or 0) > S.minute() and "They are quiet already" or nil}
    list[#list + 1] = {id = "off", text = "Can I have the place to myself today?"}
    list[#list + 1] = {id = "bye", text = "See you later"}
    return list
  end
  function R.talk()
    if panel then return end
    local no = R.whyNoTalk()
    if no then return say(no) end
    local h, who = here(), R.other()
    local wish = my.wish and WISH[my.wish.id][who]
    if q and not q.leaving and not q.walk then S.still(q.ped) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, S.me(), 5000, 0.0, 0.0, 0.0) q.facing = vh.ticks() + 9000 end
    panel = vh.talk{ped = q and not q.leaving and q.ped or nil, name = NAMES[who], text = wish or R.hello(), level = 5, seconds = 30, options = R.options(h), on_answer = function(id)
      panel = nil
      if R.ACTS[id] and R.other() == who and here() == h and not R.whyNoTalk() then R.ACTS[id](h) end
    end}
  end

  local function arrive(h)                        -- you come home: a note, a word through the door, what they need
    if visit.told or not S.free() or H.busy() or R.whyNoTalk() == "Not now" then return end
    visit.told = true
    local where, who = R.now(), R.other()
    local hour = S.day() * 100 + (R.slot(S.hour()))
    if my.heard ~= hour then                      -- in and out of the door: once for the same hours
      my.heard = hour
      save()
      if where == "out" then
        if my.off ~= S.day() then vh.note{kind = "info", title = "A note on the door", text = "\"" .. tr(NOTE[who][S.day() % #NOTE[who] + 1]) .. "\" - " .. NAMES[who], seconds = 14} end
      elseif R.whyNotShown() or where == "bed" and #R.spots(h, "bed") == 0 then vh.notify(name() .. ": \"" .. tr(DOOR[where][who]) .. "\"") end
      if where ~= "out" then R.once("home", 0.05) end
    end
    if where == "out" or where == "bed" then return end
    local wish = wishes(h)
    if wish then vh.after(6000, function() if R.other() == who and here() and my.wish then vh.notify(NAMES[who] .. ": \"" .. tr(wish) .. "\"") end end) end
  end

  -- ---------------------------------------------------------------- choosing
  function R.whyNot(h)                            -- why nobody can move in here
    if not R.other() then return "The menu cannot tell whom you play" end
    if h.land then return "Nobody lives there" end
    if R.ofStory(h) then return "This place belongs to the story" end
    if P.tenant(H.keyOf(h)) then return "A tenant lives here" end
  end
  function R.moveIn(h)
    local no = R.whyNot(h)
    if no then return vh.notify(no) end
    if R.lives(h) then return end
    if q then R.go("they move") end
    my.k, my.off, my.quiet, my.wish, my.wished, my.heard = H.keyOf(h), nil, nil, nil, S.day(), nil
    save()
    visit, shutAt = nil, nil
    log("%s lives at %s now", R.other(), my.k)
    say(name() .. " has a key now: " .. A.short(h))
  end
  function R.moveOut(why)
    if not my.k then return end
    log("nobody lives at %s any more: %s", my.k, why)
    my.k, my.off, my.quiet, my.wish, my.heard = nil, nil, nil, nil, nil
    save()
    visit, shutAt = nil, nil
    R.go(why)
  end
  local function out() local who = name() R.moveOut("moved out") say(who .. " gave the key back. No hard feelings") end
  function R.page(k, h)                           -- in the app Homes
    local page = {title = "Who lives here"}
    local mine = R.lives(h)
    A.add(page, {kind = "head", text = A.short(h), right = mine and name() or "Nobody", sub = mine and R.text() or nil})
    if mine then
      A.add(page, {kind = "button", text = "Talk to them", why = R.whyNoTalk(), on = function() R.talk() end}, {kind = "button", text = "Move out", confirm = "Take the key back?", on = out})
      local no = R.whyNotShown()
      if no then A.add(page, {kind = "text", text = no}) end
    else
      A.add(page, {kind = "button", text = "Give the other one a key", why = R.whyNot(h), on = function() R.moveIn(h) end})
      if my.k and R.home() then A.add(page, {kind = "text", text = "They live somewhere else now. One home at a time."}) end
    end
    return A.add(page, {kind = "text", text = "In testing. Whoever of the two you do not play. Never in a mission, and never where the story has something to do with it. Burglars come half as often, and coming home calms you."})
  end
  function R.rows(page, at)                       -- the same on the page Homes. at: the home you stand at, or nil
    page:status("Lives with you", function() return R.text() end)
    page:action("Give the other one a key to this home", function() local h = at() if h then R.moveIn(h) else say("stand at one of your homes") end end)
    page:help("In testing. Play Jason, and Lucia lives there, or the other way round. One home at a time. Never in a mission and never at a place of the story. Notes and messages, until you switch on \"Show them in the house\".")
    page:action("Talk to whoever lives with you", function() R.talk() end)
    page:action("Move out: take the key back", function() if my.k then out() else say("nobody lives with you") end end)
  end
  local risk = P.risk
  P.risk = function(h) return risk(h) * (R.lives(h) and not R.why() and 0.5 or 1) end      -- somebody is there

  -- ---------------------------------------------------------------- twice a second
  function R.beat()
    if vh.paused() then return end
    local now, who = vh.ticks(), S.who()
    if who ~= lastWho then                        -- another one is played: never two of one
      if lastWho ~= nil then quietTill = math.max(quietTill, now + CALM) end
      lastWho = who
      vanish("another one is played")
      visit, alone, nextLook = nil, nil, 0
    end
    local no = R.hard()
    if no then
      if no ~= "you are down" then quietTill = math.max(quietTill, now + CALM) end
      visit = nil
      return vanish(no)
    end
    if NAMES[who] and now >= quietTill and not my.played[who] then my.played[who] = true save() end
    if not my.k and not q then return end
    local h = R.home()
    if my.k and not h then R.moveOut("the home is no longer yours") end
    if q or h and here() then
      if now >= nextLook then nextLook, alone = now + 2000, R.second() end
      if alone then vanish(alone) end
    end
    if q and (q.leaving or not h) then if not q.leaving then R.go("no home") end return leaving(now) end
    if q and not S.there(q.ped) then return vanish("lost") end
    if not h or R.why() then if q then R.go("not just now") end visit = nil return end
    local p = S.me() and S.pos(S.me())
    local near = here() ~= nil
    if near then
      visit = visit or {at = now}
      visit.at = now
      if now >= quietTill and not alone then arrive(h) end
    elseif visit and now - visit.at > 60000 then visit, shutAt = nil, nil end
    if q then
      if R.whyNotShown() then return R.go("switched off") end
      if q.home ~= my.k then return R.go("they moved") end
      if (tonumber(n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me())) or 0) > 0 then quietTill = math.max(quietTill, now + CALM) return R.go("the police") end
      if S.far(p, H.door(h) or h) > LEFT then return R.go("you left") end
      return live(h, now)
    end
    if not near or alone or making or now < quietTill or now < nextTry or R.whyNotShown() or not S.free() or H.busy() or P.door or S.car(S.me()) or not H.door(h) then return end
    local where = R.now()
    if where == "out" or shutByStory(h) then return end
    if #R.spots(h, where) == 0 then return end
    making, nextTry = true, now + 1000
    vh.after(0, function() appear(h, where) end)
  end
  vh.every(500, R.beat)
  vh.every(100, function()                        -- a change of character or a mission does not wait for the next beat
    if q and (asked("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or vh.mission() ~= false) then quietTill = math.max(quietTill, vh.ticks() + CALM) vanish("a mission or a change of character") end
  end)
  vh.on("player_spawned", function()              -- a load: stage.lua has let them go, and the older save has its own word on who lives where
    q, panel, making, visit, shutAt, alone = nil, nil, nil, nil, nil, nil
    fact = {}
    quietTill = vh.ticks() + CALM
  end)
  vh.on_stop(function() vanish("the end") end)
  return R
end
