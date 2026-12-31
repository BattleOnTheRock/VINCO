-- Hardcore, the goal of it: one life, the rule book for all parts, challenges, and a gun that can jam (off). Part of
-- parts/hardcore (main.lua loads it with stage.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   one life    a run counts days, money (event "income") and deeds (event "deed") until you die. The run is over then, and nothing
--               else: no save is touched, the game goes on as after every death
--               Jason and Lucia each have a life of their own. After 3, 7, 14, 30 and 60 days there is a word of it, and at the end a look back
--   rule book   one step from 1 to 4 for Needs, Injuries, Firefights, Police Supremacy, Economy and this part: event "rules"
--               {step = 1..4, parts = {needs, injuries, firefights, ["police-supremacy"], economy = true or false}}. Each part sets
--               itself; changed one by one afterwards, it stays as changed until the next step is chosen
--   challenges  no firearm (PED::IS_PED_SHOOTING), no car at the wheel, start from zero (what you had when the run began is not to
--               be spent; no money is moved), never wanted, an honest life (no bad deed). One warning, the second time the challenge is lost and the run goes on without it
--   jamming     the game tells no mod how worn a gun is, so the shots are counted here; a jam is a reload the player did not ask for
--               (WEAPON::MAKE_PED_RELOAD). In testing: nobody has seen it yet
--   ambulance   without Injuries: event "hospital_ask" when you are nearly dead and say yes

return function(vh, H, S, whose)
  local R = {}
  local function n(name, ...) return vh.native(name, ...) end
  local STEPS = {"Not used", "Gentle", "Realistic", "Hard", "Merciless"}
  local PARTS = {{"needs", "Needs"}, {"injuries", "Injuries"}, {"firefights", "Firefights"}, {"police-supremacy", "Police Supremacy"}, {"economy", "Economy"}, {"hardcore", "Hardcore itself"}}
  local CHALLENGES = {"None", "No firearm", "Never at the wheel", "Start from zero", "Never wanted", "An honest life"}
  local book = vh.store.get("book", {step = 0, parts = {}})
  whose = whose or {get = function(k) return vh.store.get(k, nil) end, set = vh.store.set, turn = function() end, now = function() return "you" end}
  local run = whose.get("run")            -- {days, last, earned, deeds, good, bad, minutes, challenge, floor, strikes, lost, step}
  local past = vh.store.get("runs", {})           -- the best five
  local cfg = vh.store.get("run_cfg", {challenge = 1, jam = false})
  if type(book.parts) ~= "table" then book.parts = {} end
  local function save() whose.set("run", run) end
  local function say(t) vh.notify("Hardcore: " .. t) end

  -- ---------------------------------------------------------------- the rule book
  function R.rules(step)
    book.step = step
    vh.store.set("book", book)
    if step < 1 then return say("the rule book is closed, everything stays as it is") end
    local parts = {}
    for _, p in ipairs(PARTS) do parts[p[1]] = book.parts[p[1]] ~= false end
    if parts.hardcore then H.level(({1, 2, 3, 3})[step]) end
    vh.emit("rules", {step = step, parts = parts})
    if run then run.step = step; save() end
    vh.log("hardcore: rule book, step " .. step)
    say("rule book: " .. STEPS[step + 1])
  end

  -- ---------------------------------------------------------------- one life
  local function total() local b = vh.has("bank") and vh.bank() or 0; return (vh.cash() or 0) + (type(b) == "number" and b or 0) end
  local function line(r) return string.format("%d days, $%d earned, %d deeds", r.days or 0, (r.earned or 0) // 1, r.deeds or 0) end
  local MARKS = {[3] = "Three days. The city begins to know you", [7] = "A week alive. Not everybody can say that", [14] = "Two weeks. People ask how you do it", [30] = "A month. They tell stories about you", [60] = "Sixty days. You are a legend"}
  local function mark(from, to)                   -- a word on the way
    for d = from + 1, to do
      if MARKS[d] then
        vh.note{kind = "info", title = "One life", text = MARKS[d], seconds = 10}
        vh.emit("diary_line", {from = "Hardcore", text = "One life: " .. d .. " days"})
        if d >= 7 then S.news("Somebody in " .. S.area() .. " has got through " .. d .. " days", {kind = "people"}) end
      end
    end
  end
  function R.verdict(r)                           -- how a life is remembered
    local good, bad = r.good or 0, r.bad or 0
    if good + bad == 0 then return "Hardly anybody knew you were there" end
    if good >= bad * 2 then return "People will miss you" end
    if bad >= good * 2 then return "Nobody will miss you" end
    return "Some will miss you, some will not"
  end
  local function score(r) return (r.days or 0) * 1000 + math.min(999, (r.deeds or 0) * 5) end
  function R.start()
    run = {days = 0, last = S.day(), earned = 0, deeds = 0, good = 0, bad = 0, minutes = 0, challenge = cfg.challenge, floor = cfg.challenge == 4 and total() or nil, strikes = 0, step = book.step, who = whose.now()}
    save()
    vh.log("hardcore: a run begins, challenge " .. CHALLENGES[run.challenge])
    say("one life begins" .. (run.challenge > 1 and ": " .. CHALLENGES[run.challenge] or ""))
  end
  function R.finish(why)
    local r = run
    if not r then return end
    run = nil
    save()
    r.why, r.last, r.floor = why, nil, nil
    past[#past + 1] = r
    table.sort(past, function(a, b) return score(a) > score(b) end)
    past[6] = nil
    vh.store.set("runs", past)
    vh.log("hardcore: the run is over (" .. why .. "): " .. line(r))
    vh.note{title = "One life: over", text = line(r) .. (past[1] == r and ". Your best run" or ""), seconds = 12}
    vh.note{kind = "info", title = "What stays of it", text = R.verdict(r), seconds = 12}
    vh.emit("life_over", {days = r.days or 0, good = r.good, bad = r.bad, earned = r.earned, who = r.who})
    S.news(string.format("A life of %d days in %s is over", r.days or 0, S.area()), {kind = "people", big = (r.days or 0) >= 3})
  end
  vh.on("income", function(_, v) if run and type(v) == "table" then run.earned = run.earned + math.max(0, tonumber(v.sum) or 0) end end)
  vh.on("deed", function(_, v)
    if not run or type(v) ~= "table" then return end
    local p = tonumber(v.points) or 0
    run.deeds = run.deeds + 1
    if p > 0 then run.good = run.good + 1 elseif p < 0 then run.bad = run.bad + 1 end
    if p < 0 and run.challenge == 6 then R.broken("That was not honest") end
  end)
  local modeWas = -1e9                            -- a mode with rules of its own (Outbreak): its deaths are not those of this life
  vh.on("mode_on", function(_, v) if type(v) == "table" then modeWas = vh.ticks() end end)
  vh.on("player_died", function() if run and vh.ticks() - modeWas >= 10000 then R.finish("died") end end)

  local grace = 0
  function R.broken(what)                         -- one warning, then the challenge is lost
    if not run or run.challenge == 1 or run.lost or vh.ticks() < grace then return end
    grace = vh.ticks() + 15000
    run.strikes = run.strikes + 1
    if run.strikes == 1 then say(what .. ". Once more and the challenge is lost")
    else run.lost = true; say(what .. ". The challenge is lost, the run goes on") end
    save()
  end
  local wheel, keptAt = 0, -1e9
  local function count()                          -- every five seconds
    if not run then return end
    local day, was = S.day(), run.last
    if day > run.last and day - run.last <= 2 then       -- a bigger jump is another save
      local was = run.days
      run.days = was + day - run.last
      mark(was, run.days)
    end
    run.last = day
    run.minutes = run.minutes + 5 / 60
    if run.challenge == 4 and run.floor and total() < run.floor - 100 then
      run.floor = total()
      R.broken("You spent what you had before the run")
    end
    local p = S.me()
    local car = p and S.car(p)
    if run.challenge == 5 and p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 then R.broken("The police look for you") end
    if run.challenge == 3 and car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then
      wheel = wheel + 1
      if wheel >= 2 then wheel = 0; R.broken("You are at the wheel") end
    else wheel = 0 end
    local now = vh.ticks()                         -- the minutes alone are written once a minute: each write goes to the disk. A new day, a
    if day ~= was or now >= keptAt + 60000 then keptAt = now; save() end      -- warning and a mark are written at once, where they happen
  end
  R.count = count
  whose.turn(function() run = whose.get("run") grace = vh.ticks() + 5000 end)
  vh.every(5000, function() if not (vh.has("mission") and vh.mission() == true) then count() end end)

  -- ---------------------------------------------------------------- shots: the challenge without a gun, and jamming
  local shots, lastShot, wear = 0, 0, tonumber(vh.store.get("wear", 0)) or 0
  function R.chance() return wear < 90 and 0 or math.min(4, (wear - 90) / 60) end      -- % a shot: none for 90 shots, 4 % after 330
  function R.shot(now)                            -- one shot of yours
    shots, wear = shots + 1, wear + 1
    if run and run.challenge == 2 then R.broken("You fired a gun") end
    if not cfg.jam or math.random() * 100 >= R.chance() then return end
    local p = S.me()
    n("WEAPON::MAKE_PED_RELOAD", p)
    wear = math.max(0, wear - 30)
    say("your gun has jammed")
    vh.after(500, function() vh.log("hardcore: jam, reloading: " .. tostring(p and n("PED::IS_PED_RELOADING", p))) end)
  end
  function R.watching() return cfg.jam == true or run ~= nil and run.challenge == 2 and not run.lost end      -- is a shot to be seen: only then a picture costs anything
  function R.frame(p, now)                        -- only while it matters
    if not R.watching() then return end
    if now - lastShot >= 90 and n("PED::IS_PED_SHOOTING", p) then lastShot = now; R.shot(now) end
  end
  local function clean()
    if not cfg.jam then return say("jamming is switched off") end
    if not S.free() then return say("not now: not in a mission, with the police after you, or while the game is paused") end
    wear = 0
    vh.store.set("wear", 0)
    say("your guns are clean")
  end

  -- ---------------------------------------------------------------- an ambulance, when Injuries does not see to it
  local ride, askAt = nil, -999999
  local function runs(id) return vh.better ~= nil and vh.better.running(id) == true end
  function R.hurt(p, health, max, now)            -- once a second
    if ride or max <= 0 or health <= 0 or health > max * 0.25 or now - askAt < 180000 or runs("injuries") or not runs("hospital") or not S.free() then return end
    askAt = now
    vh.call{name = "Hardcore", urgent = true, text = "You are badly hurt. Shall an ambulance take you to a hospital?", yes = "Call it", no = "I manage", seconds = 20, on_answer = function(id)
      local me = S.me()
      if id ~= "yes" or not me then return end
      local mine = {id = "hardcore-" .. now}
      ride = mine
      local at = S.pos(me)
      vh.emit("hospital_ask", {id = mine.id, who = "player", ped = tostring(me), hurt = math.floor((1 - health / max) * 100), at = {x = at.x, y = at.y, z = at.z}})
      vh.after(1500, function() if ride == mine and not mine.heard then ride = nil; say("no ambulance is free") end end)
      vh.after(600000, function() if ride == mine then ride = nil end end)
    end}
  end
  vh.on("hospital_state", function(_, v)
    if not ride or type(v) ~= "table" or v.id ~= ride.id then return end
    ride.heard = true
    if v.state == "none" then ride = nil; return say("no ambulance is free") end
    if v.state == "treated" then
      local p = S.me()
      if p and S.alive(p) and v.care ~= "dress" then H.heal(p) end      -- a dressing alone heals nothing
      local cost = math.floor(math.max(0, math.min(5000, tonumber(v.cost) or 0)))
      if cost > 0 and v.billed ~= true then      -- billed: the hospital sends its bill itself
        local how = H.bill("treatment", cost)       -- wallet, else account; a payment the game refuses waits (bills.lua)
        vh.emit("hospital_bill", {sum = cost, amount = cost})
        say("treated, " .. how)
      end
    end
    if v.state == "treated" or v.state == "over" then ride = nil end
  end)
  vh.on("player_spawned", function() ride = nil end)

  -- ---------------------------------------------------------------- its rows
  function R.page(page, build)
    page:section("One life")
    page:status("This run", function() return run and line(run) or "none" end)
    page:status("Challenge", function() return not run and "-" or CHALLENGES[run.challenge] .. (run.challenge > 1 and (run.lost and ": lost" or run.strikes > 0 and ": one warning" or ": holds") or "") end)
    page:status("Best run", function() return past[1] and line(past[1]) or "none yet" end)
    page:choice("Challenge for the next run", CHALLENGES, cfg.challenge, function(i) cfg.challenge = i; vh.store.set("run_cfg", cfg) end)
    page:help("No firearm: do not shoot. Never at the wheel: others may drive you. Start from zero: do not spend what you had before; no money is taken away. Never wanted: no star. An honest life: no bad deed.")
    page:action("Begin or end a run", function()
      if not run then return R.start() end
      vh.decide{title = "End this run?", text = line(run), confirm = "End it", cancel = "Go on", options = {{id = "end", text = "It is counted among your runs"}},
        on_answer = function(id) if id == "end" then R.finish("ended") end end}
    end)
    page:help("It counts days, money and deeds until you die. Death ends the run only: your saves stay as they are.")
    page:section("Rule book")
    page:choice("One step for all parts", STEPS, book.step + 1, function(i) R.rules(i - 1); build() end)
    page:help("Sets how strict the parts below are, all at once. Each can be changed on its own page afterwards.")
    for _, p in ipairs(PARTS) do
      page:toggle("Rule book: " .. p[2], book.parts[p[1]] ~= false, function(v) book.parts[p[1]] = v; vh.store.set("book", book) end)
    end
    page:section("Your guns (in testing)")
    page:toggle("Guns can jam", cfg.jam, function(v) cfg.jam = v; vh.store.set("run_cfg", cfg) end)
    page:help("After 90 shots a gun may jam and you have to reload. The game tells nobody how worn a gun is, so all your shots count together.")
    page:status("Shots since the last cleaning", function() return cfg.jam and string.format("%d, %.1f %% risk a shot", wear, R.chance()) or "not used" end)
    page:action("Clean my guns", clean)
  end
  vh.on("day_ask", function() if run then vh.emit("day_line", {from = "Hardcore", text = "one life: " .. line(run)}) end end)
  -- the weapon display says how dirty the gun is, and only this mod counts the shots
  vh.every(5000, function() if cfg.jam then vh.emit("gun_wear", {from = "hardcore", shots = wear, risk = R.chance()}) end end)
  vh.on_stop(function() vh.store.set("wear", wear) if run then save() end end)
  return R
end
