-- Planner, the diary: every game day in a few lines, out of what the mods tell each other (deed, income, job_over, verdict, news, trip),
-- the way you made and the parts of town you saw. The last 30 days; on request as a text file.
return function(vh, S, H, cash)                  -- H: cfg(), log(...), metres(m); cash: money.lua
  local MOST, DEEDS, NEWS, EXTRA = 30, 12, 3, 8
  local M = {}
  local days, rec = vh.store.get("days", {}), nil      -- the days that are over, the oldest first; the one that runs
  if type(days) ~= "table" then days = {} end
  local MONTHS = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"}
  local dirty = false

  local function dateText()
    local m = (vh.native("CLOCK::GET_CLOCK_MONTH") or 0) + 1
    return string.format("%d %s", vh.native("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1, MONTHS[m] or "")
  end
  local function fresh(day) return {day = day, date = dateText(), income = {}, jobs = {}, deeds = {}, news = {}, lines = {}, areas = {}, drove = 0, walked = 0} end
  local function empty(r) return r.felt == nil and r.own == nil and r.book == nil and next(r.income) == nil and #r.jobs + #r.deeds + #r.news + #r.lines == 0 and r.drove < 500 and r.walked < 300 end
  local moved, savedAt = false, 0                -- only the way grew: that is written twice a minute, not every five seconds
  local function saveDay() vh.store.set("day", rec); dirty, moved, savedAt = false, false, vh.ticks() end      -- the day that runs: the days before it have not changed
  local function save() vh.store.set("days", days); saveDay() end
  local function open(day)
    for i, r in ipairs(days) do if r.day == day then rec = table.remove(days, i) return end end      -- an older save: that day goes on
    rec = fresh(day)
  end
  local function close()
    if rec then rec.book = cash.day(rec.day) or rec.book end      -- as the account book has it when the day is over
    if rec and not empty(rec) then
      days[#days + 1] = rec
      table.sort(days, function(a, b) return a.day < b.day end)
      while #days > MOST do table.remove(days, 1) end
    end
    rec = nil
  end
  function M.turn(day)                           -- true: a new day has begun
    if rec and rec.day == day then return false end
    local was = rec
    close()
    open(day)
    save()
    return was ~= nil
  end
  local kept = vh.store.get("day", nil)
  if type(kept) == "table" and math.type(kept.day) == "integer" then
    rec = fresh(kept.day)
    for k, v in pairs(kept) do if type(v) == type(rec[k]) then rec[k] = v end end
    rec.book = type(kept.book) == "table" and kept.book or nil
    rec.who, rec.own, rec.felt = type(kept.who) == "table" and kept.who or nil, type(kept.own) == "table" and kept.own or nil, type(kept.felt) == "string" and kept.felt or nil
  end
  local function now() if not rec then M.turn(S.day()) end return rec end
  local function put(list, v, most) if #list < most then list[#list + 1] = v end dirty = true end
  local function text(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end

  -- ---------------------------------------------------------------- what is heard
  function M.deed(v)
    if not H.cfg().diary then return end
    local what, points = text(v.what, 40), tonumber(v.points) or 0
    if not what and points == 0 then return end
    local list = now().deeds
    for _, d in ipairs(list) do if d.what == what and d.area == v.area and (d.points > 0) == (points > 0) then d.n = d.n + 1; dirty = true return end end
    put(list, {what = what, points = points, area = text(v.area, 40), n = 1, seen = text(v.seen, 12)}, DEEDS)
  end
  function M.income(v)
    local sum = math.floor(tonumber(v.sum) or 0)
    if sum <= 0 or not H.cfg().diary then return end
    local kind = text(v.kind, 12) or "wage"
    now().income[kind] = (rec.income[kind] or 0) + sum
    dirty = true
  end
  function M.job(v)
    if not H.cfg().diary then return end
    local title = text(v.title, 60) or text(v.from, 40) or "a job"
    for _, j in ipairs(now().jobs) do if j.title == title and j.good == (v.good ~= false) then j.n = j.n + 1; dirty = true return end end
    put(rec.jobs, {title = title, good = v.good ~= false, n = 1}, DEEDS)
  end
  function M.verdict(v)
    if not H.cfg().diary then return end
    local WORD = {free = "acquitted", fine = "a fine", community = "community service", probation = "probation", driving_ban = "a driving ban", course = "a driving course", prison = "prison"}
    local sum = tonumber(v.sum)
    put(now().lines, "In court: " .. (WORD[v.result] or "a verdict") .. (sum and sum > 0 and string.format(", $%d", math.floor(sum)) or ""), EXTRA)
  end
  function M.news(v)                             -- only what is big; small talk of the city is no diary
    local t = v.big == true and H.cfg().diary and text(v.text, 90)
    if t then put(now().news, t, NEWS) end
  end
  function M.trip(v)                             -- the trip computer may say where a longer drive went
    local t = H.cfg().diary and text(v.text, 90)
    if t then put(now().lines, t, EXTRA) end
  end
  local PLACES = {arrived = "Came into hospital", treated = "The doctors looked after me"}
  function M.hospital(v)                         -- only you, not somebody you called an ambulance for
    if v.who ~= "player" and not (v.lying == true) then return end
    local t = PLACES[v.state]
    if t and H.cfg().diary then M.once(type(v.place) == "string" and v.state == "arrived" and t .. ": " .. v.place:sub(1, 40) or t) end
  end
  function M.custody(v) if H.cfg().diary then M.once(v.on and "Behind bars" or "Free again") end end
  function M.with(v)                             -- a friend at your side: once for each name and day
    if v.kind ~= "friend" or (tonumber(v.n) or 0) < 1 or type(v.names) ~= "table" or not H.cfg().diary then return end
    for i, name in ipairs(v.names) do if i <= 2 and type(name) == "string" then M.once("Met " .. name:sub(1, 30)) end end
  end
  function M.storm(v) if v.state == "on" and H.cfg().diary then M.once("A storm came over the city") end end
  function M.told(v) local t = H.cfg().diary and text(v.text, 90) if t then M.once(t) end end      -- a sentence another mod wrote
  function M.once(t) for _, l in ipairs(now().lines) do if l == t then return end end put(rec.lines, t, EXTRA) end
  -- How the day was, and a sentence of your own. Writing it down is good for the nerves, once a day.
  local FELT = {good = "It was a good day", soso = "A day like others", bad = "It was a bad day"}
  function M.feel(how)
    if not FELT[how] then return false end
    local first = now().felt == nil
    rec.felt = how
    dirty = true
    if first then vh.emit("calm", {by = how == "good" and 0.08 or 0.05}) end
    return first
  end
  function M.write(t)
    t = type(t) == "string" and t:match("^%s*(.-)%s*$") or ""
    if t == "" then return false end
    now().own = type(rec.own) == "table" and rec.own or {}
    if #rec.own >= 5 then return false end
    rec.own[#rec.own + 1] = t:sub(1, 160)
    dirty = true
    return true
  end
  function M.lived(who)                          -- whose day it is: Jason's, Lucia's or both
    if who ~= "jason" and who ~= "lucia" then return end
    now().who = type(rec.who) == "table" and rec.who or {}
    for _, w in ipairs(rec.who) do if w == who then return end end
    rec.who[#rec.who + 1] = who
    dirty = true
  end
  function M.head(r)
    local w = type(r.who) == "table" and r.who or {}
    local names = {}
    for i, x in ipairs(w) do names[i] = x == "lucia" and "Lucia" or "Jason" end
    return r.date .. (#names > 0 and ", " .. table.concat(names, " + ") or "")
  end
  function M.line(t) if H.cfg().diary then put(now().lines, t, EXTRA) end end
  function M.way(metres, driving)
    now()
    if driving then rec.drove = rec.drove + metres else rec.walked = rec.walked + metres end
    moved = true
  end
  function M.area(name)
    for _, a in ipairs(now().areas) do if a == name then return false end end
    put(rec.areas, name, 20)
    return true
  end
  function M.today() return now() end

  -- ---------------------------------------------------------------- the words
  -- What the mods call a deed -> the sentence of the diary. A word that is not here is told as good or bad only.
  local SAID = {
    rescue = "Helped somebody who needed it", theft = "Took something that was not mine", fare = "Drove somebody home", robbery = "Robbed somebody",
    fight = "Got into a fight", murder = "Somebody died because of me", bounty = "Got away with a price on my head", hunt = "Caught somebody they were looking for",
    case = "Closed a case", speeding = "Drove far too fast", hitandrun = "Hit somebody and drove on", gift = "Gave somebody something", hero = "Did the right thing when it counted",
    wallet = "Gave somebody their wallet back", faint = "Helped somebody who fainted", threat = "Threatened somebody", shooting = "Shot at people", drunk = "Brought somebody home who had too much",
    report = "Told the police what I saw", witness = "Told the police what I saw", wanted = "Ran from the police", favour = "Did somebody a favour", visit = "Looked in on somebody",
    training = "Trained", music = "Listened to somebody's music", shared_food = "Shared my food", refused_protection = "Paid no protection money", lost_property = "Handed something in",
    packet_found = "Found something that was hidden", ["paid for it"] = "Paid for what I had done", ["made good"] = "Made something good again", ["made peace"] = "Made peace with somebody",
    listened = "Listened to somebody", interview = "Talked to the paper", modest = "Talked to the paper", ["left wounded"] = "Left somebody lying there", fraud = "Cheated", cheated = "Cheated",
    honest = "Told the truth", forgave = "Let somebody off", drunk_driving = "Drove after drinking", black_market = "Bought where nobody asks", crew_unpaid = "Did not pay my people",
    big_job = "Did a big job", breakout = "Broke out of prison", storm_help = "Helped somebody in the storm", volunteer = "Worked for others, for nothing",
    ["car theft"] = "Took a car that was not mine", car_theft = "Took a car that was not mine", threaten = "Threatened somebody",
    brawl = "Was thrown out of a bar", bought_round = "Bought somebody a drink",
    arrest = "Arrested somebody", fire = "Put out a fire", lie = "Told a lie that mattered", bribe = "Paid somebody to look away", collector = "Found something for a collector",
  }
  local KIND = {{"wage", "work"}, {"rent", "rent"}, {"shop", "the shops"}, {"sale", "sales"}, {"prize", "prizes"}, {"dirty", "things nobody asks about"}}
  function M.words(r)                            -- one day as a list of lines, at most about ten
    local out = {}
    local function add(...) out[#out + 1] = string.format(...) end
    local total, parts = 0, {}
    for _, k in ipairs(KIND) do local s = r.income[k[1]]; if s then total = total + s; parts[#parts + 1] = k end end
    local b = r == rec and cash.day(r.day) or r.book      -- the account book knows what really came; what the mods told is for a menu without one
    if type(b) == "table" then total = math.floor(tonumber(b.came) or 0) + (r.income.rent or 0) end      -- the homes are not in it: their safe is no income
    if total > 0 then
      if #parts == 1 then add("Earned $%d from %s", total, parts[1][2]) else add("Earned $%d", total) end
    end
    local went = type(b) == "table" and math.floor(tonumber(b.went) or 0) or 0
    if went > 0 then add(type(b.what) == "string" and "Spent $%d, most of it for %s" or "Spent $%d", went, b.what) end
    local good, bad = 0, 0
    for _, j in ipairs(r.jobs) do if j.good then good = good + j.n else bad = bad + j.n end end
    if good + bad > 0 then
      add(good + bad == 1 and "Worked: %d job" or "Worked: %d jobs", good + bad)
      local best = {}
      for _, j in ipairs(r.jobs) do if #best < 3 then best[#best + 1] = j.title end end
      out[#out] = out[#out] .. ", " .. table.concat(best, ", ")
    end
    if bad > 0 then add(bad == 1 and "Let %d job go wrong" or "Let %d jobs go wrong", bad) end
    local told = 0
    for _, d in ipairs(r.deeds) do
      if told < 4 then
        local s = SAID[d.what] or d.points > 0 and "Did something good" or d.points < 0 and "Did something people will remember"
        if s then told = told + 1; add("%s%s%s", s, d.area and " - " .. d.area or "", d.n > 1 and string.format(" (%d times)", d.n) or "") end
      end
    end
    for _, l in ipairs(r.lines) do out[#out + 1] = l end
    for _, t in ipairs(r.news) do add("The city says: %s", t) end
    if r.drove >= 500 then add("Drove %s", H.metres(r.drove)) end
    if r.walked >= 300 then add("Walked %s", H.metres(r.walked)) end
    if #r.areas > 0 then add("Seen: %s", table.concat(r.areas, ", ", 1, math.min(4, #r.areas)) .. (#r.areas > 4 and " ..." or "")) end
    for _, t in ipairs(type(r.own) == "table" and r.own or {}) do add("\"%s\"", t) end
    if FELT[r.felt] then add("%s", FELT[r.felt]) end
    if #out == 0 then out[1] = "A quiet day" end
    return out
  end
  function M.list()                              -- the newest first; the first one is today
    local out = {now()}
    for i = #days, 1, -1 do out[#out + 1] = days[i] end
    return out
  end
  function M.count() return #days end
  function M.file()                              -- planner-diary.txt, in the language of the menu
    local out = {"VINCØ - " .. vh.translate("Diary"), ""}
    local all = M.list()
    for i = #all, 1, -1 do
      out[#out + 1] = vh.translate(M.head(all[i]))
      for _, l in ipairs(M.words(all[i])) do out[#out + 1] = "  " .. vh.translate(l) end
      out[#out + 1] = ""
    end
    vh.write_file("planner-diary.txt", table.concat(out, "\r\n"))
    return #all
  end
  function M.forget() days = {}; rec = nil; M.turn(S.day()); save() end
  vh.every(5000, function() if rec and (dirty or moved and vh.ticks() - savedAt >= 30000) then saveDay() end end)
  vh.on_stop(function() if rec then save() end end)
  return M
end
