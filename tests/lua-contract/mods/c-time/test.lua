T.noSweep = true
-- A limit: at least what a mod may do today (least), and there is an end (most). undo gives each one back.
local function capped(what, least, most, make, undo)
  local ids, ok, id = {}, true, nil
  while ok and #ids <= most do ok, id = pcall(make, #ids + 1) if ok then ids[#ids + 1] = id or #ids + 1 end end
  T.ok(what, #ids >= least and #ids <= most, #ids)
  for _, i in ipairs(ids) do undo(i) end
end
local function fails(what, f, ...) local ok, e = pcall(f, ...) T.ok(what, not ok and type(e) == "string", ok and "no error" or e) end
T.case("after and every", function()
  local at, n = vh.ticks(), 0
  local once
  vh.after(200, function() once = vh.ticks() - at end)
  local id = vh.every(100, function() n = n + 1 end)
  T.ok("an id is a whole number", math.type(id) == "integer")
  vh.wait(1050)
  T.ok("after: once, not before its time", once and once >= 200 and once <= 250, once)
  T.ok("every: each time", n >= 9 and n <= 11, n)
  T.ok("cancel says whether it was there", vh.cancel(id) == true and vh.cancel(id) == false)
  local was = n
  vh.wait(300)
  T.ok("cancelled is over", n == was)
  fails("a time below 0", vh.after, -1, print)
  fails("every 0 ms", vh.every, 0, print)
  fails("no function", vh.after, 10)
  fails("a text", vh.after, 10, "x")
end)
T.case("a timer can end itself and others", function()
  local n, id, other = 0
  id = vh.every(50, function() n = n + 1 if n == 3 then vh.cancel(id) end end)
  vh.wait(500)
  T.ok("itself", n == 3, n)
  local ran = 0
  local b
  local a = vh.after(100, function() ran = ran + 1 vh.cancel(b) end)
  b = vh.after(100, function() ran = ran + 1 end)
  vh.wait(300)
  T.ok("one that is due in the same tick", ran == 1, ran)
end)
T.case("wait", function()
  local at = vh.ticks()
  vh.wait(300)
  T.ok("waits at least so long", vh.ticks() - at >= 300 and vh.ticks() - at <= 350, vh.ticks() - at)
  at = vh.ticks()
  vh.wait()
  T.ok("without a number: the next tick", vh.ticks() - at == 50, vh.ticks() - at)
  local got
  local ok, e = pcall(function() vh.wait(100) got = true error("after the wait", 0) end)
  T.ok("inside pcall", got and not ok and e == "after the wait", e)
  local here
  vh.after(50, function() coroutine.yield() here = true end)
  vh.wait(300)
  T.ok("a plain yield is a wait for the next tick", here == true)
  fails("a time below 0", vh.wait, -1)
  local said
  local co = coroutine.wrap(function() local ok2 = pcall(vh.wait, 10) said = ok2 end)
  co()
  T.ok("not in a coroutine of the mod's own", said == false)
  local onFrame
  vh.after(0, function() onFrame = true end)
  vh.wait(100)
  T.ok("0 ms: the next tick", onFrame == true)
end)
T.case("the order in a tick: events, timers, waits, frame functions", function()
  local log = T.need("order")
  for i = #log, 1, -1 do log[i] = nil end
  local id = vh.on("order_check", function() log[#log + 1] = "event" end)
  local t = vh.every(50, function() log[#log + 1] = "timer" end)
  vh.emit("order_check")
  vh.wait(100)
  log[#log + 1] = "wait"
  vh.wait(50)
  vh.cancel(t) vh.off(id)
  local all = table.concat(log, " ")
  T.ok("events before timers", all:find("event timer", 1, true) ~= nil, all)
  T.ok("waits after timers, frame functions last", all:find("timer wait frame", 1, true) ~= nil, all)
end)
T.case("clocks", function()
  T.ok("ticks is whole", math.type(vh.ticks()) == "integer")
  local ms, natives = vh.clock()
  T.ok("clock: milliseconds with fractions, and a count", math.type(ms) == "float" and math.type(natives) == "integer")
  T.ok("paused", vh.paused() == false)
  T.ok("game_time", math.type(vh.game_time()) == "integer")
  local a, b, c = vh.version():match("^(%d+)%.(%d+)%.(%d+)$")
  T.ok("version is a.b.c", c ~= nil, vh.version())
end)
T.case("on_stop and on_frame take functions only", function()
  fails("on_frame", vh.on_frame, 1)
  fails("on_stop", vh.on_stop)
end)
T.case("timers have an end", function()
  capped("1,000 timers or more", 990, 20000, function() return vh.after(100000, print) end, vh.cancel)
  T.ok("places come back", (pcall(vh.cancel, vh.after(1, print))))
end)
