-- Traffic stop, you outside: the officer wants to see how you walk (in testing). talk.lua asks, and you say yes, ask for the device instead, stay in the
-- car or step on it. Here is what follows on a yes. Your controls are never taken: you walk it yourself.
--   out     you get out, with time enough. Twice told and still inside: then the device has to do
--   start   to the marker beside the front of your car, on the side without traffic
--   walk    straight to the next marker. A step beside the line, running or standing about are mistakes
--   leg     stand still for six seconds. Your figure cannot be made to lift a foot, so what counts is that you do not move
--   result  sober.lua: what you drank adds mistakes of its own. Both bad: that is enough for them. In between: the device decides
-- One way out: F.over(s), which every end of the stop calls. No other person, only two markers one after the other.
return function(vh, o)                            -- o: n, S, unit, log, line(s, ...), engine(s, on), drunk()
  local n, S, unit = o.n, o.S, o.unit
  local F = {}
  local OUT, GO, WALK, LEG = 18000, 25000, 22000, 6000      -- ms
  local NEAR, BESIDE, FAST, REST = 1.3, 0.7, 2.4, 1300      -- metres; metres off the line; m/s; ms between two mistakes
  local Z = load(vh.read_file("sober.lua"), "=sober")()(vh, S, function(text) o.log(text) end)
  F.sober = Z
  local function unmark(f) if f.mark then vh.marker_remove(f.mark) f.mark = nil end end
  local function mark(f, at) unmark(f) f.mark = vh.marker_add(at, "objective") if f.mark then vh.marker_colour(f.mark, "green") end end
  local function phase(f, name, now) f.phase, f.since = name, now o.log("sobriety: " .. name) end
  function F.over(s)
    local f = s.foot
    if not f then return end
    s.foot = nil
    unmark(f)
    if s.u and s.u.officer then Z.stop(s.u.officer) end
  end
  function F.begin(s, now)
    F.over(s)
    s.foot = {marks = {walk = 0, leg = 0}, last = -1e9}
    o.engine(s, false)
    s.engine = true
    phase(s.foot, "out", now)
  end
  local function wrong(f, part, now, why)
    if now - f.last < REST then return end
    f.last, f.marks[part] = now, f.marks[part] + 1
    o.log("sobriety: a mistake, " .. why)
  end
  local function sign(part) return math.max(0, Z.signs(part, o.drunk(), function(k) return math.random(k) end) - 1) end      -- what the drink does on top of your own feet
  function F.tick(s, now)                         -- nil: goes on. Else "passed", "failed", "unclear" or "no"
    local f = s.foot
    if not f then return "no" end
    local t, inside = now - f.since, S.car(s.ped) == s.car
    if f.phase == "out" then
      if inside then
        if t > OUT then F.over(s) return "no" end
        if t > OUT / 2 and not f.urged then f.urged = true vh.notify("Police: out of the car, please") end
        o.line(s, "Step out of the car", nil, math.ceil((OUT - t) / 1000) .. " s", 1 - t / OUT, f.urged)
        return
      end
      f.a = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", s.car, {x = 1.8, y = 3.5, z = 0.0})
      f.b = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", s.car, {x = 1.8, y = 11.5, z = 0.0})
      mark(f, f.a)
      return phase(f, "start", now)
    end
    if inside then F.over(s) return "no" end      -- back into the car
    local p = S.pos(s.ped)
    if f.phase ~= "walk" then unit.look(s.u, now, s.ped) end
    if f.phase == "start" then
      o.line(s, "Go to the marker", "Beside the front of your car", nil, 1 - t / GO, false)
      if S.far(p, f.a) < NEAR then
        mark(f, f.b)
        vh.notify("Police: now walk to the next marker. Straight, and slowly")
        Z.play(s.u.officer, "walk", true, function() end)
        return phase(f, "walk", now)
      end
      if t > GO then F.over(s) return "no" end
    elseif f.phase == "walk" then
      local dx, dy = f.b.x - f.a.x, f.b.y - f.a.y
      local long = math.max(0.1, math.sqrt(dx * dx + dy * dy))
      local off = math.abs((p.x - f.a.x) * dy - (p.y - f.a.y) * dx) / long
      o.line(s, "Walk the line", "Straight to the marker", nil, 1 - t / WALK, off > BESIDE)
      if t > 1500 and off > BESIDE then wrong(f, "walk", now, string.format("%.1f m beside the line", off)) end
      if (n("ENTITY::GET_ENTITY_SPEED", s.ped) or 0) > FAST then wrong(f, "walk", now, "too fast") end
      if S.far(p, f.b) < NEAR or t > WALK then
        if t > WALK then f.marks.walk = f.marks.walk + 2 o.log("sobriety: the line was not walked to its end") end
        Z.stop(s.u.officer)
        unmark(f)
        f.at = p
        vh.notify("Police: now one leg. Stand still until I say so")
        return phase(f, "leg", now)
      end
    elseif f.phase == "leg" then
      o.line(s, "On one leg", "Do not move", math.max(0, math.ceil((LEG - t) / 1000)) .. " s", t / LEG, false)
      if t < 1200 then f.at = p                   -- time to stop
      elseif S.far(p, f.at) > 0.35 then f.at = p wrong(f, "leg", now, "you moved") end
      if t >= LEG then
        local r = {walk = math.min(5, f.marks.walk + sign("walk")), leg = math.min(5, f.marks.leg + sign("leg"))}
        local what = Z.result(r)
        o.log(string.format("sobriety: line %d, leg %d: %s", r.walk, r.leg, what))
        F.over(s)
        s.walked = r
        return what
      end
    end
  end
  return F
end
