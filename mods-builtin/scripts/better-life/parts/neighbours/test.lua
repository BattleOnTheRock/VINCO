-- Test of Neighbours (docs/mod-tests.md): who lives there, everything that can happen between you and them with each of its answers, the
-- party, who speaks for you, the way to court, two characters, a load, and sixty days in fast motion. Homes, clock, dice and purse are the test's own.
local F, M, S = T.need("F"), T.need("M"), T.need("S")
local store = T.need("_ENV").vh.store               -- of this part, not of the bundle
local HOME = {k = "t1", name = "Test house", x = 5000.0, y = 5000.0, z = 5.0, area = "Ocean Beach", people = {{name = "Rosa Boone", mood = 50, her = true}, {name = "Earl Kemp", mood = 50}}}
local w
local function my() return T.need("my") end
local function tick() T.wait(1050) end
local function world(o)
  o = o or {}
  w = {day = 40, hour = 12, who = 77, at = {x = 0, y = 0, z = 5}, stars = 0, dice = nil, talks = {}, running = o.running or {}, made = 0}
  T.fake("CLOCK::GET_CLOCK_YEAR", 2030) T.fake("CLOCK::GET_CLOCK_MONTH", function() return (w.day - 1) // 28 % 12 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return (w.day - 1) % 28 + 1 end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = w.at.x, y = w.at.y, z = w.at.z} end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("PED::IS_PED_SHOOTING", function() return w.shoots == true end)
  T.fakeVh("mission", function() return w.mission or false end)
  T.fakeVh("model_key", function() return w.who end) T.fakeVh("model_name", function(k) return k == 77 and "Lucia" or k == 78 and "Jason" or "a_m_y_someone" end)
  T.fakeVh("better", {running = function(id) return w.running[id] == true end})
  T.fakeVh("talk", function(p) if w.shut then return nil end w.talks[#w.talks + 1] = p return 900 + #w.talks end)
  T.fakeVh("spawn_ped", function() w.made = w.made + 1 return nil end)
  for _, from in ipairs({"_ENV", "=matters"}) do               -- the dice of both files
    local env = from == "_ENV" and T.need("_ENV") or T.need("_ENV", from)
    local real = env.math
    env.math = setmetatable({random = function(a, b) local v = w.dice if v then return b and math.max(a, math.min(b, v)) or math.max(1, math.min(a, v)) end if b then return real.random(a, b) end return real.random(a) end}, {__index = real})
    T.later(function() env.math = real end)
  end
  T.toggle("Things that happen", o.matters or false) T.toggle("Neighbours come out", false) T.toggle("Street parties", o.party or false) T.toggle("They speak for you, or against you", true)
  local kept = {} for _, k in ipairs({"who_lucia", "who_jason", "who_you", "who", "who_taken", "looks"}) do kept[k] = store.get(k, nil) store.delete(k) end
  T.later(function() for _, k in ipairs({"who_lucia", "who_jason", "who_you", "who", "who_taken", "looks"}) do if kept[k] ~= nil then store.set(k, kept[k]) else store.delete(k) end end T.set("whose", nil) T.set("rule", nil) T.set("party", nil) F.heard({}) end)
  T.set("whose", nil) T.set("seenDay", nil) T.set("rule", nil) T.set("party", nil) T.set("shots", -1e9)
  T.purse(o.cash or 2000, o.bank or 5000)
  T.need("turn")()
  if o.home ~= false then T.emit("home_folk", {from = "home", list = {HOME}}) end
  tick() T.mark()
end
local function own(i) local k = 0 for _, p in ipairs(F.at("t1")) do if not p.theirs then k = k + 1 if k == (i or 1) then return p end end end end
local function answer(m, id) T.emit("letter_answer", {from = "neighbours", id = m.id, answer = id}) T.wait(80) end
local function set(p, v) F.of(p).trust = v end
local function cash() local a, b = T.purse() return a + b end
local function day(k) for _ = 1, k or 1 do w.day = w.day + 1 tick() end end

T.case("who lives there", function()
  world()
  local list, names = F.at("t1"), {}
  for _, p in ipairs(list) do names[p.name] = true end local c = 0 for _ in pairs(names) do c = c + 1 end
  T.ok("four to six, each with a name and a temper", #list >= 4 and #list <= 6 and c == #list and list[1].name == "Rosa Boone" and list[1].theirs and list[3].temper ~= nil, #list)
  for i = 1, 40 do F.heard({{k = "h" .. i, x = 1, y = 1, people = i % 2 == 0 and HOME.people or nil}}) local l, seen = F.at("h" .. i), {} for _, p in ipairs(l) do if seen[p.name] then T.fail("two with one name", p.name) end seen[p.name] = true end if #l < 4 or #l > 6 then T.fail("the number of people", #l) end end
  F.heard({HOME}) T.ok("always the same", F.at("t1")[3].name == list[3].name)
  local p = own() local t = F.trust(p) F.change(p, 10, "a test") T.ok("trust and memory", F.trust(p) > t and F.of(p).log[1].text == "a test")
  T.mark() F.change(list[1], -10, "a test") T.wait(60) local _, v = T.sent("home_mood") T.ok("Home and sleep hears of its two", v ~= nil and v.k == "t1" and v.i == 1 and v.by < 0, vh.json.encode(v))
end)
T.case("without a home", function()
  world{home = false} tick()
  T.ok("the page says what to do", not T.need("has")() and T.panel() == nil) T.mark() T.emit("docs_ask", {}) T.wait(80) local _, d = T.sent("docs") T.ok("the paper, too", d.list[1].sub == "No home yet" and d.list[1].items[1].text:find("Buy one", 1, true) ~= nil)
  T.press("Try it: something happens") T.ok("nothing happens", #my().matters == 0 and T.told("need a home first"), T.notices())
  T.mark() T.emit("vouch_ask", {id = "x"}) T.wait(100) T.ok("nobody speaks for you", T.sent("vouch") == 0)
end)
T.case("each thing, with each of its answers", function()
  world{cash = 9000}
  for _, e in ipairs({{"noise", "sorry", 1}, {"noise", "cake", 1}, {"noise", "rude", -1}, {"loud", "fine", 1}, {"loud", "police", -1}, {"car", "wait", 1}, {"car", "now", -1}, {"car", "tow", -1}, {"parcel", "step", 0}, {"theirs", "fetch", 1}, {"theirs", "keep", -1},
      {"lend", "no", -1}, {"tool", "fine", 1}, {"plants", "no", -1}, {"plants", "boy", 1}, {"fight", "you", 1}, {"fight", "them", -1}, {"quarrel", "mediator", 1}, {"quarrel", "court", -1}}) do
    local p = own() set(p, 50) my().quiet = {} w.dice = 1 T.mark()
    local m = M.open(e[1], p, {sum = 100, other = own(2).name}) T.wait(60)
    local _, letter = T.sent("letter")
    if not m or not letter or #letter.answers == 0 or not letter.due then T.fail(e[1] .. ": a letter with answers", vh.json.encode(letter)) end
    answer(m, e[2]) local by = F.trust(p) - 50
    T.ok(e[1] .. ": " .. e[2], #my().matters == 0 and (e[3] == 0 and by == 0 or e[3] * by > 0), "trust " .. by .. ", " .. #my().matters .. " open")
  end
end)
T.case("and what comes when nobody answers", function()
  world()
  for what in pairs(M.ALL) do
    local p = own() set(p, 50) my().quiet = {} w.dice = 100 local m = M.open(what, p, {sum = 100, other = own(2).name}) m.due = S.day() - 1 tick()
    T.ok(what .. ": it ends by itself", #my().matters == 0, #my().matters)
  end
end)
T.case("at home: parcels and tomatoes", function()
  world() local p = own() set(p, 50) w.dice = 50 local m = M.open("parcel", p)
  T.emit("doc_do", {from = "neighbours", id = "street", act = "m:come:" .. m.id}) T.wait(60) T.ok("not from far away", #my().matters == 1 and T.told("be at home"), T.notices())
  w.at = {x = 5010, y = 5000, z = 5} local was = cash() T.emit("doc_do", {from = "neighbours", id = "street", act = "m:come:" .. m.id}) T.wait(60) T.ok("at home it is handed over", #my().matters == 0 and cash() > was)
  w.at = {x = 0, y = 0, z = 5} m = M.open("plants", p) answer(m, "yes") tick() T.ok("promised", m.said and #my().matters == 1) w.at = {x = 5010, y = 5000, z = 5} local t = F.trust(p) tick() T.ok("watered", #my().matters == 0 and F.trust(p) > t)
end)
T.case("money that comes back, and money that does not", function()
  world() local p = own() set(p, 50) local was = cash()
  local m = M.open("lend", p, {sum = 100}) answer(m, "yes") T.ok("lent", cash() == was - 100 and m.lent and m.due == S.day() + 4)
  w.dice = 1 day(5) T.ok("and back", cash() == was and #my().matters == 0, cash() - was)
  set(p, 50) m = M.open("lend", p, {sum = 100}) answer(m, "yes") w.dice = 100 T.mark() day(5) local _, l = T.sent("letter") T.ok("not back: a letter asks what you do", m.owes == true and l.subject == "About the $100", l.subject)
  answer(m, "time") T.ok("two more days", not m.owes and #my().matters == 1) day(3) T.ok("still nothing", m.owes == true)
  answer(m, "remind") T.ok("they have nothing", #my().matters == 1 and T.told("has nothing"), T.notices())
  w.running = {["court-office"] = true} T.mark() answer(m, "court") local _, c = T.sent("claim_open") T.ok("small claims", c ~= nil and c.against == p.name and c.sum == 100 and #my().matters == 0, vh.json.encode(c))
  local t = F.trust(p) T.emit("claim_done", {from = "neighbours", id = c.id, won = true, sum = 100, why = "the court gave you all of it"}) T.wait(60) T.ok("they remember how it ended", F.trust(p) < t and next(my().claims) == nil)
  w.running = {} was = cash() m = M.open("tool", p, {sum = 80}) answer(m, "court") T.ok("no court: half of it over the fence", cash() == was + 40 and #my().matters == 0)
end)
T.case("a quarrel", function()
  world{running = {["court-office"] = true}} local p = own() set(p, 10) F.of(p).log = {{day = 1, text = "x", by = -9}, {day = 1, text = "y", by = -9}}
  for i = 2, 4 do if own(i) then set(own(i), 50) end end
  local m = M.new("t1") T.ok("the angriest one writes", m ~= nil and m.what == "quarrel" and m.name == p.name, m and m.what)
  T.mark() m.due = S.day() - 1 tick() local _, c = T.sent("claim_open") T.ok("no answer: they sue you", c ~= nil and c.by == p.name and c.against == "you" and c.proof == 61, vh.json.encode(c))
  T.emit("claim_done", {from = "neighbours", id = c.id, won = false, sum = 90, why = "you met in the middle"}) T.wait(60)
  set(p, 10) m = M.new("t1") T.ok("not the same one at once", m == nil or m.what ~= "quarrel") if m then M.act(m, M.options(m)[1].id) end my().matters, my().quiet = {}, {}
  w.dice = 100 m = M.new("t1") if m and m.what == "quarrel" then w.dice = 1 M.act(m, "sorry", true) end T.ok("sorry, to their face", F.trust(p) >= 25 and #my().matters == 0, F.trust(p))
end)
T.case("a car in the middle of the street", function()
  world{matters = true} my().matters = {} T.set("parkedAt", -1e9) local env = T.need("_ENV") local real, road = env.vh.after, 1 T.fakeVh("after", function(ms, fn) return real(ms == 45000 and 20 or ms, fn) end)
  local me = vh.native("PLAYER::PLAYER_PED_ID") T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", me) T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fakeVh("road_near", function(p) return {x = p.x + road, y = p.y, z = p.z}, 0 end)
  local far = T.need("S").far T.need("S").far = function(a, b) return a.car and 30 or far(a, b) end T.later(function() T.need("S").far = far end) local pos = T.need("S").pos local calls = 0 T.need("S").pos = function(e) local p = pos(e) calls = calls + 1 p.car = true return p end T.later(function() T.need("S").pos = pos end)
  T.set("F", F) local near = F.near F.near = function() return "t1", 20 end T.later(function() F.near = near end)
  T.need("S").far = function(a, b) if a.car then return 30 end return math.abs(a.x - b.x) end road = 9 T.mark() T.emit("left_vehicle", {}) T.wait(120) T.ok("at the kerb: nobody says a word", not T.told("middle of the street"), T.notices())
  road = 1 T.emit("left_vehicle", {}) T.wait(120) T.ok("in the road: somebody does", T.told("middle of the street"), T.notices()) T.mark() T.emit("left_vehicle", {}) T.wait(120) T.ok("not every time", not T.told("middle of the street"), T.notices())
end)
T.case("noise that they notice, and a rule of the town", function()
  world() w.at = {x = 5010, y = 5000, z = 5} w.shoots = true tick() w.shoots = false T.ok("shots at home", #my().matters == 1 and my().matters[1].what == "noise" and my().matters[1].shots == true) my().matters = {}
  T.emit("home_party", {k = "t1", late = true}) T.wait(60) T.ok("a late party", #my().matters == 1 and my().matters[1].what == "noise") my().matters = {}
  T.emit("home_party", {k = "t1", late = false}) T.emit("home_party", {k = "nowhere", late = true}) T.wait(60) T.ok("an early one is fine", #my().matters == 0)
  T.mark() T.emit("town_rule_ask", {}) T.wait(60) T.ok("it obeys", T.sent("town_rule_obey") == 1) T.emit("town_rule", {id = "quiet", till = S.day() + 5}) T.wait(60) T.ok("quiet after midnight: nobody else is loud", T.need("H").rule("quiet"))
  local loud = 0 for _ = 1, 30 do my().matters, my().last = {}, nil for _, p in ipairs(F.at("t1")) do set(p, 50) end local m = M.new("t1") if m and m.what == "loud" then loud = loud + 1 end end T.ok("not once in thirty", loud == 0, loud) my().matters = {}
end)
T.case("who speaks for you, and who against you", function()
  world() for _, p in ipairs(F.at("t1")) do set(p, 50) end T.mark() T.emit("vouch_ask", {id = "a", n = 1}) T.wait(120) T.ok("polite is not enough", T.sent("vouch") == 0)
  set(own(1), 80) set(own(2), 20) set(F.at("t1")[1], 90) T.emit("vouch_ask", {id = "b", n = 1}) T.wait(120) local _, v = T.sent("vouch")
  T.ok("one for you, one against, the two of Home and sleep for themselves", #v.list == 2 and v.list[1].trust == 80 and v.list[1].from == "neighbours" and v.list[2].trust == 20 and v.list[2].against == true, vh.json.encode(v))
  T.toggle("They speak for you, or against you", false) T.mark() T.emit("vouch_ask", {id = "c"}) T.wait(120) T.ok("switched off", T.sent("vouch") == 0)
end)
T.case("talking, a present, and a hand for the house", function()
  world() local p = own() set(p, 50) local id = "t1|" .. p.name
  T.mark() T.emit("contacts_ask", {}) T.wait(80) local _, c = T.sent("contacts") T.ok("in Contacts", #c.list == #F.at("t1") - 2 and c.list[1].acts[1].act == "chat")
  T.emit("contact_call", {from = "neighbours", id = id, act = "chat"}) T.wait(60) w.talks[1].on_answer("1") T.wait(60) T.ok("what they like to hear", F.trust(p) > 50) T.emit("contact_call", {from = "neighbours", id = id, act = "chat"}) T.wait(60) T.ok("once a day", #w.talks == 1 and T.told("talked today"))
  local was, t = cash(), F.trust(p) T.emit("contact_call", {from = "neighbours", id = id, act = "gift"}) T.wait(60) T.ok("a present", cash() == was - 25 and F.trust(p) > t) T.emit("contact_call", {from = "neighbours", id = id, act = "gift"}) T.wait(60) T.ok("not every day", cash() == was - 25)
  F.change(p, -3, "something") T.emit("contact_call", {from = "neighbours", id = id, act = "sorry"}) T.wait(60) T.ok("sorry", T.told("says that it is all right"), T.notices())
  set(p, 40) T.mark() T.emit("contact_call", {from = "neighbours", id = id, act = "watch"}) T.wait(60) T.ok("not for a stranger", T.sent("home_watch") == 0) set(p, 70) T.emit("contact_call", {from = "neighbours", id = id, act = "watch"}) T.wait(60) T.ok("for a friend", T.sent("home_watch") == 1)
  day() T.need("talkTo")(p) local n = #w.talks T.ok("at the door", w.talks[n].options[#w.talks[n].options].id == "bye") w.talks[n].on_answer("chat") T.wait(400) T.ok("and the talk goes on", #w.talks == n + 1)
  local m = M.open("car", p) T.need("talkTo")(p) T.ok("what is open comes first", w.talks[#w.talks].options[1].id == "m:wait") w.talks[#w.talks].on_answer("m:wait") T.wait(60) T.ok("and is settled there", not M.find(m.id))
end)
T.case("a street party", function()
  world{party = true} my().partyNext = S.day() T.mark() tick() local p = my().party local _, l = T.sent("letter") T.ok("a letter two days ahead", p ~= nil and p.day == S.day() + 2 and l.id == "party" and #l.answers == 3, p and p.day - S.day())
  T.emit("letter_answer", {from = "neighbours", id = "party", answer = "come"}) T.wait(60) T.ok("on the list", p.come == true) T.press("Go to the party") T.ok("not yet", T.told("in 2 days"), T.notices())
  day(2) w.hour = 18 T.press("Go to the party") T.ok("not from far away", #w.talks == 0) w.at = {x = 5010, y = 5000, z = 5} tick() local mean, was = F.mean("t1"), cash() w.dice = 1
  T.press("Go to the party") for _, id in ipairs({"food", "worst", "short"}) do local q = w.talks[#w.talks] if q then q.on_answer(id) T.wait(400) end end
  T.ok("three decisions, and everybody likes you more", #w.talks == 3 and F.mean("t1") > mean + 5 and cash() == was - 40 and my().party == nil and my().partyNext == S.day() + 14, #w.talks .. " questions, " .. F.mean("t1") - mean)
  T.slide("Days between two street parties", 28) my().party = {k = "t1", day = S.day(), come = true} T.need("endParty")(0) T.ok("the days between two parties are a setting", my().party == nil and my().partyNext == S.day() + 28, my().partyNext - S.day()) T.slide("Days between two street parties", 14)
  my().party = {k = "t1", day = S.day() + 1} was = cash() T.emit("letter_answer", {from = "neighbours", id = "party", answer = "cake"}) T.wait(60) T.ok("once more under the same name: only by the button", my().party ~= nil and cash() == was, was - cash()) T.emit("doc_do", {from = "neighbours", id = "street", act = "cake"}) T.wait(60) T.ok("a cake", my().party == nil and cash() == was - 60, was - cash())
  my().party = {k = "t1", day = S.day() - 1, come = true} mean = F.mean("t1") tick() T.ok("you said you would come", my().party == nil and F.mean("t1") < mean)
end)
T.case("a street party, broken off after the first question", function()
  world{party = true} my().party = {k = "t1", day = S.day(), come = true} w.hour = 18 w.at = {x = 5010, y = 5000, z = 5} tick()
  local was = cash() w.dice = 1
  T.press("Go to the party") w.talks[#w.talks].on_answer("food") T.wait(400) T.ok("you paid for the food", cash() == was - 40, was - cash())
  w.talks[#w.talks].on_answer(nil, "timeout") T.wait(100) T.ok("come back if you like", T.told("Come back if you like"), T.notices())
  T.press("Go to the party") for _ = 1, 3 do local q = w.talks[#w.talks] local o = q.options[1] if o.id ~= w.last then w.last = o.id q.on_answer(o.id) T.wait(400) end end
  T.ok("the food is there already: paid once", my().party == nil and cash() == was - 40, "$" .. was - cash())
end)
T.case("a mission, a sold home, nonsense", function()
  world{matters = true} my().next = S.day() w.mission = true tick() T.ok("nothing in a mission", #my().matters == 0) w.mission = false tick() T.ok("afterwards", #my().matters == 1 or my().next > S.day())
  for i = 1, 5 do M.open("car", own(i)) end T.ok("three at most", #my().matters <= 3, #my().matters)
  T.emit("home_folk", {from = "home", list = {}}) T.wait(60) tick() T.ok("the home is sold: they are gone", not T.need("has")())
  for _, v in ipairs({5, "x", {}, {list = 5}, {list = {5, {k = 5}, {k = "a"}}}, {from = "neighbours", id = "x", act = "m:x:y"}}) do for _, e in ipairs({"home_folk", "letter_answer", "claim_done", "town_rule", "town_meeting", "home_party", "contact_call", "doc_do", "vouch_ask"}) do T.emit(e, v) end end T.wait(100) T.ok("nonsense changes nothing", #F.order == 0)
end)
T.case("two characters, and a load", function()
  world() local p = own() set(p, 80) M.open("car", p) T.need("save")()
  w.who = 78 tick() T.ok("Jason is a stranger to them", F.trust(p) == p.temper.start and #my().matters == 0, F.trust(p)) w.who = 77 tick() T.ok("they still know Lucia", F.trust(p) == 80 and #my().matters == 1, F.trust(p))
  T.emit("save_loaded", {}) T.wait(100) T.ok("after a load, too", F.trust(p) == 80 and #my().matters == 1) w.day = 30 T.emit("player_spawned", {}) tick() tick() T.ok("an older save: nothing lies further ahead than it can", my().matters[1].due <= S.day() + 5)
  my().party = {k = "t1", day = S.day() + 2, come = true} T.need("save")() T.mark() w.who = 78 tick() local _, off = T.sent("date_drop")
  T.ok("Jason is played: Lucia's street party leaves the Planner", my().party == nil and type(off) == "table" and off.id == "party", vh.json.encode(off or {}))
  T.mark() w.who = 77 tick() local _, on = T.sent("date_add")
  T.ok("Lucia again: it stands there again, on its day", type(on) == "table" and on.id == "party" and on.day == my().party.day and on.visit == true and T.sent("date_drop") == 0, vh.json.encode(on or {})) my().party = nil T.need("save")()
  store.set("who_lucia", {people = 5, matters = {5, {id = "x"}}, party = "x", next = {}, claims = 7}) T.set("whose", nil) T.need("turn")() T.ok("a broken store opens", #my().matters == 0 and F.trust(p) == p.temper.start)
end)
T.case("a costume is no third person, and somebody else keeps their own", function()
  world() local p = own() set(p, 80) T.need("save")()
  w.who = 5 tick() T.ok("Lucia in a costume: they still know her", T.get("whose") == "lucia" and F.trust(p) == 80, tostring(T.get("whose")))
  T.set("who", nil, "=whose") T.set("whose", nil) T.need("turn")() T.ok("somebody else from the start: a stranger", T.get("whose") == "you" and F.trust(p) == p.temper.start, tostring(T.get("whose")))
  set(p, 33) T.need("save")() T.ok("kept under the plain key, as whose.lua does", type(store.get("who", nil)) == "table" and store.get("who_you", nil) == nil)
  w.who = 77 tick() T.ok("Lucia's are untouched by it", F.trust(p) == 80, F.trust(p))
  w.who = 78 tick() T.ok("Jason, played for the first time, takes over what was kept under the plain key, once", store.get("who_taken", nil) == "jason" and F.trust(p) == 33, tostring(store.get("who_taken", nil)))
end)
T.case("sixty days in fast motion", function()
  world{matters = true, party = true, cash = 15000, bank = 100000, running = {["court-office"] = true}}
  local parties, things, most, news = 0, 0, 0, {} vh.on("letter", function(_, v) if v.from ~= "neighbours" then return end if v.id == "party" then parties = parties + 1 else things = things + 1 news[S.day()] = (news[S.day()] or 0) + 1 end end)
  for d = 1, 60 do
    w.day = w.day + 1 if d % 25 == 0 then T.emit("save_loaded", {}) end if d % 30 == 0 then w.who = w.who == 77 and 78 or 77 end
    w.at = d % 3 == 0 and {x = 5010, y = 5000, z = 5} or {x = 0, y = 0, z = 5} T.wait(1050)
    if d % 4 ~= 0 then for _, m in ipairs({table.unpack(my().matters)}) do local o = M.options(m) if #o > 0 then M.act(m, o[d % #o + 1].id, false) end end end
    if my().party and d % 2 == 0 then T.need("H").party(d % 4 == 0 and "cake" or "come") end
    most = math.max(most, #my().matters)
    local _, c = T.sent("claim_open") if c and d % 5 == 0 then T.emit("claim_done", {from = "neighbours", id = c.id, won = true, sum = 1, why = "you met in the middle"}) end
  end
  local two = 0 for _, n in pairs(news) do if n > 2 then two = two + 1 end end
  T.ok("things happen", things >= 12, things) T.ok("and parties", parties >= 3 and parties <= 7, parties) T.ok("never more than three open", most <= 3, most) T.ok("no day full of letters", two == 0, two)
  for _, p in ipairs(F.at("t1")) do local t = F.trust(p) if t < 0 or t > 100 or #F.of(p).log > 4 then T.fail("trust and memory stay small", t) end end
end)
-- ---- the audit of 2026-12: lent money and a home that is sold, money that fits nowhere, a mission with somebody at the door
T.case("lent money, and the home is sold", function()
  world() local p = own() set(p, 50) local was = cash()
  local m = M.open("lend", p, {sum = 100}) answer(m, "yes") T.ok("lent", cash() == was - 100 and m.lent)
  local other = {k = "t2", name = "Other house", x = 9000.0, y = 9000.0, z = 5.0, area = "Ocean Beach", people = {{name = "Ida Moss", mood = 50, her = true}, {name = "Sam Roy", mood = 50}}}
  T.mark() T.emit("home_folk", {from = "home", list = {other}}) T.wait(60) tick()
  T.ok("they pay you back before you part", cash() == was and #my().matters == 0 and T.told("pays you back before you part"), "$" .. cash() - was .. "; " .. T.notices())
end)
T.case("money that fits nowhere waits for you", function()
  world() local p = own() set(p, 50) local was = cash()
  local m = M.open("lend", p, {sum = 100}) answer(m, "yes")
  T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "save protection" end)
  w.dice = 1 T.mark() day(5) T.ok("paid back, but nothing takes it: kept, and said", #my().matters == 0 and #my().dues == 1 and my().dues[1].sum == 100 and T.told("kept for you"), T.notices())
  T.need("save")() w.who = 78 tick() T.ok("not into the other one's pocket", #my().dues == 0) w.who = 77 tick() T.ok("still kept for Lucia", #my().dues == 1)
end)
T.case("you hit a neighbour, and you kill one", function()
  world() w.at = {x = 5010, y = 5000, z = 5} local S2, how, o = T.need("S"), nil, nil local real, person, alive = S2.leave, S2.person, S2.alive
  S2.leave = function(q, why, h) how = h q.over = true if q.gone then q.gone(why, q) end end S2.person = function(x) o = {ped = 1, gone = x.gone} return o end S2.alive = function() return true end
  local hit, there = false, S2.there S2.there = function() return true end local look, by, aims = T.need("look"), T.need("hitByYou"), T.get("aimedAt") T.set("aimedAt", function() return false end) T.set("look", function() return "x" end) T.set("hitByYou", function() return hit end)
  T.later(function() S2.leave, S2.person, S2.alive, S2.there = real, person, alive, there T.set("talking", nil) T.set("look", look) T.set("hitByYou", by) T.set("aimedAt", aims) end)
  local stand, p, q = T.need("stand"), own(), own(2) set(p, 50) set(q, 50) local before = #F.at("t1")
  T.set("talking", stand(p, 1, 1)) tick() T.ok("nothing happened: they stay", T.get("talking") == o and F.trust(p) == 50)
  hit = true T.mark() tick() T.ok("hit: they run, and remember it", T.get("talking") == nil and how == "flee" and F.trust(p) < 40 and F.of(p).log[1].text == "you hit them" and T.told("Stay away from me"), T.notices())
  do local id, c = "t1|" .. p.name, #w.talks T.mark() T.emit("contact_call", {from = "neighbours", id = id, act = "chat"}) T.wait(60) T.ok("no small talk with them after that", #w.talks == c and T.told("after what you did"), T.notices())
    T.need("talkTo")(p) local t = w.talks[#w.talks] T.ok("at the door they say so", t.text:find("After what you did", 1, true) ~= nil and t.options[1].id == "sorry" and #t.options == 2, t.text)
    T.mark() t.on_answer("sorry") T.wait(60) T.ok("one word is not enough", T.told("not forgotten yet"), T.notices())
    day(4) T.need("talkTo")(p) T.ok("days later there is talk again", w.talks[#w.talks].text ~= t.text and w.talks[#w.talks].options[1].id == "chat", w.talks[#w.talks].text)
    set(p, 60) hit = false local aim = true T.set("aimedAt", function() return aim end) T.set("talking", stand(p, 1, 1)) T.mark() T.wait(2200)
    T.ok("a gun in their face is an answer, too", T.get("talking") == nil and F.trust(p) < 60 and F.of(p).log[1].text == "you pointed a gun at them" and T.told("Put that away"), T.notices()) aim, hit = false, true end
  local m = M.open("lend", p, {sum = 100}) answer(m, "yes") local was = cash() set(q, 50) T.set("talking", stand(p, 1, 1)) T.mark() o.gone("dead", o)
  T.ok("killed: that name lives there no more", #F.at("t1") == before - 1 and F.find("t1", p.name) == nil and T.told(p.name .. " is dead"), T.notices())
  T.ok("the loan is gone, nobody pays you back", #my().matters == 0 and cash() == was and T.told("are gone with them"), T.notices())
  T.ok("and the others know whose doing it was", F.trust(q) < 45 and F.of(q).log[1].text == "you killed a neighbour", F.trust(q))
  hit = false local rest = F.at("t1")[1] set(rest, 50) stand(q, 1, 1) o.gone("dead", o) T.ok("not your doing: nobody blames you", F.find("t1", q.name) == nil and F.trust(rest) == 50, F.trust(rest))
  for _ = 1, 8 do local x = F.at("t1")[#F.at("t1")] F.die(x) end T.ok("somebody always lives there", #F.at("t1") >= 1, #F.at("t1"))
end)
T.case("somebody at the door when a mission begins", function()
  world() local S2, left = T.need("S"), nil local real = S2.leave S2.leave = function(q, why) left = why if q.gone then q.gone(why, q) end end T.later(function() S2.leave = real end)
  T.set("talking", {ped = 0, gone = function() T.set("talking", nil) end}) w.mission = true tick()
  T.ok("they go back in", left == "a mission began" and T.get("talking") == nil, tostring(left)) w.mission = false
  T.mark() w.stars = 1 T.press("Try it: something happens") T.ok("a no says why", T.told("not now, the police are after you"), T.notices()) w.stars = 0
end)
T.case("Economy says that life costs more: the rows are written anew with it", function()
  T.emit("economy", {cost = 1, pay = 1}) T.wait(2300) T.ok("quiet before", T.need("priced") == 1000, tostring(T.need("priced")))
  T.emit("economy", {cost = 1.5, pay = 1}) T.wait(1300)
  T.ok("the new prices", T.need("priced") == 1500, tostring(T.need("priced")))
  T.emit("economy", {cost = 1, pay = 1}) T.wait(1300)
end)
T.case("a store of before whose.lua: the third one's neighbours are taken over at the start", function()      -- the last case: the part starts anew in it
  world() local BUNDLE, was = "@better-life/main.lua", store.get("who_you", nil)
  local function restart() for _, on in ipairs({false, true}) do T.need("switchPart", BUNDLE)("neighbours", on) T.till(3000, function() return (T.need("running", BUNDLE)["neighbours"] ~= nil) == on end) T.wait(200) end end
  local s2 = T.need("_ENV").vh.store
  s2.set("who_you", {people = {["h1/Ada Lind"] = {mood = 71}}, next = 44}) s2.delete("who") s2.delete("who_taken") restart()
  s2 = T.need("_ENV").vh.store
  T.ok("taken over under the plain key", type(s2.get("who", nil)) == "table" and s2.get("who", nil).next == 44, type(s2.get("who", nil)))
  T.ok("and the old one stays for whoever goes back", type(s2.get("who_you", nil)) == "table")
  s2.set("who", {next = 45}) restart() s2 = T.need("_ENV").vh.store T.ok("once: what is there is not overwritten", s2.get("who", nil).next == 45, tostring(s2.get("who", nil).next))
  s2.delete("who") s2.delete("who_taken") if was ~= nil then s2.set("who_you", was) else s2.delete("who_you") end
end)
