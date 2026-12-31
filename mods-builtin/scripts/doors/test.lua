-- Test of Doors (docs/mod-tests.md): the key at the door, both wings, a door that does not obey, one the game turns back, the locks
-- given back. The doors are made up; the last case asks one real door near you and gives its lock back.
local cfg, mine, dead = T.need("cfg"), T.need("mine"), T.need("dead")
local w
local function door(id, x, locked, more)
  local d = {id = id, x = x, y = 0, z = 0, open = 0.0, locked = locked, lockable = true, fixed = false}
  for k, v in pairs(more or {}) do d[k] = v end
  w.doors[#w.doors + 1] = d
  return d
end
local function world()
  w = {doors = {}, at = {x = 0, y = 0, z = 1}, foot = true, story = false, orders = {}}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = w.at.x, y = w.at.y, z = w.at.z} end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("CAM::IS_SCREEN_FADED_OUT", false)
  T.fake("PED::IS_PED_ON_FOOT", function() return w.foot end)
  T.fakeVh("mission", function() return w.story end)
  T.fakeVh("doors_near", function(x, y, z, r)
    local list = {}
    for _, d in ipairs(w.doors) do
      local far = math.sqrt((d.x - x) ^ 2 + (d.y - y) ^ 2 + (d.z - z) ^ 2)
      if far <= r then local c = {} for k, v in pairs(d) do c[k] = v end c.far = far list[#list + 1] = c end
    end
    table.sort(list, function(a, b) return a.far < b.far end)
    return list
  end)
  T.fakeVh("door_lock", function(id, on, any)
    w.orders[#w.orders + 1] = {id = id, on = on, any = any}
    for _, d in ipairs(w.doors) do if d.id == id then
      if d.refuse then return false, "this door has no lock" end
      if not d.deaf then d.locked = on end
    end end
    return true, "asked"
  end)
  T.later(function() T.need("closeKey")() for k in pairs(mine) do mine[k] = nil end for k in pairs(T.need("dead")) do T.need("dead")[k] = nil end end)
end
local function says(text) local p = T.panel() return p ~= nil and p.text == text end
local function count(t) local c = 0 for _ in pairs(t) do c = c + 1 end return c end

T.case("unlock it and lock it again", function()
  world()
  local d = door(1, 1.5, true)
  T.wait(600)
  T.ok("the key is there", says("Unlock the door"), T.panel() and T.panel().text)
  T.mark() T.answer("use") T.wait(700)
  T.ok("it is open", d.locked == false and T.told("Unlocked"), T.notices())
  T.ok("the others hear it", T.sent("door_set") == 1, T.sent("door_set"))
  T.ok("now it says lock", says("Lock the door"), T.panel() and T.panel().text)
  T.answer("use") T.wait(700)
  T.ok("locked again", d.locked == true and says("Unlock the door"))
  w.at.x = 20 T.wait(600)
  T.ok("away from it no key", T.panel() == nil)
end)
T.case("where no key is shown", function()
  world() door(1, 1.5, true)
  w.story = true T.wait(600) T.ok("in a mission", T.panel() == nil)
  w.story, w.foot = false, false T.wait(600) T.ok("in a vehicle", T.panel() == nil)
  w.foot = true w.at.z = 6 T.wait(600) T.ok("a floor above", T.panel() == nil)
  w.at.z = 1 T.toggle("Key at the door", false) T.wait(600) T.ok("switched off", T.panel() == nil)
  T.toggle("Key at the door", true) T.wait(600) T.ok("switched on", T.panel() ~= nil)
end)
T.case("both wings, not the door further on", function()
  world()
  local a, b, c = door(1, 1.0, true), door(2, 3.0, true), door(3, 8.0, true)
  T.wait(600) T.answer("use") T.wait(600)
  T.ok("both are open", not a.locked and not b.locked)
  T.ok("the other door stays locked", c.locked)
end)
T.case("a door that stands open falls shut first", function()
  world()
  local d = door(1, 1.5, false, {open = 0.8})
  T.wait(600) T.mark() T.answer("use") T.wait(1200)
  T.ok("not locked while it is open", not d.locked and T.told("as soon as it is shut"), T.notices())
  d.open = 0.0 T.wait(700)
  T.ok("shut: locked", d.locked)
end)
T.case("a door the game keeps shut", function()
  world()
  local d = door(1, 1.5, true, {lockable = false, fixed = true})
  T.toggle("Doors the game keeps shut, too", false) T.wait(600)
  T.ok("without the switch no key", T.panel() == nil)
  T.toggle("Doors the game keeps shut, too", true) T.wait(600) T.answer("use") T.wait(600)
  T.ok("with it: open, asked on purpose", not d.locked and w.orders[1].any == true)
  T.need("giveAllBack")() T.wait(600)
  d.fixed = nil T.need("closeKey")() T.wait(600)
  T.ok("an older menu cannot do that: no key", T.panel() == nil)
end)
T.case("a door that does not obey", function()
  world()
  local d = door(1, 1.5, true, {deaf = true})
  T.wait(600) T.mark() T.answer("use") T.wait(5000)
  T.ok("it says so and leaves it", T.told("does not obey") and T.panel() == nil and count(mine) == 0 and d.locked, T.notices())
  local before = #w.orders T.wait(3000)
  T.ok("no more orders", #w.orders == before, #w.orders - before)
  world() door(2, 1.5, true, {refuse = true})
  T.wait(600) T.mark() T.answer("use") T.wait(600)
  T.ok("refused at once: no lock", T.told("has no lock") and T.panel() == nil, T.notices())
end)
T.case("the game locks it again", function()
  world()
  local d = door(1, 1.5, true)
  T.wait(600) T.answer("use") T.wait(700)
  d.locked = true T.wait(700)
  T.ok("it is opened again", not d.locked)
  T.mark() d.deaf, d.locked = true, true T.wait(22000)
  T.ok("after 20 s the game has its way", T.told("wants this door") and count(mine) == 0, T.notices())
end)
T.case("the locks go back", function()
  world()
  local d, e = door(1, 1.5, true), door(2, 12, true)
  T.wait(600) T.answer("use") T.wait(600)
  w.at.x = 70 T.wait(700)
  T.ok("60 m away: locked as before", d.locked and count(mine) == 0)
  w.at.x = 0 T.toggle("Give the lock back behind you", false) T.wait(600) T.answer("use") T.wait(600)
  w.at.x = 70 T.wait(700)
  T.ok("switched off: it stays open", not d.locked and count(mine) == 0)
  w.at.x, d.locked = 0, true
  T.press("Unlock all doors around you") T.wait(600)
  T.ok("all within 30 m", not d.locked and not e.locked)
  w.story = true T.wait(600)
  T.ok("a mission begins: all as before", d.locked and e.locked and count(mine) == 0)
  T.mark() T.press("Unlock all doors around you") T.key("Lock or unlock the next door")
  T.ok("in a mission the row and the key say why not", select(2, T.notices():gsub("Doors: not during a mission", "")) == 2 and d.locked, T.notices())
  w.story = false T.press("Unlock all doors around you") T.wait(600) T.press("Give all locks back")
  T.ok("by hand", d.locked and e.locked and count(mine) == 0)
  T.press("Lock all doors around you") T.ok("none to lock: nothing asked", count(mine) == 0, count(mine))
  T.press("Unlock all doors around you") T.wait(600) T.ok("two are open again", not d.locked and not e.locked and count(mine) == 2, count(mine))
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("a load or a death: the locks are given back, nothing is kept", d.locked and e.locked and count(mine) == 0, count(mine))
end)

T.case("locked up: no key works", function()
  world() T.later(function() T.set("cellAt", -1e9) end)
  local a, b = door(71, 1.5, true), door(72, 20, true)
  T.wait(600) T.ok("before: the key is shown", says("Unlock the door"), "")
  T.press("Unlock all doors around you") T.wait(100) T.ok("two doors unlocked by you", a.locked == false and b.locked == false and count(mine) == 2, "")
  T.mark() T.emit("custody", {on = true, place = "station"}) T.wait(600)
  T.ok("in a cell the key is gone and your doors are as they were", T.panel() == nil and a.locked == true and b.locked == true and count(mine) == 0, tostring(T.panel() and T.panel().text))
  T.mark() T.key("Lock or unlock the next door") T.ok("the key says why", T.told("Doors: no key works while you are locked up"), T.notices())
  T.mark() T.press("Unlock all doors around you") T.ok("the row says why", T.told("Doors: no key works while you are locked up") and a.locked == true, T.notices())
  T.mark() T.press("Lock all doors around you") T.ok("locking too", T.told("Doors: no key works while you are locked up") and #T.notices() > 0, T.notices())
  T.ok("the page says it", T.says("The next door") == "No key while you are locked up", tostring(T.says("The next door")))
  T.emit("custody", "x") T.wait(600) T.ok("a word that is no table changes nothing", T.panel() == nil, "")
  T.emit("custody", {on = false}) T.wait(600) T.ok("out again: the key is back", says("Unlock the door"), tostring(T.panel() and T.panel().text))
  T.emit("custody", {on = true}) T.wait(600) T.set("cellAt", vh.ticks() - 10001) T.wait(600)
  T.ok("Prison went silent for ten seconds: the keys are yours again", says("Unlock the door"), tostring(T.panel() and T.panel().text))
end)

T.case("a place the story keeps shut", function()
  world()
  local d = door(1, 1.5, true)
  local list, asked = {{id = 7, x = 9, y = 0, z = 0, far = 8, shut = true, hidden = false, known = true}, {id = 8, x = 14, y = 0, z = 0, far = 13, shut = true, hidden = false, known = false}}, {}
  T.fakeVh("places_near", function() return list end)
  T.fakeVh("place_open", function(id, on) asked[#asked + 1] = id .. (on and " open" or " shut") for _, q in ipairs(list) do if q.id == id then q.shut = not on end end return true, "asked" end)
  T.later(function() local p = T.need("places") for k in pairs(p) do p[k] = nil end vh.store.delete("opened") end)
  local function kept() local l = vh.store.get("opened", nil) return type(l) == "table" and #l or 0, type(l) == "table" and l[1] and l[1].id end
  T.wait(600) T.answer("use") T.wait(600) T.answer("use") T.wait(600)
  T.ok("without the switch the story is left alone", #asked == 0, table.concat(asked, ", "))
  T.toggle("Places the story keeps shut, too", true) T.mark() T.answer("use") T.wait(600)
  T.ok("the nearest one, and only this one", table.concat(asked, ", ") == "7 open" and T.told("although the story"), table.concat(asked, ", ") .. " " .. T.notices())
  T.ok("the page says so", T.says("Place around you") == "Opened by you", T.says("Place around you"))
  T.ok("the store knows it: the game may write an opened place into its save", kept() == 1 and select(2, kept()) == 7, kept())
  w.at.x = 120 T.wait(700)
  T.ok("behind you it is shut again", asked[2] == "7 shut" and #asked == 2, table.concat(asked, ", "))
  T.ok("and the store has forgotten it", kept() == 0, kept())
  vh.store.set("opened", {{id = 8, x = 14, y = 0, z = 0}, {id = "x"}, 5}) list[2].shut = false asked = {} T.set("known", false) T.wait(700)
  T.ok("a place an earlier run of the game left open: known at the start, and shut", table.concat(asked, ", ") == "8 shut" and kept() == 0 and list[2].shut == true, table.concat(asked, ", "))
  T.toggle("Give the lock back behind you", false) w.at.x, d.locked, asked = 0, true, {} T.wait(700) T.answer("use") T.wait(600) w.at.x = 120 T.wait(700)
  T.ok("the lock is not given back behind you: the place stays open, and stays known", table.concat(asked, ", ") == "7 open" and kept() == 1, table.concat(asked, ", "))
  T.press("Give all locks back") T.ok("so that the row can shut it", asked[#asked] == "7 shut" and kept() == 0, table.concat(asked, ", "))
  T.toggle("Give the lock back behind you", true) asked = {"7 open", "7 shut"}
  w.at.x = 0 d.locked = true T.wait(700) T.answer("use") T.wait(600) w.story = true T.wait(700)
  T.ok("a mission begins: shut", asked[#asked] == "7 shut", table.concat(asked, ", "))
  w.story, d.locked, asked = false, true, {}
  for _, q in ipairs(list) do q.x, q.y, q.shut = -2352, -5523, true end
  T.wait(600) T.answer("use") T.wait(600)
  T.ok("a place of the story itself stays shut", #asked == 0, table.concat(asked, ", "))
end)
-- The real list: how many places, how long it takes, and whether the switch of the game obeys and comes back. No door is touched.
T.case("real places", function()
  if T.rehearsal then return T.skip("real places", "only in the game") end
  if vh.mission() ~= false then return T.skip("real places", "not in a mission") end
  if not vh.has("places_near") then return T.skip("real places", "this menu does not know them") end
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local t = vh.clock()
  local list = vh.places_near(p.x, p.y, p.z, 300)
  T.value("reading the places, ms", vh.clock() - t)
  if not list or #list == 0 then return T.skip("real places", list and "none within 300 m" or "the list cannot be read") end
  local shut
  for i, q in ipairs(list) do
    if i <= 40 then T.value("a place", string.format("%08X, %.1f %.1f %.1f, %.0f m, %s%s%s", q.id, q.x, q.y, q.z, q.far, q.shut and "shut" or "open", q.hidden and ", hidden" or "", q.known and ", known" or "")) end
    local doors = i <= 12 and vh.doors_near(q.x, q.y, q.z, 60) or nil
    if doors then T.value("its nearest door, m", doors[1] and string.format("%.1f, %s", doors[1].far, doors[1].locked and "locked" or "not locked") or "none within 60 m") end
    if q.shut and not shut and not T.need("ofStory")(q) then shut = q end
  end
  if not shut then return T.skip("the switch of a real place", "none of them is shut") end
  local function now() for _, q in ipairs(vh.places_near(shut.x, shut.y, shut.z, 5) or {}) do if q.id == shut.id then return q.shut end end end
  local function count() local c = 0 for _, d in ipairs(vh.doors_near(shut.x, shut.y, shut.z, 40) or {}) do if d.locked then c = c + 1 end end return c end
  local before = count()
  T.later(function() vh.place_open(shut.id, false) end)
  vh.place_open(shut.id, true)
  T.game("a real place: it opens", T.till(3000, function() return now() == false end) == true)
  T.wait(5000)
  T.value("locked doors within 40 m, before and 5 s after", before .. ", " .. count())
  T.value("still open after 5 s", now() == false)
  vh.place_open(shut.id, false)
  T.game("a real place: it is as before", T.till(3000, function() return now() == true end) == true)
end)

-- The real list and one real lock near you.
T.case("a real door", function()
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  if T.rehearsal then return T.skip("a real door", "only in the game") end
  if vh.mission() ~= false then return T.skip("a real door", "not in a mission") end
  local t = vh.clock()
  local list = vh.doors_near(p.x, p.y, p.z, 100)
  T.value("reading the list, ms", vh.clock() - t)
  if not list or #list == 0 then return T.skip("a real door", list and "none within 100 m" or "the list cannot be read") end
  T.value("this menu can ask doors the game keeps shut", list[1].fixed ~= nil)
  local kinds = {}
  for _, d in ipairs(list) do
    local kind = d.lockable and "with a lock" or d.fixed and "kept shut" or "without a lock"
    T.value("a door", string.format("%.1f %.1f %.1f, %.0f m, %s, %s", d.x, d.y, d.z, d.far, kind, d.locked and "locked" or "not locked"))
    kinds[kind] = kinds[kind] or d
  end
  for kind, d in pairs(kinds) do
    local function now() for _, o in ipairs(vh.doors_near(d.x, d.y, d.z, 3) or {}) do if o.id == d.id then return o.locked end end end
    local function ask(on) vh.door_lock(d.id, on, true) return T.till(3000, function() return now() == on end) == true end
    if kind == "with a lock" or d.fixed ~= nil then
      local there, back = ask(not d.locked), ask(d.locked)
      T.value(kind .. ": it obeys", there)
      if kind == "with a lock" then T.game(kind .. ": the lock turns", there) else T.look(kind .. (there and ": the lock turns" or ": it does not obey"), "for the plan of the interiors") end
      T.game(kind .. ": and is as before", back)
    end
  end
end)
