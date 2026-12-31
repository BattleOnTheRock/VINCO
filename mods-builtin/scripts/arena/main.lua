-- Arena: waves of opponents at a place of your choice, away from the life of the city. Between two waves you pick one of three helps.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
-- Everything goes back at the end: the opponents are gone, your health is what it was, the magazine empties again, and the police count
-- as before. It gives you no weapon and takes none; what you fire is your own ammunition.
-- At most three at once, as all mods together may have; the switch "Up to six at once" is off.
--   kinds     "waves"; "hold": three minutes inside a circle of 12 m, the clock stands while you are outside; "clock": as many as you can in three minutes
--   champion  every fifth wave, or every eighth opponent of the other two: twice the health, a better aim, and runs later
--   rules     fists only, no helps: each lifts the winnings. A rule you break counts no more, the fight goes on
--   stake     yours from the start; bronze gives it back, silver and gold more. Broken off without your fault it comes back. While you fight
--             it lies in the store "away", so a save from the middle of a fight, an arrest or the mod switched off does not swallow it

local ID = "arena"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("arena: " .. string.format(...)) end
local LOOKS = {"a_m_x_aa_criminalcity_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00"}
local WAVES = {3, 5, 10, 1000}
local RANGE, QUIET = 70, 6                        -- metres you may go; so many people nearby are too many
local BREAK, REST = 15000, 30000
local KINDS = {"waves", "hold", "clock"}
local KIND_NAMES = {waves = "Waves", hold = "Hold the place", clock = "Against the clock"}
local MEDALS = {waves = {3, 5, 10}, hold = {60, 120, 180}, clock = {6, 10, 15}}      -- waves done, seconds held, opponents beaten
local MEDAL_NAMES = {[0] = "none", "bronze", "silver", "gold"}
local GIVES = {[0] = 0, 1, 1.6, 2.4}               -- what a medal makes of the stake
local STAKES = {0, 100, 500, 1000}
local CIRCLE, LONG, HOLD_MOST, STEP = 12, 180, 360, 45      -- metres; seconds: a round, the longest try to hold, until it gets harder
local PLACES = 5
local cfg
local run                                         -- {at, wave, left (still to come), foes, beaten, since, phase = "fight" or "break", ...}
local spot = vh.store.get("place", nil)             -- the place that is chosen; it is one of places
local places = vh.store.get("places", nil)
if type(places) ~= "table" then places = type(spot) == "table" and {spot} or {} end      -- before 0.3.0 there was one
local marks = vh.store.get("marks", {})             -- kind -> your best: seconds held, opponents beaten
local medals = vh.store.get("medals", {})           -- kind -> 1 to 3
if type(marks) ~= "table" then marks = {} end
if type(medals) ~= "table" then medals = {} end
local best = vh.store.get("best", {})
best = {wave = tonumber(best.wave) or 0, beaten = tonumber(best.beaten) or 0, seconds = tonumber(best.seconds) or 0}
local cap                                         -- the most possible stars, held at none: {was}

local function clock(ms) return string.format("%d:%02d", ms // 60000, ms // 1000 % 60) end
local function capBack()                          -- somebody else set it meanwhile: theirs
  if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == 0 then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end
  cap = nil
end
local function score(r) return r.kind == "hold" and math.floor(r.held) or r.kind == "clock" and r.beaten or r.done end
local function medal(kind, points)
  local m = 0
  for i, need in ipairs(MEDALS[kind]) do if points >= need then m = i end end
  return m
end
local function near(p)                             -- which of your places is here
  for _, x in ipairs(places) do if S.far(x, p) < 40 then return x end end
end
local away = vh.store.get("away", nil)              -- character -> {sum, cash}: the stake that is out, and the wallet without it; off: yours again, whatever the wallet says
if type(away) ~= "table" then away = {} end
local function who() local p = S.me() return string.format("%X", p and vh.model_key(p) or 0) end      -- Jason or Lucia
local function out(k, a) away[k] = a vh.store.set("away", away) end
local function lookBack(tries)                     -- a new start, a load, an arrest, the other one of the two: was a stake still out?
  if run then return end
  local k = who()
  local a, cash = away[k], vh.cash()
  local sum = type(a) == "table" and math.tointeger(tonumber(a.sum))
  if not sum then return end
  if not cash then if tries < 5 then vh.after(3000, function() lookBack(tries + 1) end) end return end
  if a.off or cash == a.cash then
    local ok, no = vh.cash_add(sum)
    if not ok then log("the stake waits: %s", no) return out(k, {sum = sum, off = true, won = a.won}) end
    vh.notify(a.won and "Arena: your money is here now" or "Arena: Your stake is back")
    if a.won and sum ~= a.won then vh.emit("income", {from = ID, what = "Arena", sum = sum, kind = "prize"}) end
  else log("a stake was out, but this wallet is another one: it has it already") end
  out(k)
end
vh.after(6000, function() lookBack(1) end)
vh.every(60000, function() local a = away[who()] if type(a) == "table" and a.off then lookBack(5) end end)      -- what waits is tried again
local function payOut(r, why, m)                   -- -> what the note says about the money
  if r.stake == 0 or why == "loaded" then return end      -- after a load the wallet is the one of the save: lookBack
  local free = why == "mission" or why == "nobody" or why == "police"
  local bonus = m > 0 and (r.fists and 0.25 or 0) + (r.bare and 0.25 or 0) or 0
  local sum = math.floor(r.stake * (GIVES[m] + bonus))
  if free or why == "off" then sum = math.max(r.stake, sum) end      -- something came in between: never less than the stake, and a medal you had by then counts
  if sum > r.stake then sum = r.stake + S.wage(sum - r.stake) end      -- what you win on top counts as any other pay does
  if why == "off" then return out(r.who, {sum = sum, off = true, won = sum ~= r.stake and r.stake or nil}) end      -- nothing is paid while a mod ends: it may be a load that ends it
  out(r.who)
  if sum <= 0 then return "The stake is gone" end
  local ok, no = vh.cash_add(sum)
  if not ok then                                   -- a full wallet: until 2026-12-26 the stake and the winnings were gone with it. They wait now
    log("not paid, it waits: %s", no)
    out(r.who, {sum = sum, off = true, won = r.stake})
    return "Not paid: " .. tostring(no)
  end
  if sum ~= r.stake then vh.emit("income", {from = ID, what = "Arena", sum = sum, kind = "prize"}) end
  return free and sum == r.stake and "Your stake is back" or string.format("You get $%d", sum)
end
-- Who is with you (partner, crew, dog: "with", asked for at the start) fights along. That is allowed, and the card at the end says so,
-- so that a best mark is not taken for one fought alone.
local company = {}                                 -- who says so -> {n, at}
local function helpers() local c = 0 for _, w in pairs(company) do if vh.ticks() - w.at < 90000 then c = c + w.n end end return c end
vh.on("with", function(_, v)                       -- said every ten seconds, and when somebody comes or goes
  if type(v) ~= "table" or not v.kind or v.kind == "fare" then return end
  company[tostring(v.from or v.kind)] = {n = tonumber(v.n) or 0, at = vh.ticks()}
  if run then run.helped = math.max(run.helped or 0, helpers()) end      -- the most that were there at one time
end)
local function finish(why, text)
  if not run then return end
  local r = run
  run = nil
  for _, f in ipairs(r.foes) do f.q.gone = nil S.leave(f.q, why, "now") end
  vh.task_line("arena")
  if r.panel then vh.note_close(r.panel) end
  if r.clip then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, false) end
  capBack()
  local me = S.me()
  if me and S.alive(me) and why ~= "loaded" and n("ENTITY::GET_ENTITY_HEALTH", me) < r.health then n("ENTITY::SET_ENTITY_HEALTH", me, r.health, nil, false, false) end
  local seconds = (vh.ticks() - r.since) // 1000
  local points = score(r)
  local m = medal(r.kind, points)
  log("over: %s, %s, %d waves, %d beaten, %.0f s held, %d s, medal %d, stake %d, %d with you", why, r.kind, r.done, r.beaten, r.held, seconds, m, r.stake, r.helped)
  local record
  if r.kind == "waves" then
    record = r.done > best.wave or r.done == best.wave and r.beaten > best.beaten
    if record and r.beaten > 0 then best = {wave = r.done, beaten = r.beaten, seconds = seconds}; vh.store.set("best", best) end
  else
    record = points > (tonumber(marks[r.kind]) or 0)
    if record then marks[r.kind] = points; vh.store.set("marks", marks) end
  end
  if m > (tonumber(medals[r.kind]) or 0) then medals[r.kind] = m; vh.store.set("medals", medals) end
  local here = near(r.at)
  if here and points > 0 then
    if type(here.best) ~= "table" then here.best = {} end
    if points > (tonumber(here.best[r.kind]) or 0) then here.best[r.kind] = points; vh.store.set("places", places) end
  end
  local money = payOut(r, why, m)
  if why ~= "loaded" and why ~= "off" then
    vh.note{kind = record and r.beaten > 0 and "receipt" or "info", title = "Arena", seconds = 12, amount = record and r.beaten > 0 and "Best mark" or nil,
      text = string.format(r.helped > 0 and "%s Waves: %d. Opponents: %d. Time: %s. With you: %d." or "%s Waves: %d. Opponents: %d. Time: %s.", vh.translate(text), r.done, r.beaten, clock(seconds * 1000), r.helped)}
    if m > 0 then vh.notify("Arena: medal in " .. MEDAL_NAMES[m]) end
    if m >= 2 and r.beaten > 0 then S.news(string.format("A fight in the open: one against many, and %d of them had enough", r.beaten), {kind = "sport", big = m == 3}) end
    if money then vh.notify("Arena: " .. money) end
  end
end

-- ---------------------------------------------------------------- a wave
local function size(wave) return math.max(1, math.min(cfg.six and 6 or 3, 3 + (wave - 1) // 2)) end
local function nextWave()
  local r = run
  r.wave = r.wave + 1
  r.phase, r.left, r.waveAt, r.nextAt = "fight", r.kind == "waves" and math.max(1, size(r.wave) - (r.help == "fewer" and 1 or 0)) or 1, vh.ticks(), 0
  r.champion = cfg.champion and r.kind == "waves" and r.wave % 5 == 0
  r.aim = math.min(60, 15 + r.wave * 5) // (r.help == "aim" and 2 or 1)
  if r.help == "clip" then r.clip = S.me(); n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, true)
  elseif r.clip then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", r.clip, false); r.clip = nil end
  r.help = nil
  log("wave %d: %d opponents, aim %d", r.wave, r.left, r.aim)
end
local function weapon(wave)
  if cfg.weapons == 1 then return nil end
  if cfg.weapons == 3 and wave >= 4 and math.random(3) == 1 then return "weapon_pistol" end
  return math.random(2) == 1 and "weapon_knife" or nil
end
local function add(r)                              -- one more, behind you or at the side; from a timer
  local me = S.me()
  if not me or run ~= r then return end
  local here, cam = S.pos(me), n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local back = (cam and cam.z or 0) + math.pi            -- radians, as S.approach takes it
  local at
  for _, turn in ipairs({0, 0.6, -0.6, 1.2, -1.2, 1.8, -1.8}) do
    local a, d = back + turn + math.random() * 0.3, 24 + math.random() * 10
    local p = {x = here.x - math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z}
    if not S.seen(p) then at = p break end
  end
  if not at then return end
  local wave = r.wave
  local counted = #r.foes < 3
  local f = {}
  local q, why = S.person{model = LOOKS[math.random(#LOOKS)], at = at, heading = math.atan(-(here.x - at.x), here.y - at.y), guest = not counted, gone = function(how)
    if run ~= r then return end
    for i, x in ipairs(r.foes) do if x == f then table.remove(r.foes, i) break end end
    if how == "dead" or how == "beaten" then r.beaten = r.beaten + 1 end
  end}
  if not q then
    r.fails = (r.fails or 0) + 1
    log("nobody came: %s", why)
    return
  end
  r.fails = 0
  f.q, f.taskAt = q, vh.ticks()
  r.came = r.came + 1
  if r.champion or cfg.champion and r.kind ~= "waves" and r.came % 8 == 0 then
    r.champion, f.champion = false, true
    local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false) * 2
    n("ENTITY::SET_ENTITY_MAX_HEALTH", q.ped, most)
    n("ENTITY::SET_ENTITY_HEALTH", q.ped, most, nil, false, false)
    vh.notify("Arena: a champion is coming. They take twice as much")
  end
  r.foes[#r.foes + 1] = f
  r.left = r.left - 1
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true)
  n("PED::SET_PED_ACCURACY", q.ped, math.min(75, r.aim + (f.champion and 15 or 0)))
  local arm = weapon(wave)
  if arm then vh.give_weapon(q.ped, arm) end
  n("TASK::TASK_COMBAT_PED", q.ped, me, 0, 0, 0, 0)
end
local HELPS = {
  health = {"Full health", "now"}, clip = {"A magazine that does not run empty", "one wave"}, fewer = {"One opponent fewer", "one wave"},
  aim = {"They aim half as well", "one wave"}, rest = {"Half a minute to rest", "now"},
}
local function pause()                             -- between two waves: one of three helps
  local r = run
  r.phase, r.breakTill = "break", vh.ticks() + (r.bare and 8000 or BREAK)
  if r.bare then return end
  local pick, options = {"clip", "fewer", "aim", "rest"}, {{id = "health", text = HELPS.health[1], right = HELPS.health[2]}}
  for _ = 1, 2 do
    local id = table.remove(pick, math.random(#pick))
    options[#options + 1] = {id = id, text = HELPS[id][1], right = HELPS[id][2]}
  end
  r.panel = vh.talk{name = "Arena", text = "Pick one help before the next wave.", options = options, seconds = 14, on_answer = function(id)
    if run ~= r or r.phase ~= "break" or not HELPS[id] or r.help then return end
    r.help, r.panel = id, nil
    log("help: %s", id)
    local me = S.me()
    if id == "health" and me then n("ENTITY::SET_ENTITY_HEALTH", me, n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false), nil, false, false) end
    r.breakTill = vh.ticks() + (id == "rest" and REST or 4000)
  end}
end

local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- while you fight nobody drops in, and no other job begins ("job_on")
O.watch(function() return run ~= nil end, "round")
local function start()
  if run then return vh.notify("Arena: it is running already") end
  local me = S.me()
  if S.engaged() == "custody" then return vh.notify("Arena: not while you are locked up") end
  if not S.free() then return vh.notify("Arena: not during a mission or with the police behind you") end
  if O.why() then return vh.notify("Arena: " .. O.why()) end
  if S.car(me) then return vh.notify("Arena: get out of the car first") end
  if n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) ~= 0 then return vh.notify("Arena: not in here, go outside") end
  local people = 0
  for _, p in ipairs(vh.nearby_people(60, 24)) do if p ~= me and S.alive(p) and n("PED::IS_PED_HUMAN", p) then people = people + 1 end end
  if people >= QUIET then return vh.notify("Arena: too many people here. A field, a beach or an empty car park is better") end
  local stake = STAKES[cfg.stake] or 0
  if stake > 0 then
    local ok, why = vh.cash_take(stake)
    if not ok then return vh.notify("Arena: the stake was not taken: " .. tostring(why)) end
    vh.emit("expense", {from = ID, what = "Arena", sum = stake, kind = "fun"})
  end
  run = {kind = KINDS[cfg.kind] or "waves", stake = stake, fists = cfg.fists, bare = cfg.bare, held = 0, fought = 0, came = 0, at = S.pos(me), wave = 0, done = 0, beaten = 0, foes = {}, left = 0, since = vh.ticks(), health = n("ENTITY::GET_ENTITY_HEALTH", me), phase = "break", breakTill = vh.ticks() + 5000}
  run.who, run.helped = who(), helpers()
  vh.emit("with_ask", {})
  if stake > 0 then out(run.who, {sum = stake, cash = vh.cash()}) end
  if cfg.police then
    local was = n("PLAYER::GET_MAX_WANTED_LEVEL")
    if type(was) == "number" and was > 0 then cap = {was = was}; n("PLAYER::SET_MAX_WANTED_LEVEL", 0) end
  end
  vh.emit("event_running", {id = ID})
  log("starts: %s, %d people nearby, stake %d", run.kind, people, stake)
  vh.notify(run.kind == "hold" and "Arena: stay within 12 m of here. They come in five seconds" or run.kind == "clock" and "Arena: three minutes, as many as you can. They come in five seconds" or "Arena: the first wave comes in five seconds")
end

-- ---------------------------------------------------------------- twice a second
local told = 0
local function round(r, now, here)                 -- hold and clock: one after the other, harder every 45 seconds; true: it is over
  local dt = math.min(2, (now - (r.lookAt or now)) / 1000)
  r.lookAt = now
  r.fought = r.fought + dt
  r.wave = 1 + math.floor(r.fought / STEP)
  r.aim, r.left = math.min(60, 15 + r.wave * 5), 1
  if #r.foes > 0 then r.waveAt = now end
  if r.kind == "hold" then
    r.off = S.far(here, r.at)
    if r.off <= CIRCLE then r.held = math.min(LONG, r.held + dt) end
    if r.held >= LONG then finish("won", "You held it.") return true end
    if r.fought >= HOLD_MOST then finish("time", "The time is up.") return true end
  elseif r.fought >= LONG then finish("won", "The time is up.") return true end
end
local way                                         -- to the place you remembered: {at, mark}
local function arrived()
  if not way then return end
  if way.mark then vh.marker_remove(way.mark) end
  way = nil
  vh.emit("guide_off", {from = "Arena"})
end
vh.every(500, function()
  if vh.paused() then return end
  local me, now = S.me(), vh.ticks()
  if not me then return end
  if way and S.far(S.pos(me), way.at) < 25 then arrived() end
  local r = run
  if not r then return end
  local a = away[r.who]
  if a and who() == r.who and vh.cash() ~= a.cash then a.cash = vh.cash() out(r.who, a) end
  if vh.has("mission") and vh.mission() == true then return finish("mission", "A mission begins.") end
  if not S.alive(me) then return finish("dead", "You went down.") end
  local here = S.pos(me)
  if S.far(here, r.at) > RANGE then return finish("away", "You left the place.") end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return finish("police", "The police are coming, the arena closes.") end
  if cfg.safe and n("ENTITY::GET_ENTITY_HEALTH", me) < 0.25 * n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) then return finish("beaten", "You are beaten.") end
  if now - told > 5000 then told = now; vh.emit("event_running", {id = ID}) end
  -- A fight you asked for: no gun permit is asked for while it runs (Gun permits forgets it after 12 seconds).
  if now - (r.gunsAt or 0) >= 3000 then r.gunsAt = now; vh.emit("guns_free", {from = ID}) end
  for i = #r.foes, 1, -1 do
    local f = r.foes[i]
    local ped = f and f.q.ped
    if f and S.alive(ped) then
      if n("ENTITY::GET_ENTITY_HEALTH", ped) < (f.champion and 0.2 or 0.35) * n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) then S.leave(f.q, "beaten", "flee")
      elseif S.far(S.pos(ped), here) > 100 then S.leave(f.q, "lost", "now")
      elseif now - f.taskAt > 5000 then
        f.taskAt = now
        if not n("PED::IS_PED_IN_COMBAT", ped, me) then n("TASK::TASK_COMBAT_PED", ped, me, 0, 0, 0, 0) end
      end
    end
  end
  if r.fists and r.phase == "fight" and n("WEAPON::IS_PED_ARMED", me, 7) == true then
    r.fists = false
    vh.notify("Arena: you have a weapon in your hand. \"Fists only\" counts no more")
  end
  if r.phase == "fight" and r.kind ~= "waves" and round(r, now, here) then return end
  if r.phase == "break" then
    if now >= r.breakTill then nextWave() end
  elseif r.left > 0 then
    if now >= r.nextAt and #r.foes < (cfg.six and 6 or 3) and (S.room() > 0 or #r.foes >= 3) then r.nextAt = now + 1500; vh.after(0, function() add(r) end) end
    if #r.foes == 0 and (r.fails or 0) >= 4 or #r.foes == 0 and now - r.waveAt > 45000 then return finish("nobody", "Nobody else is coming.") end
  elseif #r.foes == 0 then
    r.done = r.wave
    log("wave %d is done after %.0f s", r.wave, (now - r.waveAt) / 1000)
    if r.wave >= WAVES[cfg.waves] then return finish("won", "All waves are done.") end
    pause()
  end
  if run ~= r then return end
  if r.phase == "break" then vh.task_line("arena", {left = "Arena", mid = "Next wave: " .. r.wave + 1, right = string.format("%d s", math.max(0, (r.breakTill - now) // 1000))})
  elseif r.kind == "hold" then
    local out = (r.off or 0) > CIRCLE
    vh.task_line("arena", {left = out and "Back into the circle" or "Hold the place", mid = clock(math.floor(r.held) * 1000) .. " / " .. clock(LONG * 1000), right = out and string.format(vh.units() == "imperial" and "%d yd" or "%d m", math.ceil((r.off - CIRCLE) * (vh.units() == "imperial" and 1.0936 or 1))) or nil, progress = r.held / LONG, warn = out})
  elseif r.kind == "clock" then
    vh.task_line("arena", {left = "Against the clock", mid = "Opponents: " .. r.beaten, right = clock(math.max(0, LONG - r.fought) * 1000 // 1), progress = math.min(1, r.fought / LONG), warn = r.fought > LONG - 20})
  else vh.task_line("arena", {left = "Arena", mid = "Wave " .. r.wave, right = string.format("%d left", r.left + #r.foes)}) end
end)
vh.on("player_spawned", function() finish("loaded") vh.after(3000, function() lookBack(1) end) end)
local function ended(why)                        -- the mod ends. "load", "undo", "fresh": another save is there already. Its body keeps its health, and nothing of this fight is booked
  finish((why == "load" or why == "undo" or why == "fresh") and "loaded" or "off")
  arrived()
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------- the page
local page = vh.page("Arena")
page:section("Status")
page:status("Now", function() return not run and "not running" or run.phase == "break" and "a break" or "Wave " .. run.wave end)
page:status("Best mark", function() return best.beaten == 0 and "none yet" or string.format("%d waves, %d opponents in %s", best.wave, best.beaten, clock(best.seconds * 1000)) end)
page:status("Hold the place", function() return marks.hold and clock(marks.hold * 1000) or "none yet" end)
page:status("Against the clock", function() return marks.clock and "Opponents: " .. marks.clock or "none yet" end)
page:status("Medals", function()
  local tr, out = vh.translate, {}
  for _, k in ipairs(KINDS) do if medals[k] then out[#out + 1] = tr(KIND_NAMES[k]) .. ": " .. tr(MEDAL_NAMES[medals[k]]) end end
  return #out == 0 and "none yet" or table.concat(out, ", ")
end)
page:action("Start here", start)
page:help("Away from people: a field, a beach or an empty car park. You bring your own weapons.")
page:action("Stop", function() if run then finish("stopped", "You stopped it.") end end)
page:section("Places of your own")
local function choose(p) spot = p; vh.store.set("place", p); vh.store.set("places", places) end
page:action("Remember this place", function()
  local me = S.me()
  if not me then return end
  local p = S.pos(me)
  local old = near(p)
  if old then choose(old) return vh.notify("Arena: this place is remembered already") end
  if #places >= PLACES then return vh.notify("Arena: five places at most. Forget one first") end
  places[#places + 1] = {x = p.x, y = p.y, z = p.z, name = S.area(p)}
  choose(places[#places])
  vh.notify("Arena: remembered")
end)
local function at() for i, p in ipairs(places) do if p == spot or type(spot) == "table" and p.x == spot.x and p.y == spot.y then return i end end return 0 end
page:action("Next place", function()
  if #places == 0 then return vh.notify("Arena: no place is remembered yet") end
  choose(places[at() % #places + 1])
end)
page:action("Show me the way there", function()
  if type(spot) ~= "table" or not tonumber(spot.x) then return vh.notify("Arena: no place is remembered yet") end
  arrived()
  local p = {x = spot.x + 0.0, y = spot.y + 0.0, z = (tonumber(spot.z) or 0) + 0.0}
  way = {at = p, mark = vh.marker_add(p)}
  vh.emit("guide_to", {name = "Arena", x = p.x, y = p.y, z = p.z, from = "Arena"})
end)
page:status("Remembered", function() return type(spot) == "table" and string.format("%d of %d, %s", at(), #places, spot.name or "?") or "none yet" end)
page:status("Best marks there", function()
  local b = type(spot) == "table" and type(spot.best) == "table" and spot.best or {}
  local tr, out = vh.translate, {}
  if b.waves then out[1] = tr("Waves: " .. b.waves) end
  if b.hold then out[#out + 1] = tr(KIND_NAMES.hold) .. ": " .. clock(b.hold * 1000) end
  if b.clock then out[#out + 1] = tr("Opponents: " .. b.clock) end
  return #out == 0 and "none yet" or table.concat(out, ", ")
end)
page:action("Forget this place", function()
  local i = at()
  if i == 0 then return vh.notify("Arena: no place is remembered yet") end
  table.remove(places, i)
  arrived()
  choose(places[math.min(i, #places)])
end)
cfg = page:settings({
  {id = "kind", label = "Kind of fight", section = "Settings", options = {"waves", "hold the place", "against the clock"}, default = 1,
   help = "Hold: three minutes within 12 m, the clock stands while you are outside. Against the clock: as many as you can in three minutes."},
  {id = "waves", label = "Waves", options = {"3", "5", "10", "until I stop"}, default = 2},
  {id = "weapons", label = "Their weapons", options = {"fists", "knives too", "pistols from wave 4"}, default = 1},
  {id = "safe", label = "Stop before I die", default = true, help = "Below a quarter of your health it is over. A single heavy hit can still be too much."},
  {id = "police", label = "No police while it runs", default = true, help = "The most possible stars are held at none, and put back afterwards."},
  {id = "six", label = "Up to six at once", default = false, help = "In testing. The menu's mods share three people; more may cost frames."},
  {id = "champion", label = "Champions", default = true, help = "Every fifth wave somebody who takes twice as much and aims better."},
  {id = "stake", label = "Stake", section = "Rules and stake", options = {"none", "$100", "$500", "$1,000"}, default = 1,
   help = "Bronze gives it back, silver 1.6 times, gold 2.4 times. Without a medal it is gone. Bronze: 3 waves, 1 minute held or 6 opponents."},
  {id = "fists", label = "Fists only", default = false, help = "A quarter of the stake more. It counts no more once you have a weapon in your hand."},
  {id = "bare", label = "No helps", default = false, help = "A quarter of the stake more, and only eight seconds between two waves."},
})
