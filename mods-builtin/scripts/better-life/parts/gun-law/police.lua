-- police.lua: is somebody police? Told by the name of their model (VINCO_ModelNames.tsv) and by the game's own group COP: five of seven officers
-- who came in a pursuit had no name of a policeman (2026-12-29). They were of the models "policedispatch": those are the officers the game sends
-- out to you, not people at a radio, for which they were left out until 2026-12-30. Guards of the prison are in that group too and are not meant.
-- Built-in mod. VINCO (PolyForm Noncommercial 1.0.0).
-- The same file lies in every part that asks, because a part reads only its own folder; tests/police_names_test.lua compares them:
--   local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)
return function(vh, ask)                         -- ask: the native() of the file that asks, when it has its own
  -- A name is made of words with "_" between them, as s_m_x_vc_policebike_00. One of them has to begin like this:
  local BEGINS = {
    "police",        -- the street, the beach, the airport, boats, bikes, helicopters, and those the game sends out ("policedispatch")
    "tactical",      -- the light and the heavy units of the districts; the coast guard's own begin with "coastguard"
    "copsc", "mmcops", "deputy",
    "dirtycop",      -- crooked, but in uniform
  }
  local function namedPolice(name)
    for word in name:lower():gmatch("[^_]+") do
      if word:find("swat$") then return true end   -- armoredswat, lightarmoredswat
      for _, start in ipairs(BEGINS) do if word:sub(1, #start) == start then return true end end
    end
    return false
  end

  local COP = 0xA49E591C                           -- the group of the officers, joaat("COP")
  local heard, forget = {}, 0                      -- person -> the answer, for ten seconds: some ask about the whole street every second
  local function inGroup(person)
    if not (ask or vh.native) then return false end
    local now, who = vh.ticks and vh.ticks() or 0, tostring(person)
    if now >= forget or now < forget - 10000 or ask then heard, forget = {}, now + 10000 end
    if heard[who] == nil then
      local ok, group = pcall(ask or vh.native, "PED::GET_PED_RELATIONSHIP_GROUP_HASH", person)
      heard[who] = ok and math.type(group) == "integer" and group & 0xFFFFFFFF == COP
    end
    return heard[who]
  end
  local function never(name)                       -- in the group, and still nobody who takes you in
    name = name:lower()
    return name:find("guard", 1, true) ~= nil or name:find("prison", 1, true) ~= nil
  end
  local known, barred = {}, {}                       -- model key -> the answer of its name: it is asked for up to 24 people at a time
  local function isPolice(person)
    local key = vh.model_key(person)
    if key == nil then return false end
    if known[key] == nil then
      local name = vh.model_name(key)
      if not name then return inGroup(person) end  -- not in the list of names
      known[key], barred[key] = namedPolice(name), never(name)
    end
    return known[key] or not barred[key] and inGroup(person)
  end
  return isPolice, namedPolice
end
