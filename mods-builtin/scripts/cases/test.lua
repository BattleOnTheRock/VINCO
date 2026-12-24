-- Test of Cases (docs/mod-tests.md): the reader with good and bad files, every way through every story, and each kind of step played in
-- a small world of the test's own: it says where everybody is, so nobody has to walk 150 metres.
local M, engine, S, stories = T.need("M"), T.need("engine"), T.need("S"), nil
local COORDS, SPEED, WANTED = "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_SPEED", "PLAYER::GET_PLAYER_WANTED_LEVEL"
local at, home, made                              -- text of an entity -> its place; the player's; who was made
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y) at[tostring(e)] = {x = home.x + x, y = home.y + y, z = home.z} end
local function world()
  T.till(8000, function() return not T.need("reading") end)
  stories = T.need("stories")
  at, made = {}, {}
  local p = me()
  T.real(COORDS)
  local h = vh.native(COORDS, p, true)
  home = {x = h.x, y = h.y, z = h.z}
  put(p, 0, 0)
  T.fake(COORDS, function(e) local a = at[tostring(e)] or home return {x = a.x, y = a.y, z = a.z} end)      -- a new table each time, as the game does
  T.fake(SPEED, 0)
  T.fake(WANTED, 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", false)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y - 20, z = v.z}, 0 end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(key, where, heading)
    local e = spawn(key, where, heading)
    if e then at[tostring(e)] = {x = where.x, y = where.y, z = where.z}; made[#made + 1] = e end
    return e
  end)
  T.purse(1000, 1000)
  T.toggle("People get in touch", false)
  T.later(function() engine.stop("test"); T.set("now_", nil); T.set("aside", {}); T.set("ended", {}); vh.store.set("case", nil); vh.store.set("aside", {}); vh.store.set("ended", {}) end)
  T.mark()
end
local function places(story)                      -- everything 300 m to the north, 100 m between them
  local out, i = {}, 0
  for name in pairs(story.places) do i = i + 1; out[name] = {x = home.x + i * 100, y = home.y + 300, z = home.z, name = "Place " .. name} end
  return out
end
local function begin(id, label)
  T.set("now_", {id = id})
  put(me(), 0, 0)
  engine.start(id, stories[id], places(stories[id]), label and {step = label, has = {}} or nil)
  T.wait(600)
end
local function step() return engine.running() and engine.running().step.label end
local function spot() local r = engine.running(); local pl = r.places[r.step.place]; return pl.spot or pl end
local function stand(x, y) local s = spot(); at[tostring(me())] = {x = s.x + x, y = s.y + y, z = home.z} end      -- you, so far from the place of this step
local function somebody() local r = engine.running(); local _, q = next(r.cast); return q end

T.case("the six stories: read without a fault, every way ends, every text in both languages", function()
  world()
  T.ok("six stories, no faults", #T.need("names") == 6 and #T.need("faults") == 0, #T.need("names") .. ", " .. vh.json.encode(T.need("faults")))
  local list = {} for _, n in ipairs(T.need("names")) do list[#list + 1] = n end
  list[#list + 1] = "template"
  local ways = 0
  for _, id in ipairs(list) do
    local story, bad = M.read(vh.read_file(id .. ".txt"))
    T.ok(id .. ": no fault", story ~= nil and #bad == 0, vh.json.encode(bad))
    if story then
      local w = M.walk(story)
      local steps, ends = 0, 0
      for _ in pairs(w.steps) do steps = steps + 1 end
      for _ in pairs(w.ends) do ends = ends + 1 end
      ways = ways + w.states
      T.ok(id .. ": every step is reached, and an end from each", steps == #story.order and next(w.stuck) == nil and ends >= 2, steps .. " steps, " .. ends .. " ends")
      for _, lang in ipairs({"de", "es"}) do
        local _, miss = M.words(vh.read_file(id .. "." .. lang .. ".txt"), story)
        T.ok(id .. ": whole in " .. lang, #miss == 0, vh.json.encode(miss))
      end
      T.ok(id .. ": 5 to 20 minutes", story.minutes >= 5 and story.minutes <= 20)
    end
  end
  T.value("situations walked", ways)
  for look, models in pairs(M.LOOKS) do for _, m in ipairs(models) do T.ok("the model of " .. look .. " exists: " .. m, vh.find_model(m) ~= nil) end end
end)

T.case("the check names the line and the fault", function()
  world()
  local good = vh.read_file("template.txt")
  local function with(from, to) local a, b = good:find(from, 1, true); return good:sub(1, a - 1) .. to .. good:sub(b + 1) end
  local function line(text, word) local n = 0; for l in (text .. "\n"):gmatch("(.-)\n") do n = n + 1; if l:find(word, 1, true) then return n end end end
  for _, c in ipairs({
    {"search cafe", "serch cafe", "did you mean", "serch cafe"},
    {"-> search\n  - Who", "-> nowhere\n  - Who", 'no step "nowhere"', "nowhere"},
    {"next: ask", "nxt: ask", "nobody knows the word", "nxt:"},
    {"talk kim at shop", "talk jim at shop", 'nobody is called "jim"', "jim"},
    {"finds: lock", "finds: rope", 'no clue "rope"', "talk"},
    {"{shop}", "{moon}", "is no place", "{moon}"},
    {"pay: 50", "pay: 50000", "from 1 to 5000", "pay:"},
    {"person kim: Kim, woman", "person kim: Kim, dragon", "nobody looks like", "dragon"},
    {"food bar, 200 to 1500", "moon, 200 to 1500", "no kind of place", "moon"},
    {"  - Did you see anybody with a bicycle? -> open\n", "", 'without "if"', "talk kim"},
    {"minutes: 5", "", '"minutes:" is missing', "story:"},
  }) do
    local text = with(c[1], c[2])
    local story, bad = M.read(text)
    local hit
    for _, f in ipairs(bad) do if f.text:find(c[3], 1, true) then hit = f end end
    T.ok("a fault: " .. c[2]:gsub("\n.*", ""), story == nil and hit ~= nil, vh.json.encode(bad))
    if hit and c[4] ~= "talk" and c[4] ~= "story:" then T.ok("in the right line", hit.line == line(text, c[4]), hit.line .. " and not " .. tostring(line(text, c[4]))) end
  end
  local _, bad = M.read("[a]\ntalk x at y\n  Round\n  - and round -> a\n")
  T.ok("nonsense is a list of faults, no error", #bad > 3, #bad)
  local loop = with("[good]", "[round]\ntalk tom at cafe\n  Again.\n  - Once more. -> round\n\n[good]"):gsub("%-> open", "-> round")
  local story, faults = M.read(loop)
  T.ok("a circle without an end is found", story == nil and vh.json.encode(faults):find("no way to an end", 1, true) ~= nil, vh.json.encode(faults))
  for _, t in ipairs({"", "\0\1\2", ("x"):rep(70000), "story: a\n[b]\nend\n"}) do T.ok("rubbish does not break it", (M.read(t)) == nil) end
end)

T.case("every answer of every story through the engine", function()
  world()
  local moves = 0
  for _, id in ipairs(T.need("names")) do
    local story, seen, ends = stories[id], {}, 0
    local list, i = {{story.order[1].label, {}}}, 1
    while list[i] do                               -- each situation the walker knows, now really entered
      local label, has = list[i][1], list[i][2]
      i = i + 1
      local st = story.steps[label]
      if st.kind == "end" then ends = ends + 1
      else
        for k, w in ipairs(M.ways(st, has)) do
          T.set("now_", {id = id})
          local copy = {} for c in pairs(has) do copy[c] = true end
          engine.start(id, story, places(story), {step = label, has = copy})
          local r = engine.running()
          if st.kind == "talk" or st.kind == "choose" then
            local open = M.open(st, r.has)
            for _, c in ipairs(open[k].gives) do M.add(story, r.has, c) end
            engine.go(w.go)
          else engine.done(({"next", "seen", "lost", "failed"})[k] == "next" and (st.next and "next" or "won") or st.seen == w.go and "seen" or st.failed == w.go and "failed" or "lost") end
          moves = moves + 1
          local now = engine.running() and engine.running().step.label or w.go
          if now ~= w.go then T.fail(id .. ": from " .. label .. " to " .. w.go, now) end
          local after, key = {}, {w.go}
          for c in pairs(r.has) do after[c] = true; key[#key + 1] = c end
          table.sort(key)
          key = table.concat(key, "|")
          if not seen[key] then seen[key] = true; list[#list + 1] = {w.go, after} end
        end
      end
    end
    engine.stop("test")
    T.ok(id .. ": walked in the engine", ends >= 2, i - 1 .. " situations, " .. ends .. " of them ends")
  end
  T.value("moves in the engine", moves)
  T.wait(300)
end)

T.case("talking: the prompt, the answers, a clue in the notebook, two that do not fit", function()
  world()
  begin("empty-safe")
  local _, way = T.sent("guide_to")
  T.ok("the marker stands at the bar", way ~= nil and way.name == "Place bar", vh.json.encode(way))
  T.ok("the line at the top says how far", T.task("case") ~= nil and T.task("case"):find("Place bar", 1, true) ~= nil, tostring(T.task("case")))
  T.ok("nobody is made far away", #made == 0)
  stand(0, -30) T.wait(1200)
  T.ok("Marta stands there when you come near", #made == 1 and somebody() ~= nil, #made)
  stand(0, -2) T.wait(600)
  T.shot("case talk")
  T.answer("use") T.wait(200)
  T.ok("she speaks", T.told("Eight thousand") or T.told("Achttausend") or T.told("Ocho mil"), T.notices())
  T.answer("1") T.wait(600)
  T.ok("the first answer leads on", step() == "look", step())
  engine.done("next") T.wait(300)
  T.ok("a clue is in the notebook", engine.running().has.photo == true)
  engine.go("gas") T.wait(100) T.mark() engine.done("next") T.wait(3300)
  T.ok("two clues that do not fit give a new question", engine.running().has.jacket == true and T.told("Two clues do not fit"), T.notices())
  engine.go("face") T.wait(100)
  T.ok("and a new answer", #M.open(engine.running().step, {photo = true, receipt = true, jacket = true, policy = true}) == 2)
  T.emit("docs_ask", {}) T.wait(100)
  local n, d = T.sent("docs")
  T.ok("the notebook lies on the phone", n >= 1 and #d.list == 1 and #d.list[1].items >= 5, vh.json.encode(d))
end)

T.case("searching: three places, one is right; the dog knows which", function()
  world()
  begin("empty-safe", "look")
  stand(0, 0) T.wait(1100)
  local s = engine.running().s
  T.ok("three places", #s.spots == 3 and s.open == 3 and T.panel() ~= nil, s.open)
  s.near = 59 T.wait(2200)
  T.ok("and after a minute it is found in any case", step() == "seen", step())
  T.emit("dog_trail_done", {from = "cases", ok = true}) T.wait(100)
  T.ok("an answer nobody asked for changes nothing", step() == "seen")
end)

T.case("searching with the dog: it goes ahead, or there is none", function()
  world()
  T.set("dogAt", -1e9)
  begin("empty-safe", "look") stand(0, 0) T.wait(1100)
  T.ok("no dog with you: it is not offered", engine.running().s.dogAsk == nil and engine.running().s.open == 3)
  T.emit("with", {from = "pet", kind = "pet", n = 1, names = {"Buddy"}}) T.wait(100)
  engine.go("look") T.wait(1100) T.mark()
  T.answer("use") T.wait(100)                      -- the newest prompt: Let the dog look
  local s = engine.running().s
  local times, v = T.sent("dog_trail")
  local right = s.spots[s.right]
  T.ok("the dog is sent to the right one", times == 1 and v.from == "cases" and v.x == right.x and v.y == right.y, vh.json.encode(v))
  T.emit("dog_trail_done", {from = "somebody", ok = true}) T.wait(100)
  T.ok("the answer to somebody else is not ours", s.open == 3)
  T.wait(2500) T.ok("no answer: the three places stay", s.open == 3 and step() == "look", s.open)
  T.emit("dog_trail_done", {from = "cases", ok = true}) T.wait(700)
  T.ok("the dog is there: one place is left", s.open == 1 and T.told("Look where the dog is") and T.task("case"):find("one place", 1, true) ~= nil, T.task("case"))
  T.answer("use") T.wait(200)
  T.ok("found", step() == "seen" and engine.running().has.photo == true, step())
  engine.go("look") T.wait(1100) T.answer("use") T.emit("dog_trail_done", {from = "cases", ok = false}) T.wait(200)
  T.ok("it has no trail: said, and you look for yourself", engine.running().s.open == 3 and T.told("the dog has no trail here"), T.notices())
end)

T.case("following: good distance, too close, too far", function()
  world()
  local function tail()
    engine.go("tail") T.wait(100)
    stand(0, -30) T.wait(1700)
    return somebody()
  end
  begin("empty-safe", "tail")
  local q = tail()
  T.ok("somebody walks off", q ~= nil and engine.running().s.walking and T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS") >= 1)
  local p = at[tostring(q.ped)]
  for _ = 1, 50 do                                -- you keep 28 m
    if step() ~= "tail" then break end
    p.y = p.y + 5 at[tostring(me())] = {x = p.x, y = p.y - 28, z = p.z} T.wait(500)
  end
  T.ok("at 28 m all the way: it works", engine.running().has.handover == true and step() == "proof", step())
  q = tail()
  engine.running().s.startAt = vh.ticks() - 7000
  at[tostring(me())] = {x = at[tostring(q.ped)].x, y = at[tostring(q.ped)].y - 5, z = home.z}
  local t = vh.ticks()
  T.till(9000, function() return step() ~= "tail" end)
  T.ok("at 5 m you are noticed after a few seconds", step() == "nervous", step())
  T.near("seconds until then", (vh.ticks() - t) / 1000, 2.5, 1.6)
  q = tail()
  at[tostring(me())] = {x = at[tostring(q.ped)].x, y = at[tostring(q.ped)].y - 60, z = home.z}
  t = vh.ticks()
  T.till(15000, function() return step() ~= "tail" end)
  T.ok("at 60 m they are gone after ten seconds", step() == "face", step())
  T.near("seconds until then", (vh.ticks() - t) / 1000, 10.5, 1.5)
  T.toggle("Easier following and driving", true)
  q = tail() engine.running().s.startAt = vh.ticks() - 7000
  at[tostring(me())] = {x = at[tostring(q.ped)].x, y = at[tostring(q.ped)].y - 11, z = home.z} T.wait(6000)
  T.ok("easier: 11 m are all right", step() == "tail", step())
end)

T.case("a photo and a wait", function()
  world()
  begin("empty-safe", "proof")
  stand(0, -20) T.wait(1200)
  T.fakeVh("world_to_screen", function() return nil end)
  T.answer("use") T.wait(200)
  T.ok("not in the picture: no photo", step() == "proof" and T.told("not in the picture"), T.notices())
  T.fakeVh("world_to_screen", function() return 0.5, 0.5 end)
  stand(0, -2) T.wait(600) T.answer("use") T.wait(200)
  T.ok("too close", step() == "proof" and T.told("they would notice"), T.notices())
  stand(0, -20) T.wait(600) T.answer("use") T.wait(700)
  T.ok("taken", step() == "face", step())
  begin("witness", "look")
  stand(0, -10) T.wait(5000)
  local s = engine.running().s
  T.ok("the seconds count", s.waitedFor >= 4, s.waitedFor)
  stand(0, -80) local before = s.waitedFor T.wait(2000)
  T.ok("not while you are away", s.waitedFor == before)
  stand(0, -10) T.till(30000, function() return step() ~= "look" end)
  T.ok("25 s, then it goes on with a clue", step() == "door" and engine.running().has.man == true, step())
end)

T.case("a decision, a load, put aside, and the end pays once", function()
  world()
  begin("two-bills", "choice")
  T.ok("it asks", T.panel() ~= nil and #T.panel().options == 3)
  T.shot("case decision")
  T.emit("player_spawned", {}) T.wait(300)
  T.ok("a load takes the panel away, not the case", engine.running() ~= nil and step() == "choice")
  T.wait(3600)
  T.ok("and asks again", T.panel() ~= nil and step() == "choice")
  T.answer("1") T.wait(700)
  T.ok("negotiate", step() == "boss", step())
  T.press("Put it aside") T.wait(100)
  T.ok("put aside, with the step", engine.running() == nil and T.need("aside")["two-bills"].step == "boss" and vh.store.get("case") == nil)
  T.need("begin")("two-bills") T.wait(900)
  T.ok("it goes on where it stood", step() == "boss", step())
  T.mark()
  local cash = vh.cash()
  engine.go("half") T.wait(700)
  T.ok("the end pays what it says", vh.cash() == cash + 600 and engine.running() == nil, vh.cash() - cash)
  local n, income = T.sent("income")
  T.ok("and tells it once", n == 1 and income.sum == 600 and income.kind == "prize", vh.json.encode(income))
  local n2, deed = T.sent("deed")
  T.ok("the street hears of it", n2 == 1 and deed.what == "case" and deed.points == 1)
  T.wait(3000)
  T.ok("not a dollar more", vh.cash() == cash + 600 and T.need("ended")["two-bills"].step == "half")
  T.emit("record", {open = 1, count = 1, last = {{id = 7, what = "speeding", state = "open"}}}) T.wait(100)
  T.mark()
  begin("second-file", "own") T.wait(300)
  local n3, r = T.sent("record_set")
  T.ok("the second file: the entry goes", n3 == 1 and r.id == 7 and r.state == "closed", vh.json.encode(r))
  T.purse(400, 0)
  begin("second-file", "bought") T.wait(300)
  T.ok("who has less pays less", vh.cash() == 0, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.kind == "law", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

T.case("a fight, and a drive with a passenger", function()
  world()
  local health = {}
  T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return health[tostring(e)] or 200 end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  begin("two-bills", "gang")
  stand(0, -30) T.wait(2200)
  T.ok("two men", #made == 2 and #engine.running().s.men == 2, #made)
  T.ok("they wait until you come", T.called("TASK::TASK_COMBAT_PED") == 0)
  stand(0, -8) T.wait(700)
  T.ok("then they attack", T.called("TASK::TASK_COMBAT_PED") == 2, T.called("TASK::TASK_COMBAT_PED"))
  for _, e in ipairs(made) do health[tostring(e)] = 60 end
  T.wait(1200)
  T.ok("hurt, they run: won", engine.running() == nil and T.need("ended")["two-bills"].step == "won" and T.called("TASK::TASK_FLEE_PED") == 2)
  made = {}
  begin("witness", "quiet")
  T.wait(1200)
  local q = somebody()
  T.ok("June stands behind you", q ~= nil)
  local car, inside = me(), false                 -- some entity stands in for the car
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) if e == me() or inside then return car end return nil end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  T.wait(700)
  T.ok("she gets in when you stop", T.called("TASK::TASK_ENTER_VEHICLE") == 1)
  inside = true T.wait(700)
  T.ok("off you go", engine.running().s.riding == true)
  T.fake("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", false)
  T.fake(SPEED, 40)
  T.till(30000, function() return step() ~= "quiet" end) T.wait(700)
  T.ok("too fast for too long: she gets out", engine.running() == nil and T.need("ended").witness.step == "late", vh.json.encode(T.need("ended")))
  inside = false T.fake(SPEED, 0) T.set("ended", {})
  begin("witness", "quiet") T.wait(1700) inside = true T.wait(700)
  stand(0, -20) at[tostring(engine.running().cast.june.ped)] = at[tostring(me())] T.wait(1300)
  T.ok("calmly to the court: safe", engine.running() == nil and T.need("ended").witness.step == "safe", vh.json.encode(T.need("ended")))
end)

T.case("if nobody can be made the story still goes on", function()
  world()
  T.fakeVh("spawn_ped", function() return nil end)
  begin("empty-safe")
  stand(0, -10) T.wait(1100)
  local s = engine.running().s
  T.ok("the first try has failed", s.fails == 1 and not s.alone, s.fails)
  s.fails, s.tryAt = 2, nil T.wait(1200)
  T.ok("three tries, then the phone", engine.running().s.alone == true and T.panel() ~= nil)
  T.answer("use") T.wait(200) T.answer("3") T.wait(700)
  T.ok("and it ends", engine.running() == nil and T.need("ended")["empty-safe"].step == "leave", vh.json.encode(T.need("ended")))
  begin("empty-safe", "tail") stand(0, -10) engine.running().s.fails = 2 T.wait(1700)
  T.ok("nobody to follow counts as followed", step() ~= "tail", step())
end)

T.case("somebody gets in touch, at most when it suits", function()
  world()
  T.toggle("People get in touch", true)
  T.set("nextAt", 0)
  T.fake(WANTED, 2)
  T.need("S") T.wait(5200)
  T.ok("not while you are wanted", T.panel() == nil)
  T.fake(WANTED, 0)
  T.till(11000, function() return T.panel() ~= nil end)
  local n = T.sent("uninvited")
  T.ok("one call, and the others hear of it", T.panel() ~= nil and n == 1)
  T.shot("case call")
  T.answer("no") T.wait(5200)
  T.ok("not now: tomorrow again", T.panel() == nil and engine.running() == nil and T.need("nextAt") > S.minute() + 1300)
  T.emit("case_open", {id = "x", title = "From the taxi"}) T.wait(200)
  T.ok("somebody with a story brings it forward", T.need("nextAt") <= S.minute())
  T.set("starting", false)
  T.need("offer")() T.answer("yes")
  T.till(3000, function() return engine.running() ~= nil end)
  T.ok("yes: the first story begins, at real places", engine.running() ~= nil and T.need("now_").id == "lost-dog", vh.json.encode(T.need("now_")))
  local list = {}
  for _, p in pairs(engine.running().places) do list[#list + 1] = p end
  local least = 1e9
  for i, a in ipairs(list) do for k, b in ipairs(list) do if i ~= k then least = math.min(least, S.far(a, b)) end end end
  T.ok("the places are apart from each other", #list == 4 and least >= 120, math.floor(least))
  T.fakeVh("mission", function() return true end) T.wait(700)
  T.ok("a mission: it steps back", engine.running() ~= nil and engine.running().entered == false)
  T.fakeVh("mission", function() return false end) T.wait(700)
  T.ok("and goes on afterwards", engine.running().entered == true)
end)

T.case("two people in a car: they come, they are with you, they lose you", function()
  world()
  local P, u, over, came = T.need("P"), nil, nil, 0
  local using = {}
  T.fakeVh("spawn_vehicle", function() return me() end)      -- the car is made of nothing: only what they do counts here
  T.fakeVh("release", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  vh.after(0, function() u = P.send{model = M.LOOKS.crook, arrived = function() came = came + 1 end, over = function(how) over = how end} end)
  T.wait(800)
  T.ok("two people, 90 m or more away", u ~= nil and #u.people == 2 and P.far() >= 80, P.far())
  T.wait(700)
  T.ok("they drive to you", T.called("TASK::TASK_VEHICLE_DRIVE_TO_COORD") >= 1)
  for _, q in ipairs(u.people) do put(q.ped, 6, 0) end
  T.wait(700) for _, q in ipairs(u.people) do put(q.ped, 3, 0); using[tostring(q.ped)] = nil end
  T.wait(3200)
  T.ok("they get out and are with you, once", came == 1 and u.state == "here", came .. " " .. u.state)
  P.fight(u) T.wait(200)
  T.ok("they can fight", T.called("TASK::TASK_COMBAT_PED") == 2)
  for _, q in ipairs(u.people) do put(q.ped, 115, 0) end
  T.till(16000, function() return over ~= nil end)
  T.ok("115 m away for a while: lost", over == "lost" and P.running() == nil, tostring(over))
end)

T.case("the driver of a far car stays: 180 m away and out of sight", function()
  world()
  local P, using = T.need("P"), {}
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fakeVh("spawn_vehicle", function() return me() end) T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  T.fakeVh("road_near", function() return {x = home.x, y = home.y - 180, z = home.z}, 0 end)      -- the only road there is
  local u vh.after(0, function() u = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.wait(900)
  T.ok("two people, 180 m away", u ~= nil and #u.people == 2 and P.far() > 170, P.far())
  if not u then return end
  T.wait(10000)
  T.ok("ten seconds later the driver is still there", P.running() == u and not u.people[1].over and S.alive(u.people[1].ped) and P.far() > 170, P.far())
  T.ok("and both count among the three", S.room() == 1, S.room())
  P.stop() T.ok("nobody is left", S.room() == 3, S.room())
end)

T.case("two people in a car: a road in two halves", function()
  world()
  local P = T.need("P")
  local made, cars, using, screen = {}, 0, {}, false
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return screen end)
  T.fakeVh("spawn_vehicle", function(_, p, h) cars = cars + 1 made[cars] = {x = p.x - home.x, y = p.y - home.y, h = h} return me() end)
  T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  -- two lanes 20 m apart with grass between them: the right one leads north, the left one south. You stand on the right one.
  T.fakeVh("road_near", function(v) local right = v.x >= home.x return {x = home.x + (right and 2 or -18), y = v.y, z = v.z}, right and 0 or 180 end)
  local u, over, again
  vh.after(0, function() u = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00", over = function(how) over = how end, again = function(x) again = x end} end)
  T.wait(900)
  T.ok("the first one begins south of you, on your half", u ~= nil and made[1] and made[1].x == 2 and made[1].y < -60 and math.abs(made[1].h) < 0.01, vh.json.encode(made[1]))
  if not u then return end
  T.wait(2500) T.ok("120 m away and out of sight: they are not taken away", P.running() == u and S.room() == 1, S.room())
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.wait(1800)
  T.ok("they did not get here: once more, on the other half", again ~= nil and cars == 2 and made[2].x == -18 and over == nil, vh.json.encode(made[2]))
  u = P.running()
  if not u then return T.fail("nobody the second time") end
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.wait(1800)
  T.ok("and then never mind: told once, nobody left", over == "gone" and P.running() == nil and cars == 2 and S.room() == 3, tostring(over) .. " " .. S.room())
  T.fakeVh("world_to_screen", function() return 0.5, 0.5 end)
  local no, why = nil, nil vh.after(0, function() no, why = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.wait(300)
  T.ok("nobody appears before your eyes", no == nil and why == "in view" and cars == 2, tostring(why))
end)
