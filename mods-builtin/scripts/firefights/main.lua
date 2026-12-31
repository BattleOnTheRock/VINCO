-- Firefights. Built-in mod of VINCO (VINCO, PolyForm Noncommercial 1.0.0).
-- How a gun fight plays, as three profiles and piece by piece. It touches only people who are in a fight with you, and
-- gives back what it can when it is switched off:
--   their aim            a number: PED::SET_PED_ACCURACY (corroborated), 0 to 100, read first with GET_PED_ACCURACY and
--                        put back afterwards. Or one of the game's own accuracy profiles, the way its scripts do it
--                        (619 calls): _UNNAMED::_0x9B68CBAF97FBC591 (ped, profile), named _SET_PED_ACCURACY_PROFILE
--                        after what the program does; the profiles are easyenemy, mediumenemy and hardenemy (their
--                        name hashes are in the program). A profile can't be read, so it stays with that person
--   how fast they fire   PED::SET_PED_SHOOT_RATE (corroborated), in per cent: the game's scripts pass 100, 150 and
--                        1000. It can't be read, so 100 is put back
--   how much they take   ENTITY::SET_ENTITY_MAX_HEALTH and SET_ENTITY_HEALTH, once per person
--   what you take        PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER (the hash is the one of the same function in
--                        Red Dead Redemption 2; 159 calls): what this person's weapon does to you. Read first with
--                        its getter (0xF51D11EB6C918352), multiplied, put back afterwards. The older way, counting
--                        your lost health again in Lua, is still there as a switch
--   fists and blades     PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER and RESET_... (corroborated), for everybody but you
-- Told, while a profile is on: "fight" {from, n = people fighting you, began = "they" or "you"} every 1.5 seconds, and once with n = 0. You
-- began when you had fired a shot within the three seconds before; Gun permits asks for that.
-- In testing, each with its own row. The names were worked out from the program of build 1.0.2.1:
--   what your own hits do
--                        PED::_0x382010F8E2E729CB (ped, type, factor), _SET_DAMAGE_MODIFIER_FOR_DAMAGE_TYPE: every
--                        person has a table of factors per kind of damage, and the game multiplies the damage of the
--                        one who CAUSES it. So your bullets (type 4) and your fists and blades (type 2) are set on
--                        you. What is set is read back with _UNNAMED::_0xF5F81D30CBD8EC18 and written to the log
--   falls, crashes and explosions on you
--                        PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER (player, type, factor): what a kind of damage does
--                        to you. The game's scripts pass (player, 10, 0) and later 1.0. The type numbers are the
--                        game's own list (eDamageType): 10 fall, 9 collision, 7 explosive
--   their aim at you     PED::_SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER (428 calls; the scripts pass 0.05 to 1.0),
--                        read first with its getter and put back afterwards
--   their defence        PED::_SET_CURRENT_DEFENSE_AGAINST_PLAYERS_MODIFIER (125 calls; the scripts read it and set
--                        0.75) in place of more health. Which way it counts is the question
--   losing the police    PLAYER::SET_WANTED_LEVEL_DIFFICULTY (in the program: for one person, kept only from 0 to 1;
--                        the game's scripts pass 0.55 to 0.85) and RESET_WANTED_LEVEL_DIFFICULTY. Which way it works
--                        is not proven
-- nerves.lua: opponents who run, give up or call for help, and what you do with them afterwards. Without it (or stage.lua) all fight
-- to the end, as before. Built on it: mind.lua (a nerve for each, and several together), wounds.lua (the wounded), after.lua (police, ambulance,
-- "fight_over" and "crime_scene_ask") and street.lua (who stands around). Each file has its own switches here and may be missing.
-- Hardcore's "Damage you take" counts on top of this one: use one of the two.

local page = vh.page("Firefights")
local function n(name, ...) return vh.native(name, ...) end
local PROFILES = {"Off", "Film", "Street", "Serious", "Custom"}
local ACC = {{"As the game sets it"}, {"Poor (15)", 15}, {"Fair (35)", 35}, {"Good (60)", 60}, {"Deadly (85)", 85},
             {"Easy: the game's own profile", nil, "easyenemy"}, {"Medium: the game's own profile", nil, "mediumenemy"}, {"Hard: the game's own profile", nil, "hardenemy"}}
local TOUGH = {{"As the game sets it", 1.0}, {"Weak (70 %)", 0.7}, {"Tough (140 %)", 1.4}, {"Very tough (200 %)", 2.0}}
local TAKEN = {{"Half", 0.5}, {"Three quarters", 0.75}, {"As the game sets it", 1.0}, {"x1.5", 1.5}, {"x2", 2.0}}
local MELEE = {{"As the game sets it", 1.0}, {"Half", 0.5}, {"x1.5", 1.5}, {"x2", 2.0}}
local RATE = {{"As the game sets it"}, {"Slow (40 %)", 40}, {"Fast (160 %)", 160}, {"Very fast (400 %)", 400}, {"Flat out (1000 %)", 1000}}
local LOSE = {{"As the game sets it"}, {"0.2", 0.2}, {"0.8", 0.8}, {"0.55", 0.55}}
local DEALT = {{"As the game sets it", 1.0}, {"Half", 0.5}, {"x2", 2.0}, {"x1.5", 1.5}}
local HURT = {{"As the game sets it", 1.0}, {"Half", 0.5}, {"x2", 2.0}, {"Not at all", 0.0}}
local AIMED = {{"As the game sets it", 1.0}, {"A quarter", 0.25}, {"Half", 0.5}}
local CHANGES = {"Nothing: the game as it is", "They miss, fall fast and scare easily. You last longer", "They aim fairly. The rest is the game's", "They hit, and keep their nerve. You fall fast", "What the rows below say"}
local PRESET = {
  [2] = {acc = 2, tough = 2, taken = 2, melee = 2},
  [3] = {acc = 3, tough = 1, taken = 3, melee = 1},
  [4] = {acc = 4, tough = 1, taken = 4, melee = 3},
}
local AIM_PROFILE = "_UNNAMED::_0x9B68CBAF97FBC591"
local TO_PLAYER, TO_PLAYER_READ = "PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER", "PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D"
local DEFENCE, DEFENCE_READ = "PED::_SET_CURRENT_DEFENSE_AGAINST_PLAYERS_MODIFIER", "PED::_0x28911C5889C05756"
local AT_YOU, AT_YOU_READ = "PED::_SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER", "PED::_GET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER"
local DAMAGE_TYPE, DAMAGE_TYPE_READ = "PED::_0x382010F8E2E729CB", "_UNNAMED::_0xF5F81D30CBD8EC18"
local DEFENCE_TYPE = "PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER"
local YOURS = {bullet = 4, hand = 2}              -- damage you cause: the table on your character
local ON_YOU = {fall = 10, crash = 9, blast = 7}  -- damage you take: the player's defence by type

local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("profile", 1); def("acc", 1); def("tough", 1); def("taken", 3); def("melee", 1); def("rate", 1); def("lose", 1)
def("fall", 1); def("crash", 1); def("blast", 1); def("bullet", 1); def("hand", 1); def("tell", true); def("count", false)
def("atyou", 1); def("defence", false); def("nerves", true)
local PIECES = {"nerve", "together", "wounds", "hold", "street", "quiet", "after"}      -- how they behave, since 0.5.0
for _, k in ipairs(PIECES) do def(k, true) end
def("missions", true)                             -- a mission of the game: fights as the game made them (in testing)
local function save() vh.store.set("cfg", cfg) end
local story = false                               -- a mission of the game runs, and the pause for it is on
local function on() return cfg.profile ~= 1 and not story end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function read(name, ...)                    -- a number from the game, or nil
  local ok, v = pcall(n, name, ...)
  return ok and type(v) == "number" and v or nil
end
local function num(v, form) return v and string.format(form or "%.2f", v) or "?" end
local function pick(list, i) return list[i] or list[1] end

local touched = {}                  -- tostring(ped) -> what the game had: the game hands out a new object each time
local fightAt, fights, tuned, accLow, accHigh = -99999, 0, 0, nil, nil
local lastHealth, meleeSet, loseSet, typeSet = nil, false, false, {}
local nextScan, nextLine, inFight = 0, 0, false
local shotAt, began = -1e9, nil                    -- your last shot, and who began this fight
local nerves
do
  local text = vh.every and vh.has("read_file") and vh.read_file("stage.lua")
  local stage, more, police = text and load(text, "=stage"), text and load(vh.read_file("nerves.lua") or "", "=nerves"), text and load(vh.read_file("police.lua") or "", "=police")
  stage, more, police = stage and stage(), more and more(), police and police()
  local H = {cfg = cfg, on = on, shot = function() return shotAt end, began = function() return began end}
  function H.fresh() for _, k in ipairs(PIECES) do if cfg[k] then return true end end return false end
  function H.any() return cfg.nerves or H.fresh() end
  if stage and more and police then
    nerves = more(vh, H, stage(vh, "firefights"), police(vh))
    for _, name in ipairs({"mind", "wounds", "after", "street"}) do
      local make = load(vh.read_file(name .. ".lua") or "", "=fight-" .. name)
      make = make and make()
      if make then H[name] = make(vh, H) end
    end
    nerves.H = H
  end
end

-- ---------------------------------------------------------------------------------------------------- set and give back
local trained = 1.0                               -- your training of Needs (event "body", fists 1 to 1.3): that part leaves your fists to this one
local function world()
  local ped = me()
  local melee = on() and MELEE[cfg.melee][2] or 1.0
  if melee ~= 1.0 then
    n("PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER", melee)
    vh.log("firefights: melee damage of everybody but you x" .. melee .. " (PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER)")
    meleeSet = true
  elseif meleeSet then
    n("PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER")
    vh.log("firefights: melee damage back to the game's value (PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER)")
    meleeSet = false
  end
  if not ped then return end
  local lose = on() and pick(LOSE, cfg.lose)[2] or nil
  if lose then
    n("PLAYER::SET_WANTED_LEVEL_DIFFICULTY", ped, lose)
    vh.log("firefights: losing the police set to " .. lose .. " (PLAYER::SET_WANTED_LEVEL_DIFFICULTY, in testing)")
    loseSet = true
  elseif loseSet then
    n("PLAYER::RESET_WANTED_LEVEL_DIFFICULTY", ped)
    vh.log("firefights: losing the police back to the game's value")
    loseSet = false
  end
  for key, id in pairs(YOURS) do
    local f = (on() and pick(DEALT, cfg[key])[2] or 1.0) * (key == "hand" and trained or 1.0)
    if f ~= 1.0 or typeSet[key] then
      local was = read(DAMAGE_TYPE_READ, ped, id)
      pcall(n, DAMAGE_TYPE, ped, id, f)
      vh.log(string.format("firefights: damage type %d (%s) caused by you x%s; the game's table said %s before and %s after (%s, in testing)",
        id, key, tostring(f), num(was), num(read(DAMAGE_TYPE_READ, ped, id)), DAMAGE_TYPE))
      typeSet[key] = f ~= 1.0
    end
  end
  local player = n("PLAYER::GET_PLAYER_INDEX")
  for key, id in pairs(ON_YOU) do
    local f = on() and pick(HURT, cfg[key])[2] or 1.0
    if f ~= 1.0 or typeSet[key] then
      pcall(n, DEFENCE_TYPE, player, id, f)
      vh.log(string.format("firefights: damage type %d (%s) on you x%s (%s, in testing)", id, key, tostring(f), DEFENCE_TYPE))
      typeSet[key] = f ~= 1.0
    end
  end
end
local function giveBack()
  local back = 0
  if nerves then nerves.steady() end              -- who was hit in the arm aims as before, and then as the game had it
  for _, t in pairs(touched) do
    if n("ENTITY::DOES_ENTITY_EXIST", t.ped) and not n("ENTITY::IS_ENTITY_DEAD", t.ped) then
      if t.acc then n("PED::SET_PED_ACCURACY", t.ped, t.acc) end
      if t.max then                               -- the health goes back in the same proportion as the maximum
        local max, hp = n("ENTITY::GET_ENTITY_MAX_HEALTH", t.ped, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", t.ped) or 0
        n("ENTITY::SET_ENTITY_MAX_HEALTH", t.ped, t.max)
        if max > 0 and hp > 0 then n("ENTITY::SET_ENTITY_HEALTH", t.ped, math.max(1, math.floor(hp * t.max / max + 0.5)), nil, false, false) end
      end
      if t.rate then n("PED::SET_PED_SHOOT_RATE", t.ped, 100) end
      if t.dmg then pcall(n, TO_PLAYER, t.ped, t.dmg) end
      if t.defence then pcall(n, DEFENCE, t.ped, t.defence) end
      if t.atYou then pcall(n, AT_YOU, t.ped, t.atYou) end
      back = back + 1
    end
  end
  if back > 0 then vh.log("firefights: " .. back .. " people got the game's values back") end
  touched = {}
end
local function setProfile(i)
  cfg.profile = i
  if PRESET[i] then for k, v in pairs(PRESET[i]) do cfg[k] = v end end
  save()
  if i == 1 and nerves then nerves.stop() end     -- Off: nobody stays with raised hands or on the ground
  giveBack()                                      -- the people in the fight get the new values at the next look
  world()
  vh.notify("Firefights: " .. PROFILES[i])
end

-- ---------------------------------------------------------------------------------------------------- the people in the fight
local function scan(now)
  local ped = me()
  if not ped then return end
  local aim = pick(ACC, cfg.acc)
  local acc, aimProfile, tough, rate = aim[2], aim[3], TOUGH[cfg.tough][2], pick(RATE, cfg.rate)[2]
  local taken = not cfg.count and TAKEN[cfg.taken][2] or 1.0
  local atYou = pick(AIMED, cfg.atyou)[2]
  local count, new, line, foes = 0, 0, nil, {}
  for _, p in ipairs(vh.nearby_people(80, 32)) do
    if n("PED::IS_PED_IN_COMBAT", p, ped) then
      count = count + 1
      local key = tostring(p)
      foes[#foes + 1] = {ped = p, key = key, acc = acc}
      if touched[key] then touched[key].t = now
      elseif vh.has("story_person") and vh.story_person(p) then      -- somebody of the story is as the game made them, in a mission or not
      else
        local was = n("PED::GET_PED_ACCURACY", p)
        if math.type(was) == "integer" then
          accLow, accHigh = math.min(accLow or was, was), math.max(accHigh or was, was)
        else was = nil end
        local t = {ped = p, t = now}
        if acc then n("PED::SET_PED_ACCURACY", p, acc); t.acc = was end
        if aimProfile then pcall(n, AIM_PROFILE, p, vh.joaat(aimProfile)) end
        if rate then n("PED::SET_PED_SHOOT_RATE", p, rate); t.rate = true end
        local dmgWas = read(TO_PLAYER_READ, p)
        if taken ~= 1.0 and dmgWas then
          pcall(n, TO_PLAYER, p, dmgWas * taken)
          t.dmg = dmgWas
        end
        local atWas = read(AT_YOU_READ, p)
        if atYou ~= 1.0 and atWas then
          pcall(n, AT_YOU, p, atWas * atYou)
          t.atYou = atWas
        end
        local defWas = read(DEFENCE_READ, p)
        if tough ~= 1.0 then
          if cfg.defence and defWas then           -- in testing: the game's own defence value in place of more health
            pcall(n, DEFENCE, p, defWas / tough)
            t.defence = defWas
          else
            local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 0
            local hp = n("ENTITY::GET_ENTITY_HEALTH", p) or 0
            if max > 0 and hp > 0 then
              n("ENTITY::SET_ENTITY_MAX_HEALTH", p, math.floor(max * tough + 0.5))
              n("ENTITY::SET_ENTITY_HEALTH", p, math.max(1, math.floor(hp * tough + 0.5)), nil, false, false)
              t.max = max
            end
          end
        end
        line = line or string.format("the first new one: aim %s, damage to you x%s before and x%s now, aim at you x%s before and x%s now, defence %s before and %s now",
          tostring(was), num(dmgWas), num(read(TO_PLAYER_READ, p)), num(atWas), num(read(AT_YOU_READ, p)), num(defWas), num(read(DEFENCE_READ, p)))
        touched[key] = t
        new, tuned = new + 1, tuned + 1
      end
    end
  end
  if nerves then nerves.look(foes, now) end
  if count == 0 and inFight and nerves and nerves.hidden() > 0 then fightAt = now end      -- they only hide, or go round you
  if count > 0 then
    if not inFight then
      inFight, fights = true, fights + 1
      began = now - shotAt < 3000 and "you" or "they"
      if cfg.tell then vh.notify("Firefights: " .. PROFILES[cfg.profile]) end
    end
    fightAt = now
    vh.emit("fight", {from = "firefights", n = count, began = began})
    if new > 0 and now >= nextLine then
      nextLine = now + 20000
      vh.log(string.format("firefights: %d in the fight, %d new (aim %s, the game had %s to %s; health x%.2f%s; fire rate %s; damage to you x%.2f %s); %s", count, new,
        aimProfile and ("profile " .. aimProfile) or acc and tostring(acc) or "untouched", tostring(accLow), tostring(accHigh), tough, cfg.defence and " as defence" or "",
        rate and (rate .. " %") or "untouched", TAKEN[cfg.taken][2], cfg.count and "counted in Lua" or "by the game", line or ""))
    end
  elseif inFight and now - fightAt > 8000 then
    inFight = false
    vh.emit("fight", {from = "firefights", n = 0, began = began})
    if nerves then nerves.ended(now, began) end
  end
  for key, t in pairs(touched) do if now - t.t > 300000 then touched[key] = nil end end   -- handles get reused
end

-- A mission of the game begins or ends: everybody gets the game's values back, and what is set on you and on the world as well; after it the
-- profile counts again. Looked at once a second.
local nextStory = 0
local function mission(now)
  nextStory = now + 1000
  local is = cfg.missions and cfg.profile ~= 1 and vh.has("mission") and vh.mission() == true
  if is == story then return end
  if is then
    if nerves then nerves.stop() end              -- nobody stays with raised hands or in hiding for a mission
    giveBack()
  end
  story = is
  world()
  if is and inFight then inFight = false vh.emit("fight", {from = "firefights", n = 0, began = began}) end
  vh.log("firefights: " .. (is and "a mission of the game: fights as the game made them" or "the mission is over: the profile counts again"))
end
vh.on_frame(function()
  local now = vh.ticks()
  if now >= nextStory then mission(now) end
  if not on() then return end
  local ped = me()
  if not ped then lastHealth = nil; return end
  -- whether you are dead is asked when it matters: for the counting of health, and before the look around every 1.5 s. A shot needs no such question
  local due = now >= nextScan
  if (cfg.count or due) and n("ENTITY::IS_ENTITY_DEAD", ped) then lastHealth = nil; return end
  if cfg.count then                               -- the older way: what you lose in a fight is counted again
    local health = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0
    local f = TAKEN[cfg.taken][2]
    if lastHealth and health < lastHealth and f ~= 1.0 and now - fightAt < 6000 then
      local loss = lastHealth - health
      if f > 1 then health = math.max(0, health - math.floor(loss * (f - 1) + 0.5))
      else health = health + math.floor(loss * (1 - f) + 0.5) end
      n("ENTITY::SET_ENTITY_HEALTH", ped, health, nil, false, false)
    end
    lastHealth = health
  else lastHealth = nil end
  if n("PED::IS_PED_SHOOTING", ped) == true then shotAt = now end
  if due then nextScan = now + 1500; scan(now) end
end)
vh.on("player_spawned", function() lastHealth = nil; meleeSet, loseSet, typeSet = false, false, {}; vh.after(1500, function() if on() or trained ~= 1.0 then world() end end) end)
vh.on("player_died", function() giveBack() end)   -- the fight is over, and they are still there: as the game made them
vh.on("save_loaded", function() touched = {} end) -- another world: the people we changed are not in it, and their numbers may belong to others now
local function over()                             -- by its name, so that the test can end the mod in the middle
  giveBack()
  local was = cfg.profile
  cfg.profile, trained = 1, 1.0
  meleeSet = true                                 -- the value counts for everybody: it may still stand from before a load
  world()
  cfg.profile = was
end
vh.on_stop(function() over() end)
vh.after(1000, function() if on() then world() end end)

-- ---------------------------------------------------------------------------------------------------- page
local build
local function names(t) local r = {}; for i, e in ipairs(t) do r[i] = e[1] end; return r end
local function at(list, i) return list[i] and i or 1 end
local function custom(k, v)
  cfg[k], cfg.profile = v, 5
  save()
  giveBack()                                      -- the people in the fight get the new values at the next look
  world()
  build()
end
build = function()
  page:clear()
  page:section("Now")
  page:status("Fight", function() return story and "a mission: as the game made it" or not on() and "the profile is Off" or inFight and "on" or "none" end)
  page:status("People tuned", function() return tuned .. " in " .. fights .. " fights" end)
  page:status("Aim the game had given them", function() return accLow and (accLow .. " to " .. accHigh) or "not seen yet" end)
  page:section("Profile")
  page:choice("Profile", PROFILES, cfg.profile, function(i) setProfile(i); build() end)
  page:help("Film: they miss a lot and fall fast, you take three quarters. Street: a fair aim, the rest as the game has it. Serious: they aim well and you take half as much again. Changing a row below makes it Custom; Off gives everything back.")
  page:status("What it changes", function() return CHANGES[cfg.profile] end)
  if nerves then
    page:section("Nerves")
    page:toggle("Opponents have nerves", cfg.nerves, function(v) cfg.nerves = v; save(); if not v then nerves.off("nerves") end end)
    page:help("In testing. The wounded may run, the last of several may give up, one may call for help. Gangs, guards and passers-by differ, the police never give up. Afterwards you can bandage them, ask them out or let them go. Story people are left alone.")
    page:status("So far", nerves.word)
    local H = nerves.H
    local function piece(k, label, help, there)
      if not there then return end
      page:toggle(label, cfg[k], function(v) cfg[k] = v; save(); if not v then nerves.off(k) end end)
      page:help(help)
    end
    page:section("How they behave")
    piece("nerve", "Each has a nerve of their own", "In testing. It depends on who they are and what they carry. Hits, a friend who falls, being alone or your gun on them wear it down. Then they fall back, hide, run or give up. One in ten does not scare easily.", H.mind)
    if H.mind then page:status("Nerves so far", H.mind.word) end
    piece("together", "They work together", "In testing. One shouts and friends nearby come. One keeps you busy while another goes round you. One helps a wounded friend, one runs to a parked car.", H.mind)
    if H.mind then page:status("Together so far", H.mind.groupWord) end
    piece("wounds", "The wounded show it", "In testing. A hit in the leg makes them limp, one in the arm spoils their aim. The badly wounded sit down, call out or beg, and are out of the fight.", H.wounds)
    if H.wounds then page:status("Wounded so far", H.wounds.word) end
    page:section("The street, and afterwards")
    piece("street", "The street reacts", "In testing. Some people duck, run to a door, film from far off or call the police: you can stop the call. Cars drive away from it.", H.street)
    piece("quiet", "Quiet afterwards", "In testing. For half a minute after shots there are fewer people and cars.", H.street)
    if H.street then page:status("The street so far", H.street.word) end
    piece("hold", "Hand them over", "In testing. Who gave up can wait for the police, the wounded can get an ambulance. City services and Hospital send them; without these you let people go or bandage them.", H.after)
    piece("after", "What is known afterwards", "In testing. The other mods hear how it ended: who began, how many are down, who gave up. With somebody dead the place can be closed off. Shooting somebody who gave up is murder when somebody sees it.", H.after)
    if H.after then page:status("Afterwards so far", H.after.word) end
  end
  page:section("Them")
  page:choice("Their aim", names(ACC), at(ACC, cfg.acc), function(i) custom("acc", i) end)
  page:help("A number: 0 never hits, 100 always, and the game's own number comes back afterwards. A profile is how the game's own missions set the aim of enemies (in testing); it stays with that person. What the game had given the people in your fights is shown above and written to the log.")
  page:choice("How fast they fire", names(RATE), at(RATE, cfg.rate), function(i) custom("rate", i) end)
  page:help("In per cent of the usual rate; the game's own missions use 100, 150 and 1000.")
  page:choice("How much they take", names(TOUGH), cfg.tough, function(i) custom("tough", i) end)
  page:choice("Fists and blades of others", names(MELEE), cfg.melee, function(i) custom("melee", i) end)
  page:section("You")
  page:choice("Damage you take in a fight", names(TAKEN), cfg.taken, function(i) custom("taken", i) end)
  page:help("What the weapons of the people in a fight with you do to you. Hardcore's own row counts on top: use one of the two.")
  page:toggle("Count it in this part instead", cfg.count, function(v) cfg.count = v; save(); giveBack(); build() end)
  page:help("Off: the game is told how hard each of them hits you. On: the health you lose in a fight is counted again afterwards, which can't save you from a shot that kills.")
  page:toggle("Say when a fight starts", cfg.tell, function(v) cfg.tell = v; save() end)
  page:section("In testing")
  page:toggle("Pause in missions of the game", cfg.missions, function(v) cfg.missions = v; save(); nextStory = 0 end)
  page:help("On: in a mission of the game the people, what is set on you and losing the police are as the game made them, and the profile counts again afterwards. People of the story are never changed.")
  page:choice("Your bullets do", names(DEALT), at(DEALT, cfg.bullet), function(i) custom("bullet", i) end)
  page:choice("Your fists and blades do", names(DEALT), at(DEALT, cfg.hand), function(i) custom("hand", i) end)
  page:help("For everybody you hit, while a profile is on. The log says what the game's table held before and after.")
  page:choice("Falls hurt you", names(HURT), at(HURT, cfg.fall), function(i) custom("fall", i) end)
  page:choice("Crashes hurt you", names(HURT), at(HURT, cfg.crash), function(i) custom("crash", i) end)
  page:choice("Explosions hurt you", names(HURT), at(HURT, cfg.blast), function(i) custom("blast", i) end)
  page:help("What a kind of damage does to you. The game's own missions switch falls off this way. Try them with a save you can lose, and tell us what you see.")
  page:choice("Their aim at you", names(AIMED), at(AIMED, cfg.atyou), function(i) custom("atyou", i) end)
  page:help("A factor on how well the people in the fight hit you, on top of their aim. The game's own missions use 0.05 to 1.")
  page:toggle("Defence in place of more health", cfg.defence, function(v) custom("defence", v) end)
  page:help("'How much they take' then uses the game's own defence value of a person in place of more health. Tell us whether Tough makes them tougher.")
  page:choice("Losing the police", names(LOSE), at(LOSE, cfg.lose), function(i) custom("lose", i) end)
  page:help("A number from 0 to 1 that the game keeps for you; its own missions use 0.55 to 0.85. Which way it works is not known yet: tell us what 0.2 and 0.8 do.")
end
build()
vh.on("rules", function(_, v)                    -- Hardcore's rule book: one step for all parts
  local step = type(v) == "table" and math.tointeger(v.step)
  if not step or step < 1 or step > 4 or type(v.parts) == "table" and v.parts.firefights == false then return end
  cfg.rate = 1
  setProfile(math.min(4, step + 1))
  if step == 4 then custom("rate", 3) else build() end      -- Serious, and they fire faster
  vh.log("firefights: rule book, step " .. step .. ": " .. PROFILES[cfg.profile])
end)
local bodyAt = 0
vh.on("body", function(_, v)
  bodyAt = vh.ticks()
  local f = type(v) == "table" and tonumber(v.fists) or 1.0
  f = math.max(1.0, math.min(1.3, f))
  if f ~= trained then trained = f; world() end
end)
if vh.every then vh.every(5000, function() if trained ~= 1.0 and vh.ticks() - bodyAt > 15000 then trained = 1.0; world() end end) end      -- Needs is off
