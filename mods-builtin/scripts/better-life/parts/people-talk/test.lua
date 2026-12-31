-- Test of People answer (docs/mod-tests.md): each thing people answer to, the pauses, the memory, and what happens when a voice
-- does not have the line. The lines themselves are the release test's part "voices": here vh.say only notes what was asked for.
local TURN, WANDER = "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::TASK_WANDER_STANDARD"
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local s                                            -- the situation: where, how fast, the weather, what the voice knows
local function person()
  local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 4, z = 0})
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), at, 0)
  if not e then T.skip("a person for this case", "the game made none: experimental spawning is off") return end
  T.later(function() vh.delete(e) end)
  return e
end
-- The mod looks for something to say every five seconds. Has it looked while the test was still setting the scene, four seconds are too few
-- (seen in the game on 2026-12-25): it looks at once.
local function told(ms, fn) T.set("nextRemark", 0) return T.till(ms, fn) end
local function begin()
  while T.panel() do T.answer(nil, "closed") end
  local q, w = person(), nil
  if not q then return end
  w = {q = q, asked = {}, speed = 0.0, touch = false, stars = 0, rain = 0.0, hour = 12, health = 200, foot = true, talking = false, knows = true}
  s = w
  for name, v in pairs({minds = {}, order = {}, heard = {}, turned = {}, attacks = {}, people = {}, peopleAt = -99999, nextWord = 0, nextRemark = 0, bleeding = 0, bleedAt = -99999, busy = false, menuOpen = false}) do
    local was = T.need(name) T.set(name, v) T.later(function() T.set(name, was) end)
  end
  T.set("aimAt", nil) T.set("panel", nil)
  local cfg = T.need("cfg")                        -- in the bundle a stand-in without pairs: name by name
  local function put(k, v) local was = cfg[k] cfg[k] = v T.later(function() cfg[k] = was end) end
  for what in pairs(T.need("SAY")) do put("on_" .. what, true) end
  for _, what in ipairs({"admired", "shunned", "news", "dog", "clothes", "masked", "wreck", "bloody", "tipsy", "filthy"}) do put("on_" .. what, false) end      -- each has its own case
  T.set("lastOf", {}) T.set("open", nil) w.put = put
  put("glance", false) put("cower", false)         -- cases of their own
  put("often", 100) put("pause", 10) put("text", true) put("fast", 55)
  local function is(e) return e == w.q end
  T.fakeVh("nearby_people", function() return {w.q} end)
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("paused", function() return w.paused == true end)
  T.fakeVh("aimed_entity", function() return w.aims and w.q or nil end)
  T.fakeVh("say", function(e, line) w.asked[#w.asked + 1] = line; w.talking = w.knows; return true end)
  T.fakeVh("speaking", function() return w.talking end)
  T.fakeVh("story_person", function() return w.tale == true end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return is(e) and {x = 0, y = w.far or 3, z = 0} or {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("ENTITY::IS_ENTITY_A_PED", true) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function() return w.story == true end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return is(e) and w.dead == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("ENTITY::IS_ENTITY_TOUCHING_ENTITY", function() return w.touch end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return w.health end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake("PED::IS_PED_HUMAN", function() return not w.animal end) T.fake("PED::IS_PED_IN_COMBAT", function() return w.fights == true end)
  T.fake("PED::IS_PED_ON_FOOT", function(e) return is(e) or w.foot end) T.fake("PED::IS_PED_USING_ANY_SCENARIO", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return not w.foot and me() or nil end)       -- only asked whether there is a car
  T.fake("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", 70.0)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end)
  for _, t in ipairs({TURN, WANDER, "TASK::CLEAR_PED_TASKS"}) do T.fake(t, nil) end
  T.later(function() T.till(2500, function() return not T.need("busy") end) end)      -- a line that was asked for is still being looked at
  T.mark()
  return w
end
local function said() return table.concat(s.asked, ", ") end
-- One situation: set it up, wait, look at the line; `line` nil: nobody may say anything.
local function answers(name, line, setup, ms)
  T.case(name, function()
    if not begin() then return end
    setup(s)
    if line then T.till(ms or 3000, function() return #s.asked > 0 end) else T.wait(ms or 3000) end
    T.ok(name, s.asked[1] == line, "asked for: " .. (said() == "" and "nothing" or said()))
  end)
end
answers("nothing happens: nobody speaks", nil, function() end)
answers("you run into them", "bumped", function(w) w.speed, w.touch = 3.0, true end)
answers("you only stand beside them", nil, function(w) w.touch = true end)
answers("you aim at them", "beg", function(w) w.aims = true end)
answers("too far away to notice", nil, function(w) w.aims, w.far = true, 25 end)
answers("the police want you", "call_police", function(w) w.stars = 2 end)
answers("one star is nothing", nil, function(w) w.stars = 1 end)
answers("you are hurt", "shocked", function(w) w.health = 70 end)
answers("it rains", "curse", function(w) w.rain = 0.6 end)
answers("deep in the night", "greet_evening", function(w) w.hour = 3 end)
answers("a fast car that stands there", "nice_car", function(w) w.foot = false end)
answers("the same car driving by", nil, function(w) w.foot, w.speed = false, 20.0 end)
answers("never in a mission", nil, function(w) w.mission, w.stars, w.aims = true, 3, true end)
answers("never in a pause", nil, function(w) w.paused, w.stars = true, 3 end)
answers("not the people of the story", nil, function(w) w.story, w.stars = true, 3 end)
answers("nor somebody made for the story, in free roam", nil, function(w) w.tale, w.stars = true, 3 end)
answers("not an animal", nil, function(w) w.animal, w.stars = true, 3 end)
answers("not somebody who fights you", nil, function(w) w.fights, w.stars = true, 3 end)
answers("not over the game's own line", nil, function(w) w.talking, w.stars = true, 3 end)

T.case("held up from close by", function()
  if not begin() then return end
  s.aims = true
  told(2000, function() return T.sent("person_said") == 1 end)
  s.talking = false                                -- the first line is over, the gun is still there
  T.till(6000, function() return #s.asked > 1 end)
  T.ok("first they beg, then they are scared", said() == "beg, scared_loud", said())
end)
T.case("the game wants something of them by now", function()
  if not begin() then return end
  local how T.fakeVh("story_person", function() return how ~= nil, how end)
  T.mark() how = "now" T.need("back")(s.q) T.ok("what it told them stays", T.called("TASK::CLEAR_PED_TASKS") == 0 and T.called(WANDER) == 0)
  how = nil T.need("back")(s.q) T.ok("else they walk on", T.called("TASK::CLEAR_PED_TASKS") == 1 and T.called(WANDER) == 1)
end)
T.case("the horn key", function()
  if not begin() then return end
  T.need("honk")() T.ok("on foot it does nothing", #s.asked == 0, said())
  s.foot, s.speed = false, 5.0
  T.need("honk")() T.ok("from the car somebody steps aside", said() == "dodge", said())
end)
T.case("saved from an attacker", function()
  if not begin() then return end
  T.need("attacks").x = {by = s.q, on = s.q, at = vh.ticks()}
  T.fake("PED::IS_PED_RAGDOLL", true) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", true)
  T.till(3000, function() return #s.asked > 0 end) T.wait(900)
  T.ok("they thank you", s.asked[1] == "thanks", said())
  T.ok("and think better of you", T.need("minds")[tostring(s.q)].mood == 4, tostring(T.need("minds")[tostring(s.q)].mood))
end)
T.case("two attackers at once", function()       -- the first one is still up: the other one's victim thanks you all the same
  if not begin() then return end
  local other = person()
  if not other then return end
  local list = T.need("attacks")
  for i = 1, 6 do list["still up " .. i] = {by = s.q, on = s.q, at = vh.ticks()} end
  list.down = {by = other, on = s.q, at = vh.ticks()}
  T.fake("PED::IS_PED_RAGDOLL", function(e) return e == other end) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", true)
  T.till(3000, function() return #s.asked > 0 end)
  T.ok("they thank you", s.asked[1] == "thanks", said())
end)
T.case("they remember you", function()
  for _, c in ipairs({{3, "greet_friendly"}, {-3, "insult"}}) do
    if not begin() then return end
    T.need("minds")[tostring(s.q)] = {mood = c[1], at = -999999, since = -999999}
    T.till(3000, function() return #s.asked > 0 end)
    T.ok("an opinion of " .. c[1], s.asked[1] == c[2], said())
    T.ok("they turn to you", T.called(TURN) == 1)
    T.wait(3500)
    T.ok("and go their way again", T.called(WANDER) == 1)
  end
end)
T.case("the talk menu's word counts", function()
  if not begin() then return end
  T.emit("talked", {what = "insult", mood = -2, who = tostring(s.q)}) T.wait(300)
  local m = T.need("minds")[tostring(s.q)]
  T.ok("the opinion is taken over", m and m.mood == -2, tostring(m and m.mood))
  T.emit("talked", {what = "greet"}) T.emit("talked", {who = 5, mood = "x"}) T.wait(300)
  T.ok("a broken event changes nothing", #T.need("order") == 1, #T.need("order") .. " people")
end)
T.case("a voice without the line", function()
  if not begin() then return end
  s.knows, s.aims = false, true
  T.till(5000, function() return T.panel() ~= nil end)
  T.ok("two tries, not more", said() == "beg, scared_loud", said())
  T.ok("then it is written", T.panel() ~= nil and T.panel().kind == "talk")
  T.ok("and told to other mods without a line", T.sent("person_said") >= 1)
  T.answer(nil, "timeout")
end)
T.case("lines that were never heard", function()
  if not begin() then return end
  T.need("heard").beg = {0, 8}
  s.aims = true
  T.till(3000, function() return #s.asked > 0 end)
  T.ok("eight times silent: not asked again", s.asked[1] == "scared_loud", said())
  T.press("Learn the lines anew")
  T.ok("until you want it", next(T.need("heard")) == nil or T.need("heard").beg == nil)
end)
T.case("a switch that is off", function()
  if not begin() then return end
  T.need("cfg").on_wanted = false
  s.stars = 3 T.wait(3000)
  T.ok("nobody says anything about the police", #s.asked == 0, said())
end)
T.case("rare", function()
  if not begin() then return end
  s.stars = 2
  told(4000, function() return T.sent("person_said") == 1 end) s.talking = false
  T.wait(15000)
  T.ok("the same person not twice in a short time", #s.asked == 1, said())
end)
-- What stands in the world all the time is one of several remarks: every case switches on its own, and says it again and again, for
-- in the bundle Street life and City news tell the real thing as well.
local function sees(name, what, line, setup, ms)
  T.case(name, function()
    if not begin() then return end
    s.put("on_" .. what, true)
    local every = setup(s)
    T.till(ms or 4000, function() if every then every() end return T.sent("person_said") > 0 end)
    local _, v = T.sent("person_said")
    if line == nil then T.ok(name, v == nil, v and v.what) return end
    T.ok(name, v ~= nil and v.what == what and (line == false or s.asked[1] == line), (v and v.what or "nothing") .. ", " .. said())
    if T.panel() then T.shot("people-answer-" .. what) T.answer(nil, "timeout") end
  end)
end
local function area(v) return function() return function() T.emit("area_name", {area = "Testville", value = v, known = true}) end end end
sees("this part of town likes you", "admired", "greet_friendly", area(80))
sees("this part of town fears you", "shunned", "scared", area(10))
sees("nobody knows you here", "admired", nil, area(50))
sees("the dog beside you", "dog", false, function() return function() T.emit("with", {from = "pet", kind = "pet", n = 1, seats = 1, names = {"Rex"}}) end end)
sees("no dog, no word about it", "dog", nil, function() return function() T.emit("with", {from = "pet", kind = "pet", n = 0, seats = 0, names = {}}) end end)
sees("a car in pieces", "wreck", false, function(w) w.foot = false T.fake("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", 40.0) T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", 0.3) end)
sees("a whole one", "wreck", nil, function(w) w.foot = false T.fake("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", 40.0) T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", 0.95) end)
T.case("new clothes, a mask", function()
  if not begin() then return end
  local look, wears = {jacket = true}, {"a", "b"}
  T.fakeVh("outfit", function() return look end) T.fakeVh("wears", function() return wears end)
  local worn, see = T.need("worn"), T.need("wardrobe")
  T.keep(worn) worn.sign, worn.mask, worn.changed = nil, nil, -999999
  see() see() T.ok("the same clothes are no news", worn.changed == -999999, worn.changed)
  wears = {"a", "c"} see() T.ok("other clothes are noticed", worn.changed > 0, worn.changed)
  s.put("on_clothes", true) told(4000, function() return T.sent("person_said") > 0 end)
  local _, v = T.sent("person_said") T.ok("and somebody says so", v and v.what == "clothes", v and v.what)
  look = {mask = true} see() T.ok("a mask", worn.mask == true) look = {mask = true, uniform = "fire"} see() T.ok("a firefighter's is none", not worn.mask)
end)
T.case("the news of the day", function()
  if not begin() then return end
  s.put("on_news", true)
  T.need("papers").list = {} T.emit("headlines", {list = {}}) T.wait(60) T.ok("without news nobody has any", T.need("headline")() == nil)
  local list = {{text = "A safe was found on a roof", kind = "crime", area = "Testville", day = 1}, {text = "The bridge is closed", kind = "traffic", area = "Testville", day = 1}}
  told(4000, function() T.emit("headlines", {list = list}) return T.sent("person_said") > 0 end)
  local _, v = T.sent("person_said") T.ok("somebody has read it", v and v.what == "news", v and v.what)
  T.need("papers").list, T.need("papers").next = list, 0
  local one, two = T.need("SAY").news.text()[1], T.need("SAY").news.text()[1]
  T.ok("first the one, then the other", one:find("safe", 1, true) ~= nil and two:find("bridge", 1, true) ~= nil, one .. " / " .. two)
end)
T.case("a word back", function()
  if not begin() then return end
  T.key("Answer them: friendly") T.wait(100) T.ok("nobody has said anything yet", T.told("Nobody has said anything") and #s.asked == 0, T.notices())
  s.stars = 2 told(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars = false, 0
  local key = tostring(s.q)
  T.key("Answer them: friendly") T.ok("your own voice says it", T.till(500, function() return s.asked[2] == "thanks" end), said()) s.talking = false
  told(5000, function() return T.sent("person_said") == 2 end) local _, v = T.sent("person_said")
  T.ok("they answer it, and like you more", v.what == "kindly" and T.need("minds")[key].mood == 1, v.what .. ", " .. T.need("minds")[key].mood)
  T.wait(60) _, v = T.sent("talked") T.ok("other mods hear it", v and v.what == "kindly" and v.who == key, v and v.what)
  T.key("Answer them: friendly") T.wait(200) T.ok("one word is enough", T.sent("person_said") == 2)
end)
T.case("a cheeky one", function()
  for _, c in ipairs({{0, -1, "a stranger minds it"}, {2, 2, "a friend takes a joke"}}) do
    if not begin() then return end
    s.stars = 2 told(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars = false, 0
    local m = T.need("minds")[tostring(s.q)] m.mood = c[1]
    T.key("Answer them: cheeky") T.wait(300) s.talking = false told(5000, function() return T.sent("person_said") == 2 end) T.wait(100)
    T.ok(c[3], select(2, T.sent("person_said")).what == "cheeky" and m.mood == c[2], m.mood)
  end
  if not begin() then return end
  s.stars = 2 told(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars, s.far = false, 0, 20
  T.key("Answer them: cheeky") T.wait(100) T.ok("too far away for a word", T.told("Nobody has said anything"), T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- the horn, and more than two words back
T.case("the game's own horn", function()
  local w = begin() if not w then return end
  w.foot, w.speed = false, 5.0 w.put("horn_own", true) w.put("often", 0)
  T.fake("PAD::IS_CONTROL_PRESSED", function(pad, control) return control == vh.joaat("INPUT_VEH_HORN") and w.horn == true end)
  T.wait(1500) T.ok("no horn, no answer", #w.asked == 0, said())
  w.horn = true T.till(3000, function() return #w.asked > 0 end) T.ok("they mind the horn", w.asked[1] == "dodge", said())
  T.wait(1500) T.ok("held down it counts once", #w.asked == 1, said())
end)
local function tone(what, mood, pick, runs)          -- they said WHAT, you choose PICK -> the panel after it
  local w = begin() if not w then return end
  local E = T.need("_ENV") local was = E.vh.better T.later(function() E.vh.better = was end)
  E.vh.better = {running = function(id) return runs and id == "conversations" or false end}
  w.put("often", 0) T.set("open", {p = w.q, what = what, till = vh.ticks() + 8000}) T.need("mind")(w.q).mood = mood
  T.need("words")() T.wait(60)
  if pick then T.answer(pick) T.wait(1500) end
  return w, T.panel()
end
local function feels() return T.need("mind")(s.q).mood end
T.case("five ways to answer", function()
  local w, p, _ = tone("rain", 0) if not w then return end
  T.ok("five of them", p and #p.options == 5, p and #p.options or "no panel")
  _, p = tone("bumped", -1, "sorry") T.ok("sorry after you ran into them", feels() == 1 and p and #p.options == 2, feels() .. ", " .. (p and p.text or "no panel"))
  T.answer("ask") T.wait(200) p = T.panel() T.ok("they tell you how it is here", p and #p.text > 5 and #p.options == 0, p and p.text or "no panel")
  _, p = tone("bumped", 0, "kindly") T.ok("you did not mean it: nobody calls you nice for that", p and (p.text:find("all right", 1, true) or p.text:find("No harm done", 1, true)) ~= nil, p and p.text or "no panel")
  _, p = tone("rain", 0, "cheeky") T.ok("cheeky to a stranger", feels() == -1 and p and #p.options == 0, tostring(feels()))
  _, p = tone("rain", 2, "cheeky") T.ok("a friend takes it", feels() == 2 and p and #p.options == 2, tostring(feels()))
  _, p = tone("held", -2, "joke") T.ok("no jokes after a hold-up", feels() == -3, tostring(feels()))
  _, p = tone("friend", 1, "kindly", true) T.ok("with Conversations you can really talk", p and #p.options == 3, p and #p.options or "no panel")
  T.mark() T.answer("talk") T.wait(100) local c, v = T.sent("talk_start") T.ok("it takes over", c == 1 and v.who == tostring(s.q), tostring(v and v.who))
  tone("rain", 0) T.answer(nil, "closed") T.wait(1500) T.ok("saying nothing costs nothing", feels() == 0 and not T.panel(), tostring(feels()))
end)
-- What they do: glance.lua and cower.lua. Their timers run by themselves, so the cases call the step with a clock of their own.
local function doing()                             -- somebody who may be asked: a model name and a number of their own
  local w = begin()
  if not w then return end
  w.model, w.name, w.at, w.gun, w.heading, w.dice = 0, "a_m_y_test", {x = 0, y = 4, z = 0}, false, 0.0, 100
  local env = T.need("_ENV", "=glance") local real = math
  env.math = setmetatable({random = function() return w.dice end}, {__index = math}) T.later(function() env.math = real end)
  T.fakeVh("model_key", function(e) return e == w.q and w.model or 1 end) T.fakeVh("model_name", function() return w.name, "ped" end)
  T.fakeVh("weapon", function(e) if e == w.q then return w.armed and 77 or 0x5595784F end return w.gun and 77 or 0x5595784F end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == w.q and {x = w.at.x, y = w.at.y, z = w.at.z} or {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return w.heading end) T.fake("PED::IS_PED_USING_SCENARIO_HASH", function(_, h) return w.sells ~= nil and h == vh.joaat(w.sells) end)
  for _, t in ipairs({"TASK::TASK_HANDS_UP", "TASK::TASK_FLEE_PED", "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"}) do T.fake(t, nil) end
  w.put("glance", false) w.put("cower", false) T.wait(50) T.set("people", {w.q})
  local cower, glance = T.need("cower"), T.need("glance") cower.forget() glance.forget() T.later(function() cower.forget() glance.forget() end)
  w.clock = vh.ticks()
  function w.aim(ms) w.put("cower", true) w.aims = true for _ = 1, ms // 100 do w.clock = w.clock + 100 cower.tick(w.clock) end w.put("cower", false) end
  function w.lower(ms) w.put("cower", true) w.aims = false for _ = 1, ms // 100 do w.clock = w.clock + 100 cower.tick(w.clock) end w.put("cower", false) end
  function w.anew() cower.forget() T.set("minds", {}) w.aims = false T.mark() end
  function w.look() w.put("glance", true) glance.tick(w.clock) w.put("glance", false) end
  return w
end
local HANDS, FLEE = "TASK::TASK_HANDS_UP", "TASK::TASK_FLEE_PED"
T.case("hands up, or they run", function()
  local w = doing() if not w then return end
  w.at.y = 10
  w.aim(700) T.ok("0.6 s: nothing yet", T.called(HANDS) == 0) w.aim(100) T.ok("0.7 s: the hands", T.called(HANDS) == 1 and T.called(FLEE) == 0, T.called(HANDS))
  for _, m in ipairs({{44, 1, 0}, {45, 0, 1}, {84, 0, 1}, {85, 0, 0}, {-1, 0, 0}, {199, 0, 0}}) do
    w.anew() w.model = m[1] w.aim(1000) T.ok("a look with the number " .. m[1], T.called(HANDS) == m[2] and T.called(FLEE) == m[3], T.called(HANDS) .. " hands, " .. T.called(FLEE) .. " ran")
  end
  w.anew() w.model, w.at.y = 60, 4.9 w.aim(1000) T.ok("4.9 m: always the hands", T.called(HANDS) == 1 and T.called(FLEE) == 0)
  w.anew() w.at.y = 5 w.aim(1000) T.ok("5 m: as they are", T.called(FLEE) == 1)
  w.anew() w.model, w.at.y = 0, 14.9 w.aim(1000) T.ok("14.9 m", T.called(HANDS) == 1) w.anew() w.at.y = 15 w.aim(1000) T.ok("15 m: too far", T.called(HANDS) == 0)
  w.anew() w.model, w.at.y = 90, 10 w.aim(1000) w.at.y = 3 w.aim(300) T.ok("whoever scolded puts the hands up from close by", T.called(HANDS) == 1)
end)
T.case("the gun goes down again", function()
  local w = doing() if not w then return end
  w.at.y = 10 w.aim(1000) T.mark() w.aim(5000) T.ok("the hands stay up as long as the gun is there", T.called(HANDS) == 1, T.called(HANDS))
  T.mark() w.lower(2900) T.ok("2.9 s: they do not trust it yet", T.called(WANDER) == 0) w.lower(200) T.ok("after three seconds they walk on", T.called(WANDER) == 1 and T.called("TASK::CLEAR_PED_TASKS") == 1 and T.need("cower").count() == 0, T.called(WANDER))
  T.mark() w.aim(1500) T.ok("decided once for each person", T.called(HANDS) == 0 and T.called(FLEE) == 0)
  w.anew() w.model = 50 w.aim(1000) T.mark() w.lower(13000) T.ok("whoever runs runs on", T.called(WANDER) == 0) w.lower(2000) T.ok("and is let go later", T.called(WANDER) == 1)
  w.anew() w.model = 90 w.aim(1000) w.lower(4000) T.ok("whoever only scolded got no order, and none is taken back", T.called(WANDER) == 0 and T.called("TASK::CLEAR_PED_TASKS") == 0)
  w.anew() w.model = 0 w.aim(1000) w.mission = true w.put("cower", true) T.need("cower").tick(w.clock) T.ok("a mission: given back at once", T.need("cower").count() == 0 and T.called(WANDER) == 1)
end)
T.case("whom it leaves alone", function()
  local w = doing() if not w then return end
  w.at.y = 10
  local function none(name, set, back) w.anew() set() w.aim(1000) T.ok(name, T.called(HANDS) == 0 and T.called(FLEE) == 0, w.name) back() end
  for _, m in ipairs({"s_m_x_vc_policeambient_00", "s_m_y_guard_01", "s_m_y_security_01", "g_m_y_test_01", "cs_somebody", "s_f_y_shopkeeper_01", "s_m_y_swat_01", "s_m_y_bartender_01"}) do none(m, function() w.name = m end, function() w.name = "a_m_y_test" end) end
  none("somebody armed", function() w.armed = true end, function() w.armed = nil end)
  none("somebody behind a counter", function() w.sells = "stand_shopkeeper" end, function() w.sells = nil end)
  none("somebody of a mission", function() w.story = true end, function() w.story = false end)
  none("somebody of the story", function() w.tale = true end, function() w.tale = nil end)
  none("somebody in a fight with you", function() w.fights = true end, function() w.fights = false end)
  none("somebody of another mod", function() T.emit("person_held", {who = tostring(w.q), on = true, from = "x"}) T.wait(60) end, function() T.emit("person_held", {who = tostring(w.q), on = false, from = "x"}) T.wait(60) end)
  none("the dead", function() w.dead = true end, function() w.dead = nil end)
  w.anew() w.aim(1000) T.ok("and an ordinary one after all that", T.called(HANDS) == 1)
  w.anew() w.aims = true for _ = 1, 10 do w.clock = w.clock + 100 T.need("cower").tick(w.clock) end T.ok("the row off: nobody", T.called(HANDS) == 0)
end)
T.case("a look at you", function()
  local w = doing() if not w then return end
  local G = T.need("glance")
  for _, c in ipairs({{{}, 4}, {{dressed = true}, 20}, {{stars = true}, 25}, {{gun = true}, 35}, {{gun = true, stars = true, dressed = true}, 35}}) do T.ok("the chance is " .. c[2] .. " %", G.chance(c[1]) == c[2], G.chance(c[1])) end
  local function look(dice) G.forget() T.set("turned", {}) T.mark() w.dice = dice w.look() return T.called(TURN) end
  T.ok("4 of 4 %: they turn for a moment", look(4) == 1 and T.last(TURN, 3) == 1200, T.last(TURN, 3)) T.ok("5: they do not", look(5) == 0)
  w.gun = true T.ok("a gun in your hand", look(35) == 1 and look(36) == 0) w.gun = false w.stars = 1 T.ok("stars", look(25) == 1 and look(26) == 0) w.stars = 0
  T.need("worn").uniform = true T.ok("a uniform", look(20) == 1 and look(21) == 0) T.need("worn").uniform = nil
  look(1) T.set("turned", {}) w.clock = w.clock + 59000 T.mark() w.look() T.ok("the same person not again within a minute", T.called(TURN) == 0) w.clock = w.clock + 2000 w.look() T.ok("then again", T.called(TURN) == 1)
  w.speed = 1.2 T.ok("whoever walks is not stopped", look(1) == 0) w.speed = 0.0
  w.at.y = 2.9 T.ok("too close", look(1) == 0) w.at.y = 9.1 T.ok("too far", look(1) == 0) w.at.y = -5 T.ok("behind your back", look(1) == 0) w.at.y = 5
  w.heading = math.pi T.ok("you look the other way", look(1) == 0) w.heading = 0.0
  T.fake("PED::IS_PED_USING_ANY_SCENARIO", true) T.ok("whoever sits or leans", look(1) == 0) T.fake("PED::IS_PED_USING_ANY_SCENARIO", false)
  w.mission = true T.ok("in a mission", look(1) == 0) w.mission = false w.foot = false T.ok("from a car", look(1) == 0) w.foot = true
  T.ok("and after all that", look(1) == 1) T.wait(1900) T.ok("they walk on afterwards", T.called(WANDER) >= 1, T.called(WANDER))
end)
T.case("in the game: hands up and a look", function()
  if T.rehearsal then return end
  local me = me()
  if vh.native("PED::GET_VEHICLE_PED_IS_USING", me, false) or vh.mission() ~= false or vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return T.skip("hands up", "on foot, without stars and without a mission") end
  local q = person() if not q then return end
  T.wait(1500) T.shot("people-1-before")
  local cower, glance = T.need("cower"), T.need("glance") cower.forget() glance.forget() T.later(function() cower.stop() end)
  T.toggle("Hands up, or they run", true) T.toggle("They look at you", true)
  local on = true T.fakeVh("aimed_entity", function() return on and q or nil end)      -- nobody presses a key for it
  T.fakeVh("model_key", function(e) if e == q then return 0 end return vh.model_key(e) end)
  -- Whoever a mod made is held by it, so the mod leaves them alone. Here the one of the test counts as somebody of the street, and everybody else is left alone.
  T.fakeVh("story_person", function(e) return e ~= q end) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return e ~= q end)
  T.till(4000, function() return cower.count() > 0 end) T.wait(1800)
  T.game("somebody you aim at gets the order", cower.count() == 1) T.shot("people-2-hands-up")
  on = false T.wait(4500) T.game("and is let go when the gun is down", cower.count() == 0) T.shot("people-3-lets-go")
  local G = T.need("_ENV", "=glance") local real = math G.math = setmetatable({random = function() return 1 end}, {__index = math}) T.later(function() G.math = real end)
  local before = glance.count vh.native("TASK::CLEAR_PED_TASKS", q, false, false) vh.native("TASK::TASK_STAND_STILL", q, 8000) T.set("turned", {})
  T.till(8000, function() return glance.count > before end) T.wait(900) T.game("somebody who stands there looks at you", glance.count > before, glance.count - before) T.shot("people-4-a-look")
end)
T.case("after a load they are other people", function()
  local w = begin() if not w then return end
  w.put("often", 0) T.need("mind")(w.q).mood = 3 T.emit("player_spawned", {}) T.wait(60) T.ok("nobody knows you", feels() == 0, tostring(feels()))
end)
sees("blood on you", "bloody", false, function() return function() T.emit("body", {blood = 60, look = 30, drunk = 0}) end end)
sees("you have been drinking", "tipsy", false, function() return function() T.emit("body", {blood = 0, look = 90, drunk = 50}) end end)
sees("a filthy one", "filthy", false, function() return function() T.emit("body", {blood = 0, look = 20, drunk = 0}) end end)
sees("clean and sober", "bloody", nil, function() return function() T.emit("body", {blood = 0, look = 90, drunk = 0}) end end)
T.case("whoever is in a scene of another mod says nothing", function()
  if not begin() then return end
  s.stars = 2
  local function held(on) T.emit("person_held", {who = tostring(s.q), from = "street-life", on = on}) T.wait(60) end
  held(true) T.wait(3000) held(true) T.wait(2500) T.ok("silent", T.sent("person_said") == 0, said())
  held(false) told(6000, function() return T.sent("person_said") > 0 end) T.ok("and then they speak", T.sent("person_said") > 0, said())
end)
T.case("may I pet it", function()
  local w = begin() if not w then return end
  local tones = T.need("tones")
  tones.ask({p = w.q, what = "dog"}) T.wait(60) T.ok("the first answer is yes", T.panel() and T.panel().options[1].id == "pet" and #T.panel().options == 6, T.panel() and T.panel().options[1].text)
  T.answer("pet") T.wait(60) local n, v = T.sent("pet_asked") T.ok("Pet hears it", n == 1 and v.who == tostring(w.q), n)
  tones.ask({p = w.q, what = "rain"}) T.wait(60) T.ok("about the rain there is no such answer", T.panel() and T.panel().options[1].id ~= "pet") T.answer(nil, "closed")
end)
T.case("the paper writes about you", function()
  if not begin() then return end
  local papers, SAY = T.need("papers"), T.need("SAY") T.fakeVh("translate", function(t) return t end)
  papers.list, papers.next, papers.at = {{text = "A thief ran", side = -1, step = 1}, {text = "The bridge is closed", side = 0}}, 0, vh.ticks()
  local t = SAY.news.text()[1] T.ok("as long as they do not know it is you, they talk of something else", t:find("bridge", 1, true) ~= nil, t)
  papers.list, papers.next = {{text = "A thief ran", side = -1, step = 2}}, 0 t = SAY.news.text()[1] T.ok("then they look at you", t == "A thief ran. Wait, that was you?", t)
  papers.list, papers.next = {{text = "A thief ran", side = -1, step = 1}}, 0 T.ok("and nothing else in it: nothing to say", T.need("headline")() == nil)
end)

-- ---- the audit of 2026-12: a no in a mission says so, and the list of heard lines is not written for every line
T.case("a word back in a mission, and how often the store is written", function()
  if not begin() then return end
  s.mission = true T.mark() T.key("Answer them: friendly") T.wait(100) T.ok("in a mission it says so", T.told("Not in a mission") and not T.told("Nobody has said anything"), T.notices()) s.mission = nil
  local env, n = T.need("_ENV"), 0 local real = env.vh.store.set
  T.fakeVh("store", setmetatable({set = function(...) n = n + 1 return real(...) end}, {__index = env.vh.store}))
  local count = T.need("count") for i = 1, 20 do count("line " .. i, 2) end
  T.ok("twenty lines tried: not one write yet", n == 0 and T.need("heardNew") == true, n .. " writes")
  T.need("keepHeard")() T.need("keepHeard")() T.ok("then once for all of them", n == 1 and T.need("heardNew") == false, n .. " writes")
end)

-- ---- the second look at how people react, 2026-12-31: a gun counts each time, and nobody talks of clothes beside a crime
T.case("aimed at a second time, later on", function()
  local w = doing() if not w then return end
  w.at.y = 10 w.aim(1000) w.lower(3200) T.ok("the first time they are let go", T.need("cower").count() == 0) T.mark()
  w.lower(6000) w.aim(1000) T.ok("the second gun is a new threat", T.called(HANDS) == 1, T.called(HANDS))
  w.lower(3200) w.model = 60 w.lower(6000) T.mark() w.aim(1000) T.ok("and whoever runs, runs again", T.called(FLEE) == 1, T.called(FLEE))
end)
T.case("they saw what you did: no small talk", function()
  if not begin() then return end
  s.rain = 0.6
  T.emit("deed", {what = "robbery", points = -6, seen = "witness", at = {x = 0, y = 0, z = 0}, from = "x"}) T.wait(3000)
  T.ok("nobody talks of the rain", #s.asked == 0, said())
  T.set("scene", nil) T.emit("deed", {what = "robbery", points = -6, seen = "nobody", at = {x = 0, y = 0, z = 0}, from = "x"}) told(3000, function() return #s.asked > 0 end)
  T.ok("what nobody saw changes nothing", s.asked[1] == "curse", said())
end)
T.case("far from where you did it nobody knows of it", function()
  if not begin() then return end
  s.rain = 0.6 T.emit("deed", {what = "robbery", points = -6, seen = "witness", at = {x = 200, y = 0, z = 0}, from = "x"}) told(3000, function() return #s.asked > 0 end)
  T.ok("they curse the rain", s.asked[1] == "curse", said())
end)
T.case("a gun a moment ago, and then the rain", function()
  if not begin() then return end
  s.rain = 0.6 T.need("minds")[tostring(s.q)] = {mood = -3, at = -999999, since = vh.ticks()} T.wait(3000)
  T.ok("whoever you frightened just now does not chat", #s.asked == 0, said())
end)
