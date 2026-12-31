-- City services, the town hall and whoever sits at a counter. Loaded by main.lua before counter.lua.
--   matters        every part tells what it needs an office for ("office_ask", "office_case", "office_case_drop"). The clerk goes through it with
--                  you, the part decides ("office_do") and answers with what the clerk says ("office_said")
--   clerks         each office has three with a name and a temper; they remember you, per person. A friendly word helps now ("kind"), and who
--                  knows you calls you sooner
--   our own        your address, a week pass for residents, a camping permit ("city_permit"), an objection to a bill of the city
--   post.lua       the letters of all parts, registered ones too; desk.lua: a new name, a stall, the register; meeting.lua: the town meeting
-- The same on the phone, dearer: the City app, Offices, Town hall. Kept for each character.

return function(vh, H)
  local n, S, ID = H.n, H.S, H.ID
  local T = {}
  local function log(...) H.log(string.format(...)) end
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local WEEK, WEEK_PHONE, CAMP, CAMP_PHONE, ADDRESS_PHONE = 25, 32, 30, 45, 12      -- dollars
  local PASS_DAYS, CAMP_DAYS, OBJECT_DAYS = 7, 3, 3
  T.WEEK, T.CAMP = WEEK, CAMP
  local NAMES = {                                -- made up; temper: how much a friendly word does
    town = {{"Ms Ortega", "patient"}, {"Mr Bellamy", "strict"}, {"Ms Tran", "talkative"}},
    tax = {{"Mr Pruitt", "strict"}, {"Ms Adeyemi", "patient"}, {"Mr Lindqvist", "tired"}},
    court = {{"Ms Calloway", "patient"}, {"Mr Ferris", "strict"}, {"Ms Boudreau", "tired"}},
    post = {{"Mr Okafor", "talkative"}, {"Ms Lindgren", "patient"}, {"Mr Santos", "tired"}},
    police = {{"Sergeant Moss", "strict"}, {"Officer Reyes", "patient"}, {"Officer Doyle", "talkative"}},
  }
  local GREET = {patient = "Good day. Take your time.", strict = "Next. Do you have your papers with you?", talkative = "Hello! What a day. What brings you here?", tired = "Yes? What is it?"}
  local THANKS = {patient = "How kind of you.", strict = "Well. Then let us see what can be done.", talkative = "You are the first one today who asks!", tired = "Oh. Thank you. That helps, really."}
  local OF = {hall = {town = true, licence = true}, tax = {tax = true}, police = {police = true}, court = {court = true}, post = {post = true}}      -- which matters each counter takes
  local ROOM = {hall = "town", tax = "tax", police = "police", court = "court", post = "post"}

  -- ---------------------------------------------------------------- per character
  local all = vh.store.get("town", {})
  if type(all) ~= "table" then all = {} end
  local function save() vh.store.set("town", all) end
  T.save = save
  function T.reload()                             -- another save: what stands in the store counts
    local now = vh.store.get("town", {})
    if type(now) == "table" and now ~= all then for k in pairs(all) do all[k] = nil end for k, v in pairs(now) do all[k] = v end end
    T.post.forget()
    T.meeting.reload()
    T.meeting.stop()
    T.tell()
  end
  function T.key() local ped = H.me() local key = ped and vh.model_key(ped) return key and string.format("%X", math.type(key) == "integer" and key or 0) or nil end
  function T.my()
    local key = T.key()
    if not key then return end
    local my = type(all[key]) == "table" and all[key] or {}
    all[key] = my
    my.clerks = type(my.clerks) == "table" and my.clerks or {}
    my.decisions = type(my.decisions) == "table" and my.decisions or {}
    return my
  end
  local function clean(my)                       -- a clock set back, or an older save: nothing holds longer than it was bought for
    local today = S.day()
    if my.week and (my.week < today or my.week > today + PASS_DAYS) then my.week = nil end
    if my.camp and (my.camp < today or my.camp > today + CAMP_DAYS) then my.camp = nil end
    for i = #my.decisions, 1, -1 do local d = my.decisions[i]; if type(d) ~= "table" or math.abs(today - whole(d.day)) > OBJECT_DAYS then table.remove(my.decisions, i) end end
    return my
  end
  function T.hasPass() local my = T.my(); return my ~= nil and clean(my).week ~= nil end
  function T.mayCamp() local my = T.my(); return my ~= nil and clean(my).camp ~= nil end

  -- ---------------------------------------------------------------- clerks
  function T.clerk(o)                            -- who is there today: {name, temper, known}
    local list = NAMES[ROOM[o.id]]
    if not list then return end
    local c = list[(S.day() + #o.id) % #list + 1]
    local my = T.my()
    return {name = c[1], temper = c[2], known = my and whole(my.clerks[c[1]]) or 0}
  end
  function T.greet(c)
    if c.known >= 3 then return "Ah, it is you again. What can I do for you?" end
    if c.known <= -2 then return "You again. Make it short." end
    return GREET[c.temper] .. " What can I do for you?"
  end
  local function like(c, by)
    local my = T.my()
    if not my then return end
    c.known = math.max(-5, math.min(5, whole(my.clerks[c.name]) + by))
    my.clerks[c.name] = c.known
    save()
  end
  function T.friendly(c)                         -- once a visit
    c.kind = true
    like(c, 1)
    return THANKS[c.temper]
  end
  function T.numbers(c) return c.known >= 3 and 1 or c.known <= -2 and 3 or nil end      -- how many are before you; nil: as it comes
  function T.annoy(c) like(c, -1) end            -- a number taken, and gone

  -- ---------------------------------------------------------------- what the parts need an office for
  local cases, askedAt = {}, -1e9                -- key -> {from, id, office, title, text, acts, due, at}
  vh.on("office_case", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or v.id == nil or type(v.title) ~= "string" or type(v.acts) ~= "table" then return end
    local acts = {}
    for _, a in ipairs(v.acts) do
      if #acts < 4 and type(a) == "table" and type(a.act) == "string" and type(a.text) == "string" then
        acts[#acts + 1] = {act = a.act, text = a.text:sub(1, 80), right = a.right and tostring(a.right):sub(1, 40) or nil, why = type(a.why) == "string" and a.why ~= "" and a.why or nil, danger = a.danger == true or nil}
      end
    end
    if #acts == 0 then return end
    cases[v.from .. "|" .. tostring(v.id)] = {from = v.from, id = v.id, office = v.office, title = v.title:sub(1, 80), text = type(v.text) == "string" and v.text:sub(1, 400) or v.title, acts = acts, due = tonumber(v.due), low = v.low == true, at = vh.ticks()}
  end)
  vh.on("office_case_drop", function(_, v) if type(v) == "table" and v.id ~= nil then cases[tostring(v.from) .. "|" .. tostring(v.id)] = nil end end)
  function T.ask()                               -- a part that was switched off does not answer: its matters go
    if vh.ticks() - askedAt < 3000 then return end
    for k, c in pairs(cases) do if c.at < askedAt then cases[k] = nil end end
    askedAt = vh.ticks()
    vh.emit("office_ask", {})
  end
  local function there(id) for _, o in ipairs(H.OFFICES) do if o.id == id then return H.office(o.words) ~= nil end end end
  function T.taxOffice() return there("tax") end
  function T.matters(o)                          -- of this counter, the most urgent first
    local list, takes = {}, OF[o.id] or {}
    local here = {}                               -- the map knows no such office: they sit in the town hall
    if o.id == "hall" then for _, id in ipairs({"tax", "court", "post"}) do here[id] = not there(id) end end
    for _, c in pairs(cases) do if takes[c.office] or here[c.office] or o.id == "court" and c.from == "economy" and c.id == "parts" then list[#list + 1] = c end end      -- fines in instalments: the court office does that, too
    table.sort(list, function(a, b)
      if (a.due or math.huge) ~= (b.due or math.huge) then return (a.due or math.huge) < (b.due or math.huge) end
      if a.low ~= b.low then return b.low end      -- what nobody waits for comes last
      return a.title < b.title
    end)
    return list
  end
  function T.due(c)
    if not c.due then return end
    local d = c.due - S.day()
    return d < 0 and "late" or d == 0 and "today" or d == 1 and "until tomorrow" or d < 30 and "in " .. d .. " days" or nil
  end
  local waits                                    -- {key, answer}
  function T.go(c, act, clerk, answer)           -- answer(text, ok, more); more: the part asks on by itself
    local w = {from = c.from, id = c.id, answer = answer}
    waits = w
    vh.emit("office_do", {from = c.from, id = c.id, act = act, clerk = clerk.name, kind = clerk.kind == true or clerk.known >= 3})
    vh.after(1200, function() if waits == w then waits = nil; answer("I cannot find that just now. Please come back later.", false) end end)
  end
  vh.on("office_said", function(_, v)
    local w = waits
    if not w or type(v) ~= "table" or v.from ~= w.from or v.id ~= w.id then return end
    waits = nil
    w.answer(type(v.text) == "string" and v.text ~= "" and v.text:sub(1, 400) or "That is done.", v.ok == true, v.more == true)
  end)

  -- ---------------------------------------------------------------- our own matters
  local homes = {}                               -- names of the homes you own (event "places" of Home and sleep)
  vh.on("places", function(_, v)
    if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
    homes = {}
    for _, h in ipairs(v.list) do if type(h) == "table" and type(h.name) == "string" and not h.name:find("^For sale") and #homes < 3 then homes[#homes + 1] = h.name:sub(1, 60) end end
  end)
  local FLAT = "a rented flat"
  function T.moved(my)                           -- the address is a home you do not own any more; homes empty: Home is off or says none
    if not my.address or my.address == FLAT or #homes == 0 then return false end
    for _, h in ipairs(homes) do if h == my.address then return false end end
    return true
  end
  local function pay(sum, what)                  -- why not, or nil
    if sum < 1 then return end
    local ok, no = vh.cash_take(sum)
    if not ok then return tostring(no) end
    vh.emit("expense", {from = ID, what = what, sum = sum, kind = "law", t = S.minute()})
  end
  T.pay = pay
  local function whyPass(my) return my.week and "You have one" or not my.address and "First register your address" or T.moved(my) and "Your address is not right any more" or nil end
  function T.decided(what, sum)                  -- a bill of the city: you may object to it
    local my = T.my()
    if not my then return end
    clean(my)
    my.no = whole(my.no) + 1
    table.insert(my.decisions, 1, {no = my.no, what = what, sum = sum, day = S.day()})
    my.decisions[4] = nil
    save()
    T.tell()
  end
  function T.tell()
    local my = T.my()
    if not my then return end
    clean(my)
    local function case(id, title, text, acts, office, due) vh.emit("office_case", {from = ID, id = id, office = office or "town", title = title, text = text, acts = acts, due = due, low = id == "name" or id == "stall" or nil}) end
    local function drop(id) vh.emit("office_case_drop", {from = ID, id = id}) end
    if not my.address or T.moved(my) then
      local acts = {}
      for i, h in ipairs(homes) do acts[i] = {act = "home" .. i, text = h, right = "free"} end
      acts[#acts + 1] = {act = "flat", text = "A rented flat", right = "free"}
      case("address", my.address and "Your new address" or "Register your address", "Where do you live? It is quick, and the week pass is for residents only.", acts)
    else vh.emit("office_case_drop", {from = ID, id = "address"}) end
    case("week", "Week pass for residents", "Bus and rail for seven days.", {{act = "buy", text = "I take it", right = "$" .. WEEK, why = whyPass(my)}})
    case("camp", "Permit for camping", "Three nights in the parks and forests of Leonida. The rangers ask for it.", {{act = "buy", text = "I take it", right = "$" .. CAMP, why = my.camp and "You have one" or nil}})
    local d = my.decisions[1]
    if d and not d.over then case("object", "Object to a bill", "It is about " .. d.what .. ", $" .. d.sum .. ". What was wrong with it?", {{act = "facts", text = "It was not like that"}, {act = "hardship", text = "I cannot pay that much"}})
    else vh.emit("office_case_drop", {from = ID, id = "object"}) end
    T.desk.tell(my, case, drop)
    T.post.tell(case)
  end
  vh.on("office_ask", function() T.tell() end)
  local function changed() save(); T.tell() end
  function T.act(id, act, kind, phone, said)     -- -> what is said, whether it worked, whether somebody talks on; nil: said(...) comes later
    local my = T.my()
    if not my then return "Not now.", false end
    clean(my)
    if tostring(id):find("^post:") then return T.post.act(id, act, kind, phone) end
    if id == "name" or id == "stall" or id == "pardon" or id == "ways" then return T.desk.act(id, act, kind, phone, said or function(text) H.say(text) end) end
    if id == "address" then
      local at = act == "flat" and FLAT or homes[tonumber(tostring(act):match("^home(%d)$")) or 0]
      if not at then return "I do not know that house.", false end
      local why = pay(phone and ADDRESS_PHONE or 0, "an address registered by phone")
      if why then return "That was not paid: " .. why, false end
      my.address, my.since = at, S.day()
      log("address: %s", at)
      changed()
      return "Registered: " .. at .. ". Welcome to the city.", true
    elseif id == "week" then
      local price = phone and WEEK_PHONE or WEEK
      local why = whyPass(my) or pay(price, "a week pass")
      if why then return why .. ".", false end
      my.week = S.day() + PASS_DAYS - 1
      changed()
      if T.bought then T.bought("week", price, "A week pass") end
      return "There you are. It is good for seven days, today included.", true
    elseif id == "camp" then
      local price = phone and CAMP_PHONE or CAMP
      local why = my.camp and "You have one" or pay(price, "a camping permit")
      if why then return why .. ".", false end
      my.camp = S.day() + CAMP_DAYS
      changed()
      vh.emit("city_permit", {kind = "camping", till = my.camp})
      if T.bought then T.bought("camp", price, "A camping permit") end
      return "Three nights. Mind the fire, and take your litter with you.", true
    elseif id == "object" then
      local d = my.decisions[1]
      if not d or d.over then return "There is nothing open any more.", false end
      local won = math.random(100) <= (act == "hardship" and 45 or 35) + (kind and 20 or 0) - (phone and 15 or 0)
      local back = won and (act == "hardship" and d.sum // 2 or d.sum) or 0
      log("objection to %s: %s, %d back", d.what, won and "yes" or "no", back)
      if back > 0 and not (back <= 5000 and vh.cash_add(back) or vh.bank_add(back)) then return "You are right, but the cash desk is closed. Please come back.", false end
      d.over = true
      changed()
      if back < 1 then return "I have looked at it, and it stays as it is. I am sorry.", true end
      vh.emit("untaxed", {from = ID, amount = back, what = "a bill of the city, money back", t = S.minute()})
      return "You are right. Here are $" .. back .. " back.", true
    end
    return "I cannot do that here.", false
  end
  vh.on("office_do", function(_, v)
    if type(v) ~= "table" or v.from ~= ID then return end
    local function said(text, ok, more) vh.emit("office_said", {from = ID, id = v.id, text = text, ok = ok, more = more}) end
    local text, ok, more = T.act(v.id, v.act, v.kind == true, false, said)
    if text then said(text, ok, more) end
  end)
  vh.on("city_permit_ask", function() local my = T.my(); if my and clean(my).camp then vh.emit("city_permit", {kind = "camping", till = my.camp}) end end)

  -- ---------------------------------------------------------------- on the phone
  function T.page(o)                             -- rows below an office
    T.ask()
    local my, out = T.my(), {}
    if not my then return out end
    clean(my)
    local function add(i) out[#out + 1] = i end
    local list = T.matters(o)
    if #list > 0 then add({kind = "section", text = "At the counter"}) end
    for _, c in ipairs(list) do if c.from ~= ID then add({text = c.title, sub = c.text:sub(1, 90), right = T.due(c), tone = T.due(c) == "late" and "bad" or c.due and "warn" or nil}) end end
    local function button(text, sum, id, act, why) add({text = text, right = sum > 0 and "$" .. sum or "free", why = why, confirm = sum > 0 and "By phone it costs $" .. sum .. ". Go on?" or nil, on = function() local said = T.act(id, act, false, true) if said then H.say(said) end end}) end
    if o.id == "post" then T.post.rows(add) return out end
    if o.id == "court" then T.desk.rows(o, my, add, button) return out end
    if o.id ~= "hall" then return out end
    add({kind = "section", text = "By phone"})
    add({text = "Your address", right = my.address or "none", tone = my.address and not T.moved(my) and "good" or "warn"})
    if not my.address or T.moved(my) then
      for i, h in ipairs(homes) do button(h, ADDRESS_PHONE, "address", "home" .. i) end
      button("A rented flat", ADDRESS_PHONE, "address", "flat")
    end
    button("Week pass for residents", WEEK_PHONE, "week", "buy", whyPass(my))
    button("Permit for camping", CAMP_PHONE, "camp", "buy", my.camp and "You have one" or nil)
    T.desk.rows(o, my, add, button)
    add({text = "Town meeting", sub = T.meeting.text(), open = "meeting"})
    local d = my.decisions[1]
    if d and not d.over then add({text = "Object to a bill", sub = d.what .. ", $" .. d.sum, confirm = "Write to the town hall? At the counter it works more often.", on = function() H.say((T.act("object", "facts", false, true))) end}) end
    return out
  end
  function T.docs(list)
    local my = T.my()
    if not my then return end
    clean(my)
    local function put(id, name, sub, fields) list[#list + 1] = {id = id, group = "Town hall", name = name, sub = sub, tone = "good", items = {{kind = "card", text = name, right = "valid", tone = "good", fields = fields}}} end
    if my.address and not T.moved(my) then put("address", "Proof of address", my.address, {{"Address", my.address}, {"Since", "day " .. whole(my.since) % 1000}}) end
    local function left(day) local d = day - S.day(); return d < 1 and "midnight" or d == 1 and "tomorrow at midnight" or "in " .. d .. " days" end
    if my.week then put("weekpass", "Week pass", "Bus and rail", {{"Runs out", left(my.week)}}) end
    if my.camp then put("camping", "Permit for camping", "Parks and forests", {{"Runs out", left(my.camp)}}) end
    T.desk.docs(my, put, left)
  end
  T.kinds = {                                    -- for receipts.lua: an older save gives the money back
    week = {has = function() return T.hasPass() end, undo = function() local my = T.my(); if my then my.week = nil; save() end end},
    camp = {has = function() return T.mayCamp() end, undo = function() local my = T.my(); if my then my.camp = nil; save() end end},
  }
  function T.rule(id) return T.meeting ~= nil and T.meeting.rule(id) end
  T.L = load(vh.read_file("letters.lua"), "=letters")()(vh, ID, S)
  T.post = load(vh.read_file("post.lua"), "=post")()(vh, H, T)
  T.desk = load(vh.read_file("desk.lua"), "=desk")()(vh, H, T)
  T.meeting = load(vh.read_file("meeting.lua"), "=meeting")()(vh, H, T)
  for k, v in pairs(T.desk.kinds) do T.kinds[k] = v end
  function T.stop() waits = nil; T.meeting.stop() end
  return T
end
