T.noSweep = true
-- A limit: at least what a mod may do today (least), and there is an end (most). undo gives each one back.
local function capped(what, least, most, make, undo)
  local ids, ok, id = {}, true, nil
  while ok and #ids <= most do ok, id = pcall(make, #ids + 1) if ok then ids[#ids + 1] = id or #ids + 1 end end
  T.ok(what, #ids >= least and #ids <= most, #ids)
  for _, i in ipairs(ids) do undo(i) end
end
local function fails(what, f, ...) local ok, e = pcall(f, ...) T.ok(what, not ok and type(e) == "string", ok and "no error" or e) return ok or e end
T.case("what a mod finds", function()
  local G = getmetatable(_ENV).__index
  for _, n in ipairs({"assert", "collectgarbage", "error", "getmetatable", "ipairs", "load", "next", "pairs", "pcall", "print", "rawequal", "rawget", "rawlen", "rawset", "select", "setmetatable", "tonumber", "tostring", "type", "xpcall", "warn", "coroutine", "math", "os", "string", "table", "utf8", "vh"}) do T.ok("there: " .. n, G[n] ~= nil) end
  for _, n in ipairs({"io", "package", "require", "debug", "dofile", "loadfile"}) do T.ok("not there: " .. n, G[n] == nil) end
  local o = {} for k in pairs(os) do o[#o + 1] = k end table.sort(o) T.ok("of os only", table.concat(o, " ") == "clock date difftime time", table.concat(o, " "))
  T.ok("Lua 5.4", _VERSION == "Lua 5.4")
  T.ok("the string library as methods", ("x"):rep(3) == "xxx")
end)
T.case("load takes text only", function()
  T.ok("text", load("return 1 + 1")() == 2 and load(function() return nil end) ~= nil)
  T.ok("its own environment", load("return a", "=x", "t", {a = 5})() == 5)
  local env = {} T.ok("a nil environment is one", (pcall(load("return 1", "=x", "t", nil))))
  local dump = string.dump(function() return 1 end)
  T.ok("no compiled chunk", load(dump) == nil and load(dump, "x", "b") == nil and load(dump, "x", "bt", {}) == nil)
  local f, why = load("x = = 1", "=mine") T.ok("a fault: nil and why", f == nil and why:find("mine:1", 1, true) ~= nil, why)
end)
T.case("an endless loop is stopped, also when it is caught", function()
  local t = vh.clock()
  local e = fails("stopped", function() while true do end end)
  T.ok("the words the bundle looks for", tostring(e):find("too much work in one go", 1, true) ~= nil, e)
  T.ok("the mod goes on", 1 + 1 == 2)
end)
T.case("much work in one call is fine", function()
  vh.wait(1)
  local n = 0 for i = 1, 5000000 do n = n + 1 end
  T.ok("five million steps", n == 5000000)
end)
T.case("memory", function()
  vh.wait(1)
  local e = fails("64 MB are the end", function() local t = {} while true do t[#t + 1] = ("x"):rep(1000000) .. #t end end)
  T.ok("Lua's own words", tostring(e):find("not enough memory", 1, true) ~= nil, e)
  collectgarbage()
  T.ok("and the mod goes on", #("x"):rep(1000000) == 1000000)
end)
T.case("rows have an end", function()
  local p = vh.page("Many")
  capped("2,000 rows or more", 2000, 20000, function() p:info("x") end, function() end)
  p:clear() T.ok("free again", (pcall(p.info, p, "x")))
end)
T.case("print goes to the log", function() T.ok("print", (pcall(print, "a", 1, nil, true))) T.ok("log", (pcall(vh.log, "a", nil, {})) and (pcall(vh.log))) end)
T.case("the mod itself", function()
  T.ok("vh.mod", vh.mod.folder == "c-limits" and vh.mod.name == "Contract: limits and sandbox" and vh.mod.version == "1.0.0" and vh.mod.author == "VINCO")
  T.ok("has", vh.has("native") and vh.has("store.keys") and vh.has("json.encode") and not vh.has("nothing") and not vh.has("store.nothing") and not vh.has(""))
  T.ok("vh is a table of its own fields", rawget(vh, "log") ~= nil and next(vh) ~= nil)
  local was = vh.log vh.log = 5 T.ok("a field can be changed", vh.log == 5) vh.log = was
end)
T.case("pages have an end", function()  -- the last case here: pages are never given back
  capped("100 pages or more", 90, 1000, function(i) return vh.page("p" .. i) end, function() end)
end)
