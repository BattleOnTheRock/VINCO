-- City services, reporting a crime: what happened, and who you saw. A patrol car comes to you, the officer asks once more, and the result is
-- in your mail the next game day. Whether it is true is looked up in what this mod saw round you in the last two minutes: a fight, shots,
-- somebody badly hurt, a fire, and arrests and crimes the other parts tell of. Something you did yourself counts as a false report.
-- At the police station of Hamlet you can go in instead (stationroom.lua, inside.lua; in testing): an officer at the desk asks the same, and no
-- car comes. Does the game not let you in, it goes as everywhere.
--   true, and a good description   caught, more often the better you saw them
--   true, nobody described         noted, seldom solved
--   nothing happened there         a false report: $150, unless you take it back when the officer asks
-- The fine goes one way only: to Police Supremacy as an offence, else as a bill to Economy, else out of the wallet.

return function(vh, H)
  local n, cfg, S = H.n, H.cfg, H.S
  local function log(...) H.log(string.format(...)) end
  local FALSE, KEEP, PAUSE = 150, 8, 180000      -- dollars; reports in the list; ms between two reports
  local MEMORY, AROUND = 120000, 80              -- how long and how far round you something counts
  local WHAT = {                                 -- signs: what of the things seen makes it true
    {id = "hurt", text = "Somebody is hurt", signs = {hurt = true, fight = true, shots = true}},
    {id = "fight", text = "A fight", signs = {fight = true, hurt = true}},
    {id = "shots", text = "Shots were fired", signs = {shots = true, hurt = true}},
    {id = "theft", text = "A theft", signs = {theft = true, crime = true}},
    {id = "fire", text = "Somebody set a fire", signs = {fire = true}},
  }
  local WHO = {{id = "well", text = "I saw them well", chance = 75}, {id = "behind", text = "Only from behind", chance = 40}, {id = "nobody", text = "I saw nobody", chance = 12}}
  local saw = {}                                 -- the last things seen: {what, x, y, at, mine}
  local reports = {}                             -- {no, what, area, day, at, how = "caught"/"open"/"false"/"back", told}
  local last = 0
  local case, readyAt = nil, 0                   -- the report that runs: {what, who, at, area, truth, id, asked}
  local F = {WHAT = WHAT, WHO = WHO}

  local R = load(vh.read_file("stationroom.lua"), "=stationroom")()(vh, {n = n, S = S, I = load(vh.read_file("inside.lua"), "=inside")(), id = H.ID, log = H.log})
  F.room = R

  local function byId(list, id) for _, i in ipairs(list) do if i.id == id then return i end end end
  local function load_()
    reports = {}
    for _, r in ipairs(vh.store.get("reports", {}) or {}) do if type(r) == "table" and tonumber(r.day) and type(r.what) == "string" then reports[#reports + 1] = r end end
    last = tonumber(vh.store.get("reports.last", 0)) or 0
  end
  local function save() vh.store.set("reports", reports) vh.store.set("reports.last", last) end
  load_()
  local function note(what, at, mine)
    for _, s in ipairs(saw) do
      if s.what == what and s.mine == mine and H.flat(s, at) < 25 then s.at, s.x, s.y = vh.ticks(), at.x, at.y return end
    end
    if #saw >= 24 then table.remove(saw, 1) end
    saw[#saw + 1] = {what = what, x = at.x, y = at.y, at = vh.ticks(), mine = mine}
  end
  F.note = note

  -- What goes on round you: every four seconds, the twelve nearest people.
  function F.look()                              -- by its name so that a test need not wait for the next turn
    if not cfg.report or vh.has("paused") and vh.paused() then return end
    local me = H.me()
    if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
    local here = H.posOf(me)
    local mine = n("PED::IS_PED_SHOOTING", me) == true or n("PED::IS_PED_IN_MELEE_COMBAT", me) == true
    if mine then note("own", here, true) end
    for _, p in ipairs(vh.nearby_people and vh.nearby_people(60, 12) or {}) do
      local at
      local function put(what) at = at or H.posOf(p); note(what, at, mine) end
      if n("PED::IS_PED_SHOOTING", p) then put("shots") end
      if n("PED::IS_PED_IN_MELEE_COMBAT", p) then put("fight") end
      local h, most = n("ENTITY::GET_ENTITY_HEALTH", p) or 0, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 0
      if most > 0 and h < most * 0.4 then put("hurt") end
    end
    if (tonumber((n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", {x = here.x, y = here.y, z = here.z}, 40.0))) or 0) > 0 then note("fire", here, mine) end
  end
  vh.every(4000, F.look)
  vh.on("news", function(_, v)
    local me = H.me()
    if type(v) == "table" and v.kind == "crime" and v.from ~= H.ID and me and (v.area == nil or v.area == S.area()) then note("crime", H.posOf(me), false) end
  end)
  -- Is it true? "yes", "own" (you did it), "maybe" (something happened, but not that) or "no".
  local function truth(what, at)
    local other, own
    for _, s in ipairs(saw) do
      if vh.ticks() - s.at < MEMORY and H.flat(s, at) < AROUND then
        if s.what == "own" or s.mine then own = true
        elseif what.signs[s.what] then return "yes"
        else other = true end
      end
    end
    return own and "own" or other and "maybe" or "no"
  end
  function F.truth(id, at) return truth(byId(WHAT, id) or WHAT[1], at) end

  -- ---------------------------------------------------------------- the result
  local function finish(how)
    local c = case
    case = nil
    if not c then return end
    vh.task_line("report")
    if c.unit then
      local stays = (how == "caught" or how == "open") and c.ped and H.crews.alive(c.ped)
      if stays then S.pose(c.ped, "notes") end    -- he writes it down before he gets back into his car
      vh.after(stays and 9000 or 0, function() H.service.done(c.id) end)
    end
    if c.panel then vh.note_close(c.panel) end
    readyAt = vh.ticks() + PAUSE
    last = last + 1
    local r = {no = last, what = c.what.id, area = c.area, day = S.day(), at = S.minute(), how = how}
    table.insert(reports, 1, r)
    while #reports > KEEP do table.remove(reports) end
    save()
    log("report %d: %s in %s, truth %s, ends as %s", r.no, c.what.id, c.area, c.truth, how)
    if how == "back" then return vh.note{kind = "info", title = "Police", text = "You took your report back. Next time look twice."} end
    if how == "false" then
      local fine = S.cost(FALSE)
      vh.note{kind = "alarm", title = "Police", text = "Nobody else saw anything of the kind. A made-up report costs money.", amount = "$" .. fine}
      if H.runs("police-supremacy") then
        vh.emit("offence", {id = H.ID .. ":" .. r.no, from = H.ID, what = "false_report", grade = 1, seen = "officer", evidence = 70, fine = fine, area = c.area, day = r.day})
      else H.charge("False report", fine) end
      S.deed("false_report", {points = -2, seen = "officer", at = c.at})
      return
    end
    S.deed("report", {points = 1, seen = "officer", at = c.at})
    vh.note{kind = "info", title = "Police", text = "Your report is taken. You hear from the police tomorrow."}
  end
  local function decide(stick)                   -- the officer's question is answered
    local c = case
    if not c then return end
    if not stick then return finish("back") end
    if c.truth == "no" or c.truth == "own" then return finish("false") end
    finish(math.random(100) <= (c.truth == "yes" and c.who.chance or c.who.chance // 3) and "caught" or "open")
  end
  local function ask(ped)                        -- the officer beside you, or the dispatcher on the phone
    local c = case
    if not c or c.asked then return end
    c.asked = true
    local text = c.what.text .. (c.inside and ", over in " or ", here in ") .. c.area .. ". " .. (c.inside and (c.truth == "yes" and "Others have called about it. " or "Nobody else has called so far. ") or c.truth == "yes" and "We see the traces. " or "We see nothing of it so far. ") .. "Do you stand by your report?"
    local function answer(id, why)
      if case ~= c then return end
      c.panel = nil
      if id == nil and why ~= "closed" and why ~= "timeout" then return finish("back") end       -- a scene, or the person left: nothing is held against you
      decide(id == "yes")
    end
    local me = H.me()
    if me and n("PED::IS_PED_ON_FOOT", me) then
      c.panel = vh.talk{name = ped and "Officer" or "Police dispatcher", ped = ped, text = text, seconds = 40, on_answer = answer,
        options = {{id = "yes", text = "It happened as I said"}, {id = "no", text = "I was wrong"}}}
    else c.panel = vh.call{name = ped and "Officer" or "Police dispatcher", text = text, yes = "I stand by it", no = "I was wrong", seconds = 30, on_answer = answer} end
    if not c.panel then c.asked, c.tries = false, (c.tries or 0) + 1; if c.tries > 5 then finish("back") else vh.after(4000, function() if case == c then ask(ped) end end) end end
  end
  local function injured(at)                     -- the nearest one who is badly hurt, or nil
    local best, bestD
    for _, p in ipairs(vh.nearby_people and vh.nearby_people(60, 24) or {}) do
      local h, most = n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1)
      local q = H.posOf(p)
      if h > 0 and h / most < 0.5 and (not bestD or H.flat(q, at) < bestD) then best, bestD = q, H.flat(q, at) end
    end
    return best and {x = best.x, y = best.y, z = best.z} or nil
  end
  local function lineOf(c)                       -- once a second, until the officer stands before you
    if case ~= c then return end
    if c.asked or c.inside or not c.unit then return vh.task_line("report") end
    local u = c.unit.unit
    vh.task_line("report", {left = "Your report", mid = c.state == "coming" and "A patrol car is on its way" or c.state == "near" and "The officer gets out" or "The police come to you", right = c.state == "coming" and u and u.far and H.distText(u.far) or nil})
    vh.after(1000, function() lineOf(c) end)
  end
  function F.why()
    if not cfg.report then return "Switched off on the mod's page" end
    if case then return "Your report is being looked at" end
    if vh.ticks() < readyAt then return string.format("The police are busy, %d min", math.ceil((readyAt - vh.ticks()) / 60000)) end
    return H.busy()
  end
  function F.send(what, who, x)                  -- x: a visit in the station, the officer there takes it
    local why = F.why()
    if why then return H.say(why) end
    local at = x and x.back or H.posOf(H.me())
    local c = {inside = x ~= nil, what = byId(WHAT, what) or WHAT[1], who = byId(WHO, who) or WHO[1], at = {x = at.x, y = at.y, z = at.z}, area = S.area(at), start = vh.ticks()}
    c.truth, c.id = truth(c.what, at), "report" .. vh.ticks()
    case = c
    log("report: %s, %s, looked up: %s%s", c.what.id, c.who.id, c.truth, x and ", at the desk" or "")
    if x then return ask(x.q.ped) end
    H.say("your report is with the police. Stay where you are")
    if c.what.id == "hurt" then                   -- somebody lies there: the ambulance comes as well, and not only an officer with questions
      local lies = injured(c.at)
      if lies then H.service.send({id = "hurt" .. vh.ticks(), from = "City services", kind = "ambulance", at = lies}) end
    end
    vh.after(1000, function() lineOf(c) end)
    c.unit = H.service.send({id = c.id, from = "City services", kind = "patrol", at = c.at}, function(state, _, ped)
      if case ~= c then return end
      c.state = state
      c.ped = ped or c.ped
      if state == "working" then ask(ped)
      elseif state == "none" or state == "gone" then c.unit = nil; vh.after(3500, function() if case == c then ask() end end) end      -- by phone then
    end)
  end
  local function desk()                          -- from a timer: in, two questions, the officer's own one, out again. false: not in
    local x, why = R.open{name = "Desk officer", caption = "Police station", way = "prisoners", still = function() return cfg.report and cfg.inside end, gone = function() if case and case.inside then F.stop() end end}
    if not x then return why == R.STAYED end      -- you walked away: then nothing is asked at all
    local function pick(list, text, no)
      local options = {}
      for i, w in ipairs(list) do options[i] = {id = w.id, text = w.text} end
      options[#options + 1] = {id = "no", text = no}
      local id = R.ask(x, text, options, 40)
      return id ~= "no" and id or nil
    end
    local what = pick(WHAT, "Good day. What happened?", "Nothing, I was wrong here")
    local who = what and R.here() == x and pick(WHO, "Did you see who it was? A made-up report costs $" .. FALSE .. ".", "I would rather go")
    if who and R.here() == x and not x.closing then
      F.send(what, who, x)
      while case and case.inside and R.here() == x do vh.wait(200) end
    end
    vh.wait(300)
    R.close(x)
    return true
  end
  function F.start(place)                        -- without a phone: two questions. place: of the counter where you ask
    local why = F.why()
    if why then return H.say(why) end
    if place and cfg.inside and R.at(place, true) then
      local no = R.why()
      if not no then vh.after(0, function() if not desk() then F.start() end end) return end
      log("report: not inside, %s", no)
    end
    local options = {}
    for i, w in ipairs(WHAT) do options[i] = {id = w.id, text = w.text} end
    vh.decide{title = "Report a crime", text = "What happened?", note = "A made-up report costs $" .. FALSE .. ".", options = options, confirm = "Go on", cancel = "Hang up", on_answer = function(what)
      if not what then return end
      local more = {}
      for i, w in ipairs(WHO) do more[i] = {id = w.id, text = w.text} end
      vh.decide{title = "Report a crime", text = "Who was it?", options = more, confirm = "Report it", cancel = "Hang up", on_answer = function(who) if who then F.send(what, who) end end}
    end}
  end

  -- ---------------------------------------------------------------- the next day
  local LETTER = {
    caught = "They have been caught, thanks to what you saw. The city says thank you.",
    open = "We have looked into it and found nobody. The file stays open.",
  }
  function F.letters()                           -- once a minute, from eight in the morning
    if S.hour() < 8 or not S.me() then return end
    local today, changed = S.day(), false
    for _, r in ipairs(reports) do
      if not r.told and (r.how == "caught" or r.how == "open") and today ~= r.day then      -- ~=: another save may be older
        r.told, changed = true, true
        local w = byId(WHAT, r.what) or WHAT[1]
        if H.runs("phone") then vh.emit("mail", {from = H.ID, sender = "Police", subject = "Your report: " .. w.text, text = w.text .. " in " .. tostring(r.area) .. ". " .. LETTER[r.how]})
        else vh.note{kind = "info", title = "Police", text = LETTER[r.how]} end
        log("report %d: the letter says %s", r.no, r.how)
        if r.how == "caught" then S.deed("report_solved", {points = 3, seen = "officer", area = r.area}); S.news("An arrest after a tip from a passer-by", {kind = "police", area = r.area}) end
      end
    end
    if changed then save() end
  end
  vh.every(20000, F.letters)

  -- ---------------------------------------------------------------- the pages of the app: "report", "report:<what>", "reports"
  local STATE = {caught = {"solved", "good"}, open = {"open", "quiet"}, ["false"] = {"false report", "bad"}, back = {"taken back", "quiet"}}
  function F.page(path)
    if path == "reports" then
      local p = {title = "My reports"}
      for _, r in ipairs(reports) do
        local s = STATE[r.how] or STATE.open
        local wait = not r.told and (r.how == "caught" or r.how == "open")
        p[#p + 1] = {text = (byId(WHAT, r.what) or WHAT[1]).text, sub = tostring(r.area), right = wait and "being looked at" or s[1], tone = wait and "warn" or s[2]}
      end
      if #reports == 0 then p[1] = {kind = "text", text = "You have not reported anything yet."} end
      return p
    end
    local now = F.why()
    local seen = byId(WHAT, path:match("^report:(.+)$"))
    if seen then                                 -- the second page: who it was, and off it goes
      local p = {title = seen.text, {kind = "text", text = now or "A patrol car comes to where you stand, and the officer asks you once more.", tone = now and "warn" or nil}, {kind = "section", text = "Who was it?"}}
      for _, w in ipairs(WHO) do p[#p + 1] = {text = w.text, why = now, confirm = "Report this to the police? A made-up report costs $" .. FALSE .. ".", on = function() F.send(seen.id, w.id) end} end
      return p
    end
    local p = {title = "Report a crime", {kind = "text", text = now or "A patrol car comes to where you stand, and the officer asks you once more.", tone = now and "warn" or nil}, {kind = "section", text = "What happened?"}}
    for _, w in ipairs(WHAT) do p[#p + 1] = {text = w.text, why = now, open = "report:" .. w.id} end
    p[#p + 1] = {text = "My reports", right = tostring(#reports), open = "reports"}
    return p
  end
  -- Who vouches for you ("vouch_ask" of the register, of permits and of the court; in testing): two of your reports of the last 30 days led
  -- to an arrest and none was made up, and the police station gives its word. -> how many led to an arrest, and whether it does
  local DAYS, LEAST = 30, 2
  function F.word()
    local today, good = S.day(), 0
    for _, r in ipairs(reports) do
      local ago = today - (tonumber(r.day) or today)
      if ago >= 0 and ago <= DAYS then
        if r.how == "false" then return 0, false end
        if r.how == "caught" and r.told then good = good + 1 end
      end
    end
    return good, good >= LEAST
  end
  vh.on("vouch_ask", function(_, v)
    if type(v) ~= "table" or v.id == nil or not cfg.report or cfg.vouch == false then return end
    local good, yes = F.word()
    if yes then vh.emit("vouch", {id = v.id, list = {{name = "The police station", from = H.ID, trust = math.min(90, 50 + 10 * good)}}}) end
  end)
  function F.text()
    local good, yes = F.word()
    local word = yes and ", the station gives its word for you" or ""
    if not case then return #reports > 0 and #reports .. " so far" .. word or "none" end
    return case.asked and "the police ask you" or case.state == "coming" and "a patrol car is on its way" or "with the police"
  end
  function F.case() return case end
  function F.halt(other) if other then R.drop("the game was loaded") else R.stop() end end      -- the mod is switched off; OTHER: another save was loaded, and it says where you are
  function F.stop() local c = case; case = nil; if c and c.panel then vh.note_close(c.panel) end if c then readyAt = 0 end end
  return F
end
