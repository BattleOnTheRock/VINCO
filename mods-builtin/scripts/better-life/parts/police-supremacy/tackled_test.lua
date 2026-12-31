-- Test of tackled.lua (docs/mod-tests.md): an officer brings you down while you run. test.lua runs it.
return function(T, C)
  local A, x, W
  local function run(on)                          -- one star, you run east, and somebody is behind you
    C.street() W = C.W()
    A = T.need("aft") T.keep(A.tackled.fall)
    x = {warp = 0, limp = 0}
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + x.warp end)
    T.fakeVh("go_limp", function(_, _, _, kind) x.limp, x.kind = x.limp + 1, kind return true end)
    T.fakeVh("ray", function(from) return not x.drop and {x = from.x, y = from.y, z = W.at.z - 1.0} or nil end)
    T.fake("ENTITY::IS_ENTITY_IN_WATER", false) T.fake("PED::IS_PED_SWIMMING", false)
    T.fake("PED::IS_PED_ON_FOOT", function() return W.car == nil end)
    T.fake("PED::GET_PED_IS_BEING_GRAPPLED", function() return x.grapple == true end)
    A.tackled.fall.stands = function() return x.stands == true end
    T.toggle("No witness, no stars", false) T.toggle("Officers can bring you down", on ~= false)
    W.stars, W.walk, W.key = 1, 6.0, 1.0 C.tick()
  end
  local function look(ms) x.warp = x.warp + (ms or 300) A.tackled.tick(vh.ticks() + x.warp) T.wait(5) end
  local case = T.case

  case("tackled: a word first, then you are on the ground, then you choose", function()
    run() T.mark() local o = C.officer(6) C.tick() look()
    T.ok("six metres behind you: only a word", x.limp == 0 and T.told("right behind you"), T.notices())
    o.at.x = W.at.x + 1.5 look(300) T.ok("within two metres, but too soon after it", x.limp == 0)
    x.warp = x.warp + 1500 T.mark() look() T.ok("then you go down, and nothing takes life from you", x.limp == 1 and x.kind == "script" and T.called("ENTITY::SET_ENTITY_HEALTH") == 0 and A.tackled.down(vh.ticks() + x.warp), T.effects())
    W.walk, W.key = 0, 0.0 T.mark() for _ = 1, 12 do x.warp = x.warp + 400 C.tick() A.tackled.tick(vh.ticks() + x.warp) end
    T.ok("lying there is no giving up", T.sent("gave_up") == 0 and W.stars == 1, T.effects())
    x.stands = true T.mark() look() T.ok("up again: run or stand still", T.told("run, or stand still"), T.notices())
    W.walk = 6 look(3000) look(3000) T.ok("not a second time in this pursuit", x.limp == 1)
    W.walk, W.key = 0, 0.0 T.mark() C.tick(12) T.ok("stand still, and it is giving up as ever", T.sent("gave_up") == 1 and W.stars == 0, T.effects())
  end)
  case("tackled: when nobody does it", function()
    local function never(what, set) run() C.officer(1.5) C.tick() set() for _ = 1, 8 do look(600) end T.ok(what, x.limp == 0, x.limp) end
    never("switched off", function() T.toggle("Officers can bring you down", false) end)
    never("three stars", function() W.stars = 3 end)
    never("you stand", function() W.walk = 0 end)
    never("a gun in your hand", function() T.fakeVh("weapon", function() return 0x1234 end) end)
    never("a drop ahead", function() x.drop = true end)
    never("the game has hold of you", function() x.grapple = true end)
    never("a mission", function() T.fakeVh("mission", function() return true end) end)
    never("no stars: a civilian", function() W.stars = 0 T.set("chaseFrom", nil) end)
    never("nobody near", function() W.people = {} T.set("people", {}) T.set("cops", {}) end)
  end)
  case("tackled: every end", function()
    for _, e in ipairs({{"the game takes hold of you", function() x.grapple = true look() end}, {"you die", function() T.emit("player_died", {}) end}, {"a load", function() W.stars = 0 T.emit("player_spawned", {why = "load"}) end},
      {"a mission", function() T.fakeVh("mission", function() return true end) look() T.fakeVh("mission", function() return false end) end}, {"they never say that you stand", function() look(21000) look() end}}) do
      run() C.officer(1.5) C.tick() look() look(1600) T.ok(e[1] .. ": you lie there", x.limp == 1)
      e[2]() T.wait(30) x.warp = x.warp + 1600 T.ok(e[1] .. ": over", not A.tackled.down(vh.ticks() + x.warp))
    end
  end)
end
