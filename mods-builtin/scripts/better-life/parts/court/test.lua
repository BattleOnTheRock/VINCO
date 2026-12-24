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
    for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end vh.store.set("court.court", my)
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
  T.set("seenDay", nil) T.set("hearing", nil) T.set("spots", {}) T.set("theirsAt", -1e9) T.set("econAt", -1e9)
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
T.case("the chance is the table of the plan", function()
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

T.case("a thousand hearings", function()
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

T.case("which verdict for what", function()
  local s = L.sentence
  T.ok("small: a fine; in traffic also a course", s({grade = 1, fine = 150}, nil, {}).result == "fine" and s({grade = 1, fine = 150}, "work", {traffic = true}).result == "course" and s({grade = 1, fine = 150}, "work", {}).result == "fine")
  local m = s({grade = 2, fine = 0}, "less", {})
  T.ok("middle: a fine in three parts, community service, probation, a driving ban", m.result == "fine" and m.sum == 600 and m.parts == 3 and s({grade = 2}, "work", {}).result == "community" and s({grade = 2}, "chance", {}).result == "probation" and s({grade = 2}, nil, {traffic = true}).result == "driving_ban")
  local p, f = s({grade = 3, others = 9}, nil, {prison = true}), s({grade = 3}, nil, {})
  T.ok("severe: prison, 25 minutes at most", p.result == "prison" and p.minutes == 25 and p.days == 3 and s({grade = 3, lawyer = 2, confessed = true}, nil, {prison = true}).minutes == 5, p.minutes)
  T.ok("without Prison a high fine and probation", f.result == "fine" and f.sum == 5000 and f.also.result == "probation", f.sum)
  T.ok("said it and sorry: a smaller fine", s({grade = 2, confessed = true, sorry = true}, "less", {}).sum == 357, s({grade = 2, confessed = true, sorry = true}, "less", {}).sum)
end)

-- ---------------------------------------------------------------------------------------------------- the whole way
T.case("from the offence to the verdict", function()
  stage()
  offence{}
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
  T.ok("a warning in real minutes", T.told("in about 1 real minutes"), T.notices())
  goIn()
  T.ok("four questions", hearing("not", "go", "was", "less"))
  local v, verdict = T.sent("verdict")
  T.ok("in time, clean, unarmed: 40 %. A throw of 41: not guilty", v == 1 and verdict.result == "free" and verdict.id == "t:1", verdict and verdict.result)
  T.ok("the fine of $600 comes back, and it is no income", T.purse() == 17800 and T.sent("income") == 0 and select(2, T.sent("untaxed")).amount == 600, "$" .. T.purse())
  T.ok("closed", my.case == nil and my.done[1].result == "free" and select(2, T.sent("record_set")).state == "closed", T.says("Last verdict"))
end)

T.case("a second one with a top lawyer, and a load in between", function()
  stage()
  offence{id = 2, what = "shoplifting", seen = "witness", fine = 0} T.wait(1200)
  T.press("Hire a top lawyer")
  local my = T.need("my")
  T.ok("$9,000: 20 %", T.purse() == 11000 and T.says("Chance of a conviction") == "20 %", T.says("Chance of a conviction")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.from == "court", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.wait(1300)
  local kept = vh.store.get("court.court", nil) or vh.store.get("court", nil)
  T.ok("kept for the next start: matter, lawyer, day", type(kept) == "table" and kept.case and kept.case.id == "t:2" and kept.case.lawyer == 2 and kept.case.day == my.case.day, type(kept))
  toCourt() goIn() question(1)
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("loaded during the hearing: it is off, the matter is there", T.get("hearing") == nil and my.case ~= nil and my.case.lawyer == 2)
  T.answer(nil, "closed") T.wait(1300) dice = 15 goIn()
  T.ok("four questions", hearing("not", "go", "sorry", "work"))
  local _, v = T.sent("verdict")
  T.ok("15 % by then, a throw of 15: community service, six calls", v.result == "community" and v.days == 6 and v.sum == 0, v.result .. " " .. v.days)
end)

T.case("a severe one, guilty, with and without Prison", function()
  local with = stage{part = "prison"}
  offence{id = 3, what = "armed robbery", grade = 3, fine = 750} T.wait(1200) toCourt() dice = 1 goIn()
  T.ok("four questions", hearing("guilty", "go", "nothing", "nothing"))
  local _, v = T.sent("verdict")
  T.ok("prison: 7 minutes, one day", v.result == "prison" and v.minutes == 7 and v.days == 1, v.result .. " " .. tostring(v.minutes))
  with.part = nil T.purse(20000, 50000) T.need("my").last = nil T.mark()
  offence{id = 4, what = "armed robbery", grade = 3, fine = 750} T.wait(1200) toCourt() goIn() hearing("not", "go", "nothing", "nothing")
  local n = T.sent("verdict") local _, set = T.sent("record_set")
  T.ok("without it: $5,000 in three parts and probation", n == 2 and #T.need("my").debts == 2 and T.purse() == 20000 - 1666 and T.need("book").probation() == 6, "$" .. T.purse() .. ", probation " .. tostring(T.need("book").probation()))
  clock.d = clock.d + 1 T.wait(1200) clock.d = clock.d + 1 T.wait(1200)
  T.ok("the parts are paid day by day", #T.need("my").debts == 0 and T.purse() == 15000, "$" .. T.purse())
end)

T.case("a driving course", function()
  stage()
  local text = T.need("carryOut")({id = "t:9", what = "speeding"}, {result = "course", sum = 0, days = 5})
  T.ok("it says where: the driving school or Traffic rules", text == "Guilty. A driving course within 5 days, at the driving school or with Traffic rules", text)
end)

T.case("what a summons is for, and what not", function()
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

T.case("the witness: ask or pay", function()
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

T.case("late, not there, put off, brought forward", function()
  local w = stage()
  local my, S = T.need("my"), T.need("S")
  offence{} T.wait(1200)
  clock.h = 11 T.press("Bring the hearing forward")
  T.ok("$500: the next full hour", my.case.day == S.day() and my.case.hour == 12 and T.purse() == 19500, my.case.hour)
  clock.h, clock.m = 18, 0 my.case.hour = 17 T.press("Bring the hearing forward") T.ok("too late today: tomorrow at nine", my.case.day == S.day() + 1 and my.case.hour == 9, my.case.hour)
  toCourt() clock.h, clock.m = my.case.hour, 40 T.wait(1200) goIn() question(1)
  T.ok("forty minutes late: 10 % more", my.case.late == true and T.says("Chance of a conviction") == "80 %", T.says("Chance of a conviction"))
  w.stars = 1 T.wait(1300) T.ok("the police come: put off to tomorrow", T.get("hearing") == nil and my.case.day == S.day() + 1 and T.told("put off"), T.notices())
  w.stars, my.case.late = 0, nil dice = 100 T.wait(100)
  clock.d, clock.h = clock.d + 1, my.case.hour + 2 T.wait(1300)
  local _, v = T.sent("verdict")
  T.ok("not there: decided without you, 10 % more", my.case == nil and v.result == "free" and T.told("You missed your hearing"), T.notices())
  my.last = nil offence{id = 9} T.wait(1200) T.emit("doc_do", {from = "court", id = "matter", act = "letter"}) T.wait(60)
  T.ok("in writing, at once", my.case == nil and T.sent("verdict") == 2, T.sent("verdict"))
  my.last = nil offence{id = 10} T.wait(1200) my.case.hour = clock.h T.emit("custody", {on = true}) my.case.day = S.day() T.wait(1300)
  T.ok("in prison the hearing waits", my.case and my.case.day == S.day() + 1, my.case and my.case.day - S.day())
end)

T.case("money: bills with Economy, work when there is none", function()
  stage()
  local carry = T.need("carryOut")
  T.emit("economy", {owe = 0}) T.wait(60)
  carry({what = "a test", fine = 0}, {result = "fine", sum = 600, days = 0, parts = 3})
  local n, b = T.sent("bill") T.wait(60) n, b = T.sent("bill")
  T.ok("the first part as a bill", n == 1 and b.amount == 200 and b.from == "Court" and T.purse() == 20000, b and b.amount)
  T.set("econAt", -1e9) T.need("my").debts = {} T.purse(100, 0)
  local v = {result = "fine", sum = 900, days = 0, parts = 1} carry({what = "a test", fine = 0}, v)
  T.ok("$100 of $900: the rest is work", T.purse() == 0 and v.also and v.also.result == "community" and v.also.days == 4, v.also and v.also.days)
  carry({what = "a test", fine = 9000}, {result = "free", sum = 0, days = 0})
  T.till(3000, function() return select(2, T.purse()) > 0 end)
  T.ok("much money back goes to the bank", select(2, T.purse()) == 9000, "$" .. select(2, T.purse()))
end)

T.case("who keeps the record", function()
  stage()
  local book = T.need("book")
  T.ok("alone: this part", T.says("Who keeps the record"):find("this part", 1, true) ~= nil, T.says("Who keeps the record"))
  offence{id = 1, grade = 1, what = "speeding", fine = 150} T.mark() T.emit("record_ask", {}) T.wait(60)
  local n, r = T.sent("record") T.ok("it answers", n >= 1 and r.count == 1 and r.last[1].id == "t:1", n)
  T.emit("record", {from = "police-supremacy", open = 1, count = 2, warrant = true, last = {{id = "a", day = T.need("S").day()}, {id = "b", day = T.need("S").day()}}}) T.wait(60)
  T.mark() T.emit("record_ask", {}) T.wait(60) T.ok("Police Supremacy is there: this part is silent", T.sent("record") == 0 and T.says("Who keeps the record") == "Police Supremacy", T.sent("record"))
  offence{id = 2, grade = 1, what = "speeding", fine = 150} T.ok("and writes nothing", #book.list == 1, #book.list)
  T.ok("their entries count: 10 % more", T.need("chanceOf")({id = "t:9", seen = "officer", lawyer = 0}) == 80)
  T.wait(15500) T.mark() T.emit("record_ask", {}) T.wait(60) T.ok("silent for 15 s: this part again", T.sent("record") == 1, T.sent("record"))
end)

T.case("lawyers, the bondsman and photos", function()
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
