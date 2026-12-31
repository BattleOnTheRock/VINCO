-- Small businesses, fourth file: the people around a shop. Loaded by main.lua, which gives it E (main.lua) and M (more.lua).
--   staff      somebody who works there has troubles: wants a rise, is ill, took from the till, fears for the job. They tell you at the
--              counter, else they stand in Contacts. After two days without an answer it is the last one
--   hired      by a short talk: ask what they did, what they can, bargain once. People who ask for work also come into the shop
--   customers  a complaint has a name and is not always true. Regulars have names, bring a little more, and tell you what they saw
--   a week     seven days of opening hours are counted: a bad week makes goods dearer and staff nervous, and says why it was bad
-- In a shop: trouble = {id, day, sum}, fuss = {name, what, lie, day, looked}, regs = {{name, met, look}}, wk = {h, sum, empty}, tight = hours.
-- In staff: days, rise, nos, ill, weak, nopay, got. In testing: nobody has seen these people in the game yet.

return function(vh, S, P, E, M)
  local F = {}
  local shops, BY, say, save = E.shops, E.BY, E.say, E.save
  local money, aDay, better = M.money, M.aDay, M.better
  local function log(...) vh.log("business: " .. string.format(...)) end
  local function whole(v) return math.floor(v + 0.5) end
  local function pick(t) return t[math.random(#t)] end
  local function on() local c = E.cfg() return c ~= nil and c.folk ~= false end
  local function done() save(); M.build() end

  -- ---------------------------------------------------------------- troubles of the staff
  local function quits(s, text)
    local name = s.staff and s.staff.name
    s.trouble = nil
    if name then say(name .. " " .. text); M.dismiss(s, true) end
  end
  -- answers: {id, text, sum(s, w) to pay, does(s, w) -> what they say}. The last one counts when nobody answers.
  local TROUBLES = {
    rise = {sub = "asks for a rise", talk = function(s, w) return string.format("I have been here %d days, and I have not asked for anything. The rent went up. %s a day more, would that be possible?", w.days or 0, money(w.wage * 0.12)) end, answers = {
      {id = "yes", text = "You have earned it", right = function(_, w) return money(w.wage * 0.12) .. " a day" end, does = function(s, w) w.wage, w.nos, w.honest = whole(w.wage * 1.12), 0, math.min(95, w.honest + 10) better(s, 2) return "Really? You won't regret it." end},
      {id = "once", text = "Not the wage. But take this", sum = function(_, w) return whole(w.wage * 1.5) end, does = function(_, w) w.honest = math.min(95, w.honest + 5) return "That helps for this month. Thank you." end},
      {id = "no", text = "Not this month", does = function(s, w)
        w.nos, w.honest = (w.nos or 0) + 1, math.max(10, w.honest - 8)
        if w.nos >= 2 then vh.after(0, function() quits(s, "gives notice. The kiosk down the road pays more") end) return "Then I have to look for something else." end
        return "I see. Well. I had to ask."
      end}}},
    ill = {sub = "is ill", talk = function() return "I am sorry, I can hardly stand. Fever since last night. What shall I do?" end, answers = {
      {id = "paid", text = "Stay in bed. You get your wage", does = function(s, w) w.ill, w.honest = 2, math.min(95, w.honest + 8) better(s, 1) return "You are all right, boss. Two days, then I am back." end},
      {id = "unpaid", text = "Stay in bed. The wage rests", does = function(_, w) w.ill, w.nopay = 2, true return "I understand. Two days." end},
      {id = "come", text = "I need you here", does = function(s, w) w.weak, w.honest = 2, math.max(10, w.honest - 5) better(s, -3) return "Then I come. Don't stand too close." end}}},
    stole = {sub = "took money from the till", talk = function(s) return string.format("You know, don't you? It is about %s. I wanted to put it back, I swear.", money(s.trouble and s.trouble.sum or 0)) end, answers = {
      {id = "keep", text = "Put it back, and it never happened", does = function(s, w) s.till = math.min(E.holds(s), s.till + s.trouble.sum) w.got, w.warned, w.honest = 0, true, math.max(w.honest, 60) return "Every dollar. I won't forget that you gave me a chance." end},
      {id = "police", text = "I'll call the police", does = function(s, w)
        s.back = {sum = s.trouble.sum, hours = 20, who = w.name}
        S.deed("reported_theft", {points = 1, seen = "officer", who = w.name})
        vh.after(0, function() quits(s, "leaves with an officer") end)
        return "Please don't. I have two children."
      end},
      {id = "go", text = "Give me the key and go", does = function(s) s.till = math.min(E.holds(s), s.till + whole(s.trouble.sum / 2)) vh.after(0, function() quits(s, "leaves the key and half of the money") end) return "This is what I still have. I am sorry." end}}},
    fear = {sub = "fears for the job", talk = function() return "It was a bad week, everybody saw it. Tell me the truth: do I still have a job next month?" end, answers = {
      {id = "bonus", text = "You do. And this is for your trouble", sum = function(_, w) return w.wage end, does = function(s, w) w.honest = math.min(95, w.honest + 6) better(s, 2) return "Good. Then let us show them." end},
      {id = "word", text = "You do. I give you my word", does = function(_, w) w.word = 7 return "Your word counts for something. I stay." end},
      {id = "open", text = "I don't know", does = function(s) if math.random() < 0.35 then vh.after(0, function() quits(s, "has found something safer") end) return "Then I'd better look around." end return "Thank you for being honest, at least." end}}},
  }
  F.TROUBLES = TROUBLES
  local function trouble(s, id, sum)
    local w = s.staff
    if not w or s.trouble or not on() then return end
    s.trouble = {id = id, day = S.day(), sum = sum}
    say(id == "stole" and "somebody saw it: " .. w.name .. " took money from the till of " .. s.name .. ". Talk to them, there or in Contacts" or w.name .. " at " .. s.name .. " " .. TROUBLES[id].sub .. ". Talk to them, there or in Contacts")
    log("trouble at %s: %s", s.name, id)
    done()
  end
  F.trouble = trouble
  local function solve(s, id)                     -- nil when it was answered, else why not; and what they say
    local t = s.trouble
    local kind, w = t and TROUBLES[t.id], s.staff
    if not kind or not w then s.trouble = nil return "That is settled" end
    for _, a in ipairs(kind.answers) do
      if a.id == id then
        local why = a.sum and M.pays(s, a.sum(s, w), "for " .. w.name)
        if why then return why end
        local text = a.does(s, w)
        if s.trouble == t then s.trouble = nil end
        done()
        return nil, text
      end
    end
    return "That is no answer"
  end
  F.solve = solve
  local function options(s, kind)
    local out = {}
    for i, a in ipairs(kind.answers) do out[i] = {id = a.id, text = a.text, right = a.right and a.right(s, s.staff) or a.sum and money(a.sum(s, s.staff)) or nil} end
    return out
  end
  function F.keeper(s, q)                         -- at the counter: what is on their mind first. True when it was said
    local t, w = s.trouble, s.staff
    if not t or not w or not TROUBLES[t.id] then return false end
    return vh.talk{ped = q.ped, name = w.name, seconds = 40, text = TROUBLES[t.id].talk(s, w), options = options(s, TROUBLES[t.id]), on_answer = function(id)
      if not id or s.trouble ~= t then return end
      local name = w.name
      local why, text = solve(s, id)
      if why then return say("not done: " .. why) end
      vh.talk{ped = q.ped, name = name, seconds = 10, text = text, options = {}}
    end} ~= nil
  end
  function F.word(s) return s.wk and s.wk.h > 20 and s.wk.sum < s.wk.want * 0.6 and " This week I could count them on my fingers." or #(s.regs or {}) > 0 and " " .. s.regs[1].name .. " asks after you." or "" end

  -- ---------------------------------------------------------------- hired by a short talk
  local PAST = {{75, "Six years at the last place. They cried when I left, both of them."}, {50, "This and that. I like to see new places."}, {0, "Let us say we did not part as friends. It was not my fault."}}
  local CAN = {"I learn fast. Show me once and I do it.", "I have done this for years. Give me the apron.", "Ask around. They know me from here to the beach."}
  -- known: {past, can, less}: what was said already
  local function interview(s, i, q, known, line)
    local c = M.candidates(s)[i]
    if not c or s.staff then return say(s.staff and s.staff.name .. " works at " .. s.name .. " already" or "nobody is waiting") end
    known = known or {}
    local wage = known.less == "yes" and math.max(10, whole(c.wage * 0.9)) or c.wage
    local id = vh.talk{ped = q and q.ped, name = c.name, side = "Asks for work", seconds = 40, text = line or "Hello. I heard you need somebody at " .. s.name .. ". " .. money(wage) .. " a day and I start at once.", options = {
      {id = "past", text = "Where did you work before?", why = known.past and "You have asked that" or nil},
      {id = "can", text = "Have you done this before?", why = known.can and "You have asked that" or nil},
      {id = "less", text = "I can pay " .. money(c.wage * 0.9), why = known.less and "That is settled" or nil},
      {id = "yes", text = "You start today", right = money(wage) .. " a day"}, {id = "no", text = "I'll let you know"}},
      on_answer = function(id)
        if not id or s.staff then return end
        if id == "past" then known.past = true for _, t in ipairs(PAST) do if c.honest >= t[1] then return interview(s, i, q, known, t[2]) end end end
        if id == "can" then known.can = true return interview(s, i, q, known, CAN[c.skill]) end
        if id == "less" then
          known.less = c.skill < 3 and (c.honest + c.skill * 17) % 3 ~= 0 and "yes" or "no"      -- the same person says the same all day
          return interview(s, i, q, known, known.less == "yes" and "Hm. All right, to begin with." or "Then you can stand here yourself. " .. money(c.wage) .. " it is.")
        end
        if id == "no" then return q and S.leave(q, "not hired") end
        M.hire(s, i, wage)
        if q then vh.after(4000, function() S.leave(q, "hired") end) end
      end}
    if not id then say("somebody else is talking to you, one moment") end
  end
  M.interview = interview

  -- ---------------------------------------------------------------- complaints and regulars
  local NAMES = {"Walt", "Imani", "Mrs Castellano", "Deke", "Lourdes", "Old Benny", "Trish", "Mr Pham", "Coral", "Desmond", "Mrs Ruiz", "Ray", "Yasmin", "Big Tony", "Ingrid"}
  local FUSS = {
    food = {"There was a hair in my lunch.", "I had your special yesterday. I was ill all night."}, kiosk = {"The milk I bought here was off.", "This battery was empty when I unpacked it."},
    wash = {"There is a scratch on my door, and it was not there before.", "Your brushes took my aerial off."}, bar = {"That was not the gin I paid for.", "My glass had a chip in it. Look at my lip."},
    club = {"My coat is gone, and I have the number here.", "Your man at the door pushed me."},
  }
  F.FUSS = FUSS
  local function regs(s) if type(s.regs) ~= "table" then s.regs = {} end return s.regs end
  local function newRegular(s, name)
    local list = regs(s)
    if #list >= 3 then return end
    if not name then
      local used = {}
      for _, x in ipairs(shops) do for _, r in ipairs(regs(x)) do used[r.name] = true end end
      for _ = 1, 20 do name = pick(NAMES) if not used[name] then break end name = nil end
    end
    if name then list[#list + 1] = {name = name, met = 0}; say(name .. " is a regular at " .. s.name .. " now") end
  end
  local function complain(s)
    if s.fuss or not on() then return end
    s.fuss = {name = pick(NAMES), what = math.random(#FUSS[s.kind]), lie = math.random() < 0.3 or nil, day = S.day()}
    say(s.fuss.name .. " complains at " .. s.name .. ". Talk to them, there or in Contacts")
    done()
  end
  F.complain = complain
  local FUSS_ACTS = {{id = "back", text = "Give them their money back"}, {id = "sorry", text = "Say sorry, and mean it"}, {id = "look", text = "Ask around what happened"}, {id = "out", text = "Show them the door"}}
  local function refund(s) return math.max(3, whole(S.cost(aDay(s) * 0.04))) end
  local function settle(s, id)                    -- a complaint: what they say, or nil and why not
    local f = s.fuss
    if not f then return nil, "That is settled" end
    if id == "look" then
      if f.looked then return nil, "You have asked around" end
      f.looked = true
      save()
      M.build()
      return f.lie and "Nobody here has ever seen " .. f.name .. " before. Somebody at the door says they try it everywhere." or "It is true. " .. (s.staff and s.staff.name or "The next in line") .. " saw it."
    end
    local text
    if id == "back" then
      local why = M.pays(s, refund(s), "money back for " .. f.name)
      if why then return nil, why end
      better(s, f.lie and 1 or 4)
      text = f.lie and "They count it twice and are gone quickly." or "That is decent. I'll come again."
      if not f.lie and math.random() < 0.4 then newRegular(s, f.name) end
    elseif id == "sorry" then
      if math.random() * 100 < (s.good or 50) + 10 then better(s, 2) text = "Well. It can happen to anybody." else better(s, -3) text = "Sorry does not wash my shirt. I tell everybody." end
    elseif id == "out" then
      if f.lie then better(s, 1) text = "They laugh, and go. It was worth a try." else better(s, -6) text = "You will read about this!" end
    else return nil, "That is no answer" end
    s.fuss = nil
    done()
    return text
  end
  F.settle = settle
  local function fussTalk(s, q, line)
    local f = s.fuss
    if not f then return S.leave(q, "settled") end
    local list = {}
    for i, a in ipairs(FUSS_ACTS) do list[i] = {id = a.id, text = a.text, right = a.id == "back" and money(refund(s)) or nil, why = a.id == "look" and f.looked and "You have asked around" or nil} end
    vh.talk{ped = q.ped, name = f.name, seconds = 40, text = line or "Are you the boss here? " .. (FUSS[s.kind][f.what] or FUSS[s.kind][1]) .. " What do you say to that?", options = list, on_answer = function(id)
      if not id or s.fuss ~= f then return end
      local text, why = settle(s, id)
      if not text then return say("not done: " .. tostring(why)) end
      if id == "look" then return fussTalk(s, q, text) end
      vh.talk{ped = q.ped, name = f.name, seconds = 10, text = text, options = {}}
      vh.after(5000, function() S.leave(q, "answered") end)
    end}
  end
  local LIVES = {"My daughter starts school on Monday. I'm more nervous than she is.", "They want to tear down my building. For a car park.", "I drove a bus for thirty years. Now I walk everywhere.", "My knee tells me it will rain.", "I nearly won the lottery. One number."}
  local function sawWhat(s)                       -- what a regular can really tell: true, or nothing
    if s.staff and s.staff.honest < 50 and not s.staff.warned and (s.staff.got or 0) > 0 then return "I don't want to say anything. But count the till when " .. s.staff.name .. " was alone." end
    if s.check then return "Somebody with a clipboard asked me about you. " .. s.check.who .. ", I think." end
    if s.till > E.holds(s) * 0.6 then return "Your till is so full it hardly closes. Everybody can see that from the street." end
    if E.L and #E.L.wrong(s, "hygiene") > 0 then return "Between us: " .. E.L.wrong(s, "hygiene")[1] .. "." end
    if (s.price or 2) == 3 and (s.good or 50) < 60 then return "I come because I like you. My neighbours say you are too dear." end
    if s.stock < 0.25 then return "Half the shelves are empty. Is everything all right?" end
    return "Nothing. A quiet street, thank God."
  end
  F.sawWhat = sawWhat
  local function regularTalk(s, r, q)
    local free = math.max(2, whole(aDay(s) * 0.015))
    local first = r.last ~= S.day()
    vh.talk{ped = q.ped, name = r.name, side = "Regular", level = math.min(5, 2 + (r.met or 0) // 3), seconds = 30, text = (r.met or 0) == 0 and "So you are the one it belongs to. I am here every day." or r.nice and "There you are. I still owe you one." or "Boss! The usual for me.", options = {
      {id = "life", text = "How are you?"}, {id = "saw", text = "Have you seen anything?"}, {id = "free", text = "This one is on the house", right = money(free), why = r.free == S.day() and "Once a day is enough" or nil}, {id = "bye", text = "Enjoy it"}},
      on_answer = function(id)
        if not id then return end
        local text
        if id == "life" then text = LIVES[(#r.name + (r.met or 0)) % #LIVES + 1] elseif id == "saw" then text = sawWhat(s)
        elseif id == "free" then
          s.stock, r.free, r.nice = math.max(0, s.stock - 0.02), S.day(), true
          better(s, 2)
          text = "For me? I'll tell everybody at the bus stop."
        end
        if first then r.met, r.last = math.min(99, (r.met or 0) + 1), S.day() end
        save()
        if text then vh.talk{ped = q.ped, name = r.name, seconds = 10, text = text, options = {}} end
      end}
  end
  F.regularTalk = regularTalk
  local shown = {}                                -- who of them stands in the shop now
  function F.visitor(s)                           -- who comes in next: {name, look, pose, text, on_use, came, gone}, or an empty table
    if not on() then return {} end
    local f = s.fuss
    if f and not shown.fuss then
      return {name = f.name, look = f.look, pose = "arms", text = "Talk", on_use = function(q) fussTalk(s, q) end, came = function(q) shown.fuss = true f.look = S.keep(q.ped) end, gone = function() shown.fuss = nil end}
    end
    if not s.staff and not shown.work and s.applied ~= S.day() then
      local i = 1 + S.hour() % 3
      local c = M.candidates(s)[i]
      return {name = c.name, pose = "wait", text = "Asks for work", on_use = function(q) interview(s, i, q) end, came = function() shown.work = true s.applied = S.day() end, gone = function() shown.work = nil end}
    end
    local list = regs(s)
    if #list > 0 and math.random() < 0.6 then
      local r = pick(list)
      if shown[r.name] then return {} end
      return {name = r.name, look = r.look, pose = "drink", text = "Talk", on_use = function(q) regularTalk(s, r, q) end, came = function(q) shown[r.name] = true r.look = S.keep(q.ped) end, gone = function() shown[r.name] = nil end}
    end
    return {}
  end

  -- ---------------------------------------------------------------- the day and the week
  function F.takes(s, sum) if s.wk then s.wk.sum = s.wk.sum + sum end end
  function F.factor(s)
    local w, f = s.staff, 1
    if w and w.ill then f = 1 / M.SKILL[w.skill] elseif w and w.weak then f = (1 + (M.SKILL[w.skill] - 1) / 2) / M.SKILL[w.skill] end
    return f * (1 + 0.02 * (type(s.regs) == "table" and math.min(3, #s.regs) or 0))
  end
  local function newWeek() return {h = 0, sum = 0, empty = 0, want = 0} end
  local function why(s, k)                        -- the plainest reason
    if k.empty > k.h * 0.25 then return "the shelves were empty too often" end
    if (s.price or 2) == 3 then return "people find it too dear" end
    if (s.good or 50) < 40 then return "the shop has a poor name" end
    if s.rival or s.slump then return "the street was against you" end
    if E.L and E.L.factor(s) < 1 then return "a bar without alcohol is a waiting room" end
    return "people stayed at home"
  end
  function F.week(s)                              -- it is over: what it was like
    local k = s.wk
    s.wk = newWeek()
    if not k or k.want < 1 then return end
    local part = k.sum / k.want
    log("a week at %s: %d of %d", s.name, k.sum, k.want)
    if part < (s.times and 0.4 or 0.6) then
      local text = why(s, k)
      s.tight = 7
      better(s, -4)
      if s.staff and not s.staff.word then trouble(s, "fear") end
      say("a bad week at " .. s.name .. ": " .. money(k.sum) .. ", usual would be " .. money(k.want) .. ". The reason: " .. text)
      vh.emit("mail", {from = "business", sender = s.name, subject = "a bad week", text = money(k.sum) .. " came in, usual would be " .. money(k.want) .. ". The reason: " .. text .. ". The supplier has heard of it and wants a tenth more for the goods, for a week.", app = "phone.contacts"})
      return "bad"
    elseif part >= 1.2 then
      if s.staff then s.staff.honest = math.min(95, s.staff.honest + 3) end
      say("a good week at " .. s.name .. ": " .. money(k.sum))
      return "good"
    end
  end
  local function newDay(s, day)                   -- once a day at one, for each shop
    local w = s.staff
    if s.trouble and day - s.trouble.day >= 2 then
      local t = TROUBLES[s.trouble.id]
      local name = w and w.name
      if t and w then solve(s, t.answers[#t.answers].id); if name then say(name .. " waited for an answer and took it for a no") end else s.trouble = nil end
    end
    if s.fuss and day - s.fuss.day >= 2 then
      if not s.fuss.lie then better(s, -5); say(s.fuss.name .. " got no answer at " .. s.name .. " and tells everybody") end
      s.fuss = nil
    end
    w = s.staff
    if w and not s.trouble and not w.ill then
      if w.honest < 50 and not w.warned and (w.got or 0) > aDay(s) * 0.15 and math.random() < 0.35 then trouble(s, "stole", whole(w.got))
      elseif (w.days or 0) >= 6 and (w.days or 0) - (w.rise or -9) >= 10 and math.random() < 0.4 then w.rise = w.days; trouble(s, "rise")
      elseif (w.days or 0) >= 2 and not w.weak and math.random() < 0.07 then trouble(s, "ill") end
    end
    if not s.fuss and math.random() < 0.12 * (1.5 - (s.good or 50) / 100) then complain(s) end
    local list = regs(s)
    if (s.good or 50) >= 58 and #list < 3 and math.random() < 0.25 then newRegular(s)
    elseif (s.good or 50) < 35 and #list > 0 and math.random() < 0.3 then say(list[#list].name .. " does not come to " .. s.name .. " any more"); list[#list] = nil end
  end
  F.newDay = newDay
  function F.hour(hour)                           -- after the shops have earned
    for _, s in ipairs(shops) do
      local k = BY[s.kind]
      if type(s.wk) ~= "table" or not s.wk.want then s.wk = newWeek() end
      if E.open(k, hour) then
        s.wk.h, s.wk.want = s.wk.h + 1, s.wk.want + k.hour * E.big(s) * (s.times or 1) * E.cfg().pay / 100
        if s.stock <= 0 then s.wk.empty = s.wk.empty + 1 end
      end
      if hour == (k.to + 23) % 24 then            -- closing time
        local w = s.staff
        if w then
          w.days = (w.days or 0) + 1
          for _, f in ipairs({"ill", "weak", "word"}) do if w[f] then w[f] = w[f] > 1 and w[f] - 1 or nil end end
          if not w.ill and w.nopay then w.nopay = nil; say(w.name .. " is back at " .. s.name) end
        end
        if s.tight then s.tight = s.tight > 1 and s.tight - 1 or nil end
        if on() and s.wk.h >= 7 * ((k.to - k.from) % 24) then F.week(s) end
      end
    end
    if hour == 13 and on() and S.free() then local day = S.day() for _, s in ipairs(shops) do newDay(s, day) end end
  end

  -- ---------------------------------------------------------------- the phone and the page
  function F.contacts(list)
    for _, s in ipairs(shops) do
      local t, w = s.trouble, s.staff
      if t and w and TROUBLES[t.id] and #list < 12 then
        local acts = {}
        for i, o in ipairs(options(s, TROUBLES[t.id])) do acts[i] = {act = o.id, text = o.text, right = o.right} end
        list[#list + 1] = {id = "staff:" .. s.id, name = w.name, sub = "Works at " .. s.name .. ", " .. TROUBLES[t.id].sub, say = TROUBLES[t.id].talk(s, w), acts = acts}
      end
      local f = s.fuss
      if f and #list < 12 then
        local acts = {}
        for i, a in ipairs(FUSS_ACTS) do acts[i] = {act = a.id, text = a.text, right = a.id == "back" and money(refund(s)) or nil, why = a.id == "look" and f.looked and "You have asked around" or nil} end
        list[#list + 1] = {id = "fuss:" .. s.id, name = f.name, sub = "Complains at " .. s.name, say = FUSS[s.kind][f.what] or FUSS[s.kind][1], acts = acts}
      end
    end
  end
  function F.call(id, act)
    local kind, own = tostring(id):match("^(%a+):(.+)$")
    if kind ~= "staff" and kind ~= "fuss" then return false end
    local s = E.whose({id = own})
    if not s then return true end
    if kind == "staff" then
      local name = s.staff and s.staff.name or "Somebody"
      local no, text = solve(s, act)
      say(no and "not done: " .. no or name .. ": " .. tostring(text))
    else
      local name = s.fuss and s.fuss.name or "Somebody"
      local text, no = settle(s, act)
      say(text and (act == "look" and text or name .. ": " .. text) or "not done: " .. tostring(no))
    end
    return true
  end
  function F.rows(page, s)                        -- under Staff
    local t, w = s.trouble, s.staff
    if not t or not w or not TROUBLES[t.id] then return end
    page:info(w.name .. ": " .. TROUBLES[t.id].talk(s, w))
    for _, o in ipairs(options(s, TROUBLES[t.id])) do page:action(o.text .. (o.right and " (" .. o.right .. ")" or ""), function() F.call("staff:" .. s.id, o.id) end) end
  end
  function F.fussRows(page, s)                    -- under Today
    local f = s.fuss
    if f then
      page:info(f.name .. " complains: " .. (FUSS[s.kind][f.what] or FUSS[s.kind][1]))
      for _, a in ipairs(FUSS_ACTS) do page:action(a.text .. (a.id == "back" and " (" .. money(refund(s)) .. ")" or ""), function() F.call("fuss:" .. s.id, a.id) end) end
    end
    if s.tight then page:info("After a bad week the supplier wants a tenth more, for " .. s.tight .. " more days.") end
    if #regs(s) > 0 then local l = {} for i, r in ipairs(s.regs) do l[i] = r.name end page:info("Regulars: " .. table.concat(l, ", ") .. ". Each brings a little more.") end
  end
  vh.on("player_spawned", function() shown = {} end)
  return F
end
