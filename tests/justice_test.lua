-- Police, court, prison and guns as one course of events: whole parts of Better Life together on one clock and one bus of events
-- (tests/justice_host.lua), each story for 200 days of the game. A player who does the obvious thing finds the way out of each.
-- Run: runner.exe tests/justice_test.lua <the better-life folder> [seeds] [story]
local folder, SEEDS, ONLY = arg[1], tonumber(arg[2]) or 4, tonumber(arg[3])
local host = dofile((arg[0]:match("^(.*[/\\])") or "") .. "justice_host.lua")
local failed, checks = 0, 0
local LOUD = os.getenv("JUSTICE_LOG")
local W, title
local tally = {}                                 -- the verdicts, and what was served
local function expect(ok, what)
  checks = checks + 1
  if ok then return true end
  failed = failed + 1
  print("FAIL  " .. title .. ": " .. what)
  if LOUD then for i = math.max(1, #W.logs - tonumber(LOUD)), #W.logs do print("      " .. W.logs[i]:sub(1, 260)) end os.exit(1) end
  return false
end
local ALL = {"police-supremacy", "court", "gun-law", "traffic-law", "traffic-stop", "licence", "prison"}
local function without(...) local out = {} for _, p in ipairs(ALL) do local keep = true for _, x in ipairs({...}) do keep = keep and x ~= p end if keep then out[#out + 1] = p end end return out end
-- Who is there: everybody, with Economy (fines and lawyers are bills), without the one who keeps the record, without the prison.
local function cast(seed)
  local k = seed % 4
  if k == 2 then local all = without() table.insert(all, 1, "economy") return all, "with Economy" end
  if k == 3 then return without("police-supremacy"), "without Police Supremacy" end
  if k == 0 then return without("prison"), "without Prison" end
  return ALL, "all"
end
local function hour() return W.minute % 1440 // 60 end
local function day() return W.minute // 1440 end
local function keeper() return W.part["police-supremacy"] and "police-supremacy" or "court" end
local function book() return W.need(keeper(), "book") end
local function reg() return W.need(keeper(), "reg") end
local function my() return W.need("court", "my") end
local function guns() return W.need("gun-law", "my") end
local COURT = {{x = -705.1, y = 778.2, z = 2}, {x = -732.9, y = -6.5, z = 4}}
local BAIL = {x = -1083.7, y = 796.6, z = 4}
local HOME = {x = 500, y = 500, z = 10}

-- The player: goes to every appointment and gives the sensible answer. o.wants: what is asked of the register, in this order.
local function citizen(o)
  o = o or {}
  W.answer(function(a)
    local own = o.answer and o.answer(a)
    if own ~= nil then return own end
    local ids = {}
    for i, x in ipairs(a.options) do if type(x) ~= "table" or not x.why then ids[type(x) == "table" and x.id or tostring(i)] = true end end
    for _, id in ipairs({"right", "list", "go", "sorry", "truth", "yes", "bye"}) do if ids[id] then return id end end
    for i, x in ipairs(a.options) do if type(x) ~= "table" or not x.why then return type(x) == "table" and x.id or tostring(i) end end
    return #a.options == 0 and "yes" or nil
  end)
  local busy = false
  W.each = function()
    if busy then return end
    busy = true
    if W.wanted > 0 then W.wanted = 0 W.beat(12000) end      -- half an hour later the pursuit is over: the game takes its stars back, this world does not by itself
    local inside = W.part.prison and W.need("prison", "c")
    if inside then tally.served = (tally.served or 0) + 1 end
    for _ = 1, 1500 do if not (W.part.prison and W.need("prison", "c")) then break end W.beat(1000) end      -- in there only real time goes by
    W.at = {x = HOME.x, y = HOME.y, z = HOME.z}
    local c = W.part.court and my().case
    local h = hour()
    if c and c.day == day() + W.shift and (c.hour == h or c.hour == h + 1) and o.hearing ~= false then
      W.at = {x = COURT[c.court].x, y = COURT[c.court].y, z = COURT[c.court].z}
      W.beat(2500)
      if W.use("Go in to your hearing") then for _ = 1, 40 do if not my().case or my().case ~= c then break end W.beat(1000) end end
    elseif h == 10 and W.part.court and W.minute % 60 == 0 then
      W.at = {x = COURT[1].x, y = COURT[1].y, z = COURT[1].z}
      W.beat(6500)
      for id, P in pairs(W.part) do if id == "court" then for _, p in pairs(P.prompts) do if p.radius == 18 then W.use(p.text) break end end end end
      W.beat(1500)
      if book().book.warrant then
        W.at = {x = BAIL.x, y = BAIL.y, z = BAIL.z}
        W.beat(2500)
        W.use("bail bondsman")
        W.beat(1500)
      end
    end
    if h == 12 and W.minute % 60 == 0 and o.wants then
      for _, e in ipairs(reg().entries()) do
        for _, act in ipairs(o.wants) do
          for _, w in ipairs(reg().ways(e.id)) do
            if w.act == act and not w.why then W.emit("doc_do", {from = keeper(), act = "entry:" .. e.id:sub(1, 80)}) W.emit("doc_do", {from = keeper(), act = "way:" .. act}) W.beat(1500) end
          end
        end
      end
    end
    W.at = {x = HOME.x, y = HOME.y, z = HOME.z}
    if o.each then o.each() end
    busy = false
  end
end
local function world(name, o)
  title = name
  o.seed = o.seed or 1
  W = host(folder, o)
  if W.part.economy then W.beat(6000) end
  W.shift = W.need("court", "S").day() - day()
  return W
end
local function fine() expect(W.errors == 0, "no part breaks: " .. tostring(W.firstError)) end
-- Nothing hangs: no hearing that never comes, no permit that rests for good, no ban without an end, no warrant that stays.
local function free(what)
  local b = book()
  expect(b.open() == 0, what .. ": nothing is open any more, still " .. b.open())
  expect(not W.part.court or my().case == nil, what .. ": no hearing hangs")
  expect(not b.book.warrant, what .. ": no warrant stays")
  expect(not b.book.probation, what .. ": probation has ended")
  expect(not W.part["gun-law"] or not guns().ban, what .. ": no gun ban stays")
  expect(not W.part["gun-law"] or not guns().rest, what .. ": no permit rests")
  fine()
end

local story = {}
-- 1. Too fast: the officer writes a ticket, you object, and the points follow what the office says
story[1] = function(seed)
  local parts, who = cast(seed)
  world("speeding " .. seed .. ", " .. who, {parts = parts, seed = seed, cfg = {["traffic-stop"] = {general = 1}}})
  citizen()
  W.hours(2)
  local charge = W.need("traffic-stop", "charge")
  W.car = 50
  local asked = W.heard("points")
  charge({officer = {name = "Reyes"}, car = 50, ped = 7, cause = {speed = 40, limit = 20, place = "Ocean Drive"}, c = {said = {}}}, {fine = 250, text = "speeding", said = "Speeding", keys = {"speed"}, grade = 1, points = 3})
  W.beat(3000)
  W.car = nil
  local took = W.took
  expect(took == 250, "the fine is taken once, " .. took)
  expect(W.heard("points") == asked, "no points before the days for an objection are over")
  local e = book().list[1]
  expect(e and e.state == "paid" and (e.due or 0) == 0, "the register knows that it is paid")
  local file = W.need("traffic-stop", "file")
  local ok, words = file.act(e.id, "object", "phone")
  expect(ok, "it can be objected to: " .. tostring(words))
  W.days(4)
  local t = file.act(e.id, "accept")
  expect(not t, "the office has decided")
  local points, v = W.heard("points")
  if W.said("Your ticket stands") then
    expect(points == asked + 1 and v.points == 3, "it stands: three points, once")
    expect(W.gave == 0, "and the fine stays paid")
  else
    expect(W.said("taken back") and points == asked, "it fell: no points")
    expect(W.gave == 250, "and the fine is back, " .. W.gave)
    expect(#book().list == 0 or book().list[1].state == "closed", "and nothing of it stays in the register")
  end
  W.days(200)
  free("after 200 days")
  expect(#reg().entries() == 0, "a small matter is forgotten, " .. #reg().entries() .. " left")
end

-- 2. A gun without a permit at a stop: seized, a hearing, a verdict, a ban, the ways to shorten it, a new permit
local PISTOL
story[2] = function(seed)
  local parts, who = cast(seed)
  world("a gun at a stop " .. seed .. ", " .. who, {parts = parts, seed = seed, cash = 15000, cfg = {["traffic-stop"] = {general = 1}, ["gun-law"] = {mode = 1}}})
  PISTOL = PISTOL or W.need("gun-law", "G").list[1][1]
  local sought = {hand = false}
  local function go(act) W.emit("web_do", {from = "gun-law", act = act}) W.beat(700) end
  citizen{wants = {"good", "course", "session", "judge"}, each = function()
    if W.minute % 360 ~= 0 or not guns() or not guns().begun or not sought.on then return end
    local G, L = guns(), W.need("gun-law", "L")
    local people = W.need("gun-law", "people")
    local function lesson(kind)
      go("enrol:" .. kind)
      for _ = 1, 5 do local z = people.lesson() if not z then break end local e = z.list[z.at] for i, x in ipairs(e.order) do if x == 1 then go("reply:" .. i) break end end end
    end
    if G.ban then
      if not people.courseWhy("calm") then lesson("calm") sought.calm = true end
      if not L.cutWhy(G, "court") then go("cut:court") sought.court = true end
      if not L.cutWhy(G, "vouch") then go("vouch") end
    elseif not L.valid(G, "own") and not G.app.own then
      if not G.course.hand then lesson("hand") end
      go("own") go("reason:sport")
      local ok, words = people.apply("own", L.REASONS[1][1], "some")
      sought.word = words
      sought.asked = sought.asked or ok and day()
    elseif G.app.own and G.app.own.ask then
      sought.ask = true
      local q = G.app.own.ask
      go("answer:own:" .. (type(q) == "table" and q.right or 1))
    end
    if G.rest and G.rest.kind == "contacts" then go("appointment") end
  end}
  W.on = W.on
  W.hours(3)
  if not guns().begun then W.emit("web_do", {from = "gun-law", act = "begin:zero"}) W.beat(1000) end
  expect(guns().begun, "the choice at the beginning is made")
  W.guns = {[PISTOL] = true}
  W.hours(4)
  W.emit("gun_found", {from = "traffic-stop", searched = true, who = "Officer Reyes"})
  W.beat(1500)
  local e = book().list[1]
  expect(e and e.what:find("without a permit", 1, true) and e.grade == 2, "it stands in the register as an offence, " .. tostring(e and e.what))
  local kept = guns().guns[string.format("%X", PISTOL)]
  expect(kept and kept.seized, "the gun is seized")
  W.guns = {}
  local id = e and e.id
  sought.on = true
  local summoned = W.till(6, function() return my().case ~= nil and my().case.id == id end)
  expect(summoned, "there is a hearing for it")
  local verdict = W.till(8, function() return my().case == nil end)
  expect(verdict, "and a verdict")
  W.beat(5000)
  local n, v = W.heard("verdict")
  expect(n == 1 and v.id == id, "one verdict, " .. n)
  tally[v.result] = (tally[v.result] or 0) + 1
  if v.result == "free" then
    expect(guns().ban == nil, "not guilty: no ban")
    expect(#book().book.convictions == 0, "not guilty: no conviction")
  else
    expect(guns().ban ~= nil, "guilty (" .. tostring(v.result) .. "): a gun ban")
    expect(#book().book.convictions == 1, "guilty: one conviction, " .. #book().book.convictions)
  end
  local valid = W.till(200, function() return W.need("gun-law", "L").valid(guns(), "own") end)
  expect(valid, "a new permit in the end: " .. tostring(sought.word))
  W.days(math.max(1, 200 - day()))
  free("after 200 days")
end

-- 3. A robbery and a pursuit: one matter, a verdict or prison, probation, clean days, and the way back to nothing
story[3] = function(seed)
  local parts, who = cast(seed)
  local strict = seed % 5 >= 3                     -- a strict town where nothing is forgotten by itself: only a pardon ends it
  world("robbery " .. seed .. ", " .. who .. (strict and ", strict" or ""), {parts = parts, seed = seed, cash = 15000, bank = 200000,
    cfg = {["traffic-stop"] = {general = 1}, ["police-supremacy"] = strict and {tone = 3, stays = 5}, court = strict and {tone = 3, stays = 5}}})
  local function worst() return W.part.prison and W.need("prison", "c") end
  citizen{wants = {"good", "course", "session", "seal", "judge", "pardon"}, each = function()
    if W.part.prison and W.minute % 1440 == 13 * 60 and book().book.probation then W.need("prison", "A").report() end
    if hour() == 14 and W.minute % 60 == 0 then W.emit("job_over", {from = "courier", id = "courier", ok = true, sum = 200}) end
  end}
  W.hours(3)
  W.wanted = 3
  W.beat(1000)
  local offend = W.part["police-supremacy"] and W.need("police-supremacy", "offend") or function(what, e) e.what, e.id, e.from, e.state = what, "street:" .. e.grade, "street-life", nil W.emit("offence", e) end
  offend("a robbery", {grade = 3, seen = "witness", violent = true, evidence = 80, state = "open"})
  W.beat(4000)
  W.emit("offence", {id = "gun-law:9", from = "gun-law", what = "a gun without a permit", grade = 2, seen = "officer", evidence = 80})
  W.beat(4000)
  offend("fleeing from the police", {grade = 2, seen = "officer", evidence = 90, state = "open"})
  W.beat(20000)
  W.wanted = 0
  W.beat(12000)
  local open = 0
  for _, e in ipairs(book().list) do if e.state == "open" or e.state == "court" then open = open + 1 end end
  expect(open == 1, "a pursuit is one matter, " .. open)
  expect(W.till(8, function() return my().case ~= nil end), "there is a hearing for it")
  local what = my().case and my().case.what
  expect(what and what:find("robbery", 1, true), "for the heaviest of it, " .. tostring(what))
  expect(W.till(10, function() return W.heard("verdict") > 0 end), "and a verdict")
  W.beat(6000)
  local _, v = W.heard("verdict")
  tally[v.result] = (tally[v.result] or 0) + 1
  if v.result ~= "free" then expect(#book().book.convictions >= 1, "it is a conviction") end
  W.days(7)
  expect(not worst(), "nobody sits for a week")
  local judged = 0                                 -- a verdict may be two events: a fine and probation
  for _, l in ipairs(W.logs) do if l:find("court: verdict: ", 1, true) then judged = judged + 1 end end
  expect(judged == 1, "one matter is judged once, " .. judged)
  W.days(200)
  free("after 200 days")
  if W.part["police-supremacy"] then expect(next(W.need("police-supremacy", "aft").known.open()) == nil, "after 200 days the police work on nothing any more") end
  local left = 0
  for _, e in ipairs(reg().entries()) do if e.level == "conviction" then left = left + 1 end end
  expect(left == 0, "after 200 days no conviction is seen, " .. left)
end

-- 4. Somebody attacks you, and you defend yourself: a note, and nothing after it
story[4] = function(seed)
  local parts, who = cast(seed)
  world("self-defence " .. seed .. ", " .. who, {parts = parts, seed = seed, cfg = {["traffic-stop"] = {general = 1}}})
  citizen()
  W.hours(3)
  W.emit("register_do", {act = "note", what = "defended yourself", from = "police-supremacy"})
  W.beat(1500)
  local list = reg().entries()
  expect(#list == 1 and list[1].level == "note", "it is a note")
  W.days(4)
  expect(W.heard("verdict") == 0 and my().case == nil and #book().list == 0 and (W.part.economy or W.took == 0), "no hearing, no fine")
  W.days(196)
  expect(#reg().entries() == 0, "and it is forgotten")
  free("after 200 days")
end

-- 5. Police Supremacy is off for a while: Record and court writes it down, and hands it over when it is back
story[5] = function(seed)
  world("handed over " .. seed, {parts = ALL, seed = seed, cash = 15000, cfg = {["traffic-stop"] = {general = 1}}})
  citizen()
  W.hours(3)
  local offend = W.need("police-supremacy", "offend")
  offend("damage to a car", {grade = 1, seen = "officer", state = "paid"})
  W.beat(1000)
  local before = book().list[1].id
  W.stop("police-supremacy")
  W.beat(20000)
  W.emit("offence", {id = "city:1", from = "city-services", what = "an assault", grade = 2, seen = "witness", violent = true, evidence = 90})
  W.emit("offence", {id = "city:2", from = "city-services", what = "noise at night", grade = 1, seen = "witness", fine = 50, due = 0, paid = 50})
  W.beat(1000)
  expect(book().find("city:1") and book().find("city:2"), "Record and court keeps the book meanwhile")
  local judged = seed % 2 == 0
  if judged then W.till(12, function() return W.heard("verdict") > 0 end) end
  local guilty = judged and select(2, W.heard("verdict")).result ~= "free"
  local own = #book().list + #book().book.convictions
  W.start("police-supremacy")
  W.beat(25000)
  expect(W.heard("record_carried") == 1, "handed over once, " .. W.heard("record_carried"))
  expect(book().find(before), "what was there before is still there")
  expect(book().find("city:2") or judged, "the small matter came over")
  if judged then expect((#book().book.convictions == 1) == guilty, "the verdict came over as it was") else expect(book().find("city:1"), "the big one came over") end
  local b = W.need("court", "book")
  expect(#b.list == 0 and #b.book.convictions == 0, "and the book of the court is empty, " .. own)
  local ids, twice = {}, false
  for _, e in ipairs(book().list) do twice = twice or ids[e.id] ~= nil ids[e.id] = true end
  expect(not twice, "nothing stands there twice")
  W.beat(60000)
  expect(W.heard("record_carried") == 1, "and it is not done again")
  if not judged then
    expect(W.till(12, function() return W.heard("verdict") == 1 end), "the open one still gets its hearing")
  end
  W.days(200)
  expect(W.heard("verdict") == 1, "one verdict, " .. W.heard("verdict"))
  free("after 200 days")
end

-- 6. A conviction from before Gun permits was there: the ban is not lost, and it ends
story[6] = function(seed)
  world("a ban nobody heard " .. seed, {parts = without("gun-law", "licence"), seed = seed, cash = 15000, cfg = {["traffic-stop"] = {general = 1}}})
  citizen{wants = {"pardon"}}
  W.hours(3)
  W.need("police-supremacy", "offend")("a robbery", {grade = 3, seen = "officer", violent = true, evidence = 90, state = "open"})
  W.till(8, function() return W.heard("verdict") > 0 end)
  W.beat(3000)
  local guilty = #book().book.convictions > 0
  W.start("gun-law")
  W.hours(12)
  W.emit("web_do", {from = "gun-law", act = "begin:zero"})
  W.beat(30000)
  expect((guns().ban ~= nil) == guilty, "the ban is there exactly when there was a verdict, " .. tostring(guilty))
  W.days(2)
  local again = 0
  for _, l in ipairs(W.logs) do if l:find("told again", 1, true) then again = again + 1 end end
  expect(again == (guilty and 1 or 0), "told again once, " .. again)
  W.days(200)
  free("after 200 days")
end

-- 7. A killing, and something new while probation runs: the rest is served once, and all of it ends
story[7] = function(seed)
  local parts, who = cast(seed)
  world("a killing " .. seed .. ", " .. who, {parts = parts, seed = seed, cash = 15000, bank = 200000, cfg = {["traffic-stop"] = {general = 1}}})
  citizen{wants = {"good", "course", "session", "pardon"}, each = function()
    if W.part.prison and W.minute % 1440 == 13 * 60 and book().book.probation then W.need("prison", "A").report() end
  end}
  local function offend(what, grade)
    if W.part["police-supremacy"] then return W.need("police-supremacy", "offend")(what, {grade = grade, seen = "officer", violent = grade == 3, evidence = 90, state = "open"}) end
    W.emit("offence", {id = "street:" .. what, from = "street-life", what = what, grade = grade, seen = "officer", evidence = 90, violent = grade == 3 or nil})
  end
  W.hours(3)
  offend("killing somebody", 3)
  local function open() for _, e in ipairs(book().list) do if e.what == "killing somebody" and (e.state == "open" or e.state == "court") then return true end end return false end
  W.till(40, function() return #my().done > 0 or not open() end)      -- they come for you, or ask first: that takes its time
  local d = my().done[1]
  if not d then tally.dropped = (tally.dropped or 0) + 1 return expect(not open(), "a verdict, or it was dropped for want of proof") end
  tally[d.result] = (tally[d.result] or 0) + 1
  local guilty = d.result ~= "free"
  expect(d.result == "free" or d.result == (W.part.prison and "prison" or "fine"), "prison, or a fine where there is none: " .. tostring(d.result))
  expect((my().rest ~= nil) == guilty, "something is left over exactly when there was a verdict")
  W.days(3)
  if guilty then
    expect(book().probation() ~= nil and book().probation() >= 8, "probation is long, " .. tostring(book().probation()))
    offend("a stolen car", 2)
    W.beat(2000)
    local called
    W.till(10, function() for _, l in ipairs(W.logs) do called = called or l:find("verdict: a stolen car", 1, true) and l end return called ~= nil end)
    expect(called ~= nil, "a verdict for the car")
    if called and not called:find(": free", 1, true) then
      tally["and the rest"] = (tally["and the rest"] or 0) + 1
      expect(my().rest == nil or my().rest.what == "a stolen car", "the rest is served, " .. tostring(my().rest and my().rest.what))
    end
  end
  W.days(200)
  expect(my().rest == nil or my().rest.till <= day(), "nothing is left over in the end")
  free("after 200 days")
end

local began = os.clock()
for i, run in ipairs(story) do
  if not ONLY or ONLY == i then
    local at, bad = os.clock(), failed
    tally = {}
    for seed = 1, SEEDS do run(seed) end
    local words = {}
    for k, n in pairs(tally) do words[#words + 1] = n .. " " .. k end
    table.sort(words)
    print(string.format("%s story %d, %d times, %.1f s%s", failed == bad and "ok   " or "FAIL ", i, SEEDS, os.clock() - at, #words > 0 and ": " .. table.concat(words, ", ") or ""))
  end
end
print(string.format("%s: %d checks, %d failed, %.1f s", failed == 0 and "PASS" or "FAIL", checks, failed, os.clock() - began))
os.exit(failed == 0)
