-- Court office: small claims. Somebody owes you a wage, a deposit or a dent, or wants one from you, and a judge decides. Built-in mod of
-- VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. First version, untested in game.
--   a claim      a letter says what it is about and by when to answer. You collect proof, send a registered demand, file it, and are heard:
--                two or three decisions, about a minute. Then there is money, or not (claims.lua)
--   where        at one of the two courthouses, or everything on the phone: dearer, slower, and the judge believes you a little less
--   what you owe is paid at once, becomes a bill with Economy, or goes in four parts, one a day
-- Any part opens one: "claim_open" {id, from, against, by, about, sum, proof, kind, at}; at the end it hears "claim_done" {from, id, won, sum, why}.
-- Cases of its own: the last wage after a job that ended, a repair that did not hold, a dent somebody made or you made. At most one in four
-- days. While Record and court runs, wages after a job and accidents of yours are its own small claims, and this part leaves them alone.
-- Nothing of it ever comes into the register: it is no crime.
-- Places: places.txt, "Open GTA 6 Map" and "GTA VI Landmarks Data" (gtadb.org), both CC BY 4.0 (its head says what was changed).

local ID, PATH = "court-office", "d:court-office|claims"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, ID)      -- bookings of the account
local L = load(vh.read_file("letters.lua"), "=letters")()(vh, ID, S)
local cfg, build, M
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("court office: " .. string.format(...)) end
local function say(text) vh.notify("Court office: " .. text) end
local function mission() return vh.has("mission") and vh.mission() ~= false end
local EVERY, PARTS, NEAR = 4, 4, 70              -- days between two cases of its own; parts of a debt; metres from the courthouse

local places = {}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local x, y, z, name = line:match("^court|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
  if x then places[#places + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
end
local function place()                            -- the nearest courthouse, and how far
  local p = S.me() and S.pos(S.me())
  local best, d
  for _, q in ipairs(places) do local far = p and S.far(p, q) or 1e9; if not d or far < d then best, d = q, far end end
  return best, d
end
local function at() local _, d = place() return d ~= nil and d <= NEAR end

-- ---------------------------------------------------------------- whose claims
local whose, my, seenDay
local function whoPlays()                         -- "jason", "lucia" or "you"; nil while nobody is there
  local ped = S.me()
  if not ped then return nil end
  local name = tostring(vh.model_name(vh.model_key(ped) or 0) or ""):lower()
  return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
end
local function fresh() return {claims = {}, done = {}, debts = {}, wait = {}, later = {}, next = 0} end
local function open(raw)                          -- only what is whole
  local m = fresh()
  if type(raw) == "table" then
    for _, c in ipairs(type(raw.claims) == "table" and raw.claims or {}) do
      if type(c) == "table" and type(c.id) == "string" and type(c.about) == "string" and tonumber(c.sum) and tonumber(c.proof) and tonumber(c.due) and (not c.filed or tonumber(c.day)) then
        c.got, c.who = type(c.got) == "table" and c.got or {}, tostring(c.who or "Somebody")
        m.claims[#m.claims + 1] = c
      end
    end
    for _, c in ipairs(type(raw.done) == "table" and raw.done or {}) do if type(c) == "table" and type(c.about) == "string" and type(c.why) == "string" then m.done[#m.done + 1] = c end end
    for _, d in ipairs(type(raw.debts) == "table" and raw.debts or {}) do if type(d) == "table" and tonumber(d.sum) and tonumber(d.part) and tonumber(d.day) then m.debts[#m.debts + 1] = d end end
    for _, v in ipairs(type(raw.wait) == "table" and raw.wait or {}) do if type(v) == "table" and type(v.about) == "string" then m.wait[#m.wait + 1] = v end end
    for _, r in ipairs(type(raw.later) == "table" and raw.later or {}) do if type(r) == "table" and tonumber(r.day) and tonumber(r.sum) and type(r.what) == "string" then m.later[#m.later + 1] = r end end
    for _, o in ipairs(type(raw.owed) == "table" and raw.owed or {}) do if type(o) == "table" and tonumber(o.sum) and #(m.owed or {}) < 12 then m.owed = m.owed or {}; m.owed[#m.owed + 1] = {sum = math.floor(o.sum), what = type(o.what) == "string" and o.what or nil} end end
    m.next, m.pay, m.on = tonumber(raw.next) or 0, tonumber(raw.pay), tonumber(raw.on)
  end
  return m
end
-- Nobody played this one for some days of the game (the other one was played, or this part was off): every day in their claims waited
-- as long. Nothing is decided without somebody who could not answer. on: the last day they were there.
local function waited(m)
  local today = S.day()
  local away = m.on and today - m.on or 0
  m.on = today
  if away < 1 or away > 2000 then return 0 end
  for _, c in ipairs(m.claims) do
    for _, k in ipairs({"due", "day", "demand", "opened"}) do if tonumber(c[k]) then c[k] = c[k] + away end end
    for _, e in ipairs(type(c.coming) == "table" and c.coming or {}) do if tonumber(e.day) then e.day = e.day + away end end
    for k, v in pairs(c.got) do if type(v) == "number" then c.got[k] = v + away end end
  end
  for _, d in ipairs(m.debts) do d.day = d.day + away end
  for _, r in ipairs(m.later) do r.day = r.day + away end
  if m.next > m.on - away then m.next = m.next + away end
  return away
end
local function save() if whose and my then vh.store.set("who_" .. whose, my) end end
local changed
local function turn()                             -- somebody else is played, or a load
  local now = whoPlays()
  if not now or now == whose then return false end
  for _, c in ipairs(my and my.claims or {}) do L.unvisit(c.id) end
  if whose and my then my.on = S.day(); save() end      -- from today on their days wait
  whose, my, seenDay = now, open(vh.store.get("who_" .. now, nil)), nil
  local away = waited(my)
  if away > 0 then save(); log("%s was away for %d days: their claims waited", now, away) end
  if M then M.busy = nil; M.again() end
  return true
end

-- ---------------------------------------------------------------- money
local econAt = -1e9
vh.on("economy", function(_, v) if type(v) == "table" then econAt = vh.ticks() end end)
local function canPay(sum) return (vh.cash() or 0) >= sum or (vh.bank() or 0) >= sum end
local function book(what) return (tostring(what or "the court"):gsub("^%l", string.upper)) end      -- as the account book writes it
local function pay(sum, what)                     -- a price: the wallet first, else the account. Answers also why not, when it was not the money
  sum = math.floor(sum)
  if sum < 1 then return true end
  local ok, no = false, nil
  if sum <= 5000 and (vh.cash() or 0) >= sum then ok, no = vh.cash_take(sum, book(what))
  elseif (vh.bank() or 0) >= sum then ok, no = V.take(sum, book(what)) end
  if ok ~= true then return false, type(no) == "string" and no ~= "" and no or nil end
  vh.emit("expense", {from = ID, what = what or "the court", sum = sum, kind = "law"})
  return true
end
local function unpaid(sum, no, more)              -- the money is there and the booking was refused (save protection, the game): that is the reason then
  if no then return say("it was not paid: " .. no) end
  say("you do not have $" .. sum .. (more or ""))
end
local function hand(sum, what)                    -- what they owed you: no income, so nobody taxes it
  local ok = sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum, book(what)) or V.add(sum, book(what))
  if ok then vh.emit("untaxed", {amount = sum, what = what}) end
  return ok and true or false
end
local function give(sum, what)                    -- neither the wallet nor the account takes it: it is owed, and tried again every ten seconds
  if hand(sum, what) then return end
  my.owed = my.owed or {}
  if #my.owed < 12 then my.owed[#my.owed + 1] = {sum = sum, what = what} end
  save()
  say("the money did not go through yet: $" .. sum .. ". It comes as soon as it can")
end
local owedAt = 0
local function owedTick()
  local now = vh.ticks()
  if not my.owed or now - owedAt < 10000 then return end
  owedAt = now
  local o = my.owed[1]
  if o and not hand(o.sum, o.what) then return end
  table.remove(my.owed, 1)
  if #my.owed == 0 then my.owed = nil end
  save()
end
local function owe(sum, what, who)                -- paid at once, a bill, or four parts. Answers what is still open
  if vh.ticks() - econAt < 10000 then vh.emit("bill", {from = "Court office", what = what, amount = sum, kind = "damage"}) return 0 end
  if canPay(sum) and pay(sum, what) then return 0 end
  my.debts[#my.debts + 1] = {what = what, who = who, sum = sum, part = math.ceil(sum / PARTS), day = S.day() + 1}
  save()
  return sum
end
local function payDebt(d, sum)                    -- one part, or the rest
  sum = math.min(d.sum, sum)
  local paid, no = pay(sum, d.what)
  if not paid then return false, no end
  d.sum = d.sum - sum
  if d.sum < 1 then for i = #my.debts, 1, -1 do if my.debts[i] == d then table.remove(my.debts, i) end end end
  save()
  return true
end
local function debts()                            -- once a day
  local today = S.day()
  for i = #my.debts, 1, -1 do
    local d = my.debts[i]
    if today >= d.day then
      d.day = today + 1
      local part = math.min(d.sum, d.part)
      if payDebt(d, part) then vh.note{kind = "receipt", title = "Court office", text = "A part of what you owe: " .. d.what .. (d.sum > 0 and ". Left: $" .. d.sum or ". That was the last one"), amount = "-$" .. part}
      else
        d.missed = (d.missed or 0) + 1
        if d.missed % 3 == 0 then d.sum = d.sum + S.cost(15) end      -- a reminder has its price
        say("a part of $" .. part .. " could not be paid. They try again tomorrow" .. (d.missed % 3 == 0 and ", and a reminder comes on top" or ""))
        save()
      end
    end
  end
end

-- ---------------------------------------------------------------- who speaks for you
local asking
vh.on("vouch", function(_, v)
  if not asking or type(v) ~= "table" or v.id ~= asking.id or type(v.list) ~= "table" then return end
  for _, p in ipairs(v.list) do if type(p) == "table" and type(p.name) == "string" and (tonumber(p.trust) or 0) >= math.max(50, asking.trust) then asking.name, asking.trust = p.name:sub(1, 30), tonumber(p.trust) end end
end)
local function vouch(fn)
  if asking then return end
  asking = {id = ID .. ":" .. vh.ticks(), trust = 0}
  vh.emit("vouch_ask", {id = asking.id, ["for"] = "a small claim", n = 1})
  vh.after(900, function() local a = asking; asking = nil; if a then fn(a.name) end end)
end

local door                                        -- the other side, waiting at the courthouse on the day
local function way()
  local p = place()
  if not p then return end
  vh.emit("guide_to", {name = p.name, x = p.x, y = p.y, z = p.z, from = ID})
  say("the way to " .. p.name .. " is on the map, with Map markers on")
end
M = load(vh.read_file("claims.lua"), "=claims")()(vh, {S = S, L = L, PATH = PATH, my = function() return my end, save = save, say = say, log = log, changed = function() if changed then changed() end end,
  pay = pay, unpaid = unpaid, give = give, owe = owe, canPay = canPay, at = at, place = place, way = way, vouch = vouch,
  quiet = function()
    if mission() then return "Not during a mission" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) or 0) > 0 then return "Not while the police are after you" end
  end})
turn()

-- ---------------------------------------------------------------- claims of the others
local function take(v)                            -- now, or as soon as it is quiet
  if not my then return end
  if S.free() and #my.wait == 0 then
    local c, why = M.open(v)
    if not c then
      log("a claim of %s was not taken: %s", tostring(v.from), why)
      vh.emit("claim_done", {from = v.from, id = v.id, won = false, sum = 0, why = why})
    end
    return c
  end
  if #my.wait >= 6 then vh.emit("claim_done", {from = v.from, id = v.id, won = false, sum = 0, why = "the court office is full"}) return end
  my.wait[#my.wait + 1] = {from = v.from, id = v.id, against = v.against, by = v.by, about = v.about, sum = v.sum, proof = v.proof, kind = v.kind, at = v.at}
  save()
end
vh.on("claim_open", function(_, v) if type(v) == "table" and v.from ~= nil and v.id ~= nil then take(v) end end)
vh.on("claim", function(_, v)                     -- the older event: Record and court answers it when it runs
  if type(v) ~= "table" or L.runs("court") then return end
  take{from = v.from or "?", id = v.id or "claim:" .. S.minute(), against = v.mine and (v.who or "Somebody") or "you", by = not v.mine and v.who or nil, about = v.what, sum = v.sum, proof = 30 + 25 * (tonumber(v.proof) or 0)}
end)

-- ---------------------------------------------------------------- cases that arise by themselves
local function own(chance, o)                     -- at most one in four days
  if not cfg or not cfg.own or not my or my.next > S.day() or math.random(100) > chance then return end
  my.next = S.day() + EVERY
  save()
  o.from, o.id = ID, o.kind .. ":" .. S.day()
  return take(o)
end
vh.on("job_change", function(_, v)                -- a job that ended: the last wage is often short
  if type(v) ~= "table" or v.what ~= "left" and v.what ~= "sacked" or v.from == ID then return end
  local pays = my and my.pay or S.wage(160)
  own(v.what == "sacked" and 60 or 35, {kind = "wage", against = "Your last employer", about = "your last wage was never paid", sum = math.max(40, math.min(1500, math.floor(pays * 0.8))), proof = math.random(25, 50)})
end)
vh.on("job_over", function(_, v)
  local sum = type(v) == "table" and v.good == true and tonumber(v.pay) or 0
  if sum < 50 or not my then return end
  my.pay = math.floor(((my.pay or sum) * 2 + sum) / 3)
  if not L.runs("court") then own(10, {kind = "wage", against = "Your employer", about = "a part of your wage was kept back" .. (type(v.title) == "string" and " (" .. v.title:sub(1, 30) .. ")" or ""), sum = math.max(30, math.min(400, sum // 4)), proof = math.random(20, 60)}) end
end)
vh.on("bill", function(_, v)                      -- a repair: two days later it may show that it was none
  if type(v) ~= "table" or v.from ~= "Car care" or (tonumber(v.amount) or 0) < 60 or not my or #my.later >= 3 then return end
  my.later[#my.later + 1] = {day = S.day() + 2, sum = math.min(3000, math.floor(v.amount)), what = tostring(v.what or "the repair"):sub(1, 40)}
  save()
end)
local pace, theirs = {0, 0, 0}, -1e9              -- your speed in the last seconds; when your own fault was last written down
vh.on("offence", function(_, v)
  if type(v) ~= "table" or type(v.what) ~= "string" or not (v.what:find("hitting another vehicle", 1, true) or v.what:find("hitting a person", 1, true)) then return end
  theirs = vh.ticks()
  if L.runs("court") then return end
  own(30, {kind = "damage", by = "The other driver", against = "you", about = "you hit them, and they want the damage back", sum = S.cost(math.random(200, 800)), proof = math.random(30, 70), at = S.me() and S.pos(S.me()) or nil})
end)
local crashes, dent = {}, nil
vh.on("car_life", function(_, v)                  -- Car care counted a crash while you stood: that was the other one
  if type(v) ~= "table" or not v.key or not tonumber(v.crashes) then return end
  local was = crashes[v.key]
  crashes[v.key] = tonumber(v.crashes)
  if was and v.crashes > was and math.max(pace[1], pace[2], pace[3]) < 2 and not mission() then dent = {at = S.me() and S.pos(S.me()), ticks = vh.ticks(), model = type(v.model) == "string" and v.model or "your car"} end
end)
local function lookDent()                         -- three seconds later: the traffic rules had time to say whose fault it was
  if not dent or vh.ticks() - dent.ticks < 3000 then return end
  local d = dent
  dent = nil
  if math.abs(theirs - d.ticks) < 5000 then return end
  own(50, {kind = "damage", against = "The other driver", about = "somebody drove into your car while it stood", sum = S.cost(math.random(180, 900)), proof = math.random(20, 45), at = d.at})
end

-- ---------------------------------------------------------------- the day of the hearing: they wait at the door
local LOOKS = {"a_m_x_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00"}
local function atDoor(c)                          -- the last chance to end it between the two of you
  if M.busy then return say("one thing at a time") end
  local sum = math.max(1, math.floor(c.sum * 0.6))
  M.busy = c.id
  local ok = vh.talk{name = c.who, side = "Small claims", text = c.mine and "Look, nobody wants to sit in there all day. $" .. sum .. ", and we both go home?" or "Pay me $" .. sum .. " now, and I tear it up.", seconds = 45, options = {
      {id = "in", text = "We go in"}, {id = "take", text = c.mine and "Give me the $" .. sum or "Here, $" .. sum, why = not c.mine and not canPay(sum) and "You do not have $" .. sum or nil}},
    on_answer = function(id)
      if M.busy == c.id then M.busy = nil end
      if not M.find(c.id) then return end
      if id == "take" then return M.over(c, c.mine, sum, "you settled it at the door") end
      if id == "in" then vh.after(300, function() if M.find(c.id) then M.hear(c, false) end end) end
    end}
  M.panel = ok or nil
  if not ok then M.busy = nil; say("not now. Try again in a moment") end
end
local function lookDoor()
  local c = my and M.today()
  if door and (not c or door.id ~= c.id or not M.clock()) then local d = door; door = nil; S.leave(d.q, "over") end
  if not c or door or not cfg.people or not M.clock() or not at() or not S.free() or M.busy or S.car(S.me()) or S.room() == 0 then return end
  local p = S.pos(S.me())
  local h = (n("ENTITY::GET_ENTITY_HEADING", S.me()) or 0)
  local q = S.person{model = S.passer(110) or LOOKS, at = {x = p.x - math.sin(h) * 4, y = p.y + math.cos(h) * 4, z = p.z}, heading = h + math.pi, pose = "wait", name = c.who, text = "Talk before you go in", radius = 3,
    on_use = function() if M.find(c.id) then atDoor(c) end end, gone = function() if door and door.id == c.id then door = {id = c.id, over = true} end end}
  door = {id = c.id, q = q}
end

-- ---------------------------------------------------------------- at the counters of City services
local shown = {}
local function office()
  local now = {}
  for _, c in ipairs(my and my.claims or {}) do
    local acts = {}
    if not c.filed then acts[1] = {act = "file", text = c.mine and "File it" or "Let the court decide", right = c.mine and "$" .. M.feeFor(false) or nil, why = M.whyFile(c, true)}
    elseif c.day <= S.day() then acts[1] = {act = "hear", text = "Go in", why = M.whyHear(c, false)} end
    if #acts > 0 then
      now[c.id] = true
      vh.emit("office_case", {from = ID, id = c.id, office = "court", title = "Small claims: " .. c.about, text = (c.mine and "Against " or "From ") .. c.who .. ", $" .. c.sum .. ".", acts = acts, due = c.filed and c.day or c.due})
    end
    if c.mine and not c.filed and not c.got.demand then
      now["post|" .. c.id] = true
      vh.emit("office_case", {from = ID, id = "post|" .. c.id, office = "post", title = "A registered demand", text = "To " .. c.who .. ": $" .. c.sum .. ", or it goes to court.", acts = {{act = "demand", text = "Send it registered", right = "$" .. M.demandPrice(false), why = M.whyDemand(c, false)}}, due = c.due})
    end
  end
  for id in pairs(shown) do if not now[id] then vh.emit("office_case_drop", {from = ID, id = id}) end end
  shown = now
end
vh.on("office_ask", office)
vh.on("office_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  local id = tostring(v.id)
  local c = M.find((id:gsub("^post|", "")))
  local function answer(text, ok, more) vh.emit("office_said", {from = ID, id = v.id, text = text, ok = ok, more = more}) end
  if not c then return answer("That is settled already.", false) end
  if v.act == "demand" then
    local why = M.whyDemand(c, false)
    answer(why or M.demand(c, false) and "It goes out today, registered. They have until tomorrow." or "That did not work.", why == nil)
  elseif v.act == "file" then
    local why = M.whyFile(c, true)
    local day = not why and M.file(c, false, true)
    answer(why or day and "Filed. The hearing is " .. M.days(day - S.day()) .. ", between 9 and 16." or "That did not work.", day and true or false)
  elseif v.act == "hear" then
    local why = M.whyHear(c, false)
    answer(why or "Down the hall, second door. Good luck.", why == nil, why == nil)
    if not why then vh.after(900, function() if M.find(c.id) then M.hear(c, false) end end) end
  end
end)

-- ---------------------------------------------------------------- on the phone
local function paper()
  local items = {}
  if not my or #my.claims == 0 then items[1] = {kind = "text", text = "Nobody owes you anything, and nobody wants anything from you. Wages that were not paid, a deposit, a dent or a bad repair come here."} end
  if my then
    M.items(items)
    for i, d in ipairs(my.debts) do
      if i == 1 then items[#items + 1] = {kind = "section", text = "What you still owe"} end
      items[#items + 1] = {text = d.what:gsub("^%l", string.upper), right = "$" .. d.sum, sub = "$" .. math.min(d.sum, d.part) .. " a day"}
      items[#items + 1] = {kind = "button", act = "rest" .. i, text = "Pay all of it now", right = "$" .. d.sum, why = not canPay(d.sum) and "You do not have $" .. d.sum or nil}
    end
    for i, d in ipairs(my.done) do
      if i == 1 then items[#items + 1] = {kind = "section", text = "Settled"} end
      items[#items + 1] = {text = d.about:gsub("^%l", string.upper), sub = d.why:gsub("^%l", string.upper), right = d.sum > 0 and (d.mine and "+$" or "-$") .. d.sum or "$0", tone = d.won and "good" or "quiet"}
    end
  end
  return items
end
local function sub()
  local count = my and #my.claims or 0
  return count == 0 and (my and #my.debts > 0 and "You still owe something" or "Nothing open") or count == 1 and "1 claim, " .. M.state(my.claims[1]):gsub("^%u", string.lower) or count .. " claims"
end
local function docs() vh.emit("docs", {from = ID, list = {{id = "claims", group = "Police", name = "Small claims", sub = sub(), tone = my and #my.claims > 0 and "warn" or "quiet", items = paper()}}}) end
vh.on("docs_ask", docs)
local function press(act)
  local rest = tostring(act or ""):match("^rest(%d+)$")
  local d = rest and my and my.debts[tonumber(rest)]
  if d then
    local paid, no = payDebt(d, d.sum)
    if paid then say("paid. That is over") else unpaid(d.sum, no) end
    changed()
  elseif my then M.press(act) end
end
vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == ID then press(v.act) end end)
vh.on("date_ask", function() if my then M.again() end end)
vh.on("day_ask", function() local c = my and M.today() if c then vh.emit("day_line", {from = "Court office", text = "small claims today, between 9 and 16"}) end end)

-- ---------------------------------------------------------------- page
local page = vh.page("Court office")
local pick, dirty = 1, false
local function chosen() return my and my.claims[math.min(pick, #my.claims)] end
local priced                                     -- S.cost(1000) when the rows were written
function build()
  priced = S.cost(1000)
  page:clear()
  page:section("Small claims")
  page:status("Open", function() return my and tostring(#my.claims) or "-" end)
  page:status("What you owe", function() local sum = 0 for _, d in ipairs(my and my.debts or {}) do sum = sum + d.sum end return "$" .. sum end)
  page:status("The last ones", function()        -- the eight that are kept stood in Documents only
    local won, got, paid = 0, 0, 0
    for _, d in ipairs(my and my.done or {}) do
      if d.won then won = won + 1 end
      if d.mine then got = got + d.sum else paid = paid + d.sum end
    end
    local all = my and #my.done or 0
    return all == 0 and "none" or won .. " won, " .. all - won .. " lost: +$" .. got .. ", -$" .. paid
  end)
  page:help("All of it is in Documents on your phone, too: Small claims.")
  local list = my and my.claims or {}
  if #list == 0 then page:info("Nothing is open. Wages that were not paid, a deposit, a dent or a bad repair come by letter.")
  else
    pick = math.min(pick, #list)
    local names = {}
    for i, c in ipairs(list) do names[i] = i .. ": $" .. c.sum .. ", " .. c.who end
    page:choice("Claim", names, pick, function(i) pick = i end)
    page:status("About", function() local c = chosen() return c and M.owns(c) or "-" end)
    page:status("Where it stands", function() local c = chosen() return c and M.state(c) or "-" end)
    page:status("Proof", function() local c = chosen() return c and (c.mine and "yours " or "theirs ") .. c.proof .. " of 100" .. (c.counter and ", yours " .. c.counter or "") or "-" end)
    page:status("Chance in court", function() local c = chosen() return c and M.chance(c) .. " %" or "-" end)
    page:section("Collect proof")
    for _, p in ipairs(M.PROOF) do page:action(p.text .. (p.price and " ($" .. S.cost(p.price) .. ")" or ""), function() local c = chosen() if c then M.collect(c, p.id) end end) page:help(p.sub .. ".") end
    page:section("What you do")
    page:action("Send a registered demand", function() local c = chosen() if c then M.demand(c, true) end end)
    page:action("File it at the courthouse", function() local c = chosen() if c then M.file(c, false) end end)
    page:help("Between 9 and 16. $30, and the hearing is tomorrow.")
    page:action("File it by phone", function() local c = chosen() if c then M.file(c, true) end end)
    page:help("$45, and the hearing is in two days. Of a claim against you: the court decides, it costs nothing.")
    page:action("Go in to the hearing", function() local c = chosen() if c then M.hear(c, false) end end)
    page:action("Be heard on the phone", function() local c = chosen() if c then M.hear(c, true) end end)
    page:help("The judge believes you a little less.")
    page:action("The way to the courthouse", way)
    page:action("Pay it", function() local c = chosen() if c and not c.mine then M.payAll(c) end end)
    page:action("Offer half", function() local c = chosen() if c and not c.mine then M.half(c) end end)
    page:help("Both only for a claim against you.")
    page:action("Let it be", function() local c = chosen() if c then M.drop(c) end end)
  end
  cfg = page:settings({
    {id = "own", label = "Claims that arise by themselves", section = "How it works", default = true, help = "In testing. At most one in four days: a last wage, a repair that did not hold, a dent. Off: only what other parts send."},
    {id = "people", label = "They wait at the courthouse", default = true, help = "In testing. On the day of the hearing the other side stands there and offers to settle. Needs experimental spawning."},
  })
  page:section("Try it")
  page:action("Try it: somebody owes you money", function()
    if not S.free() then return say("not now") end
    if not M.open{from = ID, id = "try:" .. vh.ticks(), against = "A neighbour", about = "a borrowed drill came back broken", sum = 120, proof = 40, kind = "neighbour"} then say("the court office is full") end
  end)
  page:help("In testing. A small claim of $120, from the letter to the judge.")
  page:action("Try it: the hearing is today", function()
    local c = chosen()
    if not c then return say("nothing is open") end
    c.filed, c.day = true, S.day()
    save() changed()
    say("the judge hears you today, between 9 and 16")
  end)
end
local function refresh() if dirty then dirty = false; build(); docs(); office() end end
function changed() if not dirty then dirty = true; vh.after(50, refresh) end end      -- once for all that happens in the same moment
build()

-- ---------------------------------------------------------------- the clock
vh.every(1000, function()
  local me = S.me()
  if not me then return end
  if turn() or S.cost(1000) ~= priced then changed() end      -- what life costs changes with Economy, and the rows name prices
  if not my then return end
  local held = mission() and "a mission" or S.engaged()      -- a hearing you cannot come to is put off, not lost
  if held and held ~= "work" then M.held(held) end
  if mission() then return end
  if M.busy then vh.emit("event_running", {id = ID}) end      -- the street begins nothing beside a hearing
  owedTick()
  local car = S.car(me)
  pace[3], pace[2], pace[1] = pace[2], pace[1], car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
  lookDent()
  local today = S.day()
  if seenDay ~= today then
    if not seenDay or today < seenDay then M.earlier() my.next = math.min(my.next, today + EVERY) for _, d in ipairs(my.debts) do d.day = math.min(d.day, today + 1) end end
    seenDay = today
    if my.on ~= today then my.on = today; save() end
    debts()
    for i = #my.later, 1, -1 do                   -- the repair that breaks again
      local r = my.later[i]
      if today >= r.day or r.day > today + 2 then
        table.remove(my.later, i)
        if today >= r.day then own(25, {kind = "repair", against = "The workshop", about = "the repair did not hold: " .. r.what, sum = r.sum, proof = math.random(30, 55)}) end
      end
    end
    changed()
  end
  if #my.wait > 0 and S.free() then
    local v = table.remove(my.wait, 1)
    save()
    local c, why = M.open(v)
    if not c then vh.emit("claim_done", {from = v.from, id = v.id, won = false, sum = 0, why = why}) end
  end
  M.tick()
  if cfg then lookDoor() end
end)
local function reload()                           -- a load, a death, the other one: a question of the judge that is still open goes with it
  whose, seenDay, dent, crashes = nil, nil, nil, {}
  if M then M.busy = nil; if M.panel then vh.note_close(M.panel); M.panel = nil end end
  door = nil turn() changed()
end
vh.on("save_loaded", reload)                      -- the store belongs to this save again
vh.on("player_spawned", reload)
vh.on_stop(function()
  if my then for _, c in ipairs(my.claims) do L.unvisit(c.id); L.drop(c.id) end end
  for id in pairs(shown) do vh.emit("office_case_drop", {from = ID, id = id}) end
  if M.panel then vh.note_close(M.panel) end
  vh.emit("docs", {from = ID, list = {}})
end)
