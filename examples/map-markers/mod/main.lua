-- Places on the map: keeps up to ten, shows them, and offers them to the part "Map markers" of Better Life for its route.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local ID <const>, MOST <const> = "map-markers-example", 10
local COLOURS <const> = {"green", "yellow", "red", "purple"}
local show                                                     -- puts the markers on the map; written further down
local cfg, setup = vh.settings{title = "Looks",
  {id = "show", label = "Show them on the map", default = true},
  {id = "colour", label = "Colour", options = {{"green", "Green"}, {"yellow", "Yellow"}, {"red", "Red"}, {"purple", "Purple"}}},
  {id = "size", label = "Size", min = 0.5, max = 2, step = 0.25, default = 1},
  changed = function() show() end,
}
local page = vh.page("Markers on the map")
local places = vh.store.get("places", {})                      -- {name, x, y, z}
local marks = {}                                               -- the ids of what is on the map now

function show()
  for _, id in ipairs(marks) do vh.marker_remove(id) end
  marks = {}
  if not cfg.show then return end
  for _, p in ipairs(places) do
    local id = vh.marker_add(p)
    if id then                                                 -- nil: the game has no more room for one
      vh.marker_colour(id, cfg.colour)
      vh.marker_scale(id, cfg.size)
      marks[#marks + 1] = id
    end
  end
end
local function tell()                                          -- for everybody who shows places
  vh.emit("places", {from = ID, list = places})
end

local build
local function changed()
  vh.store.set("places", places)
  show()
  tell()
  build()
end
local function keep()
  if #places >= MOST then return vh.notify("Ten places are kept. Take one away first") end
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local road, _, area = vh.street(at)
  vh.ask_text("Name of this place", road or area or "My place", function(name)
    places[#places + 1] = {name = name, x = at.x, y = at.y, z = at.z}       -- where you stood when you pressed it
    changed()
  end)
end
function build()
  page:clear()
  page:action("Keep this place", keep)
  page:link("Looks", setup)
  if #places > 0 then page:section("Your places") end
  for i, p in ipairs(places) do
    page:action("Forget " .. p.name, function() table.remove(places, i) changed() end)
  end
end

vh.on("places_ask", tell)                                      -- somebody started after us and wants to know
vh.on("player_spawned", function() show() end)                                  -- a load takes the markers away
build()
show()
tell()
