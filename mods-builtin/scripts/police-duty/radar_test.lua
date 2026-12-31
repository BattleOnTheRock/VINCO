-- Test of radar.lua (docs/mod-tests.md): which car is measured, when it is too fast, and the stop that follows. test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local R, U, pace, limit, lines, warp, freed
  local mine
  local function town(rank)
    C.town(rank or 2)
    R, U, pace, limit, lines, warp, freed = T.need("H").radar, C.U(), {}, 15.0, {}, 0, {}
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("adopt", function() return true end)
    T.fakeVh("model_name", function() return "Karin Sultan (sultan)" end)
    T.fakeVh("task_line", function(k, l) lines[k] = l end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function(e) return pace[C.id(e)] or 0 end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", true)
    T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
    T.fake("_UNNAMED::_0x0E2EAF351DD42328", function() return limit end)
    T.fake("VEHICLE::IS_VEHICLE_SIREN_ON", function(c) return C.siren == c end) C.siren = nil
    T.fake("TASK::SET_DRIVE_TASK_CRUISE_SPEED", function(p, v) C.cruise = {p, v} end) C.cruise = nil
    T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = C.view or 0} end) C.view = nil
    mine = C.car() C.sit(C.me(), mine) C.put(mine, 0, 0) C.put(C.me(), 0, 0) C.W().driver[C.id(mine)] = C.me()
    T.toggle("The speed radar", true) T.set("onDuty", true)
    T.later(function() R.reset("the test is over") end)
    R.reset("the test begins") pace[C.id(mine)] = 14
  end
  local function look(times) for _ = 1, times or 1 do warp = warp + 500 R.tick(vh.ticks()) end end
  local function traffic(x, y, v) local c, who = C.traffic(x, y) pace[C.id(c)] = v return c, who end

  C.outside("patrol: the radar, from the line to the ticket", function()
    town()
    look() T.ok("no car ahead: no line", lines.radar == nil)
    local c = traffic(1, 20, 14) traffic(12, 12, 40)
    look(4) T.ok("the car in your lane, its speed and the limit there", lines.radar and lines.radar.mid == "50 kph" and lines.radar.right == "Limit 54" and not lines.radar.warn, lines.radar and lines.radar.mid)
    pace[C.id(c)] = 17.5 look(4) T.ok("a little over it: nothing", R.held() == nil and T.sent("note") == 0 and not lines.radar.warn)
    pace[C.id(c)] = 25 look(1) T.ok("one look is not enough", R.held() == nil)
    T.mark() look(3) local h = R.held()
    T.ok("too fast: held, said once", h and h.car == c and h.top == 25 and T.told("Too fast: 90 kph where 54 is the limit") and lines.radar.warn and lines.radar.left == "Radar, held", T.notices())
    T.mark() pace[C.id(c)] = 14 look(8) T.ok("slower again: the held value stays, and no second word", R.held() == h and T.notices() == "" and lines.radar.mid == "90 kph", T.notices())
    C.use("Stop the car you measured") local s = U.stop
    T.ok("the key stops them, and it is a reason", s and s.car == c and s.pace == h and s.fault == "speed" and R.held() == nil, T.notices())
    look() T.ok("no line during a stop", lines.radar == nil)
    pace[C.id(c)] = 0 U.tick(vh.ticks()) U.tick(vh.ticks()) C.sit(C.me(), nil) C.put(C.me(), 2.5, 20) U.tick(vh.ticks()) T.wait(60)
    T.ok("the window says what you measured", T.panel() and T.panel().text:find("You measured 90 kph where 54 is the limit", 1, true) ~= nil, T.panel() and T.panel().text)
    T.shot("radar") local was = C.paid() T.mark() C.say("ticket") T.ok("by far: a ticket is right", U.stop == nil and C.paid() > was and T.told("right: you measured it"), T.notices())
  end)

  C.outside("patrol: what a measured car deserves", function()
    town()
    local function stop(v, limit_, id)
      C.W().cars = {} R.reset("next") C.sit(C.me(), mine) C.put(C.me(), 0, 0) limit = limit_
      local c = traffic(1, 20, v) warp = warp + 26000 look(4)
      if v > 0 and not R.held() then return "not held" end
      R.stop() if not U.stop then return "no stop" end
      pace[C.id(c)] = 0 U.tick(vh.ticks()) U.tick(vh.ticks()) C.sit(C.me(), nil) C.put(C.me(), 2.5, 20) U.tick(vh.ticks()) T.wait(60) T.mark() C.say(id) return T.notices()
    end
    local first = stop(18.5, 15.0, "warn") T.ok("a little too fast: a warning is right", first:find("right", 1, true) ~= nil, first)
    T.ok("so is a ticket", stop(18.5, 15.0, "ticket"):find("right", 1, true) ~= nil, T.notices())
    T.ok("by far: a warning is too little", stop(28, 15.0, "warn"):find("a mistake", 1, true) ~= nil, T.notices())
    T.ok("waved on: a mistake", stop(28, 15.0, "wave"):find("a mistake", 1, true) ~= nil, T.notices())
    C.W().cars = {} R.reset("next") C.sit(C.me(), mine) C.put(C.me(), 0, 0) traffic(1, 20, 40) T.press("Stop the car ahead")
    T.ok("without a value there is no such reason", U.stop and U.stop.fault == "none" and U.stop.pace == nil) U.stopOver("the test")
  end)

  C.outside("patrol: which car the radar means, and when it is silent", function()
    town()
    local a = traffic(1, 40, 10) look() local b = traffic(-1, 15, 12) look(2)
    T.ok("the chosen one is kept while it is there", lines.radar.mid == "36 kph", lines.radar.mid)
    C.put(a, 60, 40) look(5) T.ok("out of the lane: the next one", lines.radar.mid == "43 kph", lines.radar.mid)
    C.siren = b look(2) T.ok("a siren is not measured", lines.radar == nil) C.siren = nil
    local key = vh.model_key T.fakeVh("model_key", function() return 987654 end) T.fakeVh("model_name", function() return "s_m_x_vc_policebike_00" end) look(2) T.ok("officers are not", lines.radar == nil) T.fakeVh("model_key", key)
    T.fakeVh("model_name", function() return nil end) C.W().story = C.W().driver[C.id(b)] look(2) T.ok("nobody of the story", lines.radar == nil) C.W().story = nil
    limit = -1.0 pace[C.id(b)] = 50 look(6) T.ok("no limit known: the speed alone", lines.radar.right == "No limit known" and R.held() == nil and not lines.radar.warn, lines.radar.right)
    limit = 15.0 pace[C.id(mine)] = 0 C.view = math.pi / 2 C.put(b, 60, 0) pace[C.id(b)] = 5 local far = traffic(-60, 8, 30) look(9)
    T.ok("you stand and look west: the one that comes from there", R.held() and R.held().car == far, T.notices())
    T.mark() T.press("Speed radar: hold or clear") T.ok("the key clears it", R.held() == nil and T.told("cleared"), T.notices())
    look(4) T.ok("the same car rings no second time", R.held() == nil)
    T.press("Speed radar: hold or clear") T.ok("the key holds what is measured", R.held() and R.held().car == far, T.notices())
    C.put(far, -500, 0) look() T.ok("the car is gone, and so is the value", R.held() == nil)
  end)

  C.outside("patrol: the radar gives way, and gives back", function()
    town() local W = C.W()
    local c, who = traffic(1, 20, 30) look(4) T.ok("held", R.held() ~= nil)
    W.mission = true look() T.ok("a mission: all of it goes", R.held() == nil and lines.radar == nil) W.mission = nil
    T.set("arrests", 0) R.reset("next") W.cars = {} c, who = traffic(1, 20, 30) warp = warp + 26000 look(4)
    T.ok("the first rank measures, and has no key to stop", R.held() and R.ask == nil and T.told("Too fast"), T.notices())
    T.set("onDuty", false) look() T.ok("off duty: nothing is held", R.held() == nil and lines.radar == nil)
    T.set("onDuty", true) R.reset("next") pace[C.id(c)] = 14 look(2) C.sit(C.me(), nil) look() T.ok("on foot there is no line", lines.radar == nil) C.sit(C.me(), mine)
    T.press("Speed radar: hold or clear") T.ok("nothing to hold is said", R.held() == nil and T.told("nothing to hold"), T.notices())
    C.luck(0) look() warp = warp + 361000 look() T.ok("nobody fast for minutes: somebody gets faster", C.cruise and C.cruise[1] == who and C.cruise[2] > 18, C.cruise and C.cruise[2])
    T.set("arrests", 10)
    local held, asked = {[C.id(who)] = true, [C.id(c)] = true}, true T.fakeVh("adopt", function(e) if held[C.id(e)] then asked = false end return not held[C.id(e)] end)
    local release = vh.release T.fakeVh("release", function(e) held[C.id(e)] = nil return release(e) end)
    pace[C.id(c)] = 25 look(4) R.stop() T.ok("their car can be stopped as every other one", asked and U.stop and U.stop.car == c, T.notices()) U.stopOver("the test")
    T.toggle("The speed radar", false) T.ok("switched off: they drive as before, and are given back", C.cruise[2] == 15.0 and C.given(who) and C.given(c), C.cruise[2])
  end)
end
