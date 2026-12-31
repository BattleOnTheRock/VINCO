-- Shared: somebody is brought down (tests/stage_copies_test.py: the same file in every mod that uses it).
--   local fall = load(vh.read_file("fall.lua"), "=fall")()(vh, S)
--   fall.why(ped)      nil when nothing speaks against it, else the reason. They slide about seven metres on (measured on 2026-12-30 from a run of
--                      7.1 m/s), so the floor so far ahead is looked at: no drop, no car on that way, no moving car near
--   fall.begin(ped)    -> the fall, or nil and why. Measured: no life lost, up again after five to seven seconds, whatever the time asked for
--   fall.look(x, now)  -> "down" while they lie or get up, "up" once they stand, "hurt" when they lie too long or it cost them life
return function(vh, S)
  local F = {}
  local SHORT, LONG = 1000, 1600                  -- ms, as measured (F1, F2)
  local SLIDE, DEEP, HIGH = 7.0, 1.1, 1.3          -- metres: how far they slide; a step down that is still none; a step up
  local NEAR, FAST = 15.0, 2.0                    -- a car that moves faster than this (m/s) so near (metres): not now
  local LEAST, MOST, LOST = 2500, 10000, 30       -- ms before anybody is asked whether they stand; lies longer, or lost more life: hurt
  local function n(name, ...) return vh.native(name, ...) end
  local function yes(name, ...) return n(name, ...) == true end
  F.SLIDE, F.MOST, F.LOST = SLIDE, MOST, LOST
  function F.life(p) return tonumber(n("ENTITY::GET_ENTITY_HEALTH", p)) or 0 end
  function F.half(p) return F.life(p) >= 0.5 * math.max(1, tonumber(n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)) or 1) end
  function F.ahead(p)                             -- the way they look: whoever runs looks where they run
    local h = n("ENTITY::GET_ENTITY_HEADING", p) or 0
    return {x = -math.sin(h), y = math.cos(h)}
  end
  local function floor(x, y, z)
    local r = vh.ray({x = x, y = y, z = z + HIGH}, {x = x, y = y, z = z - DEEP - 1.0}, {what = "world"})
    return r and r.z or nil
  end
  function F.why(p)
    if yes("ENTITY::IS_ENTITY_IN_WATER", p) or yes("PED::IS_PED_SWIMMING", p) then return "water" end
    if S.car(p) then return "in a car" end
    local at, way = S.pos(p), F.ahead(p)
    for _, c in ipairs(vh.nearby_vehicles(NEAR + 5, 32)) do
      if S.there(c) then
        local q = S.pos(c)
        local x, y = q.x - at.x, q.y - at.y
        local on, off = x * way.x + y * way.y, math.abs(x * way.y - y * way.x)
        if on > -1 and on < SLIDE + 2 and off < 1.8 and math.abs(q.z - at.z) < 3 then return "a car in the way" end
        if S.far(q, at) < NEAR and (n("ENTITY::GET_ENTITY_SPEED", c) or 0) > FAST then return "a moving car" end
      end
    end
    local z = at.z - 1.0                          -- the middle of the body is one metre over the ground
    for _, m in ipairs({2.0, 4.5, SLIDE}) do
      local f = floor(at.x + way.x * m, at.y + way.y * m, z)
      if not f or z - f > DEEP then return "a drop" end
      z = f                                       -- a slope or stairs: each step against the one before
    end
  end
  function F.begin(p)
    local life = F.life(p)
    local ok, why = vh.go_limp(p, SHORT, LONG, "script")
    if ok ~= true then return nil, tostring(why or "refused") end
    return {ped = p, at = vh.ticks(), life = life, from = S.pos(p)}
  end
  function F.stands(p)
    if yes("PED::IS_PED_RAGDOLL", p) or yes("TASK::IS_PED_GETTING_UP", p) then return false end
    local a, b = n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_head"), {x = 0.0, y = 0.0, z = 0.0}), n("PED::GET_PED_BONE_COORDS", p, vh.joaat("skel_pelvis"), {x = 0.0, y = 0.0, z = 0.0})
    if type(a) ~= "table" or type(b) ~= "table" then return true end
    return a.z - b.z > 0.4                         -- limp or not says little: the head has to be well over the hips
  end
  function F.look(x, now)
    local t = now - x.at
    if not x.hurt and x.life - F.life(x.ped) > LOST then x.hurt = true return "hurt" end
    if t < LEAST then return "down" end
    if F.stands(x.ped) then return "up" end
    if t > MOST and not x.hurt then x.hurt = true return "hurt" end
    return "down"
  end
  return F
end
