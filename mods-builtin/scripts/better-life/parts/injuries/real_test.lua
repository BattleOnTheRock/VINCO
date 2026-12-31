-- Injuries in the real game (questions 813 to 815 and 817): lying with somebody on their knees beside you, the bones the game names, what you
-- wear, and a passer-by with your wound. Your health is as before afterwards.
return function(T)
  local function file(name) return vh.read_file("better-life/parts/injuries/" .. name) or vh.read_file("parts/injuries/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local PISTOL = 0x5875B5DC

  K.real("for real: you lie and somebody kneels", function(me)
    local S = T.need("S")
    local p, h = K.pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
    local at = K.spot(3) local who = at and K.person("s_m_x_ca_policeambient_00", at)
    if not who then return T.skip("somebody beside you", "nobody could be placed") end
    T.later(function() S.still(K.me()) end)
    local lies, knees
    S.pose(me, "lie", function(name, ok) lies = {name = name, ok = ok} end)
    T.till(16000, function() return lies ~= nil end) T.till(9000, function() return (K.height(me) or 9) < 0.6 end)      -- "it runs" is said while you still stand
    T.game("you lie on your back", lies ~= nil and lies.ok == true and (K.height(me) or 9) < 0.6, (lies and tostring(lies.name) or "no answer") .. ", head " .. K.m(K.height(me)))
    p = K.pos(me)                                 -- beside the middle of your body, as wounded.lua puts them
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", who, {x = p.x + math.cos(h) * 0.8, y = p.y + math.sin(h) * 0.8, z = K.pos(who).z}, false, false, false, 0.0) K.face(who, me)
    S.pose(who, "inspect", function(name, ok) knees = {name = name, ok = ok} end)
    T.till(12000, function() return knees ~= nil end) T.till(9000, function() return (K.height(who) or 9) < 1.25 end) T.wait(1000)
    T.game("they kneel beside you", knees ~= nil and knees.ok == true and (K.height(who) or 9) < 1.25, (knees and tostring(knees.name) or "no answer") .. ", head " .. K.m(K.height(who)))
    local from = K.pos(who)
    local both = K.watch(14000, function() return (K.height(me) or 9) < 0.6 and (K.height(who) or 9) < 1.25 end)
    K.shot(me, "lie-and-kneel") K.shot(who, "kneel-close")
    T.game("both hold for 14 s", both > 0.9, string.format("%d %%", math.floor(both * 100)))
    T.game("nobody is pushed away", K.far(K.pos(who), from) < 0.4, K.m(K.far(K.pos(who), from)))
    S.still(me) T.game("you get up", T.till(8000, function() return (K.height(me) or 0) > 1.3 end) == true, K.m(K.height(me)))
    T.look("how it looks together", "pictures lie-and-kneel, kneel-close: hands on you, nothing inside you?")
  end)

  local AIM = {{"skel_l_hand", "hand", "left"}, {"skel_r_hand", "hand", "right"}, {"skel_l_forearm", "forearm", "left"}, {"skel_r_thigh", "thigh", "right"}, {"skel_l_calf", "calf", "left"}, {"skel_r_calf", "calf", "right"}, {"skel_l_foot", "foot", "left"}, {"skel_r_foot", "foot", "right"}}
  K.real("for real: where a shot hits you", function(me)
    local harm, cfg = T.need("harm"), T.need("cfg")
    T.keep(cfg) cfg.measure = true                -- it is written down and leaves no wound
    local ok, god = vh.row_state("Vitals", "God mode")
    local h, max = n("ENTITY::GET_ENTITY_HEALTH", me), n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false)
    if ok and god then vh.row("Vitals", "God mode", false) T.wait(400) end
    T.later(function() n("ENTITY::SET_ENTITY_HEALTH", me, h, nil, false, false) if ok and god then vh.row("Vitals", "God mode", true) end end)
    n("ENTITY::SET_ENTITY_INVINCIBLE", me, false) n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED", me, true)
    local hit, right, named, fine = 0, 0, 0, 0
    for _, a in ipairs(AIM) do
      local said
      for try = 1, 3 do                           -- from the front, from the side, from the other side
        n("ENTITY::SET_ENTITY_HEALTH", me, max, nil, false, false) T.wait(500)
        local b, f = K.bone(me, a[1]), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", me)
        if b and type(f) == "table" then
          local dx, dy = f.x, f.y if try > 1 then local s = try == 2 and (a[3] == "left" and -1 or 1) or (a[3] == "left" and 1 or -1) dx, dy = f.y * s, -f.x * s end
          local before = n("ENTITY::GET_ENTITY_HEALTH", me)
          n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", {x = b.x + dx * 0.9, y = b.y + dy * 0.9, z = b.z + 0.02}, {x = b.x - dx * 0.4, y = b.y - dy * 0.4, z = b.z - 0.01}, 8, true, PISTOL, nil, true, 400.0, false)
          T.wait(450)
          if n("ENTITY::GET_ENTITY_HEALTH", me) < before then said = vh.hit_bone(me) break end
        end
      end
      local zone, side = harm.of(said)
      T.value("aimed at " .. a[1], said and string.format("0x%08X: %s %s", said & 0xFFFFFFFF, tostring(side), tostring(zone or "unknown")) or "no hit in three shots")
      if said then hit = hit + 1 if zone then named = named + 1 end if zone == a[2] and side == a[3] then right = right + 1 end if zone == a[2] and (zone == "hand" or zone == "calf" or zone == "foot") then fine = fine + 1 end end
      if not K.alive(me) then break end
    end
    T.shot("shots-at-limbs")
    T.game("shots reach you", hit >= 5, hit .. " of " .. #AIM) if hit == 0 then return end
    T.game("every bone the game names is known to us", named == hit, named .. " of " .. hit)
    -- 2026-12-30: for shots nobody fired the game names skel_root eight times out of eight, whatever they were aimed at
    if right * 2 < hit then T.look("where the shots hit", fine .. " named hand, lower leg or foot, " .. right .. " the one aimed at, of " .. hit) end
  end, function() local harm = T.need("harm") for _, a in ipairs(AIM) do local z, s = harm.of(vh.joaat(a[1])) T.ok(a[1] .. " is known", z == a[2] and s == a[3], tostring(z)) end end)

  K.real("for real: a dressed leg, sprint and aim", function(me)
    T.later(function() T.press("Heal everything") end)
    local function hold(ms, set, fn) local to = vh.ticks() + ms while vh.ticks() < to do for name, v in pairs(set) do n("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat(name), v) end if fn then fn() end T.wait(0) end end
    local function run()                          -- the fastest of three seconds
      local best = 0
      hold(4000, {INPUT_MOVE_UD = -1.0, INPUT_SPRINT = 1.0}, function() best = math.max(best, n("ENTITY::GET_ENTITY_SPEED", me) or 0) end)
      T.wait(1200)
      return best
    end
    T.press("Heal everything") T.wait(500)
    local well = run()
    T.need("wound")("shot", nil, 0.12, {zone = "thigh", side = "left", cause = "pistol"}) T.wait(800)
    local wounds = T.need("wounds")            -- healing makes a new list
    local w = wounds[#wounds] if not w then return T.fail("a wound of the leg", "none came") end
    local open = run()
    w.bleed, w.bandaged = 0, true T.wait(1000)
    local dressed = run()
    T.value("metres a second", string.format("well %.1f, open wound %.1f, dressed %.1f", well, open, dressed))
    if well < 4 then return T.skip("sprint with a dressed leg", "the held keys do not make you sprint here") end
    T.game("an open wound slows you", open < well * 0.75) T.game("dressed you run again", dressed > well * 0.65 and dressed > open)
    vh.give_weapon(me, PISTOL) T.wait(1500)
    local turned, last, aimed = 0, nil, false
    hold(5000, {INPUT_AIM = 1.0}, function()
      if n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) ~= true then return end
      local r = n("CAM::GET_GAMEPLAY_CAM_ROT", 2) if not r then return end
      if aimed and last then local d = math.abs(r.z - last.z) if d > math.pi then d = 2 * math.pi - d end turned = math.max(turned, d, math.abs(r.x - last.x)) end
      aimed, last = true, {x = r.x, z = r.z}
    end)
    T.shot("aim-with-a-dressed-leg")
    if not aimed then return T.look("the aim", "the held button does not make you aim here") end
    T.game("the aim does not jump", turned < 0.05, string.format("%.3f at most from one frame to the next", turned))
  end)

  K.real("for real: what you wear", function(me)
    local harm, slots, had = T.need("harm"), {}, {}
    local function read() T.need("harm").wearsAt = 0 harm.wears(me, vh.ticks()) return harm.vest end
    for slot = 0, 5 do
      local ok, top = pcall(n, "PED::VI_GET_PED_VITAL_MAX", me, slot) local v = ok and n("PED::VI_GET_PED_VITAL", me, slot)
      slots[#slots + 1] = string.format("%d: %s of %s", slot, tostring(v), tostring(top)) if ok and type(v) == "number" and type(top) == "number" and top > 0 and top < 100000 then had[slot] = {v = v, top = top} end
    end
    T.value("the six slots", table.concat(slots, ", "))
    T.game("they can be read", harm.noVest ~= true, tostring(harm.noVest))
    local count, sum, most = 0, 0, 0 for _, x in pairs(had) do count = count + 1 sum, most = sum + math.max(0, x.v), most + x.top end
    local now = read() T.value("what the mod takes it for", string.format("%.2f", now or -1))
    T.near("as the slots say", now or -1, most > 0 and math.min(1, sum / most) or 0, 0.02)
    if count == 0 then return T.look("what you wear", "no slot has room for armour: put a vest on and ask again") end
    T.later(function() for slot, x in pairs(had) do n("PED::VI_SET_PED_VITAL", me, x.v + 0.0, slot) end end)
    for slot, x in pairs(had) do n("PED::VI_SET_PED_VITAL", me, 0.0, slot) end T.wait(400) local none = read()
    for slot, x in pairs(had) do n("PED::VI_SET_PED_VITAL", me, x.top + 0.0, slot) end T.wait(400) local full = read()
    T.game("empty and full are told apart", none ~= nil and full ~= nil and none < 0.05 and full > 0.9, string.format("empty %.2f, full %.2f", none or -1, full or -1))
  end)

  local function noStars(me, ms)                  -- the question before may have left some, and officers who give new ones: taken away until none came for three seconds
    local quiet, to = vh.ticks(), vh.ticks() + ms
    repeat
      if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) quiet = vh.ticks() end
      T.wait(200)
    until vh.ticks() - quiet >= 3000 or vh.ticks() >= to
    local ok = vh.ticks() - quiet >= 3000
    if not ok then T.value("stars", "they came back for " .. ms // 1000 .. " s") end
    return ok
  end

  K.real("for real: a passer-by and your blood", function(me)
    local PA, aided, S = T.need("aided").passer, T.need("aided"), T.need("S")
    if not PA then return T.skip("a passer-by", "passer.lua is not there") end
    noStars(me, 15000)
    local at = K.spot(8) local ours = at and K.person(nil, at)
    if not ours then return T.skip("a passer-by", "nobody could be placed") end
    local ours_ = tostring(ours)
    local story = vh.story_person
    T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", false) T.fakeVh("story_person", function(p) if tostring(p) == ours_ then return false end return story(p) end)
    local roll, still = PA.roll, PA.STILL
    T.later(function() PA.stop("the test is over") PA.roll, PA.STILL = roll, still T.press("Heal everything") end)
    PA.roll, PA.STILL = function() return 0 end, 1500 PA.fresh()
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ours, false)
    -- what a bloody person does to people near: how many of the street run, and does our passer-by
    local people = {} for _, p in ipairs(vh.nearby_people(25, 32)) do if p ~= me and n("PED::IS_PED_HUMAN", p) == true and n("PED::IS_PED_ON_FOOT", p) == true then people[#people + 1] = p end end
    T.need("wound")("shot", nil, 0.12, {zone = "thigh", side = "left", cause = "pistol"}) T.wait(600)
    local wounds = T.need("wounds") local w = wounds[#wounds]
    T.value("the wound", w and string.format("%s, bleeding %.1f", w.name, w.bleed) or "none") if w and w.bleed < 1 then w.bleed = 1.0 end
    -- the officers of the question before may give stars again: they are taken away, and that is said, for with stars nobody comes
    local taken = 0
    local function watched(fn) return function() if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) taken = taken + 1 end return fn() end end
    if not T.till(15000, watched(PA.on)) then T.value("stars taken away", taken) return T.game("somebody comes", false, T.notices()) end
    local cur = T.get("cur", "=passer") T.value("who comes", cur and tostring(cur.ped) == ours_ and "the one of the test" or "somebody of the street")
    local fled = 0 for _, p in ipairs(people) do if K.alive(p) and n("PED::IS_PED_FLEEING", p) == true then fled = fled + 1 end end T.value("people within 25 m, and how many run", #people .. ", " .. fled)
    T.game("they reach you and kneel", T.till(cur.walk + 2000, watched(function() return cur.kneel ~= nil or not PA.on() end)) == true and cur.kneel ~= nil, string.format("%s, %.1f s of %.1f, %s from you", tostring(PA.on()), (vh.ticks() - cur.since) / 1000, cur.walk / 1000, K.m(K.far(K.pos(cur.ped), K.pos(me)))))
    T.value("stars taken away", taken)
    if not cur.kneel then return end
    -- Going down takes some four seconds; the picture of 2026-12-30 came after three and a half and showed them bent over. You yourself stand: that is how it is meant.
    local began = vh.ticks()
    local down = T.till(9000, function() return (K.height(cur.ped) or 9) < 1.1 end) == true
    T.value("on their knees after", down and string.format("%.1f s", (vh.ticks() - began) / 1000) or "not in 9 s") T.wait(700)
    T.game("they kneel, you stand", (K.height(cur.ped) or 9) < 1.25 and (K.height(me) or 0) > 1.3, "they " .. K.m(K.height(cur.ped)) .. ", you " .. K.m(K.height(me)))
    K.shot(me, "passer-by-kneels")
    T.value("after the picture", "they " .. K.m(K.height(cur.ped)) .. ", you " .. K.m(K.height(me)))
    local share = K.watch(15000, function() return PA.on() and K.alive(cur.ped) and K.far(K.pos(cur.ped), K.pos(me)) < 2.5 and (K.height(cur.ped) or 9) < 1.25 end)
    T.game("and stay for 15 s although you bleed", share > 0.85, string.format("%d %%", math.floor(share * 100))) T.value("what came of it", tostring(aided.state()))
    local from = K.pos(cur.ped) began = vh.ticks()
    PA.stop("the test is over")                   -- they get up, which takes a few seconds, and then they walk on
    local gone = T.till(16000, function() return (K.height(cur.ped) or 0) > 1.35 and K.far(K.pos(cur.ped), from) > 2 end)
    T.game("then they get up and go their way", gone == true, string.format("%.1f s, %.1f m on, head %s", (vh.ticks() - began) / 1000, K.far(K.pos(cur.ped), from), K.m(K.height(cur.ped))))
  end)
end
