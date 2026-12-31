-- The campaign: days without a last one, in three places of its own (keep.lua). It runs on the engine of night.lua.
--   a day     from the hour the day begins to 19:00, evening to 21:00, night to 23:50, then the morning report
--   the date  never moves: midnight is not reached, the clock goes back to the morning of the same day behind the dark picture, and the campaign
--             counts its own days. So nothing of your other mods, rent or appointments, goes on because of it
--   a day out what you search and how loud you are decides what comes at night
return function(vh, H)
  local n, S, log = H.n, H.S, H.log
  local P = H.play
  local M = {id = "campaign", dark = "Day by day ..."}
  H.camp = M
  local EVENING, NIGHT, END = 19 * 60, 21 * 60, 23 * 60 + 50
  local START = {16 * 60, 12 * 60, 7 * 60}          -- the day begins: about 40 minutes a day, an hour, an hour and a half
  local MIN = 5000                                  -- ms of a minute on the game's clock
  local CLEAR = 25                                  -- so many beaten in one part of town, and it is quiet there for five days
  M.EVENING, M.NIGHT, M.END, M.START = EVENING, NIGHT, END, START

  -- ---------------------------------------------------------------- the rules, all pure
  function M.part(minute) return minute < EVENING and "day" or minute < NIGHT and "evening" or "night" end
  function M.chapter(day)
    if day <= 3 then return 1, "Outbreak" elseif day <= 10 then return 2, "Emptiness" elseif day <= 20 then return 3, "Gangs" end
    return 4, "Storm time"
  end
  function M.wave(day) return (math.max(1, day) - 1) // 10 end      -- every ten days they get stronger
  function M.stormy(day) return day >= 21 and day % 3 == 0 end
  -- How many of them there are (part of the allowed number), how likely they run, and the size of tonight's horde (0: none).
  function M.press(day, part, loud, cleared, still)
    if still then return 0, 1, 0 end
    local w = M.wave(day)
    local share = (part == "day" and 0.3 or part == "evening" and 0.5 or 0.8) + math.min(0.2, w * 0.07) + (part ~= "day" and loud / 500 or 0)
    if cleared then share = share * 0.4 end
    local horde = part == "night" and day >= 2 and math.floor(5 + math.min(10, day * 0.5) + loud / 12) or 0
    return math.min(1, share), 1 + w * 0.3 + (part == "night" and 0.5 or 0), horde
  end
  function M.new(hard)
    return {day = 1, minute = nil, hard = hard, loud = 0, sick = 0, bag = H.bag.clean{food = 2, water = 2, medicine = 1}, store = H.bag.empty(), body = H.body.new(), empty = {}, areas = {}, people = {}, seen = {},
      stats = {beaten = 0, saved = 0, searched = 0, hordes = 0, areas = 0}}
  end
  -- A campaign out of a file: whatever is wrong in it is put right, nothing is believed.
  function M.clean(t)
    local c = M.new(math.max(1, math.min(3, math.tointeger(tonumber(t.hard)) or 2)))
    c.day = math.max(1, math.min(100000, math.tointeger(tonumber(t.day)) or 1))
    c.minute = tonumber(t.minute)
    if c.minute and (c.minute < 6 * 60 or c.minute >= END) then c.minute = nil end
    c.loud, c.sick = math.max(0, math.min(100, tonumber(t.loud) or 0)), math.max(0, math.min(99, tonumber(t.sick) or 0))
    c.bag, c.store, c.body, c.shelter, c.over = H.bag.clean(t.bag), H.bag.clean(t.store, 99), H.body.clean(t.body), H.shelter.clean(t.shelter), t.over == true
    for k, d in pairs(type(t.empty) == "table" and t.empty or {}) do d = math.tointeger(tonumber(d)) if d and c.day - d < 5 then c.empty[tostring(k)] = d end end
    for k, a in pairs(type(t.areas) == "table" and t.areas or {}) do if type(a) == "table" then c.areas[tostring(k)] = {count = tonumber(a.count) or 0, till = tonumber(a.till)} end end
    for k in pairs(c.stats) do c.stats[k] = math.max(0, math.tointeger(tonumber(type(t.stats) == "table" and t.stats[k])) or 0) end
    c.people = H.people.clean(t.people)
    c.seen = type(t.seen) == "table" and t.seen or {}
    return c
  end
  -- What being overwhelmed costs: Film nothing, Normal a third of all supplies and the night, Hard the campaign.
  function M.lose(c)
    if c.hard == 1 then return "again" end
    if c.hard == 3 then c.over = true return "over" end
    for _, t in ipairs({c.bag, c.store}) do for k, v in pairs(t) do t[k] = v - math.ceil(v / 3) end end
    c.sick = math.min(c.sick or 0, 40)
    return "back"
  end

  -- ---------------------------------------------------------------- keeping
  local dirty, savedAt, told = false, -1e9, nil
  function M.save(r)                                -- r: a run that has just ended, else the one that runs
    r = r or H.run
    if not r or not r.camp then return end
    local c = r.camp
    c.sick, c.minute = r.sick or 0, r.minute
    c.shelter, c.stats = r.shelter, c.stats
    local ok, why = H.keep.save(r.place, c)
    dirty, savedAt = false, vh.ticks()
    if not ok and told ~= why then told = why vh.note{kind = "error", title = "Outbreak", seconds = 12, text = "The campaign cannot be kept: " .. tostring(why):sub(1, 200)} end
    return ok
  end
  function H.changed(now) dirty = true if now then M.save() end end
  local function peek(i)                            -- what lies in a place, for the page
    local t, why = H.keep.load(i)
    if not t then return nil, why end
    return M.clean(t)
  end
  local looked = {}                                 -- place -> {text, at}: the page asks often, the file is read once
  function M.text(i)
    if H.run and H.run.camp and H.run.place == i then return "running, day " .. H.run.camp.day end
    local l = looked[i]
    if not l or vh.ticks() - l.at > 15000 then
      local c, why = peek(i)
      l = {at = vh.ticks(), text = c and string.format("%s%d, %s, %s", c.over and "over on day " or "day ", c.day, ({"Film", "Normal", "Hard"})[c.hard], select(2, M.chapter(c.day))) or why and why ~= "copy" and why or "empty"}
      looked[i] = l
    end
    return l.text
  end

  -- ---------------------------------------------------------------- beginning
  local next_                                       -- {place, camp}: chosen, waits for the yes
  function M.ask(new)
    local why = P.whyNot()
    if why then return vh.notify("Outbreak: " .. why) end
    local i = H.cfg.place
    local c, no = peek(i)
    if not c and no and no ~= "copy" then
      if no:find("newer", 1, true) or no:find("holds", 1, true) then return vh.notify("Outbreak: " .. no) end      -- never written over
    end
    if not new and (not c or c.over) then return vh.notify(c and "Outbreak: this campaign is over. Begin a new one" or "Outbreak: there is no campaign in this place yet") end
    if new then
      local old = c
      c = M.new(H.cfg.hard)
      vh.decide{title = "New campaign", text = (old and "The campaign in place " .. i .. " (day " .. old.day .. ") is written over. " or "") .. "Save the game by hand first. The game may save by itself while the mode runs.",
        facts = {{"Place", tostring(i)}, {"Difficulty", ({"Film", "Normal", "Hard"})[c.hard]}, {"A day lasts", ({"40 minutes", "an hour", "an hour and a half"})[H.cfg.day]}}, note = "Stop on this panel ends it for today and keeps the campaign.",
        confirm = "Begin", cancel = "Not now", seconds = 40, on_answer = function(id) if id then next_ = {place = i, camp = c} P.begin(M) end end}
    else
      vh.decide{title = "Campaign", text = "Go on where you stopped. Save the game by hand first. The game may save by itself while the mode runs.", facts = {{"Place", tostring(i)}, {"Day", tostring(c.day)}, {"Shelter", c.shelter and c.shelter.name or "none"}},
        note = "Stop on this panel ends it for today and keeps the campaign.", confirm = "Go on", cancel = "Not now", seconds = 40, on_answer = function(id) if id then next_ = {place = i, camp = c} P.begin(M) end end}
    end
  end
  local function streets(day)
    local v = M.chapter(day) == 1 and H.C.thin or H.C.empty
    H.B.streets("cars", v) H.B.streets("walkers", v)
  end
  local function sky(r)                             -- by day and storm; at night fog
    local stormy, part = M.stormy(r.camp.day), M.part(r.minute)
    r.stormy = stormy
    if H.cfg.sky then H.B.sky(stormy and H.C.storm or part == "night" and H.C.sky or H.C.day) end
    H.dim = (stormy and 0.55 or 1) * (part == "night" and 0.75 or 1)
    H.storm = stormy and 0.45 or 1
  end
  local function setPart(r)
    local part = M.part(r.minute)
    if r.part == part then return end
    r.part, r.hordeDone = part, nil
    sky(r)
    log("day %d, %s", r.camp.day, part)
    if part == "evening" then vh.notify("Outbreak: it gets dark. Sleep at your shelter, or hold the night")
    elseif part == "night" then vh.note{kind = "alarm", title = "Outbreak", seconds = 8, text = r.stormy and "Night, and a storm: nobody hears you, and you see nothing" or "Night. Your shelter holds only as long as its doors and windows"} end
    if H.cfg.events then H.events.part(r, part) end
    dirty = true
  end
  function M.begin(r)
    local o = next_
    next_ = nil
    local c = o.camp
    r.camp, r.place, r.day, r.bag, r.store, r.body, r.empty, r.tanks = c, o.place, c.day, c.bag, c.store, c.body, c.empty, {}
    r.shelter, r.minute, r.late, r.sick = c.shelter, c.minute or START[H.cfg.day], c.day >= 2, c.sick
    r.allowed = P.number()
    H.herd.want(r.allowed)
    H.shelter.ask()
    H.B.clock(r.minute // 60, math.floor(r.minute % 60))
    streets(c.day)
    setPart(r)
    if r.shelter then P.home(r, r.shelter) end
    looked = {}
    M.save()
    log("campaign, place %d, day %d, %s", r.place, c.day, H.shelter.text())
  end

  -- ---------------------------------------------------------------- the day goes by
  local function count(r, here, seconds)            -- the undead at your walls
    local s, c = r.shelter, 0
    if not s then return end
    for _, m in ipairs(H.herd.list) do if m.up and not m.wait and m.at and S.far(m.at, s) < 12 then c = c + 1 end end
    if c == 0 or not H.shelter.at() then return end
    local had = s.doors + s.windows
    s.doors, s.windows = H.shelter.wear(s, c, seconds)
    if had > 0 and s.doors + s.windows <= 0 then vh.note{kind = "alarm", title = "Outbreak", seconds = 8, text = "Your shelter does not hold any longer. Out of here"} elseif had >= 40 and s.doors + s.windows < 40 then vh.notify("Outbreak: they are breaking in") end
  end
  function H.onFell(m)
    local r = H.run
    if not r or not r.camp or not m.mine then return end
    local area = S.area(m.at)
    local a = r.camp.areas[area] or {count = 0}
    r.camp.areas[area] = a
    if a.till and a.till > r.camp.day then return end
    a.count = a.count + 1
    if a.count >= CLEAR then
      a.count, a.till = 0, r.camp.day + 5
      r.camp.stats.areas = r.camp.stats.areas + 1
      vh.note{kind = "receipt", title = "Area cleared", seconds = 8, text = area .. ": quiet for five days"}
    end
    dirty = true
  end
  function M.tick(r)
    local d = r.ms - (r.tickedAt or r.ms)
    r.tickedAt = r.ms
    local minutes = d / MIN
    r.minute = r.minute + minutes
    H.body.pass(r, minutes)
    local reach, what = H.senses.you()              -- a shot counts four times as much as an engine
    r.camp.loud = math.max(0, math.min(100, r.camp.loud + (reach >= 40 and reach * d * (what == "shot" and 2.5e-6 or 6e-7) or 0) - minutes * 0.02))
    if not r.areaAt or r.ms - r.areaAt > 5000 then r.areaAt, r.area = r.ms, S.area() end
    local a = r.camp.areas[r.area or ""]
    r.late = r.camp.day >= 2
    local share, run, horde = M.press(r.camp.day, r.part or "day", r.camp.loud + (r.shelter and r.shelter.light and 15 or 0), a ~= nil and a.till ~= nil and a.till > r.camp.day, r.still)
    r.share, r.run = share, run
    if horde > 0 and H.cfg.hordes and not r.hordeDone and r.minute >= NIGHT + 40 then
      r.hordeDone = true
      if H.helped and H.helped("guard") then vh.notify("Outbreak: your guard has heard them early") end
      P.horde(r, math.min(horde, H.herd.cap()), H.helped and H.helped("guard") and 45000 or 15000, M.wave(r.camp.day) > 0)
    end
    if r.part == "night" then count(r, S.pos(S.me()), d / 1000) end
    setPart(r)
    if H.cfg.events then H.events.tick(r) end
    if H.run ~= r or r.ending then return end
    local game = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
    if math.abs(game - r.minute) > 4 then H.B.clock(math.floor(r.minute) // 60, math.floor(r.minute) % 60) end      -- somebody turned it, or it went on while the picture was dark
    P.mood(r)
    if dirty and vh.ticks() - savedAt > 10000 or vh.ticks() - savedAt > 60000 then M.save() end
    if r.minute >= END then return M.morning(r, "held") end
  end
  function M.line(r)
    local c = r.camp
    local name = ({day = "Day", evening = "Evening", night = "Night"})[r.part or "day"]
    local from, to = START[H.cfg.day], END
    return {left = "Outbreak, day " .. c.day, mid = name .. ", " .. H.senses.word(), right = string.format("%d:%02d", math.floor(r.minute) // 60, math.floor(r.minute) % 60), progress = math.max(0, math.min(1, (r.minute - from) / (to - from))), warn = r.horde ~= nil}
  end

  -- ---------------------------------------------------------------- the next morning
  -- how: "held" (awake through the night), "slept", "lost" (overwhelmed)
  function M.morning(r, how)
    if r.hold or r.ending then return end
    r.hold = "morning"
    local c = r.camp
    vh.after(0, function()
      local ok, err = pcall(function()
        vh.dim(1, 900, how == "lost" and "They have got you ..." or how == "slept" and "You sleep ..." or "The night is over ...")
        vh.wait(1100 * H.C.dark)
        if H.run ~= r then return end
        if how ~= "slept" and not P.empty(r, how) then return end
        if how == "slept" then P.sweepOut(r) if H.run ~= r then return end end
        r.hold = "morning"
        local facts, was = {}, H.bag.clean(c.store, 99)
        local hours = (END - r.minute) / 60 + 7
        local after = "The street is quiet"
        if how == "lost" then
          after = r.again and "That did not happen. The same day once more" or "Somebody dragged you to safety. A third of your supplies is gone"
        elseif how == "slept" then
          local s = r.shelter or {doors = 0, windows = 0}
          local doors, windows, inn, power = H.shelter.night{doors = s.doors, windows = s.windows, light = s.light, loud = c.loud, guards = H.helped and H.helped("guard") and 1 or 0, day = c.day, hard = H.hard(), dice = math.random(), quiet = r.still}
          s.doors, s.windows = doors, windows
          log("the night: power %.0f, %.0f got in", power, inn)
          if inn > 0 then
            local part = math.min(1 / 3, inn / 60)
            for k, v in pairs(c.store) do c.store[k] = v - math.floor(v * part + 0.5) end
            if H.sick.on() then r.sick = math.min(90, (r.sick or 0) + math.min(30, inn)) end
            after = "They got in. Some of your supplies are gone"
          elseif power > 0 then after = "They were at the door and did not get in" end
        end
        local again = r.again                       -- Film: that evening did not happen, so nobody has eaten and nothing was used up
        r.again = nil
        if not again then for k, v in pairs(H.body.after(r.body, hours, how ~= "held")) do r.body[k] = v end end
        if r.shelter and r.shelter.light and how == "slept" then r.body.sleep = 100 end
        if again then H.cast.clear() end
        for _, f in ipairs(again and {} or H.people.morning(r)) do facts[#facts + 1] = f end
        c.day, c.loud = c.day + 1, again and c.loud or math.floor(c.loud * 0.3)
        r.day, r.minute, r.part, r.still, r.horde, r.tickedAt = c.day, START[H.cfg.day], nil, nil, nil, nil
        if how == "lost" and r.shelter then P.home(r, r.shelter) if H.run ~= r then return end end
        local me = S.me()
        if me then
          local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) or 200
          local want = math.floor(most * (how == "lost" and 0.6 or how == "slept" and 0.9 or 0))
          if (n("ENTITY::GET_ENTITY_HEALTH", me) or 0) < want then n("ENTITY::SET_ENTITY_HEALTH", me, want, nil, false, false) end
        end
        H.B.clock(r.minute // 60, r.minute % 60)
        streets(c.day)
        setPart(r)
        if H.cfg.events then H.events.morning(r, again) end
        M.save()
        H.keep.better(c.day - 1, #c.people, c.stats.areas)
        vh.wait(500 * H.C.dark)
        if H.run ~= r then return end
        r.hold = nil
        vh.dim(0, 1200)
        local _, chapter = M.chapter(c.day)
        local s = r.shelter
        local lost = 0
        for k, v in pairs(was) do lost = lost + math.max(0, v - (c.store[k] or 0)) end
        table.insert(facts, 1, {"Chapter", chapter .. (M.wave(c.day) > M.wave(c.day - 1) and ", a new wave" or "")})
        table.insert(facts, 2, {"Shelter", s and string.format("doors %.0f, windows %.0f", s.doors, s.windows) or "none yet"})
        table.insert(facts, 3, {"Supplies lost", tostring(lost)})
        if (r.sick or 0) > 0 then table.insert(facts, 4, {"Infection", string.format("%.0f %%", r.sick)}) end
        while #facts > 6 do table.remove(facts) end
        vh.decide{title = "Day " .. c.day, text = after .. (r.news and ". " .. r.news or ""), facts = facts, confirm = "Go on", seconds = 40, on_answer = function() end}
      end)
      if not ok then log("the morning failed: %s", tostring(err)) if H.run == r then P.over("error", "Something went wrong. The campaign is kept.") end end
    end)
  end
  function M.sleep()
    local r = H.run
    if not r or not r.camp then return vh.notify("Outbreak: only in the campaign") end
    if r.hold or r.ending or r.search then return end
    if not r.shelter or not H.shelter.at() then return vh.notify("Outbreak: go to your shelter first") end
    if r.minute < EVENING then return vh.notify("Outbreak: you can sleep from 19:00 on") end
    local me = S.me()
    for _, m in ipairs(H.herd.list) do if m.up and m.at and (m.sees or S.far(m.at, S.pos(me)) < 12) then return vh.notify("Outbreak: not while they are here") end end
    M.morning(r, "slept")
  end
  function M.overwhelmed(r, why)                    -- below 15 % of your health, or the infection is through
    if r.hold or r.ending then return end
    r.camp.sick = r.sick or 0
    local what = M.lose(r.camp)
    r.sick = r.camp.sick
    log("overwhelmed (%s): %s", tostring(why or "hit"), what)
    if what == "over" then M.save() return P.over(why == "turned" and "turned" or "overwhelmed", "Your campaign is over ...") end
    if what == "again" then r.camp.day = r.camp.day - 1 r.sick = 0 r.again = true end      -- Film: the same day once more
    M.morning(r, "lost")
  end

  -- ---------------------------------------------------------------- the end for today
  function M.close(r, why)
    if why == "dead" and not r.camp.over then
      local what = M.lose(r.camp)                   -- a real death: the same price
      r.sick = r.camp.sick
      if what == "back" then r.camp.day, r.minute = r.camp.day + 1, START[H.cfg.day] elseif what == "again" then r.minute = START[H.cfg.day] end
    end
    M.save(r)
    H.quiet, H.dim, H.storm = nil, nil, nil
    looked = {}
  end
  function M.card(r, why)
    local c, b = r.camp, H.keep.best()
    H.keep.better(c.day - 1, #c.people, c.stats.areas)
    vh.decide{title = c.over and "Your campaign is over" or "Until next time", text = (c.over and "You lasted " .. (c.day - 1) .. " days. " or "The campaign is kept. ") .. "Clock, weather, streets, police, ammunition and health are as before.",
      facts = {{"Day", tostring(c.day)}, {"Undead beaten", tostring(c.stats.beaten)}, {"People safe", tostring(#c.people)}, {"Areas cleared", tostring(c.stats.areas)}, {"Best so far", b.days .. " days"}}, confirm = "Close", seconds = 40, on_answer = function() end}
  end
  return M
end
