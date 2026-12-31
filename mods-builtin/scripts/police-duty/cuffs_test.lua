-- Test of cuffs.lua (docs/mod-tests.md). test.lua of Police duty runs it: load(vh.read_file("cuffs_test.lua"), "=cuffs_test.lua")()(T)
-- The first cases run only outside the game. They stand a person of numbers in its place: where their wrists and elbows are, how the bone
-- of the hand is turned and what the game makes of an order to attach. The last one is the measurement: in the game with a real man, a
-- real woman and you, every way the cuffs can sit, a picture and the distances of each, lines "cuffs: measured: ..." in the log. Outside
-- the game the person of numbers stands in for them, so that it is known to run.
return function(T)
  local cuffs = T.need("arrest").cuffs
  local function n(name, ...) return vh.native(name, ...) end
  local YOU, spawn, delete, someone = n("PLAYER::PLAYER_PED_ID"), vh.spawn_object, vh.delete, vh.spawn_ped
  local JOINT = {}
  for k, name in pairs({l = "skel_l_hand", r = "skel_r_hand", el = "skel_l_forearm", er = "skel_r_forearm"}) do JOINT[vh.joaat(name)] = k end

  local function V(x, y, z) return {x = x, y = y, z = z} end
  local function add(a, b, k) k = k or 1 return V(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k) end
  local function dot(a, b) return a.x * b.x + a.y * b.y + a.z * b.z end
  local function far(a, b) local d = add(a, b, -1) return math.sqrt(dot(d, d)) end
  local function made(q, v) return add(add(add(q.at or V(0, 0, 0), q.x, v.x), q.y, v.y), q.z, v.z) end       -- v seen from q -> in the world
  -- Pitch, roll and yaw of order 2, forwards: roll about y, then pitch about x, then yaw about z.
  local function turned(t)
    local cp, sp, cr, sr, cy, sy = math.cos(t.x), math.sin(t.x), math.cos(t.y), math.sin(t.y), math.cos(t.z), math.sin(t.z)
    local function of(v)
      local x, z = v.x * cr + v.z * sr, -v.x * sr + v.z * cr
      local y
      y, z = v.y * cp - z * sp, v.y * sp + z * cp
      return V(x * cy - y * sy, x * sy + y * cy, z)
    end
    return {x = of(V(1, 0, 0)), y = of(V(0, 1, 0)), z = of(V(0, 0, 1))}
  end

  -- Seen from the hip: x to the right, y ahead, z up. Behind the back as in the pictures of 2026-12-22: wrists close together, elbows out.
  local HANDS = {
    behind = {l = V(-0.055, -0.20, -0.02), r = V(0.055, -0.20, -0.02), el = V(-0.21, -0.12, 0.17), er = V(0.21, -0.12, 0.17)},
    front = {l = V(-0.06, 0.24, -0.04), r = V(0.06, 0.24, -0.04), el = V(-0.23, 0.05, 0.03), er = V(0.23, 0.05, 0.03)},
    sides = {l = V(-0.28, 0.02, -0.12), r = V(0.28, 0.02, -0.12), el = V(-0.27, -0.03, 0.13), er = V(0.27, -0.03, 0.13)},
    coming = {l = V(-0.18, -0.15, -0.06), r = V(0.18, -0.15, -0.06), el = V(-0.27, -0.10, 0.17), er = V(0.27, -0.10, 0.17)},
    lap = {l = V(-0.17, 0.30, 0.02), r = V(0.17, 0.30, 0.02), el = V(-0.25, 0.07, 0.08), er = V(0.25, 0.07, 0.08)},
    apart = {l = V(-0.12, -0.20, -0.02), r = V(0.12, -0.20, -0.02), el = V(-0.12, -0.12, 0.22), er = V(0.12, -0.12, 0.22)},
  }
  local W                                          -- the person of numbers
  local function body() return {at = W.at, x = V(math.cos(W.h), math.sin(W.h), 0), y = V(-math.sin(W.h), math.cos(W.h), 0), z = V(0, 0, 1)} end
  local function joint(k) return made(body(), W.hands[k]) end
  local function boneFrame()
    local b, t, f = body(), turned(W.bone), {at = joint("r")}
    for k, a in pairs(t) do f[k] = add(made(b, a), b.at, -1) end
    return f
  end
  local function prop()                            -- where the prop stands after the last order
    local o = W.order
    if not o then return {at = add(W.at, V(0, 0, 2.6)), x = V(1, 0, 0), y = V(0, 1, 0), z = V(0, 0, 1)} end
    local f, t, q = o.index == W.right and boneFrame() or body(), turned(o.turn), {}
    for k, a in pairs(t) do q[k] = add(made(f, a), f.at, -1) end
    q.at = made(f, o.at)
    return q
  end
  local function numbers(who, more)
    local home = {x = 100.0, y = 200.0, z = 10.0}
    W = {who = who, at = home, h = 0.8, hands = HANDS.sides, bone = V(-1.1, 0.4, 0.7), right = 57, byName = 57, byTag = 58, axes = "own", speed = 0.0, visible = true, props = {}, made = 0, gone = 0, seen = false, shows = 0, labs = true}
    for k, v in pairs(more or {}) do W[k] = v end
    local it = function(e) return e == W.who end
    T.fakeVh("spawn_object", function(key, at, h)
      W.model = vh.model_name(key) or tostring(key)
      if W.refuse == "permission" then error("this mod may not make things") end
      local e = W.refuse == nil and spawn(key, at, h) or nil
      if e then W.made = W.made + 1 W.props[tostring(e)] = true W.last = e end
      return e
    end)
    T.fakeVh("delete", function(e) if W.props[tostring(e)] then W.props[tostring(e)] = nil W.gone = W.gone + 1 W.seen = false end return delete(e) end)
    T.fakeVh("find_model", function(name) W.asked = name return vh.joaat(name), "object" end)
    T.fakeVh("row_state", function() return true, W.labs end)
    T.fakeVh("mission", function() return W.mission == true end)
    local F = {
      ["ENTITY::DOES_ENTITY_EXIST"] = function(e) if e == nil then return false end if it(e) then return not W.away end return e == YOU or W.props[tostring(e)] == true end,
      ["ENTITY::IS_ENTITY_DEAD"] = function(e) return it(e) and W.dead == true end,
      ["ENTITY::GET_ENTITY_COORDS"] = function(e) if W.props[tostring(e)] then return prop().at end if e == YOU and not it(e) then return add(home, V(W.off or 3, 0, 0)) end return add(W.at, V(0, 0, 0)) end,
      ["ENTITY::GET_ENTITY_SPEED"] = function() return W.speed end,
      ["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = function() return body().y end,
      ["ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"] = function(e, v) if W.props[tostring(e)] then return made(prop(), v) end return made(body(), v) end,
      ["PED::GET_VEHICLE_PED_IS_USING"] = nil,
      ["PED::GET_PED_BONE_COORDS"] = function(e, id, v)
        local k = JOINT[id]
        if not it(e) or not k then return V(0.0, 0.0, 0.0) end
        if W.axes == "none" then return joint(k) end
        if W.axes == "world" or k ~= "r" then return add(joint(k), v) end
        return made(boneFrame(), v)
      end,
      ["ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME"] = function() return W.byName end,
      ["PED::GET_PED_BONE_INDEX"] = function() return W.byTag end,
      ["ENTITY::ATTACH_ENTITY_TO_ENTITY"] = function(e, p, index, at, turn, _, _, _, ped, order)
        W.orders = (W.orders or 0) + 1
        W.order = W.props[tostring(e)] and p == W.who and order == 2 and {index = index, at = at, turn = turn, ped = ped} or nil
      end,
      ["ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY"] = function(e, p) return W.order ~= nil and W.loose ~= true and p == W.who end,
      ["ENTITY::SET_ENTITY_VISIBLE"] = function(e, on) if W.props[tostring(e)] then W.seen = on if on then W.shows = W.shows + 1 end end end,
      ["ENTITY::IS_ENTITY_VISIBLE"] = function() return W.visible end,
      ["TASK::IS_PED_CUFFED"] = function(e) return it(e) and W.cuffed == true end,
      ["TASK::CUFF_PED"] = function(e) if it(e) then W.cuffed, W.hands = true, HANDS.behind end end,
      ["TASK::UNCUFF_PED"] = function(e) if it(e) then W.cuffed, W.hands = false, HANDS.sides end end,
    }
    F["PED::GET_VEHICLE_PED_IS_USING"] = function() return nil end
    for name, fn in pairs(F) do T.fake(name, fn) end
    for _, name in ipairs({"ENTITY::SET_ENTITY_COLLISION", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_STAND_STILL", "TASK::CLEAR_PED_TASKS"}) do T.fake(name, nil) end
    T.keep(cuffs.fit)
    cuffs.fit.way, cuffs.fit.set, cuffs.fit.proven, cuffs.fit.tried, cuffs.broken = 1, 1, false, 0, nil
    local store = vh.store.get("cuffs")
    T.later(function() cuffs.stop() cuffs.broken = nil vh.store.set("cuffs", store) end)
  end
  -- From the wrist to the elbow runs a line: how far the middles of the two rings are from theirs, by where the prop stands.
  local function off()
    local q, worst = prop(), 0
    for k, side in pairs({l = -1, r = 1}) do
      local h, e = joint(k), joint("e" .. k)
      local arm = add(e, h, -1)
      local c = add(q.at, q.x, side * cuffs.RING)
      worst = math.max(worst, far(add(h, arm, dot(add(c, h, -1), arm) / dot(arm, arm)), c))
    end
    return worst
  end
  local function left() local k = 0 for _ in pairs(W.props) do k = k + 1 end return k end
  local function on(ms) return T.till(ms or 3000, function() return W.seen end) end
  local function gone(ms) return T.till(ms or 1500, function() return left() == 0 end) end
  local function say(k) return string.format("%.1f cm off, shown %s, %d made, %d orders", off() * 100, tostring(W.seen), W.made, W.orders or 0) end

  local function numbered(name, fn) if T.rehearsal then T.case(name, fn) end end

  numbered("cuffs: they come when the hands are together", function()
    numbers(YOU)
    T.ok("watched", cuffs.on(YOU) == true and cuffs.on(YOU) == true)
    T.wait(800) T.ok("not cuffed: nothing is made", W.made == 0)
    W.cuffed = true T.wait(700) T.ok("hands still hanging: nothing yet", W.made == 0)
    W.hands = HANDS.coming T.wait(300) T.ok("on their way: ready but unseen", W.made == 1 and not W.seen, say())
    W.hands = HANDS.behind
    T.ok("behind the back: there they are", on(), say())
    T.ok("the police pair of the game's props", W.asked == "prop_am_ped_handcuffs_01a", tostring(W.asked))
    T.ok("a ring around each arm", off() < 0.008, say())
    local up = add(prop().at, add(joint("l"), joint("r")), -0.5)
    T.near("just above the wrists", up.z, 0.03, 0.02)
    T.ok("kept for the next one", cuffs.fit.proven and vh.store.get("cuffs").way == cuffs.WAYS[1].id, T.effects())
    local m = cuffs.measure(YOU)
    T.ok("the log says how they sit", m and not m.front and m.off < 0.01 and cuffs.words(m):find("behind the back", 1, true) ~= nil, m and cuffs.words(m))
    local orders = W.orders
    T.wait(1500) T.ok("standing still nothing is put on anew", W.orders == orders and W.seen, say())
    W.cuffed = false T.ok("taken off: gone at once", gone(600), say())
  end)

  numbered("cuffs: walking, sitting, in front", function()
    numbers(YOU, {cuffed = true, hands = HANDS.behind})
    cuffs.on(YOU) on()
    W.speed, W.h = 1.4, 2.4
    for i = 1, 8 do W.at = add(W.at, V(0.5, 0.3, 0)) W.bone = V(-1.1 + 0.02 * i, 0.4, 0.7 - 0.02 * i) T.wait(350) end
    T.ok("walking they stay on", W.seen and off() < 0.03, say())
    W.speed, W.hands, W.bone = 0.0, HANDS.front, V(0.3, -0.9, -1.4)
    T.wait(1500)
    T.ok("hands in front: moved along", W.seen and off() < 0.012 and cuffs.measure(YOU).front, say())
    W.hands = HANDS.lap T.wait(700)
    T.ok("the hands lie apart: no cuffs in the air", not W.seen and left() == 1, say())
    W.speed, W.hands = 14.0, HANDS.behind
    T.ok("driven off with the hands behind the back: back again", on() and off() < 0.012, say())
    W.hands = HANDS.apart T.wait(700)
    T.ok("too far apart for the chain: hidden", not W.seen, say())
    W.hands = HANDS.behind on() W.visible = false T.wait(500)
    T.ok("the person is not to be seen: nor are they", not W.seen, say())
    W.visible = true T.ok("and back", on(), say())
  end)

  numbered("cuffs: whatever the game makes of an order", function()
    numbers(YOU, {cuffed = true, hands = HANDS.behind, axes = "world"})
    cuffs.on(YOU)
    T.ok("the axes of the bone are others: measured, and right in the end", on(8000) and off() < 0.012 and W.shows == 1, cuffs.WAYS[cuffs.fit.way].id .. ", " .. say())
    W.h = 2.9 T.wait(900) T.ok("turned round: still on", W.seen and off() < 0.012, say())
    cuffs.stop()
    numbers(YOU, {cuffed = true, hands = HANDS.behind, byName = -1, right = 58})
    cuffs.on(YOU)
    T.ok("the bone has only the other number", on(8000) and off() < 0.012 and cuffs.fit.way == 2, cuffs.WAYS[cuffs.fit.way].id .. ", " .. say())
    cuffs.stop()
    numbers(YOU, {cuffed = true, hands = HANDS.behind, axes = "none"})
    cuffs.on(YOU)
    T.ok("no axes at all: read from the prop", on(8000) and off() < 0.012 and cuffs.WAYS[cuffs.fit.way].prop == true, cuffs.WAYS[cuffs.fit.way].id .. ", " .. say())
    cuffs.stop()
    numbers(YOU, {cuffed = true, hands = HANDS.behind, right = 99})
    cuffs.on(YOU) T.till(12000, function() return cuffs.broken end)
    T.ok("it never holds to the hand: none, and none in the air", cuffs.broken ~= nil and W.shows == 0 and left() == 0, tostring(cuffs.broken))
    T.wait(1300) T.ok("and it is left at that", W.made == 1, say())
    cuffs.stop()
    numbers(YOU, {cuffed = true, hands = HANDS.behind, loose = true})
    cuffs.on(YOU) T.till(12000, function() return cuffs.broken end)
    T.ok("the game attaches nothing: none", cuffs.broken ~= nil and W.shows == 0 and left() == 0, tostring(cuffs.broken))
  end)

  numbered("cuffs: they go", function()
    local function worn(more) cuffs.stop() numbers(YOU, {cuffed = true, hands = HANDS.behind}) for k, v in pairs(more or {}) do W[k] = v end cuffs.on(YOU) return on() end
    T.ok("dead", worn() and (function() W.dead = true return gone() end)(), say())
    T.ok("gone", worn() and (function() W.away = true return gone() end)(), say())
    T.ok("a mission", worn() and (function() W.mission = true return gone() end)(), say())
    T.ok("switched off", worn() and (function() T.need("arrest").stop() return left() == 0 end)(), say())
    T.ok("cleared away by somebody: made anew, three times at most", worn() and (function()
      for _ = 1, 5 do W.props, W.seen, W.order = {}, false, nil T.wait(1300) end
      return W.made == 3
    end)(), say())
    cuffs.stop() numbers(YOU, {cuffed = true, hands = HANDS.behind, labs = false})
    cuffs.on(YOU) T.wait(1300)
    T.ok("experimental spawning is off: the game is not even asked", W.asked == nil and W.made == 0 and not cuffs.broken and T.notices() == "", T.notices())
    cuffs.stop() numbers(YOU, {cuffed = true, hands = HANDS.behind, refuse = "permission"})
    cuffs.on(YOU) T.wait(1500)
    T.ok("a mod without the permission: none, and it goes on", W.made == 0 and cuffs.broken ~= nil, tostring(cuffs.broken))
  end)

  numbered("cuffs: two mods at once", function()
    numbers(YOU, {cuffed = true, hands = HANDS.behind})
    local who = tostring(YOU)
    T.emit("cuffs", {who = who, from = "a-mod", on = true}) T.wait(100)
    cuffs.on(YOU) T.wait(1300)
    T.ok("another mod has put them on: not a second pair", W.made == 0, say())
    cuffs.FORGET = 1000 T.ok("a mod that says nothing for a minute has ended: ours again", on(4000), say()) cuffs.FORGET = 60000
    T.emit("cuffs", {who = who, from = "a-mod", on = true}) T.wait(100) T.ok("and theirs again", gone(), say())
    T.emit("cuffs", {who = who, from = "a-mod", on = false})
    T.ok("it took them off: ours come", on(4000), say())
    T.emit("cuffs", {who = who, from = "z-mod", on = true}) T.wait(300) T.ok("both at the same moment: ours stay", W.seen and left() == 1, say())
    T.emit("cuffs", {who = who, from = "a-mod", on = true}) T.ok("or the other's", gone(), say())
    T.emit("cuffs", {who = who, from = "a-mod", on = false}) T.wait(100)
  end)

  numbered("cuffs: by way of an arrest", function()
    local arrest = T.need("arrest")
    numbers(YOU, {cuffed = true, hands = HANDS.behind})
    T.ok("arrested and cuffed", arrest.take(YOU, {mine = true}) and on(4000), say())
    T.emit("suspect_state", {who = tostring(YOU), state = "taken"}) T.wait(1500)
    T.ok("the patrol car has them: still on", not arrest.has(YOU) and W.seen, say())
    W.cuffed = false T.ok("let out at the station: gone", gone(), say())
    numbers(YOU, {cuffed = true, hands = HANDS.behind})
    arrest.foot(YOU, {mine = true}, "no car") on(4000)
    T.ok("led away on foot: on", W.seen, say())
    arrest.stop("the game was loaded") T.ok("a load: gone at once", left() == 0, say())
    -- your own arrest: only Police Supremacy's copy listens to City services
    numbers(YOU)
    local own = load(vh.read_file("arrest.lua"), "=arrest-own")()(vh, {n = n, log = function(text) vh.log("own: " .. text) end, from = "police-supremacy", release = function() end})
    T.later(function() own.stop() end)
    T.emit("own_arrest_state", {state = "coming"}) T.wait(600)
    T.ok("the patrol car is on its way: nothing yet", W.made == 0, say())
    W.cuffed, W.hands = true, HANDS.behind
    T.emit("own_arrest_state", {state = "cuffed"})
    T.ok("City services cuffs you: seen on you", on(4000), say())
    W.cuffed, W.hands = false, HANDS.sides T.ok("free at the station: gone", gone(), say())
  end)

  -- ---- the measurement. A person before you, their back to you and the camera close behind their hands.
  T.case("cuffs: measured on a man, a woman and you", function()
    local T = T.rehearsal and setmetatable({wait = function(ms) T.wait(ms // 5) end}, {__index = T}) or T      -- outside the game nothing has to settle
    local cam, best
    local ok, labs = vh.row_state("Labs", "Enable experimental library spawning")
    if not T.rehearsal and (vh.mission() == true or ok and not labs) then return T.skip("the cuffs", "a mission runs, or SETTINGS > Labs > experimental spawning is off") end
    local function note(what, text) vh.log("cuffs: measured: " .. what .. ": " .. text) T.value(what, text) end
    local function look(ped, front)
      local a = cuffs.arms(ped)
      local at = a and add(a.l, add(a.r, a.l, -1), 0.5) or n("ENTITY::GET_ENTITY_COORDS", ped, false)
      local f = n("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped) or V(0, 1, 0)
      local way = front and 1 or -1
      local eye = add(add(at, f, way * 0.8), V(f.y * 0.3, -f.x * 0.3, 0.35))
      if not cam then
        cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
        n("CAM::SET_CAM_ACTIVE", cam, true)
        n("CAM::SET_CAM_FOV", cam, 40.0)
        n("CAM::SET_CAM_COORD", cam, eye, false)
        n("CAM::POINT_CAM_AT_COORD", cam, at)
        n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
        T.later(function() n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) end)
      end
      n("CAM::SET_CAM_COORD", cam, eye, false)
      n("CAM::POINT_CAM_AT_COORD", cam, at)
    end
    local function shot(ped, name) local a = cuffs.arms(ped) look(ped, a and a.front) T.wait(150) T.shot("cuffs-" .. name) end
    local function hands(ped)
      local a = cuffs.arms(ped)
      return a and string.format("%.1f cm apart, %s, elbows %s, cuffed %s", a.apart * 100, a.front and "in front" or "behind", tostring(a.elbows), tostring(n("TASK::IS_PED_CUFFED", ped))) or "not to be read"
    end
    local function together(ped) local a = cuffs.arms(ped) return a ~= nil and a.apart < 0.26 end
    local function pieces(ped) local o, k = {}, 0 for _, h in ipairs(vh.wears(ped) or {}) do o[h] = true k = k + 1 end return o, k end
    local function person(name, model)
      local at, f = n("ENTITY::GET_ENTITY_COORDS", YOU, false), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", YOU) or V(0, 1, 0)
      local key = vh.find_model(model)
      local ped = key and vh.spawn_ped(key, add(at, f, 3), n("ENTITY::GET_ENTITY_HEADING", YOU) or 0)
      if not ped then T.skip("a " .. name .. " to measure on", "the game made none, is SETTINGS > Labs > experimental spawning on?") return nil end
      T.later(function() vh.delete(ped) end)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
      n("PED::SET_PED_KEEP_TASK", ped, true)
      n("TASK::TASK_STAND_STILL", ped, 120000)
      T.wait(1200)
      return ped
    end
    local function average(ped)
      local sum, k = {left = 0, right = 0, off = 0, square = 0}, 0
      for _ = 1, 4 do
        local m = cuffs.measure(ped)
        if m then k = k + 1 for i in pairs(sum) do sum[i] = sum[i] + m[i] end end
        T.wait(120)
      end
      for i in pairs(sum) do sum[i] = k > 0 and sum[i] / k or 1 end
      return sum, cuffs.measure(ped)
    end
    local function wear(ped, name)                 -- cuffed by the game, then ours -> are they seen
      note(name .. ", arms down", hands(ped))
      local before = pieces(ped)
      local t = vh.ticks()
      -- On you an idle pose went on over CUFF_PED (2026-12-25): it is ended first, and then the game's other way, as in ownarrest.lua of City services.
      if ped == YOU then n("TASK::CLEAR_PED_TASKS", ped, true, false) end
      n("TASK::CUFF_PED", ped)
      if not T.till(ped == YOU and 2500 or 6000, function() return n("TASK::IS_PED_CUFFED", ped) and together(ped) end) and ped == YOU then
        note(name .. ", by CUFF_PED alone", hands(ped))
        n("PED::SET_ENABLE_HANDCUFFS", ped, true, false)
        T.till(3500, function() return together(ped) end)
      end
      note(name .. ", cuffed by the game", string.format("after %.1f s: ", (vh.ticks() - t) / 1000) .. hands(ped))
      local new = 0
      for h in pairs((pieces(ped))) do if not before[h] then new = new + 1 end end
      note(name .. ", what the game itself put on them", string.format("%d new pieces of clothing, something attached %s", new, tostring(n("ENTITY::IS_ENTITY_ATTACHED_TO_ANY_OBJECT", ped))))
      shot(ped, name .. "-without")
      t = vh.ticks()
      cuffs.on(ped)
      local seen = T.till(9000, function() return cuffs.shown(ped) end)
      local _, m = average(ped)
      T.ok("cuffs on a " .. name, seen and m ~= nil and math.max(m.left, m.right) < 0.04, (m and cuffs.words(m) or "none") .. (cuffs.broken and ", " .. cuffs.broken or "") .. string.format(", %.1f s", (vh.ticks() - t) / 1000))
      if m then note(name, cuffs.words(m)) end
      shot(ped, name)
      return seen
    end
    if T.rehearsal then                            -- nobody is here: the person of numbers takes each part
      numbers(nil)
      T.fakeVh("spawn_ped", function(...) local e = someone(...) W.who, W.hands, W.cuffed = e, HANDS.sides, false return e end)
    else                                           -- what is found here stays for the rest of the session
      cuffs.fit.proven, cuffs.fit.tried, cuffs.broken = false, 0, nil
      T.later(function() cuffs.stop() end)
    end

    local man = person("man", "a_m_y_aa_genpop_casual_mixed_mid_00")
    if man and wear(man, "man") then
      for i, set in ipairs(cuffs.SETS) do          -- each way to sit: numbers and a picture; the smallest gap wins and is kept
        cuffs.on(man, {set = i})
        T.till(3000, function() return cuffs.shown(man) end)
        T.wait(250)
        local s, m = average(man)
        if m and cuffs.shown(man) then
          local bad = math.max(s.left, s.right) + (1 - s.square) * 0.03
          note("way to sit " .. i .. ", " .. set.id, string.format("gap %.2f and %.2f cm, square %.2f, %.2f cm from the place asked for; ", s.left * 100, s.right * 100, s.square, s.off * 100) .. cuffs.words(m))
          if not best or bad < best.bad - 0.001 then best = {bad = bad, i = i} end
          shot(man, "sit-" .. i)
        else note("way to sit " .. i .. ", " .. set.id, "not shown, hands " .. hands(man)) end
      end
      cuffs.on(man, {})
      if best then
        cuffs.fit.set = best.i
        vh.store.set("cuffs", {way = cuffs.WAYS[cuffs.fit.way].id, set = cuffs.SETS[best.i].id})
      end
      T.ok("the best way to sit is known", best ~= nil, best and string.format("%s, %.2f cm, by way of \"%s\"", cuffs.SETS[best.i].id, best.bad * 100, cuffs.WAYS[cuffs.fit.way].id))
      T.till(3000, function() return cuffs.shown(man) end)

      n("TASK::CLEAR_PED_TASKS", man, false, false)
      n("TASK::TASK_WANDER_STANDARD", man, 10.0, 0)
      if W then W.speed = 1.4 end
      local looks, seen, widest, worst = 0, 0, 0, 0
      for i = 1, 20 do
        T.wait(200)
        local a, m = cuffs.arms(man), cuffs.measure(man)
        looks, seen = looks + 1, seen + (cuffs.shown(man) and 1 or 0)
        if a then widest = math.max(widest, a.apart) end
        if m then worst = math.max(worst, m.left, m.right) end
        if i == 10 then shot(man, "walking") end
      end
      note("walking", string.format("seen in %d of %d looks, hands up to %.1f cm apart, a ring up to %.1f cm from its arm (the prop is read one picture late)", seen, looks, widest * 100, worst * 100))
      T.ok("walking they stay on", seen >= looks * 0.8, seen .. " of " .. looks)
      n("TASK::CLEAR_PED_TASKS", man, false, false)
      n("TASK::TASK_STAND_STILL", man, 120000)
      if W then W.speed = 0.0 end

      local at = n("ENTITY::GET_ENTITY_COORDS", man, false)
      local car = vh.find_model("sultan") and vh.spawn_vehicle(vh.find_model("sultan"), add(at, n("ENTITY::GET_ENTITY_FORWARD_VECTOR", man) or V(0, 1, 0), 5), 0)
      if car then
        T.later(function() vh.delete(car) end)
        T.wait(800)
        n("PED::SET_PED_INTO_VEHICLE", man, car, 1)
        T.wait(2500)
        local m = cuffs.measure(man)
        note("on the back seat", hands(man) .. ", seen " .. tostring(cuffs.shown(man)) .. (m and ", " .. cuffs.words(m) or ""))
        look(man, true) T.wait(150) T.shot("cuffs-back-seat")
        n("TASK::TASK_LEAVE_ANY_VEHICLE", man, 0, 0) T.wait(2500)
      end
      n("TASK::UNCUFF_PED", man)
      T.ok("taken off: gone", T.till(2500, function() return not cuffs.shown(man) and cuffs.measure(man) == nil end))
    end
    if man then cuffs.off(man) vh.delete(man) end

    local woman = person("woman", "a_f_y_aa_nightlife_casual_mixed_mid_00")
    if woman and wear(woman, "woman") then
      T.need("arrest").stop("the mod is switched off")
      T.ok("the mod is switched off: gone", cuffs.measure(woman) == nil and not cuffs.shown(woman))
      n("TASK::UNCUFF_PED", woman)
    end

    if W then W.who, W.hands, W.cuffed = YOU, HANDS.sides, false end
    T.later(function() n("PED::SET_ENABLE_HANDCUFFS", YOU, false, false) if n("TASK::IS_PED_CUFFED", YOU) then n("TASK::UNCUFF_PED", YOU) end end)
    if wear(YOU, "player") then
      n("PED::SET_ENABLE_HANDCUFFS", YOU, false, false)
      n("TASK::UNCUFF_PED", YOU)
      T.ok("yours come off, too", T.till(2500, function() return not cuffs.shown(YOU) and not n("TASK::IS_PED_CUFFED", YOU) end), hands(YOU))
    end
    cuffs.stop()

    -- The game's other way to cuff somebody. No mod has called it before and nobody knows what its last value means: so it comes last.
    if W then W.who = woman end
    if woman then
      T.wait(500)
      for i, last in ipairs({false, true}) do
        vh.log("cuffs: measured: next SET_ENABLE_HANDCUFFS, true, " .. tostring(last))
        n("PED::SET_ENABLE_HANDCUFFS", woman, true, last)
        T.wait(2000)
        note("SET_ENABLE_HANDCUFFS true, " .. tostring(last), hands(woman))
        shot(woman, "other-way-" .. i)
        n("PED::SET_ENABLE_HANDCUFFS", woman, false, false)
        T.wait(700)
      end
    end
    W = nil
  end)
end
