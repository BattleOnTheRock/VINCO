-- Police duty, traffic stop: the car stands in the way, and you send it on (in testing). Asked at the key near the car or on the page, only
-- while no papers are open.
--   a little further   the right edge a few metres on
--   a better place     a side street or the edge beside the road (aside.lua). There is none: it is said, and the car stays
--   it drives          the fix is taken off first, then slowly there, marked on the map. "Stop here" works at any time
--   it stands again    fixed as before. In the time of LIMIT, or when it does not move for STILL, it stops where it is. It is never put anywhere
--   away               whoever has something to hide sometimes uses it: then it is a car chase
return function(vh, H, S, U)
  local M = {}
  local n = H.n
  local A = load(vh.read_file("aside.lua"), "=aside")()(vh, S, H.free)
  local SPEED, LIMIT, STILL, MOST = 7.0, 45000, 9000, 3
  local function log(text, ...) vh.log("police-duty: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Police duty: " .. text) end
  local function unprompt(s) if s.ask then vh.note_close(s.ask) s.ask = nil end end
  function M.over(s)                              -- whatever ends the stop
    unprompt(s)
    if s.place then vh.note_close(s.place) s.place = nil end
    if s.goalMark then vh.marker_remove(s.goalMark) s.goalMark = nil end
    s.move = nil
  end
  local function halt(s, why)                     -- it stands (or will): the same way as at the beginning
    local m = s.move
    log("sent on: %s, %.0f m driven, %.0f m from the place, %.0f s", why, S.far(S.pos(s.car), m.from), S.far(S.pos(s.car), m.at), (vh.ticks() - m.since) / 1000)
    M.over(s)
    s.state, s.since = "stopping", vh.ticks()
    n("VEHICLE::BRING_VEHICLE_TO_HALT", s.car, 6.0, 10, false, false)
  end
  function M.here() local s = U.stop if s and s.move then halt(s, "said-stop") say("they stop there. Walk to the window") return true end end
  function M.go(s, how)
    if U.stop ~= s or s.state ~= "stopped" or s.panel or s.out then return false end
    if (s.sent or 0) >= MOST then say("leave them where they are now") return false end
    local at, far = A[how == "ahead" and "ahead" or "find"](s.car)
    if not at then
      log("sent on: nothing found, %s", far)
      say("there is no better place close by. They stay where they are")
      return false
    end
    M.over(s)
    s.sent, s.state = (s.sent or 0) + 1, "moving"
    s.move = {at = at, how = how, since = vh.ticks(), from = S.pos(s.car), still = vh.ticks()}
    if (s.fault == "warrant" or s.fault == "car") and s.runs == nil then s.runs = math.random(100) <= 25 end
    if s.fixed then n("ENTITY::FREEZE_ENTITY_POSITION", s.car, false) s.fixed = nil end      -- before the task, else it never drives off
    pcall(n, "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", s.car)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", s.car, true, true, false)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", s.who, s.car, {x = at.x, y = at.y, z = at.z}, SPEED, 0, 0, H.drives.calm, 5.0, 0.0)
    s.goalMark = vh.marker_add(at, "objective")
    if s.goalMark then vh.marker_colour(s.goalMark, "green") vh.marker_name(s.goalMark, "They stop there") end
    log("sent on: %s, %.0f m", how, far)
    say("they drive on slowly. Follow them, they stop at the green marker")
    return true
  end
  function M.ask()                                -- the three ways
    local s = U.stop
    if not s then return say("no car is stopped") end
    if s.move then return M.here() end
    if s.state ~= "stopped" or s.panel or s.place then return end
    unprompt(s)
    s.place = vh.talk{name = "Traffic stop", side = true, seconds = 20, text = "Where shall they stop?", options = {{id = "ahead", text = "A little further on"}, {id = "find", text = "At a better place"}, {id = "stay", text = "They stay here"}}, on_answer = function(id)
      s.place = nil
      if U.stop ~= s then return end
      s.asked = id == "stay" or s.asked
      if id == "ahead" or id == "find" then vh.after(0, function() M.go(s, id) end) end
    end}
  end
  -- true: it is on its way, and nothing else of the stop counts now.
  function M.tick(s, now)
    if s.state == "stopped" and not s.panel and not s.place and not s.asked and not s.out and not s.busy and (s.sent or 0) < MOST then
      if not s.ask then s.ask = vh.prompt{text = "Send them to another place", entity = s.car, radius = 22, on_use = M.ask} end
    elseif s.ask and s.state ~= "moving" then unprompt(s) end
    local m = s.move
    if not m then return false end
    if not s.ask then s.ask = vh.prompt{text = "They shall stop here", entity = s.car, radius = 60, on_use = M.here} end
    local p = S.pos(s.car)
    local d, speed = S.far(p, m.at), tonumber((n("ENTITY::GET_ENTITY_SPEED", s.car))) or 0
    if s.runs and now - m.since > 4000 then
      log("sent on: they drive away")
      local who, car, fault = s.who, s.car, s.fault
      U.stopOver("away", true)
      H.chase(who, car, {text = fault == "car" and "somebody in a car that is not theirs" or "somebody with a warrant", pay = 550, warrant = fault == "warrant" or nil, name = s.papers and s.papers.name})
      return true
    end
    if speed > 0.8 then m.still = now end
    if d < 7 then halt(s, "there") say("they stand better now. Walk to the window")
    elseif d < 25 and not m.looked and A.taken(m.at, s.car) then m.looked = true halt(s, "taken") say("somebody stands there now. They stop here")
    elseif now - m.since > LIMIT then halt(s, "too-long") say("they do not find it. They stop where they are")
    elseif now - m.still > STILL then halt(s, "still") say("they do not get there. They stop where they are") end
    return true
  end
  return M
end
