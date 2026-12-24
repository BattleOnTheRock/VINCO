-- Better than today: errors say which function and which value; texts are never cut inside a character.
local x = 1
vh.on_frame(function() return x end)
