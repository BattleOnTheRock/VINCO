-- The ticket file: what became of every ticket. The same file lies in Traffic rules and Traffic stop.
--   local file = load(vh.read_file("tickets.lua"), "=tickets")()(vh, ID, S, {on = fn, points = fn(count, why), gone = fn(count)})
--   on()            may tickets be objected to? With no the points count at once, as before
--   file.add{id, key, what, fine, billed (a bill of Economy, not paid yet), points, grade, place, speed, limit (m/s), officer, camera, photo, dark, said = {admit, deny, lied}}
-- The fine is paid at once. The points wait: until you accept the ticket, until the day after it is over, or until your objection
-- is lost. If the ticket falls, the money comes back and nothing is counted: a bill that is still open falls away ("bill_drop"), and one that is
-- paid all the same comes back then. id is the one of the event "offence".
--   the counter     a matter of the office "police" (events "office_case", "office_do", "office_said"), decided after two hours of the game
--   the phone       the same in Documents ("docs", "doc_do"), dearer, decided after eight
--   the court       what it takes up ("record_set" with the state court) it decides ("verdict"). Until then nothing counts
-- Jason and Lucia have a list each. An older save takes away what was written after it.

return function(vh, ID, S, o)
  local K = {}
  local MOST, KEEP = 12, 7                       -- tickets in the list; days one stays there when it is over
  local COUNTER, PHONE = {fee = 15, wait = 120}, {fee = 40, wait = 480}
  local list, whose = {}, nil
  local function whole(v, most) v = tonumber(v); return v and v == v and math.max(0, math.min(most or 1e6, math.floor(v))) or 0 end
  local function text(v, most) return type(v) == "string" and v:sub(1, most) or nil end
  K.who = S.who                                  -- who is played: "jason", "lucia" or "you", nil while nobody is
  local STATE = {open = true, objected = true, court = true, over = true}
  local function whole_one(t)                    -- a damaged one is made whole or left out
    if type(t) ~= "table" or t.id == nil or type(t.what) ~= "string" then return nil end
    local said = type(t.said) == "table" and t.said or {}
    return {id = tostring(t.id):sub(1, 60), key = text(t.key, 20), what = t.what:sub(1, 90), fine = whole(t.fine, 100000), points = whole(t.points, 99), grade = math.max(1, whole(t.grade, 3)), place = text(t.place, 80),
      speed = tonumber(t.speed), limit = tonumber(t.limit), officer = text(t.officer, 30), camera = t.camera == true or nil, photo = t.photo == true or nil, dark = t.dark == true or nil, kind = t.kind == true or nil, billed = t.billed == true or nil,
      said = {admit = said.admit == true or nil, deny = said.deny == true or nil, lied = said.lied == true or nil}, state = STATE[t.state] and t.state or "open", at = tonumber(t.at) or S.minute(), day = tonumber(t.day) or S.day(),
      decide = tonumber(t.decide), result = text(t.result, 20), counted = t.counted == true or nil, back = tonumber(t.back), overAt = tonumber(t.overAt)}
  end
  K.list = list
  local function save() if whose then vh.store.set("tickets_" .. whose, list) end end
  local tell, matter
  local seen                                     -- the day written into "tickets_on_<who>": once a day, so that an absence can be told from a quiet day
  function K.turn()                              -- somebody else is played now: their list
    local now = K.who()
    if not now or now == whose then return end
    local first = whose == nil
    whose = now
    local gone = {}
    for i = #list, 1, -1 do gone[#gone + 1] = list[i]; list[i] = nil end
    local raw = vh.store.get("tickets_" .. now, nil)
    for _, t in ipairs(type(raw) == "table" and raw or {}) do t = whole_one(t); if t and #list < MOST then list[#list + 1] = t end end
    local on, today = tonumber(vh.store.get("tickets_on_" .. now, nil)), S.day()      -- the last day this one was played
    local away = on and today - on or 0
    if away > 0 and away < 2000 then             -- nobody could object meanwhile: what still waits, waited as long
      for _, t in ipairs(list) do
        if t.state ~= "over" then t.day = t.day + away; if t.decide then t.decide = t.decide + away * 1440 end end
      end
      vh.store.set("tickets_" .. now, list)
    end
    seen = today
    vh.store.set("tickets_on_" .. now, today)
    if not first then                            -- the counter forgets the other one's
      for _, t in ipairs(gone) do vh.emit("office_case_drop", {from = ID, id = t.id}) end
      for _, t in ipairs(list) do matter(t) end
      tell()
    end
  end
  local function find(id) for i, t in ipairs(list) do if t.id == tostring(id) then return t, i end end end
  local function money(sum) return "$" .. whole(sum, 1e9) end
  local function shown(ms) return math.floor(ms * (vh.has("units") and vh.units() == "imperial" and 2.23694 or 3.6) + 0.5) end
  local function unit() return vh.has("units") and vh.units() == "imperial" and "mph" or "kph" end
  function K.pace(speed, limit)                  -- "58 kph where 48 is the limit", or nil
    if not tonumber(speed) or not tonumber(limit) then return nil end
    return string.format("%d %s where %d is the limit", shown(speed), unit(), shown(limit))
  end
  function K.place(at)                           -- the street and the part of town
    if not vh.has("street") or not at then return nil end
    local road, _, area, region = vh.street(at)
    area = area or region
    return road and area and road .. ", " .. area or road or area
  end

  -- How likely the ticket stands, in per cent, and why: {text, right, tone} for a list.
  function K.chance(t)
    local sum, why = 0, {}
    local function add(by, words) sum = sum + by; why[#why + 1] = {text = words, right = (by > 0 and "+" or "") .. by .. " %", tone = by > 0 and "warn" or "good"} end
    add(70, t.camera and "A camera saw it" or "An officer saw it")
    if t.photo then add(15, "The photo shows your face") end
    if t.said.admit then add(15, "You admitted it at the window") end
    if t.said.lied then add(15, "You did not tell the truth") end
    if t.said.deny then add(-10, "You said at once that it was not so") end
    if t.speed and t.limit and t.key == "speed" and t.speed < t.limit * 1.2 then add(-20, "Close to the limit: the device may be off") end
    if t.dark and not t.camera then add(-10, "It was dark") end
    if t.kind then add(-10, "The clerk puts in a good word") end
    local before = 0
    for _, x in ipairs(list) do if x ~= t and x.key == t.key and x.at < t.at and x.result ~= "fallen" then before = before + 1 end end
    if before > 0 then add(math.min(2, before) * 5, "It is not the first time") end
    return math.max(10, math.min(95, sum)), why
  end

  local function back(t)                         -- the fine comes back; tried again until it did
    if not t.back then return end
    local sum = t.back
    local ok = sum < 1 or sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum, "Money back") or vh.has("bank") and vh.bank_add(sum, "Money back")
    if not ok then return end
    t.back = nil
    if sum > 0 then vh.emit("untaxed", {from = ID, amount = sum, what = "the fine of a ticket that fell", t = S.minute()}) end
    save()
  end
  local function letter(t, subject, words)
    vh.emit("mail", {from = ID, sender = "Ticket office", subject = subject, text = words, app = "phone.docs", path = "d:" .. ID .. "|" .. t.id})
  end
  local function over(t, result)                 -- "accepted", "late" (the days are over), "lost", "fallen", "guilty", "free"
    t.state, t.result, t.overAt, t.decide = "over", result, S.minute(), nil
    vh.emit("office_case_drop", {from = ID, id = t.id})
    if result == "fallen" then
      if t.billed then vh.emit("bill_drop", {from = ID, offence = t.id, amount = t.fine, why = "the ticket was taken back"}) else t.back = t.fine end
      vh.emit("record_set", {id = t.id, state = "closed"})
      vh.emit("register_do", {act = "clear", id = t.id, why = "the ticket was taken back", from = ID})      -- nothing of it stays
      back(t)
    elseif result ~= "free" and t.points > 0 then t.counted = true; o.points(t.points, t.what) end
    vh.log(string.format("%s: the ticket for %s is over: %s, %d points", ID, t.what, result, t.counted and t.points or 0))
    save()
    tell()
  end
  function K.add(t)
    K.turn()
    t = whole_one(t)
    if not t then return end
    if not o.on() then if t.points > 0 then o.points(t.points, t.what) end return end
    if find(t.id) then return find(t.id) end
    table.insert(list, 1, t)
    tell(t)
    while #list > MOST do                        -- the oldest goes, and what still waits counts first
      local last = list[#list]
      if last.state ~= "over" then over(last, "late") end
      table.remove(list)
    end
    save()
    return t
  end
  function K.waits(t) return t.state == "open" or t.state == "objected" or t.state == "court" end
  function K.newest() for _, t in ipairs(list) do if t.state == "open" then return t end end end
  function K.waiting()                           -- how many, and their points
    local n, sum = 0, 0
    for _, t in ipairs(list) do if K.waits(t) then n, sum = n + 1, sum + t.points end end
    return n, sum
  end
  local function whyNot(t, way)                  -- why it cannot be objected to
    if t.state == "objected" then return "They look at it already" end
    if t.state == "court" then return "The court has it now" end
    if t.state ~= "open" then return "It is over" end
    if (vh.cash() or 0) < S.cost(way.fee) then return "You do not have $" .. S.cost(way.fee) .. " on you" end
  end
  -- Answers whether it went, and the words for it. where: "counter" or "phone"; kind: they were friendly at the counter.
  function K.act(id, act, where, kind)
    K.turn()
    local t = find(id)
    if not t then return false, "This ticket is not in the file" end
    if act == "accept" then
      if t.state ~= "open" then return false, whyNot(t, PHONE) end
      over(t, "accepted")
      return true, t.points > 0 and "Accepted. " .. t.points .. " points count now" or "Accepted. That settles it"
    elseif act ~= "object" then return false, "Nobody knows what to do with that" end
    local way = where == "counter" and COUNTER or PHONE
    local why = whyNot(t, way)
    if why then return false, why end
    local fee = S.cost(way.fee)
    if not vh.cash_take(fee, "A ticket") then return false, "The fee of $" .. fee .. " could not be paid" end
    vh.emit("expense", {from = ID, what = "an objection to a ticket", sum = fee, kind = "law", t = S.minute()})
    t.state, t.decide, t.kind = "objected", S.minute() + way.wait, kind == true or nil
    vh.emit("office_case_drop", {from = ID, id = t.id})
    save()
    tell()
    return true, "Your objection is in. You hear from us in about " .. way.wait // 60 .. " hours of the game"
  end
  local nextOver = 0                             -- one at a time: Licence takes the same number twice within a moment for one
  function K.tick()                              -- once a second or slower, not in a mission
    K.turn()
    if vh.ticks() < nextOver then return end
    local now, today = S.minute(), S.day()
    if whose and seen ~= today then seen = today; vh.store.set("tickets_on_" .. whose, today) end
    for i = #list, 1, -1 do
      local t = list[i]
      if t.back then back(t) end
      if t.state == "objected" and now >= (t.decide or 0) then
        local chance = K.chance(t)
        local roll = math.random(100)
        vh.log(string.format("%s: objection, chance that the ticket stands %d %%, roll %d", ID, chance, roll))
        local stands = roll <= chance
        over(t, stands and "lost" or "fallen")
        local words = "Your objection: " .. t.what .. ". " .. (stands and "The ticket stands." .. (t.points > 0 and " " .. t.points .. " points count now." or "") or "The ticket is taken back. No points" .. (t.fine < 1 and "." or t.billed and ", and the bill of " .. money(t.fine) .. " falls away." or ", and " .. money(t.fine) .. " come back to you."))
        letter(t, stands and "Your ticket stands" or "Your ticket is taken back", words)
        vh.note{kind = stands and "alarm" or "receipt", title = "Ticket office", text = words}
        nextOver = vh.ticks() + 2000
        return
      elseif t.state == "open" and today > t.day + 1 then
        over(t, "late")
        if t.points > 0 then vh.notify("Ticket office: nobody objected to the ticket for " .. t.what .. ". " .. t.points .. " points count now") end
        nextOver = vh.ticks() + 2000
        return
      elseif t.state == "court" and today > t.day + 14 then over(t, "late") return      -- the court was switched off
      elseif t.state == "over" and not t.back and today > (t.overAt or 0) // 1440 + KEEP then table.remove(list, i); save() end
    end
  end

  -- ---------------------------------------------------------------- the court, and an older save
  vh.on("record_set", function(_, v)
    local t = type(v) == "table" and v.id ~= nil and find(v.id)
    if t and v.state == "court" and K.waits(t) then
      t.state, t.decide = "court", nil
      vh.emit("office_case_drop", {from = ID, id = t.id})
      save()
      tell()
    elseif t and v.state == "paid" and t.billed then
      t.billed = nil
      if t.result == "fallen" then t.back = t.fine; back(t) end      -- it was paid although it had fallen: that is not kept
      save()
    end
  end)
  vh.on("verdict", function(_, v)
    local t = type(v) == "table" and v.id ~= nil and find(v.id)
    if not t then return end
    if K.waits(t) then over(t, v.result == "free" and "free" or "guilty")
    elseif t.counted and v.result == "free" then  -- a ticket that stood, and the judge saw it differently. The court pays the fine back
      t.counted, t.result = nil, "free"
      o.gone(t.points)
      save()
    end
  end)
  local function older()                         -- what was written after the save has not happened
    K.turn()
    local now, gone = S.minute(), false
    for i = #list, 1, -1 do
      local t = list[i]
      if t.at > now then
        if t.counted then o.gone(t.points) end
        vh.emit("office_case_drop", {from = ID, id = t.id})
        vh.emit("record_set", {id = t.id, state = "closed"})
        table.remove(list, i)
        gone = true
      elseif t.overAt and t.overAt > now then t.overAt = now
      elseif t.state == "objected" and (t.decide or 0) - now > PHONE.wait then t.state, t.decide = "open", nil; matter(t); gone = true end
    end
    if gone then save(); tell() end
  end
  vh.on("save_loaded", function(_, v) if type(v) == "table" and v.older == true then older() end end)
  vh.on("player_spawned", function() if not vh.has("save_state") then older() end end)

  -- ---------------------------------------------------------------- the counter and the phone
  local WORD = {open = "Open", objected = "Objection is running", court = "Before the court", accepted = "Accepted", late = "Stands", lost = "Stands, objection lost", fallen = "Taken back", guilty = "The court: guilty", free = "The court: not guilty"}
  function K.word(t) return WORD[t.state == "over" and t.result or t.state] or WORD.late end
  local function last(t) return t.day + 1 <= S.day() and "today" or "tomorrow" end      -- the last day to object
  local function facts(t)                        -- one sentence for the counter
    local pace = K.pace(t.speed, t.limit)
    return t.what:gsub("^%l", string.upper) .. (t.place and ", " .. t.place or "") .. (pace and ", " .. pace or "") .. ". " .. money(t.fine) .. (t.points > 0 and ", " .. t.points .. " points wait" or "")
  end
  function matter(t)
    if t.state ~= "open" then return end
    local why = whyNot(t, COUNTER)
    vh.emit("office_case", {from = ID, id = t.id, office = "police", title = "Ticket: " .. t.what:sub(1, 40), text = facts(t):sub(1, 240), due = t.day + 1,
      acts = {{act = "object", text = "Object to the ticket", right = "$" .. S.cost(COUNTER.fee), why = why}, {act = "accept", text = "Accept it"}}})
  end
  vh.on("office_ask", function() for _, t in ipairs(list) do matter(t) end end)
  vh.on("office_do", function(_, v)
    if type(v) ~= "table" or v.from ~= ID or not find(v.id) then return end
    local ok, words = K.act(v.id, v.act, "counter", v.kind)
    vh.emit("office_said", {from = ID, id = v.id, text = words, ok = ok})
  end)
  function K.docs(out)                           -- the papers, added to a list for the event "docs"
    for i, t in ipairs(list) do
      if i > 8 then break end
      local chance, why = K.chance(t)
      local fields = {{"Status", K.word(t)}, {"Day", tostring(t.day - S.day() == 0 and "today" or S.day() - t.day .. " days ago")}, {"Points", t.points .. (t.state == "over" and (t.counted and ", counted" or ", not counted") or ", not counted yet")}}
      if t.place then table.insert(fields, 1, {"Where", t.place}) end
      if K.pace(t.speed, t.limit) then table.insert(fields, 2, {"Measured", K.pace(t.speed, t.limit)}) end
      if t.officer then fields[#fields + 1] = {"Written by", t.officer} end
      local items = {{kind = "card", text = t.what:gsub("^%l", string.upper), sub = t.camera and "A letter of the traffic office" or "A ticket of the police", right = money(t.fine), tone = K.waits(t) and "warn" or "quiet", fields = fields}}
      if K.waits(t) then
        items[#items + 1] = {kind = "section", text = "Chance that the ticket stands: " .. chance .. " %"}
        for _, w in ipairs(why) do items[#items + 1] = w end
      end
      if t.state == "open" then
        items[#items + 1] = {kind = "button", act = "object", text = "Object to it", right = "$" .. S.cost(PHONE.fee), sub = "Until " .. last(t) .. ". The fine comes back if the ticket falls", why = whyNot(t, PHONE)}
        items[#items + 1] = {kind = "button", act = "accept", text = "Accept it", sub = t.points > 0 and "The points count at once" or "That settles it"}
        items[#items + 1] = {kind = "text", text = "At the counter of a police station an objection is cheaper and quicker, and a friendly clerk helps."}
      elseif t.state == "over" and t.result == "lost" and t.grade == 1 and vh.better and vh.better.running("court") then
        items[#items + 1] = {kind = "text", text = "You can still appeal: Documents, Court."}
      end
      out[#out + 1] = {id = t.id, group = "Police", name = "Ticket: " .. t.what:sub(1, 40), sub = K.word(t), tone = K.waits(t) and "warn" or "quiet", items = items}
    end
  end
  function K.doc(v)                              -- the event "doc_do": true when it was one of ours
    if not find(v.id) then return false end
    local _, words = K.act(v.id, v.act, "phone")
    vh.notify("Ticket office: " .. words)
    return true
  end
  function tell(t)                               -- after every change; t: this one is new, or open again
    if t then matter(t) end
    if K.changed then K.changed() end            -- the papers of the part, told again
  end
  function K.rows(page)                          -- on the part's page
    page:section("Your tickets")
    page:status("Tickets that wait", function() local c, sum = K.waiting(); return c == 0 and "none" or c .. ", with " .. sum .. " points" end)
    page:status("The newest", function() local t = list[1]; return t and t.what:sub(1, 40) .. ": " .. K.word(t) or "none" end)
    local function newest(act)
      local t = K.newest()
      if not t then return vh.notify("Ticket office: no ticket is open") end
      local _, words = K.act(t.id, act, "phone")
      vh.notify("Ticket office: " .. words)
    end
    page:action("Object to the newest ticket", function() newest("object") end)
    page:help("In testing. You have until the end of the next day of the game, and the answer takes about eight hours of the game. It costs $40, at the counter of City services $15. If the ticket falls, the fine comes back and no points count.")
    page:action("Accept the newest ticket", function() newest("accept") end)
  end
  K.turn()
  return K
end
