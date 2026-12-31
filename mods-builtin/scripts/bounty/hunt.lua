-- Bounty, the other side: the bail office looks for three people each game day. You know how they look, the part of town and what they
-- are like. Passers-by near there give clues, and each clue makes the circle smaller. Alive pays in full, dead 40 %. Who gives up
-- is fetched by the patrol car of City services ("suspect_ready", as Police duty does it); without it they walk off to the station.
return function(vh, S, H)                         -- H: cfg(), log(...), book(sum, what)
  local M = {}
  local function n(name, ...) return vh.native(name, ...) end
  local PEOPLE = {                                -- name, how a witness describes them, model
    {"Marvin Cole", "a man in everyday clothes", "a_m_y_aa_genpop_casual_mixed_mid_00"}, {"Dee Harmon", "a woman in everyday clothes", "a_f_x_aa_genpop_casual_mixed_mid_00"},
    {"Ray Tibbs", "an older man in everyday clothes", "a_m_o_aa_genpopretireecasual_mixed_mixed_mid_00"}, {"Nolan Fitch", "a young man in streetwear", "a_m_y_aa_streetwear_casual_mixed_mid_00"},
    {"Gloria Pratt", "an older woman in everyday clothes", "a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}, {"Victor Lane", "a man in office clothes", "s_m_x_aa_officeworkermid_00"},
    {"Sheila Crane", "a woman in office clothes", "s_f_x_aa_officeworkermid_00"}, {"Dusty Moran", "a man in motocross clothes", "a_m_y_aa_motocrosscity_casual_mixed_mid_00"},
    {"Eli Banks", "a young man in hip-hop clothes", "a_m_y_aa_hiphop_casual_mixed_mid_00"}, {"Hank Dooley", "a man in work clothes", "s_m_x_aa_constructionworker_00"},
    {"Paula Reyes", "a woman dressed for the night", "a_f_y_aa_nightlife_casual_mixed_mid_00"}, {"Craig Sutter", "a man who looks like trouble", "a_m_x_aa_criminalcity_casual_mixed_mid_00"},
  }
  local WHY = {"did not come to court", "sold cars that belonged to others", "took the till of a shop along", "forged cheques", "broke into boats", "drove off after a crash", "sold houses twice", "took a whole truck of phones"}
  local NATURE = {{"gives up", 1}, {"runs", 1.35}, {"fights", 1.7}}      -- what they do, and what it is worth
  local HINT = {"Said to be tired of running.", "Said to be quick on their feet.", "Said to be dangerous."}
  local day = vh.store.get("office", nil)         -- {day, list = {{who, why, nature, pay, area, state}}}
  if type(day) ~= "table" or type(day.list) ~= "table" then day = nil end
  local stats = vh.store.get("caught", {})
  stats = {alive = tonumber(stats.alive) or 0, dead = tonumber(stats.dead) or 0, earned = tonumber(stats.earned) or 0}
  local taking = 0                                -- M.take looks for a place, until then at the latest
  local job                                       -- the one you are after: {i, t, at (where they really are), mark, circle, clues, q, state, since}

  local function save() vh.store.set("office", day) end
  -- The bail office works for the court: with a crime in your register it does not send you out (Record and court or Police Supremacy
  -- answer "may_ask" with "may"). Asked every 20 seconds and when the register changes. An answer older than 45 seconds counts for
  -- nothing: nobody keeps a register then, and everything is allowed.
  local may
  local function askMay() vh.emit("may_ask", {id = "bounty.office", from = "bounty", what = "Bail office", need = {grade = 2}}) end
  vh.on("may", function(_, v)
    if type(v) == "table" and v.id == "bounty.office" then may = {ok = v.ok ~= false, why = type(v.why) == "string" and v.why or "Your register says no", help = type(v.help) == "string" and v.help or nil, at = vh.ticks()} end
  end)
  vh.on("register_changed", function() vh.after(300, askMay) end)
  vh.every(20000, function() if not vh.paused() then askMay() end end)
  vh.after(1500, askMay)
  function M.barred()                             -- why the office does not take you, and what helps; nil: nothing in the way
    if may and not may.ok and vh.ticks() - may.at <= 45000 then return may.why, may.help end
  end
  function M.list()                               -- today's three; the day decides who, so a load brings the same ones
    local d = S.day()
    if day and day.day == d then return day.list end
    if job then return day and day.list or {} end      -- the hunt that runs is finished first
    local list = {}
    for i = 1, 3 do
      local nature = (d + i) % 3 + 1
      local base = 800 + (d * 7 + i * 131) % 8 * 100
      list[i] = {who = (d * 5 + i * 4 - 4) % #PEOPLE + 1, why = (d * 3 + i) % #WHY + 1, nature = nature, pay = math.min(2500, math.floor(base * NATURE[nature][2] / 50) * 50), state = "open"}
    end
    day = {day = d, list = list}
    save()
    H.log("the bail office looks for three people")
    return list
  end
  function M.name(t) return PEOPLE[t.who][1] end
  function M.text(t) return PEOPLE[t.who][2] .. " - " .. WHY[t.why] end
  function M.hint(t) return HINT[t.nature] end
  function M.job() return job end
  function M.stats() return stats end

  local found
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "bounty" and type(v.list) == "table" then found = v.list end end)
  local KNOWN = 380                                -- the game knows its roads about 400 m around you
  local function beside(r, deg) return (S.beside(r, nil, deg, 6.5)) end
  local function somewhere()                       -- a spot beside a road, 300 to 1500 m away; from a timer
    found = nil
    vh.emit("place_find", {["for"] = "bounty", kinds = {"food", "bar", "shop", "hotel", "parking", "sight"}, from = 350, to = 1500, most = 40})
    vh.wait(500)
    local me = S.me()
    if not me then return nil end
    local here = S.pos(me)
    for _ = 1, 14 do
      local p, real
      if found and #found > 0 then local f = found[math.random(#found)]; p, real = {x = f.x, y = f.y, z = tonumber(f.ground) or here.z}, true
      else local a, d = math.random() * 6.28, 300 + math.random() * 100; p = {x = here.x + math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z} end
      local r, deg = vh.road_near(p)
      if r and S.far(r, here) > 250 and S.far(r, here) < 2000 then return beside(r, deg) end
      if real and S.far(p, here) > KNOWN then p.open = true return p end      -- its road is looked for on the way there
    end
  end
  local function settle()                          -- near enough to know the road at that place
    local at = job.at
    local r, deg = vh.road_near({x = at.x, y = at.y, z = at.z})
    job.at = r and S.far(r, at) < 150 and beside(r, deg) or {x = at.x, y = at.y, z = at.z}
    H.log("their road is known, %.0f m on", S.far(job.at, at))
  end
  local function circle()                          -- the marker stands somewhere within the circle, never on the spot
    local a, off = math.random() * 6.28, job.circle * 0.6
    local p = {x = job.at.x + math.sin(a) * off, y = job.at.y + math.cos(a) * off, z = job.at.z}
    if job.mark then vh.marker_remove(job.mark) end
    job.mark = vh.marker_add(p, "objective")
    if job.mark then vh.marker_colour(job.mark, "orange") end
    job.shown = p
    vh.emit("guide_to", {name = M.name(job.t), x = p.x, y = p.y, z = p.z, from = "Bounty"})
  end
  local function close(state, text)
    if not job then return end
    local j = job
    job = nil
    if j.mark then vh.marker_remove(j.mark) end
    if j.ask then vh.note_close(j.ask) end
    if j.q then j.q.gone = nil; S.leave(j.q, state, state == "open" and "walk" or "stay") end
    vh.emit("guide_off", {from = "Bounty"})
    vh.task_line("hunt")
    j.t.state = state
    save()
    H.log("%s: %s", M.name(j.t), state)
    if text then vh.notify(text) end
  end
  function M.drop(why) close("open", why and "Bounty: " .. why or nil) end
  function M.take(i)
    local t = M.list()[i]
    if not t or t.state ~= "open" then return end
    if job then if job.i == i then return end M.drop() end
    if not S.free() or S.engaged() == "custody" then return vh.notify("Bounty: not now") end      -- nobody is sent out of a cell
    local no, help = M.barred()
    if no then return vh.notify("Bounty: the bail office does not send you out. " .. vh.translate(no) .. (help and ". " .. vh.translate(help) or "")) end
    if vh.ticks() < taking then return end         -- the place is looked for (half a second): a second press made a second marker that stayed
    taking = vh.ticks() + 3000
    vh.after(0, function()
      local at = somewhere()
      taking = 0
      if not at then return vh.notify("Bounty: nobody has seen them round here. Try it elsewhere") end
      if job then M.drop() end
      job = {i = i, t = t, at = at, circle = 120, clues = 0, state = "looking", since = vh.ticks(), asked = {}}
      t.area = S.area(at)
      save()
      circle()
      H.log("after %s, %.0f m away, %s", M.name(t), S.far(S.pos(S.me()), at), NATURE[t.nature][1])
      vh.note{kind = "info", title = M.name(t), text = string.format("%s - %s. Last seen: %s. Ask people there.", PEOPLE[t.who][2], WHY[t.why], t.area), amount = "$" .. S.wage(t.pay), seconds = 14}
    end)
  end

  -- ---------------------------------------------------------------- clues of passers-by
  local WAY = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"}
  local function answer(ped)
    if not job or job.state ~= "looking" or not S.alive(ped) then return end
    local j, p = job, S.pos(ped)
    j.asked[tostring(ped)] = true
    if j.ask then vh.note_close(j.ask); j.ask, j.askWho = nil, nil end
    local turn = math.floor(math.atan(j.at.x - p.x, j.at.y - p.y) / (math.pi / 4) + 0.5) % 8 + 1
    local knows = j.clues == 0 or math.random(100) <= 70      -- the first one always knows something
    if knows then
      j.clues = j.clues + 1
      j.circle = ({60, 30, 12})[j.clues]
      circle()
    end
    H.log("asked somebody: %s", knows and "clue " .. j.clues or "nothing")
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, S.me(), 4000, 0.0, 0.0, 0.0)
    vh.talk{ped = ped, name = "Passer-by", seconds = 12, options = {{id = "ok", text = "Thank you"}}, on_answer = function() end,
      text = knows and string.format("Yes, not long ago: %s. To the %s, about %d steps.", PEOPLE[j.t.who][2], WAY[turn], math.max(1, math.floor(S.far(p, j.at) / 7 + 0.5)) * 10) or "No, I have not seen anybody like that."}
  end
  local function askable(me, here)                 -- once a second: the nearest passer-by gets a prompt
    local best, bestD
    if job.clues < 3 and S.far(here, job.shown) < 250 and not S.car(me) then
      for _, p in ipairs(vh.nearby_people(5, 8)) do
        local d = S.far(S.pos(p), here)
        if d < (bestD or 3.5) and S.alive(p) and not job.asked[tostring(p)] and not (job.q and job.q.ped == p) and n("PED::IS_PED_HUMAN", p) and not S.car(p) and
          not (vh.has("story_person") and vh.story_person(p)) then best, bestD = p, d end
      end
    end
    local who = best and tostring(best)
    if who == job.askWho then return end
    if job.ask then vh.note_close(job.ask) end
    job.askWho, job.ask = who, best and vh.prompt{text = "Ask about " .. M.name(job.t), entity = best, radius = 3.5, on_use = function() vh.after(0, function() answer(best) end) end} or nil
  end

  -- ---------------------------------------------------------------- face to face
  local function paid(share, state)                -- exactly once: the job is over with it
    local t = job.t
    local sum = S.wage(math.floor(t.pay * share))
    local ok, why = H.book(sum, "Bail office", "wage")
    if state == "caught" then stats.alive = stats.alive + 1 else stats.dead = stats.dead + 1 end
    if ok then stats.earned = stats.earned + sum end
    vh.store.set("caught", stats)
    vh.emit("job_over", {from = "bounty", id = "target" .. job.i, title = "Bail office", pay = ok and sum or 0, good = state == "caught", stars = state == "caught" and 5 or 2, minutes = math.ceil((vh.ticks() - job.since) / 60000)})
    S.deed("hunt", {points = state == "caught" and 3 or -4, seen = "witness"})
    local name = M.name(t)
    close(state)
    vh.note{kind = "receipt", title = name, text = not ok and "Not paid: " .. tostring(why) or state == "caught" and "Alive. The bail office pays in full." or "Dead. The bail office pays 40 %.", amount = ok and "$" .. sum or nil}
  end
  local handing                                    -- somebody with their hands up: {q, who, at, state}
  local function give()                             -- they give up
    local q, t = job.q, job.t
    if q.prompt then S.offer(q) end
    job.q, q.gone = nil, nil
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, true)
    n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
    n("TASK::TASK_HANDS_UP", q.ped, -1, S.me(), -1, 0)
    handing = {q = q, who = tostring(q.ped), at = vh.ticks(), state = "asked"}
    vh.emit("suspect_ready", {who = handing.who, from = "bounty", mine = true, loose = false})
    H.log("%s gives up, the patrol car is asked", M.name(t))
    paid(1, "caught")
    if stats.alive % 4 == 0 then vh.emit("case_open", {id = "bounty", title = M.name(t)}) end      -- now and then there is more to it
  end
  local function letGo(how)
    if not handing then return end
    local x = handing
    handing = nil
    vh.emit("suspect_drop", {who = x.who})
    S.leave(x.q, how, how == "taken" and "stay" or "walk")
    H.log("the caught one: %s", how)
  end
  vh.on("suspect_state", function(_, v)
    if not handing or type(v) ~= "table" or v.who ~= handing.who then return end
    if v.state == "taken" then letGo("taken") elseif v.state == "refused" then letGo("refused") else handing.state = v.state end
  end)
  local function start(q)                          -- you speak to them, or aim at them
    if not job or job.q ~= q or job.state ~= "looking" then return end
    S.offer(q)
    S.still(q.ped)
    job.state = ({"gives", "runs", "fights"})[job.t.nature]
    job.startAt = vh.ticks()
    H.log("%s %s", M.name(job.t), NATURE[job.t.nature][1])
    if job.state == "gives" then return give() end
    if job.state == "runs" then n("TASK::TASK_FLEE_PED", q.ped, S.me(), 0, 0) vh.notify("Bounty: they run. Catch them, or aim at them")
    else n("TASK::TASK_COMBAT_PED", q.ped, S.me(), 0, 0, 0, 0) vh.notify("Bounty: they fight. Alive pays more") end
    if job.mark then vh.marker_remove(job.mark) end
    job.mark = vh.marker_add_for(q.ped, "objective")
    if job.mark then vh.marker_colour(job.mark, "red") end
  end
  function M.tick(me, now)                         -- twice a second
    if handing then
      if not S.alive(handing.q.ped) then letGo("dead")      -- and the patrol car need not come (until 2026-12-31 nobody told it)
      elseif handing.state == "asked" and now - handing.at > 1500 or now - handing.at > 240000 then letGo("walks")
      elseif S.far(S.pos(me), S.pos(handing.q.ped)) > 200 then letGo("walks") end
    end
    if not job then return end
    if vh.has("mission") and vh.mission() == true then return M.drop("a mission begins, the bail office waits") end
    local here = S.pos(me)
    if job.state == "looking" then
      if job.at.open and S.far(here, job.at) < KNOWN then settle() circle() end
      local d = S.far(here, job.at)
      if d < 90 then job.near = job.near or now end
      if not job.q and d < 90 and now - (job.tryAt or -1e9) > 4000 and (d > 30 or not S.seen(job.at) or now - job.near > 15000) then
        job.tryAt = now
        local mine = job
        local q, why = S.person{model = PEOPLE[job.t.who][3], at = job.at, heading = math.random() * 6.28, pose = "wait", name = M.name(job.t), text = "Stop them", radius = 4, on_use = start,
          gone = function(how) if job == mine then job.q = nil; if how == "dead" then paid(0.4, "dead") elseif job.state ~= "looking" then close("away", "Bounty: they got away") end end end}
        if q then job.q = q; n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true) else H.log("not there: %s", why) job.fails = (job.fails or 0) + 1; if job.fails > 6 then return M.drop("nobody there any more. Try it later") end end
      end
      if job.q and S.far(here, S.pos(job.q.ped)) < 25 and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), job.q.ped) then return start(job.q) end
      if d > 4000 then return M.drop("too far away, the trail is cold") end
      if now - (job.askAt or -1e9) >= 1000 then job.askAt = now askable(me, here) end
      vh.task_line("hunt", {left = M.name(job.t), mid = PEOPLE[job.t.who][2], right = H.metres(S.far(here, job.shown))})
      return
    end
    local q = job.q
    if not q then return end
    local p = S.pos(q.ped)
    local d = S.far(here, p)
    if n("ENTITY::IS_ENTITY_DEAD", q.ped) then q.gone = nil return paid(0.4, "dead") end
    local hurt = n("ENTITY::GET_ENTITY_HEALTH", q.ped) < 0.45 * n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false)
    local aimed = d < 20 and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), q.ped)
    if job.state == "runs" and now - job.startAt > 2500 and (d < 3 or aimed or hurt) or job.state == "fights" and hurt then return give() end
    if d > 110 or now - job.startAt > 180000 then q.gone = nil return close("away", "Bounty: they got away") end
    vh.task_line("hunt", {left = M.name(job.t), mid = job.state == "runs" and "runs" or "fights", right = H.metres(d), warn = d > 70})
  end
  function M.mark()                                -- for Enemy bars: who that is
    if job and job.q and job.state ~= "looking" and S.alive(job.q.ped) then vh.emit("marked_person", {from = "bounty", who = tostring(job.q.ped), name = M.name(job.t), kind = "target"}) end
  end
  function M.stop() letGo("walks") close("open") end
  function M.offers()                               -- for the part Work and the planner
    local no = M.barred()
    for i, t in ipairs(M.list()) do
      if t.state == "open" then
        vh.emit("job_offer", {from = "bounty", id = "target" .. i, title = "Bail office: " .. M.name(t), pay = S.wage(t.pay), minutes = 8, place = t.area, need = M.text(t), ok = job == nil and no == nil, why = job and "You are after somebody already" or no})
      end
    end
  end
  function M.forget() stats = {alive = 0, dead = 0, earned = 0}; vh.store.set("caught", stats) end
  return M
end
