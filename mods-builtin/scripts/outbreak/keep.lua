-- Where a campaign is kept: three places, each a file of the mod with a copy of the one before. Never in the store, which follows the save of
-- the game: a load would take the campaign back with it.
return function(vh, H)
  local K = {VERSION = 1}
  local broken = {}                                 -- place -> why it must not be written over
  local function name(i, copy) return string.format("campaign-%d%s.json", i, copy and "-copy" or "") end
  local function read(file)                         -- the table; nil and "none", "held", "damaged" or "newer"
    local text, why = vh.read_file(file)
    if not text then return nil, why and "held" or "none" end
    local ok, t = pcall(vh.json.decode, text)
    if not ok or type(t) ~= "table" or not tonumber(t.version) or not tonumber(t.day) then return nil, "damaged" end
    if t.version > K.VERSION then return nil, "newer" end
    return t
  end
  function K.load(i)                                -- the campaign, or nil and why
    broken[i] = nil
    local t, why = read(name(i))
    if t then return t end
    if why == "newer" then broken[i] = "It was made by a newer version of this mod" return nil, broken[i] end
    if why == "held" then broken[i] = "Another program holds the file just now" return nil, broken[i] end
    local c = read(name(i, true))
    if c then H.log("place %d: %s, the copy is taken", i, why) return c, "copy" end
    return nil, why == "damaged" and "The file cannot be read" or nil
  end
  function K.save(i, t)                             -- true, or false and why
    if broken[i] then return false, broken[i] end
    t.version = K.VERSION
    local ok, text = pcall(vh.json.encode, t)
    if not ok then return false, tostring(text) end
    local old = read(name(i))
    local fine, why = pcall(function()
      if old then vh.write_file(name(i, true), vh.json.encode(old)) end
      vh.write_file(name(i), text)
    end)
    if not fine then return false, tostring(why) end
    return true
  end
  function K.best()                                 -- the best of all campaigns: {days, people, areas}
    local ok, t = pcall(vh.json.decode, vh.read_file("best.json") or "{}")
    t = ok and type(t) == "table" and t or {}
    return {days = tonumber(t.days) or 0, people = tonumber(t.people) or 0, areas = tonumber(t.areas) or 0}
  end
  function K.better(days, people, areas)            -- true when one of them is a new best mark
    local b = K.best()
    local new = {days = math.max(b.days, days), people = math.max(b.people, people), areas = math.max(b.areas, areas)}
    if new.days == b.days and new.people == b.people and new.areas == b.areas then return false end
    pcall(vh.write_file, "best.json", vh.json.encode(new))
    return true
  end
  return K
end
