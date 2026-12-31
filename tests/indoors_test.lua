-- indoors.lua outside the game: somebody of ours in a house whose doors are open, and every way in which that can fail. The player is never moved.
--   lua tests/indoors_test.lua <a folder with inside.lua and indoors.lua>
local function read(name) local f = assert(io.open(arg[1] .. "/" .. name, "rb")) local text = f:read("a") f:close() return text end
local inside, indoors = read("inside.lua"), read("indoors.lua")
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end

-- The house: its door at 0, 0 (the street is south of it), rooms from y = 1 to 12, x from -5 to 5, the floor at 10. The player is entity 1.
local function world(o)
  local w = {now = 100000, me = {x = 0, y = -30, z = 11}, heading = 0, people = {}, pins = {}, logs = {}, prompts = {}, room = 7, box = 7, most = 3, wall = {}, timers = {}, made = 0, free = true, id = 1}
  for k, v in pairs(o or {}) do w[k] = v end
  local function at(e) return e == 1 and w.me or w.people[e] and w.people[e].at end
  local function inHouse(p) return p and p.y > 1 and p.y < 12 and math.abs(p.x) < 5 end
  local N = {
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return at(e) ~= nil end, ["ENTITY::GET_ENTITY_COORDS"] = function(e) local p = at(e) return p and {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::GET_ENTITY_HEADING"] = function() return w.heading end, ["ENTITY::SET_ENTITY_VISIBLE"] = function(e, on) if w.people[e] then w.people[e].shown = on end end,
    ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function(_, e) return not w.people[e].behind end,
    ["INTERIOR::GET_INTERIOR_AT_COORDS"] = function() return w.box end, ["INTERIOR::GET_INTERIOR_FROM_ENTITY"] = function(e) return inHouse(at(e)) and not (w.asleep and e ~= 1) and w.room or 0 end,
    ["INTERIOR::PIN_INTERIOR_IN_MEMORY"] = function(id) w.pins[id] = true end, ["INTERIOR::UNPIN_INTERIOR"] = function(id) w.pins[id] = nil end, ["INTERIOR::IS_INTERIOR_READY"] = function() return true end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function() error("somebody is moved") end, ["ENTITY::FREEZE_ENTITY_POSITION"] = function() error("somebody is held") end,
  }
  local function n(name, ...) return assert(N[name], name)(...) end
  local vh = {native = n, ticks = function() return w.now end, mission = function() return false end, has = function(what) return w.without ~= what end,
    after = function(_, fn) w.timers[#w.timers + 1] = coroutine.create(fn) end, wait = function(ms) coroutine.yield(ms) end,
    doors_near = function() return w.doors or {{x = 0, y = 0, z = 10}} end, road_near = function() return {x = 0, y = -20, z = 10}, 90 end,
    nearby_people = function() local l = {} for e in pairs(w.people) do l[#l + 1] = e end return l end,
    prompt = function(p) w.prompts[#w.prompts + 1] = p return #w.prompts end, note_close = function(id) w.prompts[id] = false end}
  local S = {far = flat, me = function() return 1 end, pos = at, there = function(e) return at(e) ~= nil end, alive = function(e) return at(e) ~= nil end, free = function() return w.free end,
    seen = function(p) return w.eyes and p.y > w.me.y or false end}
  local function many() local c = 0 for _, p in pairs(w.people) do if not p.stranger then c = c + 1 end end return c end
  S.room = function() return w.most - many() end
  S.person = function(p)
    if S.room() < 1 then return nil, "full" end
    if w.nobody then return nil, "spawn" end
    w.made, w.id = w.made + 1, w.id + 1
    local q = {ped = w.id, at = p.at, gone = p.gone, use = p.on_use}
    w.people[w.id] = {at = {x = p.at.x, y = p.at.y, z = p.at.z + (w.drop and w.drop(p.at) or 1)}, behind = w.wall[w.made], shown = true, q = q}
    return q
  end
  S.offer = function(q, text, fn) q.use, q.text = fn, text end
  S.leave = function(q, why) if q.over then return end q.over = true w.people[q.ped] = nil w.left = why if q.gone then q.gone(why, q) end end
  local I = load(inside, "=inside")()(vh, {n = n, log = function() end})
  local D = load(indoors, "=indoors")()(vh, {S = S, I = I, log = function(t) w.logs[#w.logs + 1] = t end})
  D.add("law", {name = "Law firm", x = 0, y = 0, z = 10})
  w.used = 0
  local who = {model = "x", text = "Talk", on_use = function() w.used = w.used + 1 end}
  function w.go(ms, how)                          -- so much time goes by; asked four times a second
    local till = w.now + ms
    while w.now < till do
      w.q = how and D.host("law", who, how) or not how and D.look("law", who) or nil
      for i = #w.timers, 1, -1 do
        local t = w.timers[i]
        if type(t) == "thread" then t = {co = t, at = w.now} w.timers[i] = t end
        if w.now >= t.at then
          local ok, ms2 = coroutine.resume(t.co)
          assert(ok, ms2)
          if coroutine.status(t.co) == "dead" then table.remove(w.timers, i) else t.at = w.now + ms2 end
        end
      end
      w.now = w.now + 250
    end
    return w.q
  end
  w.count = many
  function w.keys() local c = 0 for _, p in ipairs(w.prompts) do if p then c = c + 1 end end return c end
  return w, D
end

local w, D = world()
w.go(5000) expect(w.made == 0 and not w.pins[7], "from outside, at a house nobody knows: nothing is looked for")
w.me = {x = 0, y = 4, z = 11}
local q = w.go(5000)
expect(q and w.made == 1 and w.people[q.ped].shown == true, "inside: somebody stands there, and is seen")
expect(q and q.at.y > 6 and q.at.y < 12 and flat(q.at, w.me) < 5.5, "further in than you, away from the door")
expect(q and q.use ~= nil and D.knows("law"), "with a key, and the spot is kept")
D.drop("law") expect(w.count() == 0 and not next(w.pins), "dropped: gone, nothing kept in memory")
w.me = {x = 0, y = -30, z = 11} q = w.go(5000)
expect(q and w.made == 2 and q.at.y > 6 and w.pins[7], "the next time they stand there already, and the room is asked for")
D.stop() expect(w.count() == 0 and not next(w.pins), "the end: gone, the room is given back")

w = world{me = {x = 0, y = 4, z = 11}, wall = {true, true}}
q = w.go(12000) expect(q and w.made == 3, "behind a wall is no place: the third one is taken")
w = world{me = {x = 0, y = 4, z = 11}, drop = function() return -4 end}
q = w.go(60000) expect(not q and w.made == 4 and w.count() == 0, "no floor anywhere: four tries in one visit, nobody is left behind")
w = world{me = {x = 0, y = 4, z = 11}, drop = function() return 1.8 end}
expect(not w.go(9000), "on a table is no place")
w = world{me = {x = 0, y = 4, z = 11}, box = 9} w.go(5000) expect(w.made == 0, "another house than the one of the map: nobody")
w = world{me = {x = 0, y = 4, z = 11}, box = 0} expect(w.go(5000), "the game does not say which house, but the entrance is near: that is it")
w = world{me = {x = 0, y = 4, z = 11}, free = false} w.go(5000) expect(w.made == 0, "a mission or stars: nobody")
w = world{me = {x = 0, y = 4, z = 11}, most = 0} w.go(5000) expect(w.made == 0, "too many people about: nobody")

w, D = world{me = {x = 0, y = 4, z = 11}} w.go(500) expect(w.count() == 1 and w.people[2].shown == false, "while it is looked whether they stand well, nobody sees them")
w.free = false w.go(3000) expect(w.count() == 0, "a mission begins meanwhile: they are gone")
w, D = world{me = {x = 0, y = 4, z = 11}} w.go(500) D.stop() w.go(3000, {}) expect(w.count() == 0, "the end comes meanwhile: nobody stays")

w, D = world() local both = {inside = true, outside = true, radius = 14}
q = w.go(2000, both) expect(q and q.at.y < 0 and q.at.y > -20 and w.keys() == 1, "from outside: somebody in front of the house, and the key at the entrance")
w.prompts[1].on_use() expect(w.used == 1, "the key works")
w.me = {x = 0, y = 4, z = 11} q = w.go(6000, both)
expect(q and q.at.y > 6 and w.count() == 1 and w.keys() == 0, "you go in: they are inside now, one person, and the key at the entrance is gone")
w.me = {x = 0, y = -30, z = 11} w.go(1000, both) expect(w.count() == 1 and w.keys() == 1, "out again: the key is back, nobody twice")
D.drop("law") expect(w.count() == 0 and w.keys() == 0, "dropped: person and key")
w = world{nobody = true} q = w.go(4000, both) expect(not q and w.keys() == 1 and w.made == 0, "nobody can be made: the key alone")
w = world() q = w.go(4000, {inside = false, outside = false}) expect(not q and w.keys() == 1 and w.made == 0, "switched off: the key alone")
w = world{eyes = true, me = {x = 0, y = -19, z = 11}} w.go(4000, both) expect(w.made == 0 and w.keys() == 1, "not out of thin air before your eyes")
w = world{without = "doors_near", me = {x = 0, y = 4, z = 11}} expect(w.go(9000), "an older menu without doors_near: the way you look")

print(string.format("indoors_test: %s (%d checks)", failed == 0 and "PASS" or "FAIL", checks))
os.exit(failed == 0 and 0 or 1)
