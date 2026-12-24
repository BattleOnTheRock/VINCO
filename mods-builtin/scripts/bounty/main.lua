-- Bounty: lose the police and get paid, $250 for each star of the chase (its highest level) and $50 for each full
-- minute it lasted. Escape again within ten minutes and the next pay rises by a quarter, up to double. Nothing when you
-- die or get arrested, and a chase has to last 20 seconds. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in
-- MODS > Library.
-- The money goes into your wallet through the game's own pay-in (the save keeps it; the wallet holds up to $20,000).
--   standing.lua   leave the money on your head: a quarter more each game day, a poster of you, two hunters now and then
--   hunt.lua       the bail office: three people to look for each game day
--   pursuit.lua    the hunters' car (the same file as in Cases)
-- Told: "bounty_paid" {sum, stars, seconds}, and "marked_person" {from, who, name, kind = "hunter" or "target"} every five seconds.
-- The hunters and the bail office are in testing: not seen in the game yet.

local MOST_MINUTES = 10
local RANKS = {{0, "Nobody"}, {2500, "Troublemaker"}, {10000, "Outlaw"}, {30000, "Most wanted"}, {75000, "Leonida legend"}}
local peak, since, lost = 0, 0, false
local streak, lastEscape = 0, 0
local total = vh.store.get("total", 0)
local best = vh.store.get("best", {pay = 0, seconds = 0, streak = 0})
local escapes = vh.store.get("escapes", 0)
local cfg                -- the page's settings
local cars = {}          -- the vehicles used in this chase
local shot, lastCar      -- did you fire in this chase; the name of the last vehicle in it
local awards = vh.store.get("awards", {})
if type(awards) ~= "table" then awards = {} end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "bounty")
local function log(...) vh.log("bounty: " .. string.format(...)) end
local function book(sum, what, kind)                  -- the wallet takes $5,000 at a time, more goes to the bank
  local ok, why
  if sum > 5000 then ok, why = vh.bank_add(sum) else ok, why = vh.cash_add(sum) end
  if ok then vh.emit("income", {from = "bounty", what = what, sum = sum, kind = kind or "prize"}) end
  return ok, why
end
local function metres(m) return vh.units() == "imperial" and (m < 300 and string.format("%d yd", math.floor(m * 1.0936)) or string.format("%.1f mi", m / 1609.344)) or m < 1000 and string.format("%d m", math.floor(m)) or string.format("%.1f km", m / 1000) end
local tools = {cfg = function() return cfg end, log = log, book = book, metres = metres}
local P = load(vh.read_file("pursuit.lua"), "=pursuit")()(vh, S, "bounty")
local standing = load(vh.read_file("standing.lua"), "=standing")()(vh, S, P, tools)
local hunt = load(vh.read_file("hunt.lua"), "=hunt")()(vh, S, tools)

local function n(name, ...) return vh.native(name, ...) end
local function clock(s) return string.format("%d:%02d", s // 60, s % 60) end
local function worth(stars, ms, run)
  local base = cfg.star * stars + cfg.minute * math.min(MOST_MINUTES, ms // 60000)
  local swaps = math.max(0, #cars - 1)                -- another car on the way: 10 % each, up to three
  return math.min(5000, math.floor(base * (1 + (cfg.streak and 0.25 * math.min(4, run) or 0)) * (1 + 0.1 * math.min(3, swaps))))
end
local function runNow() return vh.ticks() - lastEscape < 600000 and streak or 0 end

local function rank() local r = RANKS[1][2]; for _, x in ipairs(RANKS) do if total >= x[1] then r = x[2] end end; return r end

local function award(id, name)
  awards[id] = (tonumber(awards[id]) or 0) + 1
  vh.store.set("awards", awards)
  if awards[id] == 1 then vh.note{kind = "receipt", title = "Bounty", text = "Award: " .. name, seconds = 8} end
end
local function done(stars, ms, amount)                -- an escape counts, whether it is paid now or later
  streak, lastEscape = runNow() + 1, vh.ticks()
  escapes = escapes + 1
  vh.store.set("escapes", escapes)
  if shot == false then award("quiet", "Without a shot") end
  if #cars == 0 then award("foot", "On foot") end
  vh.emit("bounty_paid", {sum = amount, stars = stars, seconds = ms // 1000})
  best.pay, best.seconds, best.streak = math.max(best.pay, amount), math.max(best.seconds, ms // 1000), math.max(best.streak, streak)
  vh.store.set("best", best)
end
local function add(sum) total = total + sum; vh.store.set("total", total) end
local function pay(stars, ms)
  local before = rank()
  local run = runNow()
  local amount = worth(stars, ms, run)
  local ok, why = book(amount, "Escape")
  if not ok then return vh.notify("Bounty: not paid - " .. tostring(why)) end
  add(amount)
  done(stars, ms, amount)
  local row = run > 0 and ", escape " .. streak .. " in a row" or ""
  vh.notify(string.format("Bounty: $%d paid. You shook off %s in %s%s", amount, stars == 1 and "1 star" or stars .. " stars", clock(ms // 1000), row))
  if rank() ~= before then vh.notify("Bounty: the street calls you \"" .. rank() .. "\" now") end
end
local function stand(stars, ms)                       -- the money stays on your head
  local amount = worth(stars, ms, runNow())
  done(stars, ms, amount)
  standing.start(amount, lastCar)
  vh.notify(string.format("Bounty: $%d stay on your head. It grows by a quarter each game day", standing.sum()))
end
local function settle(stars, ms)
  if cfg.after == 1 then return pay(stars, ms) end
  if cfg.after == 2 then return stand(stars, ms) end
  local answered = false
  local function choose(id) if not answered then answered = true; if id == "yes" then stand(stars, ms) else pay(stars, ms) end end end
  local shown = vh.call{name = "Bounty", text = string.format("$%d for your escape. Let it stand? It grows by a quarter each game day, but hunters come too.", worth(stars, ms, runNow())),
    yes = "Let it stand", no = "Pay me now", seconds = 20, on_answer = choose}
  if not shown then choose("no") end
end

local function caught(me)     -- an arrest: no pay, and the run is over
  if me and n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) then lost, streak = true, 0 end
end
vh.on("wanted_changed", function(_, v)
  if v.level > 0 then
    if peak == 0 then since, lost, cars, shot, lastCar = vh.ticks(), false, {}, false, nil end
    peak = math.max(peak, v.level)
    caught(n("PLAYER::PLAYER_PED_ID"))
    return
  end
  local stars, ms = peak, vh.ticks() - since
  peak = 0
  local me = n("PLAYER::PLAYER_PED_ID")
  caught(me)
  if stars == 0 or lost or ms < cfg.shortest * 1000 then return end
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  settle(stars, ms)
end)
vh.on("player_died", function() lost, streak = true, 0 standing.lose("you died") end)
vh.on("police_arrest", function() standing.lose("you were arrested") end)

local function collect(why)
  local sum = standing.sum()
  if standing.collect(why) then add(sum) end
end
local nextLook = 0
vh.on_frame(function()
  if peak == 0 or lost then return end
  local ms = vh.ticks() - since
  if vh.ticks() >= nextLook then
    nextLook = vh.ticks() + 1000
    local me = n("PLAYER::PLAYER_PED_ID")
    caught(me)                                        -- the stars often go only when you are free again
    local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    if car then
      local known = false
      for _, c in ipairs(cars) do known = known or c == car end
      if not known and #cars < 8 then cars[#cars + 1] = car end
      if type(car) == "userdata" then lastCar = vh.model_name(vh.model_key(car) or 0) or lastCar end
    end
  end
  if not cfg.show then return end
  vh.task_line("bounty", {left = "Bounty", mid = "$" .. worth(peak, ms, runNow()), right = clock(ms // 1000), progress = math.min(1, ms / (cfg.shortest * 1000))})
end)

local page, poster, office = vh.page("Bounty"), vh.page("Wanted poster"), vh.page("Bail office")
page:section("Status")
page:status("On your head", function()
  if peak == 0 or lost then return "nothing" end
  return string.format("$%d after %s", worth(peak, vh.ticks() - since, runNow()), clock((vh.ticks() - since) // 1000))
end)
page:status("Escapes in a row", function()
  local r = runNow()
  return r == 0 and "0" or string.format("%d, %s left", r, clock((600000 - (vh.ticks() - lastEscape)) // 1000))
end)
page:help("The next escape within ten minutes pays a quarter more, up to double.")
page:status("The street calls you", rank)
page:status("Earned", function() return string.format("$%d with %d escapes", total, escapes) end)
page:status("Best pay", function() return "$" .. best.pay end)
page:status("Longest chase", function() return clock(best.seconds) end)
page:status("Awards", function() return string.format("%d without a shot, %d on foot", tonumber(awards.quiet) or 0, tonumber(awards.foot) or 0) end)
page:section("In testing")
page:link("Wanted poster", poster)
page:link("Bail office", office)
page:status("Still out", function() return standing.is() and string.format("$%d, day %d of 3", standing.sum(), standing.days()) or "nothing" end)
page:action("Collect it now", function() if standing.is() then collect() else vh.notify("Bounty: no price stands on your head") end end)
cfg = page:settings({
  {id = "star", label = "For each star", section = "Settings", min = 50, max = 1000, step = 50, default = 250, unit = "$", help = "Counted at the highest level of the chase. One escape pays at most $5,000."},
  {id = "minute", label = "For each minute", min = 0, max = 300, step = 25, default = 50, unit = "$", help = "For up to ten minutes."},
  {id = "shortest", label = "Shortest chase that counts", min = 10, max = 180, step = 10, default = 20, unit = "s"},
  {id = "streak", label = "More for escapes in a row", default = true},
  {id = "show", label = "Show the bounty while you are chased", default = true, was = vh.store.get("show", nil)},
  {id = "after", label = "After an escape", options = {"Pay at once", "Let it stand", "Ask me"}, default = 1, help = "What stands grows by a quarter each game day, for three days at most. Dying or an arrest loses it."},
  {id = "hunters", label = "Bounty hunters while it stands", default = true, help = "Two in a car, at most every 20 minutes. In other clothes and without the car of the poster they do not find you."},
  {id = "armed", label = "The hunters carry pistols", default = false},
})
page:action("Forget my records", function()
  best, total, escapes = {pay = 0, seconds = 0, streak = 0}, 0, 0
  awards = {}
  vh.store.set("best", best); vh.store.set("total", 0); vh.store.set("escapes", 0); vh.store.set("awards", awards)
  standing.forget() hunt.forget()
  vh.notify("Bounty: records forgotten")
end)

-- ---------------------------------------------------------------- the poster and the bail office, in the menu and on the phone
local function fixed(page, label, text) page:status(label, function() return text end) end
local function draw()                                 -- both pages again when something has changed
  poster:clear()
  for _, x in ipairs(standing.poster()) do
    if x.kind == "card" then
      fixed(poster, "Sum", x.text)
      for _, f in ipairs(x.fields) do fixed(poster, f[1], f[2]) end
    elseif x.kind == "button" then poster:action(x.text, collect)
    elseif x.kind == "text" then poster:info(x.text) end
  end
  local st = standing.stats()
  fixed(poster, "Hunters met", string.format("%d, %d shaken off, %d beaten", st.met, st.away, st.beaten))
  office:clear()
  office:info("Three people each game day. Alive pays in full, dead 40 %. Ask passers-by near the marker.")
  for i, t in ipairs(hunt.list()) do
    office:section(hunt.name(t))
    office:info(hunt.text(t))
    office:info(hunt.hint(t))
    office:status(hunt.name(t) .. " - $" .. S.wage(t.pay), function()
      local j = hunt.job()
      return j and j.t == t and "you are after them" or ({open = "wanted", caught = "caught", dead = "dead", away = "got away"})[t.state] or "wanted"
    end)
    if t.state == "open" then office:action("Go after " .. hunt.name(t), function() hunt.take(i) end) end
  end
  office:section("So far")
  local c = hunt.stats()
  fixed(office, "Caught", string.format("%d alive, %d dead", c.alive, c.dead))
  fixed(office, "Earned at the bail office", "$" .. c.earned)
  office:action("Stop looking", function() hunt.drop("the bail office waits") end)
end
vh.on("web_ask", function()
  local items = standing.poster()
  items[#items + 1] = {kind = "head", text = "Bail office"}
  for i, t in ipairs(hunt.list()) do
    items[#items + 1] = {text = hunt.name(t), sub = hunt.text(t), right = "$" .. S.wage(t.pay), act = t.state == "open" and "target" .. i or nil, confirm = t.state == "open" and "Go after them?" or nil}
  end
  vh.emit("web_site", {from = "bounty", id = "wanted", name = "Wanted posters", about = "Who is looked for in the city, and for how much", items = items})
end)
local function act(id)
  if id == "collect" then return collect() end
  local i = type(id) == "string" and tonumber(id:match("^target(%d)$"))
  if i then hunt.take(i) end
end
vh.on("web_do", function(_, v) if type(v) == "table" and v.from == "bounty" then act(v.act) end end)
vh.on("job_ask", function() hunt.offers() end)
vh.on("job_take", function(_, v) if type(v) == "table" and v.from == "bounty" then act(v.id) end end)

-- ---------------------------------------------------------------- the clock
local round, drawn, resumeAt = 0, nil, 0
vh.every(100, function()                              -- a shot is short: looked for ten times a second, and only in a chase
  if peak > 0 and shot == false and n("PED::IS_PED_SHOOTING", n("PLAYER::PLAYER_PED_ID")) then shot = true end
end)
vh.every(500, function()
  local me, now = S.me(), vh.ticks()
  if not me or vh.paused() or now < resumeAt then return end
  hunt.tick(me, now)
  round = round + 1
  if round % 10 ~= 0 then return end
  hunt.mark()
  if standing.is() and standing.over() then collect("three days") end
  standing.watch()
  local state = {standing.sum(), tostring(standing.hidden()), tostring(hunt.job()), hunt.stats().earned, standing.stats().met}
  for _, t in ipairs(hunt.list()) do state[#state + 1] = t.who .. t.state end
  state = table.concat(state, "|")
  if state ~= drawn then drawn = state; draw() end
end)
vh.after(200, draw)
vh.on("player_spawned", function()
  hunt.stop()
  resumeAt = vh.ticks() + 3000
end)
vh.on_stop(function() hunt.stop() P.stop("the mod is off") end)
