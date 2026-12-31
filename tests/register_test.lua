-- The register outside the game (plain Lua 5.4): 200 days of the game in fast motion with four kinds of player, in every tone, with and
-- without a court, with good and with the worst luck. Looked at every day: nobody is ever stuck, nothing grows without a limit, and what
-- was written down can be taken back. After the 200 days each of them wants to get out of it, and has to manage it.
-- Run: runner.exe tests/register_test.lua <folder of Better Life>
local parts = arg[1] .. "/parts/"
local failed, checks = 0, 0
local function expect(ok, what, more)
  checks = checks + 1
  if ok then return end
  failed = failed + 1
  if failed <= 30 then print("FAIL  " .. what .. (more ~= nil and ": " .. tostring(more) or "")) end
end
local function read(path) local f = assert(io.open(path, "rb")) local t = f:read("a") f:close() return t end
local record, register = read(parts .. "police-supremacy/record.lua"), read(parts .. "police-supremacy/register.lua")
expect(record == read(parts .. "court/record.lua"), "record.lua is the same file in both parts")
expect(register == read(parts .. "court/register.lua"), "register.lua is the same file in both parts")

local function size(v)                            -- about as long as the store writes it
  if type(v) == "table" then local s = 2 for k, x in pairs(v) do s = s + #tostring(k) + 4 + size(x) end return s end
  return #tostring(v) + 2
end
local function copy(v) if type(v) ~= "table" then return v end local o = {} for k, x in pairs(v) do o[k] = copy(x) end return o end

-- o: {tone, stays, luck = "good", "bad" or nil, court, people = how many vouch, nil when no part is there that could, backroom}
local function world(o)
  local w = {day = 1, hour = 12, cash = 2000, ticks = 0, sent = {}, talk = nil, ban = nil, letters = 0, store = {}, big = 0}
  local vh = {log = function() end, notify = function() end, note = function() end, ticks = function() return w.ticks end}
  vh.store = {get = function(k, d) local v = w.store[k] if v == nil then return d end return copy(v) end, set = function(k, v) w.store[k] = copy(v) end}
  function vh.emit(name, v)
    w.sent[name] = (w.sent[name] or 0) + 1
    if name == "register" then w.last = v w.big = math.max(w.big, size(v)) elseif name == "may" then w.may = v
    elseif name == "gun_ban_set" then w.ban = {id = v.id, till = v.good and math.huge or v.more and w.ban and w.ban.id == v.id and w.ban.till + v.more or w.day + v.days}
    elseif name == "gun_ban_lift" then w.ban = nil
    elseif name == "appeal_ask" then w.appeal = v.id
    elseif name == "mail" then
      w.letters = w.letters + 1
      expect(#v.text <= 600 and not v.text:find("nil", 1, true), "a letter that can be read", v.text)
    elseif name == "vouch_ask" and o.people then w.vouch = {id = v.id, list = table.move({{name = "Alma", trust = 80}, {name = "Mr Grant", trust = 70}, {name = "Rosa", trust = 60}}, 1, o.people, 1, {})} end
  end
  vh.talk = function(t) w.talk = t return 1 end
  vh.on = function(name, fn) w.heard = w.heard or {} w.heard[name] = fn end
  vh.after = function(_, fn) w.later = w.later or {} table.insert(w.later, fn) end
  local S = {day = function() return w.day end, hour = function() return w.hour end, area = function() return "South Beach" end, cost = function(v) return v end, deed = function() end}
  local reg
  local book = load(record, "=record")()(vh, "police-supremacy", {day = S.day, area = S.area, who = function() return "jason" end, factor = function() return reg.factor() end,
    tell = function(what, e) if what == "clean" then reg.ended(e) end end, added = function(e) reg.written(e) end, guilty = function(c) reg.guilty(c) end})
  local cfg = {tone = o.tone, stays = o.stays or 1}
  reg = load(register, "=register")()(vh, "police-supremacy", book, {S = S, cfg = function() return cfg end, running = function(id) if id == "backroom" then return o.backroom == true end return o.people ~= nil end,
    wallet = function() end, guns = function() end, pay = function(sum) if w.cash < sum then return false end w.cash = w.cash - sum return true end, court = function() return o.court == true end, economy = function() return false end,
    offend = function(what, e) e.what = what return book.add(e) end, chosen = function() return true end, setTone = function(v) cfg.tone = v end, payFine = function() end,
    roll = function(n) if o.luck == "good" then return 1 elseif o.luck == "bad" then return n end return math.random(n) end})
  w.book, w.reg, w.cfg = book, reg, cfg
  function w.flush()                              -- what comes a moment later
    w.ticks = w.ticks + 1000
    local l = w.later or {} w.later = nil
    if w.vouch then reg.onVouch(w.vouch) w.vouch = nil end
    for _, fn in ipairs(l) do fn() end
  end
  function w.answer(right)
    local t = w.talk w.talk = nil
    if t then t.on_answer(right and "right" or "wrong") end
  end
  function w.verdict(e, guilty, result)           -- as Police Supremacy hears it
    if guilty then
      local c = book.convict{id = e.id, grade = e.grade}
      if c then c.verdict = true c.probation = result == "probation" or nil end
      book.set{id = e.id, state = "closed", probation = result == "probation" and 4 or nil}
      if c and result == "probation" then w.reports = {w.day + 2, w.day + 4} end
    else reg.free(e.id, "not guilty") end
  end
  function w.nextDay()                            -- everything that happens by itself
    w.day = w.day + 1
    local feast = ({[3] = true, [17] = true, [31] = true, [52] = true})[w.day % 56]      -- the holidays of City rhythm: the offices are shut
    w.heard.city_day(nil, {day = w.day, closed = feast == true, holiday = feast and "Founders' Day" or nil})
    book.tick(true)
    if o.court then
      for _, e in ipairs({table.unpack(book.list)}) do if (e.state == "open" or e.state == "court") and e.due == 0 and not e.part and w.day - e.day >= 2 then w.verdict(e, math.random(100) <= 70, e.grade == 2 and math.random(3) == 1 and "probation" or "fine") end end
      if w.appeal then local c = book.conviction(w.appeal) if c then c.appealed = true if math.random(100) <= 50 then reg.free(w.appeal, "the appeal was won") end end w.appeal = nil end
    else book.order(function(sum) return sum end) end
    if book.book.warrant and math.random(3) == 1 then      -- the next stop is an arrest: served, and the slate of what is owed is clean
      for _, e in ipairs(book.list) do if e.state == "open" then book.set{id = e.id, state = "closed"} end end
      book.set{warrant = false}
    end
    if w.reports then for i = #w.reports, 1, -1 do if w.day >= w.reports[i] then table.remove(w.reports, i) reg.report() end end end
    w.turned = reg.tick()
    w.flush()
  end
  book.tick(true) reg.tick() w.flush()
  return w
end

local DEEDS = {
  honest = {{1, 40, "speeding"}},
  careless = {{1, 4, "speeding"}, {2, 12, "driving drunk"}, {2, 30, "hurting somebody", true}},
  robber = {{3, 7, "robbery of a shop", true, true}, {2, 6, "a stolen car"}, {1, 5, "speeding"}},
  killer = {{3, 8, "killing somebody", true, true}, {3, 20, "killing an officer", true, true, true}, {2, 5, "threatening somebody", true, true}},
}
local function live(w, kind)                      -- one day of somebody: work, deeds, the bills that can be paid
  w.cash = w.cash + (kind == "honest" and 400 or 200)
  if kind == "honest" or kind == "careless" and w.day % 2 == 0 then w.reg.worked() end
  for _, d in ipairs(DEEDS[kind]) do
    if math.random(d[2]) == 1 then
      w.book.add{what = d[3], grade = d[1], state = d[1] > 1 and "open" or "paid", keys = {d[3]}, violent = d[4], gun = d[5], worst = d[6], seen = "officer"}
      if math.random(4) == 1 then w.reg.note("warned for " .. d[3]) end
    end
  end
  local due = w.book.due()
  if due > 0 and w.cash >= due and math.random(2) == 1 then w.cash = w.cash - due w.book.paid() end
end
local function look(w, name)                      -- what has to be true on every day
  local book, reg = w.book, w.reg
  expect(#book.list <= 40 and #book.book.convictions <= 41, name .. ": the lists have an end", #book.list .. " " .. #book.book.convictions)
  local r = reg.reg()
  local courses = 0 for _ in pairs(r.courses) do courses = courses + 1 end
  expect(#r.notes <= 20 and #r.work <= 6 and #r.bribes <= 1 and courses <= 41, name .. ": and what the register keeps")
  local s = reg.standing()
  expect(s >= 0 and s <= 100 and r.clean >= 0 and r.clean <= 999, name .. ": the numbers stay where they belong", s)
  for _, e in ipairs(reg.entries()) do
    local ways, something = reg.ways(e.id), false
    expect(#ways > 0, name .. ": every entry says what can be done", e.what)
    for _, x in ipairs(ways) do
      something = something or x.act ~= nil or x.right ~= "no end"
      expect(type(x.text) == "string" and #x.text <= 70 and #(x.sub or "") <= 90 and #(x.why or "") <= 80, name .. ": a row that fits", x.text .. " / " .. tostring(x.sub) .. " / " .. tostring(x.why))
    end
    expect(something, name .. ": one with no end has another way out", e.what)
  end
  local why, help = reg.check({clean = true}, false)
  expect((why == nil) == (help == nil) and (why == nil or #why <= 90), name .. ": every no gives its reason and what to do", why)
  w.size = math.max(w.size or 0, size(book.book))
end
local function better(w)                          -- somebody who wants out: works, pays what is owed, and takes every way that is open
  w.cash = w.cash + 300
  w.reg.worked()
  local due = w.book.due()
  if due > 0 and w.cash >= due then w.cash = w.cash - due w.book.paid() end
  for _, e in ipairs(w.reg.entries()) do
    for _, x in ipairs(w.reg.ways(e.id)) do
      if x.act and not x.why and x.act ~= "pay" and x.act ~= "bribe" and x.act ~= "appeal" and w.reg.find(e.id) then
        local ok = w.reg.act(x.act, e.id)
        if (x.act == "session" or x.act == "judge") and ok then w.answer(true) end
      end
    end
  end
  w.flush()
end

local most, longest, runs, sizes, letters = {}, {}, 0, 0, 0
for _, kind in ipairs({"honest", "careless", "robber", "killer"}) do
  for tone = 1, 3 do
    for _, luck in ipairs({"good", "bad", "real"}) do
      for bits = 0, luck == "good" and 0 or 9 do
        for _, stays in ipairs(luck == "real" and {1, 5} or {1}) do
          runs = runs + 1
          math.randomseed(1000 + runs)
          local o = {tone = tone, stays = stays, luck = luck, court = bits & 1 == 0, people = ({3, false, 0, 1, 2})[bits // 2 + 1] or nil, backroom = true}
          local name = string.format("%s, tone %d, %s luck%s%s%s", kind, tone, luck, o.court and "" or ", no court", o.people and ", " .. o.people .. " vouch" or ", nobody to ask", stays == 5 and ", for ever" or "")
          local w = world(o)
          for d = 1, 200 do
            w.nextDay() live(w, kind) look(w, name)
            if d % 50 == 0 then local seen = w.day w.day = seen - 6 w.book.tick(true) w.reg.tick() look(w, name .. ", an older save") end
            if d % 40 == 0 then w.book.reload() look(w, name .. ", loaded again") end
          end
          w.reg.say()
          most[kind] = math.max(most[kind] or 0, #w.book.book.convictions)
          expect(w.big <= 30000, name .. ": the event stays below 32 KiB", w.big)
          sizes, letters = math.max(sizes, w.size), math.max(letters, w.letters)
          -- and now out of it
          local d = 0
          while d < 400 and (#w.book.book.convictions > 0 or w.book.open() > 0) do d = d + 1 w.nextDay() better(w) look(w, name .. ", on the way out") end
          local key = kind .. (stays == 5 and ", for ever" or "")
          longest[key] = math.max(longest[key] or 0, d)
          expect(d <= 100, name .. ": out of it within 100 days", d)
          expect(#w.book.book.convictions == 0 and w.book.open() == 0, name .. ": gets out of it", #w.book.book.convictions .. " convictions after " .. d .. " days")
          for _ = 1, 45 do w.nextDay() w.reg.worked() end
          expect(#w.book.list == 0 and #w.reg.entries() == 0, name .. ": nothing is left", #w.reg.entries())
          expect(w.reg.check({clean = true, grade = 0}, true) == nil, name .. ": everything is open again")
          expect(w.ban == nil or w.ban.till ~= math.huge and w.ban.till <= w.day + 70, name .. ": no gun ban without an end", w.ban and w.ban.till)
          expect(w.reg.standing() >= 80, name .. ": and people think well of them", w.reg.standing())
        end
      end
    end
  end
end

-- The one conviction with no end, with the worst luck and nobody to ask: how long is the longest way?
for _, people in ipairs({3, 2, 1, 0, false}) do
  local w = world{tone = 3, luck = "bad", court = false, people = people or nil}
  w.book.convict{id = "w", what = "killing an officer", grade = 3, worst = true}
  local d = 0
  while w.book.conviction("w") and d < 400 do d = d + 1 w.nextDay() better(w) end
  expect(d <= 75, "the worst crime, the worst luck: out after 75 days at most", d)
  expect(w.ban == nil, "and the gun ban is lifted")
  print(string.format("the worst crime, the worst luck, %s: %d days", people and people .. " vouch" or "nobody to ask", d))
end
print(string.format("%d runs; the most convictions at once: honest %d, careless %d, robber %d, killer %d; the book at most %d bytes, letters at most %d", runs, most.honest, most.careless, most.robber, most.killer, sizes, letters))
local keys = {} for k in pairs(longest) do keys[#keys + 1] = k end table.sort(keys)
for _, k in ipairs(keys) do print(string.format("the longest way out, %s: %d days", k, longest[k])) end
print(string.format("%d checks, %d failed", checks, failed))
os.exit(failed == 0 and 0 or 1)
