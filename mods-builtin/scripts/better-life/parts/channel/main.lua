-- Your channel: known for what you really did. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), a part of Better Life, off until you
-- switch it on. In testing: not seen in the game yet. Nothing of it leaves the computer.
--   a moment     something that happened, told by other mods or seen here: a chase ("wanted_changed" back to 0), a jump (measured here), a race
--                ("income" of Street race and Speed records), "deed", "photo", "case_closed", "riddle_solved", "treasure_found". It can be posted for two days
--   a post       as it was, a bit bigger, or for others. Growth: worth x mood x (8 + 2.4 x root of the followers); the same thing again brings less
--   a sponsor    pays a third at once and the rest when it is done; a broken deal takes the third back
--   anger        1 to 3, one less each day, one answer a day; what helps depends on whether they are right
--   money        advertising once a day, at most $400; a sponsor every few days. Less than a job brings in the same time
-- Money that neither the wallet nor the account takes waits in my.owed (for Jason or for Lucia) and is tried again every 20 s; an advance
-- that never arrived is not asked back. A chase that ended with a load of a save is no escape.
-- crowd.lua has the words. Sent: "income", "expense", "offence" (bragging about a crime), "deed", "news", "diary_line", "web_site".

local ID = "channel"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local W = load(vh.read_file("crowd.lua"), "=crowd")()
local cfg = {fans = true, sponsors = true, anger = true, brag = true}
local page = vh.page("Your channel")
local function log(...) vh.log("channel: " .. string.format(...)) end
local function say(text) vh.notify("Channel: " .. text) end
local function n(name, ...) return vh.native(name, ...) end
local function money(v) return "$" .. math.floor(v + 0.5) end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local dirty, SPONSOR = true, {}
local fill                                        -- the page, at the end
for _, s in ipairs(W.SPONSORS) do SPONSOR[s.id] = s end

local my, owner
local function fetch()
  owner = whose.now()
  my = whose.get("my", function() return {} end)
  if type(my) ~= "table" then my = {} end
  my.followers, my.mood = math.max(0, tonumber(my.followers) or 0), clamp(tonumber(my.mood) or 0, -50, 50)
  for _, k in ipairs({"moments", "posts", "marks", "best", "owed"}) do if type(my[k]) ~= "table" then my[k] = {} end end
  my.day, my.pia, my.offers = tonumber(my.day) or S.day(), tonumber(my.pia) or 0, tonumber(my.offers) or 0
  dirty = true
end
local function save() whose.set("my", my, owner) dirty = true end
fetch()
local function busy() return vh.has("mission") and vh.mission() == true end
local function mood() return my.mood >= 25 and "they love you" or my.mood >= 8 and "friendly" or my.mood > -8 and "mixed" or my.mood > -25 and "cool" or "cold" end
local function number(v) v = math.floor(v); return v >= 10000 and string.format("%d,%03d", v // 1000, v % 1000) or tostring(v) end

-- ---------------------------------------------------------------------------------------------------- moments
local function moment(kind, v, area)
  if busy() or not W.KINDS[kind] then return end
  local d = S.day()
  for i = #my.moments, 1, -1 do                    -- of one kind the best of the day is enough
    local m = my.moments[i]
    if m.kind == kind and m.day == d then if (v or 0) <= m.v then return end table.remove(my.moments, i) end
  end
  table.insert(my.moments, 1, {kind = kind, v = v or W.KINDS[kind].v, area = area or S.area(), day = d, hour = S.hour()})
  my.moments[7] = nil
  save()
  log("a moment: %s, worth %.1f", kind, my.moments[1].v)
  say("this would make a post. It waits for two days")
end
local function count(kind) local c = 0; for i = 1, 4 do if my.posts[i] and my.posts[i].kind == kind then c = c + 1 end end return c end
local function gain(m, tone)                      -- new followers of a post
  local v = m.v * (8 + 2.4 * math.sqrt(my.followers)) * (1 + my.mood / 100) * 0.65 ^ count(m.kind)
  if my.marks.helps then v = v * 1.15 end
  if my.wish == m.kind then v = v * 1.5 end
  if my.anger then v = v * 0.4 end
  return math.floor(v * (tone == "loud" and 1.7 or tone == "kind" and 0.75 or 1))
end
local function storm(cause)
  if not cfg.anger or my.anger then return false end
  my.anger = {cause = cause, level = cause == "rumour" and 2 or 3, day = S.day()}
  my.mood = clamp(my.mood - 10, -50, 50)
  my.lastAnger = S.day()
  vh.note{kind = "alarm", title = W.STORMS[cause].title, text = W.STORMS[cause].text, seconds = 14}
  log("anger: %s", cause)
  return true
end
local deal                                        -- further down
local function post(i, tone, slogan)
  local m = my.moments[i]
  local k = m and W.KINDS[m.kind]
  if not k or not k[tone] then return false end
  local new = gain(m, tone)
  table.remove(my.moments, i)
  my.followers = my.followers + new
  if my.wish == m.kind then my.wish = nil end
  my.mood = clamp(my.mood + (tone == "kind" and 4 or tone == "honest" and 1 or -1), -50, 50)
  local comments = W.COMMENTS[my.anger and "angry" or tone == "honest" and "good" or tone]
  local said = comments[math.random(#comments)]
  table.insert(my.posts, 1, {kind = m.kind, tone = tone, text = k[tone], area = m.area, day = S.day(), new = new, said = said, slogan = slogan and true or nil})
  my.posts[13] = nil
  my.last = S.day()
  vh.note{kind = "info", title = k.name, text = (slogan and slogan .. " " or "") .. said, amount = "+" .. number(new), seconds = 9}
  log("posted %s, %s: +%d, %d now", m.kind, tone, new, my.followers)
  local loud = 0
  for j = 1, 6 do if my.posts[j] and my.posts[j].tone == "loud" then loud = loud + 1 end end
  if tone == "loud" and my.followers > 200 and math.random() < 0.08 + 0.09 * loud then storm("lie")
  elseif m.kind == "job" and tone ~= "kind" and my.followers > 200 then storm("crime") end
  if k.crime and tone ~= "kind" and cfg.brag then      -- the police has a phone, too
    vh.emit("offence", {id = ID .. S.minute(), from = ID, what = "Bragging about a crime", grade = 1, seen = "camera", evidence = m.kind == "job" and 40 or 25, who = "you", fine = S.cost(tone == "loud" and 200 or 100), area = m.area, day = S.day()})
  end
  if slogan and my.deal then my.deal.n = my.deal.n + 1 deal() end
  for _, mark in ipairs({1000, 10000, 50000}) do
    if my.followers >= mark and (my.top or 0) < mark then
      my.top = mark
      S.news("A channel from this city has " .. number(mark) .. " followers now", {kind = "people"})
      vh.emit("diary_line", {from = ID, text = number(mark) .. " people follow what I do. I do not know one of them"})
    end
  end
  save()
  return true
end
local function askPost(i)
  local m = my.moments[i]
  if not m then return end
  local k, s = W.KINDS[m.kind], my.deal and SPONSOR[my.deal.id]
  local options = {{id = "honest", text = "As it was", right = "+" .. number(gain(m, "honest"))}, {id = "loud", text = "A bit bigger", right = "+" .. number(gain(m, "loud"))}, {id = "kind", text = "Give others the credit", right = "+" .. number(gain(m, "kind"))}}
  if s and s.slogan then options[4] = {id = "slogan", text = "As it was, with the slogan", right = my.deal.n .. " of " .. s.n} end
  options[#options + 1] = {id = "drop", text = "Throw it away"}
  vh.decide{title = k.name .. ", " .. m.area, text = k.honest, note = k.crime and "The police reads it as well." or nil, options = options, on_answer = function(id)
    if my.moments[i] ~= m then return end
    if id == "drop" then table.remove(my.moments, i) save() elseif id == "slogan" then post(i, "honest", s.slogan) elseif id then post(i, id) end
  end}
end

-- ---------------------------------------------------------------------------------------------------- sponsors
local function limitText() return vh.units() == "imperial" and "60 mph" or "100 kph" end
local function terms(s) return (s.text:gsub("{}", limitText())) end
local function give(sum, what)
  local ok, why = vh.cash_add(sum)
  if not ok then ok, why = vh.bank_add(sum) end    -- a full wallet
  if not ok then return false, why end
  vh.emit("income", {from = ID, what = what, sum = sum, kind = "wage"})
  return true
end
local function pay(sum, what, first)              -- refused by the wallet and the account: it waits. first: the id of the sponsor whose advance it is
  if sum < 1 then return true end
  local ok, why = give(sum, what)
  if ok then return true end
  log("not paid yet: %s", tostring(why))
  my.owed[#my.owed + 1] = {sum = sum, what = what, first = first}
  while #my.owed > 8 do table.remove(my.owed, 1) end
  say("your money waits until your wallet takes it")
  return false
end
local owedAt = -1e9
local function payOwed()                          -- one at a time, every 20 s
  local o = my.owed[1]
  if not o or vh.ticks() - owedAt < 20000 then return end
  owedAt = vh.ticks()
  if not (tonumber(o.sum) and o.sum >= 1 and o.sum <= 5000) then table.remove(my.owed, 1) return end
  if not give(o.sum, tostring(o.what or "Your channel")) then return end
  table.remove(my.owed, 1)
  vh.note{kind = "receipt", title = tostring(o.what or "Your channel"), text = "The money that waited is yours now.", amount = money(o.sum), seconds = 8}
  save()
end
function deal(how)                                -- is it done, or broken: how = "broken" or "late"
  local d = my.deal
  local s = d and SPONSOR[d.id]
  if not s then my.deal = nil return end
  if how then
    my.deal = nil
    my.mood = clamp(my.mood - 4, -50, 50)
    local back = math.min(d.first, vh.cash() or 0)
    for i = #my.owed, 1, -1 do if my.owed[i].first == d.id then table.remove(my.owed, i) back = 0 end end      -- the advance never arrived: there is nothing to give back
    if back > 0 and vh.cash_take(back) then vh.emit("expense", {from = ID, what = s.name, sum = back, kind = "law"}) else back = 0 end
    vh.note{kind = "receipt", title = s.name, text = how == "late" and "The time is over. They want the advance back." or "That was against the deal. They want the advance back.", amount = "-" .. money(back), seconds = 12}
    if my.followers > 500 then storm("deal") end
    log("the deal with %s is broken: %s", s.id, how)
  elseif d.n >= s.n then
    my.deal = nil
    local paid = pay(d.rest, s.name)
    vh.note{kind = "receipt", title = s.name, text = s.thanks, amount = paid and money(d.rest) or nil, seconds = 12}
    log("the deal with %s is done", s.id)
  end
  save()
end
local function nextSponsor()                      -- the first they have not had, else the one that is longest ago
  local best
  for _, s in ipairs(W.SPONSORS) do
    if my.followers >= s.from then
      local last = my.had and my.had[s.id]
      if not last then return s end
      if S.day() - last > 12 and (not best or last < my.had[best.id]) then best = s end
    end
  end
  return best
end
local function accept()
  local s = my.offer and SPONSOR[my.offer.id]
  if not s or my.deal then return end
  local sum = S.wage(s.pay)
  my.offer = nil
  my.had = my.had or {}
  my.had[s.id] = S.day()
  my.deal = {id = s.id, till = S.day() + s.days, n = 0, first = sum // 3, rest = sum - sum // 3, day = S.day()}
  pay(my.deal.first, s.name, s.id)
  save()
  say("the deal stands. " .. s.name)
end
local function decline() my.offer = nil save() say("they will ask somebody else") end
local function askSponsor()
  local offer = my.offer
  local s = offer and SPONSOR[offer.id]
  if not s then return end
  vh.decide{title = s.name, text = terms(s), note = string.format("%s in all, a third at once. Time: %d days", money(S.wage(s.pay)), s.days), options = {{id = "yes", text = "Take it"}, {id = "no", text = "No, thank you"}}, on_answer = function(id) if my.offer ~= offer then return end if id == "yes" then accept() elseif id == "no" then decline() end end}
end

-- ---------------------------------------------------------------------------------------------------- anger and messages
local function answer(id)
  local a = my.anger
  if not a or a.said == S.day() then return false, "One answer a day is enough" end
  local guilty = W.STORMS[a.cause].guilty
  local text
  if id == "give" then
    local sum = S.cost(200)
    local ok = (vh.cash() or 0) >= sum and vh.cash_take(sum)
    if not ok then return false, "Not enough money" end
    vh.emit("expense", {from = ID, what = "a donation", sum = sum, kind = "law"})
    a.level, my.mood, text = a.level - (guilty and 2 or 1), my.mood + 5, "The money arrives where it should. Some people notice."
    S.deed("donation", {points = 2, seen = "witness"})
  elseif id == "sorry" then
    if guilty then a.level, my.mood, text = a.level - 2, my.mood + 4, "\"That is how you do it\", somebody writes. Many press the heart under it."
    else a.level, my.mood, text = a.level, my.mood - 5, "You have apologised for something you did not do. Now they are sure it was you." end
  elseif id == "explain" then
    if guilty then a.level, my.mood, text = math.min(3, a.level + 1), my.mood - 4, "Every sentence of it is taken apart. You should have kept it shorter."
    else a.level, my.mood, text = a.level - 2, my.mood + 6, "You show where you were that day. The film disappears by the evening." end
  elseif id == "fight" then
    my.followers = math.floor(my.followers * 1.05)
    my.mood = my.mood - 12
    a.level = math.random() < 0.5 and a.level - 1 or math.min(3, a.level + 1)
    text = "Your friends cheer, the others scream. More people are watching than before, and fewer of them like you."
  else text = "You put the phone away. It goes on without you, a little more quietly." end
  my.mood = clamp(my.mood, -50, 50)
  a.said = S.day()
  if a.level <= 0 then my.anger = nil end
  vh.note{kind = "info", title = my.anger and "Still angry" or "It is over", text = text, seconds = 12}
  log("answer %s: anger %d", id, my.anger and my.anger.level or 0)
  save()
  return true
end
local function askAnger()
  local a = my.anger
  if not a then return end
  local options = {}
  for i, o in ipairs(W.ANSWERS) do
    options[i] = {id = o.id, text = o.text, right = o.cost and money(S.cost(o.cost)) or nil, why = a.said == S.day() and "One answer a day is enough" or o.cost and (vh.cash() or 0) < S.cost(o.cost) and "Not enough money" or nil}
  end
  vh.decide{title = W.STORMS[a.cause].title, text = W.STORMS[a.cause].text, options = options, on_answer = function(id) if id then answer(id) end end}
end
local function letter() local p = not my.marks.gone and W.PIA[my.pia + 1]; return p and my.followers >= p.at and p or nil end
local function reply(id)
  local p = letter()
  for _, o in ipairs(p and p.options or {}) do
    if o.id == id then
      my.pia = my.pia + 1
      if o.mark then my.marks[o.mark] = true end
      my.mood = clamp(my.mood + o.mood, -50, 50)
      if o.deed then S.deed("channel", {points = o.deed}) end
      vh.note{kind = "info", title = "Pia", text = o.reply, seconds = 14}
      log("Pia %d: %s", my.pia, id)
      save()
      return true
    end
  end
end
local function askPia() local p = letter(); if p then vh.decide{title = "A message from Pia", text = p.text, options = p.options, on_answer = function(id) if id then reply(id) end end} end end

-- ---------------------------------------------------------------------------------------------------- a new day
local function newDay()
  local d = S.day()
  if d == my.day then return end
  if d < my.day then my.day = d save() return end      -- an older clock: nothing is paid twice
  local late = my.deal and d > my.deal.till
  local days = d - my.day                          -- more than one after a long sleep
  my.day = d
  for i = #my.moments, 1, -1 do if d - my.moments[i].day > 2 or my.moments[i].day > d then table.remove(my.moments, i) end end
  if my.anger then
    my.followers = math.floor(my.followers * (1 - 0.03 * my.anger.level))
    my.anger.level = my.anger.level - math.min(days, 3)      -- one less each day
    if my.anger.level <= 0 then my.anger = nil say("the anger is over. They talk about somebody else") end
  elseif my.followers > 2000 and d - (my.lastAnger or 0) >= 10 and math.random() < 0.15 then storm("rumour") end
  if my.last and d - my.last <= 3 and my.followers >= 50 then
    local ads = math.min(400, S.wage(5 + math.floor(2.2 * math.sqrt(my.followers))))
    pay(ads, "Advertising on your channel")
  end
  local s = my.deal and SPONSOR[my.deal.id]
  if s and (s.need == "calm" or s.need == "slow") then my.deal.n = d - my.deal.day deal() end
  if late and my.deal then deal("late") end
  if cfg.sponsors and not my.deal and not my.offer and not my.anger and d - my.offers >= 3 then
    local o = nextSponsor()
    if o then my.offer, my.offers = {id = o.id}, d say("a sponsor has written: " .. o.name) end
  elseif my.offer and d - my.offers >= 3 then my.offer, my.offers = nil, d end
  if letter() and my.told ~= my.pia then my.told = my.pia say("a message from Pia") end
  save()
end

-- ---------------------------------------------------------------------------------------------------- what happened
local top, lostAt = 0, -1e9
vh.on("player_died", function() lostAt = vh.ticks() end)
vh.on("custody", function(_, v) if type(v) == "table" and v.on then lostAt = vh.ticks() end end)
local life = 0                                    -- counts up with every load and every change of who is played
local function lost() top, life = 0, life + 1 end      -- the stars went with a save that was loaded, or with whoever is played now: no escape
vh.on("wanted_changed", function(_, v)
  if type(v) ~= "table" then return end
  local level = tonumber(v.level) or 0
  if level > 0 then
    top = math.max(top, level)
    if my.deal and SPONSOR[my.deal.id].need == "calm" and not busy() then deal("broken") end
  elseif top > 0 then
    local most, then_ = top, life
    top = 0
    if most >= 2 then vh.after(4000, function()
      local me = S.me()
      if me and S.alive(me) and life == then_ and vh.ticks() - lostAt > 20000 and not (vh.scene and vh.scene() == "arrested") then moment("escape", most) end
    end) end
  end
end)
local DEED = {rescue = "rescue", volunteer = "help", storm_help = "help", big_job = "job", shared_food = "help"}
vh.on("deed", function(_, v)
  if type(v) ~= "table" or v.from == ID then return end
  local kind = DEED[v.what] or type(v.what) == "string" and v.what:find("^storm_") and "help"
  if kind then moment(kind, nil, type(v.area) == "string" and v.area or nil) end
end)
vh.on("income", function(_, v)
  if type(v) == "table" and v.kind == "prize" and (v.from == "street-race" or v.from == "speed-records") then moment("race", v.from == "street-race" and 3 or 2) end
end)
vh.on("photo", function(_, v) if type(v) == "table" and v.mark ~= nil then moment("photo", clamp(tonumber(v.mark) or 1, 0.5, 5) / 2.5, type(v.area) == "string" and v.area or nil) end end)
vh.on("case_closed", function() moment("case") end)
vh.on("riddle_solved", function(_, v) if type(v) == "table" and not v.own then moment("case") end end)
vh.on("treasure_found", function() moment("case") end)
local air
vh.every(200, function()
  local me = S.me()
  local car = me and S.car(me)
  if not car or vh.paused() or not vh.scene or select(2, vh.scene()) ~= "driving" then air = nil return end
  if n("ENTITY::IS_ENTITY_IN_AIR", car) then air = air or vh.ticks()
  elseif air then
    local t = (vh.ticks() - air) / 1000
    air = nil
    if t >= 1.5 and t < 12 and t > (my.best.jump or 0) * 0.7 then
      my.best.jump = math.max(my.best.jump or 0, t)
      vh.after(1500, function() if S.me() and S.alive(S.me()) and S.there(car) then moment("jump", clamp(t, 1.5, 4)) end end)
    end
  end
end)

-- ---------------------------------------------------------------------------------------------------- the street
local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
local function someone()                          -- an ordinary passer-by who could speak to you
  for _, p in ipairs(vh.nearby_people(9, 10)) do
    local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
    if S.alive(p) and n("PED::IS_PED_HUMAN", p) and not S.car(p) and not S.taken(p) and not isPolice(p) and not name:find("police") and not name:find("cop") and not name:find("^cs") and not (vh.has("story_person") and vh.story_person(p)) and
      (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 2 then return p end
  end
end
local told = -1
local function tellFollowers()                    -- Conversations: some of those you meet know you from the phone
  if told == my.followers then return end
  told = my.followers
  vh.emit("talk_fact", {name = "followers", value = my.followers})
end
vh.on("talk_ready", function() told = -1 tellFollowers() end)
local function meet(ped)
  S.called()
  local mine = my                                 -- whoever is played when they answer may be the other one: their channel is not touched
  local angry = my.anger and math.random() < 0.6
  S.borrow(ped, angry and "arms" or nil, 21000)    -- they stop and look at you, as long as the question stands
  local function go(ms) vh.after(ms or 1500, function() S.give(ped) end) end
  if angry then
    vh.talk{ped = ped, name = "Passer-by", text = W.HATERS[math.random(#W.HATERS)], seconds = 20, options = {{id = "sorry", text = "You are right. I am sorry."}, {id = "more", text = "You do not know all of it."}, {id = "no", text = "Say nothing"}}, on_answer = function(id)
      if my ~= mine then return go(0) end
      if id == "sorry" then my.mood = clamp(my.mood + 2, -50, 50) say("they nod, and it seems to matter")
      elseif id == "more" then my.mood = clamp(my.mood - 1, -50, 50) say("they shrug and walk on") end
      go()
      save()
    end}
    return "hater"
  end
  vh.talk{ped = ped, name = "Passer-by", text = W.FANS[math.random(#W.FANS)], seconds = 20, options = {{id = "photo", text = "Take a picture together"}, {id = "talk", text = "What would you like to see?"}, {id = "no", text = "Not now"}}, on_answer = function(id)
    if my ~= mine then return go(0) end
    if id == "photo" then my.followers, my.mood = my.followers + 3 + my.followers // 200, clamp(my.mood + 2, -50, 50) S.pose(ped, "photo") go(6000) say("the picture is a bit crooked. They love it")
    elseif id == "talk" then
      local list = {}
      for k in pairs(W.WISHES) do list[#list + 1] = k end
      table.sort(list)
      my.wish = list[math.random(#list)]
      my.mood = clamp(my.mood + 1, -50, 50)
      vh.note{kind = "info", title = "Passer-by", text = W.WISHES[my.wish], seconds = 10}
    elseif id == "no" then my.mood = clamp(my.mood - 1, -50, 50) end
    if id ~= "photo" then go() end
    save()
  end}
  return "fan"
end
local walked = 0
vh.every(2000, function()
  newDay()
  tellFollowers()
  if dirty then dirty = false fill() end
  local me = S.me()
  if not me or vh.paused() or not S.alive(me) then return end
  if not busy() then payOwed() end
  local d = my.deal
  local s = d and SPONSOR[d.id]
  if s and not busy() then
    if s.need == "swim" and n("PED::IS_PED_SWIMMING", me) then d.n = d.n + 2 vh.task_line("deal", {left = s.name, right = math.min(d.n, s.n) .. " of " .. s.n .. " s", progress = math.min(1, d.n / s.n)}) if d.n >= s.n then vh.task_line("deal") deal() end
    else vh.task_line("deal") end
    if my.deal and s.need == "slow" and S.car(me) and (n("ENTITY::GET_ENTITY_SPEED", S.car(me)) or 0) > 28.5 then
      d.over = (d.over or 0) + 1
      if d.over == 1 then say("too fast! " .. s.name .. " is watching") elseif d.over >= 4 then deal("broken") end
    end
  end
  if not cfg.fans or my.followers < 80 or S.car(me) or not S.mayCall(15) then walked = 0 return end      -- small talk: whoever has a reason comes first
  walked = walked + 2
  if walked < 40 or math.random() > 0.05 + math.min(0.15, my.followers / 60000) then return end
  local p = someone()
  if p then walked = 0 log("%s speaks to you", meet(p)) end
end)

-- ---------------------------------------------------------------------------------------------------- the pages
local function dealLine()
  local d = my.deal
  if not d then return "none" end
  local s, left = SPONSOR[d.id], my.deal.till - S.day()
  local how = s.need == "swim" and math.floor(d.n) .. " of " .. s.n .. " s" or s.need == "slogan" and d.n .. " of " .. s.n .. " posts" or "keep it up"
  return string.format("%s, %d days left", how, math.max(0, left))
end
function fill()
  page:clear()
  page:info("Known for what you really did. All of it is made up, and nothing goes online.")
  page:status("Followers", function() return number(my.followers) end)
  page:status("What they think of you", mood)
  if my.anger then page:section(W.STORMS[my.anger.cause].title) page:info(W.STORMS[my.anger.cause].text) page:action("Answer them", askAnger) end
  if letter() then page:section("A message from Pia") page:info(letter().text) page:action("Answer Pia", askPia) end
  page:section("Worth a post")
  for i, m in ipairs(my.moments) do page:action(W.KINDS[m.kind].name .. ", " .. m.area, function() askPost(i) end) end
  if #my.moments == 0 then page:info("Nothing yet. A chase, a jump, a race won, somebody saved: it comes by itself.") end
  page:section("Sponsor")
  if my.deal then page:info(SPONSOR[my.deal.id].name .. ": " .. terms(SPONSOR[my.deal.id])) end
  page:status("Deal", dealLine)
  if my.offer then page:action("Read the offer", askSponsor) page:help(SPONSOR[my.offer.id].name) end
  if #my.posts > 0 then page:section("Your last posts") end
  for i = 1, math.min(5, #my.posts) do local p = my.posts[i]; page:info(p.text .. " (+" .. number(p.new) .. ")") page:info(p.said) end
  page:section("Settings")
  cfg = page:settings({
    {id = "fans", label = "People speak to you", default = true, help = "In the street, at most one in ten minutes, never while you drive."},
    {id = "sponsors", label = "Sponsors", default = true},
    {id = "anger", label = "Waves of anger", default = true},
    {id = "brag", label = "The police reads along", default = true, help = "A post about a chase or a big job is a small entry in your record, when Police Supremacy or Record and court is on."},
  })
end
vh.on("web_ask", function()
  local items = {{kind = "head", text = "Your channel", right = number(my.followers), sub = "Followers. " .. mood()}}
  if my.anger then
    items[#items + 1] = {kind = "section", text = W.STORMS[my.anger.cause].title}
    items[#items + 1] = {kind = "text", text = W.STORMS[my.anger.cause].text, tone = "bad"}
    for _, o in ipairs(W.ANSWERS) do items[#items + 1] = {kind = "button", text = o.text, right = o.cost and money(S.cost(o.cost)) or nil, act = "anger:" .. o.id, why = my.anger.said == S.day() and "One answer a day is enough" or nil} end
  end
  local p = letter()
  if p then
    items[#items + 1] = {kind = "section", text = "A message from Pia"}
    items[#items + 1] = {kind = "text", text = p.text}
    for _, o in ipairs(p.options) do items[#items + 1] = {kind = "button", text = o.text, act = "pia:" .. o.id} end
  end
  local pages = {}
  items[#items + 1] = {kind = "section", text = "Worth a post"}
  for i, m in ipairs(my.moments) do
    local k = W.KINDS[m.kind]
    items[#items + 1] = {text = k.name, sub = m.area, open = "m" .. i}
    local q = {{kind = "head", text = k.name, sub = m.area}}
    for _, t in ipairs({{"honest", "As it was"}, {"loud", "A bit bigger"}, {"kind", "Give others the credit"}}) do
      q[#q + 1] = {kind = "text", text = k[t[1]]}
      q[#q + 1] = {kind = "button", text = t[2], right = "+" .. number(gain(m, t[1])), act = "post:" .. m.kind .. ":" .. t[1]}
    end
    if my.deal and SPONSOR[my.deal.id].slogan then q[#q + 1] = {kind = "button", text = "As it was, with the slogan", act = "post:" .. m.kind .. ":slogan"} end
    pages["m" .. i] = q
  end
  if #my.moments == 0 then items[#items + 1] = {kind = "text", text = "Nothing yet. A chase, a jump, a race won, somebody saved: it comes by itself.", tone = "quiet"} end
  if my.deal then items[#items + 1] = {kind = "section", text = "Sponsor"} items[#items + 1] = {text = SPONSOR[my.deal.id].name, sub = dealLine()} end
  if my.offer then
    local s = SPONSOR[my.offer.id]
    items[#items + 1] = {kind = "section", text = "Sponsor"}
    items[#items + 1] = {kind = "text", text = terms(s)}
    items[#items + 1] = {kind = "button", text = "Take it", right = money(S.wage(s.pay)), act = "deal:yes"}
    items[#items + 1] = {kind = "button", text = "No, thank you", act = "deal:no"}
  end
  if #my.posts > 0 then items[#items + 1] = {kind = "section", text = "Your last posts"} end
  for i = 1, math.min(8, #my.posts) do local q = my.posts[i]; items[#items + 1] = {text = q.text, sub = q.said, right = "+" .. number(q.new)} end
  vh.emit("web_site", {from = ID, id = "channel", name = "Your channel", about = "What you showed, and what they say", items = items, pages = pages})
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or type(v.act) ~= "string" then return end
  local what, a, b = v.act:match("^(%a+):(%a+):?(%a*)$")
  if what == "anger" then local ok, why = answer(a); if not ok then say(why:lower()) end
  elseif what == "pia" then reply(a)
  elseif what == "deal" then if a == "yes" then accept() else decline() end
  elseif what == "post" then
    for i, m in ipairs(my.moments) do if m.kind == a then if b == "slogan" then if my.deal then post(i, "honest", SPONSOR[my.deal.id].slogan) end else post(i, b) end return end end
  end
end)
fill()
whose.turn(function() lost() fetch() end)
vh.on("save_loaded", function() lost() air = nil fetch() end)
vh.on("player_spawned", function() lost() air = nil end)
vh.on_stop(function() vh.task_line("deal") end)
