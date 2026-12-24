-- Better than today: a listener may take another one away while an event is told.
local x = 1
vh.on_frame(function() return x end)
