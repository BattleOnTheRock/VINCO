-- Contract of the Lua host: what a mod without a permission may not call.
local x = 1
vh.on_frame(function() return x end)
