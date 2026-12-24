-- Better Life: several small mods for a more real, more comfortable game in one, each with its own switch.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library; a part that is off costs nothing.
-- In testing.
--
-- Better Life is only the bundle. Every part is a complete mod in a folder of its own, parts/<id>/ with main.lua, manifest.ini
-- and guide.txt, and knows nothing of the bundle. To take one out, copy its folder to mods\scripts: it is a single mod then,
-- and the part here steps aside while that one is on. Delete a folder in parts/ and the part is gone from the panel.
-- This file loads a part with load(vh.read_file(...)) and gives it a "vh" of its own that
--   - remembers the timers, events, hotkeys, frame functions, pages, meters, map markers and stop functions the part asks for,
--     so that one part can be switched off without the others,
--   - keeps the part's saved values apart (its vh.store keys and page:settings ids get the part's name in front),
--   - makes every function the part handed over do nothing once the part is off,
--   - keeps an error in one part to that part: the call is dropped and logged, the third within a minute stops the part alone,
--   - measures what each part costs and logs it once a minute.
-- It needs only what VINCOHook's Lua mods have (vh.page, vh.store, timers, vh.read_file). Parts that use more
-- (the menu's own widgets through vh.row, drawing, meters) ask with vh.has first and say so when it is missing.

-- By area, as the panel shows them. replaces: single mods from before 2026-12-21 that a part took in.
local PARTS = {
  {area = "Your life"},
  {id = "needs", name = "Needs", on = false,
   about = "Hunger, thirst and sleep: eat, drink and rest, or it shows."},
  {id = "injuries", name = "Injuries", on = false,
   about = "Wounds where you were hit: bleeding, limping, broken bones. Bandages, clinics and a bill."},
  {id = "bleeding-out", name = "Bleeding out", on = true,
   about = "You do not die at once: you lie on the ground, and somebody can still call an ambulance."},
  {id = "home", name = "Home and sleep", on = false, replaces = {"Buy a home", "Sleep"},
   about = "Buy and furnish homes, keep cash in a safe, collect rent, and sleep: at home, in the car or in the street."},
  {id = "economy", name = "Economy & money balancer", on = false,
   about = "Taxes, living costs, bills, investments, a car that needs papers. Money gets a meaning."},
  {id = "planner", name = "Planner", on = false,
   about = "A calendar for all parts, three ideas for today, long goals and a diary that writes itself."},
  {id = "work", name = "Work", on = false,
   about = "One job board for every job: offers, ranks that open new things, your reliability, small jobs for a start."},
  {id = "licence", name = "Licence and wallet", on = false,
   about = "Driving school, theory and a test drive. An app with your ID card, your licence and your other papers."},
  {id = "phone", name = "Phone apps", on = true,
   about = "Mail, contacts, a browser and all your documents on the phone, beside the game's own apps. The bank, taxes and licences come with Economy."},
  {id = "business", name = "Small businesses", on = false,
   about = "A shop of your own that earns by the clock: goods, a till, a manager, robbers."},
  {id = "backroom", name = "Backroom", on = false,
   about = "A black market on the phone: offers that change every day, dead drops, sellers who cheat, and a car they are looking for."},
  {id = "friends", name = "Friends", on = false,
   about = "People from the street become friends: meet them, they call you, and you lose them if you never have time."},
  {id = "rides", name = "Rides", on = false,
   about = "A taxi app on the phone: a real cab comes, you sit in the back, it drives you there. Needs experimental spawning."},
  {id = "night-out", name = "Night out", on = false,
   about = "An evening with friends: dinner, a bar, a club, and the way home."},
  {id = "outdoors", name = "Outdoors", on = false,
   about = "Pitch a tent, cook, sit by the fire, watch animals, and move on in the morning."},
  {id = "market", name = "Market apps", on = false,
   about = "Buy new and used cars, bid at auctions, trade a made-up coin and have groceries delivered, all on the phone."},
  {id = "hardcore", name = "Hardcore", on = false,
   about = "A harder game: what it changes is on its own page."},
  {id = "body-feel", name = "Body feedback", on = false,
   about = "Your state shows: sweat, wet clothes, a heartbeat at the screen's edges. A swaying view and an unsteady aim are in testing."},
  {id = "firefights", name = "Firefights", on = false,
   about = "How a gun fight plays, as three profiles: how well they aim, how fast they fire, how much they and you take."},
  {area = "The city"},
  {id = "city-traffic", name = "City traffic", on = false, replaces = {"Flash to pass"},
   about = "Drivers answer your lights, mind you in their way and want accidents settled. Sirens, rush hour, traffic events."},
  {id = "street-life", name = "Street life", on = false, replaces = {"World events"},
   about = "Things happen to people around you: thieves, muggers, somebody who fainted. The street remembers what you do."},
  {id = "people-talk", name = "People answer", on = false,
   about = "Passers-by speak up, with the game's own voices: when you run into them, aim at them, save them, are hurt or wanted. They remember you."},
  {id = "conversations", name = "Conversations", on = false,
   about = "Talk to anybody: who they are, the hour, the weather and what you did decide what they say. They remember you, and now and then speak first."},
  {id = "police-supremacy", name = "Police Supremacy", on = false,
   about = "The police do police work: they stop, fine and arrest, you and others."},
  {id = "prison", name = "Prison", on = false,
   about = "After an arrest, if you say yes: a short sentence in Hamlet, with things to do that shorten it, and bail."},
  {id = "court", name = "Record and court", on = false,
   about = "What you did gets a date, a lawyer and a verdict. You can prepare for it until the last moment."},
  {id = "traffic-stop", name = "Traffic stop", on = false,
   about = "A patrol car stops you, the officer comes to your window and wants to see your papers."},
  {id = "traffic-law", name = "Traffic rules", on = false,
   about = "The road's own speed limit on the screen. Speeding, red lights, the pavement and driving against the traffic are offences."},
  {id = "city-rhythm", name = "City rhythm", on = false,
   about = "Streets follow the clock, the rain and the kind of place: empty at night, busy at rush hour, lively on the beach."},
  {id = "news", name = "City news", on = false,
   about = "A page in the phone's browser where the city talks about what really happened."},
  {id = "storm", name = "Storm season", on = false,
   about = "When the weather turns bad: a warning, windows to secure, call-outs and damage afterwards."},
  {id = "hospital", name = "Hospital", on = false,
   about = "An ambulance takes you or somebody hurt along. Medics, doctors, and hospitals marked on the map."},
  {id = "city-services", name = "City services", on = false,
   about = "The public side of the city: a real ambulance with paramedics, a fire service, bus and rail between the stations, offices with opening hours, notices."},
  {area = "Driving"},
  {id = "cruise-control", name = "Cruise control", on = true,
   about = "Numpad 9 holds the speed you drive at, numpad + and - change it; brake and it is off. Also a speed limiter."},
  {id = "car-care", name = "Car care", on = false,
   about = "A car uses fuel, gets dirty, and its engine and tyres wear out. Fuel stations, a can, a car wash, a roadside service, indicators."},
  {id = "route-arrows", name = "Route arrows", on = false,
   about = "The GPS route as arrows on the road ahead."},
  {id = "street-race", name = "Street race", on = false,
   about = "Races on tracks the mod makes for you or you record: up to five rivals, a time limit, small tasks, prize money."},
  {id = "car-trade", name = "Car trade", on = false,
   about = "Look at used cars, find their hidden faults, put them right and sell them at a profit."},
  {id = "dashboard", name = "Speedometer and trip computer", on = true,
   about = "Speed on screen while you drive, and a trip computer: distance, time, average and top speed."},
  {area = "On the screen"},
  {id = "status", name = "Status display", on = true,
   about = "Health, stamina, focus and your needs in one widget, with marks for what is bad or good."},
  {id = "effects", name = "Status effects", on = true,
   about = "What your state does to you: well fed, rested and hydrated help, hunger, thirst and tiredness cost you."},
  {id = "weather", name = "Weather display", on = true,
   about = "The weather now and the time of day on screen."},
  {id = "wanted", name = "Wanted display", on = true,
   about = "The police stars, the way to the next one, and whether the police are after you or only looking."},
  {id = "weapon", name = "Weapon display and crosshair", on = true,
   about = "The gun in your hand with calibre and rounds, and a crosshair while the game's own is hidden with its HUD."},
  {id = "enemy-bars", name = "Enemy health bars", on = true,
   about = "A thin red bar over the head of people you fight. It empties with the health they lose."},
  {id = "threat-arrows", name = "Threat arrows", on = true,
   about = "Small red arrows point to people fighting you out of sight."},
  {id = "gamehud", name = "Game HUD automatic", on = true,
   about = "Hides the game's own HUD while the Status display is on, and its minimap with it: the game never draws that alone."},
  {id = "map-markers", name = "Map markers", on = false,
   about = "Symbols over hospitals, police, fuel stations and other places near you, your own places on the map, your parked car, and an arrow that leads you there."},
  {area = "For testers"},
  {id = "probe", name = "Game probe", on = false,
   about = "Reads the game's values into the log and has a row for each open question: a driving test, and tries on your car and character."},
}
do                                       -- the headings become a field of the parts below them
  local list, area = {}, nil
  for _, p in ipairs(PARTS) do
    if p.id then p.area = area; list[#list + 1] = p else area = p.area end
  end
  PARTS = list
end

local real = vh
-- A part reads its own folder. What it writes lies in the folder of the bundle, because vh.write_file writes there and nowhere deeper,
-- so a list (.txt) that is not among the part's own files is looked for there as well.
local function partFile(part, name) return real.read_file and real.read_file("parts/" .. part.id .. "/" .. name) end
for i = #PARTS, 1, -1 do                 -- only the parts whose folder is there
  if real.read_file and not partFile(PARTS[i], "main.lua") then
    real.log("better life: parts/" .. PARTS[i].id .. " is not there, the part is left out")
    table.remove(PARTS, i)
  end
end
local main = real.page("Better Life")
local frames = {}            -- part id -> list of frame functions
local running = {}           -- part id -> its run {alive, timers, events, hotkeys, stops, meters, marks}
local pages = {}             -- part id -> list of {page = real page, title = text}; kept over a restart
local levels = {}            -- meter id -> its value now (0 to 1), for the other parts (vh.better.level)
local rebuild, looks, setLook

local function log(text) real.log("better life: " .. text) end

local checkPage                                  -- check.lua: does the game answer what the parts ask it
do
  local text = real.read_file and real.read_file("check.lua")
  local chunk, err = load(text or "return nil", "=check", "t", setmetatable({vh = real}, {__index = _G}))
  local ok, page = pcall(chunk or function() error(err, 0) end)
  if ok then checkPage = page else log("check.lua: " .. tostring(page)) end
end

-- What each part costs: milliseconds and natives, summed over a minute. A function that waited (vh.wait) is left out: the
-- waiting would count.
local clock = real.has("clock") and real.clock or nil
local cost, ticksSeen, nextCost = {}, 0, 60000 + real.ticks()
local waited = setmetatable({}, {__mode = "k"})   -- the coroutines that called vh.wait
local stop, lookOut                               -- below
-- An error stays with its part. One can happen (somebody left the world between two calls); three within a minute stop the part.
-- After a wait one is enough: the function broke off half way (the screen dark, you frozen, a flag set), and only the part's
-- own on_stop puts that back.
local function trouble(run, err, halfWay)
  local now = real.ticks()
  local list = run.errors
  list[#list + 1] = now
  while list[1] and now - list[1] > 60000 do table.remove(list, 1) end
  run.failed = (run.failed or 0) + 1
  if run.failed <= 10 then log(run.part.id .. ": error " .. run.failed .. ": " .. tostring(err)) end
  if halfWay and run.dark then real.dim(0, 300); run.dark = false end
  local endless = tostring(err):find("too much work in one go", 1, true) ~= nil       -- the game stood still for it: not a second time
  if #list < 3 and not halfWay and not endless or not run.alive then return end
  stop(run.part, endless and "an endless loop" or halfWay and "an error half way through something" or "three errors within a minute")
  real.notify("Better Life: " .. run.part.name .. " stopped after errors, the other parts go on. Details in the log")
  rebuild()
end
local function done(run, t, n, ok, ...)
  local rested = waited[coroutine.running()]
  if clock and not rested then
    local t2, n2 = clock()
    local c = cost[run.part.id]
    if not c then c = {ms = 0, tick = 0, max = 0, natives = 0}; cost[run.part.id] = c end
    c.ms, c.tick, c.natives = c.ms + t2 - t, c.tick + t2 - t, c.natives + n2 - n
  end
  if ok then return ... end
  trouble(run, (...), rested)
end
local function call(run, fn, ...)
  if not clock then return done(run, 0, 0, pcall(fn, ...)) end
  local t, n = clock()
  return done(run, t, n, pcall(fn, ...))
end
real.on_frame(function()
  ticksSeen = ticksSeen + 1
  for _, c in pairs(cost) do if c.tick > c.max then c.max = c.tick end; c.tick = 0 end
  if real.ticks() >= nextCost then
    nextCost = real.ticks() + 60000
    local list = {}
    for id, c in pairs(cost) do list[#list + 1] = {id = id, c = c} end
    table.sort(list, function(a, b) return a.c.ms > b.c.ms end)
    local out = {}
    for i = 1, math.min(#list, 12) do
      local c = list[i].c
      out[i] = string.format("%s %.3f/%.1f/%.0f", list[i].id, c.ms / ticksSeen, c.max, c.natives / ticksSeen)
    end
    if #out > 0 then log("cost of the parts (ms per tick / longest tick / natives per tick): " .. table.concat(out, ", ")) end
    cost, ticksSeen = {}, 0
  end
  for id, list in pairs(frames) do
    local run = running[id]
    for i = 1, #list do
      if not run or not run.alive then break end
      call(run, list[i])
    end
  end
end)

-- A function the part hands over: it does nothing once that run of the part is over, and its errors stay with the part.
local function guard(run, fn)
  if type(fn) ~= "function" then return fn end
  return function(...)
    if run.alive then return call(run, fn, ...) end
  end
end
local function guardAll(run, ...)
  local t = table.pack(...)
  for i = 1, t.n do t[i] = guard(run, t[i]) end
  return table.unpack(t, 1, t.n)
end

local function pageProxy(part, run, slot)
  local proxy, rp = {}, slot.page
  if rp.key then proxy.key = function(_, id, label, key, fn)      -- noted, to tell when two parts share a key
    run.keys[id] = {label = label, default = key}
    return rp:key(id, label, key, guard(run, fn))
  end end
  slot.proxy = proxy
  setmetatable(proxy, {__index = function(_, name)
    local f = rp[name]
    if type(f) ~= "function" then return f end
    return function(self, ...)
      local t = table.pack(...)
      for i = 1, t.n do
        local v = t[i]
        if type(v) == "function" then t[i] = guard(run, v)
        elseif type(v) == "table" then   -- page:link(label, otherPage): the other page's real object
          for _, s in ipairs(pages[part.id]) do if s.proxy == v then t[i] = s.page end end
        end
      end
      return f(rp, table.unpack(t, 1, t.n))
    end
  end})
  -- page:settings keeps values as cfg.<id> in the store: the ids get the part's name in front.
  if rp.settings then proxy.settings = function(_, list, changed)
    local pre, mine = part.id .. ".", {}
    for i, e in ipairs(list) do
      local c = {}
      for k, v in pairs(e) do c[k] = v end
      c.id = pre .. e.id
      mine[i] = c
    end
    local values = rp:settings(mine, changed and guard(run, function(id, value) return changed(id:sub(#pre + 1), value) end) or nil)
    return setmetatable({}, {__index = function(_, k) return values[pre .. k] end,
                             __newindex = function(_, k, v) values[pre .. k] = v end,
                             __pairs = function()        -- the part sees its own settings only, as a single mod does
                               local t = {}
                               for _, e in ipairs(list) do if e.id ~= nil then t[e.id] = values[pre .. e.id] end end
                               return next, t, nil
                             end})
  end end
  function proxy.title(_, text) slot.title = text; return rp:title(text) end
  return proxy
end

-- vh.on_talk is one function for each mod: the parts that have one are asked in their order, the first that takes the person has them.
local function talkers()
  local any = false
  for _, part in ipairs(PARTS) do any = any or running[part.id] ~= nil and running[part.id].talker ~= nil end
  real.on_talk(any and function(ped)
    for _, part in ipairs(PARTS) do
      local run = running[part.id]
      if run and run.talker and run.talker(ped) then return true end
    end
  end or nil)
end

local switchPart                                 -- further down, once the parts can start
local function vhFor(part, run)
  local pre = part.id .. "."
  -- page:key keeps its choice as key.<id> in the mod's store, without the part's name: a part that asks for it gets that one.
  local function at(key) return key:sub(1, 4) == "key." and key or pre .. key end
  local store = {
    get = function(key, default) return real.store.get(at(key), default) end,
    set = function(key, value) return real.store.set(at(key), value) end,
    delete = function(key) return real.store.delete(at(key)) end,
    keys = function()
      local out = {}
      for _, k in ipairs(real.store.keys and real.store.keys() or {}) do
        if k:sub(1, #pre) == pre then out[#out + 1] = k:sub(#pre + 1) end
      end
      return out
    end,
  }
  store.clear = function() for _, k in ipairs(store.keys()) do store.delete(k) end end
  local used = 0  -- pages asked for in this run
  local own = {
    store = store,
    read_file = function(name)
      local text, why = partFile(part, name)
      if text or why or not tostring(name):find("^[%w_%-]+%.txt$") or name == "guide.txt" then return text, why end
      return real.read_file and real.read_file(name)
    end,
    every = function(ms, fn) local id = real.every(ms, guard(run, fn)); run.timers[#run.timers + 1] = id; return id end,
    after = function(ms, fn) local id = real.after(ms, guard(run, fn)); run.timers[#run.timers + 1] = id; return id end,
    wait = function(ms)
      local r = real.wait(ms)
      local co, main = coroutine.running()
      if not main then waited[co] = true end
      return r
    end,
    dim = function(amount, ...) run.dark = (tonumber(amount) or 0) > 0; return real.dim(amount, ...) end,
    cancel_all = function()
      local n = 0
      for _, id in ipairs(run.timers) do if real.cancel(id) then n = n + 1 end end
      run.timers = {}
      return n
    end,
    on = function(name, fn) local id = real.on(name, guard(run, fn)); run.events[#run.events + 1] = id; return id end,
    hotkey = function(key, fn)
      run.hotkeys[key] = fn ~= nil or nil
      return real.hotkey(key, guard(run, fn))
    end,
    on_frame = function(fn) local list = frames[part.id] or {}; frames[part.id] = list; list[#list + 1] = fn end,
    on_stop = function(fn) run.stops[#run.stops + 1] = fn end,
    on_talk = real.on_talk and function(fn) run.talker = guard(run, fn); talkers() end or nil,      -- a right click on somebody
    -- The panels: a question or a prompt is closed when the part stops, a line at the top carries the part's name.
    task_line = function(id, line) return real.task_line(pre .. id, line) end,
    note_close = function(id) if id then run.panels[id] = nil; return real.note_close(id) end end,
    -- Apps on the phone: the page's functions stay with the part, its apps go when it stops.
    phone_app = real.phone_app and function(spec)
      local mine = {}
      for k, v in pairs(spec) do mine[k] = v end
      mine.id = pre .. spec.id
      mine.view = guard(run, function(path)
        local p = spec.view(path)
        if type(p) ~= "table" then return nil end
        local out = {title = p.title or spec.name}
        for i, it in ipairs(p) do
          if type(it) == "table" and it.on then
            local c = {}
            for k, v in pairs(it) do c[k] = v end
            c.on = guard(run, it.on)
            it = c
          end
          out[i] = it
        end
        return out
      end)
      run.phone[mine.id] = true
      return real.phone_app(mine)
    end or nil,
    phone_remove = function(id) run.phone[pre .. id] = nil; if real.phone_remove then real.phone_remove(pre .. id) end end,
    phone_badge = function(id, n) if real.phone_badge then real.phone_badge(pre .. id, n) end end,
    phone_open = function(id, path)                -- "economy.bank": the app of another part
      return real.phone_open ~= nil and real.phone_open(id:find(".", 1, true) and id or pre .. id, path)
    end,
    meter = function(id, ...)
      local label, value = ...
      levels[id] = label ~= nil and tonumber(value) or nil
      run.meters[id] = select("#", ...) > 0 or nil
      if not real.meter then return end
      return real.meter(id, ...)
    end,
    marker_add = function(...) local id = real.marker_add(...); if id then run.marks[id] = true end; return id end,
    marker_add_for = function(...) local id = real.marker_add_for(...); if id then run.marks[id] = true end; return id end,
    marker_remove = function(id) if id then run.marks[id] = nil end; return real.marker_remove(id) end,
    -- What the parts know of each other: a bar another part set (food, drink, rest), and whether a part runs.
    better = {
      level = function(id) return levels[id] end,
      running = function(id) return running[id] ~= nil end,
      switch = function(id, on) switchPart(id, on) end,   -- the game probe's guided round
    },
    page = function(title)
      used = used + 1
      local list = pages[part.id]
      local slot = list[used]
      if slot then slot.page:clear(); slot.page:title(title); slot.title = title
      else slot = {page = real.page(title), title = title}; list[used] = slot end
      return pageProxy(part, run, slot)
    end,
    ask_text = function(title, start, fn) return real.ask_text(title, start, guard(run, fn)) end,
    has = function(path)
      if path == "meter" or path == "on_stop" or path == "on_frame" then return path ~= "meter" or real.meter ~= nil end
      if path == "better" or path == "better.level" or path == "better.running" or path == "better.switch" then return true end
      return real.has(path)
    end,
  }
  for name, answer in pairs({talk = "on_answer", call = "on_answer", decide = "on_answer", prompt = "on_use"}) do
    own[name] = real[name] and function(spec)
      local mine, id = {}, nil
      for k, v in pairs(spec) do mine[k] = v end
      local fn = spec[answer]
      mine[answer] = guard(run, function(...)
        if answer == "on_answer" and id then run.panels[id] = nil end
        if fn then return fn(...) end
      end)
      id = real[name](mine)
      if id then run.panels[id] = true end
      return id
    end or nil
  end
  return setmetatable(own, {__index = real})
end

stop = function(part, why)
  local run = running[part.id]
  if not run then return end
  for _, fn in ipairs(run.stops) do
    local ok, err = pcall(fn)
    if not ok then log(part.id .. ": stop function failed: " .. tostring(err)) end
  end
  run.alive = false
  for _, id in ipairs(run.timers) do real.cancel(id) end
  for _, id in ipairs(run.events) do real.off(id) end
  for id in pairs(run.panels) do pcall(real.note_close, id) end
  for id in pairs(run.phone) do pcall(real.phone_remove, id) end
  for key in pairs(run.hotkeys) do pcall(real.hotkey, key, nil) end
  for id in pairs(run.meters) do if real.meter then pcall(real.meter, id) end; levels[id] = nil end
  for id in pairs(run.marks) do pcall(real.marker_remove, id) end
  frames[part.id] = nil
  for _, slot in ipairs(pages[part.id]) do
    slot.page:clear()
    slot.page:info(part.name .. " is switched off (Better Life).")
  end
  running[part.id] = nil
  if run.talker then talkers() end
  lookOut()
  log(part.id .. " off" .. (why and (" (" .. why .. ")") or ""))
end

-- A part can also stand in mods\scripts as a single mod (taken out by you, or an old folder from before 2026-12-21). That mod
-- must not run beside the part here (needs would drain twice): the single mod wins.
local function singleOn(part)
  if not real.has("row_state") then return false end
  local function on(name)
    local ok, state = real.row_state("Built-in", name)
    return ok and state == true and name
  end
  local found = on(part.name)
  for _, name in ipairs(part.replaces or {}) do found = found or on(name) end
  return found
end

local function start(part)
  if running[part.id] then return true end
  local single = singleOn(part)
  if single then
    log(part.id .. ": the single mod " .. single .. " is on, so this part stays off")
    return false, "the single mod " .. single .. " is on"
  end
  local text = partFile(part, "main.lua")
  if not text then
    log(part.id .. ": its main.lua is not there")
    return false, "its file is missing"
  end
  local run = {part = part, alive = true, timers = {}, events = {}, hotkeys = {}, stops = {}, meters = {}, panels = {}, phone = {}, marks = {}, keys = {}, errors = {}}
  pages[part.id] = pages[part.id] or {}
  local env = setmetatable({vh = vhFor(part, run)}, {__index = _G})
  local chunk, err = load(text, "=" .. part.id, "t", env)
  local ok = chunk ~= nil
  if ok then
    running[part.id] = run
    ok, err = pcall(chunk)
  end
  if not ok then
    log(part.id .. " did not start: " .. tostring(err))
    running[part.id] = run
    stop(part, "error at start")
    return false, tostring(err)
  end
  log(part.id .. " on")
  lookOut()
  return true
end

-- The single mod can also go on later, and after a restart it loads after this one: looked at when a mod is loaded, and one part
-- a second besides (each part on its own timer asked for 30 rows of the menu in the same tick).
local function yield(part)
  local single = running[part.id] and singleOn(part)
  if not single then return end
  stop(part, "the single mod " .. single .. " is on")
  real.store.set("on." .. part.id, false)
  real.notify("Better Life: " .. part.name .. " is off, the single mod " .. single .. " is on")
  rebuild()
end
local lookTimer, turn = nil, 0
function lookOut()                       -- one timer for all, only while a part runs
  if not real.has("row_state") then return end
  if next(running) == nil then
    if lookTimer then real.cancel(lookTimer); lookTimer = nil end
  elseif not lookTimer then
    lookTimer = real.every(1000, function()
      for _ = 1, #PARTS do
        turn = turn % #PARTS + 1
        if running[PARTS[turn].id] then return yield(PARTS[turn]) end
      end
    end)
  end
end
if real.has("row_state") then
  local asked = false                    -- at the start of the game every mod reports: one look for all of them
  real.on("mod_loaded", function()
    if asked then return end
    asked = true
    real.after(500, function() asked = false; for _, part in ipairs(PARTS) do yield(part) end end)
  end)
end

-- The menu's widgets (speedometer, weather, status, navigation, meters): one place to move and size them all.
local shown = nil  -- the look the panel shows, to follow changes made in the arrange screen
function looks()
  if not (real.has("widget_look") and real.has("row")) then return nil end
  shown = real.widget_look("all")
  return shown
end
function setLook(key, value) shown = real.widget_look("all", {[key] = value}) or shown end
local nextLook = 0
real.on_frame(function()
  local now = real.ticks()
  if not shown or now < nextLook then return end
  nextLook = now + 500
  local v = real.widget_look("all")
  if v and (v.size ~= shown.size or v.opacity ~= shown.opacity or v.design ~= shown.design) then rebuild() end
end)

-- Two running parts on the same key would both answer it.
local function clashes()
  if not real.key_code then return "" end
  local by, out = {}, {}
  for _, part in ipairs(PARTS) do
    local run, ids = running[part.id], {}
    for id in pairs(run and run.keys or {}) do ids[#ids + 1] = id end
    table.sort(ids)
    for _, id in ipairs(ids) do
      local k = run.keys[id]
      local code = real.store.get("key." .. id)
      if math.type(code) ~= "integer" then code = k.default and real.key_code(k.default) or 0 end
      if code and code ~= 0 then
        local name = part.name .. ": " .. k.label
        if by[code] then out[#out + 1] = by[code] .. " and " .. name else by[code] = name end
      end
    end
  end
  return table.concat(out, "; ")
end
local clashShown, nextClash = "", 0
real.on_frame(function()
  if real.ticks() < nextClash then return end
  nextClash = real.ticks() + 2000
  local now = clashes()
  if now == clashShown then return end
  if now ~= "" then
    log("same key: " .. now)
    real.notify("Better Life: the same key for " .. now)
  end
  rebuild()
end)

-- Quick start: a whole style of play at once. Each part belongs to the first style it is in; hardcore, firefights, races and
-- the route arrows are a matter of taste and stay as they are.
local STYLES = {
  {name = "Only the displays", about = "Everything on the screen, nothing that changes the game.",
   parts = {"dashboard", "status", "weather", "wanted", "weapon", "enemy-bars", "threat-arrows", "gamehud", "cruise-control", "phone"}},
  {name = "Everyday life", about = "The displays, hunger and sleep with their effects, homes, friends, map markers, livelier traffic and streets.",
   parts = {"needs", "effects", "home", "map-markers", "city-traffic", "street-life", "people-talk", "friends", "city-rhythm"}},
  {name = "Full role play", about = "All of that with wounds you feel, bills, businesses, a car that needs care, traffic rules and a police that does its work.",
   parts = {"injuries", "economy", "business", "police-supremacy", "body-feel", "traffic-law", "car-care", "rides", "city-services"}},
}
local function useStyle(style)
  local failed = {}
  for i, s in ipairs(STYLES) do
    for _, id in ipairs(s.parts) do
      for _, part in ipairs(PARTS) do
        if part.id == id then
          local want = i <= style
          local ok = true
          if want then ok = start(part) else stop(part, "quick start") end
          real.store.set("on." .. id, want and ok or false)
          if not ok then failed[#failed + 1] = part.name end
        end
      end
    end
  end
  real.notify("Better Life: " .. STYLES[style].name .. (#failed > 0 and (". Not started: " .. table.concat(failed, ", ")) or ""))
  rebuild()
end

-- A part on or off for another part, a moment later: the page is built anew, which must not happen under the caller's feet.
function switchPart(id, on, why)
  real.after(100, function()
    for _, part in ipairs(PARTS) do
      if part.id == id and (running[id] ~= nil) ~= on then
        local ok = true
        if on then ok = start(part) else stop(part, why or "the guided round is over") end
        real.store.set("on." .. id, on and ok or false)
        rebuild()
      end
    end
  end)
end

-- The menu took over a set of displays (its setup, "interface"): those of its parts that are ours go on or off with it.
local OURS = {arrows = "route-arrows", markers = "map-markers", threats = "threat-arrows", bars = "enemy-bars", gamehud = "gamehud"}
real.on("interface", function(_, v)
  if type(v) ~= "table" then return end
  for key, id in pairs(OURS) do if type(v[key]) == "boolean" then switchPart(id, v[key], "the set of displays is without it") end end
  if v.gamehud == true then real.after(600, function() real.emit("gamehud_away", {}) end) end
end)

local function allOff()                           -- one row that ends it all, displays too
  for _, part in ipairs(PARTS) do
    stop(part, "everything off")
    real.store.set("on." .. part.id, false)
  end
  real.notify("Better Life: every part is off. Their settings and what you own are kept")
  rebuild()
end

-- How you are: the answers of the running parts to "day_ask" {peek = true}. Asked only while the page is looked at.
local OVERVIEW = {{"Body", "needs"}, {"Wounds", "injuries"}, {"Money", "economy"}, {"Business", "business"}, {"Street", "street-life"}, {"Friends", "friends"}, {"Homes", "home"}}
local lines, askedAt = {}, -99999
real.on("day_line", function(_, v) if type(v) == "table" and type(v.from) == "string" then lines[v.from] = tostring(v.text):sub(1, 80) end end)
local function overview()
  local any = false
  for _, o in ipairs(OVERVIEW) do
    if not running[o[2]] then lines[o[1]] = nil      -- what it said before it went off is no answer any more
    else
      if not any and main.section then main:section("Your life now") end
      any = true
      main:status(o[1], function()
        local now = real.ticks()
        if now - askedAt > 3000 then askedAt = now; real.emit("day_ask", {peek = true}) end
        return running[o[2]] and lines[o[1]] or "nothing yet"
      end)
    end
  end
end

-- One choice for the guides of all parts: a row for each made the panel half as long again.
local guidePick = 1
local function guides()
  local list, names = {}, {}
  for _, part in ipairs(PARTS) do
    if part.guide and running[part.id] then list[#list + 1] = part; names[#names + 1] = part.name end
  end
  if #list == 0 then return end
  guidePick = math.min(guidePick, #list)
  main:choice("Guide for", names, guidePick, function(i) guidePick = i end)
  main:action("Start the guide", function() local part = list[guidePick]; if part then real.guide(part.guide, part.name) end end)
  if main.help then main:help("Explains a running part step by step on a card in the game.") end
end

rebuild = function()
  main:clear()
  overview()
  local look = looks()
  if look then
    if main.section then main:section("Move and size the widgets") end
    main:action("Move widgets with the mouse", function()
      local ok, why = real.row("View", "Arrange widgets on the screen")
      if not ok then real.notify("Better Life: " .. tostring(why)) end
    end)
    if main.help then main:help("The menu steps aside and every widget gets a frame: drag it where you want it. Click a widget for its own size, opacity and design. ENTER keeps everything, ESC puts it back.") end
    main:slider("Size of all widgets", 60, 160, 10, look.size, function(v) setLook("size", v) end, "%")
    if main.help then main:help("All widgets at once. For a single one: Move widgets with the mouse, then click it.") end
    main:slider("Opacity of all widgets", 20, 100, 5, look.opacity, function(v) setLook("opacity", v) end, "%")
    if main.help then main:help("100 % is solid, 20 % nearly see-through. Text stays readable longer than its card.") end
    main:choice("Design of all widgets", {"VINCØ", "Game dark", "Game light", "No background", "Glass", "Pulse"}, look.design, function(i) setLook("design", i) end)
  end
  if main.section then main:section("Quick start") end
  for i, s in ipairs(STYLES) do
    main:action(s.name, function() useStyle(i) end)
    if main.help then main:help(s.about .. " Switches the parts below on and off for you; their settings stay. Hardcore, Firefights, Street race and Route arrows are left as they are.") end
  end
  main:action("Everything off", allOff)
  if main.help then main:help("Switches every part off at once. Settings, homes, businesses and friends are kept for next time.") end
  guides()
  if checkPage then
    main:link("Check the game", checkPage)
    if main.help then main:help("Shows whether this game answers what the parts ask it, and can write two minutes of it to the log. Use it when a part does nothing.") end
  end
  clashShown = clashes()
  if clashShown ~= "" then main:info("The same key twice: " .. clashShown .. ". Change one on the part's settings page.") end
  main:info("Each part has its own switch. A part that is off does nothing.")
  local area
  for _, part in ipairs(PARTS) do
    if part.area ~= area and main.section then main:section(part.area) end
    area = part.area
    main:toggle(part.name, running[part.id] ~= nil, function(on)
      real.store.set("on." .. part.id, on)
      if on then
        local ok, why = start(part)
        if not ok then
          real.store.set("on." .. part.id, false)
          real.notify("Better Life: " .. part.name .. " did not start (" .. why .. ")")
        end
      else stop(part) end
      rebuild()
    end)
    if main.help then main:help(part.about) end
    if running[part.id] then
      for _, slot in ipairs(pages[part.id]) do main:link("Settings: " .. (slot.title or part.name), slot.page) end
    end
  end
end

-- A part's own guide.txt, a step a line.
if real.has("guide") and real.has("read_file") then
  for _, part in ipairs(PARTS) do
    local text = partFile(part, "guide.txt")
    if text then
      part.guide = {}
      for line in text:gmatch("[^\r\n]+") do
        if line:sub(1, 1) ~= "#" and line:sub(1, 6) ~= "title:" then part.guide[#part.guide + 1] = line end
      end
    end
  end
end

for _, part in ipairs(PARTS) do
  local on = real.store.get("on." .. part.id)
  if on == nil then on = part.on end
  if on then start(part) end
end
rebuild()

if real.on_stop then
  real.on_stop(function()
    for _, part in ipairs(PARTS) do stop(part, "Better Life off") end
  end)
end
