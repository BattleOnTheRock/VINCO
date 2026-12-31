-- Two lives. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0). In testing: nobody has seen it in the game yet.
-- Jason and Lucia each have a day of their own:
--   the change     whose.lua sees who you are, once a second, by the model. After an hour of the game or more away, three lines tell what the
--                  other one did (day.lua). Not in a mission: then it waits, two minutes at most. A mod may put one of its own into them
--                  ("life_news" {to, text}); "life_news_kept" says that it is among them
--   favours        money, groceries (event "groceries", for Needs), a parcel with bandages (vh.give_item) and a word before a judge
--                  (event "vouch_ask" -> "vouch"). They take time, and the other one can say no
--   the money      nobody's wallet can be opened from outside. So the sum is written down (due) and booked the next time you play the one who
--                  paid. What was in their pocket when you left them (purse) decides whether they can pay at all
--   the other way  now and then the other one asks you, by the rule of all mods for things that come uninvited
--   in the city    city.lua: the one you do not play stands somewhere, can be met, comes along and takes a lift (own switch, off)
--   their names    what you did as each of them (event "deed"): a word for it on the page
-- Home, shops, friends and the dog are shared: those parts keep them once. A costume is no other person.
local ID = "two-lives"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local D = load(vh.read_file("day.lua"), "=day")()(vh)
local NAMES = {jason = "Jason", lucia = "Lucia"}
local FOOD = 40
local GAUZE = 0xA059B91C
local BAG = {{id = "bread", name = "bread", n = 2}, {id = "potatoes", name = "potatoes", n = 2}, {id = "snacks", name = "snacks", n = 2}}      -- names of the larder in Needs
local page = vh.page("Two lives")
local cfg = {}
local my = vh.store.get("lives", {})             -- for both: {near, asked = day, favour, jason = {...}, lucia = {...}}
my.near = tonumber(my.near) or 60
for id in pairs(NAMES) do
  if type(my[id]) ~= "table" then my[id] = {} end
  local l = my[id]                               -- {day, minute, hour, purse, due, owes, points, deeds, earned, worked, wanted, word}
  for _, k in ipairs({"due", "owes", "points", "deeds", "earned"}) do l[k] = tonumber(l[k]) or 0 end
end
local facts = {}
local waiting                                    -- three lines that wait for a quiet moment: {who, till, lines}
local build
local function save() vh.store.set("lives", my) end
local function log(...) vh.log("two-lives: " .. string.format(...)) end
local function me() local w = whose.now() return NAMES[w] and w or nil end
local function other(w) w = w or me() return w == "jason" and "lucia" or w == "lucia" and "jason" or nil end
local function nearer(by) my.near = math.max(0, math.min(100, my.near + by)) end
local function money(v) return "$" .. math.floor(v + 0.5) end
local function notNow()                          -- why S.free() says no: every no has its reason
  if vh.has("mission") and vh.mission() ~= false then return "Not in a mission" end
  if S.me() and (tonumber(vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me())) or 0) > 0 then return "Not while the police are after you" end
  return "Not now"
end

-- ---------------------------------------------------------------------------------------------------- the money between the two
local function book(who)                         -- what was written down for the one you play now
  local l = my[who]
  local due = math.floor(l.due)
  if due == 0 then return end
  if due > 0 then
    if not vh.cash_add(math.min(due, 5000)) then return end
    l.due = due - math.min(due, 5000)
    vh.emit("income", {from = ID, what = "from " .. NAMES[other(who)], sum = math.min(due, 5000), kind = "gift"})
    local lent = (tonumber(l.lent) or 0) > 0      -- what you asked them for is no money that comes back
    if lent then l.lent = math.max(0, l.lent - math.min(due, 5000)) end
    vh.notify(NAMES[other(who)] .. (lent and " lent you " or " gave you back ") .. money(math.min(due, 5000)))
  else
    local pay = math.min(-due, math.floor(vh.cash() or 0), 5000)
    if pay <= 0 or not vh.cash_take(pay) then return end
    l.due = due + pay
    vh.emit("expense", {from = ID, what = "for " .. NAMES[other(who)], sum = pay})
    vh.notify(money(pay) .. " are gone: you helped " .. NAMES[other(who)])
  end
  log("%s: %d booked, %d still open", who, due, l.due)
  save()
end
local function charge(sum)                       -- the other one pays for you: theirs is less, and you owe it
  local w, o = me(), other()
  my[o].due, my[o].purse = my[o].due - sum, math.max(0, (my[o].purse or 0) - sum)
  my[w].owes = my[w].owes + sum
end
local function giveBack()
  local w, o = me(), other()
  if not w then return end
  local sum = math.min(my[w].owes, math.floor(vh.cash() or 0), 5000)
  if my[w].owes <= 0 then return vh.notify("You owe nothing") end
  if sum <= 0 or not vh.cash_take(sum) then return vh.notify("You have no cash on you") end
  my[w].owes, my[o].due = my[w].owes - sum, my[o].due + sum
  my[o].purse = (my[o].purse or 0) + sum
  vh.emit("expense", {from = ID, what = "back to " .. NAMES[o], sum = sum})
  nearer(6)
  save()
  vh.notify(NAMES[o] .. ": \"" .. "Thank you. We are good" .. "\"")
  build()
end

-- ---------------------------------------------------------------------------------------------------- favours
local FAVOUR = {
  money = {text = "Can you lend me some money?", hours = 0},
  food = {text = "Can you do the shopping?", hours = 2, cost = FOOD},
  parcel = {text = "Fetch a parcel for me", hours = 3, cost = 30},
  word = {text = "Speak for me in court", hours = 0},
}
local ORDER = {"money", "food", "parcel", "word"}
local owed = 0                                   -- what you owe by Economy
local function sumOf(kind) return kind == "money" and math.max(100, math.min(1000, owed > 0 and math.ceil(owed / 50) * 50 or 250)) or FAVOUR[kind].cost or 0 end
local function needs() return vh.has("better.running") and vh.better.running("needs") == true end      -- without that part nobody keeps a kitchen
local function why(kind)                         -- why the other one says no, or nil
  local w, o = me(), other()
  if not w then return "The menu cannot tell whom you play" end
  if not S.me() or not S.free() then return notNow() end
  if not my[o].minute then return "You have not played the other one yet" end
  if kind == "food" and not needs() then return "Switch on the part Needs, it keeps the kitchen" end
  if my.favour then return "One favour at a time" end
  if my.asked == S.day() then return "Once a day is enough" end
  if my.near < 25 then return "Not after everything. Do something for them first" end
  if my[w].owes >= 1500 then return "You still owe " .. money(my[w].owes) end
  local sum = sumOf(kind)
  if sum > 0 and (my[o].purse or 0) < sum then return "They do not have that much on them" end
  if kind == "word" and my[w].word then return "They have promised it already" end
end
-- A favour that is on its way stands in the Planner, for the one who asked: "date_add" when it is due, "date_drop" when it is there
-- or off. The Planner asks again with "date_ask" (at its start, after a load).
local WHEN = {food = "brings the shopping", parcel = "brings your parcel"}
local function date()
  local f = my.favour
  if f and WHEN[f.kind] and cfg and cfg.dates and me() == f.who and tonumber(f.till) then
    S.date("favour", NAMES[other(f.who)] .. " " .. (vh.translate and vh.translate(WHEN[f.kind]) or WHEN[f.kind]), f.till // 1440, f.till % 1440 // 60)
  else S.undate("favour") end
end
vh.on("date_ask", function() if my.favour then date() end end)
local function arrive(f)
  local w = f.who
  if f.kind == "food" and not needs() then       -- the part Needs was switched off meanwhile
    vh.notify("The shopping got lost. You owe nothing for it")
    my[w].owes, my[other(w)].due = math.max(0, my[w].owes - f.sum), my[other(w)].due + f.sum
  elseif f.kind == "food" then
    vh.emit("groceries", {list = BAG, where = "home"})
    vh.notify(NAMES[other(w)] .. ": \"" .. "The shopping is in your kitchen" .. "\"")
  elseif f.kind == "parcel" then
    local ok, no = nil, "an older menu"
    if vh.has("give_item") then ok, no = vh.give_item(GAUZE, 2) end
    if ok then vh.notify(NAMES[other(w)] .. ": \"" .. "Your parcel. Bandages? What are you up to?" .. "\"")
    else log("the parcel did not come: %s", tostring(no)) vh.notify("The parcel got lost. You owe nothing for it") my[w].owes = math.max(0, my[w].owes - f.sum) my[other(w)].due = my[other(w)].due + f.sum end
  end
end
local function ask(kind)
  local no = why(kind)
  if no then return vh.notify(no) end
  local w, o, f = me(), other(), FAVOUR[kind]
  local sum = sumOf(kind)
  if sum > 0 then charge(sum) end
  my.asked = S.day()
  nearer(-6)
  if kind == "money" then
    local ok, no = vh.cash_add(sum)
    if not ok then my[o].due, my[o].purse, my[w].owes = my[o].due + sum, (my[o].purse or 0) + sum, my[w].owes - sum my.asked = nil nearer(6) return vh.notify(type(no) == "string" and no ~= "" and no or "Your wallet is full") end
    vh.notify(NAMES[o] .. ": \"" .. "Here. Do not make a habit of it" .. "\"")
  elseif kind == "word" then
    my[w].word = S.day()
    vh.notify(NAMES[o] .. ": \"" .. "I will tell them who you really are" .. "\"")
  else
    my.favour = {kind = kind, who = w, sum = sum, till = S.minute() + f.hours * 60}
    date()
    vh.notify(NAMES[o] .. ": \"" .. "Give me some hours" .. "\"")
  end
  log("%s asks %s: %s, %d", w, o, kind, sum)
  save()
  build()
end
vh.on("vouch_ask", function(_, v)                -- before a judge, once, when it was promised
  local w = me()
  if not w or type(v) ~= "table" or not my[w].word then return end
  if S.day() - my[w].word > 7 or S.day() < my[w].word then my[w].word = nil return save() end
  my[w].word = nil
  save()
  vh.emit("vouch", {id = v.id, list = {{name = NAMES[other(w)], from = ID, trust = math.floor(my.near)}}})
end)

-- the other one asks you
local WISH = {
  {text = "I have no time for the shopping. Can you go? It is $40", cost = FOOD, yes = "You are the best", no = "All right, then I go myself", food = true},
  {text = "Lend me $100. You get it back", cost = 100, yes = "I owe you one", no = "Forget that I asked", loan = true},
  {text = "Was I wrong yesterday? Be honest", cost = 0, yes = "Thank you. That helps", no = "I thought so"},
}
local function wish(now)
  local w, o = me(), other()
  if not w or not my[o].minute or my.wished == S.day() or S.hour() < 8 or not S.mayCall() then return end
  local q = WISH[(S.day() + (w == "jason" and 1 or 0)) % #WISH + 1]
  if q.cost > 0 and (vh.cash() or 0) < q.cost * 2 or q.food and not needs() then return end
  my.wished = S.day()
  S.called()
  vh.call{name = NAMES[o], text = q.text, yes = q.cost > 0 and "All right" or "You were right", no = q.cost > 0 and "Not today" or "A little", seconds = 25, on_answer = function(id)
    if me() ~= w then return end
    if id == "yes" and q.cost > 0 and not vh.cash_take(q.cost) then id = "no" end
    if id == "yes" then
      if q.cost > 0 then vh.emit("expense", {from = ID, what = "for " .. NAMES[o], sum = q.cost, kind = q.food and "food" or nil}) end
      if q.food then vh.emit("groceries", {list = BAG, where = "home"}) end
      if q.loan then my[o].due, my[o].owes, my[o].lent = my[o].due + q.cost, my[o].owes + q.cost, (tonumber(my[o].lent) or 0) + q.cost end
      nearer(10)
    elseif id == "no" then nearer(q.cost > 0 and -3 or 3) end
    if id == "yes" or id == "no" then vh.notify(NAMES[o] .. ": \"" .. (vh.translate and vh.translate(q[id]) or q[id]) .. "\"") end
    save()
  end}
end

-- ---------------------------------------------------------------------------------------------------- in the city
local City = load(vh.read_file("city.lua"), "=two-lives-city")()(vh, {S = S, me = me, other = other, names = NAMES, my = function() return my end, nearer = nearer, save = save, log = log, giveBack = giveBack, notNow = notNow,
  cfg = function() return cfg end, lines = function() return D.lines{who = other(), hours = 5, hour = S.hour(), day = S.day(), facts = {storm = facts.storm, holiday = facts.holiday, near = my.near, owes = 0}} end})
vh.every(1000, function() City.tick() end)

-- ---------------------------------------------------------------------------------------------------- the change
local nextBook = 0                               -- when what is written down for you is tried again (see the timer below)
local dirty = false                              -- something was counted (a deed, an income) and is not in the store yet
local function keep(now)                         -- what is known of the one you play, every five seconds
  local w = me()
  if not w then return end
  local l = my[w]
  local hour, day, purse = S.hour(), S.day(), math.floor(vh.cash() or 0)
  local wanted = (vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) or 0) > 0 or nil
  local changed = now or dirty or l.hour ~= hour or l.day ~= day or l.purse ~= purse or l.wanted ~= wanted or not l.minute
  l.minute, l.day, l.hour, l.purse, l.wanted = S.minute(), day, hour, purse, wanted
  if changed then dirty = false save() end       -- the minute alone is no reason to write a file every five seconds: it is at most an hour old in the store
end
local function tell()
  local t = waiting
  waiting = nil
  vh.note{kind = "info", title = NAMES[t.who], text = table.concat(t.lines, ". ") .. ".", seconds = 16}
  log("%s, away for %d hours", t.who, t.hours)
end
whose.turn(function(who, was)
  waiting = nil
  City.turn()
  date()                                           -- the favour of the other one is not this one's appointment
  if not NAMES[who] then return build() end
  local l = my[who]
  local now = S.minute()
  local away = l.minute and now - l.minute or 0
  if my.near < 60 then nearer(2) end
  if cfg.tell and away >= 60 then
    waiting = {who = who, till = vh.ticks() + 120000, hours = away // 60, from = vh.ticks() + 4000,
      lines = D.lines{who = who, hours = away // 60, hour = S.hour(), day = S.day(), facts = {storm = facts.storm, holiday = facts.holiday, wanted = l.wanted, worked = l.worked == S.day() or l.worked == S.day() - 1, near = my.near, owes = my[other(who)].owes}}}
  end
  l.wanted = nil
  nextBook = vh.ticks() + 60000
  vh.after(6000, function() if me() == who then book(who) keep(true) build() end end)
  build()
end)
vh.on("life_news", function(_, v)                -- what they did together, or the one without the other, told by the mod that knows of it
  if type(v) ~= "table" or type(v.text) ~= "string" or v.text == "" or #v.text > 200 or not waiting or v.to ~= waiting.who then return end
  table.insert(waiting.lines, 2, (v.text:gsub("%.$", "")))
  while #waiting.lines > 3 do table.remove(waiting.lines, 3) end
  vh.emit("life_news_kept", {["for"] = v.from, to = v.to})
end)
vh.every(5000, function()
  if not S.me() or not S.alive(S.me()) or whose.look() ~= whose.now() then return end      -- in the middle of a change nothing is written down
  keep()
  -- What is written down for you was booked once, six seconds after a change: a full wallet, an empty pocket or more than $5,000
  -- left the rest waiting for the next change. It is tried again every minute, as the neighbours do with what they keep for you.
  if vh.ticks() >= nextBook then
    nextBook = vh.ticks() + 60000
    local w = me()
    if w and math.floor(my[w].due) ~= 0 and S.free() then book(w) build() end
  end
  local f = my.favour
  if f and (S.minute() >= f.till or S.minute() < f.till - 1440) then
    if S.minute() < f.till - 1440 then               -- the clock was set back: it never happened, and neither did what it cost
      if (tonumber(f.sum) or 0) > 0 and NAMES[f.who] then my[f.who].owes, my[other(f.who)].due = math.max(0, my[f.who].owes - f.sum), my[other(f.who)].due + f.sum end
      my.favour = nil date() save() build()
    elseif me() == f.who and S.free() then my.favour = nil date() arrive(f) save() build() end
  end
  if cfg.wish then wish() end
end)
vh.every(1000, function()
  if not waiting or vh.ticks() < waiting.from then return end
  if vh.ticks() > waiting.till then waiting = nil elseif S.free() then tell() end
end)
vh.on("storm_state", function(_, v) facts.storm = type(v) == "table" and v.state == "on" or nil end)
vh.on("city_day", function(_, v) facts.holiday = type(v) == "table" and v.holiday or nil end)
vh.on("economy", function(_, v) if type(v) == "table" then owed = tonumber(v.owe) or 0 end end)
vh.on("job_over", function() if me() then my[me()].worked = S.day() dirty = true end end)
vh.on("income", function(_, v) if me() and type(v) == "table" and v.from ~= ID then my[me()].earned = my[me()].earned + math.max(0, tonumber(v.sum) or 0) dirty = true end end)
vh.on("deed", function(_, v)
  local w = me()
  if not w or type(v) ~= "table" or v.seen == "nobody" then return end
  my[w].points, my[w].deeds = math.max(-100, math.min(100, my[w].points + (tonumber(v.points) or 0))), my[w].deeds + 1
  dirty = true
end)
vh.on("day_ask", function()
  local w = me()
  if w and my[w].owes > 0 then vh.emit("day_line", {from = "Two lives", text = "you owe " .. NAMES[other(w)] .. " " .. money(my[w].owes)}) end
end)

-- ---------------------------------------------------------------------------------------------------- the phone and the page
vh.on("contacts_ask", function()
  local w, o = me(), other()
  local list = {}
  if w then
    local acts = {}
    for _, k in ipairs(ORDER) do acts[#acts + 1] = {act = k, text = FAVOUR[k].text, right = sumOf(k) > 0 and money(sumOf(k)) or nil, why = why(k)} end
    if cfg.city then acts[#acts + 1] = {act = "where", text = "Where are you?", why = City.why()} end
    if my[w].owes > 0 then acts[#acts + 1] = {act = "back", text = "Give the money back", right = money(my[w].owes)} end
    list[1] = {id = "other", name = NAMES[o], sub = my.favour and "On the way for you" or my[w].owes > 0 and "You owe " .. money(my[w].owes) or "Your other half", acts = acts}
  end
  vh.emit("contacts", {from = ID, list = list})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "back" then giveBack() elseif v.act == "where" then City.where() elseif FAVOUR[v.act] then ask(v.act) end
end)
local function word(l)
  if l.deeds < 3 then return "nobody knows them" end
  return l.points >= 40 and "respected" or l.points >= 10 and "well liked" or l.points <= -40 and "feared" or l.points <= -10 and "talked about, and not kindly" or "one of many"
end
build = function()
  page:clear()
  local w, o = me(), other()
  page:section("Now")
  if not w then page:info("The menu cannot tell whom you play: this needs Jason or Lucia") else
    page:status("You are", function() return me() and NAMES[me()] or "somebody else" end)
    page:status("Between you two", function() return my.near >= 75 and "close" or my.near >= 45 and "good" or my.near >= 25 and "a little cool" or "not talking" end)
    page:status("Money between you", function() local a, b = my[w].owes, my[o].owes return a > 0 and "you owe " .. money(a) or b > 0 and NAMES[o] .. " owes you " .. money(b) or "nobody owes anything" end)
  end
  if w then
    page:status(o == "jason" and "Jason is" or "Lucia is", function() return City.text() end)
    page:action("Where are you?", City.where)
    page:help("In testing, with the switch below. They are at a real place for the hour, and you are led there. Talk to them, take them along or give them a lift.")
  end
  page:section("Their names in the city")
  for _, id in ipairs({"jason", "lucia"}) do page:status(NAMES[id], function() return word(my[id]) .. ", " .. my[id].deeds .. " deeds" end) end
  page:status("Earned so far", function() return NAMES.jason .. " " .. money(my.jason.earned) .. ", " .. NAMES.lucia .. " " .. money(my.lucia.earned) end)      -- counted since 1.0 and shown nowhere
  if w then
    page:section("Ask " .. NAMES[o])
    for _, k in ipairs(ORDER) do page:action(FAVOUR[k].text, function() ask(k) end) end
    page:help("In testing. Once a day. The sum is taken from the other one's pocket the next time you play them, and you owe it.")
    page:action("Give the money back", giveBack)
  end
  page:section("Settings")
  cfg = page:settings({
    {id = "tell", label = "Three lines at the change", default = true, help = "In testing. What the other one did, after an hour of the game or more. Not in a mission."},
    {id = "wish", label = "The other one asks you, too", default = true, help = "In testing. Once a day at most, a question with yes or no."},
    {id = "dates", label = "Favours stand in the Planner", default = true, help = "In testing. With the Planner: the hour at which the shopping or the parcel is due."},
    {id = "city", label = "The other one is out in the city", default = false, help = "In testing, not seen in the game yet, so it is off. Needs Map markers and SETTINGS > Labs > experimental spawning. Never in a mission or with the police after you."},
  })
end
build()
vh.after(8000, function() vh.emit("city_day_ask", {}) end)
vh.on("player_spawned", function() waiting = nil City.stop() end)
vh.on_stop(function() waiting = nil City.stop() save() end)
