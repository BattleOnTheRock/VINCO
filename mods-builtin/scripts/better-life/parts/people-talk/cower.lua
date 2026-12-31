-- People answer, what they do when you aim at them. Part of People answer (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- In testing. After 0.7 s of aiming from less than 15 m somebody puts their hands up, runs, or stands there and gives you a piece of their mind.
-- Which of the three is decided once for each person and comes from their look, so the same figure always does the same. From less than five
-- metres it is always the hands. Lower the gun, and three seconds later they walk on: only whoever got their order from here.
-- Never police, guards, soldiers, medics, gangs, whoever sells something, the armed, people in a fight, of the story, of a mission or of another mod.
return function(H)                                -- H: what main.lua lends
  local C = {hands = 0, ran = 0, stood = 0}
  local n, vh = H.n, H.vh
  local WAIT, REACH, CLOSE, HOLD, AFTER, RUN = 700, 15, 5, 6000, 3000, 15000
  local AGAIN = 5000                              -- so long after they were let go the gun is a new threat to them
  local NEVER = {"police", "cop", "swat", "tactical", "sheriff", "guard", "security", "bouncer", "ranger", "agent", "soldier", "military", "_emt", "medicalstaff", "firefighter",
    "shop", "barista", "bankteller", "restaurant", "waiter", "waitress", "bartender", "vendor", "clerk"}      -- parts of the names of models, as other mods of ours read them
  local SELLS = {"stand_counter_shopkeeper", "stand_shopkeeper"}
  local aim                                       -- {p, since}
  local told = {}                                 -- tostring(person) -> {ped, what, at, off, times}
  function C.kind(key, d) local k = (key or 0) % 100 return d < CLOSE and "hands" or k < 45 and "hands" or k < 85 and "run" or "stand" end
  local function may(p)
    if not H.fits(p) or H.armed(p) then return false end
    local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
    if name:find("^g_") or name:find("^cs") then return false end
    for _, w in ipairs(NEVER) do if name:find(w, 1, true) then return false end end
    for _, s in ipairs(SELLS) do if n("PED::IS_PED_USING_SCENARIO_HASH", p, vh.joaat(s)) == true then return false end end
    return true
  end
  local function free(t, now)                     -- on their way again
    told[tostring(t.ped)] = nil
    H.mind(t.ped).again = now + AGAIN
    if not H.alive(t.ped) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", t.ped, false)
    if t.what ~= "stand" and not n("PED::IS_PED_IN_COMBAT", t.ped, H.me()) then H.back(t.ped) end
  end
  local function hands(t, now)
    t.what, t.at, t.times = "hands", now, (t.times or 0) + 1
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", t.ped, true)
    n("TASK::TASK_HANDS_UP", t.ped, HOLD, H.me(), -1, 0)
  end
  local function decide(p, now, d)
    local m, had = H.mind(p), told[tostring(p)]
    if had and not (had.what == "stand" and d < CLOSE) then return end
    if not had and now < (m.again or -1e9) and not (m.cower == "stand" and d < CLOSE) then return end
    if not may(p) then return end
    m.cower = C.kind(vh.model_key(p), d)
    local t = {ped = p, what = m.cower, at = now}
    told[tostring(p)] = t
    vh.log("people-talk: aimed at, they " .. ({hands = "put their hands up", run = "run", stand = "stay and scold"})[t.what])
    if t.what == "hands" then C.hands = C.hands + 1 return hands(t, now) end
    if t.what == "run" then C.ran = C.ran + 1 n("TASK::TASK_FLEE_PED", p, H.me(), 0, 0) return end
    C.stood = C.stood + 1
    H.voice(p, "insult")
  end
  function C.tick(now)
    if not aim and next(told) == nil and not vh.aimed_entity() then return end      -- nothing going on: the game is not asked any further
    local me = H.me()
    if not me then return end
    if not H.on() or H.story() then return C.stop() end
    if H.paused() then return end
    local p = vh.aimed_entity()
    if n("ENTITY::IS_ENTITY_DEAD", me) then return C.stop() end
    if p and not n("ENTITY::IS_ENTITY_A_PED", p) then p = nil end
    if not p then aim = nil
    else
      if not aim or aim.p ~= p then aim = {p = p, since = now} end
      if now - aim.since >= WAIT then
        local d = H.dist(H.pos(p), H.pos(me))
        if d < REACH then decide(p, now, d) end
      end
    end
    for _, t in pairs(told) do
      local on = aim ~= nil and aim.p == t.ped
      if on then t.off = nil elseif not t.off then t.off = now end
      if not H.alive(t.ped) or H.taken(t.ped) then told[tostring(t.ped)] = nil break end      -- somebody else has them now
      if t.what == "hands" and on and now - t.at > HOLD - 1000 and t.times < 10 then hands(t, now) end      -- as long as the gun is there, a minute at most
      if t.what == "run" and now - t.at > RUN or t.what ~= "run" and t.off and now - t.off >= AFTER then free(t, now) break end
    end
  end
  function C.stop() aim = nil for _, t in pairs(told) do n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", t.ped, false) if H.alive(t.ped) and t.what ~= "stand" then H.back(t.ped) end end told = {} end
  function C.forget() aim, told = nil, {} end     -- after a load the numbers are somebody else's
  function C.count() local c = 0 for _ in pairs(told) do c = c + 1 end return c end
  return C
end
