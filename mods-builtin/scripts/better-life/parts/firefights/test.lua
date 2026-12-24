-- Test of Firefights (docs/mod-tests.md): enemies who exist only here keep what the mod gives them (aim, health, fire rate, what
-- their weapons do to you), so each profile and row can be read off them, and that everything goes back.
-- What is set on yourself goes to the game for real and is read back where the game has a getter.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local MELEE, MELEE_BACK = "PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER", "PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER"
local LOSE, LOSE_BACK = "PLAYER::SET_WANTED_LEVEL_DIFFICULTY", "PLAYER::RESET_WANTED_LEVEL_DIFFICULTY"
local W                                                      -- the fight of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return setmetatable({who = who}, BODY) end
local ASK = {                                                -- what the game says about an enemy
  DOES_ENTITY_EXIST = function(e) return not e.gone end, IS_ENTITY_DEAD = function(e) return e.dead or false end,
  IS_PED_IN_COMBAT = function(e, target) return not e.calm and target == ME end,
  IS_ENTITY_ON_SCREEN = function() return false end, GET_ENTITY_COORDS = function(e) return e.at or {x = 0, y = 0, z = 0} end,
  GET_PED_ACCURACY = function(e) return e.aim end, GET_ENTITY_MAX_HEALTH = function(e) return e.max end, GET_ENTITY_HEALTH = function(e) return e.health end,
  GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D = function(e) return e.damage end,
  _GET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER = function(e) return e.atyou end, _0x28911C5889C05756 = function(e) return e.defence end,
}
local KEEPS = {                                              -- and what it keeps when it is told
  SET_PED_ACCURACY = "aim", SET_ENTITY_MAX_HEALTH = "max", SET_ENTITY_HEALTH = "health", SET_PED_SHOOT_RATE = "rate", SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER = "damage",
  _SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER = "atyou", _SET_CURRENT_DEFENSE_AGAINST_PLAYERS_MODIFIER = "defence", _0x9B68CBAF97FBC591 = "profile",
  TASK_FLEE_PED = "fled", SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = "held", TASK_COMBAT_PED = "again", CLEAR_PED_TASKS = "free", TASK_WANDER_STANDARD = "walks",
}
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
      return vh.native(name, nil, select(2, ...))            -- the host still checks the number and kind of the arguments
    end
    if short == "_0x382010F8E2E729CB" then W.type[value] = third elseif short == "_SET_PLAYER_DEFENSE_TYPE_MODIFIER" then W.on[value] = third end
    return vh.native(name, ...)
  end)
  T.fakeVh("nearby_people", function() local out = {} for _, e in ipairs(W.people) do if not e.dead and not e.gone then out[#out + 1] = as(e) end end return out end)
  T.choose("Profile", "Off")                                 -- a case ends as it begins: everything back
  for _, r in ipairs({"Their aim", "How fast they fire", "How much they take", "Fists and blades of others", "Your bullets do", "Your fists and blades do", "Falls hurt you", "Crashes hurt you",
                      "Explosions hurt you", "Their aim at you", "Losing the police"}) do T.choose(r, 1) end
  T.choose("Damage you take in a fight", "As the game sets it")
  T.toggle("Opponents have nerves", false)
  T.toggle("Count it in this part instead", false) T.toggle("Defence in place of more health", false)
  T.choose("Profile", "Off")
  T.set("inFight", false) T.set("fights", 0) T.set("tuned", 0) T.set("accLow", nil) T.set("accHigh", nil)
  T.later(function() T.set("touched", {}) T.set("inFight", false) end)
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
  for _, fn in ipairs(T.need("running", "@better-life/main.lua").firefights.stops) do fn() end
  T.ok("everything goes back", as_was(e) and W.on[10] == 1 and T.called(MELEE_BACK) == 1 and T.called(LOSE_BACK) == 1, shape(e) .. ", falls x" .. tostring(W.on[10]))
  T.ok("but your choice is kept", T.get("cfg").profile == 5 and T.get("cfg").fall == 4, "profile " .. T.get("cfg").profile)
  T.mark() W.on = {} T.emit("player_spawned", {}) T.wait(1800)
  T.ok("after a load it is set again", W.on[10] == 0 and T.called(MELEE) == 1 and T.called(LOSE) == 1, T.effects())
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
  T.fakeVh("story_person", function(p) return type(p) == "table" and p.who and p.who.story or false end) T.fakeVh("mission", function() return W.mission or false end)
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
  local function over(kind, health) local e = brave(kind) dice(1) look() e[1].dead, e[2].dead = true, true look() e[3].health = health look() T.need("fight", "=nerves").at = vh.ticks() - 5000 W.prompt = nil T.mark() V.after(vh.ticks()) return e[3] end
  local e = over("gang", 80) T.need("known", "=nerves").three.hurt = true
  T.ok("walk up: a key", W.prompt and W.prompt.text == "Talk to them", W.prompt and W.prompt.text) T.ok("Injuries keeps out of it", T.sent("aid_taken") == 1)
  W.prompt.on_use() T.ok("three things to do", W.talk and #W.talk.options == 3)
  W.talk.on_answer("help") local k, d = T.sent("deed") T.ok("bandaged: 80 %, three points, and it is remembered", e.health == 160 and k == 1 and d.points == 3 and T.sent("known_add") == 1 and e.walks ~= nil, "health " .. e.health)
  e = over("guard", 200) T.purse(0) W.prompt.on_use() W.talk.on_answer("ask") T.ok("asked out: some money, and they run", T.purse() == 40 and select(2, T.sent("income")).kind == "dirty" and e.fled ~= nil, "$" .. T.purse())
  e = over("gang", 80) T.need("known", "=nerves").three.hurt = true W.at = {x = 80, y = 0, z = 0} T.mark() V.after(vh.ticks()) k, d = T.sent("deed")
  T.ok("left behind wounded: the gang remembers", k == 1 and d.points == -2 and T.sent("known_add") == 1, tostring(k))
  e = over("passer", 200) V.stop() T.ok("switched off: nobody stands there with raised hands", e.held == false and e.walks ~= nil)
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
  T.game("aim 60", math.abs(vh.native(GET.aim, p) - 60) <= 1, "aim " .. aim .. " before, " .. vh.native(GET.aim, p) .. " now")
  T.game("damage to you x1.5", math.abs(vh.native(GET.damage, p) - damage * 1.5) < .01, string.format("x%.2f before, x%.2f now", damage, vh.native(GET.damage, p)))
  T.game("health 140 %", math.abs(vh.native("ENTITY::GET_ENTITY_HEALTH", p) - health * 1.4) < 2, health .. " of " .. max .. " before, " .. vh.native("ENTITY::GET_ENTITY_HEALTH", p) .. " of " .. vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) .. " now")
  T.choose("Profile", "Off") T.wait(200)
  T.game("everything back", math.abs(vh.native(GET.aim, p) - aim) <= 1 and math.abs(vh.native(GET.damage, p) - damage) < .01 and vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) == max and math.abs(vh.native("ENTITY::GET_ENTITY_HEALTH", p) - health) < 2,
    string.format("aim %d, x%.2f, health %d of %d", vh.native(GET.aim, p), vh.native(GET.damage, p), vh.native("ENTITY::GET_ENTITY_HEALTH", p), vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)))
end)
