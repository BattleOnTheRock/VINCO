-- Contract of the Lua host: events between mods.
local got = {}
vh.on("start_event", function(name, p) got[#got + 1] = {name, p} end)
