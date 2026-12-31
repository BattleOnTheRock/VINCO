-- Test of tackle.lua and fall.lua (docs/mod-tests.md): you bring down somebody who runs. test.lua runs it.
return function(T, C)
  local H, M, w, c, s
  local function call()                           -- somebody new who runs
    if T.need("call") then T.need("close")() end
    if T.need("arrest") then T.need("arrest").stop() end
    for k, v in pairs({warp = w.warp, sprint = true, stands = false, limp = {}, floor = -1.0, life = 200, cars = {}, armed = false, water = false, story = false, grapple = false, no = false}) do w[k] = v end
    T.set("nextAt", 0, "=tackle") T.set("missedAt", -1e9, "=tackle")
    C.pace(7)
    c = C.radio() s = c.suspect
  end
  local function street()                         -- a suspect who runs along x at y = 0, you a metre and a half behind them. Once a case
    C.town()
    H = T.need("H") M = H.tackle
    T.keep(M.fall)
    w = {warp = 0}
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + w.warp end)
    T.fakeVh("go_limp", function(p, a, b, kind) w.limp[#w.limp + 1] = {p, a, b, kind} if w.no then return false, w.no end return true end)
    T.fakeVh("ray", function(from) local z = w.floor if type(z) == "function" then z = z(from) end return z and {x = from.x, y = from.y, z = 5 + z} or nil end)
    T.fakeVh("story_person", function(p) return w.story == C.id(p) end)
    T.fakeVh("nearby_vehicles", function() return w.cars end)
    T.fake("TASK::IS_PED_SPRINTING", function() return w.sprint end)
    T.fake("ENTITY::GET_ENTITY_HEADING", function() return -math.pi / 2 end)      -- they look along x
    T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.water == true end) T.fake("PED::IS_PED_SWIMMING", false)
    T.fake("WEAPON::IS_PED_ARMED", function() return w.armed == true end)
    T.fake("ENTITY::GET_ENTITY_HEALTH", function(p) return p == s and w.life or 200 end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
    T.fake("PED::GET_PED_IS_BEING_GRAPPLED", function() return w.grapple == true end) T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", false)
    w.trips, w.dict = {}, false
    T.fake("STREAMING::REQUEST_ANIM_DICT", function() w.asked = (w.asked or 0) + 1 return true end) T.fake("STREAMING::REMOVE_ANIM_DICT", function() w.freed = (w.freed or 0) + 1 return true end) T.fake("STREAMING::HAS_ANIM_DICT_LOADED", function() return w.dict end)
    T.fakeVh("anim_play", function(p, dict, clip, ms, flags, fade) w.trips[#w.trips + 1] = {p, dict, clip, ms, flags, fade} if w.dict == "refused" then return false, "refused" end return true end)
    M.fall.stands = function() return w.stands end
    T.toggle("Bring down somebody who runs", true)
    call()
    T.later(function() if T.need("call") then T.need("close")() end end)
  end
  local function look() T.set("nextTick", 0) T.till(2000, function() return T.get("nextTick") > 0 end) T.wait(20) end
  local function behind(m) local a = C.at(s) C.put(C.me(), a.x - m, a.y, a.z) look() end
  local function offered() return T.get("ask", "=tackle") ~= nil end
  local function down() behind(1.5) C.use("Bring them down") return c.fall ~= nil end
  local case = C.outside

  case("tackle: the key, the fall and the cuffs", function()
    street()
    behind(10) T.ok("ten metres behind: no key", not offered())
    behind(2.6) T.ok("close behind: a key, and they do not give up by themselves", offered() and c.state == "running", T.says("Call"))
    T.mark() C.use("Bring them down") T.ok("beside them by half a metre: missed, nothing else happens", c.fall == nil and #w.limp == 0 and T.told("missed") and c.state == "running", T.notices())
    behind(1.5) T.ok("and no key for eight seconds", not offered()) w.warp = w.warp + 8200
    T.mark() T.ok("within two metres they go down", down() and #w.limp == 1 and w.limp[1][1] == s and w.limp[1][4] == "script" and w.limp[1][2] == 1000 and w.limp[1][3] == 1600, #w.limp)
    local _, v = T.sent("person_held") T.ok("the other mods leave them alone", v and v.who == C.id(s) and v.on == true) T.ok("the page says it", T.says("Call"):find("On the ground", 1, true) == 1, T.says("Call"))
    T.mark() w.warp = w.warp + 2000 look() T.ok("on the ground: no hands up, no cuffs", c.state == "running" and T.called(C.HANDS) == 0 and T.called("TASK::CUFF_PED") == 0)
    c.started = c.started - 239000 w.warp = w.warp + 2000 look() T.ok("nobody gets away while they lie", T.need("call") == c)
    w.stands = true w.warp = w.warp + 1500 T.mark() look()
    T.ok("up again and you beside them: hands up", c.state == "hands up" and T.called(C.HANDS) == 1 and c.fall == nil and select(2, T.sent("person_held")).on == false, T.notices())
    c.started = vh.ticks() C.arrest() T.ok("and then the cuffs as ever", T.need("call") == nil and T.told("suspect arrested"), T.notices())
  end)

  case("tackle: they stumble before they fall", function()
    street() w.dict = true behind(1.5) behind(1.4) T.ok("the folder is fetched once, with the key", w.asked == 1, w.asked)
    C.use("Bring them down") local t = w.trips[1] or {}
    T.ok("a stumble with a fade of a quarter of a second, no fall yet", #w.trips == 1 and t[1] == s and t[2] == "gameplay@behaviors@tripping@unarmed@run" and (t[3] == "fwd_001" or t[3] == "fwd_004") and t[6] == 0.25 and #w.limp == 0 and c.fall == nil)
    look() T.ok("nobody gives up in this moment", c.state == "running")
    T.till(1500, function() return c.fall ~= nil end) T.ok("then they go down out of it, once", #w.limp == 1 and c.fall ~= nil)
    call() behind(1.5) T.ok("the end of a call let go of the folder", (w.freed or 0) >= 1) C.use("Bring them down") T.need("close")() T.wait(700) T.ok("the call ends while they stumble: no fall", #w.limp == 0 and not offered())
    call() behind(1.5) C.use("Bring them down") C.dead(s) T.wait(700) T.ok("they die in it: no fall", #w.limp == 0)
    call() behind(1.5) C.use("Bring them down") w.floor = nil T.mark() T.wait(700) T.ok("a drop ahead by now: no fall", #w.limp == 0 and c.fall == nil and c.state == "running" and T.told("missed"), T.notices())
    call() w.dict = "refused" T.fake("STREAMING::HAS_ANIM_DICT_LOADED", true) behind(1.5) C.use("Bring them down") T.ok("the game refuses the stumble: they fall at once", #w.limp == 1 and c.fall ~= nil)
  end)

  case("tackle: when they stand and you are not there", function()
    street() down() C.off(12) T.ok("twelve metres away they lie on", c.fall ~= nil and c.state == "running")
    w.stands = true w.warp = w.warp + 5500 C.luck(0.1) T.mark() look() T.ok("four of ten run on", c.state == "running" and c.fall == nil and T.called(C.FLEE) == 1 and T.told("run again"), T.notices())
    call() down() C.off(12) w.stands = true w.warp = w.warp + 5500 C.luck(0.9) look() T.ok("the others have enough", c.state == "hands up")
    call() down() local a = C.at(s) C.put(C.me(), a.x - 300, 0) look() T.ok("300 m away while they lie: not away yet", T.need("call") == c)
  end)

  case("tackle: when there is no key", function()
    street()
    local function no(what, set, back) set() c.state = "running" behind(1.5) T.ok(what .. ": no key", not offered(), tostring((M.why(c, s, C.me(), 1.5)))) back() c.state = "running" behind(1.5) T.ok("without it there is one", offered(), tostring((M.why(c, s, C.me(), 1.5)))) end
    behind(1.5)
    no("armed", function() w.armed = true end, function() w.armed = nil end)
    no("less than half their life", function() w.life = 90 end, function() w.life = 200 end)
    no("you do not sprint", function() w.sprint = false C.pace(4) end, function() w.sprint = true C.pace(7) end)
    no("somebody of the story", function() w.story = C.id(s) end, function() w.story = nil end)
    no("water", function() w.water = true end, function() w.water = nil end)
    no("a drop six metres on", function() w.floor = function(p) return p.x - C.at(s).x < 5 and -1.0 or nil end end, function() w.floor = -1.0 end)
    no("the game has hold of you", function() w.grapple = true end, function() w.grapple = nil end)
    local car = C.car() C.put(car, C.at(s).x + 6, 0) no("a car on the way they slide", function() w.cars = {car} C.pace(7) end, function() w.cars = {} end)
    C.put(car, C.at(s).x - 5, 9) no("a car that drives near", function() w.cars = {car} end, function() w.cars = {} end)
    local z = C.at(s).x w.floor = function(p) return -1.0 - 0.17 * (p.x - z) end behind(1.5) T.ok("down a flight of stairs it works", offered(), tostring((M.why(c, s, C.me(), 1.5))))
    T.toggle("Bring down somebody who runs", false) look() T.ok("switched off: no key, and running up to them is enough as before", not offered()) T.wait(10) w.warp = w.warp + 3000 behind(1.5) T.ok("hands up", c.state == "hands up")
  end)

  case("tackle: hurt by it", function()
    street() down() w.life = 160 T.mark() look()
    local many, v = T.sent("service_ask") T.ok("more than 30 life lost: an ambulance, once", many == 1 and v.kind == "ambulance" and v.at ~= nil and T.told("ambulance"), T.notices())
    look() T.ok("not twice, and nobody is healed", T.sent("service_ask") == 1 and T.called("ENTITY::SET_ENTITY_HEALTH") == 0)
    call() down() T.mark() w.warp = w.warp + 9000 look() T.ok("nine seconds: still nothing", T.sent("service_ask") == 0) w.warp = w.warp + 1500 look() T.ok("ten seconds on the ground: an ambulance", T.sent("service_ask") == 1)
    w.warp = w.warp + 51000 look() T.ok("a minute: the call is over, and they are arrested", T.need("call") == nil and T.told("arrested, hurt"), T.notices())
    call() w.no = "the game refused it" T.mark() T.ok("the game refuses the fall: missed, and nothing hangs", not down() and T.told("missed") and c.state == "running" and T.sent("person_held") == 0, T.notices())
  end)

  case("tackle: every end in the middle of it", function()
    street() local W = C.W()
    for _, e in ipairs({{"you die", function() C.dead(C.me()) look() C.dead(C.me(), true) end}, {"a mission begins", function() W.mission = true T.fakeVh("mission", function() return true end) look() W.mission = nil T.fakeVh("mission", function() return false end) end},
      {"they die", function() C.dead(s) look() end}, {"a load", function() T.emit("player_spawned", {why = "load"}) end}, {"handed back", function() T.press("Give up this call") end}, {"the mod stops", function() T.need("halt")("the mod stops") end}}) do
      call() down() T.mark() e[2]() T.wait(40)
      local _, v = T.sent("person_held")
      T.ok(e[1] .. ": over, and nobody is held any more", T.need("call") == nil and c.fall == nil and (e[1] == "a load" or v and v.on == false) and not offered(), T.effects())
    end
    call() down() w.grapple = true look() w.grapple = nil w.stands = true w.warp = w.warp + 5500 C.luck(0.9) T.mark() behind(1.5)
    T.ok("the game takes hold of you meanwhile: they simply run on", c.state == "running" and T.called(C.FLEE) == 1, T.effects())
  end)
end
