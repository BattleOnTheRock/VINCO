-- Conversations, the city around a talk. Part of Conversations (main.lua loads it). What everybody in the street knows without being told:
--   the day       holidays, payday, the weeks of the year ("city_day"), a storm ("storm_state"), a match and how it went ("match_day", "match_over")
--   you           your followers ("talk_fact" of Your channel), and what the paper wrote about you once it knows your face ("headlines")
--   what they saw a deed near you ("deed" with a place) stays with those who stood there for ten minutes: one says something at once, and whoever you
--                 speak to begins with it. Bad: explain it, say sorry, pay for a coffee, or tell them they saw nothing. Good: they tell you so
-- The lines are in talk_city.txt. At the start "talk_ready" goes out, so that other mods send their facts and lines again.
return function(vh, kit, S, people)
  local C = {}
  local DAY = {holiday = false, payday = false, race_week = false, music_week = false, storm_week = false}
  for word, weight in pairs({holiday = 2.5, payday = 2, race_week = 1.5, music_week = 1.5, storm_week = 1.5, storm_near = 3.5, storm_on = 4, storm_past = 3.5, match_today = 2, match_done = 2.5,
    match_won = 3, match_lost = 3, followed = 3, followers = 0, paper_good = 3, paper_bad = 3, saw_bad = 4.6, saw_good = 4.4}) do people.words[word] = weight end
  local fact, fills = people.fact, people.fills
  local function set(name) return kit.set and kit.set[name] ~= false end
  local function log(...) vh.log("talk: " .. string.format(...)) end

  -- ---------------------------------------------------------------- the day, the sky, the match
  local holiday, match, stormAt
  fills.holiday = function() return holiday and (vh.translate and vh.translate(holiday) or holiday) end
  fills.match = function() return match and match.text end
  fills.stadium = function() return match and match.place end
  vh.on("city_day", function(_, v)
    if type(v) ~= "table" then return end
    holiday = type(v.holiday) == "string" and v.holiday or nil
    DAY.holiday, DAY.payday, DAY.race_week, DAY.music_week, DAY.storm_week = holiday ~= nil, v.payday == true, v.season == "race", v.season == "music", v.season == "storm"
    for word, yes in pairs(DAY) do fact(word, yes) end
  end)
  -- "calm" (Storm season says it under a clear sky, again and again): no warning and no storm, but the one that passed is talked about
  -- until its day is over (until 2026-12-26 the first "calm" ended that talk and began the day anew).
  local function storm(state)
    if state == "calm" then fact("storm_near", false) fact("storm_on", false) return end
    fact("storm_near", state == "warning") fact("storm_on", state == "on") fact("storm_past", state == "over")
  end
  vh.on("storm_state", function(_, v) if type(v) == "table" then if v.state ~= "calm" then stormAt = S.minute() end storm(v.state) end end)
  local function noMatch() match = nil for _, w in ipairs({"match_today", "match_done", "match_won", "match_lost"}) do fact(w, false) end end
  vh.on("match_day", function(_, v)
    if type(v) ~= "table" or type(v.name) ~= "string" or match and match.day == S.day() then return end
    match = {day = S.day(), place = v.name}
    fact("match_today", true)
  end)
  vh.on("match_over", function(_, v)
    if type(v) ~= "table" or type(v.text) ~= "string" then return end
    match = {day = S.day(), place = tostring(v.name or ""), text = v.text}
    fact("match_today", false) fact("match_done", true) fact("match_won", v.mine == "won") fact("match_lost", v.mine == "lost")
  end)
  local function old()                           -- once a minute: what was yesterday is no news
    if match and S.day() > match.day + (match.text and 1 or 0) then noMatch() end
    if stormAt and S.minute() - stormAt > 1440 then stormAt = nil storm() end
  end
  vh.every(60000, old)
  vh.on("save_loaded", function() stormAt = nil storm() noMatch() vh.after(4000, function() vh.emit("city_day_ask", {}) vh.emit("talk_ready", {}) end) end)

  -- ---------------------------------------------------------------- the paper knows your face
  vh.on("headlines", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    local good, bad = false, false
    for _, h in ipairs(v.list) do                -- the weightiest first: the first story that names you is what they think of
      if type(h) == "table" and (tonumber(h.step) or 0) >= 2 and (tonumber(h.side) or 0) ~= 0 then good, bad = h.side > 0, h.side < 0 break end
    end
    fact("paper_good", good) fact("paper_bad", bad)
  end)

  -- ---------------------------------------------------------------- what they saw
  local NEAR, REACT, QUIET = 25, 12, {}
  for w in ("insult threaten give verdict interview corrected channel licence licence_suspended gun_permit case jury small_claim favour listened visit volunteer donation wanted hack traffic arrest " ..
    "town_meeting storm_data interview new_name false_report report report_solved tip guest match riddle treasure pardon breakout crew_unpaid gun_offence"):gmatch("%S+") do QUIET[w] = true end
  local lastSaw = -1e9
  local HEAR = 8                                 -- so near nobody needs to look: they hear it
  local function sees(q, me, at)                 -- not from behind a wall
    return S.far(S.pos(q), at) <= HEAR or S.far(S.pos(q), S.pos(me)) <= HEAR or vh.native("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q, me, true, false) ~= false
  end
  vh.on("deed", function(_, v)
    if type(v) ~= "table" or type(v.what) ~= "string" or QUIET[v.what] or type(v.at) ~= "table" or not tonumber(v.at.x) or not set("crowd") then return end
    if v.seen == nil or v.seen == "nobody" or vh.mission and vh.mission() == true then return end
    local points, me = tonumber(v.points) or 0, S.me()
    local bad = points <= -2
    if not bad and points < 3 or not me or S.far(v.at, S.pos(me)) > 40 then return end
    local word, k, first = bad and "saw_bad" or "saw_good", 0, nil
    for _, q in ipairs(vh.nearby_people(NEAR, 16)) do
      if k < 6 and tostring(q) ~= tostring(v.who) and people.fits(q) and sees(q, me, v.at) then
        k = k + 1
        people.mark(q, word)
        local m = people.mind(q)
        m.mood = math.max(-4, math.min(4, m.mood + (bad and -1 or 1)))
        if points <= -4 then m.fear = math.min(4, m.fear + 1) end
        if not first and people.idle(q) and S.far(S.pos(q), S.pos(me)) <= REACT then first = q end
      end
    end
    if k == 0 then return end
    log("%d people saw it: %s, %+d", k, v.what, points)
    if not first or vh.ticks() - lastSaw < 30000 then return end
    lastSaw = vh.ticks()
    vh.after(1800, function() if not people.busy() and people.idle(first) and S.me() and not S.car(S.me()) then people.react(first, word) end end)
  end)
  function C.facts(m, f)                         -- of every hundred people as many know your channel as it is big, forty at most; always the same ones
    local count = tonumber(f.followers) or 0
    f.followers = nil
    if m.luck == nil then m.luck = math.random(100) end
    f.followed = count >= 1000 and m.luck <= math.min(40, count / 500) or nil
  end
  function C.moment(m, book)                     -- where a talk with somebody who saw it begins, once
    for _, word in ipairs({"saw_bad", "saw_good"}) do
      local at = m.marks[word]
      if at and vh.ticks() - at < 600000 and m.sawAt ~= at and book.moments[word .. "_talk"] then m.sawAt = at return word .. "_talk" end
    end
  end

  vh.after(2500, function() vh.emit("city_day_ask", {}) vh.emit("talk_ready", {}) end)
  C.old = old                                    -- for the test
  return C
end
