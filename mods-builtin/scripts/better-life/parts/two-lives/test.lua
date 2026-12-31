-- Test of Two lives (docs/mod-tests.md). Who is played, the clock and the purse belong to the test; the two themselves are not changed.
local my, whose, S, D = T.need("my"), T.need("whose"), T.need("S"), T.need("D")
local w
local function stage()                                       -- Jason, on day 40 at ten; Lucia was played the evening before
  w = {day = 40, hour = 10, who = "jason", mission = false}
  T.keep(my) T.keep(my.jason) T.keep(my.lucia)
  local who = whose.now()
  T.later(function() T.set("who", who, "=whose") T.set("waiting", nil) T.need("save")() T.need("build")() end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fakeVh("model_name", function() return "player_" .. w.who, "ped" end) T.fakeVh("mission", function() return w.mission end)
  local was = {} for k, f in pairs({day = function() return w.day end, minute = function() return w.day * 1440 + w.hour * 60 end, free = function() return w.mission == false end, mayCall = function() return w.call == true end}) do was[k], S[k] = S[k], f end
  T.later(function() for k, f in pairs(was) do S[k] = f end end)
  for _, id in ipairs({"jason", "lucia"}) do for k in pairs(my[id]) do my[id][k] = nil end for _, k in ipairs({"due", "owes", "points", "deeds", "earned"}) do my[id][k] = 0 end end
  my.near, my.asked, my.favour, my.wished = 60, nil, nil, 40
  my.lucia.minute, my.lucia.purse = 39 * 1440 + 1200, 2000
  T.set("who", "jason", "=whose") T.set("owed", 0) T.set("waiting", nil) T.purse(500) T.need("build")()
end
local function change(to) w.who = to whose.check() end
local function kitchen(on)                                   -- the part Needs runs, or does not
  local real, b = vh.better, {} for k, v in pairs(type(real) == "table" and real or {}) do b[k] = v end
  b.running = function(id) if id == "needs" then return on end return real and real.running and real.running(id) end T.fakeVh("better", b)
end

T.case("the change tells three lines", function()
  stage() change("lucia")
  local t = T.need("waiting") T.ok("fourteen hours away: three lines", t ~= nil and #t.lines == 3 and t.hours == 14, t and table.concat(t.lines, " / ")) T.mark() T.wait(5200)
  T.ok("they are told", T.told(t.lines[1]) and T.get("waiting") == nil, T.notices()) T.shot("three-lines")
  T.need("keep")() change("jason") T.ok("back at once: nothing", T.get("waiting") == nil)
  my.lucia.minute = my.lucia.minute - 600 w.mission = true change("lucia") T.mark() T.wait(5200) T.ok("in a mission it waits", T.get("waiting") ~= nil) w.mission = false T.wait(1200) T.ok("and comes afterwards", T.get("waiting") == nil)
  T.toggle("Three lines at the change", false) my.jason.minute = 39 * 1440 change("jason") T.ok("switched off: none", T.get("waiting") == nil)
end)
T.case("a line from another mod at the change", function()
  stage() T.emit("life_news", {from = "test", to = "lucia", text = "Too early"}) T.wait(60) T.ok("no change: nobody keeps it", T.sent("life_news_kept") == 0)
  change("lucia") T.mark() T.emit("life_news", {from = "test", to = "jason", text = "For the other one"}) T.emit("life_news", {from = "test", to = "lucia", text = "Found a door that locks."}) T.wait(60)
  local k, v = T.sent("life_news_kept") local t = T.need("waiting") T.ok("kept, and said so", k == 1 and v["for"] == "test" and v.to == "lucia", k) T.ok("three lines, it is the second", #t.lines == 3 and t.lines[2] == "Found a door that locks", table.concat(t.lines, " / "))
  T.wait(5200) T.ok("told with the others", T.told("Found a door that locks"), T.notices())
end)
T.case("what a day is made of", function()
  local seen = {}
  for _, who in ipairs({"jason", "lucia"}) do for _, h in ipairs({7, 13, 20, 2}) do for d = 1, 9 do local l = D.lines{who = who, hours = 5, hour = h, day = d} seen[l[1]] = true if #l ~= 3 then T.fail("three lines", #l) end end end end
  local n = 0 for _ in pairs(seen) do n = n + 1 end T.ok("two dozen things they do", n == 24, n)
  local function second(f, hours) return D.lines{who = "jason", hours = hours or 5, hour = 13, day = 1, facts = f}[2] end
  T.ok("the storm, trouble, a holiday, two days away", second({storm = true}):find("chairs") and second({wanted = true}):find("trouble") and second({holiday = "x"}):find("day off") and second({}, 50):find("where you were"))
  T.ok("the money between you", D.lines{who = "jason", hour = 13, day = 1, facts = {owes = 50}}[3]:find("money") ~= nil)
end)
T.case("a loan is real money", function()
  stage() T.mark() T.press("Can you lend me some money?") T.wait(60)
  T.ok("250 for Jason", T.purse() == 750 and my.jason.owes == 250 and my.lucia.due == -250, "$" .. T.purse()) T.ok("the page says it", T.says("Money between you") == "you owe $250", T.says("Money between you"))
  T.mark() T.press("Can you lend me some money?") T.ok("once a day", T.purse() == 750 and T.told("Once a day"), T.notices())
  change("lucia") T.purse(2000) T.mark() T.wait(6200) local k, e = T.sent("expense") T.ok("it is missing in Lucia's pocket", T.purse() == 1750 and my.lucia.due == 0 and k == 1 and e.sum == 250, "$" .. T.purse())
  change("jason") T.purse(600) T.press("Give the money back") T.wait(60) T.ok("Jason gives it back", T.purse() == 350 and my.jason.owes == 0 and my.lucia.due == 250 and my.near > 54, "$" .. T.purse())
  change("lucia") T.purse(1750) T.mark() T.wait(6200) T.ok("and Lucia has it again", T.purse() == 2000 and my.lucia.due == 0 and T.told("gave you back"), "$" .. T.purse())
  my.lucia.due, my.lucia.lent = 100, 100 pcall(T.set, "nextBook", 0) T.mark() T.wait(6200) T.ok("what she asked him for is lent, not given back", T.told("Jason lent you") and my.lucia.lent == 0, T.notices())
end)
T.case("why the other one says no", function()
  stage() kitchen(true) local why = T.need("why")
  T.ok("yes", why("money") == nil, why("money") or "yes") my.lucia.purse = 90 T.ok("an empty pocket", (why("money") or ""):find("that much") ~= nil, why("money")) my.lucia.purse = 2000
  my.near = 20 T.ok("a cold shoulder", (why("money") or ""):find("Do something for them") ~= nil, why("money")) my.near = 60 my.jason.owes = 1500 T.ok("too much owed", (why("food") or ""):find("$1500", 1, true) ~= nil, why("food")) my.jason.owes = 0
  my.lucia.minute = nil T.ok("never played", (why("food") or ""):find("not played") ~= nil, why("food")) my.lucia.minute = 1 w.mission = true T.ok("a mission, and it says so", why("food") == "Not in a mission", why("food")) w.mission = false
  T.set("owed", 730) T.ok("the bills are the measure", T.need("sumOf")("money") == 750, T.need("sumOf")("money")) T.set("owed", 9000) T.ok("a thousand at most", T.need("sumOf")("money") == 1000)
  w.who = "somebody" T.set("who", "you", "=whose") T.need("build")() T.ok("a third person: the page says so", (why("food") or ""):find("cannot tell") ~= nil and T.panel() == nil, why("food"))
end)
T.case("shopping, a parcel, a word", function()
  stage() kitchen(true) T.press("Can you do the shopping?") T.wait(60) T.ok("on the way, two hours", my.favour and my.favour.kind == "food" and my.lucia.due == -40, my.favour and my.favour.till)
  w.hour = 11 T.mark() T.wait(5200) T.ok("after one hour: not yet", T.sent("groceries") == 0) w.hour = 12 T.wait(5200) local k, v = T.sent("groceries") T.ok("after two it is in the kitchen", k == 1 and v.where == "home" and my.favour == nil, k)
  w.day = 41 local given = 0 T.fakeVh("give_item", function() given = given + 1 return true end) T.press("Fetch a parcel for me") w.hour = 15 T.wait(5200) T.ok("the parcel", given == 1 and my.favour == nil, given)
  w.day = 42 T.fakeVh("give_item", function() return false, "no" end) local owes = my.jason.owes T.press("Fetch a parcel for me") w.hour = 18 T.mark() T.wait(5200) T.ok("lost: you owe nothing for it", my.jason.owes == owes and T.told("got lost"), T.notices())
  T.mark() T.emit("vouch_ask", {id = "a", n = 1}) T.wait(60) T.ok("nobody asked for a word: silence", T.sent("vouch") == 0)
  w.day = 43 T.press("Speak for me in court") T.mark() T.emit("vouch_ask", {id = "b", n = 1}) T.wait(60) local n, a = T.sent("vouch") T.ok("before the judge", n == 1 and a.id == "b" and a.list[1].name == "Lucia", n) T.emit("vouch_ask", {id = "c", n = 1}) T.wait(60) T.ok("once", T.sent("vouch") == 1)
  my.favour = {kind = "food", who = "jason", sum = 40, till = 99 * 1440} T.wait(5200) T.ok("an older save: it never happened", my.favour == nil)
  local owes, due = my.jason.owes, my.lucia.due my.jason.owes, my.lucia.due = owes + 40, due - 40 my.favour = {kind = "food", who = "jason", sum = 40, till = 99 * 1440} T.wait(5200)
  T.ok("and what it cost is not owed", my.favour == nil and my.jason.owes == owes and my.lucia.due == due, my.jason.owes .. " / " .. my.lucia.due)
end)
T.case("without the part Needs there is no kitchen", function()
  stage() kitchen(false) local why = T.need("why") T.ok("nobody goes shopping", (why("food") or ""):find("Switch on the part Needs", 1, true) ~= nil, why("food"))
  kitchen(true) T.press("Can you do the shopping?") T.wait(60) T.ok("on the way", my.favour ~= nil and my.jason.owes == 40) kitchen(false)
  w.hour = 12 T.mark() T.wait(5200) T.ok("Needs went off meanwhile: you owe nothing for it", T.sent("groceries") == 0 and my.jason.owes == 0 and my.lucia.due == 0 and my.favour == nil and T.told("shopping got lost"), my.jason.owes)
  local asked = 0 for d = 41, 43 do w.call, my.wished, w.day = true, nil, d T.wait(5200) local p = T.panel() if p then T.ok("nobody sends you shopping", not p.text:find("shopping", 1, true), p.text) asked = asked + 1 T.answer("no") T.wait(60) end end
  T.ok("the other two questions still come", asked == 2, asked)
end)
T.case("the other one asks you", function()
  stage() kitchen(true) w.call, my.wished, w.day = true, nil, 41 T.wait(5200) local p = T.panel() T.ok("Lucia asks, with yes or no", p ~= nil and p.kind == "call", p and p.text)
  local near = my.near T.mark() T.answer("yes") T.wait(60) T.ok("a yes brings you closer", my.near > near, my.near) T.wait(5200) T.ok("once a day", T.panel() == nil)
  my.wished = nil T.toggle("The other one asks you, too", false) T.wait(5200) T.ok("switched off", T.panel() == nil)
end)
T.case("a name of their own, and the phone", function()
  stage() for _ = 1, 4 do T.emit("deed", {what = "rescue", points = 4, seen = "witness"}) end T.wait(60) T.emit("deed", {what = "theft", points = -20, seen = "nobody"}) T.wait(60)
  T.ok("Jason is well liked, nobody saw the rest", T.says("Jason") == "well liked, 4 deeds" and T.says("Lucia") == "nobody knows them, 0 deeds", T.says("Jason"))
  T.mark() T.emit("contacts_ask", {}) T.wait(60) local _, v = T.sent("contacts") T.ok("Lucia is in your contacts with four favours", v and v.list[1].name == "Lucia" and #v.list[1].acts == 4, v and #v.list[1].acts)
  T.emit("contact_call", {from = "two-lives", id = "other", act = "money"}) T.wait(60) T.ok("by phone, too", T.purse() == 750, "$" .. T.purse())
end)
-- Stories over several parts: the others are switched on for them, and what they keep is borrowed and put back.
local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
local function with(...) for _, id in ipairs({...}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(100) end
local function lines() local r = T.get("rec", "=diary") return r and table.concat(r.lines, " | ") or "" end      -- the diary of today
T.case("story: Jason in trouble, Lucia shops and speaks for him, and pays for it", function()
  stage() with("friends", "needs", "planner") borrow("friends", "=friends", {{name = "Alma", model = "0x1234", v = 70, log = {}}}) borrow("rec", "=diary", nil)
  T.emit("economy", {owe = 310, pay = 1, cost = 1}) T.wait(60) T.press("Can you lend me some money?") T.wait(60) T.ok("the bills are paid with her money", T.purse() == 850 and my.jason.owes == 350, "$" .. T.purse())
  w.day = 41 T.press("Can you do the shopping?") w.hour = 13 T.mark() T.wait(5300) T.ok("the shopping is in the kitchen of Needs", T.sent("groceries") == 1 and my.jason.owes == 390, "$" .. my.jason.owes)
  w.day = 42 T.press("Speak for me in court") local names = {} local id = vh.on("vouch", function(_, a) if a.id == "story" then for _, x in ipairs(a.list) do names[#names + 1] = x.name end end end) T.later(function() vh.off(id) end)
  T.emit("vouch_ask", {id = "story", ["for"] = "the court", n = 2}) T.wait(150) table.sort(names) T.ok("a friend and Lucia speak for him", table.concat(names, " ") == "Alma Lucia", table.concat(names, " "))
  T.emit("storm_state", {state = "on"}) T.wait(60) my.lucia.minute = my.lucia.minute - 600 change("lucia") local t = T.need("waiting") T.ok("her three lines: chairs, and the money", t ~= nil and t.lines[2]:find("chairs", 1, true) ~= nil and t.lines[3]:find("money", 1, true) ~= nil, t and table.concat(t.lines, " / "))
  T.purse(2000) T.wait(6300) T.ok("and it is missing in her pocket", T.purse() == 1610, "$" .. T.purse()) T.emit("storm_state", {state = "over"}) T.wait(60)
end)

-- The one you do not play, out in the city: S is the test's word, and the person is an ordinary one beside you.
local WANDER, ENTER, FOLLOW, OUT = "TASK::TASK_WANDER_STANDARD", "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_LEAVE_ANY_VEHICLE"
local City = T.need("City")
local function out()
  stage()
  local c = {me = {x = 0, y = 0, z = 5}, them = {x = 0, y = 0, z = 5}, stars = 0}
  local myself = vh.native("PLAYER::PLAYER_PED_ID")
  local other = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", myself, {x = 0, y = 4, z = 0}), 0)
  c.ped = other or 77
  T.later(function() if other then vh.delete(other) end end)
  local was = {}
  local function is(k, f) was[k], S[k] = S[k], f end
  is("me", function() return myself end) is("alive", function(e) return e ~= nil end) is("pos", function(e) return e == myself and c.me or c.them end)
  is("car", function(e) if e == myself then return c.car end return c.theirs end) is("seen", function() return true end) is("still", function() end) is("pose", function(_, name) c.pose = name end)
  is("offer", function(q, text, fn) c.offer = fn and text or nil c.use = fn end)
  is("person", function(o) if c.refuse then return nil, c.refuse end c.o = o return {ped = c.ped, since = vh.ticks(), o = o} end)
  is("leave", function(q, why, how) c.left = {why, how} if q.o.gone then q.o.gone(why, q) end end)
  T.later(function() City.stop() for k, f in pairs(was) do S[k] = f end end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return c.stars end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return c.speed or 0 end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  for _, t in ipairs({WANDER, ENTER, FOLLOW, OUT, "TASK::TASK_TURN_PED_TO_FACE_ENTITY"}) do T.fake(t, nil) end
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y - 10, z = 5}, 0 end) T.fakeVh("outfit", function() return {pieces = c.pieces or 5} end) T.fakeVh("marker_add_for", function() end)
  T.set("broken", nil, "=two-lives-city") T.set("plan", nil, "=two-lives-city") T.set("pauseTill", 0, "=two-lives-city") T.set("askedAt", -1e9, "=two-lives-city")
  T.toggle("The other one is out in the city", true) City.turn() T.set("pauseTill", 0, "=two-lives-city") T.set("askedAt", -1e9, "=two-lives-city")
  c.auto = vh.spawn_vehicle(vh.find_model("sultan"), vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", myself, {x = -8, y = 0, z = 0}), 0) or other T.later(function() if c.auto and c.auto ~= other then vh.delete(c.auto) end end)
  function c.found() T.emit("place_found", {["for"] = "two-lives", list = {{name = "Testcafe", x = 500, y = 0, ground = 5}}}) T.wait(60) end
  function c.meet() c.found() c.me = {x = 480, y = 0, z = 5} c.them = {x = 500, y = -4, z = 5} City.tick() T.wait(100) return City.person() end
  return c
end
T.case("the city: where the other one is", function()
  local c = out() T.mark() T.wait(1200) local k, v = T.sent("place_find") T.ok("in the morning a place for coffee is looked for", k >= 1 and v.kinds[1] == "food" and v.from == 150, k)
  c.found() T.ok("the page says where", T.says("Lucia is") == "Testcafe", T.says("Lucia is")) T.mark() T.press("Where are you?") local g, to = T.sent("guide_to") T.ok("and leads you there", g == 1 and to.x == 500 and T.told("Testcafe"), T.notices())
  T.ok("nobody stands there while you are far off", City.person() == nil) w.hour = 3 T.wait(1200) T.ok("at three in the morning asleep", City.plan() == nil and T.says("Lucia is"):find("Asleep") ~= nil, T.says("Lucia is"))
  local s = {} for h = 0, 23 do s[#s + 1] = tostring(City.slot(h) or "-") end T.ok("the hours of the day", table.concat(s) == "4------11112222223333444", table.concat(s))
  T.toggle("The other one is out in the city", false) T.ok("switched off", T.says("Lucia is"):find("Switched off") ~= nil, T.says("Lucia is"))
end)
T.case("the city: meet, talk, come along", function()
  local c = out() local q = c.meet() T.ok("60 m away they stand there", q ~= nil and c.o.model == "player_story000_00" and c.o.pose == "drink", c.o and c.o.model)
  local near = my.near c.o.on_use(q) local p = T.panel() T.ok("a talk", p and p.kind == "talk" and #p.options >= 5, p and p.text) T.mark() T.answer("day") T.wait(60) T.ok("a kind word counts", my.near == near + 3, my.near) City.talk() T.answer("day") T.wait(60) T.ok("once a day", my.near == near + 3, my.near)
  T.mark() City.talk() T.answer("along") T.wait(60) local k, v = T.sent("with") T.ok("they come along and need a seat", k == 1 and v.n == 1 and v.seats == 1, k) City.tick() T.ok("on foot they follow", T.called(FOLLOW) >= 1)
  c.car = c.auto T.set("taskAt", 0, "=two-lives-city") City.tick() T.ok("into your car", T.called(ENTER) >= 1) c.car, c.theirs = nil, c.auto T.set("taskAt", 0, "=two-lives-city") City.tick() T.ok("and out again", T.called(OUT) >= 1) c.theirs = nil
  c.stars = 1 T.mark() City.tick() T.ok("the police: they were never here", T.told("I was never here") and T.called(WANDER) == 1 and q.leaving, T.notices())
  c.stars = 0 S.seen = function() return false end T.wait(22000) T.ok("and nobody of them stays in the world", City.person() == nil and c.left and c.left[2] == "now", c.left and c.left[2])
end)
T.case("the city: they die on the way", function()
  local c = out() c.meet() City.talk() T.answer("lift") T.wait(1400) T.ok("on the way together", T.get("lift", "=two-lives-city") ~= nil) T.mark()
  local q = City.person() c.o.gone("dead", {ped = nil}) T.wait(60) local k, v = T.sent("with")
  T.ok("nobody is with you any more, and the arrow goes", q ~= nil and City.person() == nil and T.sent("guide_off") == 1 and k == 1 and v.n == 0, T.sent("guide_off") .. ", " .. k)
end)
T.case("the city: a lift, and what ends it", function()
  local c = out() c.meet() local near = my.near T.mark() City.talk() T.answer("lift") T.wait(1400) local k, to = T.sent("guide_to") T.ok("they say where", k == 1 and T.get("lift", "=two-lives-city") ~= nil, k)
  c.car, c.theirs, c.me = c.auto, c.auto, {x = to.x, y = to.y, z = to.z} c.them = c.me T.mark() City.tick() T.ok("there: closer, and a line in the diary", my.near == near + 8 and T.sent("diary_line") == 1 and T.get("lift", "=two-lives-city") == nil, my.near)
  c = out() c.meet() w.mission = true City.tick() T.ok("a mission: gone at once", City.person() == nil and c.left[2] == "now", c.left and c.left[2]) w.mission = false
  c = out() c.meet() S.alive = function(e) return e == c.ped end City.tick() T.ok("you are down: gone at once", City.person() == nil and c.left[2] == "now")
  c = out() c.meet() change("lucia") T.ok("you play them now: never two of one", City.person() == nil and c.left[2] == "now", c.left and c.left[2])
  c = out() c.pieces = 0 c.meet() T.ok("no clothes: taken away, and that is it", City.person() == nil and City.why():find("clothes") ~= nil, City.why())
end)
T.case("the city: a lift, with roads known only near you", function()
  local c = out()
  T.fakeVh("road_near", function(p) if S.far(p, c.me) > 420 then return nil end return {x = p.x, y = p.y - 10, z = 5}, 0 end)
  c.meet() T.mark() City.talk() T.answer("lift") T.wait(60)
  local _, ask = T.sent("place_find")
  T.emit("place_found", {["for"] = ask and ask["for"] or "none", list = {{name = "Test bar", x = 1500, y = 0, ground = 5}}}) T.wait(60)
  local lift = T.get("lift", "=two-lives-city")
  T.ok("they want to go to a real place", lift ~= nil and lift.x == 1500 and select(2, T.sent("guide_to")) ~= nil, T.notices())
  if not lift then return end
  c.car, c.theirs, c.me = c.auto, c.auto, {x = 1300, y = 0, z = 5} c.them = c.me City.tick()
  lift = T.get("lift", "=two-lives-city") T.ok("on the way there it moves to the road", lift ~= nil and lift.y == -10, lift and lift.y)
  c.me = {x = 1500, y = -10, z = 5} c.them = c.me local near = my.near City.tick() T.ok("there", my.near == near + 8 and T.get("lift", "=two-lives-city") == nil, my.near)
  c = out() T.fakeVh("road_near", function(p) if S.far(p, c.me) > 420 then return nil end return {x = p.x, y = p.y - 10, z = 5}, 0 end)
  c.meet() City.talk() T.answer("lift") T.wait(1800)
  T.ok("nobody knows a place: a road as far as roads are known", T.get("lift", "=two-lives-city") ~= nil, T.notices())
end)
T.case("a loan that does not fit into the wallet", function()
  stage() T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  T.press("Can you lend me some money?") T.wait(60)
  T.ok("nothing has happened", my.lucia.due == 0 and my.jason.owes == 0 and my.lucia.purse == 2000 and my.asked == nil, tostring(my.lucia.purse))
end)
-- ---- the audit of 2026-12: the store is written when something changed, a full wallet says so, what was earned is shown
T.case("the store is written when something changed, not every five seconds", function()
  stage() local env, n = T.need("_ENV"), 0 local real = env.vh.store.set
  T.fakeVh("store", setmetatable({set = function(...) n = n + 1 return real(...) end}, {__index = env.vh.store}))
  T.need("keep")(true) n = 0 T.wait(11000) T.ok("ten quiet seconds: nothing is written", n == 0, n .. " times")
  T.purse(480) T.wait(5200) T.ok("the purse changed: once", n == 1 and my.jason.purse == 480, n .. " times")
  n = 0 T.emit("income", {from = "test", sum = 70, kind = "wage"}) T.wait(5200) T.ok("an income is counted, written once", n == 1 and my.jason.earned == 70, n .. " times")
  T.ok("and shown on the page", T.says("Earned so far") == "Jason $70, Lucia $0", T.says("Earned so far"))
end)
T.case("a loan into a full wallet says why", function()
  stage() T.fakeVh("cash_add", function() return false, "your wallet is full" end) T.mark()
  T.press("Can you lend me some money?") T.wait(60) T.ok("the reason of the menu, not \"Not now\"", T.told("your wallet is full") and not T.told("Not now"), T.notices())
end)
T.case("what is written down for you is tried again, not only at the next change", function()
  stage() change("lucia") T.purse(2000) T.wait(6200)                                -- the change is over, nothing was open
  my.lucia.due = 300 T.fakeVh("cash_add", function() return false, "your wallet is full" end)
  pcall(T.set, "nextBook", 0) T.wait(5200) T.ok("a full wallet: it waits", my.lucia.due == 300 and T.purse() == 2000, my.lucia.due)
  T.fakeVh("cash_add", nil) pcall(T.set, "nextBook", 0) T.mark() T.wait(5200)
  T.ok("a minute later it fits: booked, without a change of the one you play", my.lucia.due == 0 and T.purse() == 2300 and T.told("gave you back"), "$" .. T.purse() .. ", " .. T.notices())
  my.lucia.due = -400 T.purse(150) pcall(T.set, "nextBook", 0) T.wait(5200) T.ok("you owe more than you carry: what is there now", my.lucia.due == -250 and T.purse() == 0, my.lucia.due)
  T.purse(1000) pcall(T.set, "nextBook", 0) T.wait(5200) T.ok("and the rest when you have it", my.lucia.due == 0 and T.purse() == 750, my.lucia.due)
  w.mission = true my.lucia.due = 100 pcall(T.set, "nextBook", 0) T.wait(5200) T.ok("not in a mission", my.lucia.due == 100) w.mission = false
end)
T.case("a favour on its way stands in the Planner", function()
  stage() kitchen(true) T.mark() T.press("Can you do the shopping?") T.wait(60) local k, d = T.sent("date_add")
  T.ok("due in two hours, for Jason", k == 1 and d.id == "favour" and d.day == 40 and d.hour == 12 and d.title == "Lucia brings the shopping" and d.from == "two-lives", k .. " " .. tostring(d and d.title))
  T.mark() T.emit("date_ask", {}) T.wait(60) T.ok("told again when the Planner asks", T.sent("date_add") == 1)
  T.mark() change("lucia") T.wait(60) T.ok("it is not Lucia's appointment", T.sent("date_drop") == 1 and T.sent("date_add") == 0) T.mark() T.emit("date_ask", {}) T.wait(60) T.ok("nor when the Planner asks her", T.sent("date_add") == 0)
  T.mark() change("jason") T.wait(60) T.ok("back as Jason it stands again", T.sent("date_add") == 1)
  w.hour = 12 T.mark() T.wait(5200) T.ok("the shopping is there: the date goes", my.favour == nil and T.sent("date_drop") >= 1, T.sent("date_drop"))
  w.day = 41 T.toggle("Favours stand in the Planner", false) T.mark() T.press("Fetch a parcel for me") T.wait(60) T.ok("switched off: no date", my.favour ~= nil and T.sent("date_add") == 0, T.sent("date_add"))
  my.favour = nil T.toggle("Favours stand in the Planner", true)
end)
T.case("the city: the real person", function()              -- in the game: does it give them, dressed, and do they stand?
  stage() T.fakeVh("mission", function() return false end)
  local myself = vh.native("PLAYER::PLAYER_PED_ID") local key, kind = vh.find_model(City.model.lucia) T.game("the game knows the model", key ~= nil, tostring(kind)) T.value("model of Lucia", tostring(key)) T.value("model of Jason", tostring((vh.find_model(City.model.jason))))
  if not key then return end
  local p = vh.spawn_ped(key, vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", myself, {x = 0.6, y = 3.0, z = 0.0}), vh.native("ENTITY::GET_ENTITY_HEADING", myself) + math.pi)
  T.game("the game gives a body", p ~= nil) if not p then return end T.later(function() vh.delete(p) end) T.wait(2500)
  local o = vh.has("outfit") and vh.outfit(p) T.value("pieces of clothing", o and (type(o.pieces) == "table" and #o.pieces or o.pieces) or "not read") T.value("counts as a story person", tostring(vh.story_person(p)))
  T.value("you are still yourself", tostring(vh.native("PLAYER::PLAYER_PED_ID") == myself)) T.game("they stand", vh.native("ENTITY::DOES_ENTITY_EXIST", p) == true) T.shot("two-lives-other")
end)
