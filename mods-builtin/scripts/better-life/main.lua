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
  {id = "first-week", name = "First week", on = false,
   about = "New here? One part a day with a small task, and every morning you decide whether it stays. In testing."},
  {id = "two-lives", name = "Two lives", on = false,
   about = "Jason and Lucia each have a day, a name and a purse of their own, and can ask each other for favours. In testing."},
  {id = "needs", name = "Needs", on = false,
   about = "Hunger, thirst and sleep: eat, drink and rest, or it shows."},
  {id = "injuries", name = "Injuries", on = false,
   about = "Wounds where you were hit: bleeding, limping, broken bones. Bandages, clinics and a bill."},
  {id = "bleeding-out", name = "Bleeding out", on = true,
   about = "You do not die at once: you lie on the ground, and somebody can still call an ambulance."},
  {id = "inventory", name = "Inventory", on = false,
   about = "Everything you carry in one window: guns, food, tools and loot in pockets and a backpack you arrange yourself, with your keys and papers."},
  {id = "home", name = "Home and sleep", on = false, replaces = {"Buy a home", "Sleep"},
   about = "Buy and furnish homes, keep cash in a safe, collect rent, and sleep: at home, in the car or in the street."},
  {id = "neighbours", name = "Neighbours", on = false,
   about = "Four to six people around each home of yours. They remember what you did, and speak for you or against you."},
  {id = "economy", name = "Economy & money balancer", on = false,
   about = "Taxes, living costs, bills, investments, a car that needs papers. Money gets a meaning."},
  {id = "planner", name = "Planner", on = false,
   about = "A calendar for all parts, three ideas for today, long goals and a diary that writes itself."},
  {id = "work", name = "Work", on = false,
   about = "One job board for every job: offers, ranks that open new things, your reliability, small jobs for a start."},
  {id = "licence", name = "Licence and wallet", on = false,
   about = "Driving school, theory and a test drive. An app with your ID card, your licence and your other papers."},
  {id = "gun-law", name = "Gun permits", on = false,
   about = "Guns need a permit: classes, a course, a list of your guns, and a ban for whoever does harm. No gun is ever taken away."},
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
  {id = "casino", name = "Casino night", on = false,
   about = "A casino hall of our own: blackjack, roulette, slot machines, poker and small games, with the game's money, true odds and a limit that holds."},
  {id = "channel", name = "Your channel", on = false,
   about = "You become known for what you really did. Followers, silly sponsors, waves of anger. All made up, nothing goes online."},
  {id = "passport", name = "Stamp book", on = false,
   about = "Stamps for the sights, eight round trips, and tours you lead with guests who all want something."},
  {id = "outdoors", name = "Outdoors", on = false,
   about = "Pitch a tent, cook, sit by the fire, watch animals, and move on in the morning."},
  {id = "camper", name = "Camper van", on = false,
   about = "A motorhome or a van of yours is a small home: sleep, cook, a box for your things, at a camp site or wild."},
  {id = "market", name = "Market apps", on = false,
   about = "Buy new and used cars, bid at auctions, trade a made-up coin and have groceries delivered, all on the phone."},
  {id = "shops", name = "Shops and counters", on = false,
   about = "Shops, fuel pumps, cash machines, bank and hotel desks as pages of our own, with people behind the counter who remember you."},
  {id = "hardcore", name = "Hardcore", on = false,
   about = "A harder game: what it changes is on its own page."},
  {id = "body-feel", name = "Body feedback", on = false,
   about = "Your state shows: sweat, wet clothes, a heartbeat at the screen's edges. A swaying view and an unsteady aim are in testing."},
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
  {id = "crime-scene", name = "Crime scene", on = false,
   about = "Where something bad happened the police close the road: barriers, forensics, floodlights at night, people who look on, the press."},
  {id = "prison", name = "Prison", on = false,
   about = "After an arrest, if you say yes: a short sentence in Hamlet, with things to do that shorten it, and bail."},
  {id = "court", name = "Record and court", on = false,
   about = "What you did gets a date, a lawyer and a verdict. You can prepare for it until the last moment."},
  {id = "court-office", name = "Court office", on = false,
   about = "Small claims: a wage, a deposit, a dent or a bad repair. You collect proof, and a judge decides."},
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
  {id = "car-trade", name = "Car trade", on = false,
   about = "Look at used cars, find their hidden faults, put them right and sell them at a profit."},
  {id = "car-dealer", name = "Car dealers", on = false,
   about = "Somebody in front of ten car dealers: advice, a test drive, bargaining, your old car in exchange, instalments, a warranty. Needs Market apps."},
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
-- What is not finished (state.txt; a manifest.ini can say "status = experimental" itself): said in the help of the part's switch, and
-- once more when an experimental part is switched on.
do
  local by = {}
  for line in (real.read_file and real.read_file("state.txt") or ""):gmatch("[^\r\n]+") do
    local id, state, missing = line:match("^([%w%-]+)|(%a+)|(.+)$")
    if id then by[id] = {state = state, missing = missing} end
  end
  for _, p in ipairs(PARTS) do
    local s = by[p.id] or {}
    local own = (real.read_file and partFile(p, "manifest.ini") or ""):match("status%s*=%s*(%a+)")
    p.experimental, p.missing = own == "experimental" or s.state == "experimental", s.missing
  end
end
local function tr(text) return real.translate and real.translate(text) or text end
local function told(part)                        -- the help of its switch
  if not part.experimental and not part.missing then return part.about end
  return tr(part.about) .. (part.experimental and " " .. tr("EXPERIMENTAL.") or "") .. (part.missing and " " .. tr("Still missing:") .. " " .. tr(part.missing) or "")
end
local main = real.page("Better Life")
local frames = {}            -- part id -> list of frame functions
local running = {}           -- part id -> its run {alive, timers, events, hotkeys, stops, meters, marks}
local pages = {}             -- part id -> list of {page = real page, title = text}; kept over a restart
local levels = {}            -- meter id -> its value now (0 to 1), for the other parts (vh.better.level)
local rebuild, looks, setLook
local keyName, rowKey          -- below, with the keys

local function log(text) real.log("better life: " .. text) end

-- What the frame knows about its parts and showed nowhere but in the log (in testing): how many timers and listeners they hold, which one
-- cost the most in the last minute, and which were stopped after errors. check.lua shows it.
-- Plain values only, counted anew every two seconds, and no function of the frame: a test finds a part's variables by going through
-- what the menu holds of the bundle (T.need), and through a function of the frame in check.lua it would meet the parts in another order.
local halted = {}                                 -- names of the parts stopped after errors
local frame = {timers = 0, listeners = 0, halted = halted, costly = nil}      -- costly: {name, ms, natives} of the last minute
local checkPage                                  -- check.lua: does the game answer what the parts ask it
do
  local text = real.read_file and real.read_file("check.lua")
  local chunk, err = load(text or "return nil", "=check", "t", setmetatable({vh = real, frame = frame}, {__index = _G}))
  local ok, page = pcall(chunk or function() error(err, 0) end)
  if ok then checkPage = page else log("check.lua: " .. tostring(page)) end
end

-- What each part costs: milliseconds and natives, summed over a minute. A function that waited (vh.wait) is left out: the
-- waiting would count. So is one that went on in a later tick, however it waited: a test puts a vh.wait of its own in a part's place, and
-- on 2026-12-27 the log had city-services with a "longest tick" of 5045 ms while the game never stood longer than 157. The third value of
-- vh.clock is what the game made the menu wait inside of calls (a vehicle being made): no work of the part.
local clock = real.has("clock") and real.clock or nil
local cost, ticksSeen, nextCost = {}, 0, 60000 + real.ticks()
local waited = setmetatable({}, {__mode = "k"})   -- the coroutines that called vh.wait
local stop, lookOut                               -- below
-- A function of a part that waited (vh.wait) and wakes up after its part went off ends there, with this as its error: nothing
-- of it may run on (it would darken the screen or put a mark on the map that nobody takes away any more).
local GONE = {}
-- A part that was stopped by its errors starts anew after a minute, twice in a session at most: most of them come from one moment (somebody was
-- gone, a place not loaded), and until 2026-12-30 the police or the hospital was then missing until the next start of the game.
local again = {}                                  -- id -> {at, n}
local overran = false                             -- a part ran into the menu's limit of work in this call (an endless loop)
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
  local endless = tostring(err):find("too much work in one go", 1, true) ~= nil       -- the game stood still for it: not a second time
  overran = overran or endless
  if #list < 3 and not halfWay and not endless or not run.alive then return end
  stop(run.part, endless and "an endless loop" or halfWay and "an error half way through something" or "three errors within a minute", "error")
  halted[#halted + 1] = run.part.name
  if not endless then again[run.part.id] = {at = now + 60000, n = (again[run.part.id] or {n = 0}).n + 1} end
  real.notify("Better Life: " .. run.part.name .. " stopped after errors, the other parts go on. Details in the log")
  rebuild()
end
local function done(run, t, n, rest, tick, ok, ...)
  local rested = waited[coroutine.running()]
  if clock and not rested and tick == ticksSeen then
    local t2, n2, rest2 = clock()
    t = t + (rest2 or 0) - (rest or 0)
    local c = cost[run.part.id]
    if not c then c = {ms = 0, tick = 0, max = 0, natives = 0}; cost[run.part.id] = c end
    c.ms, c.tick, c.natives = c.ms + t2 - t, c.tick + t2 - t, c.natives + n2 - n
  end
  if ok then return ... end
  if (...) == GONE then return end
  trouble(run, (...), rested)
end
local function call(run, fn, ...)
  if not clock then return done(run, 0, 0, 0, ticksSeen, pcall(fn, ...)) end
  local t, n, rest = clock()
  return done(run, t, n, rest, ticksSeen, pcall(fn, ...))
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
    local top = list[1]
    if top then                                   -- a minute in which no part did anything leaves the last one standing
      local name = top.id
      for _, p in ipairs(PARTS) do if p.id == top.id then name = p.name end end
      frame.costly = {name = name, ms = top.c.ms / ticksSeen, natives = top.c.natives / ticksSeen}
    end
    cost, ticksSeen = {}, 0
  end
  -- In the order of the panel, the same in every session: what a part draws lies over what the parts before it drew (until
  -- 2026-12-26 the order was that of a hash table, another one after every start). After an endless loop the menu leaves this
  -- call a fiftieth of its work: the parts behind it wait for the next frame, they would be stopped as endless themselves.
  overran = false
  for _, part in ipairs(PARTS) do
    local list, run = frames[part.id], running[part.id]
    if list then
      for i = 1, #list do
        if not run or not run.alive or overran then break end
        call(run, list[i])
      end
      if overran then break end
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
    if type(fn) ~= "function" then return rp:key(id, label, key, fn) end      -- the menu says what is wrong with it
    local name, k = keyName(part, id), {label = label, default = key, fn = guard(run, fn)}
    run.keys[name] = k
    return rp:key(name, label, key, rowKey(run, name, k))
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

-- What a part can leave on you that lasts by itself, and how the frame gives it back when the part goes off without doing so: its
-- on_stop forgot or threw, the part failed, or a function of it waited when it went off (2026-12-26; until then you stayed frozen, in
-- its camera, unseen by the police). Only your own states, and only those with one way back: what a part gives every picture (a held
-- control, a light) ends with its frame function, a row of the menu is the part's own to put back (it knows how it stood), and the cap
-- on the wanted level is not here because only the part knows what it was before. `on`: which argument switches it on; `mine`: only
-- when the first argument is you; `keep`: the argument the way back needs.
local HELD = {
  ["ENTITY::FREEZE_ENTITY_POSITION"] = {key = "frozen", mine = true, on = 2, back = function(me) real.native("ENTITY::FREEZE_ENTITY_POSITION", me, false) end},
  ["ENTITY::SET_ENTITY_INVINCIBLE"] = {key = "invincible", mine = true, on = 2, back = function(me) real.native("ENTITY::SET_ENTITY_INVINCIBLE", me, false) end},
  ["ENTITY::SET_ENTITY_VISIBLE"] = {key = "unseen", mine = true, on = 2, off = true, back = function(me) real.native("ENTITY::SET_ENTITY_VISIBLE", me, true) end},
  ["PED::SET_ENABLE_HANDCUFFS"] = {key = "cuffed", mine = true, on = 2, back = function(me) real.native("PED::SET_ENABLE_HANDCUFFS", me, false, false) end},
  ["CAM::RENDER_SCRIPT_CAMS"] = {key = "camera", on = 1, back = function() real.native("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) end},
  ["PLAYER::SET_POLICE_IGNORE_PLAYER"] = {key = "police", on = 2, back = function(who) real.native("PLAYER::SET_POLICE_IGNORE_PLAYER", who, false) end},
  ["PLAYER::SET_EVERYONE_IGNORE_PLAYER"] = {key = "everyone", on = 2, back = function(who) real.native("PLAYER::SET_EVERYONE_IGNORE_PLAYER", who, false) end},
  -- The highest wanted level: lowered by a part it is put back to what it was before that part, if nobody set another one since
  -- (as Police Supremacy and Traffic stop do it themselves when they stop).
  ["PLAYER::SET_MAX_WANTED_LEVEL"] = {key = "stars", note = function(run, h, level)
    local was = run.held.stars and run.held.stars[2].was or real.native("PLAYER::GET_MAX_WANTED_LEVEL")
    run.held.stars = math.type(level) == "integer" and math.type(was) == "integer" and level < was and {h, {was = was, level = level}} or nil
  end, back = function(s) if real.native("PLAYER::GET_MAX_WANTED_LEVEL") == s.level then real.native("PLAYER::SET_MAX_WANTED_LEVEL", s.was) end end},
}
-- A mode with rules of its own (Outbreak) lends the game's clock for its nights and puts it back afterwards ("mode_on", every three seconds, with the
-- hour that was yours). Nobody may miss a hearing, a shift or a rent because of it: as long as it is lent, the parts read the time that was yours. Only those that
-- look at the light of the day read the clock of the sky.
local yours = {names = {["CLOCK::GET_CLOCK_HOURS"] = "h", ["CLOCK::GET_CLOCK_MINUTES"] = "m"}, sky = {effects = true, weather = true, ["body-feel"] = true, conversations = true}}
function yours.now() return tonumber(real.native("CLOCK::GET_CLOCK_HOURS")), tonumber(real.native("CLOCK::GET_CLOCK_MINUTES")) end
function yours.lent()                             -- true while the clock is not yours
  if not yours.at then return false end
  local past = real.ticks() - yours.at
  if yours.over then                              -- it goes back in the same moment, or a little later
    local h, m = yours.now()
    local off = h and m and ((h - yours.h) * 60 + m - yours.m) % 1440 or 0
    if off > 10 and off < 1430 and past < 10000 then return true end
  elseif past < 10000 then return true end        -- a mode that ended in the middle says no end
  yours.at, yours.over = nil, nil
  return false
end
real.on("mode_on", function(_, v)
  if type(v) ~= "table" then return end
  if v.on == true then
    if not yours.lent() then
      yours.h, yours.m = yours.now()
      if math.tointeger(v.hour) and math.tointeger(v.minute) then yours.h, yours.m = v.hour, v.minute end      -- the bundle was switched on in the middle
      if not (yours.h and yours.m) then return end
    end
    yours.at, yours.over = real.ticks(), nil
  elseif yours.at then yours.at, yours.over = real.ticks(), true end
end)
local function hold(run, h, ...)
  local first = ...
  if h.note then return h.note(run, h, ...) end
  if h.mine and first ~= real.native("PLAYER::PLAYER_PED_ID") then return end
  local was, is = run.held[h.key], select(h.on, ...)
  if h.off then is = is == false end              -- here false is what lasts
  run.held[h.key] = is == true and {h, first, was and was[3] or 0} or nil
end
-- The last net under every scene of a part. Each of them ends by itself (its own times are far shorter); should one forget you all the same, nobody
-- stands frozen, unseen or in handcuffs for good: after so many seconds without a pause the frame gives it back and writes who it was.
-- bleeding-out: you lie there until the ambulance has come and treated you.
local HOLD_MOST = {frozen = 150, unseen = 150, cuffed = 1500}
local HOLD_LONGER = {["bleeding-out"] = 600}
local function holdWatch(seconds)
  for id, run in pairs(running) do
    for key, held in pairs(run.held) do
      local most = HOLD_MOST[key]
      if most then
        held[3] = (held[3] or 0) + seconds
        if held[3] > math.max(most, HOLD_LONGER[id] or 0) then
          run.held[key] = nil
          local ok, err = pcall(held[1].back, held[2])
          log(string.format("%s: it kept you %s for %d s, given back%s", id, key, held[3], ok and "" or " (failed: " .. tostring(err) .. ")"))
        end
      end
    end
  end
end
-- The screen is one, and the menu knows only the bundle: while another part keeps it dark it stays dark. As the menu does, a dark
-- nobody renewed for 30 seconds counts as over.
local function darkElsewhere(run)
  for _, r in pairs(running) do if r ~= run and r.dark and real.ticks() - r.dark < 30000 then return true end end
  return false
end
local function giveBack(run)
  if run.dark then
    run.dark = nil
    if not darkElsewhere(run) then pcall(real.dim, 0, 300) end
  end
  for key, held in pairs(run.held) do
    local elsewhere = false
    for _, r in pairs(running) do if r ~= run and r.held[key] then elsewhere = true end end
    if not elsewhere then
      local ok, err = pcall(held[1].back, held[2])
      log(run.part.id .. ": it left you " .. key .. ", given back" .. (ok and "" or " (failed: " .. tostring(err) .. ")"))
    end
  end
  run.held = {}
end
-- ---------------------------------------------------------------------------------------------------- what the parts make
-- The menu keeps a list of the people, cars and things a mod made and still has: 1,024 (KEPT), and the bundle is one mod. When it is
-- full, what is gone leaves it first; when everything in it still stands, nothing new is made (nil, "full") until somebody deletes or
-- releases something. Nothing falls out of it any more (until 2026-12-26 the 257th pushed the oldest out, and nobody could remove that
-- one). vh.delete and vh.release take nothing else. The frame keeps the same list by part, so that
--   a part that goes off or is stopped leaves nothing: people and things it still has are deleted. A vehicle is let go instead
--   (vh.release): the menu takes it away once you do not see it, and one you sit in is yours. So no car a part handed to you is
--   ever deleted here: not one you bought (Market lets its cars go itself when it stops; this is for the stop that goes wrong),
--   and not one you sit in.
--   what a part let go on purpose (vh.release) or deleted is out of the list at once: the frame never touches it again.
--   the part that asks when the list is full is named in the log, and the one that holds the most.
-- Somebody or something of the street that a part took over (vh.adopt, or the game's own name for it) is the game's own: when the part
-- goes off it is given back, never deleted. As between two single mods, one part cannot take what another one holds, nor give it back.
local KEPT = 1024
local madeOf, madeCount = {}, 0                   -- key -> {id of its part, e, car, key}
local adoptedBy = {}                              -- key -> id of the part that took it over
local fullTold = -1e9
local function exists(e) local ok, is = pcall(real.native, "ENTITY::DOES_ENTITY_EXIST", e) return ok and is == true end
local function madeGone(key)
  local m = madeOf[key]
  if not m then return end
  madeOf[key], madeCount = nil, madeCount - 1
  local run = running[m.id]
  if run then run.made[key] = nil end
end
local function madeSweep()                       -- as the menu does when its list is full: what is gone leaves it
  for key, m in pairs(madeOf) do if not exists(m.e) then madeGone(key) end end
end
local function madeNow(run, car, e, why)
  if e == nil or e == 0 then
    if why == "full" and real.ticks() - fullTold > 60000 then
      fullTold = real.ticks()
      local by, most, top = {}, 0, "?"
      for _, m in pairs(madeOf) do by[m.id] = (by[m.id] or 0) + 1 if by[m.id] > most then most, top = by[m.id], m.id end end
      log(string.format("%s: it wants to make something, and the menu's list for all parts is full (%d). The most of it is of %s: %d", run.part.id, KEPT, top, most))
    end
    return e, why
  end
  if not run.alive then                           -- the game took its time, and the part went off meanwhile: nobody would take this one away
    if car then pcall(real.release, e) else pcall(real.delete, e) end
    return nil
  end
  local key = tostring(e)
  madeGone(key)                                   -- the game gave a number it had given before
  madeOf[key], madeCount = {id = run.part.id, e = e, car = car, key = key}, madeCount + 1
  run.made[key] = true
  if madeCount > KEPT then madeSweep() end        -- the menu has just done the same
  return e
end
local function madeOver(run)                      -- the part is over: what it still has goes
  local gone, free, back = 0, 0, 0
  for key in pairs(run.made) do
    local m = madeOf[key]
    if m then madeOf[key], madeCount = nil, madeCount - 1 end
    if m and exists(m.e) then
      if m.car then if select(2, pcall(real.release, m.e)) == true then free = free + 1 end
      elseif select(2, pcall(real.delete, m.e)) == true then gone = gone + 1 end
    end
  end
  for key, e in pairs(run.adopted) do
    adoptedBy[key] = nil
    if select(2, pcall(real.release, e)) == true then back = back + 1 end      -- the game's own again; the menu never deletes one of these
  end
  run.made, run.adopted, run.letGo, run.letCount, run.letMost = {}, {}, {}, 0, 200
  if gone + free > 0 then log(string.format("%s: it left %d people or things, deleted, and %d vehicles, let go", run.part.id, gone, free)) end
  if back > 0 then log(string.format("%s: it still held %d of the street, given back to the game", run.part.id, back)) end
end
local function heldElsewhere(run, key)            -- by another part: made by it or taken over
  local by = madeOf[key] and madeOf[key].id or adoptedBy[key]
  return by ~= nil and by ~= run.part.id
end
local function adoptNow(run, key, e)
  if madeOf[key] or run.adopted[key] then return end
  local n = 0
  for k, x in pairs(run.adopted) do n = n + 1 if n >= 64 and not exists(x) then run.adopted[k], adoptedBy[k] = nil, nil end end      -- the menu gives a mod 64
  run.adopted[key], adoptedBy[key] = e, run.part.id
end
local function adopt(run, e)                      -- vh.adopt of a part
  if not run.alive then return false end
  local key = tostring(e)
  if heldElsewhere(run, key) then return false, "taken" end
  -- What a part made and let go still waits in the menu, which clears it off the street when nobody looks (a car the Backroom sold you, that
  -- Market takes in): it is taken back for whoever asks now.
  for _, r in pairs(running) do
    local was = r.letGo[key]
    if was then
      r.letGo[key], r.letCount = nil, r.letCount - 1
      if real.take_back and real.take_back(e) == true then madeNow(run, was.car, e) return true end
    end
  end
  local ok, why = real.adopt(e)
  if ok == true then adoptNow(run, key, e) end
  return ok, why
end
-- The game's own name for the same (SET_ENTITY_AS_MISSION_ENTITY): the menu sends it the way of vh.adopt, without an answer. So the
-- frame asks once more behind it, and that answer is yes for what is held now.
local TAKE = "ENTITY::SET_ENTITY_AS_MISSION_ENTITY"
local function takeOver(run, e, ...)
  local key = tostring(e)
  if e == nil or not real.adopt or run.made[key] or run.adopted[key] then return real.native(TAKE, e, ...) end
  if heldElsewhere(run, key) then return end      -- as the menu does for what another mod holds
  real.native(TAKE, e, ...)
  local ok, yes = pcall(real.adopt, e)
  if ok and yes == true and run.alive then adoptNow(run, key, e) end
end
-- vh.release of a part, and vh.take_back: only for what this part let go itself, in this run (as a single mod: its end forgets it).
local function letGo(run, e)
  if e == nil then return real.release(e) end
  local key = tostring(e)
  if adoptedBy[key] and adoptedBy[key] ~= run.part.id then return false, "not yours" end
  if run.adopted[key] then run.adopted[key], adoptedBy[key] = nil, nil return real.release(e) end
  local m = madeOf[key]
  madeGone(key)
  local ok, why = real.release(e)
  if ok == true and m then
    if not run.letGo[key] then run.letCount = run.letCount + 1 end
    run.letGo[key] = {e = e, car = m.car}
    if run.letCount > run.letMost then            -- a part that lets go for hours: what is gone meanwhile leaves the list
      for k, x in pairs(run.letGo) do if not exists(x.e) then run.letGo[k], run.letCount = nil, run.letCount - 1 end end
      run.letMost = math.max(200, run.letCount * 2)
    end
  end
  return ok, why
end
local function takeBack(run, e)
  if e == nil then return real.take_back(e) end
  local key = tostring(e)
  local was = run.alive and run.letGo[key]
  if not was then return false, "not yours" end
  run.letGo[key], run.letCount = nil, run.letCount - 1
  local ok, why = real.take_back(e)
  if ok == true then madeNow(run, was.car, e) end
  return ok, why
end
-- ---------------------------------------------------------------------------------------------------- keys and meters
-- Two parts may want the same key or call a meter the same (as in vh.bundle of the menu): neither takes it from the other.
--   a key       the menu has one function for each key of a mod, the last one given. A key two parts have calls both, and when one of them
--               lets it go the other has it still. The panel says that it is there twice.
--   a key row   (page:key) keeps your choice in the menu's store as "key.<id>". OLD_KEYS are the rows there were before 2026-12-26: their
--               names stay, so every key you chose stays yours. A row that is not in this list is kept as "key.<part>.<id>".
--               A guide.txt that waits for such a new key names it <part>.<id> too.
--   a meter     the id another part shows already gets a number behind it for the menu, which has one bar for an id.
local OLD_KEYS = {}
for id, rows in pairs({["bleeding-out"] = "giveup", business = "collect", ["car-care"] = "fill service left right hazard", ["city-traffic"] = "flash",
  conversations = "talk window", ["cruise-control"] = "on faster slower resume", friends = "answer know", gamehud = "gamehud_look", hardcore = "belt", home = "home sleep",
  injuries = "press bandage", ["map-markers"] = "mark", needs = "meal drink", ["people-talk"] = "horn words kindly cheeky", planner = "planner_today",
  ["police-supremacy"] = "hush", prison = "bail", ["route-arrows"] = "turns", ["street-life"] = "yes now", ["traffic-stop"] = "stop"}) do
  for row in rows:gmatch("%S+") do OLD_KEYS[id .. "." .. row] = true end
end
function keyName(part, id) id = tostring(id) return OLD_KEYS[part.id .. "." .. id] and id or part.id .. "." .. id end
local function keyCode(name, k)                   -- which key a row has now: what you chose, or the part's own; 0: none
  local code = real.store.get("key." .. name)
  if math.type(code) ~= "integer" or code < 0 or code > 255 then code = k.default and real.key_code and real.key_code(k.default) or 0 end
  return code or 0
end
local function keyHolders(code)                   -- what stands on a key, in the order of the panel: {{run, fn, name of the row or nil}, ...}
  local out = {}
  for _, part in ipairs(PARTS) do
    local run = running[part.id]
    if run and run.alive then
      if run.hotkeys[code] then out[#out + 1] = {run, run.hotkeys[code]} end
      for name, k in pairs(run.keys) do if keyCode(name, k) == code then out[#out + 1] = {run, k.fn, name} end end
    end
  end
  return out
end
local keyNames = {}                               -- code -> the name a part gave the menu for it
local function keyGive(code, name)                -- the menu's one function for this key: it calls all who have it
  name = name or keyNames[code] or string.format("0x%X", code)
  keyNames[code] = name
  if #keyHolders(code) == 0 then return pcall(real.hotkey, name, nil) end
  return real.hotkey(name, function(...) for _, h in ipairs(keyHolders(code)) do if h[1].alive then h[2](...) end end end)
end
function rowKey(run, name, k)               -- the function of a key row: the menu calls it for the key and for the row alike
  return function(...)
    k.fn(...)
    local code = keyCode(name, k)
    if code == 0 or not real.key_down or not real.key_down(code) then return end      -- the row was pressed in the menu, not the key
    for _, h in ipairs(keyHolders(code)) do if (h[1] ~= run or h[3] ~= name) and h[1].alive then h[2](...) end end
  end
end
local sharedKeys = {}                             -- the keys that stood with two or more when it was looked last
local function keysLook()                         -- you gave one of them another key: the menu may have called that one alone, so the key is given to who is left
  local count = {}
  for _, run in pairs(running) do
    for code in pairs(run.hotkeys) do count[code] = (count[code] or 0) + 1 end
    for name, k in pairs(run.keys) do local code = keyCode(name, k) if code ~= 0 then count[code] = (count[code] or 0) + 1 end end
  end
  for code in pairs(sharedKeys) do
    if (count[code] or 0) < 2 then sharedKeys[code] = nil if count[code] then keyGive(code) end end
  end
  for code, n in pairs(count) do if n > 1 then sharedKeys[code] = true end end
end
local meterOf = {}                                -- meter id as the menu has it -> the part that shows it
local function meter(run, id, ...)
  if type(id) ~= "string" then return real.meter and real.meter(id, ...) end      -- the menu says what is wrong with it
  local mine, at = run.part.id, run.meterIds[id]
  if not at then
    at = id
    local n = 1
    while meterOf[at] and meterOf[at] ~= mine do n = n + 1 at = id:sub(1, 22 - #tostring(n)) .. "~" .. n end      -- an id has 23 bytes at most
  end
  local label, value = ...
  if label == nil then
    run.meterIds[id], run.meters[at] = nil, nil
    if meterOf[at] == mine then meterOf[at], levels[at] = nil, nil end
  else
    run.meterIds[id], run.meters[at], meterOf[at], levels[at] = at, true, mine, tonumber(value)
  end
  if real.meter then return real.meter(at, ...) end
end
-- ---------------------------------------------------------------------------------------------------- the menu's rows
-- A part may set a row of the menu (vh.row with a value: the speedometer, a widget, a look). The frame writes down how the row stood
-- before the part's first touch, rowsOf[part id][tab .. "\n" .. row] = {tab, row, was, last}, and keeps that as the setting
-- "cfg.rows.<part id>", so that it is still known after the game ended without a goodbye. When the part ends and the row still reads
-- what the part set last, the frame puts it back; a row you changed yourself meanwhile is yours and stays.
-- Seven parts keep such a memory themselves (their "cfg.before", or a table in memory). The two agree by these rules:
--   - a part that sets a row back to what the frame wrote down has put it back: the note is gone,
--   - a part that deletes its store "cfg.before" says that it has put back all of its rows: all its notes are gone. Its memory may be
--     older than the frame's (a version before 2026-12-26), so it has the last word,
--   - a row a part touches for the first time while it ends is not written down: that is the part giving back from its own memory,
--   - a button or a flip (vh.row without a value) is something done, not a state: never written down.
-- What is new through this: the rows of a part that kept its memory only in memory (Dashboard, Weapon display, Cruise control) go
-- back after a game that ended without a goodbye, and those of a part whose stop function threw or forgot.
local rowsOf = {}
local function rowsKeep(id)
  local list = {}
  for _, r in pairs(rowsOf[id] or {}) do list[#list + 1] = {tab = r.tab, row = r.row, was = r.was} end
  if #list == 0 then rowsOf[id] = nil real.store.delete("cfg.rows." .. id) else real.store.set("cfg.rows." .. id, list) end
end
local function rowsLoad(id)                      -- at the start of a part: what the last run left switched, if it had no goodbye
  rowsOf[id] = nil
  local list = real.store.get("cfg.rows." .. id, nil)
  if list == nil then return end
  local mine = {}
  for _, r in ipairs(type(list) == "table" and real.row_state and list or {}) do
    if type(r) == "table" and type(r.tab) == "string" and type(r.row) == "string" and r.was ~= nil then
      local known, now = real.row_state(r.tab, r.row)
      -- the protection in custody: nobody has you at the start of a part, and with these two on no star would ever come
      if known and now ~= r.was and r.was == false and r.tab == "Wanted" then
        real.row(r.tab, r.row, false)
        log(id .. ": " .. r.tab .. " > " .. r.row .. " was still on from the last game. It is off again")
      elseif known and now ~= r.was then mine[r.tab .. "\n" .. r.row] = {tab = r.tab, row = r.row, was = r.was, last = now} end      -- as it stands is taken as the part's doing
    end
  end
  rowsOf[id] = mine
  rowsKeep(id)
end
local function rowSet(run, tab, row, value)
  if value == nil or not real.row_state or type(tab) ~= "string" or type(row) ~= "string" then return real.row(tab, row, value) end
  local id = run.part.id
  local known, before = real.row_state(tab, row)
  local ok, state = real.row(tab, row, value)
  if not ok or not known then return ok, state end
  if state == nil then state = value end
  local key = tab .. "\n" .. row
  local r = rowsOf[id] and rowsOf[id][key]
  if r then
    if state == r.was then rowsOf[id][key] = nil rowsKeep(id) else r.last = state end
  elseif not run.ending and state ~= before then
    rowsOf[id] = rowsOf[id] or {}
    rowsOf[id][key] = {tab = tab, row = row, was = before, last = state}
    rowsKeep(id)
  end
  return ok, state
end
local function rowsBack(run)                     -- the part is over: what it left switched
  local id = run.part.id
  local mine = rowsOf[id]
  if not mine then return end
  rowsOf[id] = nil
  for key, r in pairs(mine) do
    local known, now = real.row_state(r.tab, r.row)
    if known and now == r.last then
      local ok, why = real.row(r.tab, r.row, r.was)
      log(id .. ": it left the menu's row " .. r.tab .. " > " .. r.row .. " switched. " .. (ok and "It is put back" or "It could not be put back: " .. tostring(why)))
    else                                          -- you changed it, or another part did: that one goes back to what it was before both
      for other, rows in pairs(rowsOf) do
        local o = rows[key]
        if o and o.was == r.last then o.was = r.was rowsKeep(other) end
      end
    end
  end
  real.store.delete("cfg.rows." .. id)
end
-- ---------------------------------------------------------------------------------------------------- events
-- The menu gives one mod 8,192 listeners (2,048 until 2026-12-26), and the bundle is one mod: with every part on they held 1,737. So the frame
-- asks the menu for one listener for every EARS listeners of the parts on one event, and tells them itself. Nothing a part can
-- observe changes:
--   the order      as the parts registered, as before (the menu went by its ids, and they grow with every vh.on)
--   the value      each listener gets its own table, as the menu parsed one for each: what one writes into it no other one sees
--   an error       stays with its listener and counts against its part; the others hear
--   added          from inside a listener: it hears the next event, not this one (the menu: only who listened before the event began)
--   removed        from inside a listener, or its part goes off in the middle: it does not hear any more
--   sent           from inside a listener: told in the next tick, by the menu as before
-- What is shared now: the work the menu allows one call (50 million steps of Lua) is for up to EARS listeners together, where each
-- had it alone. One that runs into it is stopped as before; the ones behind it in the same call hear the event one tick later.
-- vh.on("*") goes to the menu as before (no part uses it): such a listener hears before or after the others of its part by the
-- menu's order, not by ours.
local EARS = 8
-- hubs: name -> {shards, n, from}; ears: our id -> listener. Both stand behind a metatable, and the functions below take them out of it
-- each time: a test finds a part's variables by walking the tables and functions the menu holds of the bundle (T.need), not their
-- metatables. Through these two it would walk from every part into the listeners of all others, and that walk gives up at a depth of 60
-- (with them in the open, one run in eight of test.lua lost a variable of City services).
local vault = setmetatable({}, {__index = {hubs = {}, ears = {}}})
local nextEar, hostEars, earNames = 1, 0, 0      -- hostEars: the listeners the menu holds for the parts; earNames: on how many events
local function copyOf(v)                         -- what the menu parses has tables, texts, numbers and yes or no, nothing else
  if type(v) ~= "table" then return v end
  local out = {}
  for k, x in pairs(v) do out[k] = copyOf(x) end
  return out
end
local function tellList(name, value, list, first, limit, spare)
  overran = false
  for i = first, #list do
    local e = list[i]
    if e.fn and e.id < limit and e.run.alive then
      call(e.run, e.fn, name, i == spare and value or copyOf(value))
      if overran then                            -- it ran into the menu's limit for this call: the ones behind it would fail with it
        local later = {}
        for j = i + 1, #list do later[#later + 1] = list[j] end
        if #later > 0 then real.after(0, function() tellList(name, value, later, 1, limit, 0) end) end
        return
      end
    end
  end
end
local function tell(hub, shard, name, value)
  if shard == hub.shards[1] then hub.from = nextEar end      -- a new event begins with the first of its listeners: who listens from here on hears the next one
  local list, limit, spare = shard.list, hub.from, 0
  for i = #list, 1, -1 do if list[i].fn and list[i].id < limit then spare = i break end end      -- the last one gets the menu's own table
  shard.busy = shard.busy + 1
  tellList(name, value, list, 1, limit, spare)
  shard.busy = shard.busy - 1
end
local function listen(run, name, fn)
  if type(name) ~= "string" or type(fn) ~= "function" then return real.on(name, fn) end      -- the menu says what is wrong with it
  local hubs, ears = vault.hubs, vault.ears
  local id = nextEar
  if name == "*" then
    local host = real.on(name, function(...) if run.alive then return call(run, fn, ...) end end)
    ears[id], nextEar, hostEars = {id = id, run = run, host = host}, id + 1, hostEars + 1
    return id
  end
  local hub = hubs[name]
  local shard = hub and hub.shards[#hub.shards]
  if not shard or shard.live >= EARS then
    hub = hub or {shards = {}, n = 0, from = 0, name = name}
    shard = {list = {}, live = 0, busy = 0}
    local mine = shard
    shard.host = real.on(name, function(n, v) return tell(hub, mine, n, v) end)      -- at the menu's limit this fails, with the menu's words
    if not hubs[name] then earNames = earNames + 1 end
    hubs[name], hostEars = hub, hostEars + 1
    hub.shards[#hub.shards + 1] = shard
  elseif shard.busy == 0 and #shard.list > shard.live then      -- those that left make room
    local list = {}
    for _, e in ipairs(shard.list) do if e.fn then list[#list + 1] = e end end
    shard.list = list
  end
  local e = {id = id, run = run, fn = fn, hub = hub, shard = shard}
  shard.list[#shard.list + 1], shard.live, hub.n = e, shard.live + 1, hub.n + 1
  ears[id], nextEar = e, id + 1
  return id
end
local function unlisten(id, run)                 -- true when it was one of that run
  local hubs, ears = vault.hubs, vault.ears
  local e = ears[id]
  if not e or run and e.run ~= run then return false end
  ears[id] = nil
  if e.host then hostEars = hostEars - 1 return real.off(e.host) end
  local hub, shard = e.hub, e.shard
  e.fn, shard.live, hub.n = nil, shard.live - 1, hub.n - 1
  if hub.n == 0 then                             -- nobody listens to this event any more: the menu's listeners go
    for _, s in ipairs(hub.shards) do real.off(s.host) hostEars = hostEars - 1 end
    if hubs[hub.name] == hub then hubs[hub.name], earNames = nil, earNames - 1 end
  elseif shard.live == 0 and shard ~= hub.shards[1] then      -- the first one stays: with it an event begins
    for i, s in ipairs(hub.shards) do if s == shard then table.remove(hub.shards, i) break end end
    real.off(shard.host)
    hostEars = hostEars - 1
  end
  return true
end
local elsewhere                                  -- further down: our mods that stand beside this one
local switchPart, comesWith                      -- further down, once the parts can start
-- Who fights you: one look for all parts (vh.better.fighting). Three parts asked the game the same question about the same people,
-- each on its own clock. A part gets the look another part took in the last FOES_MS; its own earlier look is never handed back to
-- it, so a part alone sees exactly what it saw before. Of two parts that ask every 400 ms, one always finds the other's. The look is
-- taken as wide as the widest range asked for in the last two seconds, the nearest 32 as the menu gives them, and cut by distance
-- for who asked for less. v is the vh of the part that asks: a test that puts other people there puts them into the look as well.
local FOES_MS = 200
local foes = {at = -1e9, wide = 0, asked = {}, all = {}, by = nil, looks = 0}
local function fighting(v, id, range, me)
  range = math.max(1, math.min(120, tonumber(range) or 60))
  local now = real.ticks()
  foes.asked[range] = now
  if foes.by == id or now - foes.at >= FOES_MS or range > foes.wide then
    foes.by, foes.looks = id, foes.looks + 1
    local wide = range
    for r, at in pairs(foes.asked) do if now - at > 2000 then foes.asked[r] = nil elseif r > wide then wide = r end end
    foes.at, foes.wide, foes.all = now, wide, {}
    me = me or v.native("PLAYER::PLAYER_PED_ID")
    local mine
    for _, p in ipairs(me and me ~= 0 and v.nearby_people(wide, 32) or {}) do
      if v.native("PED::IS_PED_IN_COMBAT", p, me) and not v.native("ENTITY::IS_ENTITY_DEAD", p) then
        mine = mine or v.native("ENTITY::GET_ENTITY_COORDS", me, false)
        local at = v.native("ENTITY::GET_ENTITY_COORDS", p, false)
        local far = type(at) == "table" and type(mine) == "table" and math.sqrt((at.x - mine.x) ^ 2 + (at.y - mine.y) ^ 2 + (at.z - mine.z) ^ 2) or 0
        foes.all[#foes.all + 1] = {p, far}
      end
    end
  end
  local list, set = {}, {}                         -- its own tables for everybody who asks: what one part does to them is its affair
  for _, f in ipairs(foes.all) do
    if f[2] <= range then list[#list + 1] = f[1] set[tostring(f[1])] = true end
  end
  return list, set
end
-- Our mods that were parts until 2026-12-30: id -> their name in MODS > Built-in. vh.better.running and vh.better.switch go on answering for them.
local OUTSIDE, seenOutside = {["street-race"] = "Street race", riddles = "Strange Leonida", firefights = "Firefights", ["match-day"] = "Match day"}, {}
function elsewhere(id)
  local name, seen = OUTSIDE[id], seenOutside[id]
  if not name or not real.has("row_state") then return false end
  if not seen or real.ticks() - seen.at > 1000 then
    local ok, on = real.row_state("Built-in", name)
    seen = {at = real.ticks(), on = ok and on == true}
    seenOutside[id] = seen
  end
  return seen.on
end
-- And the other way round, a mod that stands alone hears which parts run: "better_state", every five seconds and at once when it changed; whoever
-- heard nothing for twelve takes it that Better Life is off. "better_switch" asks for a part, only ever after a press of the player's.
local saidNow, saidAt = nil, -1e9
local function sayState(ended)
  local on, all = {}, {}
  for _, part in ipairs(PARTS) do if running[part.id] and not ended then on[part.id] = true all[#all + 1] = part.id end end
  local text = table.concat(all, " ")
  if text == saidNow and real.ticks() - saidAt < 5000 then return end
  saidNow, saidAt = text, real.ticks()
  real.emit("better_state", {from = "better-life", on = on})
end
real.on("better_switch", function(_, v)
  if type(v) ~= "table" or type(v.id) ~= "string" or type(v.on) ~= "boolean" then return end
  for _, part in ipairs(PARTS) do if part.id == v.id then return switchPart(v.id, v.on, "another mod asked for it") end end
end)
real.every(500, function() sayState() end)
local begin                                       -- begin.lua: start from the beginning
local function vhFor(part, run)
  local pre = part.id .. "."
  -- page:key keeps its choice in the mod's store under the name keyName says: a part that asks for "key.<id>" gets that one.
  local function at(key) return key:sub(1, 4) == "key." and "key." .. keyName(part, key:sub(5)) or pre .. key end
  local store = {
    -- A list or a number that is kept as something else (a file changed by hand, a game that went off while it wrote) counts as not there.
    get = function(key, default)
      if run.hide and run.hide[key] then return default end
      local v = real.store.get(at(key), default)
      if not run.read then run.read = {} end
      run.read[key] = true
      if v ~= nil and (type(default) == "table" or type(default) == "number") and type(v) ~= type(default) then
        if not run.odd then run.odd = {} end
        if not run.odd[key] then run.odd[key] = true log(part.id .. ": what is kept as " .. key .. " is a " .. type(v) .. ", not a " .. type(default) .. ": taken as new") end
        return default
      end
      return v
    end,
    set = function(key, value) if run.trial then return true end return real.store.set(at(key), value) end,
    delete = function(key)
      if run.trial then return true end
      if key == "cfg.before" and rowsOf[part.id] then rowsOf[part.id] = nil rowsKeep(part.id) end      -- it has put all its rows back itself
      return real.store.delete(at(key))
    end,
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
    -- run.timers is a set of the timers that can still fire: one that fired once, or that the part cancelled, is out of it
    -- (until 2026-12-26 it was a list that grew with every vh.after, for as long as the part ran).
    every = function(ms, fn)
      if not run.alive then return nil end
      local id = real.every(ms, guard(run, fn))
      if id then run.timers[id] = true end
      return id
    end,
    after = function(ms, fn)
      if not run.alive then return nil end
      local id
      local mine = guard(run, fn)
      id = real.after(ms, function(...) if id then run.timers[id] = nil end; return mine(...) end)
      if id then run.timers[id] = true end
      return id
    end,
    cancel = function(id)                        -- as the menu says it: true when the timer could still fire. Never one of another part
      if id ~= nil and not run.timers[id] then for _, r in pairs(running) do if r.timers[id] then return false end end end
      if id ~= nil then run.timers[id] = nil end
      return real.cancel(id)
    end,
    wait = function(ms)
      if not run.alive then error(GONE, 0) end
      local r = real.wait(ms)
      local co, main = coroutine.running()
      if not main then waited[co] = true end
      if not run.alive then error(GONE, 0) end     -- the part went off while this function waited
      return r
    end,
    dim = function(amount, ...)
      if not run.alive then return false end
      run.dark = (tonumber(amount) or 0) > 0 and real.ticks() or nil
      if not run.dark and darkElsewhere(run) then return true end      -- its own dark is over, another part's is not
      return real.dim(amount, ...)
    end,
    spawn_ped = function(...) if not run.alive then return nil end return madeNow(run, nil, real.spawn_ped(...)) end,
    spawn_object = function(...) if not run.alive then return nil end return madeNow(run, nil, real.spawn_object(...)) end,
    spawn_vehicle = function(...) if not run.alive then return nil end return madeNow(run, true, real.spawn_vehicle(...)) end,
    delete = function(e) if e ~= nil then madeGone(tostring(e)) end return real.delete(e) end,
    release = function(e) return letGo(run, e) end,
    adopt = real.adopt and function(e) return adopt(run, e) end or nil,
    take_back = real.take_back and function(e) return takeBack(run, e) end or nil,
    row = real.row and function(tab, row, value) return rowSet(run, tab, row, value) end or nil,
    native = function(name, ...)                 -- one look into a table of six names for every question to the game
      local h = HELD[name]
      if h then hold(run, h, ...) elseif name == TAKE then return takeOver(run, ...) end
      if yours.at and yours.names[name] and not yours.sky[part.id] and yours.lent() then return yours[yours.names[name]] end
      return real.native(name, ...)
    end,
    cancel_all = function()
      local n = 0
      for id in pairs(run.timers) do if real.cancel(id) then n = n + 1 end end
      run.timers = {}
      return n
    end,
    on = function(name, fn)
      if not run.alive then return nil end
      local id = listen(run, name, fn)
      run.events[#run.events + 1] = id
      return id
    end,
    off = function(id) return unlisten(id, run) end,
    hotkey = function(key, fn)
      if not run.alive and fn ~= nil then return false end
      local code = type(key) == "string" and real.key_code and real.key_code(key)
      if not code or fn ~= nil and type(fn) ~= "function" then return real.hotkey(key, fn) end      -- the menu says what is wrong with it
      run.hotkeys[code] = guard(run, fn)
      return keyGive(code, key)
    end,
    on_frame = function(fn)
      if not run.alive then return end
      local list = frames[part.id] or {}
      frames[part.id] = list
      list[#list + 1] = fn
    end,
    on_stop = function(fn) run.stops[#run.stops + 1] = fn end,
    on_talk = real.on_talk and function(fn) run.talker = guard(run, fn); talkers() end or nil,      -- a right click on somebody
    -- The panels: a question or a prompt is closed when the part stops, a line at the top carries the part's name.
    task_line = function(id, line)               -- the part's lines at the top: what still stands when it goes off is taken away (until 2026-12-26 it stayed)
      local key = pre .. id
      run.lines[key] = line ~= nil or nil
      return real.task_line(key, line)
    end,
    -- Places on the map of the pause menu: a list stays "until your mod ends", and the mod is the whole bundle. So each part has its own
    -- keys, and its lists go with it (until 2026-12-26 the 2,400 places of Map markers stayed on the map with the part off).
    map_places = real.map_places and function(key, list)
      if not run.alive then return false end
      local k = pre .. tostring(key)
      run.places[k] = type(list) == "table" and next(list) ~= nil or nil
      return real.map_places(k, list)
    end or nil,
    note_close = function(id) if id then run.panels[id] = nil; return real.note_close(id) end end,
    -- Apps on the phone: the page's functions stay with the part, its apps go when it stops.
    phone_app = real.phone_app and function(spec)
      if not run.alive then return false end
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
    -- Full screens (vh.screen): the functions of its pages stay with the part, and what stands open goes when it stops.
    screen = real.screen and function(spec)
      if not run.alive then return nil end
      local function own(t, ...)                   -- a copy whose functions are the part's
        if type(t) ~= "table" then return t end
        local c = {}
        for k, v in pairs(t) do c[k] = v end
        for _, k in ipairs({...}) do if type(c[k]) == "function" then c[k] = guard(run, c[k]) end end
        return c
      end
      local mine = own(spec, "on_close", "act")
      mine.id = tostring(spec.id):sub(1, #pre) == pre and spec.id or pre .. tostring(spec.id)
      mine.view = guard(run, function(path)
        local p = spec.view(path)
        if type(p) ~= "table" then return nil end
        local out = own(p)
        for i, it in ipairs(p) do out[i] = own(it, "on", "on_count") end
        out.basket, out.receipt, out.groups = own(p.basket, "pay"), own(p.receipt, "on"), own(p.groups)
        out.empty = own(p.empty, "on")
        for i, g in ipairs(type(p.groups) == "table" and p.groups or {}) do out.groups[i] = own(g, "on") end
        return out
      end)
      local key = real.screen(mine)
      if key then run.screens[key] = true end
      return key
    end or nil,
    meter = function(id, ...)
      if not run.alive and (...) ~= nil then return end
      return meter(run, id, ...)
    end,
    marker_add = function(...)
      if not run.alive then return nil end
      local id = real.marker_add(...)
      if id then run.marks[id] = true end
      return id
    end,
    marker_add_for = function(...)
      if not run.alive then return nil end
      local id = real.marker_add_for(...)
      if id then run.marks[id] = true end
      return id
    end,
    marker_remove = function(id) if id then run.marks[id] = nil end; return real.marker_remove(id) end,
    -- What the parts know of each other: a bar another part set (food, drink, rest), whether a part runs, and who fights you.
    better = {
      level = function(id) return levels[id] end,
      running = function(id) return running[id] ~= nil or elsewhere(id) end,
      switch = function(id, on) switchPart(id, on) end,   -- a guided round
      open = function(what) return begin.open(what) end,  -- may it speak up yet: begin.lua. Without a start from the beginning always true
      fresh = function() return begin.life() end,         -- this life began at zero, also when the start is over by now
      begin = part.id == "first-week" and begin or nil,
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
      if path == "better" or path == "better.level" or path == "better.running" or path == "better.switch" or path == "better.fighting" or path == "better.open" or path == "better.fresh" then return true end
      return real.has(path)
    end,
  }
  for name, answer in pairs({talk = "on_answer", call = "on_answer", decide = "on_answer", phone_call = "on_answer", prompt = "on_use"}) do
    own[name] = real[name] and function(spec)
      if not run.alive then return nil end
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
  -- fighting(range, [you]) -> list, set: the living people in combat with you within range (m, up to 120), the nearest first, and
  -- the same as a set by tostring(person). In testing.
  own.better.fighting = function(range, me) if not run.alive then return {}, {} end return fighting(own, part.id, range, me) end
  -- More than $5,000 at once the wallet does not take, and vh.cash_add says so with an error: a part that paid out more broke off in the middle, and
  -- the money was gone (a rent with old debts in it, 2026-12-31). For the parts such a sum goes into the account.
  own.cash_add = function(sum, ...)
    if math.type(sum) == "integer" and sum > 5000 then return real.bank_add(sum, ...) end
    return real.cash_add(sum, ...)
  end
  -- The wallet and the account are another save's already: nothing of the game before is paid into them, or taken out of them, by any part.
  run.shut = function()
    for _, name in ipairs({"cash_add", "cash_take", "bank_add", "bank_take"}) do own[name] = function() return false, "another save was loaded" end end
  end
  return setmetatable(own, {__index = real})
end

-- why: for the log. word: what the part's vh.on_stop is told, as the menu tells a single mod: "off" when the part alone goes off (you, a
-- quick start, another part), "error" when the frame stops it for its errors, and when the whole bundle ends the menu's own word for that
-- ("off", "reload", "load", "undo", "fresh", "needs", "error"; nothing from a menu before 2026-12-26).
local OTHER_SAVE = {load = true, undo = true, fresh = true}
stop = function(part, why, word)
  local run = running[part.id]
  if not run then return end
  run.ending = true
  if OTHER_SAVE[word] then run.shut() end
  for _, fn in ipairs(run.stops) do
    local ok, err = pcall(fn, word)
    if not ok then log(part.id .. ": stop function failed: " .. tostring(err)) end
  end
  run.alive = false
  rowsBack(run)
  madeOver(run)
  giveBack(run)                                   -- it went off in the dark or with you frozen: a function of it waited there, or its on_stop forgot or threw
  for id in pairs(run.timers) do real.cancel(id) end
  for _, id in ipairs(run.events) do unlisten(id, run) end
  for id in pairs(run.panels) do pcall(real.note_close, id) end
  for id in pairs(run.phone) do pcall(real.phone_remove, id) end
  for key in pairs(run.screens) do pcall(real.screen_close, key) end
  for at in pairs(run.meters) do
    if real.meter then pcall(real.meter, at) end
    if meterOf[at] == part.id then meterOf[at], levels[at] = nil, nil end
  end
  for id in pairs(run.marks) do pcall(real.marker_remove, id) end
  for key in pairs(run.lines) do pcall(real.task_line, key) end
  for key in pairs(run.places) do pcall(real.map_places, key, nil) end
  frames[part.id] = nil
  for _, slot in ipairs(pages[part.id]) do
    slot.page:clear()
    slot.proxy = nil                              -- it held the run that is over, and with it everything the part had in memory (until 2026-12-26: until the part was started again)
    slot.page:info(part.name .. " is switched off (Better Life).")
  end
  running[part.id] = nil
  for code in pairs(run.hotkeys) do keyGive(code) end      -- another part's, or nobody's
  for name, k in pairs(run.keys) do               -- the same for its key rows: the menu may have called this part alone
    local code = keyCode(name, k)
    if code ~= 0 and #keyHolders(code) > 0 then keyGive(code) end
  end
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

local start
-- A part that breaks off at its start would do so at every start of the game if what it kept is damaged (2026-12-30: one odd value switched Needs or
-- Shops off for good). So it is tried without what it kept, then with one value more each time; nothing is written meanwhile. Only the values
-- it cannot start with are put aside, under "broken." ("aside." is the old life of begin.lua), everything else you have stays. When it does not start without them either, they are not it.
local function mend(part, text, read)
  local pre, hide, keys, any = part.id .. ".", {}, {}, false
  for _, k in ipairs(real.store.keys and real.store.keys() or {}) do
    if k:sub(1, #pre) == pre then keys[#keys + 1] = k:sub(#pre + 1) hide[keys[#keys]] = true any = any or read[keys[#keys]] end
  end
  if not any or #keys > 80 then      -- it had read nothing of it yet: something else is wrong
    return false
  end
  table.sort(keys)
  local function try()
    local ok = start(part, {hide = hide, text = text})
    if ok then stop(part, "a trial", "off") end
    return ok
  end
  if not try() then return false end
  local bad = {}
  for _, k in ipairs(keys) do
    hide[k] = nil
    if not try() then hide[k] = true bad[#bad + 1] = k end
  end
  for _, k in ipairs(bad) do real.store.set("broken." .. pre .. k, real.store.get(pre .. k)) real.store.delete(pre .. k) end
  log(part.id .. ": put aside, it could not start with them: " .. (#bad > 0 and table.concat(bad, ", ") or "nothing, it starts now"))
  return true
end
function start(part, trial)
  if running[part.id] then return true end
  if not trial and begin.waits(part.id) then return true end      -- it is wanted and comes by itself when its step is done
  local single = singleOn(part)
  if single then
    log(part.id .. ": the single mod " .. single .. " is on, so this part stays off")
    return false, "the single mod " .. single .. " is on"
  end
  local text = trial and trial.text or partFile(part, "main.lua")
  if not text then
    log(part.id .. ": its main.lua is not there")
    return false, "its file is missing"
  end
  local run = {part = part, alive = true, timers = {}, events = {}, hotkeys = {}, stops = {}, meters = {}, panels = {}, phone = {}, screens = {}, marks = {}, lines = {}, places = {}, held = {}, made = {}, adopted = {}, letGo = {}, letCount = 0, letMost = 200, keys = {}, meterIds = {}, errors = {}}
  if trial and trial.hide then run.trial, run.hide = true, trial.hide end
  pages[part.id] = pages[part.id] or {}
  rowsLoad(part.id)
  local env = setmetatable({vh = vhFor(part, run)}, {__index = _G})
  local chunk, err = load(text, "=" .. part.id, "t", env)
  local ok = chunk ~= nil
  if ok then
    running[part.id] = run
    ok, err = pcall(chunk)
  end
  if not ok then
    if not trial then log(part.id .. " did not start: " .. tostring(err)) end
    running[part.id] = run
    stop(part, "error at start", "error")
    if chunk and not trial and run.read and mend(part, text, run.read) then return start(part, {text = text, mended = true}) end
    return false, tostring(err)
  end
  if run.trial then return true end
  log(part.id .. " on")
  lookOut()
  return true
end

-- The single mod can also go on later, and after a restart it loads after this one: looked at when a mod is loaded, and one part
-- a second besides (each part on its own timer asked for 30 rows of the menu in the same tick).
local function yield(part)
  local single = running[part.id] and singleOn(part)
  if not single then return end
  stop(part, "the single mod " .. single .. " is on", "off")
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

-- Two running parts on the same key both answer it (keyHolders), and the panel says so.
local function clashes()
  if not real.key_code then return "" end
  local by, out = {}, {}
  for _, part in ipairs(PARTS) do
    local run, ids = running[part.id], {}
    for id in pairs(run and run.keys or {}) do ids[#ids + 1] = id end
    table.sort(ids)
    for _, id in ipairs(ids) do
      local k = run.keys[id]
      local code = keyCode(id, k)
      if code ~= 0 then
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
  if not (real.paused and real.paused()) then holdWatch(2) end
  for id, a in pairs(again) do
    if a.at and real.ticks() >= a.at and a.n <= 2 then
      local part
      for _, p in ipairs(PARTS) do if p.id == id then part = p end end
      if not part or running[id] or real.store.get("on." .. id, true) == false then a.at = nil      -- you switched it yourself meanwhile
      elseif not (real.has("mission") and real.mission()) then
        a.at = nil
        if start(part) then
          for i = #halted, 1, -1 do if halted[i] == part.name then table.remove(halted, i) end end
          log(id .. ": started again after its errors, time " .. a.n .. " of 2")
          real.notify("Better Life: " .. part.name .. " runs again")
        end
        rebuild()
      end
    end
  end
  local timers, listeners = 0, 0                  -- for the page "Check the game"
  for _, run in pairs(running) do
    for _ in pairs(run.timers) do timers = timers + 1 end
    for _, id in ipairs(run.events) do if vault.ears[id] then listeners = listeners + 1 end end
  end
  frame.timers, frame.listeners, frame.held, frame.made, frame.full = timers, hostEars, listeners, madeCount, real.ticks() - fullTold < 60000
  keysLook()
  local now = clashes()
  if now == clashShown then return end
  if now ~= "" then
    log("same key: " .. now)
    real.notify("Better Life: the same key for " .. now)
  end
  rebuild()
end)

-- Quick start: a whole style of play at once. Each part belongs to the first style it is in; hardcore and
-- the route arrows are a matter of taste and stay as they are.
local STYLES = {
  {name = "Only the displays", about = "Everything on the screen, nothing that changes the game.",
   parts = {"dashboard", "status", "weather", "wanted", "weapon", "enemy-bars", "threat-arrows", "gamehud", "cruise-control", "phone"}},
  {name = "Everyday life", about = "The displays, hunger and sleep with their effects, homes, friends, map markers, livelier traffic and streets.",
   parts = {"needs", "effects", "home", "map-markers", "city-traffic", "street-life", "people-talk", "friends", "city-rhythm"}},
  {name = "Full role play", about = "All of that with wounds you feel, bills, businesses, a car that needs care, traffic rules, a licence, work and a police that does its work.",
   parts = {"injuries", "economy", "business", "police-supremacy", "body-feel", "traffic-law", "traffic-stop", "licence", "car-care", "rides", "city-services", "crime-scene", "work", "planner", "conversations", "news"}},
}
-- Creator's Choice: all of that and everything else that belongs to an ordinary life, with the mods beside this one that do. The setup has it as a
-- kind of game (kProfiles in menu/launch_ui.h, the same mods: tests/links_test.py). Left out, each on purpose: First week (asked for on its own),
-- Two lives (it parts the purse), Backroom, Casino night, Your channel and Camper van (no everyday matter), Hardcore (a harder game, not a deeper one).
STYLES[4] = {name = "Creator's Choice", about = "What we play ourselves: an ordinary life with everything that gives it depth. All of the above with court and prison, hospital, neighbours, shops, storms and every display, and the job mods, Police duty, Cases, Partner, Pet dog, My boat, My plane, Hits and falls and Doors beside it.",
  parts = {"bleeding-out", "inventory", "neighbours", "gun-law", "night-out", "passport", "outdoors", "market", "shops", "prison", "court", "court-office", "storm", "hospital", "car-trade", "car-dealer", "route-arrows"},
  mods = {["city-jobs"] = "City jobs", ["city-careers"] = "City careers", taxi = "Taxi fares", courier = "Courier jobs", ["train-driver"] = "Train driver", harbour = "Harbour jobs", ["air-service"] = "Air service",
          ["police-duty"] = "Police duty", partner = "Partner", pet = "Pet dog", ["come-back"] = "Come back here", ["hit-reactions"] = "Hits and falls", doors = "Doors", ["my-boat"] = "My boat", ["my-plane"] = "My plane", cases = "Cases"}}
-- The chosen style, what of it is not running ("Your round is missing"), and what the player says is fine without. Kept: "style" its number,
-- "style.fine" {id = true}, "style.before" the switches from before it.
local round = {}
do
  local seen = {}
  local function modOn(id, name)                  -- nil: the menu knows no such mod
    local s = seen[id]
    if not s or real.ticks() - s.at > 1000 then
      s = {at = real.ticks()}
      if real.has("row_state") then local ok, on = real.row_state("Built-in", name) if ok then s.on = on == true end end
      seen[id] = s
    end
    return s.on
  end
  function round.style() local i = real.store.get("style") return math.type(i) == "integer" and STYLES[i] and i or nil end
  local function fine() local t = real.store.get("style.fine", {}) return type(t) == "table" and t or {} end
  function round.lacks(all)                       -- {{id, name, part or nil}, ...}; all: also what is fine without
    local style, ok, out = round.style(), all and {} or fine(), {}
    if not style then return out end
    local want = {}
    for i = 1, style do for _, id in ipairs(STYLES[i].parts) do want[id] = true end end
    for _, part in ipairs(PARTS) do if want[part.id] and not running[part.id] and not ok[part.id] and not (round.waits and round.waits(part.id)) then out[#out + 1] = {part.id, part.name, part} end end
    local more = {}
    for id, name in pairs(STYLES[style].mods or {}) do if modOn(id, name) == false and not ok[id] then more[#more + 1] = {id, name} end end
    table.sort(more, function(a, b) return a[2] < b[2] end)
    for _, x in ipairs(more) do out[#out + 1] = x end
    return out
  end
  function round.text()
    local list, names = round.lacks(), {}
    if #list == 0 then return "nothing, it is all there" end
    for i = 1, math.min(#list, 5) do names[i] = tr(list[i][2]) end
    return table.concat(names, ", ") .. (#list > 5 and " + " .. #list - 5 or "")
  end
  function round.fetch()                          -- all of it on: only ever after a press
    local list, failed = round.lacks(), {}
    if #list == 0 then return real.notify("Better Life: nothing is missing") end
    for _, x in ipairs(list) do
      if x[3] then
        local ok = start(x[3])
        real.store.set("on." .. x[1], ok or false)
        if not ok then failed[#failed + 1] = x[2] end
      else real.after(200, function() real.row("Built-in", x[2], true) seen = {} end) end
    end
    real.notify("Better Life: " .. #list - #failed .. " switched on")
    if #failed > 0 then real.notify("Better Life: not started: " .. table.concat(failed, ", ")) end
    rebuild()
  end
  function round.accept() local t = fine() for _, x in ipairs(round.lacks(true)) do t[x[1]] = true end real.store.set("style.fine", t) rebuild() end
  -- Start from the beginning, from its row (with a question) or as the setup has it (asked there).
  function round.begin()
    local ok, why = begin.start()
    if ok then real.notify("Better Life: you start from the beginning. The first step is an identity card, at a town hall or on your phone")
    else real.notify("Better Life: " .. tostring(why)) end
  end
  function round.ask()
    if not real.has("decide") then return round.begin() end
    real.decide{title = "Start from the beginning", text = "Homes, papers, contracts, shops and friends of Better Life begin at zero. Your life from before, with the money you put into it, is kept aside and can come back. The money, cars, homes and story of the game stay as they are."
      .. (begin.life() and " The start you are in now is lost, your life from before it stays kept." or begin.kept() == "start" and " The other start that is kept aside goes for it." or ""),
      confirm = "Choose", cancel = "Not now", seconds = 90, options = {{id = "go", text = "Start from the beginning"}, {id = "no", text = "Leave it as it is"}}, on_answer = function(id) if id == "go" then real.after(50, round.begin) end end}
  end
  function round.old()
    local ok, why = begin.back()
    real.notify("Better Life: " .. (ok and "the life you had kept aside is back" or tostring(why)))
  end
  function round.back()                           -- the switches as they were before the style
    local was = real.store.get("style.before")
    if type(was) ~= "table" then return end
    for _, part in ipairs(PARTS) do
      local on = was[part.id]
      if type(on) == "boolean" and on ~= (running[part.id] ~= nil) then
        if on then on = start(part) or false else stop(part, "back", "off") end
      end
      if type(on) == "boolean" then real.store.set("on." .. part.id, on) end
    end
    real.store.delete("style.before") real.store.delete("style") real.store.delete("style.fine")
    real.notify("Better Life: your own switches are back")
    rebuild()
  end
  -- keep: what the player has switched himself stays as it is, and only the rest is set
  function round.use(style, keep)
    local failed, was = {}, {}
    for _, part in ipairs(PARTS) do was[part.id] = running[part.id] ~= nil or begin.waits(part.id) and begin.wanted(part.id) end
    for i = 1, math.max(style, 3) do              -- a smaller style leaves alone what only Creator's Choice has
      for _, id in ipairs(STYLES[i].parts) do
        for _, part in ipairs(PARTS) do
          if part.id == id and not (keep and real.store.get("on." .. id) ~= nil) then
            local want = i <= style
            local ok = true
            if want then ok = start(part) else stop(part, "quick start", "off") end
            real.store.set("on." .. id, want and ok or false)
            if not ok then failed[#failed + 1] = part.name end
          end
        end
      end
    end
    if not real.store.get("style.before") then real.store.set("style.before", was) end
    real.store.set("style", style) real.store.delete("style.fine")
    seen = {}
    real.notify("Better Life: " .. STYLES[style].name .. (#failed > 0 and (". Not started: " .. table.concat(failed, ", ")) or ""))
    rebuild()
  end
end
local function useStyle(style)                    -- from its row on the page
  round.use(style)
  for _, x in ipairs(round.lacks()) do if not x[3] then real.after(200, function() real.row("Built-in", x[2], true) end) end end
end
-- The setup (menu/launch_life.h, told by menu/interface.inc): the same choice made there. Once for each time it was saved; the mods beside this one it has
-- switched itself, and what the player left out there is meant.
real.on("life_choice", function(_, v)
  local style = type(v) == "table" and ({creator = 4, roleplay = 3})[v.style]
  local n = style and math.tointeger(tonumber(v.n))
  if not n or n == real.store.get("style.told") then return end
  real.store.set("style.told", n)
  real.after(50, function()
    round.use(style, v.replace ~= true)
    local fine = {}
    for _, x in ipairs(round.lacks()) do if not x[3] then fine[x[1]] = true end end
    real.store.set("style.fine", fine)
    if v.start == true then                        -- the setup gone through once more: a start goes on, a new one has its row, with its question
      if begin.kept() == "start" then real.notify("Better Life: the start you had begun is kept aside. You get it back, or begin a new one, on the page of Better Life")
      elseif not begin.life() then round.begin() end
    elseif begin.on() then begin.finish() end
    log("the setup chose " .. STYLES[style].name .. (v.replace == true and ", over your own switches" or ""))
  end)
end)

-- A part on or off for another part, a moment later: the page is built anew, which must not happen under the caller's feet.
function switchPart(id, on, why)
  if OUTSIDE[id] then real.after(100, function() real.row("Built-in", OUTSIDE[id], on) end) return end
  real.after(100, function()
    for _, part in ipairs(PARTS) do
      if part.id == id and ((running[id] ~= nil) ~= on or not on and begin.waits(id)) then
        local ok = true
        if on then ok = start(part) else stop(part, why or "the guided round is over", "off") end
        real.store.set("on." .. id, on and ok or false)
        if id == "first-week" and not on and begin.finish then begin.finish() end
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
  -- displays of the menu itself: the part that switches one on at every start goes off with it, and what it puts back then is off as well
  if v.weather == false or v.status == false then
    if v.weather == false then switchPart("weather", false, "the set of displays is without it") end
    if v.status == false then switchPart("status", false, "the set of displays is without it") end
    real.after(700, function()
      if not real.has("row") or not real.has("row_state") then return end
      local ok, was = real.row_state("View", "Weather widget")
      if v.weather == false and ok and (was == 2 or was == 4) then real.row("View", "Weather widget", was - 1) end      -- in game: no; in the menu it stays
      if v.status == false then real.row("View", "Status widget", false) end
    end)
  end
  if v.gamehud == true then real.after(600, function() real.emit("gamehud_away", {}) end) end
end)

local function allOff()                           -- one row that ends it all, displays too
  for _, part in ipairs(PARTS) do
    stop(part, "everything off", "off")
    real.store.set("on." .. part.id, false)
  end
  real.store.delete("style")
  if begin.finish then begin.finish() end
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
    main:choice("Design of all widgets", {"VINCØ", "Game dark", "Game light", "No background", "Glass", "Pulse", "Slate"}, look.design, function(i) setLook("design", i) end)
  end
  if main.section then main:section("Quick start") end
  for i, s in ipairs(STYLES) do
    main:action(s.name, function() useStyle(i) end)
    if main.help and s.mods then main:help(s.about .. " It switches these parts and mods on for you, a few of them experimental; their settings stay, and so does everything else.")
    elseif main.help then main:help(s.about .. " Switches the parts below on and off for you; their settings stay. Hardcore, Route arrows and everything experimental are left as they are.") end
  end
  if round.style() then
    main:status("Your round", function() local i = round.style() return i and tr(STYLES[i].name) or "your own choice" end)
    main:status("Your round is missing", round.text)
    if #round.lacks() > 0 then
      main:action("Switch on what is missing", round.fetch)
      if main.help then main:help("Switches on every part and mod of your chosen style that is off.") end
      main:action("It is fine without", round.accept)
      if main.help then main:help("What is off now is no longer called missing.") end
    end
    if type(real.store.get("style.before")) == "table" then
      main:action("Back to my own switches", round.back)
      if main.help then main:help("Every part as it was before you chose a style. The mods beside Better Life stay as they are.") end
    end
  end
  if begin.start then
    if begin.on() then
      main:status("Next steps", function() local out = {} for _, s in ipairs(begin.steps()) do if s.state == "open" and #out < 2 then out[#out + 1] = tr(s.name) end end return #out > 0 and table.concat(out, ", ") or "one new thing a day" end)
      if main.help then main:help("You started from the beginning. The page First week shows every step, and leaves one out or ends it.") end
    end
    main:action("Start from the beginning", round.ask)
    if main.help then main:help("No home, no car, no licence, no account: you get them one after the other, and until then nobody writes to you about them. What you have now is kept aside.") end
    if begin.kept() then
      main:action("Change places with the life kept aside", function() real.after(50, round.old) end)
      if main.help then main:help("Brings back what you had in Better Life before. The life you have now is kept in its place, so nothing is lost.") end
    end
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
  local tries = {}
  for _, part in ipairs(PARTS) do if part.experimental then tries[#tries + 1] = part.name end end
  if #tries > 0 then
    main:status("Experimental", function() return table.concat(tries, ", ") end)
    if main.help then main:help("Their main scene is a stand-in, or nobody has seen it work in the game yet. All other parts are in testing. The help of each switch says what is still missing.") end
  end
  local area
  for _, part in ipairs(PARTS) do
    if part.area ~= area and main.section then main:section(part.area) end
    area = part.area
    local waits = running[part.id] == nil and begin.waits(part.id) and begin.wanted(part.id)
    main:toggle(part.name, running[part.id] ~= nil or waits, function(on)
      real.store.set("on." .. part.id, on)
      if on then
        local ok, why = start(part)
        if not ok then
          real.store.set("on." .. part.id, false)
          real.notify("Better Life: " .. part.name .. " did not start (" .. why .. ")")
        elseif part.experimental then real.notify(tr("Experimental:") .. " " .. tr(part.name) .. (part.missing and ". " .. tr("Still missing:") .. " " .. tr(part.missing) or "")) end
        comesWith(part)
      else
        stop(part, nil, "off")
        if part.id == "first-week" and begin.finish then begin.finish() end      -- a start from the beginning ends with it
      end
      rebuild()
    end)
    if main.help then main:help(told(part)) end
    if waits then main:status("Waits", function() local _, why = begin.open(part.id) return why or "it starts in a moment" end) end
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

do
  local text = real.read_file and real.read_file("begin.lua")
  local made, B = pcall(function() return assert(load(text, "=begin"))()(real, PARTS, {running = running, start = start, stop = stop, rebuild = function() rebuild() end, log = log}) end)
  if not made then log("begin.lua: " .. tostring(B)) end
  begin = made and B or {open = function() return true end, waits = function() return false end, life = function() return false end, on = function() return false end}
  round.waits = begin.waits
end
for _, part in ipairs(PARTS) do
  local on = real.store.get("on." .. part.id)
  if on == nil then on = part.on end
  if on then start(part) end
end
-- What a part cannot do its work without ("with = ..." in its manifest) comes on with it, unless you switched that one off yourself. Without City
-- services nobody drove you to the station, and the game's own arrest ran as if Police Supremacy were off (2026-12-29).
function comesWith(part)
  if not running[part.id] then return end
  for id in ((partFile(part, "manifest.ini") or ""):match("\nwith%s*=%s*([^\r\n]+)") or ""):gmatch("[%w%-]+") do
    for _, other in ipairs(PARTS) do
      if other.id == id and not running[id] and real.store.get("on." .. id) == nil and start(other) then
        real.store.set("on." .. id, true)
        log(part.id .. " needs " .. id .. ": switched on")
        real.notify("Better Life: " .. other.name .. " is on now, " .. part.name .. " needs it")
      end
    end
  end
end
for _, part in ipairs(PARTS) do comesWith(part) end
rebuild()

if real.on_stop then
  local function ended(word)                     -- by its name, so that the test can run it with each word
    sayState(true)
    for _, part in ipairs(PARTS) do stop(part, "Better Life ends" .. (word and ": " .. word or ""), word) end
  end
  real.on_stop(function(word) ended(word) end)
end
