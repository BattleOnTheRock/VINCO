T.noSweep = true
-- Better Life with every part switched on has to have room left in each limit of a mod (SPEC lua-host 2.7).
-- This file takes the place of its test.lua; run.cmake does that in a copy.
T.case("all parts at once", function()
  local parts = T.need("PARTS")
  local off = {}
  for _, p in ipairs(parts) do
    local id = type(p) == "table" and (p.id or p[1]) or p
    local ok, e = pcall(T.part, id, true)
    if not ok then off[#off + 1] = tostring(id) .. ": " .. tostring(e) end
  end
  T.ok("all " .. #parts .. " parts are switched on", #parts > 0 and #off == 0, table.concat(off, "; "))
  vh.wait(5000)
  local real = T.need("_ENV").vh
  -- takes what is left until it is refused, gives it back, and says how much was in use
  local function room(what, limit, least, take, back)
    local n, ids = 0, {}
    while n <= limit do
      local ok, id = pcall(take, n)
      if not ok then break end
      n = n + 1
      ids[n] = id == nil and n - 1 or id
    end
    if back then for _, id in ipairs(ids) do back(id) end end
    T.ok(what .. ": " .. limit - n .. " of " .. limit .. " used", n >= least and n <= limit, n .. " left")
  end
  room("listeners", 1024, 256, function() return real.on("zz", print) end, real.off)
  room("timers", 1000, 500, function() return real.after(1000000, print) end, real.cancel)
  room("job lines", 24, 6, function(i) real.task_line("zz" .. i, {left = "x"}) end, function(i) real.task_line("zz" .. i) end)
  room("phone apps", 24, 6, function(i) real.phone_app({id = "zz" .. i, view = print}) end, function(i) real.phone_remove("zz" .. i) end)
  room("pages", 100, 30, function() return real.page("zz") end)
  collectgarbage() collectgarbage()
  local used = collectgarbage("count") / 1024
  T.ok(string.format("memory: %.1f MB of 64 used", used), used < 32)
end)
