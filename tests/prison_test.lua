-- Prison outside the game: what follows a sentence and what is said, all that needs neither the station nor the yard. The course
-- itself is in the mod's own test.lua, which may take 300 s of the game at most.
-- Run: runner.exe tests/prison_test.lua <the better-life folder>
local folder = arg[1]
local host = dofile((arg[0]:match("^(.*[/\\])") or "") .. "justice_host.lua")
local failed, checks, title = 0, 0, ""
local function expect(what, ok, got)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. title .. ": " .. what .. (not ok and got ~= nil and " (" .. tostring(got) .. ")" or ""))
  return ok
end
local W, T, s
local function case(name, fn)                      -- each in a world of its own
  title = name
  W = host(folder, {parts = {"prison"}, cash = 1000, bank = 5000})
  T = W.tester("prison", expect)
  s = {}
  W.at = {x = 10, y = 20, z = 5}
  s = setmetatable({}, {__newindex = function(_, k, v) if k == "at" then W.at = v end end, __index = function(_, k) if k == "at" then return W.at end end})
  fn()
  expect("no part breaks", W.errors == 0, W.firstError)
end

case("the offer of Police Supremacy", function()
  local function answered() local n, v = T.sent("prison_answer") return n, v and v.yes end
  local function begin() T.set("question", nil) W.wanted, W.mission = 0, false T.wait(1000) T.mark() end
  local function offer(quick) T.emit("prison_offer", {from = "police-supremacy", fine = 250}) if quick then T.wait(1500) end return T.panel() end
  T.ok = function(what, ok, got) return expect(what, ok, got) end
  local n, yes
  begin() T.ok("the question", offer(true) ~= nil and T.panel().name == "Prison") T.answer(nil, "timeout") T.wait(250)
  n, yes = answered()
  T.ok("no answer is no yes", T.need("c") == nil and n == 1 and yes == false, yes)
  begin() W.wanted = 1 offer(true) T.wait(20000) n, yes = answered()
  T.ok("they are after you again: no question, the fine", T.panel() == nil and n == 1 and yes == false, yes)
  begin() W.mission = true offer(true) T.wait(20000) n, yes = answered()
  T.ok("a mission: the fine", T.panel() == nil and n == 1 and yes == false, yes)
  begin() offer(true) T.emit("player_spawned", {}) T.wait(500)
  T.ok("a load: the question goes, unanswered", T.panel() == nil and answered() == 0 and T.need("c") == nil)
  begin() offer() T.wait(250) T.emit("player_spawned", {}) T.wait(1500)
  T.ok("a load before it: no question", T.panel() == nil and answered() == 0)
end)

local function later()                             -- a clock of the test's own, nothing kept from before
  local A, clock = T.need("A"), {d = 3, h = 12}
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  T.fakeVh("give_item", function() return true end)
  T.purse(20000, 0) T.wait(1000) T.mark()
  return A, clock, T.need("S")
end
local function talks() local got T.fakeVh("talk", function(o) got = o return 7 end) return function() return got end end
local function answer(got, id) got().on_answer(id) T.wait(750) end
local function dice(v) T.set("_ENV", setmetatable({math = setmetatable({random = function() return v end}, {__index = math})}, {__index = _G}), "=aid") end

case("no arrest", function()
  local black, arrested = false, false
  T.fake("CAM::IS_SCREEN_FADED_OUT", function() return black end) T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return arrested end)
  T.wait(1000)
  local function quiet() T.wait(500) local a = T.get("arrest") if a then a.calm = a.calm - 11500 end T.wait(1000) end
  local function arrest() W.wanted = 2 T.wait(500) arrested = true T.wait(500) black = true T.wait(750) W.at, W.wanted, arrested = {x = 600, y = 0, z = 5}, 0, false T.purse(0, 1000) T.wait(500) black = false end
  W.wanted = 2 T.wait(500) black = true T.wait(1000) black, W.wanted = false, 0 quiet()
  T.ok("a dark screen that leaves you where you were", T.panel() == nil and T.need("c") == nil)
  arrested = true T.wait(500) arrested = false quiet()
  T.ok("an officer who let go of you", T.panel() == nil and T.need("c") == nil)
  arrest() quiet() T.ok("a real one asks", T.panel() ~= nil) T.answer("no") T.wait(500)
  W.cfg("prison").ask = false
  arrest() quiet() T.ok("the question is switched off", T.panel() == nil and T.need("c") == nil)
end)

case("cuffs that are none of the game's", function()
  local cuffed = false
  T.fake("TASK::IS_PED_CUFFED", function() return cuffed end) T.wait(1000)
  local function scene(state, more) local v = {state = state} for k, x in pairs(more or {}) do v[k] = x end T.emit("own_arrest_state", v) T.wait(500) end
  scene("coming") cuffed = true T.wait(750)
  T.ok("City services cuffs you: no arrest", T.get("arrest") == nil)
  W.at = {x = 900, y = 900, z = 5} T.wait(500) scene("station") cuffed = false T.wait(500) scene("over", {how = "done"}) T.wait(15000)
  T.ok("and no question afterwards", T.panel() == nil and T.get("c") == nil)
  scene("cuffed") cuffed = true T.wait(500) scene("over", {how = "game"})
  T.ok("the game takes over: that is one", T.get("arrest") ~= nil)
  cuffed = false T.set("arrest", nil) T.set("sceneTill", -99999) T.wait(500) cuffed = true T.wait(750)
  T.ok("without a scene it is one as well", T.get("arrest") ~= nil)
end)

local EMPTY, PISTOL = 0x5595784F, 0x1B06D571
case("probation", function()
  local held = EMPTY
  local A, clock = T.need("A"), {d = 3, h = 12, m = 0}
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return clock.m end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0) T.mark()
  T.emit("verdict", {from = "court", id = "a", what = "theft", result = "probation", days = 4}) T.wait(60)
  T.ok("four days, by letter and in the calendar", A.my.prob and T.sent("mail") == 1 and T.sent("date_add") == 2, T.sent("date_add"))
  local cop, COP = 900, W.part.prison.vh.joaat("cop")
  T.fake("PED::GET_PED_RELATIONSHIP_GROUP_HASH", COP) T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", true) T.fakeVh("weapon", function() return held end)
  T.fakeVh("nearby_people", function() return {cop} end)
  held = PISTOL T.wait(1200) T.ok("a weapon, and an officer looks: a warning first", A.my.prob.breaches == 0 and T.told("Put it away"), T.notices())
  held = EMPTY T.wait(1300) T.ok("put away in time: nothing", A.my.prob.breaches == 0 and T.get("gunSince", "=after") == nil)
  held = PISTOL T.wait(1200) T.set("gunSince", W.ticks - 8100, "=after") T.wait(1100) T.ok("not put away: the first breach is a warning", A.my.prob.breaches == 1 and T.sent("offence") == 0, A.my.prob.breaches)
  held, A.my.prob.breaches = EMPTY, 0
  T.fakeVh("nearby_people", function() return {} end)
  s.at = {x = -1465.6, y = 2857.6, z = 10} T.till(3000, function() local p = T.panel() return p and p.kind == "prompt" end) T.answer("use") T.wait(60)
  T.ok("reported at a station", A.my.prob.reports == 1, A.my.prob.reports) A.report() T.ok("once a day", A.my.prob.reports == 1)
  T.emit("places", {from = "Homes", list = {{name = "A flat", x = 500, y = 500, z = 5}, {name = "For sale: b", x = s.at.x, y = s.at.y, z = 5}}}) T.wait(60)
  clock.d, clock.h = 5, 21 T.wait(1200) T.ok("the evening: told in real minutes", T.told("real minutes from now"), T.notices())
  clock.h = 23 T.wait(1200) T.ok("not at home: a warning", A.my.prob.breaches == 1 and T.sent("offence") == 0, A.my.prob.breaches)
  clock.d, clock.h = 8, 9 T.wait(1200)
  local _, o = T.sent("offence") T.ok("the second report is missing: to court, and over", A.my.prob == nil and o and o.what == "a breach of probation" and o.grade == 2, o and o.what)
  A.probation(3, "a test") T.press("End the probation now") T.ok("it can be ended at any time", A.my.prob == nil)
end)

case("the court sends you", function()
  local A, clock = T.need("A"), {d = 3}
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end)
  T.mark() T.emit("verdict", {from = "court", id = "m1", what = "armed robbery", result = "prison", minutes = 12, days = 2})
  T.till(6000, function() return T.panel() ~= nil end)
  T.ok("asked, not dragged", T.get("c") == nil and T.panel().text:find("12 minutes", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("later") T.wait(60) T.ok("it waits on the page", A.my.due ~= nil and A.my.due.minutes == 12)
  T.press("Begin the sentence of the court") T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  local c = T.get("c") T.ok("twelve minutes", c and c.total == 720000 and c.court == "m1" and A.my.due == nil)
  c.left = 100 T.till(20000, function() return T.need("c") == nil end) T.ok("probation afterwards", A.my.prob ~= nil and A.my.prob.till - A.my.prob.from == 4)
  A.probation(3, "a short one") T.ok("a short probation never ends a long one", A.my.prob.till - A.my.prob.from == 4, A.my.prob.till - A.my.prob.from) A.endProbation()
  T.emit("verdict", {from = "court", id = "k1", what = "killing somebody", result = "prison", minutes = 7, days = 1, after = 15, killing = true}) T.wait(60) A.my.due.asked = true
  T.ok("a killing: no evenings instead", A.aid.releaseWhy() == "Not for a killing", tostring(A.aid.releaseWhy()))
  T.press("Begin the sentence of the court") T.till(4000, function() local k = T.get("c") return k and not k.moving end) c = T.get("c")
  T.mark() T.press("Pay bail") T.ok("and no bail", c.killing == true and T.told("no bail for a killing"), T.notices())
  T.press("Stop it: back to where I was") T.till(20000, function() return T.need("c") == nil end) T.ok("stopped: it waits, and stays what it is", A.my.due and A.my.due.killing == true and A.my.due.after == 15, A.my.due and A.my.due.minutes)
  T.press("Begin the sentence of the court") T.till(4000, function() local k = T.get("c") return k and not k.moving end) T.need("c").left = 100 T.till(20000, function() return T.need("c") == nil end)
  T.ok("served: the fifteen days the court said", A.my.prob and A.my.prob.till - A.my.prob.from == 15, A.my.prob and A.my.prob.till - A.my.prob.from)
  A.endProbation() T.mark() T.emit("verdict", {from = "court", id = "m2", what = "theft", result = "prison", minutes = 5}) T.wait(60) A.my.due.asked = true
  clock.d = 5 T.wait(1300) T.ok("not begun in time: a warrant, and the sentence stays", A.my.due ~= nil and A.my.due.late == true and select(2, T.sent("record_set")).warrant == true)
  T.ok("no bond any more", A.aid.releaseWhy() == "Not for an overdue sentence", tostring(A.aid.releaseWhy()))
  T.mark() T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.till(4000, T.panel) T.ok("arrested: it is this sentence they ask you about", T.panel() ~= nil and T.need("minutesNow")() == 5, T.panel() and T.panel().text)
  T.answer("fine") T.till(4000, function() return T.sent("record_set") > 0 end) T.ok("a fine does not settle it: the warrant stays", A.my.due ~= nil and select(2, T.sent("record_set")).warrant == true and T.told("still waits"), T.notices())
  T.mark() T.press("Begin the sentence of the court") T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.ok("begun late: served, and the warrant is gone", T.get("c") ~= nil and T.get("c").total == 300000 and A.my.due == nil and select(2, T.sent("record_set")).warrant == false)
  T.need("c").left = 100 T.till(20000, function() return T.need("c") == nil end) A.my.due = {id = "m3", what = "theft", minutes = 5, till = 1, late = true, asked = true} T.emit("record_set", {warrant = false}) T.wait(60) T.ok("another word about a warrant changes nothing", A.my.due ~= nil)
  T.emit("record_set", {warrant = false, bail = true}) T.wait(60) T.ok("the bondsman at the court settles it", A.my.due == nil)
end)

case("the officer has a name, asks twice, and hears a lie", function()
  local A, clock = later() local got = talks()
  A.probation(6, "theft") local name = A.aid.name() T.ok("a name that stays", #name > 5 and A.aid.name() == name, name) local _, m = T.sent("mail") T.ok("the letter says it", m.text:find(name, 1, true) ~= nil and #m.text < 500, m.text) T.ok("and promises no word a day before the evening at home: it comes at 21:00", m.text:find("that evening, from 21:00", 1, true) ~= nil and not m.text:find("day before", 1, true), m.text)
  A.report() T.wait(620) T.ok("the report is a talk", got() and got().name == name and got().text:find("Do you have work", 1, true) ~= nil and A.my.prob.reports == 1, got() and got().text)
  local n, d = T.sent("register_do") T.ok("the register counts the report", n == 1 and d.act == "report", n)
  dice(1) answer(got, "work") T.ok("no work, and the officer hears it: trust down", A.my.prob.lies == 1 and A.my.prob.trust == 25 and A.my.prob.breaches == 0, A.my.prob.trust) answer(got, "yes") T.ok("nothing to tell is fine as well", A.my.prob.trust == 30, A.my.prob.trust)
  T.emit("offence", {from = "police-supremacy", what = "a brawl", grade = 2}) T.wait(60) clock.d = 4 T.set("talking", false, "=aid") A.report() T.wait(620)
  T.emit("job_over", {from = "taxi", title = "x", pay = 90, good = true}) T.wait(60) answer(got, "work") T.ok("true this time: trust up", A.my.prob.trust == 40, A.my.prob.trust) answer(got, "no") T.ok("the second lie is a breach, a warning first", A.my.prob.lies == 2 and A.my.prob.breaches == 1, A.my.prob.lies)
end)

case("honest, and the officer speaks for you", function()
  local A, clock = later() local got = talks() dice(100) A.probation(4, "theft")
  for i = 1, 2 do clock.d = 3 + i T.emit("job_over", {from = "taxi", title = "x", pay = 90, good = true}) if i == 2 then T.emit("offence", {from = "x", what = "speeding", grade = 1}) end T.wait(60) A.report() T.wait(620) answer(got, "work") answer(got, i == 2 and "yes" or "no") end
  T.ok("trust grew", A.my.prob.trust == 90, A.my.prob.trust) clock.d = 8 T.wait(1010) T.ok("over", A.my.prob == nil and A.my.word and A.my.word.trust == 90, A.my.word and A.my.word.trust)
  T.mark() T.emit("vouch_ask", {id = "v", n = 3}) T.wait(60) local n, v = T.sent("vouch") T.ok("vouches for you", n == 1 and v.id == "v" and v.list[1].name == A.aid.name() and v.list[1].trust == 90, n)
  A.my.word.trust = 40 T.mark() T.emit("vouch_ask", {id = "w", n = 3}) T.wait(60) T.ok("not for somebody who lied", (T.sent("vouch")) == 0)
  A.probation(4, "theft") got = talks() A.aid.talk() got().on_answer("look") T.wait(710) got().on_answer("help") T.ok("help with work: three firms", A.my.fresh ~= nil and T.told("they ask no questions"), T.notices())
end)

case("a fresh start: firms, a parcel, a room", function()
  local A, clock = later()
  A.finish(nil, {court = "m", total = 720000}, "free") T.wait(60) local f = A.my.fresh T.ok("after a sentence of the court", f ~= nil and f.till == T.need("S").day() + 7) local c = 0 for _ in pairs(f.firms) do c = c + 1 end T.ok("three firms", c == 3, c)
  T.purse(0, 0) T.emit("job_over", {from = "taxi", title = "x", pay = 90, good = true}) T.wait(60) T.ok("the first job pays $100 more", T.purse() == 100, T.purse()) T.emit("job_over", {from = "taxi", title = "x", pay = 90, good = true}) T.wait(60) T.ok("once for each firm", T.purse() == 100, T.purse())
  A.aid.parcel() T.wait(60) local n, e = T.sent("fed") T.ok("the parcel: $40 and food", T.purse() == 140 and n == 1 and e.food > 0) A.aid.parcel() T.ok("one parcel", T.purse() == 140, T.purse())
  T.set("homes", {}, "=after") local r = A.aid.room() T.ok("a room without a home", r ~= nil and A.atHome({x = r.x + 10, y = r.y, z = r.z}) == true) clock.d = 11 T.wait(1010) T.ok("seven days, then it is over", A.my.fresh == nil and A.aid.room() == nil)
  A.finish(nil, {total = 120000}, "free") T.wait(60) T.ok("not after two minutes in a cell", A.my.fresh == nil)
end)

case("the bail office: three more days", function()
  local A, clock = later()
  T.emit("verdict", {from = "court", id = "b", what = "theft", result = "prison", minutes = 12, days = 2}) T.wait(60) local q = A.my.due q.asked = true local till = q.till
  T.purse(100, 0) A.aid.bond() T.ok("not enough money: nothing", q.till == till and not q.bond) T.purse(5000, 0) A.aid.bond() T.ok("$100 a minute, three days more", q.till == till + 3 and T.purse() == 5000 - A.aid.bondPrice() and A.aid.bondPrice() == 1200, T.purse()) A.aid.bond() T.ok("once", q.till == till + 3)
  clock.d = 3 + (till - T.need("S").day()) + 1 T.wait(1010) T.ok("no warrant on the old day", A.my.due == q) clock.d = clock.d + 3 T.wait(1010) T.ok("after it as before", A.my.due == q and q.late == true)
end)

case("day release: work by day, the evening at a station", function()
  local A, clock, S = later()
  local function sentence(m) T.emit("verdict", {from = "court", id = "d" .. m, what = "theft", result = "prison", minutes = m, days = 2}) T.wait(60) A.my.due.asked = true end
  sentence(20) T.ok("not for a long one", A.aid.releaseWhy() == "Only up to 15 minutes") A.my.due = nil sentence(15) A.aid.release() local r = A.my.release T.ok("three evenings", r and r.need == 3 and A.my.due == nil, r and r.need)
  A.aid.come() T.ok("not at noon", r.came == 0) clock.h = 20 s.at = {x = -1465.6, y = 2857.6, z = 10} T.till(3000, function() local p = T.panel() return p and p.kind == "prompt" and p.text:find("night", 1, true) ~= nil end) T.answer("use") T.wait(60) T.ok("signed in at a station", r.came == 1, r.came) A.aid.come() T.ok("once an evening", r.came == 1)
  clock.d = 4 clock.h = 12 T.wait(1010) T.emit("job_over", {from = "taxi", title = "x", pay = 90, good = true}) T.wait(60) T.ok("a day of work takes one off", A.aid.left(r) == 1, A.aid.left(r)) T.mark() clock.h = 20 A.aid.come() T.wait(60)
  T.ok("served: the matter is closed", A.my.release == nil and select(2, T.sent("record_set")).state == "closed") clock.h = 12
  sentence(14) s.at = {x = 10, y = 20, z = 5} A.aid.release() r = A.my.release T.mark() clock.d = clock.d + 2 T.wait(1010) T.ok("missed once: a word", A.my.release == r and r.missed == 1 and (T.sent("record_set")) == 0, r.missed) clock.d = clock.d + 1 T.wait(1010) T.ok("twice: a warrant", A.my.release == nil and select(2, T.sent("record_set")).warrant == true)
end)

case("each of the two has an afterwards of their own", function()
  local A = later()
  local was, name = nil, "Lucia" T.fakeVh("model_name", function() return "Jason" end)
  T.wait(1010) A.turn() was = A.my.who T.ok("somebody is played", was ~= nil, tostring(was)) A.probation(6, "theft") T.ok("on probation", A.my.prob ~= nil) T.fakeVh("model_name", function() return name end)
  T.ok("the other one is not", A.turn() == true and A.my.prob == nil and A.my.who == name:lower(), A.my.who)
  T.fakeVh("model_name", function() return was == "jason" and "Jason" or was == "lucia" and "Lucia" or "Somebody" end) A.turn() T.ok("and back", A.my.prob ~= nil and A.my.who == was, tostring(A.my.who) .. " " .. tostring(was) .. " " .. "")
end)

case("while the other one is played, the days of the first one wait", function()
  local A, clock, S = later()
  local who = "Jason" T.fakeVh("model_name", function() return who end)
  T.wait(1010) A.turn()
  T.emit("verdict", {from = "court", id = "w1", what = "theft", result = "prison", minutes = 6}) T.wait(60) A.my.due.asked = true
  A.probation(4, "theft") T.wait(1010)
  local till, half = A.my.due.till - S.day(), A.my.prob.till - S.day()
  T.mark() who = "Lucia" T.wait(1010)
  T.ok("she has neither", A.my.who == "lucia" and A.my.due == nil and A.my.prob == nil, A.my.who)
  clock.d = clock.d + 5 T.wait(2020)
  T.ok("five days of hers: nothing happens to her for it", (T.sent("record_set")) == 0 and (T.sent("offence")) == 0, T.notices())
  who = "Jason" T.wait(2020)
  T.ok("he is back: the day to begin his sentence waited, and there is no warrant", A.my.who == "jason" and A.my.due ~= nil and not A.my.due.late and A.my.due.till - S.day() == till and (T.sent("record_set")) == 0, A.my.due and A.my.due.till - S.day())
  T.ok("and so did his probation: no report was missed", A.my.prob ~= nil and A.my.prob.breaches == 0 and A.my.prob.till - S.day() == half and not T.told("did not report"), A.my.prob and A.my.prob.breaches)
  clock.d = clock.d + 2 T.wait(2020)
  T.ok("his own days count again: now it is late", A.my.due ~= nil and A.my.due.late == true and select(2, T.sent("record_set")).warrant == true)
end)

-- 1.1 (the audit of 2026-12-26): every way a sentence ends, and what is owed after it
local function light() return T.till(6000, function() local c = T.get("c") return c and not c.moving end) end
local function gone() return T.till(20000, function() return T.get("c") == nil end) end
case("a sentence of the court that is not served waits again", function()
  local A, clock = later()
  local function sentenced(id, minutes) T.emit("verdict", {from = "court", id = id, what = "theft", result = "prison", minutes = minutes}) T.wait(60) A.my.due.asked = true T.press("Begin the sentence of the court") light() T.mark() return T.get("c") end
  local c = sentenced("n1", 12)
  T.ok("begun: it is noted as being served", c and c.court == "n1" and A.my.due == nil and A.my.serving ~= nil and A.my.serving.id == "n1")
  c.left = 290000 T.press("Stop it: back to where I was") gone()
  if not T.ok("Stop it: the five minutes that were left wait again", A.my.due ~= nil and A.my.due.id == "n1" and A.my.due.minutes == 5 and A.my.serving == nil and T.told("is not served"), A.my.due and A.my.due.minutes) then return end
  T.ok("with a day to begin them, and no warrant yet", A.my.due.till == T.need("S").day() + 1 and not A.my.due.late and (T.sent("record_set")) == 0, A.my.due.till)
  T.press("Begin the sentence of the court") light() c = T.get("c")
  T.ok("begun again: five minutes", c and c.total == 300000 and c.court == "n1", c and c.total)
  c.left = 100 gone()
  T.ok("served: nothing waits, and probation follows", A.my.due == nil and A.my.serving == nil and A.my.prob ~= nil)
  A.endProbation() c = sentenced("n2", 6) c.left = 100000 T.need("atOnce")() T.wait(60)
  T.ok("the part is switched off in the middle: two minutes wait", T.get("c") == nil and A.my.due ~= nil and A.my.due.minutes == 2, A.my.due and A.my.due.minutes)
  T.press("Begin the sentence of the court") light() T.get("c").left = 61000 T.need("close")("another character", true) T.wait(60)
  T.ok("somebody else is played: they wait for the one who was sentenced", A.my.due ~= nil and A.my.due.minutes == 2 and A.my.due.id == "n2", A.my.due and A.my.due.minutes)
  T.press("Begin the sentence of the court") light() c = T.get("c") c.left, c.leaving, c.out = 0, true, "served" T.need("fall")(c.ped) T.wait(60)
  T.ok("served, and dead at the gate: that stays served", T.get("c") == nil and A.my.due == nil and A.my.serving == nil)
  A.my.prob, A.my.fresh = nil, nil
  A.my.serving = {id = "n3", what = "theft", left = 170000, till = 1} A.save() T.emit("save_loaded", {}) T.wait(60) A = T.need("A")
  T.ok("the game ended in the middle: what the last room noted waits", A.my.serving == nil and A.my.due ~= nil and A.my.due.id == "n3" and A.my.due.minutes == 3, A.my.due and A.my.due.minutes)
  c = sentenced("n4", 4) T.emit("custody_test", {act = "bail"}) T.till(3000, T.panel) T.answer("wallet") gone()
  T.ok("bail: nothing waits", A.my.due == nil and A.my.serving == nil and T.purse() < 20000, T.purse())
end)

case("a sentence instead of a fine, and then Stop it", function()
  later()
  local function chosen() T.set("question", nil) T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.till(4000, T.panel) T.answer("go") light() T.mark() return T.get("c") end
  local function asked() local n, o = 0, nil for _ = 1, 1 do n, o = T.sent("offence") end return n, o end
  local c = chosen()
  T.ok("the sentence stands for the fine", c ~= nil and c.fine == 250, c and c.fine)
  c.left = c.total // 2 T.press("Stop it: back to where I was") gone()
  local n, o = asked()
  T.ok("stopped half way: half of the fine is asked for, once", n == 1 and o.from == "prison" and o.fine == 125 and o.grade == 1 and T.told("$125 of the fine"), n .. " times, $" .. tostring(o and o.fine))
  c = chosen() c.left = 100 gone()
  T.ok("served: no fine", (asked()) == 0, (asked()))
  c = chosen() T.need("atOnce")() T.wait(60) n, o = asked()
  T.ok("the part switched off at once: the whole fine", n == 1 and o.fine == 250, n .. " times, $" .. tostring(o and o.fine))
  c = chosen() T.need("close")("the officers came for no reason") T.wait(60)
  T.ok("an end that was not your doing costs nothing", (asked()) == 0, (asked()))
  c = chosen() T.need("close")("another character or a load", true) T.wait(60)
  T.ok("a load or the other one of the two: nothing is asked of whoever is there now", (asked()) == 0, (asked()))
  T.set("question", nil) T.press("Try it") light() T.mark() T.press("Stop it: back to where I was") gone()
  T.ok("a try costs nothing", (asked()) == 0, (asked()))
end)

case("money that cannot be handed over is owed, not lost", function()
  local A = later()
  local shut, got = true, 0
  T.fakeVh("cash_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  T.fakeVh("bank_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  T.mark() A.finish({wage = 140, met = {}}, {total = 120000}, "free") T.wait(60)
  T.ok("the wallet and the account say no: the wage is owed, and nobody hears of an income", got == 0 and type(A.my.owed) == "table" and #A.my.owed == 1 and A.my.owed[1].sum == 140 and (T.sent("income")) == 0 and not T.told("your wage"), tostring(A.my.owed and #A.my.owed))
  T.wait(21000) T.ok("still no: it stays owed", got == 0 and A.my.owed ~= nil and #A.my.owed == 1)
  shut = false T.wait(11000)
  local n, e = T.sent("income")
  T.ok("they take it again: paid once, and said", got == 140 and A.my.owed == nil and n == 1 and e.sum == 140 and e.kind == "wage" and T.told("your wage from inside: $140"), "$" .. got .. ", " .. n .. " times")
  T.wait(21000) T.ok("and never twice", got == 140, got)
end)

print(string.format("%s: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0)
