-- Hits and falls: people around you react to where they are hit, stagger, trip, go down and get up again. The way is always the same: a
-- movement of the game, then the game lets go of the body, then a movement on the ground, then the game stands them up by itself. No pushes
-- while they stand, no hidden health, nobody is brought back to life. What belongs to what stands in moves.lua, how it runs in react.lua.
-- Never you, Jason or Lucia, people of the story, your bodyguards, somebody another mod has, nobody in a vehicle, and nothing in a mission.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

local ID = "hit-reactions"
local M = load(vh.read_file("moves.lua"), "=moves")()
local LOOK, STEP = 200, 100                   -- ms between two looks at the people, and between two steps of what runs
local OLD = not (vh.has("go_limp") and vh.has("anim_play"))

local cfg
local R
local watched = {}                            -- tostring(ped) -> {p, hp, max, car, seen, hits, air, story, storyAt}
local last = "nothing yet"
local cost = {ms = 0, natives = 0, looks = 0, worst = 0}

local function n(name, ...) return vh.native(name, ...) end
local function yes(name, ...) return n(name, ...) == true end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(p) return n("ENTITY::GET_ENTITY_COORDS", p, true) end
local function there(p) return p ~= nil and yes("ENTITY::DOES_ENTITY_EXIST", p) end
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

-- ---------------------------------------------------------------- whose somebody is just now (person_held: all mods that take people say so)
local theirs, ours = {}, {}
vh.on("person_held", function(_, v)
  if type(v) == "table" and v.from ~= ID and type(v.who) == "string" then theirs[v.who] = v.on == true and vh.ticks() or nil end
end)
local function taken(p)
  local at = theirs[tostring(p)]
  return at ~= nil and vh.ticks() - at < 60000
end
local function claim(p, on)
  local key = tostring(p)
  if on then ours[key] = vh.ticks() elseif not ours[key] then return end
  if not on then ours[key] = nil end
  vh.emit("person_held", {who = key, from = ID, on = on})
end

-- ---------------------------------------------------------------- what the steps may do in the game
local dicts = {}                              -- name -> {key, at = last used, no = the game does not have it}
local function dictionary(name)
  local d = dicts[name]
  if not d then
    d = {key = vh.joaat(name)}
    d.no = not yes("STREAMING::DOES_ANIM_DICT_EXIST", d.key)
    if d.no then vh.log("hits|no such folder|" .. name) else n("STREAMING::REQUEST_ANIM_DICT", d.key) end
    dicts[name] = d
  end
  d.at = vh.ticks()
  return d
end
local function tidy(now, all)                 -- what nobody has used for a minute goes; the ones of M.ready stay
  local keep = {}
  if not all then for _, name in ipairs(M.ready) do keep[name] = true end end
  for name, d in pairs(dicts) do
    if not keep[name] and (all or now - d.at > 60000) then
      if not d.no then n("STREAMING::REMOVE_ANIM_DICT", d.key) end
      dicts[name] = nil
    end
  end
end

local ZERO = {x = 0.0, y = 0.0, z = 0.0}
local G = {there = there}
function G.dead(p) return yes("ENTITY::IS_ENTITY_DEAD", p) end
function G.leave(p)
  return taken(p) and "another mod has them" or yes("PED::IS_PED_IN_ANY_VEHICLE", p, false, false, false) and "in a vehicle"
    or (yes("PED::GET_PED_IS_BEING_GRAPPLED", p) or yes("PED::GET_PED_IS_GRAPPLING", p) or yes("PED::IS_PED_BEING_STEALTH_KILLED", p)) and "in a hold"
    or yes("ENTITY::IS_ENTITY_ATTACHED", p) and "carried" or yes("PED::IS_PED_SWIMMING", p) and "swimming" or yes("TASK::IS_PED_CUFFED", p) and "under arrest" or nil
end
function G.limp(p) return yes("PED::IS_PED_RAGDOLL", p) end
function G.rising(p) return yes("TASK::IS_PED_GETTING_UP", p) end
function G.standing(p)                        -- limp or not says little: the head has to be well over the pelvis
  local head, hip = n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_head"), ZERO), n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_pelvis"), ZERO)
  return not head or not hip or head.z - hip.z > 0.4
end
function G.flying(p) return yes("PED::IS_PED_FALLING", p) end
function G.stunned(p) return yes("PED::IS_PED_BEING_STUNNED", p, 0) end
function G.still(p) return (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 0.4 end
function G.play(p, dict, clip, loop, ms)
  local d = dictionary(dict)
  if d.no then return false end
  if not yes("STREAMING::HAS_ANIM_DICT_LOADED", d.key) then return "wait" end
  return vh.anim_play(p, dict, clip, loop and math.floor(ms) + 2000 or -1, loop and 1 or 0) == true     -- should this mod end badly, a loop ends by itself
end
function G.stop(p, dict, clip) n("TASK::STOP_ANIM_TASK", p, vh.joaat(dict), vh.joaat(clip), -4.0) end
function G.loose(p, ms, most, kind) return vh.go_limp(p, math.max(1, ms), math.max(1, ms, most), kind or "relax") == true end
function G.lie(p, ms) n("_UNNAMED::_0xC3085EDD7CED87A3", p, ms) end
function G.rise(p) n("_UNNAMED::_0x6D7347397E589D74", p) end
function G.pace(p, how) n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, how or 3.0) end
function G.take(p)
  claim(p, true)
  local you = me()
  return {fight = you ~= nil and yes("PED::IS_PED_IN_COMBAT", p, you)}
end
function G.give(p, was)                       -- the game gives them something to do by itself; only a fight would be forgotten
  claim(p, false)
  local you = me()
  if was and was.fight and you and not yes("PED::IS_PED_IN_COMBAT", p, you) then n("TASK::TASK_COMBAT_PED", p, you, 0, 0, 0, 0) end
end

-- ---------------------------------------------------------------- the settings
local MOODS = {soft = 0.7, clear = 1.0, strong = 1.4}
local SWITCH = {flinch = "flinch", hold = "hold", arm = "arm", stagger = "stagger", daze = "head", head = "head", knees = "knees", trip = "trip", leg = "leg", belly = "belly",
  air = "fall", fall = "fall", car = "car", blast = "blast", startle = "blast", fire = "fire", stun = "stun"}
local LABEL = {flinch = "Flinch", hold = "Hold the wound", stagger = "Stagger", knees = "Weak knees", trip = "Trip while running", leg = "Hit in the leg", arm = "Hit in the arm",
  belly = "Hit in the belly", head = "Hit in the head", fall = "Falls from a height", car = "Hit by a vehicle", blast = "Explosions", fire = "Fire", stun = "Stun gun"}
local chosen = {long = 100, often = 100, most = 6, mood = 1.0, ground = true}
function chosen.on(name) return cfg[SWITCH[name]] ~= false end
local function settings()
  chosen.long, chosen.often, chosen.most, chosen.mood, chosen.ground = cfg.long, cfg.often, cfg.most, MOODS[cfg.mood] or 1.0, cfg.ground
  return chosen
end
R = load(vh.read_file("react.lua"), "=react")()(M, G, settings, math.random)

-- ---------------------------------------------------------------- who may be touched at all
local oneShot, oneShotAt = false, -1e9        -- with "One shot is enough" everybody dies at once: nothing to do here
local function keepOut(now)
  if OLD then return "this menu is too old for it" end
  if vh.mission() ~= false then return "not in a mission" end
  if now - oneShotAt > 2000 then
    oneShotAt, oneShot = now, false
    if vh.has("row_state") then
      for _, tab in ipairs({"Weapons", "Weapons & Loadouts"}) do
        local ok, on = vh.row_state(tab, "One shot is enough")
        if ok then oneShot = on == true break end
      end
    end
  end
  return oneShot and "One shot is enough is on" or nil
end
local function notThem(w, now)                -- why this one is left alone, or nil
  if now - (w.storyAt or -1e9) > 5000 then w.storyAt, w.story = now, vh.story_person(w.p) == true end
  return w.story and "of the story, or of a mod" or not yes("PED::IS_PED_HUMAN", w.p) and "an animal" or not yes("ENTITY::GET_ENTITY_CAN_BE_DAMAGED", w.p) and "cannot be hurt" or G.leave(w.p)
end

-- ---------------------------------------------------------------- what hit them, where and from which side
local ZONES = {}
for bone, z in pairs(M.zones) do ZONES[vh.joaat(bone) & 0xFFFFFFFF] = z end
local function gait(p)
  if yes("TASK::IS_PED_RUNNING", p) or yes("TASK::IS_PED_SPRINTING", p) then return "run" end
  return (n("ENTITY::GET_ENTITY_SPEED", p) or 0) > 0.6 and "walk" or "idle"
end
local function side(p, source)                -- from where, seen by them
  local f, at = n("ENTITY::GET_ENTITY_FORWARD_VECTOR", p), pos(p)
  if not (source and f and at) then return "front" end
  local x, y = source.x - at.x, source.y - at.y
  local along, across = x * f.x + y * f.y, x * f.y - y * f.x            -- across > 0: from their right
  if math.abs(along) >= math.abs(across) then return along >= 0 and "front" or "back" end
  return across > 0 and "right" or "left"
end
local function describe(w, cause, share, left)
  local you = me()
  local z = cause == "shot" and vh.hit_bone(w.p) or nil
  z = z and ZONES[z & 0xFFFFFFFF] or nil
  local from = cause == "blast" and side(w.p, w.boom) or side(w.p, you and yes("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", w.p, you, true, true) and pos(you) or nil)
  local which = z and z[2] or (from == "left" or from == "right") and from or math.random() < 0.5 and "left" or "right"
  local zone = z and z[1] or cause ~= "shot" and "chest" or nil
  return {cause = cause, zone = zone, side = which, from = from, gait = gait(w.p), share = share, left = left, row = #w.hits}
end

local function tell(name, why, h)
  last = name and LABEL[SWITCH[name]] or tostring(why)
  vh.log(string.format("hits|%s|%s|%s %s from %s|%s|took %.0f %%, left %.0f %%, %d in a row", name or "none: " .. tostring(why), h.cause, h.zone or "?", h.side, h.from, h.gait, h.share * 100, h.left * 100, h.row))
end

local function check(p, now, boom)
  local key = tostring(p)
  local w = watched[key]
  local hp = n("ENTITY::GET_ENTITY_HEALTH", p) or 0
  if not w then                               -- the first look is the measure; from here on something can be missing
    w = {p = p, hp = hp, max = math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1), car = yes("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE", p), hits = {}}
    watched[key] = w
  end
  w.seen = now
  if yes("PED::IS_PED_FALLING", p) then w.air = now end
  local lost = w.hp - hp
  w.hp = hp
  if hp <= 0 then return end
  local cause
  if G.stunned(p) then cause = "stun"
  elseif lost > 0 and yes("FIRE::IS_ENTITY_ON_FIRE", p) then cause = "fire"
  elseif boom and far(boom, pos(p)) < 12 then cause, w.boom = "blast", boom
  elseif lost > 0 then
    local car = yes("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE", p)       -- it stays true: only the change counts, or a body that flies
    if car and (not w.car or G.limp(p) and not G.still(p) and not vh.hit_bone(p)) then cause = "car"
    elseif w.air and now - w.air < 700 then cause = "fall"
    else cause = "shot" end
    w.car = car
  elseif w.air == now and (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", p, false) or 0) > 4 then cause = "air" end
  if not cause then return end
  if lost > 0 then
    w.hits[#w.hits + 1] = now
    while w.hits[1] and now - w.hits[1] > 2500 do table.remove(w.hits, 1) end
  end
  local a = R.running[key]
  if a and a.name == cause then return end    -- it burns, falls or is stunned still
  local why = notThem(w, now)
  local h = describe(w, cause, math.max(0, lost) / w.max, hp / w.max)
  local name
  if not why then name, why = R.hit(p, h, now) end
  if name or lost > 0 then tell(name, why, h) end
end

-- ---------------------------------------------------------------- the rounds
local boomAt = -1e9
local function look(now)
  local you = me()
  if not you or G.dead(you) then return end
  local at, boom = pos(you), nil
  if now - boomAt > 1500 then                 -- somewhere near: where exactly the game does not say, so each person asks for themselves
    if yes("FIRE::IS_EXPLOSION_IN_SPHERE", -1, at, cfg.reach + 12.0) then boomAt, boom = now, true end
  end
  local done, list = {}, {}
  local function add(p)
    if p and not done[tostring(p)] and #list < 24 then done[tostring(p)] = true list[#list + 1] = p end
  end
  local aimed = vh.aimed_entity(600)          -- first the one you aim at, however far
  if aimed and yes("ENTITY::IS_ENTITY_A_PED", aimed) and not yes("PED::IS_PED_A_PLAYER", aimed) and there(aimed) then add(aimed) end
  for _, p in ipairs(vh.nearby_people(cfg.reach, 24) or {}) do add(p) end
  for _, p in ipairs(list) do
    local mine = nil
    if boom then
      local q = pos(p)
      if yes("FIRE::IS_EXPLOSION_IN_SPHERE", -1, q, 12.0) then mine = q end
    end
    check(p, now, mine)
  end
  for key, w in pairs(watched) do if now - w.seen > 5000 then watched[key] = nil end end
end

local out = false                             -- why nothing is done now
local nextLook, nextTidy, nextCost = 0, 0, 0
vh.every(STEP, function()
  local now = vh.ticks()
  local why = keepOut(now)
  if why then
    if not out then R.all_back(true) watched = {} end
    out = why
    return
  end
  out = false
  local t0, n0 = vh.clock()
  R.look(now)
  if now >= nextLook then nextLook = now + LOOK look(now) end
  for key, at in pairs(ours) do if now - at > 20000 then ours[key] = now vh.emit("person_held", {who = key, from = ID, on = true}) end end
  for key, at in pairs(theirs) do if now - at >= 60000 then theirs[key] = nil end end
  if now >= nextTidy then nextTidy = now + 10000 tidy(now) for _, name in ipairs(M.ready) do dictionary(name) end end
  local t1, n1 = vh.clock()
  cost.looks, cost.ms, cost.natives, cost.worst = cost.looks + 1, cost.ms + (t1 - t0), cost.natives + (n1 - n0), math.max(cost.worst, t1 - t0)
  if now >= nextCost then
    if nextCost > 0 then vh.log(string.format("hits|cost|%.2f ms a round, worst %.2f ms, %.0f natives|%d done, %d would not fall", cost.ms / cost.looks, cost.worst, cost.natives / cost.looks, R.done, R.refused)) end
    nextCost = now + 60000
    cost.ms, cost.natives, cost.looks, cost.worst = 0, 0, 0, 0
  end
end)

local function forget()                       -- another save or another life: the old numbers mean nobody any more, so nobody is touched
  R.all_back(false)
  watched, theirs, ours = {}, {}, {}
end
vh.on("save_loaded", forget)
vh.on("player_spawned", forget)
vh.on("player_died", function() R.all_back(true) end)      -- the people are the same still: nobody keeps a slow walk or the lock on getting up
vh.on_stop(function() R.all_back(true) tidy(0, true) end)

-- ---------------------------------------------------------------- the page
local TRY = {}
for i, name in ipairs({"flinch", "hold", "stagger", "knees", "trip", "leg", "arm", "belly", "head", "fall", "stun"}) do TRY[i] = {name, LABEL[name]} end
local page = vh.page(vh.mod.name)
if OLD then page:info("This menu is too old for this mod. It needs a newer VINCO.") end
page:status("Right now", function()
  if out then return out end
  return R.n == 0 and "nobody" or R.n == 1 and "one person" or R.n .. " people"
end)
page:status("The last hit", function() return last end)
page:status("What it costs", function() return cost.looks == 0 and "-" or string.format("%.2f ms", cost.ms / cost.looks) end)
cfg = page:settings({
  {id = "mood", label = "How strongly", section = "How they react", options = {{"soft", "held back"}, {"clear", "normal"}, {"strong", "strong"}}, default = "clear", help = "How bad a hit has to be before somebody goes down."},
  {id = "often", label = "How often", min = 10, max = 100, step = 10, default = 80, unit = "%", help = "Falls from a height, cars, explosions, fire and the stun gun always count."},
  {id = "long", label = "How long", min = 50, max = 200, step = 10, default = 100, unit = "%"},
  {id = "most", label = "People at the same time", min = 1, max = 12, step = 1, default = 6},
  {id = "reach", label = "How far around you", min = 20, max = 80, step = 10, default = 40, unit = "m", help = "Who you aim at counts farther away, too."},
  {id = "ground", label = "Movements on the ground", default = true, help = "They hold the wound and crawl. Without it the game stands them up at once."},
  {id = "flinch", label = "Flinch", section = "Each reaction", default = true},
  {id = "hold", label = "Hold the wound", default = true},
  {id = "stagger", label = "Stagger", default = true},
  {id = "knees", label = "Weak knees", default = true, help = "After several hits in a row."},
  {id = "trip", label = "Trip while running", default = true},
  {id = "leg", label = "Hit in the leg", default = true},
  {id = "arm", label = "Hit in the arm", default = true},
  {id = "belly", label = "Hit in the belly", default = true},
  {id = "head", label = "Hit in the head", default = true, help = "Only for those who live through it."},
  {id = "fall", label = "Falls from a height", default = true},
  {id = "car", label = "Hit by a vehicle", default = true},
  {id = "blast", label = "Explosions", default = true},
  {id = "fire", label = "Fire", default = true},
  {id = "stun", label = "Stun gun", default = true},
  {id = "try", label = "Which one to try", section = "Try it", options = TRY, default = "stagger"},
})
page:action("Try it on who you aim at", function()
  local now = vh.ticks()
  local why = keepOut(now)
  local p = vh.aimed_entity(15000)
  if not why and not (p and there(p) and yes("ENTITY::IS_ENTITY_A_PED", p) and not yes("PED::IS_PED_A_PLAYER", p) and not G.dead(p)) then why = "aim at somebody first" end
  why = why or notThem({p = p}, now)
  if not why then
    local zone = ({leg = "leg", trip = "leg", hold = "belly", belly = "belly", arm = "arm", head = "head"})[cfg.try] or "chest"
    local h = {cause = "try", zone = zone, side = "left", from = side(p, pos(me())), gait = gait(p), share = 0, left = 1, row = 1}
    local name
    name, why = R.hit(p, h, now, cfg.try)
    tell(name, why, h)
  end
  if why then vh.notify(why) end
end)
page:info("In testing: which movement belongs to which hit is a first choice and not measured yet.")
