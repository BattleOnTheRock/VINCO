-- City news: a page in the phone's browser on which the city talks about what really happened. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- Every line comes from an event of another mod or from the weather of the game; without an event there is no line. Up to five a
-- day of the game, the weightiest first; three days stay on the page. What nobody saw is not in the paper.
--   who you are   becomes known step by step: somebody, an unknown person in a certain car, a description, your name. Every story
--                 about you that people read adds to it, every quiet day takes a little away.
--   what you can  give an interview, once a day of the game (your name in that part of town goes up or down); make a story
--                 disappear ($500 to 5,000, once in three days); correct a story that is wrong; sell a picture of the place, or something nobody knows; lean on them, which backfires
--   readers       letters under a story about you, and a reporter who rings you up after something big (readers.lua)
--   stories       what goes on for days has one place in the paper and grows (stories.lua, presstexts.lua): two papers tell it, the first line is
--                 sometimes wrong, and what you say to them can come back. The city reacts to it (city.lua)
--   the tip       one a day, and it is true: a job that somebody offers now, or something for sale
--   the week      your numbers, every seven days
--   two lives     the paper is the city's, but what it knows and thinks of you is kept for Jason and for Lucia (whose.lua)
-- Hears: "news", "deed", "offence", "verdict", "job_over", "income", "bounty_paid", "chaos_started", "city_job_done" and the others in PLAIN; for
-- the stories "crime_scene", "crime_scene_find", "crime_scene_quote", "crime_scene_result", "incident_state", "incident_done", "fight_over",
-- "match_over", "storm_state" and "photo".
-- Sends: "headlines" {list = {{text, kind, area, day, side, step}}} once a minute (side and step: about you, and how well they know you), "deed" for interviews and corrections, "day_line" for My day,
-- "mood_of_area" {area, fear, why, till} (city.lua).

local S = load(vh.read_file("stage.lua"), "=stage-news")()(vh, "news")
local TEXT = load(vh.read_file("texts.lua"), "=news-texts")()
local PRESS = load(vh.read_file("presstexts.lua"), "=news-press")()
local MOST, DAYS = 5, 3                            -- lines a day, days on the page
local cfg = {on = true, breaking = true, mistakes = true, weather = true, stories = true, mood = true, front = 1}      -- filled below
local st = vh.store.get("paper", {})
if type(st) ~= "table" then st = {} end
st.items, st.face, st.no = type(st.items) == "table" and st.items or {}, tonumber(st.face) or 0, tonumber(st.no) or 0
local function week(day) return {from = day, lines = 0, good = 0, bad = 0, jobs = 0, earned = 0} end
local tip, lastStory, lastBreaking, dice = nil, -1e9, -1e9, math.random
local function save() vh.store.set("paper", st) end
local function tr(text) return vh.translate and vh.translate(text) or text end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function n(name, ...) return vh.native(name, ...) end
local function mission() return vh.mission and vh.mission() == true end
local stories, city, readers                       -- stories.lua, city.lua, readers.lua, further down

-- ---------------------------------------------------------------- who you are to them
local function step() return st.face >= 80 and 3 or st.face >= 45 and 2 or st.face >= 15 and 1 or 0 end
local function look()                              -- what somebody could tell about you now
  local p = S.me()
  local out = {}
  if not p then return out end
  local car = S.car(p)
  local key = car and vh.model_key and vh.model_key(car)
  local name = key and vh.model_name and vh.model_name(key)
  if type(name) == "string" and #name <= 30 then out.car = name end
  local o = vh.outfit and vh.outfit(p)
  if type(o) == "table" then out.wears = o.uniform and "a person in uniform" or o.mask and "a person with a mask" or o.jacket and "a person in a jacket" or "a person in light clothes" end
  local body = S.who()
  out.name = body == "lucia" and "Lucia" or body == "jason" and "Jason" or nil
  return out
end
local function face(i, l, object)                  -- the words for you in a story: at step I, with the LOOK of that day
  l = l or {}
  if i >= 3 then return l.name or tr("a well-known person") end
  if i == 2 and l.wears then return tr(l.wears) end
  if i >= 1 then
    if l.car then return (tr("an unknown person in a {car}"):gsub("{car}", (l.car:gsub("%%", "%%%%")))) end
    return tr("an unknown person")
  end
  return tr(object and "a stranger" or "somebody")
end
local function words(text, w)                      -- fills the gaps; {who} begins a sentence with a capital letter
  return (text:gsub("(){(%w+)}", function(p, name)
    local v = w[name]
    if not v then return nil end
    if (name == "who" or name == "who2") and (p == 1 or p > 2 and text:sub(p - 2, p - 1):find("^[%.%?!] $")) then v = v:sub(1, 1):upper() .. v:sub(2) end
    return v
  end))
end
local function fill(it)                            -- the finished line, in the language of the menu
  if it.story then return stories.line(it) end
  if it.text then return tr(it.text) end
  local e = TEXT[it.key]
  return words(tr(e and e[it.line] or ""), {who = face(it.step or 0, it.look), who2 = face(it.step or 0, it.look, true), area = it.area or "", job = it.job and tr(it.job) or "", sum = it.sum and "$" .. it.sum or ""})
end

-- ---------------------------------------------------------------- the paper
local function today(day) local t = {} for _, it in ipairs(st.items) do if it.day == day then t[#t + 1] = it end end return t end
local function sorted()                            -- newest day first, the weightiest first
  local t = {}
  for i, it in ipairs(st.items) do t[i] = it end
  table.sort(t, function(a, b) if a.day ~= b.day then return a.day > b.day end if a.weight ~= b.weight then return a.weight > b.weight end return a.no > b.no end)
  return t
end
local function headlines()
  local list = {}
  if cfg.on then for _, it in ipairs(sorted()) do if #list < 8 then list[#list + 1] = {text = fill(it), kind = it.kind, area = it.area, day = it.day, side = it.side, step = it.side ~= 0 and math.max(it.step or 0, it.day == S.day() and 0 or step()) or nil} end end end
  vh.emit("headlines", {list = list})
end
local function breaking(it)
  if not cfg.breaking or vh.ticks() - lastBreaking < 300000 then return end
  lastBreaking = vh.ticks()
  vh.note{kind = "info", title = "Breaking news", text = fill(it), seconds = 8}
end
local function room(day, weight)                   -- is there a place for a line of this weight? A full paper gives up its lightest one
  local now, low = today(day), nil
  if #now < MOST then return true end
  for _, it in ipairs(now) do if not low or it.weight < low.weight or it.weight == low.weight and it.no < low.no then low = it end end
  if low.weight >= weight then return false end
  for i, it in ipairs(st.items) do if it == low then table.remove(st.items, i) break end end
  return true
end
local function count(side)                         -- the week: a story about you
  st.week = st.week or week(S.day())
  st.week.lines = st.week.lines + (side ~= 0 and 1 or 0)
  if side > 0 then st.week.good = st.week.good + 1 elseif side < 0 then st.week.bad = st.week.bad + 1 end
end
local function known(side, seen, fame) st.known = true st.face = clamp(st.face + (fame or ({officer = 20, camera = 15})[seen] or side > 0 and 8 or 10), 0, 100) end      -- one more thing they know of you
-- One line. KEY of texts.lua, or O.text as another mod wrote it. O: weight, area, seen, job, sum, big, you.
local function add(key, o)
  o = o or {}
  if not cfg.on or mission() then return nil end
  local e = key and TEXT[key]
  if not e and not o.text then return nil end
  local day, side = S.day(), o.side or e and e.side or 0
  local you = side ~= 0
  local now, area, weight = today(day), o.area or S.area(), o.weight or 1
  for _, it in ipairs(now) do                      -- the same again: one line, and it weighs more
    if (key and it.key == key and it.area == area) or (o.text and it.text == o.text) then
      it.count, it.weight = (it.count or 1) + 1, math.min(12, it.weight + 1)
      save()
      return it
    end
  end
  if not room(day, weight) then return nil end
  count(side)                                      -- the week counts what stands in the paper: not what found no room, and the same again once
  st.no = st.no + 1
  local it = {no = st.no, day = day, hour = S.hour(), area = area, kind = o.kind or e and e.kind or "city", side = side, weight = weight, key = o.text == nil and key or nil, text = o.text, job = o.job, sum = o.sum, was = o.was, rough = o.rough or nil}
  if e and not o.text then
    st.last = type(st.last) == "table" and st.last or {}
    local line = dice(#e)
    if #e > 1 and st.last[key] == line then line = line % #e + 1 end      -- not the same words as the last time
    it.line, st.last[key] = line, line
  end
  if you then
    it.look, it.step = o.look or look(), step()
    known(side, o.seen, o.fame)
  end
  st.items[#st.items + 1] = it
  save()
  vh.log("news: " .. (key or "from another mod") .. ", weight " .. weight .. (you and ", you are at step " .. it.step or ""))
  if o.big then breaking(it) end
  vh.after(1000, headlines)
  return it
end
local function find(no) for i, it in ipairs(st.items) do if it.no == no then return it, i end end end

-- ---------------------------------------------------------------- the stories that go on
local LINK = {
  S = S, P = PRESS, st = function() return st end, save = save, tr = tr, words = words, face = face, look = look, step = step, room = room, sorted = sorted, breaking = breaking, headlines = headlines, add = add, mission = mission,
  cfg = function(id) return cfg[id] ~= false end, dice = function(k) return dice(k) end,
  about = function(side, seen) count(side) known(side, seen) end,
  verdict = function(result) local e = TEXT["v_" .. tostring(result)] return e and e[1] end,
  deed = function(what, points, area) S.deed(what, {points = points, seen = "witness", area = area}) end,
  car = function(not_this)                         -- another car that stands near: this is what they mix it up with
    local me = S.me()
    for _, c in ipairs(me and vh.nearby_vehicles and vh.nearby_vehicles(80, 16) or {}) do
      local name = vh.model_name and vh.model_name(vh.model_key(c) or 0)
      if type(name) == "string" and name ~= "" and #name <= 30 and name ~= not_this then return name end
    end
  end,
}
function LINK.lied(s)                              -- it stands in the paper that you lied to them
  if s.side == 0 then s.side, s.you = -1, s.met or {step = step(), look = look()} end
  known(-1, nil, 10)
  stories.trust("sober", -2) stories.trust("loud", -1)
  LINK.deed("lied", -3, s.area)
end
city = load(vh.read_file("city.lua"), "=news-city")()(vh, LINK)
LINK.city = city
stories = load(vh.read_file("stories.lua"), "=news-stories")()(vh, LINK)
LINK.stories = stories
stories.mend() city.mend()

-- ---------------------------------------------------------------- what happens in the city
local SAME = {threaten = "threat", report_solved = "report", witness = "report", ["left_wounded"] = "left wounded", car_theft = "car theft"}
local QUIET = {}                                   -- between you and somebody: not for the paper
for w in ("favour listened visit give insult modest forgave verdict case errand warn interview corrected pressed lied proud sorry boast bribe case_solved made_peace"):gmatch("%S+") do QUIET[w] = true end
QUIET["made peace"] = true
local function rough(what) what = what:lower() return what:find("kill", 1, true) ~= nil or what:find("hurting", 1, true) ~= nil or what:find("attack", 1, true) ~= nil or what:find("assault", 1, true) ~= nil or what:find("fight", 1, true) ~= nil end      -- somebody was hurt by it
vh.on("deed", function(_, v)
  if type(v) ~= "table" or type(v.what) ~= "string" then return end
  local points = tonumber(v.points) or 0
  if v.seen == "nobody" and points < 0 and not mission() then      -- you know it, and nobody else does: that is worth something to them
    st.secret = {what = TEXT["s_" .. v.what] and v.what or "other", day = S.day(), area = type(v.area) == "string" and v.area or S.area()}
    return save()
  end
  if v.seen == "nobody" or QUIET[v.what] then return end
  local key = SAME[v.what] or v.what
  if TEXT[key] and TEXT[key].side ~= 0 then
    if points * TEXT[key].side < 0 then key = TEXT[key .. "_bad"] and key .. "_bad" or points < 0 and "bad" or "good" end
  elseif points == 0 then return
  else key = points > 0 and "good" or "bad" end
  lastStory = vh.ticks()
  local o = {seen = v.seen, area = type(v.area) == "string" and v.area or nil, weight = 1 + math.min(8, math.abs(points)), big = math.abs(points) >= 6, points = points, rough = points < 0 and rough(v.what)}
  if stories.mine(key, o) then return end          -- a story of today tells it already
  if cfg.mistakes and TEXT[key].side > 0 then      -- every sixth good deed gets into the paper the wrong way round; you can correct it
    st.good = (tonumber(st.good) or 0) + 1
    if st.good % 6 == 4 then o.was, key = key, "wrong" end
  end
  add(key, o)
end)
local function offence(what, from)
  what = what:lower()
  if what:find("speed", 1, true) then return "speeding" elseif what:find("red ?light") then return "redlight" elseif what:find("hit.and.run") then return "hitrun"
  elseif what:find("robb", 1, true) then return "robbery" elseif what:find("arson", 1, true) or what:find("set.* fire") or what:find("set.* on fire") then return "arson" elseif what:find("car theft", 1, true) or what:find("stolen car", 1, true) then return "car theft" elseif what:find("theft", 1, true) then return "theft"
  elseif what:find("shoot", 1, true) then return "shooting" elseif what:find("threat", 1, true) then return "threat" elseif what:find("fraud", 1, true) then return "fraud" end
  return from:find("^traffic") and "traffic" or "bad"
end
vh.on("offence", function(_, v)
  if type(v) ~= "table" or type(v.what) ~= "string" or v.seen == "nobody" or vh.ticks() - lastStory < 10000 then return end      -- the deed is in the paper already
  lastStory = vh.ticks()
  local grade = clamp(math.floor(tonumber(v.grade) or 1), 1, 3)
  local key = offence(v.what, tostring(v.from))
  if stories.mine(key, {seen = v.seen, rough = rough(v.what)}) then return end
  add(key, {rough = rough(v.what), seen = v.seen, area = type(v.area) == "string" and v.area or nil, weight = grade * 2, big = grade >= 3})
end)
vh.on("verdict", function(_, v)
  if type(v) ~= "table" or type(v.result) ~= "string" or not TEXT["v_" .. v.result] then return end
  if type(v.what) == "string" and stories.verdict(v, offence(v.what, ""), rough(v.what)) then return known(-1, nil, 20) end      -- the end of a story they have told for days
  add("v_" .. v.result, {weight = 6, fame = 20, sum = math.floor(tonumber(v.sum) or 0), big = v.result == "prison"})
end)
vh.on("job_over", function(_, v)
  if type(v) ~= "table" or type(v.title) ~= "string" then return end
  if st.week and v.good then st.week.jobs = st.week.jobs + 1 end
  if v.why == "cut short" then return end          -- called off, and nobody's fault: nothing went wrong that a paper could write about
  local stars = tonumber(v.stars) or v.good and 3 or 1
  if v.good and stars >= 4 or not v.good and stars <= 1 then add(v.good and "job_good" or "job_bad", {job = v.title:sub(1, 40), weight = 3, fame = 5}) end      -- a job as every other is no news
end)
vh.on("income", function(_, v)
  local sum = type(v) == "table" and tonumber(v.sum) or 0
  if sum <= 0 or mission() then return end
  local day = S.day()
  st.week = st.week or week(day)
  st.week.earned = st.week.earned + math.floor(sum)
  if not st.sum or st.sum.day ~= day then st.sum = {day = day, sum = 0} end
  local was = st.sum.sum
  st.sum.sum = was + math.floor(sum)
  if was < 5000 and st.sum.sum >= 5000 then add("big_sum", {sum = st.sum.sum, weight = 3}) end
end)
vh.on("news", function(_, v)
  if type(v) ~= "table" or type(v.text) ~= "string" or v.text == "" or v.from == "news" or stories.has(v) then return end
  add(nil, {text = v.text:sub(1, 120), kind = type(v.kind) == "string" and v.kind or "city", area = type(v.area) == "string" and v.area or nil, weight = v.big and 7 or 2, big = v.big == true})
end)
vh.on("hospital_state", function(_, v) if type(v) == "table" and v.state == (v.who == "player" and "loading" or "driving") then add("ambulance", {weight = 2}) end end)
local PLAIN = {bounty_paid = 3, chaos_started = 3, city_job_done = 1, police_arrest = 2, courier_delivered = 1, taxi_boarded = 1, crew_called = 1, partner_called = 1, pet_called = 1,
  photo_on = 1, race_recording = 1, ride = 1, train_on = 1, world_event_done = 1}
for event, weight in pairs(PLAIN) do
  vh.on(event, function(_, v)
    if event == "ride" and not (type(v) == "table" and v.state == "riding") then return end
    if event == "world_event_done" then            -- the deed comes with it, before or after: that one tells more
      return vh.after(1500, function() if vh.ticks() - lastStory > 5000 then add(event, {weight = weight}) end end)
    end
    add(event, {weight = weight})
  end)
end

-- ---------------------------------------------------------------- the weather, a new day
local function sky()                               -- the weather of the game as one of our words
  local seen = vh.has("weather") and vh.weather()      -- the one one sees; the game's "previous" one can be long gone
  local hash = seen and seen.hash or n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")
  local name = hash and vh.weather_name and vh.weather_name(hash)
  if type(name) ~= "string" then return nil end
  name = name:lower()
  if name:find("mission", 1, true) then return nil end
  for _, w in ipairs({{"thunder", "w_storm"}, {"hurricane", "w_storm"}, {"storm", "w_storm"}, {"hail", "w_storm"}, {"rain", "w_rain"}, {"shower", "w_rain"}, {"drizzle", "w_rain"}, {"fog", "w_fog"}, {"mist", "w_fog"},
    {"sand", "w_storm"},
    {"cloud", "w_cloud"}, {"overcast", "w_cloud"}, {"mixed", "w_cloud"}, {"convection", "w_cloud"}, {"clear", "w_clear"}, {"sun", "w_clear"}, {"high pressure", "w_clear"}, {"haz", "w_clear"}}) do if name:find(w[1], 1, true) then return w[2] end end
end
local function weather()
  if not cfg.weather or not cfg.on then return end
  local w, day = sky(), S.day()
  if not w then return end
  if S.hour() < 7 and w ~= "w_storm" then return end      -- the paper looks out of the window in the morning, not at midnight
  if st.sky and st.sky.day == day then
    if st.sky.w == w then st.sky.since = nil return end
    if w ~= "w_storm" then                         -- the sky has turned: after an hour of the game the line is written anew, it does not get a second one
      st.sky.since = st.sky.since or S.minute()
      if st.sky.w == "w_storm" or S.minute() - st.sky.since < 60 then return end
      for _, it in ipairs(today(day)) do
        if it.kind == "weather" and it.key then it.key, it.line, it.area, it.hour = w, dice(#TEXT[w]), S.area(), S.hour() st.sky = {day = day, w = w} save() headlines() return end
      end
      return
    end
  end
  if w == "w_storm" then for _, it in ipairs(today(day)) do if it.kind == "weather" and (it.text or it.story) then return end end end      -- Storm season has written about it
  st.sky = {day = day, w = w}
  add(w, {weight = w == "w_storm" and 3 or 1})
end
local asking
vh.on("job_offer", function(_, v)
  if asking and type(v) == "table" and v.ok ~= false and type(v.title) == "string" and tonumber(v.pay) and type(v.from) == "string" then
    asking[#asking + 1] = {job = {from = v.from, id = v.id}, title = v.title:sub(1, 50), pay = math.floor(tonumber(v.pay)), place = type(v.place) == "string" and v.place:sub(1, 30) or nil, at = type(v.at) == "table" and v.at or nil}
  end
end)
vh.on("places", function(_, v)
  if not asking or type(v) ~= "table" or type(v.list) ~= "table" then return end
  for _, p in ipairs(v.list) do
    if #asking < 40 and type(p) == "table" and type(p.name) == "string" and p.name:find("^For sale") and tonumber(p.x) then asking[#asking + 1] = {title = p.name:sub(1, 50), at = {x = p.x, y = p.y, z = p.z}} end
  end
end)
local function newTip()                            -- asked for now, so it is true now
  if asking then return end
  asking = {}
  vh.emit("job_ask", {})
  vh.emit("places_ask", {})
  vh.after(1500, function()
    local list = asking or {}
    asking = nil
    tip = #list > 0 and list[dice(#list)] or nil
    if tip then tip.day = S.day() end
  end)
end
local function newDay(day)
  local days = st.day and math.max(1, day - st.day) or 1
  st.day = day
  st.face = clamp(st.face - 3 * days, 0, 100)
  city.newDay(day, days)
  for i = #st.items, 1, -1 do if st.items[i].day <= day - DAYS or st.items[i].day > day then table.remove(st.items, i) end end
  st.week = st.week or week(day)
  if day - st.week.from >= 7 or day < st.week.from then
    st.before = st.week
    st.week = week(day)
    if st.before.lines > 0 or st.before.jobs > 0 then
      vh.emit("mail", {from = "news", sender = "City news", subject = "Your week in the paper", app = "phone.browser", path = "site:news|news",
        text = string.format("Stories about you: %d. Good ones: %d, bad ones: %d. Jobs done: %d. Earned: $%d.", st.before.lines, st.before.good, st.before.bad, st.before.jobs, st.before.earned)})
    end
  end
  stories.newDay(day)
  save()
  weather()
  newTip()
end
local function minute()
  if not S.me() then return end
  local day = S.day()
  if st.day ~= day then newDay(day) else weather() stories.minute() end
  city.minute()
  headlines()
end
-- ---------------------------------------------------------------- Jason and Lucia
-- The city has one paper. How well it knows you, what its two papers think of you, your week and what you did about a story are your own:
-- the plain fields of the store are those of whoever is played (st.who), the other one's wait in st.people. A paper from before 1.0.1 has
-- neither and goes whole to the one who is played first. A story about the other one is a story about somebody (side 0) while you are not them.
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local OWN = {"face", "trust", "week", "before", "sum", "interview", "hush", "hushed", "known", "secret", "sold", "good", "wrote", "rang", "visit"}
local function each(fn)
  for _, it in ipairs(st.items) do fn(it) end
  for _, s in ipairs(type(st.stories) == "table" and st.stories or {}) do fn(s) end
end
local function about(now)                          -- whose stories count as yours; what is new has no name yet and is that of who is played
  each(function(x)
    if x.who == nil or x.who == now then if x.away then x.side, x.away = x.away, nil end
    elseif (tonumber(x.side) or 0) ~= 0 then x.away, x.side = x.side, 0 end
  end)
end
local function persona(now)
  local was = st.who
  if now == nil or now == was then return false end
  if was == nil then st.who = now save() return true end      -- a paper from before, or a new one: it is theirs
  each(function(x) if x.who == nil then x.who = was end end)
  st.people = type(st.people) == "table" and st.people or {}
  local function copy(t) if type(t) ~= "table" then return t end local o = {} for k, v in pairs(t) do o[k] = copy(v) end return o end
  local kept = {}
  for _, k in ipairs(OWN) do kept[k] = copy(st[k]) end
  if was == "you" and not st.taken and st.people[now] == nil then      -- played as somebody else so far: the first of the two takes it over, once
    st.taken = now
    each(function(x) if x.who == "you" then x.who = now end end)
  else
    local mine = type(st.people[now]) == "table" and st.people[now] or {}
    for _, k in ipairs(OWN) do st[k] = mine[k] end
    st.face = tonumber(st.face) or 0
  end
  st.people[was], st.people[now], st.who = kept, nil, now
  about(now)
  if readers then readers.reset() end              -- a reporter on the line rang the other one
  save()
  vh.log(string.format("news: the paper looks at %s now (before: %s), known %d of 100", now, was, st.face))
  return true
end
whose.turn(function(now) persona(now) end)
persona(whose.now())
vh.every(60000, function() about(st.who) minute() end)
vh.after(9000, function() minute() end)

-- ---------------------------------------------------------------- what you can do about it
local function price(it) return clamp(math.floor(S.cost(400 * it.weight) / 100 + .5) * 100, 500, 5000) end
local function hushWait()
  if not st.hush or st.hush > S.day() then return 0 end      -- an older save: that day has not been yet
  return math.max(0, 3 - (S.day() - st.hush))
end
local function worst()                             -- the story you would rather not read
  local w
  for _, it in ipairs(sorted()) do if it.side < 0 and it.key ~= "hushed" and (not w or it.weight > w.weight) then w = it end end
  return w
end
local function hush(it)
  if mission() then return vh.notify("Not during a mission") end
  if not it then return vh.notify("There is no bad story about you") end
  if hushWait() > 0 then return vh.notify("They don't take money again so soon") end
  local sum = price(it)
  if not vh.cash_take(sum) then return vh.notify("That costs $" .. sum) end
  vh.emit("expense", {from = "news", what = "a story less", sum = sum, kind = "dark"})
  local _, i = find(it.no)
  if i then table.remove(st.items, i) end
  local s = it.story and stories.find(it.story)
  if s then stories.hush(s) end
  st.hush, st.hushed, st.face = S.day(), (tonumber(st.hushed) or 0) + 1, clamp(st.face - 10, 0, 100)
  vh.log("news: a story is gone for $" .. sum)
  vh.note{kind = "receipt", text = "The story is gone. Nobody will ask about it", amount = "$" .. sum}
  if st.hushed % 3 == 0 then add("hushed", {weight = 4, fame = 0, area = it.area}) end      -- three times, and it is a story of its own
  save()
  headlines()
end
local function wrong() for _, it in ipairs(sorted()) do if it.key == "wrong" then return it end end end
local function correct(it)
  if not it then return vh.notify("Nothing in the paper is wrong") end
  local e = TEXT.corrected
  it.key, it.was, it.side, it.kind, it.line, it.count = "corrected", nil, 1, e.kind, dice(#e), nil
  S.deed("corrected", {points = 2, seen = "witness", area = it.area})
  save()
  headlines()
  vh.notify("The paper prints a correction")
end
local function topic()                             -- what they want to talk to you about: the weightiest story about you
  for _, it in ipairs(sorted()) do if it.side ~= 0 and it.key ~= "hushed" and it.key ~= "wrong" and it.key ~= "corrected" and not it.asked and not it.interview then return it end end
end
local function interview(loud, about, deny)        -- deny: you say it was somebody else
  if mission() then return vh.notify("Not during a mission") end
  local it = about and find(about.no) or topic()
  if not it then return vh.notify("Nobody wants an interview now") end
  if st.interview == S.day() then return vh.notify("One interview a day is enough") end
  st.interview, it.asked = S.day(), true
  local s = it.story and stories.find(it.story)
  if s then                                        -- it belongs to the story, and stands there
    if not deny then S.deed("interview", {points = it.side > 0 and (loud and 1 or 3) or loud and -4 or 2, seen = "witness", area = it.area}) end
    st.face = clamp(st.face + (loud and 25 or 10), 0, 100)
    stories.told(s, deny and "deny" or loud and "loud" or "calm")
    save()
    return vh.notify(deny and "They write it down. If it is not true, it will come back" or loud and "They wrote down every word. The city knows your face better now" or "A good talk. It is in the paper already")
  end
  local key = it.side > 0 and (loud and "proud" or "modest") or it.side < 0 and (loud and "boast" or "sorry")
  S.deed("interview", {points = ({proud = 1, modest = 3, sorry = 2, boast = -4})[key], seen = "witness", area = it.area})
  local new = add(key, {weight = it.weight + 1, area = it.area, fame = loud and 25 or 10})
  if new then new.interview = true end
  save()
  vh.notify(loud and "They wrote down every word. The city knows your face better now" or "A good talk. It is in the paper already")
end
local function takeTip()
  if not tip or tip.day ~= S.day() then return vh.notify("No tip today") end
  local t = tip
  tip = nil
  if t.at and not t.job then vh.emit("guide_to", {name = t.title, x = t.at.x, y = t.at.y, z = t.at.z, from = "City news"}) return vh.log("news: tip taken, " .. t.title) end
  if not t.job or asking then tip = t return end
  asking = {}                                      -- it was true in the morning: is it still? Whoever offers it says so now
  vh.emit("job_ask", {})
  vh.after(600, function()
    local list = asking or {}
    asking = nil
    for _, x in ipairs(list) do
      if x.job and x.job.from == t.job.from and x.job.id == t.job.id then
        vh.emit("job_take", {from = t.job.from, id = t.job.id})
        return vh.log("news: tip taken, " .. t.title)
      end
    end
    vh.notify("City news: that job is gone. Somebody else was quicker")
    vh.log("news: the tip is not offered any more, " .. t.title)
  end)
end

LINK.topic, LINK.interview = topic, interview
readers = load(vh.read_file("readers.lua"), "=readers")()(vh, LINK)
vh.every(20000, function() if not mission() then readers.minute() end end)
vh.every(1000, function() readers.tick() end)
vh.every(5000, function() city.facts() end)
vh.after(3000, function() city.lines() vh.emit("home_folk_ask", {}) end)
vh.on("talk_ready", function() city.lines() end)
vh.on("player_spawned", function() readers.reset() end)

-- ---------------------------------------------------------------- the page in the phone
local KNOWN = {[0] = "Nobody knows it was you", "They know your car", "They have a description", "They know your name"}
local function tipText()
  if not tip or tip.day ~= S.day() then return nil end
  return tip.job and tr("Help wanted") .. ": " .. tr(tip.title) or tr(tip.title), tip.job and (tip.place and tip.place .. ", " or "") .. "$" .. tip.pay or nil
end
local function front() return cfg.front == 2 and "loud" or "sober" end
local function silence(it)                         -- the row that makes a story disappear
  return {text = "Make this story disappear", right = "$" .. price(it), act = "hush:" .. it.no, why = hushWait() > 0 and "They don't take money again so soon" or nil, confirm = "The paper takes the money, and the story is gone."}
end
local function story(put, it, s)                   -- on the first page: the headline, and what is new; the rest is on its own page
  local x = stories.newest(s, front())
  if not x then return end
  put{text = stories.head(s, x, front()), sub = stories.sub(s), right = x.day == S.day() and #s.parts > 1 and "New" or nil, open = "s" .. s.no}
  put{kind = "text", text = stories.body(s, x, front()), tone = it.side < 0 and "bad" or it.side > 0 and "good" or nil}
end
local function storyPage(it, s, most)              -- both papers, day by day, and what you can do about it
  local out = stories.page(s, most)
  if #s.parts > 0 and stories.price(s) then out[#out + 1] = {text = "Sell them your picture", sub = "You were there with a camera", right = "$" .. stories.price(s), act = "sell:" .. it.no} end
  if topic() == it and st.interview ~= S.day() and it.side < 0 then out[#out + 1] = {text = "Interview: say it was somebody else", act = "deny"} end
  if stories.canPress(s) then out[#out + 1] = {text = "Tell them to drop it", act = "press:" .. it.no, danger = true, confirm = "They may write about that, too."} end
  if it.side < 0 then out[#out + 1] = silence(it) end
  return out
end
local function items()
  local out, day = {}, S.day()
  local function put(t) if #out < 60 then out[#out + 1] = t end end
  local last
  for _, it in ipairs(sorted()) do
    if it.day ~= last then
      last = it.day
      put{kind = "section", text = it.day == day and "Today" or it.day == day - 1 and "Yesterday" or "The day before"}
    end
    local s = it.story and stories.find(it.story)
    if s then story(put, it, s) else put{kind = "text", text = fill(it) .. ((it.count or 1) > 1 and " (" .. it.count .. "x)" or "") , tone = it.side < 0 and "bad" or it.side > 0 and "good" or nil} end
    for _, words in ipairs(cfg.letters ~= false and it.day == day and readers.letters(it) or {}) do put{kind = "text", text = words} end
    if it.key == "wrong" then put{text = "That is wrong: correct it", act = "correct:" .. it.no} end
    if not s and it.side < 0 and it.key ~= "hushed" and it.key ~= "wrong" then
      put(silence(it))
    end
  end
  if #out == 0 then put{kind = "text", text = "Nothing has happened yet. The paper only writes what is true."} end
  local text, right = tipText()
  if text then
    put{kind = "section", text = "Tip of the day"}
    put{text = text:sub(1, 70), sub = right, right = tip.job and "Take it" or "Lead me there", act = "tip"}
  end
  if readers.secret() then put{text = "Tell something nobody knows", sub = "They print it without your name", right = "$" .. readers.pay(), act = "secret"} end
  put{kind = "section", text = "You and the paper"}
  put{kind = "bar", text = KNOWN[step()], value = st.face / 100}
  local it = topic()
  if it and st.interview ~= day then
    put{text = it.side > 0 and "Interview: stay modest" or "Interview: say sorry", act = "calm"}
    put{text = it.side > 0 and "Interview: be proud of it" or "Interview: laugh about it", act = "loud"}
  end
  local mine
  for _, x in ipairs(sorted()) do if readers.may(x) then mine = x break end end
  if mine and cfg.letters ~= false then
    put{kind = "section", text = "Letters to the paper"}
    for _, r in ipairs(readers.rows(mine)) do put(r) end
  end
  local w = st.week or week(day)
  put{kind = "card", text = "This week", fields = {{"Stories about you", tostring(w.lines)}, {"Good ones", tostring(w.good)}, {"Bad ones", tostring(w.bad)}, {"Jobs done", tostring(w.jobs)}, {"Earned", "$" .. w.earned}}}
  if st.before then
    w = st.before
    put{kind = "card", text = "Last week", fields = {{"Stories about you", tostring(w.lines)}, {"Good ones", tostring(w.good)}, {"Bad ones", tostring(w.bad)}, {"Jobs done", tostring(w.jobs)}, {"Earned", "$" .. w.earned}}}
  end
  return out
end
local BYTES = 30000                                -- an event may have 32 KiB: what the first page leaves is for the stories
local function pages(first)
  local out, size = {}, #vh.json.encode(first)
  for _, it in ipairs(sorted()) do
    local s = it.story and stories.find(it.story)
    if s and #s.parts > 0 then
      local most, p, more = 6, nil, nil
      repeat p = storyPage(it, s, most) more = #vh.json.encode(p) most = most - 1 until size + more <= BYTES or most < 1      -- the oldest days go first
      if size + more > BYTES then break end
      out["s" .. s.no], size = p, size + more
    end
  end
  return next(out) and out or nil
end
vh.on("web_ask", function()
  local first = items()
  if cfg.on then vh.emit("web_site", {from = "news", id = "news", name = "City news", about = "What the city talks about today", items = first, pages = pages(first)}) end
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= "news" or type(v.act) ~= "string" then return end
  if mission() then return vh.notify("Not during a mission") end
  local what, no = v.act:match("^(%a+):?(%d*)$")
  local it = tonumber(no) and find(tonumber(no))
  if what == "hush" and it then hush(it) elseif what == "correct" and it and it.key == "wrong" then correct(it) elseif what == "calm" then interview(false) elseif what == "loud" then interview(true) elseif what == "deny" then interview(false, nil, true) elseif what == "secret" then readers.tell() elseif what == "tip" then takeTip()
  elseif it and it.story and (what == "sell" or what == "press") then
    local s = stories.find(it.story)
    if s and what == "sell" then stories.sell(s) elseif s then readers.lean(it) end
  elseif it and (what == "thank" or what == "explain" or what == "joke") then readers.write(it, what) end
end)
vh.on("day_ask", function()
  local it = sorted()[1]
  if cfg.on and it and it.day == S.day() then vh.emit("day_line", {from = "City news", text = fill(it):sub(1, 118)}) end
end)
vh.on_stop(function() readers.reset() city.stop() save() end)

-- ---------------------------------------------------------------- the page in the menu
local page = vh.page("City news")
page:section("Today's paper")
for i = 1, MOST do page:status("Story " .. i, function() local it = sorted()[i] return it and it.day == S.day() and fill(it) or "" end) end
page:help("The same page is in the browser of your phone, with the days before. Every line comes from something that really happened.")
page:status("Tip of the day", function() local a, b = tipText() return a and a .. (b and ", " .. b or "") or "none today" end)
page:action("Follow the tip", takeTip)
page:section("You and the paper")
page:status("What they know of you", function() return KNOWN[step()] end)
page:action("Interview: the calm way", function() interview(false) end)
page:action("Interview: the loud way", function() interview(true) end)
page:help("Once a day of the game. The calm way lifts your name in that part of town. The loud way makes you known, for better or worse.")
page:action("Make the worst story disappear", function() hush(worst()) end)
page:status("What that costs", function() local w = worst() if hushWait() > 0 then return "not again so soon" end return w and "$" .. price(w) or "no bad story" end)
page:help("Once in three days of the game, $500 to $5,000. Do it too often and the paper writes about that.")
page:action("Correct a false report", function() correct(wrong()) end)
page:status("Stories that go on", function() return tostring(stories.count()) end)
page:help("A crime, a fire, a storm or a match has one place in the paper and grows from day to day. Both papers and all the days are on the page in the browser of your phone.")
for _, p in ipairs({"sober", "loud"}) do page:status(PRESS.people[p] .. ", " .. PRESS.papers[p], function() return PRESS.manner[stories.manner(p)] end) end
page:help("Two people write about you: the one is fair, the other wants a headline. How you treat them shows in how they write. Once they know you, they are in your contacts.")
page:action("Tell something nobody knows", function() readers.tell() end)
page:help("What you did and nobody saw. They pay for it and print it without your name, every other day of the game at most.")
page:status("This week", function() local w = st.week return w and w.lines .. " stories, " .. w.good .. " good, " .. w.bad .. " bad" or "no stories yet" end)
cfg = page:settings({
  {id = "on", label = "The paper writes", section = "Settings", default = true, help = "Up to five lines a day of the game. Off: what is there stays, nothing new comes."},
  {id = "breaking", label = "Breaking news on the screen", default = true, help = "Only for something big, every five minutes at most."},
  {id = "mistakes", label = "The paper makes mistakes", default = true, help = "Every sixth good deed is told the wrong way round, and you can correct it. Every third crime is wrong in one thing on the first day."},
  {id = "weather", label = "A line about the weather", default = true},
  {id = "letters", label = "Readers write letters", default = true, help = "Under a story about you. Once a day of the game you can answer them."},
  {id = "stories", label = "Stories that go on for days", default = true, help = "In testing. What is known today, what they find out tomorrow, and how it ends."},
  {id = "front", label = "Which paper is in front", options = {"Leonida Observer", "Vice Flash"}, default = 1, help = "The one is sober, the other is loud. Both tell the same."},
  {id = "mood", label = "The city reacts to the paper", default = true, help = "In testing. After something bad a part of town is afraid for some days, and people talk about it."},
  {id = "visits", label = "A reporter at my door", default = true, help = "In testing. Rarely, at your home, when they know your name and something big is in the paper."},
  {id = "reporter", label = "A reporter calls me", default = true, help = "Only after something big, once they have a description of you, and once a day of the game at most."},
})
page:action("A new paper", function() city.forget() st = {items = {}, face = 0, no = 0}; tip = nil; save(); vh.notify("City news: everything is forgotten") end)
