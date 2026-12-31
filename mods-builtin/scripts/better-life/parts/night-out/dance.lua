-- Dancing: you, the people of a mod, and passers-by who join in. The same file lies in every mod that uses it (tests/dances_test.py keeps the
-- copies equal). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing: that one sees these dances has not been proven yet.
-- Which dances there are stands in dances.lua, made out of data/dances.tsv: the one place to change.
--   local D = load(vh.read_file("dance.lua"), "=dance")()(vh, S, load(vh.read_file("dances.lua"), "=dances")(), {
--     on = function() return cfg.join == true end, most = function() return cfg.join_most end, name = function() return 0 to 100 or nil end})
--   D.start(ped, style, strength, done)   somebody of ours or you: the name of the dance that begins, or nil. style "hiphop", strength 1 to 4.
--                                         A strength that does not exist for this body becomes the nearest one; the end is D.still(ped)
--   D.yours()                             the dance you do just now {style, strength, ...}, or nil
--   D.tick(now, dance)                    twice a second: dance = {style, strength} while you dance, else nil. Passers-by join, and fade out later
--   D.drop(why)                           everybody goes on with their own day at once
-- Nobody is made, everybody is lent (S.borrow) and given back (S.give). At most 90 s each, asked once a day.
-- Never: people of the story, a mission or another mod, police, medics, guards, gangs, whoever is busy, sits, lies, runs, fights or stands on the road.
return function(vh, S, LIST, o)
  local D = {}
  local NEAR, LEVEL, AWAY, LONG = 12, 2, 25, 90000
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("dance: " .. string.format(...)) end

  -- ---------------------------------------------------------------- which dance
  function D.pick(style, strength, woman)
    local best
    for _, d in ipairs(LIST) do
      if d.style == style and d.forms:find(woman and "f" or "m", 1, true) and (d.way ~= "anim" or vh.has("anim_play")) then
        local off = math.abs(d.strength - strength)
        if not best or off < math.abs(best.strength - strength) or off == math.abs(best.strength - strength) and d.strength < best.strength then best = d end
      end
    end
    return best
  end
  local function posture(d)                       -- the name stage.lua knows it by; the ones it has keep theirs, so that what it learnt about them holds
    for name, p in pairs(S.poses) do if p[1] == d.name then return name end end
    S.poses[d.name] = {d.name}
    return d.name
  end
  local function woman(ped) return n("PED::IS_PED_MALE", ped) == false end
  function D.folder(d, w) return "ambient@scenarios@" .. d.name:gsub("_", "@") .. (w and "@female_a" or "@male_a") .. "@average@base" end
  local playing                                   -- you, in a movement played by itself: nothing else ends it when the mod stops
  local function play(ped, d, done)               -- the movement itself; needs a build that has anim_play
    local folder = D.folder(d, woman(ped))
    local key, till = vh.joaat(folder), vh.ticks() + 5000
    n("STREAMING::REQUEST_ANIM_DICT", key)
    local function look()
      if not S.alive(ped) then return n("STREAMING::REMOVE_ANIM_DICT", key) end
      if n("STREAMING::HAS_ANIM_DICT_LOADED", key) ~= true then
        if vh.ticks() < till then return vh.after(200, look) end
        n("STREAMING::REMOVE_ANIM_DICT", key)
        return done and done(d.name, false)
      end
      vh["anim_play"](ped, folder, "base", -1, 1)
      if ped == S.me() then playing = true end
      n("STREAMING::REMOVE_ANIM_DICT", key)       -- whoever plays it holds it
      if done then done(d.name, true) end
    end
    look()
  end
  function D.start(ped, style, strength, done)
    if not S.alive(ped) then return nil end
    local d = D.pick(style, strength, woman(ped))
    if not d then return nil end
    if d.way == "anim" then play(ped, d, done) return d.name end
    local name = posture(d)
    if not S.canPose(name) then return nil end    -- it failed three times before
    S.pose(ped, name, done)
    return d.name
  end
  function D.yours()
    local me = S.me()
    if not me or not S.alive(me) or n("PED::IS_PED_USING_ANY_SCENARIO", me, false) ~= true then return nil end
    for _, d in ipairs(LIST) do if d.way == "scenario" and n("PED::IS_PED_USING_SCENARIO_HASH", me, vh.joaat(d.name)) == true then return d end end
  end

  -- ---------------------------------------------------------------- who may be asked
  local WORK = {"police", "cop", "swat", "sheriff", "agent", "ranger", "soldier", "army", "military", "_emt", "medic", "firefighter", "guard", "security", "bouncer"}
  local asked = {}                                -- who was asked -> the day
  function D.whyNot(ped, me, here)                -- nil: they may be asked. Else the reason, for the test and the log
    if not S.alive(ped) then return "dead" end
    if n("PED::IS_PED_HUMAN", ped) ~= true then return "no human" end
    local at = S.pos(ped)
    if S.far(at, here) > NEAR then return "too far" end
    if math.abs(at.z - here.z) > LEVEL then return "on another floor" end
    if asked[tostring(ped)] == S.day() then return "asked today" end
    if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", ped) == true then return "somebody else's" end
    if S.taken(ped) then return "in a scene of another mod" end
    if vh.has("story_person") and vh.story_person(ped) then return "of the story" end
    local kind = string.lower(vh.model_name(vh.model_key(ped) or 0) or "")
    if kind:find("^g_") then return "of a gang" end
    if kind:find("^cs") then return "of the story" end
    if kind:find("^s_") then return "at work" end
    for _, w in ipairs(WORK) do if kind:find(w, 1, true) then return "at work" end end
    if n("PED::IS_PED_ON_FOOT", ped) ~= true or S.car(ped) or n("PED::IS_PED_SWIMMING", ped) == true then return "not on foot" end
    if n("PED::IS_PED_RAGDOLL", ped) == true then return "on the ground" end
    if n("PED::IS_PED_FLEEING", ped) == true then return "runs away" end
    if n("PED::IS_PED_SHOOTING", ped) == true or n("PED::IS_PED_IN_MELEE_COMBAT", ped) == true or n("PED::IS_PED_IN_COMBAT", ped, me) == true then return "fights" end
    if (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 2 then return "in a hurry" end
    if n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true then return "busy" end      -- sits, lies, smokes, telephones, works
    if n("PATHFIND::IS_POINT_ON_ROAD", at, nil) == true then return "on the road" end
    if n("ENTITY::IS_ENTITY_ON_SCREEN", ped) ~= true then return "not in view" end
    return nil
  end
  function D.chance()                             -- how many in a hundred say yes
    local hour, by = S.hour(), 50
    if hour >= 20 or hour < 4 then by = by + 25 end
    if (tonumber(n("MISC::GET_RAIN_LEVEL")) or 0) > 0.2 then by = by - 30 end
    local name = tonumber(o.name and o.name())
    if name and name < 30 then by = by - 20 end
    return by
  end

  -- ---------------------------------------------------------------- those who dance with you
  local crowd, nextAsk, health, style = {}, 0, nil, nil      -- crowd: {ped, state = "look"/"dance"/"cheer", till, hp}
  D.crowd = crowd
  local function out(i, why)
    local q = table.remove(crowd, i)
    if q then S.give(q.ped) log("%s goes on: %s", tostring(q.ped), why) end
  end
  function D.drop(why)
    for i = #crowd, 1, -1 do out(i, why) end
    health = nil
  end
  function D.danger(me)                           -- a borrowed one does not take fright by themselves, so it is looked for here
    if vh.has("mission") and vh.mission() ~= false then return "a mission" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "the police" end
    if S.car(me) then return "you drive" end
    if n("PED::IS_PED_SHOOTING", me) == true or n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true then return "a weapon" end
    local hp = n("ENTITY::GET_ENTITY_HEALTH", me) or 0
    if health and hp < health then return "you are hurt" end
    health = hp
    for _, q in ipairs(crowd) do
      if not S.alive(q.ped) or (n("ENTITY::GET_ENTITY_HEALTH", q.ped) or 0) < q.hp then return "somebody is hurt" end
    end
    if #crowd > 0 then
      for _, p in ipairs(vh.nearby_people(40, 24)) do if n("PED::IS_PED_SHOOTING", p) == true then return "a shot" end end
    end
  end
  local function ask(now, me)
    local here, best, far = S.pos(me), nil, nil
    for _, p in ipairs(vh.nearby_people(NEAR, 24)) do
      local d = S.far(S.pos(p), here)
      if (not far or d < far) and not D.whyNot(p, me, here) then best, far = p, d end
    end
    if not best then return end
    asked[tostring(best)] = S.day()
    if not S.borrow(best, nil, LONG + 15000) then return end      -- they stop and look at you; ours to end, the time is only the last net
    crowd[#crowd + 1] = {ped = best, state = "look", till = now + math.random(1500, 2500), hp = n("ENTITY::GET_ENTITY_HEALTH", best) or 0}
  end
  function D.tick(now, dance)
    local me = S.me()
    if #crowd == 0 and not (dance and o.on()) then health = nil return end
    if not me or not S.alive(me) then return D.drop("you are down") end
    if not o.on() then return D.drop("switched off") end
    local why = D.danger(me)
    if why then return D.drop(why) end
    if dance then style = dance end
    local here = S.pos(me)
    for i = #crowd, 1, -1 do
      local q = crowd[i]
      if S.far(S.pos(q.ped), here) > AWAY then out(i, "too far")
      elseif S.car(q.ped) or n("PED::IS_PED_RAGDOLL", q.ped) == true then out(i, "something came between")
      elseif q.state == "look" and now >= q.till then
        if not dance then out(i, "you stopped")
        elseif math.random(100) <= D.chance() and D.start(q.ped, style.style, math.max(1, math.min(4, style.strength + math.random(-1, 1)))) then q.state, q.till = "dance", now + LONG
        elseif math.random(3) == 1 and S.canPose("cheer") then q.state, q.till = "cheer", now + 4000 S.pose(q.ped, "cheer")
        else out(i, "no, thanks") end
      elseif q.state == "dance" and not dance and not q.fades then q.fades, q.till = true, math.min(q.till, now + math.random(3000, 10000))
      elseif q.state ~= "look" and now >= q.till then out(i, "enough") end
    end
    local most = math.max(2, math.min(8, tonumber(o.most()) or 4))
    if dance and #crowd < most and now >= nextAsk and n("WEAPON::IS_PED_ARMED", me, 7) ~= true then
      nextAsk = now + math.random(400, 2500)
      ask(now, me)
    end
  end
  vh.on("player_spawned", function() for i = #crowd, 1, -1 do crowd[i] = nil end asked, health = {}, nil end)      -- stage.lua gives back whom the game still knows
  function D.still(ped)                           -- you or one of yours stop
    if ped == S.me() then playing = nil end
    S.still(ped)
  end
  vh.on_stop(function() D.drop("the mod stops") if playing and S.alive(S.me()) then D.still(S.me()) end end)
  return D
end
