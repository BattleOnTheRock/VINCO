-- Test of the example "parking". Runs without the game: docs/mod-tests.md.
-- A small world of the test's own: who is there, where they stand, what is typed. What the mod makes and deletes is only noted.
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function kept() return vh.store.get("cars", {}) end
local function count(of) return #of .. ": " .. vh.json.encode(of) end

-- Natives only take real entities, so whoever is around stands in for the cars; nothing happens to them. modtest has nobody, but it knows
-- every name of a model, and the game does not know this one.
local extras = vh.nearby_people(120, 3)
local key = vh.find_model("a car for the test")
while key and #extras < 3 do extras[#extras + 1] = vh.spawn_ped(key, {x = 0, y = 0, z = 0}) end
local first, copy, stranger = extras[1], extras[2], extras[3]

local sits, typed, places, gone, near                         -- the world: who you sit in, the next name, where everybody stands, who is deleted, the cars nearby
local made, deleted, on, off, marks                            -- what the mod did
local function put(e, x, y, z) places[tostring(e)] = {x = x, y = y, z = z} end
local function case(name, fn)
  T.case(name, function()
    if not stranger then return T.skip(name, "fewer than three people around to stand in for cars") end
    sits, typed, places, gone, near = first, "Old red", {}, {}, {}
    made, deleted, on, off, marks = {}, {}, {}, {}, 0
    put(me(), 10, 20, 5) put(first, 10, 20, 5)
    T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return sits end)
    T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return not gone[tostring(e)] end)
    T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return places[tostring(e)] end)
    T.fake("ENTITY::GET_ENTITY_HEADING", 1.5)
    T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(e, o)
      local p = places[tostring(e)]
      return {x = p.x + o.x, y = p.y + o.y, z = p.z + o.z}
    end)
    T.fakeVh("mission", function() return false end)
    T.fakeVh("ask_text", function(_, _, answer) if typed then answer(typed) end end)
    T.fakeVh("model_key", function() return 77 end)
    T.fakeVh("vehicle_parts", function(e) return e == first and {11, 22} or {11, 33}, true end)
    T.fakeVh("nearby_vehicles", function() return {table.unpack(near)} end)
    T.fakeVh("spawn_vehicle", function(model, at, h)
      made[#made + 1] = {model = model, x = at.x, y = at.y, h = h, after = #deleted}
      gone[tostring(copy)] = nil
      put(copy, at.x, at.y, at.z)
      return copy
    end)
    T.fakeVh("delete", function(e) deleted[#deleted + 1], gone[tostring(e)] = "deleted", true return true end)
    T.fakeVh("release", function() deleted[#deleted + 1] = "let go" return true end)
    T.fakeVh("add_part", function(_, id) on[#on + 1] = id return true end)
    T.fakeVh("remove_part", function(_, id) off[#off + 1] = id return true end)
    T.fakeVh("marker_add_for", function() marks = marks + 1 return marks end)
    T.fakeVh("marker_remove", function() marks = marks - 1 return true end)
    T.later(function()                                         -- the next case begins with an empty parking
      sits = nil
      local names = {}
      for _, c in ipairs(kept()) do names[#names + 1] = c.name end
      for _, name in ipairs(names) do T.press("Forget " .. name) end
    end)
    T.mark()
    fn()
  end)
end
local function driveAway()                                     -- the car that was kept is somewhere else now, and you stand where it stood
  sits = nil
  put(first, 500, 500, 5)
end
local function bring(name, ms) T.press(name) T.wait(ms or 600) end

case("keep a car", function()
  T.press("Keep this car")
  T.wait(100)
  local c = kept()[1] or {}
  T.ok("the store has it", #kept() == 1 and c.name == "Old red" and c.model == 77 and c.x == 10 and c.h == 1.5 and #(c.parts or {}) == 2, vh.json.encode(kept()))
  local times, value = T.sent("parking_kept")
  T.ok("others hear of it", times == 1 and value.name == "Old red", tostring(times))
  T.press("Keep this car")
  T.ok("no name twice", #kept() == 1 and T.told("already"), T.notices())
  typed = "   "
  T.press("Keep this car")
  T.ok("no name, no car", #kept() == 1 and T.told("needs a name"), T.notices())
end)

case("not in a car, and a full parking", function()
  sits = nil
  T.press("Keep this car")
  T.ok("says why, nothing stored", #kept() == 0 and T.told("Sit in the car"), T.notices())
  sits = first
  for i = 1, 6 do typed = "Car " .. i T.press("Keep this car") end
  T.ok("five and no more", #kept() == 5 and T.told("full"), #kept() .. ", " .. T.notices())
end)

case("bring it, and bring it again", function()
  T.press("Keep this car")
  driveAway()
  bring("Old red", 100)
  T.ok("one car, where it stood", #made == 1 and made[1].model == 77 and made[1].x == 10 and made[1].y == 20 and made[1].h == 1.5, count(made))
  T.wait(500)
  T.ok("its parts and no others", #on == 1 and on[1] == 22 and #off == 1 and off[1] == 33, table.concat(on, ",") .. " on, " .. table.concat(off, ",") .. " off")
  T.ok("marked", marks == 1 and T.told("is here"), marks .. ", " .. T.notices())
  near = {copy}
  bring("Old red")
  T.ok("the first one went before the second came, to the same place", #deleted == 1 and #made == 2 and made[2].after == 1 and made[2].x == 10 and marks == 1, count(made))
  T.wait(31000)
  T.ok("the marker goes after 30 s", marks == 0, tostring(marks))
end)

case("never two cars in one place", function()
  T.press("Keep this car")
  bring("Old red")
  T.ok("none while you still sit in the one you kept", #made == 0 and T.told("sitting in it"), count(made) .. T.notices())
  sits = nil                                                   -- got out, and it still stands there
  put(me(), 8, 20, 5)
  bring("Old red")
  T.ok("beside you while the first one stands there", #made == 1 and made[1].x == 2, count(made))    -- 6 m to the right would be too near to it
  put(first, 500, 500, 5)
  put(stranger, 11, 21, 5)
  near = {stranger}
  bring("Old red")
  T.ok("nor on top of somebody else's", #made == 2 and (made[2].x ~= 10 or made[2].y ~= 20), count(made))
end)

case("many cars around you: what stands further away is not in the list", function()
  T.press("Keep this car")
  driveAway()
  put(me(), 90, 20, 5)                                         -- 80 m from the place: near enough to bring it there
  put(stranger, 110, 20, 5)
  for i = 1, 15 do near[i] = stranger end
  bring("Old red")
  T.ok("a short list tells all: where it stood", #made == 1 and made[1].x == 10, count(made))
  for i = 1, 32 do near[i] = stranger end                      -- the nearest 32, none more than 20 m away; who stands at the place, nobody says
  bring("Old red")
  T.ok("a full one does not: beside you", #made == 2 and made[2].x == 96, count(made))
  put(stranger, 5, 20, 5)                                      -- the last of the list is behind the place, so the list knows it
  bring("Old red")
  T.ok("full, but it reaches beyond the place", #made == 3 and made[3].x == 10, count(made))
end)

case("one car far away in a list of cars close to you", function()
  T.press("Keep this car")
  driveAway()
  put(me(), 90, 20, 5)                                         -- 80 m from the place
  put(stranger, 90, 30, 5)                                     -- sixteen cars 10 m away
  for i = 1, 16 do near[i] = stranger end
  put(first, 195, 20, 5)                                       -- and a 17th 105 m away on the other side: somebody there knows of it
  near[17] = first
  bring("Old red")                                             -- who stands at the place, nobody says
  T.ok("the far one proves nothing: beside you", #made == 1 and made[1].x == 96, count(made))
end)

case("a car you got into since, in the place of the one you want", function()
  T.press("Keep this car")
  driveAway()
  sits = stranger                                              -- not in the list of cars nearby
  put(stranger, 10, 20, 5)
  bring("Old red")
  T.ok("beside it", #made == 1 and made[1].x == 16, count(made))
end)

case("no room at all", function()
  T.press("Keep this car")
  sits = nil
  put(me(), 1000, 0, 5)
  T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function() return {x = 10, y = 20, z = 5} end)
  bring("Old red")
  T.ok("none is made, and it says why", #made == 0 and T.told("No room"), T.notices())
  driveAway()
  bring("Old red")
  T.ok("the next time it works", #made == 1, count(made))
end)

case("far away: beside you", function()
  T.press("Keep this car")
  sits = nil
  put(me(), 1000, 0, 5)
  bring("Old red")
  T.ok("six metres beside you", #made == 1 and made[1].x == 1006, count(made))
end)

case("things that happen while the car settles", function()
  T.press("Keep this car")
  driveAway()
  bring("Old red", 100)
  T.press("Forget Old red")
  T.wait(500)
  T.ok("taken off the list: it does not say that it is here", #made == 1 and #deleted == 1 and #on == 0 and not T.told("is here"), T.notices())
  sits = first
  T.press("Keep this car")
  driveAway()
  bring("Old red", 100)
  gone[tostring(copy)] = true
  T.wait(500)
  T.ok("the game took it: it says that", T.told("gone again") and not T.told("is here") and marks == 0, T.notices())
end)

case("what can go wrong", function()
  T.fakeVh("model_name", function() return nil end)
  T.press("Keep this car")
  T.ok("a model without a name", #kept() == 1 and T.row("Old red") ~= nil, vh.json.encode(kept()))
  driveAway()
  T.fakeVh("mission", function() return true end)
  bring("Old red")
  T.ok("not during a mission", #made == 0 and T.told("mission"), T.notices())
  T.fakeVh("mission", function() return nil end)
  T.fakeVh("spawn_vehicle", function() return nil end)
  T.mark()
  bring("Old red")
  T.ok("the game makes none: it says so", T.told("No car this time") and marks == 0, T.notices())
end)

case("cars that are gone after a load, and one you sit in", function()
  T.press("Keep this car")
  driveAway()
  bring("Old red")
  sits = copy
  bring("Old red")
  T.ok("no second one while you sit in it", #made == 1 and T.told("sitting in it"), T.notices())
  T.press("Forget Old red")
  T.ok("the one you sit in is let go, not deleted", deleted[1] == "let go", tostring(deleted[1]))
  sits, typed = first, "New one"
  T.press("Keep this car")
  driveAway()
  bring("New one")
  gone[tostring(copy)] = true
  T.emit("player_spawned", {})
  T.wait(200)
  T.ok("forgotten, with its marker", marks == 0 and next(T.need("out")) == nil, tostring(marks))
end)
