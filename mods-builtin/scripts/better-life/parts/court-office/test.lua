-- Test of Court office (docs/mod-tests.md): claims from the letter to the money, at the courthouse and on the phone, yours and against you,
-- the cases that arise by themselves, two characters, a load, and sixty days in fast motion. Clock, place, dice and purse are the test's own.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local M, S, L = T.need("M"), T.need("S"), T.need("L")
local store = T.need("_ENV").vh.store               -- of this part, not of the bundle
local w
local function my() return T.need("my") end
local function tick() T.wait(1050) end
local function page() T.till(2000, function() return not T.get("dirty") end) end      -- the rows are written anew a moment after a change
local function press(row) page() T.press(row) end
local function world(o)
  o = o or {}
  w = {day = 40, hour = 10, who = 77, at = {x = 5000, y = 5000, z = 5}, stars = 0, dice = nil, talks = {}, speed = 0, car = nil, running = o.running or {}}
  T.fake("CLOCK::GET_CLOCK_YEAR", 2030) T.fake("CLOCK::GET_CLOCK_MONTH", function() return (w.day - 1) // 28 % 12 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return (w.day - 1) % 28 + 1 end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = w.at.x, y = w.at.y, z = w.at.z} end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fakeVh("mission", function() return w.mission or false end)
  T.fakeVh("model_key", function() return w.who end) T.fakeVh("model_name", function(k) return k == 77 and "Lucia" or k == 78 and "Jason" or "a_m_y_someone" end)
  T.fakeVh("better", {running = function(id) return w.running[id] == true end})
  T.fakeVh("talk", function(p) if w.shut then return nil end w.talks[#w.talks + 1] = p return 900 + #w.talks end)
  T.fakeVh("spawn_ped", function() w.made = (w.made or 0) + 1 return nil end)
  for _, from in ipairs({"_ENV", "=claims"}) do                -- the dice of both files
    local env = from == "_ENV" and T.need("_ENV") or T.need("_ENV", from)
    local real = env.math
    env.math = setmetatable({random = function(a, b) local v = w.dice if v then return b and math.max(a, math.min(b, v)) or math.max(1, math.min(a, v)) end if b then return real.random(a, b) end return real.random(a) end}, {__index = real})
    T.later(function() env.math = real end)
  end
  T.toggle("Claims that arise by themselves", true) T.toggle("They wait at the courthouse", false)
  local kept = {} for _, k in ipairs({"who_lucia", "who_jason", "who_you"}) do kept[k] = store.get(k, nil) store.delete(k) end
  T.later(function() for k in pairs({who_lucia = 1, who_jason = 1, who_you = 1}) do if kept[k] ~= nil then store.set(k, kept[k]) else store.delete(k) end end T.set("whose", nil) T.set("econAt", -1e9) M.busy = nil end)
  T.set("econAt", -1e9) T.set("whose", nil) T.set("seenDay", nil) T.set("dent", nil) T.set("theirs", -1e9)
  T.purse(o.cash or 2000, o.bank or 5000)
  T.need("turn")()
  tick()
  T.mark()
end
local function day(k) for _ = 1, k or 1 do w.day = w.day + 1 tick() end end
local function claim(o)
  local v = {from = "t", id = "a", against = "Marta Ruiz", about = "a borrowed ladder came back broken", sum = 200, proof = 40, kind = "neighbour", at = {x = 100, y = 0, z = 5}}
  for k, x in pairs(o or {}) do v[k] = x end
  if v.by then v.against = "you" end
  T.emit("claim_open", v) T.wait(100) page()
  return M.find(v.from .. "|" .. v.id)
end
local function courthouse() local p = T.need("places")[1] w.at = {x = p.x + 10, y = p.y, z = p.z} end
local function reply(...)                          -- the answers of a hearing, one after the other
  for _, id in ipairs({...}) do
    local p = w.talks[#w.talks]
    if not p then return false end
    p.on_answer(id) T.wait(400)
  end
  return true
end
local function done() local _, v = T.sent("claim_done") return v or {} end

T.case("a claim of yours, from the letter to the money, in person", function()
  world()
  local c = claim()
  local _, letter = T.sent("letter")
  T.ok("a letter says what it is about", c ~= nil and letter ~= nil and letter.due == S.day() + 5 and #letter.answers == 3, letter and letter.text)
  press("Write down what happened") T.wait(60) T.ok("written down", c.proof == 50, c.proof)
  press("Take photos of the place") T.wait(60) T.ok("the photo needs you there", c.proof == 50 and T.told("go there"), T.notices())
  w.at = {x = 110, y = 0, z = 5} press("Take photos of the place") T.wait(60) T.ok("and there it is", c.proof == 70, c.proof)
  local before = vh.bank() + vh.cash()
  press("File it at the courthouse") T.wait(60) T.ok("not from the street", not c.filed and T.told("come to the courthouse"), T.notices())
  courthouse() press("File it at the courthouse") T.wait(60)
  T.ok("filed, for tomorrow, and it costs", c.filed and c.day == S.day() + 1 and vh.bank() + vh.cash() == before - 30, tostring(c.day))
  local _, date = T.sent("date_add") T.ok("the planner hears of it, as an appointment", date ~= nil and date.day == c.day and date.visit == true)
  press("Go in to the hearing") T.wait(60) T.ok("not today", #w.talks == 0 and T.told("it is tomorrow"), T.notices())
  day() w.dice = 1 press("Go in to the hearing") T.wait(60)
  T.ok("the judge asks", #w.talks == 1 and w.talks[1].name == "Judge Whitlock")
  reply("proof") T.ok("the other side speaks", #w.talks == 2 and w.talks[2].name == "Marta Ruiz" and #w.talks[2].options == 3)
  reply("good") T.ok("the judge offers the middle", #w.talks == 3 and w.talks[3].text:find("%$%d+") ~= nil, w.talks[3] and w.talks[3].text)
  T.mark() local cash = vh.cash() reply("decide")
  T.ok("all of it", vh.cash() == cash + 200 and done().won == true and done().sum == 200 and done().from == "t" and done().id == "a", vh.json.encode(done()))
  T.ok("nobody taxes it, and it is over", T.sent("untaxed") == 1 and #my().claims == 0 and #my().done == 1 and M.busy == nil)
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
T.case("what a second costs", function()
  world()
  local c = meter()
  c.run(10) c.told("no claim open")
  T.ok("no claim: nothing is written to the save", c.writes == 0, c.writes .. " writes in ten seconds")
  T.ok("and the usual picture asks the game nothing", c.usual == 0, c.usual .. " natives in the usual picture")
  for i = 1, 3 do claim{id = "c" .. i} end
  T.ok("three claims are open", #my().claims == 3, #my().claims)
  c.run(10) c.told("three claims that wait for their day")
  T.ok("claims that wait are written when they change, not every second", c.writes == 0, c.writes .. " writes in ten seconds")
  T.ok("and cost under 40 questions a second", c.natives / c.s <= 40, c.natives / c.s)
end)

-- Before 2026-12-26 the street could begin a scene of its own beside a hearing, the paper never heard of a decision, and what the last
-- claims brought stood in Documents only.
T.case("a hearing is a scene, a big decision is news, and the last ones have a row", function()
  world()
  T.ok("nothing settled yet", T.says("The last ones") == "none", T.says("The last ones"))
  local c = claim{sum = 1500}
  courthouse() press("File it at the courthouse") T.wait(60)
  day() w.dice = 1 T.mark() press("Go in to the hearing") T.wait(60)
  if not T.ok("the judge asks", #w.talks == 1 and M.busy == c.id) then return end
  T.wait(2200)
  local n, e = T.sent("event_running")
  T.ok("while the judge asks, the street is told to begin nothing", n >= 2 and e.id == "court-office", n)
  reply("proof") reply("good") T.mark() reply("decide")
  local k, news = T.sent("news")
  T.ok("$1,500 by a judge: a line for the paper", done().won == true and k == 1 and news.kind == "people" and news.text == "The small claims court decided a dispute: a borrowed ladder came back broken", news and news.text)
  T.mark() T.wait(2200) T.ok("and the scene is over", M.busy == nil and T.sent("event_running") == 0, T.sent("event_running"))
  page() T.ok("the row counts it", T.says("The last ones") == "1 won, 0 lost: +$1500, -$0", T.says("The last ones"))
  claim{id = "b", sum = 200} press("File it at the courthouse") T.wait(60)
  day() w.dice = 1 T.mark() press("Go in to the hearing") T.wait(60) reply("proof") reply("good") reply("decide")
  T.ok("$200: nothing for the paper", done().sum == 200 and T.sent("news") == 0, T.sent("news"))
  claim{id = "c", by = "Marta Ruiz", sum = 300} T.mark() press("Pay it") T.wait(100) page()
  T.ok("and what you paid stands beside what you got", T.says("The last ones") == "2 won, 1 lost: +$1700, -$300", T.says("The last ones"))
end)

T.case("on the phone: dearer, later, and less sure", function()
  world()
  local c = claim()
  local before = vh.cash() + vh.bank()
  T.emit("letter_answer", {from = "court-office", id = c.id, answer = "file"}) T.wait(100)
  T.ok("the answer to the letter files it", c.filed and c.day == S.day() + 2 and vh.cash() + vh.bank() == before - 45, tostring(c.day))
  day(2) w.dice = 100 press("Be heard on the phone") T.wait(60) reply("word", "bad", "decide")
  T.ok("lost: no money, and the part hears it", done().won == false and done().sum == 0 and #my().claims == 0, vh.json.encode(done()))
  c = claim{id = "b"} press("File it by phone") day(2) w.dice = 1 press("Be heard on the phone") T.wait(60) local cash = vh.cash() reply("proof", "good", "take")
  T.ok("the middle is certain, and less", done().won == true and done().sum > 40 and done().sum < 200 and vh.cash() == cash + done().sum, vh.json.encode(done()))
end)
T.case("a demand, an expert, somebody who speaks for you, and letting it be", function()
  world()
  local c = claim()
  w.dice = 100 press("Ask an expert") press("Send somebody for the photos") T.wait(60) T.ok("they come tomorrow", c.proof == 40 and #c.coming == 2)
  press("Ask an expert") T.wait(60) T.ok("not twice", #c.coming == 2 and T.told("on its way"), T.notices())
  day() T.ok("and are there", c.proof == 77 and c.got.expert == true and c.got.photo == true, c.proof)
  press("Ask somebody who knows you") T.wait(100) local _, ask = T.sent("vouch_ask")
  T.emit("vouch", {id = ask.id, list = {{name = "Ben", from = "friends", trust = 30}, {name = "Ana", from = "friends", trust = 80}}}) T.wait(1000)
  T.ok("the one who trusts you", c.got.witness == true and c.proof == 89 and T.told("Ana speaks for you"), T.notices())
  press("Send a registered demand") T.wait(60) T.ok("the demand", c.demand == S.day() + 1)
  day() T.ok("they do not answer", c.demand == nil and #my().claims == 1 and T.told("does not answer"), T.notices())
  press("Let it be") T.wait(60) T.ok("let be", #my().claims == 0 and done().won == false)
  c = claim{id = "b"} press("Ask somebody who knows you") T.wait(1100) T.ok("nobody speaks for you", not c.got.witness and T.told("nobody you know"), T.notices())
  w.dice = 1 local cash = vh.cash() press("Send a registered demand") day() T.ok("some pay when they see the stamp", #my().claims == 0 and vh.cash() == cash - 12 + 200, vh.cash() - cash)
end)
T.case("a claim against you: pay, half, court, or nothing", function()
  world()
  local before = vh.cash() + vh.bank()
  local c = claim{by = "Joe Pratt"} local _, letter = T.sent("letter")
  T.ok("a registered letter with three days", not c.mine and letter.registered == true and letter.due == S.day() + 3)
  T.emit("letter_answer", {from = "court-office", id = c.id, answer = "pay"}) T.wait(100) T.ok("paid", vh.cash() + vh.bank() == before - 200 and done().won == false and done().sum == 200)
  claim{by = "Joe Pratt", id = "b"} w.dice = 1 press("Offer half") T.wait(60) T.ok("they take half", done().sum == 100 and #my().claims == 0)
  c = claim{by = "Joe Pratt", id = "c"} w.dice = 100 press("Offer half") T.wait(60) T.ok("they want all of it", #my().claims == 1 and c.offered == true)
  T.emit("letter_answer", {from = "court-office", id = c.id, answer = "court"}) T.wait(100) T.ok("the court costs you nothing", c.filed and vh.cash() + vh.bank() == before - 300)
  press("Write down what happened") T.wait(60) T.ok("your own proof", c.counter == 10)
  day(2) w.dice = 1 courthouse() press("Go in to the hearing") T.wait(60) reply("more", "good", "decide") T.ok("you owe nothing", done().won == true and done().sum == 0 and vh.cash() + vh.bank() == before - 300)
  claim{by = "Joe Pratt", id = "d"} day(4) T.ok("without a word from you: decided without you", #my().claims == 0 and done().won == false and done().sum == 200)
  claim{by = "Joe Pratt", id = "e", proof = 10} day(4) T.ok("they had nothing to show", done().won == true and done().sum == 0)
end)
T.case("what you cannot pay goes in four parts", function()
  world{cash = 90, bank = 0}
  claim{by = "Joe Pratt"} day(4)
  local d = my().debts[1]
  T.ok("four parts", d ~= nil and d.sum == 200 and d.part == 50 and vh.cash() == 90)
  day() T.ok("the first", d.sum == 150 and vh.cash() == 40)
  day() T.ok("no money: tomorrow again", d.sum == 150 and d.missed == 1)
  T.purse(500, 0) T.emit("doc_do", {from = "court-office", id = "claims", act = "rest1"}) T.wait(60) T.ok("all of the rest", #my().debts == 0 and vh.cash() == 350, vh.cash())
  T.set("econAt", vh.ticks()) claim{by = "Joe Pratt", id = "b"} press("Pay it") T.wait(60) T.ok("with Economy it is a bill", select(2, T.sent("bill")) ~= nil and select(2, T.sent("bill")).amount == 200 and vh.cash() == 350)
end)
T.case("the counters of City services", function()
  world()
  local c = claim() T.mark()
  local at, count = {}, 0      -- by their ids: the mod may tell the same two again on its own in the meantime
  local ear = vh.on("office_case", function(_, v) if v.from == "court-office" and not at[v.id] then at[v.id], count = v.office, count + 1 end end)
  T.emit("office_ask", {}) T.till(3000, function() return count >= 2 end) T.wait(100) vh.off(ear)
  T.ok("one matter at court, one at the post", count == 2 and at[c.id] == "court" and at["post|" .. c.id] == "post", count .. " matters")
  T.emit("office_do", {from = "court-office", id = "post|" .. c.id, act = "demand"}) T.wait(100) local _, said = T.sent("office_said") T.ok("the demand", c.demand ~= nil and said.ok == true, said.text)
  T.emit("office_do", {from = "court-office", id = c.id, act = "file"}) T.wait(100) _, said = T.sent("office_said") T.ok("filed at the counter, for tomorrow", c.filed and c.day == S.day() + 1 and said.ok == true, said.text)
  w.dice = 100 day() courthouse() T.emit("office_do", {from = "court-office", id = c.id, act = "hear"}) T.till(4000, function() return #w.talks > 0 end) T.ok("and in to the judge", #w.talks == 1)
  w.talks[1].on_answer(nil) T.wait(60) T.ok("walking out: the judge waits", M.busy == nil and #my().claims == 1 and T.told("waits until four"), T.notices())
  w.hour = 16 tick() T.ok("after four it is off", #my().claims == 0 and done().won == false)
  T.emit("office_do", {from = "court-office", id = "gone", act = "file"}) T.wait(100) _, said = T.sent("office_said") T.ok("a matter that is gone", said.ok == false)
end)
T.case("settled at the door", function()
  world() local c = claim() press("File it by phone") day(2) courthouse()
  T.need("atDoor")(c) T.ok("they offer", #w.talks == 1 and w.talks[1].text:find("$120", 1, true) ~= nil, w.talks[1] and w.talks[1].text)
  local cash = vh.cash() w.talks[1].on_answer("take") T.wait(60) T.ok("taken", vh.cash() == cash + 120 and done().won == true)
end)
T.case("cases that arise by themselves", function()
  world() w.dice = 1
  T.emit("job_over", {from = "work", good = true, pay = 200, title = "Shift"}) T.wait(100) T.ok("a wage kept back", #my().claims == 1 and my().claims[1].kind == "wage", my().claims[1] and my().claims[1].about)
  T.emit("job_change", {who = "lucia", id = "work", what = "sacked"}) T.wait(100) T.ok("one in four days", #my().claims == 1)
  my().claims, my().next = {}, 0 T.emit("job_change", {who = "lucia", id = "work", what = "sacked"}) T.wait(100) T.ok("the last wage", #my().claims == 1 and my().claims[1].about:find("last wage") ~= nil)
  my().claims, my().next = {}, 0 T.emit("bill", {from = "Car care", what = "engine", amount = 300, kind = "car"}) T.wait(100) T.ok("a repair: not yet", #my().claims == 0 and #my().later == 1)
  day(2) T.ok("two days later it did not hold", #my().claims == 1 and my().claims[1].kind == "repair" and my().claims[1].sum == 300)
  my().claims, my().next = {}, 0 T.emit("offence", {what = "hitting another vehicle"}) T.wait(100) T.ok("a dent you made", #my().claims == 1 and not my().claims[1].mine)
  my().claims, my().next = {}, 0 T.set("theirs", -1e9) T.emit("car_life", {key = "k", crashes = 1}) T.wait(60) T.emit("car_life", {key = "k", crashes = 2}) T.till(5000, function() return #my().claims > 0 end)
  T.ok("a dent somebody else made", #my().claims == 1 and my().claims[1].mine and my().claims[1].about:find("while it stood") ~= nil)
  my().claims, my().next = {}, 0 w.speed, w.car = 20, ME tick() T.emit("car_life", {key = "k", crashes = 3}) T.wait(60) T.ok("not while you drove", T.get("dent") == nil)
  T.toggle("Claims that arise by themselves", false) T.emit("job_change", {who = "lucia", id = "work", what = "left"}) T.wait(100) T.ok("switched off: none", #my().claims == 0)
end)
T.case("Record and court keeps what is its own", function()
  world{running = {court = true}} w.dice = 1
  T.emit("job_over", {from = "work", good = true, pay = 200}) T.emit("offence", {what = "hitting another vehicle"}) T.emit("claim", {from = "x", id = "1", who = "Al", what = "a debt", sum = 50, mine = true}) T.wait(100) T.ok("none of them twice", #my().claims == 0)
  w.running = {} T.emit("claim", {from = "x", id = "1", who = "Al", what = "a debt", sum = 50, mine = true, proof = 1}) T.wait(100) T.ok("alone it takes the older event, too", #my().claims == 1 and my().claims[1].proof == 55)
end)
T.case("not now, too many, and nonsense", function()
  world() w.mission = true claim() T.ok("a mission: it waits", #my().claims == 0 and #my().wait == 1)
  w.mission = false tick() T.ok("and comes when it is quiet", #my().claims == 1 and #my().wait == 0)
  for i = 1, 4 do claim{id = "x" .. i} end T.ok("four at a time, the others hear why", #my().claims == 4 and done().won == false and done().why == "the court office is full", done().why)
  for _, v in ipairs({5, "x", {}, {from = "t"}, {from = "t", id = "z", sum = "much", about = {}}}) do T.emit("claim_open", v) T.emit("claim", v) T.emit("office_do", v) T.emit("letter_answer", v) T.emit("car_life", v) T.emit("job_change", v) T.emit("vouch", v) end T.wait(100)
  T.ok("nonsense changes nothing", #my().claims == 4)
end)
T.case("two characters, and a load", function()
  world() claim() press("File it by phone") T.wait(60)
  w.who = 78 tick() T.ok("Jason has none of it", T.need("whose") == "jason" and #my().claims == 0)
  claim{id = "j"} w.who = 77 tick() local c = my().claims[1] T.ok("Lucia's is still there, with its day", #my().claims == 1 and c.theirs == "a" and c.filed and c.day == S.day() + 2)
  T.emit("save_loaded", {}) T.wait(100) c = my().claims[1] T.ok("after a load, too", c ~= nil and c.theirs == "a" and c.filed)
  w.day = 30 T.emit("player_spawned", {}) tick() tick() T.ok("an older save: nothing lies further ahead than it can", my().claims[1].day <= S.day() + 14)
  store.set("who_lucia", {claims = {5, {id = "x"}, {id = "y", about = "ok", sum = 5, proof = 5, due = 5, filed = true}}, done = "x", debts = {{}}, next = "soon"}) T.set("whose", nil) T.need("turn")() T.ok("a broken store opens empty", #my().claims == 0 and #my().debts == 0 and my().next == 0)
end)
T.case("ends that lost something: the other one's days, a mission on the day, money nobody takes, a load before the judge", function()
  world() claim() press("File it by phone") T.wait(60) claim{by = "Joe Pratt", id = "b"} T.mark()
  w.who = 78 tick() day(6)
  T.ok("six days of Jason: nothing of hers was decided", (T.sent("claim_done")) == 0 and #my().claims == 0, (T.sent("claim_done")) .. " ended")
  w.who = 77 tick()
  local c, d = M.find("t|a"), M.find("t|b")
  T.ok("her days waited: the hearing is in two days, the answer in three", c ~= nil and d ~= nil and c.day == S.day() + 2 and d.due == S.day() + 3 and (T.sent("claim_done")) == 0, c and d and (c.day - S.day()) .. " and " .. (d.due - S.day()) or "gone")
  if not c or not d then return end
  M.over(d, true, 0, "the test ends it") T.mark()
  day(2) w.hour = 12 w.mission = true tick() w.mission = false tick() w.hour = 17 tick()
  T.ok("a mission at noon, free again at one: you had the time, it is off", M.find("t|a") == nil and done().won == false and not T.told("put off"), T.notices())
  w.hour = 10 c = claim{id = "c"} press("File it by phone") T.wait(60) day(2) T.mark()
  w.hour = 14 w.mission = true tick() w.hour = 17 tick() w.mission = false tick()
  c = M.find("t|c")
  T.ok("a mission over the last hours of the court: put off to tomorrow, not lost", c ~= nil and c.day == S.day() + 1 and T.told("put off") and T.told("It is tomorrow") and (T.sent("claim_done")) == 0, T.notices())
  w.hour = 9 day() w.hour = 15 T.emit("custody", {on = true}) tick() w.hour = 17 tick() T.emit("custody", {on = false}) T.wait(60)
  c = M.find("t|c")
  T.ok("held in a cell on the new day: put off again, and it says why", c ~= nil and c.day == S.day() + 1 and T.told("you were held"), T.notices())
  w.hour = 9 day() w.hour = 17 tick()
  T.ok("free all day and not there: now it is off", M.find("t|c") == nil and done().won == false, done().why)
  local shut, got = true, 0
  T.fakeVh("cash_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  T.fakeVh("bank_add", function(sum) if shut then return false, "save protection" end got = got + sum return true end)
  w.hour = 10 claim{id = "e"} w.dice = 1 press("Send a registered demand") T.mark() day()
  T.ok("they pay, and nobody takes the money: it is owed, and it says so", #my().claims == 0 and got == 0 and my().owed ~= nil and #my().owed == 1 and my().owed[1].sum == 200 and T.told("as soon as it can") and (T.sent("untaxed")) == 0, T.notices())
  T.emit("save_loaded", {}) T.wait(100) T.ok("a load keeps it", my().owed ~= nil and my().owed[1].sum == 200)
  shut = false T.set("owedAt", -1e9) tick()
  T.ok("as soon as it is taken: handed over, once", got == 200 and my().owed == nil and (T.sent("untaxed")) == 1, "$" .. got)
  T.set("owedAt", -1e9) tick() T.ok("and not again", got == 200, "$" .. got)
  w.dice = nil claim{id = "f"} press("File it by phone") T.wait(60) day(2) press("Be heard on the phone") T.wait(60)
  local closed = {} T.fakeVh("note_close", function(id) closed[#closed + 1] = id end)
  local open = #w.talks
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("a load before the judge: the question goes with it, the claim stays for the day", open > 0 and closed[1] == 900 + open and M.busy == nil and M.find("t|f") ~= nil, tostring(closed[1]))
end)
T.case("sixty days in fast motion", function()
  world{cash = 20000, bank = 100000}
  local opened, over, most, visits, clash = 0, 0, 0, {}, false
  vh.on("claim_done", function() over = over + 1 end)
  for d = 1, 60 do
    w.day = w.day + 1 T.set("whose", d % 20 == 0 and nil or T.need("whose"))
    if d % 3 == 0 and #my().claims < 4 then opened = opened + 1 T.emit("claim_open", {from = "t", id = "d" .. d, against = d % 2 == 0 and "Al" or "you", by = d % 2 == 1 and "Al" or nil, about = "something", sum = 50 + d, proof = d % 90, kind = "other"}) end
    if d % 7 == 0 then T.emit("job_change", {id = "work", what = "sacked"}) end
    if d % 25 == 0 then T.emit("save_loaded", {}) end
    T.wait(1050)
    for _, c in ipairs(my().claims) do
      if not c.filed and d % 4 ~= 0 then M.file(c, true) elseif c.filed and c.day == S.day() and d % 5 ~= 0 and M.hear(c, true) then reply("word", "same", "decide") end
    end
    most, visits = math.max(most, #my().claims), {}
    for _, c in ipairs(my().claims) do if c.filed then clash = clash or visits[c.day] == true visits[c.day] = true end end
  end
  T.ok("claims came and ended", opened >= 12 and over >= opened - 4, opened .. " opened, " .. over .. " over") T.ok("never more than four", most <= 4, most) T.ok("never two hearings on one day", not clash)
  T.ok("nothing lies about", #my().done <= 8 and #my().wait == 0 and M.busy == nil, #my().done)
end)
T.case("the page, the paper and the way", function()
  world() claim() claim{by = "Joe", id = "b"} tick() T.mark() T.emit("docs_ask", {}) T.wait(100)
  local _, d = T.sent("docs") T.ok("the paper", d.list[1].name == "Small claims" and #d.list[1].items > 12 and d.list[1].sub == "2 claims", d.list[1].sub)
  T.emit("doc_do", {from = "court-office", id = "claims", act = "way:t|a"}) T.wait(60) T.ok("the way", T.sent("guide_to") == 1)
  T.emit("doc_do", {from = "court-office", id = "claims", act = "half:nobody"}) T.wait(60) T.ok("a claim that is gone", #my().claims == 2)
  local _, line = nil, nil my().claims[1].filed, my().claims[1].day = true, S.day() T.mark() T.emit("day_ask", {}) T.wait(60) T.ok("a line for the day", T.sent("day_line") == 1)
end)
T.case("Economy says that life costs more: the row says what will be taken", function()
  world() claim() T.wait(1300) local price, at
  for _, p in ipairs(M.PROOF) do if p.price and not at then price, at = p.price, p.text end end
  T.emit("economy", {cost = 1.5, pay = 1}) T.wait(1300)
  local row = T.row(at) T.ok("the new price", row and row.label:find("($" .. math.floor(price * 1.5 + 0.5) .. ")", 1, true) ~= nil, row and row.label)
  T.emit("economy", {cost = 1, pay = 1}) T.wait(1300)
end)
T.case("the money is there and the booking is refused: the true reason", function()
  world() local c = claim() courthouse()
  T.fakeVh("cash_take", function() return false, "save protection" end) T.fakeVh("bank_take", function() return false, "save protection" end)
  T.mark() press("File it at the courthouse") T.wait(60)
  T.ok("not filed, and it does not say that you are poor", not c.filed and T.told("it was not paid: save protection") and not T.told("you do not have"), T.notices())
  T.mark() press("Send a registered demand") T.wait(60) T.ok("the registered letter", c.demand == nil and T.told("it was not paid: save protection"), T.notices())
  my().debts[1] = {what = "a window", who = "x", sum = 80, part = 20, day = S.day() + 3}
  T.mark() T.emit("doc_do", {from = "court-office", id = "claims", act = "rest1"}) T.wait(60) T.ok("the rest of a debt", my().debts[1].sum == 80 and T.told("it was not paid: save protection"), T.notices())
end)
