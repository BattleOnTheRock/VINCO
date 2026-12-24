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
  for _, what in ipairs({"admired", "shunned", "news", "dog", "clothes", "masked", "wreck"}) do put("on_" .. what, false) end      -- each has its own case
  T.set("lastOf", {}) T.set("open", nil) w.put = put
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
  T.till(2000, function() return T.sent("person_said") == 1 end)
  s.talking = false                                -- the first line is over, the gun is still there
  T.till(6000, function() return #s.asked > 1 end)
  T.ok("first they beg, then they are scared", said() == "beg, scared_loud", said())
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
  T.till(4000, function() return T.sent("person_said") == 1 end) s.talking = false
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
sees("this part of town likes you", "admired", "greet_friendly", area(60))
sees("this part of town fears you", "shunned", "scared", area(-60))
sees("nobody knows you here", "admired", nil, area(5))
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
  s.put("on_clothes", true) T.till(4000, function() return T.sent("person_said") > 0 end)
  local _, v = T.sent("person_said") T.ok("and somebody says so", v and v.what == "clothes", v and v.what)
  look = {mask = true} see() T.ok("a mask", worn.mask == true) look = {mask = true, uniform = "fire"} see() T.ok("a firefighter's is none", not worn.mask)
end)
T.case("the news of the day", function()
  if not begin() then return end
  s.put("on_news", true)
  T.need("papers").list = {} T.emit("headlines", {list = {}}) T.wait(60) T.ok("without news nobody has any", T.need("headline")() == nil)
  local list = {{text = "A safe was found on a roof", kind = "crime", area = "Testville", day = 1}, {text = "The bridge is closed", kind = "traffic", area = "Testville", day = 1}}
  T.till(4000, function() T.emit("headlines", {list = list}) return T.sent("person_said") > 0 end)
  local _, v = T.sent("person_said") T.ok("somebody has read it", v and v.what == "news", v and v.what)
  T.need("papers").list, T.need("papers").next = list, 0
  local one, two = T.need("SAY").news.text()[1], T.need("SAY").news.text()[1]
  T.ok("first the one, then the other", one:find("safe", 1, true) ~= nil and two:find("bridge", 1, true) ~= nil, one .. " / " .. two)
end)
T.case("a word back", function()
  if not begin() then return end
  T.key("Answer them: friendly") T.wait(100) T.ok("nobody has said anything yet", T.told("Nobody has said anything") and #s.asked == 0, T.notices())
  s.stars = 2 T.till(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars = false, 0
  local key = tostring(s.q)
  T.key("Answer them: friendly") T.ok("your own voice says it", T.till(500, function() return s.asked[2] == "thanks" end), said()) s.talking = false
  T.till(5000, function() return T.sent("person_said") == 2 end) local _, v = T.sent("person_said")
  T.ok("they answer it, and like you more", v.what == "kindly" and T.need("minds")[key].mood == 1, v.what .. ", " .. T.need("minds")[key].mood)
  T.wait(60) _, v = T.sent("talked") T.ok("other mods hear it", v and v.what == "kindly" and v.who == key, v and v.what)
  T.key("Answer them: friendly") T.wait(200) T.ok("one word is enough", T.sent("person_said") == 2)
end)
T.case("a cheeky one", function()
  for _, c in ipairs({{0, -1, "a stranger minds it"}, {2, 2, "a friend takes a joke"}}) do
    if not begin() then return end
    s.stars = 2 T.till(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars = false, 0
    local m = T.need("minds")[tostring(s.q)] m.mood = c[1]
    T.key("Answer them: cheeky") T.wait(300) s.talking = false T.till(5000, function() return T.sent("person_said") == 2 end) T.wait(100)
    T.ok(c[3], select(2, T.sent("person_said")).what == "cheeky" and m.mood == c[2], m.mood)
  end
  if not begin() then return end
  s.stars = 2 T.till(4000, function() return T.sent("person_said") == 1 end) s.talking, s.stars, s.far = false, 0, 20
  T.key("Answer them: cheeky") T.wait(100) T.ok("too far away for a word", T.told("Nobody has said anything"), T.notices())
end)
