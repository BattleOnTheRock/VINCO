-- Street race: what goes beyond a plain race. main.lua drives the race and calls in here; without this file (a menu that gives mods no
-- files) everything in main.lua still works.
--   kinds         time trial (your best time drives ahead of you as a white arrow, from checkpoint to checkpoint by its splits), elimination
--                 (as many cuts as rivals, whoever is last at one is out, the last cut is the finish), drift (points from angle, speed and
--                 length; a crash costs the drift you are in)
--   prizes        the sums stand in main.lua. Two prize races each game day, then for honour or for a stake: it is taken before the start,
--                 the winner gets it back twice, at night with police two and a half times. Or for the car itself
--   the eight     each has a car, a way to drive and a memory (store "mem"); a season is eight races, nine drivers, a table (store "league").
--                 Who has no place on the road gets a time worked out from the length, the skill and the driver
--   tracks        one line of text each: VINCO-TRACK;1;name;x,y,z;x,y,z; ...
-- return function(vh, R) -> the table main.lua calls. R: what main.lua shares.
return function(vh, R)
  local M = {}
  local cfg, n = R.cfg, R.n
  local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "street-race")
  local KINDS = {"race", "trial", "out", "drift"}
  local STAKES = {0, 100, 500, 1000, 2000, "car"}
  local PRIZE_RACES, BUY_BACK = 2, 2000
  for k, v in pairs({kind = 1, stake = 1}) do if cfg[k] == nil then cfg[k] = v end end
  if cfg.two == nil then cfg.two = true end
  if cfg.ghost == nil then cfg.ghost = true end
  cfg.night = cfg.night == true
  local function save() vh.store.set("cfg", cfg) end
  local function say(text) vh.notify("Street race: " .. text) end
  local function clamp(v, a, b) return v < a and a or v > b and b or v end

  -- ---------------------------------------------------------------------------------------------------- the eight
  -- pace: how much of the speed of the chosen skill; hard: how hard they push (added to the aggression)
  M.DRIVERS = {
    Vega = {car = "banshee", pace = 1.03, hard = 0, way = "clean and quick"},
    Duke = {car = "gauntlet4", pace = 0.99, hard = 0.2, way = "all power, late on the brakes"},
    Lola = {car = "elegy", pace = 1.01, hard = 0.1, way = "slides through every bend"},
    Santos = {car = "sultan", pace = 1.00, hard = -0.15, way = "waits for your mistake"},
    Birdie = {car = "comet7", pace = 1.04, hard = 0, way = "fast on the straights"},
    Knox = {car = "dominator7", pace = 0.98, hard = 0.3, way = "pushes"},
    Rosa = {car = "cometretro", pace = 0.97, hard = -0.1, way = "smooth and patient"},
    Flint = {car = "buffalo6", pace = 0.96, hard = 0.2, way = "takes every risk"},
  }
  local mem = vh.store.get("mem", {})              -- name -> {met, won, lost, last}: won and lost are yours
  local function known(name) mem[name] = mem[name] or {met = 0, won = 0, lost = 0}; return mem[name] end
  function M.profile(name)                       -- -> pace, what is added to the aggression, the car
    local d = M.DRIVERS[name]
    if not d then return end
    local m = mem[name]
    return d.pace + (math.random() - 0.5) * 0.02, d.hard + (m and m.last == "won" and 0.1 or 0), vh.find_model(d.car)      -- whoever lost to you last pushes harder
  end
  local WORDS = {
    won = {"%s: You got me last time. Not again.", "%s: I have been waiting for this one.", "%s: Last time was luck."},
    lost = {"%s: Back for more? Fine by me.", "%s: You know how this ends.", "%s: Try to keep up this time."},
  }
  local function greet(rivals)                    -- the one with the longest history has a word before the start
    local who, most = nil, 0
    for _, r in ipairs(rivals or {}) do
      local m = mem[r.name]
      if m and m.last and m.met > most and M.DRIVERS[r.name] then who, most = r.name, m.met end
    end
    if who then local l = WORDS[mem[who].last]; vh.notify(string.format(l[math.random(#l)], who)) end
  end
  local function remember(name, youWon)
    if not M.DRIVERS[name] then return end
    local m = known(name)
    m.met, m.last = m.met + 1, youWon and "won" or "lost"
    m[m.last] = m[m.last] + 1
    vh.store.set("mem", mem)
  end

  -- ---------------------------------------------------------------------------------------------------- the season
  local POINTS = {10, 8, 6, 5, 4, 3, 2, 1, 0}
  local RACES = 8
  local league = vh.store.get("league", {season = 1, race = 1, points = {}, titles = 0})
  local function table_()                        -- the nine, best first
    local list = {{name = "You", points = league.points.You or 0}}
    for name in pairs(M.DRIVERS) do list[#list + 1] = {name = name, points = league.points[name] or 0} end
    table.sort(list, function(a, b) if a.points ~= b.points then return a.points > b.points end return a.name < b.name end)
    return list
  end
  local function seasonRace(race, elapsed, place)    -- the nine by their time, points for each
    local all, there = {{name = "You", ms = elapsed}}, {}
    for _, r in ipairs(race.all or {}) do
      there[r.name] = true
      all[#all + 1] = {name = r.name, ms = r.out and math.huge or r.done and (r.ms or elapsed - 1) or elapsed * (1.02 + math.random() * 0.1)}
    end
    local speed = R.SKILLS[cfg.skill][2] * 0.55    -- what the drivers of this skill reach on average, with bends and traffic
    for name, d in pairs(M.DRIVERS) do
      if not there[name] then all[#all + 1] = {name = name, ms = race.metres / (speed * d.pace * (0.94 + math.random() * 0.12)) * 1000} end
    end
    table.sort(all, function(a, b) if a.ms ~= b.ms then return a.ms < b.ms end return a.name < b.name end)
    local yours = 1
    for i, d in ipairs(all) do
      league.points[d.name] = (league.points[d.name] or 0) + (POINTS[i] or 0)
      if d.name == "You" then yours = i end
    end
    vh.log(string.format("street race: season %d, race %d, you are %d of %d, first %s", league.season, league.race, yours, #all, all[1].name))
    say(string.format("season race %d of %d: place %d of %d, %d points", league.race, RACES, yours, #all, POINTS[yours] or 0))
    league.race = league.race + 1
    if league.race > RACES then
      local first = table_()[1]
      if first.name == "You" then league.titles = (league.titles or 0) + 1 end
      S.news(first.name == "You" and "A newcomer wins the street league" or first.name .. " wins the street league", {kind = "sport", big = true})
      vh.note{kind = "info", title = "Season over", text = first.name == "You" and "You win the street league. A new season begins with the next race." or first.name .. " wins the street league. A new season begins with the next race."}
      league = {season = league.season + 1, race = 1, points = {}, titles = league.titles, last = first.name}
    else S.news(all[1].name == "You" and "An unknown driver wins a race of the street league" or all[1].name .. " wins a race of the street league", {kind = "sport"}) end
    vh.store.set("league", league)
  end

  -- ---------------------------------------------------------------------------------------------------- prizes and stakes
  -- A new day has to be lived: 75 minutes of play since the last count began. Else a night in bed would bring two prizes more.
  local STAKES_WON, LIVED = 3, 4500
  local prizeDay = vh.store.get("prizeDay", {day = -1, count = 0})
  local lived = tonumber(vh.store.get("prizeLived", LIVED)) or LIVED
  vh.every(20000, function() if lived < LIVED and not vh.paused() then lived = lived + 20; vh.store.set("prizeLived", lived) end end)
  local function count()
    if prizeDay.day == S.day() or lived < LIVED then return end
    prizeDay, lived = {day = S.day(), count = 0, stakes = 0}, 0
    vh.store.set("prizeDay", prizeDay)
    vh.store.set("prizeLived", 0)
  end
  local function prizesLeft()
    if not cfg.two then return 99 end
    count()
    return math.max(0, PRIZE_RACES - prizeDay.count)
  end
  function M.won()                               -- a race has paid out prize money
    count()
    prizeDay.count = prizeDay.count + 1
    vh.store.set("prizeDay", prizeDay)
  end
  local function takeStake(race)
    local want = STAKES[cfg.stake]
    if race.pays or race.asked_stake or want == 0 then return end
    race.asked_stake = true
    count()
    if want ~= "car" and (prizeDay.stakes or 0) >= STAKES_WON then return say("you have won three stakes today, nobody bets against you any more: this one is for honour") end
    if want == "car" then
      if race.field ~= 1 then return say("nobody to race for the car: this one is for honour") end
      local m = mem[race.rivals[1].name]
      if m and m.grudge then return say(race.rivals[1].name .. " does not race you for a car any more: this one is for honour") end
      race.forCar = true
      return say("you race " .. race.rivals[1].name .. " for the car")
    end
    if race.kind == "trial" and not R.record(race.t, race.laps).best then return say("no best time to beat yet: this one is for honour") end
    if (race.kind == "race" or race.kind == "out") and race.field == 0 then return say("nobody to bet against: this one is for honour") end
    vh.after(0, function()
      if R.race() ~= race then return end
      local ok, why = vh.cash_take(want)
      if not ok then return say("no stake, this one is for honour: " .. tostring(why)) end
      vh.emit("untaxed", {amount = -want, what = "a stake"})      -- not spent yet: it comes back, or it is lost
      if R.race() ~= race then return R.owe(want, want) end      -- given up in the meantime
      race.stake = want
      say(string.format("your stake: $%d. The winner takes it twice", want))
    end)
  end

  -- ---------------------------------------------------------------------------------------------------- racing for the car
  local wonCar                                   -- {car, ped, mark, at, got}: a car a rival has lost to you
  local function release()
    if not wonCar then return end
    if wonCar.mark then vh.marker_remove(wonCar.mark) end
    vh.release(wonCar.car)
    if wonCar.ped then vh.delete(wonCar.ped) end
    wonCar = nil
  end
  local function takeCar(race, r)
    release()
    for i, x in ipairs(race.rivals or {}) do if x == r then table.remove(race.rivals, i) break end end
    if r.mark then vh.marker_remove(r.mark) end
    wonCar = {car = r.car, ped = r.ped, at = vh.ticks(), name = r.name}
    n("TASK::TASK_LEAVE_ANY_VEHICLE", r.ped, 0, 0)
    vh.after(6000, function() if wonCar and wonCar.ped == r.ped then n("TASK::TASK_WANDER_STANDARD", r.ped, 10.0, 0) end end)
    vh.after(45000, function() if wonCar and wonCar.ped == r.ped then vh.delete(r.ped); wonCar.ped = nil end end)
    wonCar.mark = vh.marker_add_for(r.car, "objective")
    if wonCar.mark then vh.marker_name(wonCar.mark, "Your new car") end
    say(r.name .. " leaves you the car. It is on the map")
  end
  local function loseCar(r)
    local car = R.car()
    if not car then return end
    vh.call{name = r.name, text = string.format("That car is mine now. Or do you buy it back for $%d?", BUY_BACK), yes = "Buy it back", no = "Hand it over", seconds = 30, on_answer = function(id)
      if id == "yes" then
        vh.after(0, function()
          local ok = vh.cash_take(BUY_BACK)
          if ok then vh.emit("expense", {from = "street-race", what = "the car, bought back", sum = BUY_BACK, kind = "car"}) return say("you keep the car") end
          say("you do not have it. " .. r.name .. " lets it go this once and will not forget it")
          known(r.name).grudge = true vh.store.set("mem", mem)
        end)
      elseif id == "no" then
        say("get out and leave it here")
        local tries = 0
        local t
        t = vh.every(1000, function()
          tries = tries + 1
          if R.car() and tries < 120 then return end
          vh.cancel(t)
          if not R.car() then n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", car, 2) end
        end)
      else known(r.name).grudge = true vh.store.set("mem", mem) say(r.name .. " will not forget that") end
    end}
  end
  vh.every(1000, function()
    if not wonCar then return end
    local inside = R.car() == wonCar.car
    if inside and not wonCar.got then
      wonCar.got = true
      if wonCar.mark then vh.marker_remove(wonCar.mark); wonCar.mark = nil end
    end
    local me = R.me()
    local far = me and n("ENTITY::DOES_ENTITY_EXIST", wonCar.car) and R.dist(R.pos3(me), R.pos3(wonCar.car)) or 999
    if not inside and (wonCar.got and far > 150 or vh.ticks() - wonCar.at > 600000) then release() end      -- the menu takes it away when nobody looks
  end)

  -- ---------------------------------------------------------------------------------------------------- from the press to the start
  local seasonNext = false                       -- the next start is a race of the season
  function M.begin(race, metres)                 -- a race has been set up; -> how many rivals it wants
    race.kind, race.metres = KINDS[cfg.kind] or "race", metres
    if seasonNext then race.season, race.kind, seasonNext = true, "race", false end
    local want = cfg.rivals
    if race.kind == "trial" or race.kind == "drift" then want = 0
    elseif race.kind == "out" then want = math.max(2, want)
    elseif race.season then want = math.max(1, want) end
    if race.pays and (race.kind == "trial" or race.kind == "drift") then race.pays = false end
    if race.pays and prizesLeft() == 0 then race.pays = false; say("two prize races today, that is all. This one is for honour or for your stake") end
    if not race.pays and STAKES[cfg.stake] == "car" and race.kind == "race" and not race.season then want = 1 end
    race.night = cfg.night and (S.hour() >= 21 or S.hour() < 5)
    return want
  end
  function M.blocked() return vh.mission and vh.mission() == true end
  function M.lined(race) greet(race.rivals) end  -- the rivals stand behind you
  function M.go(race)
    race.all = {table.unpack(race.rivals or {})}
    if race.kind == "drift" then race.drift = {points = 0, run = 0, time = 0, pause = 0} end
    if race.kind == "out" and race.field > 0 then
      local total = race.laps * (#race.t.cps - 1)
      race.cuts = {}
      for i = 1, race.field - 1 do race.cuts[i] = math.floor(total * i / race.field + 0.5) end
    end
    if race.night then race.policeAt = 0.3 + math.random() * 0.4 end
    takeStake(race)
  end

  -- ---------------------------------------------------------------------------------------------------- on the way
  local function passed(race, i, lap) return (lap - 1) * (#race.t.cps - 1) + i - 2 end
  local function best(race)                      -- your best time as an arrow on the road
    local r = R.record(race.t, race.laps)
    if not cfg.ghost or not r.splits or race.kind == "drift" then return end
    local cps, e = race.t.cps, vh.ticks() - race.start
    local k = race.ghost or 1
    while r.splits[k + 1] and r.splits[k + 1] <= e do k = k + 1 end
    race.ghost = k
    local from, to = r.splits[k], r.splits[k + 1]
    if not to then return end                    -- through the finish already
    local a, b = cps[(k - 1) % #cps + 1], cps[k % #cps + 1]
    local f = to > from and (e - from) / (to - from) or 0
    vh.draw_arrow3d(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f + 0.4, a.h, {size = 0.9, style = "arrow", color = "white", opacity = 0.75})
  end
  local function cut(race, g)                    -- somebody is last at this one; -> true: it was you
    local worst, far, out = nil, nil, nil
    for i, r in ipairs(race.rivals) do
      if r.out then out = i break end            -- off the road already: that counts as out
      local d = r.done and -1 or R.left(r.i, r.lap, R.pos3(r.car))
      if not far or d > far then worst, far = i, d end
    end
    table.remove(race.cuts, 1)
    if not out and (not far or R.left(race.i, race.lap, g) >= far) then return true end
    local r = table.remove(race.rivals, out or worst)
    r.out = true
    R.gone(r, true)
    say(string.format("%s is out, %d of you left", r.name, #race.rivals + 1))
  end
  local function police(race)
    race.policeAt = nil
    local ped = R.me()
    local id = "race-" .. S.minute()
    vh.emit("offence", {id = id, from = "street-race", what = "Street race at night", grade = 2, seen = "witness", evidence = 40, fine = 500, area = S.area(), day = S.day()})
    if ped and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) == 0 then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 1) end
    say("somebody has called the police. Lose them or keep racing")
  end
  function M.step(race, g)                       -- each frame of a race; -> a text: it ends here
    best(race)
    if race.cuts and race.cuts[1] and vh.ticks() >= (race.cutLook or 0) then
      race.cutLook = vh.ticks() + 200
      local lead = passed(race, race.i, race.lap)
      for _, r in ipairs(race.rivals) do if not r.out then lead = math.max(lead, r.done and 1e9 or passed(race, r.i, r.lap)) end end
      if lead >= race.cuts[1] and cut(race, g) then
        for _, r in ipairs(race.rivals) do remember(r.name, false) end
        return string.format("Street race: you were last. Out at place %d of %d", #race.rivals + 1, race.field + 1)
      end
    end
    if race.policeAt and passed(race, race.i, race.lap) / (race.laps * (#race.t.cps - 1)) >= race.policeAt then police(race) end
  end
  function M.sample(race, s)                     -- four times a second, with the angle between the way and the nose
    local d = race.drift
    if not d then return end
    if s.before - s.speed > 7 then d.run, d.time, d.pause = 0, 0, 0 return end      -- a crash
    if s.slip > 15 and s.slip < 110 and s.speed > 7 then
      d.time, d.pause = d.time + s.seconds, 0
      d.run = d.run + s.slip * s.speed / 10 * s.seconds * math.min(3, 1 + d.time / 2)
    elseif d.run > 0 then
      d.pause = d.pause + s.seconds
      if d.pause >= 0.7 then d.points, d.run, d.time, d.pause = d.points + d.run, 0, 0, 0 end      -- driven out clean: it counts
    end
  end
  local MEDALS = {{800, "gold"}, {400, "silver"}, {150, "bronze"}}      -- points for each kilometre
  local function medal(points, metres) for _, m in ipairs(MEDALS) do if points / (metres / 1000) >= m[1] then return m[2] end end end
  function M.left(race)                          -- what stands on the left of the line at the top; nil: the split
    if race.drift then
      local d = race.drift
      if d.run <= 0 then return string.format("Drift %d", math.floor(d.points)) end
      return string.format("Drift %d  +%d x%.1f", math.floor(d.points), math.floor(d.run), math.min(3, 1 + d.time / 2))
    elseif race.cuts and #race.rivals > 0 then
      local at = race.cuts[1]
      return at and string.format("Next cut in %d CP", math.max(0, at - passed(race, race.i, race.lap))) or "The last cut is the finish"
    end
  end

  -- ---------------------------------------------------------------------------------------------------- the end
  local function settle(race, won)
    if race.stake then
      local pot = math.floor(race.stake * (won and (race.night and 2.5 or 2) or 0))
      if won then
        R.owe(pot, race.stake)
        count()
        prizeDay.stakes = (prizeDay.stakes or 0) + 1
        vh.store.set("prizeDay", prizeDay)
        say(string.format("you win the stake: $%d", pot - race.stake))
      else
        vh.emit("expense", {from = "street-race", what = "a stake", sum = race.stake, free = true})
        say(string.format("your stake of $%d is gone", race.stake))
      end
      race.stake = nil
    end
  end
  function M.finish(race, elapsed, place, better)    -- through the finish. better: a new best time
    for _, r in ipairs(race.all or {}) do remember(r.name, r.out or not r.done) end
    local won = race.field > 0 and place == 1
    if race.kind == "trial" then won = better
    elseif race.kind == "drift" then
      local d = race.drift
      d.points, d.run = math.floor(d.points + d.run), 0
      local r = R.record(race.t, race.laps, true)
      local m, was = medal(d.points, race.metres), r.drift
      won = m == "gold" or m == "silver"
      if d.points > (was or 0) then r.drift = d.points end
      local old = was and was >= d.points
      say(m and (old and string.format("%d drift points, %s. Your best: %d", d.points, m, was) or string.format("%d drift points, %s. Your best here", d.points, m))
        or old and string.format("%d drift points. Your best: %d", d.points, was) or string.format("%d drift points. Your best here", d.points))
    end
    settle(race, won)
    if race.forCar and race.all[1] then
      race.forCar = nil
      if won and not race.all[1].out then takeCar(race, race.all[1]) elseif not won then loseCar(race.all[1]) end
    end
    if race.season then seasonRace(race, elapsed, place) end
  end
  function M.broken(race)                        -- given up, out, dead, out of the car: a stake is gone
    settle(race, false)
    race.forCar = nil
  end
  function M.stop(race)                          -- the part goes off: that is nobody's fault, the stake comes back
    if race and race.stake then R.keep(race.stake) race.stake = nil end
    release()
  end

  -- ---------------------------------------------------------------------------------------------------- tracks as text
  local FILE = "race-tracks.txt"
  local function toText(t)
    local out = {"VINCO-TRACK", "1", (t.name:gsub("[;%c]", " "))}
    for _, c in ipairs(t.cps) do out[#out + 1] = string.format("%.1f,%.1f,%.1f", c.x, c.y, c.z) end
    return table.concat(out, ";")
  end
  local function fromText(line)                  -- -> a track; nil: it is none. Every number is looked at: the text may come from anybody
    local name, rest = line:match("^%s*VINCO%-TRACK;1;([^;%c]*);([%d%-%.,;%s]+)$")
    if not name then return end
    local cps = {}
    for part in rest:gmatch("[^;]+") do
      local x, y, z = part:match("^%s*(%-?%d+%.?%d*),(%-?%d+%.?%d*),(%-?%d+%.?%d*)%s*$")
      x, y, z = tonumber(x), tonumber(y), tonumber(z)
      if not z or math.abs(x) > 20000 or math.abs(y) > 20000 or math.abs(z) > 3000 or #cps >= R.MAX_CPS then return end
      local last = cps[#cps]
      if last and (R.dist(last, {x = x, y = y, z = z}) > 1500 or R.dist(last, {x = x, y = y, z = z}) < 1) then return end
      cps[#cps + 1] = {x = x + 0.0, y = y + 0.0, z = z + 0.0}
    end
    if #cps < 3 then return end
    for i = 1, #cps - 1 do cps[i].h = R.headingTo(cps[i], cps[i + 1]) end
    cps[#cps].h = cps[#cps - 1].h
    name = name:sub(1, 40)
    return {name = name:find("%S") and name or "Track", cps = cps}
  end
  local function add(text)                       -- -> how many are new
    local tracks, have, new = R.tracks(), {}, 0
    for _, t in ipairs(tracks) do have[toText(t):match("^[^;]*;[^;]*;[^;]*;(.*)")] = true end
    for line in (text .. "\n"):gmatch("(.-)\r?\n") do
      local t = #tracks < R.MAX_TRACKS and #line < 8000 and fromText(line) or nil
      local key = t and toText(t):match("^[^;]*;[^;]*;[^;]*;(.*)")
      if t and not have[key] then have[key] = true; tracks[#tracks + 1] = t; new = new + 1 end
    end
    if new > 0 then R.saveTracks() end
    return new
  end
  local function writeTracks()
    local out = {"# Tracks of the mod Street race, one in each line. Give the file to a friend, or put theirs into the folder of the mod."}
    for _, t in ipairs(R.tracks()) do out[#out + 1] = toText(t) end
    if #out == 1 then return say("no track yet") end
    local ok, why = pcall(vh.write_file, FILE, table.concat(out, "\n") .. "\n")
    say(ok and string.format("%d tracks written to %s in the folder of the mod", #out - 1, FILE) or "the file cannot be written: " .. tostring(why))
  end
  local function readTracks()
    local text = vh.read_file(FILE)
    if not text then return say("there is no " .. FILE .. " in the folder of the mod") end
    local new = add(text)
    say(new > 0 and new .. " new tracks" or "no new track in " .. FILE)
  end

  -- ---------------------------------------------------------------------------------------------------- the page
  function M.pageKind(page)
    page:section("Kind of race")
    page:choice("What you drive", {"A race", "Time trial", "Elimination", "Drift"}, cfg.kind, function(i) cfg.kind = i; save() end)
    page:help("Time trial: alone against your own best time. Elimination: whoever is last at a cut is out. Drift: points for angle, speed and length; a crash costs the drift you are in.")
    page:status("Most drift points here", function()
      local t = R.tracks()[R.pick()]
      local r = t and R.record(t, R.lapsOf(t))
      return r and r.drift and tostring(r.drift) or "-"
    end)
    page:toggle("Your best time drives along", cfg.ghost, function(v) cfg.ghost = v; save() end)
    page:help("As a white arrow, from checkpoint to checkpoint.")
  end
  function M.pagePrizes(page)
    page:toggle("Two prize races each game day", cfg.two, function(v) cfg.two = v; save() end)
    page:help("After two races with prize money the others are for honour or for your stake. Off: every race can pay.")
    page:info("A new day counts once you have played for 75 minutes since the last one. After three stakes won in a day nobody bets against you.")
    page:status("Prize races left today", function() return cfg.prizes and (cfg.two and tostring(prizesLeft()) or "no limit") or "-" end)
    page:choice("Without prize money you race for", {"Honour", "$100", "$500", "$1,000", "$2,000", "The car"}, cfg.stake, function(i) cfg.stake = i; save() end)
    page:help("The stake is taken at the start; the winner gets it back twice. Time trial: a new best time wins, drift: silver. Giving up loses it. The car: one rival, the winner gets the other's car; you can buy yours back for $2,000.")
  end
  function M.pageLeague(page)
    page:section("The street league")
    page:status("Season of the league", function() return string.format("%d, race %d of %d%s", league.season, league.race, RACES, (league.titles or 0) > 0 and ", " .. league.titles .. " won" or "") end)
    page:action("Next race of the season", function()
      seasonNext = true
      R.start()
      seasonNext = false
    end)
    page:help("On the track chosen below. Eight rivals with a car and a way of their own, eight races, points for each. Whoever has no place on the road gets a time all the same.")
    for i = 1, 9 do
      page:status(i .. ".", function()
        local d = table_()[i]
        local m = mem[d.name]
        return d.name .. ", " .. d.points .. " points" .. (m and m.met > 0 and string.format(" (you %d : %d)", m.won, m.lost) or "")
      end)
    end
    page:choice("Look at a rival", R.NAMES, M.look or 1, function(i) M.look = i end)
    page:status("Car and way to drive", function()
      local d = M.DRIVERS[R.NAMES[M.look or 1]]
      return d.car .. "  ·  " .. d.way
    end)
    page:action("Begin a new season", function()
      league = {season = league.season + 1, race = 1, points = {}, titles = league.titles}
      vh.store.set("league", league)
      say("a new season begins")
    end)
  end
  function M.pageShare(page)
    page:section("Share tracks (in testing)")
    page:action("Write all tracks to a text file", writeTracks)
    page:action("Read tracks from the text file", readTracks)
    page:help("race-tracks.txt in the folder of the mod. In Better Life it is written to better-life and read from better-life\\parts\\street-race.")
    page:action("Type or paste one track", function()
      vh.ask_text("Track as text", "", function(text) local k = add(text) say(k > 0 and "the track is in your list" or "that is no track, or you have it already") end)
    end)
  end
  function M.pageNight(page)
    page:toggle("Night races bring the police (in testing)", cfg.night, function(v) cfg.night = v; save() end)
    page:help("From nine in the evening to five: somewhere on the way somebody calls the police, and you get a star. A stake you win is paid two and a half times.")
  end
  return M
end
