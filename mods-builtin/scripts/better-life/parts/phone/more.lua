-- Phone apps, second file: calendar, jobs, news, garage, notes and small ads as pages of the Browser, and calls you can miss.
-- Loaded by main.lua, which gives it E. No new tile: what another part does better leads to that part's own page (Planner, Work).
--   somebody rings   vh.emit("phone_call", {from = ID, id = "...", name = "...", text = "...", voice = "what they leave on the mailbox",
--                    answers = {{id = "...", text = "...", right = "$50", why = "Not now"}, ... up to three}, seconds = 25})
--                    We say "phone_rings" {from, id} at once, and "phone_answer" {from, id, answer} when you chose. Nobody picked up:
--                    "phone_answer" {from, id, missed = true}, and the call lies under Missed calls for a game day; ringing back
--                    brings "phone_answer" {from, id, answer, late = true}. At the wheel it is a yes or no: the first and the last answer
--   small ads        cars from "car_wanted" / "car_offers"; things you can buy and sell on, from sellers with a rating; somebody with
--                    a story ("case_open"); jobs lead to the job page
-- A thing you bought comes by post after some minutes of play, or it never comes: the worse the rating, the more often.

return function(vh, S, E)
  local M = {}
  local text, item = E.text, E.item
  local function log(...) vh.log("phone: " .. string.format(...)) end
  local function money(v) return "$" .. math.floor(v + 0.5) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function pick(t) return t[math.random(#t)] end
  local function runs(id) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(id) == true end      -- a part of Better Life that runs
  local function rests(part, id) return part == true and vh.better ~= nil and vh.better.running ~= nil and not runs(id) end      -- it ran when it wrote or rang, and is switched off now
  local function story() return vh.has("mission") and vh.mission() ~= false end
  M.runs, M.rests, M.story = runs, rests, story
  local who, my = nil, {notes = {}, missed = {}, box = {}, things = {}, seen = {}}      -- what each character has on the phone
  local function list(t, most, ok) local out = {}; for _, v in ipairs(type(t) == "table" and t or {}) do if type(v) == "table" and #out < most and ok(v) then out[#out + 1] = v end end return out end
  local function save() if who then vh.store.set("more_" .. who, my) end if vh.has("phone_badge") then vh.phone_badge("contacts", #my.missed) end end
  function M.load(key)                           -- called whenever a page opens or somebody rings
    if key == who then return end
    who = key
    local s = vh.store.get("more_" .. key, nil)
    s = type(s) == "table" and s or {}
    my = {notes = list(s.notes, 12, function(v) return text(v.name, 60) and tonumber(v.x) and tonumber(v.y) and tonumber(v.z) end),
          missed = list(s.missed, 8, function(v) return text(v.from, 40) and text(v.id, 40) and text(v.name, 40) and text(v.text, 240) and type(v.answers) == "table" end),
          box = list(s.box, 10, function(v) return text(v.name, 40) and text(v.text, 300) end),
          things = list(s.things, 3, function(v) return M.THINGS[v.kind] and tonumber(v.worth) and tonumber(v.paid) and text(v.state, 10) end),
          car = type(s.car) == "table" and tonumber(s.car.x) and tonumber(s.car.y) and tonumber(s.car.z) and s.car or nil,
          seen = type(s.seen) == "table" and s.seen or {}, asked = tonumber(s.asked), salt = tonumber(key, 16) and tonumber(key, 16) % 99991 or 1}
    for _, t in ipairs(my.things) do if t.state == "sale" and not tonumber(t.left) then t.left = 60 end end      -- the game was closed while a buyer rang: somebody else rings
    if vh.has("phone_badge") then vh.phone_badge("contacts", #my.missed) end
  end
  function M.my() return my end
  local function clock() return string.format("%02d:%02d", S.hour(), S.minute() % 60) end
  local function away(at)                        -- how far, in the units of the player
    local p = S.me()
    local d = p and S.far(S.pos(p), at) or 0
    if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
    return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
  end
  local function lead(name, at) vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = "phone"}); vh.notify("Phone: the way to " .. name) end
  local function leadRows(p, name, at)
    p[#p + 1] = {kind = "button", text = "Lead me there", on = function() lead(name, at) end}
    p[#p + 1] = {text = "Stop leading me", on = function() vh.emit("guide_off", {from = "phone"}) end}
  end

  -- ---------------------------------------------------------------- calendar
  local dates, jobs, wire, heads, cars = {}, {}, {}, {at = -1e9, list = {}}, {at = -1e9, list = {}}
  vh.on("date_add", function(_, v)
    if type(v) ~= "table" or not text(v.from, 40) or not text(v.id, 60) or not text(v.title, 70) or not tonumber(v.day) then return end
    dates[v.from .. "|" .. v.id] = {title = text(v.title, 70), day = math.floor(tonumber(v.day)), hour = clamp(math.floor((tonumber(v.hour) or 12) * 60 + 0.5) / 60, 0, 23.99), from = v.from, part = runs(v.from) or nil,
                                    at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and tonumber(v.at.z) and v.at or nil}
  end)
  vh.on("date_drop", function(_, v) if type(v) == "table" then dates[tostring(v.from) .. "|" .. tostring(v.id)] = nil end end)
  local function dayWord(d) return d <= 0 and "Today" or d == 1 and "Tomorrow" or "In " .. d .. " days" end
  local function hourWord(h) return string.format("%02d:%02d", math.floor(h), math.floor(h % 1 * 60 + 0.5)) end
  function M.dates()                             -- a date of a part that is switched off rests: it is back when the part is
    local out, today = {}, S.day()
    for k, d in pairs(dates) do if d.day < today or d.day == today and d.hour < S.hour() - 1 then dates[k] = nil elseif not rests(d.part, d.from) then out[#out + 1] = {key = k, d = d} end end
    table.sort(out, function(a, b) if a.d.day ~= b.d.day then return a.d.day < b.d.day end if a.d.hour ~= b.d.hour then return a.d.hour < b.d.hour end return a.key < b.key end)
    return out
  end
  local function calendar(sub)
    E.ask("dates", "date_ask")
    if sub ~= "" then
      local d = dates[sub]
      if not d or rests(d.part, d.from) then return {title = "Calendar", {kind = "text", text = "This date is over."}} end
      local p = {title = "Calendar", {kind = "head", text = d.title, sub = dayWord(d.day - S.day()) .. ", " .. hourWord(d.hour)}}
      if d.at then leadRows(p, d.title, d.at) else p[2] = {kind = "text", text = "No place belongs to it."} end
      return p
    end
    local p, last = {title = "Calendar"}, nil
    for i, x in ipairs(M.dates()) do
      if i > 30 then break end
      local word = dayWord(x.d.day - S.day())
      if word ~= last then last = word; p[#p + 1] = {kind = "section", text = word} end
      p[#p + 1] = {text = x.d.title, right = hourWord(x.d.hour), open = "calendar:" .. x.key}
    end
    if #p == 0 then p[1] = {kind = "text", text = "No dates. Appointments, deadlines and invitations of all parts stand here."} end
    return p
  end

  -- ---------------------------------------------------------------- jobs
  vh.on("job_offer", function(_, v)
    if type(v) == "table" and text(v.from, 40) and text(v.id, 40) and text(v.title, 70) then
      jobs[v.from .. "|" .. v.id] = {at = vh.ticks(), name = text(v.title, 70), from = v.from, id = v.id, pay = tonumber(v.pay), minutes = tonumber(v.minutes), place = text(v.place, 40), ok = v.ok ~= false, why = text(v.why, 80), need = text(v.need, 80)}
    end
  end)
  local function jobPage(sub)
    E.ask("jobs", "job_ask")
    local j = E.fresh(jobs)[sub]
    if sub ~= "" then
      if not j then return {title = "Jobs", {kind = "text", text = "This job is gone."}} end
      local p = {title = "Jobs", {kind = "head", text = j.name, right = j.pay and money(j.pay) or nil, sub = j.place}}
      if j.minutes then p[#p + 1] = {text = "Takes about", right = math.floor(j.minutes) .. " min"} end
      if j.need then p[#p + 1] = {kind = "text", text = j.need} end
      p[#p + 1] = {kind = "button", text = "Take it", why = not j.ok and (j.why or "Not now") or nil, on = function() vh.emit("job_take", {from = j.from, id = j.id}); vh.notify("Phone: " .. j.name .. ". Put the phone away and off you go") end}
      return p
    end
    local p = {title = "Jobs"}
    for k, x in pairs(jobs) do x.key = k end
    for _, x in ipairs(E.sorted(jobs)) do if #p < 40 then p[#p + 1] = {text = x.name, sub = (x.minutes and math.floor(x.minutes) .. " min" or "") .. (x.place and (x.minutes and ", " or "") .. x.place or ""), right = x.pay and money(x.pay) or nil, tone = not x.ok and "quiet" or nil, open = "jobs:" .. x.key} end end
    if #p == 0 then p[1] = {kind = "text", text = "No jobs yet. Courier, Taxi, City jobs and others put theirs here when they are switched on."} end
    return p
  end

  -- ---------------------------------------------------------------- news
  local KIND = {crime = "Crime", police = "Police", traffic = "Traffic", job = "Work", sport = "Sport", people = "People", weather = "Weather", city = "City"}
  vh.on("news", function(_, v)                   -- without the part News: the last ten, as they came
    if type(v) ~= "table" or not text(v.text, 200) then return end
    table.insert(wire, 1, {text = text(v.text, 200), kind = v.kind, area = text(v.area, 40), day = tonumber(v.day)})
    if #wire > 10 then table.remove(wire) end
  end)
  vh.on("headlines", function(_, v) if type(v) == "table" and type(v.list) == "table" then heads = {at = vh.ticks(), list = v.list} end end)
  local function newsPage()
    local from, p = vh.ticks() - heads.at < 180000 and #heads.list > 0 and heads.list or wire, {title = "News"}
    for i, h in ipairs(from) do
      if i <= 10 and type(h) == "table" and text(h.text, 300) then
        local when = tonumber(h.day) and S.day() - h.day
        p[#p + 1] = {kind = "section", text = (KIND[h.kind] or "City") .. (text(h.area, 40) and " · " .. h.area or "") .. (when and when > 0 and " · " .. (when == 1 and "yesterday" or when .. " days ago") or "")}
        p[#p + 1] = {kind = "text", text = text(h.text, 300)}
      end
    end
    if #p == 0 then p[1] = {kind = "text", text = "A quiet day in Leonida. Nothing has happened that anybody writes about."} end
    return p
  end

  -- ---------------------------------------------------------------- garage: the car you drove last, and its papers
  local driven
  local function modelText(car)                 -- the key of its model as a text: the store keeps no number that large
    local key = vh.model_key(car)
    return math.type(key) == "integer" and key ~= 0 and string.format("0x%016X", key) or nil
  end
  function M.lookAtCar()                         -- every two seconds: where did you leave it
    local p = S.me()
    if not p or not S.alive(p) or not who then return end
    local car = S.car(p)
    if car then if vh.native("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then driven = car end      -- at the wheel: a taxi you rode in is not your car
    elseif driven then
      local c = driven
      driven = nil
      if not S.there(c) then return end
      local at = S.pos(c)
      my.car = {name = tostring(vh.model_name(vh.model_key(c) or 0) or "Your car"):gsub(" %b()$", ""):sub(1, 40), picture = modelText(c), x = at.x, y = at.y, z = at.z, day = S.day(), hour = S.hour(), street = S.area(at)}
      if vh.has("street") then my.car.street = vh.street(at) or my.car.street end
      log("parked: %s, %.0f %.0f", my.car.name, at.x, at.y)
      save()
    end
  end
  local function part(v) v = tonumber(v) or 1 return clamp(v > 1.5 and v / 1000 or v, 0, 1) end
  local function garage()
    E.ask("docs", "docs_ask")
    E.ask("contacts", "contacts_ask")
    local p = {title = "Garage"}
    local me = S.me()
    local car = me and S.car(me)
    if car then
      local body, engine = part(vh.native("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)), part(vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car))
      p[1] = {kind = "photo", picture = modelText(car), text = tostring(vh.model_name(vh.model_key(car) or 0) or "Your car"):gsub(" %b()$", ""):sub(1, 40), sub = "You sit in it"}
      p[2] = {kind = "bar", text = "Body", right = math.floor(body * 100) .. " %", value = body, tone = body < 0.4 and "bad" or body < 0.75 and "warn" or "good"}
      p[3] = {kind = "bar", text = "Engine", right = math.floor(engine * 100) .. " %", value = engine, tone = engine < 0.4 and "bad" or engine < 0.75 and "warn" or "good"}
    elseif my.car then
      p[1] = {kind = "photo", picture = text(my.car.picture, 20), text = my.car.name, right = away(my.car), sub = "Left at " .. string.format("%02d:00", my.car.hour or 12) .. (text(my.car.street, 40) and ", " .. my.car.street or "")}
      p[2] = {kind = "text", tone = "quiet", text = "The way leads to where you got out. The game clears cars away that nobody owns."}
      leadRows(p, my.car.name, my.car)
    else p[1] = {kind = "text", text = "Drive a car: when you get out, this page remembers where."} end
    local head
    for _, g in ipairs(E.sorted(E.fresh(E.docs))) do
      for _, d in ipairs(g.list) do
        if type(d) == "table" and d.group == "Vehicles" and text(d.id, 40) and text(d.name, 60) and #p < 30 then
          if not head then head = true; p[#p + 1] = {kind = "section", text = "Papers"} end
          p[#p + 1] = {text = text(d.name, 60), sub = text(d.sub, 60), on = function() vh.phone_open("docs", "d:" .. g.from .. "|" .. text(d.id, 40)) end}
        end
      end
    end
    head = nil
    for _, g in pairs(E.fresh(E.contacts)) do
      if g.from == "car-care" or g.from == "city-services" or g.from == "car-trade" then
        for _, c in ipairs(g.list) do
          if type(c) == "table" and text(c.name, 40) and text(c.id, 40) and #p < 40 then
            if not head then head = true; p[#p + 1] = {kind = "section", text = "Who helps"} end
            p[#p + 1] = {text = text(c.name, 40), sub = text(c.sub, 90), on = function() vh.phone_open("contacts", "c:" .. g.from .. "|" .. text(c.id, 40)) end}
          end
        end
      end
    end
    return p
  end

  -- ---------------------------------------------------------------- notes: places to find again
  function M.noteHere()
    local p = S.me()
    if not p then return end
    local at = S.pos(p)
    local road = vh.has("street") and vh.street(at) or nil
    table.insert(my.notes, 1, {name = (road and road .. ", " or "") .. S.area(at), x = at.x, y = at.y, z = at.z, day = S.day(), time = clock()})
    save()
    vh.notify("Notes: " .. my.notes[1].name)
  end
  local function notes(sub)
    local i = tonumber(sub)
    if i and my.notes[i] then
      local n = my.notes[i]
      local p = {title = "Notes", {kind = "head", text = n.name, right = away(n), sub = n.time}}
      leadRows(p, n.name, n)
      p[#p + 1] = {text = "Delete this note", danger = true, confirm = "Delete this note?", on = function() if my.notes[i] == n then table.remove(my.notes, i); save() end vh.phone_open("web", "notes:") end}
      return p
    end
    local p = {title = "Notes", {kind = "button", text = "Note this place", why = #my.notes >= 12 and "Twelve notes are the most" or nil, on = M.noteHere}}
    for k, n in ipairs(my.notes) do p[#p + 1] = {text = n.name, sub = n.time, right = away(n), open = "notes:" .. k} end
    if #my.notes == 0 then p[2] = {kind = "text", text = "A view, a car park, a good spot for later: note it, and the phone leads you back."} end
    return p
  end

  -- ---------------------------------------------------------------- calls, missed calls, the mailbox
  local ringing
  local function known(v)
    local out = {}
    for _, a in ipairs(type(v) == "table" and v or {}) do if type(a) == "table" and text(a.id, 40) and text(a.text, 60) and #out < 3 then out[#out + 1] = {id = text(a.id, 40), text = text(a.text, 60), right = text(a.right, 20), why = text(a.why, 80)} end end
    return out
  end
  local function answer(c, id, late)
    log("call of %s: %s%s", c.from, id or "missed", late and ", rang back" or "")
    if c.from == "phone" then return M.answered(c, id, late) end
    vh.emit("phone_answer", {from = c.from, id = c.id, answer = id, missed = id == nil or nil, late = late or nil})
  end
  local function miss(c)
    if c.who and c.who ~= who then return answer(c, nil) end      -- it rang for the other one: whoever called hears that nobody picked up, and this one's list stays theirs
    for i = #my.missed, 1, -1 do if my.missed[i].from == c.from and my.missed[i].id == c.id then table.remove(my.missed, i) end end
    table.insert(my.missed, 1, {from = c.from, id = c.id, name = c.name, text = c.text, answers = c.answers, time = clock(), day = S.day(), part = c.part})
    while #my.missed > 8 do table.remove(my.missed) end
    if c.voice then
      table.insert(my.box, 1, {name = c.name, text = c.voice, time = clock(), day = S.day()})
      while #my.box > 10 do table.remove(my.box) end
    end
    save()
    if not story() then vh.note{kind = "info", title = "Missed call", text = c.name .. (c.voice and " left you a message" or "")} end      -- in a mission the number on Contacts says it
    answer(c, nil)
  end
  function M.ring(c)                             -- one at a time; the next one goes to the mailbox
    E.load()
    local p = S.me()
    c.who, c.part = who, runs(c.from) or nil
    if ringing or not E.cfg().calls or not p or vh.paused() or not S.alive(p) or story() or S.engaged() == "custody" then return miss(c) end      -- in a cell nobody has a phone
    ringing = c
    local function done(id)
      if ringing ~= c then return end              -- taken away meanwhile: it was counted as missed then
      ringing = nil
      if id then return answer(c, id) end
      miss(c)
    end
    -- With the phone in the hand it rings there; else the small card, as always.
    local ok = vh.has("phone_call") and vh.phone_call{name = c.name, text = c.text, seconds = c.seconds or 25, options = c.answers, on_answer = function(id) done(id) end} or nil
    if ok then
    elseif S.car(p) then                             -- at the wheel: yes or no, and nothing stops
      local first, last = c.answers[1], c.answers[#c.answers]
      ok = vh.call{name = c.name, text = c.text, yes = first.text, no = last.text, seconds = c.seconds or 20, on_answer = function(id) done(id == "yes" and first.id or id == "no" and last.id or nil) end}
    else ok = vh.talk{name = c.name, text = c.text, seconds = c.seconds or 25, options = c.answers, on_answer = function(id) done(id) end} end
    if not ok and ringing == c then ringing = nil; miss(c) end
    c.panel = ok
  end
  function M.hangUp()                            -- a death, an arrest, the other character: whoever rang just now hears that nobody picked up
    local c = ringing
    if not c then return end
    ringing = nil
    if c.panel and vh.has("note_close") then vh.note_close(c.panel) end
    miss(c)
  end
  vh.on("phone_call", function(_, v)
    if type(v) ~= "table" or not text(v.from, 40) or not text(v.id, 40) or not text(v.name, 40) or not text(v.text, 240) then return end
    local c = {from = text(v.from, 40), id = text(v.id, 40), name = text(v.name, 40), text = text(v.text, 240), voice = text(v.voice, 300), answers = known(v.answers), seconds = tonumber(v.seconds)}
    if #c.answers == 0 then c.answers = {{id = "ok", text = "All right"}} end
    vh.emit("phone_rings", {from = c.from, id = c.id})
    M.ring(c)
  end)
  function M.contactRows(p)                      -- at the top of Contacts, while there is something
    for i = #my.missed, 1, -1 do if math.abs(S.day() - (my.missed[i].day or 0)) > 1 then table.remove(my.missed, i); save() end end
    if #my.missed > 0 then p[#p + 1] = {text = "Missed calls", right = tostring(#my.missed), tone = "good", open = "missed:"} end
    if #my.box > 0 then p[#p + 1] = {text = "Mailbox", sub = my.box[1].name .. ", " .. (my.box[1].time or ""), right = tostring(#my.box), open = "box:"} end
  end
  function M.contactPage(path)
    if path == "box:" then
      local p = {title = "Mailbox"}
      for _, b in ipairs(my.box) do p[#p + 1] = {kind = "section", text = b.name .. " · " .. (b.time or "")}; p[#p + 1] = {kind = "text", text = b.text} end
      if #p == 0 then p[1] = {kind = "text", text = "No messages."} else p[#p + 1] = {text = "Delete all messages", danger = true, confirm = "Delete all messages?", on = function() my.box = {}; save() end} end
      return p
    end
    local i = path:match("^missed:(%d*)$")
    if not i then return end
    local c = my.missed[tonumber(i) or 0]
    if c then
      local p = {title = c.name, {kind = "text", text = c.text}}
      local off = rests(c.part, c.from) and "Nobody picks up: that part is switched off" or nil
      for _, a in ipairs(c.answers) do p[#p + 1] = {kind = "button", text = a.text, sub = a.right, why = a.why or off, on = function()
        if rests(c.part, c.from) then return end
        for k, x in ipairs(my.missed) do if x == c then table.remove(my.missed, k) save() answer(c, a.id, true) break end end
        vh.phone_open("contacts")
      end} end
      return p
    end
    local p = {title = "Missed calls"}
    for k, x in ipairs(my.missed) do p[#p + 1] = {text = x.name, sub = x.text:sub(1, 80), right = x.time, open = "missed:" .. k} end
    if #p == 0 then p[1] = {kind = "text", text = "No missed calls."} end
    return p
  end

  -- ---------------------------------------------------------------- small ads
  M.THINGS = {                                   -- what people sell, and what others pay for it on average
    {name = "Guitar, one string missing", worth = 140}, {name = "Leather armchair", worth = 220}, {name = "Record player with a stack of records", worth = 180}, {name = "Aquarium without fish", worth = 90},
    {name = "Tent, used once", worth = 120}, {name = "Typewriter from the seventies", worth = 160}, {name = "Garden table and four chairs", worth = 200}, {name = "Bicycle, needs a new chain", worth = 150},
    {name = "Neon sign, half of it works", worth = 260}, {name = "Pinball machine, no guarantee", worth = 390}, {name = "Box of old postcards", worth = 60}, {name = "Wardrobe, collect it quickly", worth = 110},
  }
  local SELLERS = {"beachlife_82", "grandpa.joe", "movingout", "neonkid", "quick.cash", "tidy_house", "vinylqueen", "swampfox", "last.chance", "honest_al", "palm&pine", "twosocks"}
  local FRAUD = {[2] = 45, [3] = 22, [4] = 8, [5] = 2}      -- in 100, by the stars
  M.FRAUD = FRAUD
  local function dice(seed) local x = (seed * 2654435761 + 12345) & 0x7FFFFFFF local function roll(a, b) x = (x * 1103515245 + 12345) & 0x7FFFFFFF return a + (x >> 8) % (b - a + 1) end roll(1, 2) roll(1, 2) return roll end
  function M.ads()                               -- four a day, the same all day
    local day = S.day()
    local roll, out, used = dice((my.salt or 1) + day * 7), {}, {}
    while #out < 4 do
      local kind = roll(1, #M.THINGS)
      if not used[kind] then
        used[kind] = true
        local stars = ({2, 3, 3, 4, 4, 4, 5, 5})[roll(1, 8)]
        local worth = math.floor(M.THINGS[kind].worth * roll(80, 125) / 100)
        out[#out + 1] = {id = day .. "." .. #out + 1, kind = kind, seller = SELLERS[roll(1, #SELLERS)], stars = stars, count = stars == 2 and roll(1, 6) or roll(4, 240), worth = worth,
                         price = math.max(10, math.floor(worth * (stars <= 3 and roll(40, 85) or roll(62, 112)) / 100 / 5) * 5)}
      end
    end
    return out
  end
  local function gone(id) for _, x in ipairs(my.seen) do if x == id then return true end end return false end
  local function thing(id) for i, t in ipairs(my.things) do if t.id == id then return t, i end end end
  M.receipts = (_ENV.load)(vh.read_file("receipts.lua"), "=receipts")()(vh, "phone", S, {      -- an older save gives the money back
    ad = {has = function(d) return thing(d.id) ~= nil end, undo = function(d)
      local _, i = thing(d.id)
      if i then table.remove(my.things, i) end
      for k, x in ipairs(my.seen) do if x == d.id then table.remove(my.seen, k) break end end      -- the same day: the ad is there again
      save()
    end},
    adsold = {undo = function(d)
      if #my.things >= 3 or type(d.thing) ~= "table" then return false end
      my.things[#my.things + 1] = d.thing
      save()
    end},
  })
  local function buyThing(ad)
    if #my.things >= 3 or gone(ad.id) then return end
    local ok, why = vh.cash_take(ad.price)
    if not ok then return vh.notify("Small ads: not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "phone", what = M.THINGS[ad.kind].name, sum = ad.price})
    my.seen[#my.seen + 1] = ad.id
    while #my.seen > 12 do table.remove(my.seen, 1) end
    my.things[#my.things + 1] = {id = ad.id, kind = ad.kind, worth = ad.worth, paid = ad.price, seller = ad.seller, state = "post", left = math.random(180, 360), bad = math.random(100) <= FRAUD[ad.stars]}
    M.receipts.bought("ad", ad.price, M.THINGS[ad.kind].name, {id = ad.id}, "ad-" .. ad.id)
    log("ad: %s for %d, %d stars, worth %d", M.THINGS[ad.kind].name, ad.price, ad.stars, ad.worth)
    save()
    vh.note{kind = "receipt", title = "Small ads", text = M.THINGS[ad.kind].name .. " · on its way", amount = "- " .. money(ad.price)}
  end
  local function name(t) return M.THINGS[t.kind].name end
  local function short(t) return (name(t):match("^[^,]+") or name(t)) end
  function M.passed(seconds)                     -- time you played: the post, and people who ring about your ad
    for i, t in ipairs(my.things) do
      if t.left then
        t.left = t.left - seconds
        if t.left <= 0 then
          t.left = nil
          if t.state == "post" then
            t.state = t.bad and "lost" or "here"
            vh.emit("mail", {sender = "Small ads", subject = t.bad and short(t) .. " never came" or short(t) .. " has arrived", app = "phone.web", path = "ads:mine",
              text = t.bad and "The parcel service knows of no parcel, and " .. t.seller .. " does not answer. You can report it on the page of your things." or "It stands in your storage. You can put it up for sale on the page of your things, usually for " .. money(t.worth * 0.8) .. " to " .. money(t.worth * 1.15) .. "."})
          elseif t.state == "report" then
            if t.back == nil then t.back = math.random(100) <= 40 end      -- decided once: money that is refused just now waits, and is not rolled for again
            local ok = t.back and (t.paid <= 5000 and vh.cash_add(t.paid) or vh.bank_add(t.paid))
            if t.back and not ok then t.left = 60
            else
              table.remove(my.things, i)
              if ok then vh.emit("untaxed", {amount = t.paid, what = "small ads, money back"}) end
              vh.emit("mail", {sender = "Small ads", subject = "Your report", text = ok and "The seller is gone from the site, and you have your " .. money(t.paid) .. " back." or "We are sorry. The account is closed and the money is gone. Look at the stars, and at how many people gave them."})
            end
          elseif t.state == "sale" then
            if not S.free() then t.left = 30
            else
              t.tries = (t.tries or 0) + 1
              t.offer = math.max(5, math.floor(t.worth * (t.tries >= 3 and 70 or math.random(80, 115)) / 100 / 5 + 0.5) * 5)
              M.ring{from = "phone", id = "ad:" .. tostring(t.id), name = pick({"Somebody about your ad", "A buyer", "An unknown number"}), text = short(t) .. ", is it still there? I give you " .. money(t.offer) .. ".", voice = "I rang about your ad. " .. money(t.offer) .. ", if it is still there. Ring me back.",
                answers = {{id = "yes", text = "It is yours", right = money(t.offer)}, {id = "more", text = "A tenth more", right = money(t.offer * 1.1)}, {id = "no", text = "Not for that"}}, seconds = 30}
            end
          end
          save()
          return
        end
      end
    end
  end
  function M.answered(c, id, late)               -- what you told somebody who rang about your ad: about this thing, not about another one that is for sale too
    for i, t in ipairs(my.things) do
      if t.state == "sale" and t.offer and (c.id == "ad" or c.id == "ad:" .. tostring(t.id)) then
        local sum = id == "yes" and t.offer or id == "more" and (math.random(100) <= 55 and math.floor(t.offer * 1.1 + 0.5)) or nil
        if sum then
          local ok, why = vh.cash_add(sum)
          if not ok then t.left = 30; save() return vh.notify("Small ads: not paid: " .. tostring(why)) end
          vh.emit("income", {from = "phone", what = name(t), sum = sum, kind = "sale", cost = t.paid})
          table.remove(my.things, i)
          t.state, t.left, t.offer, t.tries = "here", nil, nil, nil
          M.receipts.sold("adsold", sum, name(t), {thing = t}, t.id and "ad-" .. t.id or nil)
          vh.note{kind = "receipt", title = "Small ads", text = short(t) .. " · sold", amount = "+ " .. money(sum)}
        else
          if id == "more" then vh.notify("Small ads: that was too much for them") end
          if id then t.offer = nil end           -- missed: ringing back still gets it
          if (t.tries or 0) >= 4 then t.state, t.tries, t.offer = "here", nil, nil; vh.notify("Small ads: nobody rings any more, the ad is over") else t.left = math.random(90, 200) end
        end
        log("ad: %s, %s", name(t), sum and "sold for " .. sum or "not sold")
        return save()
      end
    end
    if late then vh.notify("Small ads: it is sold already") end
  end
  vh.on("car_offers", function(_, v) if type(v) == "table" and type(v.list) == "table" then cars = {at = vh.ticks(), list = v.list, from = text(v.from, 40)} end end)
  local STATE = {post = "on its way", here = "yours", lost = "never came", report = "reported", sale = "for sale"}
  local function stars(n) return n .. " of 5 stars" end
  local function ads(sub)
    E.ask("cars", "car_wanted")
    local today = M.ads()
    local k = tonumber(sub:match("^thing(%d)$"))
    if k and today[k] then
      local a = today[k]
      return {title = "Small ads", {kind = "head", text = M.THINGS[a.kind].name, right = money(a.price), sub = a.seller .. " · " .. stars(a.stars) .. ", " .. a.count .. " ratings"},
        {kind = "text", text = "Usually goes for " .. money(a.worth * 0.8) .. " to " .. money(a.worth * 1.15) .. ". You pay first, then it comes by post in a few minutes."},
        {kind = "text", tone = "quiet", text = a.stars <= 3 and (a.count < 10 and "Few ratings, and not good ones." or "Some buyers complain that nothing came.") or "Most buyers are happy."},
        {kind = "button", text = "Buy it for " .. money(a.price), why = gone(a.id) and "You have bought it" or #my.things >= 3 and "Three things are the most you can store" or (vh.cash() or 0) < a.price and "Not enough cash in your wallet" or nil, confirm = "Pay " .. money(a.price) .. " now?", on = function() buyThing(a) end}}
    end
    if sub == "mine" then
      local p = {title = "Your things"}
      for _, t in ipairs(my.things) do
        p[#p + 1] = {kind = "head", text = name(t), right = STATE[t.state], sub = "Paid " .. money(t.paid) .. ", usually " .. money(t.worth * 0.8) .. " to " .. money(t.worth * 1.15)}
        if t.state == "here" then p[#p + 1] = {kind = "button", text = "Put it up for sale", on = function() t.state, t.left, t.tries = "sale", math.random(60, 150), 0; save(); vh.notify("Small ads: somebody will ring you") end}
        elseif t.state == "sale" then p[#p + 1] = {text = "Take the ad down", on = function() t.state, t.left, t.offer = "here", nil, nil; save() end}
        elseif t.state == "lost" then p[#p + 1] = {kind = "button", text = "Report the seller", on = function() t.state, t.left = "report", 90; save() end} end
      end
      if #p == 0 then p[1] = {kind = "text", text = "You have bought nothing yet."} end
      return p
    end
    local p = {title = "Small ads", {kind = "section", text = "Things"}}
    for i, a in ipairs(today) do p[#p + 1] = {text = M.THINGS[a.kind].name, sub = a.seller .. " · " .. stars(a.stars), right = gone(a.id) and "sold" or money(a.price), tone = gone(a.id) and "quiet" or nil, open = not gone(a.id) and "ads:thing" .. i or nil} end
    if #my.things > 0 then p[#p + 1] = {text = "Your things", right = tostring(#my.things), tone = "good", open = "ads:mine"} end
    if vh.ticks() - cars.at < 60000 and #cars.list > 0 then
      p[#p + 1] = {kind = "section", text = "Cars"}
      local there = E.sites()["car-trade|cars"] ~= nil
      for i, c in ipairs(cars.list) do
        if i <= 12 and type(c) == "table" and text(c.name, 60) and tonumber(c.price) then p[#p + 1] = {text = text(c.name, 60), sub = (text(c.seller, 30) or "Private") .. (text(c.note, 60) and " · " .. text(c.note, 60) or ""), right = money(tonumber(c.price)), picture = text(c.model, 60), open = there and "site:car-trade|cars" or nil} end
      end
    end
    p[#p + 1] = {kind = "section", text = "Other"}
    p[#p + 1] = {text = "Small jobs", sub = "Crates, sweeping, keeping watch", open = E.sites()["work|jobs"] and "site:work|jobs" or "jobs:"}
    if E.docs.Cases then
      local waits = my.asked and math.abs(S.day() - my.asked) < 2
      p[#p + 1] = {text = "Who has seen something?", sub = "Somebody looks for help. Police could not do anything.", right = waits and "answered" or nil, tone = waits and "quiet" or nil, on = not waits and function()
        my.asked = S.day()
        save()
        vh.emit("case_open", {id = "ad-" .. my.asked, title = "An ad in the paper"})
        vh.notify("Small ads: they will ring you")
      end or nil}
    end
    return p
  end

  -- ---------------------------------------------------------------- the Browser's own pages
  local PAGES = {calendar = calendar, jobs = jobPage, news = newsPage, garage = garage, notes = notes, ads = ads}
  function M.view(path)
    local page, sub = path:match("^(%a+):(.*)$")
    if page and page ~= "site" and PAGES[page] then return PAGES[page](sub) end
  end
  function M.homeRows(p)
    local s = E.sites()
    if s["planner|planner"] == nil then p[#p + 1] = {text = "Calendar", sub = "Dates and deadlines", open = "calendar:"} end
    if s["work|jobs"] == nil then p[#p + 1] = {text = "Jobs", sub = "Who needs somebody today", open = "jobs:"} end
    p[#p + 1] = {text = "News", sub = "What the city talks about", open = "news:"}
    p[#p + 1] = {text = "Garage", sub = "Where you left your car, and its papers", open = "garage:"}
    p[#p + 1] = {text = "Notes", sub = "Places to find again", right = #my.notes > 0 and tostring(#my.notes) or nil, open = "notes:"}
    p[#p + 1] = {text = "Small ads", sub = "Things, cars, small jobs", right = #my.things > 0 and tostring(#my.things) or nil, open = "ads:"}
  end
  -- the clock of what comes by post: only while you play
  local kept = 0
  vh.every(2000, function()
    local p = S.me()
    if not who or not p or vh.paused() or not S.alive(p) then return end
    M.lookAtCar()
    M.passed(2)
    kept = kept + 1
    if kept >= 30 and #my.things > 0 then kept = 0; save() end      -- once a minute, for the time that is left
  end)
  vh.on("player_spawned", function() driven = nil; M.hangUp() end)
  vh.on_stop(function() if who and #my.things > 0 then save() end end)
  return M
end
