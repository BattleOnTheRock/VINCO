-- Traffic rules, how you drive: a mark from 0 to 100, and the course that takes points off your licence.
--   the mark       begins at 70. Every clean minute at the wheel lifts it by one; what the game counts pulls it down, near misses as well.
--                  Event "driving_style" {score, minutes} every ten seconds, for whoever weighs insurance or tips by it
--   the course     three exercises anywhere: an emergency stop, 40 seconds at the limit, 12 metres backwards in a straight line.
--                  Three mistakes and it is failed; it can be left at any time.

return function(vh, H, S)
  local cfg = H.cfg
  local D = {}
  local my, whose = {score = 70, minutes = 0}, nil
  D.my = my
  local COST = {nearmiss = 1.5, hitcar = 5, hitped = 12, redlight = 3, wrongway = 3, pavement = 2, brake = 0.5, speed = 0.4, turn = 0.5}      -- speed: for each second too fast
  local clean, saved, told, lastSpeed = 0, 0, 0, nil
  function D.save() if whose then vh.store.set("style_" .. whose, my) end end
  function D.turn(who, v)                        -- somebody else is played now: their mark
    whose = who
    my.score, my.minutes = math.max(0, math.min(100, tonumber(v.score) or 70)), math.max(0, tonumber(v.minutes) or 0)
    D.save()
  end
  function D.down(what, times)
    my.score = math.max(0, my.score - (COST[what] or 1) * (times or 1))
    clean = 0
  end
  -- dt in seconds; over: faster than allowed
  function D.tick(now, dt, speed, over)
    if speed > 3 then
      my.minutes = my.minutes + dt / 60
      if over then D.down("speed", dt)
      else
        clean = clean + dt
        if clean >= 60 then clean = clean - 60; my.score = math.min(100, my.score + 1) end
      end
      if lastSpeed and dt > 0 and dt < 2 and (lastSpeed - speed) / dt > 9 then D.down("brake") end
    end
    lastSpeed = speed
    if now - saved > 30000 then saved = now; D.save() end
    if now - told > 10000 then told = now; vh.emit("driving_style", {from = "traffic-law", score = math.floor(my.score + 0.5), minutes = math.floor(my.minutes)}) end
  end
  function D.rest() lastSpeed = nil end
  function D.word() local s = my.score; return s >= 80 and "careful" or s >= 55 and "ordinary" or s >= 35 and "rough" or "a danger to others" end
  function D.factor() return my.score >= 80 and 0.8 or my.score < 35 and 1.2 or 1 end      -- of a fine by letter

  -- ---------------------------------------------------------------- the course
  local course
  local NAMES = {"Emergency stop", "Hold the limit", "Backwards, straight"}
  function D.course() return course end
  local function say(text) vh.notify("Driving course: " .. text) end
  local function mistake(why)
    course.mistakes = course.mistakes + 1
    course.go, course.at, course.held, course.from = nil, nil, 0, nil
    vh.log(string.format("traffic-law: course, exercise %d, mistake %d: %s", course.no, course.mistakes, why))
    if course.mistakes >= 3 then return D.stop(false, why) end
    say(why .. ". Once more, mistake " .. course.mistakes .. " of 3")
  end
  local function good()
    vh.log(string.format("traffic-law: course, exercise %d is done", course.no))
    if course.no == 3 then return D.stop(true) end
    course.no = course.no + 1
    course.go, course.at, course.held, course.from = nil, nil, 0, nil
    say("good. Next: " .. NAMES[course.no])
  end
  function D.start(test)
    course = {no = 1, mistakes = 0, held = 0, since = vh.ticks(), test = test}
    say("three exercises, on a road of your choice. First: " .. NAMES[1])
  end
  function D.stop(passed, why)                   -- true, false or nil: broken off
    if not course then return end
    local c = course
    course = nil
    vh.task_line("course")
    H.courseOver(passed, c, why)
  end
  function D.wrong(what) if course then mistake(H.word[what] or what) end end      -- an offence during the course
  -- s: {speed, limit, allowed, pos, heading (radians)}
  function D.tickCourse(now, s)
    local c = course
    if not c then return end
    if now - c.since > 900000 then return D.stop(false, "a quarter of an hour is over") end
    if c.no == 1 then
      if not c.go then
        c.fast = s.speed >= 13.4 and (c.fast or now) or nil
        if c.fast and now - c.fast > 2500 then c.go, c.v = now, s.speed; c.at = s.pos; say("stop now!") end
      else
        local far = S.far(s.pos, c.at)
        local room = c.v * 1.3 + c.v * c.v / 11    -- a second and a bit to react, then a firm brake
        if s.speed < 0.5 then
          if far <= room then good() else mistake(string.format("%.0f m to stop, %.0f were allowed", far, room)) end
        elseif now - c.go > 9000 then mistake("you did not stop") end
      end
    elseif c.no == 2 then
      if s.speed > s.allowed then c.over = (c.over or 0) + s.dt; if c.over > 1 then c.over = 0; mistake("too fast") end
      else
        c.over = 0
        if s.speed >= s.limit * 0.6 then c.held = c.held + s.dt end
        if c.held >= 40 then good() end
      end
    else
      if not c.from then
        if s.speed < 0.5 then c.from, c.h = s.pos, s.heading end
      else
        local dx, dy = s.pos.x - c.from.x, s.pos.y - c.from.y
        local back = -(dx * -math.sin(c.h) + dy * math.cos(c.h))      -- metres against the way the car looks
        local turn = math.abs((math.deg(s.heading - c.h) + 180) % 360 - 180)
        c.back = back
        if back < -4 then c.from = nil           -- you drove on: it begins at the next stop
        elseif turn > 14 then mistake("not straight")
        elseif back >= 12 then good() end
      end
    end
  end
  function D.line()                              -- every frame while a course runs
    local c = course
    if not c then return end
    local mid, bar
    if c.no == 1 then mid = c.go and "Stop now" or "Drive at least " .. H.shown(13.4) .. " " .. H.unit() .. ", then wait for the word"
    elseif c.no == 2 then mid, bar = math.ceil(40 - c.held) .. " s at the limit", math.min(1, c.held / 40)
    else mid, bar = c.from and "Backwards, 12 m, straight" or "Stand still first", math.max(0, math.min(1, (c.back or 0) / 12)) end
    vh.task_line("course", {left = "Course " .. c.no .. " of 3: " .. NAMES[c.no], mid = mid, right = "Mistakes: " .. c.mistakes .. " of 3", progress = bar, warn = c.go ~= nil})
  end
  return D
end
