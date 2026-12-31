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
  local go = engine.go                            -- a jump of the test: the question that stands there goes with it, as it does in play
  engine.go = function(label) local r = engine.running() if r and r.s.asking then local a = r.s.asking if type(a) == "table" then a.over = true a = a.id end vh.note_close(a) end return go(label) end
  T.later(function() engine.go = go end)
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

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("the stories: read without a fault, every way ends, every text in both languages", function()
  world()
  T.ok("ten stories, no faults", #T.need("names") == 10 and #T.need("faults") == 0, #T.need("names") .. ", " .. vh.json.encode(T.need("faults")))
  local list = {} for _, n in ipairs(T.need("names")) do list[#list + 1] = n end
  for _, n in ipairs({"template", "street-case", "street-self"}) do list[#list + 1] = n end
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
      T.ok(id .. ": every step is reached, and an end from each", steps == #story.order and next(w.stuck) == nil and ends >= 2 and not w.much, steps .. " steps, " .. ends .. " ends")
      if #story.lays == 0 and #story.suspects == 0 then      -- a file without the new words: the walker of 0.4.0 says the same
        local old, same = M.walk0(story), true
        for k in pairs(w.steps) do same = same and old.steps[k] end
        for k in pairs(old.steps) do same = same and w.steps[k] end
        T.ok(id .. ": both walkers agree", same and old.states == w.states and next(old.stuck) == nil, old.states .. " and " .. w.states)
      end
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

panelCase("the check names the line and the fault", function()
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

panelCase("every answer of every story through the engine", function()
  world()
  local moves, seed = 0, 12
  local function throw(n) seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF return seed // 65536 % n + 1 end      -- the same walks every time
  local list = {"street-case", "street-self"}
  for _, id in ipairs(T.need("names")) do list[#list + 1] = id end
  for _, id in ipairs(list) do
    local story, used, steps, ends, wrong = stories[id], {}, {}, {}, 0
    local want, had, walks, bars = #story.order, 0, 0, {}
    for _, st in ipairs(story.order) do for _, l in ipairs({st.answers, st.paths or {}}) do for _, a in ipairs(l) do for _, k in ipairs(a.no or {}) do bars[k] = true end end end end
    while walks < 400 and had < want do            -- from the start to an end, each time the way that was taken least
      walks = walks + 1
      local has = {}
      for _, k in ipairs(story.known) do if throw(2) == 1 then M.add(story, has, k) end end
      T.set("now_", {id = id})
      engine.start(id, story, places(story), {has = has})
      for _ = 1, 90 do
        local r = engine.running()
        if not r then break end
        local st = r.step
        if not steps[st.label] then steps[st.label] = true; had = had + 1 end
        if st.kind == "end" then ends[st.label] = true break end
        for _, o in ipairs(story.lays) do if r.has[o.a] and r.has[o.b] and not r.has[o.id] and throw(3) > 1 then M.add(story, r.has, o.id) end end      -- what can be laid is laid, mostly
        local ways, best, n = M.ways(st, r.has), nil, nil
        for k, w in ipairs(ways) do
          local key = st.label .. "|" .. w.go .. "|" .. table.concat(w.gives or {}, "+")
          local c = (used[key] or 0) * 10 + throw(9)
          if #ways > 1 and story.steps[w.go].kind == "end" and steps[w.go] and throw(30) > 1 then c = c + 1e6 end      -- not home yet: the later steps want to be seen as well
          if not steps[w.go] then c = c - 1000 end
          if walks % 2 == 0 then for _, l in ipairs({w, #story.steps[w.go].answers == 1 and story.steps[w.go].answers[1] or {}}) do for _, g in ipairs(l.gives or {}) do if bars[g] then c = c + 1e5 end end end end      -- every second walk keeps clear of what closes a way
          if not best or c < n then best, n = {w = w, key = key, k = k}, c end
        end
        used[best.key] = (used[best.key] or 0) + 1
        local w = best.w
        for _, c in ipairs(w.gives or {}) do if not r.has[c] then M.add(story, r.has, c) end end
        if st.kind == "talk" or st.kind == "choose" or st.routes then engine.go(w.go)
        else engine.done((st.next or st.won) == w.go and (st.next and "next" or "won") or st.seen == w.go and "seen" or st.failed == w.go and "failed" or st.dead == w.go and "dead" or "lost") end
        moves = moves + 1
        local now = engine.running() and engine.running().step.label
        if now ~= w.go then wrong = wrong + 1; T.fail(id .. ": from " .. st.label .. " to " .. w.go, now) break end
      end
      engine.stop("test")
      if walks % 6 == 0 then T.wait(0) end
    end
    local e = 0
    for _ in pairs(ends) do e = e + 1 end
    T.ok(id .. ": every step was really stood on in the engine", had == want and e >= 2 and wrong == 0, had .. " of " .. want .. " steps, " .. e .. " ends, " .. walks .. " walks" .. (function() for _, x in ipairs(story.order) do if not steps[x.label] then return ", never " .. x.label end end return "" end)())
  end
  T.value("moves in the engine", moves)
  T.wait(300)
end)

panelCase("talking: the prompt, the answers, a clue in the notebook, two that do not fit", function()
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

panelCase("searching: three places, one is right; the dog knows which", function()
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

panelCase("searching with the dog: it goes ahead, or there is none", function()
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

panelCase("following: good distance, too close, too far", function()
  world()
  local function tail()
    engine.go("tail") T.wait(100)
    stand(0, -30) T.wait(1700)
    return somebody()
  end
  begin("empty-safe", "tail")
  local q = tail()
  T.ok("somebody walks off", q ~= nil and engine.running().s.walking and T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS") >= 1)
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

panelCase("a photo and a wait", function()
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
  s.waitedFor = math.max(s.waitedFor, 15) stand(0, -10) T.till(30000, function() return step() ~= "look" end)      -- ten of the 25 seconds are enough to see that they count
  T.ok("25 s, then it goes on with a clue", step() == "door" and engine.running().has.man == true, step())
end)

local function item(page, text) for _, i in ipairs(page) do if i.text == text then return i end end return {} end
windowCase("the case file, and a decision as a window", function()
  world() T.press("The case file") local page, words = T.screen("file", "") local open = T.screen()
  T.ok("no case: the stories to choose from", open ~= nil and page.groups == nil and #page == 10 and page[1].on ~= nil, words) T.screen_close("closed")
  begin("two-bills", "choice") page, words = T.screen(T.screen(), "") T.shot("case decision window")
  T.ok("the decision: three ways and time to think", page ~= nil and item(page, "Let me think").on ~= nil and #page >= 4, words)
  T.emit("player_spawned", {}) T.wait(100) T.ok("a load takes the window away", T.screen() == nil and T.panel() == nil)
  begin("sunken-boat", "hub") local run = engine.running() for _, c in ipairs({"gwen_says", "gwen_bill"}) do run.has[c] = true end
  T.press("The case file") page, words = T.screen("file", "case") T.ok("the case: what it is about and what to do", #page.groups == 4 and item(page, "Show me the way").on ~= nil and item(page, "Put it aside").on ~= nil, words)
  page, words = T.screen("file", "clues") T.ok("two clues to choose", page[1].on ~= nil and page[2].on ~= nil, words)
  T.mark() page[1].on() page = T.screen("file", "clues") T.shot("case clues window") T.ok("the first is chosen", page[1].right == "chosen") page[2].on() page, words = T.screen("file", "clues")
  T.ok("one of them is a lie, and it stands beside", run.has.gwen_lied == true and T.told("One of them is a lie") and item(page, "What follows from it").kind == "section", words)
  page, words = T.screen("file", "people") T.ok("who it could have been", words:find("Gwen Archer; the story is a lie", 1, true) ~= nil, words) T.shot("case people window")
  T.screen_close("closed") T.need("board").reset() T.set("resumeAt", 0)
end)
panelCase("a decision, a load, put aside, and the end pays once", function()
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
  do local bank, ended = vh.bank(), T.need("ended") local was = ended["two-bills"] ended["two-bills"] = nil T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.need("begin")("two-bills") T.wait(700) engine.go("half") T.wait(700) T.ok("a full wallet: into the account", vh.bank() == bank + 600, vh.bank() - bank) ended["two-bills"] = was end
end)

panelCase("the fee, when neither the wallet nor the account takes it: owed, said, and paid later", function()
  world()
  local busy, add, booked = true, vh.bank_add, 0
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  T.fakeVh("bank_add", function(sum) if busy then return false, "Bank: the last booking is still being processed" end booked = booked + sum return add(sum) end)
  begin("two-bills", "boss") T.mark() engine.go("half") T.wait(700)
  T.ok("the case ends all the same", engine.running() == nil and T.need("ended")["two-bills"].step == "half")
  T.ok("not paid: it says why", T.sent("income") == 0 and T.told("could not be paid yet") and T.told("still being processed"), T.notices())
  T.later(function() T.set("owed", {}) vh.store.set("owed", {}) end)
  local pay = T.need("payOwed")
  T.ok("and the fee is kept", #T.need("owed") == 1 and T.need("owed")[1].sum == 600 and #vh.store.get("owed") == 1, vh.json.encode(T.need("owed")))
  T.mark() pay() pay() T.ok("still refused: kept", #T.need("owed") == 1 and T.sent("income") == 0, T.notices())
  busy = false pay() local n, income = T.sent("income")
  T.ok("the account is free: paid once, told as income", #T.need("owed") == 0 and #vh.store.get("owed") == 0 and booked == 600 and n == 1 and income.sum == 600 and income.kind == "prize" and T.told("your fee of $600 is paid"), booked .. " " .. T.notices())
  pay() pay() T.ok("and not a dollar more", booked == 600 and T.sent("income") == 1, booked)
  T.set("owed", {{sum = "x"}, {sum = 99999}, 7}) pay() pay() pay() T.ok("nonsense in the store is thrown away, not paid", #T.need("owed") == 0 and booked == 600, booked)
end)

panelCase("a fight, and a drive with a passenger", function()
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
  -- You die in the fight. What comes next says whether it is lost: the hospital, or another save.
  local function after(why, saved)
    made, health = {}, {} T.set("resumeAt", 0) T.need("ended")["two-bills"] = nil begin("two-bills", "gang")
    if not engine.running() then return "not running" end
    T.set("resumeAt", math.huge) T.emit("player_died", {}) T.wait(60) T.emit("player_spawned", {why = why}) T.wait(60)
    if saved then T.emit("save_loaded", {matched = true}) T.wait(60) end
    T.set("resumeAt", 0) T.wait(600)
    local r = engine.running() local was = r and r.step.label if r then engine.stop("the test", true) end
    return was or "over"
  end
  for _, w in ipairs({{"death", false, false}, {nil, false, false}, {"load", false, true}, {nil, true, true}}) do
    local why, saved, on = w[1], w[2], w[3]
    local got = after(why, saved)
    T.ok("you died, " .. (why and "why = " .. why or saved and "no why, but a save was loaded" or "no why") .. (on and ": the fight begins again" or ": lost, the story goes on without it"), (got == "gang") == on and got ~= "not running", got)
  end
  T.need("ended")["two-bills"] = nil T.set("resumeAt", 0)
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

panelCase("if nobody can be made the story still goes on", function()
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

panelCase("somebody gets in touch, at most when it suits", function()
  world()
  T.toggle("People get in touch", true)
  local S, h = T.need("S"), 3 local real = S.hour S.hour = function() return h end T.later(function() S.hour = real end)
  local function long_ago() for _, k in ipairs({"calledAt", "restAt", "sceneAt"}) do T.set(k, -1e9, "=stage") end end long_ago()      -- as if nobody had come for long, and no trouble
  T.set("nextAt", 0) T.set("round", 9) T.wait(700) T.ok("not at three in the night", T.panel() == nil) h = 10
  T.fake(WANTED, 2)
  T.set("round", 9) T.wait(700)
  T.ok("not while you are wanted", T.panel() == nil)
  T.fake(WANTED, 0)
  T.set("round", 9) T.till(3000, function() return T.panel() ~= nil end)
  local n = T.sent("uninvited")
  T.ok("one call, and the others hear of it", T.panel() ~= nil and n == 1)
  T.shot("case call")
  T.answer("no") T.set("round", 9) T.wait(700)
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

panelCase("two people in a car: they come, they are with you, they lose you", function()
  world()
  local P, u, over, came = T.need("P"), nil, nil, 0
  local using = {}
  T.fakeVh("spawn_vehicle", function() return me() end)      -- the car is made of nothing: only what they do counts here
  T.fakeVh("release", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  vh.after(0, function() u = P.send{model = M.LOOKS.crook, arrived = function() came = came + 1 end, over = function(how) over = how end} end)
  T.till(6000, function() return u ~= nil and #u.people == 2 end)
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

panelCase("the driver of a far car stays: 180 m away and out of sight", function()
  world()
  local P, using = T.need("P"), {}
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fakeVh("spawn_vehicle", function() return me() end) T.fakeVh("release", function() return true end) T.fakeVh("delete", function() return true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) return using[tostring(e)] end)
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) using[tostring(p)] = c end)
  T.fakeVh("road_near", function() return {x = home.x, y = home.y - 180, z = home.z}, 0 end)      -- the only road there is
  local u vh.after(0, function() u = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.till(6000, function() return u ~= nil and #u.people == 2 end)
  T.ok("two people, 180 m away", u ~= nil and #u.people == 2 and P.far() > 170, P.far())
  if not u then return end
  T.wait(10000)
  T.ok("ten seconds later the driver is still there", P.running() == u and not u.people[1].over and S.alive(u.people[1].ped) and P.far() > 170, P.far())
  T.ok("and both count among the three", S.room() == 1, S.room())
  P.stop() T.ok("nobody is left", S.room() == 3, S.room())
end)

panelCase("two people in a car: a road in two halves", function()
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
  T.till(6000, function() return u ~= nil and #u.people == 2 end)
  T.ok("the first one begins south of you, on your half", u ~= nil and made[1] and made[1].x == 2 and made[1].y < -60 and math.abs(made[1].h) < 0.01, vh.json.encode(made[1]))
  if not u then return end
  T.wait(2500) T.ok("120 m away and out of sight: they are not taken away", P.running() == u and S.room() == 1, S.room())
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.till(8000, function() return again ~= nil and cars == 2 and #(P.running() or {people = {}}).people == 2 end)
  T.ok("they did not get here: once more, on the other half", again ~= nil and cars == 2 and made[2].x == -18 and over == nil, vh.json.encode(made[2]))
  u = P.running()
  if not u then return T.fail("nobody the second time") end
  u.since, u.slowSince = vh.ticks() - 41000, vh.ticks() - 41000 T.till(8000, function() return over ~= nil and P.running() == nil end)
  T.ok("and then never mind: told once, nobody left", over == "gone" and P.running() == nil and cars == 2 and S.room() == 3, tostring(over) .. " " .. S.room())
  T.fakeVh("world_to_screen", function() return 0.5, 0.5 end)
  local no, why = nil, nil vh.after(0, function() no, why = P.send{model = "a_m_x_aa_criminalcity_casual_mixed_mid_00"} end) T.wait(300)
  T.ok("nobody appears before your eyes", no == nil and why == "in view" and cars == 2, tostring(why))
end)

panelCase("a place to find alone, hints, and a mark that a later case knows", function()
  world()
  local text = [[
story: The hut
about: A hut.
author: a
minutes: 5
after: 1
call: kim, Find it.
person kim: Kim, woman
place hut: map Somewhere quiet
place far: at 10 20 3, The far end
clue nail: A nail.
known debt: She owes you something.
[a]
find hut, 40 m, stay 1 s
  It has no windows.
  hint: It is small.
  hours: 22 to 4
  only: foot
  finds: nail
  next: b
[b]
choose
  And now?
  - Go home -> c
  - Remind her -> d, if debt
[c]
end
  Home.
[d]
end
  Done.
  keep: paid
]]
  local named = M.NAMED
  T.later(function() M.NAMED = named end)
  M.NAMED = {["Somewhere quiet"] = {x = home.x + 500.0, y = home.y, z = home.z, name = "Somewhere quiet"}}
  local story, bad = M.read(text)
  T.ok("read without a fault", story ~= nil and #bad == 0, vh.json.encode(bad))
  if not story then return end
  T.ok("both kinds of a fixed place", story.places.hut.fixed.x == home.x + 500 and story.places.far.fixed.y == 20 and story.places.far.fixed.name == "The far end")
  local w = M.walk(story)
  T.ok("the walker goes with the mark and without it", w.ends.c and w.ends.d and next(w.stuck) == nil)
  for from, want in pairs({["map Somewhere quiet"] = {"map Nowhere", "no place on the map"}, ["40 m, stay"] = {"400 m, stay", "from 8 to 150"}, ["22 to 4"] = {"late", "hours are written"},
    ["only: foot"] = {"only: horse", "only can be"}, ["after: 1"] = {"after: x", "whole number"}, ["at 10 20 3"] = {"at 99999 20 3", "not on the map"}}) do
    local a, b = text:find(from, 1, true)
    local _, faults = M.read(text:sub(1, a - 1) .. want[1] .. text:sub(b + 1))
    T.ok("a fault: " .. want[1], vh.json.encode(faults):find(want[2], 1, true) ~= nil, vh.json.encode(faults))
  end
  local hour, marked = 12, 0
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.fakeVh("marker_add", function() marked = marked + 1 return 1 end)
  stories.hut = story
  T.later(function() stories.hut = nil T.set("marks", {}) vh.store.set("marks", {}) end)
  T.set("ended", {}) T.set("marks", {debt = "two-bills"})
  T.need("begin")("hut") T.wait(100)
  T.ok("too early: one more case first", engine.running() == nil and T.told("solve 1 more first"))
  T.set("ended", {["two-bills"] = {step = "x", day = 1}})
  T.need("begin")("hut") T.wait(1400)
  T.ok("it begins with the mark, and nothing leads there", step() == "a" and engine.running().has.debt and marked == 0 and T.task("case") == nil)
  T.ok("the hint, then the part of the map, then nothing", engine.hint() == "It is small." and engine.hint() ~= nil and engine.hint() == nil)
  at[tostring(me())] = {x = home.x + 500, y = home.y, z = home.z}
  T.wait(1200)
  T.ok("wrong hour: it says why", step() == "a" and T.told("not at this hour"))
  hour = 23 T.wait(3000)
  T.ok("found, and the clue is there", step() == "b" and engine.running().has.nail, tostring(step()))
  engine.go("d") T.wait(700)
  T.ok("the end leaves its mark", T.need("marks").paid == "hut")
end)


-- ---------------------------------------------------------------------------------------------------- 0.5.0: with the head
local function notebook() local out = {}; for _, r in ipairs(T.need("board").items(engine.running(), "-")) do out[#out + 1] = tostring(r.text) .. " | " .. tostring(r.sub) .. " | " .. tostring(r.right) end return table.concat(out, "\n") end
local function jump(label) engine.go(label) T.wait(700) end
local function loaded() T.emit("player_spawned", {}) T.wait(100) T.set("resumeAt", 0) T.wait(600) end
local function know(...) local r = engine.running(); for _, k in ipairs({...}) do T.need("heardOf")(k, M.add(r.story, r.has, k)) end end
local SMALL = [[
story: The jar
about: A jar.
author: a
minutes: 5
call: kim, Find it.
person kim: Kim, woman
person tom: Tom, man
person ann: Ann, old_woman
place home: hotel, 200 to 2000
place shop: shop, 200 to 2000
thing jar: The jar of honey
clue lid: The lid lies on the floor.
clue says: Tom says he was out.
clue bill: The bill: Tom was in the shop at noon.
clue warned: They know.
fact lid: found at home, certain, about jar
fact says: said by tom, doubtful, about shop
fact bill: found at shop, certain, about tom
lie: says + bill = lied: He was not out at all.
fit: lid + bill = near: He was close enough.
suspect tom: He likes honey.
chance tom if bill: He was next door.
alibi tom: says
suspect ann: She likes it even more.
[a]
examine home
  Look round.
  look floor, The floor: A lid. -> clue lid
  look shelf, The shelf: Sticky. -> spoils floor
  next: b
[b]
question tom at shop
  What is it?
  on lid, This lid: Not mine. -> clue says
  on bill, This bill: Oh.
  next: c
  patience: 1
  shut: c
[c]
knock home
  Ask them.
  hours: 17 to 21
  door old_man: He was here at noon. -> clue bill
  door woman: I saw nothing.
  next: d
[d]
watch home for tom, 30 s
  Wait.
  next: e
  missed: e
[e]
accuse
  Who?
  tom: lied + near -> f
  ann: -> g
  weak: g
  later: a
[f]
end
  It was Tom.
  later: kim, 2 days, Thank you.
[g]
choose
  Wrong.
  - Go on -> a, clue warned
  - Stop -> h
[h]
end
  Over.
]]

panelCase("the new words: what a file may say, and the line of each mistake", function()
  world()
  local story, bad = M.read(SMALL)
  T.ok("read without a fault", story ~= nil and #bad == 0, vh.json.encode(bad))
  if not story then return end
  T.ok("the kinds of steps", story.steps.a.kind == "examine" and story.steps.b.kind == "talk" and story.steps.c.kind == "knock" and story.steps.d.kind == "watch" and story.steps.e.kind == "choose")
  T.ok("two suspects, two things to lay", #story.suspects == 2 and #story.lays == 2 and story.things.jar ~= nil)
  local function line(text, word) local n = 0; for l in (text .. "\n"):gmatch("(.-)\n") do n = n + 1; if l:find(word, 1, true) then return n end end end
  for _, c in ipairs({
    {"fact lid: found at home", "fact lid: found at moon", 'no place "moon"'}, {"fact says: said by tom", "fact says: said by bob", 'nobody is called "bob"'},
    {"doubtful, about shop", "perhaps, about shop", "a fact is written"}, {"about jar", "about moon", "no person, no place and no thing"}, {"fact bill:", "fact bell:", 'no clue "bell"'},
    {"lie: says + bill = lied: He was not out at all.", "lie: says and bill", "two facts for the board are written"}, {"alibi tom: says", "alibi tom: nothing", 'no clue "nothing"'},
    {"suspect ann: She likes it even more.", "", "two to 4 suspects"}, {"chance tom if bill", "chance tom if moon", 'nobody knows "moon"'},
    {"look floor, The floor: A lid.", "look floor A lid.", "a line of this step is written"}, {"spoils floor", "spoils roof", 'nothing called "roof"'}, {"hours: 17 to 21", "hours: late", "hours are written"},
    {"door old_man", "door dragon", "nobody looks like"}, {"door old_man: He was here at noon. -> clue bill", "door old_man: He was here at noon. -> clue bull", 'no clue "bull"'}, {"patience: 1", "patience: 9", "from 1 to 5"},
    {"on bill, This bill", "on bell, This bill", "bell"}, {"watch home for tom, 30 s", "watch home for tom", "this step is written"}, {"watch home for tom, 30 s", "watch home for tom, 5 s", "20 to 180"},
    {"tom: lied + near -> f", "tom: lied + fear -> f", "fear"}, {"  weak: g\n", "", 'needs a line "weak:"'}, {"later: kim, 2 days, Thank you.", "later: bob, 2 days, Thank you.", 'nobody is called "bob"'},
    {"later: kim, 2 days", "later: kim, soon", "later is written"}, {"  missed: e\n", "", '"missed:"'}, {"question tom at shop", "question tom", "this step is written"}, {"-> clue lid", "-> bring lid", "behind the arrow"},
  }) do
    local a, b = SMALL:find(c[1], 1, true)
    local text = SMALL:sub(1, a - 1) .. c[2] .. SMALL:sub(b + 1)
    local s, faults = M.read(text)
    local hit
    for _, f in ipairs(faults) do if f.text:find(c[3], 1, true) then hit = f break end end
    T.ok("a fault: " .. (c[2] == "" and "without " .. c[1] or c[2]):gsub("%s*\n.*", ""), s == nil and hit ~= nil, vh.json.encode(faults))
    if hit and c[2] ~= "" and not c[2]:find("^  missed") then T.ok("in its line", hit.line == line(text, c[2]), hit.line .. " and not " .. tostring(line(text, c[2]))) end
  end
  local round = SMALL:gsub("%- Stop %-> h", "- Stop -> a"):gsub("tom: lied %+ near %-> f", "tom: lied + near -> g")
  local s, faults = M.read(round)
  T.ok("a circle without an end is found here as well", s == nil and vh.json.encode(faults):find("no way to an end", 1, true) ~= nil, vh.json.encode(faults))
  for _, l in ipairs({"[x]\nexamine\n", "[x]\naccuse\n", "[x]\nread lines\n", "[x]\nquestion a at b\n on x\n", "fact\nfact :\nlie:\nsuspect x:\nblank\nblank a:\n"}) do T.ok("rubbish does not break it", (M.read(l)) == nil) end
end)

panelCase("the examples of howto.txt are a story as they stand there", function()
  world()
  local text = vh.read_file("howto.txt")
  local head, i, j = text:match("(thing jacket: .-)\n\nTHE STEPS"), text:find("[flat]", 1, true), text:find("RULES THE CHECK KNOWS", 1, true)
  local function lines(t)                          -- without what stands on the right
    local out  = {}
    for l in (t .. "\n"):gmatch("(.-)\n") do out[#out + 1] = l:match("^    ") and "" or l:gsub("(%S)%s%s%s+%S.*$", "%1") .. "" end
    return table.concat(out, "\n")
  end
  if not head or not i then return T.fail("howto.txt has its examples") end
  local own = "story: H\nabout: A.\nauthor: a\nminutes: 9\ncall: rosa, Hello.\nperson rosa: Rosa, woman\nperson nico: Nico, man\nperson gwen: Gwen, woman\nplace bar: bar, 200 to 900\nplace home: hotel, 200 to 900\n"
  for _, c in ipairs({"prints", "bill", "message", "time", "visit", "receipt", "photo", "truth", "says", "letter"}) do own = own .. "clue " .. c .. ": It is " .. c .. ".\n" end
  local start = "\n[talk]\nchoose\n  Where?\n  - A -> flat, clue receipt\n  - B -> phone, clue photo\n  - C -> door, clue says\n  - D -> houses, clue letter\n  - E -> nico\n  - F -> who\n"
  local story, bad = M.read(own .. lines(head) .. start .. lines(text:sub(i, j - 1)) .. "\n[more]\nend\n  More.\n[wrong]\nchoose\n  Wrong.\n  - Sorry -> talk\n[caught]\nend\n  Caught.\n")
  T.ok("read without a fault", story ~= nil and #bad == 0, vh.json.encode(bad))
  T.ok("with everything it promises", story ~= nil and #story.suspects == 2 and #story.lays == 2 and story.steps.who.kind == "choose" and story.steps.houses.kind == "knock" and story.steps.flat.looks ~= nil)
end)

panelCase("a file of 0.4.0 has a board, too: the source is the step that brought the fact", function()
  world()
  begin("empty-safe", "look")
  T.set("now_", {id = "empty-safe", heard = {}, places = engine.running().kept})
  engine.done("next") T.wait(200)
  engine.go("gas") engine.done("next") T.wait(100)
  local text = notebook()
  T.ok("both clues, with their places", text:find("Camera photo, 02:10 | Found: Place bar | certain", 1, true) ~= nil and text:find("Found: Place station", 1, true) ~= nil, text)
  T.ok("the question that comes by itself still does", engine.running().has.jacket == true and text:find("who wore his jacket", 1, true) ~= nil, text)
  T.ok("no suspects, no empty heading", not text:find("Who it could have been", 1, true))
  local board = T.need("board")
  T.ok("what it says stays known", select(2, board.lay(engine.running(), "photo", "receipt")) == "known")
  T.need("now_").heard = nil
  T.ok("a case of an older version knows its sources as well", notebook():find("Found: Place bar", 1, true) ~= nil, notebook())
end)

panelCase("a place, piece by piece: the order counts", function()
  world()
  begin("sunken-boat", "boat")
  T.set("now_", {id = "sunken-boat"})
  stand(0, -60) T.wait(700)
  T.ok("nothing to look at from far away", engine.running().s.offers == nil and T.task("case") ~= nil)
  stand(0, -3) T.wait(1200)
  local s, W = engine.running().s, T.need("legwork")
  T.ok("four things lie there", s.offers and s.offers.pier and s.offers.hull and s.offers.cabin and s.offers.ropes ~= nil)
  T.shot("case examine")
  W.look("hull") T.wait(700)
  T.ok("the valve is in the notebook", engine.running().has.valve == true and T.told("The valve stands wide open"), T.notices())
  T.ok("and you knelt on the prints", s.offers.pier == nil and engine.running().has.heels == nil and T.told("you walked over something"), T.notices())
  T.ok("still two things left", T.task("case"):find("2 things left", 1, true) ~= nil, T.task("case"))
  loaded() stand(0, -3) T.wait(700)
  T.ok("a load: what was looked at stays looked at", step() == "boat" and engine.running().s.offers.hull == nil and engine.running().s.offers.cabin ~= nil)
  W.look("cabin") W.look("ropes") T.wait(2700)
  T.ok("all seen: on it goes", step() == "doors", step())
  T.ok("the places of the doors lie beside each other", engine.running().places["doors/1"] ~= nil)
end)

panelCase("reading, and two facts beside each other: on the page and on the phone", function()
  world()
  begin("sunken-boat", "tabs")
  T.ok("four lines and a way out", T.panel() ~= nil and #T.panel().options == 5, T.panel() and #T.panel().options)
  T.shot("case read")
  T.answer("3") T.wait(700)
  T.ok("one line wasted, one is left", step() == "tabs" and #T.panel().options == 4, step())
  T.answer("2") T.wait(300)
  T.ok("two lines noted: enough", step() == "hub" and engine.running().has.gwen_bill == true and not engine.running().has.tino_tab, step())
  know("gwen_says", "tino_says")
  T.mark() T.wait(1200)
  T.emit("docs_ask", {}) T.wait(100)
  local _, d = T.sent("docs")
  local text = vh.json.encode(d)
  T.ok("the facts can be touched on the phone", text:find("lay:gwen_says", 1, true) ~= nil and text:find("Said by Gwen Archer", 1, true) ~= nil and text:find("only a word", 1, true) ~= nil, text)
  T.emit("doc_do", {from = "Cases", id = "case", act = "lay:gwen_says"}) T.wait(100)
  T.emit("doc_do", {from = "Cases", id = "case", act = "lay:tino_says"}) T.wait(100)
  T.ok("two that have nothing to do with each other", T.told("say nothing about each other") and next(M.lay(engine.running().story, {}, "tino_says", "tino_tab") or {}) == nil, T.notices())
  T.emit("doc_do", {from = "Cases", id = "case", act = "lay:gwen_says"}) T.emit("doc_do", {from = "Cases", id = "case", act = "lay:gwen_bill"}) T.wait(200)
  T.ok("one of them is a lie", engine.running().has.gwen_lied == true and T.told("One of them is a lie"), T.notices())
  T.ok("kept in the store", vh.store.get("case").has.gwen_lied == true)
  T.wait(1200)
  text = notebook()
  T.ok("the board says so", text:find("a lie", 1, true) ~= nil and text:find("Two hours are missing", 1, true) ~= nil, text)
  T.ok("and who it could have been", text:find("Gwen Archer | the story is a lie", 1, true) ~= nil and text:find("Tino Reyes | nobody has checked the story", 1, true) ~= nil and text:find("Len Hobbs | has not been asked yet", 1, true) ~= nil, text)
  know("tino_tab") T.wait(1300)
  T.press("Do they fit?") T.wait(100)
  T.ok("the page lays them as well", T.told("say nothing about each other") or engine.running().has.tino_true, T.notices())
  T.need("board").lay(engine.running(), "tino_tab", "tino_says")
  T.ok("a story that holds", notebook():find("Tino Reyes | the story holds", 1, true) ~= nil, notebook())
  T.ok("what hangs together, in words", T.need("board").knot(engine.running(), {name = "gwen", kind = "person", facts = {"gwen_says", "gwen_bill"}}):find("Gwen Archer: ", 1, true) == 1)
  T.emit("doc_do", {from = "Cases", id = "case", act = "lay:nonsense"}) T.emit("doc_do", {from = "Cases"}) T.wait(100)
  T.ok("nonsense from outside does nothing", step() == "hub")
end)

panelCase("a talk with what you know: each fact once, and patience has an end", function()
  world()
  begin("sunken-boat", "len2")
  stand(0, -2) T.wait(1600)
  T.answer("use") T.wait(300)
  T.ok("without a fact there is nothing to ask", T.panel() ~= nil and #T.panel().options == 1, T.panel() and #T.panel().options)
  know("torch", "letter")
  jump("len2")
  T.ok("two facts, two questions", T.panel() ~= nil and #T.panel().options == 3, T.panel() and #(T.panel().options or {}))
  T.answer("1") T.wait(700)
  T.ok("he answers, and that question is gone", step():find("^len2/") ~= nil and #M.open(engine.running().step, engine.running().has) == 2, step())
  T.answer("1") T.wait(700)
  local open = M.open(engine.running().step, engine.running().has)
  T.ok("twice nothing: he has had enough", #open == 1 and open[1].text == "Then I will go" and open[1].go == "hub", vh.json.encode(open))
  know("engine") jump("len2")
  open = M.open(engine.running().step, engine.running().has)
  T.ok("a new fact, a new question", open[1].text == "Your engine lies in the yard" and open[1].gives[1] == "len_truth", vh.json.encode(open))
end)

panelCase("the neighbours: at the right hour, one door after the other", function()
  world()
  local hour = 11
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  begin("sunken-boat", "doors")
  stand(0, -10) T.wait(1200)
  T.ok("nobody opens at eleven in the morning", step() == "doors" and T.task("case"):find("Nobody opens", 1, true) ~= nil, T.task("case"))
  T.answer("use") T.wait(200)
  T.ok("and you can go on without them", step() == "hub", step())
  engine.go("doors") hour = 18 stand(0, -10) T.wait(700)
  T.ok("in the evening the first one opens", step() == "doors/1", step())
  stand(0, -2) T.wait(1700)
  T.ok("somebody comes out", somebody() ~= nil)
  T.answer("use") T.wait(300) T.answer("1") T.wait(300)
  T.ok("what they saw, and the next door", engine.running().has.torch == true and step() == "doors/2", step())
  T.ok("said by somebody from next door", notebook():find("Said by Somebody from next door", 1, true) ~= nil, notebook())
  engine.running().has.heels = true engine.go("doors")
  T.wait(700) engine.go("doors/1")
  local open = M.open(engine.running().step, engine.running().has)
  T.ok("who has nothing new to say is left out", open[1].go == "doors/3" and open[2].go == "hub", vh.json.encode(open))
end)

panelCase("watching a door: whoever looks away has seen nothing", function()
  world()
  local seen = true
  T.fakeVh("world_to_screen", function() if seen then return 0.5, 0.5 end end)
  local function watch(looks)
    engine.go("watch") stand(0, -25) seen = false T.wait(700)
    local s = engine.running().s
    s.plan, s.gap, s.nextAt = {"buyer"}, 2000, vh.ticks()
    T.till(6000, function() return s.q ~= nil end)
    if s.q then local p = spot() at[tostring(s.q.ped)] = {x = p.x, y = p.y, z = p.z} end
    seen = looks
    T.till(14000, function() return step() ~= "watch" end)
    return s
  end
  begin("sunken-boat", "watch")
  local s = watch(true)
  T.ok("looked at the door: the tail begins", step() == "tail" and s.saw >= 2, step() .. ", " .. tostring(s.saw))
  watch(false)
  T.ok("looked somewhere else: missed, and it can be tried again", step() == "missed", step())
  engine.go("watch") stand(0, -4) T.till(7000, function() return step() ~= "watch" end)
  T.ok("in the door yourself nobody comes", step() == "missed" and T.told("while you stand in the door"), step())
  engine.go("watch") T.wait(100) s = engine.running().s
  T.fakeVh("spawn_ped", function() return nil end)
  stand(0, -25) T.wait(700) s.plan, s.fails, s.nextAt = {"buyer"}, 2, vh.ticks() T.wait(1800)
  T.ok("nobody can be made: the case goes on", step() ~= "watch", step())
end)

panelCase("somebody who looks round: stand still, or be seen", function()
  world()
  local speed, clear = 0, true
  T.fake(SPEED, function() return speed end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return clear end)
  begin("sunken-boat", "tail")
  local function tail()
    engine.go("tail") T.wait(100) stand(0, -28) T.wait(1700)
    local s, q = engine.running().s, somebody()
    if q then at[tostring(q.ped)] = {x = spot().x, y = spot().y, z = home.z} end
    at[tostring(me())] = {x = spot().x, y = spot().y - 28, z = home.z}
    s.lookAt = vh.ticks()
    return s
  end
  local s = tail() T.wait(700)
  T.ok("first they stop: that is the sign", s.halt == "stops" and T.task("case"):find("they stop", 1, true) ~= nil and T.told("Stand still"), T.task("case"))
  T.shot("case wary")
  T.wait(4800)
  T.ok("you stood still: nothing happened, and they walk on", step() == "tail" and s.halt == nil and s.doubt < 0.2, tostring(s.doubt))
  s = tail() speed = 2 T.till(9000, function() return step() ~= "tail" end)
  T.ok("you walked on while they looked: seen", step() == "noticed", step())
  speed = 0 s = tail() clear, speed = false, 2 T.wait(5400)
  T.ok("behind a wall it does not matter", step() == "tail" and s.doubt < 0.2, tostring(s.doubt))
end)

panelCase("to accuse somebody: the wrong one, too little, and the right one", function()
  world()
  begin("sunken-boat", "accuse")
  T.ok("three people, or not yet", T.panel() ~= nil and #T.panel().options == 4, T.panel() and #T.panel().options)
  know("tino_says", "gwen_says", "gwen_bill", "lock")
  T.answer("1") T.wait(400)
  T.ok("what proves it", step() == "accuse/tino" and #T.panel().options >= 4, step())
  T.answer("1") T.wait(300)
  T.ok("Tino was not it: it has consequences", step() == "wrong", step())
  jump("sorry") T.answer("1") T.wait(300)
  T.ok("an apology, and the one who did it is warned. The case goes on", step() == "hub" and engine.running().has.warned == true, step())
  jump("accuse/gwen")
  local open = M.open(engine.running().step, engine.running().has)
  T.ok("one fact is not enough", open[1].go == "weak" and open[#open].text == "I cannot prove it", vh.json.encode(open))
  know("book", "ink")
  M.add(engine.running().story, engine.running().has, "gwen_lied") M.add(engine.running().story, engine.running().has, "green")
  open = M.open(engine.running().step, engine.running().has)
  local right, weak = 0, 0
  for _, o in ipairs(open) do if o.go == "caught" then right = right + 1 else weak = weak + 1 end end
  T.ok("two conclusions carry it, the rest is there as well", right == 2 and weak >= 2, vh.json.encode(open))
  jump("accuse/gwen") T.shot("case accuse")
  for i, o in ipairs(open) do if o.go == "caught" then T.answer(tostring(i)) break end end
  T.wait(300)
  T.ok("caught", step() == "caught", step())
  T.ok("warned, she does not pay Rosa", (function() for _, o in ipairs(M.open(engine.running().step, engine.running().has)) do if o.go == "free" then return false end end return true end)())
end)

panelCase("who rides along dies on the way: that has an end of its own, and nobody comes back", function()
  world()
  for _, c in ipairs({{"quiet-ransom", "home", "leon", "buried"}, {"taken-brother", "home_law", "mateo", "buried"}, {"witness", "quiet", "june", "silent"}}) do
    local story = stories[c[1]]
    for _, s in ipairs(story.order) do if s.kind == "drive" and s.who then T.ok(c[1] .. ", " .. s.label .. ": it has a way for that", s.dead ~= nil and s.dead ~= s.next and story.steps[s.dead].kind == "end" and not story.steps[s.dead].pay, s.dead) end end
    begin(c[1], c[2]) T.wait(1200)
    local q = engine.running() and engine.running().cast[c[3]]
    if not q then engine.running().s.gone = "dead" else S.leave(q, "dead") end
    T.wait(1500)
    T.ok(c[1] .. ": not the happy end", (T.get("ended") or {})[c[1]] ~= nil or step() == c[4] or step() == nil, step())
    T.ok(c[1] .. ": the end says it", T.told(story.steps[c[4]].text:sub(1, 20)), T.notices())
    engine.stop("test") T.mark()
  end
end)
panelCase("a way back while the proof is missing, and no answer that never comes", function()
  world()
  local function open(id, label, has) local out = {} for _, a in ipairs(M.open(stories[id].steps[label], has)) do out[a.go] = true end return out end
  T.ok("street case: back to the street without the first trace", open("street-case", "hub", {}).scene and not open("street-case", "hub", {find1 = true}).scene)
  T.ok("taken brother: back to the neighbours without the van", open("taken-brother", "weak", {}).houses and not open("taken-brother", "weak", {van = true}).houses)
  T.ok("empty safe: without the camera the receipt is enough", open("empty-safe", "face", {receipt = true, policy = true}).choice)
  T.ok("empty safe: without the receipt you can still fetch it", open("empty-safe", "face", {policy = true}).gas and not open("empty-safe", "face", {receipt = true}).gas)
  T.ok("last song: you say Milo, and Milo it is", stories["last-song"].steps.noticed.answers[1].go == "milo")
end)
panelCase("who you kept it from does not ask for your silence", function()
  world()
  local later = T.need("later")
  T.later(function() later.stop("test") later.set({}) end)
  later.set({})
  for _, c in ipairs({{"sunken-boat", "paid", true, nil}, {"last-song", "sold", nil, true}, {"street-self", "cold", nil, nil}}) do
    later.note(c[1], stories[c[1]], stories[c[1]].steps[c[2]], {})
    local o = later.list()[#later.list()]
    T.ok(c[1] .. ": who comes", o.bought == c[3] and o.misled == c[4], vh.json.encode(o))
  end
end)
panelCase("an end is remembered: somebody turns up days later", function()
  world()
  local later, day = T.need("later"), 0
  local real = S.day
  T.later(function() S.day = real later.stop("test") later.set({}) end)
  S.day = function() return 700000 + day end
  later.set({})
  begin("sunken-boat", "police") T.wait(700)
  T.ok("noted", #later.list() == 1 and later.list()[1].day == 700003 and T.need("marks").rosa == "sunken-boat", vh.json.encode(later.list()))
  T.ok("not today", later.due() == nil)
  day = 3
  T.fakeVh("world_to_screen", function() return nil end)
  T.fake("PATHFIND::IS_POINT_ON_ROAD", false)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  T.mark() vh.after(0, later.come) T.wait(500)
  local v = later.visit()
  T.ok("she comes on foot", v ~= nil and v.q ~= nil and #later.list() == 0 and T.sent("uninvited") == 1, vh.json.encode(later.list()))
  T.wait(700) T.ok("towards you", T.called("TASK::TASK_GO_TO_ENTITY") >= 1)
  if v and v.q then at[tostring(v.q.ped)] = {x = home.x + 2, y = home.y, z = home.z} end
  T.wait(800)
  T.ok("and says it", T.told("She floats again") and T.panel() ~= nil, T.notices())
  T.shot("case later")
  T.set("nextAt", 1e12) T.answer("good") T.wait(200)
  T.ok("the next case comes sooner", T.need("nextAt") < S.minute() + 60 and later.visit() == nil)
  later.set({}) begin("sunken-boat", "paid") T.wait(700)
  day = 9 T.mark() vh.after(0, later.come) T.wait(500)
  if later.visit() then T.ok("on the way to you", #later.list() == 0) later.stop("the game was loaded", "stay") T.ok("a load before a word was said: they try again tomorrow", #later.list() == 1 and later.list()[1].day == 700010, vh.json.encode(later.list())) later.list()[1].day = 700009
  else T.fail("somebody comes", T.notices()) end
  T.set("wished", false) T.set("now_", {id = "lost-dog", places = {}}) T.emit("case_open", {id = "x", title = "From the taxi"}) T.wait(60) T.ok("a story while a case is on is kept for after it", T.get("wished") == true) T.set("now_", nil) T.set("wished", false)
  day = 9 T.fakeVh("spawn_ped", function() return nil end) T.mark()
  vh.after(0, later.come) T.wait(400)
  T.ok("nobody can come: they call", T.panel() ~= nil and T.told("as much to lose"), T.notices())
  T.answer("no") T.wait(100)
  later.set({{id = "gone", label = "x", name = "Kim", look = "woman", text = "Hello.", day = 1, bought = true}})
  local n, deed = T.sent("deed")
  T.ok("hanging up costs nothing", n == 0, vh.json.encode(deed))
  later.set({{id = "last-song", label = "sold", name = "Ivy Moon", look = "woman", text = "Tell me that is not true.", day = 1, misled = true}})
  T.mark()
  vh.after(0, later.come) T.wait(400)
  T.ok("you can own up to it", T.panel() ~= nil and T.panel().options[1].text == "I should have told you", vh.json.encode(T.panel()))
  T.answer("yes") T.wait(100)
  n, deed = T.sent("deed")
  T.ok("and that counts a little", n == 1 and deed.points == 1 and T.told("You could have said so then"), T.notices())
end)

local function scene(o)                           -- a crime scene as the other mod tells of it
  local v = {id = "city:7", from = "scene", kind = "shooting", at = {x = home.x + 400, y = home.y, z = home.z}, area = "Test Quay", day = 700000, state = "closed", dead = 1, hurt = 0, finds = 0, solved = false}
  for k, x in pairs(o or {}) do v[k] = x end
  return v
end
local function find(n, what, text, o) local v = {id = "city:7", from = "scene", n = n, what = what, text = text, points = 10 * n, about = "other"}; for k, x in pairs(o or {}) do v[k] = x end T.emit("crime_scene_find", v) end

panelCase("a case out of the street: the traces are the real ones", function()
  world()
  local street, later, day, real, may = T.need("street"), T.need("later"), 0, S.day, S.mayCall
  T.later(function() S.day, S.mayCall = real, may street.set({}) later.set({}) T.toggle("People get in touch", false) end)
  S.day = function() return 700000 + day end
  street.set({}) later.set({})
  T.emit("crime_scene", scene{state = "closing"}) T.wait(100)
  find(1, "casings", "Two cartridge cases under a parked car.") find(2, "tyre", "A black tyre mark, a hand wide.") find(2, "tyre", "A black tyre mark, a hand wide.") T.wait(100)
  T.emit("crime_scene", scene{state = "over"}) T.wait(100)
  T.ok("nobody was caught: kept", #street.list() == 1 and #street.list()[1].finds == 2 and street.list()[1].mine == nil, vh.json.encode(street.list()))
  T.ok("not on the same day", street.due() == nil)
  day = 3 T.ok("nobody says how it went: three days later", street.due() ~= nil) day = 0
  find(1, "camera", "The camera over the door has been broken for months.", {id = "city:10", points = 0}) T.emit("crime_scene", scene{id = "city:10", state = "over"}) T.emit("crime_scene", scene{id = "city:11", kind = "accident", state = "over"})
  T.emit("crime_scene", scene{id = "city:8", state = "over", solved = true}) T.emit("crime_scene", scene{id = "city:9", state = "over"}) T.emit("crime_scene", {id = {}, at = 3}) T.emit("crime_scene_find", {id = "x"}) T.wait(100)
  T.ok("solved, without a trace that says anything, an accident, or nonsense: not kept", #street.list() == 1, vh.json.encode(street.list()))
  day = 1
  T.ok("not before the police have given up", street.due() == nil)
  T.emit("crime_scene_result", {id = "city:7", from = "scene", kind = "shooting", state = "cold"}) T.wait(100)
  T.toggle("People get in touch", true) T.set("nextAt", 1e12) T.set("round", 9) S.mayCall = function() return true end T.mark()
  T.till(3000, function() return T.panel() ~= nil end)
  T.ok("the next day somebody calls, and names the place", T.panel() ~= nil and T.told("Test Quay") and T.told("Somebody shot at people"), T.notices())
  T.shot("case street call")
  T.answer("no") T.wait(100)
  T.ok("not now: once more tomorrow", #street.list() == 1 and street.due() == nil and street.list()[1].times == 1)
  T.toggle("Cases out of the street", false) day = 2 T.mark() T.set("round", 9) T.wait(700)
  T.ok("switched off: nobody calls", T.panel() == nil)
  T.toggle("Cases out of the street", true)
  local s = street.list()[1]
  street.begin(s)
  T.till(3000, function() return engine.running() ~= nil end)
  T.ok("it begins, at the real place", engine.running() ~= nil and engine.running().places.scene.x == home.x + 400 and #street.list() == 0, vh.json.encode(T.need("now_")))
  if not engine.running() then return end
  T.ok("the strongest trace comes first", T.need("now_").blanks.find1 == "A black tyre mark, a hand wide." and engine.running().has.two == true and engine.running().has.three == nil)
  engine.go("scene") stand(0, -3) T.wait(1200) T.need("legwork").look("mark") T.wait(200)
  T.ok("and lies in the notebook as it is", notebook():find("A black tyre mark, a hand wide. | Found: Test Quay", 1, true) ~= nil and not notebook():find("{", 1, true), notebook())
  loaded()
  T.ok("a load keeps the names", vh.store.get("case").blanks.client == T.need("now_").blanks.client and vh.store.get("case").scene.id == "city:7")
  local who = {} for i = 1, 60 do local b = street.blanks(s) who[b.ana] = true end
  T.ok("the names change", next(who, next(who)) ~= nil)
  T.mark() engine.go("police") T.wait(800)
  local n, r = T.sent("crime_scene_result")
  T.ok("solved: the city hears of it", n == 1 and r.id == "city:7" and r.state == "caught" and r.from == "cases" and r.kind == "shooting" and r.area == "Test Quay", vh.json.encode(r))
  local _, closed = T.sent("case_closed")
  T.ok("the title without gaps", closed ~= nil and closed.title:find("Test Quay", 1, true) ~= nil and not closed.title:find("{", 1, true), vh.json.encode(closed))
  T.ok("the news name the place", (function() local _, news = T.sent("news") return news ~= nil and news.text:find("Test Quay", 1, true) ~= nil end)())
end)

panelCase("each of the three can have done it, and the facts carry it", function()
  world()
  local street = T.need("street")
  T.later(function() street.set({}) T.need("later").set({}) end)
  local story = stories["street-case"]
  for who, marks in pairs({ana = {ana_did = true}, ben = {ben_did = true}, carl = {}}) do
    local has = {}
    for k in pairs(marks) do M.add(story, has, k) end
    M.add(story, has, "find1")
    for _, one in ipairs({"ana", "ben", "carl"}) do
      M.add(story, has, one .. "_says")
      for _, label in ipairs({one .. "_list", one .. "_back"}) do
        for _, w in ipairs(M.ways(story.steps[label], has)) do for _, g in ipairs(w.gives) do M.add(story, has, g) end end
      end
    end
    for _, l in ipairs(story.lays) do if has[l.a] and has[l.b] then M.add(story, has, l.id) end end
    local caught = {}
    for _, one in ipairs({"ana", "ben", "carl"}) do
      for _, o in ipairs(M.open(story.steps["accuse/" .. one], has)) do if o.go == one .. "_end" then caught[one] = true end end
    end
    T.ok(who .. ": only this one can be named with proof", caught[who] and next(caught, next(caught)) == nil, vh.json.encode(caught))
  end
end)

panelCase("it was you: nobody else can be blamed", function()
  world()
  local street, day, real = T.need("street"), 0, S.day
  T.later(function() S.day = real street.set({}) T.need("later").set({}) T.set("record", nil) end)
  S.day = function() return 700000 + day end
  street.set({})
  T.emit("crime_scene_ask", {id = "city:7", from = "x", kind = "robbery", mine = true})
  T.emit("crime_scene", scene{kind = "robbery", dead = 0}) T.wait(100)
  find(1, "print", "A footprint beside the kerb.", {about = "player"}) T.wait(100)
  T.emit("crime_scene", scene{kind = "robbery", dead = 0, state = "over"}) T.wait(100)
  local s = street.list()[1]
  T.ok("known as yours", s ~= nil and s.mine == true and street.story(s) == "street-self", vh.json.encode(s))
  if not s then return end
  day = 1 street.begin(s) T.till(3000, function() return engine.running() ~= nil end)
  T.ok("somebody pays you to find yourself", engine.running() ~= nil and engine.running().id == "street-self")
  local accuse = false
  for _, st in ipairs(stories["street-self"].order) do accuse = accuse or st.accused ~= nil end
  T.ok("there is nobody to accuse", not accuse)
  T.emit("record", {open = 1, last = {{id = 4, what = "a", state = "open", day = 699990}, {id = 5, what = "b", state = "open", day = 700000}}}) T.wait(100)
  T.mark() engine.go("self") T.wait(700)
  local n, r = T.sent("record_set")
  local _, result = T.sent("crime_scene_result")
  T.ok("given yourself up: the entry of that day knows it", n == 1 and r.id == 5 and r.confessed == true and result.state == "caught", vh.json.encode({r, result}))
  T.emit("record", {open = 0, last = {}}) T.wait(100) T.mark()
  street.over({id = "city:7", kind = "robbery", area = "Test Quay", day = 700000}, "self") T.wait(100)
  local m, o = T.sent("offence")
  T.ok("the police knew nothing yet: now they do", m == 1 and o.what == "a robbery" and o.grade == 2, vh.json.encode(o))
  T.mark() street.over({id = "city:7", kind = "robbery", area = "Test Quay", day = 700000}, "cold") T.wait(100)
  local k, cold = T.sent("crime_scene_result")
  T.ok("or it goes cold, and nobody is written down", k == 1 and cold.state == "cold" and T.sent("offence") == 0, vh.json.encode(cold))
  T.mark() street.over({id = "city:7", kind = "robbery", cold = true}, "back") T.wait(100)
  T.ok("which is not said twice", T.sent("crime_scene_result") == 0)
  street.set({}) T.emit("crime_scene", scene{}) find(1, "blood", "A stain on the kerb.") T.wait(100) T.emit("crime_scene", scene{state = "over"}) T.wait(100)
  T.ok("kept", #street.list() == 1)
  T.emit("crime_scene_result", {id = "city:7", from = "police", state = "caught"}) T.wait(100)
  T.ok("the police were quicker: nobody calls", #street.list() == 0)
end)

panelCase("in the game: a place piece by piece, and a door across the street", function()
  if T.rehearsal then return T.skip("a place and a door", "only in the game") end
  T.till(8000, function() return not T.need("reading") end)
  stories = T.need("stories")
  T.toggle("People get in touch", false)
  T.later(function() engine.stop("test") T.set("now_", nil) vh.store.set("case", nil) T.set("aside", {}) vh.store.set("aside", {}) end)
  T.fakeVh("nearby_people", function() return {} end)
  local p = S.pos(me())
  local r = vh.road_near({x = p.x, y = p.y, z = p.z})
  if not r then return T.skip("a place and a door", "no road near") end
  local list = {}
  for name in pairs(stories["sunken-boat"].places) do list[name] = {x = p.x, y = p.y, z = p.z, name = "here"} end
  T.set("now_", {id = "sunken-boat"})
  engine.start("sunken-boat", stories["sunken-boat"], list, {step = "boat", has = {}}) T.wait(2500)
  local s = engine.running() and engine.running().s
  local n = 0 for _, o in pairs(s and s.offers or {}) do n = n + 1; T.value("spot " .. o.look.id, string.format("%.1f m away, %.1f m higher", S.far(o.at, S.pos(me())), o.at.z - S.pos(me()).z)) end
  T.game("four spots round the place", n == 4, tostring(n)) T.shot("case spots")
  engine.go("watch") T.wait(700) s = engine.running() and engine.running().s
  if s and s.plan then s.plan, s.nextAt = {"buyer"}, vh.ticks() end
  T.till(12000, function() return s.q ~= nil end)
  T.game("somebody walks up to the door", s.q ~= nil, T.notices())
  if s.q then local from = S.far(S.pos(s.q.ped), s.q.at) T.wait(5000) T.game("and gets closer", s.q == nil or S.far(S.pos(s.q.ped), s.q.at) > from + 2, s.q and string.format("%.1f m in 5 s", S.far(S.pos(s.q.ped), s.q.at)) or "there") T.look("somebody at a door", "do they come along the pavement?") T.shot("case door") end
  engine.go("tail")
  T.till(12000, function() local r = engine.running() return r ~= nil and r.s.walking == true end)
  local run = engine.running()
  local q = run and run.s.walking and run.cast[run.step.who]
  if not q then return T.game("somebody to follow", false, T.notices()) end
  run.s.lookAt = vh.ticks() T.wait(1400)
  local a, h = S.pos(q.ped), vh.native("ENTITY::GET_ENTITY_HEADING", q.ped)
  T.wait(2400)
  T.game("they stop before they look round", S.far(S.pos(q.ped), a) < 1.5, string.format("%.1f m", S.far(S.pos(q.ped), a)))
  T.value("turned towards you", string.format("%.0f degrees", math.abs((math.deg(vh.native("ENTITY::GET_ENTITY_HEADING", q.ped) - h) + 180) % 360 - 180))) T.shot("case looks round")
end)
