-- Map markers: your own markers on the map with a name and a colour, the car you left, 2,423 real places of Leonida with symbols, and an
-- arrow at the top of the screen that leads you to any of them. mine.lua holds the markers and the car, this file all the rest.
-- Part of Better Life. VINCO (PolyForm Noncommercial 1.0.0).
--
-- The base for other mods. They work without this one; with it, their places are listed here and can be walked to:
--   this mod asks    vh.emit("places_ask", {})
--   a mod answers    vh.emit("places", {from = "Clinics", list = {{name = "...", x = 1, y = 2, z = 3}, ...}})      at most 24
--   lead me there    vh.emit("guide_to", {name = "...", x = 1, y = 2, z = 3, from = "Street life"})      kind = "hospital" (a kind below): its symbol
--   not any more     vh.emit("guide_off", {from = "Street life"})
--   real places      vh.emit("place_find", {["for"] = "friends", kinds = {"food", "fun"}, from = 100, to = 800})
--   the answer       "place_found" {["for"] = "friends", list = {{name, kind, x, y, what, ground}, ...}}      the nearest 12
--                    most: up to 40 of them; words = {"station"}: only places with one of these words in the name
--                    kinds: those of KINDS below, or a group (food, shop, fun, sight, hotel, service, transport, help, gas); kind is
--                    what was asked for, what the exact kind, ground the height there (a few metres off, may be missing), open whether
--                    such a place is usually open now (missing: always)
-- more.lua: the part of town, opening hours, signs for dates and work. world.lua: all places on the map of the pause menu, and which you can walk into.
-- places.txt: "Open GTA 6 Map" and "GTA VI Landmarks Data" (gtadb.org), both CC BY 4.0 (its head says what was changed).

-- The players' stores hold the number of a colour, so the order stays.
local COLOURS = {"red", "orange", "yellow", "gold", "green", "light_blue", "purple", "pink", "white", "grey"}
local NAMES = {"Red", "Orange", "Yellow", "Gold", "Green", "Light blue", "Purple", "Pink", "White", "Grey"}
local cfg = {car = true, arrow = true, hours = true}           -- the settings; the page fills the rest in
local others, pick = {}, 1                       -- places of other mods: name of the mod -> {list, at}; the one chosen of them
local target                                     -- where the arrow leads: {name, x, y, z, from, kind, ground, of} or nil
local page, build
local more, world                                -- more.lua, world.lua

local function n(name, ...) return vh.native(name, ...) end
local function here() local p = n("PLAYER::PLAYER_PED_ID"); return p and n("ENTITY::GET_ENTITY_COORDS", p, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function distText(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function away(s) local p = here(); return p and distText(flat(p, s)) or "-" end

-- ---------------------------------------------------------------------------------------------------- the way there
local function lead(to, from)
  target = {name = tostring(to.name or "Marker"):sub(1, 40), x = to.x, y = to.y, z = to.z or 0, from = from, kind = to.what or to.kind,
            ground = to.ground or to.z ~= 0 and to.z or nil}
  vh.notify("This way: " .. target.name .. ", " .. away(target))
end
local function stopLead() target = nil end
vh.on("guide_to", function(_, v)
  if type(v) ~= "table" or type(v.x) ~= "number" or type(v.y) ~= "number" or not cfg.others then return end
  if target and not target.from then return end  -- your own choice stays
  lead(v, tostring(v.from or "another mod"))
end)
vh.on("guide_off", function(_, v) if target and target.from and type(v) == "table" and v.from == target.from then target = nil end end)
vh.on("places", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  local list = {}
  for _, s in ipairs(v.list) do
    if #list < 24 and type(s) == "table" and type(s.x) == "number" and type(s.y) == "number" then
      list[#list + 1] = {name = tostring(s.name or "A place"):sub(1, 40), x = s.x, y = s.y, z = tonumber(s.z) or 0}
    end
  end
  local from = tostring(v.from or "Another mod"):sub(1, 30)
  local was = others[from] and others[from].list
  local new = not was or #was ~= #list
  for i, s in ipairs(list) do new = new or was[i].name ~= s.name or was[i].x ~= s.x or was[i].y ~= s.y end
  others[from] = {list = list, at = vh.ticks()}
  if new then build() end
end)
-- ---------------------------------------------------------------------------------------------------- real places
-- id, name on the page, symbol (vh.draw_icon), colour (its number in COLOURS), the game's own icon for the map, the group it was in
-- before 2026-12-22 (place_find still takes these), and whether its symbol shows from the start.
-- The icons: names of the game's sprite table, most of them seen on markers of the running game.
-- There is none for a hospital, a fire station or a court; those marked ~ stand in.
local KINDS = {
  {"hospital", "Hospitals", "cross", 1, "BLIP_MISSION_AMBULANCE", "help", true},          -- ~
  {"pharmacy", "Pharmacies", "pill", 5, "BLIP_STORE_CONVENIENCE", "shop", true},          -- ~
  {"police", "Police", "shield", 6, "BLIP_LOCATION_POLICE_STATION", "help", true},
  {"fire", "Fire stations", "flame", 2, "BLIP_EMOJI_FIRE", "help", true},                 -- ~
  {"prison", "Prisons", "bars", 10, "BLIP_LOCATION_PRISON", "help", true},
  {"court", "Courts", "scales", 7, "BLIP_LOCATION_MONUMENT", "help", true},               -- ~
  {"guard", "Coast Guard and military", "anchor", 10, nil, "help", true},
  {"civic", "Town halls, post and offices", "hall", 7, "BLIP_LOCATION_MONUMENT", "help", true},      -- ~
  {"school", "Schools and libraries", "book", 7, nil, "service", true},
  {"bank", "Banks", "bank", 5, "BLIP_LOCATION_BANK", "service", true},
  {"atm", "Cash machines", "card", 5, "BLIP_AMBIENT_ATM"},
  {"loan", "Payday loans", "coins", 4, "BLIP_AMBIENT_STORE_LOANS", "service"},
  {"gas", "Fuel stations", "pump", 2, "BLIP_STORE_GAS_STATION", "gas", true},
  {"charger", "Charging points", "bolt", 5, "BLIP_AMBIENT_CHARGE_STATION"},
  {"repair", "Repair and tuning", "wrench", 6, "BLIP_STORE_PAYNSPRAY", "service", true},
  {"garage", "Garages", "garage", 6, "BLIP_GARAGE", "service", true},
  {"wash", "Car washes", "drop", 6, "BLIP_STORE_CAR_WASH", "service"},
  {"dealer", "Car dealers", "car", 7, "BLIP_AMBIENT_STORE_CAR_SHOWROOM", "service", true},
  {"rental", "Vehicle rental", "key", 7, "BLIP_LOCATION_CAR_RENTAL", "service"},
  {"parking", "Parking garages", "parking", 6, "BLIP_PARKING"},
  {"gun", "Gun shops", "gun", 1, "BLIP_STORE_GUN", "shop", true},
  {"range", "Shooting ranges", "target", 1, "BLIP_STORE_GUN_RANGE", "fun"},
  {"clothes", "Clothes and shoes", "shirt", 8, "BLIP_STORE_CLOTHES", "shop", true},
  {"shop", "Shops", "bag", 5, "BLIP_STORE_CONVENIENCE", "shop"},
  {"electronics", "Electronics", "screen", 6, "BLIP_STORE_ELECTRONICS", "shop"},
  {"pawn", "Pawn shops and jewellers", "gem", 4, "BLIP_STORE_PAWN", "shop"},
  {"hair", "Hairdressers", "scissors", 8, "BLIP_STORE_BARBER", "service"},
  {"tattoo", "Tattoo studios", "needle", 8, "BLIP_STORE_TATTOO", "service"},
  {"gym", "Gyms", "dumbbell", 2, "BLIP_ACTIVITY_GYM", "fun", true},
  {"food", "Restaurants and cafes", "fork", 2, "BLIP_STORE_FOOD", "food"},
  {"bar", "Bars", "glass", 7, "BLIP_STORE_BAR", "food"},
  {"snack", "Street food", "cup", 2, "BLIP_STORE_FOOD"},
  {"club", "Night clubs", "note", 8, "BLIP_LOCATION_NIGHTCLUB", "fun", true},
  {"fun", "Going out", "ticket", 8, "BLIP_AMBIENT_ARCADE", "fun"},
  {"stadium", "Stadiums and race tracks", "trophy", 4, "BLIP_LOCATION_MONUMENT", "fun", true},       -- ~
  {"sight", "Sights and nature", "star", 4, "BLIP_AMBIENT_LANDMARK", "sight", true},
  {"church", "Churches", "church", 10, "BLIP_LOCATION_MONUMENT", "sight"},                -- ~
  {"hotel", "Hotels", "bed", 6, "BLIP_LOCATION_HOTEL", "hotel", true},
  {"service", "Other services", "gear", 10, nil, "service"},
  {"bus", "Bus stops", "bus", 6, "BLIP_AMBIENT_BUS_STOP"},
  {"train", "Stations", "train", 6, "BLIP_LOCATION_TRAIN_STATION", "transport", true},
  {"plane", "Airports", "plane", 6, "BLIP_PLANE", "transport", true},
  {"heli", "Helipads", "helicopter", 6, "BLIP_LOCATION_HELIPAD", "transport"},
  {"boat", "Harbours and marinas", "boat", 6, "BLIP_LOCATION_DOCK", "transport", true},
  {"transport", "Other transport", "signpost", 6, nil, "transport"},
  {"gang", "Hideouts", "mask", 10, "BLIP_LOCATION_GANG_HIDEOUT"},
}
-- the plates behind the symbols, in the order of COLOURS
local PLATE = {0xE5484DFF, 0xF28C28FF, 0xE0B400FF, 0xC99700FF, 0x2EA66FFF, 0x3B8FE0FF, 0x8B5CF6FF, 0xE05297FF, 0xE8ECF2FF, 0x6B7684FF}
local OTHER = {id = "other", icon = "flag", colour = 3}      -- a goal that is no place of ours
local KIND, KIND_NAMES = {}, {}
local keptKinds = vh.store.get("kinds", {})      -- what the player changed: id -> {see = bool, map = bool, colour = number, world = bool}
for i, k in ipairs(KINDS) do
  local m = type(keptKinds[k[1]]) == "table" and keptKinds[k[1]] or {}
  local see = m.see
  if see == nil then see = k[7] == true end
  KINDS[i] = {id = k[1], name = k[2], icon = k[3], colour = COLOURS[m.colour] and m.colour or k[4], sprite = k[5], group = k[6], see = see, map = m.map == true, world = m.world ~= false}      -- map: markers of the game; world: with its name on the world map, all of them at first
  KIND[k[1]], KIND_NAMES[i] = KINDS[i], k[2]
end
local CELL = 250                                 -- metres: the places lie in squares, so looking around costs next to nothing
local town, cells, near, kindPick, nearPick = nil, {}, {}, 1, 1
local function cell(x, y) return math.floor(x / CELL) * 4096 + math.floor(y / CELL) end
local function readTown()                        -- once, when it is first asked for
  if town then return town end
  town = {}
  for line in ((vh.has("read_file") and vh.read_file("places.txt")) or ""):gmatch("[^\r\n]+") do
    local kind, x, y, z, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|([%-%d%.]*)|(.+)$")
    x, y = tonumber(x), tonumber(y)
    if KIND[kind] and x and y then
      local s, c = {kind = kind, x = x, y = y, ground = tonumber(z), name = name}, cell(x, y)
      town[#town + 1] = s
      cells[c] = cells[c] or {}
      table.insert(cells[c], s)
    end
  end
  return town
end
local function nearer(a, b) if a.d ~= b.d then return a.d < b.d end return a.name < b.name end
local function townNear(asked, from, to, most, exact, words)      -- the nearest of these kinds or groups (exact: kinds only), that far away
  local p, out = here(), {}
  if not p then return out end
  for _, s in ipairs(readTown()) do
    local group = not exact and KIND[s.kind].group
    local fits = asked[s.kind] or group and asked[group]
    if fits and words then
      fits = false
      for _, w in ipairs(words) do fits = fits or s.name:lower():find(tostring(w):lower(), 1, true) ~= nil end
    end
    if fits then
      local d = flat(p, s)
      if d >= from and d <= to then
        out[#out + 1] = {name = s.name, kind = asked[s.kind] and s.kind or group, what = s.kind, x = s.x, y = s.y, ground = s.ground, d = d}
      end
    end
  end
  table.sort(out, nearer)
  for i = #out, most + 1, -1 do out[i] = nil end
  return out
end
vh.on("place_find", function(_, v)
  if type(v) ~= "table" or type(v.kinds) ~= "table" then return end
  local asked = {}
  for _, k in ipairs(v.kinds) do asked[k] = true end
  local list, most = {}, math.floor(math.max(1, math.min(40, tonumber(v.most) or 12)))
  for i, s in ipairs(townNear(asked, tonumber(v.from) or 0, tonumber(v.to) or 1000, most, nil, type(v.words) == "table" and v.words or nil)) do
    list[i] = {name = s.name, kind = s.kind, what = s.what, x = s.x, y = s.y, ground = s.ground, open = more and (more.open(s.what))}
  end
  vh.emit("place_found", {["for"] = v["for"], list = list})
end)

local mine                                       -- mine.lua: your markers and your car
-- ---------------------------------------------------------------------------------------------------- symbols in the world
-- Our own drawing: a round plate with the kind's symbol over the place, its name and distance below. They fade with the distance
-- and towards the middle of the view, where you aim and drive. The menu leaves them out in cutscenes, menus and clean mode.
local canDraw = vh.has("draw_icon") and vh.has("world_to_screen") and vh.has("draw_text")
local around, nextLook = {}, 0
local indoors = false                            -- in a room only the goal shows: the others hung in its walls (seen 2026-12-26, a pharmacy 75 yd away)
local function lookAround(p)                     -- twice a second: the places in reach whose symbol is on
  readTown()
  local range, seen, list = cfg.range or 150, {}, {}
  for cx = p.x - range, p.x + range + CELL, CELL do
    for cy = p.y - range, p.y + range + CELL, CELL do
      local c = cell(cx, cy)
      if not seen[c] then
        seen[c] = true
        for _, s in ipairs(cells[c] or {}) do
          s.d = flat(p, s)
          if KIND[s.kind].see and s.d < range then list[#list + 1] = s end
        end
      end
    end
  end
  table.sort(list, nearer)
  for i = #list, 13, -1 do list[i] = nil end     -- some of them lie behind you
  around = list
end
local function clamp(v) return math.max(0, math.min(1, v)) end
local drawn = {}
-- What stands under a symbol: how far it is, and whether it is shut. Put together twice a second for each place (until 2026-12-26 in every
-- picture: the units and the hour were asked and two texts built for each symbol, sixty times a second).
local words = setmetatable({}, {__mode = "k"})   -- place -> {till, far, shut}
local function wordsOf(key, s, d)
  local now = vh.ticks()
  local w = words[key]
  if not w or now >= w.till then
    w = {till = now + 500, far = (s.sub and s.sub .. ", " or "") .. distText(d), shut = s.kind and more.shut(s.kind) or nil}
    words[key] = w
  end
  return w
end
local function line(text, x, y, size, alpha)
  vh.draw_text(text, x + 0.0006, y + 0.001, size, 0x00000000 | alpha * 3 // 4, 1)
  vh.draw_text(text, x, y, size, 0xF2F5F900 | alpha, 1)
end
local function symbol(s, kind, p, full, key)     -- true when it is on the screen; full: the goal, which does not fade with the distance; key: whose words these are
  local d = flat(p, s)
  -- 4 m over the ground there; without a height, over your own head
  local x, y = vh.world_to_screen(s.x, s.y, (s.ground or p.z) + 4 + math.min(6, d * 0.02))
  if not x or x < 0.03 or x > 0.97 or y < 0.06 or y > 0.90 then return false end
  local middle = math.sqrt(((x - 0.5) / 0.14) ^ 2 + ((y - 0.5) / 0.20) ^ 2)
  local range = cfg.range or 150
  local a = clamp((middle - 0.8) / 0.4) * clamp((d - 6) / 8) * (full and 1 or clamp((range - d) / (range * 0.5)))
  if a < 0.06 then return false end
  for _, o in ipairs(drawn) do if math.abs(o.x - x) < 0.075 and math.abs(o.y - y) < 0.075 then return false end end
  drawn[#drawn + 1] = {x = x, y = y}
  if vh.has("draw_over") then vh.draw_over(s.x, s.y, (s.ground or p.z) + 4 + math.min(6, d * 0.02)) end      -- it stays with the place between two pictures too
  local size = 0.026 + 0.014 * clamp(1 - d / 150)
  local alpha = math.floor(235 * a)
  local ink = (kind.colour == 3 or kind.colour == 9) and 0x10141A00 or 0xFFFFFF00      -- dark on yellow and white
  vh.draw_icon(kind.icon, x, y, size, ink | alpha, (PLATE[kind.colour] & 0xFFFFFF00) | alpha)
  local below = y + size * 0.56
  local w = wordsOf(key or s, s, d)
  line(s.name, x, below, 0.016, alpha)
  line(w.far, x, below + 0.018, 0.014, alpha)
  if w.shut then line(w.shut, x, below + 0.034, 0.014, alpha) end
  if vh.has("draw_over") then vh.draw_over() end
  return true
end
vh.on_frame(function()
  more.frame()
  if not target and not (cfg.symbols and canDraw) then return end
  local p = here()
  if not p then return end
  if target and target.of then target.x, target.y = target.of.x, target.of.y end      -- your car may have rolled on
  if cfg.symbols and canDraw then
    drawn = {}
    if target then symbol(target, KIND[target.kind] or OTHER, p, true) end
    local now = vh.ticks()
    if now >= nextLook then
      nextLook, indoors = now + 500, (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", n("PLAYER::PLAYER_PED_ID")) or 0) ~= 0
      lookAround(p)
    end
    local left = indoors and 0 or cfg.most or 4
    for _, s in ipairs(more.near()) do           -- dates and work first
      if left <= 0 or s.d > 400 then break end
      if symbol(s, s, p) then left = left - 1 end
    end
    for _, s in ipairs(mine.spots()) do
      if left <= 0 then break end
      if s.star and s ~= (target and target.of) and symbol({name = mine.name(s), x = s.x, y = s.y, ground = s.z ~= 0 and s.z or nil}, {icon = "star", colour = s.colour}, p, false, s) then left = left - 1 end
    end
    for _, s in ipairs(around) do
      if left <= 0 then break end
      if not (target and flat(target, s) < 5) and symbol(s, KIND[s.kind], p) then left = left - 1 end
    end
  end
  if not target or not cfg.arrow then return end
  local d = flat(p, target)
  if d < 12 then
    vh.notify("You are there: " .. target.name)
    target = nil
    return
  end
  local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  -- a heading: left of north is positive. The game gives the camera's in radians (measured 2026-12-22).
  local angle = -math.deg(math.atan(target.x - p.x, target.y - p.y)) - math.deg(cam and cam.z or 0)
  if vh.has("draw_mark") then vh.draw_mark(0.5, 0.115, 0.032, -angle, 0xFFD23FFF) end
  vh.task_line("way", {left = target.name, mid = "      ", right = distText(d)})   -- the arrow stands in the middle
end)

-- ---------------------------------------------------------------------------------------------------- whole kinds on the map
-- The nearest places of the kinds you switched on, with the game's icon where it has one, else as a coloured marker. Without the
-- place's name: a marker's name is a key of the game's own text table (docs/lua-api.md, vh.marker_name), not free text.
-- A few at a time, and only looked at again after 200 m: the game's map has a limited number of markers for everything.
-- Only where the menu cannot draw places with their names (world.lua): both together would show everything twice.
local MOST_MARKS, STEP = 40, 6
local marks, markedAt, markAgain, noMarks = {}, nil, true, false      -- marks: place -> marker id
local function dressPlace(id, s)
  local kind = KIND[s.kind]
  if cfg.icons and kind.sprite and vh.has("marker_sprite") then vh.marker_sprite(id, kind.sprite) end
  if vh.has("marker_colour") then vh.marker_colour(id, COLOURS[kind.colour]) end
end
local function newMarks(kind)                    -- a kind was switched or changed: its markers are made again
  for s, id in pairs(marks) do if not kind or s.kind == kind then vh.marker_remove(id); marks[s] = nil end end
  markAgain, noMarks = true, false
end
local function placeMarks()
  local on = false
  for _, k in ipairs(KINDS) do on = on or k.map and not world.can() end
  if not on and not next(marks) then return end
  local p = here()
  if not p or noMarks or not markAgain and markedAt and flat(p, markedAt) < 200 then return end
  local lists, all, want = {}, {}, {}
  for _, s in ipairs(readTown()) do
    if on and KIND[s.kind].map then
      lists[s.kind] = lists[s.kind] or {}
      table.insert(lists[s.kind], s)
      s.d = flat(p, s)
    end
  end
  for _, l in pairs(lists) do
    table.sort(l, nearer)
    for i = 1, math.min(#l, cfg.each or 10) do all[#all + 1] = l[i] end
  end
  table.sort(all, nearer)
  for i = 1, math.min(#all, MOST_MARKS) do want[all[i]] = true end
  for s, id in pairs(marks) do if not want[s] then vh.marker_remove(id); marks[s] = nil end end
  local made = 0
  markAgain = false
  for i = 1, math.min(#all, MOST_MARKS) do
    local s = all[i]
    if not marks[s] then
      if made >= STEP then markAgain = true; break end      -- the rest a second later
      local at = {x = s.x, y = s.y, z = s.ground or p.z}
      local id = vh.marker_add(at, vh.joaat("blip_style_store")) or vh.marker_add(at, "objective")
      if not id then
        noMarks = true
        vh.notify("The map takes no more markers: show fewer kinds")
        break
      end
      marks[s], made = id, made + 1
      dressPlace(id, s)
    end
  end
  markedAt = {x = p.x, y = p.y}
end
vh.every(1000, placeMarks)
vh.on("player_spawned", function() vh.after(3000, function() newMarks() end) end)      -- a load may have taken them off the map
local function keepKind(k)
  keptKinds[k.id] = {see = k.see, map = k.map, colour = k.colour, world = k.world}
  vh.store.set("kinds", keptKinds)
end
local function findTown()
  near, nearPick = townNear({[KINDS[kindPick].id] = true}, 0, 1e6, 10, true), 1
  build()
end

-- ---------------------------------------------------------------------------------------------------- your markers and your car
page = vh.page("Map markers")
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "map-markers")
more = load(vh.read_file("more.lua"), "=more")()(vh, S, {position = here, flat = flat, cfg = function() return cfg end, lead = function(p, name) lead({name = name, x = p.x, y = p.y, z = p.z}) end})
vh.every(1000, function() more.notes(mine.spots(), here()) end)
mine = load(vh.read_file("mine.lua"), "=mine")()(vh, {
  page = page, colours = COLOURS, colour_names = NAMES, position = here, away = away,
  cfg = function() return cfg end,
  rebuild = function() build() end,
  lead = function(p, name)                       -- your own choice: other mods may not change it
    lead({name = name, x = p.x, y = p.y, z = p.z})
    target.of = p                                -- whom it leads to: the arrow goes along when that moves
  end,
  stop = stopLead,
  drop = function(p) if target and target.of == p then target = nil end end,
  named = function(p, name) if target and target.of == p then target.name = name end end,
})
local function allPlaces()                       -- of the other mods, nearest first
  local out, p = {}, here()
  for from, o in pairs(others) do
    for _, s in ipairs(o.list) do out[#out + 1] = {name = s.name, x = s.x, y = s.y, z = s.z, from = from, d = p and flat(p, s) or 0} end
  end
  table.sort(out, function(a, b) if a.d ~= b.d then return a.d < b.d end return a.name < b.name end)
  return out
end


function build()
  page:clear()
  page:section("Status")
  page:status("Leading you to", function() return target and target.name .. ", " .. away(target) or "nowhere" end)
  page:status("My car", function()
    local p = mine.car()
    local d = p and away(p) or "-"
    return d == "-" and d or d .. " away"
  end)
  more.rows(page)
  mine.rows()
  page:section("Places in Leonida")
  page:choice("What are you looking for", KIND_NAMES, kindPick, function(i) kindPick = i; findTown() end)
  if #near == 0 then page:action("Show the nearest ten", findTown)
  else
    local names = {}
    for i, s in ipairs(near) do names[i] = s.name end
    page:choice("The nearest ten", names, nearPick, function(i) nearPick = i end)
    page:status("How far", function() return near[nearPick] and away(near[nearPick]) or "-" end)
    page:status("Open", function() return near[nearPick] and more.says(near[nearPick].what) or "-" end)
    page:action("Lead me to this place", function()
      local s = near[nearPick]
      if s then lead({name = s.name, x = s.x, y = s.y, z = s.ground, kind = s.what}) end
    end)
    page:action("Mark this place", function()
      local s, p = near[nearPick], here()
      if s and p then mine.add({x = s.x, y = s.y, z = s.ground or p.z}, s.name) end
    end)
    page:action("Look again from here", findTown)
  end
  local kind = KINDS[kindPick]
  page:toggle("Show their symbol when I am near", kind.see, function(on) kind.see = on; nextLook = 0; keepKind(kind) end)
  page:help("The kind chosen above: a symbol in the world over each place, with its name and distance.")
  if world.can() then
    page:toggle("Show them on the map", kind.world, function(on) kind.world = on; keepKind(kind); world.again(); world.build() end)
    page:help("All of this kind with their names on the map of the pause menu. The page *World map* has all kinds in one list.")
  else
    page:toggle("Show them on the map", kind.map, function(on) kind.map = on; newMarks(kind.id); keepKind(kind) end)
    page:help("The nearest of this kind as markers on the map and the minimap. At most " .. MOST_MARKS .. " of all kinds together.")
  end
  page:choice("Their colour", NAMES, kind.colour, function(i) kind.colour = i; newMarks(kind.id); keepKind(kind); world.again() end)
  page:action("Take all kinds off the map", function()
    if world.can() then world.none(); return build() end
    for _, k in ipairs(KINDS) do if k.map then k.map = false; keepKind(k) end end
    newMarks()
    build()
  end)
  page:help("Real places of the game from Open GTA 6 Map and GTA VI Landmarks Data (gtadb.org), CC BY 4.0. People placed them on a map, so some are a little off.")
  local list = allPlaces()
  if #list > 0 then
    page:section("Places of other mods")
    local names = {}
    for i, s in ipairs(list) do names[i] = s.name .. " (" .. s.from .. ")" end
    pick = math.min(pick, #list)
    page:choice("Place", names, pick, function(i) pick = i end)
    page:status("How far", function() return list[pick] and away(list[pick]) or "-" end)
    page:action("Lead me there", function() lead(list[pick]) end)
    page:action("Nearest first again", function() pick = 1; build() end)
    page:help("Your homes, clinics and race tracks, when those mods are on.")
  end
  local rows = {
    {id = "car", label = "Keep my parked car on the map", section = "Settings", default = true},
    {id = "cars", label = "All my cars on the map", default = false, help = "Those you own, from Market apps. Off: you have to know where you parked."},
    {id = "arrow", label = "Arrow on the screen", default = true, help = "Points the way as the crow flies, with the distance."},
    {id = "symbols", label = "Symbols in the world", default = true, help = "A cross over a hospital, a pump over a fuel station: over places near you and the one you are led to. In a room only that one. Never in the middle of the view. Each kind can be switched in Places in Leonida."},
    {id = "range", label = "Symbols up to", min = 50, max = 400, step = 25, default = 150, unit = "m"},
    {id = "most", label = "Symbols at once", min = 1, max = 6, step = 1, default = 4},
    {id = "area", label = "Name of the part of town when I get there", default = true},
    {id = "hours", label = "Usual opening hours at the symbols", default = true, help = "By the kind of place. The game does not tell its own, so a single shop may differ."},
    {id = "dates", label = "Signs for my dates and for work", default = true, help = "Dates of the next game day stand on the map, too. They come from the parts that make dates and offer work."},
    {id = "others", label = "Other mods may lead me", default = true, help = "Street life shows the way to a tourist's goal, for example. Your own choice always comes first."},
  }
  if not world.can() then                        -- the markers of the game need these two
    table.insert(rows, 7, {id = "each", label = "On the map: how many of a kind", min = 5, max = 20, step = 5, default = 10})
    table.insert(rows, 8, {id = "icons", label = "The game's icons on the map", default = true, help = "Off: plain coloured markers. In testing."})
  end
  cfg = page:settings(rows, function(id)
    if id == "car" or id == "cars" then mine.car_setting() elseif id == "each" or id == "icons" then newMarks() elseif id == "range" then nextLook = 0 elseif id == "hours" then world.again() end
  end)
  page:section("Keys")
  page:key("mark", "Mark this spot", nil, mine.here)
end

world = load(vh.read_file("world.lua"), "=world")()(vh, {
  kinds = KIND, colours = COLOURS, cells = cells, cell = cell, town = readTown, flat = flat, here = here, hours = more.usual, keep = keepKind,
  cfg = function() return cfg end, old = function() newMarks() build() end,
})
mine.start()
build()
mine.car_setting()                               -- shows the car you left: the settings came with the page
vh.after(1500, function() vh.emit("places_ask", {}) end)
vh.every(60000, function()
  local gone
  for from, o in pairs(others) do if vh.ticks() - o.at > 90000 then others[from], gone = nil, true end end   -- its mod is off
  if gone then build() end
  vh.emit("places_ask", {})
end)
vh.on_stop(function() more.stop() world.stop() newMarks() end)      -- the last one: it takes everything off the map
