-- The wallet: an app with cards. The identity card, the passport and the licences are this part's own (papers.lua has their states); the bank card, the insurance, the car's papers, the
-- health card and season tickets come from whoever answers "docs_ask" (Economy, Injuries, Hospital, City services ...), at most half a
-- minute old. The office on the cards is made up, and the name on them is one you typed or picked.

return function(vh, S, H)
  local W = {}
  local school, CLASSES, ORDER, ROAD, PRICE = H.school, H.CLASSES, H.ORDER, H.ROAD, H.PRICE
  local OFFICE = "Motor vehicle office"
  local P = H.papers
  local NAMES = {"Alex Rivera", "Sam Delgado", "Robin Hale", "Kit Moreno", "Jo Castell", "Max Linden", "Ray Ocampo", "Dana Whitlock"}
  local days, start = H.days, H.start
  local function add(p, ...) for _, it in ipairs({...}) do p[#p + 1] = it end return p end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function section(t) return {kind = "section", text = t} end
  local function money(sum) return "$" .. S.cost(sum) end
  local function go(path) if vh.has("phone_open") then vh.phone_open("wallet", path) end end

  -- ---------------------------------------------------------------- what the others have about you
  local papers, asked = {}, -1e9                  -- from -> {at, list}
  vh.on("docs", function(_, v)
    if type(v) == "table" and type(v.from) == "string" and v.from ~= "licence" and type(v.list) == "table" then
      papers[v.from:sub(1, 40)] = {at = vh.ticks(), list = v.list}
      if v.from == "city-services" then P.town(v.list) end
    end
  end)
  local function fetch() if vh.ticks() - asked >= 10000 then asked = vh.ticks(); vh.emit("docs_ask", {}) end end
  local function word(v) return type(v) == "string" and v ~= "" and v or type(v) == "number" and tostring(v) or nil end
  local SLOTS = {
    {id = "insurance", name = "Insurance", none = "No contract. Economy has car and health insurance in the Bank app.", fits = function(d) return d.group == "Insurance" end},
    {id = "bank", name = "Bank card", none = "No account to show. It comes with Economy.", fits = function(d) return d.id == "account" end},
    {id = "health", name = "Health card", none = "Nothing about your health. It comes with Injuries or Hospital.", fits = function(d) return d.group == "Health" end},
    {id = "tickets", name = "Season tickets", none = "No ticket at the moment. City services sells passes for the bus.", fits = function(d) return d.group == "Tickets" or tostring(d.id):find("ticket", 1, true) ~= nil or tostring(d.id):find("pass", 1, true) ~= nil end},
  }
  local function docs(fits)                       -- {{from, doc}, ...}, in the order of their names
    local out = {}
    for from, g in pairs(papers) do
      if vh.ticks() - g.at > 30000 then papers[from] = nil
      else for _, d in ipairs(g.list) do if type(d) == "table" and word(d.id) and word(d.name) and type(d.items) == "table" and fits(d, from) then out[#out + 1] = {from, d} end end end
    end
    table.sort(out, function(a, b) return tostring(a[2].name) < tostring(b[2].name) end)
    return out
  end
  W.docs = docs
  local HUNT = function(d) return d.id == "hunting" end
  local SHOWN = {card = true, text = true, head = true, bar = true, row = true}
  local function pages(p, list)                   -- the papers as their owners write them, without their buttons: those are in Documents
    for _, x in ipairs(list) do
      for _, it in ipairs(x[2].items) do
        if type(it) == "string" then it = {kind = "text", text = it} end
        if #p < 60 and type(it) == "table" and SHOWN[it.kind or "row"] and it.act == nil then
          local fields
          if type(it.fields) == "table" then
            fields = {}
            for i, f in ipairs(it.fields) do if i <= 8 and type(f) == "table" then fields[#fields + 1] = {tostring(f[1]), tostring(f[2])} end end
          end
          p[#p + 1] = {kind = it.kind, text = word(it.text), sub = word(it.sub), right = word(it.right), tone = word(it.tone), value = tonumber(it.value), fields = fields}
        end
      end
      local path = "d:" .. x[1] .. "|" .. tostring(x[2].id)
      add(p, {text = "Open in Documents", tone = "quiet", on = function() if not (vh.has("phone_open") and vh.phone_open("phone.docs", path)) then vh.notify("Wallet: Documents comes with the part Phone apps") end end})
    end
    return p
  end
  local function carPapers()                      -- of the car you sit in: the papers, or nil and whether you sit in one
    local p = S.me()
    local v = p and S.car(p)
    if not v then return nil, false end
    local id = string.format("car:%X", vh.model_key(v) or 0)
    local list = docs(function(d) return d.id == id end)
    return list[1] and list or nil, true
  end

  -- ---------------------------------------------------------------- our own cards
  local number = P.number
  local function own(k)                           -- a licence of the driving school as P.state wants it
    local my = H.my()
    local l, held = my.lic[k], H.heldFor(k)
    if not my.mode or not l and not my.fake[k] then return nil end
    if not l then return {forged = true} end
    return {left = l.left, hold = held > 0 and held or ROAD[k] and my.course == 0 and 1 or nil}
  end
  local function road()                           -- the card for everything on the road: what it is good for, and the one that speaks for it
    local my = H.my()
    local k = my.lic.car and "car" or my.lic.bike and "bike" or my.lic.heavy and "heavy" or my.fake.car and "car"
    local c = k and own(k)
    if c then c.card, c.blocked = my.card, my.blocked end
    return c, k
  end
  local function stateOf(k) local s, w, tone = P.state(own(k)) if k == "gun" and H.status(k) == "expired" then s, w, tone = P.state({left = 0}) end return w, tone, s end
  W.word = stateOf
  local function licenceCard()                    -- the front of the card, as an officer sees it, and its back
    local my, letters, last = H.my(), {}, nil
    local c, first = road()
    if not c then return nil end
    for _, k in ipairs({"car", "bike", "heavy"}) do
      local l = my.lic[k]
      if l then letters[#letters + 1] = CLASSES[k].letter; if l.left and (not last or l.left < last.left) then last = l end end
    end
    if not letters[1] then letters[1] = "D" end
    if last and c.left then c.left = math.min(c.left, math.max(1, last.left)) end      -- another class runs out first: the card says so, but one of them still counts
    local l, _, w, tone = my.lic[first] or {}, P.state(c)
    local front = {kind = "card", paper = true, face = true, text = "Driving licence", sub = H.holder(), right = w, tone = tone, fields = {{"Born", P.date(P.own().born)}, {"Number", number("D")}, {"Address", P.address()}, {"State", "Leonida"},
      {"Issued by", OFFICE}, {"Issued on", P.date(S.day() - math.max(0, my.days - (tonumber(l.since) or my.days)))}, {"Valid until", last and P.till(last.left) or "never"}, {"Signature", P.sign()}}}
    local back = {kind = "card", paper = true, text = "Driving licence, back", right = string.format("%d of %d", my.points, H.limit()), tone = my.points >= H.limit() - 3 and "warn" or nil, fields = {{"Classes", table.concat(letters, " ")},
      {"Points", string.format("%d of %d", my.points, H.limit())}, {"Probation", my.probation > 0 and "still " .. days(my.probation) or "none"}}}
    return front, back
  end
  local function classCard(k)
    local my, l = H.my(), CLASSES[k]
    local c, mine = own(k), my.lic[k]
    local w, tone, s = stateOf(k)
    local soon = k == "gun" and my.mode and my.gunDays > 0
    local off = k == "gun" and s == "withdrawn"
    local fields = {{"Number", s == "none" and "-" or number(l.letter)}, {"Allows", l.allows}, {"Issued by", OFFICE}, {"Issued on", c and mine and P.date(S.day() - math.max(0, my.days - (tonumber(mine.since) or my.days))) or "-"}, {"Valid until", c and mine and P.till(mine.left) or "-"}}
    if off then fields[5], fields[6] = {"Valid again", "in " .. days(H.heldFor(k))}, {"Reason", (H.permit().why or "-"):sub(1, 40)} end
    return {kind = "card", paper = true, text = l.name, sub = H.holder(), right = soon and "being checked" or off and "withdrawn, " .. days(H.heldFor(k)) or w, tone = soon and "warn" or tone, fields = fields}, H.status(k)
  end
  local function show(kind)                       -- held out: whoever wants to see it hears it (a traffic stop)
    local my = H.my()
    local forged = my.fake[kind] == true
    vh.emit("paper_shown", {from = "licence", kind = kind, state = forged and "valid" or H.status(kind), forged = forged, card = my.blocked and "lost" or my.card, name = H.holder(), points = my.points})
    vh.notify(my.blocked and "Wallet: your papers are blocked. You need new ones" or kind == "car" and (my.card == "lost" and "Wallet: there is no card to show, only the entry on your phone" or "You hold out your driving licence") or "You hold out your gun permit")
  end
  W.show = show

  function W.notes()                              -- what runs out or is missing: {text, tone, path}
    local my, out = H.my(), {}
    if not my then return out end
    local function say(t, tone, path) out[#out + 1] = {t, tone, path} end
    local line, tone = H.theft.note()
    if line then say(line, tone, "theft") end
    P.notes(say)
    if not my.mode then return out end
    if H.heldFor("car") > 0 then say("Driving licence: withdrawn for " .. days(H.heldFor("car")), "bad", "points")
    elseif my.course == 0 then say("Not valid until you take the course", "bad", "points")
    elseif my.course then say("Driving course: " .. days(my.course) .. " left", "warn", "points") end
    if my.card == "lost" then say("Your licence card is lost", "warn", "lic") end
    if H.status("gun") == "suspended" then say("Gun permit: withdrawn for " .. days(H.heldFor("gun")), "bad", "class:gun") end
    for _, k in ipairs(ORDER) do
      local l = my.lic[k]
      if l and l.left and l.left < 1 then say(CLASSES[k].name .. ": run out", "bad", "class:" .. k)
      elseif l and l.left and l.left <= 3 then say(CLASSES[k].name .. ": " .. days(l.left) .. " left", "warn", "class:" .. k) end
    end
    return out
  end
  local shownBadge = -1
  function W.badge()
    if not vh.has("phone_badge") then return end
    local c = #W.notes()
    if c ~= shownBadge then shownBadge = c; vh.phone_badge("wallet", c) end
  end

  -- ---------------------------------------------------------------- pages
  local function home(p)
    local my = H.my()
    for _, x in ipairs(W.notes()) do add(p, {text = x[1], tone = x[2], open = x[3]}) end
    if not my.mode then
      add(p, text("Do you have a driving licence, or do you want to earn it? Without one you can still drive, only the police see it differently."),
        {kind = "button", text = "I have one already", on = function() H.choose("have") end}, {kind = "button", text = "I want to earn it", on = function() H.choose("earn") end})
    end
    add(p, (P.card("id")), {text = "About your identity card", sub = "Name, address, a new card", open = "id"}, {text = "Citizen file", sub = "All about you on one page, and what is open to you now", open = "file"})
    if my.mode then
      local card = licenceCard()
      if card then add(p, card, {text = "About your licence", sub = "Classes, points, probation", open = "lic"}) else add(p, {text = "Driving licence", sub = "Theory, lessons, a test drive", right = "none", tone = "quiet", open = "school"}) end
      add(p, section("Permits"))
      for _, k in ipairs({"gun", "boat", "pilot"}) do local c = classCard(k); add(p, {text = c.text, right = c.right, tone = c.tone, open = "class:" .. k}) end
    end
    for _, k in ipairs({"passport", "fishing"}) do local _, w, tone = P.state(P.of(k)); add(p, {text = P.KIND[k].name, right = w, tone = tone, open = k}) end
    local hunt = docs(HUNT)[1]
    add(p, {text = "Hunting licence", right = hunt and word(hunt[2].sub) or "none", tone = hunt and hunt[2].tone or "quiet", open = "hunting"})
    local own, inCar = carPapers()
    add(p, section("Papers and cards"), {text = "Papers of this car", right = own and "in order" or inCar and "none" or "no car", tone = own and "good" or inCar and "warn" or "quiet", open = "car"})
    for _, s in ipairs(SLOTS) do local c = #docs(s.fits); add(p, {text = s.name, right = c > 0 and tostring(c) or "none", tone = c == 0 and "quiet" or nil, open = "slot:" .. s.id}) end
    if licenceCard() and my.mode then add(p, {kind = "button", text = "Show your driving licence", on = function() show("car") end}) end
    return add(p, section("Driving school"), {text = "Theory, lessons and tests", open = "school"}, {text = "The learner's book", sub = "The rules, and what they cost", open = "book"})
  end
  local PAGES = {}
  function PAGES.id()
    local p = {title = "Identity card"}
    P.rows("id", p)
    if H.portrait.can() then
      add(p, section("The picture on the card"), text("A placeholder until there is a better way. It is taken where you stand, only when you ask for it, and stays on this PC."),
        {kind = "button", text = "Take a picture", sub = "Stand still, with a little room before and behind you", why = H.portrait.whyNot(), on = H.portrait.take})
      if H.portrait.there() then add(p, {text = "Delete the picture", sub = "The card shows a sign again", tone = "quiet", confirm = "Delete the picture on your identity card?", on = H.portrait.delete}) end
    end
    add(p, {text = "Date of birth", sub = "Another one", right = P.date(P.own().born), on = P.another}, section("The name on your papers"), text("Choose the name on your papers, or type one of your own. It stays in this mod."))
    if vh.has("phone_call") then add(p, {kind = "input", text = "The name on your papers", sub = "A name of your own", value = H.my().name or "", max = 28, on = H.rename})      -- written in the phone
    else add(p, {kind = "button", text = "Type a name", on = function() vh.ask_text("The name on your papers", H.my().name or "", H.rename) end}) end
    for _, name in ipairs(NAMES) do add(p, {text = name, tone = H.my().name == name and "good" or nil, on = function() H.rename(name) end}) end
    if H.my().name then add(p, {text = "The first name only", tone = "quiet", on = function() H.rename("") end}) end
    return p
  end
  function PAGES.passport() local p = {title = "Passport"} P.rows("passport", p) return p end
  function PAGES.fishing() local p = {title = "Fishing licence"} P.rows("fishing", p) return p end
  function PAGES.hunting()
    local p, list = {title = "Hunting licence"}, docs(HUNT)
    if #list > 0 then return pages(p, list) end
    return add(p, text("You have none. It is class J of the gun permits. Without the part Gun permits the rangers of Outdoors give a course for it."))
  end
  function PAGES.file()
    H.citizen.ask()
    local p = {title = "Citizen file"}
    add(p, table.unpack(H.citizen.items()))
    return add(p, text("Only what the other parts say stands here. What is not switched on is left out.", "quiet"),
      {text = "Open the register", tone = "quiet", on = function() local r = H.citizen.said("register") if not (r and r.from and vh.has("phone_open") and vh.phone_open("phone.docs", "d:" .. tostring(r.from) .. "|register")) then vh.notify("Wallet: the register comes with Police Supremacy or Record and court") end end})
  end
  local function renewRow(k)
    local l = H.my().lic[k]
    if not l or not l.left then return nil end
    return {kind = "button", text = "Renew it", right = money(PRICE.renew), why = l.left > 5 and "Not before the last five days" or nil, confirm = "Renew it for " .. money(PRICE.renew) .. "? There is no test.", on = function() H.renew(k) end}
  end
  function PAGES.lic()
    local my, card, back = H.my(), licenceCard()
    local p = {title = "Driving licence"}
    if not my.mode or not card then return add(p, text("You have no driving licence."), {text = "Driving school", open = "school"}) end
    add(p, card, back)
    if my.fake.car and not my.lic.car then add(p, text("This card is forged. It looks like a real one, but one officer in four looks closely: then it is gone, costs $500 and goes on your record.", "warn")) end
    if my.card == "lost" then
      add(p, text("The card is lost, the licence is not. Order a new one: you get a provisional paper at once, the card comes in three days."),
        {kind = "button", text = "Order a new card", right = money(PRICE.card), confirm = "Order a new card for " .. money(PRICE.card) .. "?", on = H.newCard})
    elseif my.card == "paper" then add(p, text("Until your card is there, the provisional paper counts. The card comes in " .. days(my.paper) .. ".")) end
    for _, k in ipairs({"car", "bike", "heavy"}) do if my.lic[k] then add(p, {text = CLASSES[k].name, sub = CLASSES[k].allows, right = (stateOf(k)), tone = select(2, stateOf(k)), open = "class:" .. k}) end end
    add(p, {text = "Points and courses", right = string.format("%d of %d", my.points, H.limit()), tone = my.points >= H.limit() - 3 and "warn" or nil, open = "points"},
      {kind = "button", text = "Show your driving licence", on = function() show("car") end})
    if my.card == "here" and my.lic.car then add(p, {text = "I have lost my card", tone = "quiet", confirm = "Report the card as lost? You need a new one then.", on = function() H.loseCard("reported") end}) end
    return p
  end
  function PAGES.theft() return H.theft.page() end
  function PAGES.points()
    local my = H.my()
    local p = {title = "Points", {kind = "bar", text = "Points", right = string.format("%d of %d", my.points, H.limit()), value = math.min(1, my.points / H.limit()), tone = my.points >= H.limit() - 3 and "bad" or my.points > 0 and "warn" or "good"}}
    if H.heldFor("car") > 0 then add(p, text("Your licence is withdrawn for " .. days(H.heldFor("car")) .. ". After that you start at zero points.", "bad")) end
    if my.course then add(p, text(my.course > 0 and "The court wants you to take a driving course. You have " .. days(my.course) .. "." or "Your licence does not count until you have taken the driving course.", my.course > 0 and "warn" or "bad")) end
    local why = H.courseWhy()
    return add(p, text("At 12 points the licence is gone for 7 days, on probation at 6. One point goes every 7 days without a new one."),
      {kind = "button", text = my.courseOpen and "Go on with the driving course" or "Take the driving course", right = not my.courseOpen and (H.courseFree() and "free" or money(PRICE.course)) or nil, why = why, on = function() if start(H.course()) then go("quiz") end end,
       confirm = not H.courseFree() and "Take the course for " .. money(PRICE.course) .. "? It ends with five questions." or nil},
      text("Four points less, and a withdrawal gets three days shorter. Once every 14 days. Read up in the book first, if you like."), {text = "The learner's book", open = "book"})
  end
  function PAGES.school()
    local p, r, my = {title = "Driving school"}, school.run(), H.my()
    if not my.mode then return add(p, text("First choose in the wallet whether you have a licence or want to earn it.")) end
    if r then add(p, text(r.kind == "test" and (r.class == "pilot" and "Your flight test is running. The line" or "Your test drive is running. The line at the top says what to do.") or "Your lesson is running. The line at the top says what to do."), {kind = "button", danger = true, text = "Stop it", confirm = "Stop it now?", on = school.stop}) end
    local z = school.quiz()
    if z and z.kind ~= "practice" then add(p, {text = "Go on with the questions", tone = "warn", open = "quiz"}) end
    if my.mode == "earn" and not my.lic.car then add(p, text("First the theory: ten questions, eight have to be right. Then the test drive in a car of your own choice. Lessons are there if you want them.")) end
    for _, k in ipairs({"car", "bike", "heavy", "boat", "pilot"}) do
      local s = H.status(k)
      add(p, {text = CLASSES[k].name, sub = s == "none" and k == "pilot" and (my.theory[k] and "Theory passed, the flight test is next" or "Theory and a flight test") or s == "none" and ROAD[k] and (my.theory[k] and "Theory passed, the test drive is next" or "Theory and a test drive") or s == "none" and "A test drive" or nil, right = (stateOf(k)), tone = select(2, stateOf(k)), open = "class:" .. k})
    end
    if my.sheet then add(p, {text = "The last sheet", right = my.sheet.ok and "passed" or my.sheet.broken and "broken off" or my.sheet.kind == "lesson" and "a lesson" or "failed", open = "sheet"}) end
    return add(p, {text = "The learner's book", open = "book"}, {text = "Practise with single questions", open = "practice"})
  end
  local function classPage(k)
    local my = H.my()
    local card, s = classCard(k)
    local p = {title = CLASSES[k].name, card}
    if not my.mode then return add(p, text("First choose in the wallet whether you have a licence or want to earn it.")) end
    if my.fake[k] and not my.lic[k] then add(p, text("This card is forged. It looks like a real one, but one officer in four looks closely: then it is gone, costs $500 and goes on your record.", "warn")) end
    if k == "gun" and H.heldFor(k) > 0 then
      add(p, text((s == "suspended" and "Withdrawn for " or "Nobody gives you one for ") .. days(H.heldFor(k)) .. ". Reason: " .. (H.permit().why or "-") .. ".", "bad"))
      if s == "suspended" then add(p, text("After that it is valid again by itself, without a new application.")) end
    elseif H.heldFor(k) > 0 then add(p, text("Withdrawn for " .. days(H.heldFor(k)) .. ".", "bad")) end
    local renew = renewRow(k)
    if renew then add(p, renew) end
    if k == "gun" then
      if s == "valid" then return add(p, {kind = "button", text = "Show your gun permit", on = function() show("gun") end}) end
      if s == "suspended" then return p end
      if my.gunDays > 0 and H.checkWaits() then add(p, text("The check waits as long as something speaks against you: " .. H.checkWaits() .. ". The fee is not lost.", "warn")) end
      return add(p, text("Whoever carries a weapon needs it. Your past is checked, that takes until tomorrow."),
        {kind = "button", text = "Apply for it", right = money(PRICE.gun), why = H.gunWhy(), confirm = "Apply for the permit for " .. money(PRICE.gun) .. "?", on = H.applyGun})
    end
    if s == "valid" and my.lic[k] then return p end
    if my.lic[k] then return p end                 -- run out or suspended: no test helps, only renewing or waiting
    if H.THEORY[k] then
      add(p, my.theory[k] and {text = "Theory", right = "passed", tone = "good"} or {kind = "button", text = "Take the theory test", right = my.sat[k] and "paid" or money(PRICE.theory), why = school.theoryWhy(k), confirm = not my.sat[k] and "Take it for " .. money(PRICE.theory) .. "? Ten questions, eight have to be right." or nil,
        on = function() if start(school.theory(k)) then go("quiz") end end})
    end
    add(p, {kind = "button", text = k == "pilot" and "Take the flight test" or "Take the test drive", right = my.credit[k] and "free" or money(PRICE[k]), why = school.why(k, "test"), confirm = (k == "pilot" and "Begin the flight test" or "Begin the test drive") .. (my.credit[k] and "" or " for " .. money(PRICE[k])) .. "? Put the phone away then.", on = function() start(school.start(k, "test")) end},
      k == "pilot" and text("Sit in a plane or a helicopter, on the ground or on the water. You take off, climb, hold your height, turn round and land where you began.") or nil)
    if k == "pilot" then add(p, {text = "Practise with single questions", open = "practice:pilot"}) end
    add(p, section("Lessons"))
    for _, id in ipairs(school.PLAN[k]) do
      add(p, {text = school.TASKS[id].name, sub = my.lessons[k .. "." .. id] and "You can do this one" or nil, right = my.credit.lesson and "free" or money(PRICE.lesson), why = school.why(k, "lesson"), confirm = "Take this lesson" .. (my.credit.lesson and "" or " for " .. money(PRICE.lesson)) .. "?", on = function() start(school.start(k, "lesson", id)) end})
    end
    return p
  end
  local function answers(p, e, z)                 -- the question and what can be answered
    add(p, text(e.q.q))
    for i, a in ipairs(e.order) do
      local given = e.given ~= nil
      add(p, {text = e.q[1][a], tone = given and (a == 1 and "good" or a == e.given and "bad" or "quiet") or nil, right = given and (a == 1 and "correct" or a == e.given and "yours") or nil, on = not given and function() school.pick(i) end or nil})
    end
    if e.given and z.kind == "practice" then add(p, text(e.q.why)) end
    return p
  end
  function PAGES.quiz()
    local z, r = school.quiz(), school.result()
    if z and z.kind ~= "practice" then
      local p = {title = z.kind == "course" and "Driving course" or "Theory test", {kind = "bar", text = string.format("Question %d of %d", z.at, #z.list), value = (z.at - 1) / #z.list}}
      answers(p, z.list[z.at], z)
      return add(p, {text = "Break it off", tone = "quiet", confirm = "Break it off? The answers so far are lost.", on = school.quit})
    end
    if not r then return {title = "Theory test", text("No questions are open."), {text = "Driving school", open = "school"}} end
    local p = {title = r.kind == "course" and "Driving course" or "Theory test", {kind = "head", text = r.ok and "Passed" or "Not passed", right = string.format("%d of %d", r.right, r.total), tone = r.ok and "good" or "bad", sub = r.ok and (r.kind == "course" and "Your points are down" or r.class == "pilot" and "Now for the flight test" or "Now for the test drive") or "Read up and try again"}}
    if #r.wrong > 0 then add(p, section("What would have been right")) end
    for _, w in ipairs(r.wrong) do add(p, text(w.q, "quiet"), {text = w.answer, tone = "good"}, text(w.why)) end
    return add(p, {text = "Driving school", open = "school"}, {text = "The learner's book", open = "book"})
  end
  function PAGES.practice(class)
    local z = school.quiz()
    if z and z.kind == "practice" and z.class ~= class then school.quit(); z = nil end
    if not z then school.practice(class); z = school.quiz() end
    if z.kind ~= "practice" then return {title = "Practise", text("First finish the questions that are open."), {text = "Go on with the questions", open = "quiz"}} end
    local p = answers({title = "Practise"}, z.list[1], z)
    if z.list[1].given then add(p, {kind = "button", text = "Another question", on = function() school.quit(); school.practice(class) end}) end
    return p
  end
  function PAGES.sheet()
    local s = H.my().sheet
    if not s then return {title = "The sheet", text("No lesson and no test yet.")} end
    return W.sheet({title = "The sheet"}, s)
  end
  function W.sheet(p, s)
    add(p, {kind = "head", text = CLASSES[s.class].name, right = s.ok and (s.kind == "test" and "passed" or "done") or s.broken and "broken off" or "failed", tone = s.ok and "good" or s.broken and "warn" or "bad", sub = s.kind == "test" and "Test drive" or "Lesson"})
    if not s.ok and s.why then add(p, {text = "Why", sub = s.why}) end
    for _, t in ipairs(s.tasks or {}) do add(p, {text = t[1], right = t[2] and "done" or "missed", tone = t[2] and "good" or "bad"}) end
    if #(s.wrong or {}) > 0 then add(p, section("Mistakes")) end
    for _, w in ipairs(s.wrong or {}) do add(p, {text = w, tone = "warn"}) end
    if s.ok and #(s.wrong or {}) == 0 then add(p, text("Not a single mistake.")) end
    return add(p, {text = "Driven", right = school.metres(s.metres or 0), tone = "quiet"}, {text = "Time", right = string.format("%d:%02d min", (s.seconds or 0) // 60, (s.seconds or 0) % 60), tone = "quiet"})
  end
  function PAGES.book()
    local p = {title = "The learner's book"}
    for _, c in ipairs(school.book) do add(p, {text = c.title, sub = c.sub, open = "book:" .. c.id}) end
    return add(p, {kind = "button", text = "Practise with single questions", on = function() go("practice") end})
  end
  local function chapter(id)
    for i, c in ipairs(school.book) do
      if c.id == id then
        local p = {title = c.title}
        for _, t in ipairs(c) do add(p, text(t)) end
        if id == "costs" then
          for _, r in ipairs(H.COSTS) do add(p, {text = r[1], right = "$" .. r[2], sub = r[3] == 1 and "1 point" or r[3] > 0 and r[3] .. " points" or "no points"}) end
        end
        local after = school.book[i + 1]
        if after then add(p, {text = after.title, sub = "The next chapter", open = "book:" .. after.id}) end
        return p
      end
    end
  end
  function PAGES.car()
    local p = {title = "Papers of this car"}
    local list, sits = carPapers()
    if list then return pages(p, list) end
    if not sits then return add(p, text("Sit in a car, then its papers are here.")) end
    return add(p, text(H.economy() and "This car is not in your name. The police write a fine for it." or "Cars get their papers from Economy. Without it nobody asks for them."),
      H.economy() and {kind = "button", text = "Register the car", on = function() if not (vh.has("phone_open") and vh.phone_open("economy.papers", "cars")) then vh.notify("Wallet: the car office is on Economy's page") end end} or nil)
  end
  local function slot(id)
    for _, s in ipairs(SLOTS) do
      if s.id == id then
        local p, list = {title = s.name}, docs(s.fits)
        if #list == 0 then return add(p, text(s.none)) end
        return pages(p, list)
      end
    end
  end
  function W.view(path)
    if not H.my() then return {title = "My wallet", text("One moment ...")} end
    fetch()
    if PAGES[path] then return PAGES[path]() end
    local what, id = path:match("^(%a+):(%w+)$")
    return what == "class" and CLASSES[id] and classPage(id) or what == "practice" and id == "pilot" and PAGES.practice(id) or what == "book" and chapter(id) or what == "slot" and slot(id) or home({title = "My wallet"})
  end
  function W.app(on)
    if not vh.has("phone_app") then return end
    if on then vh.phone_app{id = "wallet", name = "My wallet", icon = "card", colour = 0x2B6E73, view = W.view}; shownBadge = -1
    else vh.phone_remove("wallet") end
  end

  -- ---------------------------------------------------------------- Documents, Browser and Contacts (Phone apps)
  local function stripped(p)                      -- a page of the wallet as a document: without what only the app can do
    local out = {}
    for _, it in ipairs(p) do if not it.on and not it.open then out[#out + 1] = it end end
    return out
  end
  vh.on("docs_ask", function()
    local my, list = H.my(), {}
    if not my then return end
    for _, k in ipairs(P.ORDER) do
      local c = P.card(k)
      if c then list[#list + 1] = {id = k, group = "ID and licences", name = c.text, sub = c.right, tone = c.tone, items = {c}, app = "licence.wallet", path = k} end
    end
    if my.mode then
      local card, back = licenceCard()
      if card then list[#list + 1] = {id = "licence", group = "ID and licences", name = "Driving licence", sub = card.right, tone = card.tone, items = {card, back}, app = "licence.wallet", path = "lic"} end
      for _, k in ipairs({"gun", "boat", "pilot"}) do
        if my.lic[k] or my.fake[k] then local c = classCard(k); list[#list + 1] = {id = k, group = "ID and licences", name = c.text, sub = c.right, tone = c.tone, items = {c}, app = "licence.wallet", path = "class:" .. k} end
      end
      if my.sheet then list[#list + 1] = {id = "sheet", group = "ID and licences", name = "Sheet of your last drive", sub = my.sheet.kind == "test" and "Test drive" or "Lesson", items = stripped(W.sheet({}, my.sheet)), app = "licence.wallet", path = "sheet"} end
    end
    H.citizen.ask()
    list[#list + 1] = {id = "file", group = "ID and licences", name = "Citizen file", sub = "All about you on one page", tone = "good", items = H.citizen.items(), app = "licence.wallet", path = "file"}
    vh.emit("docs", {from = "licence", list = list})
  end)
  vh.on("web_ask", function()
    vh.emit("web_site", {from = "licence", id = "school", name = "Driving school", about = "Theory, lessons and tests", items = {
      text("Learn it properly: ten questions, lessons as you like and a test drive in your own car."), {text = "To the driving school", act = "school"}, {text = "The learner's book", sub = "The rules, and what they cost", act = "book"}, {text = "Your wallet", act = "home"}}})
  end)
  vh.on("web_do", function(_, v) if type(v) == "table" and v.from == "licence" then go(v.act == "home" and "" or tostring(v.act)) end end)
  vh.on("contacts_ask", function()
    vh.emit("contacts", {from = "licence", list = {{id = "school", name = "Driving school", sub = "Theory, lessons and tests", acts = {{act = "school", text = "Open the driving school"}}}}})
  end)
  vh.on("contact_call", function(_, v) if type(v) == "table" and v.from == "licence" then go("school") end end)
  -- The counter of a driving school (Shops and counters, "counter_ask"): theory and the course are done there, the road begins at the wheel.
  vh.on("counter_ask", function(_, v)
    if type(v) ~= "table" or v.kind ~= "school" then return end
    local my, items = H.my(), {}
    if not my then return end
    if not my.mode then items[1] = text("First choose in the wallet whether you have a licence or want to earn it.")
    else
      local z = school.quiz()
      if z and z.kind ~= "practice" then items[1] = {kind = "button", text = "Go on with the questions", act = "go", leave = true} end
      items[#items + 1] = section("Theory")
      for _, k in ipairs({"car", "bike", "heavy", "boat", "pilot"}) do
        if H.THEORY[k] then
          local done = my.theory[k] or H.status(k) == "valid"
          items[#items + 1] = done and {text = CLASSES[k].name, right = my.lic[k] and "you have it" or "passed", tone = "good"} or {kind = "button", text = CLASSES[k].name, sub = "Ten questions, eight have to be right", right = my.sat[k] and "paid" or money(PRICE.theory), why = school.theoryWhy(k), act = "theory:" .. k, leave = true}
        end
      end
      items[#items + 1] = {kind = "button", text = "Driving course", sub = "Five questions, it takes four points away", right = H.courseFree() and "free" or money(PRICE.course), why = H.courseWhy(), act = "course", leave = true}
      items[#items + 1] = text("Lessons and the test drive begin at the wheel: sit in your car and take them on the page of the licence.")
    end
    vh.emit("counter", {from = "licence", kind = "school", name = "Driving school", items = items})
  end)
  vh.on("counter_do", function(_, v)
    if type(v) ~= "table" or v.from ~= "licence" then return end
    local act, k = tostring(v.act):match("^(%l+):?(%l*)$")
    if act == "go" then school.ask() elseif act == "course" then if start(H.course()) then school.ask() end
    elseif act == "theory" and H.THEORY[k] and start(school.theory(k)) then school.ask() end
  end)
  return W
end
