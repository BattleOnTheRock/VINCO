-- Looking at a home before you buy it: agents with a name, appointments, what is wrong with a home, and a survey that finds it.
-- Part of parts/home (estate.lua loads it and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   faults   drawn once for every home and kept. Some can be seen, by day or in the evening; the rest only a survey finds. What nobody
--            found before you bought comes to light within days, and a fault that is not repaired grows by a quarter every five days
--   agents   four people, each has their homes. One tells you everything, one nothing; who is stood up remembers it
--   visit    an appointment is a date for the Planner. The agent waits at the door from an hour before until two hours after it. With
--            "People at my homes" off, or no room for one more person, the talk opens without anybody standing there
-- Motel rooms have no faults. Homes you owned before 0.10 stay as they were. Nobody has seen an agent stand at a door in the game yet.
return function(vh, A)
  local H, S, L = A.H, A.S, {}
  local faults = vh.store.get("faults", {})       -- home id -> {f = {damp = 1 hidden | 2 can be seen}, known = {damp = day}, next = day the next comes to light}
  local surveys = vh.store.get("surveys", {})     -- home id -> the minute it is ready, or true
  local agents = vh.store.get("agents", {})       -- "a1" to "a4" -> {trust, model}
  local visit = vh.store.get("visit", nil)        -- the appointment: {id, day, hour, met}
  local been = vh.store.get("been", {})           -- home id -> {day = bool, night = bool, on = day of the last look}
  local FAULTS = {                                -- id, name, share of the price, when it is noticed, by what
    {"damp", "Damp walls", 0.05, "day", "There is a dark patch behind the cupboard."},
    {"roof", "Leaking roof", 0.07, "day", "The ceiling has rings from old rain."},
    {"wiring", "Old wiring", 0.05, "night", "The lamps flicker now and then."},
    {"drains", "Slow drains", 0.035, "day", "The sink takes its time."},
    {"pests", "Termites", 0.03, "day", "Fine dust lies under the beams."},
    {"noise", "Loud street", 0.06, "night", "You hear every word from outside."},      -- nobody can repair that
  }
  local GROUND = {                                -- the same for land, docks and shops
    {"fence", "Broken fence", 0.04, "day", "There is a hole in the fence."},
    {"soft", "Soft ground", 0.06, "day", "The ground gives way after rain."},
    {"rot", "Rust and rot", 0.05, "day", "The wood is soft and the iron is brown."},
    {"lights", "Dead lights", 0.03, "night", "Half of the lamps stay dark."},
    {"way", "A right of way", 0.05, "night", "People walk across it in the evening, and they may."},      -- nobody can repair that either
  }
  L.FAULTS, L.GROUND = FAULTS, GROUND
  local byName, STAYS = {}, {noise = true, way = true}
  for _, list in ipairs({FAULTS, GROUND}) do for _, f in ipairs(list) do byName[f[1]] = f end end
  local function kinds(h) return h.land and GROUND or FAULTS end
  local function on() return H.cfg().faults ~= false end
  local function keep() A.save("faults", faults) end
  local function base(h) return h.price or H.spot end
  local function evening() local t = S.hour(); return t >= 19 or t < 7 end

  -- ---------------------------------------------------------------- what is wrong with it
  function L.draw(h, chance)                      -- once; chance: % for each
    if faults[h.id] or not on() or h.kind == "room" then return end
    local f, c = {}, 0
    for _, x in ipairs(kinds(h)) do
      if c < 3 and math.random(100) <= chance then f[x[1]], c = math.random(100) <= 60 and 2 or 1, c + 1 end
    end
    faults[h.id] = {f = f, known = {}}
    keep()
  end
  function L.of(h)                                -- what there is, known or not; nil: nothing was ever drawn
    if not h.id or not on() then return end
    if not faults[h.id] and not H.owned()[h.id] then L.draw(h, h.worn and 32 or 17) end
    return faults[h.id]
  end
  function L.cost(h, id)
    local r, x = faults[h.id], byName[id]
    local since = r and tonumber(r.known[id])
    local grown = since and H.owned()[h.id] and not STAYS[id] and math.min(1, math.max(0, S.day() - since) // 5 * 0.25) or 0
    return math.max(40, math.floor(base(h) * x[3] * (1 + grown) / 10 + 0.5) * 10)
  end
  function L.known(h)                             -- {id, name, cost, repair = can be repaired}
    local r, list = L.of(h), {}
    if r then for _, x in ipairs(kinds(h)) do if r.f[x[1]] and r.known[x[1]] then list[#list + 1] = {id = x[1], name = x[2], cost = L.cost(h, x[1]), repair = not STAYS[x[1]]} end end end
    return list
  end
  function L.sum(h) local v = 0; for _, f in ipairs(L.known(h)) do v = v + f.cost end return v end
  local function hidden(h) local r, list = L.of(h), {}; if r then for _, x in ipairs(kinds(h)) do if r.f[x[1]] and not r.known[x[1]] then list[#list + 1] = x end end end return list end
  function L.find(h, how)                         -- "look": what can be seen at this hour; "all"; "one" -> the new ones
    local new = {}
    for _, x in ipairs(hidden(h)) do
      if how == "all" or how == "one" and #new == 0 or how == "look" and faults[h.id].f[x[1]] == 2 and (x[4] == "night") == evening() then
        faults[h.id].known[x[1]] = S.day()
        new[#new + 1] = x
      end
    end
    if #new > 0 then keep() end
    return new
  end
  function L.fixed(h, id)
    local r = faults[h.id]
    if r then r.f[id], r.known[id] = nil, nil; keep() end
  end
  function L.look(h)                              -- you go through the rooms -> what you say about it
    local b = been[h.id] or {}
    b[evening() and "night" or "day"], b.on = true, S.day()
    been[h.id] = b
    A.save("been", been)
    local text = {}
    for _, x in ipairs(L.find(h, "look")) do text[#text + 1] = x[5] end
    return #text > 0 and table.concat(text, " ") or A.w(h, "Nothing strikes you. A survey looks behind the walls.", "Nothing strikes you. A survey looks closer.")
  end
  function L.seen(h) return been[h.id] end

  -- ---------------------------------------------------------------- a survey
  function L.price(h) return S.cost(math.floor((90 + math.min(1000, h.size) * 0.6) / 10 + 0.5) * 10) end
  function L.survey(h) return h.id and surveys[h.id] end
  function L.order(h)
    local why = A.pay(L.price(h), {kind = "survey", k = h.id, text = "Survey: " .. A.short(h)})
    if why then return A.say("no survey - " .. why) end
  end
  function A.DONE.survey(d, ok)
    local h = A.byId(d.k)
    if not h or surveys[d.k] then return "back" end
    if not ok then return A.say("no survey - the bank did not book the payment") end
    surveys[d.k] = S.minute() + 180
    A.save("surveys", surveys)
    A.say("the surveyor is on the way to " .. A.short(h) .. ". The report comes in three hours")
  end
  local function report(h)
    surveys[h.id] = true
    A.save("surveys", surveys)
    L.find(h, "all")
    local list, text = L.known(h), {}
    for _, f in ipairs(list) do text[#text + 1] = f.name .. " " .. A.money(f.cost) end
    A.letter("the survey", A.short(h) .. ": " .. (#list == 0 and A.w(h, "nothing was found. The home is sound.", "nothing was found. It is sound.") or table.concat(text, ", ") .. "."), (H.owned()[h.id] and "my:" or "h:") .. h.id)
    A.say(A.short(h) .. (#list == 0 and " - the survey found nothing" or " - the survey is there, " .. A.money(L.sum(h)) .. " of repairs"))
  end

  -- ---------------------------------------------------------------- the agents
  local AGENTS = {                                -- name, manner, how they greet, what they say when you ask for the bad points
    {"Paula Reyes", "Says it as it is", "You are on time, I like that. Ask me anything.", nil},
    {"Buck Lindqvist", "Always in a hurry", "There you are! Three others want to see it today. What do you say?", "Bad points? Not one. Sign today and it is yours."},
    {"Inez Corrado", "Loves to talk", "Come in, come in! I know everybody in this street.", "Well, the neighbours hear a lot. And tell even more."},
    {"Walter Osei", "Knows every figure", "Good day. I have the papers here, page by page.", "The figures are in order. The walls you should have looked at."},
  }
  L.AGENTS = AGENTS
  function L.agent(h) local v = 3; for i = 1, #h.id do v = (v * 31 + h.id:byte(i)) % 1000003 end return v % #AGENTS + 1 end
  local function file(i) local a = agents["a" .. i]; if type(a) ~= "table" then a = {}; agents["a" .. i] = a end return a end
  function L.trust(i) return tonumber(file(i).trust) or 50 end
  local function trust(i, by)
    file(i).trust = math.max(0, math.min(100, L.trust(i) + by))
    A.save("agents", agents)
  end
  local GOOD = {room = "It is cheap, it is clean and the door locks.", trailer = "Your own four walls for the price of a used car.", house = "A front door of your own, and nobody above you.",
    flat = "The address is good, and somebody else looks after the stairs.", villa = "Space, quiet, and a drive where the neighbours only see the hedge.",
    airstrip = "A field of your own. Nobody sends you a bill for landing.", helipad = "You land, you shut the door, you are there.", hangar = "Small field, short ways. Your plane costs you no stand here.",
    dock = "Deep enough, and out of the wind. Your boat lies here for nothing.", boathouse = "Dry in winter, close to the water in summer.", shop = "People walk past all day. Open something, or let it.", plot = "No neighbours. Put up a tent and nobody asks for a permit."}
  local function bad(h, i)
    if i == 1 then
      local list = hidden(h)
      if list[1] then faults[h.id].known[list[1][1]] = S.day(); keep(); return list[1][5] .. " I would have that looked at." end
      return #L.known(h) > 0 and "You have found it all yourself. There is no more." or "I looked for one and found none."
    end
    return AGENTS[i][4]
  end
  local function around(h)
    local t = A.town and A.town.trend(h.area) or 0
    if t > 0.01 then return "Prices here are going up. Next week it costs more." elseif t < -0.01 then return "Prices here are going down. That is good for you, not for the seller." end
    return "Prices here stand still. A quiet part of town."
  end
  function L.talk(h, q, text, asked)
    local i = L.agent(h)
    asked = asked or {}
    if visit and visit.id == h.id then visit.talked = true end
    local function ask(id, line) return {id = id, text = line, why = asked[id] and "You have asked that" or nil} end
    vh.talk{ped = q and not q.over and q.ped or nil, name = AGENTS[i][1], level = L.trust(i) >= 70 and 4 or L.trust(i) >= 35 and 3 or 2, seconds = 60, text = text or AGENTS[i][3],
      options = {ask("good", "What is good about it?"), ask("bad", "And what is not?"), ask("area", "What is this part of town like?"), ask("why", "Why is it for sale?"), ask("take", "What would the seller take?"),
        ask("look", "I will look around"), {id = "offer", text = "I want to make an offer"}, {id = "bye", text = "I will think about it"}},
      on_answer = function(id)
        if not id or id == "bye" or id == "offer" then
          L.over(h, q)
          if id == "offer" and A.talks then A.talks.panel(h) end
          return
        end
        asked[id] = true
        local say = id == "good" and GOOD[h.kind] or id == "bad" and bad(h, i) or id == "area" and around(h) or id == "why" and (A.talks and A.talks.why(h) or "The seller does not say.")
          or id == "take" and (A.talks and A.talks.hint(h, i) or "The price is the price.") or L.look(h)
        vh.after(50, function() L.talk(h, q, say, asked) end)
      end}
  end
  function L.over(h, q, by)                       -- the viewing is done. by: what they think of it, else 5 more
    if visit and visit.id == h.id then
      visit = nil
      vh.store.delete("visit")
      S.undate("visit")
      if by ~= 0 then trust(L.agent(h), by or 5) end
    end
    if q then S.leave(q, "done") end
  end

  -- ---------------------------------------------------------------- the appointment
  L.SLOTS = {"In two hours", "At 20:00", "Tomorrow at 10:00"}
  function L.visit() return visit end
  function L.book(h, slot)
    if visit then S.undate("visit") end
    local day, hour = S.day(), S.hour()
    if slot == 1 then hour = hour + 2 elseif slot == 2 then day, hour = hour >= 19 and day + 1 or day, 20 else day, hour = day + 1, 10 end
    if hour > 23 then day, hour = day + 1, hour - 24 end
    visit = {id = h.id, day = day, hour = hour}
    A.save("visit", visit)
    S.date("visit", "Viewing: " .. A.short(h), day, hour, h)
    A.say(AGENTS[L.agent(h)][1] .. " meets you there: " .. L.when(visit) .. ", " .. A.short(h))
  end
  function L.when(v)
    local d = v.day - S.day()
    return string.format("%s %02d:00", d <= 0 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days", v.hour)
  end
  function L.cancel()                             -- in time it is no trouble
    if not visit then return end
    local h = A.byId(visit.id)
    if h and visit.day * 1440 + visit.hour * 60 - S.minute() < 30 then trust(L.agent(h), -5) end
    visit = nil
    vh.store.delete("visit")
    S.undate("visit")
    A.say("the viewing is called off")
  end
  vh.on("date_ask", function() local h = visit and A.byId(visit.id); if h then S.date("visit", "Viewing: " .. A.short(h), visit.day, visit.hour, h) end end)
  local function meet(h)
    visit.met = true
    A.E.seeing = {h = h, till = vh.ticks() + 600000}      -- its doors are open now
    local i = L.agent(h)
    local a = file(i)
    vh.after(0, function()
      local at = h.land and (A.grounds and A.grounds.footing(h)) or not h.land and h      -- a dock is water and a field a runway: only where you walked yourself
      local q = at and H.cfg().people ~= false and A.P.stands(h, "agent", {at = at, pose = "clipboard", text = "Talk to " .. AGENTS[i][1], name = AGENTS[i][1], stay = 300000, model = a.model,
        on_use = function(who) S.offer(who); L.talk(h, who) end, gone = function(why, who)      -- went off without a word: no trust for it. Dead by your hand: the agency hears who was with them
          if why == "done" then return end
          local dead = why == "dead" and who and S.byYou(who.ped)
          L.over(h, nil, dead and -40 or not (visit and visit.talked) and 0 or why == "dead" and 0 or nil)
        end})
      if q then
        a.model = a.model or S.keep(q.ped)
        A.save("agents", agents)
        return A.say(AGENTS[i][1] .. " is waiting at the door")
      end
      L.talk(h)
    end)
  end
  function L.tick()
    for id, at in pairs(surveys) do
      if at ~= true and S.minute() >= at then local h = A.byId(id); if h then report(h) else surveys[id] = true end end
    end
    if not visit or visit.met then return end
    local h, m, at = A.byId(visit.id), S.minute(), visit.day * 1440 + visit.hour * 60
    if not h or H.owned()[h.id] then visit = nil; vh.store.delete("visit"); return S.undate("visit") end
    if m > at + 120 and (S.engaged() == "custody" or S.engaged() == "hospital") then      -- in a cell, or in a bed: they know, and come a day later
      visit.day, visit.hour = S.day() + 1, visit.hour
      A.save("visit", visit)
      S.undate("visit")
      S.date("visit", "Viewing: " .. A.short(h), visit.day, visit.hour, h)
      return A.say(AGENTS[L.agent(h)][1] .. " meets you there: " .. L.when(visit) .. ", " .. A.short(h))
    end
    if m > at + 120 then
      visit = nil
      vh.store.delete("visit")
      S.undate("visit")
      trust(L.agent(h), -15)
      A.letter("you were not there", A.short(h) .. ": " .. AGENTS[L.agent(h)][1] .. " waited for you. Please call it off next time.", "h:" .. h.id)
      return A.say(AGENTS[L.agent(h)][1] .. " has gone home. You missed the viewing")
    end
    local ped, p = A.me()
    if m >= at - 60 and p and A.flat(p, h) < (h.land and 50 or 35) and math.abs(p.z - h.z) <= 12 and not S.car(ped) and not H.busy() and S.free() then meet(h) end
  end
  function L.postpone()                               -- a mission: the appointment is a day later
    if visit and not visit.met and S.minute() > visit.day * 1440 + visit.hour * 60 + 60 then
      visit.day = S.day() + 1
      A.save("visit", visit)
      local h = A.byId(visit.id)
      if h then S.date("visit", "Viewing: " .. A.short(h), visit.day, visit.hour, h); A.letter("we have moved it", A.short(h) .. ": " .. AGENTS[L.agent(h)][1] .. " comes " .. L.when(visit) .. " instead.", "v:" .. h.id) end
    end
  end
  function L.again()
    local day = S.day()
    if visit then visit.met = nil; if visit.day > day + 1 then visit.day = day + 1; A.save("visit", visit) end end
    for id, at in pairs(surveys) do if at ~= true and at > S.minute() + 180 then surveys[id] = S.minute() + 180 end end
    for _, r in pairs(faults) do
      if r.next and r.next > day + 5 then r.next = day + 5 end
      for id, since in pairs(r.known) do if since > day then r.known[id] = day end end
    end
    keep()
    A.save("surveys", surveys)
  end

  -- ---------------------------------------------------------------- once it is yours
  function L.bought(h)
    if visit and visit.id == h.id then L.over(h) end
    trust(L.agent(h), 10)
    local r = faults[h.id]
    if r then
      for id in pairs(r.known) do r.known[id] = S.day() end      -- from today on it is yours to repair
      r.next = S.day() + math.random(2, 5)
      keep()
    end
  end
  function L.noted(id, back) if back then faults[id] = next(back) and back or nil; keep() end return faults[id] end      -- for the receipts
  function L.gone(id) faults[id], surveys[id], been[id] = nil, nil, nil; keep(); A.save("surveys", surveys); A.save("been", been) end      -- sold: whoever looks next finds another home
  function L.noon()
    for id, r in pairs(faults) do
      local h = H.owned()[id] and A.byId(id)
      if h and r.next and S.day() >= r.next and on() then
        local x = L.find(h, "one")[1]
        r.next = x and S.day() + 3 or nil
        if x then
          A.letter("something has come to light", A.short(h) .. ": " .. x[2] .. ". " .. (STAYS[x[1]] and "Nobody can repair that. It lowers the price." or "The repair costs " .. A.money(L.cost(h, x[1])) .. ". It gets dearer the longer you wait."), "up:" .. id)
          A.say(A.short(h) .. " - " .. x[2]:lower())
        end
        keep()
      end
    end
  end
  return L
end
