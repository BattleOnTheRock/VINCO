-- Small businesses, third file: the town hall and its people. Loaded by main.lua, which gives it E (main.lua) and M (more.lua).
--   registered   a new shop stands on no list yet. Register it at the town hall (City services has the clerk), or by phone for a quarter more.
--                Days pass, then a letter with more days, then a fine, then the office does it itself and sends the bill. Nothing is closed.
--   alcohol      a bar and a club need a licence. Without one they pour soft drinks after the letter and earn less; a food stand and a
--                kiosk can have one and earn a little more. Whether you may have it, the register says (event "may_ask")
--   checks       somebody looks at the till or the kitchen: a person with a name and a temper in the shop, or a voice on the phone
--   a shop from before this came counts as registered, and a bar has its licence. So does everything while the switch is off
-- In a shop: law = {reg, by, step, aby, astep}, alc, clean (day), check = {kind, who, till, later}, sign (day). In testing.
-- Events: "office_case", "office_case_drop", "office_said", "business_state", "may_ask", "tone_ask"; heard: "office_ask", "office_do", "may", "tone", "custody".

return function(vh, S, P, E, M)
  local L = {}
  local ID = "business"
  local shops, BY, say, save = E.shops, E.BY, E.say, E.save
  local money, aDay = M.money, M.aDay
  local function log(...) vh.log("business: " .. string.format(...)) end
  local function whole(v) return math.floor(v + 0.5) end
  local function on() local c = E.cfg() return c ~= nil and c.rules ~= false end
  local function price(s) return BY[s.kind].price * (s.times or 1) end

  -- ---------------------------------------------------------------- how strict the town is (one choice for all parts)
  -- days to register, days after the letter, fine, checks
  local TONES = {relaxed = {7, 5, 0.5, 0.6}, serious = {5, 3, 1, 1}, strict = {3, 2, 1.5, 1.5}}
  local tone = TONES.relaxed
  vh.on("tone", function(_, v) if type(v) == "table" and TONES[v.value] then tone = TONES[v.value] end end)

  local custody = false
  vh.on("custody", function(_, v)
    local was = custody
    custody = type(v) == "table" and v.on == true
    if was and not custody then                   -- nobody counts the days you sat
      local day = S.day()
      for _, s in ipairs(shops) do
        if s.law then s.law.by, s.law.aby = math.max(s.law.by or 0, day + 2), math.max(s.law.aby or 0, day + 2) end
        if s.check then s.check.till = math.max(s.check.till, day + 1) end
      end
      save()
    end
  end)

  -- ---------------------------------------------------------------- what a shop has and lacks
  local NEEDS = {bar = "must", club = "must", food = "may", kiosk = "may"}      -- a licence for alcohol
  local PHONE = 1.25                              -- by phone or on the page: a quarter more
  function L.registered(s) return not on() or not s.law or s.law.reg == true end
  function L.licensed(s)                          -- may it sell alcohol
    if s.alc then return true end
    return NEEDS[s.kind] == "must" and (not on() or not s.law)
  end
  function L.fee(s, what, far) return math.max(20, whole(price(s) * (what == "alc" and 0.06 or 0.04) * (far and PHONE or 1))) end
  local function dry(s) return NEEDS[s.kind] == "must" and not L.licensed(s) and (s.law.astep or 0) >= 2 end
  function L.factor(s)                            -- of the income
    if dry(s) then return 0.6 end
    if on() and s.alc and NEEDS[s.kind] == "may" then return 1.08 end
    return 1
  end

  -- ---------------------------------------------------------------- may you have the licence: the register knows
  local may, asked, question = {}, {}, 0                        -- shop id -> {ok, why, help}; question -> {shop, fn}
  local function ask(s, fn)
    question = question + 1
    local id = ID .. ":alc:" .. question
    asked[id] = {shop = s.id, fn = fn}
    vh.emit("may_ask", {id = id, from = ID, what = "a licence to serve alcohol", need = {grade = 2}})
    vh.after(700, function()                      -- nobody answers: nobody keeps a register
      local q = asked[id]
      asked[id] = nil
      if q then may[q.shop] = nil; if q.fn then q.fn() end end
    end)
  end
  vh.on("may", function(_, v)
    local q = type(v) == "table" and asked[v.id]
    if not q then return end
    asked[v.id] = nil
    may[q.shop] = {ok = v.ok ~= false, why = type(v.why) == "string" and v.why or nil, help = type(v.help) == "string" and v.help or nil}
    if q.fn then q.fn() end
  end)
  local function other(s) return s.staff and s.staff.name or s.manager and "your manager" or nil end      -- in whose name it can run
  local function refused(s) local m = may[s.id] return m and not m.ok and (m.why or "Your record speaks against it") or nil end

  -- ---------------------------------------------------------------- the matters at the counter
  local told = {}                                 -- case id -> true
  local function acts(s, what)                    -- what can be done about it, at the counter
    local short = P.busy() and "Your last payment is still on its way" or nil
    if what == "reg" then
      return {{act = "register", text = "Register it", right = money(L.fee(s, "reg")), why = short},
              {act = "time", text = "Ask for more time", why = s.law.more and "You have asked for that once" or nil}}
    end
    local no, list = refused(s), {}
    list[1] = {act = "licence", text = "Apply for the licence", right = money(L.fee(s, "alc")), why = no and no:sub(1, 80) or short}
    if no then list[2] = {act = "name", text = "Let it run in another name", right = money(L.fee(s, "alc") * 1.5), why = not other(s) and "Somebody has to work there first" or short} end
    if NEEDS[s.kind] == "must" then list[#list + 1] = {act = "time2", text = "Ask for more time", why = s.law.more2 and "You have asked for that once" or nil} end
    return list
  end
  local function cases(s)
    local out = {}
    if not on() or not s.law then
      if on() and NEEDS[s.kind] == "may" and not s.alc then out.alc = true end      -- an old kiosk can apply as well
      return out
    end
    if not s.law.reg then out.reg = true elseif NEEDS[s.kind] and not s.alc then out.alc = true end
    return out
  end
  function L.tell(quick)                          -- every matter there is, and those that are gone
    local now = {}
    for _, s in ipairs(shops) do
      local open = cases(s)
      if open.reg then
        now["reg:" .. s.id] = true
        vh.emit("office_case", {from = ID, id = "reg:" .. s.id, office = "town", title = "Register " .. s.name, acts = acts(s, "reg"), due = s.law.by,
          text = s.name .. " in " .. S.area(s) .. " is not on our list yet. Every shop in town has to be. It is one form and one stamp."})
      end
      if open.alc then
        now["alc:" .. s.id] = true
        s.law = s.law or {reg = true, step = 0}
        vh.emit("office_case", {from = ID, id = "alc:" .. s.id, office = "town", title = "Alcohol at " .. s.name, acts = acts(s, "alc"), due = NEEDS[s.kind] == "must" and s.law.aby or nil,
          text = NEEDS[s.kind] == "must" and s.name .. " needs a licence to serve alcohol." .. (dry(s) and " Until then it is soft drinks only." or "") or s.name .. " may sell beer and wine as well, with a licence."})
        if not quick then ask(s, function() if E.whose({id = s.id}) then L.tell(true) end end) end
      end
    end
    for id in pairs(told) do if not now[id] then vh.emit("office_case_drop", {from = ID, id = id}) end end
    told = now
  end
  vh.on("office_ask", function() L.tell() end)

  -- ---------------------------------------------------------------- doing it: at the counter, by phone, on the page
  local waiting = {}                              -- shop id .. what -> the case whose clerk waits for the bank
  local function answer(case, text, ok) if case then vh.emit("office_said", {from = ID, id = case, text = text, ok = ok}) else say(text) end end
  E.DONE.law = function(w, ok)
    local s = E.whose(w)
    local case = waiting[tostring(w.id) .. w.act]
    waiting[tostring(w.id) .. w.act] = nil
    if not s then return end
    if not ok then return answer(nil, "the bank did not book the fee for " .. s.name) end
    s.law = s.law or {reg = true, step = 0}
    vh.emit("expense", {from = ID, what = (w.act == "reg" and "registration of " or "licence for alcohol, ") .. s.name, sum = w.sum or 0, kind = "tax", t = S.minute()})
    if w.act == "reg" then
      s.law.reg, s.law.by, s.law.aby = true, nil, S.day() + tone[1]
      answer(case, s.name .. " is on the list now. Here is your stamp." .. (NEEDS[s.kind] == "must" and not s.alc and " For alcohol you need a licence as well." or ""), true)
    else
      s.alc, s.law.aby, s.law.astep = w.name or true, nil, 0
      answer(case, "The licence is granted" .. (w.name and ", in the name of " .. w.name or "") .. ". Not to anybody under 21, please.", true)
    end
    save()
    M.build()
    L.tell()
  end
  local function pay(s, act, sum, case, name)
    local key = s.id .. act
    waiting[key] = case
    local why = E.buy(sum, {kind = "law", act = act, shop = s.name, id = s.id, sum = sum, name = name, wallet = not s.times, text = (act == "reg" and "Registration of " or "Licence for alcohol, ") .. s.name})
    if why then waiting[key] = nil; return answer(case, "That was not paid. " .. why, false) end
    if waiting[key] then waiting[key] = nil; answer(case, "It comes out of your account. The stamp follows as soon as the bank has booked it.", true) end
  end
  local function licence(s, act, case, far)
    ask(s, function()
      if not E.whose({id = s.id}) then return end
      if s.alc then return answer(case, s.name .. " has its licence already", false) end
      local no = refused(s)
      if act == "name" then
        if not other(s) then return answer(case, "Somebody has to work there first", false) end
        return pay(s, "alc", whole(L.fee(s, "alc", far) * 1.5), case, other(s))
      end
      if no then local m = may[s.id]; return answer(case, no .. (m.help and ". " .. m.help or "") .. (other(s) and ". It can run in the name of " .. other(s) or ". Take on somebody, then it can run in their name"), false) end
      pay(s, "alc", L.fee(s, "alc", far), case)
    end)
  end
  local function more(s, two, kind, case)         -- more time, once
    local flag, by = two and "more2" or "more", two and "aby" or "by"
    if s.law[flag] then return answer(case, "You have asked for that once", false) end
    local days = kind and 4 or 2
    s.law[flag], s.law[by] = true, math.max(S.day(), s.law[by] or 0) + days
    save()
    answer(case, (kind and "Because you ask so nicely: " or "Well. ") .. days .. " more days.", true)
    L.tell()
  end
  vh.on("office_do", function(_, v)
    if type(v) ~= "table" or v.from ~= ID or type(v.id) ~= "string" then return end
    local what, id = v.id:match("^(%a+):(.+)$")
    local s = id and E.whose({id = id})
    local open = s and cases(s)
    if not s or not open[what] then return answer(v.id, "That matter is settled.", false) end
    if what == "reg" and v.act == "register" then pay(s, "reg", L.fee(s, "reg"), v.id)
    elseif what == "reg" and v.act == "time" then more(s, false, v.kind == true, v.id)
    elseif what == "alc" and (v.act == "licence" or v.act == "name") then licence(s, v.act, v.id)
    elseif what == "alc" and v.act == "time2" and NEEDS[s.kind] == "must" then more(s, true, v.kind == true, v.id)
    else answer(v.id, "I can't do that here.", false) end
  end)
  -- By phone, in Documents and on the page. True when it was one of these.
  function L.act(s, act)
    local open = cases(s)
    if act == "register" then if open.reg then pay(s, "reg", L.fee(s, "reg", true)) else say(s.name .. " is on the list already") end return true end
    if act == "licence" or act == "name" then if open.alc then licence(s, act, nil, true) else say(s.name .. (open.reg and " has to be registered first" or " needs no licence")) end return true end
    if act == "clean" then L.clean(s) return true end
  end
  function L.acts(s, list)                        -- in Contacts, below what a shop always had
    local open = cases(s)
    if open.reg then list[#list + 1] = {act = "register", text = "Register it by phone", right = money(L.fee(s, "reg", true)), confirm = "Register " .. s.name .. " for " .. money(L.fee(s, "reg", true)) .. "? At the town hall it is " .. money(L.fee(s, "reg")) .. "."} end
    if open.alc and NEEDS[s.kind] == "must" then list[#list + 1] = {act = "licence", text = "Licence for alcohol", right = money(L.fee(s, "alc", true)), confirm = "Apply for the licence for " .. money(L.fee(s, "alc", true)) .. "? At the town hall it is " .. money(L.fee(s, "alc")) .. "."} end
  end

  -- ---------------------------------------------------------------- opening, papers, selling
  function L.opened(s) if on() then s.law = {reg = false, by = S.day() + tone[1], step = 0} end s.clean = S.day() end
  function L.gone() L.tell() end
  function L.letter(s)
    if not s.law then return "Your new business may open its doors. The licence is in your Documents." end
    return string.format("Your new business may open its doors today. Please register it at the town hall within %d days, that is %s. By phone it is %s. The paper is in your Documents.", tone[1], money(L.fee(s, "reg")), money(L.fee(s, "reg", true)))
  end
  function L.papers(s, items)                     -- in the trade licence, in Documents
    local open = cases(s)
    if open.reg then
      items[#items + 1] = {kind = "text", text = "Not registered yet. The town hall does it for " .. money(L.fee(s, "reg")) .. "."}
      items[#items + 1] = {text = "Register it by phone", right = money(L.fee(s, "reg", true)), act = "register", confirm = "Pay " .. money(L.fee(s, "reg", true)) .. "?"}
    end
    if NEEDS[s.kind] and on() then
      items[#items + 1] = {kind = "text", text = L.licensed(s) and "It may serve alcohol" .. (type(s.alc) == "string" and ", in the name of " .. s.alc or "") .. "." or dry(s) and "No licence for alcohol: soft drinks only, and that costs customers." or "It has no licence for alcohol."}
      if open.alc then items[#items + 1] = {text = "Apply for the licence by phone", right = money(L.fee(s, "alc", true)), act = "licence", confirm = "Pay " .. money(L.fee(s, "alc", true)) .. "?"} end
    end
    if s.sign then items[#items + 1] = {kind = "text", text = "The last check found nothing wrong."} end
  end

  -- ---------------------------------------------------------------- letters, fines: a step a day at most
  local function letter(s, subject, text) vh.emit("mail", {from = ID, sender = "Town hall", subject = subject, text = text, app = "phone.docs", path = "d:" .. ID .. "|" .. s.name}) end
  local function fine(s, sum, what) sum = math.max(20, sum * tone[3]) return money(S.cost(sum)) .. ", " .. M.fine(s, sum, what) end
  local function overdue(s, day)
    local w = s.law
    if not w then return end
    if not w.reg then
      if (w.by or 0) > day + 14 then w.by = day + tone[1] end      -- an older save: the clock went back
      if day <= (w.by or 0) then return end
      w.step, w.by = (w.step or 0) + 1, day + tone[2]
      if w.step == 1 then
        say("a letter from the town hall: " .. s.name .. " is not registered, " .. tone[2] .. " days to do it")
        letter(s, s.name .. " is not registered", "We walked past " .. s.name .. " and did not find it on our list. Please register it within " .. tone[2] .. " days. After that it costs a fine.")
      elseif w.step == 2 then
        local text = fine(s, L.fee(s, "reg"), "not registered")
        say(s.name .. " is still not registered. " .. text)
        letter(s, "a fine for " .. s.name, "It was still not registered: " .. text .. ". You have " .. tone[2] .. " more days. Then we fill in the form ourselves and send you the bill.")
      else
        w.reg, w.by, w.aby = true, nil, day + tone[1]
        E.bill({from = "Trade office", what = "registration of " .. s.name, amount = whole(L.fee(s, "reg") * 1.5), t = S.minute()})
        say("the town hall has registered " .. s.name .. " itself and sends you the bill")
      end
      return true
    end
    if NEEDS[s.kind] == "must" and not s.alc and w.aby and day > w.aby then
      if (w.astep or 0) >= 2 then return end
      w.astep, w.aby = (w.astep or 0) + 1, day + tone[2]
      if w.astep == 1 then
        say("a letter from the town hall: " .. s.name .. " has no licence for alcohol, " .. tone[2] .. " days to get one")
        letter(s, "alcohol at " .. s.name, "It serves alcohol without a licence. Please apply within " .. tone[2] .. " days, at the town hall or by phone. After that it costs a fine, and it is soft drinks only until you have one.")
      else
        local text = fine(s, L.fee(s, "alc"), "alcohol without a licence")
        say(s.name .. " pours soft drinks only until it has a licence. " .. text)
        letter(s, "soft drinks only", "No licence, no alcohol: " .. text .. ". " .. s.name .. " stays open, with soft drinks. The day you have the licence the taps run again.")
      end
      return true
    end
  end

  -- ---------------------------------------------------------------- checks: the till, the kitchen
  -- name, office, temper: strict looks at everything, kind lets a small thing pass, tired wants to go home
  local PEOPLE = {
    till = {{"Ms Doyle", "strict"}, {"Mr Avila", "kind"}, {"Mr Renner", "tired"}},
    hygiene = {{"Ms Okafor", "strict"}, {"Mr Lindqvist", "kind"}, {"Ms Tran", "tired"}},
  }
  local OFFICE = {till = "tax office", hygiene = "health office"}
  local LOOKS = {till = "the till and the book", hygiene = "the kitchen and the shelves"}
  L.PEOPLE = PEOPLE
  local seen = vh.store.get("inspectors", {})     -- name -> how often you met
  if type(seen) ~= "table" then seen = {} end
  local function who(c) for _, p in ipairs(PEOPLE[c.kind]) do if p[1] == c.who then return p end end return PEOPLE[c.kind][1] end
  function L.wrong(s, kind)                       -- what they would find today
    local out, day = {}, S.day()
    if kind == "till" then
      if not L.registered(s) and (s.law.step or 0) > 0 then out[#out + 1] = "it is not on the town's list" end
      if s.staff and (s.staff.got or 0) > aDay(s) * 0.05 then out[#out + 1] = "the book and the till do not match" end
      if s.till > E.holds(s) * 0.9 then out[#out + 1] = "far too much cash lies in the till" end
    else
      if (s.grade or 2) == 1 then out[#out + 1] = "the goods are close to their date" end
      if day - (tonumber(s.clean) or day - 8) > 10 then out[#out + 1] = "the fridge has not seen a cloth for a while" end
      if (s.good or 50) < 30 then out[#out + 1] = "guests have written to us" end
      if s.staff and s.staff.weak then out[#out + 1] = "somebody ill stands behind the counter" end
    end
    return out
  end
  local visit                                     -- the person: {shop, q}
  local function send(why) if visit then local q = visit.q; visit = nil; S.leave(q, why) end end
  -- how: "book" shown honestly, "own" said it yourself, "money" slipped them something that was not taken, nil: nobody was there
  function L.judge(s, how, soft)
    local c = s.check
    if not c then return end
    local wrong, temper = L.wrong(s, c.kind), who(c)[2]
    s.check = nil
    if temper == "kind" and how and #wrong > 0 and how ~= "money" then table.remove(wrong) end      -- a small thing passes
    local text
    if #wrong == 0 and how ~= "money" then
      M.better(s, how and 5 or 3)
      s.sign = S.day()
      text = "Nothing to complain about. The sticker goes on the door."
    else
      local sum = aDay(s) * 0.2 * math.max(1, #wrong) * (how == "own" and 0.5 or how == "money" and 2 or 1) * (soft and 0.8 or 1)
      if c.kind == "hygiene" then M.better(s, -4) end
      s.sign = nil
      local paid = fine(s, sum, c.kind == "till" and "the till was checked" or "health office")
      text = (how == "money" and "You did not just try that. " or "") .. (#wrong > 0 and "I write down: " .. table.concat(wrong, ", and ") .. ". " or "") .. paid .. "."
    end
    log("check of %s at %s, %s: %d wrong", c.kind, s.name, how or "nobody there", #wrong)
    save()
    M.build()
    return text
  end
  local function talk(s, q, line, coffee)
    local c = s.check
    if not c then return end
    local p = who(c)
    local bribe = math.max(20, whole(S.cost(aDay(s) * 0.1)))
    local options = {{id = "book", text = c.kind == "till" and "Here is the book. Look for yourself" or "Look where you like"},
      {id = "own", text = "I'll be honest, not everything is in order"},
      {id = "coffee", text = "Sit down first. Coffee?", why = coffee and "You have had one" or nil},
      {id = "money", text = "This stays between us", right = money(bribe), danger = true, why = (vh.cash() or 0) < bribe and "Not enough in your wallet" or nil},
      {id = "later", text = "Can you come back tomorrow?", why = c.later and "You have asked for that once" or nil}}
    local id = vh.talk{ped = q and q.ped, name = p[1], side = OFFICE[c.kind], seconds = 40, text = line or ((seen[p[1]] or 0) > 0 and "You again. " or "Good day. ") .. p[1] .. ", " .. OFFICE[c.kind] .. ". I look at " .. LOOKS[c.kind] .. " today.", options = options,
      on_answer = function(id)
        if s.check ~= c or not id then return end      -- they wait
        if id == "coffee" then return talk(s, q, p[2] == "strict" and "I am on duty. But thank you." or p[2] == "tired" and "You have no idea how much I needed that. My feet." or "That is kind. Two sugars.", p[2] == "strict" and "no" or "yes") end
        if id == "later" then
          c.later, c.till = true, S.day() + 1
          save()
          say(p[1] .. " comes back tomorrow")
          return send("later")
        end
        seen[p[1]] = (seen[p[1]] or 0) + 1
        vh.store.set("inspectors", seen)
        local text
        if id == "money" then
          local ok, why = vh.cash_take(bribe)
          if not ok then return say("not paid: " .. tostring(why)) end
          vh.emit("expense", {from = ID, what = "an envelope for " .. p[1], sum = bribe, kind = "dark", t = S.minute()})
          if math.random() < ({strict = 0.1, kind = 0.3, tired = 0.6})[p[2]] then
            s.check = nil
            S.deed("bribe", {points = -2, seen = "nobody", who = p[1]})
            text = "I have seen nothing. And you have not seen me."
            save()
            M.build()
          else
            S.deed("bribe", {points = -4, seen = "officer", who = p[1]})
            text = L.judge(s, "money")
          end
        else text = L.judge(s, id, coffee == "yes") end
        if q then vh.talk{ped = q.ped, name = p[1], seconds = 12, text = text, options = {}} else say(p[1] .. ": " .. text) end
        vh.after(6000, function() send("done") end)
      end}
    if not id then say("somebody else is talking to you, " .. p[1] .. " waits") end
  end
  L.talk = talk
  function L.check(s, kind)                       -- it is announced in the morning, and lasts until the next one
    local p = PEOPLE[kind][math.random(#PEOPLE[kind])]
    s.check = {kind = kind, who = p[1], till = S.day()}
    vh.store.set("checked", S.day())
    say(p[1] .. " of the " .. OFFICE[kind] .. " looks at " .. s.name .. " today. Come by, or answer in Contacts")
    save()
    M.build()
  end
  local function checks(day)
    for _, s in ipairs(shops) do
      if s.check and s.check.till > day + 3 then s.check.till = day end
      if s.check and day > s.check.till then local n = who(s.check)[1]; say(n .. " was at " .. s.name .. " without you. " .. (L.judge(s) or "")) end
    end
    local last = tonumber(vh.store.get("checked", nil))
    if not last then vh.store.set("checked", day) return end      -- the first one not on the first day
    if last > day then last = day - 3 end
    if #shops == 0 or day - last < 6 or math.random() >= 0.2 * tone[4] then return end
    local s = shops[math.random(#shops)]
    if s.check then return end
    L.check(s, NEEDS[s.kind] and math.random() < 0.6 and "hygiene" or "till")
  end
  function L.clean(s)
    if S.day() == s.clean then return say(s.name .. " was cleaned today") end
    local why = M.pays(s, math.max(5, whole(S.cost(aDay(s) * 0.05))), "a thorough cleaning")
    if why then return say("not paid: " .. why) end
    s.clean = S.day()
    save()
    M.build()
    say(s.name .. " smells of lemon now")
  end

  -- ---------------------------------------------------------------- the phone and the page
  function L.contacts(list)
    for _, s in ipairs(shops) do
      local c = s.check
      if c and on() and #list < 12 then
        local p = who(c)
        list[#list + 1] = {id = "check:" .. s.id, name = p[1], sub = OFFICE[c.kind]:gsub("^%l", string.upper) .. ". Looks at " .. s.name .. " today", acts = {
          {act = "book", text = "Tell them where everything is", confirm = "They look without you. What they find, they write down."}, {act = "own", text = "Say what is not in order", confirm = "Half the fine if there is something."},
          {act = "later", text = "Ask them to come tomorrow", why = c.later and "You have asked for that once" or nil}}}
      end
    end
  end
  function L.call(id, act)                        -- a choice in Contacts that is ours
    local s = type(id) == "string" and id:match("^check:(.+)$") and E.whose({id = id:match("^check:(.+)$")})
    if not s then return type(id) == "string" and id:find("^check:") ~= nil end
    local c = s.check
    if not c then say("that is settled") return true end
    if act == "later" and not c.later then c.later, c.till = true, S.day() + 1; save(); say(c.who .. " comes back tomorrow"); send("later")
    elseif act == "book" or act == "own" then local n = c.who; say(n .. ": " .. L.judge(s, act)); send("done") end
    return true
  end
  function L.rows(page, s)
    if not on() then return end
    page:section("Town hall")
    page:status("Registered", function() return L.registered(s) and "yes" or s.law.by and "no, " .. math.max(0, s.law.by - S.day()) .. " days left" or "no" end)
    local open = cases(s)
    if open.reg then
      page:action("Register it by phone (" .. money(L.fee(s, "reg", true)) .. ")", function() L.act(s, "register") end)
      page:help("In testing. At the counter of the town hall it is " .. money(L.fee(s, "reg")) .. ". Too late: a letter first, then a fine. The shop stays open.")
    end
    if NEEDS[s.kind] then
      page:status("Alcohol", function() return L.licensed(s) and "licensed" or dry(s) and "none, soft drinks only" or NEEDS[s.kind] == "must" and "no licence yet" or "none, it needs none" end)
      if open.alc then
        page:action("Apply for a licence for alcohol (" .. money(L.fee(s, "alc", true)) .. ")", function() L.act(s, "licence") end)
        page:help("In testing. At the counter it is " .. money(L.fee(s, "alc")) .. ". A stand or a kiosk earns 8 % more with it, a bar and a club need it.")
        if refused(s) then page:action("Let the licence run in another name (" .. money(whole(L.fee(s, "alc", true) * 1.5)) .. ")", function() L.act(s, "name") end) end
      end
    end
    page:action("Have it cleaned (" .. money(math.max(5, whole(S.cost(aDay(s) * 0.05)))) .. ")", function() L.clean(s) end)
    page:help("Once in ten days is enough for the health office. Out of the till, or out of your wallet.")
    if s.check then
      local p = who(s.check)
      page:info(p[1] .. " of the " .. OFFICE[s.check.kind] .. " looks at " .. LOOKS[s.check.kind] .. " today. Come by and talk, or answer here.")
      page:action("Tell them where everything is", function() L.call("check:" .. s.id, "book") end)
      page:action("Say what is not in order", function() L.call("check:" .. s.id, "own") end)
      page:action("Ask them to come tomorrow", function() L.call("check:" .. s.id, "later") end)
    end
  end

  -- ---------------------------------------------------------------- what the others hear of your shops
  local nextState, was, at, nextTone, first = 0, "", 0, 0, true
  function L.state(now)
    E.mark()
    local list, worth, reg, staff, key = {}, 0, 0, 0, {}
    for i, s in ipairs(shops) do
      local r, v = L.registered(s), E.worth(s)
      list[i] = {id = s.id, name = s.name, kind = s.kind, worth = v, registered = r}
      worth, reg, staff = worth + v, reg + (r and 1 or 0), staff + (s.staff and 1 or 0) + (s.manager and 1 or 0)
      key[i] = s.id .. s.name .. v .. tostring(r)
    end
    key = table.concat(key, "|") .. staff
    if key == was and now < nextState then return end
    was, nextState = key, now + 10000
    for i, s in ipairs(shops) do list[i].area = S.area(s) end
    vh.emit("business_state", {list = list, count = #list, worth = worth, registered = reg, staff = staff})
  end
  local function visitor()                        -- the inspector stands in the shop, once you come near
    if visit or not E.cfg().people or not S.free() or S.room() == 0 or not vh.has("spawn_ped") then return end
    local i, d = E.nearest()
    local s = i and shops[i]
    if not s or not s.check or d > 60 or d < 8 or not E.open(BY[s.kind], S.hour()) then return end
    local spot = {x = s.x - 1.6, y = s.y + 1.2, z = s.z}
    if S.seen(spot) and d < 45 then return end
    local c = s.check
    local q, why = S.person{model = S.passer(110) or {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_x_aa_genpop_casual_mixed_mid_00"}, at = spot, heading = 0, pose = "clipboard", name = c.who, text = "Talk", radius = 3,
      on_use = function(q) if s.check == c then talk(s, q) else send("done") end end, gone = function() visit = nil end}
    log("%s at %s: %s", c.who, s.name, q and "there" or why)
    if q then visit = {shop = s, q = q} end
  end
  local priced                                    -- S.cost(1000) when the rows were written
  function L.tick(now)                            -- once a second
    L.state(now)
    if S.cost(1000) ~= priced then local was = priced; priced = S.cost(1000); if was then M.build() end end      -- what life costs changes with Economy, and the rows name prices
    if now >= nextTone then nextTone = now + 60000; vh.emit("tone_ask", {}) end
    if not on() then return send("switched off") end
    if first then first = false; L.tell() end
    if now >= at then at = now + 5000; vh.after(0, visitor) end
    if visit and not visit.shop.check and now - visit.q.since > 60000 then send("done") end
    local day = S.day()
    if custody or S.hour() < 9 or vh.store.get("town", nil) == day or not S.free() then return end
    vh.store.set("town", day)
    local moved
    for _, s in ipairs(shops) do moved = overdue(s, day) or moved end
    checks(day)
    if moved then save(); M.build(); L.tell() end
  end
  function L.stop() send("stopped"); for id in pairs(told) do vh.emit("office_case_drop", {from = ID, id = id}) end told = {} end
  vh.on("player_spawned", function() visit = nil; was = "" end)
  return L
end
