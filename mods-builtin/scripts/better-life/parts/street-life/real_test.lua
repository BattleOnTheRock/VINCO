-- Street life in the real game (question 809): may somebody be taken over in the moment this part lets go of them ("event_take" -> "event_given")?
-- Police duty does the same with vh.adopt (front.lua).
return function(T)
  local function file(name) return vh.read_file("better-life/parts/street-life/" .. name) or vh.read_file("parts/street-life/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  K.real("for real: a thief changes hands", function(me)
    local cfg = T.need("cfg") T.keep(cfg) cfg.events = false      -- none comes by itself meanwhile
    if T.get("ev") then T.press("End the event") end
    local got
    local id = vh.on("event_given", function(_, v)
      local g = {who = v.who, at = vh.ticks(), tries = 0} got = g
      for _, p in ipairs(vh.nearby_people(120, 48)) do if tostring(p) == v.who then g.ped = p end end
      if not g.ped then g.why = "not found by the name" return end
      g.tries = 1 g.ok, g.why = vh.adopt(g.ped)      -- in the same moment, as Police duty does it
      g.first = g.ok == true
    end)
    T.later(function() vh.off(id) if got and got.ok and K.there(got.ped) then vh.release(got.ped) end if T.get("ev") then T.press("End the event") end end)
    local done = 0
    for _, kind in ipairs({{"snatch", "Purse snatchers"}, {"fight", "Street fights"}}) do
      got = nil
      local begun = T.till(45000, function() T.press(kind[2]) T.wait(1500) local e = T.get("ev") if e and e.kind ~= kind[1] then T.press("End the event") e = nil end return e ~= nil and e.people[1] ~= nil end)
      if not begun then T.value(kind[2], "nobody suitable within 45 s") else
        local who = T.get("ev").people[1] if kind[1] == "snatch" then K.shot(who, "thief-runs") end
        T.emit("event_take", {id = "street-life", kind = kind[1], from = "a test"})
        T.game(kind[2] .. ": the part gives them away", T.till(2000, function() return got ~= nil end) == true and T.get("ev") == nil, T.notices())
        if got and got.ped then
          if not got.ok then T.till(4000, function() got.tries = got.tries + 1 got.ok = vh.adopt(got.ped) return got.ok end) end
          T.value(kind[2] .. ": taken over", string.format("%s, %s, %d ms after it, %d tries", tostring(got.ok), tostring(got.why), vh.ticks() - got.at, got.tries))
          T.game(kind[2] .. ": yours in the same moment", got.first == true, tostring(got.why))
          if got.ok then
            done = done + 1
            K.n("TASK::CLEAR_PED_TASKS", got.ped, true, false) K.n("TASK::TASK_HANDS_UP", got.ped, 6000, me, -1, 0) T.wait(1800)
            T.game(kind[2] .. ": and does what you say", (K.hands(got.ped) or -1) > 0, K.m(K.hands(got.ped))) K.shot(got.ped, "taken-over-" .. kind[1])
            K.n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", got.ped, false) K.n("TASK::CLEAR_PED_TASKS", got.ped, true, false) vh.release(got.ped) got.ok = nil
          end
        elseif got then T.game(kind[2] .. ": found by the name", false, tostring(got.who)) end
      end
    end
    if done == 0 and not got then T.skip("a thief changes hands", "nobody suitable was in the street") end
  end)
end
