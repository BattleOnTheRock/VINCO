-- Test of First week (docs/mod-tests.md): the clock and the switches of the other parts belong to the test, nothing is switched for real.
local S = T.need("S")
local w
local function my() return T.need("my") end
local function stage()
  w = {day = 100, hour = 9, free = true, on = {phone = true}, food = 0.4, drink = 0.4}
  local was, old = {}, my()
  for k, f in pairs({day = function() return w.day end, hour = function() return w.hour end, minute = function() return w.day * 1440 + w.hour * 60 end, free = function() return w.free end, car = function() return nil end}) do was[k], S[k] = S[k], f end
  T.later(function() T.need("clear")() for k, f in pairs(was) do S[k] = f end T.set("my", old) T.need("save")() end)
  T.fakeVh("better", {running = function(id) return w.on[id] == true end, switch = function(id, on) w.on[id] = on or nil end, level = function(id) return w[id] end})
  T.set("my", {}) T.need("build")()
end
local function begin() T.press("Begin the week") T.wait(1200) end
local function morning() w.day, w.hour = w.day + 1, 9 T.wait(1300) end

T.case("the first day", function()
  stage() begin()
  T.ok("a card for Needs", T.panel() ~= nil and T.panel().text:find("Hunger") ~= nil, T.panel() and T.panel().text) T.shot("card")
  T.answer("show") T.wait(3200) T.ok("the part is on, the task stands there", w.on.needs == true and my().phase == "task" and T.says("Task") == "Eat or drink something", T.says("Task"))
  w.drink = 0.35 T.wait(1100) T.ok("thirstier: not done", my().phase == "task") w.drink = 0.55 T.mark() T.wait(1100) T.ok("a drink: done", my().phase == "night" and T.told("Tomorrow you decide"), T.notices())
  T.wait(1500) T.ok("no more cards today", T.panel() == nil)
  morning() T.ok("the next morning: does it stay?", T.panel() ~= nil and T.panel().text:find("You have tried it") ~= nil and #T.panel().options == 3, T.panel() and T.panel().text) T.answer("keep") T.wait(1500)
  T.ok("kept, and today's card", my().kept.needs and w.on.needs and T.panel() ~= nil and T.panel().text:find("talk to anybody") ~= nil, T.panel() and T.panel().text)
end)
T.case("later, never, and a part that was on before", function()
  stage() begin() T.answer("show") T.wait(60) morning() T.ok("not tried: it says so", T.panel().text:find("no time") ~= nil, T.panel().text) T.answer("later") T.wait(1500)
  T.ok("off for now, once more at the end", not w.on.needs and #my().order == 8 and my().order[8] == "needs", #my().order) T.answer("show") T.wait(60) T.emit("talked", {what = "greet"}) T.wait(60) T.ok("a talk: done", my().phase == "night")
  morning() T.answer("never") T.wait(1500) T.ok("never: off, and not again", not w.on.conversations and #my().order == 8, #my().order)
  T.answer("skip") T.wait(1500) T.ok("not today: nothing until tomorrow, and once more at the end", T.panel() == nil and my().step == 4 and #my().order == 9 and my().order[9] == my().order[3], #my().order) morning() T.answer("show") T.wait(60) T.emit("flash_answer", {}) T.wait(60) T.ok("the flash", my().phase == "night") morning() T.answer("keep") T.wait(1500)
  T.mark() T.answer("show") T.wait(3300) local k, v = T.sent("mail") T.ok("a letter with three answers", k == 1 and #v.replies == 3, k) T.emit("mail_reply", {from = "first-week", id = "hello", reply = "good"}) T.wait(60) T.ok("answered", my().phase == "night")
  morning() T.till(3000, function() return my().kept.phone and T.panel() ~= nil end) T.ok("the phone was on before: not asked, still on", w.on.phone and my().kept.phone and T.panel() ~= nil and T.panel().text:find("every job") ~= nil, T.panel() and T.panel().text)
end)
T.case("the end, and a way out", function()
  stage() begin() T.answer("end") T.wait(60) T.ok("one click ends it", my().order == nil and T.says("Your week") == "is over" and T.told("as it was before"), T.notices())
  T.press("Begin once more") T.wait(1200) T.answer(nil, "closed") T.wait(1300) T.ok("in an hour: quiet", T.panel() == nil and my().wait ~= nil) w.hour = 10 T.wait(1300) T.ok("then it comes again", T.panel() ~= nil) T.answer("show") T.wait(2200)
  w.on.needs = nil T.wait(1200) T.ok("you switched it off yourself: on to the next one", my().step == 2 and my().phase == "card", my().step)
  my().step = 7 my().day = w.day my().phase = "card" T.wait(1200) T.answer("show") T.wait(60) T.emit("slept", {hours = 7, good = true, place = "car"}) T.wait(60) morning() T.mark() T.answer("keep") T.wait(100)
  T.ok("after the last one it says what you kept", my().order == nil and T.told("You kept: Home and sleep"), T.notices())
end)
T.case("a part that cannot be switched on", function()
  stage() T.need("_ENV").vh.better.switch = function() end begin() T.mark() T.answer("show") T.wait(1700) T.ok("it says so and goes on with the next one", T.told("cannot be switched on here") and my().step == 2, T.notices())
end)
T.case("not now", function()
  stage() w.free = false begin() T.ok("in a mission or while wanted: no card", T.panel() == nil) w.free, w.hour = true, 23 w.day = 101 T.wait(1200) T.ok("not at night", T.panel() == nil) w.hour = 9 T.wait(1200) T.ok("in the morning", T.panel() ~= nil) T.answer(nil, "closed") T.wait(60)
  w.day = 40 T.wait(1300) T.ok("an older save: it goes on", my().order ~= nil and my().day == 40, my().day)
end)
-- ---- the audit of 2026-12: the task stays at the top, and no card where you are not your own master
T.case("the task stays at the top of the screen", function()
  stage() begin() T.answer("show") T.wait(3200)
  T.ok("there after three seconds", tostring(T.task("first-week")):find("Eat or drink something", 1, true) ~= nil, tostring(T.task("first-week")))
  T.wait(2500) T.ok("and still", T.task("first-week") ~= nil)
  w.free = false T.wait(2300) T.ok("gone while you are busy", T.task("first-week") == nil) w.free = true T.wait(1300) T.ok("back afterwards", T.task("first-week") ~= nil)
  T.press("End the week") T.wait(1200) T.ok("gone with the week", T.task("first-week") == nil)
end)
T.case("no card in a cell or beside a job", function()
  T.later(function() T.emit("custody", {on = false}) T.emit("job_on", {from = "test", id = "shift", on = false}) T.wait(60) end)
  stage() T.emit("custody", {on = true, place = "x"}) T.wait(60) begin() T.ok("held by the police: no card", T.panel() == nil)
  T.emit("custody", {on = false}) T.emit("job_on", {from = "test", id = "shift", on = true}) T.wait(1300) T.ok("a job runs: no card", T.panel() == nil)
  T.emit("job_on", {from = "test", id = "shift", on = false}) T.wait(1300) T.ok("free: the card", T.panel() ~= nil) T.answer(nil, "closed") T.wait(60)
end)
-- Stories over several parts: the others are switched on for them, and what they keep is borrowed and put back.
local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
local function with(...) for _, id in ipairs({...}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(100) end
local function lines() local r = T.get("rec", "=diary") return r and table.concat(r.lines, " | ") or "" end      -- the diary of today
T.case("story: a real part comes and goes with the week, and the diary closes it", function()
  local real = T.need("_ENV").vh.better stage() T.need("_ENV").vh.better = real with("planner") borrow("rec", "=diary", nil)
  if not real then return T.skip("a real part", "only inside Better Life") end
  local on = real.running("conversations") if on then return T.skip("a real part", "Conversations is on already") end
  T.later(function() if real.running("conversations") then real.switch("conversations", false) end end)
  begin() T.answer("skip") T.wait(1100) morning() T.ok("today: Conversations", T.panel() ~= nil and T.panel().text:find("talk to anybody", 1, true) ~= nil, T.panel() and T.panel().text) T.answer("show") T.wait(300)
  T.ok("the part really runs", real.running("conversations") == true and my().phase == "task") T.emit("talked", {what = "greet", who = "x"}) T.wait(100) T.ok("a word to somebody: done", my().phase == "night")
  morning() T.answer("never") T.wait(300) T.ok("never: it is off again", not real.running("conversations")) T.wait(1200) T.answer("end") T.wait(100) T.ok("the diary closes the week", lines():find("The first week is over", 1, true) ~= nil, lines())
end)

-- ---- start from the beginning: better-life/begin.lua belongs to the test here (its own test is in better-life/test.lua)
T.case("start from the beginning", function()
  stage()
  local got, later, on = {}, {}, true
  local LIST = {{"id", "Identity card"}, {"account", "Bank account", "id"}, {"job", "First pay", "id"}, {"drive", "Driving licence", "id"}, {"roof", "A roof over your head", "account"}, {"car", "A car with papers", "drive"}}
  local B = {on = function() return on end, wanted = function() return true end, finish = function() on = false end,
    steps = function() local out = {} for _, state in ipairs({"open", "waits", "done"}) do for _, s in ipairs(LIST) do local is = got[s[1]] and "done" or s[3] and not got[s[3]] and "waits" or "open" if is == state then out[#out + 1] = {id = s[1], name = s[2], how = "How", state = is, why = is == "waits" and "First something else" or nil} end end end return out end,
    done = function(id) got[id] = true return true end, next = function(day) if later[day] then return end later[day] = true if got.id then return {id = "friends", name = "Friends", about = "People."} end end}
  B.open = function(part) local need = ({economy = "account", licence = "id", home = "account"})[part] if need and not got[need] then return false, "First you need it" end return true end
  B.waits = function(part) return not B.open(part) end
  local vh = T.need("_ENV").vh
  vh.better.begin = B
  T.set("W", load(vh.read_file("start.lua"), "=start")()(vh, S, "first-week", T.need("log"))) T.mark() T.need("build")() T.wait(1600)
  T.ok("the page shows the steps", T.says("Identity card") == "now" and T.says("Bank account") == "First something else", T.says("Bank account"))
  T.ok("a matter at the town hall", T.sent("office_case") >= 1)
  T.wait(1200) T.ok("in the morning one note says what is next", T.told("Identity card"), T.notices()) T.mark() T.wait(2500) T.ok("and only one", T.notices() == "", T.notices())
  T.emit("job_over", {good = true}) T.wait(60) T.ok("a job counts only when it is its turn", not got.job)
  T.emit("office_do", "rubbish") T.emit("office_do", {from = "first-week", id = "idcard", act = "later"}) T.wait(60) T.ok("another answer is no card", not got.id)
  T.mark() T.emit("office_do", {from = "first-week", id = "idcard", act = "make"}) T.wait(60)
  T.ok("the card at the counter", got.id and T.sent("office_said") >= 1 and T.told("You have an identity card") and T.told("Bank account"), T.notices())
  T.emit("economy", {papers = {mine = true}}) T.wait(60) T.ok("a car before the licence does not count", not got.car)
  do local function rows(path) local p, open = T.phone("steps", path), 0 for _, i in ipairs(p) do if i.kind == "button" or i.on then open = open + 1 end end return #p, p[#p].open end
    local few, last = rows("today") T.ok("Today: two steps at most, and the way to all", few >= 1 and few <= 6 and last == "all" and rows("all") > 0, few) end
  T.press("Open an account") T.wait(60) T.ok("the account", got.account)
  T.emit("job_over", {good = true}) T.emit("licence", {kinds = {car = "valid"}}) T.emit("slept", {hours = 6, place = "street"}) T.wait(60) T.ok("pay and licence, but no roof in the street", got.job and got.drive and not got.roof)
  T.emit("slept", {hours = 6, place = "motel"}) T.emit("economy", {papers = {mine = true}}) T.wait(60) T.ok("a motel is a roof, and the car has papers", got.roof and got.car)
  morning() T.ok("the next day brings one new thing", T.told("New today: Friends"), T.notices())
  T.press("End the start, open everything") T.wait(1100) T.ok("ended: the page is the old one again", not on and T.says("Your week") ~= nil)
  got, later, on = {}, {}, true T.need("build")() T.press("Order the identity card by phone") T.wait(60) T.ok("ordered: not today", not got.id) w.free = false morning() T.ok("there the next morning, also while you are busy", got.id == true)
  on = false T.wait(1100)
end)
