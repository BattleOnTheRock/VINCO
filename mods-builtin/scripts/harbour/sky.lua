-- The sky for those who fly and sail. Storm season says when a storm is coming, on and over ("storm_state"). When it has said nothing for an
-- hour (it is off, or it started before this mod), the game's own weather is asked by its name, as Storm season does it, at most every 5 s.
-- Nothing here does harm to a boat or a plane: it only says what the sky is like. The same file lies in Air service, Harbour jobs, My boat
-- and My plane.
--   local K = load(vh.read_file("sky.lua"), "=sky")()(vh)
--   K.storm()        nil, "warning" or "on"
--   K.heard(fn)      fn(state, was) when it changes; looked at once every 2 s
return function(vh)
  local K = {}
  local HOUR, LOOK = 3600000, 5000
  local said, saidAt = nil, -1e9                 -- what Storm season said last, and when
  local seen, seenAt = nil, -1e9                 -- what the game's weather is, and when it was asked
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    said, saidAt = (v.state == "warning" or v.state == "on") and v.state or nil, vh.ticks()
  end)
  vh.on("player_spawned", function() said, saidAt, seenAt = nil, -1e9, -1e9 end)      -- another save, another sky: Storm season says it again
  local function stormy(name)                    -- the words of vh.weather_name; the same ones count in storm/main.lua
    name = type(name) == "string" and name:lower() or ""
    if name:find("mission", 1, true) then return false end
    for _, word in ipairs({"hurricane", "tornado", "thunder", "storm", "hail"}) do if name:find(word, 1, true) then return true end end
    return false
  end
  local function game()
    local now = vh.ticks()
    if now - seenAt < LOOK then return seen end
    seenAt = now
    local sky = vh.has("weather") and vh.weather()      -- the weather one sees; the game's "previous" one can be long gone
    local hash = sky and sky.hash or vh.has("weather_name") and vh.native("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME") or nil
    seen = hash ~= nil and stormy(vh.weather_name(hash)) and "on" or nil
    return seen
  end
  function K.storm()
    if vh.ticks() - saidAt < HOUR then return said end
    return game()
  end
  local was
  function K.heard(fn)
    was = K.storm()
    vh.every(2000, function()
      if vh.paused() then return end
      local now = K.storm()
      if now ~= was then local before = was was = now fn(now, before) end
    end)
  end
  return K
end
