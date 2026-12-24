-- Contract of the Lua host: values and natives. All of it stands in test.lua.
local me = vh.native("PLAYER::PLAYER_PED_ID")
local seen = 0
vh.on_frame(function() seen = seen + 1 return me end)
