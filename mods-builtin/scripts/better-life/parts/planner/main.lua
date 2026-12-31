-- Planner: a calendar for all mods, three ideas each morning, six ways with five steps, and a diary that writes itself. Built-in mod
-- of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
--   dates.lua   the calendar: "date_add", "date_drop", "date_ask", and our "date_due" about six real minutes before
--   goals.lua   the ways Home, Work, People, Street, Driving and Collecting, out of what the mods tell each other
--   money.lua   what a day brought and cost, and a goal of your own, out of the account book of the menu
--   way.lua     the long way: eight chapters with people, choices and an end (way_story.lua: what is told), off until it is begun
--   diary.lua   each game day in a few lines, the last 30 days, planner-diary.txt on request
-- On the phone it is a page of the Browser. Nothing here can be failed: an idea or a date you leave costs nothing.

local ID = "planner"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log(string.format("planner: " .. (...), select(2, ...))) end
local cfg = {remind = true, warn = 6, ideas = true, diary = true}      -- the page's settings, filled below
local page, calendar, ways, book, long = vh.page("Planner"), vh.page("Calendar"), vh.page("Ways"), vh.page("Diary"), vh.page("The long way")

local function busy() return vh.paused() or not S.me() or not S.alive(S.me()) or (vh.has("mission") and vh.mission() ~= false) end
local diary, dates, goals, cash
local H = {ID = ID, cfg = function() return cfg end, log = log, busy = busy, story = function() return vh.has("mission") and vh.mission() ~= false end}
function H.over(d, how)
  if how == "kept" then diary.line("Kept a date: " .. d.title)
  elseif how == "missed" then diary.line("Missed a date: " .. d.title) end
  log("date over: %s (%s)", d.title, how)
end
dates = load(vh.read_file("dates.lua"), "=dates")()(vh, S, H)
H.metres = dates.metres
cash = load(vh.read_file("money.lua"), "=money")()(vh, S, {log = log, line = function(t) diary.line(t) end, done = function(words)
  diary.line("Goal reached: " .. words)
  vh.note{kind = "receipt", title = "Your goal is reached", text = words}
end})
diary = load(vh.read_file("diary.lua"), "=diary")()(vh, S, H, cash)
function H.done(way, step, words, title)
  diary.line("Goal reached: " .. words)
  vh.note{kind = "receipt", title = way.name .. ", step " .. step .. " of 5", text = title and "You are now called: " .. title or words}
end
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)      -- whose day it is; the calendar and the ways belong to both
goals = load(vh.read_file("goals.lua"), "=goals")()(vh, S, H)
local way = load(vh.read_file("way.lua"), "=way")()(vh, S, {ID = ID, whose = whose, goals = goals, note = function(t) if cfg.diary then diary.once(t) end end})
goals.more = way.titles

-- ---------------------------------------------------------------------------------------------------- three ideas for the day
local offers, people, talk, found = {}, {}, {}, nil      -- job offers, people you know, the headlines, places of the map
local ideas = vh.store.get("ideas", {})                  -- {day, list = {{kind, text, sub, ...}}}
if type(ideas) ~= "table" or type(ideas.list) ~= "table" then ideas = {list = {}} end
local askedAt, turn = nil, 0
vh.on("job_offer", function(_, v) if type(v) == "table" and v.ok ~= false and type(v.title) == "string" and #offers < 24 then offers[#offers + 1] = v end end)
vh.on("known", function(_, v) if type(v) == "table" and type(v.list) == "table" then people = v.list end end)
vh.on("headlines", function(_, v) if type(v) == "table" and type(v.list) == "table" then talk = v.list end end)
vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then found = v.list end end)
local WISH = {                                    -- a surprise without any other mod
  "Watch the sun go down from a place by the sea", "Drive somewhere without looking at the map", "Leave the car and walk for a whole hour",
  "Take the first road you have never driven", "Give somebody in the street a kind word", "Go up to the highest place you can find",
}
local function askAll()
  offers, found = {}, nil
  vh.emit("job_ask", {})
  vh.emit("known_ask", {})
  vh.emit("place_find", {["for"] = ID, kinds = {"sight", "fun", "stadium", "church"}, from = 300, to = 6000, most = 24})
  askedAt = vh.ticks()
end
local function spotOf(v)                          -- a place some mod gave: {x, y, z}, or nothing we can lead to
  if type(v) == "table" and tonumber(v.x) and tonumber(v.y) then return {x = v.x + 0.0, y = v.y + 0.0, z = (tonumber(v.z) or 0) + 0.0} end
end
local function make()                             -- a job, a person, a surprise; what no mod can give is left out
  local day, list = S.day() + turn, {}
  local function pick(from) return #from > 0 and from[day % #from + 1] or nil end
  local job = pick(offers)
  if job then
    list[#list + 1] = {kind = "job", text = job.title:sub(1, 60), sub = tonumber(job.pay) and string.format("Work: about $%d", math.floor(job.pay)) or "Work", from = job.from, id = job.id, at = spotOf(job.at)}
  end
  local known = {}
  for _, k in ipairs(people) do if type(k) == "table" and type(k.name) == "string" and k.name ~= "" then known[#known + 1] = k end end
  local who = pick(known)
  if who then
    list[#list + 1] = {kind = "person", text = "Look in on " .. who.name:sub(1, 40), sub = type(who.place) == "string" and who.place:sub(1, 80) or "Somebody you know", at = spotOf(who.at) or spotOf(who.place)}
  end
  local place, news = pick(found or {}), nil
  for _, h in ipairs(talk) do if type(h) == "table" and type(h.text) == "string" and type(h.area) == "string" then news = h break end end
  if news and day % 2 == 0 then list[#list + 1] = {kind = "surprise", text = "See what is going on: " .. news.area:sub(1, 40), sub = news.text:sub(1, 88)}
  elseif place then list[#list + 1] = {kind = "surprise", text = "Go and see: " .. tostring(place.name):sub(1, 48), sub = "Something to see", at = {x = place.x + 0.0, y = place.y + 0.0, z = (tonumber(place.ground) or 0) + 0.0}}
  else list[#list + 1] = {kind = "surprise", text = WISH[day % #WISH + 1], sub = "Just because"} end
  if goals.total() >= 8 then                      -- a new thing the ways open: the next step of one of them
    local open = {}
    for _, w in ipairs(goals.WAYS) do if goals.next(w) then open[#open + 1] = w end end
    local w = pick(open)
    if w then list[#list + 1] = {kind = "way", text = goals.next(w), sub = "Your way: " .. w.name} end
  end
  ideas = {day = S.day(), list = list}
  vh.store.set("ideas", ideas)
  log("ideas for day %d: %d", ideas.day, #list)
end
local function take(i)
  local it = ideas.list[i]
  if not it then return end
  if it.kind == "job" and it.id then
    vh.emit("job_take", {from = it.from, id = it.id})
  elseif it.at then
    dates.lead({key = "idea|" .. i, title = it.text, at = it.at})
  else vh.notify("Planner: " .. it.text) end
  it.taken = true
  vh.store.set("ideas", ideas)
end
-- Home and sleep has a morning report: then the ideas stand in that, and there is no second note. "hold": you sleep or have just woken.
local hold = 0
local function home() return vh.better ~= nil and vh.better.running("home") == true end
vh.on("going_home", function(_, v) if type(v) == "table" and v.how == "sleep" and home() then hold = vh.ticks() + 30000 end end)
vh.on("slept", function(_, v) if type(v) == "table" and (tonumber(v.hours) or 0) > 0 and home() then hold = vh.ticks() + 40000 end end)
vh.on("day_ask", function(_, v)
  if type(v) ~= "table" or v.from ~= "home" or v.ideas ~= true or not cfg.ideas or ideas.day == S.day() or S.hour() < 6 then return end
  askAll()
  vh.after(1200, function()                       -- the answers are here by then
    if ideas.day == S.day() then return end
    askedAt, hold = nil, 0
    make()
    local words = {}
    for _, it in ipairs(ideas.list) do words[#words + 1] = vh.translate(it.text) end
    vh.emit("day_line", {from = "Ideas", text = table.concat(words, ", ")})
  end)
end)
local function morning()                          -- from six o'clock on, once for each game day, when nothing else is going on
  if ideas.day == S.day() or S.hour() < 6 or vh.ticks() < hold or not S.free() then return end
  if not askedAt then return askAll() end         -- the answers come in the next ticks
  if vh.ticks() - askedAt < 1500 then return end
  askedAt = nil
  make()
  if not cfg.ideas then return end
  local today = 0
  for _, d in ipairs(dates.all()) do if d.minute // 1440 == S.day() then today = today + 1 end end
  local words = {}
  for _, it in ipairs(ideas.list) do words[#words + 1] = vh.translate(it.text) end
  vh.note{kind = "info", title = today > 0 and string.format("Good morning. Dates today: %d", today) or "Good morning. Ideas for today", text = table.concat(words, ". ") .. ".", seconds = 12}
end
local function ask()                              -- the key: today as a question
  if busy() then return end
  local options = {}
  for i, it in ipairs(ideas.list) do options[#options + 1] = {id = tostring(i), text = it.text, right = it.kind == "job" and "Work" or nil} end
  local nextDate = dates.all()[1]
  if nextDate then options[#options + 1] = {id = "date", text = nextDate.title, right = dates.when(nextDate), why = not nextDate.at and "This date has no place" or nil} end
  if #options == 0 then return vh.notify("Planner: nothing on the list. The ideas come in the morning") end
  vh.decide{title = "Today", text = "What do you feel like? Leaving it costs nothing.", options = options, confirm = "Let's go", cancel = "Not now", seconds = 40, on_answer = function(id)
    if id == "date" then if dates.find(nextDate.key) then dates.lead(nextDate) end elseif id then take(tonumber(id)) end
  end}
end

-- ---------------------------------------------------------------------------------------------------- a date of your own
local mine = {days = 1, hour = 12, here = true}
local function write(title)
  title = title and title:match("^%s*(.-)%s*$")
  if not title or title == "" then return end
  local day = S.day() + mine.days
  if day * 1440 + mine.hour * 60 <= S.minute() then return vh.notify("Planner: that hour is over already") end
  local p, count = S.me(), (tonumber(vh.store.get("own", 0)) or 0) + 1
  vh.store.set("own", count)
  dates.add({from = ID, id = "own" .. count, title = title, day = day, hour = mine.hour, at = mine.here and p and S.pos(p) or nil})
  vh.notify("Planner: written down")
end

-- ---------------------------------------------------------------------------------------------------- the pages
local shown = ""
local function fillCalendar()
  calendar:clear()
  calendar:section("What is coming")
  local all = dates.all()
  if #all == 0 then calendar:info("Nothing yet. Court, regular customers, rent and other mods write their dates here.") end
  for i, d in ipairs(all) do
    if i > 20 then break end
    calendar:status(i .. ". " .. d.title, function() return dates.when(d) .. ", " .. dates.mins(d) end)
    if d.at then calendar:action("Lead me to " .. i, function() dates.lead(d) end) end
    if d.from == ID then calendar:action("Strike out " .. i, function() dates.drop(d.from, d.id) end) end
  end
  calendar:section("A date of your own")
  calendar:slider("In how many days", 0, 14, 1, mine.days, function(v) mine.days = v end)
  calendar:slider("At what hour", 0, 23, 1, mine.hour, function(v) mine.hour = v end)
  calendar:toggle("With the place where I stand", mine.here, function(on) mine.here = on end)
  calendar:action("Write it down ...", function() vh.ask_text("What is it?", "", write) end)
  calendar:help("Then the planner reminds you, and can lead you back to this place.")
end
local function fillWays()
  ways:clear()
  ways:info("Six ways with five steps each. There is no hurry and no order between them.")
  for _, w in ipairs(goals.WAYS) do
    ways:section(w.name)
    ways:status(w.name .. ": steps done", function() return goals.steps(w) .. " of 5" end)
    if w.needs then ways:help("Counts with: " .. w.needs) end
    ways:status(w.name .. ": next", function() local t, part = goals.next(w); return t and string.format("%s (%d %%)", vh.translate and vh.translate(t) or t, math.floor(part * 100)) or "all done" end)
  end
  ways:section("Your titles")
  local titles, at = goals.titles(), 1
  local names = {"no title"}
  for i, t in ipairs(titles) do names[i + 1] = t; if t == goals.title() then at = i + 1 end end
  ways:choice("What you are called", names, at, function(i) goals.wear(titles[i - 1]) end)
end
local function fillBook()
  book:clear()
  book:action("Save as a text file", function()
    if not vh.has("write_file") then return vh.notify("Diary: this needs the permission to write files") end
    vh.notify(string.format("Diary: %d days written to planner-diary.txt in the folder of the mod", diary.file()))
  end)
  book:help("All days with their lines, in the language of the menu. The file is written anew each time.")
  book:section("How was the day?")
  book:choice("Today was", {"not said yet", "good", "like others", "bad"}, ({good = 2, soso = 3, bad = 4})[diary.today().felt] or 1, function(i) diary.feel(({nil, "good", "soso", "bad"})[i]) end)
  book:action("Write a sentence of your own ...", function() vh.ask_text("What do you want to remember?", "", function(t) if diary.write(t) then vh.notify("Diary: written down") end end) end)
  book:help("In testing. Once a day it calms you to write something down. Up to five sentences a day.")
  for i, r in ipairs(diary.list()) do
    book:section((i == 1 and "Today, " or "") .. diary.head(r))
    for _, l in ipairs(diary.words(r)) do book:info(l) end
  end
end
local function fillLong()                         -- the long way: where it stands, who waits, and what you can do about it
  long:clear()
  local my = way.my()
  if my.state == "off" or my.state == "over" then
    long:info("From a motel room to a house, a firm of your own and something big: eight chapters with people who write, wait somewhere and remember what you said. It is off until you begin.")
    long:help("In testing. A chapter takes one to three evenings. What you own already counts. You can rest or end it at any time and keep everything.")
    long:action(my.state == "over" and "Begin again" or "Begin the long way", way.begin)
  elseif my.paused then
    long:info("The long way rests. Nobody writes, and nobody waits.")
    long:action("Go on with it", function() way.pause(false) end)
    long:help("What you did in the meantime counts all the same.")
  elseif my.state == "on" then
    local ch = way.story.CHAPTERS[my.ch]
    long:section("Chapter " .. my.ch .. " of 8")
    long:info(ch.title)
    long:info(ch.goal)
    if my.phase == "open" then local t, from = way.openText() long:info(from) long:help(t) end
    if my.phase == "rest" then long:info("Nothing to do today. It goes on tomorrow from seven o'clock.")
    elseif my.phase == "ask" then
      long:section("Somebody waits for your answer")
      long:info(way.askText())
      if my.place and not my.hurt[way.whoAsks()] then long:action("Where are you?", way.where) long:help("They stand there and have more to say. You can answer here just as well.") end
      for _, o in ipairs(way.options()) do long:action(o.text, function()
        if not o.right then return way.answer(o.id) end
        vh.decide{title = "The long way", text = o.text, confirm = "Pay " .. o.right, on_answer = function(id) if id then way.answer(o.id) end end}
      end) if o.right then long:help(o.right) end end
    elseif way.ending() == "evening" then
      if my.place then long:action("Lead me to the table", way.where) end
      long:action("Let them write instead", way.letters)
      long:help("It ends just as well. They write what they would have said.")
    else
      long:section("One of these is enough")
      for _, w in ipairs(ch.ways) do
        if way.open(w) then long:status(w.text, function() return (way.wayText(w)) or "-" end)
        else long:status(w.text, function() return "switched off" end) if w.say then long:help("Switch on: " .. w.say) end end
      end
      if way.mayPass() then long:action("Leave this chapter out", way.pass) long:help("Nothing that is on can fulfil it, or it has been open for a week. The people come all the same.") end
    end
    if way.payable() then long:section("Money") long:action("Pay it back", way.settle) long:help(way.money(way.payable())) end
  else
    long:section("The room next door")
    local x, have, nextOne, missing, weeks = way.waiting(), way.house()
    if x then
      long:info(x.text)
      long:action("I pay it", function() way.help(true) end) long:help(way.money(x.cost))
      long:action("Not this time", function() way.help(false) end)
    end
    for _, h in ipairs(have) do long:info(h) end
    if nextOne then long:status(nextOne, function() return way.money(missing) .. " to go" end)
    else long:status("Paid ahead", function() return weeks .. " weeks" end) end
    for _, v in ipairs({100, 1000, 5000}) do long:action("Put " .. way.money(v) .. " into the tin", function() way.tin(v) end) end
    long:help("It pays for things in the house, and later for the house itself. If it is empty, the pool is closed until somebody thinks of it. Nothing else happens.")
  end
  if my.state == "after" or my.state == "over" and my.ended then
    long:section("What it was")
    for _, l in ipairs(way.lines()) do long:info(l) end
  end
  local any = false
  for _, k in ipairs({"ledger", "compass", "key", "photo"}) do
    if my.things and my.things[k] then
      if not any then any = true long:section("What they gave you") end
      long:info(way.story.THINGS[k][1]) long:help(way.story.THINGS[k][2])
    end
  end
  if (my.state == "on" or my.state == "after") then
    long:section("Rest or end")
    if not my.paused then long:action("Rest", function() way.pause(true) end) long:help("Nobody writes or waits until you go on.") end
    long:action("End it ...", function()
      vh.decide{title = "End the long way?", text = vh.translate("Everything you own stays yours, and so do your titles and what they gave you.") .. (my.debt and " " .. vh.translate("Mr Vane takes back the $5,000 he lent you, as far as you have it.") or ""), confirm = "End it", on_answer = function(id) if id then way.stop() end end}
    end)
  end
end
local function sign()                             -- the pages are filled again only when something on them has changed
  local t = {tostring(goals.total()), tostring(goals.title())}
  for _, d in ipairs(dates.all()) do t[#t + 1] = d.key .. d.minute .. d.title .. (d.at and "+" or "") end
  return table.concat(t, "|")
end
page:section("Today")
page:status("Next date", function() local d = dates.all()[1]; return d and d.title .. ", " .. dates.when(d) or "none" end)
for i = 1, 4 do
  page:status("Idea " .. i, function() local it = ideas.list[i]; return it and it.text or "-" end)
end
page:help("They come every morning after six: some work, a person, a surprise. The fourth one comes with eight steps on your ways.")
page:action("What could I do today?", ask)
page:action("Other ideas", function()
  if goals.total() < 3 then return vh.notify("Planner: this opens with three steps on your ways") end
  turn = turn + 1
  ideas.day = nil
  askAll()
end)
page:help("Opens with three steps on your ways.")
page:status("The way to", function() return dates.leading() or "-" end)
page:action("Stop leading me", function() dates.stopLead() end)
page:section("A goal with money")
local want = {sum = 3, days = 2}
local function sums() local t = {} for i, v in ipairs(cash.SUMS) do t[i] = cash.money(v) end return t end
local function times() local t = {} for i, v in ipairs(cash.TIMES) do t[i] = v .. " days" end return t end
page:status("Your goal", function() return cash.goal() and string.format("%s: %s so far, %s", cash.title(), cash.money(cash.about()), cash.left()) or not cash.on and "the menu keeps no account book" or "none" end)
page:choice("Earn", sums(), want.sum, function(i) want.sum = i end)
page:choice("In", times(), want.days, function(i) want.days = i end)
page:action("Set this goal", function() local why = cash.set(cash.SUMS[want.sum], cash.TIMES[want.days]); vh.notify("Planner: " .. (why or "that is your goal now")) end)
page:action("Leave the goal", function() if cash.goal() then cash.leave(); vh.notify("Planner: no goal any more. It cost nothing") end end)
page:help("In testing. What counts is what the mods pay you, less what you pay them for it. The account book has it, also after loading an older save. Leaving it costs nothing.")
page:section("More")
page:link("The long way", long)
page:status("Where it stands", function() local m = way.my() return m.state == "on" and (m.paused and "resting" or "chapter " .. m.ch .. " of 8") or m.state == "after" and "the room next door" or m.state == "over" and "ended" or "not begun" end)
page:link("Calendar", calendar)
page:link("Ways", ways)
page:status("Steps on your ways", function() return goals.total() .. " of 30" end)
page:link("Diary", book)
page:status("Days in the diary", function() return tostring(diary.count()) end)
page:key("planner_today", "What could I do today?", nil, ask)
cfg = page:settings({
  {id = "remind", section = "Settings", label = "Remind me of dates", default = true, help = "A question with the way there. Without it the dates still stand in the calendar."},
  {id = "warn", label = "How long before", min = 3, max = 15, step = 1, default = 6, unit = "min", help = "In real minutes. A game hour takes 2 to 7 of them."},
  {id = "ideas", label = "Good morning with ideas", default = true, help = "One note each game day. The ideas stand on this page in any case."},
  {id = "diary", label = "Keep a diary", default = true},
})
page:action("Forget the diary", function() diary.forget(); fillBook(); vh.notify("Diary: empty again") end)
fillCalendar() fillWays() fillBook() fillLong()

-- ---------------------------------------------------------------------------------------------------- on the phone, as a page of the Browser
local view = "today"
local function site()
  local items = {}
  local function add(it) items[#items + 1] = it end
  if view ~= "today" then add({kind = "button", text = "Back to today", act = "today"}) end
  if view == "today" then
    add({kind = "section", text = "Ideas for today"})
    for i, it in ipairs(ideas.list) do add({text = it.text, sub = it.sub, right = it.taken and "taken" or nil, act = "take:" .. i}) end
    if #ideas.list == 0 then add({kind = "text", text = "They come in the morning."}) end
    if cash.goal() then
      add({kind = "section", text = "Your goal"})
      add({kind = "bar", text = cash.title(), sub = cash.left(), right = cash.money(cash.about()), value = math.max(0, math.min(1, cash.about() / cash.goal().sum))})
    end
    local d = dates.all()[1]
    if d then add({kind = "section", text = "Next date"}); add({text = d.title, sub = dates.when(d), right = dates.mins(d), act = d.at and "lead:" .. d.key or "dates"}) end
    add({kind = "section", text = "More"})
    add({text = "Calendar", right = tostring(#dates.all()), act = "dates"})
    add({text = "Ways", right = goals.total() .. " of 30", act = "ways"})
    add({text = "Diary", right = tostring(diary.count()), act = "diary"})
    add({text = "The long way", right = way.my().state == "on" and way.my().ch .. " of 8" or nil, act = "long"})
  elseif view == "dates" then
    for i, d in ipairs(dates.all()) do if i <= 20 then add({text = d.title, sub = dates.when(d), right = dates.mins(d), act = d.at and "lead:" .. d.key or "dates"}) end end
    if #dates.all() == 0 then add({kind = "text", text = "No dates."}) end
  elseif view == "long" then
    local my = way.my()
    local function text(t) for _, p in ipairs(way.parts(t, 560)) do add({kind = "text", text = p}) end end
    if my.state == "off" or my.state == "over" then
      text("From a motel room to a house, a firm of your own and something big: eight chapters with people who write, wait somewhere and remember what you said. It is off until you begin.")
      add({kind = "button", text = my.state == "over" and "Begin again" or "Begin the long way", act = "way:begin"})
    elseif my.paused then
      text("The long way rests. Nobody writes, and nobody waits.")
      add({kind = "button", text = "Go on with it", act = "way:goon"})
    elseif my.state == "on" then
      local ch = way.story.CHAPTERS[my.ch]
      add({kind = "section", text = ch.title})
      if my.phase == "ask" then
        text(way.askText())
        if my.place and not my.hurt[way.whoAsks()] then add({text = "Where are you?", sub = my.place.name, act = "way:where"}) end
        for _, o in ipairs(way.options()) do add({text = o.text, sub = o.why, right = o.right, confirm = o.right and "Pay " .. o.right .. "?" or nil, act = o.why and "long" or "way:o:" .. o.id}) end
      else
        text(ch.goal)
        if my.phase == "open" then local t, from = way.openText() add({text = from}) text(t) end
        if my.phase == "rest" then add({kind = "text", text = "Nothing to do today. It goes on tomorrow from seven o'clock."})
        elseif way.ending() == "evening" then
          if my.place then add({text = "Lead me to the table", sub = my.place.name, act = "way:where"}) end
          add({kind = "button", text = "Let them write instead", act = "way:write"})
        else
          for _, w in ipairs(ch.ways) do
            local t, off = way.wayText(w)
            local v, need = way.at(w)
            add({kind = "bar", text = w.text, right = t or "switched off", sub = off and "Switch on: " .. off or nil, value = v / need})
          end
          if way.mayPass() then add({kind = "button", text = "Leave this chapter out", act = "way:pass"}) end
        end
      end
      if way.payable() then add({text = "Pay it back", right = way.money(way.payable()), act = "way:settle"}) end
    else
      local x = way.waiting()
      add({kind = "section", text = "The room next door"})
      if x then text(x.text) add({text = "I pay it", right = way.money(x.cost), act = "way:yes"}) add({text = "Not this time", act = "way:no"}) end
      local have, nextOne, missing, weeks = way.house()
      for _, h in ipairs(have) do add({text = h, right = "done"}) end
      if nextOne then add({text = nextOne, right = way.money(missing) .. " to go"}) else add({text = "Paid ahead", right = weeks .. " weeks"}) end
      for _, v in ipairs({100, 1000, 5000}) do add({text = "Put something into the tin", right = way.money(v), act = "way:tin:" .. v}) end
      add({kind = "section", text = "What it was"})
      for _, l in ipairs(way.lines()) do add({kind = "text", text = l}) end
    end
    if (my.state == "on" or my.state == "after") and not my.paused then add({kind = "button", text = "Rest", act = "way:pause"}) end
  elseif view == "ways" then
    if goals.title() then add({kind = "text", text = "You are called: " .. goals.title()}) end
    for _, w in ipairs(goals.WAYS) do
      local t, part = goals.next(w)
      add({kind = "bar", text = w.name .. ", " .. goals.steps(w) .. " of 5", value = part, right = t and string.format("%d %%", math.floor(part * 100)) or "all done"})
      if t then add({kind = "text", text = t}) end
    end
    add({kind = "section", text = "A goal with money"})
    if cash.goal() then add({text = cash.title(), sub = cash.left(), right = cash.money(cash.about())}) add({kind = "button", text = "Leave the goal", act = "leave"})
    elseif cash.why() then add({kind = "text", text = cash.why()})
    else for i, sum in ipairs(cash.SUMS) do if i <= 5 then add({text = "Earn " .. cash.money(sum), sub = "In seven days", act = "earn:" .. i}) end end end
  else
    for i, r in ipairs(diary.list()) do
      if i > 30 or #items > 76 then break end
      if i == 1 and not r.felt then
        add({kind = "section", text = "How was the day?"})
        add({text = "Good", act = "feel:good"}) add({text = "Like others", act = "feel:soso"}) add({text = "Bad", act = "feel:bad"})
      end
      add({kind = "section", text = (i == 1 and "Today, " or "") .. diary.head(r)})
      local lines = diary.words(r)
      for k, l in ipairs(lines) do lines[k] = vh.translate(l) end      -- each by itself: put together nobody would know the text
      add({kind = "text", text = table.concat(lines, ". "):sub(1, 480)})
    end
  end
  vh.emit("web_site", {from = ID, id = "planner", name = "Planner", about = "Dates, ideas, ways and your diary", items = items})
end
vh.on("web_ask", site)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  local act = tostring(v.act or "")
  if act:find("^take:") then take(tonumber(act:sub(6)))
  elseif act:find("^earn:") then local sum = cash.SUMS[tonumber(act:sub(6)) or 0] if sum then cash.set(sum, 7) end
  elseif act == "leave" then cash.leave()
  elseif act:find("^feel:") then diary.feel(act:sub(6))
  elseif act:find("^lead:") then local d = dates.find(act:sub(6)); if d then dates.lead(d) end
  elseif act:find("^way:") then way.act(act:sub(5)) fillLong()
  elseif act == "today" or act == "dates" or act == "ways" or act == "diary" or act == "long" then view = act end
  site()
end)
vh.on("day_ask", function()
  local d = dates.all()[1]
  if d then vh.emit("day_line", {from = "Planner", text = d.title .. ", " .. dates.when(d)}) end
end)

-- ---------------------------------------------------------------------------------------------------- what the others tell
local function hear(event, fn) vh.on(event, function(_, v) if type(v) == "table" then fn(v) end end) end
hear("deed", diary.deed)
hear("income", diary.income)
hear("job_over", diary.job)
hear("verdict", diary.verdict)
hear("news", diary.news)
hear("trip", diary.trip)
hear("hospital_state", diary.hospital)
hear("custody", diary.custody)
hear("with", diary.with)
hear("storm_state", diary.storm)
hear("diary_line", diary.told)
local JOB = {hired = "Got a steady job", trial_over = "They keep me at work", raise = "Got a raise", sacked = "Lost the job", left = "Quit the job"}
hear("job_change", function(v) if JOB[v.what] then diary.told({text = JOB[v.what]}) end end)

local last, lastAt, round, longSign = nil, 0, 0, ""
local function watch()                            -- every two seconds
  local p = S.me()
  if not p or vh.paused() then return end
  round = round + 1
  local here, now = S.pos(p), vh.ticks()
  dates.watch(p)
  if diary.turn(S.day()) then fillBook() end
  if round % 15 == 1 then diary.lived(whose.now()) end
  if last then
    local d, seconds = S.far(here, last), (now - lastAt) / 1000
    if d > 1 and d < 90 * math.max(1, seconds) and seconds < 10 then      -- faster than that is a jump of the game or the menu
      local car = S.car(p)
      local wheel = car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p
      if wheel then goals.drove(d, seconds) end
      diary.way(d, car ~= nil)
    end
  end
  last, lastAt = here, now
  goals.look()
  way.look()
  local w = way.sign()
  if w ~= longSign then longSign = w; fillLong(); fillWays() end
  if round % 3 == 0 then cash.look() end
  morning()
  if round % 5 == 0 then local a = S.area(here); if a ~= "the city" then diary.area(a) end end
  if round % 30 == 1 then vh.emit("known_ask", {}); vh.emit("places_ask", {}); vh.emit("with_ask", {}) end      -- for the ways; answered by those who are there
  local s = sign()
  if s ~= shown then shown = s; fillCalendar(); fillWays() end
end
vh.every(2000, watch)
vh.every(500, function() if dates.leading() and S.me() then dates.way(S.me()) end end)
vh.every(60000, function() if not vh.paused() then fillBook() end end)
vh.on("player_spawned", function() last = nil end)
