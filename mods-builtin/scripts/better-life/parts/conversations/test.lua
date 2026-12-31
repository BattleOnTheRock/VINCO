-- Test of Conversations (docs/mod-tests.md): talking to anybody (who they are, which line fits, what an answer does, what they
-- remember, every way it can end), the sample in all its ways, what other mods send and hear. Which recorded line somebody
-- really has is the release test's part "voices"; how it looks beside a real person is its part "talk".
local TURN, WANDER, FLEE, CLEAR = "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_FLEE_PED", "TASK::CLEAR_PED_TASKS"
local HOLD, POSE, UP, STILL = "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "TASK::TASK_START_SCENARIO_IN_PLACE_HASH", "TASK::TASK_HANDS_UP", "TASK::TASK_STAND_STILL"
local COMBAT, FOLLOW, STAR = "TASK::TASK_COMBAT_PED", "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local s
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function person(at)
  local q = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), at or {x = 0, y = 4, z = 0}), 0)
  if not q then T.skip("a person for this case", "the game made none: experimental spawning is off") return end
  T.later(function() vh.delete(q) end)
  return q
end
local function begin()
  local q = person()
  if not q then return end
  local w = {q = q, asked = {}, talking = false}
  s = w
  T.later(function() T.press("End the conversation") end)
  T.fakeVh("nearby_people", function() return w.alone and {} or {w.q, w.b, w.c} end)
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("story_person", function() return w.story == true end)      -- somebody made for a test is the game's own to the real one
  T.fakeVh("say", function(_, line) w.asked[#w.asked + 1] = line return true end)
  T.fakeVh("speaking", function() return w.talking end)
  T.fakeVh("translate", function(text) return text end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", false)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == w.q and w.dead == true end)
  T.fake("PED::IS_PED_HUMAN", true)
  T.fake("PED::IS_PED_ON_FOOT", function(e) if e == me() then return not w.drives end return not (w.lied or w.rides) end)
  T.fake("PED::IS_PED_SITTING_IN_ANY_VEHICLE", function(e) if e == me() then return w.drives == true end return w.rides == true end)
  T.fake("PED::IS_PED_GETTING_INTO_A_VEHICLE", function(e) return e ~= me() and w.lied == true end) T.fake("PED::IS_PED_SWIMMING", false) T.fake("PED::IS_PED_CLIMBING", false)
  for _, t in ipairs({TURN, WANDER, FLEE, CLEAR, HOLD, "PED::SET_PED_KEEP_TASK", POSE, UP, STILL, "TASK::TASK_GO_TO_ENTITY", COMBAT, FOLLOW, STAR}) do T.fake(t, nil) end
  T.mark()
  return w
end
local function said() return table.concat(s.asked, ", ") end
local function panel(words) return T.till(5000, function() local p = T.panel() return p and p.text and p.text:find(words, 1, true) ~= nil end) end
local function read(words) T.ok("\"" .. words .. "\"", panel(words), (T.panel() or {}).text) T.answer(nil, "read") end
local function pick(i) T.answer(tostring(i)) end
local function over() local n, v = T.sent("dialogue_over") return n == 1 and v or nil end
local function ended(how, choice)
  T.till(6000, function() return over() ~= nil end)
  local v = over() or {}
  T.ok("it ends: " .. how .. (choice and ", " .. choice or ""), v.how == how and v.choice == choice, tostring(v.how) .. ", " .. tostring(v.choice))
end
local function send(steps, more)
  local d = {id = "test", who = tostring(s.q), name = "Test", steps = steps}
  for k, v in pairs(more or {}) do d[k] = v end
  T.emit("dialogue", d)
end

-- ---------------------------------------------------------------------------------------------------- talking to anybody
local TOURIST, POLICE, POOR = "a_f_o_ca_touristsnowbird_mixed_mixed_mid_00", "s_m_x_aa_policeambient_uniform_mixed_mid_00", "a_m_m_aa_vagrant_mixed_mixed_low_00"
-- Somebody of this kind two metres in front of you: easy-going, at noon, in dry weather; you are unarmed and nobody wants you.
local function street(model, nature)
  if not begin() then return end
  local w, people = s, T.need("people")
  w.model, w.hour, w.stars, w.rain, w.far, w.speed = model or TOURIST, 12, 0, 0.0, 2.0, 0.0
  T.fakeVh("model_name", function() return w.model end) T.fakeVh("model_key", function() return 1 end)
  T.fakeVh("story_person", function() return w.story == true end)
  T.fakeVh("street", function() return "Test Street", nil, "Testville" end)
  T.fakeVh("outfit", function() return w.wears or {} end)
  T.fakeVh("nearby_vehicles", function() return {} end)
  T.fakeVh("better", {running = function(id) return w.runs and w.runs[id] == true end, level = function() end})
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == me() and {x = 0, y = 0, z = 0} or {x = 0, y = w.far, z = 0} end)
  T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return w.health or 200 end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake("PED::IS_PED_RAGDOLL", false) T.fake("PED::IS_PED_FLEEING", false) T.fake("PED::IS_PED_MALE", true)
  T.fake("PED::IS_PED_IN_COMBAT", function() return w.fights == true end)
  T.fake("PED::IS_PED_USING_ANY_SCENARIO", function() return w.sits == true end) T.fake("PED::IS_PED_USING_SCENARIO_HASH", false)
  T.fake("WEAPON::IS_PED_ARMED", function() return w.armed == true end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 5) T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", 2)
  people.forget() people.stop()
  T.later(function() people.stop() people.forget() end)
  w.m = people.mind(w.q)
  w.m.nature, w.m.tongue = nature or "easy", nil
  people.fact("test", nil)                         -- what was true a moment ago is asked for again
  T.set("nextFirst", 1e12, "=talk")                -- nobody else speaks up in the middle of it
  T.mark()
  return w
end
-- A small book of its own for each way through a conversation: the real one is another case.
local SMALL = [[
@menu
> Praise | once what=praise mood+1 -> praised
> Insult | what=insult say=insult mood-2 -> angry
> [broke] Money | once do=give:20 mood+2 what=give right=$20 -> rich / poor
> Come | what=along -> along
> [broke] Rob | do=take:10 what=rob mood-4 fear+2 -> angry
> Ring | -> rings
> Sorry | -> sorry
> Fight | -> fight
> Again | -> more
> Bye | -> bye
@hello
* | Good day
again | You once more
insulted | You have some nerve | do=arms
rain | Wet, wet, wet
@praised
* | Too kind | say=thanks
@angry
* | Hey now
@rich
* | For me
@poor
* | Your pockets are empty
@sorry
* | Forgotten | forgive mood+1
@fight
* | Now you get it | do=fight+crowd end
@along
mood<1 | Not with you
mood>=1 | Lead the way | do=follow end
@rings
* | I'm calling them | do=call end
@interrupted
> Please | mood+1 -> hung_up
* | Is this the police
@hung_up
* | Fine, I hung up | end
@called
* | They are on their way
@gun
* | A gun | do=flee end
@bye
* | So long | end
@enough
* | I have to go | end
@left
* | Just walks off
@walking
* | Where are we going
@bystander
* | I saw that
@more
* | And then
  > Tell me more | -> more
  > Stop it | mood-1 -> bye
@first
* | Excuse me
  > Yes | mood+1 -> praised
  > No | -> bye
]]
local function book(text)
  local kit, people = T.need("kit"), T.need("people")
  local was, b = kit.book, kit.lines.new()
  b.read(text, "test")
  b.check(people.words, people.acts, people.fills)
  kit.book, kit.dice = b, function(k) return k and 1 or 0.9 end          -- and no luck in it
  T.later(function() kit.book, kit.dice = was, nil end)
  return b
end
local function options() local t = {} for _, o in ipairs((T.panel() or {options = {}}).options) do t[#t + 1] = o.text end return table.concat(t, ", ") end
local function reply(words)
  for _, o in ipairs((T.panel() or {options = {}}).options) do if o.text == words then return T.answer(o.id) end end
  error("no answer \"" .. words .. "\" among: " .. options())
end
local function they(words) return T.ok("they say \"" .. words .. "\"", panel(words), (T.panel() or {}).text) end
local function talk(words) local taken = T.talk(s.q) if words then they(words) end return taken end
local function gone(how) T.till(3000, function() return T.sent("talk_over") > 0 end) local _, v = T.sent("talk_over") return T.ok("it ends: " .. how, v and v.how == how, v and v.how) end

T.case("who somebody is", function()
  local P = T.need("kit").people
  for _, c in ipairs({
    {TOURIST, "tourist", true, "old"}, {"a_m_y_aa_touristbeachpop_mixed_mixed_mid_00", "tourist", false, "young", "beach"}, {POOR, "poor", false, "grown", "broke"},
    {POLICE, "police", false, "grown", "works"}, {"s_f_x_aa_emt_uniform_mixed_mid_00", "medic", true, "grown", "works"}, {"g_m_y_aa_anything_mixed_mixed_low_00", "gang", false, "young", "gang"},
    {"a_f_y_vc_vicecityphony_mixed_mixed_high_00", "party", true, "young", "vain"}, {"a_m_x_aa_corporate_mixed_mixed_mid_00", "office", false, "grown"},
    {"a_m_o_aa_fishing_mixed_mixed_low_00", "rural", false, "old", "fisher"}, {"s_m_x_aa_taxidriver_mixed_mixed_mid_00", "driver", false, "grown", "works"}, {"", "local", false, "grown", "local"}}) do
    local p = P.read(c[1], not c[3])
    T.ok(c[1] == "" and "a model without a name" or c[1], p.kind == c[2] and (p.woman == true) == c[3] and p.age == c[4] and (not c[5] or p[c[5]] == true), p.kind .. ", " .. p.age .. ", " .. p.money)
  end
  local key, count = "entity 000001D5A0B1C2D3:0000000000000007", {}
  T.ok("the same person stays the same", P.nature(key) == P.nature(key) and P.name(key, true) == P.name(key, true), P.nature(key) .. ", " .. P.name(key, true))
  for i = 1, 400 do local k = P.nature("entity " .. string.format("%016X:%016X", 0x1D5A0000000 + i * 4096, i)) count[k] = (count[k] or 0) + 1 end
  T.ok("most are easy-going, a few hot-headed", (count.easy or 0) > 160 and (count.nervous or 0) > 50 and (count.hot or 0) > 30, (count.easy or 0) .. " / " .. (count.nervous or 0) .. " / " .. (count.hot or 0))
end)
T.case("the text files", function()
  local b, kinds = T.need("kit").book, 0
  T.ok("every line can be read", #b.problems == 0, b.problems[1])
  T.ok("there is a lot to say", b.count > 650 and #b.order > 190, b.count .. " lines in " .. #b.order .. " moments")
  for _, name in ipairs({"menu", "hello", "bye", "enough", "left", "gun", "interrupted", "called", "bystander", "walking", "first"}) do T.ok("the moment " .. name, b.moments[name] ~= nil) end
  for kind in pairs(T.need("kit").people.LABEL) do
    local own = false
    for _, l in ipairs(b.moments.hello.lines) do for _, c in ipairs(l.when) do for _, w in ipairs(c.any or {}) do own = own or w == kind and not c.no end end end
    if own then kinds = kinds + 1 elseif kind ~= "local" then T.fail("a greeting of their own", kind) end
  end
  T.ok("everybody has a greeting of their own", kinds >= 20, kinds .. " kinds of people")
end)
T.case("lines nobody can read are left out and told", function()
  if not street() then return end
  local b = book([[
too early | Nobody hears this
@hello
* | Good day
 | No condition
* |
nonsenseword | Never
* | A strange deed | do=somersault
* | A strange wish | wish=5
* | Leads nowhere | -> nowhere
mood>> | Broken
* | Who is {nobody}
@one two three
@gone
nonsenseword | Takes its moment along
]])
  T.ok("one good line is left", b.count == 1, b.count)
  T.ok("the rest is told with its place", #b.problems == 11, #b.problems .. ": " .. table.concat(b.problems, "; "):sub(1, 300))
  T.ok("a moment without lines is no moment", b.moments.gone == nil)
  b.read("@hello new\n* | Another one\n", "second") b.check(T.need("people").words, T.need("people").acts, T.need("people").fills)
  T.ok("new: instead of the others", b.count == 1 and b.moments.hello.lines[1].text == "Another one")
  b.drop("second") T.ok("and they go again", b.moments.hello == nil)
end)
T.case("the line that fits best", function()
  local L = T.need("kit").lines
  local function choose(text, facts, said, dice)
    local b = L.new() b.read("@a\n" .. text, "t") b.check(setmetatable({old = 1.5, tourist = 2, night = 1.5, blood = 5, mood = 2}, {__index = function() return 1 end}))
    local l = L.pick(b.moments.a.lines, facts, said, dice or function(n) return n or 0.9 end)
    return l and l.text
  end
  local three = "* | any\ntourist | tourist\ntourist night | both\nblood | blood"
  T.ok("the one with the most that is true", choose(three, {tourist = true, night = true}) == "both")
  T.ok("only what is true", choose(three, {tourist = true}) == "tourist" and choose(three, {}) == "any")
  T.ok("blood comes before everything", choose(three, {tourist = true, night = true, blood = true}) == "blood")
  T.ok("also when it was said before", choose(three, {tourist = true, blood = true}, function() return 5 end) == "blood")
  T.ok("what was just said waits", choose(three, {tourist = true}, function(l) return l.text == "tourist" and 1 or nil end) == "any")
  T.ok("when everything was said, the oldest", choose("* | one\n* | two", {}, function(l) return l.text == "one" and 9 or 2 end) == "one")
  T.ok("now and then a more general one", choose(three, {tourist = true, night = true}, nil, function(n) return n and 1 or 0.1 end) == "any")
  T.ok("numbers", choose("mood>=2 | likes\nmood<2 | not yet", {mood = 2}) == "likes" and choose("mood>=2 | likes\nmood<2 | not yet", {}) == "not yet")
  T.ok("not, and one or the other", choose("!night | day\nnight | dark", {night = true}) == "dark" and choose("old/night | yes", {night = true}) == "yes" and choose("!old/night | no", {night = true}) == nil)
  local b = L.new() b.read("@a\n> one | once\n>~ two\n>~ three\n>~ [night] four\n>~ five\n> six", "t") b.check({night = 1.5})
  local function offer(facts, used) local t = {} for i, a in ipairs(L.offer(b.moments.a.answers, facts, function(a) return used and used[a.text] end, function() return 0.5 end)) do t[i] = a.text end return table.concat(t, " ") end
  T.ok("answers: two of the many, the others always", select(2, offer({}):gsub("%S+", "")) == 4 and offer({}):find("^one ") and offer({}):find(" six$"), offer({}))
  T.ok("one that fits the hour is preferred", offer({night = true}):find("four") ~= nil, offer({night = true}))
  T.ok("once is once, and what was asked goes to the back", not offer({}, {one = true}):find("one") and not offer({}, {two = true}):find("two"), offer({}, {one = true, two = true}))
end)
T.case("a right click on somebody", function()
  if not street() then return end
  book(SMALL)
  T.ok("they take it, the menu's own list stays away", talk("Good day"))
  local p = T.panel()
  T.ok("the panel says who it is", p and p.name == "Tourist", p and p.name)
  T.ok("and has your answers", p and #p.options == 8, options())
  T.ok("they turn to you", T.called(TURN) == 1 and T.last(HOLD) == 1)
  local _, v = T.sent("talk_open") T.ok("other mods hear of it", v and v.who == tostring(s.q) and v.kind == "tourist" and v.mood == 0)
  reply("Praise") they("Too kind")
  T.ok("they like it", s.m.mood == 1, s.m.mood) T.ok("and thank you aloud", T.till(2000, function() return said() == "thanks" end), said())
  _, v = T.sent("talked") T.ok("the deed is told", v and v.what == "praise" and v.first == true and v.who == tostring(s.q) and v.mood == 1)
  T.ok("that word was said once", not options():find("Praise"), options())
  reply("Bye") they("So long") gone("done")
  T.ok("they go their way", T.till(4000, function() return T.called(WANDER) == 1 and T.last(HOLD) == 0 end))
  T.answer(nil, "read")
end)
T.case("they remember you", function()
  if not street() then return end
  book(SMALL)
  talk("Good day") reply("Insult") they("Hey now")
  T.ok("an insult: two steps down", s.m.mood == -2, s.m.mood) T.answer(nil, "closed")
  T.wait(300) while T.panel() do T.answer(nil, "read") end
  talk("You have some nerve") T.ok("with crossed arms", T.called(POSE) == 1)
  reply("Sorry") they("Forgotten") reply("Bye") they("So long") T.answer(nil, "read")
  talk("You once more") T.ok("the insult is forgiven, you are not a stranger", s.m.mood == -1, s.m.mood)
  T.answer(nil, "closed") T.wait(300) while T.panel() do T.answer(nil, "read") end
  s.m.mood, s.m.fear, s.m.last = -4, 4, vh.ticks() - 1300000
  talk() T.ok("time heals: twenty minutes, two steps", s.m.mood == -2 and s.m.fear == 0, s.m.mood .. ", fear " .. s.m.fear)
end)
T.case("a hot head and a nervous one", function()
  for _, c in ipairs({{"hot", -3, 0}, {"nervous", -2, 0}}) do
    if not street(nil, c[1]) then return end
    book(SMALL) talk("Good day") reply("Insult") they("Hey now")
    T.ok(c[1], s.m.mood == c[2] and s.m.fear == c[3], s.m.mood .. ", fear " .. s.m.fear)
    T.answer(nil, "closed") T.wait(300)
  end
end)
T.case("money changes hands", function()
  if not street(POOR) then return end
  book(SMALL) T.purse(100, 0)
  talk("Good day") T.ok("nine answers at most, and the way out is one of them", #T.panel().options == 9 and options():find("Bye$") ~= nil, options())
  reply("Money") they("For me")
  T.ok("twenty dollars are gone", T.purse() == 80, T.purse()) T.ok("and they like you", s.m.mood == 2, s.m.mood) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 20, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  reply("Rob") they("Hey now") T.ok("robbed: ten are back", T.purse() == 90, T.purse())
  local _, v = T.sent("talked") T.ok("for the others it is a threat", v and v.what == "threaten") T.ok("they remember it", s.m.marks.robbed ~= nil)
  T.answer(nil, "closed") T.wait(300)
  if not street(POOR) then return end
  do
    book(SMALL) T.purse(100, 50) local add = vh.cash_add T.fakeVh("cash_add", function() return false, "the wallet is full" end)
    talk("Good day") reply("Rob") they("Hey now") T.ok("a full wallet: it goes into the account", T.purse() == 100 and vh.bank() == 60, vh.bank()) T.fakeVh("cash_add", add) T.answer(nil, "closed") T.wait(300)
  end
  if not street(POOR) then return end
  book(SMALL) T.purse(5, 0) talk("Good day") reply("Money") they("Your pockets are empty") T.ok("nothing is taken", T.purse() == 5, T.purse())
end)
T.case("somebody walks with you", function()
  if not street() then return end
  book(SMALL)
  talk("Good day") reply("Come") they("Not with you")
  s.m.mood = 1 reply("Come") they("Lead the way") gone("done") T.answer(nil, "read")
  s.far = 5.0 T.ok("they follow", T.till(3000, function() return T.called(FOLLOW) >= 1 end))
  local a = T.need("along", "=talk") T.ok("the page says so", T.says("Now"):find("walks with you") ~= nil, T.says("Now"))
  a.talks = 0 they("Where are we going") T.answer(nil, "read")
  T.mark() talk("You once more") T.ok("they stop for a talk", T.till(2500, function() return T.called(TURN) == 1 end))
  T.answer(nil, "closed") T.wait(300) while T.panel() do T.answer(nil, "read") end
  T.mark() s.far = 50.0 T.till(3000, function() return T.told("is gone") end)
  T.ok("too far away: they give up", T.told("is gone") and T.get("along", "=talk") == nil, T.notices())
end)
T.case("they call the police", function()
  if not street() then return end
  book(SMALL)
  talk("Good day") reply("Ring") they("I'm calling them") gone("done") T.answer(nil, "read")
  T.ok("a phone at the ear", T.called(POSE) == 1 and T.says("Now"):find("calls the police") ~= nil, T.says("Now"))
  T.wait(6000) T.ok("ten seconds to stop it", T.called(STAR) == 0)
  T.till(8000, function() return T.called(STAR) > 0 end)
  T.ok("then there is a star", T.called(STAR) == 1 and T.sent("police_called") == 1, T.called(STAR)) they("They are on their way")
  T.answer(nil, "read")
  if not street() then return end
  book(SMALL)
  talk("Good day") reply("Ring") they("I'm calling them") T.answer(nil, "read") T.wait(1500)
  talk("Is this the police") reply("Please") they("Fine, I hung up") T.answer(nil, "read")
  T.wait(11000) T.ok("talked out of it: no star", T.called(STAR) == 0, T.called(STAR))
  T.toggle("They may call the police", false) T.mark()
  talk("You once more") reply("Ring") they("I'm calling them") T.answer(nil, "read") T.ok("switched off: nobody rings", T.called(POSE) == 0 and T.get("calling", "=talk") == nil)
end)
T.case("told to run and only standing there", function()
  if not street() then return end
  book(SMALL) talk("Good day") s.armed = true they("A gun") T.wait(4000) T.ok("they are told again, four times at most", T.called(FLEE) == 4, T.called(FLEE)) T.answer(nil, "read") s.armed = false
  if not street() then return end
  book(SMALL) talk("Good day") reply("Fight") s.fights = true they("Now you get it") T.wait(4000) T.ok("whoever does it is told once", T.called(COMBAT) == 1, T.called(COMBAT)) T.answer(nil, "read")
end)
T.case("a gun, a fight, a death", function()
  if not street() then return end
  book(SMALL) talk("Good day") s.armed = true they("A gun") T.ok("they run", T.called(FLEE) == 1 and s.m.fear >= 2, s.m.fear) T.answer(nil, "read") s.armed = false
  if not street() then return end
  book(SMALL) talk("Good day") reply("Fight") they("Now you get it") T.ok("they fight", T.called(COMBAT) == 1) T.answer(nil, "read")
  T.wait(1500) T.ok("nobody is called back from it", T.called(WANDER) == 0)
  if not street() then return end
  book(SMALL) talk("Good day") s.dead = true gone("gone") T.ok("a dead person leaves no question behind", T.panel() == nil)
end)
T.case("whoever stands around", function()
  if not street() then return end
  s.b, s.c = person({x = 3, y = 4, z = 0}), person({x = -3, y = 4, z = 0})
  if not s.b or not s.c then return end
  local people = T.need("people")
  people.mind(s.b).nature, people.mind(s.c).nature = "easy", "nervous"
  book(SMALL) talk("Good day") T.mark() reply("Fight") they("Now you get it") T.answer(nil, "read")
  T.ok("one runs", T.called(FLEE) == 1, T.called(FLEE)) T.ok("one films it", T.till(3000, function() return T.called(POSE) == 1 end), T.called(POSE))
  people.stop() people.mind(s.b).nature, people.mind(s.c).nature = "hot", "hot"
  T.wait(300) people.mind(s.q).marks = {} T.mark() talk() reply("Fight") they("Now you get it") T.answer(nil, "read")
  they("I saw that") T.answer(nil, "read")
  T.toggle("Others around react", false) people.stop() people.mind(s.b).nature = "nervous"
  T.mark() talk() reply("Fight") they("Now you get it") T.answer(nil, "read") T.ok("switched off: nobody minds", T.called(FLEE) == 0)
end)
T.case("patience, and every way out", function()
  if not street() then return end
  book(SMALL) talk("Good day") T.need("open", "=talk").patience = 3
  reply("Insult") they("Hey now") reply("Insult") T.wait(300) reply("Insult") they("I have to go") gone("done") T.answer(nil, "read")
  s.m.mood = 0 T.mark() talk() reply("Again") they("And then") local before = s.m.mood
  T.answer(nil, "closed") gone("closed") T.ok("left in the middle of their question: a step down", s.m.mood == before - 1, s.m.mood) they("Just walks off") T.answer(nil, "read")
  T.mark() talk() T.answer(nil, "timeout") gone("timeout") while T.panel() do T.answer(nil, "read") end
  T.mark() talk() T.emit("dialogue", {id = "test", who = tostring(s.q), name = "Test", steps = {{text = "A story"}}}) panel("A story")
  T.ok("a story goes first", T.sent("talk_over") == 1 and T.panel().text == "A story") T.ok("and a click belongs to it", T.talk(s.q) and T.panel().text == "A story")
  T.answer(nil, "read") ended("done")
end)
T.case("somebody on the way to a car: the game says \"not on foot\"", function()
  if not street() then return end
  book(SMALL)
  s.lied = true T.ok("they talk all the same", talk("Good day")) T.ok("and stop walking there", T.called(CLEAR) == 1, T.called(CLEAR))
  reply("Bye") they("So long") T.answer(nil, "read")
end)
T.case("who is left alone", function()
  if not street() then return end
  book(SMALL)
  for _, c in ipairs({{"the game's story", "story"}, {"a mission", "mission"}, {"a fight", "fights"}, {"the dead", "dead"}, {"somebody in a car", "rides"}}) do
    s[c[2]] = true T.ok(c[1], T.talk(s.q) == false and T.panel() == nil) s[c[2]] = nil
  end
  s.sits = true talk("Good day") T.ok("somebody who sits stays seated", T.called(TURN) == 0) reply("Bye") they("So long") T.answer(nil, "read")
  T.wait(1500) T.ok("and is not sent away", T.called(WANDER) == 0) s.sits = nil
  T.toggle("People answer in whole sentences", false) T.wait(200) T.ok("switched off: the menu's own list comes up", T.talk(s.q) == false)
end)
T.case("the talk key: nobody through a wall, on another floor or out of reach", function()
  if T.real or not street() then return end
  book(SMALL)
  local up, wall, asked = 0, true, nil
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == me() and {x = 0.0, y = 0.0, z = 5.0} or {x = 2.0, y = 0.0, z = 5.0 + up} end)
  T.fakeVh("ray", function() return wall and {x = 1.0, y = 0.0, z = 5.6, nx = 1, ny = 0, nz = 0, far = 1.0} or nil end)
  T.fakeVh("nearby_people", function(m) asked = m return {s.q} end)
  local key = T.need("nearest")
  key() T.wait(700) T.ok("a wall between", T.panel() == nil)
  wall, up = false, 3.0 key() T.wait(700) T.ok("a floor higher", T.panel() == nil)
  up = 0 key() T.ok("in front of you", T.till(3000, function() return T.panel() ~= nil end)) T.ok("four metres, as with the right click", asked == 4, tostring(asked))
end)
T.case("the people of the story keep the game's own talk", function()
  if not street() then return end
  book(SMALL)
  local function nobody() T.wait(700) return T.panel() == nil and T.called(HOLD) == 0 end
  s.story = true T.mark()
  T.ok("a click on them", T.talk(s.q) == false and nobody())
  T.press("Talk to the nearest person") T.ok("the nearest person", nobody() and T.sent("dialogue_refused") == 1, (T.panel() or {}).text)
  T.need("nearest")() T.ok("the talk key", nobody())
  T.emit("talk_start", {}) T.ok("another mod, without a name", nobody())
  T.set("nextFirst", 0, "=talk") T.choose("They speak to you first", 3) T.wait(700) T.ok("they do not speak to you first", nobody()) T.set("nextFirst", 1e12, "=talk")
  send({{text = "I belong to a mod"}}) T.ok("somebody a mod names is that mod's own", panel("I belong to a mod")) T.answer(nil, "read") ended("done")
end)
-- An event of the game with somebody of the street: the menu closes the panel ("game"), the mod lets go and ends nothing of what they do.
T.case("the game's own answers", function()
  if not street() then return end
  book(SMALL)
  local who, how T.fakeVh("story_person", function() return who == true, how end)
  local function mine(name, done) T.ok(name, done and T.panel() == nil and T.called(CLEAR) == 0 and T.called(WANDER) == 0, T.called(CLEAR) .. ", " .. T.called(WANDER)) end
  talk("Good day") reply("Insult") they("Hey now") local mood = s.m.mood
  T.mark() who, how = true, "now" T.answer(nil, "game") gone("game") T.wait(3000)
  mine("you leave them to the game: nothing of ours comes after it", s.m.mood == mood and T.sent("dialogue_refused") == 0)
  T.ok("no other mod is told to keep away any more", (function() local k, v = T.sent("person_held") return k == 0 or v.on == false end)())
  T.ok("and a click on them is the game's", T.talk(s.q) == false and T.panel() == nil)
  who, how = nil, nil s.m.mood = 1 talk() reply("Come") they("Lead the way") T.answer(nil, "read") s.far = 5.0 T.ok("somebody walks with you", T.till(3000, function() return T.called(FOLLOW) >= 1 end))
  T.mark() who, how = true, "now" T.ok("until the game wants something of them", T.till(3000, function() return T.says("Now") == "nobody talks" end), T.says("Now"))
  T.wait(1500) mine("and is not sent away", T.last(HOLD) == 0)
  who, how = nil, nil s.far = 2.0 T.wait(500) talk() reply("Again") they("And then") T.mark() who, how = true, "now" T.answer(nil, "timeout") T.wait(3000)
  mine("nor when a talk ends by itself meanwhile", T.last(HOLD) == 0)
end)
T.case("a written one, and the game wants them", function()
  if not begin() then return end
  local who, how T.fakeVh("story_person", function() return who == true, how end)
  send({{text = "A question", choices = {{id = "a", text = "An answer"}}}}) panel("A question") T.mark()
  who, how = true, "now" T.answer(nil, "game") ended("game")
  T.ok("they are let go, and what the game told them stays", T.last(HOLD) == 0 and T.called(CLEAR) == 0 and T.called(WANDER) == 0)
  T.mark() send({{text = "Hello", gesture = "wait"}}) read("Hello") ended("done")
  T.ok("somebody of the game's story is not taken for it", T.called(HOLD) == 0 and T.called(CLEAR) == 0 and T.called(WANDER) == 0, T.called(HOLD))
end)
T.case("nothing of it in a mission", function()
  if not street() then return end
  book(SMALL)
  local function nobody() T.wait(700) return T.panel() == nil and T.called(HOLD) == 0 end
  s.mission = true T.mark()
  T.press("Talk to the nearest person") T.ok("the nearest person", nobody() and T.sent("dialogue_refused") == 1)
  T.need("nearest")() T.emit("talk_start", {who = tostring(s.q)}) T.ok("the talk key, another mod", nobody())
  T.set("nextFirst", 0, "=talk") T.choose("They speak to you first", 3) T.wait(700) T.ok("they do not speak to you first", nobody()) T.set("nextFirst", 1e12, "=talk")
  -- and one that begins in the middle of a talk
  s.mission = false T.mark() talk("Good day") s.mission = true gone("stopped") T.ok("a talk ends when a mission begins", T.panel() == nil and T.last(HOLD) == 0, (T.panel() or {}).text)
  s.mission = false s.m.mood = 1 T.mark() talk() reply("Come") they("Lead the way") s.mission = true T.wait(900)
  T.ok("nobody walks with you into it", T.says("Now") == "nobody talks" and T.panel() == nil and T.last(HOLD) == 0, T.says("Now"))
  s.mission = false T.mark() send({{text = "A question", choices = {{id = "a", text = "An answer"}}}}) panel("A question") s.mission = true
  T.till(3000, function() return over() ~= nil end) T.ok("a written one, too", (over() or {}).how == "scene" and T.panel() == nil, (over() or {}).how)
end)
T.case("you are the police", function()
  if not street() then return end
  local kit, people, arrest, CUFFS = T.need("kit"), T.need("people"), T.need("arrest"), "TASK::IS_PED_CUFFED"
  for _, t in ipairs({"TASK::CUFF_PED", "TASK::UNCUFF_PED"}) do T.fake(t, nil) end T.fake(CUFFS, false)
  kit.dice = function(k) return k and 1 or 0.9 end                        -- the real lines, without the luck
  T.later(function() kit.dice = nil arrest.stop() T.set("clothAt", -99999, "=talk") end)
  local function dress(uniform, city) s.wears, s.runs = {uniform = uniform}, {["city-services"] = city} T.set("clothAt", -99999, "=talk") people.fact("test", nil) end
  local function has(words) return options():find(words, 1, true) ~= nil end
  local function lists(words) return T.till(1500, function() return has(words) end) end
  dress(nil, true) talk() panel("") T.ok("in your own clothes nobody has to show papers", not has("Police business"), options()) T.answer(nil, "closed") T.wait(300)
  while T.panel() do T.answer(nil, "read") end
  dress("police", false) talk() panel("") T.ok("in police clothes they do", has("Police business"), options()) reply("Police business")
  T.ok("without City services nobody can be arrested", lists("Move along") and not has("under arrest"), options())
  reply("Did you see anything unusual?") they("Unusual? No. And I've been here a while") reply("Police business") lists("papers") reply("\"Your papers, please\"") they("All I have is my passport. And a map")
  dress("police", true) reply("Police business") T.ok("with it they can", lists("under arrest"), options()) T.mark()
  reply("\"You're under arrest\"") they("But my flight leaves at six!")
  local count, v = T.sent("suspect_ready") T.ok("the patrol car is asked for them", count == 1 and v.who == tostring(s.q) and v.from == "conversations" and not v.mine and not v.loose, count)
  local _, told = T.sent("talked") T.ok("the other mods hear of it", told and told.what == "arrest", told and told.what)
  T.ok("their hands go up", T.called(UP) == 1) T.answer(nil, "read")
  T.emit("suspect_state", {who = tostring(s.q), state = "coming"}) T.wait(3000) T.ok("the page says where the car is", T.says("Last arrest") == "the patrol car is coming", T.says("Last arrest"))
  T.ok("they wait for it", T.called(WANDER) == 0 and arrest.has(s.q)) T.mark()
  talk("Nobody at home is going to believe this") T.ok("two answers for somebody under arrest", options() == "The car is on its way, \"You can go\"", options()) T.ok("nobody touches them", T.called(TURN) == 0 and T.called(HOLD) == 0)
  reply("The car is on its way") they("Take your time. No, really") T.answer(nil, "read") talk() panel("") reply("\"You can go\"") they("Really? Then I was never here")
  T.ok("the car is called off", T.sent("suspect_drop") == 1 and not arrest.has(s.q), T.sent("suspect_drop")) T.answer(nil, "read") T.wait(1500) T.ok("and they go their way", T.called(WANDER) >= 1)
  -- no car can come
  T.mark() talk() panel("") reply("Police business") lists("under arrest") reply("\"You're under arrest\"") panel("") T.answer(nil, "read") T.emit("suspect_state", {who = tostring(s.q), state = "refused", text = "no road near you"}) T.wait(600)
  T.ok("no car can come: you hear why, they go", T.told("No patrol car can come") and T.told("no road near you") and not arrest.has(s.q) and T.called(WANDER) >= 1, T.notices())
  -- not everybody waits for it
  if not street("a_m_x_aa_criminal_mixed_mixed_mid_00") then return end
  dress("police", true) talk() panel("") reply("Police business") lists("under arrest") reply("\"You're under arrest\"") they("You'll have to catch me first")
  T.wait(300) T.ok("a crook runs", T.called(FLEE) == 1 and T.sent("suspect_ready") == 0) T.answer(nil, "read")
end)
T.case("somebody speaks to you first", function()
  if not street() then return end
  book(SMALL)
  local function soon() T.set("nextFirst", 0, "=talk") end
  T.choose("They speak to you first", 3) T.mark() soon()
  they("Excuse me") T.ok("they turn to you", T.called(TURN) == 1)
  T.ok("a click answers it", T.talk(s.q) and T.till(1500, function() return options() == "Yes, No" end), options())
  reply("Yes") they("Too kind") T.ok("that counts", s.m.mood == 1, s.m.mood) reply("Bye") they("So long") T.answer(nil, "read") T.wait(1500)
  for _, c in ipairs({{"you are armed", "armed", true}, {"the police want you", "stars", 1}, {"you run", "speed", 6.0}, {"you drive", "drives", true}, {"a mission runs", "mission", true}, {"they are behind you", "far", -3.0}}) do
    T.need("people").forget() local was = s[c[2]] s[c[2]] = c[3] soon() T.wait(900) T.ok("not while " .. c[1], T.panel() == nil, (T.panel() or {}).text) s[c[2]] = was
  end
  T.need("people").forget() T.need("people").stop() T.mark() soon() they("Excuse me") T.answer(nil, "timeout")
  T.till(18000, function() return T.called(WANDER) > 0 end) T.ok("nobody answers: they walk on", T.called(WANDER) == 1)
  T.emit("talk_fact", {name = "do_not_disturb", value = true}) T.need("people").forget() soon() T.wait(900) T.ok("another mod asks for quiet", T.panel() == nil)
  T.emit("talk_fact", {name = "do_not_disturb"}) soon() T.ok("and takes it back", T.till(2000, function() return T.panel() ~= nil end)) T.answer(nil, "read") T.wait(400)
  T.need("people").stop() T.emit("job_on", {from = "taxi", id = "shift", on = true}) T.need("people").forget() soon() T.wait(900) T.ok("not in the middle of a shift", T.panel() == nil) T.emit("job_on", {from = "taxi", id = "shift", on = false})
  T.choose("They speak to you first", 1) T.need("people").forget() soon() T.wait(900) T.ok("never is never", T.panel() == nil)
end)
T.case("the way, the time, a number", function()
  if not street() then return end
  s.runs = {["map-markers"] = true, friends = true}
  local a = book([[
@menu
> Food | do=way:food -> way / noway
> Time | -> time
> Where | -> where
> Number | do=number -> number / full
@hello
* | Good day
@way
> Show me | do=guide -> shown
* | {place}, {far} {dir}
@noway
* | No idea
@shown
* | Follow the arrow
@time
* | It's {time}
@where
road area | {street} in {area}
@number
* | Call me | set=number_given+named
@full
* | No room
]])
  T.ok("it can be read", #a.problems == 0, a.problems[1])
  local function found(list) T.till(600, function() return T.sent("place_find") > 0 end) T.emit("place_found", {["for"] = "talk", list = list}) end
  local metric = not vh.has("units") or vh.units() ~= "imperial"
  talk("Good day")
  T.fakeVh("emit", function(name, v) if name == "place_find" then T.emit("place_found", {["for"] = "talk", list = {{name = "Far Diner", kind = "food", x = 0, y = -900}, {name = "Test Diner", kind = "food", x = 0, y = 120, ground = 3}}}) end return T.emit(name, v) end)
  reply("Food") T.ok("the nearest place, how far and where", panel("Test Diner") and T.panel().text == "Test Diner, " .. (metric and "120 m" or "130 yd") .. " to the north", (T.panel() or {}).text)
  reply("Show me") they("Follow the arrow") local _, v = T.sent("guide_to") T.ok("the arrow leads there", v and v.name == "Test Diner" and v.y == 120)
  reply("Time") T.ok("the game's clock", panel("It's 12:05"), (T.panel() or {}).text)
  reply("Where") they("Test Street in Testville")
  T.fakeVh("emit", function(name, w) T.emit(name, w) if name == "friend_add" then T.emit("friend_added", {who = w.who, ok = true}) end end)
  reply("Number") they("Call me") _, v = T.sent("friend_add") T.ok("Friends gets the number", v and v.name == s.m.name and v.model == "0x1")
  T.wait(300) T.ok("now you know the name", s.m.flags.named == true and s.m.flags.number_given == true)
  T.fakeVh("emit", function(name, w) return T.emit(name, w) end)
  reply("Number") they("No room") reply("Food") they("No idea")
end)
T.case("what other mods send", function()
  if not street() then return end
  local kit = T.need("kit")
  T.later(function() T.emit("talk_lines", {from = "Test"}) T.wait(200) end)
  T.emit("talk_lines", {from = "Test", words = {"festival"}, text = "@test_pier\n* | Ask at the pier\nfestival | It's the festival\n@bad\n* | Never | do=somersault"}) T.wait(300)
  T.ok("their lines are in", kit.book.moments.test_pier ~= nil and #kit.book.moments.test_pier.lines == 2) T.ok("their mistakes are told", #kit.book.problems == 1 and T.says("Left out"):find("somersault") ~= nil, T.says("Left out"))
  T.emit("talk_start", {who = tostring(s.q), moment = "test_pier"}) they("Ask at the pier") T.answer(nil, "closed") T.wait(300) while T.panel() do T.answer(nil, "read") end
  T.emit("talk_fact", {name = "festival", value = true}) T.wait(200) T.emit("talk_say", {who = tostring(s.q), moment = "test_pier"}) they("It's the festival")
  T.ok("one line, no answers", T.panel() and #T.panel().options == 0) T.answer(nil, "read") T.emit("talk_fact", {name = "festival"})
  T.emit("talk_lines", {from = "Test"}) T.wait(300) T.ok("and gone again", kit.book.moments.test_pier == nil and #kit.book.problems == 0)
  for _, bad in ipairs({5, {text = 7}, {who = "nobody"}, {name = {}, value = 1}}) do for _, e in ipairs({"talk_lines", "talk_fact", "talk_say", "talk_start"}) do T.emit(e, bad) end end
  T.wait(300) T.ok("a broken event changes nothing", #kit.book.problems == 0) T.need("people").close()
end)
T.case("the example of docs/lua-api.md", function()
  if not street() then return end
  local kit = T.need("kit")
  kit.dice = function(k) return k and 1 or 0.9 end                        -- the real lines, without the luck
  T.later(function() kit.dice = nil T.emit("talk_lines", {from = "Boats"}) T.wait(200) end)
  T.emit("talk_lines", {from = "Boats", words = {"festival"}, text = [[
@ask
> Where can I rent a boat? | once -> boats_rent
@boats_rent
* | At the marina, if you have the money
fisher | Mine isn't for rent. And she leaks
rain | In this weather? Ask me tomorrow | mood-1
festival | All of them are taken, it's the festival
  > What a pity | -> back
  > I'll pay double | do=give:50 right=$50 -> boats_yes / no_money
@boats_yes
* | Now you're talking! Pier four, ask for {name} | set=named event=boat_rented end
]]}) T.wait(300)
  T.ok("it can be read", #kit.book.problems == 0, kit.book.problems[1])
  T.purse(100, 0)
  T.emit("talk_fact", {name = "festival", value = true}) T.wait(200)
  talk() panel("") reply("Ask something") T.ok("the question stands among the others", T.till(1500, function() return options():find("rent a boat", 1, true) ~= nil end), options())
  reply("Where can I rent a boat?") they("All of them are taken, it's the festival") reply("I'll pay double") they("Now you're talking! Pier four, ask for " .. s.m.name)
  local _, v = T.sent("boat_rented") T.ok("the mod hears of it, the money is gone", v and v.name == s.m.name and v.who == tostring(s.q) and T.purse() == 50, T.purse())
  T.answer(nil, "read") T.emit("talk_fact", {name = "festival"}) T.wait(100)
end)
T.case("what happened before", function()
  if not street() then return end
  book(SMALL .. "@hello\nbumped | You ran into me\n")
  T.emit("person_said", {what = "bumped", who = tostring(s.q), mood = -1}) T.wait(200) talk("You ran into me") T.ok("People answer's opinion counts", s.m.mood == -1, s.m.mood)
  T.need("people").forget() T.emit("talked", {what = "insult", mood = -2, who = tostring(s.q)}) T.wait(200) talk("You have some nerve")
  T.need("people").forget() s.rain = 0.6 T.need("people").fact("test", nil) talk("Wet, wet, wet")
end)
T.case("the real lines: nobody is left without an answer", function()
  if not street() then return end
  local kit, people = T.need("kit"), T.need("people")
  local L, b, walks, steps, dead, seen = kit.lines, kit.book, 0, 0, {}, {}
  local models = {TOURIST, POLICE, POOR, "a_m_y_aa_corporate_mixed_mixed_mid_00", "g_m_y_aa_x_mixed_mixed_low_00", "a_m_x_aa_criminal_mixed_mixed_mid_00", "a_f_x_aa_wealthy_mixed_mixed_high_00", "a_m_o_aa_rural_mixed_mixed_low_00",
    "s_f_x_aa_barista_mixed_mixed_mid_00", "s_m_x_aa_taxidriver_mixed_mixed_mid_00", "s_m_x_aa_emt_mixed_mixed_mid_00", "s_m_x_aa_firefighter_mixed_mixed_mid_00", "s_m_x_aa_securityguard_mixed_mixed_mid_00", "a_f_y_aa_nightlife_mixed_mixed_mid_00",
    "a_m_y_aa_streetwear_mixed_mixed_mid_00", "a_f_x_aa_hipster_mixed_mixed_mid_00", "a_m_x_aa_activewear_mixed_mixed_mid_00", "s_m_x_aa_construction_mixed_mixed_mid_00", "s_m_x_aa_navy_mixed_mixed_mid_00", "a_m_x_aa_beachpop_mixed_mixed_mid_00", ""}
  for _, model in ipairs(models) do
    for _, nature in ipairs({"easy", "nervous", "hot"}) do
      s.model = model people.forget()
      local m = people.mind(s.q) m.nature = nature m.tongue = ({"chatty", "quiet"})[math.random(3)]
      for _, was in ipairs({{}, {"insulted"}, {"wanted", "night"}, {"rain", "way", "friends", "police_calls"}}) do
        walks = walks + 1
        local facts = people.facts({m = m, turns = 0})
        for _, w in ipairs(was) do facts[w] = true end
        facts.cash, facts.mood, facts.fear, facts.scared, facts.likes, facts.dislikes = math.random(0, 200), math.random(-4, 4), math.random(0, 4), false, false, false
        local at, answers, line = walks % 5 == 0 and "first" or walks % 7 == 0 and "gun" or "hello", nil, nil
        for step = 1, 14 do
          facts.likes, facts.dislikes, facts.scared = facts.mood >= 2, facts.mood <= -2, facts.fear >= 2
          local moment = b.moments[at] steps = steps + 1 seen[at] = true
          if #moment.lines > 0 then
            line = L.pick(moment.lines, facts)
            if not line then if at ~= "first" then dead[#dead + 1] = at .. " (" .. facts.mood .. ", " .. m.who.kind .. ", " .. nature .. ")" end break end
            facts.mood, facts.fear = math.max(-4, math.min(4, facts.mood + (line.fx.mood or 0))), math.max(0, math.min(4, facts.fear + (line.fx.fear or 0)))
            for w in (line.fx.set or ""):gmatch("[^+]+") do facts[w] = true end
            if line.fx["end"] then break end
          else line = nil end
          answers = L.offer(line and #line.answers > 0 and line.answers or #moment.answers > 0 and moment.answers or b.moments.menu.answers, facts, function() return math.random() < 0.3 end)
          if #answers == 0 then answers = L.offer(b.moments.menu.answers, facts) end
          if #answers == 0 then dead[#dead + 1] = "no answer in " .. at break end
          local a = answers[math.random(#answers)]
          facts.mood, facts.fear = math.max(-4, math.min(4, facts.mood + (a.fx.mood or 0))), math.max(0, math.min(4, facts.fear + (a.fx.fear or 0)))
          local to = a.fx.other and math.random(3) == 1 and a.fx.other or a.fx.go or "menu"
          at = to == "back" and "menu" or to
          if at == "end" then break end
        end
      end
      T.wait(1)
    end
  end
  local n = 0 for _ in pairs(seen) do n = n + 1 end
  T.ok(walks .. " conversations by chance, " .. steps .. " steps, " .. n .. " moments seen", #dead == 0, #dead .. " dead ends: " .. table.concat(dead, "; "):sub(1, 300))
  -- each moment for each kind of person: a line for every nature and every mood, however it was reached
  local none = {}
  for _, name in ipairs(b.order) do
    local moment = b.moments[name]
    if #moment.lines > 0 and name ~= "first" then
      for _, model in ipairs(models) do
        local who = kit.people.read(model, true)
        for _, nature in ipairs({"easy", "nervous", "hot"}) do
          for mood = -4, 4, 2 do
            local f = {[who.kind] = true, [nature] = true, mood = mood, likes = mood >= 2, dislikes = mood <= -2}
            for k, v in pairs(who) do if v == true then f[k] = true end end
            if not L.pick(moment.lines, f, nil, function(k) return k and 1 or 0.9 end) then none[name] = who.kind .. " " .. nature .. " " .. mood end
          end
        end
      end
    end
    if _ % 6 == 0 then T.wait(1) end
  end
  local list = {} for name, who in pairs(none) do list[#list + 1] = name .. " (" .. who .. ")" end table.sort(list)
  T.ok("every moment has something for everybody", #list == 0, table.concat(list, "; "):sub(1, 600))
end)
-- ---------------------------------------------------------------------------------------------------- the people you know
local function known() local K = T.need("kit").known return K, K.get() end
local function acquaint(name)                                -- the person before you is somebody you know now, and it is the 7th at noon
  local w = street()
  if not w then return end
  T.need("kit").known.clear()
  w.day = 7
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fakeVh("world_to_screen", function() if w.sees then return .5, .5 end end) T.fakeVh("paused", function() return false end)
  T.later(function() T.need("kit").known.stop() T.need("kit").known.clear() end)
  w.m = T.need("people").mind(w.q)
  w.m.flags.named = true
  if name then w.m.name = name end
  -- the places of these cases lie around 0, 0: nothing of the game's world is loaded there, and it makes nobody. So they are made beside you
  T.fakeVh("spawn_ped", function(_, at) w.place = at return person() end)
  T.mark()
  return w
end
local function goodbye() reply("Bye") they("So long") T.answer(nil, "read") T.till(2000, function() return T.sent("talk_over") > 0 end) end
T.case("you know them now", function()
  local w = acquaint("Rosa")
  if not w then return end
  book(SMALL) talk("Good day") goodbye()
  local K, list = known()
  local r = list[1]
  T.ok("whoever told you their name is kept", #list == 1 and r.name == "Rosa" and r.place == "Testville" and r.hour == 12, #list .. ", " .. tostring(r and r.name) .. ", " .. tostring(r and r.place))
  T.ok("with their look", r and r.key == "0x1", r and tostring(r.key))
  T.mark() T.emit("known_ask", {}) T.wait(60)
  local _, v = T.sent("known")
  T.ok("other mods may ask", v and #v.list == 1 and v.list[1].id == r.id and v.list[1].name == "Rosa" and v.list[1].model == "0x1" and v.list[1].hour == 12, v and #v.list)
  T.emit("known_add", {from = "test", who = "somebody", name = "Officer Reed", model = "0x2", note = "stopped you"}) T.wait(60)
  T.ok("and tell of somebody", K.count() == 2 and select(2, known())[2].note == "stopped you", K.count())
  T.emit("known_add", {from = "test", name = "Officer Reed", model = "0x2", note = "again"}) T.wait(60) T.ok("the same one is one", K.count() == 2, K.count())
  T.ok("the page counts them", T.says("You know") == "2", T.says("You know"))
  -- a restart: a new copy of the file reads the same store
  local env = T.need("_ENV")
  local again = load(env.vh.read_file("known.lua"), "=known-again")()(setmetatable({on = function() end}, {__index = env.vh}), {people = T.need("kit").people, set = T.need("kit").set}, T.need("S", "=known"))
  T.ok("they are there after a restart", again.count() == 2 and again.list()[1].name == "Rosa", again.count())
  for i = 1, 70 do T.emit("known_add", {from = "test", name = "N" .. i, model = "0x" .. string.format("%X", i + 16)}) end T.wait(60)
  T.ok("sixty at most, the newest among them", K.count() == 60 and K.list()[60].name == "N70", K.count())
  T.press("Forget the people I know") T.wait(60) T.ok("forgotten", K.count() == 0 and T.says("You know") == "nobody yet", T.says("You know"))
end)
T.case("you meet them again", function()
  local w = acquaint("Rosa")
  if not w then return end
  book(SMALL .. "@hello\nknown | You again, friend\n") talk("Good day") goodbye()
  local K, list = known()
  local r = list[1]
  r.x = 60 T.mark()
  local function look() K.look() local _, h = K.get() return h end
  T.ok("not on the same day", not look()) w.day = 8 w.hour = 15 T.ok("not at another hour", not look())
  w.hour = 13 w.mission = true T.ok("not during a mission", not look()) w.mission = false
  T.toggle("You meet people again", false) T.ok("not with the switch off", not look()) T.toggle("You meet people again", true)
  T.emit("stage_people", {from = "another", n = 3}) T.wait(60) T.ok("not when three others are in the world", not look()) r.x = 500 T.emit("stage_people", {from = "another", n = 0}) T.wait(60)
  T.ok("not where you are not", not look()) r.x = 60
  local h = look()
  T.ok("the next day, same hour, same place: there they are", h ~= nil and h.r == r and w.place.x == 60 and T.says("Now") ~= nil, h and "yes" or "nobody")
  if not h then return end
  w.q, w.far = h.q.ped, 2.0
  local ok = talk("You again, friend") local p = T.panel()
  T.ok("the head says who it is, and how often you met", ok and p and p.name:find("Rosa", 1, true) ~= nil and T.need("kit").known.side(T.need("people").mind(w.q)) == "Seen 2 times", p and p.name)
  T.shot("somebody-you-know")
  reply("Praise") they("Too kind") goodbye()
  T.ok("how they feel is kept", r.mood == 1 and r.met >= 2, r.mood .. ", " .. r.met)
  T.till(6000, function() return select(2, K.get()) == nil end) T.ok("afterwards they go their way", select(2, K.get()) == nil)
  T.ok("once a day", not look())
end)
T.case("a longer talk is enough to be remembered", function()
  local w = acquaint("Rosa") if not w then return end local K = T.need("kit").known K.clear() w.m.rec, w.m.flags.named, w.m.mood = nil, nil, 0
  K.over({m = w.m, p = w.q, turns = 2}) T.ok("two lines: nobody keeps that", K.count() == 0, K.count())
  K.over({m = w.m, p = w.q, turns = 6}) local list = K.get() T.ok("six lines: they know your face", K.count() == 1 and list[1].unnamed == true and T.says("You know") == "0 by name, 1 by sight", T.says("You know"))
  T.ok("without a name they are in nobody's phone", #K.list() == 0, #K.list())
  w.m.flags.named = true K.over({m = w.m, p = w.q, turns = 1}) T.ok("then they tell you their name", list[1].unnamed == nil and #K.list() == 1, #K.list())
  T.need("people").strangers() T.ok("after a load nobody in the street is taken for them", T.need("people").mind(w.q).met == 0, T.need("people").mind(w.q).met)
  K.clear()
end)
T.case("an appointment", function()
  local w = acquaint("Rosa")
  if not w then return end
  book(SMALL .. "@menu\n> Tomorrow? | do=meet -> yes\n@yes\n* | I'll be there | end\n") talk("Good day") reply("Tomorrow?") they("I'll be there") T.answer(nil, "read") T.wait(300)
  local K, list = known()
  local r = list[1]
  local n, d = T.sent("date_add")
  T.ok("Planner hears of it: tomorrow, same hour", n >= 1 and d.day == r.date.day and d.hour == 12 and d.title:find("Rosa", 1, true) ~= nil and T.says("Next appointment") == "Rosa, tomorrow Testville, 12:00", T.says("Next appointment"))
  T.mark() T.emit("date_ask", {}) T.wait(60) T.ok("and again when it asks", T.sent("date_add") == 1)
  w.day = 8 w.hour = 10 r.x = 60 K.look() local _, h = K.get() T.ok("two hours before nobody stands there yet", h == nil and r.date ~= nil)
  w.hour = 11 K.look() _, h = K.get()
  T.ok("an hour before they are there, as agreed", h ~= nil and h.r == r and h.date == true and r.date ~= nil, h and "there" or "nobody")
  if h then w.q, w.far = h.q.ped, 2.0 T.mark() talk() panel("") goodbye() T.ok("you came: the appointment is kept", r.date == nil and T.sent("date_drop") == 1, tostring(r.date and r.date.day) .. ", " .. T.sent("date_drop")) K.stop() T.wait(300) end
  K.date(r, 1) w.day = 9 w.hour = 16 T.mark() r.mood = 1 K.look()
  T.ok("four hours late: they are cross, and it is over", r.date == nil and r.mood == 0 and T.sent("mail") == 0, tostring(r.mood))
  K.date(r, 1) local day = r.date.day w.day = 10 w.hour = 16 w.mission = true K.look() w.hour = 20 K.look() w.mission = false T.mark() r.mood = 1 K.look() T.wait(60)
  local mails, mail = T.sent("mail") T.ok("a mission ran at the hour: excused, tomorrow at the same time, nothing counted", r.date ~= nil and r.date.day == day + 1 and r.mood == 1 and (tonumber(r.missed) or 0) <= 1 and mails == 1 and mail.subject == "Another day", tostring(r.date and r.date.day) .. ", mood " .. tostring(r.mood))
  w.day = 11 w.hour = 20 T.mark() K.look() T.ok("the next day without a mission counts as before", r.date == nil and r.mood == 0, tostring(r.mood))
  r.story, r.step = "cat", 1 K.date(r, 1)
  for i = 1, 3 do w.day = w.day + 1 w.hour = 23 T.mark() K.look() end
  T.ok("a story waits twice, then it ends by itself", r.story == nil and r.done.cat == true and T.sent("mail") == 0, tostring(r.story))
end)
T.case("somebody who cannot stand you does not come back for their story", function()
  local w = acquaint("Rosa")
  if not w then return end
  book(SMALL) talk("Good day") goodbye()
  local K, list = known() local r, b = list[1], {moments = {st_cat_2 = true}}
  r.story, r.step, r.told = "cat", 2, nil
  T.ok("angry with you: they do not go on with it", K.moment({rec = r, mood = 0}, b) == "st_cat_2" and K.moment({rec = r, mood = -2}, b) == nil)
  K.date(r, 1) w.day = 8 w.hour = 11 r.x = 60 K.look() local _, h = K.get() if not T.ok("they are there", h ~= nil and h.r == r) then return end
  K.over({m = {rec = r, mood = 1, met = 2, flags = {named = true}}, p = h.q.ped, turns = 3}) T.ok("a good talk: it goes on tomorrow", r.story == "cat" and r.date ~= nil)
  r.date, h.next = nil, nil K.over({m = {rec = r, mood = -3, met = 3, flags = {named = true}}, p = h.q.ped, turns = 3}) T.ok("you fell out: no appointment, and the story is over", r.story == nil and r.date == nil and r.done.cat == true, tostring(r.story))
  K.clear()
end)
T.case("somebody you know, and a gun before the talk", function()
  local w = acquaint("Rosa") if not w then return end
  book(SMALL) talk("Good day") goodbye()
  local K, list = known() local r = list[1] K.date(r, 1) r.mood = 1 w.day = 8 w.hour = 11 r.x = 60 K.look() local _, h = K.get() if not T.ok("they are there", h ~= nil) then return end
  local aim, S, how = true, T.need("S"), nil local leave = S.leave S.leave = function(q, why, x) how = x return leave(q, why, x) end T.later(function() S.leave = leave end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function() return aim end) T.wait(1200) local _, now = K.get()
  T.ok("they run, and it is not forgotten", now == nil and how == "flee" and r.mood == -2, tostring(how) .. ", " .. tostring(r.mood))
  aim = false K.clear()
end)
T.case("a threat to a calm one, and a second robbery", function()
  if not street() then return end
  local b, L = T.need("kit").book, T.need("kit").lines
  local function find(m, text) for _, a in ipairs(b.moments[m].answers) do if a.text:find(text, 1, true) then return a end end end
  local hang, saw, rob = find("interrupted", "Hang up or else"), find("saw_bad_talk", "You saw nothing"), find("provoke", "Your money. Now")
  T.ok("one threat alone does not scare everybody", hang and saw and hang.fx.fear == 1 and saw.fx.fear == 1, hang and hang.fx.fear)
  local function has(facts) for _, a in ipairs(L.offer(b.moments.provoke.answers, facts, function() return false end)) do if a == rob then return true end end return false end
  T.ok("nobody is robbed twice", rob ~= nil and has({mood = 0, fear = 0, cash = 0}) and not has({mood = 0, fear = 0, cash = 0, robbed = true}))
end)
T.case("the phone knows them", function()
  local w = acquaint("Rosa")
  if not w then return end
  book(SMALL) talk("Good day") goodbye()
  local K, list = known() T.mark()
  T.emit("contacts_ask", {}) T.wait(60)
  local _, v = T.sent("contacts")
  local c = v and v.list[1]
  T.ok("Contacts lists them with place and hour", v and v.from == "conversations" and c.name == "Rosa" and c.sub:find("Testville, 12:00", 1, true) ~= nil and c.acts[1].act == "meet", c and c.sub)
  T.emit("contact_call", {from = "conversations", id = c.id, act = "meet"}) T.wait(60) T.ok("an appointment by phone", list[1].date ~= nil and T.sent("date_add") == 1)
  T.emit("contact_call", {from = "conversations", id = c.id, act = "way"}) T.wait(60) T.ok("the way there", T.sent("guide_to") == 1)
  T.emit("contact_call", {from = "conversations", id = c.id, act = "drop"}) T.wait(60) T.ok("called off", list[1].date == nil and T.sent("date_drop") == 1)
end)
T.case("twelve stories, written to the end", function()
  local K, b = T.need("kit").known, T.need("kit").book
  T.ok("twelve", #K.stories == 12, #K.stories)
  local wrong, ways, meetings = {}, 0, 0
  for _, st in ipairs(K.stories) do
    if b.moments["st_" .. st.id .. "_" .. st.n + 1] then wrong[#wrong + 1] = st.id .. " has more meetings" end
    if st.n < 3 or st.n > 5 then wrong[#wrong + 1] = st.id .. ": " .. st.n .. " meetings" end
    local all = 1
    for i = 1, st.n do
      local m = b.moments["st_" .. st.id .. "_" .. i]
      meetings = meetings + 1
      if not m or #m.lines == 0 or #m.answers < 2 then wrong[#wrong + 1] = st.id .. " " .. i .. ": too little"
      else
        local free = 0
        for _, a in ipairs(m.answers) do
          if #a.when == 0 then free = free + 1 end
          local to = b.moments[a.fx.go]
          local does = to and to.lines[1].fx["do"] or ""
          local right = i == st.n and does:find("close", 1, true) or i < st.n and (does:find("next", 1, true) or i == 1 and does:find("drop", 1, true))
          if not right or not to.lines[1].fx["end"] then wrong[#wrong + 1] = st.id .. " " .. i .. ": " .. a.text end
        end
        if free < 1 then wrong[#wrong + 1] = st.id .. " " .. i .. ": answers for everybody" end
        all = all * #m.answers
      end
    end
    ways = ways + all
  end
  T.ok(meetings .. " meetings, " .. ways .. " ways through them, each with an end", #wrong == 0, table.concat(wrong, "; "))
end)
local function meeting(answer, words) T.mark() talk() reply(answer) they(words) T.answer(nil, "read") T.till(2000, function() return T.sent("talk_over") > 0 end) T.wait(60) s.day = s.day + 1 end
T.case("a story from the first word to the last", function()
  local w = acquaint("Rosa")
  if not w then return end
  T.purse(500, 0)
  local kit = T.need("kit") kit.dice = function(k) return k and 1 or 0.9 end T.later(function() kit.dice = nil end)
  w.m.tale = true T.need("people").open(w.q, "worry", nil) reply("Tell me") they("My brother went north")
  local K, list = known() local r = list[1]
  T.ok("the story is theirs", r and r.story == "brother" and r.step == 1 and T.says("Their stories") == "The lost brother 1/4", T.says("Their stories"))
  T.answer(nil, "closed") T.wait(400) while T.panel() do T.answer(nil, "read") end
  meeting("I'll keep my eyes open", "You'd do that?")
  T.ok("tomorrow it goes on, and Planner knows", r.step == 2 and r.date and r.date.day == r.told + 1 and T.sent("date_add") == 1, tostring(r.step))
  T.ok("the head says what you had with each other", K.side(w.m) == "The lost brother", K.side(w.m))
  meeting("Here, for the phone calls", "I'll pay it back")
  T.ok("$50 are lent, and that is remembered", T.purse() == 450 and r.flags.s_lent == true and r.step == 3, T.purse())
  meeting("How much does he owe?", "Two hundred")
  T.mark() talk() they("He's home! He ate everything") T.ok("they pay it back", T.till(1500, function() return T.purse() == 500 end), T.purse())
  reply("I'm glad to hear it") they("He wants to cook") T.answer(nil, "read") T.wait(300)
  T.ok("told to its end: a good deed", r.story == nil and r.done.brother == true and r.date == nil and select(2, T.sent("deed")).points == 3, tostring(r.story))
  s.day = s.day + 1 T.mark() w.m.tale = true T.need("people").open(w.q, "worry", nil) reply("Tell me") they("black bean soup") T.ok("the next time it is another one", r.story == "recipe", tostring(r.story))
  reply("Just buy a tin") they("A tin") T.answer(nil, "read") T.wait(300) T.ok("not your thing: over, for good", r.story == nil and r.done.recipe == true, tostring(r.story))
  T.toggle("They have stories to tell", false) T.need("people").open(w.q, "worry", nil) T.wait(100) T.ok("switched off nobody has one", not options():find("Tell me", 1, true), options()) T.answer(nil, "closed") T.wait(300)
end)
T.case("every story can be played", function()                -- the first answer each time, through the real mod
  local w = acquaint("Rosa")
  if not w then return end
  T.purse(2000, 0)
  local kit, people = T.need("kit"), T.need("people")
  local K = kit.known
  K.learn(w.q, w.m) w.m.flags.known = true
  local r = K.get()[1]
  T.toggle("Others put in a word", false)
  for _, st in ipairs(K.stories) do
    r.story, r.step, r.told, r.date = st.id, 1, nil, nil
    local steps = 0
    while r.story == st.id and steps < 9 do
      steps = steps + 1 w.m.mood = 1
      people.open(w.q) T.wait(20) T.answer("1") T.wait(20)
      while T.panel() do T.answer(nil, "read") T.wait(20) end
      s.day = s.day % 25 + 1 r.told = nil
    end
    T.ok(st.title .. ": " .. st.n .. " meetings", steps == st.n and r.done[st.id] == true, steps .. " meetings")
  end
end)
T.case("what people talk about, and work they know of", function()
  local w = acquaint("Rosa")
  if not w then return end
  local kit, people = T.need("kit"), T.need("people") kit.dice = function(k) return k and 1 or 0.9 end T.later(function() kit.dice = nil end)
  T.emit("headlines", {list = {}}) T.wait(60) T.ok("no news, no rumour", people.facts({m = w.m, turns = 0}).rumour == false)
  T.emit("headlines", {list = {{text = "A safe was found on a roof", kind = "crime", area = "Testville", day = 1}, {text = "The bridge is closed", kind = "traffic", area = "Testville", day = 1}}}) T.wait(60)
  people.open(w.q, "rumour") they("A safe was found on a roof") reply("Really?") T.wait(60) T.answer(nil, "closed") T.wait(400) while T.panel() do T.answer(nil, "read") end
  people.open(w.q, "rumour") T.ok("the next time another one", panel("The bridge is closed"), (T.panel() or {}).text) T.answer(nil, "closed") T.wait(400) while T.panel() do T.answer(nil, "read") end
  local env = T.need("_ENV") local emit = env.vh.emit
  T.fakeVh("emit", function(name, v) if name == "job_ask" and w.work then vh.after(50, function() T.emit("job_offer", {from = "courier", id = "night", title = "Night courier", pay = 240, minutes = 10, ok = true}) end) end return emit(name, v) end)
  people.open(w.q) reply("Ask something") reply("Let me ask you something else") reply("Do you know of any work?") T.ok("nobody offers any", panel("Not that I know of"), (T.panel() or {}).text) T.answer(nil, "closed") T.wait(400) while T.panel() do T.answer(nil, "read") end
  w.work, w.m.used = true, {} T.mark() people.open(w.q) reply("Ask something") reply("Let me ask you something else") reply("Do you know of any work?") they("Night courier. It pays $240")
  reply("I'll do it") they("Then hurry") local _, v = T.sent("job_take") T.ok("the job is taken", v and v.from == "courier" and v.id == "night", v and v.id) T.answer(nil, "read") T.wait(300)
  w.runs = {cases = true} T.need("people").fact("test", nil) T.mark()
  local r = kit.known.learn(w.q, w.m) or w.m.rec r.story, r.step, r.told = "seen", 2, nil
  people.open(w.q) reply("Let me look into it") they("You'll get a call") _, v = T.sent("case_open") T.ok("Cases gets a new one", v and v.title == "What they saw" and v.id:find("^talk%-") ~= nil, v and v.title) T.answer(nil, "read")
end)
T.case("three of you, gestures, a car window", function()
  if not street() then return end
  local w = s w.b = person({x = 1, y = 4, z = 0})
  if not w.b then return end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return e == me() and w.car and w.b or nil end)
  book(SMALL .. "@third\n* | I heard that\n") T.need("kit").dice = function(k) return k and 1 or 0.1 end
  talk("Good day") reply("Praise") T.ok("somebody beside you puts in a word", panel("I heard that"), (T.panel() or {}).text) T.ok("and you still answer the first one", options():find("Bye", 1, true) ~= nil, options())
  reply("Sorry") they("Forgotten") reply("Praise" == "" and "" or "Insult") they("Hey now") T.ok("once in a talk", not (T.panel().text):find("I heard")) goodbye()
  T.toggle("Others put in a word", false) w.m.used, w.m.mood, w.m.flags = {}, 0, {} talk() reply("Praise") they("Too kind") T.answer(nil, "closed") T.wait(300) while T.panel() do T.answer(nil, "read") end
  T.ok("gestures are off when you start", T.need("kit").set.gestures == false) T.toggle("Gestures while they speak", true)
  book(SMALL .. "@praised new\n* | Lovely | mood+1\n") w.m.used, w.m.mood = {}, 0 talk() T.mark() reply("Praise") they("Lovely") T.ok("joy: a gesture", T.called(POSE) == 1, T.called(POSE)) T.wait(1400)
  T.ok("then they turn to you again", T.called(TURN) >= 2, T.called(TURN)) T.answer(nil, "closed") T.wait(300) while T.panel() do T.answer(nil, "read") end
  T.mark() T.key("Talk through the car window") T.ok("without a car there is no window", T.told("You sit in no car"), T.notices())
  w.car, w.speed = true, 9.0 T.key("Talk through the car window") T.ok("not while you drive", T.told("Stop beside somebody first"), T.notices())
  w.speed = 0.0 w.m.used, w.m.mood = {}, 0 T.key("Talk through the car window") T.ok("standing beside them you talk", T.till(2000, function() return T.panel() ~= nil end)) w.speed = 9.0
  T.ok("driving on ends it", T.till(3000, function() local _, v = T.sent("talk_over") return v and v.how == "drove on" end))
end)
T.case("the mod goes: nobody stays held", function()
  if not street() then return end
  book(SMALL) s.m.mood = 1 talk("Good day") reply("Come") they("Lead the way") T.answer(nil, "read") T.mark()
  T.need("people").stop() T.ok("they are let go", T.last(HOLD) == 0 and T.called(WANDER) == 1 and T.get("along", "=talk") == nil)
end)

-- ---------------------------------------------------------------------------------------------------- written conversations
for i, way in ipairs({{"help", {"A blue tag", "Glad I could help", "Thank you"}, "greet_friendly, agree, thanks"}, {"joke", {"Very funny", "Not a word", "Thank you"}, "greet_friendly, thanks"}, {"rude", {"And a nice day"}, "greet_friendly, insult"}}) do
  T.case("the sample, answer " .. way[1], function()
    if not begin() then return end
    T.press("Talk to the nearest person")
    T.ok("the person is held for it", T.till(1000, function() return T.called(HOLD) >= 1 end))
    read("Hey. You look like")
    T.ok("three answers", panel("I lost my keys") and #T.panel().options == 3)
    pick(i)
    for _, words in ipairs(way[2]) do read(words) end
    ended("done", way[1])
    T.ok("the recorded lines", said() == way[3], said())
    T.ok("they go their way", T.called(WANDER) >= 1)
    T.ok("the answer was told", (select(2, T.sent("dialogue_choice")) or {}).choice == way[1])
  end)
end
T.case("nobody there, a mission, twice", function()
  if not begin() then return end
  s.alone = true T.press("Talk to the nearest person") T.ok("nobody there", T.told("nobody there"), T.notices())
  s.alone, s.mission = nil, true T.press("Talk to the nearest person") T.ok("not in a mission", T.told("a mission runs"), T.notices())
  s.mission = nil send({{text = "One"}}) panel("One")
  T.mark() send({{text = "Two"}}, {id = "other"}) T.wait(300)
  local _, v = T.sent("dialogue_refused")
  T.ok("one at a time", v and v.id == "other", v and v.why)
  T.emit("dialogue_stop", {id = "other"}) T.wait(300) T.ok("a stranger's stop does nothing", over() == nil)
  T.emit("dialogue_stop", {id = "test"}) ended("stopped")
end)
T.case("broken ones are refused", function()
  for _, b in ipairs({{}, {{go = "nowhere"}}, {{text = 5}}, {{gesture = "dance"}}, {{choices = {}}}, {{choices = {{text = "a", go = "x"}}}}, {{who = "boss"}}, {{label = "a"}, {label = "a"}}}) do
    if not begin() then return end
    send(b) T.wait(300)
    local n, v = T.sent("dialogue_refused")
    T.ok("refused", n == 1 and T.panel() == nil, v and v.why)
  end
end)
T.case("every way out", function()
  if not begin() then return end
  send({{text = "Yes?", choices = {{text = "No"}}}}) panel("Yes?") T.answer(nil, "closed") ended("closed")
  T.mark() send({{text = "Yes?", choices = {{text = "No"}}}}) panel("Yes?") T.answer(nil, "timeout") ended("timeout")
  T.mark() send({{text = "One"}, {text = "Two"}}) panel("One") s.mission = true T.answer(nil, "read") ended("scene") s.mission = nil
  T.mark() send({{text = "One"}, {text = "Two"}}) panel("One") s.dead = true T.answer(nil, "read") ended("gone") s.dead = nil
  T.mark() send({{label = "a", go = "a"}}) T.wait(2000) T.ok("a circle runs on", over() == nil) T.emit("dialogue_stop", {id = "test"}) ended("stopped")
end)
T.case("the voice is waited for", function()
  if not begin() then return end
  send({{say = "greet", text = "One"}, {text = "Two"}}) panel("One")
  s.talking = true T.answer(nil, "read") T.wait(1500)
  T.ok("not while the line is spoken", T.panel() == nil)
  s.talking = false T.ok("then it goes on", panel("Two")) T.answer(nil, "read") ended("done")
end)
T.case("gestures", function()
  for what, native in pairs({cheer = "TASK::TASK_START_SCENARIO_IN_PLACE_HASH", hands_up = "TASK::TASK_HANDS_UP", wait = "TASK::TASK_STAND_STILL", come = "TASK::TASK_GO_TO_ENTITY", flee = FLEE}) do
    if not begin() then return end
    send({{gesture = what, wait = 60}}, {still = true}) ended("done")
    T.ok(what, T.called(native) == 1, T.called(native) .. " calls")
    if what == "flee" then
      T.ok("whoever runs is not called back at once", T.called(WANDER) == 0) T.wait(16000) T.ok("but later", T.called(WANDER) == 1)
    end
  end
end)
T.case("stopped while somebody runs: they are let go at once", function()
  if not begin() then return end
  send({{gesture = "flee", wait = 60}, {text = "Two"}}, {still = true}) panel("Two")
  T.emit("dialogue_stop", {id = "test"}) ended("stopped")
  T.ok("nobody stays blocked", T.last(HOLD) == 0, tostring(T.last(HOLD)))
  T.ok("and nobody is called back", T.called(WANDER) == 0)
end)
T.case("keep: the person stays yours", function()
  if not begin() then return end
  send({{text = "One"}}, {keep = true}) read("One") ended("done")
  T.ok("no order to walk off", T.called(WANDER) == 0 and T.called(CLEAR) == 0)
end)
-- ---------------------------------------------------------------------------------------------------- the city around a talk
local function deedAt(what, points, more)
  local v = {what = what, points = points, seen = "witness", from = "test", at = {x = 0, y = 0, z = 0}}
  for k, x in pairs(more or {}) do v[k] = x end
  T.emit("deed", v) T.wait(60)
end
local function first() local kit = T.need("kit") kit.dice = function(k) return k and 1 or 0.9 end T.later(function() kit.dice = nil end) end      -- of the lines that fit the first
local function anew(w)                             -- somebody else in the same place: grown, easy, neither chatty nor quiet
  local people = T.need("people")
  w.model = POOR people.forget()
  w.m = people.mind(w.q) w.m.nature, w.m.tongue = "easy", nil
end
local function hush() while T.panel() do T.answer(nil, "read") T.wait(20) end end
T.case("somebody saw what you did", function()
  local w = street(nil, "easy")
  if not w then return end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) first()
  local people, city = T.need("people"), T.need("kit").city
  anew(w)
  T.set("lastSaw", -1e9, "=city")
  deedAt("theft", -5) T.ok("it stays with them", w.m.marks.saw_bad ~= nil and w.m.mood == -1 and w.m.fear == 1, w.m.mood .. ", " .. w.m.fear)
  T.ok("and they say so at once", panel("I saw that! Everybody saw that!"), (T.panel() or {}).text) hush()
  people.open(w.q) they("I don't want any part of it") reply("You're right. I'm not proud of it") they("Hm. Then don't do it again") T.ok("said sorry: it is over", w.m.marks.saw_bad == nil, tostring(w.m.marks.saw_bad)) hush() people.close("test") hush()
  w.m.met = 0 people.open(w.q) T.ok("the next talk begins as ever", T.panel() and not T.panel().text:find("any part of it", 1, true), (T.panel() or {}).text) people.close("test") hush()
  anew(w) T.purse(100)
  deedAt("theft", -3) hush() people.open(w.q) they("I don't want any part of it") reply("Have a coffee on me, and forget it") they("What was I going to say") T.ok("twenty dollars", T.purse() == 80, T.purse()) hush() people.close("test") hush()
  anew(w)
  deedAt("rescue", 4) hush() T.ok("a good one lifts what they think", w.m.marks.saw_good ~= nil and w.m.mood == 1, w.m.mood)
  people.open(w.q) they("I saw that. I'd like to think") reply("Somebody had to") they("True. And it was you") hush() people.close("test") hush()
  T.ok("city.lua is asked for the beginning", city.moment(w.m, T.need("kit").book) == nil)
end)
T.case("what nobody has to know", function()
  local w = street(nil, "easy")
  if not w then return end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  deedAt("theft", -5, {seen = "nobody"}) deedAt("theft", -5, {at = {x = 300, y = 0, z = 0}}) deedAt("verdict", -5) deedAt("theft", -1) deedAt("theft", -5, {who = tostring(w.q)})
  w.mission = true deedAt("theft", -5) w.mission = false
  T.toggle("Others around react", false) deedAt("theft", -5) T.toggle("Others around react", true)
  T.ok("unseen, far away, a verdict, a trifle, the one it happened to, a mission, the switch: nothing", w.m.marks.saw_bad == nil)
end)
T.case("a storm, a holiday, a match, a known face", function()
  local w = street(nil, "easy")
  if not w then return end
  local people, C = T.need("people"), T.need("kit").city
  local function f() return people.facts({m = w.m, turns = 0}) end
  local function opens(words) people.stop() w.m.met, w.m.mood = 0, 0 people.open(w.q) T.ok(words, panel(words), (T.panel() or {}).text) people.close("test") hush() end
  anew(w) first()
  T.emit("storm_state", {state = "warning", level = 3}) T.wait(60) opens("Have you got water at home?")
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) opens("There's a storm!")
  T.emit("storm_state", {state = "over", level = 3}) T.wait(60) opens("We're still here")
  T.emit("storm_state", {state = "calm"}) T.wait(60) T.ok("a clear sky after it: the storm that passed is still talked about", f().storm_past == true and not f().storm_on and not f().storm_near)
  T.set("stormAt", -1e9, "=city") C.old() T.ok("a day later nobody speaks of it", not f().storm_past)
  T.emit("city_day", {holiday = "Sunrise Day", payday = false, season = "music"}) T.wait(60) opens("Happy Sunrise Day!") T.ok("and it is music week", f().music_week == true)
  T.emit("city_day", {payday = false}) T.wait(60) T.ok("an ordinary day", not f().holiday and not f().music_week)
  T.emit("match_day", {name = "The Dome", x = 0, y = 0, from = 15, till = 17}) T.wait(60) T.ok("a match today", f().match_today == true)
  T.emit("match_over", {name = "The Dome", text = "Herons 2, Tides 1", mine = "won"}) T.wait(60) opens("Herons 2, Tides 1! Did you see it?!") T.ok("the match is no longer to come", not f().match_today)
  T.set("match", {day = -99, text = "x"}, "=city") C.old() T.ok("two days later it is old", not f().match_won and not f().match_done)
  T.emit("headlines", {list = {{text = "The bridge is closed", side = 0}, {text = "Somebody helped", side = 1, step = 2}, {text = "Somebody stole", side = -1, step = 3}}}) T.wait(60) opens("You were in the paper")
  T.emit("headlines", {list = {{text = "Somebody helped", side = 1, step = 1}}}) T.wait(60) T.ok("as long as they do not know your face nobody says so", not f().paper_good)
  T.emit("talk_fact", {name = "followers", value = 5000}) T.wait(60) w.m.luck = 11 T.ok("not everybody knows your channel", not f().followed) w.m.luck = 10 opens("From the phone!") T.emit("talk_fact", {name = "followers", value = 0}) T.wait(60) T.ok("without followers nobody", not f().followed)
  local list = {{text = "Jason stopped a thief", kind = "people", area = "Testville", day = 1, side = 1, step = 3}}
  T.emit("headlines", {list = list}) T.wait(60) people.open(w.q, "rumour") they("Hold on ... that was you!") people.close("test") hush()
  T.emit("headlines", {list = {}}) T.wait(60)
end)
T.case("two mods, one passer-by", function()
  local w = street(nil, "easy")
  if not w then return end
  local people = T.need("people")
  T.mark() people.open(w.q) T.wait(60) local n, v = T.sent("person_held") T.ok("a talk says whom it has", n == 1 and v.on == true and v.who == tostring(w.q) and v.from == "conversations", v and tostring(v.on))
  people.stop() T.wait(60) n, v = T.sent("person_held") T.ok("and lets them go", v.on == false, n) hush()
  T.emit("person_held", {who = tostring(w.q), from = "street-life", on = true}) T.wait(60)
  T.ok("whoever is in somebody else's scene is not talked to", people.open(w.q) == false and people.idle(w.q) == false) T.ok("the click does not wake the menu's own list either", T.need("begin")(w.q) == true and T.panel() == nil)
  T.emit("person_held", {who = tostring(w.q), from = "street-life", on = false}) T.wait(60) T.ok("afterwards they are", people.open(w.q) == true) people.stop() hush()
end)
T.case("somebody you know dies", function()
  local w = acquaint("Rosa")
  if not w then return end
  local K, list = known()
  K.learn(w.q, w.m) w.m.flags.known = true
  first() T.mark() K.mourn(K.get()[1], false) T.wait(60)
  local _, d = T.sent("diary_line") T.ok("the diary", d and d.text:find("Rosa is dead", 1, true) ~= nil, d and d.text) local _, p = T.sent("news") T.ok("the paper", p and p.text:find("Rosa was known", 1, true) ~= nil, p and p.text)
  K.look() T.wait(60) T.ok("no letter on the same day", T.sent("mail") == 0)
  w.day = 8 K.look() T.wait(60) local n, m = T.sent("mail") T.ok("their people write the next day", n == 1 and m.text:find("Rosa talked about you", 1, true) ~= nil, m and m.text)
  K.look() T.wait(60) T.ok("once", T.sent("mail") == 1)
  T.need("people").fact("test", nil) w.m.name = "Ben" T.need("people").open(w.q) T.ok("the others speak of it", panel("Rosa is gone"), (T.panel() or {}).text) T.need("people").close("test") hush()
  w.day = 12 T.ok("until life goes on", not T.need("people").facts({m = w.m, turns = 0}).mourning)
  T.mark() K.mourn(K.get()[1], true) w.day = 13 K.look() T.wait(60) T.ok("nobody writes to whoever did it", T.sent("mail") == 0)
  T.set("lost", nil, "=known")
end)

-- ---- the audit of 2026-12: who ran far, a load in the middle of a written conversation, lines that are brought again
T.case("somebody who ran off is their own master again, however far they got", function()
  if not street() then return end
  book(SMALL) talk("Good day") s.armed = true they("A gun") T.answer(nil, "read") s.armed = false
  s.far = 80.0 T.mark() T.wait(17000)
  local k, a = T.called(HOLD)
  T.ok("after fifteen seconds the game has them back, 80 m away", k >= 1 and a and (a[2] == false or a[2] == 0) and T.get("held", "=talk")[tostring(s.q)] == nil, tostring(k))
  T.ok("and nobody is called back from there", T.called(WANDER) == 0, T.called(WANDER))
  if not street() then return end
  book(SMALL) talk("Good day") s.armed = true they("A gun") T.answer(nil, "read") s.armed = false
  s.far = 80.0 T.mark() T.need("people").stop()
  k, a = T.called(HOLD) T.ok("the mod goes while they are far away: they too", k >= 1 and a and (a[2] == false or a[2] == 0), tostring(k))
end)
T.case("a load in the middle of a written conversation", function()
  if not begin() then return end
  send({{text = "One"}, {text = "Two"}}) panel("One") T.mark() T.emit("player_spawned", {}) T.wait(200)
  local v = over() T.ok("it ends, and whoever asked hears it", v ~= nil and v.how == "gone" and T.panel() == nil, v and v.how)
  T.ok("nobody of after the load is sent walking", T.called(WANDER) == 0 and T.called(CLEAR) == 0, T.called(WANDER))
end)
T.case("lines another mod brings: the files are read once, the same lines change nothing", function()
  local env = T.need("_ENV") local real, reads = env.vh.read_file, 0
  T.fakeVh("read_file", function(f) reads = reads + 1 return real(f) end)
  local lines = {from = "Audit test", text = "@ask\n> Where is the test? | -> audit_where\n@audit_where\n* | Over there"}
  T.later(function() T.emit("talk_lines", {from = "Audit test"}) T.wait(100) end)
  T.emit("talk_lines", lines) T.wait(100) local b = T.need("kit").book
  T.ok("the new lines are in the book, and no file was read for them", reads == 0 and b.count > 100, reads .. " reads, " .. b.count .. " lines")
  T.emit("talk_lines", lines) T.wait(100) T.ok("said again after a load: the book stands", T.need("kit").book == b)
  T.press("Read the lines again") T.ok("the row reads the disk", reads >= 9 and T.need("kit").book ~= b, reads)
end)

T.case("lines of a new mod come into the book that is there; taken back or changed, all are read anew", function()
  local kit = T.need("kit")
  local b, n, moments = kit.book, kit.book.count, #kit.book.order
  local first = b.moments.hello.lines[1]
  T.later(function() T.emit("talk_lines", {from = "Book one"}) T.emit("talk_lines", {from = "Book two"}) T.wait(200) end)
  T.emit("talk_lines", {from = "Book one", words = {"bookword"}, text = "@book_a\n* | Good book\nbookword | A word of its own"}) T.wait(100)
  T.ok("the same book, two lines more", kit.book == b and b.count == n + 2 and #b.order == moments + 1 and b.moments.hello.lines[1] == first, b.count .. " lines, before " .. n)
  T.ok("its lines are looked over: they have a weight", b.moments.book_a.lines[2].weight == 3, tostring(b.moments.book_a.lines[2].weight))
  T.emit("talk_lines", {from = "Book one", text = "@book_a\n* | Another book"}) T.wait(100)
  T.ok("changed: the old lines are gone", kit.book ~= b and #kit.book.moments.book_a.lines == 1 and kit.book.count == n + 1, kit.book.count)
  T.emit("talk_lines", {from = "Book two", text = "@book_b\n* | Never | do=somersault\n* | This one"}) T.wait(100)
  local c = kit.book
  T.ok("a mistake is left out and told", #c.problems == 1 and #c.moments.book_b.lines == 1, #c.problems)
  T.emit("talk_lines", {from = "Book three", text = "@book_c\n* | Three"}) T.wait(100)
  T.ok("while something is left out, a new one has all read anew: its words may have made it right", kit.book ~= c and #kit.book.problems == 1 and kit.book.moments.book_c ~= nil)
  for _, from in ipairs({"Book three", "Book two", "Book one"}) do T.emit("talk_lines", {from = from}) end T.wait(200)
  T.ok("all taken back: as before", kit.book.count == n and #kit.book.order == moments and #kit.book.problems == 0, kit.book.count)
end)

-- ---- the second look at how people react, 2026-12-31: fear, and what happens in the middle of a talk
local function offers() local t = {} for i, o in ipairs(T.panel() and T.panel().options or {}) do t[i] = o.text end return table.concat(t, ", ") end
T.case("frightened a minute ago: no chat about aliens", function()
  if not street() then return end
  T.emit("person_said", {what = "aimed", mood = -3, who = tostring(s.q)}) T.wait(60)
  T.ok("a gun frightens, it does not only annoy", s.m.fear >= 2, s.m.fear)
  T.need("people").open(s.q) T.wait(60) local list = offers()
  T.ok("no small talk, no questions, nothing nice", list ~= "" and not list:find("joke", 1, true) and not list:find("aliens", 1, true) and not list:find("Ask something", 1, true) and not list:find("Say something nice", 1, true), list)
  T.ok("a sorry is there, and the way out", list:find("I'm sorry about that", 1, true) and list:find("I have to go", 1, true), list)
  reply("I'm sorry about that") T.wait(60) T.ok("said sorry: the talk is a talk again", offers():find("Ask something", 1, true) ~= nil and s.m.fear <= 1, offers() .. ", " .. s.m.fear)
  while T.panel() do T.answer(nil, "read") T.wait(20) end
end)
local MORE = SMALL .. [[
@hit
* | You hit me | do=flee end
@shots
* | A shot | do=flee end
@after_you
* | They want you | do=leave end
@phone_threat
* | I hang up | do=hands_up end
]]
T.case("in the middle of a talk: your fist, a shot, the police", function()
  if not street() then return end
  book(MORE) talk("Good day") T.wait(1500) T.ok("nothing happens: the talk goes on", T.panel() and T.panel().text == "Good day", (T.panel() or {}).text)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", true) s.health = 150 they("You hit me") T.ok("they run", T.called(FLEE) >= 1) T.answer(nil, "read") s.health = nil
  if not street() then return end
  local shot = false T.fake("MISC::HAS_BULLET_IMPACTED_IN_AREA", function() return shot end)
  book(MORE) talk("Good day") T.wait(900) shot = true they("A shot") shot = false T.ok("they run from a shot", T.called(FLEE) >= 1) T.answer(nil, "read")
  if not street() then return end
  book(MORE) talk("Good day") T.wait(900) s.stars = 2 they("They want you") T.ok("and nobody wants to be seen with you", T.get("open", "=talk") == nil) T.answer(nil, "read") s.stars = 0
  if not street() then return end
  s.stars = 1 book(MORE) talk("Good day") T.wait(1500) T.ok("a star you had before is no news", T.panel() and T.panel().text == "Good day", (T.panel() or {}).text)
end)
T.case("whoever walks with you has seen enough", function()
  if not street() then return end
  book(MORE) talk("Good day") s.m.mood = 1 reply("Come") they("Lead the way") T.answer(nil, "read") T.wait(1500)
  T.ok("they walk along", T.get("along", "=talk") ~= nil) s.stars = 2 they("They want you") T.ok("and no longer", T.get("along", "=talk") == nil) T.answer(nil, "read")
end)
T.case("a gun at whoever rings the police", function()
  if not street() then return end
  book(MORE) talk("Good day") reply("Ring") they("I'm calling them") T.answer(nil, "read") T.wait(900)
  s.armed = true T.fakeVh("aimed_entity", function() return s.q end) they("I hang up") T.ok("they put the hands up", T.called(UP) == 1, T.called(UP)) T.answer(nil, "read")
  T.wait(11000) T.ok("and no star comes of it", T.called(STAR) == 0, T.called(STAR))
end)
T.case("nobody who is afraid speaks to you first", function()
  if not street() then return end
  book(SMALL) T.choose("They speak to you first", 3)
  local function soon() T.set("nextFirst", 0, "=talk") end
  s.m.fear, s.m.last = 2, vh.ticks() soon() T.wait(900) T.ok("not the frightened one", T.panel() == nil, (T.panel() or {}).text)
  s.m.fear = 0 s.m.marks.saw_bad = vh.ticks() soon() T.wait(900) T.ok("not whoever saw it", T.panel() == nil, (T.panel() or {}).text)
  s.m.marks.saw_bad = nil s.wears = {mask = true} T.set("clothAt", -99999, "=talk") T.set("worldAt", -99999, "=talk") soon() T.wait(900) T.ok("not to a mask", T.panel() == nil, (T.panel() or {}).text)
  s.wears = {} T.set("clothAt", -99999, "=talk") T.set("worldAt", -99999, "=talk") soon() T.ok("and then as ever", T.till(2500, function() return T.panel() ~= nil end)) while T.panel() do T.answer(nil, "read") T.wait(20) end
end)
T.case("nobody sees through a wall", function()
  local w = street(nil, "easy") if not w then return end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) w.far = 15.0
  local clear = false T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return clear end)
  deedAt("theft", -5) T.ok("behind a wall, 15 m away: nothing seen", w.m.marks.saw_bad == nil)
  clear = true deedAt("theft", -5) T.ok("in the open they saw it", w.m.marks.saw_bad ~= nil) while T.panel() do T.answer(nil, "read") T.wait(20) end
end)
