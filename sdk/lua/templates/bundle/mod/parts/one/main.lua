-- Part one: a mod like any other, only in the folder parts/one. Its page, timers and events go when it is switched off.
local page = vh.page("Part one")
page:action("Say hello from part one", function() vh.notify("Hello from part one") end)
