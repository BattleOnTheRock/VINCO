-- Record and court: what the police write down can end before a judge. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you
-- switch it on. First version, untested in game.
--   the way       a middle or severe offence, or the third small one within five days of the game, brings a summons by mail: in one or two
--                 days, between 9 and 16 h, at one of the two courthouses. Small ones cost the fine as before; you can appeal.
--   before it     hire a lawyer (law firms, or by phone), talk to the witness or pay them, make good the damage
--   the hearing   four short questions at the entrance of the courthouse, about two minutes. The rooms inside have not been proven in the game.
--   the chance    of a conviction is a sum of plain numbers (law.lua), and it is shown with everything it is made of
--   the verdict   free (the fine comes back), a fine, community service (City jobs), probation, a driving ban, a course (Traffic rules) or
--                 prison (Prison). Event "verdict" {id, what, result, sum, days}
-- It needs nobody: it hears "offence" from whoever sends it. Police Supremacy keeps the record; while it says nothing for 15 s this part keeps
-- one of its own (record.lua) and answers "record_ask". Nothing the story makes you do counts.
-- Every stage can be cut short: bring the hearing forward for money, or let it be decided in writing.
-- Places: places.txt, "Open GTA 6 Map" and "GTA VI Landmarks Data" (gtadb.org), both CC BY 4.0 (its head says what was changed).

local ID = "court"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local L = load(vh.read_file("law.lua"), "=law")()
local cfg
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("court: " .. string.format(...)) end
local function say(text) vh.notify("Court: " .. text) end
local function area() return S.area() end
local function inMission() return vh.has("mission") and vh.mission() == true end
local function running(id) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(id) == true end

local places = {court = {}, law = {}, bail = {}}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^(%l+)|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
  if kind and places[kind] then local l = places[kind]; l[#l + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
end
local function nearest(kind)
  local p = S.me() and S.pos(S.me())
  local best, d
  for _, q in ipairs(places[kind]) do local far = p and S.far(p, q) or 0; if not d or far < d then best, d = q, far end end
  return best, d
end

-- ---------------------------------------------------------------- the record, when nobody else keeps it
local book = load(vh.read_file("record.lua"), "=record")()(vh, ID, {day = S.day, area = area, tell = function(what, e) if what == "probation" then say("your probation is over") end end})
local theirs, theirsAt = nil, -1e9                -- the last record of Police Supremacy
vh.on("record", function(_, v) if type(v) == "table" and v.from ~= ID then theirs, theirsAt = v, vh.ticks() end end)
local function mine() return vh.ticks() - theirsAt > 15000 end
vh.on("record_ask", function() if mine() then book.say() end end)
vh.on("record_set", function(_, v) if mine() then book.set(v) end end)
local function others(c)                          -- further matters of the last 20 days
  local count, today = 0, S.day()
  local list = mine() and book.list or type(theirs.last) == "table" and theirs.last or {}
  for _, e in ipairs(list) do if tostring(e.id) ~= c.id and today - (tonumber(e.day) or today) < 20 then count = count + 1 end end
  return math.min(4, count)
end

-- ---------------------------------------------------------------- what is kept
local my = vh.store.get("court", {})
if type(my) ~= "table" then my = {} end
my.matters = type(my.matters) == "table" and my.matters or {}        -- what could still come before the judge
my.done = type(my.done) == "table" and my.done or {}                  -- the last verdicts: {what, result, day}
my.debts = type(my.debts) == "table" and my.debts or {}               -- instalments: {sum, day}
my.bribes = tonumber(my.bribes) or 0
if type(my.case) ~= "table" or type(my.case.id) ~= "string" or not tonumber(my.case.day) then my.case = nil end
local function save() vh.store.set("court", my) end
local hearing                                     -- the one that runs: {case, no, till, panel, at, ask, trial}
local spots = {}                                  -- the prompts: what -> id
local witness                                     -- the one who saw it, while they stand there

local TRAFFIC = {"speed", "driv", "light", "licence", "pavement", "traffic", "drunk", "wheel", "insur", "registered", "belt", "vehicle", "crossing"}
local function isTraffic(c)
  if c.from == "traffic-law" then return true end
  local t = c.what:lower()
  for _, w in ipairs(TRAFFIC) do if t:find(w, 1, true) then return true end end
  return false
end
local function chanceOf(c) c.others = others(c); return L.chance(c) end
local function courtOf(c) return places.court[c.court] or places.court[1] or {x = 0, y = 0, z = 0, name = "the court"} end
local function whenText(c)
  local days = c.day - S.day()
  return (days < 1 and "today" or days == 1 and "tomorrow" or "in " .. days .. " days") .. " at " .. c.hour .. ":00"
end
local function minutesLeft(c) return (c.day * 1440 + c.hour * 60 - S.minute()) end      -- on the game's clock
local function realMinutes(c) return math.max(0, math.floor(minutesLeft(c) * 123 / 1440 + 0.5)) end
local function letter(subject, text) vh.emit("mail", {from = ID, sender = "Court", subject = subject, text = text, app = "phone.docs", path = "d:" .. ID .. "|matter"}) end

-- ---------------------------------------------------------------- money
local econAt = -1e9
vh.on("economy", function(_, v) if type(v) == "table" then econAt = vh.ticks() end end)
local function hasEconomy() return vh.ticks() - econAt < 10000 end
local function canPay(sum) return (vh.cash() or 0) >= sum or (vh.bank() or 0) >= sum end
local function pay(sum)                           -- a price: the wallet first, else the account
  sum = math.floor(sum)
  if sum < 1 then return true end
  local ok = false
  if (vh.cash() or 0) >= sum and sum <= 20000 then ok = vh.cash_take(sum) == true
  elseif (vh.bank() or 0) >= sum then ok = vh.bank_take(sum) == true end
  if ok then vh.emit("expense", {from = ID, what = "the court", sum = sum}) end
  return ok
end
local function give(sum, what)                    -- your money back
  sum = math.floor(sum)
  if sum < 1 then return end
  local ok = sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum) or vh.bank_add(sum)
  if ok then vh.emit("untaxed", {amount = sum, what = what}) end      -- your own money: no income, no tax
end
local function fine(sum, what)                    -- a bill with Economy; else at once, as far as it goes. Answers what is missing
  if sum < 1 then return 0 end
  if hasEconomy() then vh.emit("bill", {from = "Court", what = what, amount = sum, kind = "fine"}); return 0 end
  if pay(sum) then return 0 end
  local part = math.min(sum, vh.cash() or 0)
  if part >= 1 and vh.cash_take(math.floor(part)) then sum = sum - math.floor(part) end
  return sum
end

-- ---------------------------------------------------------------- the summons
local function summon(m, how)                     -- how: "appeal", "soon" or nil
  local today, hour = S.day(), S.hour()
  local _, d1 = nearest("court")
  local place = 1
  for i, q in ipairs(places.court) do local p = S.me() and S.pos(S.me()); if p and d1 and math.abs(S.far(p, q) - d1) < 1 then place = i end end
  local c = {id = tostring(m.id), what = m.what, grade = m.grade, seen = m.seen, against = m.against, fine = m.fine, from = m.from, who = m.who, area = m.area, at = m.at, since = m.day, appeal = how == "appeal" or nil,
             court = place, lawyer = 0, day = today + math.random(1, 2), hour = math.random(9, 16)}
  my.case, my.last = c, today
  for i = #my.matters, 1, -1 do if my.matters[i].id == c.id then table.remove(my.matters, i) end end
  save()
  vh.emit("record_set", {id = c.id, state = "court"})
  if mine() then book.set{id = c.id, state = "court"} end
  local q = courtOf(c)
  S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, q)
  letter(c.appeal and "Your appeal" or "Summons", "The matter: " .. c.what .. ". The hearing is " .. whenText(c) .. ", " .. q.name .. ". Be there in time. You can hire a lawyer, talk to the witness or pay the damage before.")
  vh.note{kind = "alarm", title = "Court", text = "You have a hearing " .. whenText(c) .. ". Everything about it is in Documents on your phone"}
  log("summons: %s, grade %d, seen by %s, chance %d %%, day %d hour %d at %s", c.what, c.grade, tostring(c.seen), (chanceOf(c)), c.day, c.hour, q.name)
  return c
end
local function choose()                           -- which matter comes next: the heaviest; or nothing yet
  if my.case or not cfg.summons or my.last and S.day() - my.last < 2 then return end
  local today, best, small = S.day(), nil, 0
  for _, m in ipairs(my.matters) do
    if m.grade >= 2 and (not best or m.grade > best.grade) then best = m end
    if m.grade == 1 and today - m.day < 5 then small = small + 1 end
  end
  if not best and small >= 3 then best = my.matters[1] end      -- the newest
  if best then return summon(best) end
end
vh.on("offence", function(_, v)
  if type(v) ~= "table" or type(v.what) ~= "string" or v.from == ID or inMission() then return end
  local id = tostring(v.id or "x" .. vh.ticks())
  if my.case and my.case.id == id then return end
  for _, m in ipairs(my.matters) do if m.id == id then return end end
  local p = S.me() and S.pos(S.me())
  local m = {id = id, from = tostring(v.from), what = v.what:sub(1, 90), grade = math.max(1, math.min(3, math.floor(tonumber(v.grade) or 1))), seen = L.BASE[v.seen] and v.seen or "nobody", against = v.photo == true or nil,
             who = v.who and tostring(v.who) or nil, fine = math.max(0, math.floor(tonumber(v.fine) or 0)), area = type(v.area) == "string" and v.area or area(), day = tonumber(v.day) or S.day(),
             at = p and {x = math.floor(p.x), y = math.floor(p.y), z = math.floor(p.z)} or nil}
  table.insert(my.matters, 1, m)
  while #my.matters > 20 do table.remove(my.matters) end
  if mine() then book.add{id = m.id, from = m.from, what = m.what, grade = m.grade, seen = m.seen, who = m.who, fine = m.fine, area = m.area, day = m.day, state = m.grade > 1 and "open" or "paid"} end
  save()
end)
vh.on("record_set", function(_, v)                -- settled elsewhere: you gave yourself up, or served it
  if type(v) ~= "table" or v.id == nil or v.state ~= "closed" then return end
  for i = #my.matters, 1, -1 do if my.matters[i].id == tostring(v.id) then table.remove(my.matters, i); save() end end
end)
local function appealable()                       -- the newest small one of the last seven days that cost something
  for _, m in ipairs(my.matters) do if m.fine > 0 and S.day() - m.day < 7 then return m end end
end
local function appeal()
  if my.case then return say("one matter at a time") end
  local m = appealable()
  if not m then return say("there is no fine to appeal against") end
  summon(m, "appeal")
end

-- ---------------------------------------------------------------- preparing
local function hire(kind)
  local c = my.case
  if not c then return say("you have no hearing") end
  if c.lawyer >= kind then return say("you have that lawyer already") end
  local price = S.cost(L.PRICE[kind])
  if not pay(price) then return say("you do not have $" .. price) end
  c.lawyer = kind
  save()
  vh.note{kind = "receipt", title = "Law firm", text = kind == 2 and "A top lawyer takes your matter" or "A good lawyer takes your matter", amount = "$" .. price}
  log("lawyer %d hired, chance now %d %%", kind, (chanceOf(c)))
end
local function damageSum(c) return S.cost(math.max(200, math.floor((c.fine > 0 and c.fine or L.SUM[c.grade]) / 2))) end
local function makeGood()
  local c = my.case
  if not c then return say("you have no hearing") end
  if c.damage then return say("the damage is paid already") end
  local sum = damageSum(c)
  if not pay(sum) then return say("you do not have $" .. sum) end
  c.damage = true
  save()
  vh.note{kind = "receipt", title = "Court", text = "The damage is paid", amount = "$" .. sum}
end
local function notes()                            -- a photo or the diary against the photo that shows you
  local c = my.case
  if not c then return say("you have no hearing") end
  if not c.against then return say("there is no photo against you") end
  if not (c.photo or running("planner")) then return say("take a photo at the place with Photo mode, or keep a diary with Planner") end
  c.against, c.notes = nil, true
  save()
  say("your evidence is in the file. The photo of you counts no more")
end
vh.on("photo_on", function()                      -- Photo mode at the place where it happened
  local c, p = my.case, S.me() and S.pos(S.me())
  if c and c.at and p and not c.photo and S.far(p, c.at) < 60 then c.photo = true; save(); say("a photo of the place. You can use it as evidence") end
end)
local function witnessName(c) return c.who and c.who:sub(1, 30) or "The witness" end
local function talkToWitness(q)
  local c = my.case
  if not c or c.witness then return end
  local price = S.cost(400 * c.grade)
  local calm = 45 + (c.damage and 15 or 0) - 10 * c.others
  vh.talk{ped = q.ped, name = witnessName(c), text = "You again. I know what I saw. What do you want?", seconds = 40, options = {
    {id = "ask", text = "Ask them to think again", right = math.max(5, calm) .. " %"},
    {id = "pay", text = "Pay them to forget it", right = "$" .. price, danger = true, why = not canPay(price) and "Not enough money" or nil},
    {id = "go", text = "Leave them alone"}},
    on_answer = function(id)
      if my.case ~= c or c.witness then return end
      if id == "ask" then
        c.witness = math.random(100) <= math.max(5, calm) and "persuaded" or "refused"
        say(c.witness == "persuaded" and "the witness is not so sure any more" or "the witness stays with it")
      elseif id == "pay" and pay(price) then
        my.bribes = my.bribes + 1
        c.witness = my.bribes % 3 == 0 and "blown" or "bribed"        -- every third time it comes out
        if c.witness == "blown" then
          vh.emit("offence", {id = ID .. ":" .. S.minute(), from = ID, what = "bribing a witness", grade = 2, seen = "witness", evidence = 50, who = c.who, fine = 0, area = area(), day = S.day()})
          if mine() then book.add{what = "bribing a witness", grade = 2, seen = "witness", state = "open"} end
          say("the bribe came out. It is in your record now")
        else say("the witness did not see anything") end
      else return end
      save()
      log("witness: %s, chance now %d %%", c.witness, (chanceOf(c)))
      vh.after(1500, function() S.leave(q, "done") end)
    end}
end
local PEOPLE = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
local bringing = false
local function tickWitness()                      -- the witness stands near the place where it happened, while you are close
  local c = my.case
  if witness and witness.over then witness = nil end
  if not c or c.witness or c.seen ~= "witness" or not c.at then if witness then S.leave(witness, "done"); witness = nil end return end
  if witness or bringing or not S.free() then return end
  local p = S.pos(S.me())
  local d = S.far(p, c.at)
  if d > 95 or d < 25 or S.room() < 1 then return end
  bringing = true
  vh.after(50, function()
    bringing = false
    if my.case ~= c or witness then return end
    local r, deg = vh.road_near(c.at)
    local at = c.at
    if r then local h = math.rad(deg or 0); at = {x = r.x + math.cos(h) * 6, y = r.y + math.sin(h) * 6, z = r.z} end      -- on the pavement
    local q, why = S.person{model = PEOPLE, at = at, pose = "phone", name = "Witness", text = "Talk to the witness", on_use = talkToWitness, gone = function() witness = nil end}
    witness = q
    log("witness at %.0f, %.0f: %s", at.x, at.y, q and "there" or tostring(why))
  end)
end
local function guide(q, name) if q then vh.emit("guide_to", {name = name or q.name, x = q.x, y = q.y, z = q.z, from = ID}); vh.notify("Court: the way to " .. (name or q.name) .. " is on the map, with Map markers on") end end
local forward                                     -- below
local function forwardPrice() return S.cost(500) end

-- ---------------------------------------------------------------- the verdict
local RESULT = {free = "not guilty", fine = "a fine", community = "community service", probation = "probation", driving_ban = "a driving ban", course = "a driving course", prison = "prison"}
local function carryOut(c, v)                     -- what follows; answers the words for it
  local text
  if v.result == "free" then
    if c.fine > 0 then give(c.fine, "money back from the court") end
    text = c.fine > 0 and "Not guilty. Your $" .. c.fine .. " come back" or "Not guilty"
  elseif v.result == "fine" then
    local part = math.floor(v.sum / (v.parts or 1))
    for i = 2, v.parts or 1 do my.debts[#my.debts + 1] = {sum = i == 2 and v.sum - part * ((v.parts or 1) - 1) or part, day = S.day() + i - 1, what = c.what} end
    local missing = fine(part, c.what)
    text = "Guilty. A fine of $" .. v.sum .. ((v.parts or 1) > 1 and ", in three parts" or "")
    if missing > 0 then
      my.debts = {}
      v.also = {result = "community", days = math.max(2, math.min(8, math.ceil((missing + v.sum - part) / 200)))}
      text = text .. ". You cannot pay it, so you work for it"
    end
  elseif v.result == "community" then text = "Guilty. Community service: " .. v.days .. " calls of City jobs without pay"
  elseif v.result == "probation" then text = "Guilty. Probation for " .. v.days .. " days of the game"
  elseif v.result == "driving_ban" then
    vh.emit("licence_set", {suspend = v.days, kind = "car", why = c.what})
    text = "Guilty. You may not drive for " .. v.days .. " days of the game"
  elseif v.result == "course" then text = "Guilty. A driving course within " .. v.days .. " days, at the driving school or with Traffic rules"
  else text = "Guilty. Prison for " .. v.minutes .. " minutes" end
  for _, r in ipairs({v, v.also or false}) do
    if r and r.result == "probation" then vh.emit("record_set", {probation = r.days}); if mine() then book.set{probation = r.days} end end
  end
  return text
end
local function verdict(c, h)                      -- the roll against the chance that was shown
  local chance = chanceOf(c)
  local roll = math.random(100)
  local guilty = roll <= chance
  local v = guilty and L.sentence(c, h.ask, {prison = running("prison"), traffic = isTraffic(c)}) or {result = "free", sum = 0, days = 0}
  if v.sum > 0 then v.sum = S.cost(v.sum) end
  h.over = v
  log("verdict%s: %s, chance %d %%, roll %d: %s, $%d, %d days", h.trial and " (trial run)" or "", c.what, chance, roll, v.result, v.sum, v.days)
  if h.trial then return v, (guilty and "Guilty: " or "") .. RESULT[v.result] .. ". This was only a trial, nothing follows" end
  local text = carryOut(c, v)
  my.case = nil
  S.undate("hearing")
  table.insert(my.done, 1, {what = c.what, result = v.result, day = S.day()})
  while #my.done > 6 do table.remove(my.done) end
  save()
  for _, r in ipairs({v, v.also or false}) do
    if r then vh.emit("verdict", {from = ID, id = c.id, what = c.what, result = r.result, sum = r.sum or 0, days = r.days or 0, minutes = r.minutes}) end
  end
  vh.emit("record_set", {id = c.id, state = "closed"})
  if mine() then book.set{id = c.id, state = "closed"} end
  letter("The verdict", "The matter: " .. c.what .. ". " .. text .. ".")
  S.news(guilty and "The court: guilty of " .. c.what or "The court: not guilty of " .. c.what, {kind = "police", area = area()})
  S.deed("verdict", {points = guilty and -1 or 1, seen = "witness"})
  return v, text
end
local function inWriting(c, late)                 -- without you: by letter
  c.late, c.proper = true, nil
  local _, text = verdict(c, {})
  vh.note{kind = "alarm", title = "Court", text = (late and "You missed your hearing. " or "Decided in writing. ") .. text}
end

-- ---------------------------------------------------------------- the hearing: four rounds
local blood, bloodAt = 0, -1e9
vh.on("body", function(_, v) if type(v) == "table" then blood, bloodAt = tonumber(v.blood) or 0, vh.ticks() end end)
local custodyAt = -1e9                            -- Prison has you: a hearing waits until you are out
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then custodyAt = vh.ticks() end end)
local EMPTY = {[0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}
local ask
local function judge(c) return c.court == 2 and "Judge Acosta" or "Judge Whitmore" end
local function stopHearing(text)
  if not hearing then return end
  local h = hearing
  hearing = nil
  if h.panel then vh.note_close(h.panel) end
  vh.dim(0, 300)
  vh.task_line("court")
  if text then say(text) end
end
local function finish(h)
  vh.dim(0.9, 500, "The judge thinks about it")
  h.no, h.till, h.panel = 5, vh.ticks() + 20000, nil
  vh.after(2500, function()
    if hearing ~= h then return end
    local _, text = verdict(h.case, h)
    stopHearing()
    vh.note{kind = h.over.result == "free" and "info" or "alarm", title = "The verdict", text = text, seconds = 14}
  end)
end
local function answered(h, no, id)
  local c = h.case
  h.panel = nil
  if no == 1 and id == "guilty" then c.confessed = true
  elseif no == 2 and id == "notes" then c.against = nil
  elseif no == 3 and id == "sorry" then c.sorry = true
  elseif no == 4 and id ~= "nothing" then h.ask = id end
  log("hearing, question %d: %s", no, tostring(id))
  if no == 4 then return finish(h) end
  h.no, h.till = no + 1, vh.ticks() + 45000
  vh.after(700, function() if hearing == h then ask(h) end end)
end
function ask(h)
  local c, no = h.case, h.no
  local chance, parts = chanceOf(c)
  local text, options
  if no == 1 then
    text = "You are here because of this: " .. c.what .. ". Is it true?"
    options = {{id = "guilty", text = "Yes, it was me", right = "a milder verdict"}, {id = "not", text = "No"}}
  elseif no == 2 then
    local words = {}
    for i, p in ipairs(parts) do words[i] = p[1] .. " " .. (p[2] > 0 and "+" or "") .. p[2] end
    text = "The evidence. " .. table.concat(words, ", ") .. ". Chance of a conviction: " .. chance .. " %"
    options = {{id = "notes", text = "Show your photo or diary", why = not c.against and "There is no photo against you" or not (c.photo or running("planner")) and "You have neither" or nil}, {id = "go", text = "Go on"}}
  elseif no == 3 then
    text = "Do you want to say something to it?"
    options = {{id = "sorry", text = "I am sorry", right = "a smaller fine"}, {id = "was", text = "It was not like that"}, {id = "nothing", text = "Say nothing"}}
  else
    text = "The last word is yours. What do you ask for, if I find you guilty?"
    options = {{id = "less", text = "A fine I can pay"}, {id = "work", text = c.grade == 1 and "A course instead of the fine" or "Work instead of a fine", why = c.grade == 3 and "Not in a severe matter" or c.grade == 1 and not isTraffic(c) and "Only for traffic matters" or nil},
               {id = "chance", text = "A second chance: probation", why = c.grade ~= 2 and "Only in a middle matter" or nil}, {id = "nothing", text = "I leave it to the court"}}
  end
  h.till = vh.ticks() + 45000
  vh.dim(0.35, 400)
  h.panel = vh.talk{name = judge(c), side = "Question " .. no .. " of 4", text = text, options = options, seconds = 40, on_answer = function(id) if hearing == h and h.no == no then answered(h, no, id) end end}
  if not h.panel then answered(h, no, nil) end    -- no panel can come now: the court goes on without your answer
end
local function begin(c, trial)
  if hearing then return end
  local ped = S.me()
  c.late = not trial and minutesLeft(c) < -15 or c.late or nil
  c.proper = not c.late and EMPTY[vh.weapon(ped) or 0x5595784F] and not (vh.ticks() - bloodAt < 8000 and blood >= 20) or nil
  local p = S.pos(ped)
  hearing = {case = c, no = 1, till = vh.ticks() + 45000, at = {x = p.x, y = p.y, z = p.z}, trial = trial}
  local h = hearing
  log("hearing begins%s: late %s, proper %s", trial and " (trial run)" or "", tostring(c.late), tostring(c.proper))
  vh.dim(1, 600, trial and "A hearing, only to try it" or courtOf(c).name)
  vh.after(1800, function() if hearing == h then ask(h) end end)
end
local function putOff(why)                        -- something came between: tomorrow, at the same hour
  local h = hearing
  stopHearing("the hearing is put off: " .. why)
  if h and not h.trial then
    local c = h.case
    c.day, c.warned, c.confessed, c.sorry = S.day() + 1, nil, nil, nil
    S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
    save()
  end
end
function forward()                                -- the next full hour the court is open
  local c = my.case
  if not c then return say("you have no hearing") end
  local price = forwardPrice()
  if not pay(price) then return say("you do not have $" .. price) end
  local hour = S.hour() + 1
  c.day, c.hour, c.warned = S.day(), hour, nil
  if hour > 16 then c.day, c.hour = c.day + 1, 9 elseif hour < 9 then c.hour = 9 end
  save()
  S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
  say("the hearing is " .. whenText(c) .. " now")
end

-- ---------------------------------------------------------------- the prompts at the places
local function spot(what, q, radius, text, fn, price)
  if spots[what] then return end
  spots[what] = vh.prompt{text = text, price = price, at = {x = q.x, y = q.y, z = q.z}, radius = radius, on_use = fn}
end
local function unspot(what) if spots[what] then vh.note_close(spots[what]); spots[what] = nil end end
local function lawyerTalk()
  local c = my.case
  if not c then return end
  local good, top = S.cost(L.PRICE[1]), S.cost(L.PRICE[2])
  local chance = chanceOf(c)
  vh.talk{name = "Lawyer", text = "Your matter: " .. c.what .. ". Chance of a conviction now: " .. chance .. " %. What can I do for you?", seconds = 60, options = {
    {id = "1", text = "A good lawyer, 15 % less", right = "$" .. good, why = c.lawyer >= 1 and "You have one" or not canPay(good) and "Not enough money" or nil},
    {id = "2", text = "A top lawyer, 30 % less", right = "$" .. top, why = c.lawyer >= 2 and "You have one" or not canPay(top) and "Not enough money" or nil},
    {id = "no", text = "I think about it"}}, on_answer = function(id) if id == "1" or id == "2" then hire(tonumber(id)) end end}
end
local function warrant() if mine() then return book.book.warrant == true end return theirs ~= nil and theirs.warrant == true end
local function bail()
  local price = S.cost(1000)
  vh.talk{name = "Bail bondsman", text = "There is a warrant for you. I can take care of that.", seconds = 40, options = {{id = "yes", text = "Pay the bail", right = "$" .. price, why = not canPay(price) and "Not enough money" or nil}, {id = "no", text = "No, thanks"}},
    on_answer = function(id)
      if id ~= "yes" or not warrant() or not pay(price) then return end
      vh.emit("record_set", {warrant = false})
      if mine() then book.set{warrant = false} end
      say("the warrant is gone")
    end}
end
local function tickSpots()
  local ped = S.me()
  local c = my.case
  local free = ped and S.free() and not hearing and not S.car(ped)
  local q, d = nearest("law")
  if free and c and q and d < 40 then spot("law", q, 14, "Talk to a lawyer", lawyerTalk) else unspot("law") end
  q, d = nearest("bail")
  if free and q and d < 40 and warrant() then spot("bail", q, 14, "Talk to the bail bondsman", bail) else unspot("bail") end
  local left = c and minutesLeft(c)
  if free and c and left <= 60 and left > -120 and S.far(S.pos(ped), courtOf(c)) < 60 then
    spot("court", courtOf(c), 18, "Go in to your hearing", function() if my.case == c and not hearing and S.free() then unspot("court"); begin(c) end end)
  else unspot("court") end
end

-- ---------------------------------------------------------------- once a second
local seenDay
local function tick()
  local now, ped = vh.ticks(), S.me()
  if not ped or vh.paused() then if hearing then hearing.till = now + 45000 end return end
  if hearing then
    local h = hearing
    if n("ENTITY::IS_ENTITY_DEAD", ped) then return putOff("you are hurt") end
    if inMission() then return putOff("something else is more important") end
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 and not h.trial then return putOff("the police are after you") end
    if S.far(S.pos(ped), h.at) > 30 then return putOff("you walked away") end
    if now > h.till then answered(h, math.min(4, h.no), nil) end
    return
  end
  if inMission() then return tickSpots() end
  local today = S.day()
  if seenDay ~= today then
    if seenDay and today < seenDay then           -- an older save was loaded
      for _, m in ipairs(my.matters) do if m.day > today then m.day = today end end
      if my.last and my.last > today then my.last = today end
    end
    seenDay = today
    book.tick(false)
    for i = #my.matters, 1, -1 do local m = my.matters[i]; if today - m.day >= (m.grade == 1 and 7 or 20) then table.remove(my.matters, i) end end
    for i = #my.debts, 1, -1 do
      local d = my.debts[i]
      if d.day - today > 5 then d.day = today + 1 end
      if d.day <= today then
        table.remove(my.debts, i)
        local missing = fine(d.sum, d.what .. ", a part of the fine")
        if missing > 0 then my.debts[#my.debts + 1] = {sum = missing, day = today + 1, what = d.what} end
      end
    end
    if my.case and my.case.day - today > 3 then my.case.day = today + 1 end
    save()
  end
  if not my.case then choose() end
  local c = my.case
  if c then
    local left = minutesLeft(c)
    if now - custodyAt < 10000 and left < 60 then
      c.day, c.warned = S.day() + 1, nil
      save()
      S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c))
      log("in custody: the hearing waits a day")
    elseif left <= -120 then inWriting(c, true)
    elseif left <= 75 and not c.warned then
      c.warned = true
      save()
      vh.note{kind = "alarm", title = "Court", text = "Your hearing is in about " .. math.max(1, realMinutes(c)) .. " real minutes: " .. courtOf(c).name}
    end
  end
  tickSpots()
  tickWitness()
end
vh.every(1000, tick)
vh.every(5000, function() if mine() then book.say() end end)

-- ---------------------------------------------------------------- the phone
local function reasons(c)
  local chance, parts = chanceOf(c)
  local items = {}
  for i, p in ipairs(parts) do items[i] = {text = p[1], right = (p[2] > 0 and "+" or "") .. p[2] .. " %", tone = p[2] > 0 and "warn" or "good"} end
  return chance, items
end
local LAWYER = {[0] = "Duty lawyer", [1] = "A good lawyer", [2] = "A top lawyer"}
local function acts(c)                            -- what can be done before the hearing, for the paper and for the law firm in Contacts
  local good, top, damage, soon = S.cost(L.PRICE[1]), S.cost(L.PRICE[2]), damageSum(c), forwardPrice()
  local function money(sum) return not canPay(sum) and "Not enough money" or nil end
  return {
    {kind = "button", act = "good", text = "Hire a good lawyer", right = "$" .. good, why = c.lawyer >= 1 and "You have one" or money(good)},
    {kind = "button", act = "top", text = "Hire a top lawyer", right = "$" .. top, why = c.lawyer >= 2 and "You have one" or money(top)},
    {kind = "button", act = "damage", text = "Pay the damage", right = "$" .. damage, why = c.damage and "Paid" or money(damage)},
    {kind = "button", act = "notes", text = "Send your photo or diary", why = not c.against and "There is no photo against you" or not (c.photo or running("planner")) and "You have neither" or nil},
    {kind = "button", act = "soon", text = "Bring the hearing forward", right = "$" .. soon, why = money(soon)},
    {kind = "button", act = "letter", text = "Let it be decided in writing", confirm = "Without you the chance of a conviction is 10 % higher. Decide it now?"},
    {kind = "button", act = "way", text = "The way to the court"},
  }
end
local function act(what)
  local c = my.case
  if what == "appeal" then return appeal() end
  if not c then return say("you have no hearing") end
  if what == "good" then hire(1) elseif what == "top" then hire(2) elseif what == "damage" then makeGood() elseif what == "notes" then notes() elseif what == "soon" then forward()
  elseif what == "way" then guide(courtOf(c)) elseif what == "letter" and not hearing then inWriting(c) end
end
vh.on("docs_ask", function()
  local c, list = my.case, {}
  local items, sub, tone = {}, nil, "quiet"
  if c then
    local chance, why = reasons(c)
    sub, tone = "Hearing " .. whenText(c), "warn"
    items[1] = {kind = "card", text = c.what:gsub("^%l", string.upper), sub = courtOf(c).name, right = chance .. " %", tone = "warn",
      fields = {{"When", whenText(c)}, {"Real minutes from now", tostring(realMinutes(c))}, {"Your lawyer", LAWYER[c.lawyer]}, {"It happened in", c.area}}}
    items[2] = {kind = "section", text = "Chance of a conviction: " .. chance .. " %"}
    for _, it in ipairs(why) do items[#items + 1] = it end
    items[#items + 1] = {kind = "section", text = "Before the hearing"}
    for _, a in ipairs(acts(c)) do items[#items + 1] = a end
    if c.seen == "witness" and not c.witness then items[#items + 1] = {kind = "text", text = "The witness is often near the place where it happened. Talk to them in person."} end
  else
    local m = appealable()
    items[1] = {kind = "text", text = "You have no hearing. A fine of the last seven days can be appealed: without a conviction the money comes back."}
    if m then items[2] = {kind = "button", act = "appeal", text = "Appeal: " .. m.what, right = "$" .. m.fine, sub = "Chance of a conviction: " .. chanceOf{id = m.id, seen = m.seen, against = m.against, lawyer = 0} .. " %"} end
  end
  for i, d in ipairs(my.done) do
    if i == 1 then items[#items + 1] = {kind = "section", text = "Verdicts"} end
    items[#items + 1] = {text = d.what:gsub("^%l", string.upper), right = RESULT[d.result] or "", tone = d.result == "free" and "good" or "quiet"}
  end
  list[1] = {id = "matter", group = "Police", name = "Court", sub = sub or "No hearing", tone = tone, items = items}
  vh.emit("docs", {from = ID, list = list})
end)
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == ID then act(v.act) end end)
vh.on("contacts_ask", function()
  local c, list = my.case, {}
  if c then
    local a = acts(c)
    list[1] = {id = "firm", name = "Lucretia Law Group", sub = "Your lawyers, for the hearing " .. whenText(c), acts = {a[1], a[2], a[5]}}
  end
  vh.emit("contacts", {from = ID, list = list})
end)
vh.on("contact_call", function(_, v) if type(v) == "table" and v.from == ID then act(v.act) end end)
vh.on("date_ask", function() local c = my.case; if c then S.date("hearing", "Hearing: " .. c.what, c.day, c.hour, courtOf(c)) end end)
vh.on("day_ask", function() if my.case then vh.emit("day_line", {from = "Court", text = "hearing " .. whenText(my.case)}) end end)
vh.on("player_spawned", function() if hearing then hearing = nil; vh.dim(0, 0) end; witness, spots, bringing = nil, {}, false end)
vh.on_stop(function()
  stopHearing()
  for what in pairs(spots) do unspot(what) end
end)
vh.emit("record_ask", {})

-- ---------------------------------------------------------------- page
local page = vh.page("Record and court")
page:section("Your matter")
page:status("Charge", function() return my.case and my.case.what or "none" end)
page:status("Hearing", function() return my.case and whenText(my.case) .. ", in about " .. realMinutes(my.case) .. " real minutes" or "none" end)
page:status("Court", function() return my.case and courtOf(my.case).name or "-" end)
page:status("Your lawyer", function() return my.case and LAWYER[my.case.lawyer] or "-" end)
page:status("Chance of a conviction", function() return my.case and chanceOf(my.case) .. " %" or "-" end)
page:help("What it is made of stands in Documents on your phone, with the prices of the lawyers.")
page:action("The way to the court", function() act("way") end)
page:action("The way to a lawyer", function() guide((nearest("law"))) end)
page:action("The way to the witness", function()
  local c = my.case
  if not c or c.seen ~= "witness" or not c.at then return say("there is no witness to talk to") end
  if c.witness then return say("you talked to the witness already") end
  guide(c.at, "the witness")
end)
page:action("Hire a good lawyer", function() hire(1) end)
page:help("$2,500: 15 % less. The duty lawyer costs nothing and changes nothing.")
page:action("Hire a top lawyer", function() hire(2) end)
page:help("$9,000: 30 % less.")
page:action("Pay the damage", makeGood)
page:action("Send your photo or diary", notes)
page:help("When a photo shows you. Use Photo mode where it happened, or have the diary of Planner.")
page:action("Bring the hearing forward", function() forward() end)
page:help("$500: the next full hour the court is open.")
page:action("Let it be decided in writing", function() act("letter") end)
page:help("You need not come. The chance of a conviction is 10 % higher, and the verdict is there at once.")
page:action("Appeal against the last fine", appeal)
page:section("So far")
page:status("Last verdict", function() local d = my.done[1]; return d and d.what .. ": " .. RESULT[d.result] or "none" end)
page:status("Who keeps the record", function() return mine() and "this part: " .. #book.list .. " entries" or "Police Supremacy" end)
page:status("Waiting for the court", function() return tostring(#my.matters) end)
page:status("Still to pay", function() local sum = 0; for _, d in ipairs(my.debts) do sum = sum + d.sum end return "$" .. sum end)
cfg = page:settings({
  {id = "summons", label = "Summons to court", section = "How it works", default = true, help = "Middle and severe matters, and the third small one within five days of the game, come before a judge. Off: only your own appeals."},
})
page:section("Try it")
page:action("Try it: a hearing now", function()
  if hearing then return say("a hearing is going on") end
  if not S.free() then return say("not now") end
  local c = my.case
  local t = {id = "trial", what = "speeding by far", grade = 2, seen = "officer", fine = 400, area = area(), day = S.day(), hour = S.hour(), court = 1, lawyer = 0, from = "traffic-law"}
  if c then for k, v in pairs(c) do t[k] = v end end
  begin(t, true)
end)
page:help("Where you stand, four questions, no consequences. With a hearing ahead it takes your own matter as it is now.")
page:action("Try it: a summons", function()
  if my.case then return say("one matter at a time") end
  if inMission() then return say("not now") end
  summon({id = "try:" .. vh.ticks(), what = "a trial matter", grade = 1, seen = "nobody", fine = 0, area = area(), day = S.day(), from = ID})
end)
page:help("A real summons for a small made-up matter: a suspicion only, so the chance of a conviction is low.")
