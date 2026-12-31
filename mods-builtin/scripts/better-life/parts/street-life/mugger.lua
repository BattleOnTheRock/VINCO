-- Street life, the mugger who comes by himself: how often, when and where. He used to draw lots with the fifteen other events and came more than once
-- an hour of play, by day as well. Now he has a clock of his own:
--   M.chance(o)   per cent that the next event is he. o: {quiet = minutes of play since the last one, hour, name = 0 to 100, afraid}. Nothing for the first
--                 110 minutes, then little, and more the longer it was quiet: by night soon, by day rarely
--   M.why(p)      why he does not come now, or nil. S.mayHarm has the rest: nobody else who means harm lately, no load, death, arrest or chase just now
--   M.roll(p)     both of them; M.came(at) he is there: the clock begins again, the place is kept, the other mods hear of it
-- The clock counts minutes of play and is kept, so neither a load nor a new start brings him back at once. "Start one of them" asks nobody.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local M = {QUIET = 110, FIRST = 40, SAME = 400}      -- minutes of play between two; until the very first; metres from the last two places
  local kept = vh.store.get("mugged", nil)
  if type(kept) ~= "table" or not tonumber(kept.quiet) then kept = {quiet = M.QUIET - M.FIRST} end
  if type(kept.places) ~= "table" then kept.places = {} end
  local homeAt, rolledAt, rolled = -1e9, -1e9, false
  vh.on("at_home", function(_, v) if type(v) == "table" then homeAt = vh.ticks() end end)
  function M.kept() return kept end
  function M.chance(o)
    local more = (tonumber(o.quiet) or 0) - M.QUIET
    if more < 0 then return 0 end
    local dark = o.hour >= 21 or o.hour < 5
    local c = dark and 20 + more * 0.5 or o.hour >= 19 and 10 + more * 0.3 or 4 + more * 0.15
    if o.name < 25 then c = c * 1.5 elseif o.name >= 65 then c = c * 0.6 end
    return math.min(70, o.afraid and c * 1.3 or c)
  end
  function M.why(p)
    if not H.onFoot(p) then return "in a vehicle" end
    if S.engaged() then return "at work" end      -- held or in a bed is asked before
    if vh.ticks() - homeAt < 12000 or (tonumber(n("INTERIOR::GET_INTERIOR_FROM_ENTITY", p)) or 0) ~= 0 then return "indoors" end
    if n("WEAPON::IS_PED_ARMED", p, 7) == true then return "a weapon in your hand" end
    if (vh.cash() or 0) < 20 then return "nothing to take" end
    local at = H.pos(p)
    for _, q in ipairs(kept.places) do if S.far(at, q) < M.SAME then return "he was here before" end end
    if H.officerNear(p) then return "an officer is near" end
    if not S.mayHarm() then return "somebody else came, or trouble just now" end
  end
  function M.roll(p)
    local value = H.cfg().reputation and H.name() or 50
    if vh.ticks() - rolledAt >= 300000 then       -- one throw in five minutes: in an empty street the events are tried every 20 s
      rolledAt = vh.ticks()
      rolled = math.random(100) <= M.chance{quiet = kept.quiet, hour = S.hour(), name = value, afraid = H.afraid()}
    end
    if not rolled then return false end
    local why = M.why(p)
    if why then vh.log("street-life: no mugger: " .. why) end
    return why == nil
  end
  function M.came(at)
    kept.quiet, rolled = 0, false
    table.insert(kept.places, 1, {x = at.x, y = at.y})
    kept.places[3] = nil
    vh.store.set("mugged", kept)
    S.called(true)
  end
  function M.minute()                             -- one more minute of play without him
    if vh.paused() or not S.me() or H.story() then return end
    kept.quiet = math.min(600, kept.quiet + 1)
    vh.store.set("mugged", kept)
  end
  vh.every(60000, M.minute)
  return M
end
