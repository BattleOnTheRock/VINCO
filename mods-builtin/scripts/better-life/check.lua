-- "Check the game": one page that shows whether this game answers what the parts of Better Life ask it, and a two-minute watch
-- that writes every change of those answers to VINCOHook.log ("life-check:" lines). It only reads; the two test rows say so.
-- Loaded by main.lua with vh as it is there.

local GANG = "^g_[mf]_[a-z]_(%w+)"
local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function log(text) vh.log("life-check: " .. text) end
local function has(what) return vh.has(what) end

local gone, tried = {}, {}
local function try(id, fn)                        -- a read that fails once is not asked again
  if gone[id] then return nil, gone[id] end
  if not tried[id] then tried[id] = true; log("first read: " .. id) end    -- should the game stop, this is where
  local ok, a, b = pcall(fn)
  if ok then return a, b end
  gone[id] = tostring(a)
  log(id .. " can't be read: " .. gone[id])
end
local function people()
  local all, gangs, cops, seen = 0, 0, 0, {}
  for _, p in ipairs(vh.nearby_people(80, 32)) do
    all = all + 1
    local key = vh.model_key(p)
    local name = string.lower(key and vh.model_name(key) or "?")
    local gang = name:match(GANG)
    if gang then gangs = gangs + 1 end
    if name:find("police") or name:find("cop") or name:find("swat") or (n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p) or 0) & 0xFFFFFFFF == 0xA49E591C then cops = cops + 1 end
    if #seen < 6 then seen[#seen + 1] = name end
  end
  return all, string.format("%d people, %d police, %d of a gang", all, cops, gangs), table.concat(seen, ", ")
end
-- name of the row, who needs it, the read -> ok, text [, more for the log]
local CHECKS = {
  {"You and your place", "everything", function()
    local p = n("ENTITY::GET_ENTITY_COORDS", me(), true)
    return p ~= nil, p and string.format("%d, %d, %d", p.x // 1, p.y // 1, p.z // 1) or "not found"
  end},
  {"The clock", "Needs, Home, Economy", function()
    local h, m, d = n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES"), n("CLOCK::GET_CLOCK_DAY_OF_MONTH")
    return h >= 0 and h < 24 and d >= 1, string.format("day %d, %02d:%02d", d, h, m)
  end},
  {"Wallet and bank", "Economy, Business", function()
    local cash, bank = has("cash") and vh.cash(), has("bank") and vh.bank()
    return cash and bank and true or false, "$" .. tostring(cash) .. ", bank $" .. tostring(bank)
  end},
  {"In a mission", "Police, Business, Friends", function()
    if not has("mission") then return false, "needs a newer menu" end
    local m = vh.mission()
    return m ~= nil, m == nil and "can't be told: witnesses stay off" or m and "yes" or "no"
  end},
  {"People near you", "Street life, Police", function() local all, text, names = people(); return all > 0, text, names end},
  {"Roads near you", "Friends, Business, Races", function()
    local road = has("road_near") and vh.road_near(n("ENTITY::GET_ENTITY_COORDS", me(), true))
    return road and true or false, road and "found" or "none here"
  end},
  {"Spawning", "Friends, Races", function()
    if not has("row_state") then return false, "needs a newer menu" end
    local ok, on = vh.row_state("Labs", "Enable experimental library spawning")
    if not ok then return false, "switch not found" end
    return on == true, on and "on" or "off (SETTINGS > Labs)"
  end},
  {"Health", "Injuries, Needs", function()
    local h, m = n("ENTITY::GET_ENTITY_HEALTH", me()), n("ENTITY::GET_ENTITY_MAX_HEALTH", me(), false)
    return m > 0, h .. " of " .. m
  end},
  {"Phone", "Economy, Police", function()
    local s = n("_UNNAMED::_0xA0567FFC02A30D36", me())
    return math.type(s) == "integer", s == -1 and "put away" or "in your hand (state " .. tostring(s) .. ")"
  end},
  {"Real doors", "Home", function()
    if not has("doors_near") then return false, "needs a newer menu" end
    local p = n("ENTITY::GET_ENTITY_COORDS", me(), true)
    local list = vh.doors_near(p.x, p.y, p.z, 60)
    if not list then return false, "the list is not where it should be" end
    local locks = 0
    for _, d in ipairs(list) do if d.lockable then locks = locks + 1 end end
    return true, #list == 0 and "none here, stand near a house" or #list .. " here, " .. locks .. " with a lock, the nearest " .. math.floor(list[1].far) .. " m away"
  end},
  {"What the law keeps", "Police", function()
    local s, w = n("LAW::GET_WANTED_SCORE", me()), n("LAW::ARE_WITNESSES_ACTIVE", me())
    return math.type(s) == "integer", "score " .. tostring(s) .. ", witnesses " .. tostring(w)
  end},
}
-- What the watch follows: name, the read. Numbers that run are cut down to steps, a line only comes when it changes.
local WATCH = {
  {"phone", function(p) return n("_UNNAMED::_0xA0567FFC02A30D36", p) end},
  {"stars", function(p) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) end},
  {"wanted score", function(p) return n("LAW::GET_WANTED_SCORE", p) end},
  {"witnesses", function(p) return n("LAW::ARE_WITNESSES_ACTIVE", p) end},
  {"seen by the police", function(p)              -- seconds since; only while they are after you
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) == 0 then return "-" end
    local s = n("LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW", p, 0, false)
    return s < 0 and "never" or s < 2 and "now" or s < 10 and "a moment ago" or "long ago"
  end},
  {"mission", function() return has("mission") and tostring(vh.mission()) or "?" end},
  {"in a vehicle", function(p) local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and true or false end},
  {"shooting", function(p) return n("PED::IS_PED_SHOOTING", p) end},
  {"health", function(p) return n("ENTITY::GET_ENTITY_HEALTH", p) // 10 * 10 end},
  {"you are saying", function(p) return string.format("0x%08X", n("AUDIO::_0x56C92433B5671DD7", p)) end},
}

local page = vh.page("Check the game")
local results, watch = {}, nil                    -- watch: {till, last = {}, lines}
local function check()
  local good = 0
  for i, c in ipairs(CHECKS) do
    local answer
    local ok = try(c[1], function()
      local a, text, more = c[3]()
      answer = {a, text, more}
      return true
    end)
    if not ok then answer = {false, "can't be read"} end
    results[i] = {ok = answer[1], text = tostring(answer[2])}
    if answer[1] then good = good + 1 end
    log(string.format("%s %s: %s%s", answer[1] and "ok  " or "LOOK", c[1], tostring(answer[2]), answer[3] and " (" .. answer[3] .. ")" or ""))
  end
  vh.notify(string.format("Better Life: %d of %d answers are fine", good, #CHECKS))
end
local nextWatch = 0
vh.on_frame(function()
  if not watch then return end
  local now = vh.ticks()
  if now < nextWatch then return end
  nextWatch = now + 250
  local p = me()
  if not p then return end
  for _, w in ipairs(WATCH) do
    local v = try(w[1], function() return w[2](p) end)
    if v ~= nil and watch.last[w[1]] ~= v then
      if watch.last[w[1]] ~= nil then watch.lines = watch.lines + 1 end
      log(string.format("%s: %s -> %s", w[1], tostring(watch.last[w[1]]), tostring(v)))
      watch.last[w[1]] = v
    end
  end
  if now >= watch.till or watch.lines >= 400 then
    log("watch over, " .. watch.lines .. " changes")
    vh.notify("Better Life: the watch is over, " .. watch.lines .. " changes are in VINCOHook.log")
    watch = nil
  end
end)
local function nearest()                          -- a person on foot close by, for the test rows
  for _, p in ipairs(vh.nearby_people(12, 12)) do
    local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false)
    if n("PED::IS_PED_HUMAN", p) and not n("ENTITY::IS_ENTITY_DEAD", p) and (not v or v == 0) then return p end
  end
end
local LINES = {"greet", "greet_friendly", "thanks", "bye", "insult", "taunt", "agree"}
local line = 1

page:info("Does this game answer what the parts ask it? Nothing is changed.")
page:action("Check now", check)
for i, c in ipairs(CHECKS) do
  page:status(c[1], function() local r = results[i]; return r and (r.ok and "" or "! ") .. r.text or "-" end)
  if page.help then page:help("Needed by: " .. c[2] .. ".") end
end
-- The parts themselves (in testing): numbers the frame counted and wrote to the log only. The three limits are the menu's, for the whole bundle
-- (menu/lua/inside.h: kTimersMost, kListenersMost, kSpawnedKept); a mod cannot ask for them, so they stand here.
local TIMERS, LISTENERS, MADE = 1000, 8192, 1024
local frame = rawget(_ENV, "frame")               -- the frame hands it over with the surroundings of this file; an older frame hands over nothing
if frame then
  if page.section then page:section("The parts themselves") end
  page:status("Timers and listeners", function()
    local timers, events = frame.timers, frame.listeners
    if timers > TIMERS * 0.9 or events > LISTENERS * 0.9 then return string.format("timers %d of %d, listeners %d of %d: near the limit", timers, TIMERS, events, LISTENERS) end
    return string.format("timers %d of %d, listeners %d of %d", timers, TIMERS, events, LISTENERS)
  end)
  if page.help then page:help("In testing. What all running parts hold together, and what the menu gives one mod. Near the limit a part that starts may fail: switch off parts you do not use.") end
  page:status("People, cars and things they made", function()
    local made = frame.made or 0
    if frame.full then return string.format("the menu knows %d of %d, all still there: nothing new can be made", made, MADE) end
    return string.format("the menu knows %d of %d", made, MADE)
  end)
  if page.help then page:help("In testing. What all parts made and have not taken away yet, against what the menu gives one mod. When it is full, what is gone leaves the list first. If all of it still stands, no part can make anything new until another one takes something away or goes off.") end
  page:status("Costliest part of the last minute", function()
    local c = frame.costly
    if not c then return "not measured yet" end
    return string.format("%s: %.2f ms and %.1f questions to the game a tick", c.name, c.ms, c.natives)
  end)
  page:status("Stopped after errors", function() local list = frame.halted return #list == 0 and "none" or table.concat(list, ", ") end)
  if page.help then page:help("Parts the frame switched off in this session because they failed. The log says why.") end
end
if page.section then page:section("Watch for two minutes") end
page:action("Start or stop the watch", function()
  if watch then watch.till = 0; return end
  watch = {till = vh.ticks() + 120000, last = {}, lines = 0}
  log("watch started")
  vh.notify("Better Life: watching. Take out the phone, drive, shoot, eat. The menu can be closed")
end)
if page.help then page:help("Take out the phone and open an app, get into a car, shoot, get a star. Each change is written to VINCOHook.log.") end
page:status("Watching", function() return watch and math.max(0, (watch.till - vh.ticks()) // 1000) .. " s left, " .. watch.lines .. " changes" or "off" end)
if page.section then page:section("Try it") end
page:choice("A person says", {"Hello", "Hello, friendly", "Thanks", "Bye", "An insult", "A taunt", "Agreeing"}, line, function(i) line = i end)
page:action("Test: the nearest person says it", function()
  if not has("say") then return vh.notify("Better Life: this needs a newer menu") end
  local p = nearest()
  if not p then return vh.notify("Better Life: nobody on foot near you") end
  local ok = vh.say(p, LINES[line])
  log("say " .. LINES[line] .. ": " .. tostring(ok))
  vh.notify("Better Life: the game " .. (ok and "took the line. Did you hear it?" or "refused the line"))
end)
if page.help then page:help("Uses the game's own voices. A voice without that line stays silent.") end
return page
