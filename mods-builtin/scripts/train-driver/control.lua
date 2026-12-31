-- Train driver, the control room: between two stations it may call. Off at first, in testing.
--   slow    a stretch of 40 kph, from 70 to 40 % of the way that is left; you get eight seconds to slow down
--   hold    a signal at danger: stop within 40 seconds, wait ten seconds for green. The time you wait is added to the timetable
--   brake   somebody on the track: stand as fast as your train can, and a little. That braking counts neither for the stop nor for the passengers
-- One call for a stretch at most, and only when it is longer than 900 m. Kept: $20 more at the next stop; missed: $20 less.
return function(vh, R)                            -- R: cfg(), say(text), log(...)
  local C = {}
  C.WORTH, C.SLOW = 20, 40 / 3.6
  local function miles() return vh.has("units") and vh.units() == "imperial" end      -- 40 kph are 25 mph: said as your display counts
  C.SHARE = 55                                    -- of a hundred stretches
  local KINDS = {"slow", "hold", "brake"}
  function C.plan(run, span)                      -- when a stretch begins and its next station is known
    run.order = nil
    if not R.cfg().control or run.asked == run.to then return end
    run.asked = run.to
    if span < 900 or math.random(100) > C.SHARE then return end
    run.order = {kind = KINDS[math.random(#KINDS)], span = span, state = "ahead"}
  end
  local function done(o, ok) o.state, o.ok = "done", ok; R.log("control room: %s %s", o.kind, ok and "kept" or "missed"); R.say(ok and "control room: well done" or "control room: that will be in the report") end
  function C.step(run, v, now)                    -- twice a second while it rides; true: standing here is no station stop
    local o = run.order
    if not o or o.state == "done" then return end
    local left = run.far / o.span
    if o.kind == "slow" then
      if o.state == "ahead" and left < 0.78 then o.state, o.at = "told", now; vh.note{kind = "alarm", title = "Control room", text = miles() and "Work on the track. Twenty-five and no more until I tell you." or "Work on the track. Forty and no more until I tell you."}
      elseif o.state == "told" then
        if left < 0.4 then return done(o, o.ok ~= false) end
        if left < 0.7 and now - o.at > 8000 and v > C.SLOW + 0.8 then o.ok = false end
        if o.ok == false then done(o, false) end
      end
    elseif o.kind == "hold" then
      if o.state == "ahead" and left < 0.65 then o.state, o.at = "told", now; vh.note{kind = "alarm", title = "Control room", text = "The signal ahead is at danger. Stop and wait for green."}
      elseif o.state == "told" then
        if v < 0.3 then o.state, o.till = "wait", now + 10000; run.due = run.due + 25000
        elseif now - o.at > 40000 then return done(o, false) end
      elseif o.state == "wait" then
        if v > 1 then return done(o, false) end
        if now >= o.till then vh.note{kind = "info", title = "Control room", text = "Green. Go on."}; return done(o, true) end
      end
    elseif o.kind == "brake" then
      if o.state == "ahead" and left < 0.55 and v > 5 then
        o.state, o.at, o.most = "told", now, (v / (2.0 * R.cfg().pull / 100) * 1.3 + 4) * 1000
        vh.note{kind = "alarm", title = "Control room", text = "Somebody is on the track! Stop!"}
      elseif o.state == "told" then
        if v < 0.5 then run.due = run.due + 20000; done(o, true) elseif now - o.at > o.most then done(o, false) end
      end
    end
    return o.state == "told" or o.state == "wait"
  end
  function C.braking(run) local o = run.order return o ~= nil and o.kind == "brake" and o.state == "told" end
  function C.word(run)                            -- for the bar
    local o = run.order
    if not o or o.state ~= "told" and o.state ~= "wait" then return end
    return o.kind == "slow" and (miles() and "slow stretch: 25" or "slow stretch: 40") or o.kind == "hold" and (o.state == "wait" and "wait for green" or "signal: stop") or "stop!"
  end
  function C.worth(run) local o = run.order if not o or o.state ~= "done" then return 0 end return o.ok and C.WORTH or -C.WORTH end
  return C
end
