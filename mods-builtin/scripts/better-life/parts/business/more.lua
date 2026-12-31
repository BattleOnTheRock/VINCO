-- Small businesses, second file: what there is to decide, and the people. Loaded by main.lua, which gives it E: its own functions and
-- tables. A shop has a few fields more now; without them it is exactly the shop it was.
--   price 1..3, grade 1..3    cheap or dear, simple or good goods; good (0 to 100) is the shop's own name, place that of its streets
--   staff                     {name, skill, honest, wage, look}: more income, a wage each evening, and sometimes a till that is short
--   ev                        today's event with two answers, on the page, in Contacts and as a letter
--   times                     6 (Strict: 4) for a shop bought while Economy's money balance is on: price, goods, till and income are six times as much
--   people                    a keeper at the spot where you opened it, up to two customers, robbers you can talk to (stage.lua)
--   rules.lua, folk.lua       the town hall, licences and checks; troubles of staff and customers, regulars, a bad week
--   serving                   six customers in three minutes, each wants something: what fits brings the tip
-- Rivals and protection money are behind a switch that is off. In testing: none of the people has been seen in the game yet.

return function(vh, S, P, E)
  local M = {}
  local shops, BY, say, save = E.shops, E.BY, E.say, E.save
  local function log(...) vh.log("business: " .. string.format(...)) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function pick(t) return t[math.random(#t)] end
  local function money(v) return "$" .. math.floor(v + 0.5) end
  local function hoursOpen(k) return (k.to - k.from) % 24 end
  local function times(s) return s.times or 1 end
  local function aDay(s) return BY[s.kind].hour * hoursOpen(BY[s.kind]) * E.big(s) * times(s) end      -- what a usual day brings
  local function income(s, sum, kind, what) vh.emit("income", {from = "business", what = what or "the till of " .. s.name, sum = math.floor(sum), kind = kind or "shop", t = S.minute()}) end
  -- till: paid out of the till. The wallet never sees it and you never had it as income, so it lowers no tax ("invest") and is no shopping ("free").
  local function expense(s, sum, what, till, kind) vh.emit("expense", {from = "business", what = what .. ", " .. s.name, sum = math.floor(sum), kind = till and "invest" or kind, free = till or nil, till = till or nil, damage = (what == "a new window" or what == "repairs") or nil, t = S.minute()}) end
  M.income, M.expense = income, expense

  -- ---------------------------------------------------------------- the balance: shops are six times as large
  local shopsBy, econAt = 1, -1e9
  vh.on("economy", function(_, v)
    if type(v) ~= "table" then return end
    local was = M.times()
    shopsBy, econAt = clamp(math.floor(tonumber(v.shops) or 1), 1, 6), vh.ticks()
    if M.times() ~= was then E.rebuild() end      -- the prices on the page
  end)
  function M.times() return vh.ticks() - econAt < 60000 and shopsBy or 1 end

  -- ---------------------------------------------------------------- prices, goods, the shop's name
  local PRICES, GRADES = {"Cheap", "Normal", "Dear"}, {"Simple", "Normal", "Good"}
  local GOODS = {0.7, 1, 1.5}                     -- what a full stock costs
  local SKILL = {1.10, 1.22, 1.38}                -- what staff add to the income
  local WAGE = {0.10, 0.16, 0.24}                 -- and cost of a usual day
  local BRAND = 55                                -- three shops with a name this good
  M.PRICES, M.GRADES = PRICES, GRADES
  function M.goods(s) return GOODS[s.grade or 2] * (s.tight and 1.1 or 1) end      -- tight: after a bad week the supplier wants more
  function M.use(s) return (s.price or 2) == 1 and 1.25 or (s.price or 2) == 3 and 0.7 or 1 end
  local function branded()
    if not E.brand() or #shops < 3 then return false end
    for _, s in ipairs(shops) do if (s.good or 50) < BRAND - 10 then return false end end
    return true
  end
  M.branded = branded
  function M.factor(s)                            -- 1 for a shop where nothing was decided
    local good, place, f = s.good or 50, s.place or 50, 1
    if (s.price or 2) == 1 then f = 0.8 * (1.32 - 0.14 * good / 100)
    elseif s.price == 3 then f = 1.35 * (0.30 + 0.45 * good / 100 + 0.35 * place / 100) end
    f = f * (0.8 + good / 250) * ((s.grade or 2) == 2 and 1 or s.grade == 1 and 0.92 or 1.08)
    if s.staff then f = f * SKILL[s.staff.skill] end
    if s.rival then f = f * 0.8 end
    if s.slump then f = f * s.slump.f end
    if s.hand == S.day() then f = f * 1.1 end     -- a friend behind the counter, today only
    if E.L then f = f * E.L.factor(s) end
    if E.F then f = f * E.F.factor(s) end
    if E.T then f = f * E.T.factor(s) end      -- what the town meeting decided about closing time
    if branded() then f = f * 1.1 end
    return f
  end
  -- a friend stands behind the counter for a day (Friends): the shop without staff that brings the most
  vh.on("shop_help", function(_, v)
    if type(v) ~= "table" or v.id == nil or #shops == 0 then return end
    local best
    for _, s in ipairs(shops) do
      if not s.staff and s.hand ~= S.day() and (not best or aDay(s) > aDay(best)) then best = s end
    end
    if best then best.hand = S.day() save() end
    vh.emit("shop_helped", {id = v.id, ok = best ~= nil, place = best and best.name, why = not best and "every shop has somebody behind the counter" or nil})
  end)
  vh.on("area_name", function(_, v)               -- the name of these streets, for a shop you stand near
    local i, d = E.nearest()
    if i and d < 150 and type(v) == "table" and v.known ~= false and tonumber(v.value) then shops[i].place = clamp(math.floor(v.value), 0, 100) end
  end)

  -- ---------------------------------------------------------------- staff
  local FIRST = {"Rosa", "Dwayne", "Mei", "Tariq", "Ivy", "Luis", "Nadia", "Cole", "Yvonne", "Omar", "Petra", "Jamal", "Celia", "Hank", "Noor"}
  local ABLE = {"has to learn it", "knows the work", "is one of the best"}
  local TRUST = {{75, "Six years at the last place, and they are sorry to lose them."}, {50, "Changes the job now and then."}, {0, "Left the last place without a reference."}}
  local function word(honest) for _, t in ipairs(TRUST) do if honest >= t[1] then return t[2] end end end
  M.word, M.ABLE, M.SKILL, M.aDay = word, ABLE, SKILL, aDay
  local function dice(seed)                       -- the same three people all day long
    local v = seed % 2147483647
    return function(a, b) v = (v * 48271 + 11) % 2147483647; return a + v % (b - a + 1) end
  end
  function M.candidates(s)
    local at = 1
    for i, x in ipairs(shops) do if x == s then at = i end end
    local roll, list, used = dice(S.day() * 31 + at * 977 + (s.asked or 0) * 7), {}, {}
    for _ = 1, 3 do roll(1, 9) end
    for i = 1, 3 do
      local name
      repeat name = FIRST[roll(1, #FIRST)] until not used[name]
      used[name] = true
      local skill, honest = roll(1, 3), roll(15, 95)
      list[i] = {name = name, skill = skill, honest = honest, wage = math.max(10, math.floor(aDay(s) * WAGE[skill] * (honest < 50 and 0.85 or 1)))}
    end
    return list
  end
  function M.hire(s, i, wage)                     -- wage: what was agreed in the talk
    local c = M.candidates(s)[i]
    if not c then return end
    if s.staff then return say(s.staff.name .. " works at " .. s.name .. " already") end
    c.wage = wage or c.wage
    s.staff, s.taken, s.short, s.unpaid = c, 0, 0, 0
    save()
    say(c.name .. " starts at " .. s.name .. " today, " .. money(c.wage) .. " a day out of the till")
    M.build()
  end
  function M.dismiss(s, quiet)
    if not s.staff then return say(s.name .. " has no staff") end
    if not quiet then say(s.staff.name .. " packs up and goes") end
    s.staff, s.short, s.asked, s.trouble = nil, 0, (s.asked or 0) + 1, nil
    save()
    M.build()
  end
  function M.aWord(s)                             -- about the till
    local w = s.staff
    if not w then return say(s.name .. " has no staff") end
    if w.warned then return say("you have had that talk with " .. w.name) end
    w.warned = true
    if w.honest < 50 and math.random() < 0.35 then say(w.name .. " takes the coat and goes without a word"); s.staff = nil; save(); return M.build() end
    if w.honest < 75 then w.honest = w.honest + 25; say(w.name .. " looks at the floor. It won't happen again, they say")
    else s.good = clamp((s.good or 50) - 3, 0, 100); say(w.name .. " is hurt. Every dollar was in there") end
    save()
  end
  function M.sold(s, sum)                         -- an open hour brought SUM: what of it reaches the till
    if E.F then E.F.takes(s, sum) end
    local w = s.staff
    if not w or w.ill then return sum end
    s.taken = (s.taken or 0) + sum
    if w.honest < 75 and math.random() < (100 - w.honest) / 100 * 0.3 then
      local gone = math.floor(sum * 0.5)
      s.short, w.got = (s.short or 0) + gone, (w.got or 0) + gone
      return sum - gone
    end
    return sum
  end

  -- ---------------------------------------------------------------- an event a day
  -- cost: of what a usual day brings. The first answer costs, the second is a risk. No answer until the next one is the second.
  local function fine(s, sum, what)
    sum = S.cost(sum)
    if s.till >= sum and not E.selling(s) then s.till = s.till - sum; expense(s, sum, what, true); return "out of the till" end
    E.bill({from = "Trade office", what = what .. ", " .. s.name, amount = math.floor(sum), kind = "fine", t = S.minute()})
    return "as a bill"
  end
  local function good(s, by) s.good = clamp((s.good or 50) + by, 0, 100) end
  -- Pays SUM for the shop: out of the till, or out of your wallet. Answers nil, or why not.
  local function pays(s, sum, what)
    if sum < 1 then return end
    if s.till >= sum and not E.selling(s) then s.till = s.till - sum; expense(s, sum, what, true) return end
    local ok, why = vh.cash_take(math.min(20000, sum), "Costs of " .. s.name)
    if not ok then return tostring(why) end
    expense(s, math.min(20000, sum), what)
  end
  M.fine, M.better, M.pays, M.money = fine, good, pays, money
  local EVENTS = {
    {id = "inspection", text = "The health office looks at %s today", a = "Have it cleaned first", cost = 0.15, b = "Let them come as it is",
      yes = function(s) good(s, 6) s.clean = S.day() return "not a crumb to be found. A good mark" end,
      no = function(s) if (s.grade or 2) == 1 or math.random() < 0.4 then local sum = aDay(s) * 0.5; return "dirty shelves. " .. money(S.cost(sum)) .. " fine, " .. fine(s, sum, "health office") end good(s, 3) return "they found nothing" end},
    {id = "late", text = "The delivery for %s does not come today", a = "Buy next door, dearer", cost = 0.35, b = "Sell what is left",
      yes = function(s) s.stock = math.max(s.stock, 0.6) return "the shelves are filled, nobody noticed" end,
      no = function(s) s.stock = s.stock * 0.6; good(s, -4) return "half of what people want is not there" end},
    {id = "regular", text = "An old customer of %s is short of money this week", a = "Put it on the slate", cost = 0.06, b = "Cash only",
      yes = function(s) good(s, 8); if math.random() < 0.7 then s.owed = {sum = math.floor(aDay(s) * 0.09), hours = 24} end return "word gets around that you are all right" end,
      no = function(s) good(s, -3) return "they buy elsewhere now" end},
    {id = "pipe", text = "A pipe has burst at %s", a = "Get a plumber now", cost = 0.25, b = "Put a bucket under it",
      yes = function() return "dry again within the hour" end,
      no = function(s) s.stock = s.stock * 0.7; if math.random() < 0.5 then local sum = aDay(s) * 0.5; return "the ceiling came down. " .. money(S.cost(sum)) .. ", " .. fine(s, sum, "repairs") end return "some goods are wet, but it holds" end},
    {id = "review", text = "Somebody writes that %s is the worst place in town", a = "Invite them once more", cost = 0.08, b = "Take no notice",
      yes = function(s) good(s, 10) return "they take it back, in public" end,
      no = function(s) good(s, -8) return "people read such things" end},
    {id = "road", text = "The city digs up the street in front of %s", a = "Put up signs and lamps", cost = 0.20, b = "Sit it out",
      yes = function(s) s.slump = {f = 0.9, days = 4} return "people find their way around the hole" end,
      no = function(s) s.slump = {f = 0.6, days = 4} return "for four days hardly anybody walks past" end},
    {id = "rival", rivals = true, text = "Somebody opens the same kind of shop beside %s", a = "Hand out leaflets", cost = 0.30, b = "Wait and see",
      yes = function(s) good(s, 4) s.rival = nil return "your customers stay with you" end,
      no = function(s) s.rival = 3 return "a fifth of them go over there for the next three days" end},
    {id = "gang", rivals = true, text = "Two men want money so that nothing happens to %s", a = "Pay them", cost = 0.40, b = "Show them the door",
      yes = function(s) s.safe = 7 return "they will be back in a week, and until then nobody touches the shop" end,
      no = function(s)
        S.deed("refused_protection", {points = 2, seen = "witness", who = "Two men"})
        if math.random() < 0.5 then local sum = aDay(s) * 0.4; s.stock = s.stock * 0.6; return "at night a window breaks. " .. money(S.cost(sum)) .. ", " .. fine(s, sum, "a new window") end
        return "they leave. This time"
      end},
  }
  local EV = {}
  for _, e in ipairs(EVENTS) do EV[e.id] = e end
  M.EVENTS, M.EV = EVENTS, EV
  function M.event(s) return s.ev and EV[s.ev] end
  function M.price(s) local e = M.event(s); return e and math.max(1, S.cost(aDay(s) * e.cost)) or 0 end
  function M.answer(s, first)
    local e = M.event(s)
    if not e then return say("nothing is open at " .. s.name) end
    if first then
      local why = pays(s, M.price(s), e.a:lower())
      if why then return say("not paid: " .. why) end
    end
    s.ev = nil
    say(s.name .. ": " .. (first and e.yes or e.no)(s))
    log("event %s at %s, answer %s", e.id, s.name, first and "a" or "b")
    save()
    M.build()
  end
  function M.happens(s, e)
    s.ev = e.id
    local text = string.format(e.text, s.name)
    say(text .. ". Answer in Contacts or on the page")
    vh.emit("mail", {from = "business", sender = s.name, subject = text, text = "You can say: \"" .. e.a .. "\", for " .. money(M.price(s)) .. ", or \"" .. e.b .. "\". Without an answer it is the second one tomorrow.", app = "phone.contacts"})
    save()
    M.build()
  end
  local function newEvent()
    for _, s in ipairs(shops) do if s.ev then M.answer(s, false) end end
    if not E.cfg().daily or #shops == 0 or math.random() >= 0.6 then return end
    local list, s = {}, pick(shops)
    for _, e in ipairs(EVENTS) do
      if (not e.rivals or E.cfg().rivals) and not (e.id == "gang" and (s.safe or (s.place or 50) >= 60)) and not (e.id == "rival" and s.rival) and not (e.id == "road" and s.slump) then list[#list + 1] = e end
    end
    M.happens(s, pick(list))
  end
  -- An hour of the clock: after the shops have earned.
  function M.hour(hour)
    for _, s in ipairs(shops) do
      if s.owed then
        s.owed.hours = s.owed.hours - 1
        if s.owed.hours < 1 then s.till = math.min(E.holds(s), s.till + s.owed.sum); say(s.name .. ": the old customer has paid the slate, " .. money(s.owed.sum)); s.owed = nil end
      end
      if s.back then                              -- the police have what the robber took, thanks to your photo
        s.back.hours = s.back.hours - 1
        if s.back.hours < 1 then s.till = math.min(E.holds(s), s.till + s.back.sum); say("the police bring back " .. money(s.back.sum) .. " to " .. s.name .. (s.back.who and ". " .. s.back.who .. " had it at home" or ", thanks to your photo")); s.back = nil end
      end
      if hour == (BY[s.kind].to + 23) % 24 then   -- the last open hour is over: the day is counted
        local w = s.staff
        if w then
          if w.nopay then s.unpaid = 0            -- ill, and it was agreed that the wage rests
          elseif s.till >= w.wage then s.till, s.unpaid = s.till - w.wage, 0; expense(s, w.wage, "wages of " .. w.name, true)
          else
            s.unpaid = (s.unpaid or 0) + 1
            if s.unpaid >= 2 then say(w.name .. " was not paid for two days and stays at home"); s.staff = nil; M.build() else say(w.name .. "'s wage was not in the till of " .. s.name) end
          end
          if (s.short or 0) >= math.max(5, (s.taken or 0) * 0.04) then say("the till of " .. s.name .. " is " .. money(s.short) .. " short tonight") end
          s.taken, s.short = 0, 0
        end
        local aim = ({35, 50, 70})[s.grade or 2] + ({8, 0, -8})[s.price or 2] + (s.staff and (s.staff.skill - 1) * 8 or 0)
        s.good = math.floor((s.good or 50) + (aim - (s.good or 50)) * 0.2 + 0.5)
        if s.rival then s.rival = s.rival > 1 and s.rival - 1 or nil end
        if s.slump then s.slump.days = s.slump.days - 1; if s.slump.days < 1 then s.slump = nil; say("the street in front of " .. s.name .. " is open again") end end
        if s.safe then s.safe = s.safe > 1 and s.safe - 1 or nil end
      end
    end
    if hour == 10 then newEvent() end
  end

  -- ---------------------------------------------------------------- a brand
  function M.brandWhy()
    if #shops < 3 then return "three shops first" end
    for _, s in ipairs(shops) do if (s.good or 50) < BRAND then return s.name .. " needs a better name" end end
  end
  function M.setBrand()
    local why = M.brandWhy()
    if why then return say("no brand yet, " .. why) end
    vh.ask_text("Your brand", E.brand() or "", function(t)
      if not t or t == "" then return end
      E.setBrand(t:sub(1, 24))
      say("all three stand under one name now: " .. t:sub(1, 24) .. ". A tenth more income, as long as they keep their name")
      S.news("Three shops in town carry the same name now: " .. t:sub(1, 24), {kind = "city", big = true})
    end)
  end

  -- ---------------------------------------------------------------- people in the shop
  local keeper, guests, coming, nextGuest = nil, {}, false, 0      -- keeper: {shop, q}
  local serving
  local ANY_LOOK = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_x_aa_genpop_casual_mixed_mid_00"}      -- when nobody walks by whose look would fit
  local function face() return S.passer(110) or pick(ANY_LOOK) end
  local function ready() return E.cfg().people and S.free() and vh.has("spawn_ped") end
  local function keeperTalk(s, q)
    local i, options = E.nearest(), {}
    if not i or shops[i] ~= s then return end
    if E.A and E.A.keeper(s, q) then return end
    if E.F and E.F.keeper(s, q) then return end   -- something on their mind comes first
    local function add(id, text, right, why) options[#options + 1] = {id = id, text = text, right = right, why = why} end
    add("till", "Hand me the till", money(s.till), s.till < 1 and "It is empty" or nil)
    if s.till > 5000 then add("bank", "Take the till to the bank", money(s.till)) end
    add("serve", "I'll serve for a while", nil, M.serveWhy(s))
    add("how", "How is it going?")
    if not s.staff and E.F then add("work", "Has anybody asked for work?") end
    add("bye", "Carry on")
    vh.talk{ped = q.ped, name = s.staff and s.staff.name or "Behind the counter", seconds = 30, text = s.ev and string.format(M.event(s).text, s.name) .. "." or "Boss. What can I do for you?", options = options, on_answer = function(id)
      if id == "till" then E.collect()
      elseif id == "bank" then M.toBank(s)
      elseif id == "serve" then M.serve(s)
      elseif id == "work" then M.interview(s, 1 + S.hour() % 3)
      elseif id == "how" then
        local g = s.good or 50
        vh.talk{ped = q.ped, name = s.staff and s.staff.name or "Behind the counter", seconds = 12, options = {}, text =
          (g >= 65 and "People come from the other end of town." or g >= 45 and "It goes as it goes." or "To be honest, they talk badly about us.") .. (s.stock < 0.25 and " And we are running out of goods." or "")
          .. (s.staff and s.staff.honest < 50 and not s.staff.warned and " The till? What about the till?" or "") .. (E.F and E.F.word(s) or "")}
      end
    end}
  end
  local function hire()                           -- from a timer: the keeper comes when nobody looks
    local i, d = E.nearest()
    local s = i and shops[i]
    if not s or keeper or d > 70 or not ready() or S.room() == 0 or not E.open(BY[s.kind], S.hour()) then return end
    local at = {x = s.x, y = s.y, z = s.z}
    if d < 8 or S.seen(at) and d < 45 then return end
    local who = s.staff and not s.staff.ill and s.staff or s
    local look = who.look or face()
    local q, why = S.person{model = look, at = at, heading = 0, pose = s.kind == "bar" and "glass" or s.kind == "wash" and "wipe" or "counter", name = who == s.staff and s.staff.name or "Behind the counter", text = "Talk", radius = 3,
      on_use = function(q) keeperTalk(s, q) end, gone = function() keeper = nil end}
    log("keeper at %s: %s", s.name, q and "there" or why)
    if q then
      who.look = S.keep(q.ped)
      keeper = {shop = s, q = q}
      save()
    end
  end
  local function guest()
    local s = keeper and keeper.shop
    if not s or #guests >= 2 or S.room() < 2 or not ready() then return end      -- one place stays free for other mods
    local a, r = math.random() * 2 * math.pi, 2.2 + math.random() * 1.5
    local at = {x = s.x + math.cos(a) * r, y = s.y + math.sin(a) * r, z = s.z}
    if S.seen(at) then return end
    local who = E.F and E.F.visitor(s) or {}      -- a regular, a complaint, somebody who asks for work; or just a customer
    local q = S.person{model = who.look or face(), at = at, heading = a + math.pi / 2, pose = who.pose or pick({"browse", "window", "wait", "phone"}), name = who.name or "Customer", text = who.text, on_use = who.on_use, radius = 3, stay = 60000 + math.random(40000), gone = function(_, q)
      for i = #guests, 1, -1 do if guests[i] == q then table.remove(guests, i) end end
      if who.gone then who.gone() end
    end}
    if q and who.came then who.came(q) end
    if q then guests[#guests + 1] = q end
  end
  M.keeper, M.guests = function() return keeper end, guests

  -- ---------------------------------------------------------------- serving yourself: six customers, about three minutes
  -- {what they say, what fits, two that do not}
  local ANY = {
    {"Can you change a hundred for me?", "Hold the note against the light first", "Here you are", "I have no change, ever"},
    {"I was here first. That man pushed in.", "You are next, and he is after you", "Sort it out outside", "Then whoever pays more"},
    {"I bought this yesterday and it is broken.", "Show me, I'll give you a new one", "Yesterday is yesterday", "You broke it yourself"},
    {"You gave me ten dollars too much.", "Thank you, that is honest", "Quiet, keep it", "I never make mistakes"},
  }
  local ORDERS = {
    food = {{"Something hot, but without meat.", "Corn on the cob", "Hot dog", "Iced tea"}, {"I have two minutes until my bus.", "A sandwich to go", "The slow-cooked ribs", "Take a seat, I'll bring the card"}, {"My boy can't have nuts.", "Fruit salad", "Peanut cake", "It says nothing on the pack"}},
    kiosk = {{"What did the city do to itself last night?", "The morning paper", "A crossword", "A road map"}, {"My phone is dying.", "A charging cable", "A lighter", "A postcard"}, {"Something for a headache, without a pharmacy.", "Water, and the way to the pharmacy", "Coffee, extra strong", "A loud magazine"}},
    wash = {{"I was on the beach with it.", "The underbody wash, against the salt", "Just the windows", "Wax on top of the sand"}, {"The paint is new.", "By hand, with a soft cloth", "The hard brushes", "Twice through the machine"}, {"My dog was in the back.", "Vacuum and fresh air", "Polish the rims", "A scented tree on top"}},
    bar = {{"I am driving tonight.", "Something without alcohol", "A double", "One goes, doesn't it"}, {"I waited all day for a quiet corner.", "The table at the back", "Right beside the speaker", "Karaoke starts now"}, {"Same as always.", "The one you made last time", "The dearest one", "Who are you again?"}},
    club = {{"I am on the list. Look again.", "One moment, I ask inside", "Everybody says that", "Fifty dollars and you are"}, {"My coat is worth more than this place.", "It goes to the cloakroom, here is your number", "Throw it over the rail", "Then keep it on"}, {"My friend feels ill.", "Water, and a chair outside", "One more song", "Not in here"}},
  }
  M.ORDERS, M.ANY = ORDERS, ANY
  local function endServe(why, spared)            -- spared: something came in between, or there was nothing left to sell
    local v = serving
    if not v then return end
    serving = nil
    if v.panel then vh.note_close(v.panel) end
    vh.task_line("business")
    v.s.served = S.minute()
    local sum = v.n > 0 and S.wage(230 * v.right / 6) or 0
    if v.right > 0 then
      if not (spared and v.right < 4) then good(v.s, v.right - 3) end
      local ok = sum < 1 or vh.cash_add(math.min(5000, sum), "Tips, " .. v.s.name) or vh.bank_add(math.min(5000, sum), "Tips, " .. v.s.name)
      if ok then income(v.s, sum, "wage", "tips behind the counter, " .. v.s.name) else v.takings, sum = v.takings + sum, 0 end      -- neither the wallet nor the account takes them: into the till
      v.s.till = math.min(E.holds(v.s), v.s.till + v.takings)
      say(string.format("%d of %d customers got what they wanted. %s of tips for you, %s in the till", v.right, v.n, money(sum), money(v.takings)))
    else say(why or "nobody was served") end
    vh.emit("job_over", {from = "business", id = "serve", title = "Behind the counter", pay = v.right > 0 and sum or 0, good = v.right >= 4, stars = clamp(v.right - 1, 0, 5), minutes = (vh.ticks() - v.since) / 60000, why = spared and v.right < 4 and "cut short" or nil})
    log("served %d of %d, %d dollars", v.right, v.n, sum)
    save()
  end
  function M.serveWhy(s)
    if serving then return "You are at it" end
    if not E.open(BY[s.kind], S.hour()) then return "It is closed" end
    if s.stock <= 0 then return "There are no goods" end
    if s.served and S.minute() - s.served < 360 and S.minute() >= s.served then return "Once in six hours of the clock" end
    if not S.free() then return vh.has("mission") and vh.mission() ~= false and "Not during a mission" or (tonumber(vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me())) or 0) > 0 and "Not while the police are after you" or "Not now" end
  end
  local function nextCustomer()
    local v = serving
    if not v then return end
    if v.n >= 6 then return endServe() end
    if v.s.stock <= 0 then return endServe("the shelves are empty", true) end
    v.n = v.n + 1
    local o = v.list[v.n]
    local order = {2, 3, 4}
    for i = 3, 2, -1 do local j = math.random(i); order[i], order[j] = order[j], order[i] end
    local options = {}
    for i, k in ipairs(order) do options[i] = {id = k == 2 and "right" or "wrong" .. k, text = o[k]} end
    local g = guests[(v.n - 1) % 2 + 1]
    v.panel = vh.talk{ped = g and g.ped or nil, name = "Customer " .. v.n .. " of 6", seconds = 20, text = o[1], options = options, on_answer = function(id)
      if serving ~= v then return end
      v.panel = nil
      if id then v.takings = v.takings + math.floor(BY[v.s.kind].hour * 0.4 * times(v.s) * (id == "right" and 1 or 0.4)); v.s.stock = math.max(0, v.s.stock - 0.25 / BY[v.s.kind].lasts) end
      if id == "right" then v.right = v.right + 1 end
      v.next = vh.ticks() + 6000
    end}
    if not v.panel then return endServe("not now", true) end
  end
  function M.serve(s)
    local why = M.serveWhy(s)
    if why then return say(why:sub(1, 1):lower() .. why:sub(2)) end
    local i, d = E.nearest()
    if not i or shops[i] ~= s or d > 12 then return say("stand at " .. s.name .. " first") end
    local list = {}
    for _, o in ipairs(ORDERS[s.kind]) do list[#list + 1] = o end
    for _, o in ipairs(ANY) do list[#list + 1] = o end
    for k = #list, 2, -1 do local j = math.random(k); list[k], list[j] = list[j], list[k] end
    serving = {s = s, n = 0, right = 0, takings = 0, list = list, since = vh.ticks(), next = vh.ticks() + 1500}
    say("you are behind the counter. Six customers, each wants something that fits")
  end
  M.serving, M.endServe = function() return serving end, endServe

  -- ---------------------------------------------------------------- robbers as people
  local robber                                    -- {q, asked}: of the robbery that runs
  local function robberTalk(h)
    local s, q = h.shop, robber.q
    robber.asked = true
    local third = math.max(1, math.floor(h.sum / 3))
    local id = vh.talk{ped = q.ped, name = "Robber", seconds = 15, text = "Stay where you are! Only the till, and nobody gets hurt.", options = {
      {id = "stop", text = "Put it down. Now"}, {id = "pay", text = "Take a part of it and go", right = money(third)}, {id = "photo", text = "Take a photo of them"}, {id = "run", text = "Let them run", right = money(h.sum)}},
      on_answer = function(id, why)
        if not robber or robber.q ~= q or E.heist() ~= h then return end
        robber = nil                              -- settled here: they leave as it was agreed
        if id == "pay" then return E.robbed(third, "they took " .. money(third) .. " and left. Nobody was hurt", "paid"), S.leave(q, "paid") end
        if id == "stop" then
          if math.random() < (s.camera and 0.8 or 0.65) then return E.saved("they dropped the bag and ran. The till is safe"), S.leave(q, "stopped", "flee") end
          return E.robbed(h.sum, "they grabbed the till and ran, " .. money(h.sum) .. " are gone", "lost"), S.leave(q, "ran", "flee")
        end
        if id == "photo" then
          s.back = {sum = h.sum, hours = 20}
          S.deed("witness", {points = 2, seen = "nobody", who = "Robber"})
          S.news("A shop was robbed. The owner has a photo of the face", {kind = "crime"})
          return E.robbed(h.sum, "you have the face. The police look for them, the money should come back tomorrow", "photo"), S.leave(q, "photo", "flee")
        end
        E.robbed(h.sum, money(h.sum) .. " are gone, and nobody was hurt", "ran")
        S.leave(q, why or "ran", "flee")
      end}
    if not id then E.saved("the robbers saw you coming and ran. The till is safe"); S.leave(q, "saw you", "flee") end
  end
  -- Every second of a robbery, D metres from it: true when somebody is there to be talked to, so the plain rule waits.
  function M.robbery(h, d)
    if not robber and not h.nobody and d < 90 and d > 30 and ready() and S.room() > 0 then
      h.nobody = true                             -- one try
      vh.after(0, function()
        if E.heist() ~= h or robber or S.seen(h.shop) and d < 45 then return end
        local q, why = S.person{model = face(), at = {x = h.shop.x + 1.2, y = h.shop.y, z = h.shop.z}, heading = 0, pose = "guard", name = "Robber", gone = function() robber = nil end}
        log("robber at %s: %s", h.shop.name, q and "there" or why)
        if q then robber = {q = q} end
      end)
    end
    if not robber then return false end
    if not S.alive(robber.q.ped) then robber = nil return false end
    if d < 7 and not robber.asked then robberTalk(h) end
    return d < E.CLOSE
  end
  function M.heistOver() if robber then local q = robber.q; robber = nil; S.leave(q, "over", "flee") end end

  -- ---------------------------------------------------------------- goods that come with a van
  local vans = {}
  function M.delivered(s)                         -- the shelves are full in any case; whoever stands near sees who brought it
    local p = S.me()
    if not p or S.far(S.pos(p), s) > 150 or not S.free() or not E.cfg().people then return end
    local id = "business:" .. S.minute()
    vans[id] = true
    vh.emit("service_ask", {id = id, from = "business", kind = "delivery", at = {x = s.x, y = s.y, z = s.z}, text = "Goods for " .. s.name})
  end
  vh.on("service_state", function(_, v)
    if type(v) ~= "table" or not vans[v.id] then return end
    if v.state == "here" then local id = v.id; vh.after(20000, function() vh.emit("service_done", {id = id}) end)
    elseif v.state == "gone" or v.state == "none" then vans[v.id] = nil end
  end)

  -- ---------------------------------------------------------------- the till into the account
  function M.toBank(s)
    if s.till < 1 then return say("the till of " .. s.name .. " is empty") end
    local sum = math.min(2000000, s.till)
    local why = P.into(sum, {kind = "till", shop = s.name, id = s.id, account = true, text = "Till of " .. s.name})
    if why then return say("not paid in. " .. why) end
    s.till, s.full, s.earned = s.till - sum, nil, (s.earned or 0) + sum
    E.stats().earned = E.stats().earned + sum      -- the income is told when the account shows it (DONE.till in main.lua)
    say(money(sum) .. " from " .. s.name .. " are on the way into your account")
    save()
  end

  -- ---------------------------------------------------------------- for Work: two jobs in your own shop
  vh.on("job_ask", function()
    local i, d = E.nearest()
    local s = i and shops[i]
    if not s then return end
    local function offer(id, title, pay, minutes, why) vh.emit("job_offer", {from = "business", id = id, title = title, pay = math.floor(pay), minutes = minutes, place = S.area(s), at = {x = s.x, y = s.y, z = s.z}, ok = why == nil, why = why}) end
    offer("serve", "Behind the counter: " .. s.name, S.wage(230), 3, M.serveWhy(s) or d > 12 and "Stand at your shop first" or nil)
    if s.stock < 0.7 then offer("fetch", "Fetch goods for " .. s.name, E.goods(s) * (1 - s.stock) * 0.5, 10, E.run() and "You are fetching goods already" or s.order and "They are on their way" or nil) end
  end)
  vh.on("job_take", function(_, v)
    if type(v) ~= "table" or v.from ~= "business" then return end
    local i = E.nearest()
    if not i then return end
    if v.id == "serve" then M.serve(shops[i]) elseif v.id == "fetch" then E.fetch(i) end
  end)

  -- ---------------------------------------------------------------- the second page
  local page, at = vh.page("Prices and staff"), 1
  function M.build()
    page:clear()
    at = clamp(at, 1, math.max(1, #shops))
    local s = shops[at]
    if not s then
      page:section("Prices and staff")
      page:info("Open a shop first.")
      return
    end
    local names = {}
    for i, x in ipairs(shops) do names[i] = x.name end
    page:section("Which one")
    page:choice("Shop", names, at, function(i) at = i; M.build() end)
    page:status("Its good name", function() return string.format("%d of 100%s", s.good or 50, s.rival and ", a rival next door" or "") end)
    page:help("Good goods, fair prices and able staff lift it, day by day. It brings customers, and dear prices need it.")
    page:status("Income now", function() return math.floor(M.factor(s) * 100 + 0.5) .. " % of the usual" end)
    page:choice("Prices", PRICES, s.price or 2, function(i) s.price = i; save() end)
    page:help("Cheap: a quarter more customers for less each, the goods go faster. Dear: only where the name of the shop and the streets are good.")
    page:choice("Quality of the goods", GRADES, s.grade or 2, function(i) s.grade = i; save() end)
    page:help("Simple goods cost a third less, good ones half as much again. It is the name of the shop that follows.")
    page:action("Take the till to the bank", function()
      local i, d = E.nearest()
      if i and d < E.CLOSE and shops[i] == s then M.toBank(s) else say("stand at " .. s.name .. " first") end
    end)
    page:help("On the spot, in one sum, straight into the account.")
    page:section("Staff")
    if s.staff then
      page:info(s.staff.name .. " " .. ABLE[s.staff.skill] .. ". " .. money(s.staff.wage) .. " a day, out of the till." .. (s.staff.ill and " Ill at the moment." or ""))
      if E.F then E.F.rows(page, s) end
      page:action("Have a word about the till", function() M.aWord(s) end)
      page:action("Let them go", function() M.dismiss(s) end)
    else
      page:info("Nobody works here but you. Three people have asked today:")
      for i, c in ipairs(M.candidates(s)) do
        page:action(string.format("Take on %s (%s a day)", c.name, money(c.wage)), function() if E.F and E.cfg().people then M.interview(s, i) else M.hire(s, i) end end)
        page:help(c.name .. " " .. ABLE[c.skill] .. ". " .. word(c.honest))
      end
    end
    page:section("Today")
    local e = M.event(s)
    if e then
      page:info(string.format(e.text, s.name) .. ".")
      page:action(e.a .. " (" .. money(M.price(s)) .. ")", function() M.answer(s, true) end)
      page:action(e.b, function() M.answer(s, false) end)
    else page:info("Nothing out of the ordinary.") end
    if E.F then E.F.fussRows(page, s) end
    if E.L then E.L.rows(page, s) end
    page:action("Serve customers yourself", function() M.serve(s) end)
    page:help("On the spot, once in six hours of the clock: six customers in about three minutes. Give each what fits, that brings tips and a better name.")
    page:section("A brand of your own")
    page:status("Brand", function() return E.brand() and E.brand() .. (branded() and "" or ", asleep") or M.brandWhy() or "ready for a name" end)
    page:action("Give all three one name", M.setBrand)
    page:help("From three shops with a good name each. A tenth more income as long as they keep it.")
  end

  -- ---------------------------------------------------------------- once a second
  function M.tick(now)
    P.tick(now)
    local i, d = E.nearest()
    if keeper then
      local s = keeper.shop
      local still = false
      for _, x in ipairs(shops) do still = still or x == s end
      if not still or not E.cfg().people or E.heist() and E.heist().shop == s or not E.open(BY[s.kind], S.hour()) then S.leave(keeper.q, "closed")
      elseif now >= nextGuest then nextGuest = now + 25000; vh.after(0, guest) end
    elseif i and d < 70 and not coming and ready() then
      coming = true
      vh.after(1500, function() hire(); coming = false end)
    end
    local v = serving
    if v then
      if not i or shops[i] ~= v.s or d > 15 then return endServe("you left the counter") end
      if not S.free() then return endServe("another time", true) end
      vh.task_line("business", {left = "Behind the counter", mid = v.panel and "Customer " .. v.n .. " of 6" or "Next, please", right = v.right .. " happy", progress = v.n / 6})
      if v.next and now >= v.next then v.next = nil; nextCustomer() end
    end
  end
  function M.stop()
    if serving then serving = nil; vh.task_line("business") end
    M.heistOver()
    S.clear("stopped")
  end
  vh.on("player_spawned", function()              -- another body: nobody stands behind the counter any more, and no tips go into the other one's pocket
    if serving then if serving.panel then vh.note_close(serving.panel) end vh.task_line("business") end
    keeper, robber, serving = nil, nil, nil
    for i = #guests, 1, -1 do guests[i] = nil end
  end)
  return M
end
