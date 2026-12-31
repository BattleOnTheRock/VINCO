-- Land, water and air: airfields, helipads, stands, docks, boathouses, shop units and plots of the agency (grounds.txt, h.land). Buying,
-- mortgage, faults, builders, forced sales and selling are the agency's; here is what you do with them. Part of parts/home (estate.lua
-- loads it and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   stand      planes, helicopters and boats of yours stand here free of charge. Where exactly, you choose on the spot: the mod looks at
--              the ground there (slope, water), for nobody has measured these places. Without a choice it is worked out from the map
--   let        a decision: for yourself, or let out for a daily rent. Let out it is nobody's free stand
--   guests     now and then somebody asks for it for some days: ask what for, ask for more, say no. Some pay in cash and say little;
--              the police may come and look, unless you have cameras at the gate
--   round      once a day on foot: three looks round the place. It takes wear away, and you find something now and then
--   events     "estate_places" on "estate_places_ask", when something changes and after a load; "estate_guests" says what stands there;
--              "my_cars" which of your cars stand at a home (docs/lua-api.md). Everything works without the mods behind them
-- Where you may go on an airfield is the matter of My plane ("airside"), not of this file. Nothing of it was seen in the game yet.
return function(vh, A)
  local H, S, G = A.H, A.S, {}
  local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
  local add, money, short, K = A.add, A.money, A.short, A.keep
  local guests, cars = {}, {}                     -- from other mods: sender -> {{place, name}}; sender -> {{name, x, y}}
  local pays = {}                                 -- key -> what a guest pays today
  local trail = {}                                -- where you walked on this ground: {k, list = {{x, y, z}}}
  local round                                     -- the one you are walking: {h, i, x, y, find, note}
  local told, tellAt, stars = nil, 0, false
  local AIR, WATER = {airstrip = true, helipad = true, hangar = true}, {dock = true, boathouse = true}
  local GAP = {small = 14, medium = 24, large = 40}      -- metres from one stand to the next
  local STEEP = 0.12                              -- metres up for one metre along: too much to park on

  local function n(name, ...)                     -- nil when this build of the game has no such function
    local ok, v = pcall(vh.native, name, ...)
    if ok then return v end
  end
  local function of(h) return K.of(H.keyOf(h)) end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function section(t) return {kind = "section", text = t} end
  local function button(t, on, o) o = o or {}; return {kind = "button", text = t, why = o.why, confirm = o.confirm, on = on} end
  local function mission() return vh.has("mission") and vh.mission() ~= false end
  local function own(h) return h.land and H.owned()[h.id] == true end
  local function lands() local list = {}; for _, h in ipairs(H.all()) do if h.land then list[#list + 1] = h end end return list end
  local function wet(h) return WATER[h.kind] or h.kind == "plot" end      -- what stands there swims

  -- ---------------------------------------------------------------- what stands where
  function G.count(h)                             -- how many of yours may stand there
    if not h.fits or h.kind == "plot" and not K.has(h, "jetty") then return 0 end
    return h.rooms + (K.has(h, "second") and 1 or 0)
  end
  local roads = {}                                -- id -> {h, next time to ask}
  local function heading(h)                       -- radians, along the nearest road; 0 without one
    local r = roads[h.id]
    if not r or not r.h and vh.ticks() >= r.at then
      local _, degrees = nil, nil
      if vh.has("road_near") then _, degrees = vh.road_near({x = h.x, y = h.y, z = h.z}, 80) end
      r = {h = degrees and math.rad(degrees) or nil, at = vh.ticks() + 60000}      -- far away the roads may not be there yet
      roads[h.id] = r
    end
    return r.h or 0
  end
  function G.spots(h)                             -- {x, y, z, h, size, chosen}: yours, and the missing ones beside the first
    local list, mine = {}, of(h).spots or {}
    local first = mine["1"] or {x = h.x, y = h.y, z = h.z, h = G.count(h) > 0 and heading(h) or 0}
    for i = 1, G.count(h) do
      local s = mine[tostring(i)]
      local off = (i - 1) * GAP[h.fits]
      list[i] = {x = s and s.x or first.x + math.cos(first.h) * off, y = s and s.y or first.y + math.sin(first.h) * off, z = s and s.z or first.z, h = s and s.h or first.h, size = h.fits, chosen = s ~= nil or nil}
    end
    return list
  end
  local function slope(at)                        -- by your own steps round it; nil: you have not walked there
    local worst
    for _, q in ipairs(trail.list or {}) do
      local d = A.flat(q, at)
      if d >= 4 and d <= 25 then worst = math.max(worst or 0, math.abs(q.z - at.z) / d) end
    end
    return worst
  end
  function G.why(h, i)                            -- why nothing can stand where you are now
    local ped, p = A.me()
    if not p or A.flat(p, h) > h.r + (h.kind == "plot" and 60 or 0) then return "Not at this place" end
    local car = S.car(ped)
    if car and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 1 then return "Stop first" end
    if wet(h) then
      local boat = car and n("VEHICLE::IS_THIS_MODEL_A_BOAT", vh.model_key(car) or 0) == true
      if not boat or n("ENTITY::IS_ENTITY_IN_WATER", car) ~= true then return "Come in a boat, and lie where it should lie" end
    else
      if n("ENTITY::IS_ENTITY_IN_WATER", car or ped) == true then return "Here is water" end
      if (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car or ped, false) or 0) > 5 then return "Not in the air" end
      if (slope(p) or 0) > STEEP then return "Too steep here" end
    end
    for j, s in pairs(of(h).spots or {}) do if tonumber(j) ~= i and A.flat(s, p) < GAP[h.fits] * 0.6 then return "Too close to the other one" end end
    return nil
  end
  function G.choose(h, i)
    local why = G.why(h, i)
    if why then return A.say(short(h) .. " - " .. why:sub(1, 1):lower() .. why:sub(2)) end
    local ped, p = A.me()
    local e, s, up = S.car(ped) or ped, of(h), slope(p)
    s.spots = s.spots or {}
    s.spots[tostring(i)] = {x = p.x, y = p.y, z = p.z, h = n("ENTITY::GET_ENTITY_HEADING", e) or 0}      -- the game's own: radians
    K.keepWorks()
    vh.log(string.format("home: stand %d of %s at %.1f, %.1f, %.1f, heading %.2f, %.0f m from the map's place, %s", i, h.id, p.x, p.y, p.z, s.spots[tostring(i)].h, A.flat(p, h), wet(h) and "a boat swims there" or up and string.format("slope %.0f %%", up * 100) or "slope not known"))
    A.say(short(h) .. (wet(h) and " - your boat lies here from now on" or " - this is the stand now"))
    G.tell()
  end

  -- ---------------------------------------------------------------- what the other mods hear
  local function list()
    local out = {}
    for _, h in ipairs(lands()) do
      if not H.let(h) then
        local spots, jetty = G.spots(h), h.kind == "plot"
        local at = spots[1] or {h = 0}
        out[#out + 1] = {id = h.id, kind = h.kind, name = short(h), x = h.x, y = h.y, z = h.z, h = at.h, r = h.r, spots = jetty and {} or spots, free = true}
        if jetty and #spots > 0 then out[#out + 1] = {id = h.id .. ":jetty", kind = "dock", name = short(h), x = at.x, y = at.y, z = at.z, h = at.h, r = 120, spots = spots, free = true} end
      end
    end
    return out
  end
  function G.tell(again)
    local all, sign = list(), {whose.now() or "you"}
    for _, e in ipairs(all) do
      sign[#sign + 1] = e.id
      for _, s in ipairs(e.spots) do sign[#sign + 1] = string.format("%.0f %.0f %.1f", s.x, s.y, s.h) end
    end
    sign = table.concat(sign, ";")
    if not again and sign == told then return end
    if not again and told == nil and #all == 0 then told = sign return end      -- nobody has to hear that there is nothing
    told = sign
    vh.emit("estate_places", {from = "home", who = whose.now() or "you", list = all})
  end
  vh.on("estate_places_ask", function() G.tell(true) end)
  whose.turn(function() G.tell() end)
  local function heard(to) return function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    local rows = {}
    for i, e in ipairs(v.list) do if type(e) == "table" and i <= 40 then rows[#rows + 1] = e end end
    to[tostring(v.from or "?")] = rows
  end end
  vh.on("estate_guests", heard(guests))
  vh.on("my_cars", heard(cars))
  vh.after(5000, function() vh.emit("my_cars_ask", {}) end)

  function G.standing(h)                          -- the names of what is yours and stands there
    local out = {}
    for _, rows in pairs(guests) do
      for _, e in ipairs(rows) do if h.id and (e.place == h.id or e.place == h.id .. ":jetty") then out[#out + 1] = tostring(e.name or "Something of yours") end end
    end
    local count = #out
    local door = not h.land and H.door(h) or h
    for _, rows in pairs(cars) do
      for _, c in ipairs(rows) do
        local x, y = tonumber(c.x), tonumber(c.y)
        if x and y and c.state ~= "you" and math.min(A.flat(h, {x = x, y = y}), A.flat(door, {x = x, y = y})) <= 40 then out[#out + 1] = tostring(c.name or "A car") end
      end
    end
    return out, count                             -- all of them; how many are planes and boats, or a shop
  end
  function G.here(page, h, always)                -- "What stands here"
    local names, first = G.standing(h), true
    for i, name in ipairs(names) do
      if first then first = false; add(page, section("What stands here")) end
      if i <= 8 then add(page, {text = name, right = "yours", tone = "good"}) end
    end
    if first and always then add(page, section("What stands here"), text("Nothing of yours at the moment.")) end
  end

  -- ---------------------------------------------------------------- somebody asks for it
  -- who, what they want, what they say when you ask, days, share of the price a day, wear a day, shady
  local ASKS = {
    air = {
      {"A visiting pilot", "I fly a small plane and need a stand for a few days. I sweep up behind me.", "I count birds from above. Dull work, good coffee.", 3, 0.02, 1},
      {"The flying club", "We would like to hold our fly-in at your place. One day, many people, a lot of cake.", "Forty guests, two grills, one band. The grass will know about it.", 1, 0.05, 9},
      {"A film crew", "We need your place as a background. It has the right kind of rust.", "A commercial for chewing gum. Nobody explodes, we promise.", 2, 0.035, 4},
      {"A man without a name", "One landing, after midnight. You have seen nothing, and I pay now, in cash.", "Flowers. Let us say it is flowers.", 1, 0.08, 1, true},
    },
    water = {
      {"A skipper", "My mast is broken. Could I lie here until the new one comes?", "I sail alone since spring. The boat talks enough for two.", 3, 0.02, 1},
      {"The angling club", "Our cup is on Sunday, and your place has the fish. May we?", "Thirty rods, and nobody says a word until noon. After that, everybody does.", 1, 0.05, 7},
      {"A film crew", "We need water behind our actors. Yours looks expensive.", "She leaves him on a jetty. We need two days for that.", 2, 0.035, 4},
      {"Two quiet men", "A boat comes at night and is gone before the sun. We pay now, in cash.", "Fish. What else comes out of the sea?", 1, 0.08, 1, true},
    },
    shop = {
      {"Ida, a baker", "My oven is too small for my street. Could I bake here for a week?", "Rye, mostly. And something with guava that people queue for.", 7, 0.02, 1},
      {"A phone repairer", "I need a table, a lamp and people with broken screens. A week, to begin with.", "Everybody drops it. Nobody says how.", 7, 0.024, 1},
      {"A collector of art", "Paintings hang here for a week. Few visitors, please, and I pay now, in cash.", "It is about the frames, not about the pictures. You would not understand.", 7, 0.03, 0.5, true},
    },
    plot = {
      {"A family with a tent", "We looked for a quiet place for some nights. May we stay here?", "The children want to see stars. The city has none left.", 3, 0.02, 1},
      {"A beekeeper", "Six hives, one week, and nobody bothers them. You get honey, too.", "They like it warm and boring. So do I.", 6, 0.015, 0},
      {"Friends of loud music", "One night, one stage, a few hundred people. We clean up. Mostly.", "The bass goes from nine to five. Bring something for your ears.", 1, 0.09, 16},
      {"A driver with barrels", "They stay under a sheet for some days. I pay now, in cash.", "Rainwater. Very old rainwater.", 3, 0.05, 2, true},
    },
  }
  G.ASKS = ASKS
  local function group(h) return AIR[h.kind] and "air" or WATER[h.kind] and "water" or h.kind end
  local function whom(h, a) return ASKS[group(h)][a.i] end
  function G.request(h, i, o)                     -- somebody asks; everything that chance decides is decided here
    o = o or {}
    local w = ASKS[group(h)][i]
    of(h).ask = {i = i, sum = math.max(60, math.min(2500, math.floor((h.price * w[5]) / 10 + 0.5) * 10)), days = w[4], till = S.day() + 2,
      limit = o.limit or 1.05 + math.random() * 0.4, caught = o.caught, grudge = o.grudge}
    if o.caught == nil then of(h).ask.caught = math.random(100) <= 35 end
    if o.grudge == nil then of(h).ask.grudge = math.random(100) <= 25 end
    K.keepWorks()
    A.letter("somebody asks for your place", short(h) .. ": " .. w[1] .. ", " .. money(of(h).ask.sum) .. " a day. They wait two days for your answer.", "ask:" .. h.id)
    A.say(short(h) .. " - somebody asks for it: " .. w[1])
  end
  local function start(h, a)
    local s, w = of(h), whom(h, a)
    s.ask, s.guest = nil, {i = a.i, sum = a.sum, left = a.days, caught = a.caught or nil, days = a.days}
    if w[7] then                                  -- cash, all of it now
      s.guest.sum = 0
      A.owe(math.min(5000, a.sum * a.days), "Paid in cash: " .. short(h), "dirty")
    end
  end
  function G.answer(h, id)                        -- yes, more, what, no, tell -> what they say to it, and whether that was all
    local s = of(h)
    local a = s.ask
    if not a then return nil, true end
    local w, said, over = whom(h, a), nil, true
    if id == "yes" then
      start(h, a)
      said = "Thank you. You will hardly notice us."
    elseif id == "more" then
      if a.limit >= 1.25 then a.sum, a.raised, over = math.floor(a.sum * 1.25 / 10 + 0.5) * 10, true, false; said = "All right. But not a dollar more."
      else s.ask = nil; said = "Then we will look somewhere else. Good day." end
    elseif id == "what" then a.told, over = true, false; said = w[3]
    elseif id == "tell" then
      s.ask, s.grudge = nil, a.grudge or nil
      S.deed("tip", {points = 2, seen = "officer", at = h})
      said = "The police thank you for the call."
    else s.ask = nil; said = "A pity. It is a nice place." end
    K.keepWorks()
    return said, over
  end
  local function choices(h)
    local a = of(h).ask
    local w = whom(h, a)
    local cash = w[7] and money(math.min(5000, a.sum * a.days)) .. " now"
    local out = {{id = "yes", text = "Yes, you can have it", right = cash or money(a.sum) .. " a day"}, {id = "more", text = "For a quarter more", why = a.raised and "You have asked that" or nil},
      {id = "what", text = "What do you need it for?", why = a.told and "You have asked that" or nil}, {id = "no", text = "No, not here"}}
    if w[7] and a.told then out[5] = {id = "tell", text = "Call the police about it"} end
    return out
  end
  function G.talk(h, q, line)
    if not of(h).ask then return end
    local w = whom(h, of(h).ask)
    vh.talk{ped = q and not q.over and q.ped or nil, name = w[1], level = 3, seconds = 60, text = line or w[2], options = choices(h), on_answer = function(id)
      if not id then if q then S.leave(q, "done") end return end      -- the letter still lies there
      local said, over = G.answer(h, id)
      if not said then return end
      vh.after(50, function()
        if not over then return G.talk(h, q, said) end
        vh.talk{ped = q and not q.over and q.ped or nil, name = w[1], level = 3, seconds = 12, text = said, options = {{id = "bye", text = "Goodbye"}}, on_answer = function() if q then S.leave(q, "done") end end}
      end)
    end}
  end
  local function searched(h, s)                   -- the police had a look at what your guest left behind
    if K.has(h, "gate") then return A.letter("the police were there", short(h) .. ": they looked for your guest. Your cameras showed who came, and nobody blames you.", "my:" .. h.id) end
    vh.emit("offence", {id = "home:" .. S.minute() .. ":" .. h.id, from = "home", what = "unexplained goods on your land", grade = 1, seen = "officer", evidence = 40, who = "you", fine = S.cost(400), area = h.area, day = S.day()})
    s.wear = math.min(100, (s.wear or 0) + 6)
    A.letter("the police were there", short(h) .. ": they found what your guest left behind, and it is your land. It stands in your record now.", "my:" .. h.id)
  end
  function G.rent(h) local sum = pays[h.id] or 0; pays[h.id] = nil; return sum end      -- asked at noon, right after noon()
  function G.noon()
    local waits, rent = 0, (H.cfg().rent or 0) > 0
    pays = {}
    for _, h in ipairs(lands()) do
      local s = of(h)
      if s.grudge then
        s.grudge = nil
        s.wear = math.min(100, (s.wear or 0) + 15)
        A.letter("the fence was cut in the night", short(h) .. ": somebody did not like your call to the police. Nothing is missing, much is broken.", "up:" .. h.id)
      end
      local g = s.guest
      if g then
        local w = whom(h, g)
        g.left = g.left - 1
        if rent then pays[h.id] = g.sum elseif g.sum > 0 then A.owe(g.sum, "Rent: " .. short(h), "rent") end
        s.wear = math.min(100, (s.wear or 0) + w[6])
        if g.left <= 0 then
          s.guest = nil
          if g.caught and w[7] then searched(h, s) else A.letter("your guests are gone", short(h) .. ": " .. w[1] .. ". The place is yours again.", "my:" .. h.id) end
        end
      elseif s.ask then
        if S.day() > s.ask.till then s.ask = nil else waits = waits + 1 end
      end
    end
    for _, h in ipairs(lands()) do                -- at most two wait for an answer, and nobody wants a place that falls apart
      local s = of(h)
      local _, c = G.standing(h)
      if rent and waits < 2 and not s.ask and not s.guest and not s.build and not H.let(h) and not A.toDo(h) and (s.wear or 0) < 60 and c < math.max(1, G.count(h)) and math.random(100) <= 28 then
        waits = waits + 1
        G.request(h, math.random(#ASKS[group(h)]))
      end
    end
    K.keepWorks()
  end

  -- ---------------------------------------------------------------- once round the place
  local LOOKS = 3
  local function stride(h) return math.max(12, math.min(25, h.r * 0.4)) end
  local function stop(why)
    if not round then return end
    if round.note then vh.note_close(round.note) end
    round = nil
    if vh.has("task_line") then vh.task_line("home.round") end
    if why then A.say(why) end
  end
  vh.on_stop(function() stop() end)
  function G.walking(h) return round ~= nil and (not h or round.h == h) end
  function G.whyNoRound(h)
    local ped, p = A.me()
    if round then return "You are on your way" end
    if of(h).walked == S.day() then return "Done for today" end
    if not p or A.flat(p, h) > h.r + 20 or S.car(ped) or n("ENTITY::IS_ENTITY_IN_WATER", ped) == true then return "On foot at this place only" end
    return (mission() or H.wanted()) and "Not now" or H.busy() and "One moment" or nil
  end
  function G.round(h, find)                       -- find: "loose", "bed" or "nothing"; else chance decides now
    if G.whyNoRound(h) then return A.say("no round - " .. G.whyNoRound(h):lower()) end
    local _, p = A.me()
    local c = find and 0 or math.random(100)
    round = {h = h, i = 0, x = p.x, y = p.y, find = find or c <= 26 and "loose" or c <= 42 and "bed" or "nothing"}
    A.say("walk round the place, and stop where you want to look")
  end
  local function found(h, find)
    local s = of(h)
    s.walked, s.wear = S.day(), math.max(0, (s.wear or 0) - 8)
    K.keepWorks()
    local seen = A.looks and A.looks.known(h) or {}
    local said = A.looks and H.cfg().faults ~= false and A.looks.look(h) or ""
    if A.looks and #A.looks.known(h) > #seen then return A.say(short(h) .. " - " .. said) end
    if find == "nothing" then return A.say(short(h) .. " - all is in order") end
    local fix, gift = S.cost(60), S.cost(25)
    local loose = find == "loose"
    vh.decide{title = short(h), text = loose and "A board is loose, and the next wind takes it." or "Somebody has slept here. A blanket, a cup, the photo of a dog.", confirm = "Do it", cancel = "Go on",
      options = loose and {{id = "fix", text = "Send for somebody", right = money(fix), why = (vh.cash() or 0) < fix and "Not enough money" or nil}, {id = "leave", text = "It has held until now"}}
        or {{id = "gift", text = "Leave something for them", right = money(gift), why = (vh.cash() or 0) < gift and "Not enough money" or nil}, {id = "out", text = "Put it outside"}},
      on_answer = function(id)
        local st, sum = of(h), id == "fix" and fix or id == "gift" and gift
        if not own(h) then return end
        if sum then
          local ok, why = vh.cash_take(sum)
          if not ok then return A.say("not paid - " .. tostring(why)) end
          vh.emit("expense", {from = "home", what = id == "fix" and "a small repair" or "something for a stranger", sum = sum, kind = "home"})
          st.wear = math.max(0, (st.wear or 0) - 6)      -- mended; or somebody sweeps the place from now on
          if id == "gift" then S.deed("gift", {points = 2, seen = "nobody", at = h}); A.letter("a note on the gate", short(h) .. ": Thank you. I swept the place before I went. The dog's name is Biscuit.", "my:" .. h.id) end
        elseif loose then st.wear = math.min(100, (st.wear or 0) + 7) end      -- also when you go on without an answer
        K.keepWorks()
      end}
  end
  local function look()                           -- at one of the three points
    vh.after(0, function()
      local ped = S.me()
      if not round or not ped then return end
      local h, find = round.h, round.find
      round.busy = true
      S.pose(ped, "inspect")
      vh.wait(2400)
      S.still(ped)
      if not round then return end
      local _, p = A.me()
      round.busy, round.i, round.x, round.y = nil, round.i + 1, p and p.x or h.x, p and p.y or h.y
      if round.i >= LOOKS then stop(); found(h, find) end
    end)
  end
  local function walk(ped, p)
    if not round then return end
    local h = round.h
    if not own(h) or mission() or H.wanted() then return stop("the round is over for now") end
    if A.flat(p, h) > h.r * 1.3 + 30 then return stop("you walked away, the round is over") end
    local d = A.flat(p, round)
    local ready = not round.busy and d >= stride(h) and not S.car(ped) and A.flat(p, h) <= h.r + 20
    if vh.has("task_line") then vh.task_line("home.round", {left = "Your round: " .. short(h), mid = ready and "Look round here" or "Walk on", right = round.i .. " of " .. LOOKS, progress = round.i / LOOKS}) end
    if ready and not round.note then
      round.note = vh.prompt{text = "Look round here", on_use = function() if round and round.note then vh.note_close(round.note); round.note = nil; look() end end}
    elseif not ready and round.note then vh.note_close(round.note); round.note = nil end
  end

  -- ---------------------------------------------------------------- once a second
  local function ground(p)                        -- the land under your feet, yours or for sale
    for _, h in ipairs(H.list) do if h.land and A.flat(p, h) <= h.r and math.abs(p.z - h.z) <= 25 then return h end end
  end
  local function step(ped, p)                     -- where you walked: real ground, for a stand and for whoever waits for you
    local h = not S.car(ped) and n("ENTITY::IS_ENTITY_IN_WATER", ped) ~= true and ground(p)
    if not h then return end
    if trail.k ~= h.id then trail = {k = h.id, list = {}} end
    local last = trail.list[#trail.list]
    if last and A.flat(last, p) < 3 then return end
    trail.list[#trail.list + 1] = {x = p.x, y = p.y, z = p.z}
    if #trail.list > 40 then table.remove(trail.list, 1) end
  end
  function G.footing(h)                           -- a place where you walked just now, for somebody to stand at
    local _, p = A.me()
    if not p or trail.k ~= h.id then return end
    for _, q in ipairs(trail.list) do local d = A.flat(q, p); if d >= 6 and d <= 25 then return q end end
  end
  local askedAt = {}
  local function waiting(h)                       -- who asks for it stands there when you come by
    local a = of(h).ask
    if not a or askedAt[h.id] == a.till or H.cfg().people == false or not S.mayCall() or S.room() == 0 or not A.P or A.P.door then return end
    local at = G.footing(h)
    if not at then return end
    askedAt[h.id] = a.till
    S.called()
    local w = whom(h, a)
    vh.after(0, function() A.P.stands(h, "guest", {at = at, pose = "wait", text = "Talk to " .. w[1], name = w[1], stay = 240000, on_use = function(q) S.offer(q); G.talk(h, q) end}) end)
  end
  function G.tick(now)
    if now >= tellAt then tellAt = now + 2000; G.tell() end
    local ped, p = A.me()
    if not p then return end
    step(ped, p)
    walk(ped, p)
    local h = ground(p)
    local before = stars
    stars = H.wanted() or false
    if h and own(h) then
      if stars and not before then                -- it is the game that sends them: told, so that nobody wonders
        of(h).police = S.day()
        K.keepWorks()
        vh.log("home: stars that began at " .. h.id)
      end
      if not S.car(ped) and A.flat(p, h) <= 60 then waiting(h) end
    end
  end
  function G.postpone() stop("the round is over for now") for _, h in ipairs(lands()) do local a = of(h).ask; if a and a.till < S.day() + 1 then a.till = S.day() + 1 end end end      -- a mission
  function G.again() stop() stars = true trail = {} G.tell(true) vh.emit("my_cars_ask", {}) end      -- an older save: said once more, for the others have loaded as well
  function G.bought(h) if h.land then vh.after(200, function() G.tell() end) end end

  -- ---------------------------------------------------------------- at the place, and in the app
  local USE = {
    airstrip = "Your own planes and helicopters stand here free of charge. How long the strip is, nobody has measured: begin with something small.",
    helipad = "A helicopter of yours stands here free of charge, and nobody asks who you are.",
    hangar = "A stand of your own at a small airfield, free of charge for your plane. The airfield stays open to everybody. Whether there is a building you can walk into, the game decides.",
    dock = "A berth of your own. Your boat lies here free of charge.",
    boathouse = "A berth with walls round it. Your boats lie here free of charge. Whether the doors open, the game decides.",
    shop = "A room where people walk past all day. Let it, take guests for a week, or open a business of your own right here.",
    plot = "Ground of your own. Put up your tent, let others camp, or leave it in peace.",
  }
  local function use(page, h)
    add(page, text(USE[h.kind]))
    if h.kind == "plot" and h.fits and not K.has(h, "jetty") then add(page, text("Builders can add a jetty for a small boat.")) end
  end
  local function doors(page, h)                   -- only what was looked at there
    local c = A.counted[h.id]
    if c == nil then return end
    add(page, c > 0 and {text = "Real doors", sub = "They open for you and lock behind you", right = tostring(c), tone = "good"} or text("The game keeps this building shut: no door there has a lock we can open.", "quiet"))
  end
  function G.line(h)                              -- one line in a list
    local s = of(h)
    local _, c = G.standing(h)
    return s.guest and "Somebody has it for some days" or s.ask and "Somebody asks for it" or H.let(h) and "Let out" or G.count(h) > 0 and c .. " of " .. G.count(h) .. " taken" or nil
  end
  function G.page(h, p)                           -- for sale
    local cost = A.price(h)
    local fields, street = {{"Area", h.area}}, A.road(h)
    if street then fields[2] = {"Street", street} end
    add(fields, {"Size", A.sizeText(h.size)}, {"Room", A.rooms(h)}, {"Rent", A.rentOf(cost) > 0 and not h.worn and "about " .. money(A.rentOf(cost)) .. " a day" or "$0"}, {"Property tax", money(cost * 0.01) .. " a week"})
    local page = {title = short(h), {kind = "card", text = A.ONE[h.kind], sub = p and H.far(A.flat(p, h)) or nil, right = money(cost), tone = "good", fields = fields}}
    use(page, h)
    A.waitRow(page)
    doors(page, h)
    A.wornRows(page, h)
    A.buyRows(page, h)
    return add(page, text("What the wallet can't pay comes from your account. Have a look at it first: the page knows it from the map only."))
  end
  function G.whyNoLet(h)
    local _, c = G.standing(h)
    return A.toDo(h) and "Not before the work on it is done" or of(h).guest and "Somebody has it for some days" or c > 0 and "Something of yours stands there" or nil
  end
  function G.mine(k, h, p)                        -- yours
    local s, l, now, paid = of(h), A.loan[k], A.value(h), H.paid(h)
    local rent = A.rentOf(H.letWorth(h))
    local page = {title = short(h), {kind = "card", text = A.ONE[h.kind], sub = p and H.far(A.flat(p, h)) or nil, right = "yours", tone = "good",
      fields = {{"Paid", money(paid)}, {"Worth now", money(now)}, {"Rent", H.let(h) and money(rent) .. " a day" or "$0"}, {"Mortgage", l and money(A.left(k)) or "$0"}}}}
    A.waitRow(page)
    if math.abs(now - paid) >= 50 then add(page, {text = now > paid and "Gained since you bought it" or "Lost since you bought it", right = money(now - paid), tone = now > paid and "good" or "bad"}) end
    use(page, h)
    add(page, button("Lead me there", function() vh.emit("guide_to", {name = short(h), x = h.x, y = h.y, z = h.z, from = "Homes"}) end),
      button("Walk round it and look", function() G.round(h) end, {why = G.whyNoRound(h)}), {text = "Your last round", right = s.walked == S.day() and "today" or s.walked and "earlier" or "never", tone = "quiet"})
    if s.police then add(page, text("The police came while you were here. The game guards this place: be careful.", "warn")) end
    doors(page, h)
    G.here(page, h, G.count(h) > 0)
    local names = wet(h) and "berth" or "stand"
    for i, spot in ipairs(G.spots(h)) do
      add(page, {text = names == "berth" and "Berth " .. i or "Stand " .. i, sub = spot.chosen and "Where you chose it" or "Not chosen yet, taken from the map", right = p and H.far(A.flat(p, spot)) or nil, tone = spot.chosen and "good" or "quiet"},
        button(names == "berth" and "Berth " .. i .. " is here" or "Stand " .. i .. " is here", function() G.choose(h, i) end, {why = G.why(h, i)}))
    end
    add(page, section("Who may use it"))
    if s.ask then add(page, {text = "Somebody asks for it", sub = whom(h, s.ask)[1] .. ", " .. money(s.ask.sum) .. " a day", tone = "good", open = "ask:" .. k}) end
    if s.guest then add(page, {text = whom(h, s.guest)[1], sub = s.guest.sum > 0 and money(s.guest.sum) .. " a day, at noon" or "Paid already", right = s.guest.left == 1 and "1 day to go" or s.guest.left .. " days to go", tone = "good"}) end
    local no = not H.let(h) and G.whyNoLet(h)
    add(page, {text = "Let it out", sub = no or "Brings " .. money(rent) .. (G.count(h) > 0 and " a day, but nothing of yours stands there then" or " a day, at noon"), right = H.let(h) and "on" or "off", tone = H.let(h) and "good" or "quiet", on = not no and function()
      H.setLet(h, not H.let(h))
      if H.let(h) and s.ask then s.ask = nil; K.keepWorks() end
      G.tell()
    end or nil})
    A.workRows(page, k, h, p)
    A.loanRows(page, k, h)
    add(page, section("The place"), {text = "Upkeep and builders", sub = s.build and "The builders are at work" or H.cfg().faults ~= false and "Wear " .. math.floor(s.wear or 0) .. " of 100" or nil, right = (s.acct or 0) >= 1 and money(s.acct) or nil, open = "up:" .. k},
      {text = "Mortgage and loan", right = l and money(A.left(k)) or "none", tone = not l and "quiet" or nil, open = "loan:" .. k})
    if A.shelter then A.shelter.row(page, k, h) end
    if vh.has("phone_open") then add(page, {text = "The deed", sub = "In your Documents", on = function() vh.phone_open("phone.docs", "d:home|" .. k) end}) end
    A.sellRows(page, k, h)
    local _, c = G.standing(h)
    if c > 0 then add(page, text("What stands there stays when you sell. From that day on it is parked in the open.", "warn")) end
    return page
  end
  function G.ask(h)                               -- the page of a request: the same words as face to face
    local a = of(h).ask
    if not a then return {title = "Somebody asks", text("Nobody asks for it at the moment.")} end
    local w = whom(h, a)
    local page = {title = "Somebody asks", {kind = "head", text = w[1], sub = short(h), right = money(a.sum) .. " a day"}, text(w[2]), {text = "How long", right = a.days == 1 and "1 day" or a.days .. " days", tone = "quiet"},
      {text = "They wait", right = a.till <= S.day() and "until tonight" or a.till - S.day() == 1 and "until tomorrow" or "two days", tone = "quiet"}}
    if w[7] then add(page, {text = "They pay now, in cash", right = money(math.min(5000, a.sum * a.days)), tone = "good"}) end
    if a.told then add(page, text(w[3])) end
    for _, o in ipairs(choices(h)) do add(page, button(o.text, function() local said = G.answer(h, o.id); if said then A.say(w[1] .. ": " .. said) end end, {why = o.why})) end
    return page
  end
  function G.panel(h)                             -- the key at the place
    local s, w = of(h), A.toDo(h)
    local options = {{id = "round", text = "Walk round it and look", why = G.whyNoRound(h)}}
    if w then options[2] = {id = "job", text = A.jobName(h, w.done + 1), right = money(A.jobCost(h)), why = w.hired and "The builders are at work" or A.busy()} end
    if s.ask then table.insert(options, 1, {id = "ask", text = "Somebody asks for it"}) end
    if G.count(h) > 0 then options[#options + 1] = {id = "spot", text = wet(h) and "Berth 1 is here" or "Stand 1 is here", why = G.why(h, 1)} end
    if vh.has("phone_open") then options[#options + 1] = {id = "page", text = "All about it, in the app"} end
    local list = {{"Kind", A.ONE and A.ONE[h.kind] or nil}, {"Worth today", money(A.value(h))}}
    if not list[1][2] then table.remove(list, 1) end
    if A.left(H.keyOf(h)) > 0 then list[#list + 1] = {"Mortgage left", money(A.left(H.keyOf(h)))} end
    if w then list[#list + 1] = {"Renovation", w.done .. " of 5"} end
    if G.line(h) then list[#list + 1] = {G.line(h)} end
    H.W.decide{title = short(h), text = G.line(h) or "What would you like to do?", confirm = "Do it", cancel = "Nothing", options = options, window = {icon = "home", look = "counter", sub = h.area, facts = list, says = false}, on_answer = function(id)
      if id == "round" then G.round(h) elseif id == "job" then A.job(h) elseif id == "ask" then vh.after(50, function() G.talk(h) end) elseif id == "spot" then G.choose(h, 1) elseif id == "page" then vh.phone_open("estate", "my:" .. H.keyOf(h)) end
    end}
  end
  function G.close(h, p) for _, s in pairs(of(h).spots or {}) do if A.flat(s, p) <= 12 then return true end end return false end
  return G
end
