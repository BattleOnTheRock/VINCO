-- Contract of the Lua host: vh.store, vh.read_file, vh.write_file.
local S = vh.store
vh.on_frame(function() return S end)
