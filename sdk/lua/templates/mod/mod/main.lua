-- My mod: what it does, in one line.
-- This file runs once, when the mod is loaded. What is called later is handed to vh here.
local page = vh.page("My mod")

page:action("Say hello", function() vh.notify("Hello") end)
page:help("The text beside the row.")

-- Give back what would stay in the game without you: things you made, doors, clothes, a frozen car.
vh.on_stop(function() end)
