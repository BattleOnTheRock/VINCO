-- Contract of the Lua host: timers, waiting and the order inside one tick.
local order, frames = {}, 0
vh.on_frame(function() frames = frames + 1 if #order < 40 then order[#order + 1] = "frame" end end)
