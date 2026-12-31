-- Test of known.lua (docs/mod-tests.md): what the police learn, how long they keep it, who recognises you, and how a matter goes on when
-- nobody knows who it was. test.lua runs it with its street of people who exist only here.
return function(T, C)
  local rule = C.rule                              -- in the game such a case is left out: "checked without the game"
  local tick
  local function quiet() end
  local W, K, S, book, own, day, minute, luck, mask, held
  local function town()
    C.street()
    W, S, book, own, K = C.W(), T.need("S"), T.need("book"), T.need("_ENV").vh, T.need("aft").known
    if K.tick ~= quiet then tick = K.tick end      -- the seconds are ours: the mod's own one came in between in the game (2026-12-27)
    K.tick = quiet
    T.later(function() K.tick = tick end)
    day, minute, luck, mask, held = 20, 600, 1, false, {}
    T.keep(S)
    S.day, S.hour = function() return day end, function() return minute // 60 end
    S.minute = function() return day * 1440 + minute end
    S.free, S.engaged = function() return true end, function() return C.engaged end
    C.engaged = nil
    C.ask.IS_VEHICLE_STOLEN = function(e) return e.stolen or false end
    T.fakeVh("outfit", function() return {pieces = 4, known = 4, warm = .5, jacket = false, mask = mask, uniform = W.uniform} end)
    T.fakeVh("shown", function(name, tell) if tell ~= nil then held[name] = tell end return true, {x = 0, y = 0, w = .1, h = .1} end)
    T.fake("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", function() return nil end)
    local works = own.store.get("cfg.cameras_work", nil)      -- the game tells of cameras: then luck decides nothing
    own.store.set("cfg.cameras_work", true)
    local env = T.need("_ENV", "=known")
    local real = math
    env.math = setmetatable({random = function(low, high) if high then return luck == 1 and low or high end return luck == 1 and 1 or low end}, {__index = math})
    local kept = own.store.get("known_you", nil)
    T.later(function()
      env.math = real
      if works == nil then own.store.delete("cfg.cameras_work") else own.store.set("cfg.cameras_work", works) end
      if kept == nil then own.store.delete("known_you") else own.store.set("known_you", kept) end
      K.reload()
    end)
    T.toggle("The police remember you", true) T.toggle("Show what they know", true)
    T.set("courtAt", vh.ticks() + 1e8)
    K.wipe() T.set("heat", 0, "=known") T.set("caughtAt", -99999, "=known") T.set("chased", false, "=known") T.set("freeAt", nil, "=known")
    T.mark()
  end
  local function matter(grade, seen, evidence, more)
    local e = {what = "robbing a shop", grade = grade, seen = seen, evidence = evidence, state = "open", day = day, area = "Ocean Beach"}
    for k, v in pairs(more or {}) do e[k] = v end
    return book.add(e)
  end
  local at = 0
  local function second(times, busy) for _ = 1, times or 1 do at = at + 1000 tick(vh.ticks() + at, W.stars, busy or false) end T.wait(20) end
  local function near(metres) local c = C.officer(metres) T.set("cops", {C.as(c)}) return c end
  local function later(hours) minute = minute + hours * 60 day, minute = day + minute // 1440, minute % 1440 end
  local function has() return K.words() end

  rule("what they learn from a deed", function()
    town()
    matter(3, "officer", 70) T.ok("an officer saw you: face and clothes", has() == "face, clothes", has())
    second() T.ok("the widget is told, without a star", held.known_face == true and held.known_clothes == true and held.known_car == false and held.fits_face == true and W.stars == 0)
    K.wipe() mask = true matter(3, "officer", 70) T.ok("masked: the clothes only", has() == "clothes", has())
    K.wipe() W.car = {name = "your car", model = "a car"} matter(3, "witness", 50) T.ok("in your car: the car, and it leads to you", has() == "car" and K.case(book.list[1]).known == true, has())
    K.wipe() W.car.stolen = true matter(3, "witness", 50) T.ok("a stolen one leads nowhere", has() == "car" and K.case(book.list[1]).known == false) W.car = nil
    K.wipe() matter(3, "nobody", 30) T.ok("nobody saw it: nothing", has() == "nothing", has())
    matter(1, "officer", 70) T.ok("a trifle is no matter for them", has() == "nothing")
    mask = false matter(3, "officer", 70, {masked = true}) T.ok("whoever tells of it says that you wore a mask", has() == "clothes", has())
  end)

  rule("it fades, sooner for less", function()
    town()
    local e = matter(2, "officer", 70) T.ok("known", has() == "face, clothes")
    later(13) second() T.ok("the clothes go first", has() == "face", has())
    later(12) second() T.ok("then the face", has() == "nothing", has())
    e.state = "closed" matter(3, "officer", 70, {what = "killing somebody"}) later(24 * 9) second() T.ok("a killing is remembered nine days later", has() == "face", has())
    later(25) second() T.ok("and not after ten", has() == "nothing", has())
    local x = matter(3, "officer", 70) x.state = "closed" second() T.ok("settled: nobody looks for you any more", has() == "nothing", has())
  end)

  rule("a camera", function()
    town()
    matter(3, "camera", 60) T.ok("filmed, and nobody has looked yet", has() == "camera" and K.line("camera"):find("nobody has looked", 1, true), K.line("camera"))
    later(3) T.mark() second() T.ok("then they know you, and it is said", has() == "face, clothes, camera" and T.told("looked at the film"), has())
    K.wipe() mask = true local e = matter(3, "camera", 60) later(3) second() T.ok("masked: still nobody knows who it was", has() == "clothes, camera" and K.case(e).known == false, has())
  end)

  rule("an officer compares", function()
    town()
    near(6) second(20) T.ok("nothing known: nobody looks", W.stars == 0)
    matter(3, "officer", 70) T.mark() second(2) T.ok("first a look", W.stars == 0 and T.told("looks twice at you"), T.notices())
    second(4) T.ok("and time to get out of sight", W.stars == 0, W.stars)
    T.set("cops", {}) second(9) near(6) T.mark() second(3) T.ok("out of sight for a while: it begins with a look again", W.stars == 0 and T.told("looks twice at you"), T.notices())
    second(6) T.ok("then they are after you, two stars for a crime", W.stars == 2, W.stars) W.stars = 0
    T.set("chased", false, "=known") mask = true W.clothes = {7, 8, 9, 10} second(20) T.ok("masked and in other clothes: they pass you by", W.stars == 0, W.stars)
    W.clothes = {1, 2, 3, 10} second(20) T.ok("one other piece is not enough", W.stars == 2, W.stars) W.stars = 0 T.set("chased", false, "=known")
    T.set("cops", {}) second(20) T.ok("nobody there: nothing", W.stars == 0)
    near(6) T.set("uniformOn", true) second(20) T.ok("not in their uniform", W.stars == 0) T.set("uniformOn", false)
    second(20, true) T.ok("not in a mission or a stop", W.stars == 0)
  end)

  rule("after a chase", function()
    town()
    W.stars, mask = 2, true T.mark() second(2) W.stars = 0 second(8) T.ok("masked, and no officer saw you: they only investigate", T.told("nobody knows who you are"), T.notices())
    W.stars, mask = 2, false near(10) second(2) T.ok("seen without a mask", has() == "face, clothes", has())
    T.set("cops", {}) W.stars = 0 T.mark() second(8) T.ok("they know what to look for", T.told("they know what to look for"), T.notices())
    T.emit("gave_up", {level = 1}) T.wait(20) T.ok("they have you: nothing is looked for", has() == "nothing", has())
  end)

  rule("the description of you", function()
    town() T.set("spokenAt", -1e9, "=known") T.set("spoken", nil, "=known") T.set("told", {}, "=known")
    T.ok("nothing known: no description", K.description() == nil)
    W.stars = 2 near(10) T.mark() second(3)
    local n = T.sent and T.notices() T.ok("in a pursuit the radio says what they look for", T.told("Police radio: ") and T.told("without a jacket") and T.told("the face is known"), n)
    T.mark() second(20) T.ok("not again for the same", not T.told("Police radio"), T.notices())
    T.set("cops", {}) T.mark() W.stars = 0 second(8) T.ok("after it you hear it once more", T.told("they know what to look for: ") and T.told("without a jacket"), T.notices())
    T.mark() second(2) T.ok("in the same clothes: no word", not T.told("not in the description"), T.notices())
    local was = W.clothes W.clothes = {71, 72, 73, 74} T.mark() second(2) T.ok("other clothes, but they know your face", T.told("Your face still is"), T.notices())
    T.mark() second(3) T.ok("said once", not T.told("description"), T.notices())
    W.clothes = was second(1) mask, W.clothes = true, {71, 72, 73, 74} T.mark() second(2) T.ok("with a mask nothing fits", T.told("are not in the description") and not T.told("still is"), T.notices())
    W.clothes, mask = was, false K.wipe() second(1) W.car = {name = "your car", model = "a car"} matter(3, "witness", 50) T.ok("the car is in it, too", (K.description() or ""):find("last seen in", 1, true) and K.description():find("nobody saw the face", 1, true), K.description())
    second(1) W.car = {name = "other", model = "another car"} T.mark() second(2) local other = T.told("another car than this one") W.car = nil
    T.ok("in another car", other, T.notices())
    K.wipe() T.mark() second(2) T.ok("they have you, or it is wiped: silence", K.description() == nil and not T.told("description"), T.notices())
  end)

  T.case("describes: your car, its paint and its plate", function()
    town() T.set("spokenAt", -1e9, "=known") T.set("spoken", nil, "=known") T.set("told", {}, "=known")
    local D, look = T.need("D", "=known"), nil
    local of = D.of D.of = function() return look end T.later(function() D.of = of end)
    look = {colour = "blue", shade = "dark blue", look = 5, plate = "plate with oranges", kind = "ordinary car"}
    W.car = {name = "your car", model = "a car"} matter(3, "witness", 50)
    T.ok("model, colour and plate are remembered", (K.description() or ""):find("dark blue, plate with oranges", 1, true) ~= nil, K.description())
    T.ok("this car fits", K.fits().car == true)
    second(1) look = {colour = "red", shade = "red", look = 5, plate = "plate with oranges", kind = "ordinary car"} T.mark() second(2)
    T.ok("new paint: it is another car now, and you hear it", K.fits().car == false and T.told("another car than this one"), T.notices())
    look = {colour = "blue", look = 6} T.ok("another plate, the same paint: another one, too", K.fits().car == false)
    look = {colour = "blue", bare = true} T.ok("and without a plate", K.fits().car == false)
    look = {colour = "blue"} T.ok("a plate nobody can tell says nothing against it", K.fits().car == true)
    look = nil T.ok("nor a car the game says nothing about: the model alone", K.fits().car == true)
    look = {colour = "red", look = 5} matter(3, "witness", 50) T.ok("seen again in the new paint: two cars are known", #T.need("my", "=known").car == 2, #T.need("my", "=known").car)
    W.car = nil K.wipe()
  end)

  rule("lying low makes them forget sooner", function()
    town()
    local e = matter(3, "officer", 70) T.ok("known", has() == "face, clothes" and K.case(e) ~= nil, has())
    T.need("my", "=known").camera = {rank = 2, id = e.id, till = S.minute() + 5000}
    local my = T.need("my", "=known") local face, clothes, film, points = my.face.till, my.clothes[1].till, my.camera.till, K.case(e).points
    T.emit("laid_low", {from = "home", k = "capri", hours = 12}) T.wait(40)
    T.ok("clothes twelve hours less, the face four", clothes - my.clothes[1].till == 720 and face - my.face.till == 240, (clothes - my.clothes[1].till) .. ", " .. (face - my.face.till))
    T.ok("the film and the matter stay", my.camera.till == film and K.case(e) ~= nil and K.case(e).points == points and book.list[1].state == "open")
    T.emit("laid_low", {from = "home", hours = 99}) T.wait(40) T.ok("never more than a day at once", clothes - my.clothes[1].till == 720 + 1440, clothes - my.clothes[1].till)
    later(13) second() T.ok("what ran out is gone", has() == "face, camera", has())
    T.emit("laid_low", "rubbish") T.wait(40) T.ok("rubbish is left out", has() == "face, camera", has())
    T.toggle("The police remember you", false) local before = my.face.till T.emit("laid_low", {from = "home", hours = 12}) T.wait(40) T.ok("switched off: nothing is touched", my.face.till == before)
  end)

  rule("nobody knows who it was", function()
    town()
    mask = true local e = matter(3, "witness", 40, {what = "breaking into a store"})
    local _, v = T.sent("under_investigation") T.ok("no court hears of it", K.holds(e) and v and v.ids[1] == e.id)
    day = day + 1 book.order(function(sum) return sum end, K.holds) T.ok("no penalty order", e.due == 0)
    T.ok("no detective", T.need("aft").detective.matter() == nil)
    T.emit("record_set", {id = e.id, found = 20}) T.wait(20) T.ok("traces count", K.case(e).points == 35, K.case(e).points)
    luck = 1 for _ = 1, 9 do later(24) second() end T.ok("after eight days nobody works on it", e.state == "closed" and T.told("Nobody ever found out"), e.state)
  end)

  rule("something severe takes its time", function()
    town()
    T.toggle("A detective asks about open matters", true)
    local e = matter(3, "officer", 80, {what = "killing somebody"}) local c = K.case(e)
    T.ok("known, and the court waits all the same", c.known and K.holds(e))
    luck = 1 later(7) second() T.ok("nothing happens", c.stage == nil and K.holds(e) and W.stars == 0)
    luck = 60 T.need("_ENV", "=known").math.random = function(low, high) return high and low or 60 end
    later(13) second() T.ok("a detective wants to ask", c.stage == "questions" and T.need("aft").detective.matter() == e, c.stage)
    K.answered(e, 80, {broken = true}) T.ok("the story fell apart", c.asked and T.need("aft").detective.matter() == nil or e.asked == nil)
    later(2) second() T.ok("they prepare an arrest", c.stage == "raid", c.stage)
    T.mark() later(2) second() T.ok("a hint", T.told("grey car"), T.notices())
    C.engaged = "work" later(2) second() T.ok("not in the middle of your shift", W.stars == 0) C.engaged = nil
    second() T.ok("then they come, with two stars", W.stars == 2 and T.told("You are under arrest") and c.raids == 1, W.stars)
    W.stars = 0 T.emit("gave_up", {level = 2}) T.wait(20) T.ok("arrested: now it is up to the court", not K.holds(e) and has() == "nothing")
  end)

  rule("three times, then a warrant", function()
    town()
    T.need("_ENV", "=known").math.random = function(low, high) return high and low or 90 end
    local e = matter(3, "officer", 90, {what = "killing somebody"}) local c = K.case(e)
    for _ = 1, 30 do later(12) second() W.stars = 0 T.set("chased", false, "=known") if c.through then break end end
    T.ok("a warrant", c.raids == 3 and book.book.warrant == true and not K.holds(e), c.raids)
  end)

  rule("a patrol car sees you, too", function()
    town()
    local view, case = 0, 3
    T.fake("_UNNAMED::_0xC6083B9EAAA46238", function() return case end) T.fake("MISC::_0x336FF3B161B9577A", function() return view end)
    W.stars = 2 near(10).blind = true
    second(3) T.ok("no clear line, and the game says nobody sees you: nothing", has() == "nothing", has())
    view = 1 case = -1 second(3) T.ok("no case of the law: its answer does not count", has() == "nothing", has())
    case = 3 second(3) T.ok("the game says an officer sees you: they know you", has() == "face, clothes", has())
    K.wipe() T.set("cops", {}) second(3) T.ok("the game says it, and none of them near: from far away, your clothes", has() == "clothes", has())
    W.car = {name = "your car", model = "a car"} K.wipe() T.set("cops", {}) second(3) T.ok("from far away in your car: the car", has() == "car", has()) W.car = nil
    view = 0 K.wipe() local c = C.officer(12) T.set("cops", {}) T.set("people", {C.as(c)}) second(3) T.ok("somebody without a known name and not of the police: nothing", has() == "nothing", has())
    local group = C.ask.GET_PED_RELATIONSHIP_GROUP_HASH C.ask.GET_PED_RELATIONSHIP_GROUP_HASH = function() return vh.joaat("COP") end
    second(3) T.ok("of the game's group of the police: they know you", has() == "face, clothes", has())
    C.ask.GET_PED_RELATIONSHIP_GROUP_HASH = group T.set("people", {}) view = 1
    K.wipe() near(30).blind = true W.car = {name = "your car", model = "a car"} second(3) T.ok("in your car, 30 m away: the car", has() == "car", has()) W.car = nil W.stars = 0
  end)

  rule("no investigation without an end", function()
    town()
    T.toggle("A detective asks about open matters", true)
    local function luckily(high) T.need("_ENV", "=known").math.random = function(a, z) return z or high end end      -- after town(), it makes its own
    -- the hours go by one after the other; how many days until the police are done with it, for the court or for good
    local function lasts(e, most, each)
      for h = 2, most * 24, 2 do
        later(2) if each then each(h) end at = at + 1000 tick(vh.ticks() + at, 0, false) W.stars = 0 T.set("chased", false, "=known")
        if not K.holds(e) then return h / 24 end
      end
    end
    local kill, rob = {what = "killing somebody"}, {what = "a robbery", violent = true}
    luckily(1)                                     -- nothing happens, every time
    local e = matter(3, "officer", 80, rob) local d = lasts(e, 40) T.ok("a robbery, and nothing ever happens: to the court", d and d <= 6.1 and e.state == "open", tostring(d))
    town() luckily(1) e = matter(3, "officer", 80, kill) d = lasts(e, 40) T.ok("a killing: later, and as surely", d and d > 6 and d <= 14.1 and e.state == "open", tostring(d))
    town() luckily(1) e = matter(3, "officer", 80, kill) d = lasts(e, 40, function() C.engaged = "work" end) C.engaged = nil T.ok("always at work: no arrest, but an end", d and d <= 14.1, tostring(d))
    town() luckily(1) e = matter(3, "officer", 80, kill) K.answered(e, 95, {}) d = lasts(e, 40) T.ok("the detective would not take the money: an end", d and d <= 14.1, tostring(d))
    town() luckily(100) e = matter(3, "nobody", 10, kill) K.case(e).known = false d = lasts(e, 60) T.ok("nobody knows who it was: closed", d and d <= 20.1 and e.state == "closed", tostring(d) .. " " .. tostring(e.state))
    town() luckily(1) e = matter(3, "officer", 80, kill) second() K.case(e).next = S.minute() + 900 * 24 * 60 K.case(e).born = S.minute() + 900 * 24 * 60 K.case(e).since = S.minute() + 900 * 24 * 60
    d = lasts(e, 40) T.ok("the clock was set back by years: an end", d and d <= 14.2, tostring(d))
    town() luckily(1) e = matter(3, "officer", 80, kill) second()
    later(20 * 24) second() T.ok("somebody else was played for three weeks: done at the first look", not K.holds(e))
    for seed = 1, 12 do town() T.need("_ENV", "=known").math.random = math.random e = matter(seed % 2 == 0 and 3 or 2, "officer", 40 + seed * 4, seed % 4 == 0 and kill or seed % 2 == 0 and rob or {what = "stealing a car"}) d = lasts(e, 40) if not d then break end end
    T.ok("twelve matters with real luck: each one ends", d ~= nil)
  end)

  rule("hidden, and switched off", function()
    town()
    T.toggle("Show what they know", false) held = {} matter(3, "officer", 70) T.mark() second()
    T.ok("nothing is shown, and they know it all the same", next(held) == nil and has() == "face, clothes" and K.line("face") == "hidden", K.line("face"))
    local _, v = T.sent("police_knows") T.ok("other mods hear it", v and v.face == true and v.camera == false)
    T.toggle("The police remember you", false) held = {} T.mark() near(5) second(20) T.ok("off: nobody compares, nothing is held back", W.stars == 0 and K.holds(book.list[1]) == false and next(held) == nil)
  end)

  rule("money for the detective", function()
    town()
    T.toggle("A detective asks about open matters", true)
    local D, env = T.need("aft").detective, T.need("_ENV", "=detective")
    local real, dice = env.math, 1
    env.math = setmetatable({random = function(low, high) return high and 0 or low and dice or .5 end}, {__index = math}) T.later(function() env.math = real end)
    T.fakeVh("spawn_ped", function(_, p) W.spawned = C.person("detective", 0) W.spawned.at = {x = p.x, y = p.y, z = p.z} return C.as(W.spawned) end)
    T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end) T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
    T.fakeVh("find_model", function() return 0x1234, "ped" end) T.fakeVh("world_to_screen", function() return nil end)
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return 0 end)
    local talk = vh.talk T.fakeVh("talk", function(o) local c = {} for k, v in pairs(o) do c[k] = v end c.ped = nil return talk(c) end)
    S.room = function() return 3 end
    local function bribe(e, luckNow)
      dice = luckNow T.purse(90000) D.begin(e) T.wait(20)
      if W.spawned then W.spawned.at = {x = W.at.x + 2, y = W.at.y, z = W.at.z} end
      D.tick(vh.ticks(), false) T.wait(20)
      T.answer("bribe") T.wait(20)
    end
    local e = matter(2, "officer", 70, {day = day - 1, what = "stealing a car"}) bribe(e, 1)
    T.ok("it works: the file is gone, and the money", book.find(e.id) == nil and T.purse() == 90000 - S.cost(8000), T.purse())
    e = matter(2, "officer", 70, {day = day - 1, what = "stealing a car"}) bribe(e, 99)
    T.ok("refused: a matter more, more evidence, the money stays", book.find(e.id) == e and e.evidence == 95 and book.list[1].what == "trying to bribe a detective" and T.purse() == 90000, tostring(e.evidence) .. ", " .. T.purse())
    D.reset()
  end)
end
