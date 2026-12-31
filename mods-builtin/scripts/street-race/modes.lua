-- Street race: what goes beyond a plain race. main.lua drives the race and calls in here; without this file (a menu that gives mods no
-- files) everything in main.lua still works.
--   kinds         time trial (your best time drives ahead of you as a white arrow, from checkpoint to checkpoint by its splits), elimination
--                 (as many cuts as rivals, whoever is last at one is out, the last cut is the finish), drift (points from angle, speed and
--                 length; a crash costs the drift you are in)
--   prizes        the sums stand in main.lua. Two prize races each game day, then for honour or for a stake: it is taken before the start,
--                 the winner gets it back twice, at night with police two and a half times; with fair opponents the gain goes by "How good". Or for the car itself
--   the eight     each has a car, a way to drive and a memory (store "mem"); a season is eight races, nine drivers, a table (store "league").
--                 Who has no place on the road gets a time worked out from the length, the skill and the driver
--                 Each has a temper: it decides how they take a defeat, how they drive after it, and whether they ask for a rematch
--   Beto          brings the people together: a contact on the phone. He calls when somebody is at a start near you, and stands beside the
--                 line himself. How high the stakes are goes by his word on you (store "beto"), one for each of the two characters
--   the stake     lies in the store "away" while you race. A mission, an arrest, the part switched off: it comes back at once. After a load
--                 it comes back when the wallet is the one it was taken from; an older save has it in the wallet already
--   tracks        one line of text each: VINCO-TRACK;1;name;x,y,z;x,y,z; ...
-- return function(vh, R) -> the table main.lua calls. R: what main.lua shares.
return function(vh, R)
  local M = {}
  local cfg, n = R.cfg, R.n
  local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "street-race")
  local F = load(vh.read_file("free.lua"), "=free")()(vh, S)
  local KINDS = {"race", "trial", "out", "drift"}
  local STAKES = {0, 100, 500, 1000, 2000, "car"}
  local PRIZE_RACES, BUY_BACK = 2, 2000
  for k, v in pairs({kind = 1, stake = 1}) do if cfg[k] == nil then cfg[k] = v end end
  if cfg.two == nil then cfg.two = true end
  if cfg.ghost == nil then cfg.ghost = true end
  for _, k in ipairs({"again", "invite", "beto"}) do if cfg[k] == nil then cfg[k] = true end end
  cfg.night = cfg.night == true
  local function save() vh.store.set("cfg", cfg) end
  local function say(text) vh.notify("Street race: " .. text) end
  local function clamp(v, a, b) return v < a and a or v > b and b or v end
  local function who() local p = R.me() return string.format("%X", p and vh.model_key(p) or 0) end      -- Jason or Lucia
  M.minute = S.minute
  function M.free(at) return (F.at(at, false, 4)) end      -- a place on the grid: four metres are enough beside a car that stands in line
  function M.hidden(at)                          -- nobody sees what happens there: far off, and not in the picture
    local me = R.me()
    local far = me and at and S.far(R.pos3(me), at) or 0
    return far > (vh.has("world_to_screen") and 120 or 300) and not S.seen(at)
  end
  local function worth(skill) return cfg.fair and R.X and R.X.worth(skill or cfg.skill) or 1 end      -- fair opponents: what "How good" pays
  local function most() return math.floor(2000 * worth()) end      -- the highest stake anybody puts against you

  -- ---------------------------------------------------------------------------------------------------- the eight
  -- pace: how much of the speed of the chosen skill; hard: how hard they push (added to the aggression)
  M.DRIVERS = {
    Vega = {car = "banshee", pace = 1.03, hard = 0, way = "clean and quick", temper = "fair"},
    Duke = {car = "gauntlet4", pace = 0.99, hard = 0.2, way = "all power, late on the brakes", temper = "proud"},
    Lola = {car = "elegy", pace = 1.01, hard = 0.1, way = "slides through every bend", temper = "cheerful"},
    Santos = {car = "sultan", pace = 1.00, hard = -0.15, way = "waits for your mistake", temper = "cold"},
    Birdie = {car = "comet7", pace = 1.04, hard = 0, way = "fast on the straights", temper = "cheerful"},
    Knox = {car = "dominator7", pace = 0.98, hard = 0.3, way = "pushes", temper = "hot"},
    Rosa = {car = "cometretro", pace = 0.97, hard = -0.1, way = "smooth and patient", temper = "fair"},
    Flint = {car = "buffalo6", pace = 0.96, hard = 0.2, way = "takes every risk", temper = "hot"},
  }
  -- What a temper does after a defeat: pace and hard are added in the next race, ask is how often in a hundred they want a rematch at once.
  local TEMPER = {
    fair = {text = "Fair, shakes your hand either way", pace = 0, hard = 0.05, ask = 20},
    proud = {text = "Proud, wants the last word", pace = 0.01, hard = 0.1, ask = 60, twice = true},
    cheerful = {text = "Cheerful, here for the fun of it", pace = 0, hard = 0, ask = 35},
    cold = {text = "Cold, learns from every defeat", pace = 0.02, hard = 0, ask = 15},
    hot = {text = "Hot-headed, takes a defeat personally", pace = -0.01, hard = 0.25, ask = 55},
  }
  local mem = vh.store.get("mem", {})              -- name -> {met, won, lost, last, track, gap, day, run}: won and lost are yours
  local function known(name) mem[name] = mem[name] or {met = 0, won = 0, lost = 0}; return mem[name] end
  function M.profile(name, fair)                 -- -> pace, what is added to the aggression, the car. fair: how earlier races went makes nobody faster
    local d = M.DRIVERS[name]
    if not d then return end
    local m, t = mem[name], TEMPER[d.temper]
    local sore = m and m.last == "won"             -- lost to you last time: now their temper shows
    return d.pace + (math.random() - 0.5) * 0.02 + (sore and not fair and t.pace or 0), d.hard + (sore and t.hard or 0), vh.find_model(d.car)
  end
  local WORDS = {                                 -- won: you beat them last time
    fair = {won = {"%s: Good race last time. Let us see about this one."}, lost = {"%s: You were close. Try the outside line."}},
    proud = {won = {"%s: You got me last time. Not again.", "%s: Last time was luck."}, lost = {"%s: You know how this ends."}},
    cheerful = {won = {"%s: You again! Now it gets interesting."}, lost = {"%s: Back for more? Fine by me."}},
    cold = {won = {"%s: I have been waiting for this one."}, lost = {"%s: Same mistakes as last time, I hope."}},
    hot = {won = {"%s: Stay out of my way today."}, lost = {"%s: Try to keep up this time."}},
  }
  local function greet(rivals)                    -- the one with the longest history has a word before the start
    local who, most = nil, 0
    for _, r in ipairs(rivals or {}) do
      local m = mem[r.name]
      if m and m.last and m.met > most and M.DRIVERS[r.name] then who, most = r.name, m.met end
    end
    if who then
      local words = WORDS[M.DRIVERS[who].temper]
      local l = words[mem[who].last] or words.won
      vh.notify(string.format(l[math.random(#l)], who))
    end
  end
  local function remember(name, youWon, race, gap)      -- gap: seconds they were through before you, where that is known
    if not M.DRIVERS[name] then return end
    local m = known(name)
    local is = youWon and "won" or "lost"
    m.run = m.last == is and (m.run or 1) + 1 or 1      -- how often in a row
    m.met, m.last = m.met + 1, is
    m[is] = m[is] + 1
    m.track, m.gap, m.day = race.t.name, gap and math.floor(gap * 10 + 0.5) / 10 or nil, S.day()
    vh.store.set("mem", mem)
  end
  local function lastRace(name)                   -- in words, for the page
    local m = mem[name]
    if not m or not m.last then return "You have not met yet" end
    if not m.track then return m.last == "won" and "You beat them" or "They beat you" end
    local days = math.max(0, S.day() - (tonumber(m.day) or S.day()))
    local when = days == 0 and "today" or days == 1 and "yesterday" or days .. " days ago"
    if m.last == "won" then return string.format("You beat them on %s, %s", m.track, when) end
    return m.gap and string.format("They beat you on %s by %.1f s, %s", m.track, m.gap, when) or string.format("They beat you on %s, %s", m.track, when)
  end
  local function between(name)                    -- what stands between you two
    local m = mem[name]
    if m and m.grudge then return "You owe them a car. No race for a car until you have paid" end
    if not m or m.met == 0 then return "Nothing yet" end
    if (m.run or 1) >= 3 then return m.last == "won" and "They have had enough of losing to you" or "They do not take you seriously any more" end
    return m.last == "won" and "They want to beat you" or "They think they are faster"
  end

  -- ---------------------------------------------------------------------------------------------------- Beto, who brings them together
  local NAME, FAR = "Beto", 5000
  local beto = vh.store.get("beto", {})             -- character -> {name = 0..100, why = {{text, by}, ...}}
  local function word()                            -- what he thinks of whoever plays
    local k = who()
    if type(beto[k]) ~= "table" then beto[k] = {name = 50, why = {}} end
    beto[k].name, beto[k].why = tonumber(beto[k].name) or 50, type(beto[k].why) == "table" and beto[k].why or {}
    return beto[k]
  end
  local function thinks(by, text)
    local w = word()
    w.name = clamp(w.name + by, 0, 100)
    table.insert(w.why, 1, {text = text, by = by})
    w.why[4] = nil
    vh.store.set("beto", beto)
  end
  local function sum() local v = word().name return math.floor((v < 35 and 100 or v < 60 and 500 or v < 80 and 1000 or 2000) * worth()) end      -- the stakes he trusts you with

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
  local function stillDrives(race, r, elapsed)    -- the time of somebody who is not through yet. Fair: by their own way so far, not by yours
    if not r.plan or not n("ENTITY::DOES_ENTITY_EXIST", r.car) then return elapsed * (1.02 + math.random() * 0.1) end
    local cps, round = race.t.cps, 0
    for i = 2, #cps do round = round + R.dist(cps[i - 1], cps[i]) end
    local rest = R.dist(R.pos3(r.car), cps[r.i]) + (race.laps - r.lap) * round
    for i = r.i + 1, #cps do rest = rest + R.dist(cps[i - 1], cps[i]) end
    return math.max(elapsed + 1, R.X.time(r.plan, elapsed, race.metres, rest))
  end
  local function seasonRace(race, elapsed, place)    -- the nine by their time, points for each
    local all, there = {{name = "You", ms = elapsed}}, {}
    for _, r in ipairs(race.all or {}) do
      there[r.name] = true
      all[#all + 1] = {name = r.name, ms = r.out and math.huge or r.done and (r.ms or elapsed - 1) or stillDrives(race, r, elapsed)}
    end
    local speed = R.SKILLS[race.skill or cfg.skill][2] * 0.55    -- what the drivers of this skill reach on average, with bends and traffic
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
  -- Counted every 20 seconds, written every five minutes, when the day is full and when the part goes off: until 2026-12-26 each
  -- count was written, three times a minute for 75 minutes, and each one writes the store of the whole bundle.
  local livedKept = lived
  local function keepLived() if lived ~= livedKept then livedKept = lived; vh.store.set("prizeLived", lived) end end
  vh.every(20000, function()
    if lived >= LIVED or vh.paused() then return end
    lived = lived + 20
    if lived >= LIVED or lived - livedKept >= 300 then keepLived() end
  end)
  local function count()
    if prizeDay.day == S.day() or lived < LIVED then return end
    prizeDay, lived = {day = S.day(), count = 0, stakes = 0}, 0
    vh.store.set("prizeDay", prizeDay)
    keepLived()
  end
  local function prizesLeft()
    if not cfg.two then return 99 end
    count()
    return math.max(0, PRIZE_RACES - prizeDay.count)
  end
  function M.share()                             -- fair opponents, the two of the day switched off: each further one pays half of the one before
    count()
    return prizeDay.count < PRIZE_RACES and 1 or 0.5 ^ (prizeDay.count - PRIZE_RACES + 1)
  end
  local function betWon()                        -- a stake or a car: three in a day
    count()
    prizeDay.stakes = (prizeDay.stakes or 0) + 1
    vh.store.set("prizeDay", prizeDay)
  end
  function M.won()                               -- a race has paid out prize money
    count()
    prizeDay.count = prizeDay.count + 1
    vh.store.set("prizeDay", prizeDay)
  end
  local away = vh.store.get("away", {})             -- character -> {sum, cash}: the stake that is out, and the wallet without it
  local function out(race, cash)
    away[race.who] = race.stake and {sum = race.stake, cash = cash or vh.cash()} or nil
    vh.store.set("away", away)
  end
  local function lookBack(tries)                    -- after a load or a new start: was a stake still out?
    local k = who()
    local a = away[k]
    local race = R.race()
    if type(a) ~= "table" or race and race.stake then return end
    local cash, sum_ = vh.cash(), math.tointeger(tonumber(a.sum))
    if not cash then if tries < 5 then vh.after(3000, function() lookBack(tries + 1) end) end return end
    away[k] = nil
    vh.store.set("away", away)
    if cash == a.cash and sum_ and sum_ > 0 and sum_ <= 2000 then
      R.owe(sum_, sum_)
      say(string.format("the race broke off, your stake of $%d comes back", sum_))
    else vh.log("street race: a stake was out, but this wallet is another one: it has it already") end
  end
  vh.after(6000, function() lookBack(1) end)
  local function takeStake(race)
    local want = race.bet or STAKES[cfg.stake]
    if race.pays or race.asked_stake or want == 0 then return end
    race.asked_stake = true
    count()
    if (prizeDay.stakes or 0) >= STAKES_WON then return say("you have won three stakes today, nobody bets against you any more: this one is for honour") end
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
      vh.emit("untaxed", {from = "street-race", amount = -want, what = "a stake", t = S.minute()})      -- not spent yet: it comes back, or it is lost
      if R.race() ~= race then return R.owe(want, want) end      -- given up in the meantime
      race.stake, race.staked, race.who = want, want, who()
      out(race)
      -- a stake against one certain rival is theirs as well; the others pay by how good they are
      local odds = race.fair and race.field > 0 and not race.bet and worth(race.skill) or 1
      race.gain = math.floor(want * (race.night and 1.5 or 1) * odds)
      say(odds < 1 and string.format("your stake: $%d. Win, and you get it back with $%d more", want, race.gain)
        or string.format("your stake: $%d. The winner takes it twice", want))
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
          if ok then vh.emit("expense", {from = "street-race", what = "the car, bought back after a race", sum = BUY_BACK, kind = "car", t = S.minute()}) return say("you keep the car") end
          say("you do not have it. " .. r.name .. " lets it go this once and will not forget it")
          known(r.name).grudge = true vh.store.set("mem", mem)
        end)
      elseif id == "no" then
        say("get out and leave it here")
        local tries, world = 0, M.world
        local t
        t = vh.every(1000, function()
          tries = tries + 1
          if world ~= M.world then return vh.cancel(t) end      -- a load: that car is not the same any more
          if R.car() and tries < 120 then return end
          vh.cancel(t)
          if not R.car() then
            n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", car, 2)
            local at, key = n("ENTITY::GET_ENTITY_COORDS", car, true), vh.has("model_key") and vh.model_key(car) or nil
            if at and key then vh.emit("car_lost", {from = "street-race", key = tostring(key), at = {x = at.x, y = at.y, z = at.z}, to = r.name}) end      -- was it yours? Then it is off your list
          end
        end)
      else known(r.name).grudge = true vh.store.set("mem", mem) say(r.name .. " will not forget that") end
    end}
  end
  local function payDebt(name)                    -- the way back to somebody you owe a car
    if not (mem[name] and mem[name].grudge) then return say("you owe " .. name .. " nothing") end
    vh.after(0, function()
      local ok, why = vh.cash_take(BUY_BACK)
      if not ok then return say("not paid: " .. tostring(why)) end
      mem[name].grudge = nil
      vh.store.set("mem", mem)
      vh.emit("expense", {from = "street-race", what = "a car owed to " .. name, sum = BUY_BACK, kind = "car", t = S.minute()})
      say(name .. " takes the $" .. BUY_BACK .. " and shakes your hand. You can race for cars again")
    end)
  end
  local function crewDebts()                      -- somebody of your crew is not in the list of rivals, and is owed as well
    local list, listed = {}, {}
    for _, name in ipairs(R.NAMES) do listed[name] = true end
    for name, m in pairs(mem) do if not listed[name] and type(m) == "table" and m.grudge then list[#list + 1] = name end end
    table.sort(list)
    return list
  end
  local function payFrom(name)                    -- the row on the page: the rival you look at, else somebody of your crew
    local other = not (mem[name] and mem[name].grudge) and crewDebts()[1]
    if not other then return payDebt(name) end
    vh.decide{title = other, text = "You owe them a car. No race for a car until you have paid", confirm = "Pay $" .. BUY_BACK, on_answer = function(id) if id == "yes" then payDebt(other) end end}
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
  local meet                                     -- the next start is one with a certain rival: {names, bet, invited}
  function M.begin(race, metres)                 -- a race has been set up; -> how many rivals it wants
    race.kind, race.metres = KINDS[cfg.kind] or "race", metres
    if seasonNext then race.season, race.kind, seasonNext = true, "race", false end
    local want = cfg.rivals
    if meet then
      race.kind, race.only, race.bet, race.invited, want = "race", meet.names, meet.bet, meet.invited, #meet.names
      if race.bet > 0 then race.pays = false end
      meet = nil
    end
    if race.kind == "trial" or race.kind == "drift" then want = 0
    elseif race.kind == "out" then want = math.max(2, want)
    elseif race.season then want = math.max(1, want) end
    if race.pays and (race.kind == "trial" or race.kind == "drift") then race.pays = false end
    if race.pays and prizesLeft() == 0 then race.pays = false; say("two prize races today, that is all. This one is for honour or for your stake") end
    if not race.pays and not race.bet and STAKES[cfg.stake] == "car" and race.kind == "race" and not race.season then want = 1 end
    race.night = cfg.night and (S.hour() >= 21 or S.hour() < 5)
    return want
  end
  function M.blocked() return vh.mission and vh.mission() == true end
  function M.lined(race) greet(race.rivals) end  -- the rivals stand behind you
  function M.over(race)                          -- however it ended
    if race.beto then S.leave(race.beto, "done") race.beto = nil end
  end
  local PEOPLE = {"a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00"}
  local function stand(race)                     -- Beto beside the line, before you are there, and where nobody looks
    if not cfg.beto or race.beto or race.state ~= "to_start" or race.want == 0 or vh.paused() or S.room() == 0 then return end
    local me, a = R.me(), race.t.cps[1]
    if not me or not a or R.dist(R.pos3(me), a) > 150 then return end
    local h = math.rad(R.headingTo(a, race.t.cps[2]))
    local at = S.beside(a, nil, math.deg(h), 7)      -- to the right of the first arrow
    if S.seen(at) or not F.at(at) then return end
    local q = S.person{model = beto.look and {beto.look, PEOPLE[1], PEOPLE[2]} or S.passer(80) or PEOPLE, at = at, heading = h + math.pi / 2, pose = "arms", name = NAME, stay = 300000}
    if not q then return end
    if R.race() ~= race then return S.leave(q, "done") end
    race.beto = q
    if not beto.look then beto.look = S.keep(q.ped); vh.store.set("beto", beto) end      -- the same man from now on
  end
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
    vh.after(5000, function() if R.race() == race then M.over(race) end end)      -- he has seen you off
  end

  -- ---------------------------------------------------------------------------------------------------- once a second: what calls a race off
  M.world = 0                                    -- grows with each load
  function M.excuse()                            -- why it is nobody's fault that the race ends here, or nil
    local me = R.me()
    if M.blocked() then return "Street race: a mission begins. The race is called off, a stake comes back" end
    local v = me and n("TASK::IS_PED_BEING_ARRESTED", me)
    if v == true or type(v) == "number" and v ~= 0 then return "Street race: you are under arrest. The race is called off, a stake comes back" end
  end
  vh.on("custody", function(_, v)
    if type(v) == "table" and v.on == true then R.callOff("Street race: you are locked up. The race is called off, a stake comes back") end
  end)
  vh.on("own_arrest", function() R.callOff("Street race: you are under arrest. The race is called off, a stake comes back") end)
  vh.every(1000, function()
    local race = R.race()
    if not race or not R.me() then return end
    local why = M.excuse()
    if why then return R.callOff(why) end
    if race.stake then
      local a, cash = away[race.who], vh.cash()
      if a and cash and cash ~= a.cash then out(race, cash) end
    end
    stand(race)
  end)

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
    vh.emit("police_called", {from = "street-race"})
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
        for _, r in ipairs(race.rivals) do remember(r.name, false, race) end
        race.driven = true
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
      local mine = race.stake
      race.stake = nil out(race) race.stake = mine
      local pot = won and race.stake + race.gain or 0
      if won then
        R.owe(pot, race.stake)
        betWon()
        say(string.format("you win the stake: $%d", pot - race.stake))
      else
        vh.emit("expense", {from = "street-race", what = "a stake, lost in a street race", sum = race.stake, free = true, t = S.minute()})
        say(string.format("your stake of $%d is gone", race.stake))
      end
      race.stake = nil
    end
  end
  local again                                    -- {t, name, stake}: who can be had for a rematch
  local function challenge(t, name, bet, invited)
    if not R.car() then return say("get into a vehicle first") end
    meet = {names = {name}, bet = bet, invited = invited}
    R.start(t)
    meet = nil
  end
  local function rematch()
    if not again then return say("nobody to race again yet") end
    challenge(again.t, again.name, again.stake)
  end
  local function askAgain(race)                  -- whoever lost to you may want another go at once
    local r = again
    local d = r and M.DRIVERS[r.name]
    if not cfg.again or not d or race.season or mem[r.name].last ~= "won" or math.random(100) > TEMPER[d.temper].ask then return end
    vh.after(8000, function()
      if again ~= r or R.race() or not R.car() or not S.free() then return end
      local bet = math.min(most(), (race.staked or 100) * (TEMPER[d.temper].twice and 2 or 1))
      if (vh.cash() or 0) < bet then bet = 0 end
      local text = bet > 0 and string.format("Once more, the same road. $%d says I win", bet) or "Once more, the same road. For honour"
      vh.call{name = r.name, text = text, yes = "You are on", no = "Not today", seconds = 20, on_answer = function(id)
        if id == "yes" and not R.race() and S.free() then challenge(r.t, r.name, bet) end
      end}
    end)
  end
  function M.finish(race, elapsed, place, better)    -- through the finish. better: a new best time
    race.driven = true
    local first
    for _, r in ipairs(race.all or {}) do
      remember(r.name, r.out or not r.done, race, r.done and (elapsed - (r.ms or elapsed)) / 1000 or nil)
      if M.DRIVERS[r.name] and (not first or r.done and (not first.done or (r.ms or 0) < (first.ms or 0))) then first = r end      -- the fastest of them
    end
    if race.field > 0 then thinks(race.invited and 5 or 2, race.invited and "You came when Beto called, and drove to the end" or "A race driven to the end") end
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
      if won and race.all[1].out then say("their car is a wreck, there is nothing left to take") elseif won then betWon() takeCar(race, race.all[1]) elseif not won then loseCar(race.all[1]) end
    end
    if race.season then seasonRace(race, elapsed, place) end
    if first then
      again = {t = race.t, name = first.name, stake = math.min(most(), race.staked or 0)}
      askAgain(race)
    end
  end
  function M.broken(race)                        -- given up, out, dead, out of the car: a stake is gone
    settle(race, false)
    race.forCar = nil
    if race.driven then return end               -- out at a cut is no giving up
    if race.invited then thinks(-8, "You said yes to Beto and did not drive to the end") say("Beto will remember that you left them standing")
    elseif race.state == "run" and race.field > 0 then thinks(-2, "You gave up in the middle of a race") end
  end
  local function back(race, pay)                 -- the stake is yours again
    if not race or not race.stake then return end
    local sum_ = race.stake
    race.stake = nil
    out(race)
    pay(sum_)
  end
  function M.back(race)
    race.forCar = nil
    back(race, function(sum_) R.owe(sum_, sum_) end)
  end
  function M.stop(race)                          -- the part goes off: that is nobody's fault, the stake comes back
    back(race, R.keep)
    release()
    keepLived()
  end
  function M.loaded(race)                        -- another world: what was out is looked at when the wallet can be read
    M.world = M.world + 1
    release()
    if race then race.stake, race.forCar = nil, nil end
    vh.after(3000, function() lookBack(1) end)
  end

  -- ---------------------------------------------------------------------------------------------------- Beto calls, and can be called
  local function near()                          -- the track that begins nearest to you
    local me = R.me()
    local here, t, d = me and R.pos3(me), nil, FAR
    for _, x in ipairs(R.tracks()) do
      local c = x.cps and x.cps[1]
      local far = c and here and R.dist(here, c)
      if far and far < d and x.cps[2] then t, d = x, far end
    end
    return t, d
  end
  local function rival()                         -- who is about tonight: rather somebody with a score to settle
    local list = {}
    for _, name in ipairs(R.NAMES) do
      if M.DRIVERS[name] then
        list[#list + 1] = name
        if mem[name] and mem[name].last == "won" then list[#list + 1] = name end
      end
    end
    return list[math.random(#list)]
  end
  local nextCall = vh.ticks() + 900000
  local function invite()
    if not cfg.invite or R.race() or vh.ticks() < nextCall or not R.car() or S.hour() < 9 or not S.mayCall() then return end
    local t, d = near()
    if not t then return end
    nextCall = vh.ticks() + 2400000 + math.random(1200) * 1000
    local name, bet = rival(), sum()
    if (vh.cash() or 0) < bet then bet = 0 end
    S.called()
    local text = bet > 0 and string.format("%s is at %s and talks big. $%d each, the winner takes both. Are you coming?", name, t.name, bet)
      or string.format("%s is at %s and talks big. For honour, nobody pays. Are you coming?", name, t.name)
    vh.log(string.format("street race: Beto calls, %s on %s, %.0f m away, $%d", name, t.name, d, bet))
    vh.call{name = NAME, text = text, yes = "On my way", no = "Not tonight", seconds = 20, on_answer = function(id)
      if id == "yes" and not R.race() and S.free() then challenge(t, name, bet, true) end
    end}
  end
  vh.every(60000, function() invite() end)
  local function anyRace()                       -- you call him
    local t = near()
    if not t then return say("Beto: no track of yours begins within five kilometres. Record one, or make a new one") end
    local bet = sum()
    if (vh.cash() or 0) < bet then bet = 0 end
    challenge(t, rival(), bet, true)
  end
  local function tellContacts()
    local t, bet = near(), sum()
    local car, busy = R.car() ~= nil, R.race() ~= nil
    local why = busy and "A race is on" or not car and "Get into a vehicle first" or M.blocked() and "Not during a mission" or nil
    local acts = {{act = "race", text = "Who wants to race now?", right = "$" .. bet, why = why or not t and "No track near you" or nil}}
    if again then acts[#acts + 1] = {act = "again", text = "Once more against " .. again.name, right = again.stake > 0 and "$" .. again.stake or "for honour", why = why} end
    local function owe(name) if mem[name] and mem[name].grudge and #acts < 4 then acts[#acts + 1] = {act = "debt:" .. name, text = "Pay " .. name .. " for the car", right = "$" .. BUY_BACK, confirm = true} end end
    for _, name in ipairs(crewDebts()) do owe(name) end
    for _, name in ipairs(R.NAMES) do owe(name) end
    vh.emit("contacts", {from = "street-race", list = {{id = "beto", name = NAME, sub = string.format("Street races, his word on you: %d of 100", word().name),
      say = word().name < 35 and "You again. Will you drive to the end this time?" or word().name >= 80 and "My best driver. What do you need?" or "Talk to me.", acts = acts}}})
  end
  vh.on("contacts_ask", tellContacts)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= "street-race" or v.id ~= "beto" then return end
    local act = tostring(v.act)
    if act == "race" then anyRace() elseif act == "again" then rematch() elseif act:match("^debt:") then payDebt(act:sub(6)) end
  end)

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
    page:help("After two races with prize money the others are for honour or for your stake. Off: every race can pay; with fair opponents each one half of the one before.")
    page:info("A new day counts once you have played for 75 minutes since the last one. After three stakes won in a day nobody bets against you.")
    page:status("Prize races left today", function() return cfg.prizes and (cfg.two and tostring(prizesLeft()) or cfg.fair and R.X and "After two, each pays half of the one before" or "no limit") or "-" end)
    page:choice("Without prize money you race for", {"Honour", "$100", "$500", "$1,000", "$2,000", "The car"}, cfg.stake, function(i) cfg.stake = i; save() end)
    page:help("The stake is taken at the start; the winner gets it back twice, with fair opponents only against Professional: Fast adds three quarters of it, Relaxed half. Three wins a day, a car counts as one. Time trial: a new best time wins, drift: silver. Giving up loses it. The car: one rival, the winner gets the other's car; you can buy yours back for $2,000.")
  end
  function M.pageLeague(page)
    page:section("The street league")
    page:status("Season of the league", function() return string.format("%d, race %d of %d%s", league.season, league.race, RACES, (league.titles or 0) > 0 and ", " .. league.titles .. " won" or "") end)
    page:action("Next race of the season", function()
      seasonNext = true
      meet = nil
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
    local function seen() return R.NAMES[M.look or 1] end
    page:status("Temper", function() return TEMPER[M.DRIVERS[seen()].temper].text end)
    page:status("Your last race", function() return lastRace(seen()) end)
    page:status("Between you two", function() return between(seen()) end)
    page:action("Pay what you owe them", function() payFrom(seen()) end)
    page:help("Kept your car after a race for cars without paying? Then they do not race you for a car any more. $2,000 settle it.")
    page:action("Begin a new season", function()
      league = {season = league.season + 1, race = 1, points = {}, titles = league.titles}
      vh.store.set("league", league)
      say("a new season begins")
    end)
  end
  function M.pageBeto(page)
    page:section("Beto and the rematch (in testing)")
    page:status("Beto's word on you", function() return string.format("%d of 100, stakes of $%d", word().name, sum()) end)
    page:help("Beto brings the drivers together. The better his word on you, the higher the stakes: $100, $500 from 35, $1,000 from 60, $2,000 from 80; with fair opponents less against weaker ones. Jason and Lucia each have their own.")
    page:status("Why", function()
      local w = word().why[1]
      return w and string.format("%s (%+d)", w.text, w.by) or "He does not know you yet"
    end)
    page:action("Ask Beto for a race", anyRace)
    page:help("One rival, on the track that begins nearest to you. Come and drive to the end: +5. Say yes and leave them standing: -8.")
    page:status("Ready for a rematch", function() return again and again.name .. ", " .. again.t.name or "nobody yet" end)
    page:action("Race them again", rematch)
    page:toggle("Rivals ask for a rematch", cfg.again, function(v) cfg.again = v; save() end)
    page:help("Some of those who lost to you call a moment after the finish. It goes by their temper.")
    page:toggle("Beto calls you", cfg.invite, function(v) cfg.invite = v; save() end)
    page:help("Now and then, when you sit in a car and a track of yours begins within five kilometres.")
    page:toggle("Beto stands at the start", cfg.beto, function(v) cfg.beto = v; save() end)
  end
  function M.pageShare(page)
    page:section("Share tracks (in testing)")
    page:action("Write all tracks to a text file", writeTracks)
    page:action("Read tracks from the text file", readTracks)
    page:help("race-tracks.txt in the folder of the mod.")
    page:action("Type or paste one track", function()
      vh.ask_text("Track as text", "", function(text) local k = add(text) say(k > 0 and "the track is in your list" or "that is no track, or you have it already") end)
    end)
  end
  function M.pageNight(page)
    page:toggle("Night races bring the police (in testing)", cfg.night, function(v) cfg.night = v; save() end)
    page:help("From nine in the evening to five: somewhere on the way somebody calls the police, and you get a star. A stake you win pays half as much again.")
  end
  return M
end
