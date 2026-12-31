-- Test of crew.lua (docs/mod-tests.md): orders to your backup, and who an officer belongs to. test.lua runs it.
return function(T, C)
  local U, H, K, W, did
  local function town()
    C.town(1) U, H, W = C.U(), T.need("H"), C.W() K = H.crew did = {}
    T.toggle("Orders to your backup", true) T.toggle("Search whoever you arrest", false) T.toggle("A report after an arrest", false) T.set("onDuty", true)
    for _, t in ipairs({"TASK_GO_TO_ENTITY", "TASK_STAND_STILL", "TASK_GO_TO_COORD_ANY_MEANS", "TASK_TURN_PED_TO_FACE_ENTITY", "TASK_ARREST_PED"}) do T.fake("TASK::" .. t, function(p) did[#did + 1] = {C.id(p), t} end) end
    T.later(function() K.over("the test is over") T.set("onDuty", false) end)
  end
  local function last(p) for i = #did, 1, -1 do if did[i][1] == C.id(p) then return did[i][2] end end return nil end
  local function tick(times) for _ = 1, times or 1 do K.tick(vh.ticks()) end T.wait(20) end
  local function call() did = {}                           -- a suspect who runs, and two officers beside you
    K.over("the next one") T.need("arrest").stop() if C.call() then T.need("close")() end
    C.sit(C.me(), nil) C.put(C.me(), 0, 0) T.mark() T.press("Call me now") T.press("Send backup (two officers)")
    local list = H.officers() local a, b = list[1], list[2]
    C.put(a, 1, 0) C.put(b, 4, 0) return a, b, C.call().suspect
  end
  local function cuffed()
    local a, b, s = call() C.arrest() local p = C.at(s) C.put(C.me(), p.x + 3, p.y) C.put(a, p.x + 5, p.y) C.put(b, p.x + 7, p.y) tick()
    return a, b, s
  end

  C.outside("patrol: your word to the backup", function()
    town()
    local a, b, s = call() T.ok("they belong to the call", K.owner(a) == "call" and K.owner(b) == "call" and K.owner(s) == nil, tostring(K.owner(a)))
    tick() C.use("Tell them something") local p = T.panel() T.ok("four things, and nobody to watch yet", p and #p.options == 4 and p.options[3].why == "Nobody is in cuffs", p and p.text)
    C.say("stay") T.ok("both hear it, and nobody else has them now", K.owner(a) == "you" and K.owner(b) == "you" and #H.officers() == 0 and last(a) == "TASK_STAND_STILL" and T.told("they stay here"), T.notices())
    C.put(a, 9, 0) K.give(a, "come") T.ok("come along", last(a) == "TASK_GO_TO_ENTITY" and K.owner(a) == "you") C.put(a, 3, 0) local x = T.get("mine", "=crew")[1] x.taskAt = 0 tick() T.ok("near enough: they stand", last(a) == "TASK_STAND_STILL", tostring(last(a)))
    C.call().kind = {text = "an armed robbery suspect", armed = "weapon_pistol", pay = 800} tick() T.ok("danger goes first", last(a) == "TASK_ARREST_PED") C.call().kind = {text = "a car thief on foot", pay = 400} tick() T.ok("then your word again", last(a) ~= "TASK_ARREST_PED", tostring(last(a)))
    local car = C.car() C.sit(C.me(), car) C.put(a, 40, 0) C.put(b, 5, 0) tick() T.ok("you drive off: whoever is behind goes back", K.owner(a) == nil and C.given(a), tostring(K.owner(a)))
    C.sit(C.me(), nil) T.need("close")() for _, m in ipairs(T.get("mine", "=crew")) do m.since = vh.ticks() - 9000 end tick() T.ok("the call is over: so is the order", K.owner(b) == nil and C.given(b) and #T.get("mine", "=crew") == 0)
    a, b = call() tick() C.use("Tell them something") C.say("go") T.ok("thank you, go", C.given(a) and C.given(b) and #H.officers() == 0 and T.told("They go back to work"), T.notices())
  end)

  C.outside("patrol: somebody watches whoever is in cuffs", function()
    town()
    local a, b, s = cuffed() T.ok("with the cuffs they go to the arrest", K.owner(a) == "cuffs" and K.owner(b) == "cuffs", tostring(K.owner(a)))
    C.put(C.me(), C.at(s).x, C.at(s).y + 1) C.put(a, C.at(s).x + 1, C.at(s).y + 1) tick() T.ok("beside the one in cuffs their key goes first", T.get("key", "=crew") == nil) C.put(C.me(), C.at(s).x + 5, C.at(s).y) C.put(a, C.at(s).x + 5, C.at(s).y + 1) tick() C.use("Tell them something") C.say("guard")
    T.ok("watch them", K.guarded(s) and last(a) == "TASK_GO_TO_ENTITY" and T.told("they watch them"), T.notices()) T.ok("the arrest goes on without them", T.need("arrest").has(s) and not T.need("arrest").has(a))
    local r = T.need("list", "=arrest")[1] r.state = "near" tick(2) T.ok("the car comes: out of the way", last(a) == "TASK_GO_TO_COORD_ANY_MEANS", tostring(last(a)))
    T.need("arrest").stop() tick(2) T.ok("nobody to watch any more: they go, once", K.owner(a) == nil and C.given(a) and C.given(b))
    a, b, s = cuffed() C.put(C.me(), C.at(s).x + 40, C.at(s).y) tick() T.ok("you simply go: one of them sees to it", K.guarded(s) and T.told("your backup watches them"), T.notices())
    a, b, s = cuffed() T.get("held", "=crew").since = vh.ticks() - 26000 tick(2) T.ok("two are one too many, and the last one stays", C.given(b) and not C.given(a) and K.owner(a) == "cuffs", tostring(K.owner(a)))
  end)

  C.outside("patrol: every end of an order", function()
    town()
    for _, e in ipairs({{"a load", function() T.emit("player_spawned", {}) end}, {"a mission", function() W.mission = true tick() W.mission = nil end}, {"a cell", function() T.emit("custody", {on = true}) end}, {"switched off", function() T.toggle("Orders to your backup", false) tick() T.toggle("Orders to your backup", true) end}}) do
      T.set("onDuty", true) local a, b = call() K.give(a, "come") e[2]() T.wait(60)
      T.ok(e[1] .. ": both are given back, and no key stays", #T.get("mine", "=crew") == 0 and C.given(a) and C.given(b) and T.get("key", "=crew") == nil)
    end
    T.set("onDuty", true) local a, b = call() K.give(a, "come") C.dead(a) tick() T.ok("one dies: the other goes on", K.owner(a) == nil and K.owner(b) == "you")
  end)
end
