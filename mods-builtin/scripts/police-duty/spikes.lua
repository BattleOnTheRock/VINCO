-- Police duty: a spike strip ahead of the car you chase (in testing). From sixty seconds of a car chase on, once in each, and only for a car of
-- ours: it gets the place as its goal and drives on freely after it. strip.lua looks for the place along the road and puts it down.
-- It is laid late, when they are four to six seconds away, or not at all: not while you look right at the place, not with somebody else nearer to it.
-- It goes as soon as they are past, when somebody else comes within thirty metres, and after twenty seconds. The tyres are burst by strip.lua, theirs
-- and yours when you drive over it, and nobody else's.
-- A tyre is flat: they get slower by themselves (measured: 1.8 m/s after ten seconds), and the rule for a car that stands does the rest. Missed:
-- the chase goes on. main.lua asks tick() from follow(). In testing.
return function(vh, H, S)
  local M = {}
  local AFTER, AGAIN, ASKED = 60000, 20000, 10000      -- ms of chase before it; after a try without a place; the offer comes back
  local EARLY, LATE, GOAL = 6.0, 3.0, 30000       -- seconds they are away: laid from here on; too late from here on. ms they have for the way
  local WATCH = 6000                              -- ms after it in which a flat tyre still counts as ours
  local P = load(vh.read_file("strip.lua"), "=strip")()(vh, S)
  M.P = P
  local ask, x = nil, nil                         -- x: {c, car, place, state = "search|way|down|after", since}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(text, ...) vh.log("police-duty: spike strip: " .. string.format(text, ...)) end
  local function unask() if ask then vh.note_close(ask) ask = nil end end
  local function speed(car) return n("ENTITY::GET_ENTITY_SPEED", car) or 0 end
  local function wander(c)
    if H.call() == c and c.state == "driving" and S.alive(c.suspect) and S.car(c.suspect) == c.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", c.suspect, c.car, 30.0, H.drives.rush, false) n("PED::SET_PED_KEEP_TASK", c.suspect, true) end
  end
  function M.over(why)                            -- everything that ends a chase comes here
    unask()
    if not x then return end
    local o = x
    x = nil
    P.lift(o.place)
    log("over: %s", why or "the call is over")
  end
  function M.on() return x and x.state end
  local function none(why)                        -- not laid: the radio says so, and it is still there for another try
    local o = x
    x = nil
    P.lift(o.place)
    o.c.spikeAt = vh.ticks() + AGAIN
    if o.state ~= "search" then wander(o.c) end
    log("not laid: %s", why)
    vh.notify("Dispatch: no spike strip. The place does not suit")
  end
  function M.why(c, now)                          -- why not just now; nil: go on
    if H.cfg.spikes == false then return "switched off" end
    if not c or c.state ~= "driving" or not c.car then return "only in a car chase" end
    if c.spiked then return "once in a chase" end
    if x or H.block and H.block.on() then return "it is on its way" end
    if now - c.started < AFTER then return "only after a minute of the chase" end
    if now < (c.spikeAt or 0) then return "a moment, please" end
    if speed(c.car) < 5 then return "they are too slow" end
  end
  function M.begin()                              -- the row, the key and the prompt
    local c, now = H.call(), vh.ticks()
    local why = M.why(c, now)
    if why then return vh.notify("Police duty: no spike strip: " .. vh.translate(why)) end
    unask()
    local o = {c = c, car = c.car, state = "search", since = now}
    x = o
    vh.notify("Dispatch: a spike strip ahead of them. Stay behind them")
    vh.after(0, function()                        -- many questions about the road: spread over a few pictures
      local h = n("ENTITY::GET_ENTITY_HEADING", o.car) or 0
      local place, no = P.find(S.pos(o.car), {x = -math.sin(h), y = math.cos(h)}, {least = 100, most = 200, pause = function() vh.wait(0) end})
      if x ~= o then return end
      if not place then return none(no) end
      o.place, o.state, o.since, o.flat = place, "way", vh.ticks(), P.flat(o.car)
      log("a place %.0f m ahead, %.0f m wide, %d strips", place.on, place.wide, place.strips)
      n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", c.suspect, o.car, P.beyond(place), math.max(18.0, speed(o.car)), 0, 0, H.drives.rush, 4.0, 0.0)      -- behind it: with the strip itself as the goal they stopped 2.4 m before it (question 859)
      n("PED::SET_PED_KEEP_TASK", c.suspect, true)
    end)
  end
  local function lay(o)
    o.state = "laying"
    vh.after(0, function()
      P.aim(o.place, o.car)
      local ok, why = P.lay(o.place, false, {o.car, S.car(S.me())})
      if x ~= o then return P.lift(o.place) end
      if not ok then o.state = "way" return none(why) end
      o.state, o.c.spiked = "down", true
      log("laid, they are %.0f m away at %.1f m/s", -P.of(o.place, S.pos(o.car)), speed(o.car))
    end)
  end
  local function done(o, hit, why)
    x = nil
    P.lift(o.place)
    wander(o.c)
    log("%s: %s", why, hit and "a tyre is flat" or "no tyre is flat")
    if hit then return vh.notify("Dispatch: the strip has them, a tyre is flat. Stay on them") end
    vh.notify(why == "bystander" and "Dispatch: somebody else came near, the strip is gone again" or "Dispatch: they got past the strip")
  end
  function M.tick(c, s, me, d, now)               -- four times a second while they drive
    local o = x
    if o and (o.c ~= c or not S.there(o.car)) then return M.over("another call") end
    if H.cfg.spikes == false then
      if o and o.state ~= "search" then wander(c) end      -- they had the place as their goal
      return M.over("switched off")
    end
    if not o then
      local mine = S.car(me)
      local may = mine and d < 150 and M.why(c, now) == nil and speed(c.car) > 8
      if not may then return unask() end
      if not ask and now > (c.spikeAsk or 0) then
        ask, c.spikeAsk = vh.prompt{text = "Spike strip ahead", entity = mine, radius = 6, on_use = function() M.begin() end}, now + ASKED
      end
      return
    end
    if o.state == "search" or o.state == "laying" then return end
    local place, mine = o.place, S.car(me)
    local on = -P.of(place, S.pos(o.car))         -- metres they still have
    if o.state == "way" then
      local v = speed(o.car)
      if on < 0 then return none("they were past it already") end
      if now - o.since > GOAL then return none("they never came") end
      local left = math.max(on, S.far(S.pos(o.car), place.at)) / math.max(1, v)
      if v < 5 or left > EARLY then return end
      if left < LATE then return none("too late") end
      if S.far(S.pos(me), place.at) > 118 then return end      -- the cars there cannot be looked at yet
      if P.stranger(place, o.car, nil, math.max(P.NEAR, on)) then return none("somebody else is nearer") end
      if P.sees(place.at) then return none("you look right at it") end
      return lay(o)
    end
    if P.flat(o.car) > o.flat then o.hit = true end
    if o.state == "after" then
      if o.hit or now - o.since > WATCH then return done(o, o.hit, "past") end
      return
    end
    local what = P.look(place, o.car, mine, now)
    if o.hit then return done(o, true, "hit") end
    if what == "past" then P.lift(place) o.state, o.since = "after", now return end
    if what then return done(o, false, what) end
  end
  return M
end
