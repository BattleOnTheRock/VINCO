-- Film: a ride as text. The same few lines are what is kept and what goes into a file to pass on: numbers and words we know, a name the player
-- chose, nothing else. No player, no path, no date. A file is a stranger's, so it is read whole or not at all. No call of the game in here.
return function(LIMIT)
  local F = {HEAD = "VINCO ride 1", BIG = 16384}
  local FORM = "%.3f %.3f %.3f %.5f %.5f %.2f %.3f %d"
  function F.name(text)                          -- one line of plain words, 40 letters
    text = tostring(text or "")
    if not utf8.len(text) then text = text:gsub("[\128-\255]", "") end
    text = text:gsub("[%c|]", " "):gsub("%s+", " "):gsub("^ ", ""):gsub(" $", "")
    return text:sub(1, (utf8.offset(text, 41) or #text + 1) - 1)
  end
  function F.fileName(name)                      -- "Beach, evening" -> ride-beach-evening.txt; nil when nothing is left of it
    local word = name:lower():gsub("[^%w]+", "-"):gsub("^%-+", ""):gsub("%-+$", ""):sub(1, 40)
    if word:find("%w") then return "ride-" .. word .. ".txt" end
  end
  function F.write(ride)
    local out = {F.HEAD, "name " .. F.name(ride.name), string.format("way %d %d %.2f %.2f", ride.soft and 1 or 0, ride.even and 1 or 0, ride.hand or 0, ride.bars or 0)}
    for _, p in ipairs(ride.points) do out[#out + 1] = "point " .. string.format(FORM, p.x, p.y, p.z, p.pitch, p.yaw, p.lens, p.world, math.floor(p.ms + 0.5)) end
    return table.concat(out, "\n") .. "\n"
  end
  local function numbers(line, count)            -- exactly so many plain numbers; no "nan", no "1e9", no "0x"
    local list = {}
    for word in line:gmatch("%S+") do
      if not word:match("^%-?%d+%.?%d*$") or #word > 16 then return end
      list[#list + 1] = tonumber(word) + 0.0
    end
    if #list == count then return list end
  end
  local function within(v, low, high) return v >= low and v <= high end
  function F.read(text)                          -- -> ride; or nil and why
    if type(text) ~= "string" then return nil, "There is no such file" end
    if #text > F.BIG then return nil, "This file is too large" end
    if text:sub(1, 3) == "\239\187\191" then text = text:sub(4) end
    local lines = {}
    for line in text:gmatch("[^\r\n]+") do lines[#lines + 1] = line end
    if lines[1] ~= F.HEAD then
      return nil, tostring(lines[1]):match("^VINCO ride %d+$") and "This file is from a newer VINCØ" or "This is not a camera ride"
    end
    local ride, named, way, sum = {name = "", points = {}}, false, false, 0
    for i = 2, #lines do
      local word, rest = lines[i]:match("^(%l+) ?(.*)$")
      if word == "name" and not named then ride.name, named = F.name(rest), true
      elseif word == "way" and not way then
        local n = numbers(rest, 4)
        if not n or not within(n[1], 0, 1) or not within(n[2], 0, 1) or not within(n[3], 0, 1) or not (n[4] == 0 or within(n[4], 1.5, 3)) then return nil, "This file is broken" end
        way, ride.soft, ride.even, ride.hand, ride.bars = true, n[1] == 1, n[2] == 1, n[3], n[4]
      elseif word == "point" then
        local n = numbers(rest, 8)
        if not n or not (within(n[1], -20000, 20000) and within(n[2], -20000, 20000) and within(n[3], -500, 3000) and within(n[4], -1.55, 1.55) and within(n[5], -1000, 1000)
          and within(n[6], 10, 120) and within(n[7], LIMIT.slow, 1) and within(n[8], 100, 60000)) then return nil, "This file is broken" end
        if #ride.points >= LIMIT.points then return nil, "This file has too many points" end
        ride.points[#ride.points + 1] = {x = n[1], y = n[2], z = n[3], pitch = n[4], yaw = n[5], lens = n[6], world = n[7], ms = math.floor(n[8])}
      else return nil, "This file is broken" end
    end
    if not way or #ride.points < 2 then return nil, "This file is broken" end
    for i = 1, #ride.points - 1 do sum = sum + ride.points[i].ms end
    if not within(sum, 1000, 60000) then return nil, "This file is broken" end
    if ride.name == "" then ride.name = "Without a name" end
    return ride
  end
  return F
end
