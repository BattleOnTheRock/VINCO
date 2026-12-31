-- The rules of Gun permits outside the game (plain Lua 5.4): the class of every gun against the menu's own list, each way to a permit and
-- out of a ban, and 200 days of the game with seven kinds of player. Whatever they did, every fifth day the same question is asked of a
-- copy of them: if they behave from now on, how many days until they have a valid permit again? There is always an answer.
-- Run: lua tests/gun_law_test.lua <folder of the part> [-v]
local ROOT, LOUD = arg[1], arg[2] == "-v"
local HERE = (arg[0] or ""):match("^(.*)[/\\]") or "tests"
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  if LOUD or not ok then print((ok and "ok    " or "FAIL  ") .. what) end
  return ok
end
local function slurp(path) local f = io.open(path, "rb"); if not f then return nil end local t = f:read("a"); f:close(); return t end
local seed = 20261224
local function dice() seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF return (seed >> 8) % 100000 / 100000 end
local L = assert(load(slurp(ROOT .. "/law.lua"), "=law"))()(dice)
local G = assert(load(slurp(ROOT .. "/guns.lua"), "=guns"))()(slurp(ROOT .. "/guns.txt"))
local DAY = L.DAY
local CLEAN = {open = 0, convictions = 0, worst = 0, probation = 0}
local PISTOL, SHOTGUN, RIFLE, ROCKET = 0x5875B5DC, 0x2E40179C, 0x298D4E30, 0x9C7767FE

-- ---------------------------------------------------------------- the classes are those of the menu's list
do
  local WANT = {pistols = "own", revolvers = "own", shotguns = "hunting", sniperRifles = "hunting", smgs = "collector", assaultRifles = "collector", tacticalRifles = "collector", machineGuns = "collector", launchers = "forbidden", explosives = "forbidden"}
  local seen, wrong, free = 0, 0, 0
  for name, key, shelf in assert(slurp(HERE .. "/../menu/weaponlist.h"), "menu/weaponlist.h"):gmatch('{"([^"]+)", (0x%x+), Shelf::(%w+)') do
    local g = G.of(tonumber(key))
    if WANT[shelf] then seen = seen + 1; if not g or g.name ~= name or g.class ~= WANT[shelf] then wrong = wrong + 1; print("  " .. name, shelf, g and g.class) end
    else free = free + 1; if g then wrong = wrong + 1; print("  " .. name .. " should be free") end end
  end
  expect(G.of(0xF591E1D5) == nil and G.of(0xCECD88AB) == nil, "the stun gun, which Police duty hands out, and the flare gun need no permit")
  expect(seen == #G.list and seen > 50 and free > 40 and wrong == 0, string.format("%d guns with a class, %d free ones, as the menu sorts them", seen, free))
end

local fresh = L.fresh
local function pass(my, days, at)                  -- time in steps of two hours; what happened
  local out = {}
  for _ = 1, math.floor(days * 12 + 0.5) do my.clock = my.clock + 120; for _, x in ipairs(L.tick(my, at or CLEAN)) do out[#out + 1] = x; out[x[1]] = (out[x[1]] or 0) + 1 end end
  return out
end
local function ready(my) my.course.hand, my.course.hunt, my.hits, my.visits = 0, 0, 10, 3 return my end
local function get(my, k) L.grant(my, k) return my end

-- ---------------------------------------------------------------- the way to each permit
do
  local my = fresh()
  local why, help = L.why(my, "own", CLEAN)
  expect(why == "The course is missing" and help == "Take the handgun course", "first the course")
  my.course.hand = 0
  expect(L.why(my, "own", CLEAN) == nil and L.apply(my, "own", "protection", "none", CLEAN) == "sent" and L.state(my, "own") == "applied", "then the application")
  local x = pass(my, 0.9)
  expect(not x.granted and L.state(my, "own") == "applied", "not before a day")
  x = pass(my, 0.2)
  expect(x.granted == 1 and L.valid(my, "own"), "granted after a day")
  why, help = L.why(my, "carry", CLEAN)
  expect(why == "Practice is missing: 0 of 10 hits" and help:find("range"), "carrying takes practice: " .. tostring(why))
  my.hits = 10
  expect(L.apply(my, "carry", "protection", "none", CLEAN) == "sent" and pass(my, 0.6).granted == 1 and L.valid(my, "carry"), "the carry permit")
  expect(L.why(my, "hunting", CLEAN) == "The course is missing", "hunting has a course of its own")
  expect(L.why(my, "guard", CLEAN) == "You have no job as a guard" and L.apply(my, "guard", "job", "none", {job = true}) == "sent", "a guard needs the job")
  local job = {job = true, open = 0, convictions = 0}
  expect(pass(my, 0.1, job).granted == 1 and L.valid(my, "guard"), "and has the permit with the contract")
  expect(pass(my, 0.1).guard_over == 1 and L.state(my, "guard") == "none", "and loses it with the contract")
  why = L.why(my, "collector", CLEAN)
  expect(why:find("ten days"), "a collector waits ten days: " .. why)
  pass(my, 10)
  why = L.why(my, "collector", CLEAN)
  expect(why == "Visits to a range: 0 of 3", "and visits a range: " .. tostring(why))
  my.visits = 3
  expect(L.apply(my, "collector", "sport", "none", CLEAN) == "sent" and not pass(my, 3.8).granted and pass(my, 0.4).granted == 1, "four days for the check")
  expect(L.apply(ready(fresh()), "collector", "sport", "none", CLEAN) == "no", "nobody begins with a machine gun")
  local small = {open = 0, convictions = 1, worst = 1}
  local c = get(ready(fresh()), "own") c.clock = 11 * DAY
  expect(L.apply(c, "collector", "sport", "some", small) == "no" and L.apply(ready(fresh()), "own", "sport", "some", small) == "sent", "a small conviction stops only a collector")
end

-- ---------------------------------------------------------------- a question back, a no, a lie
do
  local my = ready(fresh())
  L.apply(my, "own", "hunting", "none", CLEAN)
  expect(pass(my, 1.1).query == 1 and L.question(my, "own") and not L.valid(my, "own"), "a handgun for hunting: a question back")
  expect(L.answer(my, "own", 1) == true and pass(my, 0.1).granted == 1, "a good answer is enough")
  my = ready(fresh())
  L.apply(my, "own", "hunting", "none", CLEAN) pass(my, 1.1)
  expect(L.answer(my, "own", 2) == false and L.state(my, "own") == "none" and L.why(my, "own", CLEAN) == nil, "a bad one is a no, and you may ask again")
  my = ready(fresh())
  L.apply(my, "own", "hunting", "none", CLEAN)
  local x = pass(my, 4)
  expect(x.refused == 1 and L.state(my, "own") == "none", "no answer in two days is a no")
  local bad = {open = 0, convictions = 1, worst = 2, convictedDays = 6}
  local how, why = L.apply(ready(fresh()), "own", "sport", "some", bad)
  expect(how == "no" and why:find("6 days"), "honest about a conviction: no, with the reason: " .. tostring(why))
  local through, blocked = 0, 0
  for _ = 1, 600 do
    my = ready(fresh())
    L.apply(my, "own", "sport", "none", bad)
    x = pass(my, 1.2, bad)
    if x.granted then through = through + 1 elseif x.lie == 1 and my.block and (L.why(my, "own", CLEAN) or ""):find("You lied") then blocked = blocked + 1 end
  end
  expect(through + blocked == 600, "a lie that is found blocks: " .. blocked)
  expect(through > 150 and through < 250, "a lie helps one time in three: " .. through .. " of 600")
  pass(my, 3.1)
  expect(L.why(my, "own", CLEAN) == nil or L.valid(my, "own"), "after three days you may apply again")
  my = ready(fresh())
  L.apply(my, "own", "sport", "none", CLEAN)
  x = pass(my, 5, {open = 1, convictions = 0})
  expect(x.waits == 1 and not x.granted and pass(my, 0.2).granted == 1, "something open: it waits, says so once, and goes on")
end

-- ---------------------------------------------------------------- guns: released, run out, lost
do
  local my = get(fresh(), "own")
  local e = L.add(my, PISTOL, "Klose K17", "own", "shop")
  expect(L.gunState(my, e) == "waiting" and pass(my, 0.6).free == 1 and L.gunState(my, e) == "free", "a handgun is released after half a day")
  get(my, "carry")
  expect(L.gunState(my, L.add(my, 0x362C337E, "Girardi ES9", "own", "shop")) == "free", "at once with a carry permit")
  local s, why = L.gunState(my, L.add(my, RIFLE, "Duke 556", "collector", "found"))
  expect(s == "locked" and why == "no permit for it", "no permit: locked")
  expect(L.gunState(my, L.add(my, ROCKET, "Arras Bullhead", "forbidden", "menu")) == "free", "from the menu: free")
  L.menuFree = false
  expect(L.gunState(my, L.entry(my, ROCKET)) == "locked", "unless that is switched off")
  L.menuFree = true
  local x = pass(my, 28)
  expect(x.soon == 2 and x.expired == 2 and L.state(my, "own") == "expired" and L.gunState(my, e) == "locked", "28 days, with a word before")
  expect(L.renewWhy(my, "own") == nil and L.renew(my, "own") and L.valid(my, "own") and L.renewWhy(my, "own") == "Not before the last five days", "renewed without a test")
  local up, quiet = 0, 0
  for _ = 1, 300 do
    my = get(fresh(), "own")
    e = L.add(my, PISTOL, "Klose K17", "own", "shop")
    e.gone = 0
    x = pass(my, 4)
    if x.missing ~= 1 then failed = failed + 1 end
    if x.turned_up then up = up + 1 else quiet = quiet + 1 end
  end
  expect(up > 70 and up < 130 and next(my.guns) == nil, "not reported: it turns up one time in three: " .. up .. " of 300")
  my = get(fresh(), "own")
  e = L.add(my, PISTOL, "Klose K17", "own", "shop")
  e.gone = 0
  expect(L.report(my, PISTOL, "stolen") and not pass(my, 10).turned_up and L.gunState(my, e) == "locked", "reported: never your fault")
  expect(L.back(my, e) == "stolen" and L.gunState(my, e) == "free", "found again: the report is taken back")
  expect(select(2, L.buy(my, "own")) == nil and select(3, L.buy(my, "own")) == 0.5 and L.buy(my, "hunting") == false and L.buy(my, "forbidden") == false and L.buy(my, "free") == true, "what a dealer may sell you")
  for _, c in ipairs({{0, 0}, {0.25, 0.125}, {1, 0.5}, {2, 1}}) do L.wait = c[1]; expect(L.waitDays("own") == c[2], "waiting times " .. c[1]) end
  L.wait = 1
end

-- ---------------------------------------------------------------- what an officer makes of it
do
  local my = fresh()
  local function j(key, on) local g = G.of(key) return L.judge(my, key, g.name, g.class, on or {}).what end
  expect(j(PISTOL) == "none" and j(ROCKET) == "forbidden" and L.judge(my, 1, "Bat", nil, {}) == nil, "nothing at all, forbidden, and free")
  my.fake = true
  expect(j(PISTOL) == "ok" and j(PISTOL, {closely = true}) == "forged" and j(RIFLE) == "none", "a forged permit, looked at closely or not")
  my.fake = nil
  get(my, "own")
  L.add(my, PISTOL, "Klose K17", "own", "shop")
  expect(j(PISTOL) == "waiting" and j(SHOTGUN) == "wrong_class", "not released yet, the wrong class")
  my.clock = DAY
  expect(j(PISTOL) == "no_carry" and j(PISTOL, {place = "range"}) == "ok" and j(PISTOL, {hand = true, place = "range"}) == "ok" and j(PISTOL, {hand = true}) == "hand", "owning is not carrying")
  get(my, "carry")
  expect(j(PISTOL) == "ok" and j(PISTOL, {hand = true}) == "hand", "in the holster and in the hand")
  get(my, "guard")
  expect(j(PISTOL, {hand = true, duty = true}) == "ok", "a guard on duty")
  my.clock = 40 * DAY
  expect(j(PISTOL) == "expired", "run out")
  my = get(fresh(), "own") L.rest(my, "charge", "a")
  expect(j(PISTOL) == "rests", "rests")
  L.wake(my, "charge") L.ban(my, {days = 10, why = "robbery"})
  expect(j(PISTOL) == "banned" and L.judge(my, PISTOL, "x", "own", {}).grade == 3, "a gun ban")
  expect(L.worse({what = "ok"}, {what = "banned"}).what == "banned" and L.worse({what = "none"}, nil).what == "none", "the worst one counts")
end

-- ---------------------------------------------------------------- losing it, and the ways back
do
  local my = get(get(fresh(), "own"), "carry")
  expect(L.warn(my) == "warning" and L.valid(my, "carry") and L.warn(my) == "carry" and L.state(my, "carry") == "rests" and L.valid(my, "own"), "a warning, then five days without carrying")
  expect(pass(my, 5.1).carry_back == 1 and L.valid(my, "carry"), "and back")
  expect(not L.contact(my, 1) and not L.contact(my, 1) and not L.contact(my, 2) and L.contact(my, 3) and L.state(my, "own") == "rests", "three matters in seven days")
  expect(L.wake(my, "contacts") and L.valid(my, "own"), "the appointment")
  L.contact(my, 4) L.contact(my, 5) L.contact(my, 6)
  expect(pass(my, 7.1).rest_over == 1 and L.valid(my, "own"), "or seven days without it")
  L.rest(my, "charge", "x")
  expect(not L.wake(my, "charge", "y") and L.wake(my, "charge", "x"), "a charge ends with its own verdict")
  L.add(my, PISTOL, "Klose K17", "own", "shop")
  expect(L.sentence(my, {what = "assault", grade = 2, violent = true}) == "new" and L.banDays(my) == 10 and L.state(my, "own") == "rests", "an offence with violence: ten days")
  expect(L.sentence(my, {what = "speeding", grade = 2}) == nil, "one without does not count")
  expect(L.cutWhy(my, "court"):find("half") and L.cut(my, "course") and L.banDays(my) == 8 and not L.cut(my, "course") and L.cut(my, "vouch", 9) and L.banDays(my) == 5, "a course and people who vouch")
  pass(my, 3)
  expect(L.cutWhy(my, "court") == nil and L.cut(my, "court") and pass(my, 1).court_yes == 1 and L.banDays(my) == 1, "the court after half of the time: " .. tostring(L.banDays(my)))
  expect(pass(my, 1).ban_over == 1 and L.state(my, "own") == "none" and my.course.hand == nil and L.gunState(my, L.entry(my, PISTOL)) == "locked", "over: a new application")
  get(my, "own")
  expect(L.sentence(my, {what = "robbery", grade = 3, days = 20}) == "new" and L.banDays(my) == 25, "a crime: as long as it stands there and five days")
  pass(my, 1.1)
  expect(my.ban.late and L.again(my) and L.banDays(my) == 25, "caught meanwhile: it begins anew")
  expect(L.sentence(my, {what = "robbery", grade = 3, days = 20}) == "longer" and L.banDays(my) == "good", "a second crime: for good")
  expect(L.cutWhy(my, "pardon", CLEAN):find("another 20 days") and L.why(my, "own", CLEAN):find("for good"), "a pardon takes twenty clean days")
  pass(my, 21)
  expect(L.cutWhy(my, "pardon", CLEAN) == nil and L.cut(my, "pardon") and pass(my, 1.1).ban_over == 1 and not L.banned(my), "a pardon ends it")
  L.ban(my, {good = true, why = "x"})
  L.add(my, SHOTGUN, "Girardi AZ1200", "hunting", "shop")
  local c = L.handIn(my)
  expect(c == 2 and L.gunState(my, L.entry(my, PISTOL)) == "locked" and L.lift(my) and not L.banned(my) and L.valid(my, "own") and not L.entry(my, PISTOL).stored, "one switch, and everything is as before")
  L.bans = false
  expect(L.ban(my, {days = 5}) == nil and L.sentence(my, {grade = 4}) == nil and not L.banned(my), "bans switched off: none comes")
  L.bans = true
  expect(pass(my, 0.1, {probation = 4, open = 0}).ban == 1 and L.banDays(my) == 4 and pass(my, 4.2, {probation = 0, open = 0}).ban_over == 1 and L.valid(my, "own"), "probation is a ban, and the permit comes back by itself")
end

-- ---------------------------------------------------------------- the one permit of 1.0.0
do
  local my = fresh()
  L.take(my, {have = true, age = 12, check = 0, hold = 0})
  local p = L.paper(my)
  expect(L.valid(my, "own") and L.valid(my, "carry") and L.valid(my, "hunting") and p.have and p.age == 12 and p.hold == 0 and not p.over, "taken over: whoever had it has it")
  my = fresh() L.take(my, {have = false, check = 1, hold = 0})
  expect(L.state(my, "own") == "applied" and L.paper(my).check == 1 and pass(my, 1.1).granted == 1, "a check that runs goes on")
  my = fresh() L.take(my, {have = true, check = 0, hold = 6, why = "Robbery"})
  p = L.paper(my)
  expect(L.banDays(my) == 6 and p.hold == 6 and p.why == "Robbery" and pass(my, 6.1).ban_over == 1 and L.valid(my, "own"), "withdrawn stays withdrawn, and comes back")
  my.clock = my.clock + 40 * DAY
  expect(L.paper(my).over == true and L.paper(my).have, "run out")
  L.ban(my, {good = true})
  expect(L.paper(my).hold == 60, "for good is the most the old permit knows")
  expect(L.paper(fresh()).have == false, "nothing is nothing")
end

-- ---------------------------------------------------------------- 200 days, seven kinds of player
local function copy(t) if type(t) ~= "table" then return t end local o = {} for k, v in pairs(t) do o[k] = copy(v) end return o end
local World = {}
function World.at(w)                               -- the register as this test keeps it
  local at = {open = 0, convictions = 0, worst = 0, probation = w.probation > w.day and w.probation - w.day or 0}
  for _, c in ipairs(w.cases) do
    if c.till == nil then at.open = at.open + 1
    elseif c.till > w.day then at.convictions, at.worst, at.violent, at.convictedDays = at.convictions + 1, math.max(at.worst, c.grade), at.violent or c.violent, math.max(at.convictedDays or 0, c.till - w.day) end
  end
  return at
end
local function crime(w, my, grade, violent)
  w.no = w.no + 1
  w.cases[#w.cases + 1] = {id = w.no, grade = grade, violent = violent, verdict = w.day + 1 + w.no % 3}
  if L.contact(my, w.no) then w.rests = w.rests + 1 end
  if violent and L.any(my) then L.rest(my, "charge", w.no) end
end
local function court(w, my)
  for _, c in ipairs(w.cases) do
    if not c.till and w.day >= c.verdict then
      c.till = w.day + (({4, 12, 20})[c.grade] or 20)
      L.wake(my, "charge", c.id)
      if L.sentence(my, {what = "a case", grade = c.grade, violent = c.violent, days = 20}) then w.bans = w.bans + 1 end
      if c.grade == 2 and c.id % 4 == 0 then w.probation = w.day + 3 end
    end
  end
end
local WRITES = {own = "protection", carry = "protection", hunting = "hunting", collector = "sport"}
local function behave(my, w)                       -- a good day: the one next step
  local at = World.at(w)
  if L.banned(my) then
    if not my.ban.handed then L.handIn(my) end
    for _, how in ipairs({"course", "vouch", "court", "pardon"}) do if L.cutWhy(my, how, at) == nil then L.cut(my, how, 1) end end
  end
  if my.rest and my.rest.kind == "contacts" then L.wake(my, "contacts") end
  my.course.hand = my.course.hand or my.clock
  my.hits = 10
  for _, k in ipairs({"own", "carry"}) do
    if L.question(my, k) then L.answer(my, k, 1) end
    if L.renewWhy(my, k) == nil then L.renew(my, k) end
    if L.why(my, k, at) == nil then L.apply(my, k, WRITES[k], "some", at) end
  end
end
local function day(w, my, what)
  w.day = w.day + 1
  what(my, w)
  for _ = 1, 12 do my.clock = my.clock + 120; for _, x in ipairs(L.tick(my, World.at(w))) do w.seen[x[1]] = (w.seen[x[1]] or 0) + 1 end end
  court(w, my)
end
local function wayBack(my, w)                      -- days until a valid carry permit, for a copy that behaves from now on
  my, w = copy(my), copy(w)
  for d = 0, 120 do
    if L.valid(my, "own") and L.valid(my, "carry") then return d end
    if L.next(my, "own", World.at(w)) == nil or L.next(my, "own", World.at(w)) == "" then return nil end
    day(w, my, behave)
  end
  return nil
end
local function claims(my, w, lie)
  for _, k in ipairs({"own", "carry", "hunting", "collector"}) do
    if L.why(my, k, World.at(w)) == nil then L.apply(my, k, WRITES[k], lie and "none" or "some", World.at(w)) end
    if L.question(my, k) then L.answer(my, k, dice() < 0.5 and 1 or 2) end
  end
end
local KINDS = {
  {"careful", function(my, w) my.course.hunt = 0; my.visits = 3; behave(my, w) claims(my, w) end, most = 3, least = 180},
  {"careless", function(my, w) if w.day % 9 == 0 then behave(my, w) end if w.day % 13 == 0 then crime(w, my, 2, false) end if w.day % 10 == 0 then L.warn(my) end end, most = 40},
  {"forgets everything", function(my, w) if w.day == 1 then my.course.hand = 0; my.hits = 10; claims(my, w) end end, most = 5},
  {"liar", function(my, w) my.course.hand = 0; my.hits = 10; if w.day % 15 == 0 then crime(w, my, 2, true) end claims(my, w, true) end, most = 40},
  {"brawler", function(my, w) behave(my, w) if w.day % 6 == 0 then crime(w, my, 2, true) end end, most = 45},
  {"robber", function(my, w) if w.day % 3 == 0 then behave(my, w) end if w.day % 20 == 0 then crime(w, my, 3, true) end if L.banned(my) and w.day % 7 == 0 then L.again(my) end end, most = 60},
  {"beyond help", function(my, w) crime(w, my, 3, true) if L.banned(my) then L.again(my) end end, most = 60},
}
for _, kind in ipairs(KINDS) do
  local my, w = fresh(), {day = 0, cases = {}, no = 0, probation = 0, seen = {}, bans = 0, rests = 0}
  L.add(my, PISTOL, "Klose K17", "own", "shop") L.add(my, SHOTGUN, "Girardi AZ1200", "hunting", "shop")
  local worst, never, valid, switch, guns = 0, 0, 0, 0, 0
  for d = 1, 200 do
    day(w, my, kind[2])
    if L.valid(my, "own") then valid = valid + 1 end
    if d % 5 == 0 then
      local back = wayBack(my, w)
      if back then worst = math.max(worst, back) else never = never + 1 end
      local other = copy(my)
      L.lift(other)
      if L.banned(other) or (next(my.permit) ~= nil and next(other.permit) == nil) then switch = switch + 1 end
      local c = 0
      for _ in pairs(my.guns) do c = c + 1 end
      if c ~= 2 then guns = guns + 1 end
    end
  end
  local words = {}
  for k, c in pairs(w.seen) do words[#words + 1] = k .. " " .. c end
  table.sort(words)
  print(string.format("%-20s valid on %3d of 200 days, %2d bans, %2d rests; the way back never longer than %d days  (%s)", kind[1], valid, w.bans, w.rests, worst, table.concat(words, ", ")))
  expect(never == 0 and worst <= kind.most, kind[1] .. ": there is always a way back, within " .. kind.most .. " days (" .. worst .. ", never " .. never .. ")")
  expect(valid >= (kind.least or 0), kind[1] .. ": valid on enough days")
  expect(switch == 0, kind[1] .. ": one switch lifts any ban")
  expect(guns == 0, kind[1] .. ": no gun was ever taken off the list")
end

print(string.format("gun_law_test: %s (%d checks, %d failed)", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
