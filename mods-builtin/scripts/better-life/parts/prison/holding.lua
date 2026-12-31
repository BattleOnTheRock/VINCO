-- holding.lua: the cell of the police station of Hamlet (in testing). After the intake an officer walks you out of the hall into one of its four cells,
-- the gate shuts, and you sit there until the van leaves. The time counts for the sentence.
--   local C = load(vh.read_file("holding.lua"), "=holding")()(vh, {n, S, log, put = function(ped, at, h) end})
--   C.run(c, still, ms, struck)   from a timer, while you stand in the hall in the light. still(): does it go on; struck(): told twice a second. True: you sat there
--   C.stop()                      at once: the officer goes, what was locked is locked again
-- Walked in the game on 2026-12-31: 28 seconds from the hall into the cell on foot, floor 9.42, the gate shut, no star. Whoever gets stuck on the way is
-- put into the cell behind a dark picture.
return function(vh, H)
  local n, S = H.n, H.S
  local FLOOR = 9.42
  local WAY = {{-2674.7, -3526.14}, {-2679.2, -3525.63}, {-2683.3, -3524.6}, {-2686.3, -3524.24}}      -- before the door of the wing, behind it, before the gate, in the cell
  local BESIDE = {-2682.2, -3526.2}                -- where the officer stays
  local DOORS = {{-2677.27, -3526.42}, {-2684.87, -3524.4}}
  local MODELS = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local LEG, OUT = 30000, 3.6                      -- ms for a part of the way; metres from the middle of the cell
  local C = {WAY = WAY, stuck = 6000}             -- stuck: ms without a step nearer
  local v                                         -- {q, opened, gate, dark, text, said}
  local function log(...) H.log("cell of the station: " .. string.format(...)) end
  local function flat(a, x, y) return math.sqrt((a.x - x) ^ 2 + (a.y - y) ^ 2) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function toward(a, x, y) return math.atan(a.x - x, y - a.y) end
  local function walk(e, w) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", e, {x = w[1], y = w[2], z = FLOOR + 1.0}, 1.0, nil, false, 0, -1.0) end
  local function hush() if v and v.said then vh.note_close(v.said) v.said = nil end end
  local function speak(text) hush() v.said = vh.talk{ped = v.q.ped, name = "Officer", text = text, seconds = 4} end
  local function gates(open)
    if not vh.has("doors_near") or not vh.has("door_lock") then return end
    if open then
      v.opened = {}
      for i, d in ipairs(DOORS) do
        for _, o in ipairs(vh.doors_near(d[1], d[2], FLOOR, 1.6) or {}) do
          log("door %d: %.1f m off, open %s, locked %s, fixed %s", i, o.far or -1, tostring(o.open), tostring(o.locked), tostring(o.fixed))
          if o.locked or o.fixed then v.opened[#v.opened + 1] = o.id end
          if i == 2 then v.gate = v.gate or o.id end
          vh.door_lock(o.id, false, true)
        end
      end
    else
      for _, id in ipairs(v.opened or {}) do vh.door_lock(id, true, true) end
      v.opened = nil
    end
  end
  function C.text() return v and v.text end
  function C.stop()
    if not v then return end
    hush()
    gates(false)
    if v.q then S.leave(v.q, "done", "now") end
    if v.dark then vh.dim(0, 500) end
    v = nil
  end
  function C.run(c, still, ms, struck)
    C.stop()
    local mine, ped = {text = "The officer takes you to a cell"}, c.ped
    v = mine
    local looked = 0
    local function on(wait)
      vh.wait(wait)
      if v ~= mine then return false end
      if not still() then C.stop() return false end
      if vh.ticks() - looked > 500 then looked = vh.ticks() struck() end
      return v == mine and still()
    end
    local p, h = pos(ped), n("ENTITY::GET_ENTITY_HEADING", ped) or 0
    local q, why = S.person{model = MODELS, at = {x = p.x + math.cos(h) * 1.2, y = p.y + math.sin(h) * 1.2, z = p.z - 1.0}, heading = h, guest = true, stay = 240000, name = "Officer"}
    if not q then log("no officer: %s", tostring(why)) C.stop() return false end
    mine.q = q
    if not on(700) then return false end
    speak("This way. You wait in a cell until the van leaves.")
    gates(true)
    if not on(900) then return false end
    local since, walked = vh.ticks(), true
    for i, w in ipairs(WAY) do
      local began, best, bestAt = vh.ticks(), 1e9, vh.ticks()
      walk(ped, w)
      if i <= 2 then n("TASK::TASK_GO_TO_ENTITY", q.ped, ped, LEG, 1.2, 1.0) elseif i == 3 then walk(q.ped, BESIDE) end
      while true do
        if not on(150) then return false end
        local at, now = pos(ped), vh.ticks()
        local d = flat(at, w[1], w[2])
        if d < (i == #WAY and 0.7 or 1.1) then break end
        if d < best - 0.3 then best, bestAt = d, now end
        if now - bestAt > C.stuck // 2 and (mine.again or 0) < i then mine.again = i walk(ped, w) end      -- the same way once more
        if now - bestAt > C.stuck or now - began > LEG then
          log("stuck at %.1f %.1f %.1f, %.1f m before place %d", at.x, at.y, at.z, d, i)
          walked = false
          break
        end
      end
      if not walked then break end
    end
    local cell = WAY[#WAY]
    if not walked then
      mine.dark = true
      vh.dim(1, 400, "Police station, cells")
      if not on(500) then return false end
      n("TASK::CLEAR_PED_TASKS", ped, true, false)
      H.put(ped, {x = cell[1], y = cell[2], z = FLOOR + 1.0}, -math.pi / 2)
      H.put(q.ped, {x = BESIDE[1], y = BESIDE[2], z = FLOOR + 1.0}, math.pi / 2)
      if not on(700) then return false end
      mine.dark = nil
      vh.dim(0, 500)
    end
    n("TASK::CLEAR_PED_TASKS", ped, true, false)
    n("TASK::TASK_TURN_PED_TO_FACE_COORD", ped, {x = WAY[3][1], y = WAY[3][2], z = FLOOR + 1.0}, 1500)
    if mine.gate then vh.door_lock(mine.gate, true, true) end
    n("ENTITY::SET_ENTITY_HEADING", q.ped, toward(pos(q.ped), cell[1], cell[2]))
    S.pose(q.ped, "guard")
    hush()
    local at = pos(ped)
    log("in the cell after %.1f s, %s, at %.1f %.1f %.1f", (vh.ticks() - since) / 1000, walked and "on foot" or "put there", at.x, at.y, at.z)
    local till, last = vh.ticks() + ms, vh.ticks()
    while vh.ticks() < till do
      if not on(200) then return false end
      local now = vh.ticks()
      c.left, last = c.left - (now - last), now
      mine.text = "In the cell, the van leaves in " .. math.max(1, math.ceil((till - now) / 1000)) .. " s"
      if flat(pos(ped), cell[1], cell[2]) > OUT then
        log("out of the cell: put back")
        H.put(ped, {x = cell[1], y = cell[2], z = FLOOR + 1.0}, -math.pi / 2)
      end
    end
    speak("The van is here. Let's go.")
    if not on(1500) then return false end
    return true                                   -- the caller goes on in the dark and calls C.stop()
  end
  return C
end
