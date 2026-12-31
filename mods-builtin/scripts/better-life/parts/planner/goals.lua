-- Planner, the goals: six ways with five steps each. What counts is what the mods tell each other; a step once done stays done.
-- Rewarded with titles and with new things in the planner itself, never with money.
return function(vh, S, H)                        -- H: ID, log(...), metres(m), done(way, step, title), notice(text)
  local M = {}
  local c = vh.store.get("counts", {})           -- the counts behind the steps
  if type(c) ~= "table" then c = {} end
  local reached = vh.store.get("reached", {})    -- way id -> steps done
  if type(reached) ~= "table" then reached = {} end
  local title = vh.store.get("title", nil)
  local dirty = false
  local function get(k) return tonumber(c[k]) or 0 end
  local function set(k, v) if c[k] ~= v then c[k] = v; dirty = true end end
  local function more(k, by) set(k, get(k) + (by or 1)) end
  local function most(k, v) if (tonumber(v) or 0) > get(k) then set(k, v) end end
  local function size(k) local n = 0; for _ in pairs(type(c[k]) == "table" and c[k] or {}) do n = n + 1 end return n end
  local function one(k, v, room) if type(c[k]) ~= "table" then c[k] = {} end; if v ~= nil and not c[k][tostring(v)] and size(k) < (room or 60) then c[k][tostring(v)] = true; dirty = true end end

  -- each step: its words, what is counted, how much of it. unit "m": metres, shown in the player's units
  local WAYS = {
    {id = "home", name = "Home", needs = "Home and sleep", titles = {"Settled", "Landlord"}, {"Sleep well for a night", "nights", 1}, {"Own a home", "homes", 1}, {"Wash at home", "washed", 1},
      {"Get your first rent", "rent", 1}, {"Own three homes", "homes", 3}},
    {id = "work", name = "Work", needs = "Courier, Taxi, City jobs or another job", titles = {"Steady hand", "Master of many trades"}, {"Finish a job", "jobs", 1}, {"Finish five jobs", "jobs", 5},
      {"Work in three trades", "trades", 3, set = true}, {"Do a job for five stars", "stars", 5}, {"Finish 25 jobs", "jobs", 25}},
    {id = "people", name = "People", needs = "Conversations", titles = {"Good company", "Everybody's friend"}, {"Talk to somebody", "talks", 1}, {"Know somebody by name", "known", 1},
      {"Know three people", "known", 3}, {"Go somewhere with somebody", "along", 1}, {"Know ten people", "known", 10}},
    {id = "street", name = "Street", needs = "Street life", titles = {"A known face", "Talk of the town"}, {"Do somebody a good turn", "good", 1}, {"Be known in one part of town", "knownAreas", 1, set = true},
      {"Ten good turns", "good", 10}, {"Be known in four parts of town", "knownAreas", 4, set = true}, {"Be loved: a name of 85 of 100", "reputation", 85}},
    {id = "driving", name = "Driving", titles = {"At home on the road", "Road legend"}, {"Drive", "drove", 10000, unit = "m"}, {"Drive", "drove", 50000, unit = "m"},
      {"Drive clean for half an hour", "clean", 1800}, {"Win a race", "races", 1}, {"Drive", "drove", 250000, unit = "m"}},
    {id = "collecting", name = "Collecting", needs = "Collector", titles = {"Finder", "Curator"}, {"Find something for your collection", "finds", 1}, {"Have 25 different things", "finds", 25},
      {"Complete a group", "groups", 1}, {"Have half of everything", "half", 50}, {"Complete them all", "groups", 5}},
  }
  M.WAYS = WAYS
  local function value(s) return s.set and size(s[2]) or get(s[2]) end
  local function words(s) return s.unit == "m" and "Drive " .. H.metres(s[3]) .. " in all" or s[1] end
  function M.have(k) return type(c[k]) == "table" and size(k) or get(k) end      -- for the long way (way.lua)
  M.more = function() return {} end              -- titles from there
  function M.steps(w) return math.min(5, tonumber(reached[w.id]) or 0) end
  function M.next(w)                             -- the step that comes now: its words, how far (0 to 1); nil: the way is done
    local s = w[M.steps(w) + 1]
    if not s then return nil, 1 end
    return words(s), math.min(1, value(s) / s[3])
  end
  function M.words(w, i) return words(w[i]) end
  function M.total() local n = 0; for _, w in ipairs(WAYS) do n = n + M.steps(w) end return n end
  function M.titles()                            -- all you have: the third and the fifth step of a way bring one each
    local out = {}
    for _, w in ipairs(WAYS) do
      if M.steps(w) >= 3 then out[#out + 1] = w.titles[1] end
      if M.steps(w) >= 5 then out[#out + 1] = w.titles[2] end
    end
    for _, t in ipairs(M.more()) do out[#out + 1] = t end
    return out
  end
  function M.title() for _, t in ipairs(M.titles()) do if t == title then return t end end return nil end
  function M.wear(t) title = t; vh.store.set("title", t); vh.emit("title", {from = H.ID, title = t}) end
  function M.look()                              -- is a step done? one after the other, so nothing is told twice
    for _, w in ipairs(WAYS) do
      local at = M.steps(w)
      local s = w[at + 1]
      if s and value(s) >= s[3] then
        reached[w.id] = at + 1
        vh.store.set("reached", reached)
        local t = at + 1 == 3 and w.titles[1] or at + 1 == 5 and w.titles[2] or nil
        if t then M.wear(t) end
        H.log("goal: %s, step %d", w.id, at + 1)
        H.done(w, at + 1, words(s), t)
        return
      end
    end
  end

  -- ---------------------------------------------------------------- what counts
  local function hear(event, fn) vh.on(event, function(_, v) if type(v) == "table" then fn(v) end end) end
  hear("slept", function(v) if (tonumber(v.hours) or 0) >= 5 then more("nights") end end)
  hear("places", function(v)
    if v.from ~= "Homes" or type(v.list) ~= "table" then return end
    local mine = 0
    for _, h in ipairs(v.list) do if type(h) == "table" and not tostring(h.name):find("^For sale") then mine = mine + 1 end end
    most("homes", mine)
  end)
  vh.on("washed", function() more("washed") end)
  hear("income", function(v) if v.kind == "rent" and (tonumber(v.sum) or 0) > 0 then more("rent") end end)
  hear("job_over", function(v)
    if v.good == false then return end
    more("jobs")
    one("trades", v.from)
    most("stars", tonumber(v.stars))
    if v.from == "street-race" and v.good == true then more("races") end
  end)
  hear("talk_open", function() more("talks") end)
  hear("talked", function() more("talks") end)
  hear("known", function(v) if type(v.list) == "table" then most("known", #v.list) end end)
  hear("with", function(v) if v.kind ~= "pet" and (tonumber(v.n) or 0) > 0 then set("along", 1) end end)
  hear("deed", function(v) if (tonumber(v.points) or 0) > 0 then more("good") end end)
  hear("area_name", function(v) if v.known == true and type(v.area) == "string" then one("knownAreas", v.area) end end)
  hear("reputation", function(v) most("reputation", tonumber(v.value)) end)
  hear("collection", function(v) most("finds", tonumber(v.have)); most("groups", tonumber(v.full)); if (tonumber(v.all) or 0) > 0 then most("half", math.floor(100 * (tonumber(v.have) or 0) / v.all)) end end)
  local function unclean() if get("clean") < 1800 then set("clean", 0) end end      -- once done it stays done
  hear("wanted_changed", function(v) if (tonumber(v.level) or 0) > 0 then unclean() end end)
  hear("offence", unclean)
  vh.on("traffic_offence", unclean)
  function M.drove(metres, seconds) more("drove", metres); if get("clean") < 1800 then more("clean", seconds) end end
  vh.every(5000, function() if dirty then dirty = false; vh.store.set("counts", c) end end)
  vh.on_stop(function() vh.store.set("counts", c) end)
  return M
end
