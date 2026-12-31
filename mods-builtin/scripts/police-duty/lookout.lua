-- Police duty, "a car fits a description" (in testing). On patrol the radio describes a car that was just reported: its model, its colour and the
-- look of its plate (describe.lua; never a number: no mod can read one).
--   what is said   never made up: the description is that of a real car from the traffic around you, so there is always one that fits
--   the key        a car ahead of you that fits: one key in your car stops it. Any other stop goes on as before
--   is it the one  nobody knows before the papers. The first one is it four times out of ten, and each innocent one makes the next one likelier.
--                  One the game itself calls stolen always is. The right one: the papers belong to another car (duty.lua, the fault "car")
--   innocent       they only drive the same model in the same colour: "All in order" is right, and the description stays
-- Rare: the first after five to ten minutes of patrol, then fifteen to twenty-five minutes. Never during a call, a stop, a scene or a mission.
-- After eight minutes the radio takes it back. The end: M.over(why), the only way out. Nothing is kept.
return function(vh, H, S, U)
  local n, M = H.n, {}
  local D = load(vh.read_file("describe.lua"), "=describe")()(vh, function(...) return H.n(...) end)
  local FIRST, NEXT, SPREAD, LASTS, CHECK = 300000, 900000, 600000, 480000, 2      -- ms; how many cars are looked at closely in one second
  local at                                        -- {d, till, wrong, seen = {car -> true}, car}
  local nextAt, onSince, told = nil, nil, {}
  local ask
  local function log(text, ...) vh.log("police-duty: a description: " .. string.format(text, ...)) end
  M.D = D
  local function unprompt() if ask then vh.note_close(ask.id) ask = nil end end
  function M.on() return at end
  function M.over(why)
    unprompt()
    if not at then return end
    at = nil
    nextAt = vh.ticks() + NEXT + math.random(0, SPREAD)
    vh.task_line("lookout")
    log("over: %s", why)
  end
  local function driver(car, me)                  -- of the street, neither police nor story
    local who = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1)
    if not who or who == 0 or who == me or not S.alive(who) then return nil end
    if vh.has("story_person") and vh.story_person(who) == true or n("VEHICLE::IS_VEHICLE_SIREN_ON", car) == true then return nil end
    if H.isOfficer(who) then return nil end
    return who
  end
  function M.begin(car)                           -- what the radio says, about a car that is really there
    local d = D.of(car)
    if not d or not d.name then return nil end
    at = {d = d, till = vh.ticks() + LASTS, wrong = 0, seen = {}}
    log("the radio looks for: %s", D.say(d))
    vh.note{kind = "alarm", title = "Dispatch", text = string.format(vh.translate("Look out for this car: %s. It was reported stolen near %s."), D.say(d), tostring(S.area())), seconds = 9}
    return at
  end
  local function choose(me, mine)                 -- one that you do not see right before you
    local list = {}
    for _, c in ipairs(vh.nearby_vehicles(120, 32)) do
      if c ~= mine and S.there(c) and S.far(S.pos(c), S.pos(mine)) > 30 and driver(c, me) then list[#list + 1] = c end
    end
    while #list > 0 do
      local c = table.remove(list, math.random(#list))
      if M.begin(c) then return true end
    end
  end
  function M.take(car)                            -- duty.lua, a stop begins: nil when this car does not fit, else {text, right}
    if not at or not S.there(car) or at.seen[tostring(car)] or not D.matches(at.d, D.of(car)) then return nil end
    at.seen[tostring(car)] = true
    unprompt()
    local right = n("VEHICLE::IS_VEHICLE_STOLEN", car) == true or math.random(100) <= math.min(95, 40 + 25 * at.wrong)
    local x = {text = D.say(at.d), right = right}
    log("a car that fits is stopped, number %d: %s", at.wrong + 1, right and "it is the one" or "an innocent one")
    if right then M.over("found") else at.wrong = at.wrong + 1 at.till = math.max(at.till, vh.ticks() + 240000) end
    return x
  end
  local function works(me) return H.cfg.lookout ~= false and H.onDuty() and me and S.alive(me) and vh.mission() ~= true and not H.call() and not U.case and not U.stop
    and not (H.scene and H.scene.on()) and not (H.city and H.city.on()) and not H.bringing() end
  function M.tick(now)                            -- once a second
    local me = S.me()
    if H.cfg.lookout == false or not H.onDuty() or not me or not S.alive(me) or vh.mission() == true then
      onSince, nextAt = nil, nil
      return M.over("off duty")
    end
    onSince = onSince or now
    nextAt = nextAt or now + FIRST + math.random(0, FIRST)
    if at and now > at.till then
      vh.notify("Dispatch: the car from the description was seen elsewhere. Forget it")
      return M.over("too late")
    end
    local mine = S.car(me)
    if not works(me) or not mine or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", mine, -1) ~= me then return unprompt() end
    if not at then
      if now < nextAt or U.why(2) then return end
      if not S.mayCall() or not choose(me, mine) then nextAt = now + 60000 else S.called() end
      return
    end
    vh.task_line("lookout", {left = "Look out for", mid = D.say(at.d), right = math.ceil((at.till - now) / 60000) .. " min"})
    local a = U.ahead()
    if a and (at.seen[tostring(a.car)] or not driver(a.car, me) or not D.matches(at.d, D.of(a.car))) then a = nil end
    if ask and (not a or a.car ~= ask.car) then unprompt() end
    if a and not ask and not U.why(2) and not (H.radar and H.radar.held()) then
      local id = vh.prompt{text = "Stop the car that fits the description", entity = mine, radius = 6, on_use = function()
        unprompt()
        U.flash({car = a.car, who = a.who, said = true})
      end}
      ask = id and {id = id, car = a.car} or nil
    end
  end
  function M.now()                                -- the button of the page
    local me = S.me()
    if at then return vh.notify("Dispatch: " .. string.format(vh.translate("still this car: %s"), D.say(at.d))) end
    if not works(me) or not S.car(me) then return vh.notify("Police duty: on duty, in your car and without a call") end
    if not choose(me, S.car(me)) then vh.notify("Dispatch: no reports right now") end
  end
  return M
end
