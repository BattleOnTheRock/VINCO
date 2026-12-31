-- Handcuffs that are seen: the game puts somebody into the state "cuffed" (TASK::CUFF_PED, the hands go behind the back) but shows
-- no cuffs, so one of its own props is held to the wrists. Lies beside arrest.lua, which uses it, in the same seven mods (the copies
-- are compared by tests/arrest_copies_test.py): change it in one place, copy it to the others.
--   watched > the hands come together and stay so > the prop is made, unseen, and held to the right hand > it stands where it was
--   asked to > shown.  Hands apart, a wrong place, nobody to be seen: hidden again. Cuffs off, dead, gone, mission, load, mod off: deleted
-- Where the hands are is read from the game each time (PED::GET_PED_BONE_COORDS), so it holds for men and women, standing, walking and
-- sitting, hands behind or in front. The numbers below say only how the cuffs sit on the arms. In testing.
-- cuffs_test.lua of Police duty measures all of it in the game and writes lines "cuffs: ..." into the log.

return function(vh, H)                           -- H: n = the mod's native call, log(text), from = the mod's id
  local n = H.n
  local PROP = "prop_am_ped_handcuffs_01a"
  -- Its box in the game's data: 0.236 m long (x), 0.083 wide (y), 0.011 thick (z): two rings that lie flat, an arm goes through along z.
  local RING = 0.0765                            -- from the middle of the prop to the middle of a ring
  -- How they sit: up = metres from the wrist towards the elbow, nil: where the arms are just as far apart as the rings are.
  -- lean = degrees turned about the line from wrist to wrist. The one with the smallest gap between arms and rings is taken and kept.
  local SETS = {
    {id = "where the arms fit"},
    {id = "on the wrist", up = 0.015},
    {id = "3 cm up", up = 0.03},
    {id = "4.5 cm up", up = 0.045},
    {id = "leaning back", lean = 12},
    {id = "leaning forward", lean = -12},
  }
  -- What is not proven: which number of the hand ATTACH_ENTITY_TO_ENTITY wants, and whether the place beside a bone is reckoned in the
  -- bone's own axes. Each way is tried unseen and measured; the first that puts the prop where it was asked to is kept in the store.
  local WAYS = {
    {id = "bone by name", index = "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME"},
    {id = "bone by tag", index = "PED::GET_PED_BONE_INDEX"},
    {id = "bone by name, axes from the prop", index = "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", prop = true},
    {id = "bone by tag, axes from the prop", index = "PED::GET_PED_BONE_INDEX", prop = true},
    {id = "bone by name, as a person", index = "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", prop = true, ped = true},
  }
  local TOGETHER, APART, NEARING = 0.26, 0.30, 0.42         -- metres from wrist to wrist: cuffed, not any more, on their way
  local GAP, OFF, TURNED = 0.04, 0.025, 0.95                -- the most between arm and ring; from the place asked for; cosine to the axes asked for
  local NEAR, FAR, MOST, WAIT = 40, 60, 4, 20000            -- metres to you: made, taken away; so many at a time; ms until the game says "cuffed"
  local LH, RH, LE, RE = vh.joaat("skel_l_hand"), vh.joaat("skel_r_hand"), vh.joaat("skel_l_forearm"), vh.joaat("skel_r_forearm")

  local kept = vh.store.get("cuffs")
  local fit = {way = 1, set = 1, proven = false}
  for i, x in ipairs(WAYS) do if type(kept) == "table" and kept.way == x.id then fit.way = i end end
  for i, x in ipairs(SETS) do if type(kept) == "table" and kept.set == x.id then fit.set = i end end
  local list, timer, elsewhere, refused = {}, nil, {}, 0    -- elsewhere: who wears the cuffs of another mod, and when it last said so
  local M = {broken = nil, FORGET = 60000, SETS = SETS, WAYS = WAYS, fit = fit, RING = RING}

  -- ---- vectors; a place is {at, x, y, z}: the point and the three axes
  local function add(a, b, k) k = k or 1 return {x = a.x + b.x * k, y = a.y + b.y * k, z = a.z + b.z * k} end
  local function dot(a, b) return a.x * b.x + a.y * b.y + a.z * b.z end
  local function cross(a, b) return {x = a.y * b.z - a.z * b.y, y = a.z * b.x - a.x * b.z, z = a.x * b.y - a.y * b.x} end
  local function size(a) return math.sqrt(dot(a, a)) end
  local function far(a, b) return size(add(a, b, -1)) end
  local function unit(a) local l = size(a) return l > 1e-6 and {x = a.x / l, y = a.y / l, z = a.z / l} or {x = 0.0, y = 0.0, z = 1.0} end
  local ZERO = {x = 0.0, y = 0.0, z = 0.0}
  local STEP = {x = {x = 1.0, y = 0.0, z = 0.0}, y = {x = 0.0, y = 1.0, z = 0.0}, z = {x = 0.0, y = 0.0, z = 1.0}}
  local function within(f, q)                    -- the place q as seen from f
    local function v(a) return {x = dot(a, f.x), y = dot(a, f.y), z = dot(a, f.z)} end
    return {at = v(add(q.at, f.at, -1)), x = v(q.x), y = v(q.y), z = v(q.z)}
  end
  local function under(is, q)                    -- the f from which `is` is seen as q
    local f = {}
    for k in pairs(STEP) do f[k] = add(add({x = is.x.x * q.x[k], y = is.x.y * q.x[k], z = is.x.z * q.x[k]}, is.y, q.y[k]), is.z, q.z[k]) end
    f.at = add(add(add(is.at, f.x, -q.at.x), f.y, -q.at.y), f.z, -q.at.z)
    return f
  end
  local function alike(a, b) return math.min(dot(a.x, b.x), dot(a.y, b.y), dot(a.z, b.z)) end
  -- Pitch, roll and yaw in radians, order 2. The menu's real mirrors hang by the same reckoning and stood right in the game (2026-12-22).
  local function turn(q)
    if math.abs(q.y.z) > 0.99995 then return {x = q.y.z > 0 and math.pi / 2 or -math.pi / 2, y = 0.0, z = math.atan(q.x.y, q.x.x)} end
    return {x = math.asin(q.y.z), y = math.atan(-q.x.z, q.z.z), z = math.atan(-q.y.x, q.y.y)}
  end

  -- ---- what the game says
  local function me() local p = n("PLAYER::PLAYER_PED_ID") return p ~= 0 and p or nil end
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, false) or ZERO end
  local function bone(p, id, beside) return n("PED::GET_PED_BONE_COORDS", p, id, beside or ZERO) or ZERO end
  local function still(p)
    local car = n("PED::GET_VEHICLE_PED_IS_USING", p, false)
    return (n("ENTITY::GET_ENTITY_SPEED", car and car ~= 0 and car or p) or 0) < 0.3
  end
  local function allowed()                       -- SETTINGS > Labs > experimental spawning; asked first, or the menu tells the player each time
    if not vh.has("row_state") then return true end
    local ok, on = vh.row_state("Labs", "Enable experimental library spawning")
    return not ok or on ~= false
  end
  local function arms(p)                         -- both wrists, the way from each to its elbow, and how far apart; nil: not to be read
    local l, r = bone(p, LH), bone(p, RH)
    local apart, at = far(l, r), pos(p)
    if not (apart > 0.02 and apart < 2 and far(l, at) < 2 and far(r, at) < 2) then return nil end
    local function up(h, id) local e = bone(p, id) local d = far(e, h) return d > 0.12 and d < 0.45 and unit(add(e, h, -1)) or nil end
    local ul, ur = up(l, LE), up(r, RE)
    return {l = l, r = r, ul = ul or ur or STEP.z, ur = ur or ul or STEP.z, apart = apart, elbows = ul ~= nil and ur ~= nil, front = dot(add(add(l, r, 1), at, -2), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", p) or ZERO) > 0}
  end
  local function hand(p)                         -- the right hand as a place, by the bone alone; nil: its answers are no axes
    local f = {at = bone(p, RH)}
    for k, step in pairs(STEP) do
      f[k] = add(bone(p, RH, step), f.at, -1)
      if math.abs(size(f[k]) - 1) > 0.03 then return nil end
    end
    return dot(cross(f.x, f.y), f.z) > 0.9 and f or nil
  end
  local function stands(e)                       -- how the prop really stands
    local q = {at = pos(e)}
    for k, step in pairs(STEP) do q[k] = unit(add(n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", e, step) or q.at, q.at, -1)) end
    return q
  end

  -- ---- where it should stand
  local function pose(a, set)                    -- the place for these arms, nil: there is none; and how far up the arms
    local d, w, up = add(a.r, a.l, -1), add(a.ur, a.ul, -1), set.up
    if not up then                               -- |d + w * up| = from ring to ring
      local ww, wd = dot(w, w), dot(w, d)
      local root = wd * wd - ww * (dot(d, d) - 4 * RING * RING)
      up = ww > 1e-3 and root > 0 and (math.sqrt(root) - wd) / ww or 0.025
      up = math.max(0.01, math.min(0.06, up))
    end
    local l, r = add(a.l, a.ul, up), add(a.r, a.ur, up)
    local x, along = unit(add(r, l, -1)), add(a.ul, a.ur)
    local z = add(along, x, -dot(along, x))
    if size(z) < 0.3 then return nil end
    z = unit(z)
    local y = cross(z, x)
    if set.lean then
      local c, s = math.cos(math.rad(set.lean)), math.sin(math.rad(set.lean))
      y, z = add({x = y.x * c, y = y.y * c, z = y.z * c}, z, s), add({x = z.x * c, y = z.y * c, z = z.z * c}, y, -s)
    end
    return {at = add(l, add(r, l, -1), 0.5), x = x, y = y, z = z}, up
  end
  local function gaps(a, q)                      -- how far the middle of each ring is from the arm that goes through it, and how square to it
    local function one(side, h, u)
      local c, k = add(q.at, q.x, side * RING), dot(u, q.z)
      if math.abs(k) < 0.3 then return 1, 0 end
      local up = dot(add(c, h, -1), q.z) / k     -- where the arm meets the ring
      return far(add(h, u, up), c) + ((up < -0.02 or up > 0.12) and 0.1 or 0), math.abs(k)
    end
    local l, kl = one(-1, a.l, a.ul)
    local r, kr = one(1, a.r, a.ur)
    return l, r, math.min(kl, kr)
  end
  local function best(a, only)
    local good, at, which
    for i, set in ipairs(SETS) do
      if not only or only == i then
        local q, up = pose(a, set)
        if q then
          local l, r, square = gaps(a, q)
          local bad = math.max(l, r) + math.max(0, up - 0.045) * 0.5 + (1 - square) * 0.03 - (i == fit.set and 0.004 or 0)
          if not good or bad < good then good, at, which = bad, q, i end
        end
      end
    end
    if not at then return nil end
    local l, r = gaps(a, at)
    return at, which, math.max(l, r)
  end

  -- ---- the prop
  local function delete(w)
    if there(w.prop) then pcall(vh.delete, w.prop) end
    if w.prop then vh.emit("cuffs", {who = w.who, from = H.from, on = false}) end
    w.prop, w.asked, w.shown = nil, nil, false
  end
  local function show(w, on)
    if w.shown == on then return end
    w.shown = on
    if there(w.prop) then n("ENTITY::SET_ENTITY_VISIBLE", w.prop, on) end
  end
  local function log_none(why)                     -- no cuffs rather than cuffs in the air
    M.broken = why
    H.log("cuffs: none in this session: " .. why)
    for _, w in ipairs(list) do delete(w) end
  end
  local function make(w)
    local has, you, at = 0, me(), pos(w.ped)
    for _, x in ipairs(list) do if x.prop then has = has + 1 end end
    if has >= MOST or (w.made or 0) >= 3 or not you or far(pos(you), at) > NEAR or not allowed() then return end
    local key = vh.find_model(PROP)
    if not key then return log_none("the model is not known") end
    local ok, e = pcall(vh.spawn_object, key, {x = at.x, y = at.y, z = at.z + 2.6}, 0)      -- over their head for the few frames until it is hidden
    if not ok then return log_none("vh.spawn_object: " .. tostring(e)) end
    if not there(e) then
      refused = refused + 1
      if refused > 2 then log_none("the game does not make the model") end
      return
    end
    refused, w.prop, w.made, w.shown = 0, e, (w.made or 0) + 1, false
    n("ENTITY::SET_ENTITY_VISIBLE", e, false)
    n("ENTITY::SET_ENTITY_COLLISION", e, false, false, false)
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)          -- the game does not tidy it away
    vh.emit("cuffs", {who = w.who, from = H.from, on = true})
    w.said = vh.ticks()
  end
  local function attach(w, q, now)
    local way = WAYS[fit.way]
    local at = n(way.index, w.ped, RH)
    if type(at) ~= "number" or at < 0 then return false end
    n("ENTITY::ATTACH_ENTITY_TO_ENTITY", w.prop, w.ped, at, q.at, turn(q), false, false, false, way.ped == true, 2)
    w.asked, w.at, w.puts = q, now, w.puts + 1
    return true
  end
  local function log_next(w, why)
    if fit.proven then                           -- it held for others: this one goes without for a while
      show(w, false)
      w.asked, w.bad, w.rest = nil, 0, vh.ticks() + 10000
      return
    end
    H.log(string.format("cuffs: not by way of \"%s\": %s", WAYS[fit.way].id, why))
    w.asked, w.bad, w.puts = nil, 0, 0
    fit.tried = (fit.tried or 0) + 1
    if fit.tried >= #WAYS then return log_none("they do not stay on the hand") end
    fit.way = fit.way % #WAYS + 1
  end
  local function cm(m) return string.format("%.1f", m * 100) end
  function M.measure(ped)                        -- how the cuffs of somebody sit right now, by where the prop really is; nil: none there
    for _, w in ipairs(list) do
      local a = w.ped == ped and there(w.prop) and w.asked and arms(ped)
      if a then
        local is, q = stands(w.prop), pose(a, SETS[w.set])
        local l, r, square = gaps(a, is)
        return {left = l, right = r, square = square, off = q and far(q.at, is.at) or 1, turned = q and alike(q, is) or 0, apart = a.apart, front = a.front, elbows = a.elbows, set = w.set, at = w.asked.at, turn = turn(w.asked), shown = w.shown}
      end
    end
  end
  function M.words(m)
    return string.format("%s cm and %s cm between the arms and the rings, %s cm from the place asked for, hands %s cm apart %s, %s, %s, in the axes of the right hand %.3f %.3f %.3f turned %.2f %.2f %.2f%s", cm(m.left), cm(m.right), cm(m.off), cm(m.apart),
      m.front and "in front" or "behind the back", SETS[m.set].id, WAYS[fit.way].id, m.at.x, m.at.y, m.at.z, m.turn.x, m.turn.y, m.turn.z, m.elbows and "" or ", elbows not read")
  end
  local function reveal(w, now)
    if n("ENTITY::IS_ENTITY_VISIBLE", w.ped) ~= true then return show(w, false) end
    show(w, true)
    if w.told then return end
    w.told = true
    local m = M.measure(w.ped)
    if m then H.log(string.format("cuffs: seen %.1f s after the game cuffed them: ", (now - w.cuffedAt) / 1000) .. M.words(m)) end
  end

  -- ---- one look at one person -> ms until the next one
  local function look(w, now)
    local a = arms(w.ped)
    if not a or a.apart > (w.shown and APART or TOGETHER) then
      w.steady, w.apart = 0, a and a.apart
      show(w, false)
      if a and a.apart < NEARING and not w.prop then make(w) end      -- ready when the hands are
      return 120
    end
    w.steady = w.apart and math.abs(a.apart - w.apart) < 0.015 and w.steady + 1 or 0
    w.apart = a.apart
    if not there(w.prop) then
      if w.prop then delete(w) end               -- somebody cleared it away
      make(w)
      return w.prop and 60 or 1000
    end
    if w.steady < 2 and not w.shown then return 120 end               -- the hands still move
    local q, set, gap = best(a, w.only)
    if not q or gap > GAP then show(w, false) return 250 end
    local way, rests = WAYS[fit.way], still(w.ped)
    if w.asked and now - w.at > 80 and n("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", w.prop, w.ped) ~= true then
      show(w, false)
      w.asked, w.bad = nil, w.bad + 1
      if w.bad > 1 then log_next(w, "not attached") end
      return 120
    end
    local f
    if not way.prop then
      f = hand(w.ped)
      if not f then log_next(w, "the bone gives no axes") return 120 end
    else                                         -- first held to the hand as it is: then it shows the axes of the hand itself
      if not w.asked then
        if not attach(w, {at = ZERO, x = STEP.x, y = STEP.y, z = STEP.z}, now) then log_next(w, "no such bone") end
        return 120
      end
      if not rests then if fit.proven and w.fitted then reveal(w, now) end return 300 end       -- what stands is a picture older than the hands
      f = under(stands(w.prop), w.asked)
      if far(f.at, a.r) > 0.05 then log_next(w, "it hangs " .. cm(far(f.at, a.r)) .. " cm beside the hand") return 120 end
    end
    local want = within(f, q)
    if not w.asked or far(want.at, w.asked.at) > 0.012 or alike(want, w.asked) < 0.985 then
      if not fit.proven and w.puts > 12 then log_next(w, "it does not come to rest") return 120 end
      if not attach(w, want, now) then log_next(w, "no such bone") return 120 end
      w.set, w.fitted = set, true
      return 100
    end
    w.set = w.set or set
    if rests then
      local is = stands(w.prop)
      if far(is.at, q.at) > OFF or alike(is, q) < TURNED then
        w.bad = w.bad + 1
        if w.bad > 2 then
          show(w, false)
          if fit.proven then w.asked, w.bad = nil, 0 else log_next(w, string.format("%s cm beside the place asked for, turned to %.2f", cm(far(is.at, q.at)), alike(is, q))) end
        end
        return 120
      end
      w.bad = 0
      if not fit.proven then
        fit.proven, fit.set = true, set
        vh.store.set("cuffs", {way = way.id, set = SETS[set].id})
      end
    elseif not fit.proven then return 250 end    -- walks already, and nothing is proven yet: at the next stop
    reveal(w, now)
    return 300
  end

  local function log_gone(w, why)
    for i, x in ipairs(list) do if x == w then table.remove(list, i) break end end
    if w.told then H.log(string.format("cuffs: gone after %.0f s: %s (put on anew %d times)", (vh.ticks() - w.cuffedAt) / 1000, why, w.puts)) end
    delete(w)
    if #list == 0 and timer then vh.cancel(timer) timer = nil end
  end
  local function tick()
    if vh.has("paused") and vh.paused() then return end
    local now, story = vh.ticks(), nil
    for i = #list, 1, -1 do
      local w = list[i]
      if w and now >= w.next then
        w.next = now + 300
        if story == nil then story = vh.has("mission") and vh.mission() == true end
        if story then return M.stop("a mission runs") end
        if w.prop and w.said and now - w.said > 20000 then w.said = now vh.emit("cuffs", {who = w.who, from = H.from, on = true}) end
        if not there(w.ped) then log_gone(w, "they are gone")
        elseif n("ENTITY::IS_ENTITY_DEAD", w.ped) == true then log_gone(w, "they died")
        elseif not w.force and n("TASK::IS_PED_CUFFED", w.ped) ~= true then
          show(w, false)
          w.loose = (w.loose or 0) + 1
          if w.cuffedAt and w.loose > 1 then log_gone(w, "taken off") elseif not w.cuffedAt and now - w.since > WAIT then log_gone(w, "never cuffed") end
          w.next = now + 120
        else
          w.loose, w.cuffedAt = 0, w.cuffedAt or now
          local you = me()
          if M.broken or elsewhere[w.who] and now - elsewhere[w.who].at < M.FORGET or w.rest and now < w.rest then w.next = now + 1000
          elseif you and far(pos(you), pos(w.ped)) > FAR then delete(w) w.next = now + 1000
          else w.next = now + look(w, now) end
        end
      end
    end
  end

  -- From two mods at once: whoever put them on first keeps them, at the same moment the first in the alphabet.
  vh.on("cuffs", function(_, v)
    if type(v) ~= "table" or type(v.who) ~= "string" or v.from == H.from then return end
    if not v.on then if elsewhere[v.who] and elsewhere[v.who].from == v.from then elsewhere[v.who] = nil end return end
    for _, w in ipairs(list) do if w.who == v.who and w.prop and H.from < tostring(v.from) then return end end
    elsewhere[v.who] = {from = v.from, at = vh.ticks()}      -- said again every 20 s: a mod that ended in the middle is forgotten after a minute
    for _, w in ipairs(list) do if w.who == v.who then delete(w) end end
  end)

  -- Watched from now on: the cuffs come once the game says "cuffed" and the hands are there, and go by themselves. As often as you like.
  -- o (tests only): force = whatever the game says, set = only this row of SETS.
  function M.on(ped, o)
    if type(ped) ~= "userdata" or not there(ped) then return false end          -- people who exist only in a mod's test have no hands
    for _, w in ipairs(list) do
      if w.ped == ped then
        if o and o.set ~= w.only then w.only, w.asked, w.set = o.set, nil, nil show(w, false) end
        return true
      end
    end
    if #list >= 8 then return false end
    local now = vh.ticks()
    list[#list + 1] = {ped = ped, who = tostring(ped), since = now, next = now, steady = 0, bad = 0, puts = 0, shown = false, force = o and o.force, only = o and o.set}
    timer = timer or vh.every(60, tick)
    return true
  end
  function M.off(ped) for _, w in ipairs(list) do if w.ped == ped then return log_gone(w, "taken off") end end end
  function M.shown(ped) for _, w in ipairs(list) do if w.ped == ped then return w.shown end end return false end
  function M.stop(why) for i = #list, 1, -1 do log_gone(list[i], why or "switched off") end end
  M.arms, M.pose, M.gaps, M.best, M.hand, M.stands, M.turn, M.within, M.under = arms, pose, gaps, best, hand, stands, turn, within, under
  return M
end
