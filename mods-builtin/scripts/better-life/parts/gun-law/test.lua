-- Test of Gun permits (docs/mod-tests.md): the choice, the course, applying, the list, officers, bans, the three modes, the range, the
-- clerk, the phone. The guns, the hand, the clock and the people are the test's own, so nothing of the player's is touched. The rules by
-- themselves and 200 days with them: tests/gun_law_test.lua. The last two cases measure in the real game (questions V2 and V5).
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local S, H, L, G, hands, W, PG = T.need("S"), T.need("H"), T.need("L"), T.need("G"), T.need("hands"), T.need("people"), T.need("pages")
local PISTOL, ES9, SHOTGUN, RIFLE, ROCKET, KNIFE = 0x5875B5DC, 0x362C337E, 0x2E40179C, 0x298D4E30, 0x9C7767FE, 0x99B507EA
local EMPTY = 0x5595784F
local Z                                            -- the world of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return setmetatable({who = who}, BODY) end
local ASK = {
  GET_ENTITY_COORDS = function(w) return {x = w.x or Z.x, y = w.y or Z.y, z = 5.0} end, DOES_ENTITY_EXIST = function(w) return not w.gone end, IS_ENTITY_DEAD = function(w) return w.dead == true end,
  IS_PED_HUMAN = function() return true end, GET_PED_RELATIONSHIP_GROUP_HASH = function(w) return w.cop and vh.joaat("cop") or 1 end, HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function() return true end,
  IS_PED_IN_COMBAT = function(w) return w.fights == true end, IS_ENTITY_A_PED = function(w) return not w.thing end, IS_PED_ARMED = function(w) return w.armed == true end, IS_ENTITY_ON_SCREEN = function() return true end,
  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = function(w) return w.hit == true end, CLEAR_ENTITY_LAST_DAMAGE_ENTITY = function(w) w.hit = false end, GET_VEHICLE_PED_IS_USING = function() return nil end,
  GET_PED_IN_VEHICLE_SEAT = function(w, seat) return w.seats and w.seats[seat] end, IS_PED_USING_SCENARIO_HASH = function() return true end, IS_PED_USING_ANY_SCENARIO = function() return false end,
}
local QUIET = {SET_ENTITY_AS_MISSION_ENTITY = 1, SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = 1, SET_PED_KEEP_TASK = 1, TASK_START_SCENARIO_IN_PLACE_HASH = 1, CLEAR_PED_TASKS = 1, TASK_WANDER_STANDARD = 1, SET_ENTITY_HEADING = 1, FREEZE_ENTITY_POSITION = 1}
local function native(name, ...)
  local short = name:match("::(.*)")
  if short == "SET_CURRENT_PED_WEAPON" then Z.puts = Z.puts + 1; if not Z.stuck then Z.hand = select(2, ...) end return end
  if short == "HAS_PED_GOT_WEAPON" then return Z.guns[select(2, ...)] == true end
  local a = ...
  if type(a) == "table" and a.who then
    if QUIET[short] then return end
    if not ASK[short] then T.fail("a question this test does not know", name) return nil end
    return ASK[short](a.who, select(2, ...))
  end
  return vh.native(name, ...)
end
local function my() return T.need("my") end
local function law() local _, v = T.sent("gun_law") return v or {classes = {}, list = {}, now = {}} end
local function item(list, words) for _, it in ipairs(list or {}) do if (it.text or ""):find(words, 1, true) then return it end end end
local function pass(days)                          -- the clock runs on, half a day at a time
  local left = math.floor(days * 1440 + 0.5)
  while left > 0 do local d = math.min(720, left); Z.t = Z.t + d; left = left - d; T.need("pass")() end
  T.wait(20)
end
local function sweep() for _ = 1, 8 do hands.sweep(ME) end end
local mail = {}
vh.on("mail", function(_, v) if type(v) == "table" and v.from == "gun-law" then mail[#mail + 1] = v.subject .. ": " .. v.text end end)
local function lettered(words) T.wait(20) return table.concat(mail, "\n"):find(words, 1, true) ~= nil end
local function fresh() mail = {} T.mark() end
local function world(how, more)                    -- noon, on foot in an empty street, with a pistol and a knife in the pocket
  Z = {x = 9000.0, y = 9000.0, t = 720, stars = 0, guns = {[PISTOL] = true}, hand = EMPTY, puts = 0, people = {}, aim = nil}
  for k, v in pairs(more or {}) do Z[k] = v end
  T.fakeVh("native", native)
  T.fakeVh("weapon", function() return Z.hand end)
  T.fakeVh("nearby_people", function() return Z.people end)
  T.fakeVh("aimed_entity", function() return Z.aim end)
  T.fakeVh("mission", function() return Z.mission or false end)
  T.fakeVh("model_key", function() return 77 end) T.fakeVh("model_name", function() return "Lucia" end)
  T.fakeVh("street", function() return "Ocean Drive", nil, "South Beach", "Vice City" end) T.fakeVh("units", function() return "metric" end)
  T.fakeVh("road_near", function(v) if Z.noRoad then return nil end return {x = v.x + 20, y = v.y, z = 5.0}, 0.0 end)
  T.fakeVh("world_to_screen", function() return nil end) T.fakeVh("story_person", function() return false end)
  T.fakeVh("find_model", function() return 5 end)
  T.fakeVh("spawn_ped", function(_, at) if Z.noPeople then return nil end Z.made = as({name = "clerk", x = at.x, y = at.y}) return Z.made end)
  T.fakeVh("spawn_object", function() if Z.noThings then return nil end local t = as({name = "target", thing = true}) Z.things = Z.things or {} Z.things[#Z.things + 1] = t return t end)
  T.fakeVh("release", function(e) e.who.gone = true return true end) T.fakeVh("delete", function(e) e.who.gone = true return true end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = Z.x, y = Z.y, z = 5.0} end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return Z.car end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return Z.stars end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", function() return Z.aim ~= nil end)
  for _, name in ipairs({"IS_PED_SWIMMING", "IS_PED_GETTING_INTO_A_VEHICLE", "IS_PED_CLIMBING", "IS_PED_FALLING", "IS_PED_RAGDOLL", "IS_PED_JUMPING", "IS_PED_RELOADING"}) do T.fake("PED::" .. name, function() return Z.busy == name end) end
  T.fake("PED::IS_PED_SHOOTING", function() return Z.shoots == true end) T.fake("PED::IS_PED_AIMING_FROM_COVER", 0)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return 5 + Z.t // 1440 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return Z.t % 1440 // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return Z.t % 60 end)
  T.keep(T.need("cfg"))
  T.need("cfg").clerk = false
  local prompt, talk = vh.prompt, vh.talk           -- a person of the test is none the menu knows
  T.fakeVh("ray", function(a, b) return {x = b.x, y = b.y, z = b.z, nx = 1, ny = 0, nz = 0, far = 4} end)
  T.fakeVh("prompt", function(o) if o.entity then o.entity, o.at = nil, {x = Z.x, y = Z.y, z = 5.0} end return prompt(o) end)
  T.fakeVh("talk", function(o) o.ped = nil return talk(o) end)
  local bans, free, wait = L.bans, L.menuFree, L.wait
  L.bans, L.menuFree, L.wait = true, true, 1
  T.set("heard", {}) T.set("freeAt", -1e9) T.set("caughtAt", {}) T.set("toldWhat", nil) T.set("econAt", -1e9, "=stage") long_ago()
  T.set("started", vh.ticks() - 60000) T.set("source", nil) T.set("menuAt", -1e9) T.set("menuOpen", false)
  W.stop() W.last, W.threatAt = nil, nil
  T.set("seen", nil, "=people") T.set("aim", nil, "=people") T.set("lookAt", 0, "=people") T.set("wordAt", -1e9, "=people") T.set("tryAt", -1e9, "=people")
  T.set("attackedAt", -1e9, "=hands") T.set("foesAt", -1e9, "=hands") T.set("restTill", 0, "=hands") T.set("backs", 0, "=hands") T.set("saidAt", {}, "=hands")
  hands.reset() hands.recount() hands.stats = {}
  T.set("who", "lucia") T.set("my", L.fresh())
  my().asked, my().met = true, {}
  T.purse(20000, 0)
  T.later(function() W.stop() L.bans, L.menuFree, L.wait = bans, free, wait T.set("my", nil) T.set("who", nil) hands.recount() vh.store.delete("who_lucia") end)
  sweep()
  if how then H.begin(how) end
  T.wait(60) fresh()
end
local function permit(...) for _, k in ipairs({...}) do L.grant(my(), k) end my().course.hand, my().hits = 0, 10 H.changed() T.wait(20) fresh() end
local function hold(key) Z.guns[key] = true; Z.hand = key; sweep() end

-- ---------------------------------------------------------------- the choice
T.case("not chosen yet: it says nothing, and the permit stays with the others", function()
  world()
  T.emit("gun_law_ask", {}) T.emit("gun_buy", {key = PISTOL, from = "x"}) T.emit("gun_ban_set", {days = 5}) T.emit("licence_set", {kind = "gun", suspend = 5}) T.wait(300)
  T.ok("no word", T.sent("gun_law") == 0 and my().ban == nil, T.effects():sub(1, 200))
  local _, a = T.sent("gun_buy_answer") T.ok("a dealer may sell everything, and hears it at once", a and a.ok == true and a.key == PISTOL and a.wait == 0, vh.json.encode(a or {}))
  T.ok("the page says so", T.says("Now") == "not chosen yet", T.says("Now"))
  T.ok("nothing is locked", H.blocked(RIFLE) == nil)
  T.ok("the phone asks", item(PG.home(), "Begin at nothing") ~= nil)
end)

T.case("register what is there: free for ever, new ones are not", function()
  world()
  T.emit("licence", {who = "lucia", permit = {have = true, check = 0, hold = 0, ver = {licence = 3}, age = 4}}) T.wait(20)
  T.press("Register what is there") T.wait(60)
  T.ok("the pistol is on the list, free", #law().list == 1 and law().list[1].state == "free" and law().list[1].key == PISTOL and law().list[1].name == "Klose K17", vh.json.encode(law().list))
  T.ok("the permit of 1.0.0 is taken over", law().classes.own == "valid" and law().classes.carry == "valid" and law().classes.hunting == "valid" and law().classes.collector == "none", vh.json.encode(law().classes))
  T.ok("and goes back to the others as it was", law().permit.have == true and law().permit.hold == 0 and law().permit.who == "lucia" and law().permit.ver["gun-law"] ~= nil and law().permit.ver.licence == 3, vh.json.encode(law().permit))
  hold(RIFLE)
  T.ok("a new rifle needs its own permit", L.gunState(my(), L.entry(my(), RIFLE)) == "locked" and T.told("no permit for it"), T.notices())
end)

T.case("begin at nothing: the course is the first step", function()
  world("zero")
  local s, why = L.gunState(my(), L.entry(my(), PISTOL))
  T.ok("the pistol is on the list, without a permit", s == "locked" and why == "no permit for it", tostring(why))
  T.ok("the next step", T.says("Next step") == "Take the handgun course", T.says("Next step"))
  T.ok("as it comes, everything can still be used", H.mode() == "consequences" and H.blocked(PISTOL) == nil)
end)

T.case("the question comes once, in a quiet moment", function()
  world()
  my().asked = nil
  Z.stars = 1 T.wait(2200) T.ok("not with the police behind you", T.panel() == nil)
  Z.stars = 0
  T.ok("now", T.till(5000, function() return T.panel() ~= nil end) and T.told("guns need a permit"), T.notices())
  T.shot("the question")
  T.answer("list") T.wait(60)
  T.ok("chosen", my().begun == "list" and T.sent("uninvited") == 1)
end)

T.case("Later is asked once more, on another day", function()
  world()
  my().asked = nil
  T.ok("the question", T.till(5000, function() return T.panel() ~= nil end)) T.answer(nil, "closed") T.wait(60)
  T.set("calledAt", -1e9, "=stage") T.wait(4500)
  T.ok("not again on the same day", T.panel() == nil and my().begun == nil and not T.told("do not ask again"), T.notices())
  my().askedOn = my().askedOn - 1 T.set("calledAt", -1e9, "=stage")
  T.ok("the next day it is", T.till(5000, function() return T.panel() ~= nil end)) T.answer(nil, "closed") T.wait(60)
  T.ok("and you hear where it is", my().begun == nil and T.told("On the page Gun permits you find both under Begin"), T.notices())
  my().askedOn = my().askedOn - 1 T.set("calledAt", -1e9, "=stage") T.wait(4500)
  T.ok("a third time: no", T.panel() == nil)
end)

-- ---------------------------------------------------------------- the course
T.case("every story is whole and fits", function()
  local C, bad, seen, count = W.COURSE, {}, {}, 0
  for _, kind in ipairs({"hand", "hunt", "calm"}) do
    for _, q in ipairs(C[kind]) do
      count = count + 1
      if #q[1] > 330 or #q[2] ~= 3 or #q[3] > 200 or #q[4] > 200 or seen[q[1]] then bad[#bad + 1] = q[1]:sub(1, 40) end
      for _, a in ipairs(q[2]) do if #a > 70 then bad[#bad + 1] = a end end
      seen[q[1]] = true
    end
    if #C[kind] < C.drawn then bad[#bad + 1] = kind end
  end
  T.ok("enough of them, none too long", count >= 20 and #bad == 0, count .. " stories. " .. table.concat(bad, "; "))
  T.value("stories", count)
end)

local function answer(right)                       -- the place of the right answer, or of a wrong one
  local z = W.lesson()
  for i, a in ipairs(z.list[z.at].order) do if (a == 1) == right then return i end end
end
T.case("the course at the counter: told by Marlene, five stories, four right", function()
  world("zero")
  W.teach("hand") T.wait(20)
  T.ok("she begins", T.panel() ~= nil and T.told("Marlene Okafor"), T.notices())
  T.shot("the course")
  for i = 1, 5 do local a = answer(i ~= 2); T.answer(tostring(a)); T.wait(300) end
  T.ok("passed with four", my().course.hand ~= nil and W.last.right == 4 and W.last.ok, W.last and W.last.right)
  T.ok("what was wrong is remembered", next(my().tries.hand) ~= nil)
  W.enrol("hunt") for _ = 1, 5 do W.reply(answer(false)) end
  T.ok("failed", my().course.hunt == nil and not W.last.ok and T.says("Hunting permit") == "none")
  T.ok("the second time is free", W.coursePrice("hunt") == 0 and W.coursePrice("calm") == L.COURSE.calm)
  W.enrol("hunt") for _ = 1, 5 do W.reply(answer(true)) end
  T.ok("and passed", my().course.hunt ~= nil)
  T.ok("nobody takes it twice", not W.enrol("hunt"))
end)
T.case("the hunting course of Outdoors counts as well", function()
  world("zero")
  T.emit("course_done", {from = "licence", points = 4}) T.emit("course_done", {from = "work", id = "first-aid"}) T.wait(20)
  T.ok("other courses do not", my().course.hunt == nil)
  T.mark() T.emit("course_done", {from = "outdoors", id = "hunting", name = "Hunting course"}) T.wait(20)
  T.ok("this one does, and it is told", my().course.hunt ~= nil and T.told("counts for the hunting permit"), T.notices())
  T.ok("nobody takes it twice", not W.enrol("hunt"))
end)

-- ---------------------------------------------------------------- applying
T.case("applying on the phone: paid, checked for a day, granted by letter", function()
  world("zero")
  my().course.hand = 0
  local p = PG.pages().own
  T.ok("what is it for", item(p, "Protection") ~= nil)
  PG.act("reason:protection") p = PG.pages().own
  T.ok("and convictions", item(p, "No, none") and item(p, "Do you have any convictions?"))
  PG.act("send:none") T.wait(60)
  T.ok("sent", law().classes.own == "applied" and T.told("It is on its way"), T.notices())
  local _, spent = T.sent("expense")
  T.ok("the fee is paid", spent and spent.sum == L.INFO.own.fee, vh.json.encode(spent or {}))
  T.ok("the old permit shows the check", law().permit.check == 1 and not law().permit.have)
  pass(1.1)
  T.ok("granted, with a letter", law().classes.own == "valid" and lettered("Your answer: yes"), vh.json.encode(law().classes))
  T.ok("for carrying the practice is missing", item(PG.pages().carry, "Practice is missing"))
  my().hits = 10
  PG.act("reason:sport") T.ok("another page, another form", item(PG.pages().carry, "Sport") ~= nil)
  PG.act("reason:sport") PG.act("send:none") pass(0.6)
  T.ok("sport and the street: a question back", lettered("A question back") and item(PG.pages().carry, "I walk to the range") ~= nil, T.effects():sub(1, 300))
  PG.act("answer:carry:1") pass(0.1)
  T.ok("answered well", law().classes.carry == "valid", law().classes.carry)
end)

T.case("a conviction: honest costs nothing, a lie is a risk", function()
  world("zero") my().course.hand = 0
  local function reg(list) T.emit("register", {who = "lucia", entries = list, worst = 2, convictions = #list, open = 0, standing = 40}) T.wait(20) end
  reg({{id = "a", what = "Assault", level = "conviction", grade = 2, violent = true, till = S.day() + 6}})
  local ok, words = W.apply("own", "protection", "some")
  T.ok("the truth: no, with the reason, for nothing", not ok and words:find("6 days") and T.sent("expense") == 0, words)
  T.set("rnd", function() return 0.9 end, "=law")
  ok = W.apply("own", "protection", "none") reg({{id = "a", what = "Assault", level = "conviction", grade = 2, violent = true, till = S.day() + 6}}) pass(1.1)
  T.set("rnd", math.random, "=law")
  local _, o = T.sent("offence")
  T.ok("the lie is found, and stands in the record", ok and o and o.grade == 2 and o.what:find("false statement"), vh.json.encode(o or {}))
  T.ok("no application for three days", (L.why(my(), "own", {})):find("You lied"))
  T.emit("register", {who = "jason", entries = {}, convictions = 0, open = 3}) T.wait(20)
  T.ok("the register of the other character is none of ours", H.facts().convictions == 1 and H.facts().open == 0)
end)

T.case("without the money nothing is sent", function()
  world("zero") my().course.hand = 0
  T.purse(20, 0)
  local ok, words = W.apply("own", "protection", "none")
  T.ok("no", not ok and my().app.own == nil and words:find("fee"), words)
  T.emit("economy", {papers = {}, cost = 1, pay = 1}) T.wait(20)
  ok = W.apply("own", "protection", "none")
  local _, b = T.sent("bill")
  T.ok("with Economy it is a bill", ok and b and b.amount == 97 and b.kind == "licence", vh.json.encode(b or {}))
end)

T.case("it runs out, with a word before, and is renewed without a test", function()
  world("zero") permit("own")
  pass(25.2)
  T.ok("a word three days before", lettered("Your permit runs out") and T.sent("date_add") == 1, T.effects():sub(1, 200))
  T.ok("the button is there", item(PG.pages().own, "Renew it").why == nil)
  pass(3)
  T.ok("run out", law().classes.own == "expired" and law().permit.over == true, vh.json.encode(law().permit))
  PG.act("renew:own") T.wait(20)
  T.ok("renewed", law().classes.own == "valid" and law().permit.over == nil and T.told("renewed"), T.notices())
end)

-- ---------------------------------------------------------------- the list
T.case("a new gun is seen, waits, and is released", function()
  world("zero") permit("own")
  Z.x, Z.y = W.nearest("gun").x, W.nearest("gun").y
  hold(ES9)
  local e = L.entry(my(), ES9)
  T.ok("from the shop you stand in, waiting", e and e.from == W.shop(S.pos(ME)).name and L.gunState(my(), e) == "waiting" and T.told("It is released in about"), T.notices())
  T.near("half a day of the game", select(3, L.gunState(my(), e)), 720, 1)
  pass(0.6) T.ok("released", T.told("is released") and L.gunState(my(), e) == "free", T.notices())
  T.emit("menu_opened", {}) T.wait(20) hold(ROCKET) T.emit("menu_closed", {}) T.wait(20)
  T.ok("one out of the menu is free, even this one", L.gunState(my(), L.entry(my(), ROCKET)) == "free" and L.judge(my(), ROCKET, "x", "forbidden", {}).ok)
  T.toggle("Guns from the menu are free", false) T.ok("unless you do not want that", L.gunState(my(), L.entry(my(), ROCKET)) == "locked")
  T.toggle("Guns from the menu are free", true)
  Z.guns[KNIFE] = true sweep() T.ok("a knife is on no list", L.entry(my(), KNIFE) == nil)
end)

T.case("the question of a dealer", function()
  world("zero")
  local function ask(v) fresh() T.emit("gun_buy", v) T.wait(20) local _, a = T.sent("gun_buy_answer") return a or {} end
  local a = ask({key = PISTOL, name = "Klose K17", class = "own", price = 400, from = "market"})
  T.ok("no permit: no, with the way to one", a.ok == false and a.why:find("Handgun permit needed") and a.key == PISTOL, vh.json.encode(a))
  permit("own") a = ask({key = PISTOL, from = "market"})
  T.ok("with one: yes, released in half a day", a.ok == true and a.wait == 0.5, vh.json.encode(a))
  T.ok("nobody gets a launcher", ask({key = ROCKET, from = "market"}).ok == false)
  T.ok("a knife is free", ask({key = KNIFE, from = "market"}).ok == true)
  T.ok("a class alone is enough", ask({class = "hunting", from = "x"}).ok == false)
  ask({key = ES9, from = "market"}) hold(ES9)
  T.ok("and the list knows where it is from", L.entry(my(), ES9).from == "market", tostring(L.entry(my(), ES9).from))
  Z.mission = "x" T.ok("in a mission everything goes", ask({key = RIFLE, from = "x"}).ok == true)
end)

T.case("gone, reported, and there again", function()
  world("zero") permit("own")
  Z.guns[PISTOL] = nil sweep()
  local e = L.entry(my(), PISTOL)
  T.ok("noticed", e.gone ~= nil)
  fresh() pass(1.1) T.ok("asked after a day", lettered("Where is your Klose K17?"), T.effects():sub(1, 200))
  local id = string.format("%X", PISTOL)
  T.ok("the phone has the buttons", item(PG.pages()["g" .. id], "Report it stolen").why == nil)
  PG.act("stolen:" .. id) T.wait(20)
  T.ok("reported", e.lost == "stolen" and T.told("reported stolen"))
  Z.guns[PISTOL] = true sweep()
  T.ok("there again: the report is taken back", e.lost == nil and e.gone == nil and T.told("is there again"), T.notices())
  Z.guns[PISTOL] = nil sweep() T.set("rnd", function() return 0.1 end, "=law") fresh() pass(3.2) T.set("rnd", math.random, "=law")
  local _, o = T.sent("offence")
  T.ok("not reported, it turns up: your fault", o and o.grade == 1 and o.what:find("missing gun"), vh.json.encode(o or {}))
end)

T.case("an older save: nothing was lost, no time went by", function()
  world("zero") permit("own")
  local clock = my().clock
  Z.t = Z.t - 700 Z.guns[PISTOL] = nil T.emit("save_loaded", {older = true}) T.need("pass")() sweep() fresh() pass(1.5)
  T.ok("the clock stood still", my().clock - clock <= 1.6 * 1440, my().clock - clock)
  T.ok("no letter about a missing gun", not lettered("Where is your"))
end)

-- ---------------------------------------------------------------- officers
T.case("what an officer finds, and what follows", function()
  world("zero")
  local function found(key, more) T.set("caughtAt", {}) fresh() local v = {from = "traffic-stop", key = key, searched = true} for k, x in pairs(more or {}) do v[k] = x end T.emit("gun_found", v) T.wait(20) local _, o = T.sent("offence") return o end
  H.changed() T.wait(20) T.ok("he is told before", law().now.carried and law().now.carried.what == "none", vh.json.encode(law().now))
  local o = found(PISTOL)
  T.ok("no permit: a matter for the court, and seized", o and o.grade == 2 and L.gunState(my(), L.entry(my(), PISTOL)) == "locked" and L.entry(my(), PISTOL).seized, vh.json.encode(o or {}))
  L.entry(my(), PISTOL).seized = nil
  permit("own") my().clock = my().clock + 1000
  o = found(PISTOL) T.ok("own is not carry: a fine", o and o.grade == 1 and o.fine == 120, vh.json.encode(o or {}))
  permit("own", "carry") T.ok("in the holster all is well", found(PISTOL) == nil)
  Z.hand = PISTOL found(PISTOL) T.ok("in the hand: a warning, no matter for the police", T.sent("offence") == 0 and lettered("A warning"), T.effects():sub(1, 200))
  found(PISTOL) T.ok("the second time: five days without carrying", law().classes.carry == "rests" and law().classes.own == "valid", vh.json.encode(law().classes))
  Z.hand = EMPTY my().carryOff = nil
  Z.guns[RIFLE] = true sweep() o = found(RIFLE)
  T.ok("the wrong class", o and o.what:find("right permit") and o.grade == 2, vh.json.encode(o or {}))
  Z.guns[RIFLE] = nil sweep() Z.guns[ROCKET] = true sweep() o = found(ROCKET)
  T.ok("forbidden", o and o.grade == 3, vh.json.encode(o or {}))
  local count = 0 for _ in pairs(Z.guns) do count = count + 1 end
  T.ok("no gun was taken", Z.guns[PISTOL] and Z.guns[ROCKET] and count == 2)
end)

T.case("a forged permit, and a gun with a past", function()
  world("zero")
  T.emit("forged", {what = "gun"}) T.wait(20)
  T.ok("it looks real", my().fake and H.look().carried.what == "ok" and law().permit.fake == true)
  T.emit("gun_found", {from = "x", searched = true}) T.wait(20) T.ok("a glance does not see it", T.sent("offence") == 0)
  T.emit("gun_found", {from = "x", searched = true, closely = true}) T.wait(20)
  local _, o = T.sent("offence")
  T.ok("a close look does", o and o.what == "a forged gun permit" and T.sent("forged_found") == 1 and not my().fake, vh.json.encode(o or {}))
  L.entry(my(), PISTOL).seized = nil
  permit("own", "carry") T.set("caughtAt", {})
  T.emit("gun_got", {key = ES9, from = "backroom", hot = true}) T.wait(20) hold(ES9) Z.hand = EMPTY
  T.ok("it came from the Backroom", L.entry(my(), ES9).hot and L.entry(my(), ES9).from == "backroom")
  fresh() T.emit("gun_found", {from = "x", key = ES9, searched = true}) T.wait(20)
  _, o = T.sent("offence")
  T.ok("found with papers, and still a matter", o and o.what:find("comes from a crime") and L.entry(my(), ES9).seized and not L.entry(my(), ES9).hot, vh.json.encode(o or {}))
end)

T.case("a gun in the hand: the officer in the street, passers-by, whoever you aim at", function()
  world("zero") permit("own", "carry")
  Z.people = {as({name = "passer", x = Z.x + 3, y = Z.y})}
  hold(PISTOL) T.wait(1300)
  local _, s = T.sent("talk_say")
  T.ok("somebody says something", s and s.moment == "open_carry" and s.who == "passer", vh.json.encode(s or {}))
  Z.people[2] = as({name = "officer", x = Z.x + 15, y = Z.y, cop = true})
  T.ok("the officer: put it away", T.till(2500, function() return T.told("Put that gun away, please") end), T.notices())
  Z.hand = EMPTY T.wait(9000) T.ok("done in time: nothing", T.sent("mail") == 0 and my().warned < 0)
  Z.hand = PISTOL T.till(11000, function() return my().warned >= 0 end)
  T.ok("eight seconds are over: a warning", lettered("A warning"), T.notices())
  Z.people = {as({name = "a", x = Z.x + 3, y = Z.y}), as({name = "b", x = Z.x + 4, y = Z.y})}
  my().warned = -99999 fresh() Z.aim = Z.people[1]
  T.ok("held at somebody, and others see it", T.till(4000, function() return lettered("You threatened somebody") end), T.effects():sub(1, 200))
  local _, d = T.sent("deed") T.ok("people talk about it", d and d.what == "threat" and d.seen == "witness")
  Z.aim = nil
  T.emit("at_home", {}) T.set("caughtAt", {}) T.wait(20) Z.people = {as({name = "officer", x = Z.x + 5, y = Z.y, cop = true})} fresh() T.wait(2800)      -- in the street he spoke within 2.5 s
  T.ok("at home nobody minds", Z.hand == PISTOL and not T.told("Put that gun away"), T.notices())
end)

-- ---------------------------------------------------------------- the three modes
T.case("consequences only: nothing is ever put away", function()
  world("zero") hold(PISTOL) T.wait(1500)
  T.ok("it stays in the hand", Z.puts == 0 and Z.hand == PISTOL)
end)

T.case("locked: one call, no flicker, and leave it if it does not work", function()
  world("zero") T.choose("A gun without a permit", "Locked")
  hold(PISTOL) T.till(1500, function() return Z.puts > 0 end) T.wait(1800)
  T.ok("away with one call, said once, with the reason", Z.puts == 1 and Z.hand == EMPTY and T.told("no permit for it"), Z.puts .. " calls. " .. T.notices())
  T.ok("measured", hands.stats["on foot"] and hands.stats["on foot"].first == 1 and T.says("Putting guns away"):find("1 at the first call"), T.says("Putting guns away"))
  Z.stuck, Z.puts, Z.hand = true, 0, PISTOL T.wait(8500)
  T.ok("four calls at most, then it leaves you alone", Z.puts >= 2 and Z.puts <= 4, Z.puts)
  local before = Z.puts T.wait(2500) T.ok("for a while", Z.puts == before, Z.puts)
  Z.stuck = false T.set("restTill", 0, "=hands") hands.reset() Z.puts, Z.busy = 0, "IS_PED_SWIMMING" T.wait(1200)
  T.ok("never while you swim", Z.puts == 0) Z.busy = "IS_PED_GETTING_INTO_A_VEHICLE" T.wait(1000) T.ok("or get into a car", Z.puts == 0)
  Z.busy, Z.mission = nil, "x" T.wait(1000) T.ok("or in a mission", Z.puts == 0)
  Z.mission = nil T.emit("event_running", {id = "arena"}) T.wait(1000) T.ok("or in the arena", Z.puts == 0)
  T.set("freeAt", -1e9) T.emit("guns_free", {from = "x"}) T.wait(1000) T.ok("or in the fight of any other mod", Z.puts == 0)
  T.set("freeAt", -1e9) T.ok("and then it goes", T.till(2000, function() return Z.hand == EMPTY end))
  permit("own") Z.guns[PISTOL], Z.hand = true, PISTOL my().clock = my().clock + 1000 T.wait(1200) T.ok("with a permit it stays", Z.hand == PISTOL)
end)

T.case("self-defence in Locked, none in Strict", function()
  world("zero") T.choose("A gun without a permit", "Locked")
  Z.people = {as({name = "robber", x = Z.x + 8, y = Z.y, fights = true})}
  hold(PISTOL) T.wait(1500)
  T.ok("attacked, it stays in the hand", Z.puts == 0 and Z.hand == PISTOL, Z.puts)
  Z.shoots = true T.wait(700) Z.shoots = false Z.people = {} Z.hand = EMPTY T.wait(700)
  local _, o = T.sent("offence")
  T.ok("the shot stands in the record, small", o and o.grade == 1 and o.what:find("self%-defence") and o.fine == 0, vh.json.encode(o or {}))
  T.emit("fight", {from = "firefights", n = 1, began = "you"}) T.wait(20) fresh() T.need("H").defended(PISTOL) T.wait(20)
  _, o = T.sent("offence") T.ok("whoever began defends nobody", o and o.grade == 2, vh.json.encode(o or {})) hands.began = nil L.entry(my(), PISTOL).seized = nil
  T.choose("A gun without a permit", "Strict") T.set("attackedAt", -1e9, "=hands") Z.people = {as({name = "robber", x = Z.x + 8, y = Z.y, fights = true})}
  Z.hand = PISTOL T.ok("strict: away all the same", T.till(2000, function() return Z.hand == EMPTY end))
end)

T.case("one choice for all of Better Life", function()
  world("zero")
  T.ok("without a word: consequences", H.mode() == "consequences")
  T.emit("tone", {value = "serious"}) T.wait(20) T.ok("serious: locked", H.mode() == "locked")
  T.emit("tone", {value = "strict"}) T.wait(20) T.ok("strict", H.mode() == "strict")
  T.choose("A gun without a permit", "Consequences only") T.ok("your own choice counts more", H.mode() == "consequences")
end)

-- ---------------------------------------------------------------- losing it
T.case("a ban: a day to hand them in, shorter, over", function()
  world("zero") permit("own", "carry")
  T.emit("gun_ban_set", {days = 10, why = "assault", id = "c1"}) T.wait(20)
  T.ok("everybody is told", law().ban and law().ban.left == 10 and law().ban.why == "Assault" and law().classes.own == "rests" and law().permit.hold == 10, vh.json.encode(law().ban or {}))
  T.ok("with a letter and a date", lettered("A gun ban") and T.sent("date_add") >= 1)
  T.ok("the wallet's gun is locked", law().list[1].state == "locked" and law().now.carried.what == "banned")
  PG.act("fetched") T.wait(20)
  T.ok("handed in: nobody finds it on you", my().ban.handed and law().now.carried == nil and Z.guns[PISTOL], vh.json.encode(law().now))
  W.enrol("calm") for _ = 1, 5 do W.reply(answer(true)) end
  T.ok("the course: two days", L.banDays(my()) == 8, L.banDays(my()))
  T.emit("known", {list = {{name = "Ana", mood = 3}, {name = "Bo", mood = 0}}}) PG.act("vouch") T.wait(1700)
  T.ok("somebody vouches: a day", L.banDays(my()) == 7, L.banDays(my()))
  pass(4) PG.act("cut:court") pass(1.1) T.ok("the court: half of the rest", L.banDays(my()) <= 2, L.banDays(my()))
  fresh() pass(2)
  T.ok("over: the guns are back, the permit is applied for anew", law().ban == nil and lettered("Your gun ban is over") and not L.entry(my(), PISTOL).stored and law().classes.own == "none" and my().course.hand ~= nil, vh.json.encode(law().classes))
end)

T.case("the entry stood still: the ban lasts as much longer, and no more", function()
  world("zero") permit("own") local L = T.need("L")
  T.emit("gun_ban_set", {days = 35, why = "robbery", id = "c9"}) T.wait(20) my().ban.till = my().ban.till - 2 * 1440 my().ban.cut.course = true
  T.emit("gun_ban_set", {more = 5, days = 35, why = "robbery", id = "c9"}) T.wait(20) T.ok("two days off, five days on: 38", L.banDays(my()) == 38 and my().ban.cut.course == true, L.banDays(my()))
  T.emit("gun_ban_set", {good = true, why = "robbery", id = "c9"}) T.wait(20) T.emit("gun_ban_set", {days = 12, exact = true, why = "robbery", id = "c9"}) T.wait(20)
  T.ok("no longer for good, when the entry behind it has an end again", L.banDays(my()) == 12, L.banDays(my()))
  T.emit("gun_ban_lift", {why = "time"}) T.wait(20) T.emit("gun_ban_set", {more = 5, days = 20, why = "robbery", id = "c9"}) T.wait(20) T.ok("over stays over", not L.banned(my()))
end)

T.case("for good, and the ways out", function()
  world("zero") permit("own")
  T.emit("gun_ban_set", {good = true, why = "robbery", id = "c2"}) T.wait(20)
  T.ok("for good", law().ban.till == "good" and law().ban.left == nil and law().permit.hold == 60)
  T.ok("the pardon has its button and its reason", item(PG.pages().ban, "Ask for a pardon").why:find("Stay clean"))
  fresh() T.press("Lift a gun ban now") T.wait(20)
  T.ok("one row ends it, and everything is as before", law().ban == nil and law().classes.own == "valid", vh.json.encode(law().classes))
  T.emit("gun_ban_set", {good = true, why = "x"}) T.wait(20) T.emit("gun_ban_lift", {why = "pardon"}) T.wait(20)
  T.ok("a pardon of the register, too", not L.banned(my()))
  T.emit("gun_ban_set", {days = 9, why = "x"}) T.wait(20) T.toggle("Gun bans", false) T.wait(20)
  T.ok("switched off: over at once", not L.banned(my()))
  T.emit("gun_ban_set", {days = 9, why = "x"}) T.wait(20) T.ok("and none comes", not L.banned(my()))
  T.toggle("Gun bans", true)
end)

T.case("caught during a ban: it begins anew", function()
  world("zero") permit("own")
  T.emit("gun_ban_set", {days = 10, why = "assault"}) T.wait(20) pass(3)
  T.ok("the day is over", my().ban.late and lettered("Your guns"))
  fresh() T.emit("gun_found", {from = "x", searched = true}) T.wait(20)
  local _, o = T.sent("offence")
  T.ok("a crime, and ten days again", o and o.grade == 3 and L.banDays(my()) == 10, vh.json.encode(o or {}) .. " " .. tostring(L.banDays(my())))
end)

T.case("a charge, a verdict, three matters", function()
  world("zero") permit("own", "carry")
  T.emit("offence", {id = "p1", from = "police-supremacy", what = "assault", grade = 2, seen = "officer", violent = true}) T.wait(20)
  T.ok("the permits rest until the verdict", law().classes.own == "rests" and lettered("Your permits rest") and law().permit.hold > 0)
  T.emit("verdict", {id = "p1", what = "assault", result = "free", grade = 2, violent = true}) T.wait(20)
  T.ok("free: back at once", law().classes.own == "valid" and not L.banned(my()))
  T.emit("verdict", {id = "p2", what = "assault", result = "guilty", grade = 2, violent = true}) T.wait(20)
  T.ok("without the register the verdict is the ban", L.banDays(my()) == 10, tostring(L.banDays(my())))
  H.lift("time") T.emit("register", {who = "lucia", entries = {}, convictions = 0, open = 0}) T.wait(20)
  T.emit("verdict", {id = "p3", what = "assault", result = "guilty", grade = 2, violent = true}) T.emit("licence_set", {kind = "gun", suspend = 6}) T.wait(20)
  T.ok("with it the register's own word counts", not L.banned(my()))
  my().contacts = {}
  for i = 1, 3 do T.emit("offence", {id = "q" .. i, from = "x", what = "theft", grade = 2, seen = "officer"}) end T.wait(20)
  T.ok("three matters: an appointment", my().rest and my().rest.kind == "contacts" and lettered("An appointment"))
  PG.act("appointment") T.wait(20) T.ok("and back", law().classes.own == "valid" and my().rest == nil)
end)

T.case("a visit at home during a ban", function()
  world("zero") permit("own")
  T.emit("gun_ban_set", {days = 20, why = "assault"}) T.wait(20) pass(1.2) fresh()
  local function look() T.emit("at_home", {}) T.wait(5100) end
  look() T.ok("a letter first", my().visit and lettered("A visit"), T.effects():sub(1, 200))
  local days = L.banDays(my())
  H.handIn() Z.t = (Z.t // 1440 + 1) * 1440 + 18 * 60 + 10 T.need("pass")() look()
  T.ok("the next evening he rings", T.panel() ~= nil and T.told("about your gun ban"), T.notices())
  T.answer("yes") T.wait(300) T.ok("nothing there: a day less", T.told("takes a day off") and L.banDays(my()) <= days - 1, L.banDays(my()))
  T.answer("bye") fresh() look() T.ok("then he leaves you alone", T.panel() == nil)
  T.toggle("Visits at home during a ban", false) my().visit = nil look() T.ok("switched off nobody comes", my().visit == nil)
end)

-- ---------------------------------------------------------------- places and people
T.case("the range: ten hits, never at people", function()
  world("zero") permit("own")
  my().hits = 0
  Z.x, Z.y = W.nearest("range").x, W.nearest("range").y hold(PISTOL)
  W.range() T.wait(20) T.ok("Cruz greets you", T.told("Cruz Ybarra") and T.panel() ~= nil, T.notices())
  T.answer("go") T.wait(1500) T.answer("go")
  T.ok("three targets", Z.things and #Z.things == 3)
  for i = 1, 10 do Z.things[i % 3 + 1].who.hit = true T.wait(450) end
  T.ok("ten hits are written down", my().hits == 10 and my().visits == 1 and T.told("Ten hits"), my().hits .. " " .. T.notices())
  T.ok("the targets are gone", Z.things[1].who.gone and T.task("range") == nil)
  Z.noThings, Z.things, my().hits = true, nil, 0 W.practise() T.wait(600) T.answer("go")
  for _ = 1, 3 do Z.shoots = true T.wait(450) Z.shoots = false T.wait(300) end
  T.ok("without targets each safe shot counts", T.get("run", "=people").hits >= 3, tostring(T.get("run", "=people") and T.get("run", "=people").hits))
  local a = as({name = "somebody", x = Z.x, y = Z.y + 3}) Z.aim = a T.till(15000, function() return not W.practising() end) Z.aim = nil
  T.ok("aiming at people ends it, the hits count", not W.practising() and T.told("you aimed at people") and my().hits >= 3, T.notices())
end)

T.case("the clerk at the door knows you again", function()
  world("zero") permit("own")
  T.need("cfg").clerk = true
  local shop = W.nearest("gun") Z.x, Z.y = shop.x + 10, shop.y
  T.ok("somebody stands there", T.till(8000, function() return Z.made ~= nil end) and T.get("post", "=people") ~= nil)
  local post = T.get("post", "=people")
  T.ok("beside the road, towards the shop", post and math.abs(S.far(S.pos(post.q.ped), shop) - 14) < 1.5, post and S.far(S.pos(post.q.ped), shop))
  Z.hand = PISTOL W.counter("Walt Denning") T.wait(20) T.ok("first the gun", T.told("Put it away, and I put the coffee on"), T.notices())
  T.answer("put") T.wait(300) T.ok("away", Z.hand == EMPTY and T.told("Better. Now, what is it?")) T.answer("bye") T.wait(300)
  W.counter("Walt Denning") T.wait(20) T.ok("the first time", T.told("Welcome. Walt Denning"), T.notices()) T.shot("the clerk")
  T.answer("permit") T.wait(300) T.ok("which one", T.told("Which one?")) T.answer("carry") T.wait(300) T.answer("protection") T.wait(300) T.answer("none") T.wait(300)
  T.ok("sent from the counter", my().app.carry ~= nil and T.told("It is on its way"), T.notices()) T.answer("bye")
  fresh() W.counter("Walt Denning") T.wait(20) T.ok("he knows you wait", T.told("Still waiting?"), T.notices()) T.answer("bye")
  L.ban(my(), {days = 5, why = "x"}) fresh() W.counter("Walt Denning") T.wait(20) T.ok("and hears of a ban", T.told("I can lock yours away"), T.notices())
  T.answer("give") T.wait(300) T.ok("handed in", my().ban.handed == true) T.answer("bye")
  Z.x = shop.x + 400 T.ok("gone when you leave", T.till(4000, function() return T.get("post", "=people") == nil end))
  Z.noPeople, Z.made, Z.x = true, nil, shop.x + 10 T.set("tryAt", -1e9, "=people") T.ok("nobody can be placed: the door does it", T.till(6000, function() return T.panel() ~= nil and T.told("Gun shop: ") end), T.notices())
end)

T.case("a crew with guns in the car", function()
  world("zero")
  Z.car = as({name = "car", seats = {[-1] = ME, [0] = as({name = "one", armed = true}), [1] = as({name = "two"})}})
  T.ok("an officer finds one of them", H.look().crew == 1, H.look().crew)
end)

-- ---------------------------------------------------------------- the phone
T.case("every page of the site fits, with every gun there is", function()
  world("zero") permit("own")
  for _, g in ipairs(G.list) do Z.guns[g[1]] = true end sweep()
  fresh() T.emit("web_ask", {}) T.emit("docs_ask", {}) T.emit("contacts_ask", {}) T.wait(60)
  local _, v = T.sent("web_site")
  local bad = {}
  local function check(name, list)
    if #list > 80 then bad[#bad + 1] = name .. " has " .. #list end
    for _, it in ipairs(list) do
      if #(it.text or "") > (it.kind == "text" and 500 or 70) or #(it.sub or "") > 90 or #tostring(it.right or "") > 40 or it.open and not v.pages[it.open] then bad[#bad + 1] = name .. ": " .. tostring(it.text) end
    end
  end
  check("home", v.items) for k, list in pairs(v.pages) do check(k, list) end
  T.ok("nothing too long, no link into nowhere", #bad == 0, table.concat(bad, "; "):sub(1, 400))
  local size = #vh.json.encode(v) T.ok("the event stays below 32 KiB", size < 32000, size) T.value("site bytes", size)
  T.ok("all guns on the list", #v.pages.list == #G.list, #v.pages.list)
  local _, d = T.sent("docs") T.ok("the documents", d and #d.list == 2 and #vh.json.encode(d) < 32000, d and #d.list)
  T.ok("the contacts", T.sent("contacts") == 1)
  L.ban(my(), {good = true, why = "robbery"}) check("ban", PG.pages().ban) L.lift(my()) L.ban(my(), {days = 9, why = "robbery"}) check("ban", PG.pages().ban)
  T.ok("during a ban as well", #bad == 0, table.concat(bad, "; "):sub(1, 400))
  local odd = {} for _, a in ipairs({"", "x", "renew:", "renew:x", "answer:own:9", "lost:zz", "cut:x", "enrol:x", "reply:9", "send:none", "begin:x"}) do if not pcall(PG.act, a) then odd[#odd + 1] = a end end
  T.ok("a press that means nothing does nothing", #odd == 0, table.concat(odd, ", "))
end)

T.case("Licence and wallet and Economy show it, and go on alone afterwards", function()
  world()
  T.fakeVh("model_key", function(e) return vh.model_key(e) end) T.fakeVh("model_name", function(k) return vh.model_name(k) end)      -- the others see the real one
  T.set("who", nil) T.set("my", nil) T.need("enter")(ME)
  local drawer = "who_" .. T.need("who")
  T.later(function() vh.store.delete(drawer) end)
  T.set("my", L.fresh()) my().asked, my().met = true, {} H.begin("zero")
  T.part("licence") T.part("economy") T.wait(3500)
  T.need("choose", "=licence")("earn", true) T.wait(200)
  local function wallet() T.emit("licence_ask", {}) T.wait(200) local _, v = T.sent("licence") return v and v.kinds and v.kinds.gun, v end
  H.changed() T.wait(200)
  T.ok("none", wallet() == "none", tostring(wallet()))
  permit("own") T.wait(200) T.ok("granted here: valid there", wallet() == "valid", tostring(wallet()))
  L.ban(my(), {days = 5, why = "assault"}) H.changed() T.wait(200)
  local g, v = wallet() T.ok("a ban: suspended", g == "suspended" and v.permit.hold == 5, tostring(g) .. " " .. vh.json.encode(v and v.permit or {}))
  T.wait(3500) local _, e = T.sent("economy") T.ok("Economy says the same", e and e.papers and e.papers.gun ~= true, vh.json.encode(e and e.papers or {}))
  L.lift(my()) my().permit.own.till = 0 my().clock = 100 H.changed() T.wait(200) T.ok("run out", wallet() == "expired", tostring(wallet()))
  L.ban(my(), {good = true}) H.changed() T.wait(200) T.ok("for good", wallet() == "suspended", tostring(wallet()))
  T.mark() T.need("goodbye")() my().begun = nil T.wait(200)
  T.ok("its dates are out of the Planner", T.sent("date_drop") >= 3, T.sent("date_drop"))
  g, v = wallet() T.ok("Gun permits goes: nothing of the ban stays", g == "valid", tostring(g) .. " " .. vh.json.encode(v and v.permit or {}) .. " " .. vh.json.encode(law().permit or {}))
end)

T.case("the other character in the middle of an application", function()
  world("zero") permit("own")
  W.counter("Walt Denning") T.wait(20) T.answer("permit") T.wait(300) T.answer("carry") T.wait(300) T.answer("protection") T.wait(300)
  T.ok("the last question", T.told("Any convictions?"), T.notices())
  T.need("save")()
  T.fakeVh("model_name", function() return "Jason" end)
  T.emit("player_spawned", {}) T.wait(60)
  if my().begun ~= "zero" then H.begin("zero") end L.grant(my(), "own") my().course.hand, my().hits = 0, 10      -- he could apply himself
  local cash = T.purse()
  if T.panel() then T.answer("none") T.wait(400) end
  T.ok("he does not pay for her, and has not applied", T.need("who") == "jason" and T.purse() == cash and next(my().app) == nil, "$" .. cash - T.purse())
  T.fakeVh("model_name", function() return "Lucia" end) T.need("enter")(ME) T.need("_ENV").vh.store.delete("who_jason")
end)

T.case("two people, two drawers", function()
  world("zero") permit("own")
  T.need("save")()
  T.fakeVh("model_name", function() return "Jason" end)
  T.need("enter")(ME) T.ok("Jason has his own", my().begun == nil and T.need("who") == "jason")
  T.fakeVh("model_name", function() return "Lucia" end)
  T.need("enter")(ME) T.ok("and Lucia has hers back", my().begun == "zero" and L.valid(my(), "own"))
  vh.store.delete("who_jason")
end)

-- ---------------------------------------------------------------- ends that cost something for nothing
local function played()                            -- who was played last is a word in the store: it is put back as it was
  local store = T.need("_ENV").vh.store
  local was = store.get("played", nil)
  T.later(function() if was == nil then store.delete("played") else store.set("played", was) end end)
end
T.case("in a mission the days stand, and no letter comes", function()
  world("zero") permit("own")
  my().permit.own.till = my().clock + 600
  local clock = my().clock
  Z.mission = "x" fresh() pass(1)
  T.ok("the clock of the permits stands", my().clock == clock, my().clock - clock)
  T.ok("nothing runs out meanwhile, and nobody writes", not lettered("has run out") and not T.told("has run out") and my().permit.own.told == nil, T.notices())
  Z.mission = nil pass(0.5)
  T.ok("after it the days go on, and the letter comes", my().clock - clock == 720 and lettered("has run out"), my().clock - clock)
end)

T.case("while the other one is played, her days wait, and her dates leave the Planner", function()
  world("zero") permit("own", "carry") played()
  T.emit("gun_ban_set", {days = 10, why = "assault", id = "c1"}) T.wait(20)
  T.need("pass")() T.need("save")()
  local clock = my().clock
  T.fakeVh("model_name", function() return "Jason" end)
  T.mark() T.emit("player_spawned", {}) T.wait(60)
  T.ok("he is played, and her dates are gone", T.need("who") == "jason" and T.sent("date_drop") >= 3, T.sent("date_drop"))
  pass(2.5)
  T.fakeVh("model_name", function() return "Lucia" end)
  fresh() T.emit("player_spawned", {}) T.wait(60) T.need("pass")() T.wait(20)
  local _, d = T.sent("date_add")
  T.ok("she is back, and no day went by for her", T.need("who") == "lucia" and my().clock == clock and not my().ban.late and not lettered("The day to hand them in is over"), my().clock - clock)
  T.ok("her day to hand the guns in stands in the Planner again", d and d.id == "hand_in", vh.json.encode(d or {}))
  T.need("_ENV").vh.store.delete("who_jason")
end)

T.case("a load takes no more than a day from the clock, and nobody is paid to fetch nothing", function()
  world("zero") permit("own")
  pass(0.5) pass(2.5)
  local kept = T.need("_ENV").vh.store.get("who_lucia", nil)
  T.ok("days without anything new: the clock is in the store all the same", type(kept) == "table" and my().clock - (kept.clock or 0) <= 1440, type(kept) == "table" and my().clock - (kept.clock or 0) or "nothing")
  T.emit("gun_ban_set", {days = 10, why = "assault", id = "c1"}) T.wait(20)
  for _, e in pairs(my().guns) do e.stored = true end
  local cash = T.purse()
  PG.act("fetched") T.wait(20)
  T.ok("nothing to fetch: nothing paid, and it counts as handed in", T.purse() == cash and my().ban.handed == true, "$" .. cash - T.purse())
end)

T.case("the range: a run that a mission breaks off is not paid twice", function()
  world("zero") permit("own")
  Z.x, Z.y = W.nearest("range").x, W.nearest("range").y hold(PISTOL)
  local cash, fee = T.purse(), S.cost(15)
  W.practise() T.wait(600) T.answer("go")
  T.ok("paid once", cash - T.purse() == fee and W.practising(), "$" .. cash - T.purse())
  Z.mission = "x" T.wait(500) Z.mission = nil
  T.ok("a mission breaks it off: the fee counts for the next ten, and it says so", not W.practising() and my().rangePaid == true and T.told("your fee counts for the next ten"), T.notices())
  W.range() T.wait(20) local p = T.panel() T.ok("Cruz shows that it is paid", p and p.options[1].right == "paid", p and p.options[1].right)
  T.answer("go") T.wait(600) T.answer("go")
  T.ok("the next run costs nothing", W.practising() and cash - T.purse() == fee, "$" .. cash - T.purse())
  Z.x = Z.x + 60 T.wait(500)
  T.ok("you walk away: that run is used up", not W.practising() and my().rangePaid == nil and T.told("You left"), T.notices())
  Z.x = Z.x - 60 W.practise() T.wait(600)
  T.ok("and the one after it is paid again", W.practising() and cash - T.purse() == 2 * fee, "$" .. cash - T.purse())
end)

T.case("how long a permit is valid is a setting", function()
  world("zero") T.later(function() L.VALID = 28 end)
  T.ok("28 days, as before", L.VALID == 28 and T.need("cfg").valid == 28, L.VALID)
  T.slide("A permit is valid for", 14) permit("own")
  T.ok("14 days: a permit given now runs out in 14, without a restart", math.abs(L.left(my(), my().permit.own.till) - 14) < 0.01, L.left(my(), my().permit.own.till))
  T.slide("A permit is valid for", 28)
end)

-- ---------------------------------------------------------------- in the real game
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
    c.long = took * 1000 / i > 60                  -- pictures so long that a timer is due in most of them: then the usual one says nothing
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
  world("zero") permit("own", "carry")
  for i = 1, 8 do Z.people[i] = as({name = "passer " .. i, x = Z.x + 12 + i * 4, y = Z.y}) end
  T.wait(1300)
  local c = meter()
  c.run(10) c.told("eight people near, nothing in your hand")
  T.ok("nothing in the hand: nothing is written to the save", c.writes == 0, c.writes .. " writes in ten seconds")
  local empty = c.natives / c.s
  hold(PISTOL) T.wait(300)
  c.run(10) c.told("the same street with a pistol in your hand")
  T.ok("the pistol was in the hand while it was counted", Z.hand == PISTOL, string.format("%X", Z.hand))
  T.ok("a gun in the hand: the save is not written in every look", c.writes <= 2, c.writes .. " writes in ten seconds")
  T.ok("and the game is asked under 130 times a second (113 on 2026-12-26)", c.natives / c.s <= 130, c.natives / c.s)
  T.ok("the usual picture asks the game nothing", c.usual == 0 or c.long, c.usual .. " natives in the usual picture")
  T.value("natives a second, empty hand and pistol", string.format("%.0f and %.0f", empty, c.natives / c.s))
end)

T.case("measured: putting a gun away (V2)", function()
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local before = vh.weapon(ped)
  local key
  for _, g in ipairs(G.list) do if vh.native("WEAPON::HAS_PED_GOT_WEAPON", ped, g[1], 0, false) == true then key = g[1] break end end
  if not key or vh.mission() ~= false then return T.skip("a gun of your own is needed, outside a mission", "V2 stays open") end
  T.later(function() vh.native("WEAPON::SET_CURRENT_PED_WEAPON", ped, before or EMPTY, true, 0, false, false, 0) end)
  vh.native("WEAPON::SET_CURRENT_PED_WEAPON", ped, key, true, 0, false, false, 0)
  if not T.till(2000, function() return hands.key(ped) == key end) then return T.skip("the gun could not be drawn", "V2 stays open") end
  T.wait(600) T.shot("before it is put away")
  local at, ms = vh.ticks(), nil
  hands.put(ped)
  for _ = 1, 40 do if hands.key(ped) == nil then ms = vh.ticks() - at break end T.wait(50) end
  T.wait(1500)
  local stays = hands.key(ped) == nil
  T.shot("after it")
  T.value("ms until it is away", ms or -1)
  vh.log(string.format("measure: V2 putting a gun away, test, on foot: %s ms, stays away %s: %s", tostring(ms), tostring(stays), ms and stays and "yes" or "no"))
  T.game("one call puts it away, and it stays away", ms ~= nil and stays, tostring(ms) .. " ms")
  T.game("the gun is still yours", vh.native("WEAPON::HAS_PED_GOT_WEAPON", ped, key, 0, false) == true)
end)

T.case("measured: shops and ranges beside a road (V5)", function()
  local near, all, asked, far = 0, 0, 0, {}      -- the game knows a road only round you (2026-12-25: one of 32 from one place)
  local here = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  for _, p in ipairs(W.PLACES) do
    if p.kind ~= "police" then
      all = all + 1
      local r = vh.road_near({x = p.x, y = p.y, z = p.z}, 120)
      local d = r and S.far(r, p)
      local close = S.far(p, here) < 300
      if close then asked = asked + 1 end
      if d and d <= 120 then near = near + (close and 1 or 0) elseif close then far[#far + 1] = p.name .. " " .. (d and math.floor(d) .. " m" or "no road") end
      vh.log(string.format("measure: V5 %s (%s): road %s m away: %s", p.name, p.kind, d and string.format("%.0f", d) or "?", d and d <= 120 and "yes" or "no"))
    end
    if all % 8 == 0 then T.wait(20) end
  end
  T.ok("24 shops and 8 ranges", all == 32, all)
  T.value("places beside a road", near .. " of " .. asked .. " within 300 m")
  T.game("each one round you has a road close by", near == asked, table.concat(far, ", "))
end)
