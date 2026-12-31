-- Police Supremacy: a spike strip ahead of you (in testing). Only at exactly three stars, at the wheel, at most every six minutes. From four stars
-- on never by us: there the tyres of a car went flat seven times by themselves (measured on 2026-12-30), whatever that was.
-- It lies on the lane you drive in, a gap of three metres or more stays open beside it, and forty metres before it stand two lights: whoever looks
-- gets through. It comes late and goes when you are past, when somebody else comes near, after twenty seconds, or when the stars change.
-- The tyres are burst by strip.lua, and only yours. A flat tyre costs you speed and nothing else; Car care mends it. Without stars nobody ever lays one for you.
return function(vh, H, S)                         -- H: cfg, log, wanted, since (when this pursuit began), busy
  local M = {}
  local EVERY, FIRST, AGAIN = 360000, 60000, 15000      -- ms between two; ms of the pursuit before the first; after a look without a place
  local FAST, GAP = 12.0, 3.0                     -- m/s; metres that stay open
  local EARLY, LATE, HELD, WATCH = 6.5, 3.0, 25000, 4000      -- seconds you are away; ms a place is kept; ms in which a flat tyre counts as this one's
  local P = load(vh.read_file("strip.lua"), "=strip")()(vh, S)
  M.P = P
  local x, nextAt, laidAt = nil, 0, nil           -- x: {car, place, state = "search|way|laying|down|after", since}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(text, ...) H.log("spike strip: " .. string.format(text, ...)) end
  function M.on() return x and x.state end
  function M.over(why)
    if not x then return end
    local o = x
    x = nil
    P.lift(o.place)
    log("over: %s", why)
  end
  local function not_now(now, why) nextAt = now + AGAIN M.over(why) end
  local function search(car, me, now)
    local o = {car = car, state = "search", since = now}
    x = o
    vh.after(0, function()
      local h = n("ENTITY::GET_ENTITY_HEADING", car) or 0
      local place, why = P.find(S.pos(car), {x = -math.sin(h), y = math.cos(h)}, {least = 120, most = 200, free = GAP, pause = function() vh.wait(0) end})
      if x ~= o then return end
      if not place then return not_now(vh.ticks(), "no place: " .. tostring(why)) end
      o.place, o.state, o.since, o.flat = place, "way", vh.ticks(), P.flat(car)
    end)
  end
  local function lay(o)
    o.state = "laying"
    vh.after(0, function()
      P.aim(o.place, o.car)
      local ok, why = P.lay(o.place, true, {o.car})
      if x ~= o then return P.lift(o.place) end
      if not ok then return not_now(vh.ticks(), why) end
      o.state, laidAt, nextAt = "down", vh.ticks(), vh.ticks() + EVERY
      log("laid %.0f m ahead, %d strips on %.0f m of road", -P.of(o.place, S.pos(o.car)), o.place.strips, o.place.wide)
    end)
  end
  function M.tick(now)                            -- four times a second
    if not x and (H.cfg.spiked == false or now < nextAt or H.wanted() ~= 3) then return end
    local me = S.me()
    local car = me and S.alive(me) and S.car(me)
    if x and (H.cfg.spiked == false or H.wanted() ~= 3 and x.state ~= "after") then return M.over("the stars changed") end
    if not car or vh.mission() == true or H.busy() or x and x.car ~= car then return M.over("something else goes first") end
    local v = n("ENTITY::GET_ENTITY_SPEED", car) or 0
    if not x then
      local since = H.since()
      if not since or now - since < FIRST or v < FAST or vh.paused() or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= me then return end
      return search(car, me, now)
    end
    local o = x
    if o.state == "search" or o.state == "laying" then return end
    local on = -P.of(o.place, S.pos(car))
    if o.state == "way" then
      if on < 0 or now - o.since > HELD or S.far(S.pos(car), o.place.at) > 260 then return not_now(now, "you went another way") end
      local h = n("ENTITY::GET_ENTITY_HEADING", car) or 0
      if -math.sin(h) * o.place.way.x + math.cos(h) * o.place.way.y < 0.5 then return end      -- not on the way there just now
      local left = S.far(S.pos(car), o.place.at) / math.max(1, v)
      if v < FAST / 2 or left > EARLY then return end
      if left < LATE or on < 60 then return not_now(now, "too late") end      -- the lights have to stand before you are there
      if on > 115 then return end                 -- the cars there cannot be looked at yet
      if P.stranger(o.place, car, nil, math.max(P.NEAR, on)) then return not_now(now, "somebody else is nearer") end
      if P.sees(o.place.at) or P.sees(P.plus(o.place.at, o.place.way, -40)) then return not_now(now, "you look right at it") end
      return lay(o)
    end
    if P.flat(car) > o.flat and not o.hit then
      o.hit = true
      vh.notify("Police: a spike strip. You have a flat tyre")
    end
    if o.state == "after" then
      if o.hit or now - o.since > WATCH then M.over(o.hit and "a tyre is flat" or "you got past") end
      return
    end
    local what = P.look(o.place, car, nil, now)
    if what == "past" then P.lift(o.place) o.state, o.since = "after", now
    elseif what then M.over(what) end
  end
  vh.on("player_spawned", function() M.over("a load") nextAt = 0 end)
  vh.on("player_died", function() M.over("you died") end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then M.over("in custody") end end)
  vh.on_stop(function() M.over("the mod stops") end)
  return M
end
