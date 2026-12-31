-- What somebody would say about a car (in testing). Shared: the same file lies in Police duty, Police Supremacy and Traffic stop
-- (tests/stage_copies_test.py).
--   D.of(car)      -> {colour, kind, name, text, shade, plate, look, bare}, or nil when there is nothing to say about it. Read from the car itself
--                     and never made up. shade: "dark blue"; look: the number of its plate's design; plate: words for it; bare: it has no plate
--   D.fits(a, b)   -> does one description fit the other: the same colour and the same kind, or without a colour the same model
--   D.matches(a, b)   the stricter one of the radio: the same model, and neither colour nor plate says otherwise
--   D.say(d)       -> "Karin Sultan, dark blue, plate with oranges". There is no text of a plate in it: the game keeps none that a mod could read
--                     (15 of 15 cars, 2026-12-30), and a made-up one would be another one than the player sees
-- The colour: the paint in its first place, and what vh.paint_colour names for it (new, in testing). The kind: by the size of the model,
-- for the game's own classes of cars are not known. So "a tall car" may be an SUV or a pickup, and that is all a witness saw, too.
return function(vh, n)
  local D = {}
  local PAINT, PLATE = vh.joaat("paint1_colour"), vh.joaat("plate_front_rear")
  local GET = "_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY"
  -- The designs of plates by their numbers, named after the lists of parts (VINCO_Workshop.tsv). Seen on cars: the two with oranges and the white
  -- dolphin. The words of the others follow their names alone; a number that is not here gets no words.
  local LOOKS = {}
  for text, list in pairs({
    ["plate with oranges"] = {0xC56E03B4, 0xF6F10845}, ["plate with a flamingo"] = {0x6FC679EE, 0xB770E7BA}, ["plate with a fish"] = {0x65BFE5E1, 0xA89ECA16},
    ["plate for clean waters"] = {0x1C4F25A0, 0x4FC63242},      -- "Protect Leonida's Waters". 0xB237FA35 is only called "Style 89": nobody knows what is on it, so nothing is said
    ["plate with an alligator"] = {0x99064486, 0xEA8C70FB}, ["plate with a dolphin"] = {0x2A15769B, 0x362A596F, 0x4C6C3B50, 0x51E510E0},
    ["plate of a college"] = {0x4B9EE456, 0x5A687841, 0x1E4489A2, 0x646B0C56}, ["plain plate"] = {0x403F7765, 0xEBABFE73, 0x7A19EB1D, 0xCE6FC3FB, 0x2D08D0F8, 0x78F898F6},
    ["plate from Gloriana"] = {0x618C954F, 0x908D12F3, 0x824E7676, 0xB5873D43, 0x0A63869E, 0x9349F8C9, 0x484CFDB4, 0xF45F0B2F}}) do
    for _, id in ipairs(list) do LOOKS[id] = text end
  end
  local tints, shades, sizes = {}, {}, {}         -- number of a paint -> its word, and the finer one; model -> its kind. false: asked, and nothing known
  local function tr(text) return vh.translate(text) end
  function D.word(rgb)                            -- 0xRRGGBB -> the word anybody would use
    local r, g, b = (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255
    local high, low = math.max(r, g, b), math.min(r, g, b)
    local light, grey = (high + low) / 510, high - low
    if high < 38 then return "black" end
    if grey < 22 or grey < high * 0.16 then return light > 0.82 and "white" or light > 0.55 and "silver" or light > 0.2 and "grey" or "black" end
    local h = high == r and (g - b) / grey % 6 or high == g and (b - r) / grey + 2 or (r - g) / grey + 4
    h = h * 60
    if h < 12 or h >= 345 then return light > 0.72 and "pink" or "red" end
    if h < 45 then return light < 0.36 and "brown" or grey < high * 0.45 and "beige" or "orange" end
    if h < 68 then return grey < high * 0.4 and "beige" or "yellow" end
    if h < 170 then return "green" end
    if h < 255 then return "blue" end
    return h < 300 and "purple" or "pink"
  end
  local DARK, LIGHT = {red = "dark red", green = "dark green", blue = "dark blue", grey = "dark grey"}, {green = "light green", blue = "light blue"}
  function D.shade(rgb)                           -- the same with "dark" or "light" before it, where people say so
    local word = D.word(rgb)
    local r, g, b = (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255
    local light = (math.max(r, g, b) + math.min(r, g, b)) / 510
    return light < 0.27 and DARK[word] or light > 0.62 and LIGHT[word] or word
  end
  local function part(car, slot)                  -- the number of what sits in a place of the car; nil: nothing there
    local ok, id = pcall(n, GET, car, slot)
    id = ok and math.tointeger(id) or 0
    if id == 0 or id == -1 or id & 0xFFFFFFFF == 0xFFFFFFFF or id == slot then return nil end
    return id
  end
  local function colour(car)
    if not vh.has("paint_colour") then return nil end
    local id = part(car, PAINT)
    if not id then return nil end
    if tints[id] == nil then
      local fine, rgb = pcall(vh.paint_colour, id)
      rgb = fine and math.type(rgb) == "integer" and rgb
      tints[id], shades[id] = rgb and D.word(rgb) or false, rgb and D.shade(rgb) or nil
    end
    return tints[id] or nil, shades[id]
  end
  local function plate(car)                       -- -> the number of its design, words for it, and whether there is none at all
    local id = part(car, PLATE)
    if id then id = id & 0xFFFFFFFF return id, LOOKS[id], nil end
    local ok, kind = pcall(n, "VEHICLE::GET_VEHICLE_PLATE_TYPE", car)
    return nil, nil, ok and kind == 3 or nil      -- 3: none (measured on a motorcycle and an air mule)
  end
  function D.kind(low, high)                      -- by the corners of its model: long y, wide x, high z
    local long, wide, tall = high.y - low.y, high.x - low.x, high.z - low.z
    if wide < 1.25 and long < 3.2 then return "motorcycle" end
    if long > 7.5 or tall > 2.9 then return "lorry or bus" end
    if tall > 2.15 then return "van" end
    if tall > 1.68 then return "tall car" end
    if tall < 1.3 then return "low sports car" end
    return "ordinary car"
  end
  function D.of(car)
    local key = vh.model_key(car)
    if not key then return nil end
    if sizes[key] == nil then
      local low, high
      if vh.has("model_size") and math.type(key) == "integer" then low, high = vh.model_size(key) end
      sizes[key] = type(low) == "table" and type(high) == "table" and D.kind(low, high) or false
    end
    local name = vh.model_name(key)
    name = name and tostring(name):gsub(" %b()$", ""):sub(1, 40) or nil
    local tint, shade = colour(car)
    local look, words, bare = plate(car)
    local d = {colour = tint, kind = sizes[key] or nil, name = name, shade = shade, look = look, plate = words, bare = bare}
    if d.colour and d.kind then d.text = tr(d.colour) .. ", " .. tr(d.kind)
    elseif d.name then d.text = d.name else return nil end
    return d
  end
  function D.fits(a, b)
    if not a or not b then return false end
    if a.colour and b.colour and a.kind and b.kind then return a.colour == b.colour and a.kind == b.kind end
    return a.name ~= nil and a.name == b.name
  end
  function D.matches(a, b)
    if not a or not b or not a.name or a.name ~= b.name then return false end
    if a.colour and b.colour and a.colour ~= b.colour then return false end
    if a.look and b.look and a.look ~= b.look then return false end
    return not (a.look and b.bare or a.bare and b.look)
  end
  function D.say(d)
    local out = {d.name or d.kind and tr(d.kind) or nil}
    if d.shade or d.colour then out[#out + 1] = tr(d.shade or d.colour) end
    if d.plate then out[#out + 1] = tr(d.plate) elseif d.bare and d.kind ~= "motorcycle" then out[#out + 1] = tr("no plate") end
    return table.concat(out, ", ")
  end
  return D
end
