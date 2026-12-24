T.noSweep = true
local function size() collectgarbage() collectgarbage() return collectgarbage("count") end
local function left(what, f)
  local refused, from = 0, size()
  for i = 1, 10000 do if not pcall(f, function() return i end) then refused = refused + 1 end end
  local more = size() - from
  T.ok(what .. ": less than 100 KB stay", refused == 10000 and more < 100, string.format("%d refused, %.0f KB more", refused, more))
end
T.case("10,000 rows without a text leave nothing behind", function()
  local p = vh.page("Rows")
  left("button", function(fn) p:action(nil, fn) end)
  left("switch", function(fn) p:toggle(nil, true, fn) end)
  left("choice", function(fn) p:choice(nil, {"a"}, 1, fn) end)
  left("slider", function(fn) p:slider(nil, 0, 1, 1, 0, fn) end)
  left("status", function(fn) p:status(nil, fn) end)
  left("key", function(fn) p:key("k", nil, nil, fn) end)
end)
T.case("nor do rows for a page that is full", function()
  local p = vh.page("Full")
  while pcall(p.info, p, "x") do end
  left("button", function(fn) p:action("x", fn) end)
  left("status", function(fn) p:status("x", fn) end)
  p:clear()
end)
T.case("nor a question that takes the place of another", function()
  local from = size()
  for i = 1, 10000 do vh.ask_text("x", "", function() return i end) end
  T.ok("less than 100 KB stay", size() - from < 100, string.format("%.0f KB more", size() - from))
end)
