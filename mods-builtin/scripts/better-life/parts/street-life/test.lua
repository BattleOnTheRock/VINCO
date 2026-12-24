-- Test of Street life (docs/mod-tests.md): every event with each way it can end, what the street and the gangs think of you, looks.
-- The people exist only here: the mod gets them from vh.nearby_people, what it asks about them is answered here, what it tells
-- them is written down and never reaches the game. Where you stand, your stars and the dice belong to the case as well.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local W                                                      -- the street of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local ASK = {
  DOES_ENTITY_EXIST = function(e) return not e.gone end,
  IS_ENTITY_DEAD = function(e) return e.dead or false end,
  GET_ENTITY_COORDS = function(e) return {x = e.at.x, y = e.at.y, z = e.at.z} end,
  IS_PED_ON_FOOT = function(e) return not e.car end,
  GET_VEHICLE_PED_IS_USING = function(e) return as(e.car) end,
  IS_PED_HUMAN = function(e) return not e.animal end,
  IS_PED_RAGDOLL = function(e) return e.down or false end,
  IS_PED_IN_COMBAT = function(e, target) return e.fights == true and target == ME end,
  IS_ENTITY_A_MISSION_ENTITY = function(e) return e.mission or false end,
  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = function(e, by) return e.hurt == true and by == ME end,
  IS_PLAYER_FREE_AIMING_AT_ENTITY = function(_, e) return W.aims == e end,
  IS_PED_CUFFED = function(e) return e.cuffed == true end,
  IS_ENTITY_ON_SCREEN = function(e) return not e.unseen end,
  IS_PED_USING_SCENARIO_HASH = function(e) return e.car == nil end, IS_PED_USING_ANY_SCENARIO = function() return false end,
  GET_PED_IN_VEHICLE_SEAT = function(e) return as(e.driver) end,
  GET_ENTITY_SPEED = function(e) return e.speed or 0 end,
}
local function native(name, ...)
  local a, some = table.pack(...), nil
  for i = 1, a.n do if type(a[i]) == "table" and a[i].who then a[i] = a[i].who some = some or a[i] end end
  if not some then return vh.native(name, ...) end
  local short = name:match("::(.*)")
  if ASK[short] then return ASK[short](table.unpack(a, 1, a.n)) end
  if short:find("^_?GET_") or short:find("^IS_") or short:find("^HAS_") or short:find("^DOES_") then T.fail("a question this test does not know", name) return nil end
  W.did[#W.did + 1] = {what = short, who = some.name, args = a}
  if not W.mute[name] then W.mute[name] = true T.fake(name, nil) end
  local b = table.move(a, 1, a.n, 1, {})                     -- the host still checks the number and kind of the arguments
  for i = 1, a.n do if type(b[i]) == "table" and b[i].name then b[i] = nil end end
  return vh.native(name, table.unpack(b, 1, a.n))
end
local function did(what, who)                                -- times, the last arguments
  local n, last = 0, nil
  for _, d in ipairs(W.did) do if d.what == what and (not who or d.who == who) then n, last = n + 1, d.args end end
  return n, last
end
local function all() local o = {} for _, d in ipairs(W.did) do o[#o + 1] = d.who .. " " .. d.what end return #o > 0 and table.concat(o, ", ") or "nothing" end
local function person(name, metres, more)                    -- metres to the east of you
  local e = {name = name, model = "a_m_y_someone", at = {x = W.at.x + metres, y = W.at.y, z = W.at.z}}
  for k, v in pairs(more or {}) do e[k] = v end
  W.people[#W.people + 1] = e
  return e
end
local function officer(metres) return person("officer", metres, {model = "s_m_x_vc_policeambient_00"}) end
local function go(to) W.at = {x = to.x, y = to.y, z = to.z} end
local function run()                                         -- what the mod put off until later happens now
  local list = W.after W.after = {}
  for _, fn in ipairs(list) do fn() end
end

local talk                                                   -- the mod's own vh.talk
local KEYS = {}                                              -- a model's name <-> its number, as the game has it
local function keyOf(name) if not KEYS[name] then KEYS[#KEYS + 1] = name KEYS[name] = #KEYS + 1000 end return KEYS[name] end
local NEW = {"Street musicians", "Runaway dogs", "Drunks without a way home", "Confused old people", "Neighbours' quarrels", "Fake charity collectors", "Proposals", "Open cars with the key in"}
local function forget()                                      -- the mod knows nothing of what was before
  if T.get("ev") then T.need("finish")() end                 -- its question goes with it
  T.need("arrest").stop()
  for k, v in pairs({ev = false, nextAt = vh.ticks() + 1e9 // 1, menuOpen = false, otherAt = -99999, nextTell = 0, nextGang = 0, nextAnger = 0, nextHelp = 0, nextStare = 0, nextWord = 0, hurtCount = 0, nameBefore = 50}) do T.set(k, v or nil) end
  for _, k in ipairs({"angry", "hurtOnes", "watched", "gangs", "copModel", "gangModel"}) do T.set(k, {}) end
  T.set("name", {value = 50, streak = 0, best = 0})
  T.set("stats", {done = 0, earned = 0, missed = 0, kinds = {}})
  T.set("looks", {look = 100, blood = 0, at = -99999})
  T.need("back").clear() T.need("ranks").stop() T.need("areas").reset()
end
local function street(more)
  if T.get("ev") then T.need("finish")() end                 -- what still runs ends in its own street
  if W then T.need("arrest").stop() end
  W = {people = {}, did = {}, mute = {}, marks = {}, after = {}, said = {}, at = vh.native("ENTITY::GET_ENTITY_COORDS", ME, true), stars = 0, dice = 1, day = 7}
  for k, v in pairs(more or {}) do W[k] = v end
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = W.at.x, y = W.at.y, z = W.at.z} end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return W.dead or false end)
  T.fake("PED::IS_PED_ON_FOOT", function() return not W.driving end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return W.driving and ME or nil end)   -- you: any thing will do for the car
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return W.stars end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return W.day end)
  T.fakeVh("native", native)
  T.fakeVh("nearby_people", function(radius, most)
    local out = {}
    for _, e in ipairs(W.people) do if not e.gone and not e.dead and far(e.at, W.at) <= radius then out[#out + 1] = e end end
    table.sort(out, function(a, b) return far(a.at, W.at) < far(b.at, W.at) end)
    for i, e in ipairs(out) do out[i] = i <= most and as(e) or nil end
    return out
  end)
  T.fakeVh("model_key", function(e) return type(e) == "table" and keyOf(e.who.model) or 1 end)
  T.fakeVh("model_name", function(key) return KEYS[key - 1000] or tostring(key), "ped" end)
  T.fakeVh("find_model", function(name) return keyOf(name), "ped" end)
  T.fakeVh("story_person", function(e) return type(e) == "table" and e.who.story == true end)
  T.fakeVh("street", function() return nil, nil, W.area or "Ocean Beach", "Vice Beach" end)
  T.fakeVh("world_to_screen", function(x) if W.sees then return .5, .5 end end)
  T.fakeVh("nearby_vehicles", function() local out = {} for _, c in ipairs(W.cars or {}) do out[#out + 1] = as(c) end return out end)
  T.fakeVh("spawn_ped", function(key, at)                    -- who the mod makes is as invented as the rest
    if W.noSpawn then return nil end
    local e = {name = "made " .. #W.people + 1, model = KEYS[key - 1000] or "?", at = {x = at.x, y = at.y, z = at.z}, made = true, animal = (KEYS[key - 1000] or ""):find("_dog_") ~= nil}
    W.people[#W.people + 1] = e W.made = e
    return as(e)
  end)
  for _, f in ipairs({"release", "delete"}) do T.fakeVh(f, function(e) e.who.let = f if f == "delete" then e.who.gone = true end return true end) end
  T.fakeVh("mission", function() return W.mission or false end)
  T.fakeVh("paused", function() return W.paused or false end)
  T.fakeVh("road_near", function(at) if W.noRoad then return nil end return {x = at.x, y = at.y, z = at.z}, 0.0 end)
  T.fakeVh("say", function(e, what) W.said[#W.said + 1] = e.who.name .. " " .. what return true end)
  T.fakeVh("after", function(_, fn) W.after[#W.after + 1] = fn end)
  T.fakeVh("marker_add", function(at) W.marks[#W.marks + 1] = {at = at} return #W.marks end)
  T.fakeVh("marker_add_for", function(e) W.marks[#W.marks + 1] = {on = e.who.name} return #W.marks end)
  T.fakeVh("marker_colour", function(id, colour) W.marks[id].colour = colour return true end)
  T.fakeVh("marker_remove", function(id) W.marks[id].gone = true return true end)
  talk = talk or T.need("_ENV").vh.talk
  T.fakeVh("talk", function(spec)                            -- a panel beside a person: the real one gets everything but the invented person
    local mine = {}
    for k, v in pairs(spec) do if k ~= "ped" then mine[k] = v end end
    W.beside = spec.ped and spec.ped.who.name
    return talk(mine)
  end)
  local dice = setmetatable({random = function(low, high) if not low then return .5 end return high and low or math.min(W.dice, low) end}, {__index = math})
  for _, from in ipairs({"", "=street-back", "=street-ranks", "=street-more"}) do      -- no luck: a sum is its lowest, every throw of the dice shows W.dice
    local env = T.need("_ENV", from ~= "" and from or nil)
    local was = rawget(env, "math")
    if was ~= dice then env.math = dice T.later(function() env.math = was end) end
  end
  local function alone() W.people = {} T.set("nextGang", 0) T.need("gangTick")(vh.ticks()) forget() end   -- no gang near any more
  T.later(function() alone() T.set("nextAt", 0) end)
  alone()
  W.did = {}
  T.toggle("Reputation", true) T.toggle("My looks matter", true) T.toggle("Gangs remember me", true) T.toggle("Events happen by themselves", true)
  for _, r in ipairs(NEW) do T.toggle(r, false) end          -- their own cases switch them on, or start them by the row
  T.slide("Reward", 100) T.slide("Time you have", 90)
  T.purse(5000)
  T.mark()
end
local function marked()                                      -- who and what is marked on the map now
  local o = {}
  for _, m in ipairs(W.marks) do if not m.gone then o[#o + 1] = (m.on or "a place") .. " " .. tostring(m.colour) end end
  return table.concat(o, ", ")
end
local function begin(row) W.did, W.after, W.said = {}, {}, {} T.mark() T.press(row) T.wait(60) return T.get("ev") ~= nil end
local function over() return T.get("ev") == nil end
local function won() return T.purse() - 5000 end
local function points() return T.get("name").value - 50 end
local function stand(seconds)                                -- you have been standing there that long
  T.wait(60)
  if T.get("ev") and T.get("ev").nearSince then T.get("ev").nearSince = vh.ticks() - seconds * 1000 end
  T.wait(60)
end
local function done() return T.says("Helped / missed") end
local function asked()                                       -- the open question in one line, or nil
  local p = T.panel()
  if not p then return nil end
  local o = {}
  for _, a in ipairs(p.options) do o[#o + 1] = a.text .. (a.right ~= "" and " " .. a.right or "") end
  return p.name .. ": " .. p.text .. " [" .. table.concat(o, " / ") .. "]"
end
local function told() return T.notices() .. "; $" .. won() .. ", reputation " .. string.format("%+d", points()) end
-- after an event: nobody is kept, no marker stays. Whoever fled is let go a while later.
local function clean(...)
  run()
  local bad = {}
  for _, who in ipairs({...}) do
    local held, last = did("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who)
    if held == 0 or last[2] ~= false or did("TASK_WANDER_STANDARD", who) == 0 then bad[#bad + 1] = who end
  end
  if marked() ~= "" then bad[#bad + 1] = "marker on " .. marked() end
  T.ok("everybody goes their way, the markers are gone", #bad == 0, #bad == 0 and table.concat({...}, ", ") or "still there: " .. table.concat(bad, ", "))
end

T.case("nobody suitable", function()
  street()
  for _, row in ipairs({"Purse snatchers", "Street fights", "Muggers", "Lost wallets", "Somebody fainted", "Lost tourists", "Hungry strangers", "Parcels for a gang", "Start an event now"}) do
    local started = begin(row)
    T.ok(row .. " in an empty street", not started and T.told("Nobody suitable around"), T.notices())
  end
  person("officer", 20, {model = "s_m_x_vc_policeambient_00"}) person("driver", 20, {car = {name = "a car"}}) person("dog", 20, {animal = true}) person("enemy", 20, {fights = true})
  T.ok("officers, drivers, dogs and who fights you are no choice", not begin("Hungry strangers") and #W.did == 0, all())
end)

T.case("a purse snatcher", function()
  street()
  local victim, thief = person("victim", 10), person("thief", 40)
  T.ok("somebody runs from somebody", begin("Purse snatchers") and did("TASK_FLEE_PED", "thief") == 1 and marked() == "thief red", all() .. "; marked: " .. marked())
  local line, task = T.task("event")
  T.ok("the task stands at the top with the time left", task and task.left:find("catch them on foot", 1, true) ~= nil and task.right:find("^[89]%d s$") ~= nil and not task.warn, tostring(line))
  local _, args = did("TASK_FLEE_PED", "thief")
  T.ok("the flight ends with 0, 0", args and args[3] == 0 and args[4] == 0, args and args[3] .. ", " .. args[4] or "no flight")
  W.driving = true thief.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} T.wait(60)
  T.ok("from a car nobody is caught", not over(), T.says("Now"))
  W.driving = false T.wait(60)
  T.ok("caught on foot: $150, a good deed", over() and won() == 150 and points() == 5 and T.told("You caught the purse snatcher") and done() == "1 / 0", told())
  T.ok("the victim says thanks, or the thief does", #W.said == 1, table.concat(W.said, ", "))
  clean("victim", "thief")

  street() victim, thief = person("victim", 10), person("thief", 40) officer(30)
  begin("Purse snatchers") thief.down = true thief.at = {x = W.at.x + 20, y = W.at.y, z = W.at.z} T.wait(60)
  T.ok("knocked down, with an officer near: $250 and he is arrested", over() and won() == 250 and points() == 6 and T.told("the police take over") and did("TASK_ARREST_PED", "officer") == 1 and did("TASK_HANDS_UP", "thief") == 1, told() .. "; " .. all())
  clean("victim")
  local n, v = T.sent("suspect_ready")
  T.ok("the patrol car is asked for him, both wait", n == 1 and v.who == "thief" and v.from == "street-life" and T.need("arrest").has(as(thief)), T.says("Last arrest"))
  T.emit("suspect_state", {who = "thief", state = "coming"}) T.wait(100) T.emit("suspect_state", {who = "thief", state = "here"}) T.wait(100) W.did = {}
  T.emit("suspect_state", {who = "thief", state = "taken"}) T.wait(100)
  T.ok("taken away: the officer goes his way, the thief is the car's", T.says("Last arrest") == "taken away in a patrol car" and did("TASK_WANDER_STANDARD", "officer") == 1 and did("TASK_WANDER_STANDARD", "thief") == 0, all())

  street() person("victim", 10) thief = person("thief", 40)
  begin("Purse snatchers") thief.at.x = W.at.x + 210 T.wait(60)
  T.ok("200 m ahead he got away", over() and won() == 0 and points() == 0 and T.told("got away") and done() == "0 / 1", told())
  street() person("victim", 10) thief = person("thief", 40)
  begin("Purse snatchers") thief.dead = true T.wait(60)
  T.ok("killed: nobody wanted that", over() and won() == 0 and points() == -6, told())
end)

T.case("a street fight", function()
  street()
  local a, b = person("one", 10), person("two", 14)
  T.ok("two go for each other", begin("Street fights") and did("TASK_COMBAT_PED", "one") == 1 and did("TASK_COMBAT_PED", "two") == 1, all())
  W.aims = b T.wait(60)
  T.ok("a gun ends it: $80, a small good deed", over() and won() == 80 and points() == 2, told())
  clean("one", "two")
  street() person("one", 10) person("two", 14)
  begin("Street fights") go({x = W.at.x + 12, y = W.at.y, z = W.at.z}) stand(2)
  T.ok("two seconds between them are too few", not over(), T.says("Now"))
  stand(3.1)
  T.ok("three seconds talk them out of it: $120, worth more", over() and won() == 120 and points() == 5, told())
  clean("one", "two")
  street() person("one", 10) b = person("two", 14)
  begin("Street fights") b.dead = true T.wait(60)
  T.ok("one did not get up again", over() and won() == 0 and T.told("Too late"), told())
end)

T.case("a mugger", function()
  local function meet(metres, more) street(more) local m = person("mugger", 20) begin("Muggers") m.at.x = W.at.x + metres T.wait(60) return m end
  local m = meet(20)
  T.ok("he comes for you", not over() and did("TASK_GO_TO_ENTITY", "mugger") == 1 and marked() == "mugger red", all())
  T.ok("from 20 m he asks nothing yet", not asked(), tostring(asked()))
  W.aims = m T.wait(60)
  T.ok("aimed at in time: he runs, $50", over() and won() == 50 and points() == 2 and did("TASK_FLEE_PED", "mugger") == 1, told())
  clean("mugger")
  meet(20) T.key("Say yes in an event") T.wait(60)
  T.ok("the second key, from 20 m: he is not here yet", not over() and won() == 0, T.says("Now"))
  m = meet(11)
  T.ok("close to you he wants the $60", asked() == "A mugger: Your cash, right now! [Hand over $60 / No way]", tostring(asked()))
  T.answer("yes") T.ok("yes from 11 m: not before he is here", not over() and won() == 0, T.says("Now"))
  m.at.x = W.at.x + 8 T.wait(60)
  T.ok("yes: $60, nobody gets hurt", over() and won() == -60 and points() == 0, told())
  clean("mugger")
  meet(8) T.purse(0) T.answer("yes")
  T.ok("empty pockets: he leaves", over() and T.told("Your pockets are empty"), T.notices())
  for _, a in ipairs({{"no", "No way"}, {nil, "no answer in time", "timeout"}}) do
    m = meet(8) T.answer(a[1], a[3])
    T.ok(a[2] .. ": nothing is paid, and he comes on", not over() and won() == 0 and not asked(), told())
    m.at.x = W.at.x + 15 T.wait(60) m.at.x = W.at.x + 2 stand(4.1)
    T.ok(a[2] .. ": he asks once, then he takes it", over() and won() == -80 and not asked(), told())
  end
  m = meet(8) W.aims = m T.wait(60)
  T.ok("aimed at while he asks: the question goes", over() and won() == 50 and not asked(), tostring(asked()))
  m = meet(2) stand(3.5)
  T.ok("he needs four seconds beside you", not over(), T.says("Now"))
  m.at.x = W.at.x + 6 T.wait(60) m.at.x = W.at.x + 2 T.wait(700)
  T.ok("you got away from him: the four seconds begin anew", not over(), told())
  stand(4.1)
  T.ok("then your money is gone: $80", over() and won() == -80 and T.told("You were mugged"), told()) do local k, e = T.sent("expense") T.ok("stolen is no shopping: no sales tax on it", k == 1 and e.kind == "lost" and e.sum == 80 and e.free and select(2, T.sent("untaxed")).amount == -80, k) end
  meet(2) T.purse(30) stand(4.1)
  T.ok("never more than you have", T.purse() == 0 and T.told("You were mugged: $30 gone"), T.notices())
  meet(2) T.purse(0) stand(4.1)
  T.ok("nothing on you: nothing gone", T.purse() == 0 and T.told("found nothing"), T.notices())
  m = meet(8) m.down = true T.wait(60)
  T.ok("knocked down: $50", over() and won() == 50 and points() == 1, told())
  meet(125)
  T.ok("120 m away you lost him", over() and won() == 0 and T.told("You lost the mugger"), told())
  meet(20) W.stars = 1 T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60)
  T.ok("the police do not end this one", not over(), T.says("Now"))
end)

T.case("a good name brings help", function()
  local function meet(value, dice)
    street({dice = dice}) T.get("name").value = value
    local m = person("mugger", 20) person("somebody", 25)
    begin("Muggers") m.at.x = W.at.x + 8 T.wait(60)
  end
  meet(65, 40)
  T.ok("Respected: somebody steps in", T.told("steps in") and did("TASK_COMBAT_PED", "somebody") == 1, all())
  T.get("ev").friend = vh.ticks() - 6100 T.wait(60)
  T.ok("the mugger runs from the two of you", over() and T.told("runs from the two of you") and T.get("name").value == 66 and won() == 0, T.notices())
  clean("mugger", "somebody")
  meet(65, 41) T.ok("not every time", not T.told("steps in"), T.notices())
  meet(64, 1) T.ok("an unknown stays alone", not T.told("steps in"), T.notices())
  T.toggle("Reputation", false) meet(100, 1) T.toggle("Reputation", false)
  T.get("ev").helped = nil W.did = {} T.mark() T.wait(60)
  T.ok("without Reputation nobody knows you", did("TASK_COMBAT_PED") == 0, all())
end)

T.case("a lost wallet", function()
  local owner
  local function find()
    street() owner = person("owner", 10) person("somebody", 20) person("far one", 50)
    local on, home = begin("Lost wallets"), W.at
    T.wait(60) T.key("Say yes in an event") T.wait(60)       -- too early: there is nothing to keep yet
    local early = not over()
    go({x = W.at.x + 50, y = W.at.y, z = W.at.z}) W.first = marked() T.wait(60)
    return on and early, home
  end
  local on, home = find()
  T.ok("the owner waits, the wallet is marked", on and W.first == "owner green, a place yellow", W.first)
  T.ok("found: only the owner is marked now", marked() == "owner green" and T.says("Now") == "The wallet: bring it back to its owner", marked() .. "; " .. T.says("Now"))
  T.ok("and you are asked", asked() == "The wallet: $80 inside. Nobody is looking. [Keep the money / Bring it back]", tostring(asked()))
  local function back() go({x = home.x + 8, y = home.y, z = home.z}) T.wait(60) return over() and won() == 80 and points() == 5 and not asked() end
  T.ok("brought back: $80, a good deed, the question goes", back(), told())
  clean("owner")
  find() T.answer("yes")
  T.ok("kept: $80, and somebody saw it", over() and won() == 80 and points() == -8 and done() == "0 / 1", told())
  find() T.key("Say yes in an event") T.wait(60)
  T.ok("the second key does the same, the question goes", over() and won() == 80 and points() == -8 and not asked(), told())
  home = select(2, find()) T.answer("no")
  T.ok("no: nothing in your pocket, it goes on", not over() and won() == 0 and points() == 0, told())
  T.ok("and the owner still gets it", back(), told())
  home = select(2, find()) T.answer(nil, "timeout")
  T.ok("no answer in time is no yes", not over() and won() == 0 and points() == 0 and back(), told())
  find() owner.dead = true T.wait(60)
  T.ok("the owner is gone", over() and won() == 0, told())
end)

T.case("somebody fainted", function()
  local function fall(more) street(more) local who = person("somebody", 20) begin("Somebody fainted") return who end
  local who = fall()
  T.ok("they lie down", did("TASK_KNOCKED_OUT", "somebody") == 1 and marked() == "somebody green", all())
  who.down = true T.get("ev").nextDown = 0 T.wait(60)
  T.ok("lying there they are left alone", did("TASK_KNOCKED_OUT") == 1, did("TASK_KNOCKED_OUT") .. " times told")
  go({x = who.at.x - 2, y = who.at.y, z = who.at.z}) stand(5)
  T.ok("five seconds beside them are too few", not over(), T.says("Now"))
  stand(6.1)
  T.ok("six are enough: $60, the best deed", over() and won() == 60 and points() == 6, told())
  clean("somebody")
  -- asked of somebody far away, whose body slept, the task ended the game (2026-12-22): only near, on foot, not while paused
  for _, c in ipairs({{"46 m away", 46}, {"at the wheel", 20, {car = {name = "a car"}}}, {"while the game is paused", 20, nil, true}}) do
    who = fall({paused = c[4]}) W.did = {} T.get("ev").nextDown = 1e12 // 1
    who.at.x = W.at.x + c[2] for k, v in pairs(c[3] or {}) do who[k] = v end
    T.get("ev").nextDown = 0 T.wait(60)
    T.ok(c[1] .. ": nobody is laid down", did("TASK_KNOCKED_OUT") == 0, did("TASK_KNOCKED_OUT") .. " times told")
  end
  who = fall() who.at.x = W.at.x + 95 T.wait(60)
  T.ok("walked away: no reproach", over() and points() == 0 and T.told("Somebody else looked after them"), told())
  who = fall() who.dead = true T.wait(60)
  T.ok("nobody can help any more", over() and points() == -5, told())
  fall() T.get("ev").started = vh.ticks() - 90100 T.wait(60)
  T.ok("too late: they got up on their own", over() and points() == 0 and T.told("Nobody helped"), told())
end)

T.case("a lost tourist", function()
  local function meet(more) street(more) local t = person("tourist", 10) return t, begin("Lost tourists") end
  local t, on = meet()
  local goal = T.get("ev") and T.get("ev").goal
  T.ok("the goal is 80 to 320 m away and marked", on and far(goal, W.at) >= 80 and far(goal, W.at) <= 320 and marked() == "tourist green, a place yellow", goal and string.format("%.0f m, %s", far(goal, W.at), marked()) or "no goal")
  local _, guide = T.sent("guide_to")
  T.ok("Map markers hears the way", guide and guide.from == "street-life" and math.abs(guide.x - goal.x) < 1, guide and guide.name or "nothing")
  T.ok("they follow you", did("TASK_GO_TO_ENTITY", "tourist") == 1, all())
  T.ok("there is time for the walk", T.get("ev").limit == 240, T.get("ev").limit .. " s")
  go(goal) t.at = {x = goal.x + 30, y = goal.y, z = goal.z} T.wait(60)
  T.ok("you are there, they are not", not over(), T.says("Now"))
  t.at.x = goal.x + 10 T.wait(60)
  T.ok("both there: $120, a good deed", over() and won() == 120 and points() == 6 and T.sent("guide_off") == 1, told())
  clean("tourist")
  t = meet() t.at.x = W.at.x + 65 T.wait(60)
  T.ok("60 m apart: lost", over() and won() == 0 and points() == -1, told())
  t = meet() t.dead = true T.wait(60)
  T.ok("the tourist is gone", over() and points() == -6, told())
  _, on = meet({noRoad = true})
  T.ok("no road, no walk", not on and T.told("Nobody suitable"), T.notices())
end)

T.case("a hungry stranger", function()
  local function meet(metres, purse) street() if purse then T.purse(purse) end local h = person("stranger", 10) begin("Hungry strangers") h.at.x = W.at.x + metres T.wait(60) return h end
  meet(10) T.ok("from 10 m nobody asks", not asked(), tostring(asked()))
  T.key("Say yes in an event") T.wait(60)
  T.ok("the second key, from 10 m: stand next to them", not over() and T.told("Stand next to them") and won() == 0, T.notices())
  local h = meet(10) W.driving = true h.at.x = W.at.x + 2 T.wait(60)
  T.ok("nobody asks through the window of a car", not asked(), tostring(asked()))
  W.driving = false T.wait(60)
  T.ok("beside them, on foot, they ask", asked() == "Hungry stranger: \"Could you spare something to eat?\" [Buy a meal $15 / Not today]" and W.beside == "stranger", tostring(asked()))
  T.answer("yes")
  T.ok("a meal for $15, the street sees it", over() and won() == -15 and points() == 7 and done() == "1 / 0", told())
  clean("stranger")
  meet(2) T.answer("no")
  T.ok("not today: over, no reproach, nothing missed", over() and won() == 0 and points() == 0 and done() == "0 / 0", told())
  clean("stranger")
  h = meet(2) T.answer(nil, "timeout")
  T.ok("no answer: no meal, and they do not ask again at once", not over() and won() == 0 and not asked(), told())
  h.at.x = W.at.x + 9 T.wait(60) h.at.x = W.at.x + 2 T.wait(60)
  T.ok("come back and they ask again", asked() ~= nil, tostring(asked()))
  h.at.x = W.at.x + 6 T.answer("yes")
  T.ok("yes, but they went on: stand next to them", not over() and won() == 0 and T.told("Stand next to them"), T.notices())
  h.at.x = W.at.x + 2 T.wait(60)
  T.ok("there they ask again", asked() ~= nil, tostring(asked()))
  T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60)
  T.ok("the police come: the question goes", over() and not asked(), tostring(asked()))
  meet(2, 10) T.answer("yes")
  T.ok("without $15 no meal", over() and T.purse() == 10 and points() == 0 and T.told("No meal"), T.notices())
  meet(85)
  T.ok("walked away: no word, no reproach", over() and points() == 0 and done() == "0 / 0", told())
  h = meet(10) h.dead = true T.wait(60)
  T.ok("dead: that counts against you", over() and points() == -5, told())
end)

T.case("a parcel for a gang", function()
  local function meet(v) street() T.set("gangs", {italian = {v = v or 50, day = 7}}) person("italian", 10, {model = "g_m_m_italian_01"}) T.set("nextGang", 0) T.wait(60) return begin("Parcels for a gang") end
  local on = meet()
  local goal = T.get("ev") and T.get("ev").goal
  T.ok("one of them asks you", on and T.says("Now"):find("A parcel for The Italians", 1, true) ~= nil and marked() == "a place yellow", T.says("Now") .. "; " .. marked())
  local metres = goal and far(goal, W.at) or 0
  T.ok("the goal is 200 to 700 m away, with time for it", metres > 200 and metres <= 701 and T.get("ev").limit >= 150 and T.get("ev").limit >= metres / 4, string.format("%.0f m in %d s", metres, T.get("ev").limit))
  W.stars = 1 T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60)
  T.ok("the police do not end it", not over(), T.says("Now"))
  T.get("name").value = 50 T.get("name").streak = 0 go(goal) T.wait(60)
  T.ok("delivered: $150, the gang remembers, no good deed", over() and won() == 150 and T.get("gangs").italian.v == 58 and points() == 0, told())
  T.ok("it counts as done, not as missed", done() == "1 / 0" and T.says("Most often") == "Parcels for a gang", done() .. ", most often " .. T.says("Most often"))
  meet() T.get("ev").started = vh.ticks() - 1000 * T.get("ev").limit - 100 T.wait(60)
  T.ok("too late: no money", over() and won() == 0 and T.told("Too late with the parcel") and T.get("gangs").italian.v == 50, told())
  T.ok("who dislikes you has no parcel", not meet(35), T.notices())
end)

T.case("events by themselves", function()
  street() person("stranger", 10)
  local function due() if T.get("ev") then T.need("finish")() end T.set("nextAt", vh.ticks() - 1) T.mark() T.wait(60) return not over() end
  T.ok("when the time has come", due(), T.says("Now"))
  T.press("End the event") T.wait(60)
  T.ok("End the event", over() and T.told("Event ended") and marked() == "", T.notices())
  T.slide("One about every", 3)
  local left = (T.get("nextAt") - vh.ticks()) / 60000
  T.near("One about every 3 min: the next in 2.1 to 3.9", left, 3, .92)
  T.slide("One about every", 15) left = (T.get("nextAt") - vh.ticks()) / 60000
  T.near("every 15 min", left, 15, 4.6)
  W.stars = 1 T.ok("never while you are wanted", not due(), T.says("Now")) W.stars = 0
  W.mission = true T.ok("never during a mission", not due(), T.says("Now")) W.mission = false
  T.emit("event_running", {id = "city-traffic"}) T.wait(60)
  T.ok("one at a time: another part has one", not due(), T.says("Now"))
  T.set("otherAt", -99999)
  W.mission = true T.ok("never during a mission", not due(), T.says("Now"))
  T.ok("unless you ask for it", begin("Hungry strangers"), T.says("Now")) W.mission = false
  local home = W.at
  for i, z in ipairs({{-2830, -2880}, {-5070, 1710}}) do     -- the middles of the two prisons, 230 m around them
    local function stands(metres) T.press("End the event") W.people = {} go({x = z[1] + metres, y = z[2], z = 10}) person("inmate", 10) end
    stands(0) local middle = due() stands(229) local edge = due() stands(231) local outside = due()
    T.ok("prison " .. i .. ": nothing by chance inside, but outside", not middle and not edge and outside, string.format("middle %s, 229 m %s, 231 m %s", tostring(middle), tostring(edge), tostring(outside)))
    stands(0) T.ok("prison " .. i .. ": one you start yourself does", begin("Hungry strangers"), T.says("Now"))
  end
  T.press("End the event") go(home) W.people = {} person("stranger", 10)
  T.emit("menu_opened", {}) T.wait(60) T.ok("not while the menu is open", not due(), T.says("Now")) T.emit("menu_closed", {}) T.wait(60)
  T.toggle("Events happen by themselves", false) T.ok("switched off", not due(), T.says("Now"))
  T.toggle("Events happen by themselves", true) T.set("nextAt", vh.ticks() + 1e9 // 1)
  begin("Hungry strangers") T.press("Muggers") T.wait(60)
  T.ok("a second one has to wait", T.told("One is running"), T.notices())
  T.set("nextTell", 0) T.wait(60)
  T.ok("other parts hear that one runs", T.sent("event_running") >= 1, T.sent("event_running") .. " times")
  T.emit("wanted_changed", {level = 2, was = 0}) T.wait(60)
  T.ok("the police came: over", over() and T.told("The police came"), T.notices())
  begin("Hungry strangers") W.dead = true T.wait(60) W.dead = false
  T.ok("you die: over", over(), T.notices())
  local rows = {"Purse snatchers", "Street fights", "Muggers", "Lost wallets", "Somebody fainted", "Lost tourists", "Hungry strangers", "Parcels for a gang"}
  person("second", 12) person("third", 45)
  for _, r in ipairs(rows) do T.toggle(r, r == "Somebody fainted") end
  T.ok("only the kinds that are switched on", due() and T.get("ev").kind == "faint", T.says("Now"))
  T.toggle("Somebody fainted", false) T.ok("none switched on: none", not due(), T.says("Now"))
end)

T.case("the time you have", function()
  street() person("stranger", 10)
  T.slide("Time you have", 30) begin("Hungry strangers")
  T.wait(60) local _, task = T.task("event")
  T.ok("30 s, no hurry yet", task and (task.right == "30 s" or task.right == "29 s") and not task.warn, task and task.right or "no line")
  T.get("ev").started = vh.ticks() - 29000 T.wait(60) _, task = T.task("event")
  T.ok("29 of 30 s: the line warns", not over() and task and task.right == "1 s" and task.warn, task and task.right or "no line")
  T.get("ev").started = vh.ticks() - 30100 T.wait(60) T.ok("30 s: over", over() and T.told("The hungry stranger moves on"), T.notices())
end)

T.case("your name", function()
  street()
  local function deed(p) T.emit("deed", {points = p}) T.wait(60) end
  for _, t in ipairs({{0, "Feared"}, {19, "Feared"}, {20, "Disliked"}, {40, "Unknown"}, {65, "Respected"}, {85, "Loved"}}) do
    T.get("name").value = t[1]
    T.ok(t[1] .. " of 100", T.says("The street calls you") == t[2] .. " (" .. t[1] .. " of 100)", T.says("The street calls you"))
  end
  T.get("name").value = 63 T.mark() deed(2)
  T.ok("a step up is told", T.told("The street calls you respected now"), T.notices())
  T.get("name").value = 98 deed(5) T.ok("never over 100", T.get("name").value == 100, tostring(T.get("name").value))
  T.get("name").value = 3 deed(-8) T.ok("never under 0", T.get("name").value == 0, tostring(T.get("name").value))
  T.set("name", {value = 50, streak = 0, best = 0}) for _ = 1, 3 do deed(1) end
  T.ok("three good deeds in a row", T.says("Good deeds in a row / best") == "3 / 3", T.says("Good deeds in a row / best"))
  deed(-1) T.ok("a bad one ends the row, the best stays", T.says("Good deeds in a row / best") == "0 / 3", T.says("Good deeds in a row / best"))
  for _, e in ipairs({{"city_job_done", {}, 3}, {"police_arrest", {}, 2}, {"courier_delivered", {}, 1}, {"taxi_boarded", {}, 1}, {"wanted_changed", {level = 2, was = 0}, -6}, {"wanted_changed", {level = 0, was = 2}, 0},
                      {"talked", {what = "give", first = true}, 1}, {"talked", {what = "insult", first = true}, -1}, {"talked", {what = "threaten", first = true}, -3}, {"talked", {what = "insult"}, 0}}) do
    T.set("name", {value = 50, streak = 0, best = 0}) T.emit(e[1], e[2]) T.wait(120)
    T.ok(e[1] .. (e[2].what and " " .. e[2].what or "") .. (e[2].level and " to " .. e[2].level or "") .. (e[2].what and not e[2].first and " again" or ""), points() == e[3], string.format("%+d, wanted %+d", points(), e[3]))
  end
  T.set("name", {value = 57, streak = 0, best = 0}) T.set("nameBefore", 50)
  T.mark() T.emit("day_ask", {peek = true}) T.wait(60) T.emit("day_ask", {}) T.wait(60)
  local _, line = T.sent("day_line")
  T.ok("the morning report", line and line.text == "unknown, 57 of 100 (+7)", line and line.text or "nothing")
  T.mark() T.emit("day_ask", {}) T.wait(60) _, line = T.sent("day_line")
  T.ok("the next morning counts from there", line and line.text == "unknown, 57 of 100", line and line.text or "nothing")
  T.mark() T.press("Start over as a stranger") T.wait(60)
  T.ok("Start over as a stranger", points() == 0 and T.told("Nobody knows you") and T.sent("reputation") >= 1, told())
end)

T.case("what a name and looks are worth", function()
  street()
  local function rate(value, streak, look) T.set("name", {value = value, streak = streak, best = streak}) T.set("looks", {look = look or 100, blood = 0, at = vh.ticks()}) return tonumber(T.says("Rewards now"):match("%d+")) end
  for _, c in ipairs({{"a stranger", 50, 0, 100, 100}, {"loved", 100, 0, 100, 130}, {"feared", 0, 0, 100, 70}, {"five good deeds in a row", 50, 5, 100, 125}, {"ten", 50, 10, 100, 150}, {"twenty are no more", 50, 20, 100, 150},
                      {"dirty: a quarter less", 50, 0, 44, 75}, {"not quite clean", 50, 0, 45, 100}}) do
    T.near(c[1], rate(c[2], c[3], c[4]), c[5], 1)
  end
  T.toggle("My looks matter", false) T.near("dirty, but looks do not matter", rate(50, 0, 10), 100, 1) T.toggle("My looks matter", true)
  T.toggle("Reputation", false) T.near("Reputation off: loved or not, the same pay", rate(100, 10), 100, 1)
  T.ok("and nothing is counted", (function() T.emit("deed", {points = 5}) T.wait(60) return T.get("name").value == 100 and T.says("The street calls you") == "off" end)(), T.says("The street calls you"))
  T.toggle("Reputation", true) T.set("name", {value = 50, streak = 0, best = 0}) T.set("looks", {look = 100, blood = 0, at = -99999})
  T.slide("Reward", 200) local who = person("somebody", 20) begin("Somebody fainted") go(who.at) stand(6.1)
  T.ok("Reward 200 %: $120 in place of $60", won() == 120 and T.says("Earned") == "$120", told())
end)

T.case("a bad name brings muggers", function()
  local function starts(value, dice)
    street({dice = dice}) T.get("name").value = value
    for i = 1, 3 do person("p" .. i, i * 15) end
    for _, r in ipairs({"Purse snatchers", "Street fights", "Lost wallets", "Lost tourists", "Hungry strangers", "Parcels for a gang"}) do T.toggle(r, false) end
    T.toggle("Muggers", true) T.toggle("Somebody fainted", true)
    begin("Start an event now")
    return T.get("ev") and T.get("ev").kind
  end
  -- the shuffled order puts the fainted first with 1 on the dice
  T.ok("an unknown: whatever comes", starts(50, 1) == "faint", tostring(T.get("ev") and T.get("ev").kind))
  T.ok("feared: a mugger comes first", starts(24, 1) == "mugger", tostring(T.get("ev") and T.get("ev").kind))
  T.ok("25 of 100 is not that bad", starts(25, 1) == "faint", tostring(T.get("ev") and T.get("ev").kind))
end)

T.case("a gang remembers", function()
  street()
  local function look() T.set("nextGang", 0) T.wait(60) end
  local g = person("italian", 10, {model = "g_m_m_italian_01"})
  look()
  T.ok("you meet them", T.told("You met people of The Italians") and T.says("Near you") == "The Italians, neutral (50)", T.notices() .. "; " .. T.says("Near you"))
  T.mark() look() T.ok("once", T.notices() == "", T.notices())
  T.emit("places_ask", {}) T.wait(60)
  local _, map = T.sent("places")
  T.ok("Map markers hears where", map and #map.list == 1 and map.list[1].name == "The Italians, neutral" and math.abs(map.list[1].x - g.at.x) < 1, map and map.list[1].name or "nothing")
  g.hurt = true look() look()
  T.ok("one hurt: twelve, once", T.get("gangs").italian.v == 38, tostring(T.get("gangs").italian.v))
  g.dead = true look() look()
  T.ok("then killed: twenty in all", T.get("gangs").italian.v == 30, tostring(T.get("gangs").italian.v))
  T.ok("their opinion is told", T.told("The Italians: they dislike you"), T.notices())
  local h = person("another", 12, {model = "g_f_y_italian_02"}) look() h.hurt, h.dead = true, true look()
  T.ok("killed at once: twenty", T.get("gangs").italian.v == 10 and T.told("The Italians: hostile"), T.get("gangs").italian.v .. ", " .. T.notices())
  local i = person("third", 12, {model = "g_f_y_italian_02"}) look() i.dead = true look()
  T.ok("killed by somebody else: not your fault", T.get("gangs").italian.v == 10, tostring(T.get("gangs").italian.v))
  T.get("gangs").italian.v = 60 person("fourth", 12, {model = "g_f_y_italian_02"}) W.day = 8 look()
  T.ok("a day later an opinion fades a little", T.get("gangs").italian.v == 59, tostring(T.get("gangs").italian.v))
  T.press("Make peace with all gangs") T.wait(60)
  T.ok("Make peace with all gangs", T.says("What they think of you") == "you met none yet" and T.says("Near you") == "nobody", T.says("What they think of you"))
  T.toggle("Gangs remember me", false) look() T.ok("switched off", T.says("Near you") == "off" and T.says("What they think of you") == "you met none yet", T.says("Near you"))
  T.toggle("Gangs remember me", true)
  local wrong = {}
  for id, name in pairs(T.need("GANGS")) do
    W.people = {} person(id, 10, {model = "g_m_y_" .. id .. "_01"}) look()
    if T.says("Near you") ~= name .. ", neutral (50)" then wrong[#wrong + 1] = name end
  end
  T.ok("all nine are known by their people", #wrong == 0, #wrong == 0 and T.says("What they think of you") or "not: " .. table.concat(wrong, ", "))
end)

T.case("presents and favours", function()
  street()
  T.press("Give the gang near you $200") T.press("Ask them for a favour")
  T.ok("nobody near", T.told("No gang people near you") and won() == 0, T.notices())
  person("italian", 10, {model = "g_m_m_italian_01"}) T.set("gangs", {italian = {v = 65, day = 7}}) T.set("nextGang", 0) T.wait(60)
  T.mark() T.press("Ask them for a favour") T.ok("a favour is for friends only", T.told("only for friends") and won() == 0, T.notices())
  T.purse(100) T.press("Give the gang near you $200") T.ok("a present you can't pay", T.purse() == 100 and T.get("gangs").italian.v == 65, T.notices())
  T.purse(5000) T.mark() T.press("Give the gang near you $200")
  T.ok("a present: $200, ten points", won() == -200 and T.get("gangs").italian.v == 75 and T.told("The Italians: friends"), T.notices())
  T.press("Give the gang near you $200") T.ok("once a day", won() == -200 and T.told("enough for today"), T.notices()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 200, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.purse(5000) T.mark() T.press("Ask them for a favour")
  T.ok("friends lend you $300", won() == 300 and T.get("gangs").italian.v == 70, T.notices())
  T.get("gangs").italian.v = 80 T.press("Ask them for a favour") T.ok("once a day as well", won() == 300 and T.told("ask again tomorrow"), T.notices())
  W.day = 8 T.press("Ask them for a favour") T.ok("the next day again", won() == 600, "$" .. won()) do local S = T.need("S") local was = S.wage S.wage = function(v) return v // 2 end W.day = 9 T.press("Ask them for a favour") S.wage = was T.ok("half of it while the money is balanced", won() == 750, "$" .. won()) end
end)

T.case("hostile gangs and friends", function()
  local function meet(v, more)
    street(more) T.set("gangs", {italian = {v = v, day = 7}})
    for i = 1, 4 do person("italian " .. i, 8 + i, {model = "g_m_m_italian_01"}) end
    if W.foe then person("enemy", 15, {fights = true}) end
    T.set("nextGang", 0) T.wait(60)
    return did("TASK_COMBAT_PED")
  end
  T.ok("20 of 100: three of them come for you", meet(20) == 3 and T.told("The Italians come for you"), all())
  W.did = {} T.set("nextGang", 0) T.wait(60) T.ok("not again within the minute", did("TASK_COMBAT_PED") == 0, all())
  for _, a in ipairs(T.get("angry")) do a.till = 0 end
  T.set("nextGang", 0) T.wait(60)
  T.ok("after 45 s they are let go", did("TASK_WANDER_STANDARD") == 3 and #T.get("angry") == 0, all())
  T.ok("21: they only dislike you", meet(21) == 0 and T.told("don't want you here"), T.notices())
  T.ok("half the time at 50 %", meet(20, {dice = 51}) == 0, all())
  T.ok("not while you are wanted", meet(20, {stars = 1}) == 0, all())
  T.ok("not during a mission", meet(20, {mission = true}) == 0, all())
  T.slide("Hostile gangs attack", 0) T.ok("0 %: they only grumble", meet(20) == 0, all())
  T.ok("75 of 100: two friends step in when somebody fights you", meet(75, {foe = true}) == 2 and T.told("The Italians step in for you"), all())
  local _, args = did("TASK_COMBAT_PED")
  T.ok("against the enemy, not you", args and args[2].name == "enemy", args and tostring(args[2].name) or "nobody")
  T.ok("no enemy, no fight", meet(75) == 0, all())
  T.ok("74: not yet friends", meet(74, {foe = true}) == 0, all())
  T.slide("Hostile gangs attack", 50) meet(20) T.press("Make peace with all gangs") T.wait(60)
  T.ok("peace calls them off", did("CLEAR_PED_TASKS") == 3, all())
end)

T.case("blood makes people run", function()
  local function show(blood, more) street(more) if W.cop then officer(5) else person("passer-by", 5) end T.emit("body", {look = 30, blood = blood}) T.wait(120) return did("TASK_FLEE_PED") end
  T.ok("40 % blood: somebody close by gets away", show(40) == 1 and T.told("They see the blood on you"), all())
  local _, args = did("TASK_FLEE_PED") T.ok("the flight ends with 0, 0", args[3] == 0 and args[4] == 0, args[3] .. ", " .. args[4])
  W.did = {} T.emit("body", {look = 30, blood = 90}) T.wait(120) T.ok("one at a time", did("TASK_FLEE_PED") == 0, all())
  run() T.ok("and is let go again", did("TASK_WANDER_STANDARD") == 1, all())
  T.ok("39 %: nobody minds", show(39) == 0, all())
  T.ok("officers stay", show(90, {cop = true}) == 0, all())
  T.ok("not during a mission", show(90, {mission = true}) == 0, all())
  T.toggle("My looks matter", false) street() T.toggle("My looks matter", false) person("passer-by", 5) T.emit("body", {look = 0, blood = 100}) T.wait(120)
  T.ok("switched off", did("TASK_FLEE_PED") == 0, all())
end)

T.case("switched off in the middle", function()
  street() person("victim", 10) person("thief", 40) person("italian", 12, {model = "g_m_m_italian_01"}) T.set("gangs", {italian = {v = 20, day = 7}})
  begin("Purse snatchers") T.set("nextGang", 0) T.wait(60)
  T.ok("an event and an attack", not over() and #T.get("angry") == 1, all())
  T.shot("task-at-the-top")
  for _, fn in ipairs(T.need("running", "@better-life/main.lua")["street-life"].stops) do fn() end
  T.ok("both are over", over() and #T.get("angry") == 0 and won() == 0 and done() == "0 / 0", told())
  clean("victim", "thief")
  T.wait(1100) T.ok("the line at the top is gone", T.task("event") == nil, tostring(T.task("event")))
  street() local h = person("stranger", 10) begin("Hungry strangers") h.at.x = W.at.x + 2 T.wait(60)
  T.ok("a question is open", asked() ~= nil, tostring(asked()))
  for _, fn in ipairs(T.need("running", "@better-life/main.lua")["street-life"].stops) do fn() end
  T.ok("it goes as well", over() and not asked(), tostring(asked()))
end)

-- ---------------------------------------------------------------------------------------------------- the eight newer events
local function pay(event) local n, v = T.sent(event) return n, v end
local function ending(what, sum, by, words)                  -- one way an event ends: money, name, words, and everybody is let go
  T.ok(what, over() and won() == sum and points() == by and T.told(words) and not asked(), told())
end

T.case("a street musician", function()
  local function meet(metres) street() local m = person("musician", 10) local on = begin("Street musicians") m.at.x = W.at.x + (metres or 2) T.wait(60) return m, on end
  local m, on = meet(12)
  T.ok("somebody in the street plays, nobody is made for it", on and not W.made and marked() == "musician green" and did("TASK_START_SCENARIO_IN_PLACE_HASH", "musician") == 1, all())
  T.ok("from 12 m nothing is asked", not asked(), tostring(asked()))
  m = meet()
  T.ok("beside them there are four answers", asked() == "Street musician: \"One song, any coin. What do you say?\" [Put money in the hat $10 / Dance along / Take the hat / Not today]", tostring(asked()))
  T.answer("hat") T.wait(60) ending("$10 for the hat", -10, 3, "louder than before") clean("musician")
  meet() T.answer("dance") T.wait(60)
  T.ok("dancing takes a while", not over() and T.says("Now"):find("Dance along", 1, true) ~= nil, T.says("Now"))
  stand(5) T.ok("5 s are too short", not over(), T.says("Now"))
  stand(8.1) ending("8 s: people clap, $20", 20, 4, "People stop and clap") clean("musician")
  meet() T.answer("steal") T.wait(60) ending("the hat taken: $20, and seven points", 20, -7, "Somebody shouts after you")
  local n, o = pay("offence") T.ok("the police may write it down", n == 1 and o.what == "theft" and o.grade == 1 and o.seen == "witness", o and o.what or "nothing")
  local _, i = pay("income") T.ok("Economy hears dirty money", i and i.kind == "dirty" and i.sum == 20, i and i.kind or "nothing")
  meet() T.answer("no") T.wait(60) ending("not today", 0, 0, "") clean("musician")
  m = meet() m.dead = true T.wait(60) T.ok("dead", over() and points() == -5, told())
  meet() T.purse(5) T.answer("hat") T.wait(60) T.ok("without $10 the song is free", over() and T.purse() == 5 and T.told("The song is free"), T.notices())
end)

T.case("a runaway dog", function()
  local function meet() street() local o = person("owner", 10) person("far one", 50) local on = begin("Runaway dogs") run() T.wait(60) return o, W.made, on end
  local o, dog, on = meet()
  T.ok("a dog is made where somebody far off stands", on and dog and dog.animal and math.abs(dog.at.x - W.at.x - 50) < 1 and marked() == "owner green, a place yellow", dog and dog.model .. ", " .. marked() or "no dog")
  local _, stage = pay("stage_people") T.ok("the other mods hear of one more in the world", stage and stage.n == 1, stage and tostring(stage.n) or "nothing")
  local home = W.at
  go(dog.at) stand(2.1)
  T.ok("two seconds beside it: it follows you", T.says("Now"):find("follows you", 1, true) ~= nil and marked() == "owner green" and did("TASK_GO_TO_ENTITY", dog.name) >= 1, T.says("Now") .. "; " .. marked())
  T.ok("its owner calls", asked() == "The dog's owner: \"You found my dog! Please bring it back.\" [Only for $100 / I'm on my way]", tostring(asked()))
  T.answer("no") go({x = home.x + 8, y = home.y, z = home.z}) dog.at = {x = W.at.x + 1, y = W.at.y, z = W.at.z} T.wait(60)
  ending("brought back: $80 and thanks", 80, 6, "The dog is home") clean("owner")
  T.ok("the dog is let go", dog.let == "release", tostring(dog.let))
  o, dog = meet() home = W.at go(dog.at) stand(2.1) T.answer("yes") T.wait(60) go({x = home.x + 8, y = home.y, z = home.z}) dog.at = {x = W.at.x, y = W.at.y, z = W.at.z} T.wait(60)
  ending("for $100 only: no thanks", 100, -3, "says nothing")
  o, dog = meet() go(dog.at) stand(2.1) dog.at.x = W.at.x + 80 T.wait(60) ending("70 m away it is gone again", 0, -1, "ran off again")
  o, dog = meet() dog.dead = true T.wait(60) T.ok("dead", over() and points() == -9, told())
  street({noSpawn = true}) person("owner", 10) person("far one", 50) begin("Runaway dogs") run() T.wait(60)
  T.ok("no dog can be made: over, without a reproach", over() and points() == 0 and T.told("back already"), T.notices())
end)

T.case("somebody drunk", function()
  local function meet() street() local d = person("drunk", 10) begin("Drunks without a way home") d.at.x = W.at.x + 2 T.wait(60) return d end
  local d = meet()
  T.ok("four answers", asked() ~= nil and asked():find("Pay them a cab $20 / Walk them home / Take their wallet / Not today", 1, true) ~= nil, tostring(asked()))
  T.answer("cab") T.wait(60) ending("the cab: $20", -20, 5, "The cab is paid") clean("drunk")
  d = meet() T.answer("walk") T.wait(60)
  local goal = T.get("ev") and T.get("ev").goal
  T.ok("walking: a goal, a way, time for it", goal and far(goal, W.at) >= 80 and T.sent("guide_to") == 1 and T.get("ev").limit >= 240, goal and string.format("%.0f m", far(goal, W.at)) or "no goal")
  go(goal) T.wait(60) T.ok("you alone are not enough", not over() or T.told("lost them"), T.says("Now"))
  d = meet() T.answer("walk") T.wait(60) goal = T.get("ev").goal go(goal) d.at = {x = goal.x + 5, y = goal.y, z = goal.z} T.wait(60)
  ending("both there: $50", 50, 6, "wrong pocket") clean("drunk")
  meet() T.answer("rob") T.wait(60) ending("robbed: $30, eight points", 30, -8, "can't stand")
  meet() T.answer("no") T.wait(60) ending("not today", 0, 0, "")
end)

T.case("somebody confused", function()
  local function meet(more) street(more) person("young", 8) local w = person("old", 14, {model = "a_f_o_someone"}) begin("Confused old people") w.at.x = W.at.x + 2 T.wait(60) return w end
  local w = meet()
  T.ok("somebody old is taken before the nearest", marked() == "old green" and asked() ~= nil, marked())
  T.answer("call") T.wait(60) stand(10) T.ok("10 s of waiting are too few", not over(), T.says("Now"))
  stand(15.1) ending("15 s: the family is here, $40", 40, 5, "The family is here") clean("old")
  w = meet() T.answer("walk") T.wait(60) local goal = T.get("ev").goal go(goal) w.at = {x = goal.x, y = goal.y, z = goal.z} T.wait(60)
  ending("walked home: $80, the best deed", 80, 7, "You brought them home") clean("old")
  meet() T.answer("bus") T.wait(60) ending("the bus stop: the wrong way", 0, -2, "wrong way") clean("old")
end)

T.case("neighbours quarrel", function()
  local function meet() street() local a = person("one", 10) person("two", 13) local on = begin("Neighbours' quarrels") a.at.x = W.at.x + 2 T.wait(60) return on end
  T.ok("two who stand together", meet() and marked() == "one yellow" and did("TASK_TURN_PED_TO_FACE_ENTITY") == 2, all())
  T.answer("share") T.wait(60) ending("one week each: $40", 40, 5, "must be fair") clean("one", "two")
  meet() T.answer("side") T.wait(60) ending("taking a side: $60, one runs", 60, -1, "won't forget it") clean("one", "two")
  meet() T.answer("sell") T.wait(60) ending("mine now: $50, and nobody likes it", 50, -4, "to go away") clean("one", "two")
  meet() T.answer("no") T.wait(60) ending("let them shout", 0, 0, "")
  street() person("one", 10) person("two", 30) T.ok("20 m apart nobody quarrels", not begin("Neighbours' quarrels"), T.notices())
end)

T.case("a fake charity", function()
  local function meet() street() local c = person("collector", 10) begin("Fake charity collectors") c.at.x = W.at.x + 2 T.wait(60) return c end
  meet() T.answer("give") T.wait(60) ending("$20 for no turtles", -20, 1, "There were no turtles") clean("collector")
  local c = meet() T.answer("papers") T.wait(60)
  T.ok("asked for papers they run", not over() and did("TASK_FLEE_PED", "collector") == 1 and T.says("Now"):find("catch them on foot", 1, true) ~= nil, all())
  local _, a = did("TASK_FLEE_PED", "collector") T.ok("the flight ends with 0, 0", a[3] == 0 and a[4] == 0, a[3] .. ", " .. a[4])
  T.ok("they get three seconds ahead", did("TASK_HANDS_UP") == 0 and not over(), T.says("Now")) T.get("ev").runs = 0 T.wait(60) ending("caught: $100", 100, 5, "You caught the fake collector")
  c = meet() T.answer("papers") T.wait(60) officer(30) T.get("ev").runs = 0 T.wait(60) ending("with an officer near: $200", 200, 6, "the police take over")
  c = meet() T.answer("papers") c.at.x = W.at.x + 210 T.wait(60) ending("200 m ahead they got away", 0, 0, "got away with the tin")
  meet() T.answer("share") T.wait(60) ending("half of it: $100", 100, -7, "what it was for")
end)

T.case("a proposal", function()
  local function meet() street() local a = person("one", 10) person("two", 13) begin("Proposals") a.at.x = W.at.x + 2 T.wait(60) return a end
  local a = meet()
  T.ok("somebody wants a picture", asked() ~= nil and asked():find("[Take the picture / Shout: say no! / Not today]", 1, true) ~= nil, tostring(asked()))
  T.answer("photo") stand(5) T.ok("too close: nobody is in the picture", not over(), T.says("Now"))
  a.at.x = W.at.x + 5 stand(3) T.ok("3 s are too short", not over(), T.says("Now"))
  stand(4.1) ending("4 s from 5 m: $60", 60, 5, "The answer was yes") clean("one", "two")
  meet() T.answer("shout") T.wait(60) ending("spoiled", 0, -4, "The answer was no") clean("one", "two")
  meet() T.answer("no") T.wait(60) ending("not today", 0, 0, "")
end)

T.case("an open car with the key in it", function()
  local car
  local function meet(more) street() car = {name = "car", at = {x = W.at.x + 10, y = W.at.y, z = W.at.z}} for k, v in pairs(more or {}) do car[k] = v end W.cars = {car} person("owner", 40) return begin("Open cars with the key in") end
  T.ok("nobody at the wheel, somebody some way off", meet() and marked() == "car yellow", marked())
  local home = W.at go({x = home.x + 8, y = home.y, z = home.z}) T.wait(60)
  T.ok("beside it you may choose", asked() ~= nil and asked():find("[Look for the owner / Shut it and hide the key / Leave it]", 1, true) ~= nil, tostring(asked()))
  T.answer("owner") T.wait(60) T.ok("the owner is marked", marked() == "owner green", marked())
  go({x = home.x + 38, y = home.y, z = home.z}) T.wait(60) ending("found: $120", 120, 6, "still there") clean("owner")
  meet() go({x = W.at.x + 8, y = W.at.y, z = W.at.z}) T.wait(60) T.answer("lock") T.wait(60)
  T.ok("the doors are shut", did("SET_VEHICLE_DOORS_SHUT", "car") == 1, all()) ending("shut", 0, 3, "the key lies on the tyre")
  meet() T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fakeVh("native", function(name, ...) if name == "PED::GET_VEHICLE_PED_IS_USING" and ... == ME then return as(car) end return native(name, ...) end) T.wait(60)
  ending("driven off in it", 0, -8, "somebody else's car")
  local _, o = pay("offence") T.ok("a car theft for the police", o and o.what == "car theft" and o.grade == 2, o and o.what or "nothing")
  T.ok("one with a driver is no open car", not meet({driver = {name = "driver"}}), T.notices())
  T.ok("nor one that rolls", not meet({speed = 5}), T.notices())
end)

T.case("each of the new ones by itself", function()
  for i, r in ipairs(NEW) do
    street() for k, m in ipairs({10, 14, 45}) do person("p" .. k, m) end
    W.cars = {{name = "car", at = {x = W.at.x + 9, y = W.at.y, z = W.at.z}}}
    for _, k in ipairs(T.need("ALL")) do T.toggle(k[2], k[2] == r) end
    T.set("nextAt", vh.ticks() - 1) T.wait(60)
    T.ok(r .. " happens by chance when it is switched on", T.get("ev") and T.get("ev").kind == T.need("ALL")[8 + i][1], tostring(T.get("ev") and T.get("ev").kind))
    T.need("finish")()
    T.toggle(r, false) T.set("nextAt", vh.ticks() - 1) T.wait(60) T.ok(r .. " not when it is off", over(), T.says("Now"))
  end
  for _, k in ipairs(T.need("ALL")) do T.toggle(k[2], true) end
  street() person("friend of the story", 10, {story = true}) T.ok("people of the story are left alone", not begin("Street musicians"), T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- your name in each part of town
T.case("a name for each part of town", function()
  street()
  local A = T.need("areas")
  local function deed(p, more) local v = {points = p, from = "test"} for k, x in pairs(more or {}) do v[k] = x end T.emit("deed", v) T.wait(60) end
  deed(10) T.ok("a deed without the word was seen, as ever", points() == 10, tostring(points()))
  deed(10, {seen = "nobody"}) T.ok("nobody saw it: nothing changes", points() == 10 and T.says("Good deeds in a row / best") == "1 / 1", tostring(points()))
  for _, by in ipairs({"officer", "witness", "camera"}) do deed(1, {seen = by}) end
  T.ok("officer, witness and camera count", points() == 13, tostring(points()))
  T.mark() A.look() T.need("tellName")()
  local _, a = T.sent("area_name") local _, r = T.sent("reputation")
  T.wait(60) _, a = T.sent("area_name") _, r = T.sent("reputation")
  T.ok("area_name and reputation carry the same number", a and r and a.area == "Ocean Beach" and a.value == 63 and r.value == 63 and a.known == true, a and a.area .. " " .. a.value or "nothing")
  W.area = "Stockyard" go({x = W.at.x + 100, y = W.at.y, z = W.at.z}) A.look()
  T.ok("next door you begin where you began", T.get("name").value == 50 and T.says("You are in") == "Stockyard, nobody knows you yet", T.get("name").value .. ", " .. T.says("You are in"))
  T.ok("the other part is not forgotten", T.says("Elsewhere") == "Ocean Beach 63", T.says("Elsewhere"))
  deed(-20) T.ok("a bad deed here stays here", T.get("name").value == 30 and A.value("Ocean Beach") == 63, T.get("name").value .. " and " .. A.value("Ocean Beach"))
  deed(5, {area = "Ocean Beach"}) T.ok("a deed that happened over there counts there", T.get("name").value == 30 and A.value("Ocean Beach") == 68, T.get("name").value .. " and " .. A.value("Ocean Beach"))
  W.day = 8 A.look()                                         -- 18 points in one, -20 in the other: a third of each goes next door
  T.ok("a day later word is round: a third", T.get("name").value == 36 and A.value("Ocean Beach") == 61, T.get("name").value .. " and " .. A.value("Ocean Beach"))
  A.look() W.day = 9 A.look() T.ok("but only once", T.get("name").value == 36, tostring(T.get("name").value))
  A.jump() W.area = "Kelly County" A.look() deed(30) W.day = 10 A.look()
  T.ok("a part you jumped to is no neighbour", A.value("Stockyard") == 36, tostring(A.value("Stockyard")))
  W.area = "Ocean Beach" A.jump() A.look() T.ok("back again: they remember", T.get("name").value == 61, tostring(T.get("name").value))
  T.press("Start over as a stranger") T.wait(60) T.ok("a stranger everywhere", T.get("name").value == 50 and A.value("Stockyard") == 50 and T.says("Elsewhere") == "nobody knows you there yet", T.says("Elsewhere"))
  street() for _, h in ipairs({{"city_job_done", "city-jobs", 3}, {"courier_delivered", "courier", 1}}) do
    T.set("name", {value = 50, streak = 0, best = 0}) T.emit("deed", {points = h[3], from = h[2], what = "work", seen = "witness"}) T.emit(h[1], {}) T.wait(120)
    local before = points() T.wait(1100) T.emit(h[1], {}) T.emit("deed", {points = h[3], from = h[2], what = "work", seen = "witness"}) T.wait(120)
    T.ok(h[1] .. ": told twice, counted once", before == h[3] and points() == 2 * h[3], before .. ", " .. points())
  end
end)

T.case("a list of an older version", function()                -- one number: every part starts there
  street() T.set("name", {value = 72, streak = 2, best = 4})
  local A = load(T.need("_ENV").vh.read_file("areas.lua"), "=areas-old")()({vh = setmetatable({store = {get = function(_, d) return d end, set = function() end}}, {__index = T.need("_ENV").vh}), S = T.need("S"),
    name = function() return T.get("name") end, before = function() return 72 end})
  A.look() T.ok("here it is the number you had", A.value("Ocean Beach") == 72, tostring(A.value("Ocean Beach")))
  T.ok("and everywhere else as well", A.value("Stockyard") == 72, tostring(A.value("Stockyard")))
end)

-- ---------------------------------------------------------------------------------------------------- they come back
T.case("somebody comes back", function()
  local B = function() return T.need("back") end
  local function helped() street() local s = person("stranger", 10, {model = "a_f_y_known"}) begin("Hungry strangers") s.at.x = W.at.x + 2 T.wait(60) T.answer("yes") T.wait(60) run() W.people = {} T.purse(5000) T.set("name", {value = 50, streak = 0, best = 0}) T.mark() W.did = {} end
  helped() T.ok("whom you helped is kept in mind", T.says("They still think of you") == "1", T.says("They still think of you"))
  T.mark() T.need("back").due() T.wait(60) T.ok("not on the same day", not W.made, all())
  local function meet(way) helped() person("somebody", 40, {unseen = true}) T.need("list", "=street-back")[1].way = way T.need("list", "=street-back")[1].day = 0 T.press("See the next one now") run() T.wait(60) local v = W.made if v then v.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} T.wait(1100) end return v end
  local v = meet(1)
  T.ok("the same look, made where nobody sees it", v and v.model == "a_f_y_known", v and v.model or "nobody")
  T.ok("a present", asked() ~= nil and asked():find("[Take it $50 / Keep it, I'm fine]", 1, true) ~= nil, tostring(asked()))
  T.answer("take") T.wait(60) T.ok("taken: $50, and they are let go", won() == 50 and v.let == "release" and T.says("They still think of you") == "0" and marked() == "", told() .. "; " .. tostring(v.let))
  meet(1) T.answer("keep") T.wait(60) T.ok("not taken: a better name", won() == 0 and points() == 2, told())
  meet(2) T.answer("yes") T.wait(60) local ev = T.get("ev")
  T.ok("a request: a parcel to the marker", ev and ev.kind == "errand" and not ev.wage, tostring(ev and ev.kind))
  go(ev.goal) T.wait(60) T.ok("delivered: no money, a very good deed", over() and won() == 0 and points() == 6, told())
  meet(3) T.answer("yes") T.wait(60) T.set("name", {value = 50, streak = 0, best = 0}) go(T.get("ev").goal) T.wait(60)
  local _, i = T.sent("income") T.ok("work: $200 as a wage", over() and won() == 200 and i and i.kind == "wage", told())
  meet(2) T.answer("no") T.wait(60) T.ok("no: they go, nothing is lost", over() and points() == 0 and won() == 0 and T.says("They still think of you") == "0", told())
  local function caught(way) street() person("victim", 10) local t = person("thief", 40, {model = "a_m_y_thief"}) begin("Purse snatchers") t.at.x = W.at.x + 2 T.wait(60) run() W.people = {} person("somebody", 40)
    T.need("list", "=street-back")[1].way = way T.purse(5000) T.set("name", {value = 50, streak = 0, best = 0}) T.mark() W.did = {} T.press("See the next one now") run() T.wait(60) local m = W.made if m then m.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} T.wait(1100) end return m end
  v = caught(1) T.ok("whom you caught is angry", v and v.model == "a_m_y_thief" and asked() ~= nil and asked():find("Something for the lost days $50 / You earned it / Say nothing", 1, true) ~= nil, tostring(asked()))
  T.answer("pay") T.wait(60) T.ok("$50 make peace", won() == -50 and points() == 1 and did("TASK_COMBAT_PED") == 0, told())
  v = caught(1) T.answer("earned") T.wait(60) T.ok("you earned it: they swing at you", did("TASK_COMBAT_PED", v.name) == 1, all())
  v.at.x = W.at.x + 70 T.wait(1100) T.ok("60 m away it is over", v.let == "release", tostring(v.let))
  caught(1) T.answer("go") T.wait(60) T.ok("say nothing: they go", did("TASK_COMBAT_PED") == 0 and won() == 0, told())
  caught(2) T.answer("good") T.wait(60) T.ok("or they are sorry", points() == 2 and T.told("They shake your hand"), told())
  -- by itself: only when it is due and nobody came in the last ten minutes
  helped() person("somebody", 40) T.need("list", "=street-back")[1].day = 0
  T.emit("uninvited", {from = "another"}) T.wait(60) T.need("back").due() T.wait(60) T.ok("somebody of another mod was here just now: later", not W.made, all())
  T.set("calledAt", -1e9, "=stage-street") W.mission = true T.need("back").due() T.wait(60) T.ok("not during a mission", not W.made, all()) W.mission = false
  T.need("back").due() T.wait(60) T.ok("then they come by themselves, and the others hear it", W.made ~= nil and T.sent("uninvited") >= 1, all())
  W.made.at.x = W.at.x + 200 W.made.unseen = true T.wait(1100) T.ok("you went on: they are gone, and try once more", W.made.let == "delete" and T.says("They still think of you") == "1", tostring(W.made.let))
  T.toggle("People come back", false) street() T.toggle("People come back", false) local s = person("stranger", 10) begin("Hungry strangers") s.at.x = W.at.x + 2 T.wait(60) T.answer("yes") T.wait(60)
  T.ok("switched off nobody is kept in mind", T.says("They still think of you") == "off" and B().count() == 0, T.says("They still think of you"))
end)

-- ---------------------------------------------------------------------------------------------------- ranks, jobs, a clash
T.case("ranks in the gangs", function()
  local R = T.need("ranks")
  local function meet(g) street() T.toggle("Ranks in the gangs", true) T.set("gangs", {italian = g or {v = 50, day = 7, x = 0, y = 0, z = 0}, coa = {v = 50, day = 7, x = 100, y = 0, z = 0}, guardia = {v = 50, day = 7, x = 9000, y = 0, z = 0}})
    person("italian", 10, {model = "g_m_m_italian_01"}) T.set("nextGang", 0) T.wait(60) end
  street() T.press("Stand guard") T.wait(60) T.ok("off when you start", over() and T.told("Switch on") and T.says("Your ranks") == "off", T.notices())
  meet() for _, c in ipairs({{0, "Unknown"}, {1, "Errand runner"}, {3, "Familiar face"}, {6, "Trusted"}, {10, "Right hand"}, {15, "Confidant"}}) do
    T.get("gangs").italian.jobs = c[1] T.ok(c[1] .. " jobs: " .. c[2], R.name("italian") == c[2], R.name("italian")) end
  T.get("gangs").italian.v = 35 T.ok("while they dislike you a rank is worth nothing", R.of("italian") == 0, tostring(R.of("italian")))
  T.ok("the rival is the nearest gang you know", R.rival("italian") == "coa" and R.rival("coa") == "italian", tostring(R.rival("italian")))
  meet() begin("Stand guard") local ev = T.get("ev")
  T.ok("guard: a place is marked", ev and ev.kind == "guard" and marked() == "a place yellow", T.says("Now"))
  ev.kept = 59000 T.wait(500) T.ok("59 s are not enough", not over(), T.says("Now")) ev.kept = 60000 T.wait(60)
  T.ok("60 s: $100, six points of friendship, the rival four less", over() and won() == 100 and T.get("gangs").italian.v == 56 and T.get("gangs").coa.v == 46 and T.get("gangs").guardia.v == 50, told())
  T.ok("the first rank is told", T.told("call you: errand runner") and T.says("Your ranks") == "The Italians: Errand runner", T.says("Your ranks"))
  local _, i = T.sent("income") T.ok("dirty money", i and i.kind == "dirty" and i.sum == 100, i and i.kind or "nothing")
  meet() begin("Stand guard") go({x = W.at.x + 80, y = W.at.y, z = W.at.z}) T.wait(60) T.ok("post left: four points less", over() and T.get("gangs").italian.v == 46 and won() == 0, told())
  meet({v = 50, day = 7, x = 0, y = 0, z = 0, jobs = 15}) begin("Stand guard") T.get("ev").kept = 60000 T.wait(60) T.ok("a Confidant earns half as much again", won() == 150, "$" .. won())

  meet() begin("Carry a warning") T.ok("nobody to warn", over(), T.notices())
  local function warn() meet() local w = person("marked", 25) begin("Carry a warning") w.at.x = W.at.x + 2 T.wait(60) return w end
  warn() T.ok("the marked person asks what you want", asked() ~= nil and asked():find("[Stay out of this street / Go away for a while. I saw nobody / Wrong person]", 1, true) ~= nil, tostring(asked()))
  T.answer("tell") T.wait(60) T.ok("told: $80, friendship, and a worse name", over() and won() == 80 and T.get("gangs").italian.v == 55 and points() == -2 and did("TASK_FLEE_PED", "marked") == 1, told()) clean("marked")
  warn() T.answer("spare") T.wait(60) T.ok("let go: no money, a better name, the gang hears of it", over() and won() == 0 and T.get("gangs").italian.v == 45 and points() == 4, told())
  warn() T.answer("no") T.wait(60) T.ok("wrong person: nothing", over() and points() == 0 and T.get("gangs").italian.v == 50, told())

  meet() begin("Drive one of them") local car = {name = "my car", at = W.at}
  T.ok("somebody waits for a car", T.get("ev") and marked() == "italian green", T.says("Now"))
  T.wait(60) T.ok("on foot nobody gets in", did("TASK_ENTER_VEHICLE") == 0, all())
  T.fakeVh("native", function(name, ...) if name == "PED::GET_VEHICLE_PED_IS_USING" and ... == ME then return as(car) end return native(name, ...) end) T.wait(60)
  T.ok("you stop beside them: they get in", did("TASK_ENTER_VEHICLE", "italian") == 1, all())
  local r = W.people[1] r.car = car T.wait(60) local goal = T.get("ev").goal
  T.ok("then there is a goal", goal and far(goal, W.at) >= 200 and T.sent("guide_to") == 1, goal and string.format("%.0f m", far(goal, W.at)) or "none")
  go(goal) r.at = {x = goal.x, y = goal.y, z = goal.z} T.wait(60)
  T.ok("there they get out: $180", over() and won() == 180 and did("TASK_LEAVE_VEHICLE", "italian") == 1 and T.get("gangs").italian.v == 57, told())
  meet({v = 30, day = 7, x = 0, y = 0, z = 0}) begin("Stand guard") T.ok("who dislikes you has no work", over(), T.notices())
end)

T.case("two gangs clash", function()
  street() T.press("Start a clash") T.ok("it takes two gangs", T.told("two gangs in one street"), T.notices())
  for i = 1, 3 do person("italian " .. i, 10 + i, {model = "g_m_m_italian_01"}) person("cartel " .. i, 15 + i, {model = "g_m_m_coa_01"}) end officer(20)
  T.mark() W.did = {} T.press("Start a clash") T.wait(60)
  T.ok("two of each go for each other", did("TASK_COMBAT_PED") == 4 and did("TASK_COMBAT_PED", "italian 3") == 0, all())
  local _, news = T.sent("news") T.ok("City news hears it", news and news.kind == "crime" and news.big == true, news and news.text or "nothing")
  T.wait(10500) T.ok("an officer who is there takes one", did("TASK_ARREST_PED", "officer") == 1 and T.told("The police step in"), all())
  T.need("ranks").stop() T.ok("then the others are let go", did("TASK_WANDER_STANDARD") >= 3, all())
  T.ok("by itself only with its switch", T.get("cfg").clash == false, "off when you start")
end)

T.case("the people in the street now", function()
  local n = #vh.nearby_people(60, 24)
  if n == 0 then return T.skip("real people", "nobody is near") end
  local list = T.need("candidates")()
  T.ok("the mod can look at them", #list <= n, #list .. " of " .. n .. " could take part in an event")
  T.set("nextGang", 0) T.wait(200)
  T.log("value", "gang people near: " .. T.says("Near you"))
end)
