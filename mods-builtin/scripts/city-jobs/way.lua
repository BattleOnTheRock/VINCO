-- What happens on duty, for City jobs. In testing: not yet seen in the game.
--   licence   fire engine, ambulance, bus and breakdown van ask for one, at the start and all the time. Gone during a shift: the control room rings
--             once, and the shift is over without a mark against you
--   police    "stop_state" of Traffic stop: while the officer talks your time stands still, and whoever rides along has something to say. An arrest
--             ends the shift
--   a crash   the riders of the bus say what they think of it, once in a while
--   a storm   "storm_state": half the break between two calls, and many of them are breakdowns and people who need help; a bus has half as much time again
-- H: J, cfg(), working(), call(), room(): you work in the control room, end_(): the shift is over, arrested()

return function(vh, S, H)
  local W = {}
  local n = vh.native
  local J = H.J
  local function log(...) vh.log("city-jobs: " .. string.format(...)) end
  local function on() return H.cfg() ~= nil and H.cfg().way ~= false end
  local function say(name, text) vh.note{kind = "info", title = name, text = text, seconds = 8} end
  local function one(list) return list[math.random(#list)] end

  function W.may() if not on() or H.room() then return true end return J.may("car") end
  local stop                                      -- since when the officer talks
  vh.every(2000, function()
    if stop or not H.working() or vh.has("mission") and vh.mission() then return end
    local may, why = W.may()
    if may then return end
    log("no licence any more (%s): the shift ends", why)
    H.end_()
    vh.call{name = "Control room", text = why .. ", they tell me. Leave the vehicle where it is, somebody else takes over. Come back when you have your licence.", yes = "I understand", no = "It is a mistake", seconds = 20}
  end)

  vh.on("stop_state", function(_, v)
    if type(v) ~= "table" or not on() or not H.working() then return end
    if v.state == "talk" then
      stop = stop or vh.ticks()
      local c = H.call()
      if not c or c.cops then return end
      if c.kind == 3 and #c.riders > 0 then c.cops = true say("Somebody at the back", one({"Not even the bus is safe from them.", "I have to be at work in ten minutes, officer!", "Our driver never went too fast. Well, once."}))
      elseif c.kind == 2 and c.state == "ride" then c.cops = true say("Patient", "Tell them ... that it hurts. Please.") end
    elseif v.state == "over" or v.state == "none" then
      stop = nil
      if v.result == "arrest" then H.arrested() end
    end
  end)
  vh.on("own_arrest", function() stop = nil if on() and H.working() then H.arrested() end end)

  local storm, stormAt = nil, -1e9
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    local was = W.storm()
    storm, stormAt = (v.state == "warning" or v.state == "on") and v.state or nil, vh.ticks()
    if W.storm() == "on" and was ~= "on" and H.working() then say("Control room", "All hands, please. Trees on the road, cars that do not start, and people who did not stay at home.") end
  end)
  function W.storm() return on() and vh.ticks() - stormAt < 3600000 and storm or nil end
  function W.pause() return W.storm() == "on" and 0.5 or 1 end
  function W.time(kind) return W.storm() == "on" and kind == 3 and 1.5 or 1 end
  function W.kind(kind, barred)                   -- the next call in a storm
    if W.storm() ~= "on" or kind == 3 or math.random(100) > 45 then return kind end
    return math.random(2) == 1 and not barred(2) and 2 or 4
  end

  local last, health, car_, saidAt = 0, nil, nil, -1e9
  function W.tick(now, car)                       -- four times a second on duty
    local passed = math.min(1000, now - last)
    last = now
    if stop and now - stop > 600000 then stop = nil end      -- nobody said that it is over
    local c = H.call()
    if not c or not on() then health = nil return end
    if stop then
      if c.till then c.till = c.till + passed end
      if c.plan then c.plan = c.plan + passed end
    end
    if c.kind ~= 3 or not car then health = nil return end
    local h = tonumber((n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car))) or 1.0
    if h > 1.5 then h = h / 1000 end
    if car == car_ and health and health - h >= 0.12 and #c.riders > 0 and now - saidAt > 45000 then
      saidAt = now
      say("Somebody at the back", one({"Hey! There are people in here!", "My eggs! Forty dollars of eggs!", "I was asleep. I am not any more.", "Is this the bus or the fair?"}))
    end
    car_, health = car, h
  end
  vh.on("player_spawned", function() stop, storm = nil, nil end)
  return W
end
