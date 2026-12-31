-- Map markers: all places of Leonida on the map of the pause menu, with their names (vh.map_places, docs/map-places.md): which kinds stand
-- there, and which places you can walk into. main.lua loads this file and hands over "app". On a menu without vh.map_places, or in a game
-- whose map it cannot draw on, main.lua puts its few markers of the game there as before. Part of Better Life. VINCO (PolyForm Noncommercial 1.0.0).
--   rooms     asked for with "rooms_ask" {}; the answer comes in pieces: "rooms" {from = "shops", part = 1, parts = 3, list = {{id, x, y, z, kind, name}, ...}}.
--             kind is one of KINDS in main.lua, name a word for what it is ("Cafe"). An empty list: they are gone.
return function(vh, app)
  local M = {}
  local REACH = 14                               -- metres between a room and the place on the map it belongs to: people placed those by eye
  local ALWAYS = {hospital = true, police = true, fire = true, gas = true, atm = true, hotel = true}      -- worth saying; a view is not "open"
  local SECTIONS = {
    {"Help and offices", {"hospital", "pharmacy", "police", "fire", "prison", "court", "guard", "civic", "school"}},
    {"Money", {"bank", "atm", "loan", "pawn"}},
    {"Cars", {"gas", "charger", "repair", "garage", "wash", "dealer", "rental", "parking"}},
    {"Shops", {"gun", "clothes", "shop", "electronics", "hair", "tattoo", "service"}},
    {"Eating and going out", {"food", "snack", "bar", "club", "fun", "gym", "range", "stadium"}},
    {"Sights and hotels", {"sight", "church", "hotel", "gang"}},
    {"Getting about", {"bus", "train", "plane", "heli", "boat", "transport"}},
  }
  -- What there is to find and to do (finds.txt): id, name, symbol, colour. The finds are off at first, so that nothing is given away.
  local FINDS = {
    {"Things to do", true, {{"race", "Races", "trophy", "orange"}, {"stunt", "Stunt jumps, knife flights and low bridges", "car", "red"}, {"chute", "Parachutes and base jumps", "plane", "light_blue"},
      {"hunt", "Hunting grounds", "target", "gold"}, {"fish", "Fishing spots", "anchor", "light_blue"}, {"game", "Games and training", "dumbbell", "green"}, {"dive", "To discover under water", "drop", "light_blue"}}},
    {"Things to find", false, {{"package", "Hidden packages", "bag", "green"}, {"loot", "Loot boxes", "garage", "yellow"}, {"scoop", "Scoop containers", "cup", "pink"}, {"safe", "Safes", "key", "gold"},
      {"meteor", "Meteorites", "star", "purple"}, {"card", "Collector cards", "card", "orange"}, {"magazine", "Magazines and comics", "book", "pink"}, {"flamingo", "Flamingos", "flag", "pink"},
      {"treasure", "Treasures and doubloons", "coins", "gold"}, {"watch", "Luxury watches", "gem", "yellow"}, {"weapon", "Weapons to find", "gun", "grey"}, {"wear", "Clothes to find", "shirt", "purple"},
      {"curious", "Curiosities", "signpost", "white"}, {"art", "Street art", "scissors", "pink"}, {"tow", "Cash machines to tow away", "wrench", "green"}}},
  }
  local kept, found, given = vh.store.get("finds", {}), nil, 0  -- id -> true or false, what the player chose; the file; how many stand there
  if type(kept) ~= "table" then kept = {} end
  local function wanted(id, first) if kept[id] == nil then return first end return kept[id] == true end
  local function findList()
    local on, out = {}, {}
    for _, s in ipairs(FINDS) do for _, k in ipairs(s[3]) do if wanted(k[1], s[2]) then on[k[1]] = k end end end
    if not next(on) then return out end
    if not found then
      found = {}
      for line in ((vh.has("read_file") and vh.read_file("finds.txt")) or ""):gmatch("[^\r\n]+") do
        local kind, x, y, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
        if kind then found[#found + 1] = {kind, tonumber(x), tonumber(y), name} end
      end
    end
    for _, f in ipairs(found) do
      local k = on[f[1]]
      if k then out[#out + 1] = {name = f[4], x = f[2], y = f[3], icon = k[3], colour = k[4], group = k[2]} end
    end
    return out
  end
  local rooms, pieces = {}, nil                  -- the rooms you can walk into; those of an answer that is still coming: {n = how many pieces, [i] = list}
  local refused, waits = false, false            -- the menu did not take the list; a new one is on its way
  local shown = {places = 0, kinds = 0, inside = 0}
  local spoken                                   -- a word in the menu's language, to see when that changes
  local page

  function M.can() return vh.has("map_places") and not refused end

  local function join()                          -- place -> its room, and the rooms that have none
    local behind, alone = {}, {}
    for _, r in ipairs(rooms) do
      local group, best, least, seen = app.kinds[r.kind].group, nil, nil, {}
      for _, x in ipairs({r.x - REACH, r.x + REACH}) do
        for _, y in ipairs({r.y - REACH, r.y + REACH}) do
          local c = app.cell(x, y)
          for _, s in ipairs(not seen[c] and app.cells[c] or {}) do
            local same = s.kind == r.kind
            if not behind[s] and (same or group and app.kinds[s.kind].group == group) then
              local d = app.flat(r, s)
              if d <= REACH and (not least or d + (same and 0 or REACH) < least) then best, least = s, d + (same and 0 or REACH) end
            end
          end
          seen[c] = true
        end
      end
      if best then behind[best] = r else alone[#alone + 1] = r end
    end
    return behind, alone
  end
  local function note(kind)
    if not app.cfg().hours then return nil end
    local from, to = app.hours(kind)
    return from and string.format("usually open %d:00 to %d:00", from, to % 24) or ALWAYS[kind] and "always open" or nil
  end
  function M.list()                              -- what goes on the map now
    local town, out, notes, kinds, inside = app.town(), {}, {}, 0, 0
    local behind, alone = join()
    for id, k in pairs(app.kinds) do notes[id] = note(id) if k.world then kinds = kinds + 1 end end
    local function add(kind, name, at, room)
      local k = app.kinds[kind]
      if not k.world then return end
      out[#out + 1] = {name = name, x = at.x, y = at.y, icon = k.icon, colour = app.colours[k.colour], group = k.name, note = notes[kind], inside = room or nil}
      if room then inside = inside + 1 end
    end
    for _, s in ipairs(town) do add(s.kind, s.name, behind[s] or s, behind[s] ~= nil) end
    for _, r in ipairs(alone) do add(r.kind, vh.translate(r.name), r, true) end      -- a word, not a name
    shown = {places = #out, kinds = kinds, inside = inside}
    return out
  end
  local function send()
    waits = false
    if not M.can() then return end
    refused = not vh.map_places("places", M.list())
    if refused then vh.map_places("places", nil) app.old() return end
    local list = findList()
    if #list == 0 and given == 0 then return end
    given = vh.map_places("finds", #list > 0 and list or nil) and #list or 0
  end
  function M.again() if not waits then waits = true vh.after(300, send) end end      -- one list for many switches

  vh.on("rooms", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    local part, parts = math.tointeger(v.part) or 1, math.tointeger(v.parts) or 1
    if part < 1 or part > parts or parts > 40 then return end
    if not pieces or pieces.n ~= parts or pieces[part] then pieces = {n = parts} end
    pieces[part] = v.list
    for i = 1, parts do if not pieces[i] then return end end
    local new = {}
    for i = 1, parts do
      for _, r in ipairs(pieces[i]) do
        if type(r) == "table" and type(r.x) == "number" and type(r.y) == "number" and app.kinds[r.kind] and #new < 2000 then
          new[#new + 1] = {x = r.x, y = r.y, z = type(r.z) == "number" and r.z or nil, kind = r.kind, name = type(r.name) == "string" and r.name ~= "" and r.name:sub(1, 40) or app.kinds[r.kind].name}
        end
      end
    end
    pieces = nil
    if #new == 0 and #rooms == 0 then return end
    rooms = new
    M.doors(true)
    M.again()
  end)

  -- ---------------------------------------------------------------- doors near you on the minimap
  -- The game's own markers, green, with the symbol of the kind: only the nearest few, because the game has a limited number for everything. One
  -- comes at NEAR metres and goes at FAR, so that nothing blinks on the line between them.
  local NEAR, FAR, MOST = 120, 150, 6
  local signs, full = {}, 0                      -- room -> marker; not tried again before this time
  local onMap = vh.store.get("door_marks", true) ~= false
  local function unsign(r) vh.marker_remove(signs[r]) signs[r] = nil end
  function M.doors(new)                          -- new: the rooms are others now
    local p = onMap and #rooms > 0 and app.here()
    if new or not p then for r in pairs(signs) do unsign(r) end end
    if not p then return end
    local close, want = {}, {}
    for _, r in ipairs(rooms) do
      if r.z and math.abs(r.x - p.x) < FAR and math.abs(r.y - p.y) < FAR then
        local d = app.flat(r, p)
        if d < (signs[r] and FAR or NEAR) then close[#close + 1] = {r = r, d = d} end
      end
    end
    table.sort(close, function(a, c) return a.d < c.d end)
    for i = 1, math.min(#close, MOST) do want[close[i].r] = true end
    for r in pairs(signs) do if not want[r] then unsign(r) end end
    if vh.ticks() < full then return end
    for i = 1, math.min(#close, MOST) do
      local r = close[i].r
      if not signs[r] then
        local id = vh.marker_add({x = r.x, y = r.y, z = r.z}, vh.joaat("blip_style_store"))
        if not id then full = vh.ticks() + 30000 return end      -- the game takes no more just now
        signs[r] = id
        local sprite = app.kinds[r.kind].sprite
        if sprite and vh.has("marker_sprite") then vh.marker_sprite(id, sprite) end
        if vh.has("marker_colour") then vh.marker_colour(id, "green") end
        if vh.has("marker_scale") then vh.marker_scale(id, 0.8) end
      end
    end
  end
  vh.every(1000, function() M.doors() end)
  function M.stop() for r in pairs(signs) do unsign(r) end end
  function M.ask() if M.can() and #rooms == 0 then vh.emit("rooms_ask", {}) end end

  -- ---------------------------------------------------------------- the page
  local function all(on)
    for _, k in pairs(app.kinds) do if k.world ~= on then k.world = on app.keep(k) end end
    M.again()
    M.build()
  end
  M.none = function() all(false) end
  function M.build()
    if not vh.has("map_places") then return end
    page = page or vh.page("World map")
    page:clear()
    page:info("These places stand on the map of the pause menu. Point at one: a card says its name and what it is. The closer you zoom, the more. *Places on the world map* in the menu switches all of it, with or without the legend.")
    page:status("On the map", function()
      if refused then return "not in this version of the game" end
      return string.format("%d places of %d kinds", shown.places, shown.kinds)
    end)
    page:status("You can walk into", function() return shown.inside > 0 and tostring(shown.inside) or "none known" end)
    page:status("To find and to do", function() return string.format("%d on the map", given) end)
    page:toggle("Doors near you on the minimap", onMap, function(on) onMap = on vh.store.set("door_marks", on) M.doors() end)
    page:help("In testing. The nearest places that you can walk into, up to six within about 120 m, as green symbols.")
    page:action("All kinds", function() all(true) end)
    page:action("No kind", function() all(false) end)
    for _, section in ipairs(SECTIONS) do
      page:section(section[1])
      for _, id in ipairs(section[2]) do
        local k = app.kinds[id]
        page:toggle(k.name, k.world, function(on) k.world = on app.keep(k) M.again() end)
      end
    end
    for _, s in ipairs(FINDS) do
      local function set(ids, on) for _, k in ipairs(ids) do kept[k[1]] = on end vh.store.set("finds", kept) M.again() end
      page:section(s[1])
      if not s[2] then page:help("Off at first, so that the map gives nothing away. Marked by players; what you have found already stays there.") end
      page:action(s[2] and "All of them to do" or "All of them to find", function() set(s[3], true) M.build() end)
      page:action(s[2] and "None of them to do" or "None of them to find", function() set(s[3], false) M.build() end)
      for _, k in ipairs(s[3]) do page:toggle(k[2], wanted(k[1], s[2]), function(on) set({k}, on) end) end
    end
  end

  M.build()
  M.again()
  vh.after(1500, M.ask)
  vh.every(60000, M.ask)
  vh.every(5000, function()
    local word = vh.translate("Restaurants and cafes")
    if spoken and word ~= spoken and #rooms > 0 then M.again() end
    spoken = word
  end)
  return M
end
