-- One job at a time. A mod whose job begins says so ("job_on"), and nobody begins a second one beside it: no fare while you fly an order,
-- no parcel in the middle of a train run. The others (Work, City careers, visitors, friends) hear the same word and leave you alone.
-- The same rule as in Police duty and City jobs, so that all job mods behave as one: the same fields, the same sentence, a job of another
-- mod is forgotten after an hour and after a load, ours is said again every 20 minutes and after a load and taken back when the mod stops.
-- They ask stage.lua (S.working()), which keeps the same list. Not S.engaged(): that answers "custody" or "hospital" first.
-- The same file lies in Courier jobs, Taxi fares, Train driver, Air service, Harbour jobs, Big jobs, Street race and Arena.
--   local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, "taxi")
--   O.watch(fn, id)      fn() -> true while a job of this mod runs. Looked at once a second and told when it changes
--   O.look()             look right now: at a start, so that the others hear of it at once
--   O.why(big)           nil, or the sentence for the player: "first finish the job you are doing"; big: with a capital, for a row
return function(vh, ID)
  local O = {}
  local HOUR, AGAIN = 3600000, 1200000           -- a mod that ended in the middle says no end: after an hour its job is over (as in stage.lua)
  local theirs = {}                              -- "from/id" -> since when, as stage.lua keeps it
  vh.on("job_on", function(_, v) if type(v) == "table" and v.from ~= ID then theirs[tostring(v.from) .. "/" .. tostring(v.id)] = v.on == true and vh.ticks() or nil end end)
  function O.why(big)
    for _, at in pairs(theirs) do
      if vh.ticks() - at < HOUR then return big and "First finish the job you are doing" or "first finish the job you are doing" end
    end
  end

  local running, id, told, at = nil, "job", false, 0
  local function tell(on)
    told, at = on, vh.ticks()
    vh.emit("job_on", {from = ID, id = id, on = on})
  end
  function O.look()
    local on = running ~= nil and running() == true
    if on ~= told or on and vh.ticks() - at >= AGAIN then tell(on) end
  end
  function O.watch(fn, name)
    running, id = fn, name or "job"
    vh.every(1000, O.look)
  end
  vh.on("player_spawned", function() theirs, told = {}, false end)      -- a load, a death: everybody forgets every job. Ours, when it goes on, is told again within a second
  vh.on_stop(function() if told then tell(false) end end)
  return O
end
