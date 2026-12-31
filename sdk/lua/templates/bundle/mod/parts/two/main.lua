-- Part two: a mod like any other, only in the folder parts/two. Its page, timers and events go when it is switched off.
local page = vh.page("Part two")
page:action("Say hello from part two", function() vh.notify("Hello from part two") end)
