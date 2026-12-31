-- Test of lookout.lua and describe.lua (docs/mod-tests.md): the radio describes a car, and one that fits is stopped. test.lua runs it.
return function(T, C)
  local L, U, H, D, mine, look, warp
  local function town()
    C.town(2)
    H, U = T.need("H"), C.U() L = H.lookout D = L.D
    look, warp = {}, 0
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("adopt", function() return true end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", true) T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
    T.fake("VEHICLE::IS_VEHICLE_SIREN_ON", false) T.fake("VEHICLE::IS_VEHICLE_STOLEN", function(c) return look.stolen == C.id(c) end)
    local of = D.of D.of = function(c) return look[C.id(c)] end T.later(function() D.of = of end)
    local s = T.need("S") T.keep(s) s.mayCall = function() return look.no ~= true end s.called = function() look.called = true end
    mine = C.car() C.sit(C.me(), mine) C.put(mine, 0, 0) C.put(C.me(), 0, 0) C.W().driver[C.id(mine)] = C.me()
    T.toggle("Cars that fit a description", true) T.set("onDuty", true)
    T.later(function() L.over("the test is over") end)
    L.over("the test begins") T.set("nextAt", nil, "=lookout") T.set("onSince", nil, "=lookout")
  end
  local RED, BLUE = {colour = "red", kind = "van", name = "Declasse Burrito", text = "red, van"}, {colour = "blue", kind = "van", name = "Declasse Burrito", text = "blue, van"}
  local function traffic(x, y, d) local c, who = C.traffic(x, y) look[C.id(c)] = d return c, who end
  local function second(ms) warp = warp + (ms or 1000) L.tick(vh.ticks()) end

  T.case("a description: words for colours and kinds", function()
    local d = T.need("H").lookout.D
    local bad = {}
    for want, rgb in pairs({black = 0x0A0A0C, white = 0xF4F4F2, silver = 0xB4B8BC, grey = 0x606468, red = 0xB01018, blue = 0x1830A0, green = 0x186028, yellow = 0xF0D010, orange = 0xF07010, brown = 0x502810, purple = 0x6020A0, pink = 0xF070B0}) do
      if d.word(rgb) ~= want then bad[#bad + 1] = want .. " is called " .. d.word(rgb) end
    end
    T.ok("twelve colours are called what they are", #bad == 0, table.concat(bad, ", "))
    local function box(long, wide, tall) return d.kind({x = -wide / 2, y = -long / 2, z = 0}, {x = wide / 2, y = long / 2, z = tall}) end
    T.ok("and the kinds by their size", box(2.2, 0.8, 1.2) == "motorcycle" and box(4.5, 1.9, 1.2) == "low sports car" and box(4.8, 1.9, 1.45) == "ordinary car" and box(5.0, 2.0, 1.9) == "tall car" and box(5.5, 2.1, 2.4) == "van" and box(11, 2.6, 3.2) == "lorry or bus")
    T.ok("the same colour and kind fit, another colour does not", d.fits(RED, {colour = "red", kind = "van", name = "Vapid Speedo"}) and not d.fits(RED, BLUE))
    T.ok("without a colour only the same model", d.fits({name = "Karin Sultan"}, {name = "Karin Sultan"}) and not d.fits({name = "Karin Sultan"}, {name = "Vapid Speedo"}) and not d.fits({kind = "van"}, {kind = "van"}) and not d.fits(nil, RED))
  end)

  C.outside("patrol: the radio describes a car", function()
    town()
    traffic(60, 60, RED)
    second() T.ok("not at once", L.on() == nil) T.set("nextAt", vh.ticks(), "=lookout") T.mark() second()
    T.ok("then a car that is really there", L.on() and L.on().d == RED and T.told("Declasse Burrito, red") and look.called == true, T.notices())
    local wrong = traffic(1, 15, BLUE) second() T.ok("another colour ahead: no key", not T.get("ask", "=lookout"))
    C.W().cars = {} local c = traffic(1, 15, RED) second() T.ok("one that fits: a key", T.get("ask", "=lookout") ~= nil)
    C.luck(0.9) C.use("Stop the car that fits the description") local s = U.stop
    T.ok("stopped, and it was somebody innocent", s and s.car == c and s.like and s.like.right == false and s.fault ~= "car" and s.fault ~= "warrant" and L.on() ~= nil and L.on().wrong == 1, s and s.fault)
    second() T.ok("no key during a stop", T.get("ask", "=lookout") == nil)
    C.pace(0) U.tick(vh.ticks()) U.tick(vh.ticks()) C.sit(C.me(), nil) C.put(C.me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60)
    T.mark() C.say("radio") T.till(4500, function() return T.told("The car from the report is another one") end) T.ok("the radio says so", T.told("The car from the report is another one"), T.notices())
    if U.stop then U.stopOver("the test") end
    C.sit(C.me(), mine) C.put(C.me(), 0, 0) second() T.ok("the same car is not offered again", T.get("ask", "=lookout") == nil and L.on() ~= nil)
    C.W().cars = {} c = traffic(1, 15, RED) look.stolen = C.id(c) second() C.use("Stop the car that fits the description") s = U.stop
    T.ok("one the game calls stolen is the one", s and s.like.right and s.fault == "car" and L.on() == nil, s and s.fault)
    U.stopOver("the test")
  end)

  C.outside("patrol: the end of a description", function()
    town() traffic(60, 60, RED)
    local function begins() L.over("next") T.set("onSince", vh.ticks(), "=lookout") T.set("nextAt", vh.ticks(), "=lookout") second() return L.on() ~= nil end
    T.ok("it begins", begins()) second(490000) T.ok("eight minutes later the radio takes it back", L.on() == nil and T.told("Forget it"), T.notices())
    second(600000) T.ok("and is quiet for a quarter of an hour", L.on() == nil)
    begins() T.set("onDuty", false) second() T.ok("off duty: over", L.on() == nil) T.set("onDuty", true)
    begins() C.W().mission = true second() T.ok("a mission: over", L.on() == nil) C.W().mission = false
    begins() T.toggle("Cars that fit a description", false) second() T.ok("switched off: over", L.on() == nil) T.ok("and none begins", not begins()) T.toggle("Cars that fit a description", true)
    look.no = true T.ok("another mod is at it: later", not begins()) look.no = nil
    C.W().cars = {} T.ok("no car there: nothing is made up", not begins())
  end)
end
