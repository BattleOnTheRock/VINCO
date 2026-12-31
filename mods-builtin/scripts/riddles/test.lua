-- Test of Strange Leonida (docs/mod-tests.md): all files read without a fault, every riddle played from the call to its end in a small world
-- of the test's own, conditions, hints, loads, a mission in the middle, the other character, thirty days. It gives everything away.
local own = T.need("_ENV").vh
local M, engine, S = T.need("M"), T.need("engine"), T.need("S")
local COORDS, WANTED = "ENTITY::GET_ENTITY_COORDS", "PLAYER::GET_PLAYER_WANTED_LEVEL"
local at, here, hour, day, mission, car, stories, calls
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function clear() for _, k in ipairs({"now", "aside", "solved", "marks", "next", "owed"}) do own.store.delete(k) end end
local function world()
  T.till(8000, function() return not T.need("reading") end)
  stories = T.need("stories")
  at, hour, day, mission, car = {}, 23, 100, false, 0
  T.real(COORDS)
  here = {x = 0.0, y = 0.0, z = 0.0}
  T.fake(COORDS, function(e) local a = at[tostring(e)] or here return {x = a.x, y = a.y, z = a.z} end)
  T.fake("ENTITY::GET_ENTITY_SPEED", 0)
  T.fake(WANTED, 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y - 20, z = v.z}, 0 end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(key, where, heading)
    local e = spawn(key, where, heading)
    if e then at[tostring(e)] = {x = where.x, y = where.y, z = where.z} end
    return e
  end)
  T.purse(1000, 1000)
  T.toggle("The next tape comes by phone", false)
  clear() T.need("fetch")() T.set("nextAt", nil)
  T.later(function() engine.stop("test") clear() T.need("fetch")() end)
  T.mark()
end
local begin, tick = T.need("begin"), function() engine.tick(me(), vh.ticks()) end
local function step() return engine.running() and engine.running().step.label end
local function goTo(pl, off)                      -- comes on foot from the south, stands at the place in the end
  for d = 24, 0, -4 do here = {x = pl.x + (off or 0), y = pl.y - d, z = pl.z}; tick() end
end
local GOOD = {["tape-1"] = 23, ["tape-2"] = 21, ["tape-3"] = 12, ["tape-4"] = 12, ["tape-5"] = 12, ["tape-6"] = 22, ["tape-7"] = 12, ["tape-8"] = 12, ["last-tape"] = 4}
local function find(id)                           -- to the end of the first step
  hour = GOOD[id] or 12
  local st = engine.running().step
  goTo(engine.running().places[st.place])
  for _ = 1, 2 * (st.stay or 0) + 2 do if engine.running() and engine.running().step == st then tick() end end
end
local function solve(id, answers)                 -- answers: the steps to go to, one after the other
  if not begin(id) then return false end
  find(id)
  for _, to in ipairs(answers) do
    local r = engine.running()
    if not r then return false end
    for _, w in ipairs(M.open(r.step, r.has)) do if w.go == to then for _, c in ipairs(w.gives or {}) do M.add(r.story, r.has, c) end end end
    engine.go(to)
    tick()
  end
  return engine.running() == nil
end
local ENDS = {["tape-1"] = {"quiet"}, ["tape-2"] = {"left"}, ["tape-3"] = {"good"}, ["tape-4"] = {"kept"}, ["tape-5"] = {"read"}, ["tape-6"] = {"promise"}, ["tape-7"] = {"lid"}, ["tape-8"] = {"hang"}}

T.case("nine riddles: no fault, every way ends, every text in both languages, every place on the map", function()
  world()
  T.ok("nine, no faults", #T.need("names") == 9 and #T.need("faults") == 0, vh.json.encode(T.need("faults")))
  local list = {"template"}
  for _, n in ipairs(T.need("names")) do list[#list + 1] = n end
  for _, id in ipairs(list) do
    local story, bad = M.read(own.read_file(id .. ".txt"))
    T.ok(id .. ": no fault", story ~= nil and #bad == 0, vh.json.encode(bad))
    if story then
      local w, steps = M.walk(story), 0
      for _ in pairs(w.steps) do steps = steps + 1 end
      T.ok(id .. ": every step is reached, and an end from each", steps == #story.order and next(w.stuck) == nil, steps .. " of " .. #story.order)
      for _, lang in ipairs({"de", "es"}) do local _, miss = M.words(own.read_file(id .. "." .. lang .. ".txt"), story); T.ok(id .. ": whole in " .. lang, #miss == 0, vh.json.encode(miss)) end
      T.ok(id .. ": begins with a place to find, with two hints or more", story.order[1].kind == "find" and #(story.order[1].hint or {}) >= (id == "template" and 1 or 2))
    end
  end
  local text = own.read_file("howto.txt")
  T.ok("the guide for writers has no answer in it", not text:find("Kudzu", 1, true) and not text:find("Hovercraft", 1, true) and not text:find("Observatory", 1, true))
end)

T.case("all eight, then the ninth: from the first call to the last decision", function()
  world()
  T.ok("the ninth is closed at first", begin("last-tape") == false and T.told("solve 8 more first"))
  local n = 0
  for i = 1, 8 do
    local id = "tape-" .. i
    local ok = solve(id, ENDS[id])
    T.ok(id .. " is solved", ok and T.need("solved")[id] ~= nil, tostring(step()))
    n = n + (ok and 1 or 0)
    day = day + 1
  end
  T.ok("eight of eight", n == 8 and T.need("count")(false) == 8)
  local words = {}
  for i = 1, 8 do words[i] = stories["tape-" .. i].clues.word.text:match(": (%u+)$") end
  T.ok("the words make a sentence", table.concat(words, " ") == "WHERE THE CUP STAYS EMPTY BEFORE FIRST LIGHT", table.concat(words, " "))
  for lang, sentence in pairs({de = "WO DIE TASSE LEER BLEIBT VOR ERSTEM LICHT", es = "DONDE LA TAZA SIGUE VACÍA ANTES DEL ALBA"}) do
    for i = 1, 8 do words[i] = M.words(own.read_file("tape-" .. i .. "." .. lang .. ".txt"))[stories["tape-" .. i].clues.word.text]:match(": (%S+)$") end
    T.ok("and in " .. lang, table.concat(words, " ") == sentence, table.concat(words, " "))
  end
  T.ok("the ninth opens", begin("last-tape") == true)
  local r = engine.running()
  T.ok("it knows what you did: silence, no sale, the log, Abel, and what follows from it", r.has.quiet and r.has.secret and r.has.log and r.has.abel and r.has.trust)
  find("last-tape")
  T.ok("found", step() == "dora", tostring(step()))
  local open = {} for _, w in ipairs(M.open(engine.running().step, r.has)) do open[w.go] = true end
  T.ok("she trusts you", open.trust == true)
  for _, to in ipairs({"trust", "why", "skipper", "choice"}) do engine.go(to) end
  open = {} for _, w in ipairs(M.open(engine.running().step, r.has)) do open[w.go] = true end
  T.ok("four ways to end it", open.air and open.bring and open.voss and open.rest)
  local before = vh.cash()
  engine.go("air") tick()
  T.ok("the end is told and paid once", engine.running() == nil and vh.cash() > before and T.need("solved")["last-tape"].step == "air", vh.cash() - before)
  before = vh.cash()
  T.ok("it cannot be solved for money again", begin("last-tape") == false and vh.cash() == before)
  local times, v = T.sent("riddle_solved")
  T.ok("the others hear of it", times == 9 and v.id == "last-tape" and v.ending == "air", times)
  T.emit("contacts_ask", {}) T.wait(60)
  local _, c = T.sent("contacts")
  T.ok("Dora has a number now", c ~= nil and c.from == "riddles" and c.list[1].id == "dora" and c.list[1].acts[1].why == nil)
  T.emit("contact_call", {from = "riddles", id = "dora", act = "call"}) T.wait(60)
  T.emit("docs_ask", {}) T.wait(60)
  local _, d = T.sent("docs")
  T.ok("the cards lie in Documents", d ~= nil and d.from == "Strange Leonida" and #d.list == 1 and #d.list[1].items >= 9)
end)

T.case("whoever talks too much finds another ending", function()
  world()
  for i, to in ipairs({"told", "took", "good", "sold", "leave", "card", "tone", "photo"}) do T.ok("tape-" .. i .. " goes the other way", solve("tape-" .. i, {to}), tostring(step())) end
  begin("last-tape") find("last-tape")
  local r, open = engine.running(), {}
  for _, w in ipairs(M.open(r.step, r.has)) do open[w.go] = true end
  T.ok("nothing is known, and it still goes on", not r.has.trust and not open.trust and open.why)
  engine.go("why") engine.go("choice")
  open = {} for _, w in ipairs(M.open(engine.running().step, r.has)) do open[w.go] = true end
  T.ok("without the promise nobody comes down the mountain", not open.bring and open.voss)
  engine.go("voss") tick()
  T.emit("contacts_ask", {}) T.wait(60)
  local _, c = T.sent("contacts")
  T.ok("her number is dead", c.list[1].acts[1].why ~= nil)
end)

T.case("nothing leads there, and the wrong moment is explained", function()
  world()
  local marks = 0
  T.fakeVh("marker_add", function() marks = marks + 1 return 1 end)
  begin("tape-1")
  local pl = engine.running().places.house
  here = {x = pl.x + 3000, y = pl.y, z = pl.z} tick()
  T.ok("no marker, no guide, no line at the top", marks == 0 and T.sent("guide_to") == 0 and T.task("riddle") == nil)
  hour = 12 goTo(pl)
  T.ok("at noon it is not found, and it says so", step() == "riddle" and T.told("not at this hour"))
  hour, car = 23, 77 tick()
  T.ok("nor from a car", step() == "riddle" and T.told("Get out"))
  car = 0 tick()
  T.ok("standing still takes a while", step() == "riddle" and T.task("riddle") ~= nil)
  for _ = 1, 14 do tick() end
  T.ok("then it is found", step() == "ines", tostring(step()))
  local kept = engine.running().kept.house
  T.ok("she will stand where you came from", kept.found and kept.spot ~= nil and S.far(kept.spot, here) >= 6)
  here = {x = kept.spot.x + 12, y = kept.spot.y, z = pl.z}
  T.wait(5000)
  local _, q = next(engine.running().cast)
  T.ok("she is there", q ~= nil)
  T.ok("still no marker", marks == 0 and T.sent("guide_to") == 0)
end)

T.case("hints one by one, then the part of the map, then the place itself", function()
  world()
  begin("tape-7")
  local hint, show = T.need("hint"), T.need("show")
  show() T.ok("the place is not shown before", T.sent("guide_to") == 0 and T.told("take the hints first"))
  hint() hint() hint()
  T.ok("three", #engine.hints() == 3)
  hint() T.ok("then no more", #engine.hints() == 3 and T.told("last hint"))
  show() T.wait(60)
  local n, v = T.sent("guide_to")
  T.ok("now it is shown", n == 1 and v.name == stories["tape-7"].title, n)
  T.need("putAside")("test")
  T.wait(60)
  T.ok("and the way goes with the riddle", T.sent("guide_off") >= 1)
  begin("tape-7")
  T.ok("the hints were kept", #engine.hints() == 3)
end)

T.case("a load, a mission and the other character in the middle", function()
  world()
  begin("tape-1") engine.hint() find("tape-1")
  T.ok("in the talk", step() == "ines", tostring(step()))
  engine.pause("the game was loaded")
  T.emit("save_loaded", {matched = true, older = false}) T.wait(3600)
  T.ok("after a load it stands where it stood", step() == "ines", tostring(step()))
  mission = true T.wait(1100)
  T.ok("a mission: everybody goes", next(engine.running().cast) == nil and engine.running().entered == false)
  T.ok("and nothing new begins", begin("tape-2") == false and T.told("not during a mission"))
  mission = false T.wait(1100)
  T.ok("afterwards it goes on", step() == "ines" and engine.running().entered == true)
  T.fakeVh("model_name", function() return "player_lucia" end)
  T.wait(1200)
  T.ok("Lucia knows what Jason knows", step() == "ines")
  engine.go("quiet") tick()
  T.ok("solved for both", T.need("solved")["tape-1"] ~= nil)
  own.store.delete("solved") T.emit("save_loaded", {matched = true, older = true}) T.wait(200)
  T.ok("an older save takes it back", T.need("solved")["tape-1"] == nil)
end)

T.case("thirty days: a tape a day comes by phone, each once, never in a mission", function()
  world()
  local offered, seen = 0, {}
  T.fakeVh("call", function(o) offered = offered + 1 o.on_answer("yes") return offered end)
  T.fakeVh("note", function(o) if o.text and o.text:find("The last night is open", 1, true) then seen.last = (seen.last or 0) + 1 end return true end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day % 28 + 1 end)
  T.fake("CLOCK::GET_CLOCK_MONTH", function() return day // 28 % 12 end)
  local offer = T.need("offer")
  for d = 1, 30 do
    day, hour = d, 12
    T.need("fetch")()
    local due = T.need("nextAt") == nil or S.minute() >= T.need("nextAt")
    if due and not T.need("now_") then offer() end
    local id = T.need("now_") and T.need("now_").id
    if id and ENDS[id] then find(id) engine.go(ENDS[id][1]) tick() seen[id] = (seen[id] or 0) + 1 end
  end
  T.ok("eight calls", offered == 8, offered)
  for i = 1, 8 do T.ok("tape-" .. i .. " once", seen["tape-" .. i] == 1) end
  T.ok("then the last night is open", (seen.last or 0) >= 1)
end)

T.case("a full wallet: the reward goes into the account", function()
  world()
  T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  T.need("solved")["tape-1"] = {step = "x", day = 1, has = {}}
  local story = stories["tape-2"]
  local label for name, st in pairs(story.steps) do if st.kind == "end" and st.pay then label = name end end
  T.ok("a tape that pays", label ~= nil and begin("tape-2"), tostring(label))
  local _, bank = T.purse()
  engine.go(label) tick() T.wait(100)
  local _, now = T.purse()
  T.ok("paid", now > bank and T.need("solved")["tape-2"] ~= nil, bank .. " -> " .. now)
end)

-- L6-70: neither the wallet nor the account took the reward. The riddle counted as solved, and the money was gone.
T.case("neither the wallet nor the account takes the reward: it waits", function()
  world()
  local cash, bank = own.cash_add, own.bank_add
  T.fakeVh("cash_add", function() return false, "not now" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.need("solved")["tape-1"] = {step = "x", day = 1, has = {}}
  local story = stories["tape-2"]
  local label for name, st in pairs(story.steps) do if st.kind == "end" and st.pay then label = name end end
  T.ok("a tape that pays", label ~= nil and begin("tape-2"), tostring(label))
  local had = T.purse() T.mark()
  engine.go(label) tick() T.wait(100)
  local kept = own.store.get("owed", nil)
  T.ok("solved, nothing paid, and the reward is written down", T.need("solved")["tape-2"] ~= nil and T.purse() == had and type(kept) == "table" and #kept == 1 and kept[1].sum > 0 and T.sent("income") == 0,
    type(kept) == "table" and #kept .. " kept" or "nothing kept")
  mission = true T.wait(6000) T.ok("not in a mission", T.purse() == had, "$" .. T.purse() - had)
  mission = false T.fakeVh("cash_add", cash) T.fakeVh("bank_add", bank) T.wait(6000)
  local n, v = T.sent("income")
  T.ok("then it comes, once", kept and T.purse() == had + kept[1].sum and n == 1 and v.sum == kept[1].sum and #(own.store.get("owed", {})) == 0, "$" .. T.purse() - had .. ", " .. n .. " times told")
  T.wait(6000) T.ok("and not again", kept and T.purse() == had + kept[1].sum, "$" .. T.purse() - had)
end)

T.case("a riddle of the player's own: read, played, paid once and little", function()
  world()
  local read = own.read_file
  local mine = read("template.txt"):gsub("  She is already thinking of a harder one%.\n", "%0  pay: 5000\n  keep: letter\n")
  own.read_file = function(name) if name == "my-riddles.txt" then return "mine\nbroken\n" elseif name == "mine.txt" then return mine elseif name == "broken.txt" then return "story: x\n[a]\nfind moon, 5 m\n  x\n  next: b\n" end return read(name) end
  T.need("readAll")()
  T.later(function() own.read_file = read T.need("readAll")() end)
  stories = T.need("stories")
  T.ok("it is in the list, the broken one is not", stories.mine ~= nil and stories.mine.own and stories.broken == nil)
  local bad = vh.json.encode(T.need("faults"))
  T.ok("and its faults are named", bad:find("8 to 150 m", 1, true) ~= nil and bad:find('no place \\"moon', 1, true) ~= nil, bad)
  local before = vh.cash()
  T.ok("played to the end", solve("mine", {"good"}))
  local got = vh.cash() - before
  T.ok("it pays at most $300", got > 0 and got <= 300, got)
  before = vh.cash()
  T.ok("again for fun, not for money", solve("mine", {"good"}) and vh.cash() == before)
  T.ok("it does not count among the tapes", T.need("count")(false) == 0)
end)
