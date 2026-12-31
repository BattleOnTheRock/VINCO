-- Neighbours: four to six people around each home of yours, with a name, a temper and a memory. Built-in mod of VINCO (PolyForm
-- Noncommercial 1.0.0), off until you switch it on. First version, untested in game.
--   people     folk.lua: who they are, what they think of you, who speaks for you and who against you
--   matters    matters.lua: noise, a car before the drive, parcels, money and tools, tomatoes, a hedge, and a quarrel that can be settled
--   at home    one of them stands outside now and then. Talk to them: what they like to hear depends on their temper
--   party      every two weeks one street has a party. You come with something, sit with somebody, and say a word, or send a cake
--   court      money that never comes back, and a quarrel nobody settles, go to small claims (Court office, or Record and court)
-- It needs a home: Home and sleep tells "home_folk" {from, list = {{k, name, x, y, z, area, people = {{name, mood, her}}}}} when it is asked
-- with "home_folk_ask". Without a home of yours nothing happens, and the page says what to do.
-- Nothing in a mission, at most one new thing a day, and nobody stands there unasked more than once in ten minutes.

local ID, PATH = "neighbours", "d:neighbours|street"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local L = load(vh.read_file("letters.lua"), "=letters")()(vh, ID, S)
local cfg, F, M
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("neighbours: " .. string.format(...)) end
local function say(text) vh.notify("Neighbours: " .. text) end
local function mission() return vh.has("mission") and vh.mission() ~= false end
local function notNow(big)                        -- why S.free() says no: every no has its reason
  local me = S.me()
  local why = mission() and "a mission runs" or me and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 and "the police are after you" or nil
  return (big and "Not now" or "not now") .. (why and ", " .. why or "")
end
local FROM, TO, NEAR = 17, 22, 60                 -- the hours of a party; metres that count as at home
local function every() return math.max(7, math.min(28, math.tointeger(tonumber(cfg and cfg.every)) or 14)) end      -- the setting: days between two parties

-- ---------------------------------------------------------------- whose neighbours
-- Who is played, and where the store keeps each one's neighbours, is whose.lua's (a copy, as in Street life and Night out):
-- "who_jason", "who_lucia", and the plain "who" for somebody else. Before that this part kept the third one under "who_you".
local lives = load(vh.read_file("whose.lua"), "=whose")()(vh)
if vh.store.get("who", nil) == nil and type(vh.store.get("who_you", nil)) == "table" then vh.store.set("who", vh.store.get("who_you", nil)) end      -- once; the old one stays
local whose, my, seenDay
local function whoPlays() if not S.me() then return nil end lives.check() return lives.now() end      -- at once: whose.lua looks once a second
local function open(raw)
  raw = type(raw) == "table" and raw or {}
  local m = {people = type(raw.people) == "table" and raw.people or {}, claims = type(raw.claims) == "table" and raw.claims or {}, quiet = type(raw.quiet) == "table" and raw.quiet or {}, matters = {}, last = raw.last,
    dues = {}, next = tonumber(raw.next), party = type(raw.party) == "table" and tonumber(raw.party.day) and type(raw.party.k) == "string" and raw.party or nil, partyNext = tonumber(raw.partyNext)}
  for _, x in ipairs(type(raw.matters) == "table" and raw.matters or {}) do if type(x) == "table" and type(x.id) == "string" and type(x.k) == "string" and tonumber(x.due) then m.matters[#m.matters + 1] = x end end
  for _, x in ipairs(type(raw.dues) == "table" and raw.dues or {}) do if type(x) == "table" and tonumber(x.sum) and #m.dues < 20 then m.dues[#m.dues + 1] = x end end      -- money that did not fit: see give()
  return m
end
local function save() if whose and my then lives.set("who", my, whose) end end
local changed
local function turn()
  local now = whoPlays()
  if not now or now == whose then return false end
  if my and my.party then L.unvisit("party") end
  whose, my, seenDay = now, open(lives.get("who", nil, now)), nil
  local at = my.party and my.party.day and F and F.homes and F.homes[my.party.k]      -- the party of the one who is played now stands in the
  if at then L.again("party", "Street party, " .. at.name, my.party.day, FROM, at) end      -- Planner again: the other one's was taken out above
  return true
end

-- ---------------------------------------------------------------- money
local function pay(sum, what, back)               -- the wallet first, else the account. back: it is lent, not spent
  sum = math.floor(sum)
  if sum < 1 then return true end
  local ok = false
  if sum <= 5000 and (vh.cash() or 0) >= sum then ok = vh.cash_take(sum, what) == true elseif (vh.bank() or 0) >= sum then ok = vh.bank_take(sum, what) == true end
  if ok then if back then vh.emit("untaxed", {amount = -sum, what = what}) else vh.emit("expense", {from = ID, what = what, sum = sum, kind = "home"}) end end
  return ok
end
local function give(sum, what, kind, again)       -- into the wallet, else the account. Neither takes it: it waits in my.dues, and the tick tries again
  sum = math.floor(sum)
  if sum < 1 then return true end
  local ok = (vh.cash() or 0) + sum <= 20000 and sum <= 5000 and vh.cash_add(sum, what) or vh.bank_add(sum, what)
  if ok then if kind == "dirty" then vh.emit("income", {from = ID, what = what, sum = sum, kind = kind}) else vh.emit("untaxed", {amount = sum, what = what}) end
  elseif not again and my then
    my.dues[#my.dues + 1] = {sum = sum, what = what, kind = kind}
    save()
    say("$" .. sum .. " did not reach you. It is kept for you")
  end
  return ok and true or false
end
local nextDue = 0
local function payDues(now)                       -- every ten seconds, one at a time
  if now < nextDue or not my or #my.dues == 0 then return end
  nextDue = now + 10000
  local d = my.dues[1]
  if give(d.sum, d.what, d.kind, true) then table.remove(my.dues, 1) save() say("$" .. math.floor(d.sum) .. " that were kept for you are yours now") end
end

-- ---------------------------------------------------------------- what the town decided
local rule                                        -- {id, till}
vh.on("town_rule", function(_, v) if type(v) == "table" then rule = v.id and {id = v.id, till = tonumber(v.till) or 0} or nil end end)
local function ruled(id) return rule ~= nil and rule.id == id and S.day() <= rule.till end
vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = ID, ids = {"quiet"}}) end)
vh.after(2500, function() vh.emit("town_rule_ask", {}) end)

local H = {S = S, L = L, ID = ID, PATH = PATH, my = function() return my end, save = save, say = say, log = log, pay = pay, give = give, rule = ruled, changed = function() if changed then changed() end end}
F = load(vh.read_file("folk.lua"), "=folk")()(vh, H)
H.F = F
M = load(vh.read_file("matters.lua"), "=matters")()(vh, H)
turn()

local heardAt = -1e9
vh.on("home_folk", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  heardAt = vh.ticks()
  if F.heard(v.list) then log("%d homes", #F.order); if changed then changed() end end
end)
local function has() return #F.order > 0 and vh.ticks() - heardAt < 900000 end      -- Home and sleep was switched off: they are strangers again
local function where()                            -- the home you stand at
  local k, d = F.near()
  return k and d <= NEAR and k or nil, d
end
vh.on("vouch_ask", function(_, v)
  if type(v) ~= "table" or v.id == nil or not has() or not my or cfg and cfg.vouch == false then return end
  local list = F.vouch()
  if #list > 0 then vh.emit("vouch", {id = v.id, list = list}) end
end)
vh.on("claim_done", function(_, v) if type(v) == "table" and v.from == ID and my then M.ended(v) end end)
L.answered(function(id, what)
  if not my then return end
  if id == "party" then return H.party(what) end
  local m = M.find(id)
  if m then M.act(m, what, false) end
end)

-- ---------------------------------------------------------------- what they notice by themselves
local shots = -1e9
local function noise(k, what)                     -- the one who minds most writes
  local worst
  for _, p in ipairs(F.at(k)) do if not p.theirs and (not worst or p.temper.bad > worst.temper.bad) then worst = p end end
  F.all(k, what == "shots" and -5 or -3)
  if worst then M.open("noise", worst, {shots = what == "shots" or nil}) end
end
vh.on("home_party", function(_, v) if type(v) == "table" and v.late and type(v.k) == "string" and F.known(v.k) and my and not mission() then noise(v.k, "party") end end)
-- A car left in the middle of the street before the houses: somebody says so. Whose car it is nobody asks.
local parkedAt = -1e9
vh.on("left_vehicle", function()
  if not my or not cfg.matters or not has() or mission() then return end
  local k, d = F.near()
  local car = d and d <= 60 and vh.native("PLAYER::GET_PLAYERS_LAST_VEHICLE")
  if not car or car == 0 or vh.ticks() - parkedAt < 1800000 then return end
  vh.after(45000, function()                      -- you only wanted to bring something in
    local me = S.me()
    if not my or mission() or not me or not S.there(car) or S.car(me) or not F.known(k) then return end
    local at = S.pos(car)
    local road = vh.road_near({x = at.x, y = at.y, z = at.z})
    if S.far(S.pos(me), at) < 12 or not road or S.far(road, at) > 2.5 or math.abs(road.z - at.z) > 3 then return end
    local worst
    for _, p in ipairs(F.at(k)) do if not worst or p.temper.bad > worst.temper.bad then worst = p end end
    if not worst then return end
    parkedAt = vh.ticks()
    F.change(worst, -2, "your car stood in the middle of the street")
    say(worst.name .. ": \"Is that yours, in the middle of the street? People want to get through\"")
    changed()
  end)
end)
vh.on("town_meeting", function(_, v)              -- you spoke for or against: some of them were there
  if type(v) ~= "table" or not v.mine or not has() or not my then return end
  local k = F.near()
  for i, p in ipairs(k and F.at(k) or {}) do F.change(p, (i % 2 == 0) == (v.mine == "yes") and 2 or -1, nil, true) end
end)

-- ---------------------------------------------------------------- talking to them
-- What they like to hear, by temper; the first is the one they like, the second changes little, the third goes wrong.
local TALK = {
  strict = {"I put mine out on Monday night, to be safe", "Is it?", "I throw mine over the fence"},
  easy = {"It is. Got a chair for me?", "It could rain", "I have no time for this"},
  nosy = {"Late, yes. And you should have heard why", "I read", "Do you count my lamps?"},
  proud = {"It is the straightest fence in the street", "Mine is older", "Is that why it leans?"},
  shy = {"I won't keep you. Have a good day", "Have you been away?", "You never talk to anybody, do you?"},
  kind = {"I could smell it from the road. I would love some", "I ate, thank you", "What do you want for it?"},
}
local talking
local function sore(p) return (tonumber(F.of(p).sore) or 0) > S.day() end      -- you hit them or pointed a gun at them: for some days there is no small talk
local function chat(p, k)                         -- k: 1.5 at the door, 1 on the phone
  local e = F.of(p)
  if sore(p) then return say(p.name .. " does not want to talk to you, after what you did") end
  if e.said == S.day() then return say("you have talked today") end
  local t, turnBy = TALK[p.temper.id], (S.day() + p.i) % 3
  local options = {}
  for i = 0, 2 do local j = (turnBy + i) % 3 + 1; options[i + 1] = {id = tostring(j), text = t[j]} end
  local ok = vh.talk{name = p.name, side = F.is(p), level = math.max(1, math.min(5, F.trust(p) // 20 + 1)), text = p.temper.hello .. ".", options = options, seconds = 40, ped = talking and talking.ped or nil,
    on_answer = function(id)
      if not id then return end
      e.said = S.day()
      local by = id == "1" and 4 * k or id == "2" and 1 or -4
      F.change(p, by, id == "1" and "a good talk" or id == "3" and "you were rude to them" or nil, true)
      say(p.name .. (id == "1" and " smiles" or id == "2" and " nods" or " has something to do in the house"))
      vh.emit("calm", {by = id == "1" and 0.08 or 0})
      changed()
    end}
  if not ok then say("not now. Try again in a moment") end
end
local function sorry(p, k)
  local e = F.of(p)
  if e.sorry == S.day() then return say("you said so today") end
  e.sorry = S.day()
  if sore(p) then                                 -- a word a day; it takes more than one
    e.sore = e.sore - 1
    F.change(p, 2 * k, "you said sorry", true)
    say(sore(p) and p.name .. " heard you. It is not forgotten yet" or p.name .. " needs a moment, and then says that it is all right")
    return changed()
  end
  local bad = false
  for _, x in ipairs(e.log) do if (tonumber(x.by) or 0) < 0 then bad = true end end
  F.change(p, bad and 5 * k or 0, bad and "you said sorry" or nil, true)
  say(bad and p.name .. " needs a moment, and then says that it is all right" or p.name .. " does not know what for")
  changed()
end
local function present(p)
  local e = F.of(p)
  if (e.gift or -99) + 5 > S.day() then return say("one present in five days is enough") end
  if not pay(S.cost(25), "a present for a neighbour") then return say("you do not have $" .. S.cost(25)) end
  e.gift = S.day()
  F.change(p, 8, "a present from you", true)
  say(p.name .. " did not expect that")
  changed()
end
local function watch(p)                           -- they keep an eye on the house
  if sore(p) then return say(p.name .. " does not want to talk to you, after what you did") end
  if F.trust(p) < 60 then return say(p.name .. " does not know you well enough for that") end
  vh.emit("home_watch", {from = ID, k = p.k, till = S.day() + 3, name = p.name})
  say(p.name .. " keeps an eye on the house for three days")
end
local function talkTo(p)                          -- at the door: first what is open, then the rest
  local m = M.with(p)
  local angry = sore(p)
  local options, text = {}, angry and "You? After what you did? Say what you want, and stay where you are." or F.trust(p) < 25 and "Oh. It is you." or p.temper.hello .. "."
  if m and not angry then
    text = M.text(m)
    for _, o in ipairs(M.options(m)) do options[#options + 1] = {id = "m:" .. o.id, text = o.text, right = o.price and "$" .. S.cost(o.price) or nil} end
  end
  local e = F.of(p)
  if angry then options[1] = {id = "sorry", text = "Say sorry", why = e.sorry == S.day() and "You said so today" or nil}
  elseif #options < 3 then
    options[#options + 1] = {id = "chat", text = "Talk for a while", why = e.said == S.day() and "You have talked today" or nil}
    options[#options + 1] = {id = "sorry", text = "Say sorry", why = e.sorry == S.day() and "You said so today" or nil}
    if F.trust(p) >= 60 then options[#options + 1] = {id = "watch", text = "Could you keep an eye on the house?"} end
  end
  options[#options + 1] = {id = "bye", text = "Have a good day"}
  local ok = vh.talk{name = p.name, side = F.is(p), level = math.max(1, math.min(5, F.trust(p) // 20 + 1)), text = text, options = options, seconds = 60, ped = talking and talking.ped or nil,
    on_answer = function(id)
      if not id or id == "bye" then return end
      local what = id:match("^m:(.+)$")
      if what then if m and M.find(m.id) then M.act(m, what, true) end
      elseif id == "chat" then vh.after(300, function() chat(p, 1.5) end) elseif id == "sorry" then sorry(p, 1.5) elseif id == "watch" then watch(p) end
    end}
  if not ok then say("not now. Try again in a moment") end
end
local LOOKS = {her = {"a_f_x_aa_genpop_casual_mixed_mid_00"}, him = {"a_m_x_aa_genpop_casual_mixed_mid_00"}}
local looks = vh.store.get("looks", {})           -- home|name -> the look they were first seen with
if type(looks) ~= "table" then looks = {} end
local function look(p)
  local id = p.k .. "|" .. p.name
  if looks[id] then return looks[id] end
  for _, q in ipairs(vh.nearby_people(80, 24)) do -- somebody from this street whose look fits the name
    local key = S.alive(q) and vh.model_key(q)
    local model = key and tostring(vh.model_name(key) or ""):lower() or ""
    if model:find("^a_") and (model:find("^a_f_") ~= nil) == p.her and n("PED::IS_PED_HUMAN", q) and not (vh.has("story_person") and vh.story_person(q)) then
      looks[id] = S.keep(q)
      vh.store.set("looks", looks)
      return looks[id]
    end
  end
  return p.her and LOOKS.her or LOOKS.him
end
local function hitByYou(q) return S.there(q.ped) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q.ped, S.me(), true, false) == true end
local function died(p, you)                       -- whoever stood there is dead. The street does not forget whose doing it was
  M.died(p)
  if F.die(p) then say(p.name .. " is dead") end
  if you then F.all(p.k, -15, "you killed a neighbour") end
  changed()
end
local function aimedAt(q) return S.there(q.ped) and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), q.ped) == true end
local function struck(q)                          -- you hit them, and they live
  if not q or q.over or not q.whom or not S.alive(q.ped) then return end
  if not hitByYou(q) then
    if not aimedAt(q) then q.held = nil return end
    q.held = (q.held or 0) + 1
    if q.held < 2 then return end                 -- looked at twice, a second apart: no accident
    F.of(q.whom).sore = S.day() + 2
    F.change(q.whom, -10, "you pointed a gun at them")
    S.leave(q, "gun", "flee")
    say(q.whom.name .. ": \"Put that away! Are you mad?\"")
    return changed()
  end
  F.of(q.whom).sore = S.day() + 4
  F.change(q.whom, -20, "you hit them")
  S.leave(q, "hurt", "flee")
  say(q.whom.name .. ": \"Are you out of your mind? Stay away from me\"")
  changed()
end
local function stand(p, right, ahead, pose, on_use, stay)      -- -> the person; right and ahead of the home's spot, or of you
  local h = F.homes[p.k]
  local me = S.me() and S.pos(S.me())
  local at = me and S.far(me, h) < 25 and me or h
  local a = n("ENTITY::GET_ENTITY_HEADING", S.me()) or 0
  local o, why = S.person{model = look(p), at = {x = at.x + math.cos(a) * right - math.sin(a) * ahead, y = at.y + math.sin(a) * right + math.cos(a) * ahead, z = me and S.far(me, h) < 25 and me.z or h.z},
    heading = a + math.pi, pose = pose, name = p.name, text = "Talk to " .. p.name, stay = stay or 120000, radius = 3, on_use = on_use, gone = function(how, q) if talking == q then talking = nil end if how == "dead" then died(p, hitByYou(q)) end end}
  if o then o.whom = p end
  return o, why
end
local visitDay                                    -- one of them a day comes out by themselves
local function comeOut(k, asked)
  if talking or S.room() == 0 or not S.free() or S.car(S.me()) then return asked and say(not S.free() and notNow() or talking and "not now, somebody is at your door already" or S.car(S.me()) and "not now, get out of the car first" or "not now, too many people are around") end
  local best
  for _, p in ipairs(F.at(k)) do if not p.theirs and not sore(p) and (M.with(p) or not best) then best = p end end
  if best and not M.with(best) then
    local own = {}
    for _, p in ipairs(F.at(k)) do if not p.theirs and not sore(p) then own[#own + 1] = p end end
    best = own[math.random(#own)]
  end
  if not best then return end
  if not asked then S.called() end
  local q, why = stand(best, 4, 6, "wait", function() talkTo(best) end)
  if q then talking = q elseif asked then say("nobody comes out: " .. (why == "spawn" and "SETTINGS > Labs > experimental spawning is off" or "the street is full")) end
end

-- ---------------------------------------------------------------- the street party
local party                                       -- while it runs: {k, people, met}
local function partyDay() local p = my and my.party return p and p.day == S.day() and S.hour() >= FROM and S.hour() < TO end
local function endParty(by, text, words)
  local p = my.party
  if not p then return end
  my.party, my.partyNext = nil, S.day() + every()
  save()
  L.drop("party")
  L.unvisit("party")
  if by ~= 0 then F.all(p.k, by, text) end
  if party then for _, q in ipairs(party.people) do S.leave(q, "party over") end party = nil end
  if words then say(words) end
  changed()
end
function H.party(what)                            -- the answer to the letter, or a button
  local p = my.party
  if not p then return end
  if what == "come" then p.come = true save() say("you are on the list. " .. (p.day == S.day() and "Tonight" or "It begins at 17") .. ", at " .. (F.homes[p.k] and F.homes[p.k].name or "home")) changed()
  elseif what == "cake" then
    if not pay(S.cost(60), "a cake for the street party") then return say("you do not have $" .. S.cost(60)) end
    endParty(4, "you sent a cake to the party", "the cake is on its way, with your name on it")
  elseif what == "no" then endParty(-1, "you did not want to come to the party", "they are sorry about it") end
end
local function whyNoParty()
  if not my or not my.party then return "Nobody plans one" end
  local d = my.party.day - S.day()
  if d > 0 then return d == 1 and "It is tomorrow" or "It is in " .. d .. " days" end
  if S.hour() < FROM then return "It begins at 17" end
  if where() ~= my.party.k then return "It is at " .. (F.homes[my.party.k] and F.homes[my.party.k].name or "your home") end
  if party and party.busy then return "One thing at a time" end
  if not S.free() then return notNow(true) end
end
local function join()                             -- three decisions: what you bring, whom you sit with, what you say
  local why = whyNoParty()
  if why then return say(why:gsub("^%u", string.lower)) end
  local k = my.party.k
  party = party or {k = k, people = {}}
  party.busy = true
  local function stop() if party then party.busy = false end say("they go on until ten. Come back if you like") end
  local function ask(o, fn)
    o.side, o.seconds = "Street party", 60
    o.on_answer = function(id) if not id or not my.party or not party then return stop() end vh.after(300, function() if my.party and party then fn(id) end end) end
    if not vh.talk(o) then party.busy = false say("not now. Try again in a moment") end
  end
  local people = {}
  for _, p in ipairs(F.at(k)) do people[#people + 1] = p end
  table.sort(people, function(a, b) return F.trust(a) < F.trust(b) end)
  local worst, best = people[1], people[#people]
  local function ask1(fn)                         -- what you brought stands on the table: broken off and come back, nobody asks again
    if party.by then return fn(party.by) end
    ask({name = best.name, text = "There you are! We have a table and too little on it. What did you bring?", options = {{id = "food", text = "Enough for everybody", right = "$" .. S.cost(40), why = (vh.cash() or 0) + (vh.bank() or 0) < S.cost(40) and "Not enough money" or nil},
      {id = "drink", text = "Something to drink", right = "$" .. S.cost(15)}, {id = "none", text = "Myself"}}}, function(gift)
      party.by = gift == "food" and pay(S.cost(40), "food for the street party") and 6 or gift == "drink" and pay(S.cost(15), "drinks for the street party") and 4 or 1
      fn(party.by)
    end)
  end
  ask1(function(by)
    ask({name = best.name, text = "Sit down. There is a chair next to me, and one next to " .. worst.name .. ", who is " .. F.is(worst) .. " with you.", options = {{id = "best", text = "Next to you, then"}, {id = "worst", text = "I sit with " .. worst.name}, {id = "all", text = "I walk around"}}}, function(seat)
      if seat == "best" then F.change(best, 5, "you sat together at the party", true) elseif seat == "worst" then F.change(worst, 9, "you sat down with them at the party", true) else by = by + 1 end
      ask({name = worst.name, text = "And now somebody has to say a few words. You, for example.", options = {{id = "short", text = "To this street"}, {id = "joke", text = "I could tell you why the hedge is so high"}, {id = "long", text = "Some of you still owe me a quiet night"}}}, function(word)
        if word == "short" then by = by + 2 elseif word == "joke" then by = by + (math.random(100) <= 60 and 4 or -2) else by = by - 5 end
        vh.emit("fed", {food = 0.4, drink = 0.4})
        vh.emit("calm", {by = 0.25})
        S.deed("street_party", {points = 1, seen = "witness"})
        S.news("A street party went on until ten", {kind = "city"})
        vh.note{kind = "info", title = "Street party", text = by >= 7 and "They still talk about it tomorrow" or by >= 3 and "A good evening" or "It got quiet after your words"}
        endParty(by, by >= 3 and "you were at the party" or "what you said at the party")
      end)
    end)
  end)
end
local function scene()                            -- up to three of them stand there while you are near
  if party and #party.people > 0 or not partyDay() or cfg.people == false or where() ~= my.party.k or not S.free() or S.room() == 0 then return end
  party = party or {k = my.party.k, people = {}}
  local poses, i = {"drink", "eat", "dance"}, 0
  for _, p in ipairs(F.at(my.party.k)) do
    if i >= 3 or S.room() == 0 then break end
    i = i + 1
    local q = stand(p, i * 1.8 - 3.6, 6, poses[i], join, 600000)
    if not q then break end
    party.people[i] = q
  end
end
local function invite(k)
  local h = F.homes[k]
  my.party = {k = k}
  my.party.day = L.visit("party", "Street party, " .. h.name, S.day() + 2, FROM, h)
  save()
  L.send{id = "party", sender = F.at(k)[#F.at(k)].name, subject = "Street party", due = my.party.day, app = "phone.docs", path = PATH, answers = {{id = "come", text = "I will be there"}, {id = "cake", text = "I send a cake, $" .. S.cost(60)}, {id = "no", text = "I cannot come"}},
    text = "It is that time again: tables on the road, from 17 to 22, at " .. h.name .. ". In " .. (my.party.day - S.day()) .. " days. Bring something, or only yourself."}
  log("party at %s on day %d", k, my.party.day)
  changed()
end

-- ---------------------------------------------------------------- on the phone
local function docs()
  local items = {}
  if not has() then items[1] = {kind = "text", text = "You have no home of your own yet, so nobody lives next door. Buy one in the app Homes or on the page Home and sleep: that part has to be on."}
  else
    if my.party then
      local d = my.party.day - S.day()
      items[1] = {kind = "card", text = "Street party", sub = F.homes[my.party.k] and F.homes[my.party.k].name or nil, right = d < 1 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days", tone = "good", fields = {{"Begins", "17:00"}, {"Ends", "22:00"}}}
      items[2] = {kind = "button", act = "join", text = "Go to the party", why = whyNoParty()}
      items[3] = {kind = "button", act = "cake", text = "Send a cake", right = "$" .. S.cost(60)}
    end
    for _, m in ipairs(my.matters) do
      local p = F.find(m.k, m.name)
      if p then
        items[#items + 1] = {kind = "card", text = M.ALL[m.what].subject, sub = p.name .. ", " .. F.homes[m.k].name, tone = "warn", fields = {{"Until", m.due <= S.day() and "tonight" or m.due == S.day() + 1 and "tomorrow" or "in " .. m.due - S.day() .. " days"}}}
        items[#items + 1] = {kind = "text", text = M.text(m)}
        for _, o in ipairs(M.options(m)) do items[#items + 1] = {kind = "button", act = "m:" .. o.id .. ":" .. m.id, text = o.text, right = o.price and "$" .. S.cost(o.price) or nil, why = o.here and where() ~= m.k and "Be at home for that" or nil} end
      end
    end
    for _, k in ipairs(F.order) do
      items[#items + 1] = {kind = "section", text = F.homes[k].name}
      for _, p in ipairs(F.at(k)) do
        local t, e = F.trust(p), F.of(p)
        items[#items + 1] = {text = p.name, sub = p.temper.text:gsub("^%l", string.upper) .. ", " .. p.work .. (e.log[1] and ". Last: " .. e.log[1].text or ""), right = F.word(t), tone = t >= 60 and "good" or t < 30 and "bad" or "quiet"}
      end
    end
  end
  vh.emit("docs", {from = ID, list = {{id = "street", group = "Home", name = "Neighbours", sub = not has() and "No home yet" or #my.matters > 0 and "Somebody waits for an answer" or my.party and "A street party is planned" or "All quiet", tone = my and #my.matters > 0 and "warn" or "quiet", items = items}}})
end
vh.on("docs_ask", function() if my then docs() end end)
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not my then return end
  local act = tostring(v.act)
  local what, id = act:match("^m:([^:]+):(.+)$")
  local m = id and M.find(id)
  if act == "join" then join() elseif act == "cake" then H.party("cake")
  elseif m then
    for _, o in ipairs(M.options(m)) do if o.id == what and o.here and where() ~= m.k then return say("be at home for that") end end
    M.act(m, what, false)
  end
end)
local function contacts()                         -- the ones around the home nearest to you
  local list = {}
  local k = has() and my and F.near()
  for _, p in ipairs(k and F.at(k) or {}) do
    if not p.theirs then
      local e = F.of(p)
      list[#list + 1] = {id = p.k .. "|" .. p.name, name = p.name, sub = "Neighbour, " .. F.homes[k].name .. ": " .. F.is(p), say = p.temper.hello .. ".", acts = {
        {act = "chat", text = "Talk for a while", why = e.said == S.day() and "You have talked today" or nil}, {act = "sorry", text = "Say sorry", why = e.sorry == S.day() and "You said so today" or nil},
        {act = "gift", text = "Send a present", right = "$" .. S.cost(25), why = (e.gift or -99) + 5 > S.day() and "One in five days is enough" or nil}, {act = "watch", text = "Keep an eye on the house", why = F.trust(p) < 60 and "They do not know you well enough" or nil}}}
    end
  end
  vh.emit("contacts", {from = ID, list = list})
end
vh.on("contacts_ask", contacts)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not my then return end
  local k, name = tostring(v.id):match("^(.+)|([^|]+)$")
  local p = k and F.find(k, name)
  if not p then return end
  if v.act == "chat" then chat(p, 1) elseif v.act == "sorry" then sorry(p, 1) elseif v.act == "gift" then present(p) elseif v.act == "watch" then watch(p) end
end)
vh.on("date_ask", function() if my and my.party and F.homes[my.party.k] then L.again("party", "Street party, " .. F.homes[my.party.k].name, my.party.day, FROM, F.homes[my.party.k]) end end)
vh.on("day_ask", function() if my and my.party and my.party.day == S.day() then vh.emit("day_line", {from = "Neighbours", text = "street party from 17"}) end end)

-- ---------------------------------------------------------------- page
local page = vh.page("Neighbours")
local pick, dirty = 1, false
local priced                                     -- S.cost(1000) when the rows were written
local function build()
  priced = S.cost(1000)
  page:clear()
  page:section("Around your home")
  if not has() then
    page:info("You have no home of your own yet, so nobody lives next door.")
    page:help("Switch on Home and sleep and buy a home there, or in the app Homes on your phone. One room is enough.")
  else
    local k = F.near() or F.order[1]
    page:status("Home", function() local q = F.near() return q and F.homes[q].name or "-" end)
    page:help("The people around the home nearest to you. All of them are in Documents on your phone: Neighbours.")
    local names, people = {}, F.at(k)
    for i, p in ipairs(people) do
      names[i] = p.name
      page:status(p.name, function() return F.is(p) .. " (" .. F.trust(p) .. "), " .. p.temper.text end)
    end
    pick = math.min(pick, #people)
    page:section("One of them")
    page:choice("Neighbour", names, pick, function(i) pick = i end)
    page:status("What they do", function() local p = people[pick] return p and p.work or "-" end)
    page:status("What they remember", function() local p = people[pick]; local e = p and F.of(p).log[1] return e and e.text or "nothing yet" end)
    page:action("Talk on the phone", function() local p = people[pick] if p then chat(p, 1) end end)
    page:help("Once a day. What they like to hear depends on who they are. At the door it counts more.")
    page:action("Say sorry", function() local p = people[pick] if p then sorry(p, 1) end end)
    page:action("Send a present ($25)", function() local p = people[pick] if p then present(p) end end)
    page:action("Keep an eye on the house", function() local p = people[pick] if p then watch(p) end end)
    page:help("From 60 of 100: for three days burglars stay away.")
    page:section("What is open")
    if #my.matters == 0 then page:info("Nothing. Letters come when something happens.") end
    for _, m in ipairs(my.matters) do
      page:info(m.name .. ": " .. M.ALL[m.what].subject)
      for _, o in ipairs(M.options(m)) do page:action(o.text .. (o.price and " ($" .. S.cost(o.price) .. ")" or ""), function()
        if o.here and where() ~= m.k then return say("be at home for that") end
        if M.find(m.id) then M.act(m, o.id, false) end
      end) end
    end
    page:status("Street party", function() local p = my and my.party local d = p and p.day - S.day() return not p and "none planned" or d < 1 and "today, from 17" or "in " .. d .. " days" end)
    page:action("Go to the party", join)
    page:help("From 17 to 22 at that home. Bring something, sit with somebody, say a word.")
  end
  cfg = page:settings({
    {id = "matters", label = "Things that happen", section = "How it works", default = true, help = "In testing. At most one new thing a day: noise, a car before the drive, parcels, money, a hedge. By letter, or at the door."},
    {id = "people", label = "Neighbours come out", default = true, help = "In testing. While you are at home one of them stands outside once a day. Needs experimental spawning."},
    {id = "party", label = "Street parties", default = true, help = "In testing. Every two weeks, with a letter two days ahead."},
    {id = "every", label = "Days between two street parties", min = 7, max = 28, step = 7, default = 14, unit = "days", help = "Counts from the end of the next party."},
    {id = "vouch", label = "They speak for you, or against you", default = true, help = "In testing. For permits, the court and the register: friendly ones give their word, angry ones as well."},
  })
  page:section("Try it")
  page:action("Try it: something happens", function()
    if not has() then return say("you need a home first") end
    if not S.free() then return say(notNow()) end
    if not M.new(where() or F.near() or F.order[1]) then say("enough is open. Answer that first") end
  end)
  page:action("Try it: somebody comes out", function() local k = where() if not k then return say("be at your home for that") end comeOut(k, true) end)
  page:action("Try it: a street party today", function()
    if not has() then return say("you need a home first") end
    if my.party then L.unvisit("party") end
    my.party = {k = where() or F.near() or F.order[1], day = S.day(), come = true}
    save() changed()
    say("tables stand on the road, from 17 to 22")
  end)
end
local function refresh() if dirty then dirty = false; build(); if my then docs() end end end
function changed() if not dirty then dirty = true; vh.after(50, refresh) end end
build()

-- ---------------------------------------------------------------- the clock
vh.every(1000, function()
  local me = S.me()
  if not me then return end
  if turn() or S.cost(1000) ~= priced then changed() end      -- what life costs changes with Economy, and the rows name prices
  if not my or not cfg then return end
  if mission() then                                -- nobody stands at your door, or at a party table, through a mission
    if talking then S.leave(talking, "a mission began") end
    if party and not party.busy then for _, q in ipairs(party.people) do S.leave(q, "a mission began") end party.people = {} if not party.by then party = nil end end
    return
  end
  payDues(vh.ticks())
  if not has() then return end
  struck(talking)
  if party then for _, q in ipairs(party.people) do struck(q) end end
  local today, k = S.day(), where()
  if seenDay ~= today then
    if not seenDay or today < seenDay then        -- a start, or an older save: nothing lies further ahead than it can
      M.earlier()
      my.next = math.min(my.next or today + 1, today + 3)
      my.partyNext = math.min(my.partyNext or today + 4, today + every())
      if my.party then my.party.day = math.min(my.party.day, today + 14) end
    else F.fade() end
    seenDay = today
    save()
    changed()
  end
  M.tick(k)
  if my.party and not F.known(my.party.k) then my.party = nil L.unvisit("party") save() changed()
  elseif my.party and (today > my.party.day or today == my.party.day and S.hour() >= TO) and not (party and party.busy) then endParty(my.party.come and -5 or -1, my.party.come and "you said you would come to the party" or "you were not at the party") end
  if k and n("PED::IS_PED_SHOOTING", me) == true and vh.ticks() - shots > 600000 then shots = vh.ticks(); noise(k, "shots") end
  if S.hour() >= 9 and S.hour() < 21 and S.free() then
    if cfg.matters and today >= my.next then
      my.next = today + math.random(1, 3)
      save()
      M.new(k or F.order[math.random(#F.order)])
    elseif cfg.party and not my.party and today >= my.partyNext - 2 then invite(k or F.order[math.random(#F.order)])
    elseif k and cfg.people and visitDay ~= today and not talking and S.mayCall(15) and not S.car(me) then visitDay = today; if math.random(100) <= 60 then comeOut(k) end end
  end
  if k and my.party then scene() end
  if party and k ~= party.k and not party.busy then for _, q in ipairs(party.people) do S.leave(q, "you left") end party.people = {} if not party.by then party = nil end end
end)
vh.every(300000, function() vh.emit("home_folk_ask", {}) end)
vh.after(1500, function() vh.emit("home_folk_ask", {}) end)
local function reload() whose, seenDay, party, visitDay, talking = nil, nil, nil, nil, nil turn() vh.emit("home_folk_ask", {}) changed() end
vh.on("save_loaded", reload)                      -- the store belongs to this save again
vh.on("player_spawned", reload)
vh.on_stop(function()
  if my then
    for _, m in ipairs(my.matters) do L.drop(m.id) end
    if my.party then L.unvisit("party"); L.drop("party") end
  end
  vh.emit("docs", {from = ID, list = {}})
  vh.emit("contacts", {from = ID, list = {}})
end)
