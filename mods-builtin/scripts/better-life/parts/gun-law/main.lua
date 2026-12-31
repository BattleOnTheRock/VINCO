-- Gun permits: classes, a course, a check, a practice at the range, a list of your guns, and a ban for whoever does harm. Part of Better
-- Life, built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
--   guns.txt     which gun belongs to which class        law.lua      the rules, without the game
--   hands.lua    what is in your hands, putting it away  course.lua   the stories of the courses
--   people.lua   the clerk, the range, officers, passers-by           pages.lua    phone and the page of the mod
--   permit.lua   the one permit of 1.0.0, the same file as in Licence and wallet and in Economy: they show ours while this part runs
-- No gun is ever taken away or deleted, and no ammunition touched. "Locked" and "seized" are words of this part: switched off, everything
-- is as before at once. Missions, the arena and the fights of our own mods are free, always.
-- Until you have chosen (page, phone, or the one question) this part says nothing, allows every sale, and the permit stays with the others as in 1.0.0.
-- Told, every ten seconds and when it changes, and on "gun_law_ask":
--   "gun_law" {mode = "consequences"/"locked"/"strict", who, classes = {free, own, carry, hunting, guard, collector = "none"/"applied"/
--             "valid"/"rests"/"expired"}, ban = {till = day or "good", why, left = days} or nil, list = {{key, name, class, since = day,
--             state = "free"/"waiting"/"locked", why}}, now = {hand, carried, crew}, permit}
--     class of a gun: own (handguns), hunting, collector or forbidden. now: what an officer finds at this moment, for Police Supremacy
--     and Traffic stop: hand is the gun in the hand, carried the worst one on you, each {key, name, class, what, ok, grade, fine, say,
--     todo, forged, hot}; crew: how many armed people sit in your car. permit: as in permit.lua, and "who"
--   "gun_buy_answer" {key, ok, why, wait}
-- Heard: "gun_buy" {key, name, class, price, from} before a mod sells one, "gun_got" {key, from, hot} after it handed one over,
--   "gun_found" {from, key, what, searched, closely, who} an officer looked at it: what follows is done here, "gun_ban_set" {days or good, why,
--   id}, "gun_ban_lift" {why}, "guns_free" {from}: every few seconds while your mod runs a fight, "register", "record", "verdict", "tone".

local ID = "gun-law"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local P = load(vh.read_file("permit.lua"), "=permit")()()
local L = load(vh.read_file("law.lua"), "=law")()()
local G = load(vh.read_file("guns.lua"), "=guns")()(vh.read_file("guns.txt"))
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("gun-law: " .. string.format(...)) end
local DAY = L.DAY
local cfg = {mode = 1, wait = 3, valid = 28, bans = true, menu = true, remind = true, visits = true, clerk = true, crowd = true, officers = true}      -- filled below
local page = vh.page("Gun permits")
local OFFICE = "Gun permit office"
local function say(text) vh.notify(OFFICE .. ": " .. text) end
local days = L.days

-- ---------------------------------------------------------------- one drawer for each character, and a clock of its own
local who, my
local function save() if who then vh.store.set("who_" .. who, my) end end
local function enter(ped)                          -- another model than the two of the story keeps the drawer that is open
  local name = tostring((vh.model_name(vh.model_key(ped) or 0)) or ""):lower()
  local now = name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or who or "you"
  if now == who then return false end
  who, my = now, L.fresh()
  local s = vh.store.get("who_" .. now, nil)
  if type(s) == "table" then for k, v in pairs(s) do if my[k] == nil or type(my[k]) == type(v) then my[k] = v end end end
  my.met = type(my.met) == "table" and my.met or {}
  local last = vh.store.get("played", nil)         -- whoever was played last in this save: for the other one no time went by
  if last ~= now then
    vh.store.set("played", now)
    if last ~= nil then my.seen = nil end
  end
  return true
end
local function calendar(still)                     -- true: an older save was loaded, or a long jump: then no time went by for us
  local now = S.minute()                           -- still: a mission runs, and our clock stands for as long
  local by = now - (my.seen or now)
  my.seen = now
  if by > 0 and by <= 3 * DAY then if not still then my.clock = my.clock + by end return false end
  return by ~= 0
end
local function mission() return vh.has("mission") and vh.mission() ~= false end      -- nil: it cannot be told, so it counts as one

-- ---------------------------------------------------------------- what the others say
local heard = {}                                   -- event -> {at, v}
for _, e in ipairs({"register", "record", "economy", "licence", "work", "body", "tone", "at_home", "custody", "own_arrest_state"}) do
  vh.on(e, function(_, v) if type(v) == "table" and (v.who == nil or who == nil or v.who == who) then heard[e] = {at = vh.ticks(), v = v} end end)
end
local freeAt = -1e9                                -- a fight of one of our mods runs
local function said(e, ms) local h = heard[e]; return h and vh.ticks() - h.at < ms and h.v or nil end
local function ours(v) return v and (v.who == nil or v.who == who) and v or nil end      -- of the other character it is none of ours
local function registered() return ours(said("register", 30000)) end
local function whole(v) return math.max(0, math.floor(tonumber(v) or 0)) end
local function facts()                             -- how things stand, in the words of law.lua
  local ped = S.me()
  local rec, w = ours(said("record", 60000)), said("work", 30000)
  local at = {wanted = ped ~= nil and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0, warrant = rec and rec.warrant == true or false, open = 0, probation = 0, convictions = 0, worst = 0}
  local ranks = w and type(w.ranks) == "table" and w.ranks or {}
  local held = w and type(w.contracts) == "table" and w.contracts or {}
  at.job = held.guard == true or (tonumber(ranks.guard) or 0) > 0 or (tonumber(ranks.security) or 0) > 0
  local r = registered()
  if r then
    at.open, at.probation, at.pardon = whole(r.open), whole(r.probation), 40
    for _, e in ipairs(type(r.entries) == "table" and r.entries or {}) do
      if type(e) == "table" and e.level == "conviction" then
        at.convictions, at.worst, at.violent = at.convictions + 1, math.max(at.worst, whole(e.grade)), at.violent or e.violent == true
        if tonumber(e.till) then at.convictedDays = math.max(at.convictedDays or 0, whole(e.till - S.day())) end
      end
    end
    if at.convictions == 0 and whole(r.convictions) > 0 then at.convictions, at.worst, at.violent = whole(r.convictions), whole(r.worst), r.violent == true end
    if at.convictedDays == 0 then at.convictedDays = nil end
  elseif rec then
    at.open, at.probation = whole(rec.open), whole(rec.probation)
    local c = type(rec.convicted) == "table" and rec.convicted or nil
    if c then at.convictions, at.worst, at.violent, at.convictedDays = 1, whole(c.grade), c.violent == true, whole(c.days) > 0 and whole(c.days) or nil end
  end
  return at
end
local function mode()
  if cfg.mode == 1 then
    local t = said("tone", 3600000)
    return t and ({serious = "locked", strict = "strict"})[t.value] or "consequences"
  end
  return ({"consequences", "locked", "strict"})[cfg.mode - 1] or "consequences"
end

-- ---------------------------------------------------------------- letters and money
local function letter(subject, text, path)
  vh.emit("mail", {from = ID, sender = OFFICE, subject = subject, text = text, app = "phone.web", path = "site:" .. ID .. "|permits" .. (path and "#" .. path or "")})
end
local function economy() return said("economy", 15000) end
local function book(what) return (tostring(what):gsub("^%l", string.upper)) end      -- as the account book words it
local function pay(sum, what)                      -- a bill with Economy, else out of the wallet at once. The sum, or nil
  local cost = S.cost(sum)
  if sum <= 0 then return 0 end
  if economy() then vh.emit("bill", {from = OFFICE, what = what, amount = cost, kind = "licence", t = S.minute()}) return cost end
  local ok, why = vh.cash_take(cost, book(what))
  if not ok then say("not paid, " .. tostring(why)) return nil end
  vh.emit("expense", {from = ID, what = what, sum = cost, kind = "law", t = S.minute()})
  return cost
end
local function canPay(sum) return economy() ~= nil or (vh.cash() or 0) >= S.cost(sum) end
local function fine(sum, what)                     -- without Economy: what you have on you, at once. Answers what is still open
  if economy() then return sum end
  local part = math.floor(math.min(sum, vh.cash() or 0))
  if part < 1 or not vh.cash_take(part, "A fine") then return sum end
  vh.emit("expense", {from = ID, what = "a fine, " .. what, sum = part, kind = "law", t = S.minute()})
  return sum - part
end

-- ---------------------------------------------------------------- what the others hear
local hands, people, pages                         -- hands.lua, people.lua, pages.lua
local toldAt, toldWhat, toldPaper = -1e9, nil, nil
local function free()                              -- nothing counts now: a mission, or a fight that one of our mods started
  return mission() or vh.ticks() - freeAt < 9000 or said("custody", 8000) ~= nil and said("custody", 8000).on == true
end
local function place(ped)                          -- where you may have a gun out: at home, at a range, in a gun shop
  if said("at_home", 12000) then return "home" end
  return people and people.place(S.pos(ped))
end
local function drunk()
  local b = said("body", 15000)
  return b ~= nil and (tonumber(b.drunk) or 0) >= 40
end
local function crew(ped)                           -- armed people in your car
  local car, c = S.car(ped), 0
  if not car then return 0 end
  for seat = -1, 3 do
    local ok, p = pcall(n, "VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, seat)
    if ok and p and p ~= 0 and p ~= ped and S.alive(p) and n("WEAPON::IS_PED_ARMED", p, 4) == true then c = c + 1 end
  end
  return c
end
local function look(o)                             -- what an officer finds: {hand, carried, crew}. o: {closely}
  local ped = S.me()
  if not ped or free() then return {crew = 0} end
  local at, k = place(ped), hands.key(ped)
  local on = {place = at, duty = facts().job, closely = o and o.closely}
  local out = {crew = crew(ped)}
  local g = k and G.of(k)
  if g then on.hand = true; out.hand = L.judge(my, g.key, g.name, g.class, on); on.hand = nil end
  if at ~= "home" then
    for key in pairs(hands.have) do
      g = G.of(key)
      local e = L.entry(my, key)
      if not (e and (e.stored or e.lost or e.seized and e.seized > my.clock)) then out.carried = L.worse(out.carried, L.judge(my, key, g.name, g.class, on)) end
    end
  end
  return out
end
local function paper()                             -- the one permit of 1.0.0; its number goes up when it changes
  local p = L.paper(my)
  local now = table.concat({tostring(p.have), tostring(p.fake), p.check, p.hold, tostring(p.why), tostring(p.over)}, "|")
  if my.paper ~= now then my.paper = now; my.ver[ID] = (my.ver[ID] or 0) + 1; toldPaper = nil end
  p.who, p.ver = who, my.ver
  return p
end
local function snapshot()
  local v = {mode = mode(), who = who, classes = {free = "valid"}, list = L.list(my), now = look(), permit = paper()}
  for _, k in ipairs(L.ORDER) do v.classes[k] = L.state(my, k) end
  local today = S.day()
  for _, g in ipairs(v.list) do g.since, g.left = today - (my.clock - g.since) // DAY, nil end
  local d = L.banDays(my)
  if d then v.ban = {till = d == "good" and "good" or today + d, why = my.ban.why, left = d ~= "good" and d or nil} end
  return v
end
local function tell(force)
  if not my or not my.begun or not S.me() then return end
  local v = snapshot()
  local s = vh.json.encode(v)
  local now = vh.ticks()
  if not force and s == toldWhat and now - toldAt < 10000 then return end
  toldAt, toldWhat = now, s
  vh.emit("gun_law", v)
  vh.emit("talk_fact", {name = "permit", value = L.valid(my, "carry")})
end
local function changed() save(); tell(true) end

local H = {n = n, S = S, L = L, G = G, guns = G, P = P, cfg = cfg, log = log, say = say, days = days, mode = mode, facts = facts, pay = pay, canPay = canPay, fine = fine, letter = letter, save = save, changed = changed, look = look,
           mission = mission, free = free, drunk = drunk, OFFICE = OFFICE, ID = ID, place = place}
function H.real(left) return math.max(1, math.floor((left or 0) * 2 / 60 + 0.5)) end      -- game minutes in real ones
function H.my() return my end
function H.who() return who end
function H.atHome() return said("at_home", 12000) ~= nil end
function H.registered() return registered() ~= nil end

-- ---------------------------------------------------------------- have it, or begin at nothing
local function begin(how)                          -- "list": what is there is registered and stays free; "zero"
  if not my or my.begun then return end
  my.begun, my.asked, my.seen = how, true, S.minute()
  if not my.before then                            -- the permit of 1.0.0, the newer of the two; it is kept, and given back when this part goes
    for _, x in ipairs({said("licence", 3600000) or false, said("economy", 3600000) or false}) do
      local t = x and (x.permit or type(x.licences) == "table" and x.licences.permit)
      if type(t) == "table" and (t.who == nil or t.who == who) then my.before = my.before and P.join(my.before, P.read(t)) or P.read(t) end
    end
    if my.before then for k, v in pairs(my.before.ver) do my.ver[k] = math.max(v, my.ver[k] or 0) end end
  end
  if my.before then
    local b = my.before
    L.take(my, how == "list" and b or {hold = b.hold, why = b.why})
  end
  for key in pairs(hands.have) do
    local g = G.of(key)
    local x = L.add(my, key, g.name, g.class, "start")
    if how == "list" then x.old = true end
    x.told = L.gunState(my, x)
  end
  log("%s begins: %s, permit of 1.0.0 %s", who, how, next(my.permit) and "taken over" or "none")
  say(how == "list" and "your guns are on the list, and they stay free. New ones need a permit" or "you begin at nothing. The course is the first step")
  changed()
end
H.begin = begin
local function ask()                               -- "Later" is asked once more, on another day; then it is left to you
  local last = my.askedOn ~= nil
  S.called()
  my.asked, my.askedOn = last or nil, S.day()
  save()
  vh.decide{title = "Your guns", text = "From now on guns need a permit. Shall what you have be registered, or do you want to begin at nothing?", note = "Nothing is taken away. You can change your mind on the mod's page.",
    options = {{id = "list", text = "Register what is there"}, {id = "zero", text = "Begin at nothing"}}, confirm = "That's it", cancel = "Later", seconds = 90,
    on_answer = function(id) if id == "list" or id == "zero" then begin(id)
      elseif last and my and not my.begun then say("we do not ask again. On the page Gun permits you find both under Begin") end end}
end
function H.restart(how)                            -- from the page: the other choice; the papers go back to the start
  if not my then return end
  local met, ver, before = my.met, my.ver, my.before
  my = L.fresh()
  my.met, my.seen, my.ver, my.before = met, S.minute(), ver, before
  if before then before.hold = 0 end
  begin(how)
end

-- ---------------------------------------------------------------- what the days bring
local NAME = {}
for k, i in pairs(L.INFO) do NAME[k] = i.name end
local WHAT = {
  granted = function(k) letter("Your answer: yes", NAME[k] .. ": we looked at everything, and nothing speaks against it. It is valid for " .. L.VALID .. " days of the game." .. (k == "own" and " Each new gun is released after a short wait. To carry one you need the carry permit." or ""), k); say(NAME[k] .. ": granted") S.deed("gun_permit", {points = 1}) end,
  refused = function(k, why) letter("Your answer: no", NAME[k] .. ": not this time. The reason: " .. why .. ". " .. "You can apply again as soon as that is settled.", k); say(NAME[k] .. ": refused. " .. why) end,
  waits = function(k) letter("Your application waits", NAME[k] .. ": something about you is still open. We go on as soon as it is settled, and the fee is not lost.", k) end,
  query = function(k) letter("A question back", NAME[k] .. ": " .. L.question(my, k)[1] .. " Answer within two days.", k); say("a question about your application. The letter is on your phone") end,
  lie = function(k)
    letter("Your answer: no", NAME[k] .. ": you wrote that there is no conviction. There is one. That is an offence, and for three days we take no application from you.", k)
    say(NAME[k] .. ": refused, and your lie was noticed")
    H.offence("a false statement for a gun permit", 2, {fine = 300, evidence = 80})
  end,
  soon = function(k, d) if cfg.remind then letter("Your permit runs out", NAME[k] .. ": it is valid for " .. days(d) .. " more. You renew it without a test.", k); say(NAME[k] .. ": runs out in " .. days(d)); S.date("renew." .. k, "Renew: " .. NAME[k], S.day() + d, 12) end end,
  expired = function(k) letter("Your permit has run out", NAME[k] .. ": it does not count any more. You can still renew it, without a test.", k); say(NAME[k] .. ": has run out") end,
  guard_over = function() say("your contract as a guard is over, and with it the guard permit") end,
  free = function(e) say(e.name .. " is released") end,
  carry_back = function() say("you may carry a gun again") end,
  rest_over = function() say("your gun permits count again") end,
  ban = function(how) H.banned(how) end,
  ban_over = function(why, fresh) H.unbanned(why, fresh) end,
  late = function() letter("Your guns", "The day to hand them in is over. If an officer finds one on you now, that is a crime, and the ban begins again. You can still hand them in, at any gun shop or police station.", "ban") end,
  court_yes = function() letter("The court has decided", "Half of the time that was left is let off. Do not make us regret it.", "ban"); say("the court lets you off half of what was left of your ban") end,
  court_no = function() letter("The court has decided", "Not now. Something happened in the meantime. You can ask again.", "ban") end,
  missing = function(e, key) letter("Where is your " .. e.name .. "?", "It is on your list, and it seems you do not have it any more. Report it lost or stolen. If you do not and it turns up somewhere, it is your fault.", "g" .. string.format("%X", key)) end,
  turned_up = function(e)
    letter("Your " .. e.name .. " has turned up", "Somebody did something bad with it. It stood on your list, and you never reported it missing.", "list")
    H.offence("not reporting a missing gun", 1, {fine = 200})
  end,
}
local keptDay                                      -- the day of our clock that is in the store
local function pass()                              -- the clock, and everything that is due
  local held = mission()
  local jump = calendar(held)
  if jump then hands.recount(); for _, e in pairs(my.guns) do e.gone, e.reminded = nil, nil end end
  if held then return end                          -- in a mission no letter comes and no fine: what is due waits for its end
  local list = L.tick(my, facts())
  for _, x in ipairs(list) do log("day %.2f: %s %s", my.clock / DAY, x[1], type(x[2]) == "table" and x[2].name or tostring(x[2])); WHAT[x[1]](table.unpack(x, 2)) end
  if #list > 0 then changed() end
  if my.clock // DAY ~= keptDay then               -- once a day of the game: a load does not take more than that from the clock
    if keptDay and #list == 0 then save() end
    keptDay = my.clock // DAY
  end
end

-- ---------------------------------------------------------------- bans and matters with the police
local no = 0
function H.offence(what, grade, o)                 -- into the record. o: {seen, evidence, fine, key}
  no = no + 1
  local id = string.format("%s:%d.%d", ID, S.minute(), no)
  local sum = (o.fine or 0) > 0 and S.cost(o.fine) or 0
  local due = grade == 1 and (sum > 0 and fine(sum, what) or 0) or nil      -- a small one is paid at once, the others wait for the court
  vh.emit("offence", {id = id, from = ID, what = what, grade = grade, seen = o.seen or "officer", evidence = o.evidence or 75, who = o.who, fine = sum, due = due, area = S.area(), day = S.day(), key = "gun", gun = true})
  S.deed("gun_offence", {seen = o.seen or "officer", who = o.who, points = grade == 1 and -1 or -4})
  if due and due > 0 and economy() then vh.emit("bill", {from = "Police", what = what, amount = due, kind = "fine", offence = id, t = S.minute()}) end
  if grade >= 2 and L.contact(my, id) then H.three() end
end
function H.three()
  letter("An appointment", "Three matters with the police in seven days. Your permits rest until you have talked to an officer. Go to a police station, or have the talk on the phone.", "home")
  say("your permits rest until you have been to an appointment")
  local at = people.nearest("police")
  S.date("appointment", "Appointment about your gun permits", S.day() + 1, 10, at)
end
function H.appointment()
  if not L.wake(my, "contacts") then return false end
  S.undate("appointment")
  say("the talk is over, your permits count again")
  changed()
  return true
end
function H.banned(how)
  local b, d = my.ban, L.banDays(my)
  local long = d == "good" and "for good" or "for " .. days(d)
  letter(how == "new" and "A gun ban" or "Your gun ban is longer", "Reason: " .. b.why .. ". You must not have a gun " .. long .. "." .. (how == "new" and " You have one day to hand yours in, at any gun shop or police station. You get them back afterwards." or "")
    .. (d == "good" and " Only a pardon ends it." or ""), "ban")
  say("gun ban " .. long .. ". " .. b.why)
  if how == "new" then S.date("hand_in", "Last day to hand your guns in", S.day() + 1, S.hour()) end
end
function H.unbanned(why, fresh)
  S.undate("hand_in") S.undate("visit")
  letter("Your gun ban is over", (why == "pardon" and "You were pardoned. " or "The time is over. ") .. "You get your guns back." .. (fresh and " Your permits have to be applied for anew, your courses still count." or " Your permits count again."), "home")
  say("your gun ban is over")
end
local function ban(o)
  local how = L.ban(my, o)
  if not how then return end
  if how == "shorter" then say("your gun ban is shorter now: " .. days(L.banDays(my)) .. " more") return changed() end
  log("ban %s: %s, %s", how, o.good and "for good" or tostring(o.days) .. " days", tostring(o.why))
  H.banned(how)
  changed()
end
function H.lift(why)                               -- the switch, the row, a pardon
  if not my or not my.ban then return false end
  L.lift(my)
  H.unbanned(why or "time")
  changed()
  return true
end
-- An officer looked at a gun. j: L.judge's answer; o: {from, who, searched}. Everything that follows is done here, once a minute at most.
local caughtAt = {}
function H.caught(j, o)
  local now = vh.ticks()
  if not j or now - (caughtAt[j.what] or -1e9) < 60000 then return end
  if j.ok and not (j.hot and o.searched) then return end
  caughtAt[j.what] = now
  local e = L.entry(my, j.key)
  local name = j.name or "a gun"
  log("caught: %s with %s, %s", j.what, name, j.hot and "from a crime" or "clean")
  if not j.ok then
    if j.what == "hand" then H.warned("You carried a gun openly", o)
    elseif j.grade == 1 then H.offence(({no_carry = "carrying a gun without a carry permit", waiting = "a gun that is not released yet", expired = "a gun with a permit that has run out"})[j.what], 1, {fine = j.fine, who = o.who})
    else
      if j.what == "banned" then L.again(my) H.offence("a gun in spite of a gun ban", 3, {fine = j.fine, who = o.who, evidence = 90}) H.banned("longer")
      elseif j.what == "forbidden" then H.offence("a forbidden weapon", 3, {fine = j.fine, who = o.who, evidence = 90})
      elseif j.what == "forged" then
        my.fake = nil
        vh.emit("forged_found", {what = "gun", from = ID})
        H.offence("a forged gun permit", 2, {fine = j.fine, who = o.who, evidence = 90})
      else H.offence(j.what == "wrong_class" and "a gun without the right permit" or "a gun without a permit", 2, {fine = j.fine, who = o.who}) end
      if e then e.seized = my.clock + 10 * DAY end
      vh.notify("Police: " .. name .. " is seized. " .. (j.todo or ""))
    end
  end
  if j.hot and e then                              -- two matters at once
    e.hot, e.seized = nil, my.clock + 10 * DAY
    H.offence("a gun that comes from a crime", 2, {fine = 400, who = o.who, evidence = 45})
    vh.notify("Police: this gun was used in a crime, long before you had it. It is seized")
  end
  changed()
end
function H.warned(why, o)                          -- carried openly, threatened, drunk with a gun
  local how = L.warn(my)
  if how == "warning" then
    letter("A warning", why .. ", and " .. (o and o.witness and "somebody told the police" or "an officer saw it") .. ". The next time within 14 days you lose the right to carry for five days.", "carry")
    vh.notify("Police: a warning. " .. why)
  elseif how == "carry" then
    letter("You may not carry a gun", why .. ", for the second time. For five days your guns stay at home.", "carry")
    vh.notify("Police: you may not carry a gun for five days")
  else H.offence("a gun in the open", 1, {fine = 100, who = o and o.who, seen = o and o.witness and "witness" or nil}) end
  changed()
end
function H.handIn(where)
  local c = L.handIn(my)
  S.undate("hand_in")
  say(c == 0 and "there was nothing to hand in" or (c == 1 and "one gun" or c .. " guns") .. " handed in" .. (where and ", " .. where or "") .. ". You get them back when the ban is over")
  changed()
end
function H.fetch()                                 -- handed in without a ban, or by mistake
  for _, e in pairs(my.guns) do e.stored = nil end
  changed()
end

-- ---------------------------------------------------------------- hands.lua asks
function H.blocked(key)                            -- why the gun in the hand goes away, and the minutes that are left; nil: it stays
  local g = G.of(key)
  if not my.begun or not g or mode() == "consequences" or free() then return nil end
  local ped = S.me()
  local e = L.entry(my, key) or L.add(my, key, g.name, g.class, "found")
  local s, why, left = L.gunState(my, e)
  if s == "free" then return nil end
  if s == "waiting" and place(ped) == "range" or people and people.practising() and not L.banned(my) then return nil end      -- under the eyes of the man at the range
  return why, left
end
function H.told(key, why, left)
  local g = G.of(key)
  local more = left and (H.real(left) == 1 and " in about one real minute" or " in about " .. H.real(left) .. " real minutes") or ""
  vh.notify(g.name .. " goes away again: " .. why .. (left and why == "not released yet" and ", released" or "") .. more)
end
function H.defended(key)                           -- a shot in self-defence with a gun that was locked: it stands in the record
  local e = L.entry(my, key)
  if L.banned(my) then return H.offence("a gun during a gun ban, in self-defence", 2, {seen = "witness", evidence = 40, fine = 200}) end
  if hands.began == "you" and vh.ticks() - (hands.beganAt or -1e9) < 15000 then return H.offence("a shot with a gun without a permit, and you began", 2, {seen = "witness", evidence = 50, fine = 250}) end
  H.offence("a gun without a permit, in self-defence", 1, {seen = "witness", evidence = 40, fine = 0})
  log("self-defence with %s", e and e.name or "a gun")
end
local sourceAt, source, menuAt, menuOpen = -1e9, nil, -1e9, false
vh.on("menu_opened", function() menuOpen = true end)
vh.on("menu_closed", function() menuOpen, menuAt = false, vh.ticks() end)
function H.found(g, quiet)                         -- with you now, and it was not before
  if not my or not my.begun then return end
  local e = L.entry(my, g.key)
  if e then
    local was = L.back(my, e)
    if was and not quiet then e.told = L.gunState(my, e); say(e.name .. " is there again, the report is taken back"); changed() end
    return
  end
  local now, at = vh.ticks(), people and people.shop(S.pos(S.me()))
  local from, hot = "found", nil
  if source and now - sourceAt < 12000 and (source.key == nil or source.key == g.key) then from, hot = source.from, source.hot
  elseif menuOpen or now - menuAt < 3000 then from = "menu"
  elseif at then from = at.name end
  e = L.add(my, g.key, g.name, g.class, from)
  if hot then e.hot = true end
  local s, why, left = L.gunState(my, e)
  log("new gun: %s, class %s, from %s: %s%s", g.name, g.class, from, s, hot and ", from a crime" or "")
  if not quiet and from ~= "menu" then
    if s == "waiting" then say(g.name .. (H.real(left) == 1 and " is on your list. It is released in about one real minute" or " is on your list. It is released in about " .. H.real(left) .. " real minutes"))
    elseif s == "locked" then say(g.name .. " is on your list, but " .. (why == "forbidden" and "nobody may have this one" or why)) end
  end
  changed()
end
function H.missing(g, quiet)
  if not my or not my.begun then return end
  local e = L.entry(my, g.key)
  if not e or e.gone or e.lost then return end
  if quiet or g.class == "forbidden" or e.from == "menu" then my.guns[string.format("%X", g.key)] = nil      -- another save, or a grenade that was thrown
  else e.gone = my.clock; log("%s is not with you any more", g.name) end
  changed()
end

-- ---------------------------------------------------------------- the events
vh.on("gun_law_ask", function() tell(true) end)
vh.on("gun_buy", function(_, v)                    -- always answered at once, so that nobody waits; not chosen yet: everything may be sold
  if type(v) ~= "table" then return end
  local key = math.tointeger(tonumber(v.key))
  local g = key and G.of(key)
  local class = g and g.class or key == nil and type(v.class) == "string" and v.class or "free"
  local ok, why, wait = true, nil, 0
  if my and my.begun and not free() then ok, why, wait = L.buy(my, class) end
  vh.emit("gun_buy_answer", {key = v.key, ok = ok, why = why, wait = wait or 0, ["for"] = v.from})
  if ok then source, sourceAt = {from = type(v.from) == "string" and v.from or "found", key = key}, vh.ticks() end
end)
vh.on("gun_got", function(_, v)
  if type(v) ~= "table" then return end
  source, sourceAt = {from = type(v.from) == "string" and v.from:sub(1, 40) or "found", key = math.tointeger(tonumber(v.key)), hot = v.hot == true}, vh.ticks()
end)
vh.on("expense", function(_, v)                    -- the Backroom does not say which gun it was, only that something was paid
  if type(v) == "table" and v.from == "backroom" then source, sourceAt = {from = "backroom", hot = math.random(3) == 1}, vh.ticks() end
end)
vh.on("gun_found", function(_, v)
  if type(v) ~= "table" or v.from == ID or not my or not my.begun or free() then return end
  local on = look({closely = v.closely == true})
  local j = on.hand and v.key and on.hand.key == math.tointeger(tonumber(v.key)) and on.hand or v.searched and L.worse(on.hand, on.carried) or on.hand
  H.caught(j, {from = v.from, who = v.who and tostring(v.who) or nil, searched = v.searched == true})
end)
vh.on("gun_ban_set", function(_, v)
  if type(v) ~= "table" or not my or not my.begun then return end
  if L.wake(my, "charge") then log("the verdict is there") end
  ban{days = tonumber(v.days), good = v.good == true, why = v.why, id = v.id, exact = v.exact == true, more = tonumber(v.more)}
end)
vh.on("course_done", function(_, v)               -- the hunting course of the part Outdoors is as good as ours
  if type(v) ~= "table" or v.id ~= "hunting" or not my or not my.begun or my.course.hunt then return end
  my.course.hunt = my.clock
  log("the hunting course of %s counts for the permit", tostring(v.from):sub(1, 40))
  vh.notify("The hunting course counts for the hunting permit")
  changed()
end)
vh.on("gun_ban_lift", function(_, v) if my and my.begun then H.lift(type(v) == "table" and v.why == "pardon" and "pardon" or "time") end end)
local setAt = -1e9
vh.on("licence_set", function(_, v)                -- court, as in 1.0.0; with the register its own word counts
  if type(v) ~= "table" or v.kind ~= "gun" or not my or not my.begun or registered() or mission() or whole(v.suspend) == 0 then return end
  setAt = vh.ticks()
  ban{days = whole(v.suspend), why = v.why, soft = true}
end)
vh.on("verdict", function(_, v)
  if type(v) ~= "table" or not my or not my.begun then return end
  if L.wake(my, "charge", v.id) then say("the verdict is there, your permits do not rest for it any more") end
  if v.result ~= "free" and v.result ~= nil and not registered() then
    local what = tostring(v.what or "a verdict"):lower()
    local how = L.sentence(my, {what = v.what, grade = v.grade, violent = v.violent == true, gun = v.gun == true or what:find("gun", 1, true) ~= nil or what:find("weapon", 1, true) ~= nil, days = ({3, 10, 20})[whole(v.grade)], id = v.id})
    if how then H.banned(how) end
  end
  changed()
end)
vh.on("offence", function(_, v)                    -- somebody else saw one
  if type(v) ~= "table" or v.from == ID or not my or not my.begun or mission() then return end
  local grade = whole(v.grade)
  if grade < 2 or v.seen == "nobody" then return end
  if v.violent == true and L.any(my) and L.rest(my, "charge", v.id) then
    letter("Your permits rest", "There is a charge for violence against you: " .. tostring(v.what) .. ". Until the verdict your gun permits do not count.", "home")
    say("your gun permits rest until the verdict")
    changed()
  elseif v.seen == "officer" and L.contact(my, v.id or v.what) then H.three() changed() end
end)
vh.on("forged", function(_, v)
  if type(v) ~= "table" or v.what ~= "gun" or not my or not my.begun or L.valid(my, "own") then return end
  my.fake = true
  changed()
end)
vh.on("forged_found", function(_, v)
  if type(v) ~= "table" or v.what ~= "gun" or v.from == ID or not my or not my.begun or not my.fake then return end
  my.fake = nil
  letter("A forged paper", "The permit you showed was never issued by us. It has been destroyed. The real one is still to be had, the usual way.", "own")
  changed()
end)
-- Fights of our mods: they need their guns. Whoever wants the same sends "guns_free" every few seconds.
local FIGHTS = {arena = true, cases = true, ["police-duty"] = true, ["sandbox-guns"] = true, bounty = true, chaos = true, crew = true, ["big-jobs"] = true}
vh.on("event_running", function(_, v) if type(v) == "table" and FIGHTS[v.id] then freeAt = vh.ticks() end end)
vh.on("guns_free", function() freeAt = vh.ticks() end)
vh.on("day_ask", function()
  if not my or not my.begun then return end
  local d = L.banDays(my)
  local text = d and (d == "good" and "gun ban for good" or "gun ban, another " .. days(d)) or my.rest and "your permits rest: " .. my.rest.why
  if not text then for _, k in ipairs(L.ORDER) do local p = my.permit[k]; if p and p.till and L.left(my, p.till) <= 3 then text = NAME[k] .. (p.till <= my.clock and " has run out" or " runs out in " .. days(L.left(my, p.till))) end end end
  if text then vh.emit("day_line", {from = "Gun permits", text = text}) end
end)
-- The dates in the Planner are those of the one who is played: the other one's go, and come back with them. Switched off, none stays.
local DATES = {"appointment", "hand_in", "visit"}
for _, k in ipairs(L.ORDER) do DATES[#DATES + 1] = "renew." .. k end
local function undated() for _, id in ipairs(DATES) do S.undate(id) end end
local function dated()
  if not my or not my.begun then return end
  if my.rest and my.rest.kind == "contacts" then S.date("appointment", "Appointment about your gun permits", S.day() + 1, 10, people.nearest("police")) end
  local b = L.banned(my) and my.ban
  if b and not b.handed and not b.late and b.hand > my.clock then
    local due = S.minute() + b.hand - my.clock
    S.date("hand_in", "Last day to hand your guns in", due // DAY, due % DAY // 60)
  end
  if cfg.remind then
    for _, k in ipairs(L.ORDER) do
      local p = my.permit[k]
      if p and p.till and p.told == "soon" and p.till > my.clock then S.date("renew." .. k, "Renew: " .. NAME[k], S.day() + math.ceil(L.left(my, p.till)), 12) end
    end
  end
  people.dates()
end
vh.on("date_ask", dated)
vh.on("save_loaded", function() if my then hands.recount() end end)
vh.on("player_spawned", function()
  local p = S.me()
  hands.reset()
  hands.recount()
  if p and enter(p) then toldWhat = nil; undated(); dated() end
  vh.after(1500, function() tell(true) end)
end)

hands = load(vh.read_file("hands.lua"), "=hands")()(vh, S, H)
H.hands = hands
people = load(vh.read_file("people.lua"), "=people")()(vh, S, H)
H.people = people

-- ---------------------------------------------------------------- the page
page:info("In testing: nothing of it has been seen in the game yet. No gun is ever taken away: switch this off, and everything is as before.")
page:status("Now", function()
  if not my or not my.begun then return "not chosen yet" end
  local d = L.banDays(my)
  if d then return d == "good" and "gun ban for good" or "gun ban, " .. days(d) end
  return my.rest and "your permits rest" or L.any(my) and "you have a permit" or "no permit"
end)
page:status("Next step", function() return my and my.begun and L.next(my, L.valid(my, "own") and not L.valid(my, "carry") and "carry" or "own", facts()) or "choose below" end)
page:status("Gun in your hand", function()
  local ped = my and my.begun and S.me()
  local k = ped and hands.key(ped)
  local g = k and G.of(k)
  if not k then return "none" end
  if not g then return "free, no permit needed" end
  local e = L.entry(my, k)
  return e and g.name .. ": " .. L.gunState(my, e) or g.name
end)
for _, k in ipairs(L.ORDER) do page:status(L.INFO[k].name, function() return my and my.begun and L.state(my, k) or "-" end) end
page:section("Begin")
page:action("Register what is there", function() if my and my.begun then H.restart("list") else begin("list") end end)
page:help("Every gun you have is on the list and stays free. A permit of 1.0.0 is taken over. New guns need a permit.")
page:action("Begin at nothing", function()
  if my and not my.begun then return begin("zero") end
  vh.decide{title = "Begin at nothing", text = "Your permits and your list are handed in, and you begin with the course.", confirm = "Begin", cancel = "Not now", on_answer = function(id) if id then H.restart("zero") end end}
end)
page:action("Open it on the phone", function() pages.go("home") end)
page:help("In the Browser of the phone: apply, the course, your guns, a ban. It comes with the part Phone apps.")
page:action("Lift a gun ban now", function() if not H.lift("time") then say("there is no ban") end end)
page:help("Any ban ends at once, one for good as well, and everything is as before it.")
page:action("Lead me to a gun shop", function() people.guide("gun") end)
page:action("Lead me to a shooting range", function() people.guide("range") end)
local function apply(id, value)
  L.wait = ({0, 0.25, 1, 2})[cfg.wait] or 1
  L.bans, L.menuFree, L.VALID = cfg.bans, cfg.menu, tonumber(cfg.valid) or 28
  if id == "bans" and value == false and my then H.lift("time") end
end
for k, v in pairs(page:settings({
  {id = "mode", section = "How strict", label = "A gun without a permit", options = {"As Better Life says", "Consequences only", "Locked", "Strict"}, default = 1, help = "Consequences only: you can use everything, officers and witnesses react. Locked: it goes away again, but when somebody attacks you, you may defend yourself. Strict: no exception."},
  {id = "wait", label = "Waiting", options = {"None", "Short", "Normal", "Long"}, default = 3, help = "How long checks and the release of a new gun take. Short is a quarter, long is double. A day of the game is about two real hours."},
  {id = "valid", label = "A permit is valid for", min = 7, max = 84, step = 7, default = 28, unit = "days", help = "In testing. Days of the game. It counts for permits that are given or renewed from now on."},
  {id = "bans", label = "Gun bans", default = true, help = "Off: a ban ends at once, and none comes any more."},
  {id = "menu", label = "Guns from the menu are free", default = true, help = "What you take while the menu is open needs no permit and is not counted."},
  {id = "officers", section = "The city", label = "Officers look at your hands", default = true, help = "An officer who sees a gun in your hand tells you to put it away. After eight seconds he wants to see your permit."},
  {id = "crowd", label = "People notice a gun in your hand", default = true, help = "Somebody close by says something now and then. The words come with the part Conversations."},
  {id = "clerk", label = "Somebody stands at gun shops and ranges", default = true, help = "A person outside to talk to. It needs SETTINGS > Labs > experimental spawning; without it you talk at the door."},
  {id = "visits", label = "Visits at home during a ban", default = true, help = "Announced by letter, at most every five days, and only when Home and sleep knows where you live."},
  {id = "remind", label = "Warn before a permit runs out", default = true},
}, function(id, value) cfg[id] = value; apply(id, value); tell(true) end)) do cfg[k] = v end
apply()
page:section("Measured")
page:status("Putting guns away", function() return hands.word() end)
page:help("How often a locked gun was put away in the game, and how well that went. Please send us this line.")

pages = load(vh.read_file("pages.lua"), "=pages")()(vh, S, H)

-- ---------------------------------------------------------------- the rounds
local started, inHand = vh.ticks(), false
vh.every(250, function()
  local ped = S.me()
  if not ped or not my or not my.begun or vh.paused() or not S.alive(ped) or free() then hands.reset(); inHand = false return end
  local k, locked, defending = hands.tick(ped, vh.ticks())
  inHand = k ~= nil and G.of(k) ~= nil
  people.hand(ped, inHand and G.of(k) or nil, locked, defending)
end)
vh.every(500, function()
  local ped = S.me()
  if not ped or not my or vh.paused() or not S.alive(ped) or mission() or vh.ticks() - started < 4000 then return end
  local c = said("custody", 8000)
  if c and c.on == true or said("own_arrest_state", 8000) then return end      -- somebody else has your things
  hands.sweep(ped)
end)
local askedAt = -1e9
vh.every(2000, function()
  local ped = S.me()
  if not ped or vh.paused() then return end
  if enter(ped) then toldWhat = nil; hands.recount(); hands.reset(); people.turn(); undated(); dated(); log("now %s", who) end
  local now = vh.ticks()
  if now - askedAt >= 60000 then askedAt = now; vh.emit("tone_ask", {}); vh.emit("register_ask", {}); vh.emit("record_ask", {}) end
  if my.begun then
    pass()
    if my.rest and my.rest.kind == "charge" and my.clock - my.rest.since > 240 then      -- nothing open any more: the charge was dropped
      local at = facts()
      if at.open == 0 and (registered() or said("record", 60000)) and L.wake(my, "charge") then WHAT.rest_over() changed() end
    end
    tell()
    return
  end
  calendar()
  if my.asked or my.askedOn == S.day() or hands.quiet or now - started < 20000 then return end
  if not S.car(ped) and S.mayCall() then ask() end
end)
local function goodbye()
  people.stop()
  hands.reset()
  vh.emit("talk_lines", {from = "Gun permits"})
  undated()
  if my and my.begun then                          -- the others go on alone, and nothing of ours stays with them
    save()
    local p = L.paper(my)
    p.have, p.hold, p.why, p.over, p.who = p.have or my.before ~= nil and my.before.have, 0, nil, nil, who
    p.ver = {}
    for k, v in pairs(my.ver) do p.ver[k] = v end
    p.ver[ID] = (p.ver[ID] or 0) + 1
    my.ver, my.paper = p.ver, nil
    save()
    vh.emit("gun_law", {off = true, who = who, mode = "consequences", classes = {}, list = {}, now = {crew = 0}, permit = p})
  end
end
vh.on_stop(function() goodbye() end)
