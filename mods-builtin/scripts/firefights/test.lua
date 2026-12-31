-- Test of Firefights (docs/mod-tests.md): enemies who exist only here keep what the mod gives them (aim, health, fire rate, what
-- their weapons do to you), so each profile and row can be read off them, and that everything goes back.
-- What is set on yourself goes to the game for real and is read back where the game has a getter.
-- What the test itself asks of vh, as it was before T.fakeVh puts something in its place: a fake that calls vh.native would call itself.
local vh = (function(all) local own = {} for name, f in pairs(all) do own[name] = f end return setmetatable(own, {__index = all}) end)(vh)
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local MELEE, MELEE_BACK = "PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER", "PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER"
local LOSE, LOSE_BACK = "PLAYER::SET_WANTED_LEVEL_DIFFICULTY", "PLAYER::RESET_WANTED_LEVEL_DIFFICULTY"
local W                                                      -- the fight of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return setmetatable({who = who}, BODY) end
local ASK = {                                                -- what the game says about an enemy
  DOES_ENTITY_EXIST = function(e) return not e.gone end, IS_ENTITY_DEAD = function(e) return e.dead or false end,
  IS_PED_USING_ANY_SCENARIO = function() return false end,
  IS_PED_IN_COMBAT = function(e, target) return not e.calm and target == ME end,
  IS_ENTITY_ON_SCREEN = function() return false end, GET_ENTITY_COORDS = function(e) return e.at or {x = 0, y = 0, z = 0} end,
  GET_PED_ACCURACY = function(e) return e.aim end, GET_ENTITY_MAX_HEALTH = function(e) return e.max end, GET_ENTITY_HEALTH = function(e) return e.health end,
  GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D = function(e) return e.damage end,
  _GET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER = function(e) return e.atyou end, _0x28911C5889C05756 = function(e) return e.defence end,
  IS_PED_ARMED = function(e) return e.armed ~= false end, GET_PED_COMBAT_MOVEMENT = function(e) return e.moves or 2 end, IS_ENTITY_A_MISSION_ENTITY = function(e) return e.others or false end,
  IS_PED_HUMAN = function(e) return not e.animal end, GET_PED_SOURCE_OF_DEATH = function(e) return e.by end, _IS_PED_COWERING = function(e) return e.cowers and W.cowers ~= false and 1 or 0 end,
  IS_PED_RAGDOLL = function(e) return e.lies or false end, IS_PED_IN_WRITHE = function() return false end, IS_PED_SHOOTING = function(e) return e.shoots or false end,
  GET_PED_RELATIONSHIP_GROUP_HASH = function(e) return e.group or 1 end, HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function(e) return e.blind ~= true end, IS_PED_FLEEING = function() return false end,
  GET_ENTITY_SPEED = function(e) return e.speed or 0 end, IS_VEHICLE_SEAT_FREE = function(e) return e.driver == nil end, GET_PED_IN_VEHICLE_SEAT = function(e) return e.driver end,
  GET_VEHICLE_PED_IS_USING = function(e) return e.car end,
}
local KEEPS = {                                              -- and what it keeps when it is told
  SET_PED_ACCURACY = "aim", SET_ENTITY_MAX_HEALTH = "max", SET_ENTITY_HEALTH = "health", SET_PED_SHOOT_RATE = "rate", SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER = "damage",
  _SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER = "atyou", _SET_CURRENT_DEFENSE_AGAINST_PLAYERS_MODIFIER = "defence", _0x9B68CBAF97FBC591 = "profile",
  TASK_FLEE_PED = "fled", SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = "held", TASK_COMBAT_PED = "again", CLEAR_PED_TASKS = "free", TASK_WANDER_STANDARD = "walks",
  TASK_COWER = "cowers", SET_PED_COMBAT_MOVEMENT = "moves", _FAKE_SET_PED_LOCO_INJURED = "limps", SET_CURRENT_PED_WEAPON = "hand", TASK_GO_TO_COORD_ANY_MEANS = "goes", TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS = "goes", TASK_GO_TO_ENTITY = "goes",
  TASK_ENTER_VEHICLE = "enters", TASK_VEHICLE_DRIVE_WANDER = "drives", TASK_VEHICLE_DRIVE_TO_COORD = "drives", TASK_TURN_PED_TO_FACE_ENTITY = "faces", TASK_START_SCENARIO_IN_PLACE_HASH = "scenario",
}
local BEHAVE = {"Each has a nerve of their own", "They work together", "The wounded show it", "The street reacts", "Quiet afterwards", "Hand them over", "What is known afterwards"}
local function enemy(name, more)
  local e = {name = name, aim = 40, max = 200, health = 200, rate = 100, damage = 1.0, atyou = 1.0, defence = 1.0, told = 0}
  for k, v in pairs(more or {}) do e[k] = v end
  W.people[#W.people + 1] = e
  return e
end
local function fight()
  W = {people = {}, mute = {}, type = {}, on = {}, health = 200}
  T.keep(T.need("cfg"))
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return W.health end)
  T.fake("ENTITY::SET_ENTITY_HEALTH", function(who, v) if who then W.health = v end end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fakeVh("native", function(name, ...)
    local e, value, third = ...
    local short = name:match("::(.*)")
    if type(e) == "table" and e.who then
      if ASK[short] then return ASK[short](e.who, value) end
      if not KEEPS[short] then T.fail("a call this test does not know", name) return nil end
      e.who[KEEPS[short]], e.who.told = value, e.who.told + 1
      if name ~= "ENTITY::SET_ENTITY_HEALTH" and not W.mute[name] then W.mute[name] = true T.fake(name, nil) end
      local rest = table.pack(...)                           -- the host still checks the number and kind of the arguments
      for i = 1, rest.n do if type(rest[i]) == "table" and rest[i].who then rest[i] = nil end end
      return vh.native(name, table.unpack(rest, 1, rest.n))
    end
    if short == "_0x382010F8E2E729CB" then W.type[value] = third elseif short == "_SET_PLAYER_DEFENSE_TYPE_MODIFIER" then W.on[value] = third end
    return vh.native(name, ...)
  end)
  T.fakeVh("story_person", function(p) return type(p) == "table" and p.who and p.who.story or false end) T.fakeVh("mission", function() return W.mission or false end)
  T.fakeVh("nearby_people", function() local out = {} for _, e in ipairs(W.people) do if not e.dead and not e.gone then out[#out + 1] = as(e) end end return out end)
  T.choose("Profile", "Off")                                 -- a case ends as it begins: everything back
  for _, r in ipairs({"Their aim", "How fast they fire", "How much they take", "Fists and blades of others", "Your bullets do", "Your fists and blades do", "Falls hurt you", "Crashes hurt you",
                      "Explosions hurt you", "Their aim at you", "Losing the police"}) do T.choose(r, 1) end
  T.choose("Damage you take in a fight", "As the game sets it")
  T.toggle("Opponents have nerves", false)
  for _, r in ipairs(BEHAVE) do T.toggle(r, false) end       -- each piece since 0.5.0 has its own cases below
  T.toggle("Count it in this part instead", false) T.toggle("Defence in place of more health", false)
  T.choose("Profile", "Off")
  T.set("inFight", false) T.set("fights", 0) T.set("tuned", 0) T.set("accLow", nil) T.set("accHigh", nil)
  if T.has("story") then T.toggle("Pause in missions of the game", true) T.set("story", false) T.set("nextStory", 0) end
  T.later(function() T.set("touched", {}) T.set("inFight", false) if T.has("story") then T.set("story", false) T.set("nextStory", 0) end end)
  T.mark()
end
local function look() T.set("nextScan", 0) T.wait(60) end
local function shape(e) return string.format("aim %d, health %d of %d, fire rate %d %%, damage to you x%.2f", e.aim, e.health, e.max, e.rate, e.damage) end
local function as_was(e) return e.aim == 40 and e.max == 200 and e.health == 200 and e.rate == 100 and e.damage == 1 and e.atyou == 1 and e.defence == 1 end

T.case("the three profiles", function()
  fight()
  local e, other = enemy("enemy"), enemy("passer-by", {calm = true})
  look()
  T.ok("Off: nobody is touched", e.told == 0 and T.says("Fight") == "the profile is Off", shape(e))
  T.choose("Profile", "Film") look()
  T.ok("Film: they miss a lot and fall fast, you take three quarters", e.aim == 15 and e.max == 140 and e.health == 140 and e.damage == .75, shape(e))
  T.switch("Film: fists hurt half", MELEE, .5)
  T.choose("Profile", "Street") look()
  T.ok("Street: a fair aim, the rest as the game has it", e.aim == 35 and e.max == 200 and e.health == 200 and e.damage == 1 and e.rate == 100 and T.called(MELEE_BACK) == 1, shape(e))
  T.choose("Profile", "Serious") look()
  T.ok("Serious: they aim well and you take half as much again", e.aim == 60 and e.max == 200 and e.damage == 1.5, shape(e))
  T.switch("Serious: fists as well", MELEE, 1.5)
  T.ok("who only stands there keeps what they had", other.told == 0, shape(other))
  T.mark() T.choose("Profile", "Off") look()
  T.ok("Off gives everything back", as_was(e) and T.called(MELEE_BACK) == 1, shape(e))
end)

T.case("a fight from the first shot to the end", function()
  fight()
  T.choose("Profile", "Film") T.mark()
  local a = enemy("first")
  look()
  T.ok("it says so", T.told("Firefights: Film") and T.says("Fight") == "on", T.notices())
  local told = a.told T.mark() look() look()
  T.ok("each person once, the message once", a.told == told and not T.told("Firefights"), a.told .. " calls")
  enemy("second", {aim = 55}) look()
  T.ok("somebody joins", T.says("People tuned") == "2 in 1 fights" and T.says("Aim the game had given them") == "40 to 55", T.says("People tuned") .. ", aim " .. T.says("Aim the game had given them"))
  W.people = {} T.set("fightAt", vh.ticks() - 7000) look()
  T.ok("nobody in sight for a moment: still the same fight", T.says("Fight") == "on", T.says("Fight"))
  T.set("fightAt", vh.ticks() - 8100) look()
  T.ok("eight seconds later it is over", T.says("Fight") == "none", T.says("Fight"))
  T.toggle("Say when a fight starts", false) T.mark() enemy("third") look()
  T.ok("without the message", T.says("Fight") == "on" and T.notices() == "", T.notices())
end)

T.case("it tells the others of a fight, and who began", function()
  fight()
  local shoots = false
  T.fake("PED::IS_PED_SHOOTING", function() return shoots end)
  T.choose("Profile", "Film") T.set("shotAt", -1e9) T.mark()
  enemy("first") look()
  local _, v = T.sent("fight")
  T.ok("they began", v and v.n == 1 and v.began == "they", vh.json.encode(v or {}))
  shoots = true T.wait(60) shoots = false enemy("second") look() _, v = T.sent("fight")
  T.ok("shooting back changes nothing", v.n == 2 and v.began == "they", vh.json.encode(v))
  W.people = {} T.set("fightAt", vh.ticks() - 8100) look() _, v = T.sent("fight")
  T.ok("and when it is over", v.n == 0 and T.says("Fight") == "none", vh.json.encode(v))
  shoots = true T.wait(60) shoots = false enemy("third") look() _, v = T.sent("fight")
  T.ok("you fired first: you began", v.n == 1 and v.began == "you", vh.json.encode(v))
  T.choose("Profile", "Off") T.mark() look()
  T.ok("without a profile it says nothing", T.sent("fight") == 0)
end)

T.case("their aim, their fire, their health", function()
  fight()
  local e = enemy("enemy")
  for i, want in ipairs({40, 15, 35, 60, 85}) do
    T.choose("Their aim", i) look()
    T.ok(T.row("Their aim").options[i], e.aim == want, shape(e))
  end
  T.ok("a row makes the profile Custom", T.need("PROFILES")[T.get("cfg").profile] == "Custom", T.need("PROFILES")[T.get("cfg").profile])
  for i, name in ipairs({"easyenemy", "mediumenemy", "hardenemy"}) do
    T.choose("Their aim", 5 + i) look()
    T.ok(T.row("Their aim").options[5 + i], e.profile == vh.joaat(name) and e.aim == 40, "profile " .. tostring(e.profile))
  end
  T.choose("Their aim", 1)
  for i, want in ipairs({100, 40, 160, 400, 1000}) do
    T.choose("How fast they fire", i) look()
    T.ok(T.row("How fast they fire").options[i], e.rate == want, shape(e))
  end
  T.choose("How fast they fire", 1)
  for i, want in ipairs({200, 140, 280, 400}) do
    T.choose("How much they take", i) look()
    T.ok(T.row("How much they take").options[i], e.max == want and e.health == want, shape(e))
  end
  e.health = 200 T.choose("How much they take", 2) look()
  T.ok("half wounded stays half wounded", e.max == 140 and e.health == 70, shape(e))
  T.choose("How much they take", 1) T.wait(60)
  T.ok("and afterwards, too", e.max == 200 and e.health == 100, shape(e))
end)

T.case("what you take in a fight", function()
  fight()
  local e = enemy("enemy", {damage = .8})
  for i, f in ipairs({.5, .75, 1, 1.5, 2}) do
    T.choose("Damage you take in a fight", i) look()
    T.near(T.row("Damage you take in a fight").options[i], e.damage, .8 * f, .001)
  end
  T.toggle("Count it in this part instead", true) look()
  T.near("counted here: the game's own value is back", e.damage, .8, .001)
  W.health = 180 T.wait(60)
  T.ok("x2: a hit of 20 costs 40", W.health == 160, "200, hit for 20, now " .. W.health)
  T.choose("Damage you take in a fight", "Half") look()
  W.health = W.health - 20 T.wait(60)
  T.ok("Half: a hit of 20 costs 10", W.health == 150, "160, hit for 20, now " .. W.health)
  T.choose("Damage you take in a fight", "x2") W.health = 5 T.set("lastHealth", nil) look() W.health = 1 T.wait(60)
  T.ok("never under nothing", W.health == 0, "5, hit for 4, now " .. W.health)
  W.health = 200 W.people = {} T.wait(60) T.set("fightAt", vh.ticks() - 7000) W.health = 180 T.wait(60)
  T.ok("no fight: a fall costs what it costs", W.health == 180, "200, fell for 20, now " .. W.health)
end)

T.case("fists, losing the police", function()
  fight()
  for i, want in ipairs({false, .5, 1.5, 2}) do
    T.mark() T.choose("Fists and blades of others", i)
    if want then T.switch(T.row("Fists and blades of others").options[i], MELEE, want) else T.ok("fists as the game sets them: not touched", T.called(MELEE) == 0, T.effects()) end
  end
  T.mark() T.choose("Fists and blades of others", 1)
  T.ok("fists back", T.called(MELEE_BACK) == 1 and T.called(MELEE) == 0, T.effects())
  for i, want in ipairs({false, .2, .8, .55}) do
    T.mark() T.choose("Losing the police", i)
    if want then T.switch("losing the police " .. T.row("Losing the police").options[i], LOSE, want) else T.ok("losing the police: not touched", T.called(LOSE) == 0, T.effects()) end
  end
  T.mark() T.choose("Losing the police", 1)
  T.ok("losing the police back", T.called(LOSE_BACK) == 1 and T.called(LOSE) == 0, T.effects())
end)

T.case("your hits, falls, crashes and explosions", function()
  fight()
  for _, r in ipairs({{"Your bullets do", "type", 4}, {"Your fists and blades do", "type", 2}, {"Falls hurt you", "on", 10}, {"Crashes hurt you", "on", 9}, {"Explosions hurt you", "on", 7}}) do
    local good, seen = true, {}
    for i, name in ipairs(T.row(r[1]).options) do
      W[r[2]] = {} T.choose(r[1], i)
      local want = ({["As the game sets it"] = false, Half = .5, x2 = 2, ["x1.5"] = 1.5, ["Not at all"] = 0})[name]
      local got = W[r[2]][r[3]]
      if want and got ~= want or not want and got ~= nil then good = false end
      seen[i] = name .. ": " .. tostring(got)
    end
    T.ok(r[1], good, table.concat(seen, ", "))
    W[r[2]] = {} T.choose(r[1], 1)
    T.ok(r[1] .. ": back", W[r[2]][r[3]] == 1, "x" .. tostring(W[r[2]][r[3]]))
  end
end)

T.case("their aim at you, their defence", function()
  fight()
  local e = enemy("enemy", {atyou = .8, defence = 1.0})
  for i, f in ipairs({1, .25, .5}) do T.choose("Their aim at you", i) look() T.near(T.row("Their aim at you").options[i], e.atyou, .8 * f, .001) end
  T.choose("Their aim at you", 1)
  T.toggle("Defence in place of more health", true) T.choose("How much they take", "Very tough (200 %)") look()
  T.ok("defence in place of health", e.defence == .5 and e.max == 200 and e.health == 200, string.format("defence x%.2f, health %d of %d", e.defence, e.health, e.max))
  T.choose("How much they take", 1)
  T.ok("back", e.defence == 1 and math.abs(e.atyou - .8) < .001, string.format("defence x%.2f, aim at you x%.2f", e.defence, e.atyou))
end)

T.case("who left the fight for good", function()
  fight()
  local dead, gone = enemy("dead"), enemy("gone")
  T.choose("Profile", "Serious") look()
  dead.dead, gone.gone = true, true
  local told = dead.told + gone.told
  T.choose("Profile", "Off")
  T.ok("the dead and the deleted are left alone", dead.told + gone.told == told, "no call")
end)

T.case("switched off in the middle, and a load", function()
  fight()
  local e = enemy("enemy")
  T.choose("Profile", "Film") T.choose("Falls hurt you", "Not at all") T.choose("Losing the police", "0.55") look()
  T.mark() W.on = {}
  T.need("over")()
  T.ok("everything goes back", as_was(e) and W.on[10] == 1 and T.called(MELEE_BACK) == 1 and T.called(LOSE_BACK) == 1, shape(e) .. ", falls x" .. tostring(W.on[10]))
  T.ok("but your choice is kept", T.get("cfg").profile == 5 and T.get("cfg").fall == 4, "profile " .. T.get("cfg").profile)
  T.mark() W.on = {} T.emit("player_spawned", {}) T.wait(1800)
  T.ok("after a load it is set again", W.on[10] == 0 and T.called(MELEE) == 1 and T.called(LOSE) == 1, T.effects())
end)

T.case("a mission of the game: fights as the game made them", function()
  fight()
  T.choose("Profile", "Serious") T.choose("Falls hurt you", 4) T.choose("Losing the police", 3)
  local e, lead = enemy("enemy"), enemy("somebody of the story", {story = true})
  look()
  T.ok("outside a mission the profile counts", e.aim == 60 and e.damage == 1.5 and W.on[10] == 0, shape(e))
  T.ok("somebody of the story is never changed", lead.told == 0, shape(lead))
  T.mark() W.on = {} W.mission = true T.set("nextStory", 0) T.wait(60) look()
  T.ok("a mission begins: everybody is as the game made them", as_was(e) and e.told > 0, shape(e))
  T.ok("and so are you and the world", W.on[10] == 1 and T.called(MELEE_BACK) == 1 and T.called(LOSE_BACK) == 1, "falls x" .. tostring(W.on[10]) .. ", " .. T.effects())
  T.ok("the page says why", T.says("Fight") == "a mission: as the game made it", T.says("Fight"))
  local told = e.told enemy("a new one") look() look()
  T.ok("nobody is touched while it runs", e.told == told and W.people[3].told == 0, e.told .. " calls")
  T.mark() W.on = {} W.mission = false T.set("nextStory", 0) T.wait(60) look()
  T.ok("the mission is over: the profile counts again", e.aim == 60 and W.on[10] == 0 and T.called(MELEE) == 1, shape(e) .. ", falls x" .. tostring(W.on[10]))
  T.toggle("Pause in missions of the game", false) W.mission = true T.set("nextStory", 0) T.wait(60) look()
  T.ok("the switch off: the profile counts in a mission, too", e.aim == 60 and T.says("Fight") == "on", shape(e))
  W.mission = false
end)

T.case("you die, or a save is loaded, in the middle of a fight", function()
  fight()
  T.choose("Profile", "Film")
  local e = enemy("enemy")
  look()
  T.ok("tuned", e.aim == 15 and e.max == 140, shape(e))
  T.emit("player_died", {}) T.wait(60)
  T.ok("you die: who is still there is as the game made them", as_was(e) and next(T.need("touched")) == nil, shape(e))
  T.fake("ENTITY::IS_ENTITY_DEAD", false) look()
  T.ok("tuned again in the next fight", e.aim == 15, shape(e))
  local told = e.told
  T.emit("save_loaded", {matched = true}) T.wait(60)
  T.ok("a load: the list is forgotten, and nobody of the new world is written to", next(T.need("touched")) == nil and e.told == told, e.told .. " calls")
end)

-- ---- 0.3.0: nerves, and after the fight. The same three enemies for each kind; the dice are turned by hand.
local V = T.need("nerves")
local MODEL = {gang = "g_m_y_test", guard = "s_m_y_security_test", police = "s_m_y_police_test", passer = "a_m_y_test"}
local function brave(kind)                                   -- three of a kind, thirty metres from everything of the game
  fight()
  for k in pairs(T.need("known", "=nerves")) do T.need("known", "=nerves")[k] = nil end
  T.set("fight", nil, "=nerves") T.set("offer", nil, "=nerves")
  for k in pairs(V.count) do V.count[k] = 0 end for k in pairs(T.need("failed", "=nerves")) do T.need("failed", "=nerves")[k] = 0 end
  W.at = {x = 0, y = 0, z = 0} W.up = {}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return W.at end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  T.fakeVh("model_key", function(p) return type(p) == "table" and p.who and #MODEL[kind] * 1000 + MODEL[kind]:byte() or nil end) T.fakeVh("model_name", function() return MODEL[kind], "ped" end)
  T.fakeVh("hands_up", function(p) W.up[p.who.name] = true p.who.calm = true return true end)
  T.fakeVh("prompt", function(o) W.prompt = o return 77 end) T.fakeVh("note_close", function(id) if id == 77 then W.prompt = nil end end)
  T.fakeVh("talk", function(o) W.talk = o return 78 end)
  local s = T.need("S", "=nerves") local pose, still = s.pose, s.still
  s.pose = function(p, name) p.who.pose = name end s.still = function(p) p.who.pose = nil end
  T.later(function() s.pose, s.still = pose, still for k in pairs(T.need("known", "=nerves")) do T.need("known", "=nerves")[k] = nil end T.set("fight", nil, "=nerves") end)
  T.choose("Profile", "Street") T.toggle("Opponents have nerves", true)
  return {enemy("one"), enemy("two"), enemy("three")}
end
local function dice(v) local was = math.random math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return v end return b and a or 1 end T.later(function() math.random = was end) end

T.case("nerves: four kinds, a hundred throws each", function()
  for _, kind in ipairs({"gang", "guard", "police", "passer"}) do
    local ran, up, calls, k = 0, 0, 0, V.KINDS[kind]
    for v = 1, 100 do if v <= k.run then ran = ran + 1 end if v <= k.last then up = up + 1 end if v <= k.help then calls = calls + 1 end end
    T.value(k.name .. ": of a hundred, run / give up / call for help", ran .. " / " .. up .. " / " .. calls)
    local e = brave(kind) dice(1) look()
    T.ok(k.name .. ": told by the look", T.need("known", "=nerves").one.kind == kind)
    e[1].health = 200 * k.under - 2 look()
    T.ok(k.name .. ": a wounded one " .. (kind == "police" and "stays" or "runs"), (e[1].fled ~= nil) == (kind ~= "police"), V.word())
    e[1].dead, e[2].dead = true, true look()
    T.ok(k.name .. ": the last one " .. (kind == "police" and "fights on" or "gives up"), (W.up.three == true) == (kind ~= "police"), V.word())
  end
end)

T.case("nerves: the kinds, by names this game has", function()
  local name T.fakeVh("model_name", function() return name, "ped" end) local key = 100 T.fakeVh("model_key", function() key = key + 1 return key end)
  for want, list in pairs({police = {"s_m_x_vc_policebike_00", "s_m_x_aa_armoredswat_00", "s_f_x_aa_coastguard_00", "s_m_x_aa_parkranger_00"}, gang = {"g_m_m_guardia_00", "g_m_m_cmp_chop_grd_00"},
    guard = {"s_m_x_aa_securityguard_00", "s_m_x_aa_bouncerlow_00", "s_m_x_privatesecuritybodyguard_00"}, passer = {"a_m_x_aa_test_00", "s_m_x_aa_deliverydriverfood_00"}}) do
    for _, v in ipairs(list) do name = v T.ok(v .. " is " .. want, V.kind({}) == want, V.kind({})) end
  end
end)

T.case("nerves: who has them, and only once", function()
  local e = brave("gang") dice(100) e[1].health = 20 look() look()
  T.ok("the dice against it: fights on, and is not asked again", not e[1].fled) dice(1) look() T.ok("really not", not e[1].fled)
  e = brave("gang") e[1].story = true dice(1) look() e[1].health = 10 e[2].dead, e[3].dead = true, true look()
  T.ok("story people are left alone", not e[1].fled and not W.up.one)
  e = brave("gang") dice(1) W.mission = true e[1].health = 10 look() T.ok("nothing in a mission", not e[1].fled) W.mission = false
  e = brave("passer") T.choose("Their aim", 3) look() T.ok("a passer-by aims worse", e[1].aim == 21, "aim " .. e[1].aim)
  T.toggle("Opponents have nerves", false) e[1].health = 10 dice(1) look() T.ok("switched off: to the end", not e[1].fled)
end)

T.case("a call for help, stopped and not", function()
  local e = brave("guard") dice(1) look() T.need("fight", "=nerves").since = vh.ticks() - 7000 T.mark() look()
  T.ok("one of them calls", V.count.calls == 1 and e[1].pose == "phone" and T.told("calls for help"), T.notices()) T.shot("call")
  e[1].health = 150 T.wait(5200) T.ok("hit in time: nobody hears of it", T.sent("deed") == 0)
  e = brave("guard") dice(1) look() T.need("fight", "=nerves").since = vh.ticks() - 7000 T.mark() look() T.wait(5200)
  local k, d = T.sent("deed") T.ok("not stopped: the shooting is known", k == 1 and d.what == "shooting" and d.seen == "witness" and e[1].pose == nil, tostring(k))
end)

T.case("after the fight", function()
  local function over(kind, health) local e = brave(kind) dice(1) look() e[1].dead, e[2].dead = true, true look() e[3].health = health look() T.need("fight", "=nerves").at = vh.ticks() - 5000 W.prompt = nil T.mark() T.set("offer", nil, "=nerves") T.need("known", "=nerves").three.claimed = nil V.after(vh.ticks()) return e[3] end      -- its own timer may have been first
  local e = over("gang", 80) T.need("known", "=nerves").three.hurt = true
  T.ok("walk up: a key", W.prompt and W.prompt.text == "Talk to them", W.prompt and W.prompt.text) T.ok("Injuries keeps out of it", T.sent("aid_taken") == 1)
  W.prompt.on_use() T.ok("three things to do", W.talk and #W.talk.options == 3)
  W.talk.on_answer("help") local k, d = T.sent("deed") T.ok("bandaged: 80 %, three points, and it is remembered", e.health == 160 and k == 1 and d.points == 3 and T.sent("known_add") == 1 and e.walks ~= nil, "health " .. e.health)
  e = over("guard", 200) T.purse(0) W.prompt.on_use() W.talk.on_answer("ask") T.ok("asked out: some money, and they run", T.purse() == 40 and select(2, T.sent("income")).kind == "dirty" and e.fled ~= nil, "$" .. T.purse())
  e = over("gang", 80) T.need("known", "=nerves").three.hurt = true W.at = {x = 80, y = 0, z = 0} T.mark() V.after(vh.ticks()) k, d = T.sent("deed")
  T.ok("left behind wounded: the gang remembers", k == 1 and d.points == -2 and T.sent("known_add") == 1, tostring(k))
  e = over("passer", 200) V.stop() T.ok("switched off: nobody stands there with raised hands", e.held == false and e.walks ~= nil)
end)

-- ---- 0.5.0: how they behave. Three enemies 20 metres away, one piece switched on at a time; the dice stand at 50.
local MIND = "=fight-mind"
local function K(name) return T.need("known", "=nerves")[name] end
local function pieces(...)                                   -- on, besides what is on already
  for _, k in ipairs({...}) do T.toggle(BEHAVE[k], true) end
end
local NERVE, TOGETHER, WOUNDS, STREET, QUIET, HAND, KNOWN = 1, 2, 3, 4, 5, 6, 7
local function scene(kind, ...)
  local e = brave(kind)
  T.toggle("Opponents have nerves", false)
  dice(50)
  W.said, W.cars, W.places, W.bone, W.aimed, W.cover, W.talk, W.prompt = {}, {}, {}, nil, nil, 0, nil, nil
  W.at = {x = 0, y = 0, z = 0}
  e[1].at, e[2].at, e[3].at = {x = 20, y = 0, z = 0}, {x = 30, y = 8, z = 0}, {x = 30, y = -8, z = 0}
  local s, mind = T.need("S", "=nerves"), T.need("nerves").H.mind
  s.pose = function(p, name, done) if type(p) == "table" and p.who then p.who.pose = name if done then done(name, W.pose ~= false) end end return name end
  mind.cower.no = 0 T.set("nextWord", 0, MIND) T.set("nextStep", 0, MIND) T.set("nextPlan", 0, MIND)
  T.set("shotAt", -1e9) T.set("sum", nil, "=fight-after") T.set("asked", nil, "=fight-after") T.set("ours", nil, "=fight-street") T.set("mine", {}, "=fight-street") T.set("nextLook", 0, "=fight-street") T.set("nextCar", 0, "=fight-street")
  T.fake("PED::IS_PED_AIMING_FROM_COVER", function() return W.cover end) T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", nil) T.fake("PED::IS_PED_SHOOTING", function() return W.shoot == true end)
  T.fakeVh("say", function(p, line) W.said[#W.said + 1] = line return true end) T.fakeVh("hit_bone", function() return W.bone end)
  T.fakeVh("aimed_entity", function() return W.aimed and as(W.aimed) or nil end) T.fakeVh("nearby_vehicles", function() local o = {} for _, v in ipairs(W.cars) do o[#o + 1] = as(v) end return o end)
  T.fakeVh("places_near", function() return W.places end) T.fakeVh("road_near", function(v) return v, 0 end)
  T.later(function() W.people = {} T.need("nerves").stop() end)
  pieces(...)
  look()
  return e
end
local function nerve(name, v) local q = K(name) q.nerve, q.next = v, 0 T.set("nextStep", 0, MIND) end
local function crowd(e) for _, o in ipairs(e) do o.calm = true end end      -- the game's fight is over for them

T.case("a nerve for each", function()
  local want = {gang = 70, guard = 76, passer = 62}
  for kind, v in pairs(want) do scene(kind, NERVE) T.ok(kind .. " with something in the hand", K("one").nerve == v, tostring(K("one").nerve)) end
  T.fake("WEAPON::IS_PED_ARMED", function() return W.armed == true end)
  scene("gang") W.people[1].armed = false pieces(NERVE) look() T.ok("fists against fists: 10 less", K("one").nerve == 60, tostring(K("one").nerve))
  scene("gang") W.people[1].armed, W.armed = false, true pieces(NERVE) look() T.ok("against something in your hand: 25 less", K("one").nerve == 45, tostring(K("one").nerve))
  scene("gang") T.choose("Profile", "Film") pieces(NERVE) look() T.ok("Film: 10 less", K("one").nerve == 60, tostring(K("one").nerve))
  scene("gang") T.choose("Profile", "Serious") pieces(NERVE) look() T.ok("Serious: 10 more", K("one").nerve == 80, tostring(K("one").nerve))
  scene("police", NERVE) T.ok("officers are left alone", K("one").nerve == nil and not K("one").ours)
  scene("gang") W.people[1].others = true pieces(NERVE) look() T.ok("so is whom another mod made", K("one").nerve == nil and K("two").nerve == 70)
  scene("gang") W.people[1].story = true pieces(NERVE) look() T.ok("and story people", K("one").nerve == nil)
  scene("gang") W.people[1].animal = true pieces(NERVE) look() T.ok("and animals", K("one").nerve == nil)
  local e = scene("gang", NERVE, WOUNDS) e[1].car = {} e[1].health = 50 nerve("one", 5) T.wait(700) T.ok("nothing for somebody in a car", K("one").state == "fights", K("one").state)
end)

T.case("what wears them down", function()
  local e = scene("gang", NERVE)
  e[1].health = 160 T.wait(700)
  T.near("a fifth of the health: 14 less", K("one").nerve, 56, .5)
  e[2].dead = true T.wait(700)
  T.near("a friend is down: 8 less", K("one").nerve, 48, .5) T.near("for the other one, too", K("three").nerve, 62, .5)
  local before = K("three").nerve W.aimed = e[3] T.wait(600) W.aimed = nil
  T.ok("near and at gunpoint", K("three").nerve == before, "30 m away: " .. K("three").nerve)
  e[3].at = {x = 10, y = 0, z = 0} W.aimed = e[3] T.wait(600) W.aimed = nil T.ok("10 m away: less", K("three").nerve < before and K("three").nerve >= before - 10, tostring(K("three").nerve))
  e = scene("guard", NERVE) W.cover = 1 for _ = 1, 9 do look() end
  T.ok("you in cover: 12 less at most", K("one").nerve == 64, tostring(K("one").nerve)) W.cover = 0
  e = scene("gang", NERVE) W.health = 90 look() T.ok("you badly hurt: they take heart", K("one").nerve == 78, tostring(K("one").nerve))
  e = scene("gang", NERVE) e[2].gone, e[3].gone = true, true look() T.ok("the last one left: 15 less, once", K("one").nerve == 55, tostring(K("one").nerve)) look() T.ok("once", K("one").nerve == 55)
  scene("passer", NERVE) W.people[2].dead = true T.wait(700) T.near("a passer-by minds it more: 20 less", K("one").nerve, 42, .5)
end)

T.case("no nerve left: back, hide, hands up, run", function()
  local e = scene("gang", NERVE)
  nerve("one", 40) T.wait(600)
  T.ok("under 45: a few steps back", K("one").state == "back" and e[1].fled ~= nil and e[1].moves == 1, K("one").state)
  T.till(4000, function() return K("one").state == "fights" end)
  T.ok("then they fight from there", K("one").state == "fights" and e[1].again ~= nil) K("one").stays = 1 T.wait(700) T.ok("and come forward again later", e[1].moves == 2, tostring(e[1].moves))
  e = scene("gang", NERVE) nerve("one", 25) T.wait(600)
  T.ok("under 30: down, and nobody bothers them", K("one").state == "hides" and e[1].cowers ~= nil and e[1].held == true, K("one").state) T.shot("hides")
  K("one").nerve = 60 T.till(6500, function() return K("one").state ~= "hides" end) T.ok("calmer again: up and on", K("one").state == "fights" and e[1].held == false, K("one").state)
  e = scene("gang", NERVE) W.cowers = false nerve("one", 25) T.wait(2300) T.ok("the game does not let them cower: they squat", e[1].pose == "squat", tostring(e[1].pose))
  T.need("nerves").H.mind.cower.no = 3 nerve("two", 25) T.wait(1200) T.ok("three times no: not tried any more", e[2].cowers == nil and e[2].pose == "squat") W.cowers = nil
  e = scene("gang", NERVE) e[1].at = {x = 8, y = 0, z = 0} nerve("one", 5) T.wait(600)
  T.ok("nothing left and you are near: hands up, the gun away", K("one").state == "gave up" and W.up.one and e[1].hand == 0x5595784F and T.told("one of them gives up"), K("one").state)
  e = scene("gang", NERVE) nerve("one", 5) T.wait(600) T.ok("nothing left, far away: they run", K("one").state == "runs" and e[1].fled ~= nil, K("one").state)
  e = scene("gang", NERVE) nerve("one", 5) nerve("two", 5) nerve("three", 5) T.wait(550) local k = 0 for _, q in pairs(T.need("known", "=nerves")) do if q.state ~= "fights" then k = k + 1 end end
  T.ok("one of them a second", k == 1, k .. " at once")
end)

T.case("who gave up may use the moment", function()
  local e = scene("gang", NERVE) dice(30) e[1].at = {x = 8, y = 0, z = 0} nerve("one", 5) T.wait(600)
  T.ok("hands up", K("one").state == "gave up") K("one").upAt = vh.ticks() - 6000 T.wait(600) T.ok("as long as you stand there they stay", K("one").state == "gave up")
  T.mark() e[1].at = {x = 25, y = 0, z = 0} T.wait(600) local _, v = T.sent("person_held") T.ok("you walk off: gone, and free for the others", K("one").state == "over" and e[1].fled ~= nil and e[1].held == false and v and v.on == false, K("one").state)
end)

T.case("they shout, and friends come", function()
  local e = scene("gang", TOGETHER) dice(40)
  local near, other, far = enemy("near", {calm = true, at = {x = 25, y = 5, z = 0}}), enemy("other gang", {calm = true, group = 2, at = {x = 25, y = 6, z = 0}}), enemy("far", {calm = true, at = {x = 90, y = 0, z = 0}})
  T.need("fight", "=nerves").blood = true T.till(3000, function() return near.faces ~= nil end)
  T.ok("one of theirs looks first", near.faces ~= nil and near.again == nil) T.wait(1500)
  T.ok("and comes; the others do not", near.again ~= nil and other.again == nil and far.again == nil and T.need("nerves").H.mind.count.shout >= 1) T.ok("somebody shouts", W.said[1] == "curse_loud", tostring(W.said[1]))
  near.again = nil T.wait(2200) T.ok("once in a fight", near.again == nil)
end)

T.case("one keeps you busy, one goes round", function()
  local e = scene("gang", TOGETHER) T.wait(1100)
  T.ok("the nearest holds the place", e[1].moves == 1, tostring(e[1].moves))
  local b = K("two").state == "round" and 2 or K("three").state == "round" and 3 or nil
  T.ok("another one goes", b ~= nil and e[b].goes ~= nil and e[b].held == true) if not b then return end
  local to = e[b].goes T.ok("to your side, not at you", math.abs(to.y) > 9 and math.abs(to.x) < 3, string.format("%.0f, %.0f", to.x, to.y))
  T.ok("the fight goes on while they do", T.need("nerves").hidden() == 1) e[b].at = {x = to.x, y = to.y, z = 0} T.wait(600)
  T.ok("there: fights on", K(e[b].name).state == "fights" and e[b].again ~= nil and e[b].held == false)
  K("one").stays = 1 T.wait(600) T.ok("the first one is free again", e[1].moves == 2)
  e = scene("gang", TOGETHER) T.wait(1100) b = K("two").state == "round" and 2 or 3 e[b].health = 150 T.wait(700) T.ok("hit on the way: fights at once", K(e[b].name).state == "fights")
  e = scene("gang", TOGETHER) e[2].dead, e[3].dead = true, true T.wait(1100) T.ok("alone: nobody goes anywhere", K("one").state == "fights" and e[1].goes == nil)
end)

T.case("a friend for the wounded", function()
  local e = scene("gang", TOGETHER, WOUNDS) T.need("fight", "=nerves").round = vh.ticks() + 60000
  e[1].health = 50 K("one").nerve = 40 T.wait(1100) T.ok("badly hurt: sits at a wall, out of it", K("one").state == "sits" and e[1].pose == "wall" and e[1].hand == 0x5595784F, K("one").state) e[1].calm = true
  T.till(4000, function() return K("two").state == "helps" or K("three").state == "helps" end) local f = K("two").state == "helps" and 2 or K("three").state == "helps" and 3 or nil T.ok("one goes there", f ~= nil and e[f].goes ~= nil) if not f then return end
  e[f].at = {x = 21, y = 0, z = 0} T.wait(700) T.ok("kneels down", e[f].pose == "inspect") T.wait(5600)
  T.ok("and the two get away", K("one").state == "runs" and K(e[f].name).state == "runs" and e[1].fled ~= nil and e[f].fled ~= nil, K("one").state)
  e = scene("gang", TOGETHER, WOUNDS) T.need("fight", "=nerves").round = vh.ticks() + 60000 e[1].health = 50 K("one").nerve = 40 T.till(5000, function() return K("two").state == "helps" or K("three").state == "helps" end) f = K("two").state == "helps" and 2 or 3 e[f].health = 100 T.wait(700)
  T.ok("hit on the way: they fight on, the other stays", K(e[f].name).state == "fights" and K("one").state == "sits", K(e[f].name).state)
end)

T.case("one runs to a car", function()
  local e = scene("gang", NERVE, TOGETHER) T.need("fight", "=nerves").round = vh.ticks() + 60000
  local car, taken = enemy("car", {at = {x = 28, y = 0, z = 0}, calm = true}), {name = "taken", at = {x = 24, y = 0, z = 0}, driver = as(e[2])} W.cars = {taken, car} W.people[4] = nil
  nerve("one", 5) T.wait(1300) T.ok("to the one that is free", K("one").state == "runs" and e[1].enters ~= nil and T.need("fight", "=nerves").car == true)
  e[1].car, car.driver = as(car), as(e[1]) T.wait(600) T.ok("and away", e[1].drives ~= nil and T.need("nerves").H.mind.count.car >= 1)
  e = scene("gang", NERVE, TOGETHER) T.need("fight", "=nerves").round = vh.ticks() + 60000 W.cars = {{name = "car", at = {x = 28, y = 0, z = 0}}} nerve("one", 5) T.wait(1300) e[1].fled = nil K("one").till = 1 T.wait(600)
  T.ok("not in after 15 s: on foot", e[1].fled ~= nil and K("one").car == nil)
end)

T.case("the wounded show it", function()
  local e = scene("gang", WOUNDS)
  W.bone = vh.joaat("skel_l_calf") e[1].health = 170 T.wait(600) T.ok("hit in the leg: limps", e[1].limps == true and e[1].aim == 35)
  W.bone = vh.joaat("skel_r_forearm") e[2].health = 170 T.wait(600) T.ok("in the arm: half the aim, no limp", e[2].aim == 17 and e[2].limps == nil, "aim " .. e[2].aim)
  W.bone = vh.joaat("skel_spine2") e[3].health = 80 T.wait(600) T.ok("under 45 %: limps, too", e[3].limps == true and e[3].aim == 35)
  e[3].at = {x = 20, y = -8, z = 0} e[3].lies = true T.set("nextCall", 0, "=fight-wounds") W.said = {} T.wait(600) T.ok("lying there they call out", W.said[1] == "scared_loud", tostring(W.said[1])) T.wait(1200) T.ok("not without a pause", #W.said == 1, #W.said .. " times")
  W.aimed = e[3] T.set("nextCall", 0, "=fight-wounds") T.wait(600) W.aimed = nil T.ok("at gunpoint they beg", W.said[2] == "beg", tostring(W.said[2]))
  T.toggle(BEHAVE[WOUNDS], false) T.ok("switched off: no limp, the aim as before", e[1].limps == false and e[3].limps == false and e[2].aim == 35, "aim " .. e[2].aim)
  e = scene("gang", WOUNDS) W.pose = false e[1].health = 50 K("one").nerve = 40 T.wait(600) T.ok("no posture starts: hands up, nobody just stands there", K("one").state == "gave up", K("one").state) W.pose = nil
  e = scene("gang", WOUNDS) e[1].health = 50 K("one").last, K("one").nerve = .25, 80 T.wait(600) T.ok("with nerve left they fight on", K("one").state == "fights")
  e = scene("gang", WOUNDS) e[1].health = 50 K("one").nerve = 40 T.wait(600) K("one").upAt = vh.ticks() - 91000 V.after(vh.ticks()) T.ok("a minute and a half: up, and away", K("one").state == "over" and e[1].walks ~= nil, K("one").state)
  e = scene("gang", WOUNDS) T.choose("Profile", "Off") T.ok("Off in between: the aim of the game", e[1].aim == 40, "aim " .. e[1].aim)
end)

local FREE = T.need("S", "=nerves").free
local function gaveUp(kind, ...)                             -- the first of three has given up beside you
  local e = scene(kind, ...) e[1].at = {x = 3, y = 0, z = 0} T.need("nerves").giveUp(K("one"), "a test") e[1].calm = true
  local s = T.need("S", "=nerves") T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) s.free = function() return true end T.later(function() s.free = FREE end)
  return e
end
local function answer(id) T.need("offer", "=nerves") T.set("offer", nil, "=nerves") W.prompt = nil V.after(vh.ticks()) if W.prompt then W.prompt.on_use() end if W.talk then W.talk.on_answer(id) end end
local function options() local o = {} for i, x in ipairs(W.talk and W.talk.options or {}) do o[i] = x.id end return table.concat(o, " ") end

T.case("held for the police", function()
  local e = gaveUp("gang", HAND) T.mark() answer("hold")
  T.ok("one more choice", options() == "help ask hold go", options())
  local k, v = T.sent("suspect_ready") T.ok("City services is asked", k == 1 and v.who == "one" and v.mine == false and v.from == "firefights") T.ok("nobody else takes them", T.sent("person_held") == 1)
  T.emit("suspect_state", {who = "one", state = "coming"}) T.wait(100) T.ok("a car comes: it says so", T.told("patrol car is on its way")) K("one").again = 0 W.up.one = nil T.wait(600) T.ok("the hands stay up", W.up.one == true)
  T.mark() K("one").askedAt = vh.ticks() - 10000 T.wait(600) T.ok("ten seconds later they still wait", K("one").state == "held")
  T.emit("suspect_state", {who = "one", state = "here"}) W.up.one = nil K("one").again = 0 T.wait(600) T.ok("the officer is there: no more orders", W.up.one == nil)
  T.emit("suspect_state", {who = "one", state = "taken"}) T.wait(100) k, v = T.sent("deed") T.ok("taken along: a good deed", K("one").state == "over" and k == 1 and v.points == 2)
  e = gaveUp("gang", HAND) answer("hold") T.mark() T.wait(2300) T.ok("nobody answers: they walk", K("one").state == "over" and e[1].fled ~= nil and T.told("no police comes") and T.sent("suspect_drop") == 1, T.notices())
  e = gaveUp("gang", HAND) answer("hold") T.emit("suspect_state", {who = "one", state = "refused"}) T.wait(100) T.ok("no car is free: they walk", K("one").state == "over" and e[1].fled ~= nil)
  e = gaveUp("gang", HAND) answer("hold") T.emit("suspect_state", {who = "one", state = "coming"}) W.at = {x = 250, y = 0, z = 0} T.wait(700) T.ok("you go too far: they walk", K("one").state == "over")
  e = gaveUp("gang", HAND) answer("hold") T.emit("suspect_state", {who = "one", state = "coming"}) T.mark() T.toggle(BEHAVE[HAND], false) T.ok("switched off: let go, and City services hears it", T.sent("suspect_drop") == 1 and e[1].walks ~= nil)
end)

T.case("an ambulance for them", function()
  local e = gaveUp("gang", HAND) e[1].health = 80 K("one").hurt = true T.mark() answer("doctor") T.ok("two more choices for a wounded one", options() == "help ask hold doctor go", options())
  local k, v = T.sent("hospital_ask") T.ok("Hospital is asked", k == 1 and v.who == "person" and v.ped == "one" and v.hurt == 60 and v.at.x == 3, vh.json.encode(v or {})) if not v then return end
  T.ok("they may sit down", e[1].pose == "sit") T.emit("hospital_state", {id = v.id, state = "coming"}) T.wait(100) T.ok("it comes", T.told("ambulance is on its way"))
  T.emit("hospital_state", {id = v.id, state = "loading"}) T.emit("hospital_state", {id = v.id, state = "treated"}) T.wait(100) T.ok("they have them: a rescue", K("one").state == "over" and select(2, T.sent("deed")).what == "rescue")
  e = gaveUp("gang", HAND) e[1].health = 80 K("one").hurt = true answer("doctor") T.mark() T.wait(2300) T.ok("nobody answers: hands up again, the bandage is still there", K("one").state == "gave up" and T.told("no ambulance"), K("one").state)
  e = gaveUp("gang", HAND) e[1].health = 80 K("one").hurt = true T.mark() answer("doctor") T.emit("hospital_state", {id = select(2, T.sent("hospital_ask")).id, state = "none"}) T.wait(100) T.ok("none is free: the same", K("one").state == "gave up")
  e = gaveUp("gang", HAND) e[1].health = 80 K("one").hurt = true T.mark() answer("doctor") e[1].free = nil T.emit("hospital_state", {id = select(2, T.sent("hospital_ask")).id, state = "loading"}) T.wait(100) T.choose("Profile", "Off")
  T.ok("Off while the medics have them: left to the medics", e[1].free == nil and e[1].walks == nil and T.sent("hospital_stop") == 0)
end)

T.case("shot after giving up", function()
  local function shoot(e) e.dead, e.by = true, ME T.set("shotAt", vh.ticks()) T.wait(600) end
  local e = gaveUp("gang", KNOWN) K("two").state = "gave up" K("two").upAt = vh.ticks() e[2].at = {x = 5, y = 0, z = 0} T.mark() shoot(e[1]) local k, v = T.sent("offence")
  T.ok("somebody saw it: the worst grade", k == 1 and v.grade == 3 and v.seen == "witness" and v.gun and v.violent, vh.json.encode(v or {})) T.ok("a murder in the street's memory", select(2, T.sent("deed")).what == "murder") T.ok("the other one runs", K("two").state == "over" and e[2].fled ~= nil)
  e = gaveUp("gang", KNOWN) T.set("began", "you") T.mark() shoot(e[1]) T.ok("you began: the police write it down themselves, once", T.sent("offence") == 0 and select(2, T.sent("deed")).seen == "witness" and T.told("had given up")) T.set("began", "they")
  e = gaveUp("gang", KNOWN) e[2].blind, e[3].blind = true, true T.mark() shoot(e[1]) k, v = T.sent("deed") T.ok("nobody saw it: nobody knows", T.sent("offence") == 0 and k == 1 and v.seen == "nobody")
  e = gaveUp("gang", KNOWN) T.mark() e[1].dead, e[1].by = true, as(e[2]) T.set("shotAt", vh.ticks()) T.wait(600) T.ok("another one shot them: not you", T.sent("offence") == 0 and T.sent("deed") == 0)
  e = gaveUp("gang", KNOWN) T.mark() e[1].dead, e[1].by = true, ME T.wait(600) T.ok("they die of their wounds: no murder", T.sent("offence") == 0)
end)

local function over(e) crowd(e) T.set("fightAt", vh.ticks() - 8100) look() T.wait(600) end
T.case("what is known when it is over", function()
  local e = scene("gang", KNOWN) T.mark() e[1].dead = true e[2].health = 80 T.wait(600) over(e) local k, v = T.sent("fight_over")
  T.ok("one summary", k == 1 and v.from == "firefights" and v.began == "they" and v.down == 1 and v.hurt == 1 and v.gave_up == 0 and v.fled == 0 and v.executed == 0 and v.at.x == 20 and type(v.area) == "string", vh.json.encode(v or {}))
  k, v = T.sent("crime_scene_ask") T.ok("somebody dead: close it off", k == 1 and v.dead == 1 and v.kind == "assault" and v.mine == true and v.from == "firefights" and v.at.x == 20, vh.json.encode(v or {}))
  e = scene("gang", KNOWN) T.mark() T.set("shotAt", vh.ticks()) look() T.set("shotAt", -1e9) e[1].health, e[2].health = 60, 60 over(e) k, v = T.sent("crime_scene_ask") T.ok("two badly hurt, with shots", k == 1 and v.kind == "shooting" and v.dead == 0 and v.hurt == 2, vh.json.encode(v or {}))
  e = scene("gang", KNOWN) T.mark() e[1].health = 60 over(e) T.ok("one hurt: told, but nothing is closed off", T.sent("fight_over") == 1 and T.sent("crime_scene_ask") == 0)
  e = scene("police", KNOWN) T.mark() e[1].dead = true T.wait(600) over(e) T.ok("a fight with officers: that is their own matter", T.sent("fight_over") == 1 and T.sent("crime_scene_ask") == 0)
  e = gaveUp("gang", KNOWN) T.mark() e[2].dead = true T.wait(600) over(e) T.ok("somebody still has their hands up: it waits", T.sent("fight_over") == 0) T.need("sum", "=fight-after").ending = vh.ticks() - 31000 T.wait(600) k, v = T.sent("fight_over") T.ok("half a minute at most", k == 1 and v.gave_up == 1 and v.down == 1, vh.json.encode(v or {}))
  T.mark() e[1].dead, e[1].by = true, ME T.set("shotAt", vh.ticks()) T.wait(600) T.ok("shot after that: the place is closed off already", T.sent("offence") == 1 and T.sent("crime_scene_ask") == 0)
  e = gaveUp("gang", KNOWN) over(e) T.need("sum", "=fight-after").ending = vh.ticks() - 31000 T.wait(600) T.mark() e[1].dead, e[1].by = true, ME T.set("shotAt", vh.ticks()) T.wait(600) k, v = T.sent("crime_scene_ask") T.ok("or for this one", k == 1 and v.kind == "murder", vh.json.encode(v or {}))
  e = scene("gang", KNOWN) T.mark() e[1].dead = true T.wait(600) T.emit("player_died", {}) T.wait(100) k, v = T.sent("fight_over")
  T.ok("you die in it: the summary goes out in that moment and says that you lost", k == 1 and v.lost == true and v.down == 1 and v.began == "they" and v.at.x == 20, vh.json.encode(v or {}))
  T.ok("and nothing is closed off for it by us", T.sent("crime_scene_ask") == 0, T.sent("crime_scene_ask"))
  T.ok("the page counts the fights that are over", tostring(T.says("Afterwards so far")):find("^%d+ fights over, ") ~= nil and tonumber(tostring(T.says("Afterwards so far")):match("^(%d+)")) >= 1, tostring(T.says("Afterwards so far")))
  T.mark() T.emit("player_died", {}) T.wait(100) T.ok("no fight runs: a death tells nothing", T.sent("fight_over") == 0, T.sent("fight_over"))
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  e = scene("gang", KNOWN) T.mark() T.toggle(BEHAVE[KNOWN], false) e[1].dead = true T.wait(600) over(e) T.ok("switched off: nothing is told but the fight", T.sent("fight_over") == 0 and T.sent("crime_scene_ask") == 0 and select(2, T.sent("fight")).n == 0)
end)

T.case("who stands around", function()
  local function stand(d, more) local o = {calm = true, at = {x = 0, y = d, z = 0}} for k, v in pairs(more or {}) do o[k] = v end return enemy("somebody", o) end
  local function loud() T.need("fight", "=nerves").loud = vh.ticks() T.need("fight", "=nerves").shots = true T.set("nextLook", 0, "=fight-street") end
  local mine = function() return T.need("mine", "=fight-street") end
  T.fakeVh("adopt", function(p) p.who.lent = true return true end) T.fakeVh("release", function(p) p.who.lent = false return true end)
  T.fakeVh("model_name", nil)
  local e = scene("gang", STREET) T.fakeVh("model_name", function() return "a_m_y_test", "ped" end) local p = stand(15) loud() T.wait(600) T.ok("near it: they look first", p.faces ~= nil and p.cowers == nil and p.held == true) T.wait(900) T.ok("and duck", p.cowers ~= nil)
  mine().somebody.till = 1 p.fled = nil T.need("fight", "=nerves").at = vh.ticks() T.wait(600) T.ok("then they run", p.fled ~= nil and p.held == false)
  e = scene("gang", STREET) p = stand(30) W.places = {{id = 1, x = 0, y = 40, z = 0, shut = true}, {id = 2, x = 5, y = 42, z = 0}} loud() T.wait(1500) T.ok("to the nearest open door", p.goes and p.goes.x == 5, p.goes and p.goes.x) p.at = {x = 5, y = 41, z = 0} T.wait(600) T.ok("there", mine().somebody == nil)
  e = scene("gang", STREET) p = stand(40) T.wait(2700) T.ok("one rings the police", p.pose == "phone") T.mark() T.wait(6500) local k, v = T.sent("deed") T.ok("the call goes through; they began, so your name stays", k == 1 and v.what == "shooting" and v.points == 0 and v.seen == "witness", vh.json.encode(v or {}))
  e = scene("gang", STREET) p = stand(40) T.wait(2700) T.mark() W.aimed = p T.wait(700) W.aimed = nil T.wait(6000) T.ok("your gun on them: no call", T.sent("deed") == 0 and p.fled ~= nil)
  e = scene("gang", STREET) T.need("fight", "=nerves").helped = true dice(35) p = stand(50) T.wait(2700) T.ok("one films", p.scenario == 0xF7356024, tostring(p.scenario)) T.shot("filming") T.toggle(BEHAVE[STREET], false) T.ok("switched off: they walk on", p.held == false and next(mine()) == nil)
  for _, no in ipairs({{"a story person", {story = true}}, {"whom another mod made", {others = true}}, {"somebody in a car", {car = {}}}}) do e = scene("gang", STREET) p = stand(15, no[2]) loud() T.wait(1500) T.ok(no[1] .. " is left alone", p.faces == nil) end
  e = scene("gang", STREET) p = stand(15) T.emit("person_held", {who = "somebody", from = "friends", on = true}) loud() T.wait(1500) T.ok("so is whom another mod has just now", p.faces == nil)
  e = scene("gang", STREET) local d = enemy("driver", {calm = true, at = {x = 10, y = 10, z = 0}}) W.people[4] = nil W.cars = {{name = "car", at = {x = 10, y = 10, z = 0}, driver = as(d)}} d.car = as(W.cars[1]) loud() T.wait(700) T.ok("a car drives away from it", d.drives ~= nil)
end)

T.case("quiet afterwards", function()
  local PEOPLE = "PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME"
  local e = scene("gang", QUIET) T.mark() T.wait(200) T.ok("not while it goes on", T.called(PEOPLE) == 0) T.need("fight", "=nerves").shots = true over(e) T.ok("fewer people", T.last(PEOPLE) == .25 and T.called(PEOPLE) > 0, tostring(T.last(PEOPLE)))
  T.set("quietTill", vh.ticks() + 10, "=fight-street") T.wait(200) T.mark() T.wait(300) T.ok("half a minute, then as ever", T.called(PEOPLE) == 0)
  e = scene("gang", QUIET) over(e) T.mark() T.wait(200) T.ok("a brawl without shots: the street stays as it is", T.called(PEOPLE) == 0)
end)

T.case("everything goes back", function()
  local function busy() local e = scene("gang", NERVE, TOGETHER, WOUNDS, HAND, KNOWN, STREET) T.need("nerves").stop() T.set("nextPlan", vh.ticks() + 60000, MIND) look() T.need("fight", "=nerves").round = vh.ticks() + 60000 e[1].at = {x = 3, y = 0, z = 0} T.need("nerves").giveUp(K("one"), "a test") nerve("two", 25) W.bone = vh.joaat("skel_l_calf") e[3].health = 150 T.wait(600) return e end
  local e = busy() T.ok("one gave up, one hides, one limps", K("one").state == "gave up" and K("two").state == "hides" and e[3].limps == true, K("one").state .. ", " .. K("two").state) T.mark() W.mission = true T.wait(600)
  T.ok("a mission: all let go, nothing told", next(T.need("known", "=nerves")) == nil and e[1].held == false and e[2].held == false and e[3].limps == false and T.sent("fight_over") == 0) W.mission = false
  e = busy() T.choose("Profile", "Off") T.ok("Off: the same", next(T.need("known", "=nerves")) == nil and e[1].held == false and e[2].held == false and e[3].limps == false)
  e = busy() local two = K("two") T.emit("player_spawned", {}) T.wait(100) T.ok("a load: forgotten, nobody is touched", next(T.need("known", "=nerves")) == nil and e[1].held == true and two.state == "over")
  e = busy() T.emit("player_died", {}) T.wait(100)
  T.ok("you die and they are still there: all let go", next(T.need("known", "=nerves")) == nil and e[1].held == false and e[2].held == false and e[3].limps == false, tostring(e[1].held) .. ", " .. tostring(e[2].held))
end)

T.case("the seven pieces and the profiles on the page", function()
  fight() T.choose("Profile", "Film") T.ok("the profile says what it changes", T.says("What it changes"):find("scare easily", 1, true) ~= nil, T.says("What it changes"))
  for _, label in ipairs(BEHAVE) do T.ok(label .. ": its own switch, explained", T.row(label, "toggle") and T.row(label).help) end
end)

-- Two short ones for the game: what only it can answer. Somebody of the street takes part, nobody is hurt by it, and they walk on afterwards.
local function passer()                                      -- on foot, near, nobody's
  for _, p in ipairs(vh.nearby_people(45, 24)) do if T.need("nerves").free(p) then return p end end
end
local function closeUp()                                     -- a camera three metres before them; the player's own looks elsewhere
  local n, cam = vh.native, nil
  T.later(function() if cam then n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) end end)
  return function(p, name)
    local c, f = n("ENTITY::GET_ENTITY_COORDS", p, true), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", p)
    if not c or not f then return end
    cam = cam or n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 50.0)
    n("CAM::SET_CAM_COORD", cam, {x = c.x + f.x * 2.6 + f.y * 1.5, y = c.y + f.y * 2.6 - f.x * 1.5, z = c.z + 0.7}, false) n("CAM::POINT_CAM_AT_COORD", cam, {x = c.x, y = c.y, z = c.z - 0.1})
    n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    T.wait(300) T.shot(name)
  end
end
local function real(what, fn)
  T.case(what, function()
    if T.rehearsal then return T.skip(what, "only in the game") end
    local s, mind = T.need("S", "=nerves"), T.need("nerves").H.mind T.keep(s) T.keep(mind.cower)
    s.mayCall = function() return false end s.called()        -- nobody comes by chance meanwhile
    local p for _ = 1, 20 do p = passer() if p then break end T.wait(500) end
    if not p then return T.skip(what, "nobody is near") end
    s.claim(p) vh.native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
    T.later(function() s.claim(p, false) if s.alive(p) then vh.native("PED::_FAKE_SET_PED_LOCO_INJURED", p, false, 0.0) vh.native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false) vh.native("TASK::CLEAR_PED_TASKS", p, true, false) vh.native("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end end)
    fn(p, s, mind, closeUp())
  end)
end
real("a real person ducks", function(p, s, mind, shot)
  local n, seen = vh.native, {}                              -- the task alone first, without the squat the mod puts in its place
  n("TASK::TASK_COWER", p, 6000, s.me(), 0)
  for i = 1, 8 do T.wait(400) local v = n("PED::_IS_PED_COWERING", p) seen[i] = (v ~= nil and v ~= 0 and v ~= false) and "yes" or "no" if i == 4 then shot(p, "a real person, the task alone") end end
  T.value("_IS_PED_COWERING every 0.4 s while TASK_COWER runs", table.concat(seen, " "))
  n("TASK::CLEAR_PED_TASKS", p, true, false) T.wait(500)
  mind.cower.no = 0 mind.duck(p, 6000, function() return true end) T.wait(4000) shot(p, "a real person ducks")
  T.look("ducking", "are they down? pictures 'the task alone' and 'a real person ducks'; the game said " .. table.concat(seen, " "))
end)
real("a real person limps, and sits at a wall", function(p, s, _, shot)
  local n = vh.native n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) T.wait(3000) local before = n("ENTITY::GET_ENTITY_SPEED", p) n("PED::_FAKE_SET_PED_LOCO_INJURED", p, true, 1.0) T.wait(3000) shot(p, "a real person limps")
  T.value("metres a second before and with the limp", string.format("%.2f, %.2f", before, n("ENTITY::GET_ENTITY_SPEED", p))) T.look("the limp", "is it one? picture 'a real person limps'") n("PED::_FAKE_SET_PED_LOCO_INJURED", p, false, 0.0)
  local name, ok s.pose(p, "wall", function(a, b) name, ok = a, b end) T.till(9000, function() return name ~= nil end) T.value("the posture that came", tostring(name) .. ", " .. tostring(ok)) T.game("they sit", ok == true, tostring(name)) shot(p, "a real person sits")
end)

T.case("your training counts with your fists", function()
  fight() T.choose("Your fists and blades do", 1) T.later(function() T.set("trained", 1.0) end)
  T.emit("body", {fists = 1.3}) T.wait(150) T.near("trained: x1.3", W.type[2], 1.3, .001)
  for i, name in ipairs(T.row("Your fists and blades do").options) do if name == "x2" then T.choose("Your fists and blades do", i) end end T.near("on top of the row: x2.6", W.type[2], 2.6, .001)
  T.choose("Your fists and blades do", 1) T.set("bodyAt", vh.ticks() - 20000) T.wait(5200) T.ok("Needs is off: the game's value again", W.type[2] == 1, tostring(W.type[2]))
end)

T.case("the rule book sets firefights", function()
  fight()
  for step, want in ipairs({2, 3, 4, 5}) do
    T.emit("rules", {step = step}) T.wait(150)
    T.ok("step " .. step, T.get("cfg").profile == want and T.row("Profile", "choice").value == want and T.get("cfg").rate == (step == 4 and 3 or 1), "profile " .. T.get("cfg").profile)
  end
  T.emit("rules", {step = 1, parts = {firefights = false}}) T.wait(150) T.ok("left out in the book", T.get("cfg").profile == 5)
end)

T.case("a real person takes it and gives it back", function()
  local GET = {aim = "PED::GET_PED_ACCURACY", damage = "PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D"}
  T.choose("Profile", "Off")
  T.choose("Your bullets do", "Half") T.wait(100)
  local mine = vh.native("_UNNAMED::_0xF5F81D30CBD8EC18", ME, 4)
  T.game("your bullets: the game's table holds the half", type(mine) == "number" and math.abs(mine - .5) < .01, "x" .. tostring(mine))
  T.choose("Your bullets do", 1) T.choose("Profile", "Off") T.wait(100)
  mine = vh.native("_UNNAMED::_0xF5F81D30CBD8EC18", ME, 4)
  T.game("and the whole again", type(mine) == "number" and math.abs(mine - 1) < .01, "x" .. tostring(mine))
  local p = vh.nearby_people(60, 1)[1]
  if not p then return T.skip("a real person", "nobody is near") end
  T.fakeVh("nearby_people", function() return {p} end)
  T.fake("PED::IS_PED_IN_COMBAT", true)                      -- only the mod believes it
  local aim, damage, max, health = vh.native(GET.aim, p), vh.native(GET.damage, p), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false), vh.native("ENTITY::GET_ENTITY_HEALTH", p)
  T.choose("Profile", "Serious") T.choose("How much they take", "Tough (140 %)") look()
  T.wait(200)
  local N = T.need("nerves") local want = math.floor(60 * N.KINDS[N.kind(p)].aim + 0.5)      -- a passer-by aims worse, on purpose
  T.game("aim 60, less for a passer-by", math.abs(vh.native(GET.aim, p) - want) <= 1, "wanted " .. want .. ", aim " .. aim .. " before, " .. vh.native(GET.aim, p) .. " now")
  T.game("damage to you x1.5", math.abs(vh.native(GET.damage, p) - damage * 1.5) < .01, string.format("x%.2f before, x%.2f now", damage, vh.native(GET.damage, p)))
  T.game("health 140 %", math.abs(vh.native("ENTITY::GET_ENTITY_HEALTH", p) - health * 1.4) < 2, health .. " of " .. max .. " before, " .. vh.native("ENTITY::GET_ENTITY_HEALTH", p) .. " of " .. vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) .. " now")
  T.choose("Profile", "Off") T.wait(200)
  T.game("everything back", math.abs(vh.native(GET.aim, p) - aim) <= 1 and math.abs(vh.native(GET.damage, p) - damage) < .01 and vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) == max and math.abs(vh.native("ENTITY::GET_ENTITY_HEALTH", p) - health) < 2,
    string.format("aim %d, x%.2f, health %d of %d", vh.native(GET.aim, p), vh.native(GET.damage, p), vh.native("ENTITY::GET_ENTITY_HEALTH", p), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)))
end)
