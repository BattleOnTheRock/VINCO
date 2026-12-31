-- Part of the example "bundle": dice. The settings of a part cannot get into the way of another part's, whatever their ids are.
local cfg, page = vh.settings{title = "Dice",
  {id = "two", label = "Two dice", default = false},
}
local last = "not thrown yet"
page:action("Throw", function()
  local one, two = math.random(6), math.random(6)
  last = cfg.two and one .. " and " .. two or tostring(one)
  vh.notify("You throw " .. last)
end)
page:status("Last throw", function() return last end)
