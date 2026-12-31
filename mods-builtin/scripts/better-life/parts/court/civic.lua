-- Record and court, the two things that are no crime: jury duty, and small claims between you and others.
--   jury duty      a letter now and then, only to somebody with nothing open and no conviction. Two days later a short case: both sides
--                  speak, you may ask one thing, the other four are two against two, and your vote decides. Days later you hear whether
--                  it was right. Whoever does not want to says so, and nothing follows
--   small claims   wages that were kept back, a deposit, a damage. One of yours: remind them, go to court, or let it be. One against you
--                  (you hit a car): pay, offer half, or go to court. Nothing of it ever comes into the register
-- Other mods send "claim" {from, id, who, what, sum, mine = bool, proof = 0 to 2}. Everything has an end: a claim nobody cares for is
-- decided without you after three days, and what you then owe is an ordinary debt.
-- H: {S, my = fn, save = fn, say = fn, log = fn, give, fine, pay, canPay, letter = fn(subject, text), byPhone = fn, clean = fn, cfg = fn, at = fn -> stands at the court}

return function(vh, H)
  local S, M = H.S, {}
  local MOST, WAIT = 4, 3                        -- claims at a time; days until one is decided without you
  local CASES = {                                -- what the two sides say, two questions with their answers, and how it was
    {what = "theft of a bicycle", one = "It was his. The lock was cut, and he had pliers in his bag", two = "I am a plumber. I always carry pliers", asks = {{"Was the bicycle found with him?", "No. It never turned up"}, {"Where was he that hour?", "At a customer's, and the customer says so"}}, guilty = false},
    {what = "a fight in a bar", one = "He threw the first punch. Two guests saw it", two = "He insulted my mother. I only pushed him", asks = {{"Who called the police?", "The barman, while it was still going on"}, {"Does he know the two guests?", "No. They were tourists"}}, guilty = true},
    {what = "insurance fraud", one = "The boat burned a week after she raised the insurance", two = "The engine was old. I wrote to the marina about it twice", asks = {{"Is there a letter to the marina?", "Yes, both of them, with a stamp"}, {"Does she owe money?", "No more than others do"}}, guilty = false},
    {what = "driving away after an accident", one = "The paint on the wall is the paint of her car", two = "Somebody else must have driven it", asks = {{"Who else has a key?", "Nobody. She said so herself"}, {"When did she report the car?", "Two days later"}}, guilty = true},
    {what = "selling fake watches", one = "Forty of them, in the boot of his car", two = "I bought the box at an auction and never looked inside", asks = {{"Is there a receipt of the auction?", "Yes, for one box, unopened"}, {"Did he sell any?", "Nobody has come forward"}}, guilty = false},
    {what = "breaking into a kiosk", one = "The camera shows his jacket, his shoes and his limp", two = "Half the street has that jacket", asks = {{"And the limp?", "He has it since the spring"}, {"What was taken?", "Cigarettes. They lay under his bed"}}, guilty = true},
  }
  local WAGE = {"The boss kept back a part of your wage", "They paid you too little for the last job"}
  local function days(d) return d == 1 and "1 day" or d .. " days" end
  local function my()                            -- of the one who is played
    local m = H.my()
    m.claims = type(m.claims) == "table" and m.claims or {}
    for i = #m.claims, 1, -1 do
      local c = m.claims[i]
      if type(c) ~= "table" or type(c.what) ~= "string" or not tonumber(c.sum) or not tonumber(c.day) then table.remove(m.claims, i) end
    end
    if m.jury ~= nil and (type(m.jury) ~= "table" or not CASES[m.jury.no] or not tonumber(m.jury.day)) then m.jury = nil end
    return m
  end
  local function find(id) for i, c in ipairs(my().claims) do if c.id == id then return c, i end end end
  local function drop(id) local _, i = find(id) if i then table.remove(my().claims, i) H.save() end end
  local function where() return H.byPhone() and "by phone, between 9 and 17" or "at the courthouse, between 9 and 17" end
  local function notNow()                        -- why it cannot begin here and now, or nil
    if H.shut() then return H.shut() end
    if not H.byPhone() and not H.at() then return "Come to the courthouse" end
    if M.busy then return "One thing at a time" end
  end

  -- ---------------------------------------------------------------- claims
  function M.add(v)                              -- {id, who, what, sum, mine, proof}
    if vh.better and vh.better.running and vh.better.running("court-office") then      -- the court office has all small claims while it runs
      return vh.emit("claim_open", {from = v.from or "court", id = v.id, against = v.mine and v.who or "you", by = not v.mine and v.who or nil, about = v.what, sum = v.sum, proof = math.min(100, (tonumber(v.proof) or 0) * 33)})
    end
    local list = my().claims
    local id = tostring(v.id or "claim:" .. S.day() .. ":" .. #list):sub(1, 60)
    if find(id) or #list >= MOST then return nil end
    local c = {id = id, who = tostring(v.who or "Somebody"):sub(1, 30), what = tostring(v.what):sub(1, 90), sum = math.max(20, math.min(5000, math.floor(tonumber(v.sum) or 100))), mine = v.mine == true, proof = math.max(0, math.min(2, math.floor(tonumber(v.proof) or 0))), day = S.day()}
    table.insert(list, 1, c)
    H.save()
    H.letter(c.mine and "Somebody owes you money" or "A claim against you", c.what .. ". It is about $" .. c.sum .. ". " .. (c.mine and "You can remind " .. c.who .. ", or go to the small claims court. " or c.who .. " wants it from you. You can pay, offer half, or go to the small claims court. ") ..
      "Without a word from you it is " .. (c.mine and "forgotten" or "decided without you") .. " in " .. days(WAIT) .. ".")
    H.log("claim %s: %s, $%d, %s", c.id, c.what, c.sum, c.mine and "yours" or "against you")
    return c
  end
  local function settle(c, sum, text)            -- the end of it: sum above 0 comes to you, below 0 is yours to pay
    drop(c.id)
    if sum > 0 then H.give(sum, "a claim")
    elseif sum < 0 then
      local missing = H.fine(-sum, c.what)
      if missing > 0 then local m = my() m.debts[#m.debts + 1] = {sum = missing, day = S.day() + 1, what = c.what} H.save() end
    end
    vh.note{kind = sum > 0 and "receipt" or "info", title = "Small claims", text = text, amount = sum ~= 0 and "$" .. math.abs(sum) or nil}
    H.log("claim over: %s, %d", text, sum)
  end
  function M.chance(c, sorry) return math.max(10, math.min(90, (c.mine and 45 or 40) + 20 * c.proof + (c.reminded and 5 or 0) + (sorry and 5 or 0))) end      -- that the court is with you
  local function hearing(c)
    local why = notNow()
    if why then return H.say(why) end
    local fee = c.mine and not c.fee and S.cost(30) or 0
    if fee > 0 then
      local paid, no = H.pay(fee, "small claims")
      if not paid then return H.unpaid(fee, no) end
    end
    c.fee, M.busy = true, true
    H.save()
    local function over() M.busy = false end
    local W = H.W or vh
    local facts = {{"Matter", c.what}, {c.mine and "They owe you" or "They want", "$" .. c.sum}, {"The other side", c.who}}
    if c.mine then facts[#facts + 1] = {"In writing", c.proof > 0 and "yes" or "nothing", tone = c.proof == 0 and "warn" or "good"} end
    local key = W.talk{window = {title = "Small claims", sub = "Judge Acosta", icon = "note", facts = facts, says = c.mine and "What do you have to show for it?" or "What do you say to it?"}, name = "Judge Acosta", side = "Small claims", text = c.what .. ", $" .. c.sum .. ". " .. (c.mine and "What do you have to show for it?" or "What do you say to it?"), seconds = 60, options = c.mine and {
        {id = "proof", text = "I wrote everything down", right = M.chance(c) .. " %", why = c.proof == 0 and "You have nothing in writing" or nil}, {id = "word", text = "My word", right = M.chance(c) .. " %"}, {id = "half", text = "Half of it would do"}}
      or {{id = "sorry", text = "It was me, but not that much", right = M.chance(c, true) .. " %"}, {id = "word", text = "It was not me", right = M.chance(c) .. " %"}, {id = "half", text = "I pay half of it"}},
      on_answer = function(id)
        over()
        if not id or not find(c.id) then return H.say("the judge waits. Come back today or tomorrow") end
        if id == "half" then local half = math.floor(c.sum / 2) return settle(c, c.mine and half or -half, "You agreed on half") end
        local won = math.random(100) <= M.chance(c, id == "sorry")
        if c.mine then return settle(c, won and c.sum or 0, won and "The court gave you the money" or "The court did not believe you") end
        settle(c, won and 0 or -(c.sum + S.cost(50)), won and "The claim is off" or "You pay it, and the costs of the court")
      end}
    if not key then over() H.say("not now. Try again in a moment") end
  end
  function M.act(what, id)
    local c = find(id)
    if not c then return end
    if what == "court" then return hearing(c) end
    if what == "drop" and c.mine then drop(id) return H.say("you let it be") end
    if what == "pay" and not c.mine then
      if not H.canPay(c.sum) then return H.say("you do not have $" .. c.sum) end
      return settle(c, -c.sum, "You paid it")
    end
    if what == "remind" and c.mine and not c.reminded then
      c.reminded = true
      H.save()
      if math.random(100) <= 40 then return settle(c, c.sum, c.who .. " paid after your letter") end
      return H.say(c.who .. " does not answer. The court is left")
    end
    if what == "half" and not c.mine and not c.offered then
      c.offered = true
      H.save()
      if math.random(100) <= 60 then return settle(c, -math.floor(c.sum / 2), c.who .. " takes half, and it is over") end
      return H.say(c.who .. " wants all of it")
    end
  end
  function M.jobOver(v)                          -- sometimes a part of the wage is missing; what you were paid stays yours
    local m = my()
    if not H.cfg().claims or v.good ~= true or (tonumber(v.pay) or 0) < 100 or (m.nextClaim or 0) > S.day() or math.random(100) > 12 then return end
    m.nextClaim = S.day() + 5
    M.add{id = "wage:" .. S.day(), who = "Your employer", what = WAGE[math.random(#WAGE)] .. (type(v.title) == "string" and " (" .. v.title:sub(1, 30) .. ")" or ""), sum = math.max(30, math.min(400, math.floor(v.pay * 0.25))), mine = true, proof = math.random(0, 2)}
  end
  function M.offence(v)                          -- you hit somebody's car, and they know who you are
    local m = my()
    if not H.cfg().claims or type(v.what) ~= "string" or not (v.what:find("hitting another vehicle", 1, true) or v.what:find("hitting a person", 1, true)) or (m.nextClaim or 0) > S.day() then return end
    m.nextClaim = S.day() + 5
    M.add{id = "damage:" .. S.day(), who = "The other driver", what = "You hit them, and they want the damage back", sum = S.cost(math.random(200, 800)), mine = false, proof = 0}
  end

  -- ---------------------------------------------------------------- jury duty
  local function call(m)
    local no = (tonumber(m.jurySeen) or math.random(0, #CASES - 1)) % #CASES + 1
    m.jury, m.jurySeen, m.juryNext = {no = no, day = S.day() + 2}, no, S.day() + 10
    H.save()
    S.date("jury", "Jury duty", m.jury.day, 9)
    H.letter("Jury duty", "The city calls you as a juror. The case: " .. CASES[no].what .. ". In two days, " .. where() .. ". It takes a few minutes and pays $" .. S.wage(50) .. ". If you cannot come, say so in Documents, Court: nothing follows.")
    H.log("jury duty: case %d on day %d", no, m.jury.day)
  end
  local function vote(j, guilty)
    local m, k = my(), CASES[j.no]
    m.jury = nil
    m.after = {day = S.day() + 2, right = guilty == k.guilty, guilty = guilty, no = j.no}
    H.save()
    S.undate("jury")
    H.give(S.wage(50), "jury duty")
    vh.note{kind = "receipt", title = "Jury duty", text = "Three to two: " .. (guilty and "guilty" or "not guilty") .. ". Your vote decided it", amount = "$" .. S.wage(50)}
    S.news("A jury found somebody " .. (guilty and "guilty" or "not guilty") .. " of " .. k.what, {kind = "police", area = S.area()})
    S.deed("jury", {points = 1, seen = "witness"})
    H.log("jury: case %d, %s", j.no, guilty and "guilty" or "not guilty")
  end
  function M.jury()
    local j = my().jury
    if not j then return H.say("nobody called you") end
    if j.day > S.day() then return H.say("your day is in " .. days(j.day - S.day())) end
    local why = notNow()
    if why then return H.say(why) end
    local k = CASES[j.no]
    M.busy = true
    local function panel(o) if not vh.talk(o) then M.busy = false; vh.dim(0, 300); H.say("not now. Try again in a moment") end end
    local function stop() M.busy = false vh.dim(0, 300) H.say("the jury waits for you. Come back today or tomorrow") end
    local function last(more)
      panel{name = "The jury room", text = more .. ". The four others are two against two. What do you say?", seconds = 90, options = {{id = "guilty", text = "Guilty"}, {id = "free", text = "Not guilty"}},
        on_answer = function(id) if not id or my().jury ~= j then return stop() end M.busy = false vh.dim(0, 300) vote(j, id == "guilty") end}
    end
    vh.dim(0.35, 400)
    panel{name = "The two sides", text = "The case: " .. k.what .. ". The prosecutor: \"" .. k.one .. ".\" The accused: \"" .. k.two .. ".\" You may ask one thing.", seconds = 90, options = {{id = "1", text = k.asks[1][1]}, {id = "2", text = k.asks[2][1]}},
      on_answer = function(id)
        if not id or my().jury ~= j then return stop() end
        vh.after(500, function() last(k.asks[tonumber(id)][2]) end)
      end}
  end
  function M.excuse()
    local m = my()
    if not m.jury then return end
    m.jury = nil
    H.save()
    S.undate("jury")
    H.say("the city excuses you. Somebody else takes your place")
  end

  -- ---------------------------------------------------------------- once a second, and the day
  function M.tick()
    local m, today = my(), S.day()
    if M.seen == today then                      -- all day long: once a day, at midnight, it came to nothing when somebody else had just been there
      if H.cfg().jury and not m.jury and (m.juryNext or 0) <= today and H.clean() and (not m.juryNext or S.mayCall()) then
        if not m.juryNext then m.juryNext = today + 3 else S.called() call(m) end      -- not on the first days
        H.save()
      end
      return
    end
    if M.seen and today < M.seen then            -- an older save
      for _, c in ipairs(m.claims) do c.day = math.min(c.day, today) end
      if m.jury then m.jury.day = math.min(m.jury.day, today + 2) end
      if m.after then m.after.day = math.min(m.after.day, today + 2) end
      m.nextClaim, m.juryNext = math.min(m.nextClaim or 0, today + 5), math.min(m.juryNext or 0, today + 10)
    end
    M.seen = today
    for i = #m.claims, 1, -1 do
      local c = m.claims[i]
      if today - c.day >= WAIT and not M.busy then
        if c.mine then table.remove(m.claims, i) H.say("nobody asked for it any more: " .. c.what)
        else settle(c, -c.sum, "Decided without you: you pay it") end
      end
    end
    if m.jury and today > m.jury.day + 1 then m.jury = nil S.undate("jury") H.say("the jury decided without you. Nothing follows") end
    if m.after and today >= m.after.day then
      local k = CASES[m.after.no]
      if k then
        H.letter("The case you decided", k.what:gsub("^%l", string.upper) .. ": " .. (k.guilty and "it came out that it was true" or "it came out that it was somebody else") .. ". " .. (m.after.right and "Your vote was right." or "Your vote was wrong. The court has opened the case again."))
        S.deed("jury", {points = m.after.right and 1 or 0, seen = "nobody"})
      end
      m.after = nil
    end
    H.save()
  end
  function M.forget() M.busy, M.seen = false, nil end      -- another character, or a load

  -- ---------------------------------------------------------------- on the paper of the court
  function M.items(items)
    local m, today = my(), S.day()
    if m.jury then
      items[#items + 1] = {kind = "section", text = "Jury duty: " .. CASES[m.jury.no].what}
      items[#items + 1] = {kind = "button", act = "jury", text = "Take your place in the jury", right = "$" .. S.wage(50), sub = m.jury.day > today and "In " .. days(m.jury.day - today) or where():gsub("^%l", string.upper), why = m.jury.day > today and "In " .. days(m.jury.day - today) or notNow()}
      items[#items + 1] = {kind = "button", act = "excuse", text = "Excuse yourself", sub = "Nothing follows"}
    end
    for i, c in ipairs(m.claims) do
      if i == 1 then items[#items + 1] = {kind = "section", text = "Small claims"} end
      items[#items + 1] = {kind = "card", text = c.what, sub = (c.mine and "Yours, against: " or "Against you, from: ") .. c.who, right = "$" .. c.sum, tone = c.mine and "good" or "warn", fields = {{"Chance in court", M.chance(c) .. " %"}, {"Decided in", days(math.max(0, WAIT - (today - c.day)))}}}
      if c.mine then
        items[#items + 1] = {kind = "button", act = "claim:remind:" .. c.id, text = "Send a reminder", why = c.reminded and "Sent already" or nil}
        items[#items + 1] = {kind = "button", act = "claim:court:" .. c.id, text = "Go to the small claims court", right = c.fee and "paid" or "$" .. S.cost(30), why = notNow()}
        items[#items + 1] = {kind = "button", act = "claim:drop:" .. c.id, text = "Let it be"}
      else
        items[#items + 1] = {kind = "button", act = "claim:pay:" .. c.id, text = "Pay it", right = "$" .. c.sum, why = not H.canPay(c.sum) and "Not enough money" or nil}
        items[#items + 1] = {kind = "button", act = "claim:half:" .. c.id, text = "Offer half", why = c.offered and "They want all of it" or nil}
        items[#items + 1] = {kind = "button", act = "claim:court:" .. c.id, text = "Go to the small claims court", why = notNow()}
      end
    end
  end
  function M.press(act)                          -- true: it was one of ours
    if act == "jury" then M.jury() return true elseif act == "excuse" then M.excuse() return true end
    local what, id = tostring(act or ""):match("^claim:(%l+):(.+)$")
    if what then M.act(what, id) return true end
    return false
  end
  function M.waiting()                           -- something that could be done at the courthouse right now: {text, fn}
    local m = my()
    if H.byPhone() or H.shut() or M.busy then return nil end
    if m.jury and m.jury.day <= S.day() then return "Take your place in the jury", M.jury end
    for _, c in ipairs(m.claims) do if c.fee or not c.mine then return "Small claims: go in", function() if find(c.id) then hearing(c) end end end end
  end
  function M.sub() local m = my() return m.jury and "Jury duty" or #m.claims > 0 and (#m.claims == 1 and "1 small claim" or #m.claims .. " small claims") or nil end
  function M.call() local m = my() if not m.jury then call(m) end end
  return M
end
