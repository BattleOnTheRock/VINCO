-- Test of rooms.lua (docs/mod-tests.md): homes with rooms to walk into, when they are for sale and when not, their doors; and the tour, which
-- goes to every one of them in the game and measures what rooms.txt only reckons. test.lua runs it with its made-up world.
-- The tour, one line a home: "row" is what belongs into the table (before the door | behind it | metres to the farthest door), then how it
-- was found. Verdicts: ROOMS (you stand in a room and can walk out), DOOR SHUT (rooms, but no way through the door), NO FLOOR, NO ROOM,
-- NO GROUND (before the door), NOT LOADED, HOSTILE (somebody attacked, you left at once), STORY (the story keeps a place there shut).
return function(T, C)
  local LIST, R, cfg = T.need("LIST"), T.need("withRooms"), T.need("cfg")
  local SWITCH = "Homes with rooms, in testing"
  local function row(id) for _, h in ipairs(R.all) do if h.id == id then return h end end error("no line " .. id) end
  local function listed(id) for _, h in ipairs(LIST) do if h.id == id then return true end end return false end
  local function sold(id) for _, h in ipairs(T.need("E", "=estate").forSale()) do if h.id == id then return true end end return false end
  local function round() for _ = 1, #R.rows do R.tick() end end     -- the seconds until every one of them was asked for
  local function world(shut)                                         -- shut: the home beside which the story keeps a place shut
    C.start(true)
    T.fakeVh("places_near", function(x, y) local at = shut and shut() if at and math.abs(at.x - x) < 25 and math.abs(at.y - y) < 25 then return {{id = 1, x = at.x, y = at.y, z = at.z, far = 1, shut = true}} end return {} end)
    T.later(function() T.toggle(SWITCH, false) R.tick() end)
  end

  C.panelCase("homes with rooms: the table", function()
    local ids, bad, count = {}, {}, {open = 0, testing = 0, dark = 0, look = 0, guarded = 0, story = 0}
    for _, h in ipairs(LIST) do ids[h.id] = true end
    for _, h in ipairs(R.all) do
      count[h.state] = count[h.state] + 1
      if ids[h.id] and not C.owned()[h.id] then bad[#bad + 1] = h.id .. " twice" end ids[h.id] = true
      local step = math.sqrt((h.x - h.inside.x) ^ 2 + (h.y - h.inside.y) ^ 2)
      if step < 2 or step > 5 or math.abs(h.z - h.inside.z) > 1 or h.reach < 5 or h.reach > 40 then bad[#bad + 1] = h.id .. ": the step through the door" end
      if h.state == "testing" or h.dark or h.open then
        if not (h.price >= (h.kind == "trailer" and 4000 or 24000) and h.price <= 980000 and h.size > 10 and h.rooms > 0) then bad[#bad + 1] = h.id .. ": price or size" end
        for _, o in ipairs(LIST) do if o ~= h and not o.land and math.abs(o.x - h.x) < 25 and math.abs(o.y - h.y) < 25 then bad[#bad + 1] = h.id .. " at " .. o.id end end
      elseif h.price ~= 0 then bad[#bad + 1] = h.id .. " has a price" end
    end
    T.ok("every line is whole, none stands where we sell already", #bad == 0 and count.testing + count.dark >= 20, table.concat(bad, ", "))
    T.ok("those of the story are on record", count.story >= 5 and not sold("story_keylento") and not sold("story_watson"), count.story)
  end)

  C.panelCase("homes with rooms: only with the switch, and gone with it", function()
    world() T.toggle(SWITCH, false)
    round() local before = #LIST
    local open = 0 for _, h in ipairs(R.ready) do if sold(h.id) then open = open + 1 end end
    T.ok("off: those walked into in the game are for sale, the others are nowhere", open == #R.ready and open == 6 and not listed("lentobay"), open)
    T.toggle(SWITCH, true) T.ok("on: not before the game was asked", not listed("lentobay"))
    round() T.ok("then all of them", #LIST == before + #R.rows - #R.ready and sold("lentobay"), #LIST - before)
    T.ok("none that is guarded, bare or of the story", not listed("look_starfish") and not listed("look_leaf") and not listed("story_boat"))
    T.need("placeMarks")() C.use("h:lentobay", "Remember it")
    T.need("E", "=estate").view(row("lentobay")) T.ok("a viewing", T.need("E", "=estate").viewing ~= nil)
    T.toggle(SWITCH, false)
    T.ok("off again: all gone but those, the viewing with them", #LIST == before and T.need("E", "=estate").viewing == nil, #LIST)
    T.need("placeMarks")() T.need("E", "=estate").tick(vh.ticks()) T.wait(50)
    T.ok("the app goes on without it", #C.phone("fav") >= 0 and T.need("E", "=estate").forSale() ~= nil)
  end)

  C.panelCase("homes with rooms: the story comes first", function()
    local at = row("canalside")
    world(function() return at end) T.toggle(SWITCH, true) round()
    T.ok("a place there is kept shut: not for sale, the others are", not sold("canalside") and sold("lentobay"))
    at = nil round() T.ok("once the story lets go", sold("canalside"))
    at = row("canalside") round() T.ok("and shut again: gone", not sold("canalside"))
    T.fakeVh("places_near", function() return nil end) round()
    T.ok("no answer: none of them", not sold("lentobay"))
    T.fakeVh("places_near", function() return {} end) round() C.w().mission = true
    T.fakeVh("places_near", function() return nil end) round()
    T.ok("in a mission nothing is asked and nothing changes", sold("lentobay"))
  end)

  C.panelCase("homes with rooms: bought, and yours without the switch", function()
    world() T.toggle(SWITCH, true) round() T.purse(0, 200000)
    local h = row("lentobay") C.stand(h) C.use("h:lentobay", "Pay in full") C.settled()
    T.ok("bought for its price", C.owned().lentobay ~= nil and T.need("paid").lentobay == h.price, "paid $" .. tostring(T.need("paid").lentobay))
    T.toggle(SWITCH, false) R.tick()
    T.ok("off: it stays yours", listed("lentobay") and T.says("Your homes") == "1" and not listed("canalside"), T.says("Your homes"))
    T.ok("the keys wait at the door: nobody is sent to a spot nobody stood on", T.need("arrival")(h) == nil)
    T.need("lose")(h) R.tick() T.ok("sold: it is gone", not listed("lentobay"))
  end)

  C.panelCase("homes with rooms: the doors", function()
    world() local w, h = C.w(), row("lentobay")
    local function soon() for _ = 1, 2 do T.set("doorAt", 0, "=estate") T.need("E", "=estate").tick(vh.ticks()) T.wait(60) end end
    w.doors = {{id = 71, x = h.x + 1, y = h.y + 1, z = h.z, locked = true, lockable = true}, {id = 72, x = h.x + 30, y = h.y, z = h.z, locked = true, lockable = true}}
    C.stand(h) soon() T.ok("not yours: shut", w.doors[1].locked)
    C.owned().lentobay = true T.need("doors").lentobay = {x = h.x, y = h.y, z = h.z} R.tick() soon()
    T.ok("yours: open, the neighbour's stays shut", not w.doors[1].locked and w.doors[2].locked)
    T.ok("an open door needs no other way in", R.way(h) == nil)
    w.mission = true soon() T.ok("in a mission it is as the game has it", w.doors[1].locked and R.way(h) == nil)
    w.mission = false w.stuck = true soon()
    T.ok("a door that stays shut: Go inside", R.way(h) == "Go inside", tostring(R.way(h)))
    local put
    T.fake("PHYSICS::ACTIVATE_PHYSICS", function() end) T.fake("ENTITY::SET_ENTITY_VELOCITY", function() end)
    R.through(h) T.till(9000, function() return not T.need("busy") and w.went ~= nil end) put = w.went or {}
    T.ok("you stand behind the door", put.x == h.inside.x and put.y == h.inside.y, tostring(put.x))
    w.inside, w.went = 9, nil T.ok("and out again", R.way(h) == "Go outside")
    R.through(h) T.till(9000, function() return not T.need("busy") and w.went ~= nil end) put = w.went or {}
    T.ok("before the door", put.x == h.x and put.y == h.y, tostring(put.x))
    w.inside, w.stuck = 0, nil C.owned().lentobay = nil soon() R.tick()
    T.ok("sold: the lock is given back", w.doors[1].locked)
  end)

  -- ---------------------------------------------------------------------------------------------------- the tour
  local WATCH, MOST = 20000, 268000                                  -- how long you stay inside for the stars; no new home begins once this is near
  local function N(...) return vh.native(...) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function made(places)                                        -- without the game: by turns a home that is fine, locked, deaf, without floor, without room, with enemies
    local at, goal, doors, held, free, fall = {x = 9000, y = 9000, z = 1}, nil, {}, false, false, 0
    local M, enemy = {doors = doors, was = {}}, vh.native("PLAYER::PLAYER_PED_ID")
    for i, h in ipairs(places) do
      local kind = (i - 1) % 6
      M[h.id] = ({[0] = "ROOMS", "ROOMS", "DOOR SHUT", "NO FLOOR", "NO ROOM", "HOSTILE"})[kind]
      doors[i] = {id = i, x = (h.x + h.inside.x) / 2, y = (h.y + h.inside.y) / 2, z = h.z, open = 0.0, locked = kind == 1 or kind == 2, lockable = true, deaf = kind == 2, h = h, kind = kind}
      M.was[i] = doors[i].locked
    end
    local function here() for _, d in ipairs(doors) do if flat(at, d.h) < 12 then return d, flat(at, d.h.inside) < flat(at, d.h) end end end
    T.fakeVh("mission", function() return false end) T.fakeVh("places_near", function() return {} end)
    T.fakeVh("nearby_people", function() local d, inside = here() return d and inside and d.kind == 5 and {enemy} or {} end)
    T.fakeVh("doors_near", function(x, y, _, r)
      local l = {} for _, d in ipairs(doors) do local far = flat(d, {x = x, y = y}) if far <= r then l[#l + 1] = {id = d.id, x = d.x, y = d.y, z = d.z, far = far, open = d.open, locked = d.locked, lockable = d.lockable} end end
      table.sort(l, function(a, b) return a.far < b.far end) return l
    end)
    T.fakeVh("door_lock", function(id, on) if not doors[id].deaf then doors[id].locked = on end return true, "asked" end)
    T.fake("ENTITY::GET_ENTITY_COORDS", function()
      local d, inside = here()
      if goal and d and not d.locked then at, goal = {x = goal.x, y = goal.y, z = at.z}, nil end
      return {x = at.x, y = at.y, z = at.z - (d and inside and d.kind == 3 and not held and 8 or 0)}
    end)
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(_, p) at, goal = {x = p.x, y = p.y, z = p.z}, nil end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) held = on end) T.fake("ENTITY::SET_ENTITY_HEADING", function() end) T.fake("ENTITY::GET_ENTITY_HEADING", 0.0)
    T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", function() end)
    T.fake("ENTITY::SET_ENTITY_INVINCIBLE", function(_, on) M.safe = on end) T.fake("ENTITY::SET_ENTITY_VELOCITY", function() end) T.fake("PHYSICS::ACTIVATE_PHYSICS", function() end)
    T.fake("PED::IS_PED_ON_FOOT", true) T.fake("PED::IS_PED_IN_COMBAT", function(p) return p == enemy end) T.fake("PED::GET_RELATIONSHIP_BETWEEN_PEDS", function(p) return p == enemy and 5 or 3 end)
    T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() end)
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() local d, inside = here() return d and inside and d.kind ~= 4 and 100 + d.id or 0 end)
    T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(_, p) goal = p end) T.fake("TASK::CLEAR_PED_TASKS", function() goal = nil end)
    T.later(function() if M.safe ~= false or flat(at, {x = 9000, y = 9000}) > 1 then T.fail("not put back") end end)      -- after the tour has cleaned up
    return M
  end

  local function tour(name, places)
    T.case("homes with rooms, for real: " .. name, function()
      local world = T.rehearsal and made(places) or nil
      local vh = T.need("_ENV").vh                                   -- the one the made-up world stands in for
      local me = N("PLAYER::PLAYER_PED_ID")
      local watch = T.rehearsal and 300 or WATCH
      local function pos() return N("ENTITY::GET_ENTITY_COORDS", me, true) end
      local function stars() return N("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0 end
      local function hold(on) N("ENTITY::FREEZE_ENTITY_POSITION", me, on) end
      local function room() return N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0 end
      if not me or vh.mission() ~= false or not N("PED::IS_PED_ON_FOOT", me) or stars() > 0 then return T.skip("the tour", "not in a mission, in a vehicle or with stars") end
      local start = pos()
      if not vh.has("doors_near") or not vh.doors_near(start.x, start.y, start.z, 5) then return T.skip("the tour", "the list of doors cannot be read") end
      local way, began, unlocked = N("ENTITY::GET_ENTITY_HEADING", me) or 0.0, vh.ticks(), {}
      -- Put down and let go. The ground has to be loaded first: without it you would fall. -> loaded, how far you sank, where you are
      local function put(p, look, most)
        hold(true)
        N("STREAMING::REQUEST_COLLISION_AT_COORD", p)
        N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, p, false, false, false, 0.0)
        if look then N("ENTITY::SET_ENTITY_HEADING", me, look) end
        T.wait(300)
        if T.till(most, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == true end) ~= true then return false, 0, pos() end
        T.wait(500)
        hold(false) N("PHYSICS::ACTIVATE_PHYSICS", me) N("ENTITY::SET_ENTITY_VELOCITY", me, {x = 0.0, y = 0.0, z = -0.5})
        T.wait(900)
        local q = pos()
        if math.abs(p.z - q.z) > 3 then hold(true) end               -- no floor: not a metre further
        return true, p.z - q.z, q
      end
      local function doorNow(d) for _, o in ipairs(vh.doors_near(d.x, d.y, d.z, 4) or {}) do if o.id == d.id then return o end end end
      local function lock(d, on)
        vh.door_lock(d.id, on, true)
        return T.till(1500, function() local o = doorNow(d) return o ~= nil and o.locked == on end) == true
      end
      T.later(function()
        N("TASK::CLEAR_PED_TASKS", me, false, false)
        for _, d in pairs(unlocked) do vh.door_lock(d.id, true, true) end
        if stars() > 0 then N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
        put(start, way, 8000) hold(false)
        N("ENTITY::SET_ENTITY_INVINCIBLE", me, false)
        T.game("back where you were", flat(pos(), start) < 3, string.format("%.1f m away", flat(pos(), start)))
      end)
      N("ENTITY::SET_ENTITY_INVINCIBLE", me, true)                   -- nobody shall die of a wrong line in a table

      local function visit(h)
        local r = {verdict = "NOT LOADED", doors = 0, locks = 0, locked = 0, reach = 0, people = 0, hostile = 0, fight = 0, stars = 0, shut = 0, hidden = 0}
        local dx, dy = h.inside.x - h.x, h.inside.y - h.y
        local inward = math.atan(-dx, dy)                            -- a heading in radians, 0 is north
        local function round40()                                     -- who is here, and what they think of you
          local people = vh.nearby_people(40, 48) or {}
          r.people = math.max(r.people, #people)
          local bad, fight = 0, 0
          for _, p in ipairs(people) do
            local like = N("PED::GET_RELATIONSHIP_BETWEEN_PEDS", p, me)
            if like == 4 or like == 5 then
              bad = bad + 1
              if not r.who then local q = N("ENTITY::GET_ENTITY_COORDS", p, true) r.who = string.format("%s, %.0f m from the door, height %.1f, room %s", tostring(vh.model_name(vh.model_key(p) or 0) or "no known name"), flat(q, h), q.z - h.z, tostring(N("INTERIOR::GET_INTERIOR_FROM_ENTITY", p))) end
            end
            if N("PED::IS_PED_IN_COMBAT", p, me) == true then fight = fight + 1 end
          end
          r.hostile, r.fight, r.stars = math.max(r.hostile, bad), math.max(r.fight, fight), math.max(r.stars, stars())
          return fight > 0
        end
        local places = vh.has("places_near") and vh.places_near(h.x, h.y, h.z, 25)
        if type(places) == "table" then for _, p in ipairs(places) do if p.shut then r.shut = r.shut + 1 end if p.hidden then r.hidden = r.hidden + 1 end end else r.shut = -1 end
        if r.shut > 0 then r.verdict = "STORY" return r end
        local loaded, sank, at = put({x = h.x, y = h.y, z = h.z + 0.3}, inward, 7000)
        if not loaded then return r end
        r.sank = sank - 0.3
        if sank < 3 and sank > -1.5 then r.front = at else r.verdict = "NO GROUND" end
        local list = {}
        T.till(3000, function() list = vh.doors_near(h.x, h.y, h.z, math.min(60, h.reach + 6)) or {} return #list > 0 end)
        T.wait(700) list = vh.doors_near(h.x, h.y, h.z, math.min(60, h.reach + 6)) or list
        local front
        for _, d in ipairs(list) do
          if math.abs(d.z - h.z) < 7 then
            r.doors = r.doors + 1
            if d.lockable then r.locks = r.locks + 1 end
            if d.locked then r.locked = r.locked + 1 end
            r.reach = math.max(r.reach, flat(d, h))
            if not front and flat(d, h) < 4 then front = d end
          end
        end
        if front then
          r.frontDoor = string.format("%.1f m, %s, %s", flat(front, h), front.lockable and "with a lock" or "no lock", front.locked and "locked" or "not locked")
          if front.locked then unlocked[front.id] = front r.obeyed = lock(front, false) end
        end
        if round40() then r.verdict = "HOSTILE" T.shot(h.id .. "-front") return r, front end
        T.shot(h.id .. "-front")
        local _, down, stood = put({x = h.inside.x, y = h.inside.y, z = h.inside.z + 0.3}, inward, 7000)
        local since = vh.ticks()
        T.till(3000, function() return room() ~= 0 end)
        r.room, r.fell = room(), down - 0.3
        if down > 3 or down < -1.5 then r.verdict = "NO FLOOR" elseif r.room == 0 then r.verdict = "NO ROOM" else r.verdict, r.inside = "DOOR SHUT", stood end
        T.shot(h.id .. "-inside")
        if r.verdict ~= "DOOR SHUT" then return r, front end
        if T.till(watch - (vh.ticks() - since), function() return round40() or stars() > 0 end) == true and r.fight > 0 then r.verdict = "HOSTILE" return r, front end
        r.seconds, r.after = (vh.ticks() - since) / 1000, stars()
        N("TASK::TASK_GO_TO_COORD_ANY_MEANS", me, {x = h.x - dx * 0.4, y = h.y - dy * 0.4, z = h.z}, 1.5, nil, false, 0, -1.0)      -- out through the door
        local out = 0
        T.till(6000, function()
          local p = pos()
          if front then local o = doorNow(front) if o and o.locked and not front.locked then vh.door_lock(front.id, false, true) end end
          out = ((p.x - h.inside.x) * -dx + (p.y - h.inside.y) * -dy) / (dx * dx + dy * dy)      -- 0 behind the door, 1 before it
          return out > 0.8
        end)
        N("TASK::CLEAR_PED_TASKS", me, false, false)
        if out > 0.7 then r.verdict = "ROOMS" end
        return r, front
      end
      local function words(h, r)
        local t = {r.verdict}
        local function add(...) t[#t + 1] = string.format(...) end
        local a, b = r.front or h, r.inside or h.inside
        add("row %s|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%d (%s, %s)", h.id, a.x, a.y, a.z, b.x, b.y, b.z, math.ceil(r.reach > 0 and r.reach + 1 or h.reach), r.front and "stood before the door" or "the door only reckoned", r.inside and "stood inside" or "inside only reckoned")
        if r.sank then add("sank %.1f m before the door", r.sank) end
        if r.fell then add("%.1f m inside", r.fell) end
        add("room %s", tostring(r.room or "-"))
        add("%d doors, %d with a lock, %d locked, farthest %.1f m", r.doors, r.locks, r.locked, r.reach)
        add("front door %s", r.frontDoor or "none")
        if r.obeyed ~= nil then add(r.obeyed and "it obeyed" or "it did not obey") end
        if r.back ~= nil then add(r.back and "locked again" or "NOT locked again") end
        add("%d people within 40 m, %d hostile, %d attacked", r.people, r.hostile, r.fight)
        if r.who then add("the hostile one: %s", r.who) end
        add("%d stars at most, %s after %.0f s inside", r.stars, tostring(r.after or "-"), r.seconds or 0)
        add("places kept shut %d, hidden %d", r.shut, r.hidden)
        return table.concat(t, "; ")
      end

      local done, sums, long, seen = 0, {}, 30000, {}
      for _, h in ipairs(places) do
        if not T.rehearsal and vh.ticks() - began + long > MOST or N("ENTITY::IS_ENTITY_DEAD", me) == true or vh.mission() ~= false then break end
        local t = vh.ticks()
        local r, front = visit(h)
        if front and unlocked[front.id] then r.back = lock(front, true) if r.back then unlocked[front.id] = nil end end
        if stars() > 0 then N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
        done, long = done + 1, math.max(long, vh.ticks() - t)
        sums[r.verdict], seen[h.id] = (sums[r.verdict] or 0) + 1, r.verdict
        T.value(h.name, words(h, r)) vh.log("rooms tour: " .. h.id .. ": " .. words(h, r))
      end
      local t = {}
      for k, v in pairs(sums) do t[#t + 1] = v .. " " .. k end
      table.sort(t)
      T.value("sum", table.concat(t, ", ")) T.value("longest visit, s", long / 1000)
      if done < #places then T.value("not reached", #places - done) end
      if not world then return T.look(done .. " of " .. #places .. " homes visited", table.concat(t, ", ")) end
      local wrong = {}
      for _, h in ipairs(places) do if seen[h.id] ~= world[h.id] then wrong[#wrong + 1] = h.id .. " " .. tostring(seen[h.id]) .. ", wanted " .. world[h.id] end end
      T.ok("every home was visited and judged", #wrong == 0 and done == #places, table.concat(wrong, "; "))
      local same = true
      for i, d in ipairs(world.doors) do if d.locked ~= world.was[i] then same = false end end
      T.ok("every lock is as it was", same)
      T.ok("nobody could hurt you meanwhile", world.safe == true)
    end)
  end
  local quiet, guarded = {}, {}
  for _, h in ipairs(R.all) do
    if h.state == "testing" or h.dark or h.open or h.state == "look" then quiet[#quiet + 1] = h elseif h.state == "guarded" then guarded[#guarded + 1] = h end      -- never one of the story
  end
  for i = 1, #quiet, 6 do tour("tour " .. (i + 5) // 6, {table.unpack(quiet, i, math.min(i + 5, #quiet))}) end
  tour("the guarded ones", guarded)
  -- A home with rooms from the first look to the first night (question 910): offered at its door, bought with money that is made up, in on your own
  -- feet, to the bed of the game, slept. The clock and your health are stand-ins, the home is given back. The bed was read from the map's files.
  C.panelCase("homes with rooms, for real: bought, walked into, slept in", function()
    local h, BED = row("look_hamletflat"), {x = -2692.6, y = -3175.8}
    local what = "a home with rooms"
    local world = T.rehearsal and made({h}) or nil
    if world then world.doors[1].locked, world.was[1] = true, true end
    local vh = T.need("_ENV").vh
    local me = N("PLAYER::PLAYER_PED_ID")
    if not me or vh.mission() ~= false or not N("PED::IS_PED_ON_FOOT", me) or (N("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return T.skip(what, "not in a mission, in a vehicle or with stars") end
    if C.owned()[h.id] then return T.skip(what, "it is yours already") end
    local function pos() return N("ENTITY::GET_ENTITY_COORDS", me, true) end
    local function put(p, look)
      N("ENTITY::FREEZE_ENTITY_POSITION", me, true) N("STREAMING::REQUEST_COLLISION_AT_COORD", p)
      N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, p, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, look) T.wait(500)
      T.till(9000, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == true end) T.wait(1000)
      N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    end
    local start, turn = pos(), N("ENTITY::GET_ENTITY_HEADING", me) or 0.0
    local function giveBack() if C.owned()[h.id] then T.need("lose")(h) C.owned()[h.id] = nil R.tick() end end
    T.later(function()
      N("TASK::CLEAR_PED_TASKS", me, false, false) giveBack() T.need("E", "=estate").doors(vh.ticks() + 2000)
      if (N("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
      put(start, turn) N("ENTITY::SET_ENTITY_INVINCIBLE", me, false)
    end)
    N("ENTITY::SET_ENTITY_INVINCIBLE", me, true)
    local passed = 0                                                 -- minutes the night took: the day of the game stays as it is
    local hour, minute = N("CLOCK::GET_CLOCK_HOURS") or 12, N("CLOCK::GET_CLOCK_MINUTES") or 0
    T.fake("CLOCK::GET_CLOCK_HOURS", function() return (hour * 60 + minute + passed) % 1440 // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return (minute + passed) % 60 end)
    T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(a, b) passed = passed + a * 60 + b end) T.fake("CLOCK::SET_CLOCK_TIME", function() end)
    T.fake("ENTITY::SET_ENTITY_HEALTH", function() end)
    for _, name in ipairs({"Prices move", "People at my homes", "Hidden faults and upkeep", "Other buyers and forced sales"}) do T.toggle(name, false) end
    T.toggle(SWITCH, false) T.purse(0, 100000)

    local inward = math.atan(h.x - h.inside.x, h.inside.y - h.y)
    put({x = h.x, y = h.y, z = h.z + 0.3}, inward)
    local offered = T.till(15000, function() return sold(h.id) end) == true
    T.game("for sale without the switch", offered, offered and "offered" or "the story keeps it shut, or the list of places was not read")
    if not offered then return end
    T.ok("the key at its door", T.till(4000, function() return T.panel() ~= nil and T.panel().text == "View and buy" end) == true, T.panel() and T.panel().text or "none")
    T.shot("buy-front") T.answer("use") T.wait(300) T.answer("full") C.settled()
    local _, bank = T.purse()
    T.ok("bought for its price", C.owned()[h.id] ~= nil and bank == 100000 - h.price, "$" .. 100000 - bank .. " of $" .. h.price)
    if not C.owned()[h.id] then return end
    local function front() for _, d in ipairs(vh.doors_near(h.x, h.y, h.z, 4) or {}) do if math.abs(d.z - h.z) < 3 then return d end end end
    T.game("your door is unlocked", T.till(6000, function() local d = front() return d ~= nil and not d.locked end) == true, front() and tostring(front().locked) or "no door")
    local function walk(p, near, ms)
      N("TASK::TASK_GO_TO_COORD_ANY_MEANS", me, {x = p.x, y = p.y, z = h.inside.z}, 1.0, nil, false, 0, -1.0)
      local there = T.till(ms, function() return flat(pos(), p) < near end) == true
      N("TASK::CLEAR_PED_TASKS", me, true, false)
      return there, string.format("%.1f m from it, height %.1f", flat(pos(), p), pos().z - h.z)
    end
    local came, far = walk(h.inside, 0.8, 12000)
    T.game("in through your own door on your own feet", came, far) T.shot("buy-inside")
    if not came then put({x = h.inside.x, y = h.inside.y, z = h.inside.z + 0.3}, inward) end
    came, far = walk(BED, 2.0, 15000)
    T.value("on your own feet to the bed", came and "yes" or "no, " .. far)      -- the walk of the game goes round no furniture (2026-12-30: 4.8 m short)
    if not came then put({x = BED.x, y = BED.y, z = h.inside.z + 0.3}, inward) end
    T.game("you stand at the bed", flat(pos(), BED) < 2.5 and math.abs(pos().z - h.inside.z) < 1.5, string.format("%.1f m from it, height %.1f", flat(pos(), BED), pos().z - h.inside.z)) T.shot("buy-bed")
    T.game("the game says you are in a room", (N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0)
    T.mark() T.press("Rest at home") T.wait(500) T.till(20000, function() return not T.need("busy") end)
    local times, night = T.sent("slept")
    T.ok("slept at home, eight hours or what the page says", times == 1 and type(night) == "table" and night.place == "home" and passed >= 60, times .. " times, " .. tostring(night and night.place) .. ", " .. passed .. " minutes; " .. T.notices())
    T.wait(1500) T.ok("up again in the same room", math.abs(pos().z - h.inside.z) < 1.5 and flat(pos(), h.inside) < 9, string.format("%.1f m, height %.1f", flat(pos(), h.inside), pos().z - h.inside.z)) T.shot("buy-morning")
    T.value("stars", N("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0)
    put({x = h.x, y = h.y, z = h.z + 0.3}, inward) giveBack()
    T.ok("given back: not yours any more", C.owned()[h.id] == nil)
    T.game("and its door is locked again", T.till(6000, function() local d = front() return d ~= nil and d.locked end) == true, front() and tostring(front().locked) or "no door")
    T.look("a home of yours", "pictures buy-...: you stand before the door, inside, at the bed, and there again after the night; nothing dark, nobody in the furniture")
  end)
end
