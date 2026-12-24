-- police.lua: is somebody police? Told by the name of their model (VINCO_ModelNames.tsv), so it holds for officers of the street, not for
-- a story person in plain clothes. Part of Better Life. VINCO (PolyForm Noncommercial 1.0.0).
-- The same file lies in every part that asks, because a part reads only its own folder; tests/police_names_test.lua compares them:
--   local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)
return function(vh)
  -- A name is made of words with "_" between them, as s_m_x_vc_policebike_00. One of them has to begin like this:
  local BEGINS = {
    "police",        -- the street, the beach, the airport, boats, bikes, helicopters
    "tactical",      -- the light and the heavy units of the districts; the coast guard's own begin with "coastguard"
    "copsc", "mmcops", "deputy",
    "dirtycop",      -- crooked, but in uniform
  }
  local OFFICE = "policedispatch"                  -- they sit at the radio and see nobody
  local function namedPolice(name)
    for word in name:lower():gmatch("[^_]+") do
      if word:find("swat$") then return true end   -- armoredswat, lightarmoredswat
      if word ~= OFFICE then
        for _, start in ipairs(BEGINS) do if word:sub(1, #start) == start then return true end end
      end
    end
    return false
  end

  local known = {}                                 -- model key -> the answer: it is asked for up to 24 people at a time
  local function isPolice(person)
    local key = vh.model_key(person)
    if key == nil then return false end
    if known[key] == nil then
      local name = vh.model_name(key)
      if not name then return false end            -- not in the list of names
      known[key] = namedPolice(name)
    end
    return known[key]
  end
  return isPolice, namedPolice
end
