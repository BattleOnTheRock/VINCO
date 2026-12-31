-- Harbour jobs, engine trouble: a boat lies out there and does not start. Come alongside, look at the engine, and choose what it needs.
-- Whoever was on board has been taken ashore already, so nobody has to be placed. The right choice takes eight seconds, a wrong one a star.
return function(vh, S)
  local W = {}
  W.FAULTS = {
    {id = "fuel", text = "It turns over and turns over, but it does not catch. The needle of the gauge does not move."},
    {id = "battery", text = "You press the button. One click, and the lamps go dark."},
    {id = "propeller", text = "The engine runs well, but the boat stays where it is and shakes. Something green trails behind it."},
    {id = "cooling", text = "It smells hot, and white steam comes out under the cover. It stopped by itself."},
  }
  W.CURES = {{id = "fuel", text = "Fill up from your can"}, {id = "battery", text = "Connect your battery"}, {id = "propeller", text = "Clear the propeller"}, {id = "cooling", text = "Clean the water intake"}}
  W.TIME = 8000
  function W.fault() return W.FAULTS[math.random(#W.FAULTS)] end
  function W.look(ask)                            -- ask: {fault, tried = {id -> true}, on_pick(id, right)}; -> the panel or nil
    local options = {}
    for _, c in ipairs(W.CURES) do options[#options + 1] = {id = c.id, text = c.text, why = ask.tried[c.id] and "You tried that" or nil} end
    return vh.talk{name = "The engine", text = ask.fault.text, seconds = 45, options = options, on_answer = function(id) ask.on_pick(id, id == ask.fault.id) end}
  end
  return W
end
