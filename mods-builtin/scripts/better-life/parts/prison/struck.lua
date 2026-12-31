-- struck.lua: whoever you hit while you serve a sentence. An inmate costs 30 seconds more, a guard or an officer 60 and an entry in the file of the police;
-- five minutes more at most. And you sit in your cell until the next day.
--   local X = load(vh.read_file("struck.lua"), "=struck")()(vh, {n, S, log, say, cop, raise = function(why) end})
--   X.look(c)   twice a second while the sentence runs
return function(vh, H)
  local n, S = H.n, H.S
  local MORE, MOST = {inmate = 30000, guard = 60000}, 300000
  local X = {}
  function X.look(c)
    local first = not c.hit                        -- whoever you hit before the sentence began is not counted here
    c.hit = c.hit or {}
    for _, q in ipairs(vh.nearby_people(12, 24)) do
      local key = tostring(q)
      if vh.ticks() >= (c.hit[key] or 0) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q, c.ped, true, true) == true then
        c.hit[key] = vh.ticks() + 10000            -- a few blows are one attack; the next one after that counts again
        n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", q)
        if first then goto on end
        local kind = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", q) == H.cop and "guard" or "inmate"
        for _, o in ipairs(H.people()) do if o.guard and tostring(o.ped) == key then kind = "guard" end end
        local more = math.min(MORE[kind], MOST - (c.extra or 0))
        c.extra, c.left, c.total = (c.extra or 0) + more, c.left + more, c.total + more
        H.log(string.format("you hit somebody (%s): %d s more", kind, more // 1000))
        H.say(string.format("you attacked %s. %s, and you stay in your cell", kind == "guard" and "an officer" or "an inmate", more > 0 and more // 1000 .. " seconds more" or "No more time off"))
        if kind == "guard" and not c.try then
          vh.emit("offence", {id = "prison:hit:" .. S.minute(), from = H.id, what = "assault on an officer in custody", grade = 2, seen = "officer", evidence = 100, area = "Hamlet", day = S.day()})
        end
        H.raise(kind == "guard" and "a guard was hit" or "an inmate was hit")
      end
      ::on::
    end
  end
  return X
end
