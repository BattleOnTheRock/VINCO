-- A bundle: one mod in parts, each with a switch of its own. This file only lists them; their code is in parts/<id>/main.lua.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local bundle
bundle = vh.bundle{title = "Small helpers",
  top = function(page)                                         -- rows above the switches
    page:info("Each helper has its own page while it is on.")
  end,
  {area = "On the screen"},
  {id = "clock", name = "Play time", on = true, about = "Says how long you have been playing."},
  {area = "Fun"},
  {id = "dice", name = "Dice", about = "Throws one or two dice."},
  changed = function(id) vh.log(id, bundle and bundle.running(id) and "on" or "off") end,
}
