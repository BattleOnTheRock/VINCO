-- Who lives in and around your homes: tenants you choose, two neighbours for each home, burglars you can walk in on, guests, and
-- furniture you can see. Part of parts/home (main.lua loads it with stage.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   tenants     without one a home pays its rent as it always did. One you chose pays more or less, on time, late or not at all;
--               things break, and who does not pay is put out by the court. They are contacts on your phone, and stand at the
--               door when you come by
--   neighbours  a mood from 0 to 100. In a good one they shout at burglars, in a bad one they look away and write letters
--   burglars    somebody at your door while you are 30 to 200 m away. Far away it stays a message, as before
--   furniture   up to seven things around the spot you choose, off until you switch it on: seen nowhere yet
--   events      "at_home" {id, name, kitchen, desk, gym, dog, x, y, z} every four seconds while you are at a home of yours
-- Seen in the game: nothing of it yet. Whoever is made here goes again by stage.lua.

return function(vh, H, S)
  local P = {}
  local function n(name, ...) return vh.native(name, ...) end
  local tenants = vh.store.get("tenants", {})     -- home key -> {name, job, income, noise, rely, ask, owed, days, broken, till, court, model}
  local street = vh.store.get("street", {})       -- home key -> {a, b = moods, met = day, safe = day until which burglars stay away}
  local rooms = vh.store.get("rooms", {})         -- home key -> {style, x, y, z, h}
  local function save(what, v) vh.store.set(what, v) end
  local function say(text) vh.notify("Homes: " .. text) end
  local function letter(sender, subject, text) vh.emit("mail", {from = "home", sender = sender, subject = subject, text = text}) end
  local function short(h) return (h.name:gsub(" %(.*%)$", "")) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function byKey(k) for _, h in ipairs(H.mine()) do if H.keyOf(h) == k then return h end end end
  local function me() local p = S.me(); return p, p and S.pos(p) end
  local function beside(at, right, ahead, h) return {x = at.x + math.cos(h) * right - math.sin(h) * ahead, y = at.y + math.sin(h) * right + math.cos(h) * ahead, z = at.z} end

  -- ---------------------------------------------------------------- neighbours
  local FIRST = {"Rosa", "Dwayne", "Marisol", "Earl", "Tanya", "Hector", "June", "Luis", "Denise", "Curtis", "Pilar", "Wade", "Yvonne", "Manny", "Carla", "Otis"}
  local LAST = {"Alvarez", "Boone", "Castillo", "Dubois", "Ellis", "Fuentes", "Grady", "Haynes", "Ibarra", "Jensen", "Kemp", "Lowell", "Mendez", "Novak", "Ortega", "Pruitt"}
  local function sum(text) local v = 7; for i = 1, #text do v = (v * 31 + text:byte(i)) % 1000003 end return v end
  function P.neighbour(k, i)                      -- always the same two at a home -> name, mood
    local v = sum(k .. i)
    local s = type(street[k]) == "table" and street[k] or {}
    return FIRST[v % #FIRST + 1] .. " " .. LAST[v // 17 % #LAST + 1], tonumber(s[i == 1 and "a" or "b"]) or 50
  end
  local function mood(k, by, i)                   -- i: only that one
    local s = type(street[k]) == "table" and street[k] or {}
    street[k] = s
    for j, f in ipairs({"a", "b"}) do if not i or i == j then s[f] = clamp((tonumber(s[f]) or 50) + by, 0, 100) end end
    save("street", street)
  end
  P.mood = mood
  local function average(k) local _, a = P.neighbour(k, 1); local _, b = P.neighbour(k, 2); return (a + b) / 2 end
  local function word(v) return v >= 70 and "friendly" or v >= 40 and "polite" or v >= 25 and "cool" or "angry" end
  function P.risk(h)                              -- how much likelier burglars are here
    local k = H.keyOf(h)
    if type(street[k]) == "table" and (tonumber(street[k].safe) or 0) >= S.day() then return 0 end
    return average(k) < 25 and 1.5 or 1
  end
  function P.shout(h, lost)                       -- a friendly neighbour sees them: half of it stays
    local k = H.keyOf(h)
    for i = 1, 2 do
      local name, m = P.neighbour(k, i)
      if m >= 70 then return lost // 2, name end
    end
    return lost
  end

  -- ---------------------------------------------------------------- tenants
  local JOBS = {{"a barber", 1}, {"a line cook", 1}, {"a student", 1}, {"a nurse", 2}, {"a mechanic", 2}, {"a teacher", 2}, {"a boat captain", 3}, {"a lawyer", 3}, {"a sound engineer", 3}}
  local INCOME, NOISE, RELY = {"small income", "fair income", "good income"}, {"quiet", "now and then loud", "loud"}, {"no references", "mixed references", "good references"}
  local ON_TIME, LATE = {50, 80, 97}, {25, 15, 3}                -- % a day, by the references
  local BREAKS = {{"the boiler", 180}, {"a tap", 60}, {"the front lock", 90}, {"the air conditioning", 240}, {"a window", 110}}
  local offers = {}                               -- home key -> {day, list}: who asks for it, for two days
  function P.applicants(k)
    local o = offers[k]
    if o and S.day() - o.day < 2 and S.day() >= o.day then return o.list end
    local list, first = {}, math.random(3)
    for i = 1, 3 do
      local job = JOBS[math.random(#JOBS)]
      local t = {name = FIRST[math.random(#FIRST)] .. " " .. LAST[math.random(#LAST)], job = job[1], income = job[2], noise = math.random(3), rely = (first + i) % 3 + 1}
      t.ask = 70 + t.income * 12 + (3 - t.rely) * 12 + (t.noise - 1) * 6      -- % of the usual rent: who is a risk offers more
      list[i] = t
    end
    offers[k] = {day = S.day(), list = list}
    return list
  end
  function P.base(h) return math.floor(H.letWorth(h) * (H.cfg().rent or 0) / 100) end
  function P.let(k, t)
    if tenants[k] then return end
    tenants[k] = {name = t.name, job = t.job, income = t.income, noise = t.noise, rely = t.rely, ask = t.ask, owed = 0, days = 0}
    offers[k] = nil
    save("tenants", tenants)
    local h = byKey(k)
    say(t.name .. " moves in: " .. (h and short(h) or "your home") .. ". The first rent comes tomorrow at noon")
    vh.log(string.format("home: %s let to %s: income %d, noise %d, references %d, %d %% of the rent", k, t.name, t.income, t.noise, t.rely, t.ask))
  end
  function P.seek(h)
    if not h then return end
    local k = H.keyOf(h)
    if (H.cfg().rent or 0) == 0 then return say("the rent is switched off in the settings") end
    if tenants[k] then return say(tenants[k].name .. " lives here already") end
    local options, list = {}, P.applicants(k)
    for i, t in ipairs(list) do
      options[i] = {id = tostring(i), text = t.name .. ", " .. t.job .. ": " .. INCOME[t.income] .. ", " .. NOISE[t.noise] .. ", " .. RELY[t.rely], right = "$" .. P.base(h) * t.ask // 100 .. " a day"}
    end
    vh.decide{title = "Who moves in?", text = short(h) .. ". Without a tenant it pays $" .. P.base(h) .. " a day.", options = options, confirm = "Hand over the keys", cancel = "Not now",
      on_answer = function(id) local t = list[tonumber(id or "") or 0]; if t and byKey(k) then P.let(k, t) end end}
  end
  local function out(k, text)                     -- they are gone
    local t = tenants[k]
    tenants[k] = nil
    save("tenants", tenants)
    S.undate("court-" .. k)
    if P.door and P.door.k == k and P.door.q then S.leave(P.door.q, "moved out") end
    if t and text then say(t.name .. " " .. text) end
  end
  P.out = out
  function P.repair(k)
    local t = tenants[k]
    if not t or type(t.broken) ~= "table" then return end
    local price = S.cost(tonumber(t.broken.cost) or 100)
    local ok, why = vh.cash_take(price)
    if not ok then return say("not repaired - " .. tostring(why)) end
    vh.emit("expense", {from = "home", what = t.broken.what, sum = price})
    say(t.broken.what .. " is repaired, $" .. price)
    t.broken = nil
    save("tenants", tenants)
  end
  function P.remind(k)                            -- once a day; the better the references, the more it helps
    local t = tenants[k]
    if not t then return end
    if (t.owed or 0) <= 0 then return say(t.name .. " owes you nothing") end
    if t.asked == S.day() then return say("you have asked " .. t.name .. " today already") end
    t.asked = S.day()
    if math.random(100) <= ({25, 50, 80})[t.rely] then
      local sum = math.min(5000, t.owed)
      if vh.cash_add(sum) then
        t.owed = t.owed - sum
        vh.emit("income", {from = "home", what = "rent", sum = sum, kind = "rent"})
        H.rentIn(sum)
        say(t.name .. " pays what was open: $" .. sum)
      end
    else say(t.name .. " asks for a little more time") end
    save("tenants", tenants)
  end
  function P.notice(k)
    local t = tenants[k]
    if not t then return end
    if t.till then return say(t.name .. " moves out in " .. math.max(1, t.till - S.day()) .. " days") end
    t.till = S.day() + 3
    save("tenants", tenants)
    say(t.name .. " has notice and moves out in three days")
  end
  local COURT = 250
  function P.whyNoCourt(k)
    local t, h = tenants[k], byKey(k)
    if not t or not h then return "No tenant" end
    if t.court then return "The hearing is on its way" end
    return (t.owed or 0) < 2 * math.max(1, P.base(h) * t.ask // 100) and "Only with two rents open" or nil
  end
  function P.court(k)                             -- two days later at noon: out, and half of the debt
    local why = P.whyNoCourt(k)
    if why then return say(why:lower()) end
    local t, h = tenants[k], byKey(k)
    local price = S.cost(COURT)
    local ok, no = vh.cash_take(price)
    if not ok then return say("no lawsuit - " .. tostring(no)) end
    vh.emit("expense", {from = "home", what = "a lawsuit", sum = price, kind = "law"})
    t.court = S.day() + 2
    save("tenants", tenants)
    S.date("court-" .. k, "Eviction: " .. t.name, t.court, 12, h)
    say("the court hears it in two days, $" .. price)
  end
  vh.on("date_ask", function() for k, t in pairs(tenants) do if type(t) == "table" and t.court then S.date("court-" .. k, "Eviction: " .. t.name, t.court, 12, byKey(k)) end end end)

  local quietRent
  function P.rent(h, base)                        -- what comes in for a home today
    local t = tenants[H.keyOf(h)]
    if type(t) ~= "table" then return base end
    local pay, today = base * (tonumber(t.ask) or 100) // 100, 0
    local roll, ill = math.random(100), type(t.broken) == "table" and S.day() - (t.broken.day or S.day()) >= 3 and 30 or 0
    if roll <= ON_TIME[t.rely] - ill then
      local old = math.min(t.owed or 0, pay)
      today, t.owed, t.paid = pay + old, (t.owed or 0) - old, (t.paid or 0) + 1
    else
      t.owed = (t.owed or 0) + pay
      if roll <= ON_TIME[t.rely] - ill + LATE[t.rely] then t.lates = (t.lates or 0) + 1 else t.missed = (t.missed or 0) + 1 end
      quietRent = (quietRent and quietRent .. ", " or "") .. t.name
    end
    return today
  end
  function P.day()                                -- noon, before the rent
    quietRent = nil
    local day = S.day()
    for _, h in ipairs(H.mine()) do
      local k = H.keyOf(h)
      local t = tenants[k]
      local was = average(k)
      if type(t) ~= "table" then mood(k, was < 60 and 1 or 0)
      else
        t.days = (t.days or 0) + 1
        mood(k, t.noise == 3 and -4 or t.noise == 2 and -1 or was < 70 and 1 or 0)
        if t.court and day >= t.court then
          local half = math.min(5000, (t.owed or 0) // 2)
          if half > 0 and vh.cash_add(half) then vh.emit("income", {from = "home", what = "rent", sum = half, kind = "rent"}); H.rentIn(half) end
          letter("Leonida County Court", "Eviction", t.name .. " has moved out of " .. short(h) .. ". $" .. half .. " of the debt were paid.")
          out(k, "is out, the court gave you $" .. half)
        elseif t.till and day >= t.till then out(k, "has moved out")
        elseif type(t.broken) == "table" and day - (t.broken.day or day) >= 6 then out(k, "has had enough of the repair and moves out")
        elseif not t.broken and math.random(100) <= 8 then
          local b = BREAKS[math.random(#BREAKS)]
          t.broken = {what = b[1], cost = b[2], day = day}
          letter(t.name, "Something is broken", "It is " .. b[1] .. " in " .. short(h) .. ". Please have it repaired within three days.")
          say(t.name .. " writes: " .. b[1] .. " is broken")
        end
      end
      if was >= 25 and average(k) < 25 then
        local who = P.neighbour(k, 1)
        letter(who, "The noise", "It is loud at " .. short(h) .. ". Do something about it, or do not count on us.")
        say(who .. " next door complains about the noise at " .. short(h))
      end
    end
    save("tenants", tenants)
  end
  function P.open() if quietRent then say("no rent from " .. quietRent .. ". Remind them on your phone") end quietRent = nil end      -- after the rent
  function P.sold(k)
    if tenants[k] then out(k) end
    street[k], rooms[k] = nil, nil
    save("street", street) save("rooms", rooms)
  end

  -- on the phone, in Contacts; the same at the door
  local function acts(k)
    local t = tenants[k]
    local list, h = {}, byKey(k)
    list[1] = {act = "remind", text = "Ask for the rent", right = (t.owed or 0) > 0 and "$" .. t.owed or nil, why = (t.owed or 0) <= 0 and "Nothing is open" or nil}
    if type(t.broken) == "table" then list[#list + 1] = {act = "repair", text = "Repair " .. t.broken.what, right = "$" .. S.cost(t.broken.cost or 100)} end
    list[#list + 1] = {act = "notice", text = "Give notice", why = t.till and "Moves out soon" or nil}
    list[#list + 1] = {act = "court", text = "Take it to court", right = "$" .. S.cost(COURT), why = h and P.whyNoCourt(k) or "No tenant"}
    return list
  end
  function P.contacts(list)
    for _, h in ipairs(H.mine()) do
      local k = H.keyOf(h)
      local t = tenants[k]
      if type(t) == "table" then list[#list + 1] = {id = k, name = t.name, sub = "Tenant: " .. short(h), acts = acts(k)} end
    end
    return list
  end
  function P.act(k, act)
    if not tenants[k] then return end
    if act == "remind" then P.remind(k) elseif act == "repair" then P.repair(k) elseif act == "notice" then P.notice(k) elseif act == "court" then P.court(k) end
  end
  function P.status(h)
    if not h then return "you are not at home" end
    local t = tenants[H.keyOf(h)]
    if type(t) ~= "table" then return "nobody chosen, it is let as usual" end
    return t.name .. ", " .. t.job .. ((t.owed or 0) > 0 and ", owes $" .. t.owed or ", paid up") .. (type(t.broken) == "table" and ", something is broken" or "") .. (t.till and ", moves out" or "")
  end
  function P.around(h)
    if not h then return "you are not at home" end
    local a, m = P.neighbour(H.keyOf(h), 1)
    local b, o = P.neighbour(H.keyOf(h), 2)
    return a .. ": " .. word(m) .. ", " .. b .. ": " .. word(o)
  end

  -- ---------------------------------------------------------------- people at the door
  local ANY = {"s_m_x_aa_industrialcleaner_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}         -- only when nobody walks by whose look would fit
  local function look(kept) return kept and S.model(kept) or S.passer() or S.model(ANY) end
  P.door = nil                                    -- {k, kind, q}: whoever stands at a home now
  local function stands(h, kind, o)               -- from a timer. o: {pose, text, on_use, stay, gone, right, ahead, model}
    local at = o.at or H.door(h)                  -- o.at: a home that is not yours
    if P.door or not at or S.room() == 0 then return end
    local key = look(o.model)
    if not key then return end
    P.door = {k = H.keyOf(h), kind = kind}
    local _, p = me()
    local where = beside(at, o.right or 1.6, o.ahead or 1.2, 0)
    local q, why = S.person{model = key, at = where, heading = p and math.atan(-(p.x - where.x), p.y - where.y) or 0, pose = o.pose, text = o.text, on_use = o.on_use, stay = o.stay, name = o.name,
      gone = function(w, who) P.door = nil; if o.gone then o.gone(w, who) end end}
    if not q then P.door = nil; vh.log("home: nobody at the door: " .. tostring(why)); return end
    n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true)
    if P.door then P.door.q = q end
    vh.log(string.format("home: %s stands at %s", kind, H.keyOf(h)))
    return q
  end
  P.stands = stands
  function P.tenant(k) local t = tenants[k]; return type(t) == "table" and t or nil end
  local function tenantHere(h)
    local k = H.keyOf(h)
    local t = tenants[k]
    local q = stands(h, "tenant", {pose = "arms", text = "Talk to " .. t.name, name = t.name, stay = 180000, model = t.model, on_use = function(q)
      local now = tenants[k]
      if not now then return end
      local options = {}
      for i, a in ipairs(acts(k)) do options[i] = {id = a.act, text = a.text, right = a.right, why = a.why} end
      options[#options + 1] = {id = "bye", text = "Just saying hello"}
      vh.talk{ped = q.ped, name = now.name, seconds = 25, level = (now.owed or 0) > 0 and 2 or 3, options = options,
        text = type(now.broken) == "table" and "Good that you are here. When will it be repaired?" or (now.owed or 0) > 0 and "I know, the rent. I am working on it." or "All is well here. Can I do something for you?",
        on_answer = function(id) if id and id ~= "bye" then P.act(k, id) end end}
    end})
    if q and not t.model then t.model = S.keep(q.ped); save("tenants", tenants) end
  end
  local function neighbourHere(h)
    local k, i = H.keyOf(h), math.random(2)
    local name = P.neighbour(k, i)
    stands(h, "neighbour", {pose = "wait", text = "Talk to " .. name, name = name, stay = 90000, right = -2.2, ahead = 2, on_use = function(q)
      local _, m = P.neighbour(k, i)
      vh.talk{ped = q.ped, name = name, seconds = 25, level = m >= 70 and 5 or m >= 40 and 3 or 1,
        text = m >= 70 and "Good to see you! I keep an eye on your door." or m >= 40 and "Hello. Quiet day, isn't it?" or "It has been loud at yours. Again.",
        options = {{id = "hello", text = "Have a good day"}, {id = "sorry", text = m >= 40 and "Thank you for looking after things" or "I am sorry, it gets better"}},
        on_answer = function(id)
          local s = street[k] or {}
          if not id or s.met == S.day() then return end
          mood(k, id == "sorry" and 10 or 5, i)
          street[k].met = S.day() save("street", street)
          say(name .. " is " .. word(select(2, P.neighbour(k, i))) .. " now")
        end}
    end})
  end

  -- ---------------------------------------------------------------- burglars you can walk in on
  -- true: somebody is on the way to the door and settles it, else the caller does it as before
  function P.break_in(h, gone)                    -- gone(): they got away with something
    if H.cfg().people == false or not H.door(h) or P.door or not S.mayCall() or S.room() == 0 or not look() then return false end
    S.called()
    local k, caught = H.keyOf(h), false
    vh.after(0, function()
      local q = stands(h, "burglar", {pose = "inspect", text = "Stop!", name = "Burglar", stay = 120000, gone = function(why)
        vh.log("home: the burglar at " .. k .. ": " .. why .. (caught and ", caught" or ""))
        if not caught and (why == "time" or why == "far") then gone() end
      end, on_use = function(q)
        caught = true
        S.offer(q)
        vh.talk{ped = q.ped, name = "Burglar", text = "This is not what it looks like!", seconds = 15,
          options = {{id = "off", text = "Get out of here"}, {id = "hands", text = "Hands up"}, {id = "photo", text = "Smile, this goes to the police"}},
          on_answer = function(id)
            local s = street[k] or {}
            street[k] = s
            if id == "photo" then
              s.safe = S.day() + 10 save("street", street)
              vh.emit("known_add", {from = "home", who = "burglar-" .. k, name = "The burglar of " .. short(h), model = S.keep(q.ped), note = "photographed at your door"})
              S.deed("report", {points = 2, seen = "camera", who = "burglar", at = H.door(h)})
              say("you have a picture. Nobody tries it here for ten days")
            elseif id == "hands" and S.alive(q.ped) then
              vh.hands_up(q.ped, 6000)
              vh.emit("service_ask", {id = "home-burglar", from = "home", kind = "patrol", at = H.door(h), text = "Burglar"})
              S.deed("report", {points = 1, seen = "witness", who = "burglar", at = H.door(h)})
              say("nothing is gone. The burglar gives up")
            else say("nothing is gone") end
            mood(k, 5)
            vh.after(id == "hands" and 6000 or 300, function() S.leave(q, "caught", "flee") end)
          end}
      end})
      if not q then return gone() end
      say((H.dog and H.dog() and "your dog barks. Somebody is at your door: " or "somebody is at your door: ") .. short(h) .. ". You have two minutes")
      vh.emit("guide_to", {name = short(h), x = h.x, y = h.y, z = h.z, from = "Homes"})
    end)
    return true
  end

  -- ---------------------------------------------------------------- guests
  local guests = {}
  function P.party(h)
    if not h then return end
    local k = H.keyOf(h)
    if #guests > 0 then for _, q in ipairs(guests) do S.leave(q, "party over") end guests = {}; return say("the party is over") end
    if type(street[k]) == "table" and street[k].party == S.day() then return say("one party a day is enough") end
    if not S.free() then return say("not now") end
    local price = S.cost(60)
    local ok, why = vh.cash_take(price)
    if not ok then return say("no party - " .. tostring(why)) end
    vh.emit("expense", {from = "home", what = "a party", sum = price, kind = "fun"})
    local late = S.hour() >= 22 or S.hour() < 7
    mood(k, late and -16 or -6)
    street[k].party = S.day() save("street", street)
    vh.emit("calm", {by = 0.2})
    vh.emit("fed", {food = 0.2, drink = 0.2})
    say("guests are coming, $" .. price .. (late and ". The neighbours hear it" or ""))
    P.guests(h)
  end
  function P.guests(h)                            -- two of them, where you stand
    vh.after(500, function()
      local _, at = me()
      if not at or H.cfg().people == false then return end
      local face = n("ENTITY::GET_ENTITY_HEADING", S.me()) or 0
      for i, pose in ipairs({"drink", "phone"}) do
        local key = look()
        local where = beside(at, i == 1 and -1.5 or 1.5, 2.2, face)
        local q = key and S.room() > 0 and S.person{model = key, at = where, heading = face + math.pi, pose = pose, stay = 240000}
        if q then guests[#guests + 1] = q; n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true) end
        vh.wait(600)
      end
      vh.log("home: a party with " .. #guests .. " guests")
    end)
  end

  -- ---------------------------------------------------------------- furniture you can see
  local STYLES = {                                -- name, price, things {names, right, ahead, turn}: a half circle in front of you
    {"Plain", 600, {{"prop_am_sofa_01a_2s", 0, 3.2, 180}, {"prop_am_table_coffee_01a", 0, 1.9, 0}, {"prop_am_chair_wicker_01a", -2.2, 1.8, 90}, {"prop_am_tv_01a", 2.6, 2.2, 270}, {"prop_am_light_floor_lamp_01a", -1.9, 3.4, 0}}},
    {"Cosy", 1800, {{"prop_am_sofa_07a_3s", 0, 3.4, 180}, {"prop_am_table_coffee_10a", 0, 2.0, 0}, {"prop_am_chair_arm_01a", -2.4, 2.0, 90}, {"prop_am_chair_arm_01a", 2.4, 2.0, 270}, {"prop_am_light_floor_lamp_03a", -2.2, 3.6, 0}, {"prop_am_radio_01a", 2.2, 3.5, 200}}},
    {"Elegant", 4500, {{"prop_am_sofa_modern_01a", 0, 3.6, 180}, {"prop_am_table_glass_01a", 0, 2.0, 0}, {"prop_am_chair_modern_01a", -2.6, 2.0, 90}, {"prop_am_chair_modern_01a", 2.6, 2.0, 270}, {"prop_am_light_floor_lamp_05a", -2.4, 3.8, 0}, {"prop_am_cabinet_drinks_01a", 2.7, 3.7, 220}, {"prop_am_stereo_01a", 1.9, 4.2, 180}}},
  }
  P.STYLES = STYLES
  function P.known(style)                         -- how many of its things this game knows
    local c = 0
    if vh.has("find_model") then for _, t in ipairs(STYLES[style][3]) do if S.model(t[1]) then c = c + 1 end end end
    return c
  end
  local shown                                     -- {k, set, at}
  local function strike() if shown then local s = shown; shown = nil; S.strike(s.set) end end
  P.strike = strike
  function P.arrange(h)                           -- here, the way you look
    if not h then return end
    local cfg = H.cfg()
    if not cfg.furniture then return say("furniture you can see is switched off, it is in testing") end
    local style = clamp(cfg.style or 1, 1, #STYLES)
    if P.known(style) < 3 then return say("this game does not know these things") end
    local ped, at = me()
    if not ped or S.car(ped) then return say("stand where it should be") end
    local k, s = H.keyOf(h), STYLES[style]
    local r = type(rooms[k]) == "table" and rooms[k] or nil
    local price = r and r.style == style and 0 or s[2]           -- moving it costs nothing
    if price > 0 then
      local ok, why = vh.cash_take(price)
      if not ok then return say("not bought - " .. tostring(why)) end
      vh.emit("expense", {from = "home", what = "furniture", sum = price})
    end
    rooms[k] = {style = style, x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped) or 0}
    save("rooms", rooms)
    strike()
    say(s[1] .. " furniture for " .. short(h) .. (price > 0 and ", $" .. price or ", moved"))
  end
  local function furniture(p)
    if shown and (not H.cfg().furniture or not rooms[shown.k] or S.far(p, shown.at) > 90 or shown.set and shown.set.over) then strike() end
    if shown or not H.cfg().furniture then return end
    for k, r in pairs(rooms) do
      if type(r) == "table" and STYLES[r.style] and S.far(p, r) < 60 and byKey(k) then
        shown = {k = k, at = {x = r.x, y = r.y, z = r.z}}
        local mine, list = shown, {}
        for i, t in ipairs(STYLES[r.style][3]) do
          list[i] = {model = t[1], at = beside(r, t[2], t[3], r.h), heading = r.h + math.rad(t[4])}
        end
        vh.after(0, function()
          local set = S.things(list)
          if shown ~= mine then return S.strike(set) end
          mine.set = set
          for _, e in ipairs(set or {}) do n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) end
          vh.log(string.format("home: furniture at %s: %d of %d things stand", k, set and #set or 0, #list))
        end)
        return
      end
    end
  end
  function P.shown() return shown and shown.set and #shown.set or 0 end

  -- ---------------------------------------------------------------- the clock of it
  local visit, nextHome, held                     -- the home you are at now
  function P.tick(now)
    local ped, p = me()
    if not p or (vh.has("mission") and vh.mission() == true) then return end
    furniture(p)
    local h = H.at()
    if h and now >= (nextHome or 0) then
      nextHome = now + 4000
      vh.emit("at_home", {from = "home", id = H.keyOf(h), name = short(h), kitchen = H.has(h, "kitchen"), desk = H.has(h, "desk"), gym = H.has(h, "gym"), dog = H.has(h, "dog"), workshop = H.workshop ~= nil and H.workshop(h), x = h.x, y = h.y, z = h.z})
    end
    if not h then if visit and now - visit.at > 30000 then visit = nil end return end
    if visit and visit.k == H.keyOf(h) then visit.at = now return end
    visit = {k = H.keyOf(h), at = now}
    if H.cfg().people == false or P.door or H.busy() or S.car(ped) or not S.free() then return end
    if tenants[visit.k] then vh.after(800, function() if tenants[H.keyOf(h)] then tenantHere(h) end end)
    elseif math.random(100) <= 30 and S.hour() >= 8 and S.hour() < 21 and S.mayCall() then S.called(); vh.after(800, function() neighbourHere(h) end) end
  end
  vh.every(2000, function() P.tick(vh.ticks()) end)
  vh.on("player_spawned", function() shown, guests, visit, P.door = nil, {}, nil, nil end)
  -- groceries for your home: Needs puts them into the kitchen; here somebody takes them in when you are out
  vh.on("groceries", function(_, v)
    if type(v) ~= "table" or v.where ~= "home" then return end
    local h = H.mine()[1]
    if not h or H.at() then return end
    for i = 1, 2 do
      local name, m = P.neighbour(H.keyOf(h), i)
      if m >= 40 then return say(name .. " next door has taken your groceries in: " .. short(h)) end
    end
    say("your groceries stand at the door: " .. short(h))
  end)

  -- three ideas for the day, under the morning report
  function P.ideas(o)                             -- o: {safe, eaten(h)}
    local list = {}
    local function idea(t) if #list < 3 then list[#list + 1] = t end end
    for _, h in ipairs(H.mine()) do
      local t = tenants[H.keyOf(h)]
      if type(t) == "table" then
        if type(t.broken) == "table" then idea("have " .. t.broken.what .. " repaired at " .. short(h)) end
        if (t.owed or 0) > 0 then idea("ask " .. t.name .. " for the rent") end
      end
    end
    for _, h in ipairs(H.mine()) do
      if (o.safe or 0) > 0 and H.has(h, "safe") and not H.has(h, "alarm") then idea("put an alarm into " .. short(h)) end
      if average(H.keyOf(h)) < 40 then idea("have a word with the neighbours at " .. short(h)) end
      if not tenants[H.keyOf(h)] and (H.cfg().rent or 0) > 0 then idea("find a tenant for " .. short(h)) end
    end
    if #H.mine() == 0 then idea("look at a home in the app Homes") end
    idea("eat something, a full day is ahead")
    idea("go for a swim, it is good for you")
    idea("call a friend")
    return list
  end
  function P.lying(on)                            -- you lie down before the screen goes dark
    local ped = S.me()
    if not ped then return false end
    if not on then if held == ped then S.still(ped) end held = nil return true end
    if not H.cfg().lie or S.car(ped) or not S.canPose("sleep") then return false end
    held = ped
    S.pose(ped, "sleep")
    return true
  end
  vh.on_stop(function() P.lying(false) end)
  return P
end
