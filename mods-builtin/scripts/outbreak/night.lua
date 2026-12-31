-- One night, about a quarter of an hour: what comes when, the hordes, and the end. The same engine carries the campaign (r.mode).
-- The night runs on H.now(), the time that was really played: a pause stops it.
return function(vh, H)
  local n, S, C, log = H.n, H.S, H.C, H.log
  local P = {}
  local LENGTHS = {300, 600, 875}                   -- seconds; 875 are 21:00 to 23:55 on the game's clock
  local MOST = {10, 16, 24}                         -- at once, by difficulty
  local NUMBERS = {0, 10, 16, 20, 24, 30}
  local RUNNERS = {0.05, 0.15, 0.30}
  local DOWN = 0.15                                 -- share of your health at which you are overwhelmed
  -- What begins when, in parts of the whole length. most: the share of the allowed number that is on its feet; run: runners times that much
  local PHASES = {
    {id = "dusk", at = 0, name = "Dusk", most = 0},
    {id = "first", at = 0.035, name = "The first ones", most = 0.25},
    {id = "dry", at = 0.135, name = "The streets empty", most = 0.5},
    {id = "alone", at = 0.27, name = "Nobody is left", most = 0.8},
    {id = "horde", at = 0.47, name = "A horde", most = 1, horde = true},
    {id = "calm", at = 0.67, name = "Quiet, but they run now", most = 0.7, run = 2},
    {id = "horde2", at = 0.8, name = "A second horde", most = 1, horde = true, run = 2, caller = true},
  }
  P.PHASES, P.LENGTHS = PHASES, LENGTHS

  function P.phase(part)                            -- part of the night that is over, 0 to 1 -> the phase, its number
    local p, k = PHASES[1], 1
    for i, x in ipairs(PHASES) do if part >= x.at then p, k = x, i end end
    return p, k
  end
  function P.number() local k = NUMBERS[H.cfg.number] or 0 return math.min(C.most, k > 0 and k or MOST[H.hard()]) end
  function P.points(a)                              -- a direction (radians, 0 north, a quarter turn is west) in a word
    return ({"north", "north-west", "west", "south-west", "south", "south-east", "east", "north-east"})[math.floor((a % (2 * math.pi)) / (math.pi / 4) + 0.5) % 8 + 1]
  end
  -- What somebody becomes. lent: somebody of the street, who cannot turn into a man in a vest. dice: a number from 0 to 1, for the test.
  function H.kindFor(lent, dice)
    local r = H.run
    dice = dice or math.random()
    if H.cfg.special and r and r.late then
      if dice < 0.05 then return "caller" elseif not lent and dice < 0.10 then return "tank" elseif not lent and dice < 0.17 then return "lying" elseif r.stormy and not lent and dice < 0.32 then return "swamp" end
    end
    if H.cfg.beasts and not lent and dice >= 0.32 and dice < 0.42 then return "beast" end
    if H.cfg.runners and math.random() < RUNNERS[H.hard()] * (r and r.run or 1) then return "runner" end
    return "shambler"
  end

  -- ---------------------------------------------------------------- beginning
  function P.whyNot()                               -- nil, or why nothing can begin
    if H.run then return "It is running already" end
    if H.B.owed() then H.B.recover() end
    if H.B.owed() then return "Your things from the last time come back first. Try again in a moment" end
    if (n("PLAYER::GET_MAX_WANTED_LEVEL") or 5) < 5 and select(2, vh.row_state("Wanted", "Never wanted")) ~= true then return "Another mod keeps the police away just now. Try again in a moment" end
    local why = S.whyNot()
    if why then return why end
    if S.engaged() then return S.engaged() == "custody" and "Not while you are locked up" or "Finish your work first" end
    local me = S.me()
    if S.car(me) then return "Get out of the car first" end
    if n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) ~= 0 then return "Not in here, go outside" end
  end
  -- mode: {id, dark = the words on the dark picture, begin(r), tick(r, dt), line(r), card(r, why)}
  function P.begin(mode)
    local why = P.whyNot()
    if why then vh.notify("Outbreak: " .. why) return end
    H.starting = true
    vh.after(0, function()
      local ok, err = pcall(function()
        H.herd.reset()
        vh.notify("Outbreak: it begins in a moment")
        H.herd.measure(C.measure)
        local no = P.whyNot()
        if no then return vh.notify("Outbreak: " .. no) end
        vh.dim(1, 700, mode.dark)
        vh.wait(900 * H.C.dark)
        local fine, reason
        if not P.whyNot() then
          P.say(true, mode.id)                      -- the others put their calendars to sleep before the clock is turned
          vh.wait(200 * H.C.dark)
          local late = P.whyNot()                   -- a save may have been loaded meanwhile
          if late then reason = late else fine, reason = H.B.take() end
          if not fine then P.say(false) end
        end
        if not fine then vh.dim(0, 300) return vh.notify("Outbreak: " .. tostring(reason or "Not just now")) end
        H.senses.clear()
        H.dead.reset(DOWN)
        H.reckoned = 0
        local r = {mode = mode, id = mode.id, ms = 0, last = vh.ticks(), stats = {turned = 0, beaten = 0, saved = 0, hits = 0}, scared = {}, people = {}, k = 0, look = 0, run = 1, allowed = P.number(), share = 0}
        H.run = r
        H.herd.want(r.allowed)
        H.B.noPolice()
        P.say(true)
        if not r.bag then r.bag = H.bag.empty() end
        H.loot.ask()
        mode.begin(r)
        log("%s begins: %s, %d at once, blood %d, infection %s", mode.id, ({"film", "normal", "hard"})[H.hard()], r.allowed, H.cfg.blood, tostring(H.cfg.spread))
        vh.wait(500 * H.C.dark)
        vh.dim(0, 1200)
      end)
      H.starting = false
      if not ok then vh.dim(0, 0) log("the start failed: %s", tostring(err)) if H.run then P.over("error", "Something went wrong.") end end
    end)
  end

  -- The others hear it in the way a running work is told: nobody drops in, no second mode begins, permits do not count.
  local saidAt = -1e9
  function P.say(on, id)
    local hour, minute = H.B.hour()
    vh.emit("mode_on", {from = "outbreak", on = on, hour = hour, minute = minute, campaign = (id or H.run and H.run.id) == "campaign"})
    if on then vh.emit("event_running", {id = "outbreak"}) vh.emit("guns_free", {from = "outbreak"}) end
    if H.told ~= on or on and vh.ticks() - saidAt > 600000 then H.told, saidAt = on, vh.ticks() vh.emit("job_on", {from = "outbreak", id = "mode", on = on}) end
  end

  -- ---------------------------------------------------------------- the end: one way for all of them
  local FAST = {off = true, switch = true, loaded = true, mission = true, error = true, dead = true}
  local function close(r, why)                      -- without waiting: what must never be left behind
    if H.run ~= r then return {} end
    H.run = nil
    r.over = true
    vh.task_line("outbreak")
    if r.panel then vh.note_close(r.panel) r.panel = nil end
    if r.frozen then local me = S.me() if me then n("ENTITY::FREEZE_ENTITY_POSITION", me, false) end r.frozen = nil end
    if r.mode.close then local ok, err = pcall(r.mode.close, r, why) if not ok then log("closing: %s", tostring(err)) end end
    for _, fn in ipairs(H.closing) do local ok, err = pcall(fn, r, why) if not ok then log("closing: %s", tostring(err)) end end
    local ok, err = pcall(H.herd.scatter)
    if not ok then log("people: %s", tostring(err)) end
    H.senses.clear()
    local missing = H.B.back{loaded = why == "loaded", dead = why == "dead"}
    P.say(false)
    log("%s over: %s, %.0f s, turned %d, beaten %d, saved %d, hits %d (%d reckoned), %s frames a second at the end, %s before", r.id, why == "error" and "a fault" or why, r.ms / 1000, r.stats.turned, r.stats.beaten, r.stats.saved, r.stats.hits,
      H.reckoned or 0, H.herd.fps and string.format("%.0f", H.herd.fps) or "?", H.herd.base() and string.format("%.0f", H.herd.base()) or "?")
    return missing
  end
  local function home(r, to)                        -- to where you came from; the picture is dark
    local me = S.me()
    if not me then return end
    if S.car(me) then n("PED::_WARP_PED_OUT_OF_VEHICLE", me) vh.wait(300) end
    r.frozen = true
    n("ENTITY::FREEZE_ENTITY_POSITION", me, true)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = to.x, y = to.y, z = to.z})
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = to.x, y = to.y, z = to.z + 0.1}, false, false, false, 0.0)
    if to.h then n("ENTITY::SET_ENTITY_HEADING", me, to.h) end
    for i = 1, 40 do
      vh.wait(200)
      if H.run ~= r then break end                  -- somebody loaded meanwhile: close() has let go of you
      if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) then break end
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    r.frozen = nil
  end
  P.home = home
  function P.sweepOut(r)                            -- all of them away, two in one picture; false: it is over meanwhile
    for i = #H.herd.list, 1, -1 do local m = H.herd.list[i] if m then H.herd.leave(m) end if i % 2 == 0 then vh.wait(0) if H.run ~= r then return false end end end
    for _ = 1, 100 do if H.herd.left() == 0 or H.run ~= r then break end vh.wait(50) end
    return H.run == r
  end
  function P.empty(r, why)                          -- out of a room, and all of them away
    for _, fn in ipairs(H.leaving) do fn(r, why) if H.run ~= r then return false end end
    return P.sweepOut(r)
  end
  function P.over(why, text)
    local r = H.run
    if not r or r.ending and not FAST[why] then return end
    if FAST[why] then
      local missing = close(r, why)
      vh.dim(0, 300)                                -- it may have ended while the picture was dark
      if why == "mission" or why == "error" or why == "dead" then
        vh.note{kind = "info", title = "Outbreak", text = text, seconds = 10}
      end
      if #missing > 0 and why ~= "off" and why ~= "loaded" and why ~= "switch" then P.missing(missing) end
      return
    end
    r.ending = true
    vh.after(0, function()
      local ok, err = pcall(function()
        if why == "won" then                        -- the bell: they all sink down
          vh.note{kind = "receipt", title = "Outbreak", text = "Somewhere a bell rings. All of them sink down.", seconds = 6}
          for _, m in ipairs(H.herd.list) do
            if m.up and m.kind ~= "beast" and S.alive(m.ped) and n("PED::IS_PED_ON_FOOT", m.ped) == true and n("PED::IS_PED_RAGDOLL", m.ped) ~= true and S.far(m.at, S.pos(S.me())) < 45 then n("TASK::TASK_KNOCKED_OUT", m.ped, 60000, false) end
          end
          vh.wait(3500 * H.C.dark)
          if H.run ~= r then return end
        end
        vh.dim(1, 900, text)
        vh.wait(1100 * H.C.dark)
        if H.run ~= r then return end
        if not P.empty(r, why) then return end
        local from = H.B.start()
        if from and (why == "overwhelmed" or why == "turned" or H.cfg.after == 2) and vh.mission() == false then home(r, from) if H.run ~= r then return end end
        local missing = close(r, why)
        vh.wait(400 * H.C.dark)
        vh.dim(0, 1200)
        if #missing > 0 then P.missing(missing) end
        if r.mode.card then r.mode.card(r, why) end
      end)
      if not ok then log("the end failed: %s", tostring(err)) if H.run == r then P.missing(close(r, "error")) end vh.dim(0, 300) end
    end)
  end
  function P.missing(list)
    if #list == 0 then return end
    vh.note{kind = "error", title = "Outbreak", seconds = 15, text = "Not everything could be put back: " .. table.concat(list, ", ")}
  end

  -- ---------------------------------------------------------------- hordes
  -- count of them come from one direction and know where you are, for two minutes. The warning is told `ahead` ms before.
  function P.horde(r, count, ahead, caller)
    if r.horde then return end
    local a = math.random() * 2 * math.pi
    r.horde = {turn = a, left = count, from = H.now() + ahead, till = H.now() + ahead + 120000, caller = caller}
    H.sound("horde", nil, a)
    log("a horde of %d comes from the %s", count, P.points(a))
    vh.note{kind = "alarm", title = "Outbreak", seconds = 10, text = "A horde is coming from the " .. P.points(a) .. ". Hold out for two minutes, or run"}
  end
  local function hordeTick(r)
    local h = r.horde
    if h and H.now() > h.till then
      r.horde = nil
      for _, m in ipairs(H.herd.list) do m.horde = nil end
      vh.notify("Outbreak: the horde has lost its way")
      H.count("hordes")
    end
  end

  -- ---------------------------------------------------------------- more of them
  local function firstFall(r, here)                 -- somebody of the street, best where you can see it
    local best, score
    for _, x in ipairs(r.people) do
      local d = S.far(x.at, here)
      if d > 9 and d < 45 and H.herd.may(x.ped) then
        local s = d + (S.seen(x.at) and 0 or 40)
        if not score or s < score then best, score = x, s end
      end
    end
    if not best then return false end
    local m = H.herd.lend(best.ped, H.kindFor(true))
    if not m then return false end
    H.dead.fall(m, 5000)
    return true
  end
  function P.fill(r, here)                          -- one more, if there is room; every one and a half seconds, from a timer
    local h = r.horde
    local hordeOn = h and H.now() >= h.from and h.left > 0
    local most = hordeOn and H.herd.cap() or math.floor(H.herd.cap() * r.share + 0.5)
    if H.herd.count() + H.lying() >= most or H.herd.busy() then return end
    if not hordeOn and H.cfg.spread and firstFall(r, here) then return end
    if #r.people + H.herd.count() + #H.cast.list >= C.around then return end
    local at = hordeOn and H.herd.place(45, 75, h.turn) or not hordeOn and H.herd.place(35, 80)
    if not at then r.noPlace = (r.noPlace or 0) + 1 return end
    local kind = hordeOn and h.caller and "caller" or H.kindFor()
    if hordeOn and kind == "lying" then kind = "shambler" end
    local m = H.herd.make(kind, at)
    if not m or H.run ~= r then return end
    if hordeOn then h.left, h.caller = h.left - 1, h.caller and kind ~= "caller" and h.caller or nil m.horde = h.till end
    if kind == "lying" then H.dead.lie(m) else H.dead.up(m) end
  end

  -- ---------------------------------------------------------------- ten times a second
  local function look(r, me, here)                  -- twice a second: who is there
    local list = {}
    for _, p in ipairs(vh.nearby_people(70, 48) or {}) do
      if S.alive(p) and not H.herd.of(p) and not H.cast.of(p) and n("PED::IS_PED_HUMAN", p) == true and n("PED::IS_PED_IN_ANY_VEHICLE", p, false, false, false) ~= true and not vh.story_person(p) then list[#list + 1] = {ped = p, at = S.pos(p)} end
    end
    r.people = list
    local calm = 0
    for _, x in ipairs(list) do                     -- whoever sees one of them close by runs; two of them a look
      local key = tostring(x.ped)
      if not r.scared[key] then
        for _, m in ipairs(H.herd.list) do
          if m.up and m.at and S.far(m.at, x.at) < 10 then
            r.scared[key] = true
            n("TASK::TASK_FLEE_PED", x.ped, m.ped, 0, 0)
            calm = calm + 1
            break
          end
        end
      end
      if calm >= 2 then break end
    end
    H.herd.tidy(here)
  end
  local function safe(r, me, still)                 -- the reasons to end at once; true: it is over. still: the picture is dark on the way into a room
    local mission = vh.mission()
    if mission == true then P.over("mission", "A mission begins, so the mode has ended. Clock, weather, streets and ammunition are as before.") return true end
    r.unsure = mission == nil and (r.unsure or 0) + 1 or 0      -- it cannot be told: like yes, but one look may be wrong
    if r.unsure >= 3 then P.over("mission", "The game does not say whether a mission runs, so the mode has ended.") return true end
    if not S.alive(me) then P.over("dead", "You died. The mode is over, your ammunition comes back in a moment.") return true end
    if not still and (n("ENTITY::GET_ENTITY_HEALTH", me) or 0) < DOWN * (n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) or 200) then
      if r.mode.overwhelmed then r.mode.overwhelmed(r) else P.over("overwhelmed", "They have got you ...") end
      return true
    end
  end
  -- The free camera of the photo mode is open: everybody stands, the time of the mode stands, and nobody touches you. True: that is so now.
  local cam, camAt = false, -1e9
  function H.photo(r)
    if vh.ticks() - camAt >= 500 then camAt, cam = vh.ticks(), H.cfg.still and vh.scene() == "photo" and select(2, vh.row_state("View", "Freecam")) == true end      -- "photo" alone is also the clean picture, in which you play on
    local on = cam
    if on and not r.photo then
      for _, m in ipairs(H.herd.list) do if m.up and not m.wait and S.alive(m.ped) then n("TASK::TASK_STAND_STILL", m.ped, -1) end end
      for _, a in ipairs(H.cast.list) do if not a.gone and S.alive(a.ped) and not S.car(a.ped) then a.task, a.foe = nil, nil n("TASK::TASK_STAND_STILL", a.ped, -1) end end
    elseif not on and r.photo then
      for _, m in ipairs(H.herd.list) do if m.up then m.next, m.fight, m.beside = 0, nil, nil if not m.wait and S.alive(m.ped) then n("TASK::CLEAR_PED_TASKS", m.ped, true, false) end end end
    end
    r.photo = on or nil
    return on
  end
  -- Midnight is never reached, whatever stands still meanwhile: the date is not ours to turn.
  function P.beforeMidnight() if n("CLOCK::GET_CLOCK_HOURS") == 23 and n("CLOCK::GET_CLOCK_MINUTES") >= 57 then H.B.clock(23, 55) end end
  vh.every(100, function()
    local r = H.run
    if not r or r.ending then return end
    if vh.ticks() - (r.lateAt or -1e9) >= 1000 then r.lateAt = vh.ticks() P.beforeMidnight() end
    if r.hold then
      r.last = vh.ticks()
      if r.last - (r.checked or 0) >= 500 then r.checked = r.last H.loot.lost(r) if S.me() then safe(r, S.me(), true) end end
      return
    end
    if vh.paused() then r.last = vh.ticks() return end
    if H.photo(r) then
      r.last = vh.ticks()
      if r.last - (r.checked or 0) >= 500 then r.checked = r.last if S.me() then safe(r, S.me(), true) end end
      return
    end
    local now = vh.ticks()
    local dt = math.min(300, now - r.last)
    r.last, r.ms, r.k = now, r.ms + dt, r.k + 1
    local me = S.me()
    if not me then return end
    local here = S.pos(me)
    if r.k % 5 == 1 then
      if safe(r, me) then return end
      look(r, me, here)
      hordeTick(r)
      r.mode.tick(r, 500)
      if H.run ~= r or r.ending then return end
      local line, part = r.mode.line(r), H.loot.part()
      if part then line.mid, line.progress = r.search.name, part end
      vh.task_line("outbreak", line)
    end
    if r.k % 3 == 0 then H.senses.listen() H.B.hand() end
    if r.k % 15 == 0 then vh.after(0, function() if H.run == r and not r.ending and not r.hold and not vh.paused() then P.fill(r, here) end end) end
    if r.k % 30 == 0 then P.say(true) end
    if r.k % 50 == 0 then H.herd.watch() end
    for _, fn in ipairs(H.ticking) do fn(r, me, here, dt) if H.run ~= r or r.ending then return end end
    local list = H.herd.list                        -- a few of them each time: nobody gets more than one order a second
    for _ = 1, math.min(5, #list) do
      r.look = r.look % #list + 1
      local m = list[r.look]
      if m then H.dead.step(m, me, here, r.people) end
      if H.run ~= r or #list == 0 then return end
    end
  end)
  vh.on_frame(function() H.herd.sweep() end)

  -- ---------------------------------------------------------------- the short night itself
  local r_look
  P.night = {id = "night", dark = "It begins at dusk ..."}
  local N = P.night
  function N.begin(r)
    r.len = LENGTHS[H.cfg.length] * 1000
    local from = 23 * 60 + 55 - LENGTHS[H.cfg.length] // 5      -- the game needs five seconds for a minute
    H.B.clock(from // 60, from % 60)
    if H.cfg.sky then H.B.sky(C.sky) H.dim = 0.75 else H.dim = 1 end
    P.mood(r)
  end
  function P.mood()
    local s = ({0, 0.6, 1})[H.cfg.look] or 0
    local l = H.sick.fever() and C.look.fever or C.look.night
    if r_look ~= l then r_look = l H.B.look(nil, 0) end      -- another look: the one before goes first
    H.B.look(l[1], l[2] * s)
  end
  function N.tick(r)
    local p, k = P.phase(r.ms / r.len)
    if r.ms >= r.len then return P.over("won", "The night is over ...") end
    if k ~= r.step then
      r.step, r.share, r.run, r.late = k, p.most, p.run or 1, k >= 4
      log("%s after %.0f s, %d of them, %d allowed", p.id, r.ms / 1000, H.herd.count(), H.herd.cap())
      if p.id == "dry" then H.B.streets("cars", C.thin) H.B.streets("walkers", C.thin)
      elseif p.id == "alone" then H.B.streets("cars", C.empty) H.B.streets("walkers", C.empty) end
      if p.horde and H.cfg.hordes then P.horde(r, math.max(4, math.floor(H.herd.cap() * 0.6)), 15000, p.caller) end
    end
    P.mood(r)
  end
  local function left(ms) return string.format("%d:%02d", ms // 60000, ms // 1000 % 60) end
  P.left = left
  function N.line(r)
    local p = P.phase(r.ms / r.len)
    return {left = "Outbreak", mid = p.name, right = left(math.max(0, r.len - r.ms)), progress = math.min(1, r.ms / r.len), warn = r.horde ~= nil}
  end
  function N.card(r, why)
    local s, best = r.stats, vh.store.get("best", nil)
    best = type(best) == "table" and best or {}
    local record = why == "won" and not H.cfg.tame and s.beaten > (tonumber(best.beaten) or -1)
    if record then vh.store.set("best", {beaten = s.beaten, saved = s.saved, hard = H.hard()}) end
    H.last = {why = why, beaten = s.beaten, saved = s.saved, turned = s.turned, ms = r.ms}
    vh.decide{title = why == "won" and "You made it through the night" or why == "overwhelmed" and "They got you" or why == "turned" and "You turned into one of them" or "The night is over",
      text = "Clock, weather, streets, police, ammunition and health are as before.", confirm = "Close", seconds = 40,
      facts = {{"Time", left(r.ms)}, {"Undead beaten", tostring(s.beaten)}, {"People turned", tostring(s.turned)}, {"People saved", tostring(s.saved)}, {"Times they hit you", tostring(s.hits)}, {"Best mark", record and "New" or best.beaten and tostring(best.beaten) or "-"}},
      on_answer = function() end}
  end
  return P
end
