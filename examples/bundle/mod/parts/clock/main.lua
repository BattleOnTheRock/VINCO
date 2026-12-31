-- Part of the example "bundle": how long you have been playing. A part is a mod like any other: its page, timers and events
-- go when it is switched off.
local page = vh.page("Play time")
local since = vh.ticks()                                       -- the clock of the mods: it stands in a pause
local function text()
  local minutes = (vh.ticks() - since) // 60000
  return minutes < 60 and minutes .. " min" or string.format("%d h %02d min", minutes // 60, minutes % 60)
end
page:status("Playing for", text)
local said = 0
vh.every(60000, function()
  local hours = (vh.ticks() - since) // 3600000
  if hours > said then said = hours vh.notify("You have been playing for " .. text()) end
end)
