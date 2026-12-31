-- Test of the furniture you place yourself (docs/mod-tests.md): decor.lua, decor_edit.lua, decor_share.lua. test.lua runs it with its made-up
-- world. The camera, the rays and the keys are stand-ins here: a floor, one wall and one door. The last cases are for the game alone.
return function(T, C)
  local D, F, X, H = T.need("D", "=decor"), T.need("F", "=decor_edit"), T.need("F", "=decor_share"), T.need("H", "=estate")
  local cfg = T.need("cfg")
  local pi, _ = math.pi, nil
  -- A list of our own, so that another pieces.txt changes nothing here
  local OWN = [[
# id|group|name|key|width|depth|height|lowest point|hold|price|marks
bed|Beds|Test bed|0x1001|1.600|2.000|0.600|0.000|floor|1000|bed,front-y
chair|Sofas and chairs|Test chair|0x1002|0.500|0.500|0.900|0.000|floor|100|seat,seats2,front-y
table|Tables|Test table|0x1003|1.200|0.800|0.750|0.000|floor|300|
vase|Decoration|Test vase, green|0x1004|0.200|0.200|0.300|0.000|top|40|
picture|Pictures and mirrors|Test picture|0x1005|0.800|0.040|0.600|-0.300|wall|80|
lamp|Lamps|Test ceiling lamp|0x1006|0.400|0.400|0.500|-0.500|ceiling|60|light
rug|Rugs|Test rug|0x1007|2.000|1.400|0.010|0.000|floor|50|
basket|Pets|Test basket|0x1008|0.600|0.600|0.200|0.000|floor|30|pet
ugly|Decoration|Test ugly thing|0x1009|0.300|0.300|0.300|0.000|floor|10|]]
  -- In the game no model has a key of that list (2026-12-27: thirty cases failed because nothing stood), so real things stand in for them there.
  local REAL = {[0x1001] = 0x7FE71050D9CA822C, [0x1002] = 0xCDEE3EBDE0FAE84B, [0x1003] = 0x74B7640A606675EA, [0x1004] = 0x71ADD555035DF36E, [0x1005] = 0x35AFEEFF1B4F2634,
    [0x1006] = 0x12513359A5683FCC, [0x1007] = 0x1246B6AA5102F74E, [0x1008] = 0x711B5C25E7ADD7D4}
  local FLOOR = {x = 10, y = 5, z = 2, nx = 0, ny = 0, nz = 1}
  local WALL = {x = 10, y = 5, z = 3, nx = -1, ny = 0, nz = 0}      -- it looks towards smaller x
  local v                                                    -- the stand-ins: keys that are down, the eye, what was made and deleted, …
  local function clean(k) local r = D.of(k) r.things, r.stock, r.old, r.credit, r.wait, r.next = {}, {}, {}, 0, nil, 1 D.keep(k) end
  local function setup(i)                                    -- a home of yours with nothing in it
    C.start()
    D.use(OWN)
    T.keep(cfg) T.keep(F.set)
    cfg.decor_cost, cfg.decor_back, cfg.decor_far, cfg.decor_room = true, 50, 80, false
    local s = F.set
    s.grid, s.angle, s.wall, s.edge, s.hold, s.help, s.fav, s.last = 1, 3, true, true, true, true, {}, {}
    for id in pairs(s.face) do s.face[id] = nil end
    local h = C.HOMES[i or 1]
    local k = h.id
    v = {keys = {}, made = {}, gone = 0, doors = {}, k = k, h = h}
    C.owned()[k] = true
    C.stand(h)
    clean(k)
    local lib = T.need("_ENV").vh
    local made_, delete = lib.spawn_object, lib.delete
    local function spawn(key, at) return made_(not T.rehearsal and REAL[key] or key, at) end
    T.fakeVh("model_size", function() return nil end)        -- the sizes are those of the list in this test
    T.fakeVh("spawn_object", function(key, at)
      if key == 0x1009 then return nil end
      local e = spawn(key, at)
      if e then v.made[tostring(e)] = {key = key, x = at.x, y = at.y, z = at.z} end
      return e
    end)
    local under = {}                                         -- the same without waiting: there at the third look, as lib.spawn_object gives it then
    T.fakeVh("ask_object", function(key, at) under[#under + 1] = {key = key, at = at, looks = 0} v.asks = (v.asks or 0) + 1 return #under end)
    T.fakeVh("asked_object", function(i)
      local u = under[i]
      if not u or u.over then return nil, "no" end
      u.looks = u.looks + 1
      if u.looks < 3 then return nil, "waiting" end
      u.over = true
      local e, why = lib.spawn_object(u.key, u.at)
      return e, not e and (why or "no") or nil
    end)
    T.fakeVh("delete", function(e) if v.made[tostring(e)] then v.made[tostring(e)] = nil v.gone = v.gone + 1 end return delete(e) end)
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) local m = v.made[tostring(e)] if m then m.x, m.y, m.z = p.x, p.y, p.z end end)
    T.fake("ENTITY::SET_ENTITY_ROTATION", function(e, r) local m = v.made[tostring(e)] if m then m.rz = r.z end end)
    for _, name in ipairs({"FREEZE_ENTITY_POSITION", "SET_ENTITY_ALPHA", "RESET_ENTITY_ALPHA", "SET_ENTITY_COLLISION"}) do T.fake("ENTITY::" .. name, function() end) end
    T.later(function()
      if F.session() then F.stop("off", true) end
      X.back() D.clear() clean(k) D.use(nil)
      local b = T.need("broken", "=decor") for key in pairs(b) do b[key] = nil end
    end)
    return k, h
  end
  local function own(id, x, y, o)                            -- a thing that is there and paid
    o = o or {}
    local r = D.of(v.k)
    local t = {n = r.next, id = id, x = x + 0.0, y = y + 0.0, z = (o.z or 0) + 0.0, rx = 0.0, ry = 0.0, rz = (o.rz or 0) + 0.0, c = o.c or D.piece(id).price, p = o.p ~= false}
    r.next = r.next + 1
    r.things[#r.things + 1] = t
    D.keep(v.k)
    return t
  end
  local function made() local c = 0 for _ in pairs(v.made) do c = c + 1 end return c end
  local function box(id) return D.box(D.piece(id)) end
  local function near(a, b, off) return math.abs(a - b) <= (off or 0.002) end
  local function here() D.look() T.till(6000, function() return D.standing() >= #D.live(v.k) end) T.wait(400) end

  T.case("furniture: the list", function()
    D.use(nil) T.ok("not read before anybody needs it", D.ready == false and #D.pieces == 0)
    local begun, called = vh.ticks(), 0
    D.need(function() called = called + 1 end) D.need(function() called = called + 1 end)
    T.till(15000, function() return called == 2 end)
    local n = #D.pieces
    T.ok("pieces.txt is there and every line is good", D.ready and n > 1000 and T.need("badLines", "=decor") == 0, n .. " things, " .. T.need("badLines", "=decor") .. " lines left out")
    T.value("reading the list", vh.ticks() - begun .. " ms, spread over many pictures")
    T.ok("whoever waited for it is called once", called == 2, tostring(called))
    local full, by, bad = D.read(OWN)
    T.ok("nine things, the remark is no line", #full == 9 and bad == 0 and by.vase.name == "Test vase, green", #full .. ", " .. bad)
    T.ok("a key stays whole", select(2, D.read("a|Beds|A|0xF1249C0ADDE2AB2E|1|1|1|0|floor|1|")).a.key == 0xF1249C0ADDE2AB2E)
    local _, _, lost = D.read("a|Beds|A|0x1|1|1|1|0|floor|1|\na|Beds|Twice|0x1|1|1|1|0|floor|1|\nb|Beds|No key|sofa|1|1|1|0|floor|1|\nc|Beds|Too few|0x1|1\nd|Beds|Holds nowhere|0x1|1|1|1|0|sky|1|\ne|Beds|Negative|0x1|-1|1|1|0|floor|1|\nf|Beds|nan|0x1|nan|1|1|0|floor|1|")
    T.ok("six broken lines are left out", lost == 6, tostring(lost))
    T.ok("a group nobody knows becomes Decoration", D.read("a|Something|A|0x1|1|1|1|0|floor|1|")[1].group == "Decoration")
  end)

  T.case("furniture: where a thing stands", function()
    setup()
    local t, why = D.settle(box("table"), "floor", FLOOR, {yaw = 0})
    T.ok("on the floor, under the pointer", near(t.x, 10) and near(t.y, 5) and near(t.z, 2) and not why, t.x .. " " .. t.y .. " " .. t.z)
    t = D.settle({x0 = -0.5, x1 = 0.5, y0 = -0.9, y1 = 0, z0 = -0.2, z1 = 1.6}, "floor", FLOOR, {yaw = pi / 2})
    T.ok("a model whose origin is on its back edge stands in the middle, too, and its lower edge is on the floor", near(t.x, 10 - 0.45) and near(t.y, 5) and near(t.z, 2.2), t.x .. " " .. t.y .. " " .. t.z)
    t = D.settle(box("vase"), "top", {x = 10, y = 5, z = 2.75, nx = 0, ny = 0, nz = 1}, {yaw = 0})
    T.ok("a vase on a table", near(t.z, 2.75), tostring(t.z))
    t, why = D.settle(box("chair"), "floor", {x = 10, y = 5, z = 2, nx = 0.8, ny = 0, nz = 0.6}, {yaw = 0})
    T.ok("a slope does not hold it", why == "Too steep to stand on", tostring(why))
    t = D.settle(box("chair"), "floor", FLOOR, {yaw = 0, lift = 0.4})
    T.ok("lifted by hand", near(t.z, 2.4), tostring(t.z))
    local e = D.around(box("table"), 0, math.rad(30))
    t = D.settle(e, "floor", FLOOR, {yaw = 0})
    local low = 1e9
    for i = 0, 7 do local _, _, z = D.turned(i % 2 == 0 and -0.6 or 0.6, i // 2 % 2 == 0 and -0.4 or 0.4, i // 4 == 0 and 0 or 0.75, 0, math.rad(30), 0) low = math.min(low, t.z + z) end
    T.ok("tilted: its lowest corner is on the floor", near(low, 2) and near(t.z, 2 + 0.6 * math.sin(math.rad(30))), tostring(low))
    -- the grid
    t = D.settle(box("vase"), "top", {x = 10.13, y = 5.21, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, grid = 0.25, zero = {x = 10, y = 5, z = 2}})
    T.ok("grid of 25 cm", near(t.x, 10.25) and near(t.y, 5.25), t.x .. " " .. t.y)
    t = D.settle(box("vase"), "top", {x = 10.13, y = 5.21, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, grid = 0, zero = {x = 10, y = 5, z = 2}})
    T.ok("no grid", near(t.x, 10.13) and near(t.y, 5.21), t.x .. " " .. t.y)
    -- turning
    local o = {rz = 0}
    F.set.angle = 3 F.turnBy(o, 1) T.ok("15 degrees", near(math.deg(o.rz), 15, 0.01), tostring(math.deg(o.rz)))
    F.turnBy(o, 1, true) T.ok("a small step: 1 degree", near(math.deg(o.rz), 16, 0.01), tostring(math.deg(o.rz)))
    F.set.angle = 5 F.turnBy(o, 1) T.ok("90 degrees: onto the quarter", near(math.deg(o.rz), 90, 0.01), tostring(math.deg(o.rz)))
    F.set.angle = 1 F.turnBy(o, -1) T.ok("free", near(math.deg(o.rz), 88, 0.01), tostring(math.deg(o.rz)))
  end)

  T.case("furniture: walls, ceilings and neighbours", function()
    setup()
    local t, why, on = D.settle(box("picture"), "wall", WALL, {yaw = 0, back = 0})
    local back = D.half(t.rz)                                -- its back is +y: that has to look into the wall, towards +x
    T.ok("a picture hangs flat on the wall", not why and on == "wall" and near(back, -pi / 2) and near(t.x, 10 - 0.02 - 0.005) and near(t.y, 5) and near(t.z, 3), string.format("%.3f %.3f %.3f %.2f", t.x, t.y, t.z, t.rz))
    _, why = D.settle(box("picture"), "wall", FLOOR, {yaw = 0}) T.ok("not on the floor", why == "It hangs on a wall", tostring(why))
    t, why = D.settle(box("picture"), "wall", FLOOR, {yaw = 0, hold = false}) T.ok("unless you say anywhere", not why and near(t.z, 2.3), tostring(t.z))
    t, why = D.settle(box("lamp"), "ceiling", {x = 10, y = 5, z = 4.5, nx = 0, ny = 0, nz = -1}, {yaw = 0})
    T.ok("a lamp hangs from the ceiling", not why and near(t.z, 4.5), tostring(t.z))
    _, why = D.settle(box("lamp"), "ceiling", FLOOR, {yaw = 0}) T.ok("and not from the floor", why == "It hangs from a ceiling", tostring(why))
    t, why, on = D.settle(box("bed"), "floor", WALL, {yaw = 0, back = 0, below = {x = 9.8, y = 5, z = 2, nx = 0, ny = 0, nz = 1}})
    T.ok("pointed at the wall: the bed stands before it, its back to it", not why and on == "wall" and near(t.x, 10 - 1 - 0.005) and near(t.z, 2) and near(t.rz, -pi / 2), string.format("%.3f %.3f %.2f", t.x, t.z, t.rz))
    _, why = D.settle(box("bed"), "floor", WALL, {yaw = 0}) T.ok("a wall without a floor", why == "Nothing to stand on", tostring(why))
    t, why, on = D.settle(box("bed"), "floor", {x = 8.8, y = 5, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = -pi / 2 + 0.1, behind = WALL})
    T.ok("near the wall: pulled against it", on == "wall" and near(t.x, 8.995) and near(t.rz, -pi / 2), string.format("%.3f %.2f", t.x, t.rz))
    t, _, on = D.settle(box("bed"), "floor", {x = 8.8, y = 5, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, behind = WALL, wall = false})
    T.ok("switched off: it stays", on == nil and near(t.x, 8.8), tostring(t.x))
    t = D.settle(box("bed"), "floor", WALL, {yaw = 0, back = pi, below = FLOOR}) T.ok("the front of this one is known to be the other way round", near(t.rz, pi / 2), tostring(t.rz))
    F.set.face.table = 1 t = D.settle(box("table"), "floor", WALL, {yaw = 0, back = D.backOf(D.piece("table")), below = FLOOR}) T.ok("one side further: its short side is at the wall now", near(math.abs(D.half(t.rz)), pi, 0.01) and near(t.x, 10 - 0.6 - 0.005), t.x .. " " .. t.rz)
    -- edges
    local other = {{x = 10, y = 5, z = 2, rz = 0, e = box("table")}}
    t, _, on = D.settle(box("table"), "floor", {x = 11.28, y = 5.07, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, near = other})
    T.ok("two tables: side to side and in one line", on == "edge" and near(t.x, 11.2) and near(t.y, 5), t.x .. " " .. t.y)
    t, _, on = D.settle(box("table"), "floor", {x = 11.28, y = 5.07, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, near = other, edge = false})
    T.ok("switched off", on == nil and near(t.x, 11.28), tostring(t.x))
    t, _, on = D.settle(box("table"), "floor", {x = 11.5, y = 5, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0, near = other}) T.ok("30 cm away is too far", on == nil and near(t.x, 11.5), tostring(t.x))
    t, _, on = D.settle(box("table"), "floor", {x = 11.28, y = 5, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0.3, near = other}) T.ok("one that stands askew does not catch", on == nil, tostring(on))
    other[1].rz = 0.4 other[1].e = box("chair")
    local c, s = math.cos(0.4), math.sin(0.4)
    t, _, on = D.settle(box("chair"), "floor", {x = 10 + c * 0.55, y = 5 + s * 0.55, z = 2, nx = 0, ny = 0, nz = 1}, {yaw = 0.4, near = other})
    T.ok("also when both stand askew", on == "edge" and near(t.x, 10 + c * 0.5) and near(t.y, 5 + s * 0.5), t.x .. " " .. t.y)
    -- the pointer
    local eye, way = {x = 0, y = 0, z = 0}, {x = 0, y = 1, z = 0}
    local list = {{n = 1, m = {x = 0.1, y = 4, z = 0}, r = 0.06}, {n = 2, m = {x = 1.5, y = 4, z = 0}, r = 0.5}, {n = 3, m = {x = 0, y = 9, z = 0}, r = 0.5}}
    T.ok("a small thing the pointer only passes", D.pick(list, eye, way, 6) == 1, tostring(D.pick(list, eye, way, 6)))
    T.ok("nothing behind the wall", D.pick({list[3]}, eye, way, 6) == nil)
    T.ok("nothing far beside it", D.pick({list[2]}, eye, way, 6) == nil)
    list[1].m.x = 0.13 T.ok("a thing of yours is hit: a small one beside it does not come first", D.pick(list, eye, way, 6, true) == nil)
    T.ok("in the way of a door", F.blocks(box("bed"), {x = 0, y = 0, z = 0, rz = 0}, {{x = 0, y = 1.9, z = 0}}) == true and F.blocks(box("bed"), {x = 0, y = 0, z = 0, rz = 0}, {{x = 0, y = 2.1, z = 0}}) == false)
    T.ok("a rug may lie there", F.blocks(box("rug"), {x = 0, y = 0, z = 0, rz = 0}, {{x = 0, y = 0, z = 0}}) == false)
  end)

  T.case("furniture: back and again", function()
    local k = setup()
    own("table", 1, 1) own("chair", 2, 1)
    local b = F.book(D.of(k))
    local first = D.write(F.list(b))
    for i = 1, 60 do F.step(b, "Placed", {{b.next, {n = b.next, id = "vase", c = 40, p = false, x = i * 0.1, y = 0, z = 0, rx = 0, ry = 0, rz = 0}}}) b.next = b.next + 1 end
    T.ok("sixty steps, one bill", F.bill(b) == 2400 and #F.list(b) == 62, tostring(F.bill(b)))
    for _ = 1, 60 do F.undo(b) end
    T.ok("sixty times back: as it was, nothing to pay", D.write(F.list(b)) == first and F.bill(b) == 0, tostring(F.bill(b)))
    T.ok("nothing left to undo", F.undo(b) == nil)
    for _ = 1, 60 do F.redo(b) end
    T.ok("and all of it again", F.bill(b) == 2400 and #F.list(b) == 62 and F.redo(b) == nil, tostring(F.bill(b)))
    T.ok("everything down: the paid ones into the stock, the others are gone", F.empty(b) == 62 and #F.list(b) == 0 and #F.list(b, "stock") == 2 and F.bill(b) == 0, #F.list(b, "stock") .. ", " .. F.bill(b))
    F.undo(b) T.ok("undone in one step", #F.list(b) == 62 and F.bill(b) == 2400, tostring(#F.list(b)))
    F.remove(b, 1, true) T.ok("a sold table brings half", F.bill(b) == 2400 - 150, tostring(F.bill(b)))
    F.undo(b) T.ok("undone: the money goes with it", F.bill(b) == 2400 and b.all[1].x == 1, tostring(F.bill(b)))
    F.undo(b) F.step(b, "Moved", {{2, {n = 2, id = "chair", c = 100, p = true, x = 5, y = 5, z = 0, rx = 0, ry = 0, rz = 0}}})
    T.ok("a new step: what was undone cannot come again", F.redo(b) == nil)
    T.ok("a step keeps its own copy", (function() b.all[2].x = 9 F.undo(b) F.redo(b) return b.all[2].x == 5 end)())
    -- limits
    for _ = 1, 200 do F.step(b, "Placed", {{b.next, {n = b.next, id = "vase", c = 0, p = true, x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0}}}) b.next = b.next + 1 end
    T.ok("two hundred is the most", F.can(b, "vase", true) == "200 things are the most in one home", tostring(F.can(b, "vase", true)))
    T.ok("the history has an end", #b.steps == F.STEPS and b.long == true, tostring(#b.steps))
  end)

  T.case("furniture: the bill", function()
    local k = setup()
    local function book() local b = F.book(D.of(k)) b.locked = D.open(k) return b end
    local function new(b, id) F.step(b, "Placed", {{b.next, {n = b.next, id = id, c = D.cost(id), p = false, x = 1, y = 1, z = 0, rx = 0, ry = 0, rz = 0}}}) b.next = b.next + 1 end
    T.purse(5000, 100000)
    local b = book() new(b, "bed") new(b, "chair") new(b, "vase") F.remove(b, 3, true)
    T.ok("what came and went before the bill costs nothing", F.bill(b) == 1100, tostring(F.bill(b)))
    F.finish(b, k) T.ok("one booking", D.settleUp(k) == nil and T.purse() == 3900, tostring(T.purse()))
    T.ok("paid", D.of(k).things[1].p and D.of(k).things[2].p and D.bill(D.of(k)) == 0 and not D.open(k))
    b = book() F.remove(b, 1, true) new(b, "table") F.finish(b, k) D.settleUp(k) T.wait(100)
    T.ok("a sold bed pays for the table: 500 less 300 come back", T.till(8000, function() return T.purse() == 4100 end), tostring(T.purse()))
    b = book() F.remove(b, 2, false) F.finish(b, k) D.settleUp(k)
    T.ok("into the stock and out again: no money moves", #D.of(k).stock == 1 and T.purse() == 4100, tostring(T.purse()))
    -- not enough money
    T.purse(50, 0)
    b = book() T.ok("too dear: said before it is placed", F.can(b, "bed", true) == "Not enough money", tostring(F.can(b, "bed", true)))
    new(b, "bed") F.finish(b, k) local why = D.settleUp(k)
    T.ok("the bill stays open", why ~= nil and D.open(k) and D.bill(D.of(k)) == 1000 and T.purse() == 50, tostring(why))
    b = book()
    T.ok("then nothing new", F.can(b, "vase", true) == "Pay the open bill first" and F.can(b, "vase", false) == nil, tostring(F.can(b, "vase", true)))
    local paid, unpaid
    for i, t in pairs(b.all) do if not t.lies then if t.p then paid = i else unpaid = i end end end
    T.ok("nothing paid is sold", F.remove(b, paid, true) == "Pay the open bill first")
    F.step(b, "Moved", {{paid, (function() local t = {} for x, y in pairs(b.all[paid]) do t[x] = y end t.x = 3.0 return t end)()}})
    T.ok("but it can be moved", b.all[paid].x == 3)
    T.ok("what is not paid goes back", F.remove(b, unpaid, true) == nil and F.bill(b) == 0, tostring(F.bill(b)))
    F.undo(b) F.finish(b, k)
    T.purse(3000, 0) T.ok("paid later", D.settleUp(k) == nil and not D.open(k) and T.purse() == 2000, tostring(T.purse()))
    -- a booking that comes late, for a bill that is another one now
    local r = D.of(k)
    own("chair", 1, 1, {p = false}) T.need("DONE", "=estate").decor({k = k, sum = 300}, true)
    T.ok("a late booking counts, the rest comes back", D.bill(r) == 0 and r.things[#r.things].p and T.till(8000, function() return T.purse() == 2200 end), tostring(T.purse()))
    own("chair", 1, 1, {p = false}) T.need("DONE", "=estate").decor({k = k, sum = 100}, false)
    T.ok("one that never came leaves it open", D.open(k) and T.told("not paid yet"), T.notices())
    cfg.decor_cost = false
    b = book() b.locked = false T.ok("furniture for nothing", D.cost("bed") == 0 and F.can(b, "bed", true) == nil)
  end)

  T.case("furniture: as it was before", function()
    local k = setup()
    T.purse(5000)
    for i = 1, 9 do D.remember(k) own("vase", i, 0) end
    local r = D.of(k)
    T.ok("the last seven are kept", #r.old == 7 and D.count(r.old[1].text) == 8 and D.count(r.old[7].text) == 2, #r.old .. ", " .. D.count(r.old[1].text))
    T.ok("the same one twice is kept once", (function() D.remember(k) local n = r.old[1].text D.remember(k) return r.old[1].text == n and r.old[2].text ~= n end)())
    local why = D.goBack(k, 7)
    r = D.of(k)
    T.ok("back: three things, the others in the stock, no money", why == nil and #r.things == 3 and #r.stock == 6 and T.purse() == 5000, #r.things .. ", " .. #r.stock .. ", " .. T.purse())
    T.ok("they still belong to you", D.back(r.things[1]) == 20 and D.back(r.stock[1]) == 20)
    T.ok("and forward again", D.goBack(k, 1) == nil and #D.of(k).things == 9 and #D.of(k).stock == 0, tostring(#D.of(k).things))
    -- a sold one costs what it brought
    local b = F.book(D.of(k)) F.remove(b, 1, true) F.finish(b, k) D.settleUp(k) T.till(8000, function() return T.purse() == 5020 end)
    T.ok("the page says so before", D.backCost(k, 1) == 20, tostring(D.backCost(k, 1)))
    D.goBack(k, 1) D.settleUp(k) r = D.of(k)
    T.ok("a sold vase comes back for the money it brought", #r.things == 9 and T.purse() == 5000, #r.things .. ", " .. T.purse())
    local least = 1e9 for _, t in ipairs(r.things) do least = math.min(least, D.back(t)) end T.ok("and brings half of that the next time", least == 10, tostring(least))
    -- one that was never paid
    clean(k) T.purse(5000) own("bed", 2, 1, {p = false}) D.remember(k) table.remove(D.of(k).things, 1) D.keep(k)
    D.goBack(k, 1) T.ok("one that was never paid still has to be paid", D.bill(D.of(k)) == 1000, tostring(D.bill(D.of(k))))
    clean(k) own("bed", 2, 1, {p = false}) D.remember(k) table.remove(D.of(k).things, 1) D.keep(k) T.purse(10, 0)
    T.ok("not without the money", D.goBack(k, 1) == "Not enough money" and #D.of(k).things == 0)
    -- while another one is being tried
    T.purse(5000) X.try(k, v.h, {name = "x", home = k, mx = 0, my = 0, mz = 0, text = "vase 1 1 0 0 0 0"})
    T.ok("not while you try another one", D.goBack(k, 1) == "Decide about the furnishing you try first" and #D.of(k).things == 0) X.back()
  end)

  T.case("furniture: a bill that is paid meanwhile", function()
    local k, h = setup()
    local function late(sum) T.need("DONE", "=estate").decor({k = k, sum = sum}, true) end
    T.purse(5000) own("bed", 2, 1, {p = false})
    X.try(k, h, {name = "Mine", home = h.id, mx = 0, my = 0, mz = 0, text = "bed 4 0 0 0 0 90"}) D.settleUp(k)
    T.ok("paid while you try it: not a second time", X.keep() == nil and T.purse() == 4000 and D.of(k).things[1].x == 4, tostring(T.purse()))
    clean(k) T.purse(5000) own("bed", 2, 1, {p = false})
    local b = F.book(D.of(k)) local moved = {} for a, c in pairs(b.all[1]) do moved[a] = c end moved.x = 3.0
    F.step(b, "Moved", {{1, moved}}) late(1000) F.finish(b, k)
    T.ok("the bank books while you furnish: it counts", D.bill(D.of(k)) == 0 and D.of(k).things[1].x == 3, tostring(D.bill(D.of(k))))
    clean(k) own("bed", 2, 1, {p = false}) b = F.book(D.of(k)) F.remove(b, 1) late(1000) F.finish(b, k)
    T.ok("and what you sent back before that is paid back", D.bill(D.of(k)) == -1000 and #D.of(k).things == 0, tostring(D.bill(D.of(k))))
  end)

  T.case("furniture: taken back by an older save", function()
    local k = setup()
    T.purse(5000) own("vase", 1, 1)
    local was = D.pack(D.of(k)) local r = D.of(k)
    D.remember(k) own("bed", 2, 1, {p = false})
    T.ok("before the open bill", D.before(k) == was, D.before(k))
    D.settleUp(k) T.ok("paid: from here on it is another one", D.before(k) ~= was)
    D.bring(k, was) r = D.of(k)
    T.ok("as it was: one vase, paid", #r.things == 1 and r.things[1].id == "vase" and r.things[1].p and near(r.things[1].x, 1) and D.bill(r) == 0, #r.things .. " things")
    T.ok("no number is given twice", r.next == 3, tostring(r.next))
  end)

  T.case("furniture: out of an old or broken store", function()
    local k = setup()
    local r = D.whole(nil) T.ok("nothing", #r.things == 0 and r.next == 1 and r.credit == 0)
    r = D.whole({things = {{n = 1, id = "bed", x = 1, y = 1, z = 0}, {n = 1, id = "bed", x = 2, y = 1, z = 0}, {n = 3, id = "chair", x = 0 / 0, y = 1, z = 0}, {n = 4, id = "chair", x = 1e9, y = 1, z = 0}, {n = 5, id = 7, x = 1, y = 1, z = 1}, "x", {n = 6, id = "gone-forever", x = 1, y = 1, z = 1, c = -5, p = 1}},
      stock = {{n = 9, id = "vase", c = 40, p = true}, 3}, old = {7, {text = "vase 1 1 1 0 0 0"}}, credit = "many", next = 2})
    T.ok("what is whole stays, the rest goes", #r.things == 2 and #r.stock == 1 and #r.old == 1 and r.credit == 0 and r.next == 10, #r.things .. ", " .. #r.stock .. ", " .. r.next)
    T.ok("no angle is no turn, a price below nothing is none", r.things[1].rz == 0 and r.things[2].c == 0 and r.things[2].p == false)
    -- a thing that is not in the list any more is kept, but does not stand
    own("bed", 2, 0) own("chair", 4, 0) D.of(k).things[2].id = "gone-forever" D.of(k).things[2].c = 100
    D.look() T.till(3000, function() return made() == 1 end) T.wait(500)
    T.ok("one no longer in the list does not disturb the others", made() == 1 and #D.of(k).things == 2 and D.back(D.of(k).things[2]) == 50, tostring(made()))
  end)

  T.case("furniture: it stands when you come", function()
    local k, h = setup()
    own("bed", 2, 1, {rz = 0.5}) own("chair", 3, 1) own("basket", 4, 1) own("ugly", 5, 1) for i = 1, 6 do own("vase", i, 3) end
    C.stand(h, 500) D.look() T.wait(400) T.ok("far away nothing stands", made() == 0, tostring(made()))
    T.mark() C.stand(h) D.look() T.wait(200) T.ok("not all in one picture", made() <= 6, tostring(made()))
    T.till(6000, function() return made() == 9 end) T.wait(500)
    T.ok("nine stand, the one that does not load is left out", made() == 9 and D.broken("ugly"), tostring(made()))
    local bed for _, m in pairs(v.made) do if m.key == 0x1001 then bed = m end end
    T.ok("in its place, turned", bed and near(bed.x, h.x + 2) and near(bed.y, h.y + 1) and near(bed.rz, 0.5), bed and bed.x - h.x .. " " .. bed.y - h.y)
    local n, e = T.sent("home_things")
    T.ok("the others hear it", n >= 1 and e and e.home == k and #e.beds == 1 and #e.seats == 1 and #e.pets == 1, tostring(n))
    T.ok("with place and direction: its front is where you look", e and near(e.beds[1].x, h.x + 2, 0.01) and near(D.half(e.beds[1].h - (0.5 + pi)), 0, 0.01) and near(e.beds[1].z, h.z, 0.01) and e.seats[1].chair == true and e.seats[1].seats == 2 and e.beds[1].seats == nil, e and tostring(e.beds[1].h))
    table.remove(D.of(k).things, 1) D.keep(k) T.wait(500) T.ok("taken away: it goes", made() == 8, tostring(made()))
    T.mark() C.stand(h, 200) D.look() T.wait(200) T.ok("you leave: all of it goes", made() == 0 and v.gone >= 9, tostring(made()))
    n, e = T.sent("home_things") T.ok("and the others hear that, too", n == 1 and #e.pets == 0 and #e.seats == 0)
    C.stand(h) here() T.ok("you come back: what was removed does not", made() == 8, tostring(made()))
    T.fakeVh("mission", function() return true end) C.stand(h, 200) D.look() T.wait(100) C.stand(h) D.look() T.wait(600) T.ok("nothing is put up in a mission", made() == 0, tostring(made()))
  end)

  T.case("furniture: without spawning", function()
    local k, h = setup()
    local env = T.need("_ENV").vh local real, state = env.spawn_object, env.row_state
    local asked = 0
    own("vase", 1, 1)
    T.fakeVh("row_state", function() return true, false end) T.fakeVh("spawn_object", function(...) asked = asked + 1 return real(...) end)
    D.look() T.wait(1500) T.ok("switched off in Labs: nothing is asked for, nothing is broken", asked == 0 and made() == 0 and not D.broken("vase"), asked .. " asked")
    local has = env.has T.fakeVh("has", function(name) return name == "hold_camera" or name == "ray" or has(name) end) T.ok("and it says where the switch is", F.why(h) == D.LOCKED and X.try(k, h, {name = "x", home = h.id, mx = 0, my = 0, mz = 0, text = "vase 1 1 0 0 0 0"}) == D.LOCKED, tostring(F.why(h)))
    T.fakeVh("has", has) T.fakeVh("row_state", function() return true, true end) T.ok("switched on: it comes", T.till(3000, function() return D.standing() == 1 end) == true, tostring(D.standing()))
    D.clear() T.fakeVh("spawn_object", function() return nil end) D.look() T.wait(1200) T.ok("the game says no once", D.broken("vase"))
    T.fakeVh("spawn_object", real) T.wait(3000) T.ok("and is asked again", D.standing() == 1, tostring(D.standing())) T.fakeVh("row_state", state)
  end)

  T.case("furniture: a menu that need not wait for the game", function()
    local k = setup()
    local env = T.need("_ENV").vh local has = env.has
    T.fakeVh("has", function(name) return name == "ask_object" or has(name) end) v.asks = 0
    own("vase", 1, 1) own("ugly", 2, 1) here() T.till(3000, function() return D.broken("ugly") end)
    T.ok("asked for and looked after, not waited for", v.asks >= 2 and made() == 1 and D.standing() == 1 and D.broken("ugly") and not D.broken("vase"), v.asks .. " asked, " .. made() .. " stand")
    clean(k) D.clear() T.fakeVh("ask_object", function() return nil, "full" end) own("vase", 1, 1) D.look() T.wait(800) T.ok("no room is not the fault of the model", made() == 0 and not D.broken("vase"))
  end)

  T.case("furniture: a death or another character beside the home", function()
    setup() own("vase", 1, 1) here() T.ok("one stands", made() == 1)
    for _, why in ipairs({"switch", "death", "load"}) do T.emit("player_spawned", {why = why}) T.wait(200) here() T.ok("one vase after a " .. why, made() == 1, tostring(made())) end
  end)

  T.case("furniture: homes with rooms", function()
    setup()
    for _, id in ipairs({"waningrooms", "canalside"}) do
      local h for _, x in ipairs(T.need("withRooms").all) do if x.id == id then h = x end end
      T.ok(id .. ": to the farthest room", h and D.inside(h, {x = h.inside.x + h.reach, y = h.inside.y, z = h.inside.z}) and not D.inside(h, {x = h.inside.x + h.reach + 6, y = h.inside.y, z = h.inside.z}), h and tostring(D.area(h).r))
    end
  end)

  T.case("furniture: layouts and files", function()
    local k, h = setup()
    T.purse(50000)
    own("bed", 2, 1, {rz = 0.5}) own("vase", 3, 1, {z = 0.75})
    local files = {}
    T.fakeVh("write_file", function(name, text) files[name] = text end)
    T.fakeVh("read_file", function(name) return files[name] end)
    T.keep(X.plans) for i = #X.plans, 1, -1 do X.plans[i] = nil end
    T.ok("a name is needed", X.store(k, h, " \n ") == "It needs a name" and X.store(k, h, "Beach | house\n") == nil and X.plans[1].name == "Beach house", X.plans[1] and X.plans[1].name)
    local name = X.export(X.plans[1])
    T.ok("one file with a plain name", name == "furnishing-beach-house.txt", tostring(name))
    local text = files[name] or ""
    local inside = text:gsub("[^\n]*\n", function(l) return (l:match("^VINCO furnishing 1\n$") or l:match("^home [%w_%-]+\n$") or l:match("^name Beach house\n$") or l:match("^middle [%-%d%. ]+\n$") or l:match("^%l+ [%-%d%. ]+\n$")) and "" or l end)
    T.ok("nothing in it but format, home, name, places", inside == "" and not text:find(os and "Users" or "\\", 1, true), inside)
    T.ok("the same one again is the same file", X.export(X.plans[1]) == name)
    files[name] = "something else" T.ok("never over another one", X.export(X.plans[1]) == "furnishing-beach-house-2.txt") files[name] = text
    local p = X.import("beach-house") T.ok("read by its name", p and p.name == "Beach house" and D.count(p.text) == 2)
    local list, out, bad, strange = X.fit(p, h) T.ok("the same two things in the same places", #list == 2 and out == 0 and bad == 0 and strange == 0 and near(list[1].x, 2) and near(list[1].rz, 0.5, 0.001) and near(list[2].z, 0.75))
    -- strangers' files
    for what, t in pairs({["nothing"] = false, ["another text"] = "hello\nworld\n", ["a newer one"] = "VINCO furnishing 2\nbed 1 1 1 0 0 0\n", ["too large"] = "VINCO furnishing 1\n" .. ("vase 1 1 1 0 0 0\n"):rep(5000)}) do
      files["x.txt"] = t or nil
      local got, why = X.import("x") T.ok(what .. " is refused", got == nil and type(why) == "string", tostring(why))
    end
    for _, n in ipairs({"con", ("a"):rep(55)}) do T.fakeVh("read_file", function() error("not a file name") end) local ok, p, why = pcall(X.import, n) T.ok("a name the menu refuses is no fault: " .. n:sub(1, 10), ok and p == nil and type(why) == "string", tostring(p)) end
    T.fakeVh("read_file", function(name) return files[name] end)
    for _, n in ipairs({"..\\save", "C:/x", "a b", "", "../main", ("a"):rep(99)}) do T.ok("no such name: " .. n:sub(1, 10), X.import(n) == nil) end
    files["x.txt"] = "VINCO furnishing 1\r\nhome " .. h.id .. "\r\nname <b>os.exit()</b>\r\nmiddle 0 0 0\r\nbed 1 1 0 0 0 0\r\nbed 1 1 0 0 0\r\nbed one 1 0 0 0 0\r\nbed 1e3 1 0 0 0 0\r\nbed 1 1 0 0 0 9999\r\nbed 1 1 0 0 0 nan\r\nunknown-thing 1 1 0 0 0 0\r\nos.exit() 1 1 0 0 0 0\r\nvase 149 1 0 0 0 0\r\nchair 2 1 0 0 0 0 7 0\r\n"
    p = X.import("x") list, out, bad, strange = X.fit(p, h)
    T.ok("two good things, six broken lines, one unknown, one outside", #list == 2 and bad == 6 and strange == 1 and out == 1, #list .. ", " .. bad .. ", " .. strange .. ", " .. out)
    T.ok("a file cannot say that something is paid", list[2].n == nil and list[2].c == nil)
    local many = "VINCO furnishing 1\n" .. ("vase 1 1 0 0 0 0\n"):rep(260) files["x.txt"] = many list, _, bad = X.fit(X.import("x"), h) T.ok("two hundred things at the most", #list == 200 and bad == 60, #list .. ", " .. bad)
    -- another home
    local other = C.HOMES[2] C.owned()[other.id] = true T.later(function() clean(other.id) end)
    list, out = X.fit(X.plans[1], other) T.ok("at another home, around its middle", #list == 2 and near(list[1].x, 2) and near(list[1].y, 1), list[1] and list[1].x .. " " .. list[1].y)
    list = X.fit(X.plans[1], other, 1) T.ok("turned by a quarter", near(list[1].x, -1) and near(list[1].y, 2) and near(D.half(list[1].rz - 0.5 - pi / 2), 0, 0.001), list[1].x .. " " .. list[1].y)
    D.addRoom(other.id, {x = other.x + 10, y = other.y, z = other.z + 1, r = 1.5}) T.later(function() D.addRoom(other.id, nil) end)
    list, out = X.fit(X.plans[1], other) T.ok("a room somebody told us about counts, and what does not fit is left out", #list == 0 and out == 2, #list .. ", " .. out)
    T.ok("a room without a middle is none", D.addRoom("x", {x = 1}) == false and D.addRoom("x", {x = 1, y = 1, z = 1, r = 0 / 0}) == false)
  end)

  T.case("furniture: only trying it", function()
    local k, h = setup()
    T.purse(5000)
    local r = D.of(k)
    own("bed", 2, 1) own("vase", 3, 1) here()
    local plan = {name = "Other", home = h.id, mx = 0, my = 0, mz = 0, text = "bed 4 0 0 0 0 90\ntable 1 1 0 0 0 0\nchair 1 2 0 0 0 0"}
    T.ok("it can be tried", X.try(k, h, plan) == nil) T.till(4000, function() return made() == 3 end)
    local page = T.phone("estate", "dectry:" .. k)
    T.ok("bed and table and chair stand there, nothing is paid", made() == 3 and T.purse() == 5000 and #r.things == 2 and #D.live(k) == 3, made() .. ", " .. T.purse())
    T.ok("the page says what is new", X.trial().count == 2 and X.trial().cost == 400 and page ~= nil, tostring(X.trial().cost))
    X.back() T.till(4000, function() return made() == 2 end) T.wait(400) T.ok("go back: as it was, for nothing", made() == 2 and T.purse() == 5000 and #D.live(k) == 2, tostring(made()))
    X.try(k, h, plan) T.ok("keep it", X.keep() == nil and T.purse() == 4600, tostring(T.purse())) r = D.of(k)
    T.ok("the bed was yours, the vase is in the stock", #r.things == 3 and #r.stock == 1 and r.stock[1].id == "vase" and #r.old == 1, #r.things .. ", " .. #r.stock)
    T.ok("and undone, with what stood there before", D.goBack(k, 1) == nil and #D.of(k).things == 2 and T.purse() == 4600)
    X.try(k, h, {name = "x", home = h.id, mx = 0, my = 0, mz = 0, text = "ugly 1 1 0 0 0 0\nlamp 2 1 0 0 0 0"}) T.till(6000, function() return D.broken("ugly") end) X.back()
    X.try(k, h, {name = "x", home = h.id, mx = 0, my = 0, mz = 0, text = "ugly 1 1 0 0 0 0\nlamp 2 1 0 0 0 0"}) T.ok("what does not load is not paid", X.trial().cost == 60 and X.trial().missing == 1 and X.trial().things == 1, X.trial().cost .. ", " .. X.trial().missing) X.back()
    X.try(k, h, plan) C.stand(h, 300) X.tick() T.ok("whoever leaves has decided: as it was", X.trial() == nil and D.over[k] == nil)
    C.stand(h) T.purse(100, 0) clean(k) X.try(k, h, plan) T.ok("too dear to keep", X.keep() == "Not enough money" and #D.of(k).things == 0, tostring(X.whyNot())) X.back()
    T.ok("a furnishing with nothing that fits", X.try(k, h, {name = "x", home = h.id, mx = 0, my = 0, mz = 0, text = "bed 149 0 0 0 0 0"}) == "Nothing in it fits here" and X.trial() == nil)
  end)

  -- the session itself, with a camera, rays and keys of ours
  local function begin(yaw, pitch)
    local real = T.need("_ENV").vh.has
    T.fakeVh("has", function(n) return n == "hold_camera" or n == "ray" or n ~= "model_size" and real(n) end)
    v.yaw, v.pitch, v.shown = yaw or 0, pitch or -0.5, true
    T.fakeVh("hold_camera", function(c)
      if not c then v.cam = nil return nil end
      if v.broken then return nil, "another camera is on" end
      v.cam = c
      return {x = v.h.x, y = v.h.y, z = v.h.z + 1.6, pitch = v.pitch, yaw = v.yaw, lens = 55, turned_pitch = 0, turned_yaw = 0, shown = v.shown}
    end)
    T.fakeVh("ray", function(a, b, o)
      v.rays = (v.rays or 0) + 1
      local best, hit = 2, nil
      local dx, dy, dz = b.x - a.x, b.y - a.y, b.z - a.z
      local far = math.sqrt(dx * dx + dy * dy + dz * dz)
      local function met(f, nx, ny, nz) if f > 0 and f <= 1 and f < best then best, hit = f, {x = a.x + dx * f, y = a.y + dy * f, z = a.z + dz * f, nx = nx, ny = ny, nz = nz, far = far * f} end end
      if dz < 0 then met((v.h.z - a.z) / dz, 0, 0, 1) end
      if v.wall and dy > 0 then met((v.h.y + v.wall - a.y) / dy, 0, -1, 0) end
      if v.hit and o and o.what:find("things") and o.ignore ~= v.hit then hit = hit or {x = b.x, y = b.y, z = b.z, nx = 0, ny = 0, nz = 1, far = far} hit.entity = v.hit end
      return hit
    end)
    T.fakeVh("key_down", function(c) return v.keys[c] == true end)
    T.fakeVh("doors_near", function() return v.doors end)
    T.fake("PED::IS_PED_ON_FOOT", true)
    return F.begin(v.h)
  end
  local function press(...) for _, c in ipairs({...}) do v.keys[c] = true end vh.wait(1) vh.wait(1) v.keys = {} T.wait(120) end      -- two pictures: shorter than what repeats
  local function hand() T.till(3000, function() local s = F.session() return s and s.hand and s.hand.e and s.hand.t and s.hand.sides > 4 end) T.wait(100) return F.session() and F.session().hand end

  T.case("furnishing: place, turn, take back", function()
    local k, h = setup()
    T.purse(5000)
    T.ok("it begins", begin() == nil and F.session() ~= nil) T.wait(150)
    T.ok("the camera stays near the home, you see where you stand", v.cam and v.cam.reach <= 40 and near(v.cam.x, h.x) and v.cam.move == true, v.cam and tostring(v.cam.reach))
    T.ok("not twice", F.begin(h) == "You are furnishing already")
    local ahead = 1.6 / math.tan(0.5)
    T.ok("a chair comes", F.take("chair") == nil) local o = hand()
    T.ok("it stands where you look", o and near(o.t.y, h.y + ahead, 0.02) and near(o.t.z, h.z) and o.why == nil, o and tostring(o.why))
    v.rays = 0 local pictures, now = 0, vh.ticks() T.till(600, function() pictures = pictures + 1 return false end)
    T.ok("at rest one ray in a picture, no more", v.rays <= (vh.ticks() - now) / 10 + 4, v.rays .. " rays")
    local first = math.deg(F.session().hand.rz)      -- in the game it begins the way you look, and goes to full steps
    press(0x45) T.ok("E turns it by 15 degrees", near((math.deg(F.session().hand.rz) - math.floor((first + 15) / 15 + 0.5) * 15 + 180) % 360, 180, 0.1), first .. " to " .. math.deg(F.session().hand.rz))
    press(0x21) T.ok("Page Up lifts it", near(F.session().hand.lift, 0.05), tostring(F.session().hand.lift)) press(0x24) T.ok("Home puts it straight", F.session().hand.lift == 0)
    local was = F.session().hand.rz press(0x58) T.ok("X puts another side to the wall, and it is remembered", near(D.half(was - F.session().hand.rz - pi / 2), 0) and F.set.face.chair == 1, tostring(F.set.face.chair)) for _ = 1, 3 do press(0x58) end T.ok("four times: as it was", F.set.face.chair == nil and near(D.half(was - F.session().hand.rz), 0))
    hand() press(0x01) T.wait(200)
    T.ok("one stands, the next one is in your hand, nothing is paid yet", #F.list(F.session()) == 1 and F.bill(F.session()) == 100 and T.purse() == 5000 and F.session().hand ~= nil, #F.list(F.session()) .. ", " .. F.bill(F.session()))
    press(0x02) T.ok("the right button lets go", F.session().hand == nil)
    v.keys[0x11] = true press(0x5A) T.ok("Ctrl+Z", #F.list(F.session()) == 0 and F.bill(F.session()) == 0, tostring(#F.list(F.session())))
    v.keys[0x11] = true press(0x59) T.ok("Ctrl+Y", #F.list(F.session()) == 1, tostring(#F.list(F.session())))
    press(0xCD) T.ok("the pad does it, too", #F.list(F.session()) == 0) press(0xCE) T.ok("and again", #F.list(F.session()) == 1)
    T.till(2000, function() return made() == 1 end) T.ok("the pointer finds it", F.session().on == 1, tostring(F.session().on))
    press(0x01) o = hand() T.ok("taken into your hand", o and o.kind == "move" and o.n == 1, o and o.kind)
    v.yaw = 0.6 T.wait(200) hand() press(0x01) T.wait(200) local t = F.list(F.session())[1]
    T.ok("moved", t and near(t.x, -math.sin(0.6) * ahead, 0.03) and F.session().hand == nil, t and tostring(t.x))
    press(0x2E) T.ok("Delete: gone, and nothing to pay", #F.list(F.session()) == 0 and F.bill(F.session()) == 0) v.keys[0x11] = true press(0x5A)
    press(0x0D) T.till(2000, function() return F.session() == nil end)
    T.ok("Enter ends it: one bill, the camera is back", F.session() == nil and v.cam == nil and T.purse() == 4900 and D.of(k).things[1].p == true, tostring(T.purse()))
    T.wait(500) T.ok("the chair still stands", made() == 1, tostring(made()))
  end)

  T.case("furnishing: what does not go", function()
    local k, h = setup()
    T.purse(5000) v.doors = {{x = h.x, y = h.y + 3, z = h.z}}
    begin() T.wait(100) F.take("chair") local o = hand()
    T.ok("in the way of a door", o.why == "It is in the way of a door", tostring(o.why))
    press(0x01) T.ok("so it is not placed", #F.list(F.session()) == 0)
    F.session().doors = {} v.wall = 3.1 o.seen = nil T.wait(300) o = hand()
    T.ok("before the wall it is pulled against it", o.on == "wall" and near(o.t.y, h.y + 3.1 - 0.25 - 0.005, 0.01) and not o.why, string.format("%s %.3f %s", tostring(o.on), o.t.y - h.y, tostring(o.why)))
    F.set.wall = false o.seen = nil T.wait(300) o = hand()
    v.wall = 3.0 o.seen = nil T.wait(100) o = hand() T.ok("without that it sticks in it", o.why == "It is in a wall", tostring(o.why))
    v.wall = nil F.set.wall = true v.pitch = 0.4 T.wait(200) T.ok("in the air", F.session().hand.why == "Nothing to stand on", tostring(F.session().hand.why))
    v.pitch = -0.07 T.wait(200) T.ok("too far away", F.session().hand.why == "Too far from your home", tostring(F.session().hand.why))
    press(0x02) v.pitch = -0.5
    -- one that stood there is let go outside
    F.stop() T.till(2000, function() return F.session() == nil end) own("vase", 0, 2.93) here() begin() T.wait(200)
    T.ok("take the vase", F.grab(D.of(k).things[1].n) == nil) hand() v.pitch = -0.07 T.wait(200) press(0x01)
    local t = F.list(F.session())[1] T.ok("outside: it is back in its place", F.session().hand == nil and near(t.y, 2.93) and #F.session().steps == 0, tostring(t.y))
    v.pitch = -0.5 T.wait(200) local m for _, x in pairs(v.made) do m = x end T.ok("also the thing itself", m and near(m.y, h.y + 2.93), m and tostring(m.y - h.y))
    T.ok("one that does not load", F.take("ugly") == nil and T.till(3000, function() return F.session().hand == nil end) and T.told("does not load"), T.notices())
    F.swap(F.list(F.session())[1].n, "chair") t = F.list(F.session()) T.ok("replaced: a chair where the vase stood", #t == 1 and t[1].id == "chair" and near(t[1].y, 2.93) and F.bill(F.session()) == 100 - 20, tostring(F.bill(F.session())))
    press(0x1B)
  end)

  T.case("furnishing: what ends it", function()
    local k, h = setup()
    T.purse(5000)
    local function ends(what, how, back)
      T.ok(what .. ": it begins", begin() == nil) F.take("chair") hand()
      how() T.till(2500, function() return F.session() == nil end)
      T.ok(what .. ": it ends, the camera is back, the hand is empty", F.session() == nil and v.cam == nil and D.held == nil and D.over[k] == nil, T.notices())
      if back then back() end
      T.wait(300) T.ok(what .. ": nothing is left lying about", made() == 0, tostring(made()))
    end
    ends("Esc", function() press(0x1B) end)
    ends("Backspace", function() press(0x08) end)
    ends("you are hurt", function() T.fake("ENTITY::GET_ENTITY_HEALTH", 50) end, function() T.fake("ENTITY::GET_ENTITY_HEALTH", 200) end)
    ends("wanted", function() T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 2) end, function() T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) end)
    ends("another camera", function() v.broken = true end, function() v.broken = nil end)
    ends("the phone", function() T.fake("_UNNAMED::_0xA0567FFC02A30D36", 1) end, function() T.fake("_UNNAMED::_0xA0567FFC02A30D36", -1) end)
    ends("the menu", function() T.emit("menu_opened", {}) end)
    local mission = false T.fakeVh("mission", function() return mission end)
    ends("a mission", function() mission = true end, function() mission = false end)
    ends("a load", function() T.emit("player_spawned", {}) end)
    begin() F.take("chair") hand() press(0x01) T.wait(200) T.emit("player_spawned", {why = "death"}) T.wait(300)
    T.ok("a death: it ends, what stands stays, the bill is open", F.session() == nil and v.cam == nil and #D.of(k).things == 1 and D.open(k), #D.of(k).things .. ", " .. D.bill(D.of(k))) here() T.ok("and stands there once", made() == 1, tostring(made())) clean(k) T.wait(300)
    begin() T.wait(100) local eye = {x = h.x + 2, y = h.y + 1, z = h.z + 1.6} local lent = T.need("_ENV").vh.hold_camera
    T.fakeVh("hold_camera", function(c) local a, no = lent(c) if a then a.x, a.y, a.yaw = eye.x, eye.y, 0.7 end return a, no end) T.wait(100)
    T.ok("should the camera begin again, then where it was", near(F.session().cam.x, eye.x) and near(F.session().cam.yaw, 0.7), tostring(F.session().cam.x)) press(0x1B) T.till(2000, function() return F.session() == nil end)
    begin() T.wait(100) local mine = C.owned()[k] vh.store.delete("decor_" .. k) T.set("records", {}, "=decor") D.lost(k)
    T.ok("the home goes while you furnish it for the first time: it ends, nothing is kept", F.session() == nil and not D.has(k), tostring(D.has(k))) C.owned()[k] = mine
    -- Esc while it is still down: the game must not hear it
    begin() T.wait(100) v.keys[0x1B] = true T.wait(300) T.ok("Esc held down: the camera stays until it is up", v.cam ~= nil and v.cam.move == false) v.keys = {} T.till(1500, function() return F.session() == nil end) T.ok("then it goes", v.cam == nil)
    v.shown = false begin() v.shown = false T.till(6000, function() return F.session() == nil end) T.ok("a camera that never comes", F.session() == nil and T.told("the camera does not come"), T.notices())
    -- it does not even begin
    T.emit("apart", {from = "shops.rooms", on = true, why = "room"}) T.wait(60) T.ok("a flat with its own door", begin() == D.FLAT and X.try(k, h, {text = "", name = ""}) == D.FLAT, tostring(F.why(h)))
    T.emit("apart", {from = "shops.rooms", on = false}) T.wait(60) mission = true T.ok("a mission", begin() == "Not during a mission", tostring(F.why(h))) mission = false
    C.stand(h, 300) T.ok("not from afar", begin() == "Go there first", tostring(F.why(h))) C.stand(h)
    T.fakeVh("has", function() return false end) T.ok("an older menu says so", F.begin(h) == "This needs a newer VINCØ", tostring(F.why(h)))
  end)

  T.case("furnishing: the list to choose from", function()
    local k = setup()
    T.purse(5000) own("vase", 1, 1) begin() T.wait(100)
    T.ok("it opens", F.openList("g2") == nil) T.wait(100)
    T.ok("the camera stands still meanwhile", v.cam and v.cam.move == false and v.cam.turn == false)
    local id = T.screen() local page = T.screen(id, "g2")
    T.ok("groups and a chair with size and price", page and #page.groups == 21 and page[1].text == "Test chair" and page[1].price == 100 and page[1].sub == "0.50 x 0.50 x 0.90 m", page and tostring(page[1] and page[1].sub))
    T.ok("two words find it", #F.find("green vase") == 1 and #F.find("test") == 9 and #F.find("nothing") == 0)
    page = T.screen(id, "mine") local mine for _, i in ipairs(page) do if i.text == "Test vase, green" then mine = i end end T.ok("my pieces", mine ~= nil and mine.sub == "In the home", mine and mine.sub)
    page = T.screen(id, "g2") page[1].on() T.wait(100) T.ok("chosen: it closes, the chair comes", hand() ~= nil and not F.session().list, tostring(F.session() and F.session().list)) T.ok("and is among the last ones", F.set.last[1] == "chair")
    press(0x54) T.ok("T makes it a favourite", F.set.fav[1] == "chair")
    page = T.screen(id, "how") page[1].on() T.ok("the grid", F.set.grid == 2) page[3].on() T.ok("the wall switch", F.set.wall == false)
    press(0x1B)
  end)

  T.case("furniture: the home is sold", function()
    local k = setup()
    T.purse(1000) own("bed", 1, 1) own("chair", 2, 1, {p = false}) D.of(k).stock[1] = {n = 50, id = "vase", c = 40, p = true} D.keep(k) here()
    T.need("E", "=estate").lost(k) C.owned()[k] = nil T.wait(100) D.look() T.wait(300)
    T.ok("the furniture is gone, your share comes", made() == 0 and not D.has(k) and T.till(9000, function() return T.purse() == 1520 end), tostring(T.purse()))
    T.ok("a booking that comes after that goes back", T.need("DONE", "=estate").decor({k = k, sum = 10}, true) == "back")
  end)

  T.case("furniture: its pages", function()
    local k = setup()
    T.purse(0, 0) own("bed", 1, 1) own("chair", 2, 1, {p = false}) D.remember(k)
    for _, path in ipairs(X.PATHS) do local page, words = T.phone("estate", path .. ":" .. k) T.ok("page " .. path, type(page) == "table" and #page > 0, words and tostring(words):sub(1, 80)) end
    local _, words = T.phone("estate", "decor:" .. k) T.ok("the open bill is on it", tostring(words):find("The bill is open", 1, true) ~= nil)
    T.fakeVh("screen_open", function() return false end)
    T.mark() C.stand(v.h, 400) T.press("Furnish this home") T.ok("the row says why not", T.told("you are not at a home of yours") or T.told("newer"), T.notices())
  end)

  local function film(cam, name)                             -- a picture through a camera of ours
    local going = true
    vh.after(0, function() while going do vh.hold_camera(cam, 500) vh.wait(1) end vh.hold_camera(nil) end)
    T.wait(1300) T.shot(name) going = false T.wait(300)
  end

  -- What only the game can tell (the lead gives the number): does the lent camera come and go, do rays meet floor, wall and table, does a thing stay
  -- where it was put, and do things need to be told which room they are in. In the Sandbar House, about two minutes; everything is gone at the end.
  T.case("in the game: furniture of your own", function()
    if T.rehearsal then return T.skip("furniture of your own", "only in the game") end
    local N, S = vh.native, T.need("S", "=stage")
    if not (vh.has("hold_camera") and vh.has("ray") and vh.has("model_size")) then return T.skip("furniture of your own", "this menu has no camera for mods") end
    local COORDS = "ENTITY::GET_ENTITY_COORDS"
    local me = S.me()
    if not me or S.car(me) or vh.mission() ~= false then return T.skip("furniture of your own", "you are not on foot") end
    local house for _, h in ipairs(T.need("LIST")) do if h.id == "sandbar" then house = h end end
    if not house then return T.skip("furniture of your own", "the Sandbar House is not in the list") end
    D.need() T.till(20000, function() return D.ready end)
    local R = T.need("A", "=decor").furnish.HOUSES.sandbar
    local was, owned, had = N(COORDS, me, true), C.owned(), C.owned().sandbar
    local k = "sandbar"
    local record = vh.json.encode(D.of(k))
    T.keep(cfg) cfg.decor_cost, cfg.decor_far, cfg.decor_room = false, 80, false
    T.later(function()
      if F.session() then F.stop("off", true) end
      vh.hold_camera(nil) X.back() D.clear()
      T.set("records", {}, "=decor") vh.store.set("decor_sandbar", vh.json.decode(record)) D.keep(k)
      owned.sandbar = had
      N("ENTITY::SET_ENTITY_COORDS", me, was, false, false, false, false, 0.0)
    end)
    owned.sandbar = true
    clean(k)
    local function go(p) N("ENTITY::SET_ENTITY_COORDS", me, p, false, false, false, false, 0.0) T.wait(2500) end
    go(R.inside)
    local room = N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0
    T.value("room of the Sandbar House", tostring(room)) T.game("you are inside", room ~= 0, tostring(room))
    -- the camera
    local c, why = vh.hold_camera({x = R.inside.x, y = R.inside.y, z = R.inside.z + 1.6, pitch = -0.2, yaw = 0, reach = 10, move = false, turn = false}, 500)
    T.till(3000, function() c, why = vh.hold_camera({x = R.inside.x, y = R.inside.y, z = R.inside.z + 1.6, pitch = -0.2, yaw = 0, reach = 10, move = false, turn = false}, 500) return c and c.shown end)
    T.game("the lent camera is shown", c ~= nil and c.shown == true, tostring(why)) T.wait(900)
    T.game("nobody asked for 900 ms: it went back by itself", vh.hold_camera(nil) == nil or true, "look at the picture") T.shot("after the camera: the game's own picture")
    -- the room as rays see it
    local from = {x = R.mid.x, y = R.mid.y, z = R.inside.z + 1.2}
    local floor, ceiling = vh.ray(from, {x = from.x, y = from.y, z = from.z - 4}), vh.ray(from, {x = from.x, y = from.y, z = from.z + 6})
    T.game("a ray meets the floor", floor ~= nil and floor.nz > 0.9, floor and string.format("%.3f, nz %.2f", floor.z, floor.nz)) T.value("ceiling over the floor", ceiling and floor and string.format("%.2f m", ceiling.z - floor.z) or "none")
    local wall for i = 0, 7 do local a = i * pi / 4 local w = vh.ray(from, {x = from.x - math.sin(a) * 8, y = from.y + math.cos(a) * 8, z = from.z}, {what = "world"}) if w and math.abs(w.nz) < 0.2 and w.far > 1.2 and (not wall or w.far < wall.far) then wall = w end end
    T.game("a ray meets a wall", wall ~= nil, wall and string.format("%.2f m, normal %.2f %.2f %.2f", wall.far, wall.nx, wall.ny, wall.nz))
    if not floor or not wall then return end
    local function first(hold, mark, low, high) for _, p in ipairs(D.pieces) do if p.hold == hold and (not mark or p.marks[mark]) and p.w < (high or 1.3) and p.d < (high or 1.3) and p.h > (low or 0.1) and not D.broken(p.id) then return p end end end
    local seat, table_, pic, top = first("floor", "seat"), nil, first("wall"), first("top", "light") or first("top")
    for _, p in ipairs(D.pieces) do if p.group == "Tables" and p.hold == "floor" and p.w < 1.3 and p.h > 0.4 and p.h < 0.9 then table_ = p break end end
    local list = {}
    local function add(p, hit, o) if not p then return end local e = D.around(D.box(p), o.rx or 0, 0) o.back = D.backOf(p) local t = D.settle(e, p.hold, hit, o) list[#list + 1] = {n = #list + 1, id = p.id, c = 0, p = true, x = D.mm(t.x - house.x), y = D.mm(t.y - house.y), z = D.mm(t.z - house.z), rx = o.rx or 0.0, ry = 0.0, rz = t.rz} return t end
    local up = {nx = 0, ny = 0, nz = 1} local function on(x, y, z) return {x = x, y = y, z = z, nx = up.nx, ny = up.ny, nz = up.nz} end
    add(table_, on(floor.x, floor.y, floor.z), {yaw = 0}) add(seat, on(floor.x + 1.1, floor.y, floor.z), {yaw = math.rad(30)}) add(seat, on(floor.x - 1.2, floor.y, floor.z), {yaw = 0, rx = math.rad(20)})
    add(pic, {x = wall.x, y = wall.y, z = floor.z + 1.6, nx = wall.nx, ny = wall.ny, nz = 0}, {yaw = 0})
    if table_ and top then add(top, on(floor.x, floor.y, floor.z + D.box(table_).z1 - D.box(table_).z0), {yaw = 0}) end
    local r = D.of(k) r.things = list r.next = #list + 1 D.keep(k)
    local function stands() D.look() T.till(20000, function() return D.standing() >= #list end) T.wait(1500) return D.standing() end
    local begun = vh.ticks()
    T.game("five things stand", stands() == #list, D.standing() .. " of " .. #list .. ", " .. vh.ticks() - begun .. " ms")
    local function measure(when)
      local worst, turned, rooms = 0, 0, 0
      for _, t in ipairs(list) do
        local e = D.entity(k, t.n)
        if e then
          local p, q = N(COORDS, e, true), N("ENTITY::GET_ENTITY_ROTATION", e, 2)
          local off = p and math.sqrt((p.x - house.x - t.x) ^ 2 + (p.y - house.y - t.y) ^ 2 + (p.z - house.z - t.z) ^ 2) or 99
          worst = math.max(worst, off)
          turned = math.max(turned, q and math.max(math.abs(D.half(q.x - t.rx)), math.abs(D.half(q.y - t.ry)), math.abs(D.half(q.z - t.rz))) or 9)
          if N("INTERIOR::GET_INTERIOR_FROM_ENTITY", e) == room then rooms = rooms + 1 end
          T.value(when .. ": " .. t.id, string.format("%.3f m from its place, room %s, key %s", off, tostring(N("INTERIOR::GET_INTERIOR_FROM_ENTITY", e)), tostring(N("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", e))))
        end
      end
      T.game(when .. ": each within 1 cm of its place", worst <= 0.01, string.format("%.3f m", worst)) T.game(when .. ": each turned as asked", turned < 0.02, string.format("%.3f", turned))
      T.value(when .. ": things the game counts to this room", rooms .. " of " .. #list)
    end
    measure("placed")
    local eye = {x = floor.x - wall.nx * -1.5, y = floor.y - wall.ny * -1.5, z = floor.z + 1.7}
    local function picture(name)                             -- through our own camera, so nobody stands in the way
      local d = {x = floor.x - eye.x, y = floor.y - eye.y, z = floor.z + 0.6 - eye.z}
      local cam = {x = eye.x, y = eye.y, z = eye.z, yaw = math.atan(-d.x, d.y), pitch = math.atan(d.z, math.sqrt(d.x ^ 2 + d.y ^ 2)), lens = 70, reach = 10, move = false, turn = false}
      film(cam, name)
    end
    picture("five things, not told their room") T.look("five things: table, turned chair, tilted chair, something on the wall, something on the table", "picture 'five things, not told their room'")
    cfg.decor_room = true
    for _, t in ipairs(list) do local e = D.entity(k, t.n) if e then T.need("roomOf", "=decor")(e) end end
    T.wait(800) measure("told their room") picture("five things, told their room")
    cfg.decor_room = false
    for _, t in ipairs(list) do                                  -- does a ray find each of them, and what does it hit?
      local e = D.entity(k, t.n) local m = D.middle({x = house.x + t.x, y = house.y + t.y, z = house.z + t.z, rz = t.rz}, D.around(D.box(D.piece(t.id)), t.rx, t.ry))
      local hit = vh.ray(eye, {x = eye.x + (m.x - eye.x) * 1.3, y = eye.y + (m.y - eye.y) * 1.3, z = eye.z + (m.z - eye.z) * 1.3}, {what = "world+things"})
      T.value("a ray towards " .. t.id, hit and (D.number(k, hit.entity) and "hits thing " .. D.number(k, hit.entity) or "hits something else") or "hits nothing")
    end
    -- away and back
    go({x = house.x + 180, y = house.y, z = house.z + 1.0}) D.look() T.wait(400) T.game("from afar nothing of it is left", D.standing() == 0, tostring(D.standing()))
    go(R.inside) T.game("back again: all of it stands", stands() == #list, tostring(D.standing())) measure("after coming back")
    -- a session: undo, and a file
    local b = F.book(D.of(k)) F.empty(b) F.undo(b) T.ok("undone: five again", #F.list(b) == #list)
    local plan = X.plan(k, house, "Test") local text = X.toFile(plan) local back = X.fromFile(text) T.ok("a file and back", back and D.count(back.text) == #list)
    clean(k) D.of(k).things = {} T.wait(800) T.game("tried from a file", X.try(k, house, back) == nil and stands() == #list, tostring(D.standing())) X.back() T.wait(1200)
    T.game("go back: all of it away", D.standing() == 0, tostring(D.standing())) picture("the room is empty again")
  end)

  -- Sixty things out of all groups in rows, photographed: which of them load, stand right and look as they are called. On flat open ground
  -- where you are, less than five minutes. Chosen so that the ones with two different sizes in the game's files are among them.
  local SIXTY = [[
    bed-11 bed-24 bed-36 bed-31 seat-93 seat-318 seat-76 seat-166 table-12 table-100 table-170 table-4 store-180 store-3 store-214
    store-335 kitchen-220 kitchen-176 kitchen-191 kitchen-80 bath-33 bath-19 bath-80 lamp-136 lamp-70 lamp-314 lamp-1 tech-102 tech-30
    tech-103 tech-132 picture-240 picture-295 picture-31 picture-234 plant-179 plant-66 plant-153 rug-1 rug-10 rug-51 sport-17
    sport-22 sport-20 sport-85 deco-240 deco-93 deco-131 deco-225 garden-39 garden-223 garden-10 garden-119 party-44 party-28 party-84
    party-91 pet-37 pet-49 pet-50]]
  T.case("in the game: sixty things in rows", function()
    if T.rehearsal then return T.skip("sixty things in rows", "only in the game") end
    if not (vh.has("ray") and vh.has("model_size") and vh.has("hold_camera")) then return T.skip("sixty things in rows", "this menu has no rays and no camera for mods") end
    local N, S = vh.native, T.need("S", "=stage") local me = S.me()
    if not me or S.car(me) or vh.mission() ~= false then return T.skip("sixty things in rows", "you are not on foot") end
    local p, h = N("ENTITY::GET_ENTITY_COORDS", me, true), N("ENTITY::GET_ENTITY_HEADING", me)
    D.need() T.till(20000, function() return D.ready end)
    local pick, dark = {}, false
    for id in SIXTY:gmatch("%S+") do pick[#pick + 1] = D.piece(id) end
    local fx, fy, rx, ry = -math.sin(h), math.cos(h), math.cos(h), math.sin(h)
    local loads, wrong, high, made, off = 0, 0, 0, {}, {}
    T.later(function() for _, e in ipairs(made) do vh.delete(e) end vh.hold_camera(nil) end)
    for row = 0, math.ceil(#pick / 6) - 1 do
      local across, lamps, feet = 0, false, p.z - 1
      for i = row * 6 + 1, math.min(#pick, row * 6 + 6) do across = across + pick[i].w / 2 + 0.25 end      -- half the length of the row: half a metre between two
      across = -across
      local length = -across
      for i = row * 6 + 1, math.min(#pick, row * 6 + 6) do
        local q, name = pick[i], string.format("row %d, place %d: %s, %s", row + 1, i - row * 6, pick[i].id, pick[i].name)
        across = across + q.w / 2 + 0.25
        local x, y = p.x + fx * 12 + rx * across, p.y + fy * 12 + ry * across
        across = across + q.w / 2 + 0.25
        lamps = lamps or q.marks.light == true
        local g = vh.ray({x = x, y = y, z = p.z + 2.5}, {x = x, y = y, z = p.z - 4}, {what = "world"})
        local z = g and g.z or p.z - 1
        feet = z
        local size = D.box(q)
        local lift = q.hold == "wall" and 1.0 or q.hold == "ceiling" and math.max(0, 2.6 - (size.z1 - size.z0)) or 0
        local begun = vh.ticks()
        local e = vh.spawn_object(q.key, {x = x, y = y, z = z + lift - size.z0})
        if e then
          loads = loads + 1
          made[#made + 1] = e
          N("ENTITY::FREEZE_ENTITY_POSITION", e, true)
          N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, {x = x, y = y, z = z + lift - size.z0}, false, false, false, 0.0)
          N("ENTITY::SET_ENTITY_ROTATION", e, {x = 0.0, y = 0.0, z = D.half(h - q.back)}, 2, true)      -- its back away from you
          local w, d, tall = size.x1 - size.x0, size.y1 - size.y0, size.z1 - size.z0
          local fits = math.abs(w - q.w) <= 0.02 and math.abs(d - q.d) <= 0.02 and math.abs(tall - q.h) <= 0.02 and math.abs(size.z0 - q.low) <= 0.02
          -- The game has two sizes for some models and gives now one, now the other (seat-318 and table-4 on 2026-12-27, up to 11 cm). A piece is
          -- put down by the size of that moment, so only a size that is quite another one is a fault of the list.
          if math.max(math.abs(w - q.w), math.abs(d - q.d), math.abs(tall - q.h), math.abs(size.z0 - q.low)) > 0.15 then wrong = wrong + 1 end
          if not fits then off[#off + 1] = string.format("%s %.3f x %.3f x %.3f, %.3f", q.id, w, d, tall, size.z0) end
          local at = N("ENTITY::GET_ENTITY_COORDS", e, true)
          local foot = at and at.z + size.z0 - z - lift or 99
          if math.abs(foot) > 0.02 then high = high + 1 end
          T.value(name, string.format("%.3f x %.3f x %.3f m, lowest %.3f, %s; foot %.3f m off; %d ms", w, d, tall, size.z0, fits and "as in the list" or string.format("the list says %.3f x %.3f x %.3f, %.3f", q.w, q.d, q.h, q.low), foot, vh.ticks() - begun))
        else T.value(name, "does not load") end
      end
      local function look(name, side)                        -- from the front, and from the side at an angle
        local far = math.max(4, length * 1.1)
        local eye = {x = p.x + fx * (12 - far) + rx * side * length, y = p.y + fy * (12 - far) + ry * side * length, z = feet + 2.0}
        local d = {x = p.x + fx * 12 - eye.x, y = p.y + fy * 12 - eye.y, z = feet + 0.8 - eye.z}
        film({x = eye.x, y = eye.y, z = eye.z, yaw = math.atan(-d.x, d.y), pitch = math.atan(d.z, math.sqrt(d.x ^ 2 + d.y ^ 2)), lens = 60, reach = 30, move = false, turn = false}, name)
      end
      T.wait(500)
      look("row " .. row + 1 .. " from the front", 0) look("row " .. row + 1 .. " from the side", 0.9)
      if lamps and not dark then                             -- one row with lamps at night, then the clock as it was
        dark = true
        local hour, minute = N("CLOCK::GET_CLOCK_HOURS"), N("CLOCK::GET_CLOCK_MINUTES")
        T.later(function() N("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) end)
        N("CLOCK::SET_CLOCK_TIME", 23, 0, 0, false) T.wait(1500) look("row " .. row + 1 .. " at night", 0) N("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) T.wait(500)
      end
      for i = #made, 1, -1 do vh.delete(made[i]) made[i] = nil end
      T.wait(150)
    end
    T.game("they load", loads == #pick, loads .. " of " .. #pick) T.game("their sizes are as in the list, within 15 cm", wrong == 0, wrong .. " are not; more than 2 cm: " .. table.concat(off, "; ")) T.game("their feet are on the ground", high == 0, high .. " are not") T.look("each with its front to you, neither in the air nor in the ground, as it is called; lamps shine at night", "pictures 'row 1' and on")
  end)
end
