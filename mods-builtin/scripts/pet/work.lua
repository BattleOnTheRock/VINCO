-- Pet dog at work for another mod (Police duty). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- "dog_work" {from, what, who, x, y, z, there} -> "dog_working" {from} at once when it goes, and "dog_worked" {from, what, ok, found} at the end.
--   hold    it runs after somebody, and growls when it has them. It never bites: the one way the dog has to go for somebody (get my target) hurts
--           them, so it is not used here. What the one it holds does then is up to whoever asked
--   sniff   it goes to a car or a person, sniffs, and growls when there is something ("there"); else it sits down
-- "dog_work_off" {from}, any order of yours, a car, a death: it lets go and comes back.
return function(vh, S, C)                         -- C: dog(), mode(), setMode(m), name(), heel(), busy(), heeds(), closer(by)
  local W = {}
  local n = function(...) return vh.native(...) end
  local REACH, RUN, KEEP, SNIFF = 60, 15000, 12000, 3500      -- metres from you; ms to get there; ms beside them; ms of sniffing
  local job                                       -- {what, from, who, at, there, since, told, near, showed}
  function W.on() return job ~= nil end
  local function answer(j, ok, found) vh.emit("dog_worked", {from = j.from, what = j.what, ok = ok == true, found = found == true}) end
  function W.over(ok)                             -- ok only counts when nothing was said yet
    local j = job
    if not j then return end
    job = nil
    if not j.said then answer(j, ok) end
    if C.dog() and C.mode() == "work" then C.heel() end
  end
  local function find(key)                        -- the person or the car it is about
    if key == nil then return end
    for _, list in ipairs({vh.nearby_people(80, 48), vh.has("nearby_vehicles") and vh.nearby_vehicles(80, 32) or {}}) do
      for _, e in ipairs(list) do if tostring(e) == key then return e end end
    end
  end
  vh.on("dog_work", function(_, v)
    if type(v) ~= "table" or v.what ~= "hold" and v.what ~= "sniff" then return end
    local at = tonumber(v.x) and tonumber(v.y) and {x = v.x + 0.0, y = v.y + 0.0, z = (tonumber(v.z) or 0) + 0.0} or nil
    local dog, me = C.dog(), S.me()
    local who = find(v.who)
    local where = who and S.pos(who) or at
    local j = {what = v.what, from = v.from, who = who, at = where, there = v.there == true, since = vh.ticks()}
    if not dog or not me or not where or job or C.busy() or C.mode() == "hunt" or S.car(me) or S.car(dog) or v.what == "hold" and not who or S.far(where, S.pos(me)) > REACH or not C.heeds() then return answer(j, false) end
    C.setMode("work")
    n("TASK::CLEAR_PED_TASKS", dog, false, false)
    job = j
    vh.emit("dog_working", {from = v.from})
    W.step(vh.ticks())
  end)
  vh.on("dog_work_off", function(_, v) if job and type(v) == "table" and v.from == job.from then W.over(false) end end)
  function W.step(now)                            -- once a second
    local j = job
    if not j then return end
    local dog, me = C.dog(), S.me()
    if not dog or not me or not S.alive(me) or C.mode() ~= "work" or S.car(me) then return W.over(false) end
    if j.who and not S.there(j.who) then return W.over(false) end
    local to = j.who and S.pos(j.who) or j.at
    local d = S.far(S.pos(dog), to)
    if S.far(to, S.pos(me)) > REACH + 20 then return W.over(false) end
    if not j.near then
      if d < 3 then
        j.near = now
        if j.what == "hold" then S.pose(dog, "dog_growl") j.said = true answer(j, true) C.closer(1) else S.pose(dog, "dog_sniff") end
        return
      end
      if now - j.since > RUN then return W.over(false) end
      if now - (j.told or -1e9) > 3000 then
        j.told = now
        if j.what == "hold" then n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", dog, j.who, {x = 0.0, y = 1.4, z = 0.0}, 3.0, -1, 1.0, true, false, false, false, false)
        else n("TASK::TASK_GO_TO_COORD_ANY_MEANS", dog, {x = to.x, y = to.y, z = to.z}, 2.4, nil, false, 0, -1.0) end
      end
      return
    end
    if j.what == "hold" then
      if now - j.near > KEEP or d > 8 then W.over(true) end
    elseif not j.said and now - j.near > SNIFF then
      j.said, j.showed = true, now
      S.pose(dog, j.there and "dog_growl" or "dog_sit")
      answer(j, true, j.there) C.closer(1)
    elseif j.showed and now - j.showed > 4000 then W.over(true) end
  end
  function W.stop() W.over(false) end
  vh.on("player_spawned", function() W.over(false) end)
  return W
end
