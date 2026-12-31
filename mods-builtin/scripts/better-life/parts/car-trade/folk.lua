-- Car trade, the people: who sells, who buys, and what they remember of you.
--   the sellers   the twelve of the ads come back. Each ad has a reason you can ask for, which says how the price moves; who has sold to
--                 you before is easier to talk to, who has lost a car to you in a test drive never sees you again
--   the buyers    have names and a reason. Some come back: they pay more and look less, and they expect a price for regulars
--   your word     from -3 to 3: honest words and a price for regulars raise it, complaints you turned down lower it. It moves what people pay
--                 and how many ring
--   a complaint   a day or two after a sale with a fault you knew of and hid (seven in ten), or one nobody knew of (one in four). By letter,
--                 on the phone, in Contacts and on the page: pay the repair, take the car back, say you did not know, or turn them down
-- Everything lies in the store of the character ("folk", "circle", "word", "claims"). Off with "Buyers come back to you".

return function(vh, S, H)
  local M = {}
  local FAULTS, ORDER, say, money, round, clamp, name = H.FAULTS, H.ORDER, H.say, H.money, H.round, H.clamp, H.name
  local WOMEN = {Marisol = true, Teresa = true, Odette = true, Yolanda = true, Pearl = true, Ruth = true}
  local LOOKS = {[true] = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_f_y_aa_streetwear_casual_mixed_mid_00"}, [false] = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}}
  -- by: what the reason adds to the odds when you ask for less
  local REASONS = {
    {text = "I have to pay for the roof by Friday.", by = 12}, {text = "It was my father's. I do not need the money, I need the garage.", by = -12}, {text = "Two cars and one bay. One has to go.", by = 0},
    {text = "I bought something bigger.", by = 4}, {text = "The new job is round the corner. I walk now.", by = 6}, {text = "I have fallen out of love with it.", by = 0}, {text = "Somebody else comes at six. So think quickly.", by = -8},
  }
  local FRIEND = {text = "I sell it for a friend. He has no time.", by = 8}      -- six in ten of the stolen ones, and a few others
  local NAMES = {"Robin Hale", "Sam Ortega", "Jo Lindgren", "Alex Pruitt", "Casey Boyd", "Kit Moreno", "Frankie Doyle", "Jules Tran", "Morgan Bell", "Charlie Vance", "Lee Okafor", "Drew Castillo"}
  local WHY = {hunter = {"I buy three a week, so be quick.", "My cousin exports them."}, careful = {"It is for my mother, she drives to church and back.", "The last one broke down on the bridge. Never again."}, love = {"I have wanted one since school.", "I learned to drive in one of these."}}
  local MOST, KNEW, MISSED, STOLEN, ANSWER = 4, 70, 25, 40, 2      -- complaints at once; how often each kind comes, in 100; days to answer
  local economyAt = -1e9
  vh.on("economy", function() economyAt = vh.ticks() end)
  local function on() return H.cfg() and H.cfg().after ~= false end
  local function my() return H.my() end

  -- ---------------------------------------------------------------- the store
  function M.load(to, s)                          -- what an older or damaged store holds is made whole
    to.folk, to.circle, to.claims, to.word = {}, {}, {}, clamp(math.floor(tonumber(s.word) or 0), -3, 3)
    for key, v in pairs(type(s.folk) == "table" and s.folk or {}) do if type(v) == "table" then to.folk[tostring(key)] = {n = math.max(0, math.floor(tonumber(v.n) or 0)), bad = v.bad == true or nil} end end
    for key, v in pairs(type(s.circle) == "table" and s.circle or {}) do if type(v) == "table" then to.circle[tostring(key)] = {n = math.max(0, math.floor(tonumber(v.n) or 0)), kind = tostring(v.kind), sore = v.sore == true or nil} end end
    for _, k in ipairs(type(s.claims) == "table" and s.claims or {}) do
      if type(k) == "table" and type(k.car) == "table" and H.known(k.car.model) and type(k.faults) == "table" and tonumber(k.due) and #to.claims < MOST then
        local ids = {}
        for _, id in ipairs(k.faults) do if FAULTS[id] then ids[#ids + 1] = id end end
        to.claims[#to.claims + 1] = {id = tostring(k.id), who = tostring(k.who), car = k.car, faults = ids, got = math.max(0, math.floor(tonumber(k.got) or 0)), cost = math.max(0, math.floor(tonumber(k.cost) or 0)), gain = math.floor(tonumber(k.gain) or 0), due = math.floor(k.due), till = tonumber(k.till), knew = k.knew == true, stolen = k.stolen == true or nil, asked = k.asked == true or nil}
      end
    end
  end
  function M.word(by) local m = my(); m.word = clamp(m.word + by, -3, 3) end

  -- ---------------------------------------------------------------- the sellers
  local function mix(id) local s = 0 for i = 1, #id do s = (s * 31 + id:byte(i)) % 100003 end return s end
  function M.reason(a)
    local s = mix(tostring(a.id) .. a.model)
    if a.faults.stolen and s % 10 < 6 or not a.faults.stolen and s % 25 == 0 then return FRIEND end
    return REASONS[s % #REASONS + 1]
  end
  function M.ask(a) a.heard = true; H.save(); return M.reason(a).text end
  function M.seller(who) return my().folk[who] or {n = 0} end
  function M.look(who) return LOOKS[WOMEN[who] == true] end
  function M.refuses(a) return M.seller(a.seller).bad and a.seller .. " does not want to see you again" or nil end
  function M.oddsBy(a) return (a.heard and M.reason(a).by or 0) + math.min(15, 5 * M.seller(a.seller).n) end
  function M.hello(a)
    local k = M.seller(a.seller).n
    return k >= 2 and "You again! Good. With you I do not have to explain everything. " or k == 1 and "I know you, you bought one from me. " or ""
  end
  function M.bought(who) if who then local f = my().folk[who] or {n = 0}; f.n = math.min(9, f.n + 1); my().folk[who] = f end end
  function M.robbed(who) local f = my().folk[who] or {n = 0}; f.bad = true; my().folk[who] = f; H.save() end

  -- ---------------------------------------------------------------- the buyers
  function M.caller(kind)                         -- KIND: one of the three sorts. Somebody with a name, now and then one who has bought before
    local m, back = my(), {}
    if on() then for who, k in pairs(m.circle) do if k.n > 0 and not k.sore then back[#back + 1] = who end end end
    table.sort(back)
    local who, k
    if #back > 0 and math.random(100) <= 30 then who = back[math.random(#back)]; k = m.circle[who] end
    if not who then
      local free = {}
      for _, x in ipairs(NAMES) do if not m.circle[x] then free[#free + 1] = x end end
      who = #free > 0 and free[math.random(#free)] or NAMES[math.random(#NAMES)]
      if m.circle[who] and m.circle[who].sore then m.circle[who] = nil end      -- all twelve know you: a new one of that name
    end
    local more = m.word + (k and math.min(6, 2 * k.n) or 0)
    local why = WHY[kind.id]
    return {id = kind.id, name = who, n = k and k.n or 0, pays = {kind.pays[1] + more, kind.pays[2] + more}, finds = k and math.max(5, kind.finds - 20) or kind.finds,
      text = k and "The last one from you still runs. I do not look for long, I trust you." or kind.text, reason = k and "It is " .. who .. ", you know me." or why and why[math.random(#why)] or ""}
  end
  function M.ringers(n) local w = my().word return math.max(1, n + (w >= 2 and 1 or w <= -2 and -1 or 0)) end
  -- C changed hands. W: {who, kind, got, gain, hidden = {ids}, missed = {ids}, fair}
  function M.sold(c, w)
    local m = my()
    if not w.kind then return end                 -- a dealer asks for nothing
    local k = m.circle[w.who] or {n = 0}
    k.n, k.kind, k.sore = math.min(9, k.n + 1), w.kind, nil
    m.circle[w.who] = k
    if w.fair then M.word(1) end
    if not on() or #m.claims >= MOST then return end
    local ids, stolen, knew = {}, false, #(w.hidden or {}) > 0
    for _, id in ipairs(knew and w.hidden or w.missed or {}) do if id == "stolen" then stolen = true elseif FAULTS[id] then ids[#ids + 1] = id end end
    if not stolen and #ids == 0 then return end
    if math.random(100) > (stolen and STOLEN or knew and KNEW or MISSED) then return end
    local cost = 0
    for _, id in ipairs(ids) do cost = cost + H.worthOf(c.model) * FAULTS[id].cost end
    m.claims[#m.claims + 1] = {id = c.id, who = w.who, car = c, faults = ids, got = w.got, cost = math.max(50, round(cost)), gain = w.gain, due = S.day() + math.random(1, 2), knew = knew, stolen = stolen or nil}
    H.log("%s will find out about the %s", w.who, c.model)
  end

  -- ---------------------------------------------------------------- a complaint
  local function find(id) for i, k in ipairs(my().claims) do if k.id == id then return k, i end end end
  local function drop(k) for i, x in ipairs(my().claims) do if x == k then table.remove(my().claims, i) end end H.save() end
  function M.undo(id) local k = find(id) if k then drop(k) end end      -- an older save: it was never sold
  local function what(k)
    local out = {}
    for _, id in ipairs(k.faults) do out[#out + 1] = FAULTS[id].text end
    return table.concat(out, ". ")
  end
  local function sore(k) local c = my().circle[k.who] if c then c.sore = true end end
  local function turnedDown(k, words)
    sore(k)
    M.word(-1)
    if k.knew then
      S.deed("cheated", {points = -3, seen = "witness", who = k.who})
      if vh.ticks() - economyAt < 12000 and math.random(100) <= 50 then
        vh.emit("bill", {from = "Small claims court", what = "a fault you had hidden, " .. name(k.car), amount = round(k.cost * 1.5), kind = "damage", t = S.minute()})
        words = words .. " The court sends you a bill"
      end
    end
    drop(k)
    say(words)
  end
  local function pay(k, sum, how)
    if H.busy() then return "Your last payment is still on its way" end
    k.paying = true
    local why = H.pay(sum, {kind = "claim", id = k.id, how = how, cost = sum, text = (how == "back" and "Money back for the " or "Repair of the ") .. name(k.car)})
    if why then k.paying = nil end
    return why
  end
  function H.DONE.claim(w, ok)
    local k = my() and find(w.id)
    if not k then return end
    k.paying = nil
    if not ok then return say("the bank did not book it, " .. k.who .. " still waits") end
    vh.emit("expense", {from = H.ID, what = (w.how == "back" and "money back, " or "a repair for the buyer, ") .. name(k.car), sum = w.cost, kind = "firm", t = S.minute()})
    vh.note{kind = "receipt", title = "Car trade", text = (w.how == "back" and "Money back for the " or "Repair of the ") .. name(k.car), amount = "- " .. money(w.cost)}
    if w.how == "back" then
      for _, id in ipairs(k.faults) do k.car.known[id] = true end
      my().profit, my().deals = my().profit - k.gain, math.max(0, my().deals - 1)
      H.takeBack(k.car)
      local c = my().circle[k.who]
      if c then c.n = math.max(0, c.n - 1) end
    else
      my().profit = my().profit - w.cost
      if w.how == "repair" then S.deed("honest", {points = 2, seen = "witness", who = k.who}) end
    end
    drop(k)
    say(k.who .. (w.how == "back" and " has the money, and the " .. name(k.car) .. " is yours again, where it stood" or w.how == "half" and " takes half and lets it be" or " says thank you, and will tell others"))
  end
  local ACTS = {repair = true, back = true, sorry = true, never = true}
  function M.options(k)
    return {{act = "repair", text = "Pay for the repair", right = money(k.cost), why = k.paying and "On its way" or nil}, {act = "back", text = "Take it back", right = money(k.got), why = k.paying and "On its way" or H.room() < 1 and "You have two cars already" or nil},
      {act = "sorry", text = "I did not know that", right = k.knew and "35 in 100" or "75 in 100", why = k.asked and "You have said that" or nil}, {act = "never", text = "Bought as seen", right = k.knew and "they may go to court" or "they will be angry"}}
  end
  function M.answer(id, act)                      -- true: it was one of ours
    local k = my() and find(id)
    if not ACTS[act] then return false end
    if not k or not k.till then say("that is settled already") return true end
    if k.paying then say("your payment is still on its way") return true end
    local why
    if act == "repair" then why = pay(k, k.cost, "repair")
    elseif act == "back" then why = H.room() < 1 and "two cars at once are the most" or pay(k, k.got, "back")
    elseif act == "never" then turnedDown(k, k.who .. " hangs up, and will tell everybody.")
    elseif k.asked then why = "you have said that already"
    else
      k.asked = true
      if math.random(100) <= (k.knew and 35 or 75) then
        why = pay(k, math.max(10, round(k.cost / 2)), "half")
        if why then k.asked = nil end
      else
        H.save()
        say(k.who .. ": I do not believe a word of it. So, what now?")
      end
    end
    if why then say("not paid: " .. why) end
    return true
  end
  local function letter(k)
    return "I bought your " .. name(k.car) .. ". " .. what(k) .. ". The workshop wants " .. money(k.cost) .. " for it." .. (k.knew and " You must have known that." or " Did you know that?")
  end
  local function police(k)
    drop(k)
    sore(k)
    M.word(-2)
    vh.emit("offence", {id = H.ID .. ":" .. S.minute() .. ":" .. k.id, from = H.ID, what = "selling a stolen car", grade = 2, seen = "officer", evidence = 55, who = k.who, fine = 1500, area = S.area(), day = S.day()})
    vh.emit("mail", {from = H.ID, sender = "Leonida police", subject = "A car you sold", text = "The " .. name(k.car) .. " you sold to " .. k.who .. " was stolen. It is back with its owner, and " .. k.who .. " has named you."})
    say("the police found the stolen " .. name(k.car) .. " with " .. k.who .. ", who has named you")
  end
  function M.tick(quiet)                          -- once a second. quiet: a call or a talk runs already
    if not on() then return end
    local today = S.day()
    for _, k in ipairs(my().claims) do
      if k.due - today > 5 then k.due = today + 1 end      -- an older save: the days begin again
      if k.till and k.till - today > ANSWER then k.till = today + ANSWER end
      if not k.till and today >= k.due and S.free() then
        if k.stolen then return police(k) end
        k.till = today + ANSWER
        H.save()
        vh.emit("mail", {from = H.ID, sender = k.who, subject = "The " .. name(k.car) .. " you sold me", text = letter(k) .. " Answer me in Contacts or under Browser, Used cars, within two days."})
        say(k.who .. " complains about the " .. name(k.car) .. ". Answer in Contacts or under Browser, Used cars")
        if not quiet and S.hour() >= 8 and S.mayCall() then S.called(); H.call(k, letter(k), M.options(k)) end
        return
      elseif k.till and today > k.till and not k.paying and not H.busy() then return turnedDown(k, k.who .. " has waited long enough, and tells everybody.") end      -- H.busy: "paying" is not in the store, the payment on its way is (purse.lua)
    end
  end

  function M.contacts(list)
    for _, k in ipairs(my().claims) do
      if k.till and #list < 12 then list[#list + 1] = {id = "claim:" .. k.id, name = k.who, sub = "Bought your " .. name(k.car), say = letter(k):sub(1, 300), acts = M.options(k)} end
    end
  end
  function M.page(items, pages)
    local some
    for i, k in ipairs(my().claims) do
      if k.till then
        if not some then some = true; items[#items + 1] = {kind = "section", text = "Complaints"} end
        items[#items + 1] = {text = k.who, sub = name(k.car), right = k.till <= S.day() and "today" or k.till - S.day() == 1 and "1 day left" or k.till - S.day() .. " days left", tone = "warn", open = "claim" .. i}
        local p = {{kind = "head", text = k.who, sub = "Bought your " .. name(k.car) .. " for " .. money(k.got)}, {kind = "text", text = letter(k)}}
        for _, o in ipairs(M.options(k)) do p[#p + 1] = {kind = "button", text = o.text .. (o.act == "sorry" and "" or ", " .. o.right), sub = o.act == "sorry" and o.right or nil, act = o.act .. ":" .. k.id, why = o.why, confirm = (o.act == "back" or o.act == "never") and o.text .. "?" or nil} end
        pages["claim" .. i] = p
      end
    end
  end
  function M.line()
    local w = my() and my().word or 0
    local n = 0
    for _, k in ipairs(my() and my().claims or {}) do if k.till then n = n + 1 end end
    return (w >= 2 and "people speak well of you" or w <= -2 and "people warn of you" or "nothing special") .. (n > 0 and ", " .. n .. (n == 1 and " complaint" or " complaints") or "")
  end
  return M
end
