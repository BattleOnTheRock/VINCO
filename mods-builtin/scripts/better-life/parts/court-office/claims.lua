-- Court office, the claims themselves: from the letter to the money. Loaded by main.lua.
--   open       somebody owes you something, or wants something from you. A letter with a day to answer by
--   proof      0 to 100, what you can show for it (of a claim against you: what they can show). You collect: written down, photos of the place,
--              a registered demand, an expert, somebody who vouches for you
--   filed      at the counter of the courthouse, or on the phone: dearer, and a day later
--   heard      two or three decisions: how you tell it, what you say to the other side, and whether you take the middle
--   over       money or not, and "claim_done" to the part it came from. What you owe is paid, billed, or goes in four parts
-- H: {S, L, my = fn, save = fn, say = fn, log = fn, changed = fn, pay = fn, give = fn, owe = fn, canPay = fn, at = fn, place = fn, vouch = fn}

return function(vh, H)
  local S, L, M = H.S, H.L, {}
  local MOST, FROM, TO = 4, 9, 16                -- claims at a time; the hours of the court
  local MINE, THEIRS, LATE = 5, 3, 2             -- days to answer in: yours, one against you; days a hearing is ahead
  -- What the other side says, and three answers: the good one, one that changes nothing, one that harms you.
  local KINDS = {
    wage = {mine = {"The last shift was never finished, so I paid less", "Here are my hours, day by day", "I was there. Ask anybody", "You are a thief, and everybody knows it"}},
    repair = {mine = {"That car was old. Things wear out", "It is the same part you put in two days before", "It worked before I came to you", "You could not mend a bicycle"},
              yours = {"They took the car and left the bill on the counter", "The fault was still there when I drove off", "I meant to come back", "I do not pay amateurs"}},
    damage = {mine = {"They stopped for no reason at all", "I stood still. The dent is at the back", "It was not my fault", "People like you should walk"},
              yours = {"They drove into me and went on", "The dent they show is older than that day", "It went very fast", "Then learn how to park"}},
    deposit = {mine = {"They were the one who backed out", "I have your letter. You took the house off the market", "I wanted that house", "Keep it, and choke on it"},
               yours = {"The rooms were left like a battlefield", "Those marks were there on the first day. It is in the list", "It was not that bad", "I would do it again"}},
    neighbour = {mine = {"It was like that before", "It worked when I gave it to you. Here is the date", "We used to be friends", "I know what you did last summer"},
                 yours = {"It broke in their hands", "It was cracked when I got it, and I told you so", "It was an accident", "It was rubbish anyway"}},
    goods = {yours = {"The order has their name and address on it", "I reported it to the police. Here is the number", "I never got anything", "Send me another one"}},
    other = {mine = {"I do not owe anybody anything", "Here it is in your own words", "You know that is not true", "Say that again outside"},
             yours = {"We had a deal, and they broke it", "There is nothing in writing, and nobody signed", "I remember it differently", "You are a liar"}},
  }
  local function days(d) return d < 1 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days" end
  M.days = days
  local function clock() local h = S.hour() return h >= FROM and h < TO end
  local function kind(c) local k = KINDS[c.kind] or KINDS.other; return c.mine and (k.mine or KINDS.other.mine) or not c.mine and (k.yours or KINDS.other.yours) end
  function M.find(id) for i, c in ipairs(H.my().claims) do if c.id == id then return c, i end end end
  function M.name(c) return c.about:gsub("^%l", string.upper) end
  function M.state(c)
    if c.filed then return "Hearing " .. days(c.day - S.day()) end
    return (c.mine and "Yours to ask for, until " or "Answer until ") .. (c.due <= S.day() and "tonight" or days(c.due - S.day()))
  end
  -- That the court is with you: what you can show counts most. A claim against you turns it round.
  function M.chance(c, more)
    local v = c.mine and 15 + c.proof * 0.7 or 85 - c.proof * 0.6 + (c.counter or 0) * 0.7
    return math.floor(math.max(5, math.min(95, v + (more or 0))) + 0.5)
  end

  -- ---------------------------------------------------------------- a new one
  function M.open(v)                              -- {id, from, against, by, about, sum, proof, kind, at}: -> the claim, or nil and why
    local my = H.my()
    local from, id = tostring(v.from or "?"):sub(1, 30), tostring(v.id or "claim"):sub(1, 40)
    local own = from .. "|" .. id
    if type(v.about) ~= "string" or v.about == "" or not tonumber(v.sum) then return nil, "it says nothing" end
    if M.find(own) then return nil, "it is open already" end
    if #my.claims >= MOST then return nil, "the court office is full" end
    local mine = v.against ~= nil and v.against ~= "you"
    local who = tostring(mine and v.against or v.by or "Somebody"):sub(1, 30)
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and {x = v.at.x, y = v.at.y, z = tonumber(v.at.z) or 0.0} or nil
    local c = {id = own, from = from, theirs = id, who = who, mine = mine, about = v.about:sub(1, 90), sum = math.floor(math.max(10, math.min(20000, tonumber(v.sum)))), proof = math.floor(math.max(0, math.min(100, tonumber(v.proof) or 30))),
               kind = KINDS[v.kind] and v.kind or "other", at = at, opened = S.day(), due = S.day() + (mine and MINE or THEIRS), got = {}}
    table.insert(my.claims, 1, c)
    H.save()
    local name = M.name(c)
    if mine then
      L.send{id = c.id, sender = "Court office", subject = "You can ask for $" .. c.sum, due = c.due, app = "phone.docs", path = H.PATH, answers = {{id = "demand", text = "Send them a demand"}, {id = "file", text = "File it by phone"}, {id = "drop", text = "Let it be"}},
        text = name .. ". " .. c.who .. " would have to pay $" .. c.sum .. ". What you can show for it: " .. c.proof .. " of 100. Collect proof first, then file it at the courthouse, or on the phone. The paper is in Documents, Small claims."}
    else
      L.send{id = c.id, sender = "Court office", subject = "A claim against you: $" .. c.sum, due = c.due, registered = true, app = "phone.docs", path = H.PATH, answers = {{id = "pay", text = "I pay it"}, {id = "half", text = "I offer half"}, {id = "court", text = "See you in court"}},
        text = name .. ". " .. c.who .. " wants $" .. c.sum .. " from you. Pay, offer half, or let the court decide. Without a word from you it is decided without you " .. days(THEIRS) .. "."}
    end
    H.log("claim %s: %s, $%d, proof %d, %s", c.id, c.about, c.sum, c.proof, mine and "yours, against " .. who or "against you, from " .. who)
    H.changed()
    return c
  end

  -- ---------------------------------------------------------------- the end
  -- sum: what is paid in the end, by them or by you. won: they pay you, or you need not pay.
  local function over(c, won, sum, why, quiet)
    local _, i = M.find(c.id)
    if not i then return end
    local my = H.my()
    table.remove(my.claims, i)
    sum = math.floor(sum)
    table.insert(my.done, 1, {about = c.about, who = c.who, mine = c.mine, won = won, sum = sum, why = why, day = S.day()})
    while #my.done > 8 do table.remove(my.done) end
    H.save()
    L.drop(c.id)
    L.unvisit(c.id)
    if M.busy == c.id then M.busy = nil end
    local rest = 0
    if sum > 0 and c.mine then H.give(sum, c.about) elseif sum > 0 then rest = H.owe(sum, c.about, c.who) end
    local text = why:gsub("^%l", string.upper) .. (rest > 0 and ". You pay it in four parts, one a day" or "")
    if not quiet then vh.note{kind = c.mine and sum > 0 and "receipt" or "info", title = "Small claims", text = M.name(c) .. ". " .. text, amount = sum > 0 and (c.mine and "+$" or "$") .. sum or nil, seconds = 10} end
    vh.emit("claim_done", {from = c.from, id = c.theirs, won = won, sum = sum, why = why, mine = c.mine, against = c.who})
    if c.heard then S.deed("small_claim", {points = won and 1 or 0, seen = "witness", who = c.who}) end
    if c.heard and sum >= 1000 then S.news("The small claims court decided a dispute: " .. c.about, {kind = "people"}) end      -- what a judge decided, and only what is worth a line
    H.log("claim %s over: %s, $%d, %s", c.id, won and "won" or "lost", sum, why)
    H.changed()
  end
  M.over = over
  local function costs() return S.cost(45) end

  -- ---------------------------------------------------------------- proof
  local function add(c, key, points, text)
    if c.got[key] == true then return end
    c.got[key] = true
    if c.mine then c.proof = math.min(95, c.proof + points) else c.counter = math.min(95, (c.counter or 0) + points) end
    H.save()
    H.changed()
    if text then H.say(text) end
  end
  local PROOF = {
    {id = "write", text = "Write down what happened", sub = "Today, while you still know it", points = 10, now = function(c) add(c, "write", 10, "written down, with the date and the hour") end},
    {id = "photo", text = "Take photos of the place", sub = "Where it happened", points = 20, why = function(c)
        if not c.at then return "There is no place to take a photo of" end
        local p = S.me() and S.pos(S.me())
        return (not p or S.far(p, c.at) > 40) and "Go there, or send somebody" or nil
      end, now = function(c) add(c, "photo", 20, "six photos, with the date on them") end},
    {id = "sent", key = "photo", text = "Send somebody for the photos", sub = "They come tomorrow, and show less", points = 12, price = 20, wait = 1, why = function(c) return not c.at and "There is no place to take a photo of" or nil end, done = "the photos you ordered are there"},
    {id = "expert", text = "Ask an expert", sub = "Their paper comes tomorrow", points = 25, price = 90, wait = 1, done = "the expert agrees with you, in writing"},
    {id = "witness", text = "Ask somebody who knows you", sub = "Whoever trusts you speaks for you", points = 12, ask = true},
  }
  local BY = {}
  for _, p in ipairs(PROOF) do BY[p.id] = p end
  function M.whyProof(c, p)
    if c.got[p.key or p.id] then return type(c.got[p.key or p.id]) == "number" and "It is on its way" or "You have that" end
    if M.busy then return "One thing at a time" end
    local why = p.why and p.why(c)
    if why then return why end
    if p.price and not H.canPay(S.cost(p.price)) then return "You do not have $" .. S.cost(p.price) end
  end
  function M.collect(c, id)
    local p = BY[id]
    if not p then return end
    local why = M.whyProof(c, p)
    if why then return H.say(why:gsub("^%u", string.lower)) end
    if p.price then
      local paid, no = H.pay(S.cost(p.price), "proof for a claim")
      if not paid then return H.unpaid(S.cost(p.price), no) end
    end
    if p.now then return p.now(c) end
    if p.wait then
      c.got[p.key or p.id] = S.day() + p.wait
      c.coming = c.coming or {}
      c.coming[#c.coming + 1] = {id = p.id, day = S.day() + p.wait}
      H.save()
      H.changed()
      return H.say("ordered. It is there tomorrow")
    end
    H.vouch(function(name)
      if not M.find(c.id) or c.got.witness then return end
      if name then add(c, "witness", p.points, name .. " speaks for you") else H.say("nobody you know would speak for you yet. Friends, colleagues and neighbours can") end
    end)
  end
  -- A registered demand: some pay when they see the stamp. The answer comes on the next day.
  function M.demandPrice(phone) return S.cost(phone and 12 or 8) end
  function M.whyDemand(c, phone)
    if not c.mine then return "They want it from you" end
    if c.got.demand then return c.demand and "The answer comes tomorrow" or "They do not answer" end
    if c.filed then return "The court has it now" end
    if not H.canPay(M.demandPrice(phone)) then return "You do not have $" .. M.demandPrice(phone) end
  end
  function M.demand(c, phone)
    local why = M.whyDemand(c, phone)
    if why then return H.say(why:gsub("^%u", string.lower)) end
    local paid, no = H.pay(M.demandPrice(phone), "a registered letter")
    if not paid then return H.unpaid(M.demandPrice(phone), no) end
    c.demand, c.due = S.day() + 1, math.max(c.due, S.day() + 3)
    add(c, "demand", 10, "the demand is on its way, registered. They have until tomorrow")
    return true
  end

  -- ---------------------------------------------------------------- filing
  function M.feeFor(phone) return S.cost(phone and 45 or 30) end
  function M.whyFile(c, phone)
    if c.filed then return "The hearing is " .. days(c.day - S.day()) end
    if not phone then
      if not clock() then return "Between 9 and 16" end
      if not H.at() then return "Come to the courthouse" end
    end
    if c.mine and not H.canPay(M.feeFor(phone)) then return "You do not have $" .. M.feeFor(phone) end
  end
  function M.file(c, phone, counter)              -- counter: somebody at a counter does it, the place is looked at there
    local why = M.whyFile(c, phone or counter)
    if why then H.say(why:gsub("^%u", string.lower)) return nil end
    local fee = c.mine and M.feeFor(phone and not counter) or 0
    if fee > 0 then
      local paid, no = H.pay(fee, "a claim at court")
      if not paid then H.unpaid(fee, no) return nil end
    end
    c.filed = true
    c.day = L.visit(c.id, "Small claims: " .. c.about, S.day() + (phone and not counter and LATE or 1), 11, (H.place()))
    H.save()
    L.drop(c.id)
    H.say("filed. The hearing is " .. days(c.day - S.day()) .. ", between 9 and 16. Come, or be heard on the phone")
    H.log("claim %s filed %s, heard on day %d", c.id, phone and "on the phone" or "at the counter", c.day)
    H.changed()
    return c.day
  end

  -- ---------------------------------------------------------------- a claim against you, without the court
  function M.payAll(c)
    if not H.canPay(c.sum) then return H.say("you do not have $" .. c.sum .. ". Offer half, or let the court decide: then it goes in parts") end
    over(c, false, c.sum, "you paid it")
  end
  function M.half(c)
    if c.offered then return H.say("they want all of it") end
    c.offered = true
    H.save()
    if math.random(100) <= 75 - c.proof * 0.4 then return over(c, false, math.max(1, c.sum // 2), c.who .. " takes half, and it is over") end
    H.say(c.who .. " wants all of it. The court is left, or the money")
    H.changed()
  end
  function M.drop(c) if c.mine then over(c, false, 0, "you let it be") end end

  -- ---------------------------------------------------------------- the hearing
  function M.whyHear(c, phone)
    if not c.filed then return "File it first" end
    if c.day > S.day() then return "It is " .. days(c.day - S.day()) end
    if not clock() then return S.hour() < FROM and "From 9 o'clock" or "The court has closed" end
    if not phone and not H.at() then return "Come to the courthouse" end
    if M.busy then return "One thing at a time" end
    return H.quiet()
  end
  local function verdict(c, chance)
    c.heard = true
    local v = math.random(100)
    if c.mine then
      if v <= chance then return over(c, true, c.sum, "the court gave you all of it") end
      if v <= chance + 15 then return over(c, true, c.sum // 2, "the court gave you half of it") end
      return over(c, false, 0, "the court did not believe you")
    end
    if v <= chance then return over(c, true, 0, "the claim is off. You owe nothing") end
    if v <= chance + 15 then return over(c, false, c.sum // 2, "the court says you owe half of it") end
    over(c, false, c.sum + costs(), "you owe it, and the costs of the court")
  end
  M.verdict = verdict
  function M.hear(c, phone)
    local why = M.whyHear(c, phone)
    if why then H.say(why:gsub("^%u", string.lower)) return false end
    M.busy = c.id
    local more = phone and -10 or 0
    local function stop() if M.busy == c.id then M.busy = nil end H.say("the judge waits until four. Come back, or be heard on the phone") H.changed() end
    local function ask(o, fn)
      o.seconds, o.side = 60, "Small claims"
      o.on_answer = function(id)
        if not id or M.busy ~= c.id or not M.find(c.id) then return stop() end
        vh.after(300, function() if M.busy == c.id and M.find(c.id) then fn(id) end end)
      end
      M.panel = vh.talk(o) or nil
      if not M.panel then M.busy = nil; H.say("not now. Try again in a moment") end
    end
    local function middle()                       -- the judge's own number: certain, but less than all of it
      local chance = M.chance(c, more)
      local offer = math.max(1, math.floor(c.sum * (c.mine and math.max(20, math.min(75, chance - 10)) or math.max(20, math.min(75, 100 - chance - 5))) / 100))
      ask({name = "Judge Whitlock", text = (c.mine and "I would give you $" .. offer .. " here and now. Or I decide, and then it is all, half or nothing." or "Pay $" .. offer .. " and we close the file. Or I decide, and then it may be all of it, and the costs."),
        options = {{id = "take", text = c.mine and "I take the $" .. offer or "I pay the $" .. offer}, {id = "decide", text = "Please decide", right = chance .. " %"}}}, function(id)
          if id == "decide" then return verdict(c, chance) end
          c.heard = true
          over(c, c.mine, offer, "you met in the middle")
        end)
    end
    local function other()
      local k = kind(c)
      local list = {{id = "good", text = k[2]}, {id = "same", text = k[3]}, {id = "bad", text = k[4]}}
      local first = c.sum % 3                     -- the good one does not always stand in the same place
      local options = {}
      for i = 1, 3 do options[i] = list[(first + i - 1) % 3 + 1] end
      ask({name = c.who, text = k[1] .. ".", options = options}, function(id) more = more + (id == "good" and 15 or id == "bad" and -15 or 0); middle() end)
    end
    local shown = c.mine and c.proof or c.counter or 0
    ask({name = "Judge Whitlock", text = M.name(c) .. ", $" .. c.sum .. ". " .. (c.mine and "What do you have to show for it?" or "What do you say to it?"), options = {
        {id = "proof", text = "It is all in here", why = shown < 25 and "You have next to nothing" or nil}, {id = "word", text = "You have my word"}, {id = "more", text = c.mine and "It is even more than that" or "I never saw these people"}}}, function(id)
          more = more + (id == "proof" and 10 or id == "more" and (c.proof >= 60) == c.mine and 5 or id == "more" and -15 or 0)
          other()
        end)
    return true
  end

  -- ---------------------------------------------------------------- the days
  L.answered(function(id, what)
    local c = M.find(id)
    if not c then return end
    if what == "demand" and not M.demand(c, true) or what == "file" and not M.file(c, true) or what == "court" and not M.file(c, true) then return end
    if what == "drop" then M.drop(c) elseif what == "pay" then M.payAll(c) elseif what == "half" then M.half(c) end
  end)
  local function owns(c) return (c.mine and "yours: " or "against you: ") .. c.about end
  function M.tick()                               -- once a second: what a new day or a late hour ends
    local my, today, hour = H.my(), S.day(), S.hour()
    for i = #my.claims, 1, -1 do
      local c = my.claims[i]
      for k = #(c.coming or {}), 1, -1 do
        local e = c.coming[k]
        if today >= e.day then
          table.remove(c.coming, k)
          local p = BY[e.id]
          if p then c.got[p.key or p.id] = nil; add(c, p.key or p.id, p.points, p.done) end
        end
      end
      if c.demand and today >= c.demand then
        c.demand = nil
        H.save()
        if math.random(100) <= 20 + c.proof * 0.35 then over(c, true, c.sum, c.who .. " paid after your letter")
        else H.say(c.who .. " does not answer. The court is left"); H.changed() end
      elseif M.busy ~= c.id then
        if c.filed and c.kept and (c.keptAt or 0) >= TO - 2 and (today > c.day or today == c.day and hour >= TO) then      -- you could not come: another day
          local why = c.kept
          c.kept, c.keptAt = nil, nil
          c.day = L.visit(c.id, "Small claims: " .. c.about, hour < TO and today or today + 1, 11, (H.place()))
          H.save()
          local d = c.day - today
          H.say("the hearing is put off: " .. (why == "custody" and "you were held" or why == "hospital" and "you were in hospital" or "something else was more important") .. (d < 1 and ". It is today" or d == 1 and ". It is tomorrow" or ". It is in " .. d .. " days"))
          H.changed()
        elseif c.filed and (today > c.day or today == c.day and hour >= TO) then
          if c.mine then over(c, false, 0, "you did not come, so it is off")
          else over(c, c.proof < 25, c.proof >= 25 and c.sum or 0, c.proof >= 25 and "decided without you: you pay it" or "they could show nothing. It is off") end
        elseif not c.filed and today > c.due then
          if c.mine then over(c, false, 0, "nobody asked for it any more")
          else over(c, c.proof < 25, c.proof >= 25 and c.sum or 0, c.proof >= 25 and "decided without you: you pay it" or "they could show nothing. It is off") end
        end
      end
    end
  end
  -- Once a second while a mission runs, or a cell or the hospital has you. Whoever is still held in the last two hours of the court
  -- could not come: the hearing is put off (M.tick). Whoever was free again before that had the time.
  function M.held(why)
    local today, hour, any = S.day(), S.hour(), false
    if not clock() then return end
    for _, c in ipairs(H.my().claims) do if c.filed and c.day == today and (c.kept ~= why or c.keptAt ~= hour) then c.kept, c.keptAt, any = why, hour, true end end
    if any then H.save() end
  end
  function M.again() for _, c in ipairs(H.my().claims) do if c.filed then L.again(c.id, "Small claims: " .. c.about, c.day, 11, (H.place())) end end end
  function M.earlier()                            -- an older save: nothing lies further ahead than it can
    local today = S.day()
    for _, c in ipairs(H.my().claims) do
      c.due, c.opened = math.min(c.due, today + MINE), math.min(c.opened or today, today)
      if c.day then c.day = math.min(c.day, today + 14) end
      if c.demand then c.demand = math.min(c.demand, today + 1) end
      for _, e in ipairs(c.coming or {}) do e.day = math.min(e.day, today + 1) end
    end
  end
  function M.today() for _, c in ipairs(H.my().claims) do if c.filed and c.day == S.day() then return c end end end

  -- ---------------------------------------------------------------- the paper
  function M.press(act)
    local what, id = tostring(act or ""):match("^(%l+):(.+)$")
    local c = id and M.find(id)
    if not c then return false end
    if BY[what] then M.collect(c, what)
    elseif what == "demand" then M.demand(c, true)
    elseif what == "file" then M.file(c, true)
    elseif what == "here" then M.file(c, false)
    elseif what == "phone" then M.hear(c, true)
    elseif what == "hear" then M.hear(c, false)
    elseif what == "pay" then M.payAll(c)
    elseif what == "half" then M.half(c)
    elseif what == "drop" then M.drop(c)
    elseif what == "way" then H.way() else return false end
    return true
  end
  function M.items(items)
    local function put(i) items[#items + 1] = i end
    for _, c in ipairs(H.my().claims) do
      put({kind = "card", text = M.name(c), sub = (c.mine and "Yours, against " or "Against you, from ") .. c.who, right = "$" .. c.sum, tone = c.mine and "good" or "warn",
        fields = {{"Where it stands", M.state(c)}, {c.mine and "What you can show" or "What they can show", c.proof .. " of 100"}, {"Chance in court", M.chance(c) .. " %"}}})
      if not c.filed or c.day > S.day() then
        for _, p in ipairs(PROOF) do
          local why = M.whyProof(c, p)
          if why ~= "There is no place to take a photo of" and not (p.id == "sent" and c.got.photo) then put({kind = "button", act = p.id .. ":" .. c.id, text = p.text, sub = p.sub, right = p.price and "$" .. S.cost(p.price) or nil, why = why}) end
        end
      end
      if c.mine and not c.filed then
        put({kind = "button", act = "demand:" .. c.id, text = "Send a registered demand", sub = "Some pay when they see the stamp", right = "$" .. M.demandPrice(true), why = M.whyDemand(c, true)})
        put({kind = "button", act = "here:" .. c.id, text = "File it here at the courthouse", right = "$" .. M.feeFor(false), why = M.whyFile(c, false)})
        put({kind = "button", act = "file:" .. c.id, text = "File it by phone", sub = "A day later", right = "$" .. M.feeFor(true), why = M.whyFile(c, true)})
        put({kind = "button", act = "drop:" .. c.id, text = "Let it be", confirm = "Nobody will ask again. Let it be?"})
      elseif not c.filed then
        put({kind = "button", act = "pay:" .. c.id, text = "Pay it", right = "$" .. c.sum, why = not H.canPay(c.sum) and "You do not have $" .. c.sum or nil})
        put({kind = "button", act = "half:" .. c.id, text = "Offer half", right = "$" .. math.max(1, c.sum // 2), why = c.offered and "They want all of it" or nil})
        put({kind = "button", act = "file:" .. c.id, text = "See them in court", sub = "The hearing is in two days", why = M.whyFile(c, true)})
      else
        put({kind = "button", act = "hear:" .. c.id, text = "Go in", sub = "At the courthouse", why = M.whyHear(c, false)})
        put({kind = "button", act = "phone:" .. c.id, text = "Be heard on the phone", sub = "The judge believes you a little less", why = M.whyHear(c, true)})
        put({kind = "button", act = "way:" .. c.id, text = "The way to the courthouse"})
      end
    end
  end
  M.owns, M.PROOF, M.KINDS, M.clock = owns, PROOF, KINDS, clock
  return M
end
