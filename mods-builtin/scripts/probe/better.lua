-- What runs in Better Life, for a mod of ours that stands alone (until 2026-12-30 it was a part and had vh.better).
--   local better = load(vh.read_file("better.lua"), "=better")()(vh)
--   better.running(id)      true while that part runs. It says so every five seconds ("better_state"); silent for twelve: it is gone
--   better.switch(id, on)   asks Better Life for it ("better_switch"). Only after a press of the player's
return function(vh)
  local seen, B = {}, {}
  vh.on("better_state", function(_, v)
    if type(v) == "table" and type(v.from) == "string" then seen[v.from] = {at = vh.ticks(), on = type(v.on) == "table" and v.on or {}} end
  end)
  function B.running(id)
    for _, s in pairs(seen) do if s.on[id] and vh.ticks() - s.at < 12000 then return true end end
    return false
  end
  function B.switch(id, on) vh.emit("better_switch", {id = id, on = on == true}) end
  return B
end
