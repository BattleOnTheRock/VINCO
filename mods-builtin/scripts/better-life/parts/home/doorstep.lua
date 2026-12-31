-- At your own door: neighbours with a face and a life, the builders at work, how a day begins and ends at home. Part of parts/home
-- (people.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   neighbours  the same face each time. They ask for something small, are away for some days, bring you soup when they like you, and
--               have an opinion of you when the court has spoken. Good ones give their word for you ("vouch_ask" -> "vouch")
--   builders    while a firm works at a home of yours, somebody of it stands at the door: ask, bring coffee, pay for more speed.
--               Their ladder, planks and paint are things of the game beside the door, off until you switch them on
--   morning     after a night at home: coffee on the step, stretch, breakfast next door, or straight out
--   evening     once a day from six o'clock on: cook, music, sit outside, call somebody, early to bed
return function(vh, H, S, P)
  local D = {}
  local W = H.W or load(vh.read_file("window.lua"), "=window")()(vh)      -- one for all files of this part: two questions of it never stand over each other
  local life = vh.store.get("street_life", {})   -- home key#i -> {model, ask = {id, till, sum, done}, n, soup = day, tale, heard = day}
  if type(life) ~= "table" then life = {} end
  local done = vh.store.get("door_day", {})      -- on which day you had them: {morning, evening}
  if type(done) ~= "table" then done = {} end
  local function save() vh.store.set("street_life", life) end
  local function mark(what) done[what] = S.day(); vh.store.set("door_day", done) end
  local function say(text) vh.notify("Homes: " .. text) end
  local function tr(text) return vh.translate and vh.translate(text) or text end
  local function speaks(name, text) vh.notify(name .. ": \"" .. tr(text) .. "\"") end
  local function of(k, i) local id = k .. "#" .. i; if type(life[id]) ~= "table" then life[id] = {} end return life[id] end
  local function byKey(k) for _, h in ipairs(H.mine()) do if H.keyOf(h) == k then return h end end end
  local function pay(sum, what)
    local ok, why = vh.cash_take(sum)
    if not ok then say("not paid - " .. tostring(why)) return false end
    vh.emit("expense", {from = "home", what = what, sum = sum})
    return true
  end

  -- ---------------------------------------------------------------- the face of a neighbour: once found it stays, and it fits the name
  local HER = {Rosa = 1, Marisol = 1, Tanya = 1, June = 1, Denise = 1, Pilar = 1, Yvonne = 1, Carla = 1}
  function D.face(k, i, name)
    local s = of(k, i)
    if s.model then return S.model(s.model) end
    local her = HER[name:match("^%S+")] ~= nil
    for _, p in ipairs(vh.nearby_people(80, 24)) do
      local key = S.alive(p) and vh.model_key(p)
      if key and vh.native("PED::IS_PED_HUMAN", p) and not (vh.story_person and vh.story_person(p)) then
        local model = tostring(vh.model_name(key) or ""):lower()
        if model:find("^a_") and (model:find("^a_f_") ~= nil) == her then s.model = S.keep(p); save() return key end
      end
    end
  end

  -- ---------------------------------------------------------------- what they ask for
  local ASKS = {                                  -- days: when it is looked at; minutes: how long it takes you
    {id = "sugar", text = "This is silly, but I have guests in ten minutes and no sugar.", yes = "Wait, I'll bring you some", no = "I have none either", said = "You are saving my cake!", mood = 8},
    {id = "lift", text = "The new fridge stands in the hall, and the men have left. Could you take the other side?", yes = "On three", no = "My back, sorry", said = "Oof. That is where it stays until I die", mood = 12, minutes = 20},
    {id = "lend", text = "I hate to ask. Could you lend me something until my pay comes?", yes = "Here you are", no = "I'm short myself", said = "You get it back. I promise", mood = 10, lend = 40, days = 2},
    {id = "plants", text = "I'm away for three days. Would you look after my plants?", yes = "Leave me the key", no = "I kill every plant", said = "Water them once, that is all. Thank you!", mood = 6, days = 3},
    {id = "quiet", text = "The baby sleeps at last. Could it stay quiet tonight?", yes = "You won't hear a thing", no = "It is my home, too", said = "Bless you", mood = 6, days = 1},
  }
  local TALE = {                                  -- what goes on in the house, one a visit, always in this order
    "The one upstairs plays the trumpet now. Pray for us.", "Somebody parks on my place every day. I put a flower pot there. They moved it.", "They want to paint the house green. Green!",
    "My niece passed her exam. The first one in the family.", "Did you feel that last night? No? Then it was only my fridge.", "I found a letter from 1986 behind the wallpaper. A love letter. Not to me.",
  }
  local function good(k, i, by) P.mood(k, by, i) end
  local function request(q, h, i, name)
    local k = H.keyOf(h)
    local s = of(k, i)
    s.n = (s.n or 0) + 1
    local a = ASKS[(s.n + i) % #ASKS + 1]
    save()
    local price = a.lend and S.cost(a.lend) or nil
    vh.talk{ped = q.ped, name = name, seconds = 40, level = 3, text = a.text, options = {{id = "yes", text = a.yes, right = price and "$" .. price or nil}, {id = "no", text = a.no}}, on_answer = function(id)
      if id == "no" then return good(k, i, -3) end
      if id ~= "yes" then return end
      if price then
        local ok, why = vh.cash_take(price)
        if not ok then return say("not paid - " .. tostring(why)) end
        vh.emit("untaxed", {amount = -price, what = "lent to a neighbour"})
      end
      good(k, i, a.mood)
      if a.days then s.ask = {id = a.id, till = S.day() + a.days, sum = price}; save() end
      speaks(name, a.said)
      S.deed("favour", {points = 1, seen = "witness"})
      if a.minutes and not H.busy() then H.labour("Carrying a fridge ...", a.minutes, function() end) end
    end}
  end
  -- Talking to them. True when it was taken care of here; false: the short talk of people.lua.
  function D.talk(q, h, i, name, m)
    local k = H.keyOf(h)
    local s, today = of(k, i), S.day()
    if m < 40 then return false end
    if m >= 70 and (not s.soup or math.abs(today - s.soup) > 3) then
      s.soup = today
      save()
      vh.talk{ped = q.ped, name = name, seconds = 40, level = 5, text = "I made too much soup again. You look as if you need it.", options = {{id = "yes", text = "It smells wonderful"}, {id = "no", text = "I have just eaten"}}, on_answer = function(id)
        if id ~= "yes" then return end
        vh.emit("fed", {food = 0.4, drink = 0.2, kind = "cooked", what = "soup from next door"})
        good(k, i, 3)
        vh.emit("diary_line", {from = "home", text = "Soup from " .. name})
      end}
      return true
    end
    if not s.ask and s.asked ~= today and math.random(100) <= 60 then
      s.asked = today
      request(q, h, i, name)
      return true
    end
    s.tale = (s.tale or 0) % #TALE + 1
    save()
    vh.talk{ped = q.ped, name = name, seconds = 40, level = m >= 70 and 5 or 3, text = TALE[s.tale], options = {{id = "more", text = "Go on"}, {id = "you", text = "And how are you?"}, {id = "bye", text = "I have to go"}}, on_answer = function(id)
      if not id then return end
      if id ~= "bye" and s.heard ~= S.day() then s.heard = S.day(); save(); good(k, i, id == "you" and 6 or 4) end
      if id == "you" then speaks(name, m >= 70 and "Better, since you live here" or "Nobody ever asks. I'm all right")
      elseif id == "more" then speaks(name, "That is all I know. But come back on Thursday") end
    end}
    return true
  end

  -- ---------------------------------------------------------------- days
  function D.visit(h)                             -- you come home: the plants are next door
    local k = H.keyOf(h)
    for i = 1, 2 do
      local a = of(k, i).ask
      if a and a.id == "plants" and not a.done then
        a.done = true
        save()
        say("you water the plants of " .. P.neighbour(k, i))
      end
    end
  end
  function D.loud(k)                              -- a party, or music at night
    for i = 1, 2 do local a = of(k, i).ask if a and a.id == "quiet" then a.loud = true end end
    save()
  end
  local function over(k, i, s)                    -- the day has come on which they said they would be back
    local a, name = s.ask, P.neighbour(k, i)
    s.ask = nil
    if a.id == "lend" then
      local _, m = P.neighbour(k, i)
      if m >= 45 and vh.cash_add(a.sum or 0) then
        vh.emit("untaxed", {amount = a.sum, what = "money lent"})
        return speaks(name, "Here is your money. I always pay my debts")
      end
      local n = (tonumber(a.n) or 0) + 1
      if n > 5 and m < 45 then                   -- it does not come any more, and they say so
        return vh.emit("mail", {from = "home", sender = name, subject = "The money", text = "I don't have it, and I won't have it next week. I'm sorry. I should have told you sooner."})
      end
      s.ask = {id = "lend", till = S.day() + 1, sum = a.sum, late = true, n = n}
      if not a.late then vh.emit("mail", {from = "home", sender = name, subject = "The money", text = "I need one more day, maybe two. Please don't be angry."}) end
    elseif a.id == "plants" then
      good(k, i, a.done and 14 or -12)
      vh.emit("mail", {from = "home", sender = name, subject = "Back home", text = a.done and "Everything is green! You are a treasure. There is a cake in front of your door." or "All of them are dead. Even the cactus. I'm not angry. I'm only sad."})
    elseif a.id == "quiet" then
      good(k, i, a.loud and -14 or 6)
      speaks(name, a.loud and "The baby was awake until five. Thank you very much" or "We slept. All of us. Thank you")
    end
  end
  function D.day()                                -- at noon
    local ids = {}
    for id in pairs(life) do ids[#ids + 1] = id end
    for _, id in ipairs(ids) do
      local s, k, i = life[id], id:match("^(.*)#(%d)$")
      if not k or not byKey(k) then life[id] = nil      -- the home is sold: so are its neighbours
      elseif type(s.ask) == "table" then
        if (s.ask.till or 0) - S.day() > 9 then s.ask = nil      -- an older save: that was never asked
        elseif S.day() >= (s.ask.till or 0) then over(k, tonumber(i), s) end
      end
    end
    save()
  end
  vh.on("verdict", function(_, v)                 -- the neighbours read the paper, too
    local by = type(v) == "table" and ({prison = -15, probation = -6, community = -6})[v.result]
    if by then for _, h in ipairs(H.mine()) do P.mood(H.keyOf(h), by) end end
  end)
  vh.on("vouch_ask", function(_, v)               -- whoever likes you well enough gives their word, one a home
    if type(v) ~= "table" or v.id == nil then return end
    local list = {}
    for _, h in ipairs(H.mine()) do
      local best, name = 69, nil
      for i = 1, 2 do local a, m = P.neighbour(H.keyOf(h), i) if m > best then best, name = m, a end end
      if name and #list < 3 then list[#list + 1] = {name = name, from = "neighbour", trust = best} end
    end
    if #list > 0 then vh.emit("vouch", {id = v.id, list = list}) end
  end)

  -- ---------------------------------------------------------------- the builders at the door
  D.SITE = {{"prop_am_stepladder_02a", 2.6, 1.6, 30}, {"prop_am_tool_sawhorse_01a", 3.6, 3.0, 90}, {"prop_am_toolbox_01a", 1.9, 2.8, 0}, {"prop_am_paint_tin_01a", 2.2, 3.5, 0}, {"prop_am_wood_planks_01a", 4.4, 1.8, 90}}
  function D.builder(h, b)                        -- from a timer. B of keep.lua: {firm, till, coffee, hurried}, or {hired} for the renovation
    return P.stands(h, "builder", {pose = ({"clipboard", "workbench", "sweep"})[S.day() % 3 + 1], text = "Talk to the builder", name = "Builder", stay = 240000, right = 2.4, ahead = 2.2, model = "s_m_x_aa_industrialcleaner_00", on_use = function(q)
      local left = b.till and math.max(0, b.till - S.day()) or 1
      local fast, coffee = S.cost(80 + 40 * left), S.cost(12)
      local options = {{id = "ask", text = "How long will it take?"}}
      if not b.coffee then options[#options + 1] = {id = "coffee", text = "Coffee for everybody", right = "$" .. coffee} end
      if left > 1 and not b.hurried then options[#options + 1] = {id = "fast", text = "And if I pay for the evening, too?", right = "$" .. fast} end
      options[#options + 1] = {id = "bye", text = "I won't keep you"}
      vh.talk{ped = q.ped, name = "Builder", seconds = 40, level = 3, text = "Mind the bucket. What do you think of it so far?", options = options, on_answer = function(id)
        if id == "ask" then speaks("Builder", left <= 1 and "Tomorrow at noon we are gone" or "Some days yet. Old walls have a mind of their own")
        elseif id == "coffee" and pay(coffee, "coffee") then
          b.coffee = true
          H.keepWorks()
          speaks("Builder", "Now that is a customer. We will be careful with the pipes")
        elseif id == "fast" and pay(fast, "builders") then
          b.hurried, b.till = true, b.till - 1
          H.keepWorks()
          speaks("Builder", "Then we turn the lights on. A day less")
        end
      end}
    end})
  end
  local site                                      -- {k, set, at}
  local function strike() if site then local s = site; site = nil; S.strike(s.set) end end
  local function things(h, at)                    -- their ladder and planks, a few steps beside the door
    site = {k = H.keyOf(h), at = at}
    local mine, list = site, {}
    for i, t in ipairs(D.SITE) do list[i] = {model = t[1], at = {x = at.x + t[2], y = at.y + t[3], z = at.z}, heading = math.rad(t[4])} end
    vh.after(0, function()
      local set = S.things(list)
      if site ~= mine then return S.strike(set) end
      mine.set = set
      for _, e in ipairs(set or {}) do vh.native("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) end
      vh.log(string.format("home: a building site at %s: %d of %d things stand", mine.k, set and #set or 0, #list))
    end)
  end
  function D.site() return site and site.set and #site.set or 0 end
  function D.tick(p)                              -- every two seconds: the building site comes and goes with you
    local on = H.cfg().site and H.building
    if site then
      local h = byKey(site.k)
      if not on or not h or S.far(p, site.at) > 90 or not H.building(h) or site.set and site.set.over then strike() end
    end
    if site or not on then return end
    for _, h in ipairs(H.mine()) do
      local at = H.door(h)
      if at and S.far(p, at) < 60 and H.building(h) then return things(h, at) end
    end
  end

  -- ---------------------------------------------------------------- how a day begins and ends
  local function pose(name, seconds)              -- a posture for a while; where the game has none it is told only
    local ped = S.me()
    if not ped or S.car(ped) or not S.canPose(name) then return end
    S.pose(ped, name)
    vh.after(seconds * 1000, function() if S.me() == ped then S.still(ped) end end)
  end
  local function friendly(h) for i = 1, 2 do local name, m = P.neighbour(H.keyOf(h), i) if m >= 55 then return i, name end end end
  -- After a night at home; leaving it costs nothing. news, more: the morning report in words for the panel. night: the same for the window,
  -- {lines = {"Money: open bills $42", ...}, slept = "8 hours, in bed"}
  function D.morning(h, news, more, night)
    if not h or done.morning == S.day() or S.hour() < 5 or S.hour() >= 12 or not S.free() then return false end
    local i, name = friendly(h)
    local options = {{id = "coffee", text = "Coffee on the doorstep"}, {id = "stretch", text = "Stretch, then go"}}
    if i then options[3] = {id = "next", text = "Breakfast with " .. name} end
    options[#options + 1] = {id = "out", text = "Straight out"}
    mark("morning")
    local facts = {}
    if night and night.slept then facts[1] = {"Slept", night.slept} end
    for _, line in ipairs(night and night.lines or {}) do
      local from, what = line:match("^(.-): (.+)$")
      facts[#facts + 1] = from and {from, what} or {kind = "text", text = line}
    end
    local clock = string.format("%02d:%02d", vh.native("CLOCK::GET_CLOCK_HOURS"), vh.native("CLOCK::GET_CLOCK_MINUTES"))
    local words = "How does the day begin?"
    return W.decide{title = "Good morning", window = {icon = "home", sub = (h.name and h.name .. ", " or "") .. clock, facts = facts, says = #facts == 0 and nil}, text = (news or "") ~= "" and news .. ". " .. words or words, note = (more or "") ~= "" and more or nil, options = options, confirm = "Let's go", cancel = "Not now", seconds = 40, on_answer = function(id)
      if id == "coffee" then
        pose("drink", 12)
        vh.emit("fed", {food = 0, drink = 0.25, what = "coffee at home"})
        vh.emit("calm", {by = 0.08})
      elseif id == "stretch" then
        pose("stretch", 12)
        vh.emit("calm", {by = 0.05})
      elseif id == "next" then
        vh.emit("fed", {food = 0.45, drink = 0.3, kind = "cooked", what = "breakfast next door"})
        vh.emit("calm", {by = 0.06})
        good(H.keyOf(h), i, 6)
        vh.emit("diary_line", {from = "home", text = "Breakfast with " .. name})
        speaks(name, "Sit down. Eggs, and all the news of the house")
      end
    end} ~= nil
  end
  function D.whyNoEvening(h)
    if not h then return "you are not at home" end
    if S.hour() < 18 and S.hour() >= 3 then return "the evening begins at six" end
    if done.evening == S.day() then return "you had your evening today" end
    if not S.free() then return "not now" end
  end
  function D.evening(h)
    local why = D.whyNoEvening(h)
    if why then return say(why) end
    local k, late = H.keyOf(h), S.hour() >= 22 or S.hour() < 3
    local options = {{id = "cook", text = "Cook something proper", why = not H.has(h, "kitchen") and "There is no kitchen here" or nil}, {id = "music", text = "Music, and loud", right = late and "The neighbours hear it" or nil},
      {id = "outside", text = "Sit outside and watch the street"}, {id = "call", text = "Call somebody"}, {id = "bed", text = "Early to bed"}}
    W.decide{title = "An evening at home", text = "What do you feel like?", options = options, confirm = "That one", cancel = "Nothing", seconds = 40, window = {icon = "home", sub = h.name and (h.name:gsub(" %(.*%)$", "")) or nil, facts = {"What do you feel like?"}, says = false}, on_answer = function(id)
      if not id then return end
      mark("evening")
      vh.emit("diary_line", {from = "home", text = "An evening at home"})
      if id == "cook" then
        H.larder(function(a)
          if a and not a.ok then return H.toast(h) end
          local what = a and type(a.what) == "string" and a.what:sub(1, 40) or nil
          pose("counter", 12)
          vh.emit("fed", {food = 0.6, drink = 0.3, kind = "cooked", what = what or "a proper dinner"})
          vh.emit("calm", {by = 0.1})
          if what then vh.emit("cooked", {from = "home", what = what}); say(what .. ", from your own kitchen") end
        end)
      elseif id == "music" then
        pose("dance", 20)
        vh.emit("calm", {by = 0.18})
        P.mood(k, late and -10 or -3)
        if late then D.loud(k) end
      elseif id == "outside" then
        pose("window", 20)
        vh.emit("calm", {by = 0.12})
        local i, name = friendly(h)
        if i then good(k, i, 3); speaks(name, "Nice evening. Is that chair free?") end
      elseif id == "call" then
        if not vh.has("phone_open") or not vh.phone_open("contacts") then vh.notify("Press the key for the phone apps: whoever you can call is in Contacts") end
      elseif id == "bed" and H.actions.rest then H.actions.rest() end
    end}
  end
  vh.on("player_spawned", function() site = nil end)
  vh.on_stop(strike)
  return D
end
