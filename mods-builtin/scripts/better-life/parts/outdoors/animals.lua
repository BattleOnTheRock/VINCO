-- The animals the mods know by the name of their model: word in the model's name, what we call it, where it lives, from which to which hour
-- it is about, and how rare it is (1 to 3). Hours and places are what such animals do outside the game; the game decides for itself.
-- The same file lies in Outdoors and Photo mode.
--   local A = load(vh.read_file("animals.lua"), "=animals")()          A.of("crr_alligator_american_m_00") -> its entry, or nil
local A = {list = {
  {"alligator", "Alligator", "swamps and canals", 6, 20, 1}, {"crocodile", "Crocodile", "salt water in the south", 6, 20, 3}, {"iguana", "Iguana", "parks and canals", 8, 18, 1},
  {"tortoise", "Gopher tortoise", "dry sandy woods", 8, 18, 2}, {"turtle", "Turtle", "ponds and beaches", 6, 20, 2}, {"python", "Python", "the wetlands", 18, 6, 3},
  {"deer", "Deer", "woods and fields", 17, 9, 1}, {"panther", "Panther", "the deep woods", 19, 7, 3}, {"bear", "Black bear", "the woods in the north", 17, 9, 3}, {"boar", "Wild boar", "woods and farmland", 17, 9, 2},
  {"fox", "Fox", "edges of woods", 18, 8, 2}, {"bobcat", "Bobcat", "woods and swamps", 18, 8, 3}, {"coyote", "Coyote", "open country", 18, 8, 2}, {"otter", "Otter", "rivers and lakes", 6, 20, 3},
  {"raccoon", "Raccoon", "anywhere with rubbish", 19, 6, 1}, {"opossum", "Opossum", "gardens and woods", 19, 6, 2}, {"armadillo", "Armadillo", "sandy woods", 18, 8, 2}, {"skunk", "Skunk", "farmland", 18, 6, 2},
  {"rabbit", "Rabbit", "meadows and marshes", 5, 21, 1}, {"squirrel", "Squirrel", "parks and trees", 7, 19, 1}, {"manatee", "Manatee", "warm shallow water", 7, 19, 3}, {"dolphin", "Dolphin", "the bay and the sea", 7, 19, 2},
  {"flamingo", "Flamingo", "shallow salt water", 6, 19, 3}, {"heron", "Heron", "any shore", 6, 19, 1}, {"egret", "Egret", "any shore", 6, 19, 1}, {"pelican", "Pelican", "piers and harbours", 6, 19, 1},
  {"ibis", "Ibis", "lawns and marshes", 6, 19, 1}, {"spoonbill", "Spoonbill", "the wetlands", 6, 19, 2}, {"stork", "Wood stork", "the wetlands", 6, 19, 2}, {"osprey", "Osprey", "high above water", 6, 19, 2},
  {"eagle", "Eagle", "lakes and tall trees", 6, 19, 3}, {"owl", "Owl", "barns and woods", 20, 6, 3}, {"vulture", "Vulture", "above the roads", 8, 18, 1}, {"gull", "Gull", "the beach", 5, 21, 1}, {"duck", "Duck", "ponds", 5, 21, 1},
  {"crane", "Crane", "wet meadows", 6, 19, 3}, {"bat", "Bat", "bridges at dusk", 19, 6, 2},
}}
function A.of(name)
  name = string.lower(tostring(name or ""))
  local kind = name:match("cr[abmr]_([%a]+)")       -- an animal, and its first word; pets are not wild
  if not kind or kind == "dog" or kind == "cat" then return nil end
  for i, a in ipairs(A.list) do if name:find("_" .. a[1], 1, true) then return a, i end end
end
function A.awake(a, hour) if a[4] < a[5] then return hour >= a[4] and hour < a[5] end return hour >= a[4] or hour < a[5] end
return A
