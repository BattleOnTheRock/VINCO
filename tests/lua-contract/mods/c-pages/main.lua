-- Contract of the Lua host: pages and their rows.
local heard = {}
local page = vh.page("Rows")
local other = vh.page("Other")
local cfg = other:settings({
  {id = "sw", label = "A switch", default = true, help = "What it does."},
  {id = "num", label = "A number", min = 0, max = 10, step = 2, default = 4, unit = "m", section = "Numbers"},
  {id = "pick", label = "A choice", options = {"One", "Two", "Three"}, default = 2},
  {id = "old", label = "From an older version", min = 1, max = 5, default = 1, was = 3},
}, function(id, v) heard[#heard + 1] = id .. "=" .. tostring(v) end)
vh.on_frame(function() return page, other, cfg end)
