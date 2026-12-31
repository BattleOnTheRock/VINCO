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
  -- takes what is left until it is refused, gives it back, and says how much was in use. A count that cannot be taken is a failure and says
  -- so: when nothing was refused (the menu gives more than LIMIT, or takes no notice), or refused for another reason than this limit.
  -- says: how the menu says no at the limit; used: what the parts are known to hold at least
  local function room(what, limit, least, used, says, take, back)
    local n, ids, why = 0, {}, nil
    while n <= limit do
      local ok, id = pcall(take, n)
      if not ok or id == false then why = ok and "false" or tostring(id) break end
      n = n + 1
      ids[n] = id == nil and n - 1 or id
    end
    if back then for _, id in ipairs(ids) do back(id) end end
    if not why then return T.fail(what .. ": cannot be counted", "the menu gave " .. n .. " and refused none, the limit here is " .. limit) end
    if not why:find(says, 1, true) then return T.fail(what .. ": cannot be counted", "refused for another reason after " .. n .. ": " .. why) end
    local held = limit - n
    T.ok(what .. ": " .. held .. " of " .. limit .. " used", n >= least and held >= used, n .. " left" .. (held < used and ", but the parts hold at least " .. used or ""))
  end
  local timers = 0 for _, run in pairs(T.need("running")) do for _ in pairs(run.timers) do timers = timers + 1 end end
  room("listeners", 8192, 6000, T.need("hostEars"), "at most 8192 listeners", function() return real.on("zz", print) end, real.off)
  room("timers", 1000, 500, timers - 20, "at most 1000 timers", function() return real.after(1000000, print) end, real.cancel)      -- one that fires meanwhile is no longer held
  room("job lines", 24, 6, 0, "at most 24", function(i) real.task_line("zz" .. i, {left = "x"}) end, function(i) real.task_line("zz" .. i) end)
  room("phone apps", 32, 6, 1, "at most 32", function(i) real.phone_app({id = "zz" .. i, view = print}) end, function(i) real.phone_remove("zz" .. i) end)
  room("pages", 200, 30, #T.need("PARTS"), "at most 200 pages", function() return real.page("zz") end)
  collectgarbage() collectgarbage()
  local used = collectgarbage("count") / 1024
  T.ok(string.format("memory: %.1f MB of 64 used", used), used < 32)
end)
