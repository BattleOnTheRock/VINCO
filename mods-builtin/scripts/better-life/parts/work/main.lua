-- Work: one board for every job, how reliable you are, ranks for all of them, small jobs for a start, and a firm of your own. Built-in
-- mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing: the small jobs have not been seen in the game.
--   the board      a page of the Browser on the phone, and here in the menu. It asks "job_ask", the jobs answer "job_offer", and what you
--                  take goes back as "job_take". Switched off, every job works from its own page as before
--   reliability    0 to 100, over all jobs: a job well done brings 3 or 4, one broken off costs 8. Good offers want a good name
--   ranks          1 to 5. A job that counts its own says so in its offer; for the others we count (3, 8, 16, 30 good jobs)
--   conditions     Police duty wants a clean record, Taxi few points, a pilot and a skipper their licence. A part that is not there
--                  asks for nothing
--   pick of the day  from a reliability of 70: one offer that brings a quarter more, paid by us when it is done with four stars
--   small.lua      crates, sweeping, keeping watch, washing a car, seeing somebody home safely; at rank 5 a firm with helpers
-- Events: "work" {reliability, ranks} every ten seconds, "job_over" and "income" for our own jobs, "docs" (work record; payslips while
-- Economy is silent). Heard: "job_offer", "job_over", "record", "licence", "economy".

local ID = "work"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local KEEP, STEPS = 12, {0, 3, 8, 16, 30}
local NAMES = {"Day labourer", "Steady hand", "Somebody they ask for", "Contractor", "Boss"}
local OPENS = {"", "Keeping watch and washing cars are open to you", "Seeing somebody home safely is open to you", "Large jobs: more to do, more to earn", "You may open a firm with helpers"}
local PICK_FROM, PICK_MORE = 70, 0.25
local cfg
local page = vh.page("Work")
local function log(...) vh.log("work: " .. string.format(...)) end
local function say(text) vh.notify("Work: " .. text) end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function whole(v) return math.floor(tonumber(v) or 0) end
local function money(v) return "$" .. math.floor(v + 0.5) end
local function words(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end

-- ---------------------------------------------------------------------------------------------------- what we remember, for each character
local who, my = nil, nil
local function save() if who then vh.store.set("who_" .. who, my) end end
local function load_()
  local p = S.me()
  if not p then return my end
  local key = string.format("%X", vh.model_key(p) or 0)
  if key == who then return my end
  who = key
  local s = vh.store.get("who_" .. key, nil)
  s = type(s) == "table" and s or {}
  my = {name = clamp(whole(s.name or 50), 0, 100), jobs = {}, list = {}, firm = type(s.firm) == "table" and s.firm or nil, day = tonumber(s.day), pick = words(s.pick, 90), served = s.served == true}
  for id, j in pairs(type(s.jobs) == "table" and s.jobs or {}) do
    if type(j) == "table" and words(id, 40) then my.jobs[id] = {good = math.max(0, whole(j.good)), bad = math.max(0, whole(j.bad)), sum = math.max(0, whole(j.sum)), rank = tonumber(j.rank) and clamp(whole(j.rank), 1, 5) or nil, name = words(j.name, 40)} end
  end
  for _, l in ipairs(type(s.list) == "table" and s.list or {}) do
    if type(l) == "table" and words(l.title, 60) and #my.list < KEEP then my.list[#my.list + 1] = {title = words(l.title, 60), from = words(l.from, 40) or "", pay = math.max(0, whole(l.pay)), good = l.good == true, stars = clamp(whole(l.stars), 0, 5), minutes = math.max(0, whole(l.minutes)), day = whole(l.day)} end
  end
  return my
end
local function jobOf(id)
  local j = my.jobs[id]
  if not j then j = {good = 0, bad = 0, sum = 0}; my.jobs[id] = j end
  return j
end
local function rank(id)                           -- of a job: what it says itself, or what we count
  local j = my and my.jobs[id]
  if not j then return 1 end
  if j.rank then return j.rank end
  local r = 1
  for i = 2, 5 do if j.good >= STEPS[i] then r = i end end
  return r
end

-- ---------------------------------------------------------------------------------------------------- the offers
local offers = {}                                 -- "from|id" -> the offer, and when it came
local TITLE = {taxi = "Taxi fares", courier = "Courier jobs", ["city-jobs"] = "City jobs", ["police-duty"] = "Police duty", ["street-race"] = "Street races", bounty = "Bounty", ["photo-mode"] = "Photo mode",
               business = "Your own shops", work = "Small jobs", ["air-service"] = "Air service", harbour = "Harbour", ["train-driver"] = "Train driver", crew = "Crew"}
vh.on("job_offer", function(_, v)
  if type(v) ~= "table" or not words(v.from, 40) or not (words(v.id, 40) or tonumber(v.id)) or not words(v.title, 60) or not load_() then return end
  local from, id = v.from, tostring(v.id)
  offers[from .. "|" .. id] = {key = from .. "|" .. id, at_ = vh.ticks(), from = from, id = id, title = v.title:sub(1, 60), pay = tonumber(v.pay) and math.max(0, whole(v.pay)) or nil, minutes = tonumber(v.minutes), place = words(v.place, 40),
    at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and v.at or nil, need = words(v.need, 90), ok = v.ok ~= false, why = words(v.why, 80), rank = tonumber(v.rank), ranks = type(v.ranks) == "table" and v.ranks or nil}
  if tonumber(v.rank) and from ~= ID then
    local j = jobOf(from)
    j.rank = clamp(whole(v.rank), 1, 5)
    j.name = type(v.ranks) == "table" and words(v.ranks[j.rank], 40) or nil
  end
end)
local askedAt = -1e9
local function ask() if vh.ticks() - askedAt > 5000 then askedAt = vh.ticks(); vh.emit("job_ask", {}) end end
local function board()                            -- what stands there now, by job and title
  local out, now = {}, vh.ticks()
  for k, o in pairs(offers) do if now - o.at_ > 25000 then offers[k] = nil else out[#out + 1] = o end end
  table.sort(out, function(a, b) if a.from ~= b.from then return (TITLE[a.from] or a.from) < (TITLE[b.from] or b.from) end return a.title < b.title end)
  while #out > 24 do table.remove(out) end
  return out
end

-- ---------------------------------------------------------------------------------------------------- what speaks against it
local record, recordAt, paper, paperAt, eco, ecoAt = nil, -1e9, nil, -1e9, nil, -1e9
vh.on("record", function(_, v) if type(v) == "table" then record, recordAt = v, vh.ticks() end end)
vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then paper, paperAt = v, vh.ticks() end end)
vh.on("economy", function(_, v) if type(v) == "table" then eco, ecoAt = v, vh.ticks() end end)
local function economy() return vh.ticks() - ecoAt < 60000 end
local STATE = {none = "You need a licence for this", suspended = "Your licence is suspended", expired = "Your licence has run out"}
local function licence(kind)                      -- nil: nothing speaks against it
  if vh.ticks() - paperAt < 60000 then return STATE[paper.kinds[kind]] end
  local p = economy() and type(eco.papers) == "table" and eco.papers or nil
  if p and kind == "car" then return p.suspended and STATE.suspended or p.licence == false and STATE.none or nil end
end
local function points() return vh.ticks() - paperAt < 60000 and tonumber(paper.points) or economy() and type(eco.papers) == "table" and tonumber(eco.papers.points) or 0 end
local CONDITION = {
  taxi = function() return licence("car") or points() > 6 and "Too many points on your licence" or nil end,
  courier = function() return licence("car") end,
  ["air-service"] = function() return licence("pilot") end,
  harbour = function() return licence("boat") end,
  ["police-duty"] = function() if vh.ticks() - recordAt < 60000 then return (tonumber(record.open) or 0) > 0 and "Only with a clean record" or record.warrant and "The police are looking for you" or nil end end,
}
local function wants(o) return not o.pay and 0 or o.pay >= 900 and 55 or o.pay >= 500 and 40 or o.pay >= 300 and 25 or 0 end      -- how reliable they want you
local function against(o)
  if not my then return "One moment" end
  if CONDITION[o.from] then local why = CONDITION[o.from]() if why then return why end end
  if my.name < wants(o) then return "They want somebody more reliable (" .. wants(o) .. ")" end
  return not o.ok and (o.why or "Not now") or nil
end

-- ---------------------------------------------------------------------------------------------------- the pick of the day
local function choosePick()                       -- one good offer a day, for somebody they know
  if not my or my.day == S.day() or my.name < PICK_FROM then return end
  local good = {}
  for _, o in ipairs(board()) do if o.pay and not against(o) then good[#good + 1] = o end end
  if #good == 0 then return end
  local o = good[math.random(#good)]
  my.day, my.pick, my.served = S.day(), o.key, false
  save()
  log("pick of the day: %s", o.key)
end
local function isPick(o) return my and my.day == S.day() and my.pick == o.key and not my.served end

-- ---------------------------------------------------------------------------------------------------- taking one, and how it ended
local taken
local small                                       -- small.lua
local function take(o)
  local why = against(o)
  if why then return say(why) end
  taken = {key = o.key, from = o.from, id = o.id, title = o.title, at = vh.ticks(), pick = isPick(o)}
  log("taken: %s, %s", o.key, money(o.pay or 0))
  vh.emit("job_take", {from = o.from, id = o.id})
  if o.from ~= ID then say(o.title .. ". " .. (TITLE[o.from] or o.from) .. " tells you the rest") end
end
vh.on("job_over", function(_, v)
  if type(v) ~= "table" or not words(v.from, 40) or not load_() then return end
  local good, stars, pay = v.good == true, clamp(whole(v.stars or (v.good and 4 or 0)), 0, 5), math.max(0, whole(v.pay))
  local j, before, was = jobOf(v.from), my.name, rank(v.from)
  if good then j.good = j.good + 1 else j.bad = j.bad + 1 end
  j.sum = math.min(1e9, j.sum + pay)
  my.name = clamp(my.name + (good and (stars >= 4 and 4 or 3) or -8), 0, 100)
  table.insert(my.list, 1, {title = words(v.title, 60) or TITLE[v.from] or v.from, from = v.from, pay = pay, good = good, stars = stars, minutes = math.max(0, whole(v.minutes)), day = S.day()})
  while #my.list > KEEP do table.remove(my.list) end
  log("over: %s, %s, %d stars, $%d, reliability %d -> %d", v.from, good and "good" or "broken off", stars, pay, before, my.name)
  if v.from == ID and rank(ID) > was then vh.note{kind = "info", title = "Work", text = "New rank: " .. NAMES[rank(ID)] .. ". " .. OPENS[rank(ID)]} end
  if my.name < 25 and before >= 25 then say("you break off too much. The good offers go to others for a while") end
  if taken and taken.from == v.from then
    if taken.pick and good and stars >= 4 and pay > 0 then      -- the quarter on top
      local more = math.min(300, math.floor(pay * PICK_MORE + 0.5))
      if vh.cash_add(more) then
        my.served = true
        vh.emit("income", {from = ID, what = "pick of the day", sum = more, kind = "wage"})
        vh.note{kind = "receipt", title = "Work", text = "Pick of the day, well done", amount = "+ " .. money(more)}
      end
    end
    taken = nil
  end
  save()
end)

-- ---------------------------------------------------------------------------------------------------- the small jobs
small = load(vh.read_file("small.lua"), "=small")()(vh, S, {ID = ID, say = say, log = log, rank = function() return my and rank(ID) or 1 end, cfg = function() return cfg or {} end, clamp = clamp, money = money,
  my = function() return load_() end, save = save, names = NAMES})
vh.on("job_ask", function()
  if not load_() or vh.has("mission") and vh.mission() then return end
  for _, o in ipairs(small.offers()) do vh.emit("job_offer", o) end
end)
vh.on("job_take", function(_, v) if type(v) == "table" and v.from == ID then small.start(tostring(v.id)) end end)

-- ---------------------------------------------------------------------------------------------------- every ten seconds, and once a second
local toldAt, last = -1e9, nil
local function tell()
  local ranks = {}
  for id in pairs(my.jobs) do ranks[id] = rank(id) end
  ranks[ID] = rank(ID)
  vh.emit("work", {reliability = my.name, ranks = ranks})
end
vh.every(1000, function()
  if not load_() then return end
  local now = vh.ticks()
  if now - toldAt >= 10000 then toldAt = now; tell(); small.settle() end
  if last ~= S.day() then last = S.day(); ask() end      -- a new day: is there a pick
  choosePick()
end)
vh.on("player_spawned", function() taken = nil; small.stop("the game was loaded"); load_() end)
vh.on_stop(function() small.stop("switched off"); save() end)

-- ---------------------------------------------------------------------------------------------------- on the phone
local function rankText(id) local j = my.jobs[id] or {good = 0} return rank(id) .. " of 5" .. (id == ID and ", " .. NAMES[rank(ID)] or j.name and ", " .. j.name or "") end
local function minutes(o) return o.minutes and math.floor(o.minutes) .. " min" or nil end
local function join(...) local out = {} for _, v in ipairs({...}) do if v and v ~= "" then out[#out + 1] = v end end return table.concat(out, ", ") end
vh.on("web_ask", function()
  if not load_() then return end
  ask()
  local items, pages = {{kind = "head", text = "Reliability", right = my.name .. " of 100", sub = my.name >= PICK_FROM and "They know your name" or my.name >= 40 and "People take you" or "Finish what you start"}, {kind = "bar", text = "Your name at work", value = my.name / 100, right = tostring(my.name), tone = my.name < 25 and "bad" or my.name < 50 and "warn" or "good"}}, {}
  if small.running() then items[#items + 1] = {kind = "button", text = "Break off: " .. small.running(), act = "stop", confirm = "Break it off? It costs you eight points of your name."} end
  local head
  for i, o in ipairs(board()) do
    if head ~= o.from then head = o.from; items[#items + 1] = {kind = "section", text = (TITLE[o.from] or o.from) .. ", rank " .. rank(o.from)} end
    local why = against(o)
    items[#items + 1] = {text = o.title, sub = isPick(o) and "Pick of the day, a quarter more" or why or join(minutes(o), o.place), right = o.pay and money(o.pay) or nil, tone = why and "quiet" or isPick(o) and "good" or nil, open = "o" .. i}
    pages["o" .. i] = {{kind = "head", text = o.title, right = o.pay and money(o.pay) or nil, sub = TITLE[o.from] or o.from}, {text = "Takes about", right = minutes(o) or "as long as you like"}, {text = "Your rank", right = rankText(o.from)},
      {text = "They want a reliability of", right = tostring(wants(o)), tone = my.name < wants(o) and "bad" or "good"}, {kind = "text", text = o.need or o.place or "Nothing special is needed."},
      {kind = "button", text = "Take it", act = "take:" .. o.key, why = why}}
  end
  if not head then items[#items + 1] = {kind = "text", text = "Asking around. Look again in a moment."} end
  items[#items + 1] = {text = "Your work record", open = "record"}
  local r = {{kind = "head", text = "Work record", right = my.name .. " of 100"}}
  for id, j in pairs(my.jobs) do if j.good + j.bad > 0 then r[#r + 1] = {text = TITLE[id] or id, sub = j.good .. " done, " .. j.bad .. " broken off", right = "rank " .. rank(id)} end end
  if #r == 1 then r[2] = {kind = "text", text = "Nothing done yet."} end
  pages.record = r
  small.site(items, pages)
  vh.emit("web_site", {from = ID, id = "jobs", name = "Job board", about = "Every job in the city, and your name", items = items, pages = pages})
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not load_() then return end
  local act = tostring(v.act)
  local key = act:match("^take:(.+)$")
  if key then if offers[key] then take(offers[key]) else say("somebody else was faster") end
  elseif act == "stop" then small.stop("broken off") else small.act(act) end
end)
vh.on("docs_ask", function()
  if not load_() then return end
  local items, done, bad = {}, 0, 0
  for _, j in pairs(my.jobs) do done, bad = done + j.good, bad + j.bad end
  items[1] = {kind = "card", text = "Work record", sub = "What employers see", fields = {{"Reliability", my.name .. " of 100"}, {"Jobs done", tostring(done)}, {"Broken off", tostring(bad)}, {"Small jobs", "rank " .. rankText(ID)}}}
  for i, l in ipairs(my.list) do if i <= 8 then items[#items + 1] = {text = l.title, sub = (l.good and l.stars .. " of 5 stars" or "broken off") .. (l.minutes > 0 and ", " .. l.minutes .. " min" or ""), right = money(l.pay), tone = l.good and "good" or "bad"} end end
  local list = {{id = "record", name = "Work record", group = "Work", sub = done .. " jobs done", tone = "good", items = items}}
  local l
  for _, x in ipairs(my.list) do if not l and x.pay > 0 then l = x end end
  if not economy() and l then                      -- Economy writes better ones
    list[2] = {id = "slip", name = "Payslip", group = "Work", sub = l.title, tone = "good", items = {{kind = "card", text = "Payslip", sub = l.title, fields = {{"Work", l.title}, {"Time", l.minutes .. " min"}, {"Stars", l.stars .. " of 5"}, {"Paid", money(l.pay)}}}}}
  end
  vh.emit("docs", {from = ID, list = list})
end)
vh.on("day_ask", function(_, v)
  if not my or type(v) ~= "table" then return end
  local sum, count = 0, 0
  for _, l in ipairs(my.list) do if l.day == S.day() and l.good then sum, count = sum + l.pay, count + 1 end end
  if count > 0 then vh.emit("day_line", {from = "Work", text = count .. (count == 1 and " job, " or " jobs, ") .. money(sum)}) end
end)

-- ---------------------------------------------------------------------------------------------------- in the menu
page:section("Your name at work")
page:status("Reliability", function() return my and my.name .. " of 100" or "-" end)
page:status("Small jobs", function() return my and rankText(ID) or "-" end)
page:status("Doing now", function() return small.running() or "nothing" end)
page:section("The board")
page:info("On your phone: Browser, Job board. Or here, by number.")
local pick = 1
local numbers = {}
for i = 1, 24 do numbers[i] = tostring(i) end
page:choice("Offer number", numbers, pick, function(i) pick = i; ask() end)
page:status("That is", function()
  local o = my and board()[pick]
  return o and join(o.title, o.pay and money(o.pay) or nil, against(o)) or "no offer with that number"
end)
page:action("Take this offer", function()
  if not load_() then return end
  ask()
  local o = board()[pick]
  if o then take(o) else say("asking around. Try again in a moment") end
end)
page:section("Small jobs")
for _, k in ipairs(small.KINDS) do
  page:action(k.title, function() if load_() then small.start(k.id) end end)
  page:help(k.about)
end
page:action("Stop working", function() if small.running() then small.stop("broken off") else say("you are not working") end end)
page:help("A job you break off costs eight points of your name, and what you did until then is not paid.")
small.page(page)
cfg = page:settings({
  {id = "events", label = "Something can happen on the way", section = "Settings", default = true, help = "When you see somebody home: a car behind you, or a stop they want to make. A yes or no at the wheel."},
  {id = "large", label = "Large jobs", default = false, help = "From rank 4: half as much again to do, and more than half as much again to earn."},
})
