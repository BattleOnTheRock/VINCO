-- Shared by the tests that run in the real game (tests/stage_copies_test.py: the same file in every mod that uses it). It sets a scene up, looks at
-- it with a camera of its own, measures bodies by their bones and puts everything back. Nobody has to press anything.
--   local K = load(vh.read_file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
--   K.real(name, fn)            a case that only the game can answer: on foot, no mission, on the ground; else it is skipped and says why.
--                               fn(me). Outside the game it is skipped, after check() has looked at tables and helpers
--   K.spot(metres)              free ground so far from you, looked for all round you; nil when there is none
--   K.person(model, at, h)      somebody of ours, deleted at the end        K.car(model, at, h)
--   K.height(ped)               metres from the feet to the head: standing about 1.5, kneeling about one, lying next to nothing; nil: not to be read
--   K.hands(ped)                metres the higher hand is over the shoulders (minus: under them)
--   K.watch(ms, fn, step)       share of the looks (0 to 1) in which fn() was true
--   K.shot(ped, name, side)     a picture from three metres away, then your own camera again
return function(T, vh)
  local K = {}
  local ZERO = {x = 0.0, y = 0.0, z = 0.0}
  local function n(name, ...) return vh.native(name, ...) end
  K.n = n
  function K.me() return n("PLAYER::PLAYER_PED_ID") end
  function K.pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  function K.far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  function K.there(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  function K.alive(e) return K.there(e) and n("ENTITY::IS_ENTITY_DEAD", e) ~= true end
  function K.bone(ped, name)
    local b = n("PED::GET_PED_BONE_COORDS", ped, vh.joaat(name), ZERO)
    return type(b) == "table" and (math.abs(b.x) > 0.01 or math.abs(b.y) > 0.01) and b or nil
  end
  function K.height(ped)
    local h, l, r = K.bone(ped, "skel_head"), K.bone(ped, "skel_l_foot"), K.bone(ped, "skel_r_foot")
    return h and l and r and h.z - math.min(l.z, r.z) or nil
  end
  function K.hands(ped)
    local l, r, a, b = K.bone(ped, "skel_l_hand"), K.bone(ped, "skel_r_hand"), K.bone(ped, "skel_l_clavicle"), K.bone(ped, "skel_r_clavicle")
    return l and r and a and b and math.max(l.z, r.z) - (a.z + b.z) / 2 or nil
  end
  function K.m(v) return v and string.format("%.2f m", v) or "not to be read" end
  function K.face(a, b) local p, q = K.pos(a), K.pos(b) n("ENTITY::SET_ENTITY_HEADING", a, math.atan(-(q.x - p.x), q.y - p.y)) end
  function K.floor(x, y, z)                       -- the ground under a place, 1.5 m up and down
    local r = vh.ray({x = x, y = y, z = z + 1.0}, {x = x, y = y, z = z - 2.5}, {what = "world"})
    return r and r.z or nil
  end
  function K.spot(metres)
    local p = K.pos(K.me())
    local h = n("ENTITY::GET_ENTITY_HEADING", K.me()) or 0
    for ring = 0, 1 do
      for i = 0, 7 do
        local a = h + math.pi / 2 + (i % 2 == 0 and 1 or -1) * math.ceil(i / 2) * math.pi / 4
        local d = metres * (1 - ring * 0.35)
        local x, y = p.x + math.cos(a) * d, p.y + math.sin(a) * d
        local z = K.floor(x, y, p.z)
        if z and math.abs(z - (p.z - 1.0)) < 0.7 and not vh.ray({x = p.x, y = p.y, z = p.z + 0.2}, {x = x, y = y, z = z + 1.2}, {ignore = K.me()})
          and n("MISC::IS_POSITION_OCCUPIED", {x = x, y = y, z = z + 1.0}, 1.0, false, true, true, false, false, nil, false) ~= true then return {x = x, y = y, z = z}, a end
      end
    end
  end
  function K.person(model, at, h)
    local key = vh.find_model(model or "a_m_y_aa_genpop_casual_mixed_mid_00")
    local ped = key and at and vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 0.6}, h or 0.0)
    if not ped or ped == 0 then return nil end
    T.later(function() if K.there(ped) then vh.delete(ped) end end)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
    T.wait(900)
    return ped
  end
  function K.car(model, at, h)
    local key = vh.find_model(model or "sultan")
    local car = key and at and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, h or 0.0)
    if not car or car == 0 then return nil end
    T.later(function() if K.there(car) then vh.delete(car) end end)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    T.wait(900)
    return car
  end
  function K.watch(ms, fn, step)
    local to, all, good = vh.ticks() + ms, 0, 0
    repeat
      all = all + 1
      if fn() then good = good + 1 end
      T.wait(step or 200)
    until vh.ticks() >= to
    return good / all, all
  end
  local cam
  function K.shot(ped, name, side)
    local c, f = K.pos(ped), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
    if type(c) ~= "table" or type(f) ~= "table" then return end
    local s = side or 1.5
    if not cam then
      cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
      T.later(function() if cam then n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) cam = nil end end)
    end
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 50.0)
    n("CAM::SET_CAM_COORD", cam, {x = c.x + f.x * 2.6 + f.y * s, y = c.y + f.y * 2.6 - f.x * s, z = c.z + 0.6}, false)
    n("CAM::POINT_CAM_AT_COORD", cam, {x = c.x, y = c.y, z = c.z - 0.3})
    n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    T.wait(300) T.shot(name)
    n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0)
  end
  function K.real(name, fn, check)
    T.case(name, function()
      if check then check() end
      if T.rehearsal then return T.skip(name, "only in the game") end
      local me = K.me()
      if not K.alive(me) or n("PED::IS_PED_ON_FOOT", me) ~= true or vh.mission() ~= false then return T.skip(name, "needs you on foot and no mission") end
      local p, h = K.pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
      if not T.till(30000, function() p = K.pos(me) return K.floor(p.x, p.y, p.z) end) then return T.skip(name, string.format("no ground is loaded under you (%.1f %.1f %.1f)", p.x, p.y, p.z)) end
      T.later(function()                          -- where you were, as you were; only when something moved you
        local a = K.me()
        if not K.alive(a) then return end
        n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", a)
        if n("PED::IS_PED_ON_FOOT", a) == true and K.far(K.pos(a), p) > 1.5 then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", a, p, false, false, false, 0.0) n("ENTITY::SET_ENTITY_HEADING", a, h) end
      end)
      fn(me)
    end)
  end
  return K
end
