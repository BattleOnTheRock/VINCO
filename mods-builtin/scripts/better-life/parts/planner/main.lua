-- Planner: a calendar for all mods, three ideas each morning, six ways with five steps, and a diary that writes itself. Built-in mod
-- of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
--   dates.lua   the calendar: "date_add", "date_drop", "date_ask", and our "date_due" about six real minutes before
--   goals.lua   the ways Home, Work, People, Street, Driving and Collecting, out of what the mods tell each other
--   diary.lua   each game day in a few lines, the last 30 days, planner-diary.txt on request
-- On the phone it is a page of the Browser. Nothing here can be failed: an idea or a date you leave costs nothing.

local ID = "planner"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log(string.format("planner: " .. (...), select(2, ...))) end
local cfg = {remind = true, warn = 6, ideas = true, diary = true}      -- the page's settings, filled below
local page, calendar, ways, book = vh.page("Planner"), vh.page("Calendar"), vh.page("Ways"), vh.page("Diary")

local function busy() return vh.paused() or not S.me() or not S.alive(S.me()) or (vh.has("mission") and vh.mission() ~= false) end
local diary, dates, goals
local H = {ID = ID, cfg = function() return cfg end, log = log, busy = busy}
function H.over(d, how)
  if how == "kept" then diary.line("Kept a date: " .. d.title)
  elseif how == "missed" then diary.line("Missed a date: " .. d.title) end
  log("date over: %s (%s)", d.title, how)
end
dates = load(vh.read_file("dates.lua"), "=dates")()(vh, S, H)
H.metres = dates.metres
diary = load(vh.read_file("diary.lua"), "=diary")()(vh, S, H)
function H.done(way, step, words, title)
  diary.line("Goal reached: " .. words)
  vh.note{kind = "receipt", title = way.name .. ", step " .. step .. " of 5", text = title and "You are now called: " .. title or words}
end
goals = load(vh.read_file("goals.lua"), "=goals")()(vh, S, H)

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
local function morning()                          -- from six o'clock on, once for each game day, when nothing else is going on
  if ideas.day == S.day() or S.hour() < 6 or not S.free() then return end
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
  for i, r in ipairs(diary.list()) do
    book:section((i == 1 and "Today, " or "") .. r.date)
    for _, l in ipairs(diary.words(r)) do book:info(l) end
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
page:section("More")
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
fillCalendar() fillWays() fillBook()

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
    local d = dates.all()[1]
    if d then add({kind = "section", text = "Next date"}); add({text = d.title, sub = dates.when(d), right = dates.mins(d), act = d.at and "lead:" .. d.key or "dates"}) end
    add({kind = "section", text = "More"})
    add({text = "Calendar", right = tostring(#dates.all()), act = "dates"})
    add({text = "Ways", right = goals.total() .. " of 30", act = "ways"})
    add({text = "Diary", right = tostring(diary.count()), act = "diary"})
  elseif view == "dates" then
    for i, d in ipairs(dates.all()) do if i <= 20 then add({text = d.title, sub = dates.when(d), right = dates.mins(d), act = d.at and "lead:" .. d.key or "dates"}) end end
    if #dates.all() == 0 then add({kind = "text", text = "No dates."}) end
  elseif view == "ways" then
    if goals.title() then add({kind = "text", text = "You are called: " .. goals.title()}) end
    for _, w in ipairs(goals.WAYS) do
      local t, part = goals.next(w)
      add({kind = "bar", text = w.name .. ", " .. goals.steps(w) .. " of 5", value = part, right = t and string.format("%d %%", math.floor(part * 100)) or "all done"})
      if t then add({kind = "text", text = t}) end
    end
  else
    for i, r in ipairs(diary.list()) do
      if i > 30 or #items > 76 then break end
      add({kind = "section", text = (i == 1 and "Today, " or "") .. r.date})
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
  elseif act:find("^lead:") then local d = dates.find(act:sub(6)); if d then dates.lead(d) end
  elseif act == "today" or act == "dates" or act == "ways" or act == "diary" then view = act end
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

local last, lastAt, round = nil, 0, 0
local function watch()                            -- every two seconds
  local p = S.me()
  if not p or vh.paused() then return end
  round = round + 1
  local here, now = S.pos(p), vh.ticks()
  dates.watch(p)
  if diary.turn(S.day()) then fillBook() end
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
