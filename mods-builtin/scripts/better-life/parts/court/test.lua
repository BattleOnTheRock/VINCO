-- Test of Record and court (docs/mod-tests.md): the arithmetic by itself, and the way from an offence to the verdict with a clock,
-- a purse and a place of the test's own. Your own matter, if there is one, comes back after each case.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local L = T.need("L")
local clock, where, dice
T.leave = {"Summons to court"}

local function copy(t) if type(t) ~= "table" then return t end local o = {} for k, v in pairs(t) do o[k] = copy(v) end return o end
local function stage(more)
  more = more or {}
  local my, book = T.need("my"), T.need("book")
  local was, list, rest = copy(my), {}, {}
  for i, e in ipairs(book.list) do list[i] = e end
  for k, v in pairs(book.book) do if k ~= "list" then rest[k] = v end end
  T.later(function()
    T.set("hearing", nil) T.set("econAt", -1e9) T.set("theirsAt", -1e9) T.set("bloodAt", -1e9) T.set("custodyAt", -1e9) T.set("seenDay", nil)
    for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end T.need("save")()
    book.clear() for i, e in ipairs(list) do book.list[i] = e end for k, v in pairs(rest) do book.book[k] = v end book.save()
  end)
  for k in pairs(my) do my[k] = nil end
  my.matters, my.done, my.debts, my.bribes = {}, {}, {}, 0
  book.clear()
  clock, dice = {d = 5, h = more.hour or 8, m = 0}, nil
  T.fake("CLOCK::GET_CLOCK_YEAR", 2030) T.fake("CLOCK::GET_CLOCK_MONTH", 4)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return clock.m end)
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", ME, true)
  where = {x = p.x, y = p.y, z = p.z}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = where.x, y = where.y, z = where.z} end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return more.stars or 0 end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fakeVh("mission", function() return more.mission or false end)
  T.fakeVh("weapon", function() return more.gun or vh.joaat("weapon_unarmed") end)
  T.fakeVh("better", {running = function(id) return id == more.part end})
  T.fakeVh("dim", function(a, _, text) if text then T.log("dim", text) end return true end)
  local env = T.need("_ENV")
  local real = math                                          -- given back as it was: other parts may share it
  env.math = setmetatable({random = function(a, b) if dice then return b and a or dice end return b and math.random(a, b) or math.random(a) end}, {__index = math})
  T.later(function() env.math = real end)
  local env2 = T.need("_ENV", "=civic")                       -- the files beside it have another one, and this test shares it
  local real2, throw = env2.math, env2.math.random
  if env2 ~= env then env2.math = setmetatable({random = function(a, b) if dice then return b and a or dice end if b then return throw(a, b) end return throw(a) end}, {__index = real2}) T.later(function() env2.math = real2 end) end
  T.set("seenDay", nil) T.set("hearing", nil) T.set("spots", {}) T.set("theirsAt", -1e9) T.set("econAt", -1e9) T.set("starsAt", -1e9) T.set("list_", {})
  T.purse(20000, 50000)
  T.mark()
  return more
end
local function offence(o)
  local v = {id = "t:" .. (o.id or 1), from = "police-supremacy", what = "driving drunk", grade = 2, seen = "officer", evidence = 70, fine = 600, area = "Ocean Beach", day = T.need("S").day()}
  for k, x in pairs(o) do v[k] = x end
  v.id = "t:" .. (o.id or 1)
  T.emit("offence", v) T.wait(60)
  return v.id
end
local function toCourt()                                     -- the hour before the hearing, at the door
  local c = T.need("my").case
  clock.d, clock.h, clock.m = clock.d + c.day - T.need("S").day(), c.hour - 1, 50
  local q = T.need("places").court[c.court]
  where = {x = q.x + 4, y = q.y, z = q.z}
  c.at = nil                                                 -- the witness goes: their "talk to" lay over the way in (2026-12-27)
  T.wait(1200)
  return c
end
local function goIn() T.till(3000, function() local p = T.panel() return p and p.kind == "prompt" end) T.answer("use") end
local function question(no) return T.till(6000, function() local h, p = T.get("hearing"), T.panel() return h and h.no == no and h.panel and p and p.kind == "talk" end) end
local function hearing(a, b, c, d)                           -- the four answers -> were all four asked
  local asked = 0
  for no, id in ipairs({a, b, c, d}) do if question(no) then asked = asked + 1 T.shot("question-" .. no) T.answer(id) end end
  T.till(6000, function() return T.get("hearing") == nil end)
  return asked == 4
end

-- ---------------------------------------------------------------------------------------------------- the arithmetic
-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("the chance is the table of the plan", function()
  local function c(t) return (L.chance(t)) end
  T.ok("who saw it: 70, 60, 50, 25", c{seen = "officer"} == 70 and c{seen = "camera"} == 60 and c{seen = "witness"} == 50 and c{seen = "nobody"} == 25)
  T.ok("said it, or a photo: 20 more, not 40", c{seen = "witness", confessed = true} == 70 and c{seen = "witness", against = true} == 70 and c{seen = "witness", against = true, confessed = true} == 70)
  T.ok("further matters: 5 each, 20 at most", c{seen = "nobody", others = 1} == 30 and c{seen = "nobody", others = 4} == 45 and c{seen = "nobody", others = 9} == 45)
  T.ok("lawyers: 0, 15, 30 less", c{seen = "officer", lawyer = 0} == 70 and c{seen = "officer", lawyer = 1} == 55 and c{seen = "officer", lawyer = 2} == 40)
  T.ok("damage 10, witness 20, paid 25 less, blown 30 more", c{seen = "witness", damage = true} == 40 and c{seen = "witness", witness = "persuaded"} == 30 and c{seen = "witness", witness = "bribed"} == 25 and c{seen = "witness", witness = "blown"} == 80)
  T.ok("proper 5 less, late 10 more", c{seen = "officer", proper = true} == 65 and c{seen = "officer", late = true} == 80)
  T.ok("never below 5 or above 95", c{seen = "nobody", lawyer = 2, damage = true, proper = true} == 5 and c{seen = "officer", confessed = true, others = 4} == 95)
  local bad = 0
  for _, seen in ipairs({"officer", "camera", "witness", "nobody"}) do for law = 0, 2 do for others = 0, 5 do for bits = 0, 31 do
    local v, parts = L.chance{seen = seen, lawyer = law, others = others, confessed = bits & 1 > 0, damage = bits & 2 > 0, proper = bits & 4 > 0, late = bits & 8 > 0, witness = bits & 16 > 0 and "bribed" or nil}
    local sum = 0 for _, p in ipairs(parts) do sum = sum + p[2] end
    if v ~= math.max(5, math.min(95, sum)) then bad = bad + 1 end
  end end end end
  T.ok("what is shown adds up, 2,304 ways", bad == 0, bad)
end)

panelCase("a thousand hearings", function()
  stage()
  local verdict, my, off, worst = T.need("verdict"), T.need("my"), 0, 0
  for i, t in ipairs({{seen = "officer"}, {seen = "witness", lawyer = 1}, {seen = "officer", lawyer = 2, damage = true, proper = true}, {seen = "nobody"}, {seen = "officer", confessed = true, others = 4}}) do
    local guilty, shown = 0, nil
    for k = 1, 200 do                                        -- every throw from 1 to 100, twice
      dice = (k - 1) % 100 + 1
      local c = {id = "x", what = "a test", grade = 2, fine = 0, area = "x", seen = t.seen, lawyer = t.lawyer or 0, damage = t.damage, proper = t.proper, confessed = t.confessed, court = 1, day = 1, hour = 9}
      shown = T.need("chanceOf")(c)
      if verdict(c, {trial = true}).result ~= "free" then guilty = guilty + 1 end
    end
    if guilty ~= shown * 2 then off = off + 1 end
    T.value("way " .. i .. ": shown " .. shown .. " %, guilty of 200", guilty)
    worst = math.max(worst, math.abs(guilty / 2 - shown))
  end
  T.ok("exactly as often guilty as was shown", off == 0, "off by up to " .. worst .. " %")
  dice = nil
  local guilty = 0
  for _ = 1, 1000 do if verdict({id = "x", what = "a test", grade = 2, fine = 0, area = "x", seen = "witness", lawyer = 0, court = 1, day = 1, hour = 9}, {trial = true}).result ~= "free" then guilty = guilty + 1 end end
  T.ok("with real luck, too: 50 % of 1,000", math.abs(guilty - 500) < 80, guilty)
  T.ok("and nothing followed", #my.done == 0 and T.sent("verdict") == 0, T.sent("verdict"))
end)

panelCase("which verdict for what", function()
  local s = L.sentence
  T.ok("small: a fine; in traffic also a course", s({grade = 1, fine = 150}, nil, {}).result == "fine" and s({grade = 1, fine = 150}, "work", {traffic = true}).result == "course" and s({grade = 1, fine = 150}, "work", {}).result == "fine")
  local m = s({grade = 2, fine = 0}, "less", {})
  T.ok("middle: a fine in three parts, community service, probation, a driving ban", m.result == "fine" and m.sum == 600 and m.parts == 3 and s({grade = 2}, "work", {}).result == "community" and s({grade = 2}, "chance", {}).result == "probation" and s({grade = 2}, nil, {traffic = true}).result == "driving_ban")
  local p, f = s({grade = 3, others = 9}, nil, {prison = true}), s({grade = 3}, nil, {})
  T.ok("severe: three to five minutes of prison, a fine and probation", p.result == "prison" and p.minutes == 5 and p.after == 6 and p.also[1].result == "fine" and s({grade = 3, lawyer = 2, confessed = true}, nil, {prison = true}).minutes == 3, p.minutes)
  T.ok("without Prison a high fine and probation", f.result == "fine" and f.sum == 5000 and f.also[1].result == "probation", f.sum)
  T.ok("said it and sorry: a smaller fine", s({grade = 2, confessed = true, sorry = true}, "less", {}).sum == 357, s({grade = 2, confessed = true, sorry = true}, "less", {}).sum)
end)

-- ---------------------------------------------------------------------------------------------------- the whole way
panelCase("from the offence to the verdict", function()
  stage()
  offence{due = 0}                                           -- the fine is paid
  T.wait(1200)
  local my, S = T.need("my"), T.need("S")
  local c = my.case
  T.ok("a summons in one or two days, between 9 and 16 h", c and c.day - S.day() >= 1 and c.day - S.day() <= 2 and c.hour >= 9 and c.hour <= 16, c and c.day - S.day() .. " days, " .. c.hour .. " h")
  local n, mail = T.sent("mail") local d, date = T.sent("date_add")
  T.ok("by mail and in the calendar", n == 1 and mail.subject == "Summons" and mail.path == "d:court|matter" and d == 1 and date.day == c.day and date.hour == c.hour and date.at ~= nil, mail and mail.text)
  local r, set = T.sent("record_set") T.ok("the record says: in court", r == 1 and set.id == "t:1" and set.state == "court")
  T.ok("the chance is shown: 70 %", T.says("Chance of a conviction") == "70 %", T.says("Chance of a conviction"))
  T.press("Hire a good lawyer") T.press("Pay the damage")
  T.ok("lawyer $2,500, damage $300: 45 %", T.says("Chance of a conviction") == "45 %" and T.purse() == 17200, T.says("Chance of a conviction") .. ", $" .. T.purse())
  T.emit("docs_ask", {}) T.wait(60)
  local _, docs = T.sent("docs") local items, words = docs.list[1].items, ""
  for _, it in ipairs(items) do words = words .. it.text .. " " .. (it.right or "") .. "; " end
  T.ok("the paper: chance, what it is made of, what you can do", items[1].kind == "card" and items[1].right == "45 %" and words:find("An officer saw it +70 %", 1, true) ~= nil and words:find("A good lawyer -15 %", 1, true) ~= nil and words:find("Bring the hearing forward", 1, true) ~= nil, words:sub(1, 300))
  toCourt() dice = 41
  T.ok("a warning in real minutes", (T.told("in about one real minute") or T.told("in about 2 real minutes")), T.notices())
  goIn()
  T.ok("four questions", hearing("not", "go", "was", "less"))
  local v, verdict = T.sent("verdict")
  T.ok("in time, clean, unarmed: 40 %. A throw of 41: not guilty", v == 1 and verdict.result == "free" and verdict.id == "t:1", verdict and verdict.result)
  T.ok("the fine of $600 comes back, and it is no income", T.purse() == 17800 and T.sent("income") == 0 and select(2, T.sent("untaxed")).amount == 600, "$" .. T.purse())
  T.ok("closed", my.case == nil and my.done[1].result == "free" and select(2, T.sent("record_set")).state == "closed", T.says("Last verdict"))
end)

-- ---------------------------------------------------------------------------------------------------- what a second costs
-- Counted, not estimated: every question to the game (vh.native), every look around (nearby_people, nearby_vehicles), every write to the
-- save (vh.store.set) and every event sent, while ten seconds run by themselves. A picture of this test is 50 ms long, 20 a second;
-- "a picture" is what the usual picture costs, and that share grows with the frame rate of the game.
local function meter()
  local v = T.need("_ENV").vh
  local c = {natives = 0, looks = 0, writes = 0, events = 0, per = {}, names = {}, at = 0}
  local function counted(k, fn) return function(a, ...) c[k] = c[k] + 1 if k == "natives" then c.per[c.at] = (c.per[c.at] or 0) + 1 c.names[a] = (c.names[a] or 0) + 1 end return fn(a, ...) end end
  T.fakeVh("native", counted("natives", v.native)) T.fakeVh("emit", counted("events", v.emit))
  T.fakeVh("nearby_people", counted("looks", v.nearby_people)) T.fakeVh("nearby_vehicles", counted("looks", v.nearby_vehicles))
  local set = v.store.set v.store.set = counted("writes", set) T.later(function() v.store.set = set end)
  function c.run(seconds, each)                    -- so many seconds by themselves; each(picture) may change the world
    c.natives, c.looks, c.writes, c.events, c.per, c.names = 0, 0, 0, 0, {}, {}
    local from, i = vh.ticks(), 0                  -- by the clock: a picture of the game is not always 50 ms long
    repeat i = i + 1 c.at = i if each then each(i) end vh.wait(1) until i >= seconds * 20 and vh.ticks() - from >= seconds * 1000
    local took = (vh.ticks() - from) / 1000
    local per = {} for k = 1, i do per[k] = c.per[k] or 0 end
    table.sort(per)
    c.usual, c.most, c.s = per[#per // 2], per[#per], took
    return c
  end
  function c.told(name)
    local most = {} for k, n in pairs(c.names) do most[#most + 1] = {k, n} end
    table.sort(most, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
    for i = 1, math.min(#most, 6) do most[i] = string.format("%s %.0f", most[i][1]:match("::(.*)") or most[i][1], most[i][2] / c.s) end
    T.value("cost a second, " .. name, string.format("%.0f natives, %.1f looks around, %.1f writes to the save, %.1f events; a picture %d natives; most: %s", c.natives / c.s, c.looks / c.s, c.writes / c.s, c.events / c.s, c.usual,
      table.concat(most, ", ", 1, math.min(#most, 6))))
  end
  return c
end
panelCase("what a second costs", function()
  stage() T.wait(6000)                                       -- what a fresh day brings (a juror's letter, a pardon asked for) is over
  local c = meter()
  c.run(10) c.told("nothing open at the court")
  T.ok("nothing open: nothing is written to the save", c.writes == 0, c.writes .. " writes in ten seconds")
  T.ok("and the usual picture asks the game nothing", c.usual == 0, c.usual .. " natives in the usual picture")
  offence{due = 0} T.wait(1200)
  if not T.ok("a summons is there", T.need("my").case ~= nil) then return end
  c.run(10) c.told("a summons that waits for its day")
  T.ok("a summons that waits is written when it comes, not every second", c.writes == 0, c.writes .. " writes in ten seconds")
  T.ok("and costs under 50 questions a second", c.natives / c.s <= 50, c.natives / c.s)
  toCourt()
  c.run(10) c.told("at the door of the courthouse, ten minutes before the hearing")
  T.ok("at the door: the save is written when something changes", c.writes <= 3, c.writes .. " writes in ten seconds")
end)

panelCase("a second one with a top lawyer, and a load in between", function()
  stage()
  offence{id = 2, what = "shoplifting", seen = "witness", fine = 0} T.wait(1200)
  T.press("Hire a top lawyer")
  local my = T.need("my")
  T.ok("$9,000: 20 %", T.purse() == 11000 and T.says("Chance of a conviction") == "20 %", T.says("Chance of a conviction")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.from == "court", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.wait(1300)
  local kept = vh.store.get("court.court_" .. T.get("whose"), nil) or vh.store.get("court_" .. T.get("whose"), nil)
  T.ok("kept for the next start: matter, lawyer, day", type(kept) == "table" and kept.case and kept.case.id == "t:2" and kept.case.lawyer == 2 and kept.case.day == my.case.day, type(kept))
  toCourt() goIn() question(1)
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("loaded during the hearing: it is off, the matter is there", T.get("hearing") == nil and my.case ~= nil and my.case.lawyer == 2)
  do local p = T.panel() T.ok("and the judge's question went with it", not (p and p.kind == "talk") and T.task("court") == nil, p and p.text) end
  local p = T.panel() if p and p.kind == "talk" then T.answer(nil, "closed") end T.need("my").case.at = nil T.wait(1300) dice = 15 goIn()      -- the way in may be offered again by now: that one stays
  T.ok("four questions", hearing("not", "go", "sorry", "work"))
  local _, v = T.sent("verdict")
  if not T.ok("there is a verdict", v ~= nil) then return end
  T.ok("15 % by then, a throw of 15: community service, six calls", v.result == "community" and v.days == 6 and v.sum == 0, v.result .. " " .. v.days)
end)

panelCase("a severe one, guilty, with and without Prison", function()
  local with = stage{part = "prison"}
  offence{id = 3, what = "armed robbery", grade = 3, fine = 750} T.wait(1200) toCourt() dice = 1 goIn()
  T.ok("four questions", hearing("guilty", "go", "nothing", "nothing"))
  local _, v = T.sent("verdict")
  do local all = {} for _, e in ipairs(T.need("my").done) do all[#all + 1] = e.result end T.ok("prison is the verdict", all[1] == "prison", all[1]) end
  T.ok("and a fine beside it: 70 % of $5,000, for you said it was you", v.result == "fine" and v.sum == 3500 and T.purse() == 20000 - 1166, v.sum) T.need("my").debts, T.need("my").rest = {}, nil
  with.part = nil T.purse(20000, 50000) T.need("my").last = nil T.mark()
  offence{id = 4, what = "armed robbery", grade = 3, fine = 750} T.wait(1200) toCourt() goIn() hearing("not", "go", "nothing", "nothing")
  local n = T.sent("verdict") local _, set = T.sent("record_set")
  T.ok("without it: $5,000 in three parts and probation", n == 2 and #T.need("my").debts == 2 and T.purse() == 20000 - 1666 and T.need("book").probation() == 6, "$" .. T.purse() .. ", probation " .. tostring(T.need("book").probation()))
  clock.d = clock.d + 1 T.wait(1200) clock.d = clock.d + 1 T.wait(1200)
  T.ok("the parts are paid day by day", #T.need("my").debts == 0 and T.purse() == 15000, "$" .. T.purse())
end)

panelCase("a driving course", function()
  stage()
  local text = T.need("carryOut")({id = "t:9", what = "speeding"}, {result = "course", sum = 0, days = 5})
  T.ok("it says where: the driving school or Traffic rules", text == "Guilty. A driving course within 5 days, at the driving school or with Traffic rules", text)
end)

panelCase("what a summons is for, and what not", function()
  local w = stage()
  local my = T.need("my")
  offence{id = 1, grade = 1, what = "speeding", fine = 150} offence{id = 2, grade = 1, what = "speeding", fine = 150} T.wait(1200)
  T.ok("two small ones: no", my.case == nil)
  offence{id = 3, grade = 1, what = "running a red light", fine = 250} T.wait(1200)
  T.ok("the third within five days: yes", my.case ~= nil and my.case.id == "t:3", my.case and my.case.what)
  my.case = nil offence{id = 4} T.wait(1200)
  T.ok("a second hearing within two days: no", my.case == nil and #my.matters == 3, #my.matters)
  clock.d = clock.d + 2 T.wait(1200) T.ok("after two days: the heaviest", my.case ~= nil and my.case.id == "t:4", my.case and my.case.what)
  my.case, my.last, my.matters = nil, nil, {} w.mission = true offence{id = 5} T.wait(1200)
  T.ok("in a mission nothing counts", my.case == nil and #my.matters == 0, #my.matters)
  w.mission = false T.toggle("Summons to court", false) offence{id = 6} T.wait(1200)
  T.ok("switched off: no summons", my.case == nil and #my.matters == 1)
  T.emit("record_set", {id = "t:6", state = "closed"}) T.wait(60) T.ok("settled elsewhere: gone", #my.matters == 0)
  offence{id = 7, grade = 1, what = "speeding", fine = 150} T.press("Appeal against the last fine")
  T.ok("an appeal is a hearing", my.case and my.case.appeal and my.case.id == "t:7" and select(2, T.sent("mail")).subject == "Your appeal")
end)

panelCase("what the police still investigate comes to no court", function()
  stage()
  local my = T.need("my")
  T.later(function() T.set("held", {at = -1e9}) end)
  T.emit("under_investigation", {from = "police-supremacy", ids = {"t:1"}}) offence{id = 1} T.wait(1200)
  T.ok("they are not done: no summons, and the matter is kept", my.case == nil and #my.matters == 1, #my.matters)
  T.emit("under_investigation", {from = "police-supremacy", who = "nobody we know", ids = {}}) T.wait(1200) T.ok("what is said of the other one changes nothing", my.case == nil)
  T.emit("under_investigation", {from = "police-supremacy", ids = {}}) T.wait(1200) T.ok("they are done: the summons", my.case ~= nil and my.case.id == "t:1")
  my.case, my.last, my.matters = nil, nil, {} T.emit("under_investigation", {from = "police-supremacy", ids = {"t:2"}}) T.wait(60) T.need("held").at = vh.ticks() - 30000 offence{id = 2} T.wait(1200)
  T.ok("nobody says it any more: it goes on", my.case ~= nil and my.case.id == "t:2")
end)

panelCase("the other one is played, and an event is the first to notice", function()
  if not T.rehearsal then return T.skip("the other one is played", "checked without the game") end
  local w = stage()
  local S, turn, before = T.need("S"), T.need("turn"), T.get("whose")
  local name = before
  T.fakeVh("model_name", function() return name == "you" and "somebody" or "player_" .. name, "ped" end)
  T.later(function() name = before T.set("hearing", nil) turn() vh.store.set("court_jason", nil) vh.store.set("court_lucia", nil) vh.store.set("book_jason", nil) vh.store.set("book_lucia", nil) end)
  vh.store.set("court_jason", {matters = {}, done = {}, debts = {}, bribes = 0}) vh.store.set("court_lucia", {matters = {}, done = {}, debts = {}, bribes = 0})
  name = "jason" turn()
  offence{id = 1} T.wait(1200)
  local his = T.get("my")
  toCourt() T.get("my").case.hour = clock.h clock.m = 0 T.wait(1200) goIn()
  T.ok("he stands before the judge", question(1), T.panel() and T.panel().text)
  local day = S.day()
  T.set("theirs", {last = {}}) T.purse(20000, 50000) T.mark()
  his.debts[1] = {sum = 100, day = day + 2, what = "an older fine"} his.claims = {{id = "c", who = "x", what = "a claim against him", sum = 50, mine = false, proof = 0, day = day}}
  name = "lucia" T.emit("offence", {id = "t:2", from = "police-supremacy", what = "speeding", grade = 1, seen = "camera", evidence = 60, fine = 200, area = "Ocean Beach", day = day}) T.wait(20)
  local my = T.get("my")
  T.ok("his hearing is put off, and hers is no hearing", T.get("hearing") == nil and his.case and his.case.day == day + 1 and T.told("put off"), T.notices())
  T.ok("the new matter is hers alone", T.get("whose") == "lucia" and my ~= his and #my.matters + (my.case and 1 or 0) == 1 and (my.matters[1] or my.case).id == "t:2", #my.matters)
  T.ok("and nothing of his is left", T.get("theirs") == nil and T.get("witness") == nil and T.need("book").who() == "lucia")
  T.ok("nobody has paid", T.purse() == 20000, T.purse())
  T.emit("record_set", {id = "t:1", found = 12, who = "jason"}) T.wait(20)      -- the laboratory is done while she is played
  clock.d = clock.d + 4 T.wait(1300) T.mark()                 -- four days of hers, and his hearing was on the first of them
  name = "jason" T.ok("a price that was asked of her is not his", T.need("pay")(500, "a lawyer") == false and T.purse() == 20000 and T.get("whose") == "jason", T.purse())
  T.ok("he has his hearing back", T.get("my").case and T.get("my").case.id == "t:1", T.get("my").case and T.get("my").case.id)
  T.ok("what was found meanwhile stands in his matter", T.get("my").case and T.get("my").case.found == 12, T.get("my").case and tostring(T.get("my").case.found))
  T.ok("and now he pays", T.need("pay")(500, "a lawyer") == true and T.purse() == 19500, T.purse())
  T.wait(1300)
  local c = T.get("my").case
  T.ok("his days waited while she was played: the hearing is tomorrow, nobody decided without him", c ~= nil and c.id == "t:1" and c.day == S.day() + 1 and (T.sent("verdict")) == 0 and not T.told("missed your hearing"), c and c.day - S.day() or T.notices())
  his = T.get("my")
  T.ok("and so did the part of a fine and a claim against him", his.debts[1] ~= nil and his.debts[1].day == S.day() + 2 and T.purse() == 19500 and his.claims[1] ~= nil and his.claims[1].day == S.day(), "$" .. T.purse() .. ", " .. #his.debts .. " parts")
end)

panelCase("the witness: ask or pay", function()
  stage()
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  local my = T.need("my")
  my.last = nil offence{id = 1, what = "theft", seen = "witness", who = "a shopkeeper"} T.wait(1200)
  local at = my.case.at where = {x = at.x + 50, y = at.y, z = at.z}
  T.till(4000, function() return T.get("witness") ~= nil end)
  local q = T.get("witness")
  if not q then return T.game("the witness stands near the place", false, "nobody could be made") end
  T.shot("witness") dice = 60 T.need("talkToWitness")(q) T.answer("ask")
  T.ok("45 % and a throw of 60: they stay with it", my.case.witness == "refused" and T.says("Chance of a conviction") == "50 %", T.says("Chance of a conviction"))
  my.case.witness = nil dice = 45 T.need("talkToWitness")(q) T.answer("ask")
  T.ok("a throw of 45: 20 % less", my.case.witness == "persuaded" and T.says("Chance of a conviction") == "30 %", T.says("Chance of a conviction"))
  local got = {}
  for i = 1, 3 do my.case.witness = nil T.need("talkToWitness")(q) T.answer("pay") got[i] = my.case.witness end
  T.ok("every third bribe comes out", table.concat(got, " ") == "bribed bribed blown" and T.purse() == 20000 - 3 * 800, table.concat(got, " ") .. ", $" .. T.purse())
  local n, o = T.sent("offence") T.ok("and is an offence of its own", n >= 1 and o.what == "bribing a witness" and o.grade == 2, o and o.what)
  T.wait(1700) T.ok("they go", T.get("witness") == nil)
end)

-- The people who vouch are asked for a pardon and for what you may do; before 2026-12-26 nobody asked them for the hearing itself.
panelCase("somebody speaks for you at the hearing", function()
  stage()
  offence{due = 0} T.wait(1200)
  local my = T.need("my")
  if not T.ok("a summons is there, at 70 %", my.case ~= nil and T.says("Chance of a conviction") == "70 %", T.says("Chance of a conviction")) then return end
  local function ask(list)                                   -- the row, and who answers within half a second
    T.mark() T.press("Ask somebody to speak for you") T.wait(100)
    local n, q = T.sent("vouch_ask")
    if list and q then T.emit("vouch", {id = q.id, list = list}) end
    T.wait(800)
    return n, q
  end
  local n, q = ask(nil)
  T.ok("the people you know are asked, for a hearing and for one", n == 1 and q["for"] == "a hearing" and q.n == 1, vh.json.encode(q or {}))
  T.ok("nobody answers: it says who would", my.case.speaks == nil and T.told("nobody knows you well enough"), T.notices())
  ask({{name = "Rosa Diaz", from = "neighbours", trust = 30}})
  T.ok("somebody who hardly trusts you does not count", my.case.speaks == nil and T.says("Chance of a conviction") == "70 %", tostring(my.case.speaks))
  ask({{name = "Tom Reyes", from = "friends", trust = 80, against = true}})
  T.ok("somebody who would speak against you is not brought", my.case.speaks == nil and T.told("would not speak well of you"), T.notices())
  ask({{name = "Rosa Diaz", from = "neighbours", trust = 30}, {name = "Marta Ruiz", from = "friends", trust = 70}, {name = "Ben Ortiz", from = "work", trust = 90}})
  T.ok("the first who trusts you speaks: 10 % less", my.case.speaks == "Marta Ruiz" and T.says("Chance of a conviction") == "60 %", tostring(my.case.speaks) .. ", " .. T.says("Chance of a conviction"))
  T.emit("docs_ask", {}) T.wait(60)
  local _, docs = T.sent("docs") local words = ""
  for _, it in ipairs(docs and docs.list[1].items or {}) do words = words .. it.text .. " " .. (it.right or "") .. (it.why and " (" .. it.why .. ")" or "") .. "; " end
  T.ok("the paper says so, and the button is done", words:find("Somebody speaks for you -10 %", 1, true) ~= nil and words:find("Ask somebody to speak for you  (Somebody does)", 1, true) ~= nil, words:sub(1, 600))
  n = ask({{name = "Ben Ortiz", from = "work", trust = 90}})
  T.ok("asked once: nobody is asked again", n == 0 and my.case.speaks == "Marta Ruiz" and T.told("speaks for you already"), n .. ", " .. T.notices())
  T.mark() toCourt() dice = 99 goIn()
  T.ok("four questions", hearing("not", "go", "was", "less"))
  T.ok("while the hearing ran, the street was told to begin nothing", T.sent("event_running") >= 1 and select(2, T.sent("event_running")).id == "court", T.sent("event_running"))
  T.ok("a throw of 99: not guilty, and the row of the verdicts counts it", T.says("The last verdicts") == "0 guilty, 1 not guilty", T.says("The last verdicts"))
end)

panelCase("late, not there, put off, brought forward", function()
  local w = stage()
  local my, S = T.need("my"), T.need("S")
  offence{} T.wait(1200)
  clock.h = 11 T.press("Bring the hearing forward")
  T.ok("$500: the next full hour", my.case.day == S.day() and my.case.hour == 12 and T.purse() == 19500, my.case.hour)
  clock.h, clock.m = 18, 0 my.case.hour = 17 T.press("Bring the hearing forward") T.ok("too late today: tomorrow at nine", my.case.day == S.day() + 1 and my.case.hour == 9, my.case.hour)
  toCourt() clock.h, clock.m = my.case.hour, 40 T.wait(1200) goIn() question(1)
  T.ok("forty minutes late: 10 % more", my.case.late == true and T.says("Chance of a conviction") == "80 %", T.says("Chance of a conviction"))
  w.stars = 1 T.wait(1300) T.ok("the police come: put off to tomorrow", T.get("hearing") == nil and my.case.day == S.day() + 1 and T.told("put off"), T.notices())
  w.stars, my.case.late = 0, nil dice = 100 T.wait(100) T.set("starsAt", -1e9)
  clock.d, clock.h = clock.d + 1, my.case.hour + 2 T.wait(1300)
  local _, v = T.sent("verdict")
  T.ok("not there: decided without you, 10 % more", my.case == nil and v.result == "free" and T.told("You missed your hearing"), T.notices())
  my.last = nil offence{id = 9} T.wait(1200) T.emit("doc_do", {from = "court", id = "matter", act = "letter"}) T.wait(60)
  T.ok("in writing, at once", my.case == nil and T.sent("verdict") == 2, T.sent("verdict"))
  my.last = nil offence{id = 10} T.wait(1200) my.case.hour = clock.h T.emit("custody", {on = true}) my.case.day = S.day() T.wait(1300)
  T.ok("in prison the hearing waits", my.case and my.case.day == S.day() + 1, my.case and my.case.day - S.day())
end)

panelCase("money: bills with Economy, work when there is none", function()
  stage()
  local carry = T.need("carryOut")
  T.emit("economy", {owe = 0}) T.wait(60)
  carry({what = "a test", fine = 0}, {result = "fine", sum = 600, days = 0, parts = 3})
  local n, b = T.sent("bill") T.wait(60) n, b = T.sent("bill")
  T.ok("the first part as a bill", n == 1 and b.amount == 200 and b.from == "Court" and T.purse() == 20000, b and b.amount)
  T.set("econAt", -1e9) T.need("my").debts = {} T.purse(100, 0)
  local v = {result = "fine", sum = 900, days = 0, parts = 1} carry({what = "a test", fine = 0}, v)
  T.ok("$100 of $900: the rest is work", T.purse() == 0 and v.also and v.also[1].result == "community" and v.also[1].days == 4, v.also and #v.also)
  carry({what = "a test", fine = 9000, asked = 9000, paid = 9000}, {result = "free", sum = 0, days = 0})
  T.till(3000, function() return select(2, T.purse()) > 0 end)
  T.ok("much money back goes to the bank", select(2, T.purse()) == 9000, "$" .. select(2, T.purse()))
  local my = T.need("my")
  my.debts = {{sum = 100, day = T.need("S").day() + 2, what = "an older matter"}} T.purse(100, 0)
  v = {result = "fine", sum = 900, days = 0, parts = 3} carry({what = "a test", fine = 0}, v)
  T.ok("work instead of this fine: the part of an older matter stays owed", v.also and v.also[1].result == "community" and #my.debts == 1 and my.debts[1].what == "an older matter", #my.debts)
  my.debts = {}
  local shut, got = true, 0
  T.fakeVh("cash_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  T.fakeVh("bank_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  T.mark() local text = carry({id = "t:8", what = "a test", fine = 600, asked = 600, paid = 600}, {result = "community", sum = 0, days = 6}) T.wait(60)
  T.ok("the court says $600 come back, and nobody takes them: they are owed", text:find("Your $600 come back", 1, true) ~= nil and got == 0 and type(my.owed) == "table" and #my.owed == 1 and my.owed[1].sum == 600 and (T.sent("untaxed")) == 0, tostring(my.owed and #my.owed))
  shut = false T.set("owedAt", -1e9) T.wait(1300)
  T.ok("as soon as they are taken: handed over, once", got == 600 and my.owed == nil and (T.sent("untaxed")) == 1, "$" .. got)
  T.set("owedAt", -1e9) T.wait(1300) T.ok("and not again", got == 600, "$" .. got)
end)

panelCase("the fine of before: paid once, never twice", function()
  stage()
  local carry, my = T.need("carryOut"), T.need("my")
  local function money(c, v, purse) T.purse(purse or 1000, 0) T.mark() c.id, c.what = c.id or "t:1", "speeding" local text = carry(c, v) T.wait(60) return T.purse() - (purse or 1000), text end
  local got, text = money({fine = 600}, {result = "free", sum = 0, days = 0}) T.ok("nobody asked for it: nothing comes back", got == 0 and text == "Not guilty", text)
  got, text = money({fine = 600, asked = 600, paid = 600}, {result = "fine", sum = 600, days = 0, parts = 3}) T.ok("paid, and the judge says the same: no second time", got == 0 and #my.debts == 0 and text:find("nothing is added", 1, true) ~= nil, text)
  got, text = money({fine = 600, asked = 600, paid = 600}, {result = "fine", sum = 900, days = 0, parts = 3}) T.ok("more than that: only the rest, in parts", got == -100 and #my.debts == 2 and my.debts[1].sum + my.debts[2].sum == 200 and text:find("$300 are left", 1, true) ~= nil, text) my.debts = {}
  got, text = money({fine = 150, asked = 150, paid = 150}, {result = "fine", sum = 120, days = 0, parts = 1}) T.ok("less than that: the difference comes back", got == 30 and text:find("$30 come back", 1, true) ~= nil, text)
  got, text = money({fine = 600, asked = 600, paid = 600}, {result = "community", sum = 0, days = 6}) T.ok("work instead of money: the fine comes back", got == 600 and text:find("Your $600 come back", 1, true) ~= nil, text)
  got, text = money({fine = 600, asked = 600, paid = 0}, {result = "free", sum = 0, days = 0}) local n, d = T.sent("bill_drop")
  T.ok("the bill is still open: it falls away, and no money is made of it", got == 0 and n == 1 and d.offence == "t:1" and d.amount == 600 and text == "Not guilty. The open bill of $600 falls away", text)
  my.done = {{id = "t:1", what = "speeding", result = "free", day = 1, open = 600}} T.emit("record_set", {id = "t:1", state = "paid"}) T.wait(60) T.ok("it was paid all the same: that comes back, once", T.purse() == 1600 and my.done[1].open == nil, T.purse())
  T.emit("record_set", {id = "t:1", state = "paid"}) T.wait(60) T.ok("and only once", T.purse() == 1600, T.purse())
  offence{id = 1, fine = 600, due = 600} offence{id = 2, fine = 300, due = 0} offence{id = 3, fine = 500} local function of(id) for _, m in ipairs(my.matters) do if m.id == id then return m end end return my.case or {} end
  T.ok("heard with the matter: on a bill, paid, and not asked for", of("t:1").asked == 600 and of("t:1").paid == 0 and of("t:2").paid == 300 and of("t:3").asked == nil, tostring(of("t:1").asked))
  T.emit("record_set", {id = "t:1", state = "paid"}) T.emit("bill", {from = "Police", what = "x", amount = 500, kind = "fine", offence = "t:3"}) T.wait(60) T.ok("the bill is paid, another one comes", of("t:1").paid == 600 and of("t:3").asked == 500 and of("t:3").paid == 0, tostring(of("t:1").paid))
end)

panelCase("a lawyer is a bill", function()
  stage() local my = T.need("my") T.purse(100, 0)
  offence{} T.wait(1200) T.press("Hire a good lawyer") T.ok("no money, and nobody who sends a bill: no", my.case.lawyer == 0 and T.told("you do not have $2500"), T.notices())
  T.emit("economy", {owe = 0}) T.wait(60) T.press("Hire a good lawyer") T.wait(60) local n, b = T.sent("bill")
  T.ok("with Economy a bill, of the kind a legal insurance pays", my.case.lawyer == 1 and n == 1 and b.kind == "legal" and b.amount == 2500 and b.from == "Law firm" and T.purse() == 100, b and b.kind)
end)

panelCase("who keeps the record", function()
  stage()
  local book = T.need("book")
  T.ok("alone: this part", T.says("Who keeps the record"):find("this part", 1, true) ~= nil, T.says("Who keeps the record"))
  offence{id = 1, grade = 1, what = "speeding", fine = 150} T.mark() T.emit("record_ask", {}) T.wait(60)
  local n, r = T.sent("record") T.ok("it answers", n >= 1 and r.count == 1 and r.last[1].id == "t:1", n)
  T.emit("record", {from = "police-supremacy", open = 1, count = 2, warrant = true, last = {{id = "a", day = T.need("S").day()}, {id = "b", day = T.need("S").day()}}}) T.wait(60)
  T.mark() T.emit("record_ask", {}) T.wait(60) T.ok("Police Supremacy is there: this part is silent", T.sent("record") == 0 and T.says("Who keeps the record") == "Police Supremacy", T.sent("record"))
  offence{id = 2, grade = 1, what = "speeding", fine = 150} T.ok("and writes nothing", #book.list == 1, #book.list)
  T.ok("their entries count: 10 % more", T.need("chanceOf")({id = "t:9", seen = "officer", lawyer = 0}) == 80)
  T.wait(16500) T.mark() T.emit("record_ask", {}) T.wait(60) T.ok("silent for 15 s: this part again", T.sent("record") == 1, T.sent("record"))
end)

panelCase("what was open before gets its day in court", function()
  stage()
  local my = T.need("my")
  local function record(last, waiting, who) T.emit("record", {from = "police-supremacy", who = who or T.get("whose"), open = 1, count = 1, last = last or {}, waiting = waiting or {}}) T.wait(60) end
  local old = {{id = "p:1", from = "big-jobs", what = "Robbery: a shop", grade = 3, seen = "camera", fine = 2500, day = 1, violent = true}}
  T.toggle("Summons to court", false) record(nil, old) T.ok("no summons: it is left alone", #my.matters == 0 and my.case == nil, #my.matters)
  T.toggle("Summons to court", true) record(nil, old, "somebody") T.ok("the record of the other one: not yours", #my.matters == 0, #my.matters)
  record(nil, old) record(nil, old) T.ok("taken over, once", #my.matters + (my.case and 1 or 0) == 1, #my.matters)
  T.wait(1200) T.ok("and summoned", my.case and my.case.id == "p:1" and my.case.violent, my.case and my.case.id)
  T.mark() T.wait(5200) local _, c = T.sent("court_state") T.ok("it says that it sends summonses", c and c.summons == true)
  T.set("sentAt", -1e9) record({{id = "p:1", state = "paid"}}) T.ok("paid elsewhere meanwhile: no hearing", my.case == nil and T.told("the matter is settled"), T.notices())
end)

panelCase("guilty with violence, and a charge that gets worse", function()
  stage()
  local my, book = T.need("my"), T.need("book")
  offence{id = 7, what = "hurting somebody", grade = 2, violent = true}
  offence{id = 7, what = "killing somebody", grade = 3, violent = true} T.wait(1200)
  T.ok("one matter, the worst charge", my.case and my.case.what == "killing somebody" and my.case.grade == 3 and #my.matters == 0, my.case and my.case.what)
  dice = 1 T.mark() T.press("Let it be decided in writing") T.wait(100)
  local n, g = T.sent("licence_set") T.ok("the gun permit is withdrawn", n == 1 and g.kind == "gun" and g.suspend == 20 and g.why == "killing somebody", g and g.suspend)
  local _, v = T.sent("verdict") T.ok("the verdict names grade and violence", v and v.grade == 3 and v.violent == true)
  T.ok("the own record remembers it", book.convicted() and book.convicted().violent, book.convicted() and book.convicted().what)
  offence{id = 8, what = "Robbery: a bar", grade = 3} my.last = nil T.wait(1200) dice = 100 T.mark() T.press("Let it be decided in writing") T.wait(100)
  T.ok("not guilty: no conviction, the permit stays", T.sent("licence_set") == 0 and #book.book.convictions == 1, #book.book.convictions)
end)

panelCase("summonses off: a fine, and it is done", function()
  stage()
  T.toggle("Summons to court", false) T.set("startedAt", -1e9)
  local book = T.need("book")
  offence{id = 9, what = "a stolen car", grade = 2, fine = 0} T.ok("open", book.open() == 1, book.open())
  clock.d = clock.d + 1 T.wait(5300)
  T.ok("a day later paid and closed", book.open() == 0 and T.purse() == 19400, book.open() .. ", $" .. T.purse())
  T.toggle("Summons to court", true)
end)

panelCase("your lawyer in person", function()
  stage()
  local my, places, D = T.need("my"), T.need("places"), T.need("D") T.later(function() T.set("office", nil) D.stop() end) T.keep(T.need("cfg")) T.need("cfg").person = true
  local law, room, made, mine, spots = places.law[4], 0, {}, tostring(ME), {}
  local real, coords = vh.spawn_ped, function(e) local q = tostring(e) == mine and where or spots[tostring(e)] or where return {x = q.x, y = q.y, z = q.z} end
  T.fakeVh("spawn_ped", function(m, p, h) local e = real(m, vh.native("ENTITY::GET_ENTITY_COORDS", ME, true), h) if e then made[#made + 1] = e spots[tostring(e)] = {x = p.x, y = p.y, z = p.z + 0.7} end return e end)
  T.fake("ENTITY::GET_ENTITY_COORDS", coords) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end) T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 5)
  T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", nil) T.fake("INTERIOR::UNPIN_INTERIOR", nil) T.fake("INTERIOR::IS_INTERIOR_READY", true) T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", true) T.fake("ENTITY::SET_ENTITY_VISIBLE", nil)
  T.fakeVh("doors_near", function() return {{x = law.x, y = law.y, z = law.z}} end) T.fakeVh("nearby_people", function() return {} end) T.fakeVh("world_to_screen", function() end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y - 25, z = p.z}, 90 end)
  offence{photo = true, seen = "camera", fine = 600} T.wait(1200)
  where = {x = law.x, y = law.y - 30, z = law.z + 1} T.wait(1500) T.ok("somebody waits in front", #made == 1, #made)
  where = {x = law.x, y = law.y + 4, z = law.z + 1} room = 5 T.wait(4500) T.ok("Lucretia is open: you go in, and they are inside", #made == 2 and spots[tostring(made[2])].y > law.y + 5, #made)
  goIn() T.wait(100) local p = T.panel() T.ok("no lawyer yet: nothing to prepare", p and p.options[3].why == "Hire one of us first", p and p.options[3].why)
  T.answer("1") T.wait(100) T.ok("hired", my.case.lawyer == 1)
  local function plan() T.need("lawyerTalk")() T.answer("plan") T.wait(400) return T.panel() end
  p = plan() T.ok("one thing of four, and what there is not is grey", p and #p.options == 5 and p.options[2].why == "There is no witness" and (p.options[1].why or "") == "" and p.options[3].right == "$200" and p.options[4].right == "$250", p and p.options[3].right)
  local before = T.need("chanceOf")(my.case) T.answer("photo") T.wait(100) T.ok("the photo counts no more", before - T.need("chanceOf")(my.case) == 20 and my.case.plan == "photo", my.case.plan)
  T.need("lawyerTalk")() T.ok("only one thing", T.panel().options[3].why == "That is done") T.answer("no")
  my.case.plan = nil local purse = T.purse() plan() T.answer("damage") T.wait(100) T.ok("the damage, a third less", my.case.damage == true and purse - T.purse() == 200, "$" .. purse - T.purse())
  my.case.plan, my.case.seen, dice = nil, "witness", 1 p = plan() T.ok("the witness: 80 in 100", p.options[2].right == "80 in 100", p.options[2].right) T.answer("witness") T.wait(100) T.ok("thought again", my.case.witness == "persuaded")
  dice, my.case.plan, purse = nil, nil, T.purse() plan() T.answer("soon") T.wait(100) T.ok("an early date for half", purse - T.purse() == 250 and my.case.plan == "soon", "$" .. purse - T.purse())
  my.case.plan = nil T.purse(10, 0) p = plan() T.ok("without money: grey", p.options[4].why == "Not enough money") T.answer(nil, "closed") T.ok("nothing is decided", my.case.plan == nil)
  T.need("cfg").person = false D.drop("law4") where = {x = law.x, y = law.y - 5, z = law.z + 1} room = 0 T.wait(1500) p = T.panel() T.ok("switched off: the key as ever", #made == 2 and p and p.text == "Talk to a lawyer", #made)
end)
panelCase("lawyers, the bondsman and photos", function()
  local w = stage()
  local my, places = T.need("my"), T.need("places")
  T.ok("two courthouses, seven law firms, one bondsman", #places.court == 2 and #places.law == 7 and #places.bail == 1, #places.court .. " " .. #places.law .. " " .. #places.bail)
  offence{photo = true, seen = "camera"} T.wait(1200)
  T.ok("a photo shows you: 80 %", T.says("Chance of a conviction") == "80 %", T.says("Chance of a conviction"))
  T.press("Send your photo or diary") T.ok("without anything: no", T.told("take a photo at the place") and my.case.against)
  T.emit("photo_on", {}) T.wait(60) T.press("Send your photo or diary") T.ok("with a photo of the place: 60 %", T.says("Chance of a conviction") == "60 %", T.says("Chance of a conviction"))
  where = {x = places.law[4].x, y = places.law[4].y, z = places.law[4].z} T.wait(1200) goIn() T.answer("2")
  T.ok("at the law firm: a top lawyer", my.case.lawyer == 2 and T.purse() == 11000, "$" .. T.purse())
  T.emit("contacts_ask", {}) T.wait(60) local _, list = T.sent("contacts")
  T.ok("and by phone", #list.list == 1 and #list.list[1].acts == 3 and list.list[1].acts[2].why == "You have one", #list.list)
  T.emit("contact_call", {from = "court", id = "firm", act = "soon"}) T.wait(60) T.ok("the phone brings it forward", T.purse() == 10500, "$" .. T.purse())
  T.need("book").book.warrant = true my.case = nil where = {x = places.bail[1].x, y = places.bail[1].y, z = places.bail[1].z} T.wait(1200) goIn() T.answer("yes")
  T.ok("the bondsman: $1,000 and no warrant", not T.need("book").book.warrant and T.purse() == 9500 and select(2, T.sent("record_set")).warrant == false, "$" .. T.purse())
  w.gun = 5 T.press("Try it: a hearing now") T.ok("a trial run asks four questions", hearing("not", "go", "was", "nothing"))
  T.ok("and has no consequences", T.sent("verdict") == 0 and my.case == nil and #my.done == 0 and T.told("only a trial"), T.notices())
end)

-- A stand-in for Shops and counters: it has these rooms, brings you in and lets you go, as houses.txt has them, in metres around (x, y).
local function shops(rooms, x, y, move, where)
  local o, emit = {went = {}, x = x, y = y}, T.need("_ENV").vh.emit
  local function spot(q) return {x = x + q[1], y = y + q[2], z = 11.3 + (q[4] or 0), h = q[3]} end
  local function later(name, v) vh.after(30, function() T.emit(name, v) end) end
  T.fakeVh("emit", function(name, v)
    if name == "inside_ask" then local list = {} for id in pairs(rooms) do if not o.none then list[#list + 1] = id end end later("inside_state", {from = "shops", list = list})
    elseif name == "inside_go" then
      local spots = {} for id, q in pairs(rooms[v.id] or {}) do spots[id] = spot(q) end
      if o.no or not rooms[v.id] then later("inside_ready", {["for"] = v.from, id = v.id, ok = false, why = o.no or "no such room", spots = {}})
      else
        o.went[#o.went + 1], o.id, o.last, o.back = v.id, v.id, v, o.back or where()
        local at = spots[v.spot] or spot({0, 1, 0}) move({x = at.x, y = at.y, z = at.z + 1})
        later("inside_ready", {["for"] = v.from, id = v.id, ok = true, spots = spots})
      end
    elseif name == "inside_hold" then o.held = (o.held or 0) + 1
    elseif name == "inside_leave" and o.id then
      local id = o.id o.id = nil
      if not v.here then move(v.to and {x = v.to.x, y = v.to.y, z = v.to.z + 1} or o.back) end
      o.back, o.gone = nil, v.here and "drop" or "back"
      later("inside_left", {["for"] = v.from, id = id, why = "done"})
    end
    return emit(name, v)
  end)
  return o
end
panelCase("the hearing in the court room", function()
  stage()
  local my, home = T.need("my")
  local function put(p) where = {x = p.x, y = p.y, z = p.z} end
  local o = shops({court = {stand = {-0.35, 4.7, 0}, clerk = {1.9, 7.35, 3.1}, other = {0.45, 4.4, 0}, lawyer = {-1.25, 4.1, 0}}}, 1600, 310, put, function() return {x = where.x, y = where.y, z = where.z} end)
  offence{} T.wait(1200) my.case.lawyer = 1 toCourt() home = {x = where.x, y = where.y}
  T.wait(5200) T.ok("the visitor's key steps back at the door", T.sent("court_state") >= 1 and select(2, T.sent("court_state")).due == true)
  goIn() T.ok("asked in the court room", question(1) and o.id == "court" and math.abs(where.x - 1599.65) < 1, string.format("%.0f %.0f", where.x, where.y))
  T.ok("the clerk, the other side and your lawyer", o.last.spot == "stand" and table.concat(o.last.people, " ") == "clerk other lawyer", table.concat(o.last.people, " "))
  T.ok("four questions", hearing("not", "go", "was", "less")) T.ok("a verdict, and you hear it standing there", T.sent("verdict") == 1 and o.id == "court" and my.case == nil)
  T.till(9000, function() return o.id == nil end) T.ok("then out again, where you went in", o.id == nil and where.x == home.x and where.y == home.y)
  T.wait(5200) T.ok("the key at the door is the visitors' again", select(2, T.sent("court_state")).due == false)
  my.last = nil offence{id = 2} T.wait(1200) toCourt() goIn() question(1) T.answer("not") question(2)      -- two days lie between two summonses, the first hearing may be tomorrow
  o.id = nil T.emit("inside_left", {["for"] = T.need("ID"), id = "court", why = "mission"}) T.wait(100) T.ok("a mission takes you out: put off, nothing is lost", T.get("hearing") == nil and my.case ~= nil and T.told("put off"), T.notices())
  o.no = "setup" toCourt() goIn() T.ok("a room that does not work: at the door, as before", question(1) and o.id == nil and T.get("hearing").room == nil) T.emit("player_spawned", {}) T.wait(100)
  o.no, my.case = nil, nil T.mark() T.press("Try it: a hearing now") T.ok("the trial is in there, too", question(1) and o.id == "court" and #o.last.people == 2, #o.last.people)
  T.ok("without consequences", hearing("not", "go", "was", "nothing") and T.sent("verdict") == 0)
  T.till(9000, function() return o.id == nil end) T.ok("out again", o.id == nil)
end)

-- ---------------------------------------------------------------------------------------------------- the register, jury duty, small claims
local function panel() local got T.fakeVh("talk", function(o) got = o return 5 end) return function() return got end end
local function phoned(v) local c, was = T.need("cfg"), T.get("tone") local at = c.tone T.wait(60) T.set("tone", v) c.tone = ({relaxed = 1, serious = 2, strict = 3})[v] T.later(function() c.tone = at T.set("tone", was) end) end      -- it is said again every five seconds
local function nextDay(by) clock.d = clock.d + (by or 1) T.set("seenDay", nil) T.wait(1100) end

panelCase("alone it keeps the register itself", function()
  stage()
  local book = T.need("book")
  local id = offence{id = "reg", what = "robbing a kiosk", grade = 3, violent = true}
  T.emit("verdict", {from = "somebody", id = "x"}) T.mark() T.emit("register_ask", {}) T.wait(60)
  local n, v = T.sent("register") T.ok("asked: it answers, with the open matter", n >= 1 and v.from == "court" and v.open == 1 and v.convictions == 0 and v.entries[1].level == "record", v and v.open)
  dice = 1 local c = T.need("my").case or {id = id, what = "robbing a kiosk", grade = 3, seen = "officer", fine = 0, area = "x", court = 1, day = 1, hour = 9, lawyer = 0, violent = true}
  T.mark() T.need("verdict")(c, {}) T.wait(100)
  n, v = T.sent("gun_ban_set") T.ok("guilty: a conviction and a gun ban", #book.book.convictions == 1 and n == 1 and v.id == id, n)
  T.mark() T.emit("may_ask", {id = "1", from = "work", what = "guard", need = {grade = 1}}) T.wait(60) v = select(2, T.sent("may")) T.ok("may you: no, and why", v and v.ok == false and v.why:find("robbing a kiosk", 1, true) ~= nil, v and v.why)
  T.mark() T.emit("police_supremacy", {}) T.emit("record", {from = "police-supremacy", open = 0, count = 0, last = {}, waiting = {}}) T.wait(60) T.mark() T.emit("may_ask", {id = "2", from = "work", need = {clean = true}}) T.emit("register_ask", {}) T.wait(100)
  T.ok("with Police Supremacy on it says nothing: one place answers", (T.sent("may")) == 0 and (T.sent("register")) == 0, (T.sent("may")))
end)

panelCase("an appeal: won, upheld, or harder", function()
  stage() T.set("theirsAt", vh.ticks())
  local got, my = panel(), T.need("my")
  for i, how in ipairs({"free", "harder", "upheld"}) do
    dice = nil my.case = nil my.done = {{id = "v" .. i, what = "a brawl", result = "fine", day = T.need("S").day(), seen = "witness"}} T.purse(20000, 0) T.mark()
    T.emit("appeal_ask", {id = "v" .. i, what = "a brawl", grade = 2}) T.wait(60) T.ok("something new is needed: a lawyer or evidence", #got().options == 4 and got().options[3].why ~= nil, got().options[3].why)
    got().on_answer("1") T.wait(60) local c = my.case T.ok("a hearing tomorrow, the lawyer paid", c and c.again == true and c.lawyer == 1 and T.purse() == 20000 - 1500 - 2500, c and c.lawyer)
    local env, seq = T.need("_ENV"), ({free = {100}, harder = {1, 1}, upheld = {1, 100}})[how] local was = env.math env.math = setmetatable({random = function() return table.remove(seq, 1) or 50 end}, {__index = math})
    T.mark() local v = T.need("verdict")(c, {}) env.math = was T.wait(60) T.ok(how, v.result == how and my.case == nil, v.result)
    local n, d = T.sent("register_do") T.ok("the register hears it", how == "upheld" and n == 0 or how == "free" and d.act == "clear" and d.id == "v" .. i or how == "harder" and d.act == "harder", n) T.ok("nothing is served twice", (T.sent("verdict")) == 0)
  end
end)

panelCase("the third offence within twelve days", function()
  stage()
  T.ok("counts like a crime before the judge", L.sentence({grade = 2, often = true}, nil, {}).sum == 5000 and L.sentence({grade = 2}, nil, {}).sum == 600)
  T.ok("who was attacked has a better chance", L.chance({seen = "officer", own = true}) == 50)
  T.ok("what a detective found out counts, a confession counts instead", (L.chance{seen = "witness", found = 12}) == (L.chance{seen = "witness"}) + 12 and (L.chance{seen = "witness", found = 12, confessed = true}) == (L.chance{seen = "witness", confessed = true}))
  local my, S = T.need("my"), T.need("S") my.case = {id = "t:9", what = "c", grade = 2, seen = "officer", fine = 0, area = "x", court = 1, day = S.day() + 1, hour = 9, lawyer = 0}
  T.set("theirsAt", vh.ticks()) T.set("theirs", {last = {{id = "a", grade = 2, level = "conviction", day = S.day() - 3}}}) T.ok("two: no", not T.need("often")(my.case))
  T.set("theirs", {last = {{id = "a", grade = 2, level = "conviction", day = S.day() - 3}, {id = "b", grade = 2, level = "conviction", day = S.day() - 11}}}) T.ok("three: yes", T.need("often")(my.case) == true)
  T.set("theirs", {last = {{id = "a", grade = 2, level = "conviction", day = S.day() - 3}, {id = "b", grade = 2, level = "conviction", day = S.day() - 13}}}) T.ok("too long ago: no", not T.need("often")(my.case)) T.set("theirs", nil)
end)

panelCase("jury duty: your vote decides, and you may stay away", function()
  stage{hour = 10} phoned("relaxed")
  local got, civic, my = panel(), T.need("civic"), T.need("my")
  civic.forget() civic.call() T.ok("a letter and a date", my.jury ~= nil and (T.sent("mail")) == 1 and (T.sent("date_add")) == 1) T.ok("not today", civic.jury() == nil and got() == nil)
  nextDay(2) T.purse(100, 0) my.jury.no = 1 civic.jury() T.ok("both sides speak", got() and got().text:find("bicycle", 1, true) ~= nil and #got().text <= 260, got() and #got().text) got().on_answer("2") T.wait(700)
  T.ok("the answer, then the vote", got().text:find("customer", 1, true) ~= nil and #got().options == 2, got().text) got().on_answer("free") T.wait(60) T.ok("$50, and it is over", T.purse() == 150 and my.jury == nil and my.after.right == true, T.purse())
  do local S, may = T.need("S"), false T.keep(S) S.mayCall = function() return may end      -- the letter: any time of its day, not only at midnight
    local clean, was, on = T.need("H", "=civic").clean, my.juryNext, T.need("cfg").jury T.need("H", "=civic").clean = function() return true end T.need("cfg").jury = true my.juryNext = S.day() nextDay(1)
    T.ok("somebody else came at midnight: no letter yet", my.jury == nil) may = true T.wait(2500) T.ok("later on the same day it comes", my.jury ~= nil, tostring(my.juryNext))
    T.need("H", "=civic").clean = clean T.need("cfg").jury = on civic.excuse() end
  T.mark() nextDay(2) local n, m = T.sent("mail") T.ok("later you hear how it was", n >= 1 and my.after == nil and m.text:find("right", 1, true) ~= nil, m and m.text)
  civic.call() civic.excuse() T.ok("excused: nothing follows", my.jury == nil and (T.sent("offence")) == 0) civic.call() nextDay(4) T.ok("forgotten: nothing follows either", my.jury == nil and (T.sent("offence")) == 0 and T.purse() == 150, T.purse())
  local long = 0 for _, k in ipairs(T.need("CASES", "=civic")) do long = math.max(long, #("The case: " .. k.what .. ". The prosecutor: \"" .. k.one .. ".\" The accused: \"" .. k.two .. ".\" You may ask one thing.")) for _, a in ipairs(k.asks) do long = math.max(long, #a[1] > 70 and 999 or 0) end end T.ok("every case fits into the panel", long <= 260, long)
end)

panelCase("a fine you can pay is offered only where it helps", function()
  local my
  local function why(grade, often, what)
    stage() my = T.need("my") offence{} T.wait(1200) local c = my.case c.grade, c.often, c.what = grade, often, what or c.what
    local got = panel() T.need("begin")(my.case) local h = T.get("hearing") if not h then return "no hearing" end
    T.till(4000, function() return h.panel ~= nil end) h.no = 4 T.need("ask")(h) T.wait(100) local o = got() T.need("putOff")("a test")
    for _, x in ipairs(o and o.options or {}) do if x.id == "less" then return x.why or "" end end return "not there"
  end
  T.ok("a small matter: yes", why(1) == "", why(1))
  T.ok("a middle one is a fine anyway", why(2, nil, "burglary") == "It is a fine anyway, in three parts", why(2, nil, "burglary"))
  T.ok("a severe one: no", why(3) == "Not in a severe matter", why(3))
end)

panelCase("put off: what the detective heard before stays said", function()
  stage() local my = T.need("my") offence{} T.wait(1200) panel()
  my.case.confessed = true T.need("begin")(my.case) if not T.ok("the hearing", T.get("hearing") ~= nil) then return end
  T.need("putOff")("a test") T.ok("still confessed", my.case ~= nil and my.case.confessed == true, tostring(my.case and my.case.confessed))
  my.case.confessed = nil T.need("begin")(my.case) my.case.confessed = true T.need("putOff")("a test")
  T.ok("said in the hearing that was broken off: not said", my.case ~= nil and my.case.confessed == nil, tostring(my.case and my.case.confessed))
end)

windowCase("the hearing as a window", function()
  stage() local my = T.need("my") offence{} T.wait(1200)
  T.press("Hire a good lawyer") T.press("Pay the damage") toCourt() dice = 100 goIn()
  local function words() return (select(2, T.screen(T.screen() or "none", ""))) or "" end
  local function press(text) for _, i in ipairs((T.screen(T.screen() or "none", "")) or {}) do if i.text == text and i.on and not i.why then i.on() T.wait(60) return true end end end
  local function at(no) return T.till(6000, function() local h = T.get("hearing") return h and h.no == no and h.panel and T.screen() ~= nil end) end
  T.ok("the judge asks in a window", at(1) and not (T.panel() and T.panel().kind == "talk") and words():find("1 of 4", 1, true) and words():find("Is it true?", 1, true), words()) T.shot("hearing 1")
  T.ok("on to the evidence", press("No") and at(2)) T.shot("hearing 2")
  T.ok("line by line, with the chance", words():find("An officer saw it; +70 %", 1, true) and words():find("A good lawyer; -15 %", 1, true) and words():find("40 %", 1, true), words())
  T.ok("no photo against you: nothing to show", not press("Show your photo or diary")) T.screen_close("danger")
  T.ok("something came between: the panel asks", T.screen() == nil and T.panel() and T.panel().kind == "talk", T.panel() and T.panel().kind) T.answer("go")
  T.ok("sorry", at(3) and press("I am sorry") and my.case.sorry == true) T.ok("the last word", at(4)) T.shot("hearing 4") T.ok("asked for less", press("A fine I can pay"))
  T.till(6000, function() return T.get("hearing") == nil end) local n, v = T.sent("verdict") T.ok("decided: 40 %, a throw of 100", n == 1 and v.result == "free" and T.screen() == nil, v and v.result)
end)
panelCase("small claims: remind, half, pay, court, or nothing", function()
  stage{hour = 10} phoned("relaxed")
  local got, civic, my = panel(), T.need("civic"), T.need("my") civic.forget()
  T.emit("claim", {from = "home", id = "dep", who = "The landlord", what = "He keeps your deposit", sum = 400, mine = true, proof = 1}) T.wait(60) local c = my.claims[1]
  T.ok("another part may tell of one", c and c.id == "dep" and c.sum == 400 and c.mine == true) T.emit("claim", {from = "home", id = "dep", what = "again", sum = 1}) T.wait(60) T.ok("once", #my.claims == 1)
  T.fakeVh("better", {running = function(id) return id == "court-office" end}) T.mark() T.emit("claim", {from = "home", id = "dep2", who = "The landlord", what = "He keeps it", sum = 50, mine = true, proof = 1}) T.wait(60) local _, o = T.sent("claim_open") T.ok("the court office has them while it runs", o and o.id == "dep2" and o.against == "The landlord" and o.proof == 33) T.fakeVh("better", {running = function() return false end})
  T.ok("the chance: 45, and 20 for a proof", civic.chance(c) == 65, civic.chance(c)) dice = 90 civic.act("remind", "dep") T.ok("a letter helped nothing", c.reminded == true and civic.chance(c) == 70) T.purse(100, 0) dice = 1 civic.act("court", "dep") got().on_answer("proof") T.wait(60) T.ok("won: the money, less the fee", T.purse() == 470 and #my.claims == 0, T.purse())
  civic.add{id = "dmg", who = "The other driver", what = "You hit them", sum = 300, mine = false} dice = 100 civic.act("half", "dmg") T.ok("half is not enough for them", #my.claims == 1) civic.act("court", "dmg") got().on_answer("word") T.wait(60) T.ok("lost: the sum and the costs", T.purse() == 470 - 350, T.purse())
  T.purse(0, 0) civic.add{id = "b", who = "Somebody", what = "A window", sum = 200, mine = false} nextDay(3) T.ok("no word: decided without you, a debt and nothing worse", #my.claims == 0 and #my.debts == 1 and (T.sent("offence")) == 0, #my.debts) T.purse(1000, 0) nextDay(1) T.ok("the debt is paid the next day", #my.debts == 0 and T.purse() == 800, T.purse())
  for i = 1, 9 do civic.add{id = "m" .. i, what = "x", sum = 50, mine = true} end T.ok("never more than four", #my.claims == 4, #my.claims) nextDay(3) T.ok("and they end by themselves", #my.claims == 0)
  T.need("cfg").claims = true my.nextClaim = nil dice = 1 T.emit("job_over", {from = "taxi", title = "Taxi fares", pay = 400, good = true}) T.wait(60) T.ok("a wage kept back", #my.claims == 1 and my.claims[1].sum == 100, my.claims[1] and my.claims[1].sum) T.emit("job_over", {from = "taxi", title = "Taxi fares", pay = 400, good = true}) T.wait(60) T.ok("not again for five days", #my.claims == 1)
end)

panelCase("in the serious tone you go to the counter", function()
  stage{hour = 10} phoned("serious")
  local civic, S = T.need("civic"), T.need("S") civic.forget() civic.add{id = "c", who = "x", what = "A window", sum = 200, mine = false}
  local q = T.need("places").court[1] where = {x = q.x + 500, y = q.y, z = q.z} local got = panel() civic.act("court", "c") T.ok("far away: not here", got() == nil) T.wait(1200)
  where = {x = q.x + 3, y = q.y, z = q.z} T.till(3000, function() return T.need("spots").door ~= nil end) T.ok("at the door: go in", T.need("spots").door ~= nil) T.answer("use") T.wait(60) T.ok("the judge", got() and got().name == "Judge Acosta", got() and got().name)
  if got() then got().on_answer("half") end T.wait(60)
  T.set("theirsAt", vh.ticks()) T.set("list_", {dates = {{act = "judge", id = "z", text = "See the judge about the sealing"}}}) T.mark() T.wait(1200) T.ok("an appointment of the register, too", T.need("spots").door ~= nil) T.answer("use") T.wait(60) local n, d = T.sent("register_do") T.ok("the register hears who stands at the door", n == 1 and d.act == "judge" and d.id == "z", n)
  civic.add{id = "e", who = "x", what = "A window", sum = 200, mine = false} T.wait(1200) local open = T.need("spots").door ~= nil T.emit("city_day", {day = S.day(), holiday = "Founders' Day", closed = true}) T.wait(1200) T.ok("a holiday: nobody at the door, and the reason", open and T.need("spots").door == nil and T.need("reg").shut() == "Closed today, Founders' Day. Open again tomorrow", T.need("reg").shut())
  T.emit("city_day", {day = S.day() - 1, holiday = "Founders' Day", closed = true}) T.wait(1200) T.ok("the day after it is open again", T.need("spots").door ~= nil and T.need("reg").shut() == nil) T.emit("city_day", {day = S.day(), closed = false}) T.wait(60)
  T.ok("the clock of the court", S.hour() == 10)
end)

panelCase("the money is there and the booking is refused: the true reason, also where nothing was said before", function()
  stage() local my, book = T.need("my"), T.need("book")
  offence{} T.wait(1200)
  T.fakeVh("cash_take", function() return false, "save protection" end) T.fakeVh("bank_take", function() return false, "save protection" end)
  T.mark() T.press("Pay the damage") T.wait(60)
  T.ok("the damage is not paid, and it does not say that you are poor", not my.case.damage and T.told("it was not paid: save protection") and not T.told("you do not have"), T.notices())
  T.mark() T.press("Hire a good lawyer") T.wait(60) T.ok("the lawyer", my.case.lawyer == 0 and T.told("it was not paid: save protection"), T.notices())
  T.mark() T.press("Bring the hearing forward") T.wait(60) T.ok("the early hearing", T.told("it was not paid: save protection") and not T.told("you do not have"), T.notices())
  local got = panel() book.book.warrant = true T.mark() T.need("bail")() got().on_answer("yes") T.wait(60)
  T.ok("the bondsman is not paid: the warrant stays, and you hear why", book.book.warrant == true and (T.sent("record_set")) == 0 and T.told("it was not paid: save protection"), T.notices())
  book.book.warrant = nil
end)

panelCase("a killing is no robbery: three grades of a severe matter", function()
  local s, prison = L.sentence, {prison = true}
  local rob, kill, many = s({grade = 3, what = "a robbery"}, nil, prison), s({grade = 3, what = "killing somebody"}, nil, prison), s({grade = 3, what = "killing an officer", worst = true}, nil, prison)
  T.ok("prison: 4, 7 and 9 minutes", rob.minutes == 4 and kill.minutes == 7 and many.minutes == 9, rob.minutes .. ", " .. kill.minutes .. ", " .. many.minutes)
  T.ok("probation: 6, 15 and 25 days", rob.after == 6 and kill.after == 15 and many.after == 25)
  T.ok("the rest of it: 3, 4 and 5 minutes", rob.rest.minutes == 3 and kill.rest.minutes == 4 and many.rest.minutes == 5)
  local function weigh(x) return x end
  local function fine(v, money, most) return L.amount(v.also[1], money, weigh, most) end
  T.ok("of a million: 5, 15 and 25 %", fine(rob, 1e6) == 50000 and fine(kill, 1e6) == 150000 and fine(many, 1e6) == 250000, fine(kill, 1e6))
  T.ok("never more than was chosen", fine(many, 1e8, 250000) == 250000 and fine(many, 1e8, nil) == 25000000)
  T.ok("who has little pays the least of it", fine(rob, 0) == 5000 and fine(kill, 0) == 10000 and fine(many, 0) == 20000, fine(kill, 0))
  local strict = s({grade = 3, what = "killing somebody"}, nil, {prison = true, strict = true})
  T.ok("strict: half as much again, but no longer in the cell", strict.after == 23 and fine(strict, 1e6) == 225000 and strict.minutes == 7, fine(strict, 1e6))
  local said = s({grade = 3, what = "killing somebody", confessed = true, sorry = true, lawyer = 2}, nil, prison)
  T.ok("said it, sorry, a top lawyer: milder", said.minutes == 6 and fine(said, 1e6) == 89250, fine(said, 1e6))
  local bad = 0
  for _, w in ipairs({"a robbery", "killing somebody"}) do for o = 0, 4 do for l = 0, 2 do for _, r in ipairs({false, {id = "r", minutes = 5, share = 0.1}}) do
    local m = s({grade = 3, what = w, others = o, lawyer = l, rest = r or nil}, nil, prison).minutes if m < 3 or m > 10 then bad = bad + 1 end
  end end end end
  T.ok("never more than ten minutes at a stretch", bad == 0, bad)
  local again = s({grade = 2, rest = {id = "r", minutes = 4, share = 0.075}}, "chance", prison)
  T.ok("on probation: no second chance, and the rest is served", again.result == "fine" and again.also[1].result == "prison" and again.also[1].minutes == 4 and again.called)
  T.ok("a small matter does not call it in", s({grade = 1, rest = {id = "r", minutes = 4, share = 0.075}}, nil, prison).called == nil)
end)

panelCase("probation is the longer part: convicted again, the rest is served", function()
  if not T.rehearsal then return end               -- only numbers and days: in the game this test has no second to spare (300 s at most)
  stage{part = "prison"}
  T.purse(0, 1000000)
  local my, S = T.need("my"), T.need("S")
  offence{id = 1, what = "killing somebody", grade = 3, violent = true, fine = 0} T.wait(1200)
  T.ok("known before: 7 minutes, a share of the money, 15 days", T.says("If you are guilty") == "Prison 7 min, Fine, a share of your money $150000, Probation 15 days", T.says("If you are guilty"))
  dice = 1 T.mark() T.press("Let it be decided in writing") T.wait(100)
  T.ok("the first third at once, two more to come", select(2, T.purse()) == 950000 and #my.debts == 2, "$" .. select(2, T.purse()))
  T.ok("what is left over is kept until the end", my.rest and my.rest.minutes == 4 and my.rest.waits == true, my.rest and my.rest.minutes)
  T.ok("and you are told", T.told("Afterwards probation for 15 days") and T.told("you serve 4 minutes more"), T.notices())
  T.emit("record_set", {probation = 0}) T.wait(60) T.ok("an older probation that ends meanwhile takes nothing away", my.rest ~= nil)
  T.emit("record_set", {probation = 15}) T.wait(60) T.ok("out again: from now on 15 days", my.rest.till == S.day() + 15 and not my.rest.waits, my.rest.till - S.day())
  offence{id = 2, what = "speeding", grade = 1, fine = 150} T.ok("a small one changes nothing", my.rest ~= nil)
  my.last = nil offence{id = 3, what = "a stolen car", grade = 2, fine = 0} T.wait(1200)
  T.ok("the next matter has it along", my.case and my.case.rest and my.case.rest.id == "t:1", my.case and my.case.what)
  T.emit("record_set", {probation = 0}) T.wait(60) T.ok("probation ends before the hearing: it still counts", my.rest == nil and my.case.rest ~= nil)
  dice = 1 T.mark() T.press("Let it be decided in writing") T.wait(100)
  local n, v = T.sent("verdict") T.ok("a sentence of its own, and the rest", n == 2 and v.result == "prison" and v.minutes == 4 and T.told("You were on probation"), n .. ", " .. tostring(v and v.minutes))
  local left = 0 for _, m in ipairs(my.matters) do if m.rest then left = left + 1 end end
  T.ok("served once, not twice", my.rest == nil and left == 0, left)
end)

panelCase("without Prison the rest is a second fine; an appeal that is won lifts it", function()
  if not T.rehearsal then return end               -- only numbers and days: in the game this test has no second to spare (300 s at most)
  stage()
  T.purse(0, 1000000)
  local my, S = T.need("my"), T.need("S")
  offence{id = 1, what = "killing an officer", grade = 3, violent = true, worst = true, fine = 0} T.wait(1200)
  dice = 1 T.press("Let it be decided in writing") T.wait(100)
  T.ok("25 days of probation, a quarter of the money", T.need("book").probation() == 25 and select(2, T.purse()) == 1000000 - 83333, tostring(T.need("book").probation()))
  T.ok("the rest is known", T.says("Rest of a sentence"):find("a second fine", 1, true) ~= nil and my.rest.till == S.day() + 25, T.says("Rest of a sentence"))
  my.last, my.debts = nil, {} offence{id = 2, what = "a stolen car", grade = 2, fine = 0} T.wait(1200) local money = select(2, T.purse())
  dice = 1 T.mark() T.press("Let it be decided in writing") T.wait(100) local _, v = T.sent("verdict")
  T.ok("one fine, dearer by the rest", v.result == "fine" and v.sum == math.floor(money * 0.125) and my.rest == nil, v.sum)
  my.last, my.debts = nil, {} offence{id = 3, what = "killing somebody", grade = 3, violent = true, fine = 0} T.wait(1200) dice = 1 T.press("Let it be decided in writing") T.wait(100)
  T.ok("a new one, and a short probation never ends a long one", my.rest.id == "t:3" and T.need("book").probation() == 25, tostring(T.need("book").probation()))
  my.case = {id = "t:3", what = "killing somebody", grade = 3, seen = "officer", fine = 0, area = "x", court = 1, day = S.day() + 1, hour = 9, lawyer = 0, again = true} dice = 100
  T.need("verdict")(my.case, {}) T.wait(60) T.ok("the appeal is won: no rest, no probation", my.rest == nil and T.need("book").probation() == nil, tostring(T.need("book").probation()))
end)

panelCase("the small panel says what threatens, too", function()
  if not T.rehearsal then return end
  stage{part = "prison"} T.purse(0, 1000000) T.need("my").tried = nil
  local c = {id = "z", what = "killing somebody", grade = 3, seen = "officer", fine = 0, area = "x", court = 1, day = T.need("S").day(), hour = 9, lawyer = 0}
  T.need("begin")(c, false) question(1)
  local p = T.panel()
  T.ok("prison, money and probation, in the judge's first words", p and tostring(p.text):find("If the court finds you guilty: Prison 7 min  ·  Fine, a share of your money $150000  ·  Probation 15 days.", 1, true) ~= nil, p and p.text)
end)

panelCase("a killing comes before a robbery, and the days wait while the other one is played", function()
  if not T.rehearsal then return end               -- only numbers and days: in the game this test has no second to spare (300 s at most)
  stage()
  local my = T.need("my")
  T.set("starsAt", vh.ticks())
  offence{id = 1, what = "a robbery", grade = 3, fine = 0} offence{id = 2, what = "killing somebody", grade = 3, fine = 0}
  T.set("starsAt", -1e9) T.need("choose")() T.ok("the heaviest first", my.case and my.case.what == "killing somebody", my.case and my.case.what)
  local today = T.need("S").day()
  my.rest, my.on = {id = "x", what = "a robbery", minutes = 3, share = 0.025, from = today - 6, till = today + 4}, today - 3
  T.need("waited")() T.ok("three days away: three days later", my.rest.till == today + 7, my.rest.till - today)
end)
panelCase("X9 a night of Outbreak on the day of the hearing", function()
  stage() local my, S = T.need("my"), T.need("S")
  offence{} T.wait(1200)
  my.case.day, my.case.hour = S.day(), 16
  clock.h, clock.m = 14, 20 T.wait(1200)
  T.ok("X9 the hearing is still open at 14:20", my.case ~= nil)
  for i = 1, 3 do T.emit("mode_on", {from = "outbreak", on = true}) T.emit("job_on", {from = "outbreak", id = "mode", on = true}) T.wait(300) end
  clock.h, clock.m = 21, 0 T.wait(2500)
  T.emit("mode_on", {from = "outbreak", on = false}) T.emit("job_on", {from = "outbreak", id = "mode", on = false})
  clock.h, clock.m = 14, 20 T.wait(1500)
  T.ok("X9 afterwards it is still open", my.case ~= nil, T.notices())
end)
-- The hall of the Anglin Courthouse, a room of the game you walk into: its information desk takes up the matter (2026-12-30).
panelCase("the real hall: the desk inside, the door outside", function()
  stage() local my, S, places, counterOf = T.need("my"), T.need("S"), T.need("places"), T.need("counterOf")
  local hall, other, room = places.court[1], places.court[2], 0
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = where.x, y = where.y, z = where.z} end)
  T.ok("only the Anglin Courthouse has a desk", hall.desk ~= nil and other.desk == nil)
  where = {x = hall.x, y = hall.y, z = 4.4} local at, radius = counterOf(hall) T.ok("outside: before the house, as ever", at == hall and radius == 18)
  room = 7 at, radius = counterOf(hall) T.ok("inside: at the desk", at == hall.desk and radius == 3)
  where.z = 8.0 T.ok("a storey above: not at the desk", counterOf(hall) == hall) where.z = 4.4
  T.ok("the other courthouse: before the house", counterOf(other) == other)
  local look = T.need("tickSpots")
  room = 0 offence{} T.till(1200, function() return my.case ~= nil end)
  if not my.case then return T.fail("a matter", "there is none") end
  my.case.court, my.case.day, my.case.hour = 1, S.day(), 15
  clock.h, clock.m = 14, 30 look() T.wait(50)
  local spotAt = T.need("spotAt") T.ok("the hearing at the door", T.panel() ~= nil and T.panel().text == "Go in to your hearing" and spotAt.court == hall)
  room = 7 look() T.wait(50) T.ok("you go in: now at the desk", T.panel() ~= nil and T.panel().text == "Go in to your hearing" and spotAt.court == hall.desk)
  room = 0 look() T.wait(50) T.ok("and out again: at the door", spotAt.court == hall)
end)
T.case("the real hall, for real", function()
  if T.rehearsal then return T.skip("the real hall", "only in the game") end
  local n, me = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("the real hall", "you are not on foot") end
  local I = load(vh.read_file("parts/court/inside.lua"), "=inside")()(vh, {n = n, log = function(t) T.log("hall", t) end})      -- of our own: no function of the mod holds it
  local hall = T.need("places").court[1]
  local back, turn = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me)
  T.later(function() T.need("unspot")("test") n("ENTITY::FREEZE_ENTITY_POSITION", me, false) I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) vh.wait(ms) return true end) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  local p = {x = hall.desk.x, y = hall.desk.y, z = hall.desk.z - 1.0}
  n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, p, -2.6) I.load(p, function(ms) T.wait(ms) return true end)
  local floor = T.till(12000, function() return vh.ray({x = p.x, y = p.y, z = p.z + 1.0}, {x = p.x, y = p.y, z = p.z - 1.5}, {what = "world"}) ~= nil end)
  I.put(me, p, -2.6) I.face(me, -2.6) T.wait(4500)
  if not floor then return T.skip("the real hall", "no floor within 12 s") end
  n("ENTITY::FREEZE_ENTITY_POSITION", me, false) T.wait(700)
  local at, radius = T.need("counterOf")(hall)
  T.game("in the hall the desk takes it up", at == hall.desk and radius == 3)
  T.need("spot")("test", at, radius, "Go in to your hearing", function() end) T.wait(800)
  T.game("the key stands there", T.panel() ~= nil) T.shot("court-desk")
  T.value("the hall", string.format("%d people within 12 m, %d stars", #(vh.nearby_people(12) or {}), n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0))
  T.look("the desk of the courthouse", "picture court-desk: do you stand before the information desk, with somebody behind it?")
end)
