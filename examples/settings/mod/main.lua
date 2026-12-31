-- Settings: a page of settings drawn by the menu and kept for you, and what of it is part of a profile of the player.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local cfg
local on = false                                               -- does the reminder run?
local function show()                                          -- what the settings do: one line a second at the top
  if not cfg.line then return vh.task_line("clock") end
  local left = cfg.name .. (cfg.side == "guest" and " (guest)" or "")
  vh.task_line("clock", {left = left, mid = "every " .. cfg.pause .. " min"})
end

cfg = vh.settings{title = "Settings and profile",
  {label = "The line"},                                        -- no id: a heading
  {id = "line", label = "Line at the top", default = false, help = "Shows your name at the top of the screen."},
  {id = "name", label = "Your name", type = "text", most = 24, default = "Nobody", when = "line"},      -- seen only while the line is on
  {id = "side", label = "You are", options = {{"home", "At home"}, {"guest", "A guest"}}, when = "line"},
  {id = "colour", label = "Colour of the dot", type = "colour", default = "#4FD1B5", when = "line"},
  {label = "The reminder"},
  {id = "pause", label = "Pause between two", min = 5, max = 60, step = 5, default = 15, unit = "min"},
  {id = "now", label = "Remind me now", type = "key", press = function() vh.notify("Take a break, " .. cfg.name) end},
  changed = function(id) if id ~= "now" then show() end end,   -- also called for each value when a profile is used
  rows = function(page)                                        -- rows of your own under the settings, each time the page is drawn
    page:toggle("Reminder runs", on, function(want) on = want end)
    page:no_profile()                                          -- it starts something now: no profile may do that
    page:help("It is off after each start, and no profile touches it.")
  end,
}

local next_at = 0
vh.every(1000, function()
  show()
  if not on or vh.ticks() < next_at then return end
  if next_at > 0 then vh.notify("Take a break, " .. cfg.name) end
  next_at = vh.ticks() + cfg.pause * 60000
end)
vh.on_frame(function()
  if cfg.line then vh.draw_icon("dot", 0.5, 0.02, 0.012, cfg.colour) end
end)
