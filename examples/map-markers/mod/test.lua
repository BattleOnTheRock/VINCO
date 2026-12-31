-- Test of the example "map-markers". Runs without the game: docs/mod-tests.md.
T.leave = {"Keep this place"}
local at = {x = 100, y = 200, z = 5}
local function keep(name)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end)
  T.fakeVh("ask_text", function(_, _, fn) fn(name) end)
  T.press("Keep this place")
end

T.case("kept, on the map, told to others", function()
  T.mark()
  keep("Pier")
  T.wait(100)
  T.ok("one marker", #T.need("marks") == 1, tostring(#T.need("marks")))
  T.ok("it stands in the store", vh.store.get("places")[1].name == "Pier" and vh.store.get("places")[1].x == 100, vh.json.encode(vh.store.get("places")))
  local times, v = T.sent("places")
  T.ok("others hear of it", times == 1 and v.list[1].name == "Pier", tostring(times))
end)

T.case("hidden and shown", function()
  T.toggle("Show them on the map", false)
  T.ok("none on the map", #T.need("marks") == 0, tostring(#T.need("marks")))
  T.toggle("Show them on the map", true)
  T.ok("back", #T.need("marks") == 1, tostring(#T.need("marks")))
end)

T.case("somebody asks later", function()
  T.mark()
  T.emit("places_ask", {})
  T.wait(100)
  T.ok("the list again", T.sent("places") == 1, tostring(T.sent("places")))
end)

T.case("ten at most, and forgotten", function()
  for i = 2, 10 do keep("Place " .. i) end
  T.mark()
  keep("One too many")
  T.ok("it says so", T.told("Ten places") and #vh.store.get("places") == 10, T.notices())
  for i = 10, 2, -1 do T.press("Forget Place " .. i) end
  T.press("Forget Pier")
  T.ok("nothing left", #vh.store.get("places") == 0 and #T.need("marks") == 0, tostring(#vh.store.get("places")))
end)
