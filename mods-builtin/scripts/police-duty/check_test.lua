-- Test of check.lua (docs/mod-tests.md): "Check vehicle", what the radio says about the car you look at. test.lua runs it.
return function(T, C)
  local H, M, U, w, mine
  local case = C.outside
  local function town()
    C.town(2)
    H = T.need("H") M, U = H.check, C.U()
    w = {look = {}, stolen = nil, siren = nil, notes = {}, on = {}}
    local D = H.lookout.D local of = D.of D.of = function(c) return w.look[C.id(c)] end T.later(function() D.of = of end)
    T.fakeVh("adopt", function() return true end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", true) T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
    T.fake("VEHICLE::IS_VEHICLE_SIREN_ON", function(c) return w.siren == C.id(c) end) T.fake("VEHICLE::IS_VEHICLE_STOLEN", function(c) return w.stolen == C.id(c) end)
    T.fakeVh("world_to_screen", function(x, y) if w.behind then return nil end return 0.5 + x / 100, 0.5 end)
    T.fakeVh("ray", function(_, to) return w.wall and w.wall(to) and to or nil end)
    T.fakeVh("note", function(o) w.notes[#w.notes + 1] = o return 900040 end)
    mine = C.car() C.sit(C.me(), mine) C.put(mine, 0, 0) C.put(C.me(), 0, 0) C.W().driver[C.id(mine)] = C.me()
    T.toggle("Vehicle checks", true) T.set("onDuty", true) T.set("busy", nil, "=check") T.set("kept", {}, "=check")
    T.later(function() M.over() H.lookout.over("the test is over") if U.stop then U.stopOver("the test") end end)
  end
  local SULTAN = {colour = "blue", shade = "dark blue", kind = "ordinary car", name = "Karin Sultan", plate = "plate with oranges", look = 5, text = "blue, ordinary car"}
  local function traffic(x, y, d) local c, who = C.traffic(x, y) w.look[C.id(c)] = d or SULTAN return c, who end
  local function said() local o = w.notes[#w.notes] return o and o.text or "nothing" end
  local function ask() local before = #w.notes M.begin() T.till(4600, function() return #w.notes > before end) return #w.notes > before and said() or "nothing" end

  case("check: what the radio says", function()
    town() C.luck(0.99)
    traffic(1, 15) T.mark() local t0 = vh.ticks() M.begin()
    T.wait(150) T.ok("not at once", #w.notes == 0, vh.ticks() - t0)
    T.till(3200, function() return #w.notes > 0 end)
    T.ok("model, colour, plate, and nothing on file", said() == "Karin Sultan, dark blue, plate with oranges. Nothing on file.", said())
    C.luck(0.0) T.ok("asked again: the same, the dice are not thrown a second time", ask():find("Nothing on file", 1, true) ~= nil, said())
    C.W().cars = {} local d = traffic(1, 15) T.ok("another car, an unlucky one: its licence", ask():find("has run out", 1, true) ~= nil, said())
    C.luck(0.99) T.ok("and that stays, too", ask():find("has run out", 1, true) ~= nil, said())
    T.ok("a stop of it finds the same", U.flash() == true and U.stop and U.stop.car == d and U.stop.fault == "expired", U.stop and U.stop.fault)
    if U.stop then U.stopOver("the test") end
    C.W().cars = {} traffic(1, 15) U.flash() local fault = U.stop and U.stop.fault if U.stop then U.stopOver("the test") end
    local WANT = {none = "Nothing on file", warrant = "wanted", car = "papers", expired = "run out"} ask()
    T.ok("stopped before it was asked about: the radio agrees with the papers", fault ~= nil and said():find(WANT[fault] or "?", 1, true) ~= nil, tostring(fault) .. ": " .. said())
    local number for _, o in ipairs(w.notes) do if o.text:find("%u%u%u?%s?%d%d") then number = o.text end end T.ok("never anything like the number of a plate", number == nil, number)
  end)

  case("check: wanted, stolen, police, no plate", function()
    town() C.luck(0.99)
    local c = traffic(1, 15) w.stolen = C.id(c) T.ok("one the game calls stolen", ask():find("reported stolen", 1, true) ~= nil, said()) w.stolen = nil
    T.set("at", {d = SULTAN, till = vh.ticks() + 1e6, wrong = 0, seen = {}}, "=lookout")
    T.ok("one the radio looks for: it matches, no more", ask():find("matches the description", 1, true) ~= nil and w.notes[#w.notes].kind == "alarm", said())
    T.get("at", "=lookout").seen[tostring(c)] = true T.ok("one that was stopped already does not match any more", not ask():find("matches", 1, true), said())
    C.W().cars = {} traffic(1, 15, {colour = "red", kind = "ordinary car", name = "Karin Sultan"}) T.ok("another colour does not match", not ask():find("matches", 1, true), said())
    T.set("at", nil, "=lookout")
    C.W().cars = {} c = traffic(1, 15) w.siren = C.id(c) T.ok("a patrol car is one of ours", ask():find("one of ours", 1, true) ~= nil, said()) w.siren = nil
    C.W().cars = {} traffic(1, 15, {colour = "red", shade = "red", kind = "ordinary car", name = "Karin Sultan", bare = true})
    T.ok("a car without a plate: said, and worth a look", ask():find("no plate", 1, true) ~= nil and said():find("worth a look", 1, true) ~= nil, said())
    C.W().cars = {} traffic(1, 15, {colour = "red", shade = "red", kind = "motorcycle", name = "Shitzu PCJ", bare = true})
    T.ok("a motorcycle without one is nothing special", not ask():find("plate", 1, true), said())
  end)

  case("check: which car, and when not", function()
    town() C.luck(0.99)
    local OTHER = {name = "Vapid Speedo", kind = "van"}
    traffic(20, 20, OTHER) traffic(2, 25)
    T.ok("two cars: the one in the middle of the picture", ask():find("Karin Sultan", 1, true) ~= nil, said())
    w.wall = function(to) return to.x < 10 end T.ok("a wall before that one: the other", ask():find("Vapid Speedo", 1, true) ~= nil, said()) w.wall = nil
    C.W().cars = {} traffic(1, 55) w.notes = {} T.mark() M.begin() T.ok("55 m away is too far", T.told("look at a car"), T.notices())
    C.W().cars = {} traffic(1, -12) w.behind = true T.mark() M.begin() T.ok("behind you: no", T.told("look at a car"), T.notices()) w.behind = nil
    C.W().cars = {} local c, who = traffic(1, 15) T.fakeVh("story_person", function(p) return p == who end) T.mark() M.begin() T.ok("somebody of the story at the wheel: never", T.told("look at a car"), T.notices())
    T.fakeVh("story_person", function() return false end)
    M.begin() T.mark() M.begin() T.ok("one after the other", T.told("one after the other"), T.notices())
    C.W().cars = {} T.set("onDuty", false) T.till(4500, function() return T.get("busy", "=check") == nil end) T.ok("off duty before the answer: no answer", #w.notes == 0 and T.told("that car is gone"), said())
    T.mark() M.begin() T.ok("off duty: no check", T.told("only on duty"), T.notices()) T.set("onDuty", true)
    traffic(1, 15) T.fakeVh("mission", function() return true end) M.begin() T.ok("in a mission: nothing at all", T.get("busy", "=check") == nil) T.fakeVh("mission", function() return false end)
    M.begin() T.fakeVh("mission", function() return true end) T.till(4500, function() return T.get("busy", "=check") == nil end) T.ok("a mission begins before the answer: silence", #w.notes == 0, said()) T.fakeVh("mission", function() return false end)
    T.toggle("Vehicle checks", false) T.mark() M.begin() T.ok("switched off", T.told("switched off"), T.notices()) T.toggle("Vehicle checks", true)
    T.emit("player_spawned", {}) T.wait(60) T.ok("a load: the cars are others", next(T.get("kept", "=check")) == nil)
  end)
end
