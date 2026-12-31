-- Crime scene: where something bad has happened the police close the place off. Two officers put barriers across the road, one line after the
-- other, and turn the cars back. Forensics comes and goes from trace to trace. At night floodlights stand there. People stop and look, now and then
-- one of them makes trouble, and the television asks questions. After some minutes, or when you come back hours later, the road is opened again.
--   road.lua     how wide the road is, the barriers, and the cars that have to turn round
--   trace.lua    what forensics finds, the light, the result a day or more later, candles for whoever died there
--   people.lua   who looks on, who makes trouble, the officer you can talk to, the press
-- The officers, forensics and the press are vehicles with a crew of City services ("service_ask", kinds "cordon", "forensics", "press"): without
-- that part nothing is closed off. An officer who secured the place for "incident_*" stays for this.
--   it begins    "incident_state": violence with somebody badly hurt, or a fire somebody lit, once it is safe; "crime_scene_ask" of another
--                mod; and what you did yourself (an "offence" of the worst grade, violent), when nobody looks for you any more
--   its state    "closing" > "closed" > "opening" > "over", or "none" with why. Far away it sleeps: the things go, and it stands there again when you
--                come back in time. A scene that sleeps is kept in the store, so a load does not end it
--   the gate     an ambulance, a fire engine or a crew that wants to pass: the officer takes the barriers of that line away, and puts them back
--   an accident  a bad one closes the road as well, without forensics, until everybody is helped
--   the tape     whoever is behind it is asked to go, twice, and then it is an offence. On duty you may be there
-- In testing: written and tried outside the game. Nobody has seen yet how the barriers stand, how the drivers turn and how bright the light is.
-- Built-in part of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. No code taken from anybody.
local ID = "crime-scene"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local cfg = {on = true, own = true, crash = true, minutes = 6, stays = 8, found = 30, road = true, forensics = true, light = true, bright = 50, lookers = 3, trouble = 2, press = true, interview = true, rules = true, notes = true, shrine = true, traces = true}
local st = vh.store.get("scene", {})
if type(st) ~= "table" then st = {} end
if type(st.open) ~= "table" then st.open = {} end
local FAR, SLEEP, WAKE = 180, 195, 160            -- metres: too far to begin; the things go (stage.lua takes them away at 200); they stand again
-- cfg.stays: hours of the game a place stays closed while you are away; cfg.found: seconds after your deed until somebody finds it
local KIND = {murder = "Somebody was killed", shooting = "Shots were fired", robbery = "A robbery", arson = "A fire that was lit", hit_and_run = "Run over and left behind", assault = "Somebody was beaten", accident = "A bad accident"}
local sc                                         -- the scene: {id, from, kind, at, dead, hurt, plan, state, cordon, forensics, press, traces, sets, guilty, ...}
local wakeAt = 0                                 -- not tried again before this
local pending                                    -- what you did, and nobody has found yet: {at, id, minute, since, gun, mask, picked}
local X, road, trace, people
local count = 0

local function log(text, ...) vh.log(ID .. ": " .. string.format(text, ...)) end
local function n(...) return X.n(...) end
local function save() vh.store.set("scene", st) end
local function money(v) return "$" .. tostring(math.floor(v + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "") end
local function near() local me = S.me() return me and sc and S.far(S.pos(me), sc.at) or 9999 end
local function clean(p) return type(p) == "table" and tonumber(p.x) and tonumber(p.y) and {x = p.x + 0.0, y = p.y + 0.0, z = (tonumber(p.z) or 0) + 0.0} or nil end
local function whole(v, most) return math.max(0, math.min(most, math.floor(tonumber(v) or 0))) end
local function inMission() return vh.has("mission") and vh.mission() ~= false end
local function whoNow()                          -- which of the two is played: what one of them did is not the other one's doing
  local me = S.me()
  local name = me and string.lower(tostring(vh.model_name(vh.model_key(me) or 0) or "")) or ""
  return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
end
local function mine(s) local g = s and s.guilty return g ~= nil and (g.who == nil or g.who == whoNow()) end      -- your doing, and you are the one who is played

-- ---------------------------------------------------------------- who is who
local kinds, wheels, duty = {}, {}, {}
local function named(e, list, words)
  local key = vh.model_key(e)
  if not key then return false end
  if list[key] == nil then
    local name = string.lower(vh.model_name(key) or "")
    list[key] = false
    for _, w in ipairs(words) do if name:find(w, 1, true) then list[key] = true end end
  end
  return list[key]
end
local officer = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
local function isCop(p) return officer(p) or named(p, kinds, {"police", "copsc", "mmcops", "tactical", "swat", "_emt_", "firefight", "medicalstaff"}) end
local function service(v) return named(v, wheels, {"polic", "sheriff", "ambulance", "firetruk", "brigade", "riot"}) end
vh.on("duty_role", function(_, v) if type(v) == "table" and type(v.role) == "string" then duty[v.role] = v.on ~= false and vh.ticks() or nil end end)
local function onDuty(role)
  if role then return duty[role] ~= nil and vh.ticks() - duty[role] < 10000 end
  return onDuty("police") or onDuty("fire") or onDuty("medic")
end
local function member(job, i)                    -- somebody of a crew of City services: it gives their names, the game shows who stands around
  local key = job and job.crew and job.crew[i]
  if not key then return nil end
  job.peds = job.peds or {}
  local p = job.peds[i]
  if p and tostring(p) == key and S.there(p) then return p end
  for _, q in ipairs(vh.nearby_people(120, 48)) do if tostring(q) == key then job.peds[i] = q return q end end
end

-- ---------------------------------------------------------------- what the others hear
local function lineText()
  if sc.state == "closing" then return sc.cordon and sc.cordon.state == "working" and "The police are closing the road" or "The police are on their way" end
  if sc.state == "opening" then return "The road is opened again" end
  if sc.forensics and sc.forensics.state == "working" then return "Forensics is at work" end
  if sc.kind == "accident" then return "Closed until everybody is helped" end
  return "Closed off by the police"
end
local function tell(why)
  if not sc then return end
  sc.saidAt = vh.ticks()
  vh.emit("crime_scene", {id = sc.id, from = ID, kind = sc.kind, at = {x = sc.at.x, y = sc.at.y, z = sc.at.z}, reach = sc.plan.reach, state = sc.state, why = why, dead = sc.dead, hurt = sc.hurt,
    area = sc.area, day = sc.day, finds = trace.count(sc), solved = sc.solved == true, text = lineText()})
end
local function quiet() if near() < 120 then vh.emit("event_running", {id = ID}) end end      -- Street life and City traffic begin nothing beside it
local function roadSays(on)
  if not sc.plan.lines or not cfg.road or (sc.roadOn or false) == on then return end
  sc.roadOn = on
  vh.emit("road_closed", {id = sc.id, from = ID, on = on, at = {x = sc.at.x, y = sc.at.y, z = sc.at.z}, reach = sc.plan.reach, text = on and "The police have closed the road" or "The road is open again"})
end
local function quote(who, answer, text)          -- somebody said this to the press
  if not sc then return end
  vh.emit("crime_scene_quote", {id = sc.id, from = ID, who = who, answer = answer, text = text, area = sc.area, day = S.day()})
  log("the press hears (%s, %s): %s", who, tostring(answer), text)
end
local function order(i, to, look, pose, key) if sc.cordon then vh.emit("service_order", {id = sc.cordon.id, n = i, to = to, look = look, pose = pose, key = key}) end end
local function post(s, i) local to, look = road.post(s.plan, i) order(i, to, look, s.plan.lines and s.state ~= "opening" and i == 1 and "flagger" or "police", "post") end

-- ---------------------------------------------------------------- putting it up, and taking it away
local function lay(s, what)                      -- one piece, from a timer
  if s.laid[what] then return end
  s.laid[what] = "now"
  vh.after(0, function()
    local set = sc == s and road.lay(s.plan, what)
    if not set then s.laid[what] = "no" return end
    if sc ~= s or s.asleep then return S.strike(set) end
    s.sets[#s.sets + 1] = set
    s.laid[what], s.line[what] = "yes", set
    log("%s stands: %d things", tostring(what), #set)
  end)
end
local function strike(s)
  for _, set in ipairs(s.sets) do S.strike(set) end
  if s.lamp then S.strike(s.lamp) end
  s.sets, s.lamp, s.lit, s.laid, s.line = {}, nil, nil, {}, {}
end
local function gate(now)                         -- somebody comes who may pass
  local want = road.passing(sc.plan, now)
  for i = 1, 2 do
    if want[i] then
      sc.wantAt[i] = now
      if sc.laid[i] == "yes" then
        for k, set in ipairs(sc.sets) do if set == sc.line[i] then table.remove(sc.sets, k) break end end
        S.strike(sc.line[i])
        sc.laid[i], sc.line[i], sc.gates = "open", nil, (sc.gates or 0) + 1
        local to, look = road.post(sc.plan, i)
        order(i, to, look, "flagger", "post")
        log("line %d opens for somebody who may pass", i)
      end
    elseif sc.laid[i] == "open" and now - (sc.wantAt[i] or 0) > 3000 then
      sc.laid[i] = nil
      lay(sc, i)
    end
  end
end
local ROLES = {"cordon", "forensics", "press"}
local function send(role, v)
  count = count + 1
  v.id, v.from, v.kind, v.at, v.text = ID .. ":" .. role .. ":" .. count, ID, role, sc.at, "the crime scene"
  sc[role] = {id = v.id, state = "called", since = vh.ticks()}
  vh.emit("service_ask", v)
end
local function sendHome(s) for _, role in ipairs(ROLES) do local job = s[role] if job and job.state ~= "gone" and job.state ~= "none" then vh.emit("service_done", {id = job.id}) end s[role] = nil end end
local function unmark(s) if s.mark then vh.marker_remove(s.mark) s.mark = nil end end
local function sleep(s)                          -- you are far away: what has to be kept, and nothing stands there
  local found = {}
  for i, f in ipairs(s.traces or {}) do found[i] = {what = f.what, text = f.text, points = f.points, x = f.at.x, y = f.at.y, z = f.at.z, found = f.found == true or nil} end
  st.asleep = {id = s.id, from = s.from, kind = s.kind, x = s.at.x, y = s.at.y, z = s.at.z, dead = s.dead, hurt = s.hurt, area = s.area, day = s.day, till = s.till, mine = s.mine, guilty = s.guilty, spoilt = s.spoilt, solved = s.solved, traces = found}
  save()
end
local function finish(why, state)                -- the one way out
  local s = sc
  if not s then return end
  trace.out()
  people.free()
  road.free()
  roadSays(false)
  sendHome(s)
  strike(s)
  unmark(s)
  if state ~= "asleep" then s.state = state or "over" end      -- asleep: it goes on without you, so it is still closed for the others
  local cars = select(2, road.count())
  tell(why)
  sc = nil
  st.asleep = nil
  if s.state == "none" and (s.guilty or s.back) then wakeAt = vh.ticks() + 60000 sleep(s) end      -- nobody was free: it is not forgotten
  if s.state == "over" and cfg.traces and trace.count(s) > 0 then trace.close(s) end
  save()
  log("%s over after %.0f s: %s. %d cars turned, %d finds%s", s.id, (vh.ticks() - s.since) / 1000, tostring(why), cars, trace.count(s), s.frames and string.format(", light in %d pictures, %d missed", s.frames, s.missed or 0) or "")
end

-- ---------------------------------------------------------------- beginning
local function runs(part) return vh.better == nil or vh.better.running(part) == true end
local function whyNot(at)
  local me = S.me()
  if not cfg.on then return "it is switched off" end
  if not me or not S.alive(me) then return "not now" end
  if vh.has("mission") and vh.mission() ~= false then return "a mission runs" end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "the police are after you" end
  if not runs("city-services") then return "it needs City services" end
  if sc then return "another place is closed off already" end
  if not at then return "nobody knows where" end
end
-- O: {id, from, kind, at, dead, hurt, mine, guilty = {id, gun, mask, picked}, traces, till, back = it stood there before}
local function open(o)
  local no = whyNot(o.at)
  if no then log("%s from %s: %s", tostring(o.kind), tostring(o.from), no) return nil, no end
  if S.far(S.pos(S.me()), o.at) > FAR then return nil, "that is too far away" end
  sc = {id = tostring(o.id), from = o.from, kind = KIND[o.kind] and o.kind or "assault", at = {x = o.at.x, y = o.at.y, z = o.at.z}, dead = whole(o.dead, 9), hurt = whole(o.hurt, 9), mine = o.mine == true, guilty = o.guilty,
    area = o.area or S.area(o.at), day = o.day or S.day(), till = o.till or S.minute() + cfg.stays * 60, since = vh.ticks(), state = "closing", sets = {}, laid = {}, line = {}, wantAt = {}, follows = o.follows, met = {}, spoilt = o.spoilt, solved = o.solved, traces = o.traces, back = o.back}
  sc.plan = road.plan(sc.at)
  if not cfg.road then sc.plan.lines, sc.plan.reach = nil, 7 end
  road.start()
  if sc.kind == "accident" then sc.traces, sc.noForensics = {}, true end
  trace.make(sc)
  people.roll(sc)
  st.asleep = nil
  save()
  log("%s from %s at %.0f, %.0f: %s, dead %d, hurt %d, road %s%s", sc.kind, tostring(sc.from), sc.at.x, sc.at.y, sc.id, sc.dead, sc.hurt,
    sc.plan.lines and string.format("%.1f and %.1f m wide", sc.plan.lines[1].half * 2, sc.plan.lines[2].half * 2) or "none", sc.guilty and ", your doing" or "")
  send("cordon", {stay = 1200, park = 20, parked = o.back and road.across(sc.plan) or nil})
  if sc then tell(o.back and "you come back" or nil) end
  return sc
end
local function openUp(why)
  if not sc or sc.state == "opening" then return end
  sc.state, sc.openAt, sc.why = "opening", vh.ticks(), why
  trace.out()
  people.free()
  for _, role in ipairs({"forensics", "press"}) do local job = sc[role] if job then vh.emit("service_done", {id = job.id}) end end
  for i = 1, 2 do local to, look = road.post(sc.plan, i) order(i, to, look, "box_up", "open" .. i) end
  tell(why)
end

vh.on("service_state", function(_, v)
  if type(v) ~= "table" or not sc then return end
  for _, role in ipairs(ROLES) do
    local job = sc[role]
    if job and job.id == v.id then
      job.state, job.crew = v.state, v.crew or job.crew
      log("%s: %s%s", role, tostring(v.state), v.text and " (" .. tostring(v.text) .. ")" or "")
      if role == "cordon" then
        if v.state == "none" then return finish("no police: " .. tostring(v.text), "none") end
        if v.state == "gone" then return finish(sc.state == "opening" and (sc.why or "done") or "the officers are gone") end
        if v.state == "working" then             -- each goes to one line, and puts it up there
          for i = 1, 2 do local to = road.post(sc.plan, i) order(i, to, sc.plan.lines and sc.plan.lines[i].at or sc.at, "box_down", "line" .. i) end
          sc.layAt = vh.ticks()
          tell()
        end
      elseif v.state == "gone" or v.state == "none" then job.over = true end
      return
    end
  end
end)
vh.on("service_at", function(_, v)
  if type(v) ~= "table" or not sc then return end
  if sc.forensics and v.id == sc.forensics.id then return trace.at(sc, v) end
  if not sc.cordon or v.id ~= sc.cordon.id then return end
  local i = type(v.key) == "string" and tonumber(v.key:match("^line(%d)$"))
  if i then sc.ready = sc.ready or {} sc.ready[i] = true end
  people.at(sc, v)
end)

-- ---------------------------------------------------------------- the course of it, once a second
local function warnDriver(now)                   -- you drive towards it
  local me = S.me()
  if sc.toldRoad or not me or not S.car(me) or not sc.plan.lines or not cfg.notes or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", S.car(me), -1) ~= me then return end
  local d = near()
  if d < 110 and d > 25 then sc.toldRoad = now vh.note{kind = "info", title = "Road closed", text = "The police have closed the road ahead. Turn round, or leave the car before the barrier."} end
end
local function closing(now)
  if not sc.layAt then
    if now - sc.since > 240000 then finish("the police did not come", "none") end
    return
  end
  local wait = now - sc.layAt
  if cfg.road then road.traffic(sc.plan, now, false) end
  for i = 1, 2 do                                -- a line goes up when its officer is there, or when it takes too long
    local which = sc.plan.lines and i or i == 1 and "ring" or nil
    if which and (sc.ready and sc.ready[i] or wait > 40000 or sc.back) and not sc.laid[which] and (wait > 14000 or sc.back or not road.busy(sc.plan)) then lay(sc, which) post(sc, i) end
  end
  if not sc.plan.lines and sc.laid.ring and not sc.sentTwo then sc.sentTwo = true post(sc, 2) end
  local all = sc.plan.lines and sc.laid[1] and sc.laid[2] and sc.laid[1] ~= "now" and sc.laid[2] ~= "now" or not sc.plan.lines and sc.laid.ring and sc.laid.ring ~= "now"
  if not all then return end
  sc.state, sc.closedAt = "closed", now
  if sc.plan.lines then lay(sc, "warn") vh.after(1500, function() if sc and sc.state == "closed" then lay(sc, "ring") end end) end
  roadSays(true)
  local me = S.me()
  if me and road.inside(sc.plan, S.pos(me)) then sc.grace = now + 25000 end      -- you were there before the tape was
  if vh.has("marker_add") then
    sc.mark = vh.marker_add(sc.at, "own")
    if sc.mark then vh.marker_colour(sc.mark, "light_blue") end
  end
  log("closed after %.0f s", (now - sc.since) / 1000)
  tell()
end
local function closed(now)
  local since = now - sc.closedAt
  if cfg.road then road.traffic(sc.plan, now, true) gate(now) end
  if cfg.forensics and not sc.noForensics and not sc.forensics and since > 8000 then send("forensics", {stay = 600, park = sc.plan.lines and 24 or 14}) end
  if cfg.press and not sc.press and since > 30000 and not sc.noPress then
    if sc.dead > 0 and math.random() < 0.8 or math.random() < 0.45 then send("press", {stay = 240, park = sc.plan.lines and 28 or 18}) else sc.noPress = true end
  end
  if cfg.light and trace.dark() then trace.stand(sc) end
  local job = sc.forensics
  if job and job.state == "working" and not job.done and trace.tick(sc, now) then
    job.done = true
    vh.emit("service_done", {id = job.id})
    log("forensics is done: %d finds, %d points", trace.count(sc), trace.sum(sc))
  end
  if job and job.over and not job.done or not cfg.forensics then   -- nobody came: the officers write down what they see
    sc.look = sc.look or now + 40000
    if now > sc.look then sc.look = now + 40000 for i = 1, 2 do if sc.traces[i] and not sc.traces[i].found then trace.found(sc, i, "the officers") break end end end
  end
  if sc.follows then                             -- an accident: until the others are done
    if sc.helped and now - sc.helped > 15000 or since > 900000 then openUp("everybody is helped") end
    return
  end
  local busy = job and not job.over and not job.done
  if since > cfg.minutes * 60000 and not busy or since > 900000 or S.minute() > sc.till then openUp("the work is done") end
end
local function opening(now)
  if now - sc.openAt < 6000 then return end
  if not sc.struck then
    sc.struck = true
    strike(sc)
    road.free()
    roadSays(false)
    sendHome({cordon = sc.cordon})
    sc.goneAt = now
  end
  if now - sc.goneAt > 40000 then finish(sc.why or "done") end
end

-- ---------------------------------------------------------------- you and the tape
local tape = {said = 0, at = 0}
local function tickTape(now)
  local me = S.me()
  if not cfg.rules or not me or sc.state ~= "closed" or sc.follows and sc.mine or onDuty() or S.engaged() == "hospital" or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then tape.said = 0 return end
  local inside, wheel = road.inside(sc.plan, S.pos(me)), S.car(me)
  if not inside then if tape.said > 0 and now - tape.at > 60000 then tape.said = 0 end return end
  if sc.grace then
    if not sc.asked then sc.asked = true vh.note{kind = "info", title = "Officer", text = "We are closing the road here. Please walk to the other side of the barriers."} end
    if now < sc.grace then return end
    sc.grace = nil
  end
  local cop = member(sc.cordon, 1)
  if tape.said == 0 then
    tape.said, tape.at = 1, now
    if cop then vh.say(cop, "go_away") end
    vh.note{kind = "alarm", title = "Officer", text = sc.follows and "Stop! People are being helped here. Go back behind the tape." or "Stop! This is a crime scene. Go back behind the tape."}
  elseif now - tape.at > (wheel and 5000 or 9000) then
    tape.said, tape.at = tape.said + 1, now
    if tape.said == 2 then vh.note{kind = "alarm", title = "Officer", text = "Last warning. Out of here, now."} if cop then vh.say(cop, "go_away") end return end
    if tape.said > 3 then return end
    local worse = not sc.follows and (wheel ~= nil or S.far(S.pos(me), sc.at) < 4)
    local fine = S.cost(worse and 400 or 120)
    local alone, paid = not (runs("police-supremacy") or runs("court")), 0      -- nobody else collects a fine: it is taken here, from what you have on you
    if alone then
      paid = math.floor(math.min(fine, vh.cash() or 0))
      if paid < 1 or vh.cash_take(paid, "A fine") ~= true then paid = 0 end
    end
    sc.spoilt = (sc.spoilt or 0) + (worse and 10 or 0)
    vh.emit("offence", {id = sc.id .. ":tape" .. S.minute(), from = ID, what = worse and "Disturbing a crime scene" or "Crossing a police line", grade = worse and 2 or 1, seen = "officer", evidence = 80, who = "you", fine = fine,
      due = alone and fine - paid or nil, area = sc.area, day = S.day()})
    S.deed("tape", {points = -2, seen = "officer"})
    if alone and paid < 1 then vh.note{kind = "error", title = "Officer", text = "You have no money on you. Now go."}      -- it says that it costs only when it does
    else vh.note{kind = "error", title = "Officer", text = "That costs you something. And now go.", amount = money(alone and paid or fine)} end
    log("you stayed behind the tape: %s", worse and "a matter of grade 2" or "a fine")
  end
end

-- ---------------------------------------------------------------- what you did yourself
local shot                                       -- where you last fired: {at, ticks}
vh.on("offence", function(_, v)
  if type(v) ~= "table" or v.from == ID or v.violent ~= true or (tonumber(v.grade) or 0) < 3 or not cfg.own then return end
  local me = S.me()
  if not me or onDuty("police") or inMission() then return end      -- what a mission asks of you is no matter for forensics
  local at = shot and vh.ticks() - shot.ticks < 60000 and shot.at or S.pos(me)
  local what = type(v.what) == "string" and v.what or ""
  -- The same matter again: it got worse, or others of the same pursuit went into it. How many lie there stands in its words, not in how often it
  -- is told: until 2026-12-31 one death told twice was two, and an officer attacked first and killed then lay in no scene.
  if pending and pending.id == v.id then
    pending.kill, pending.gun, pending.many = pending.kill or what:find("kill", 1, true) ~= nil, pending.gun or v.gun == true or nil, pending.many or what:find("several", 1, true) ~= nil
    return
  end
  if sc and S.far(sc.at, at) < 60 then return end
  local wears = vh.has("outfit") and vh.outfit(me)
  pending = {at = clean(at), id = v.id, minute = S.minute(), since = vh.ticks(), gun = v.gun == true or nil, mask = wears and wears.mask == true or nil, kill = what:find("kill", 1, true) ~= nil, many = what:find("several", 1, true) ~= nil, who = whoNow()}
  log("something you did: %s, at %.0f, %.0f", tostring(v.what), at.x, at.y)
end)
local function unpick() if pending and pending.prompt then vh.note_close(pending.prompt) pending.prompt = nil end end
local function tickOwn(now)
  local me = S.me()
  if me and n("PED::IS_PED_SHOOTING", me) == true then shot = {at = S.pos(me), ticks = now} end
  local p = pending
  if not p then return end
  if S.minute() - p.minute > 360 or not cfg.own then unpick() pending = nil return end
  if not me or not S.free() or sc then return unpick() end
  local d = S.far(S.pos(me), p.at)
  if p.gun and not p.picked and d < 4 and not S.car(me) and vh.has("prompt") then
    p.prompt = p.prompt or vh.prompt{text = "Pick up the cartridge cases", at = p.at, radius = 4, on_use = function()
      unpick()
      p.picked = true
      S.pose(me, "inspect")
      vh.after(3500, function() S.still(me) vh.note{kind = "info", title = "Cartridge cases", text = "All of them, as far as you can see. The ground still shows where you knelt."} end)
      log("you picked up the cartridge cases")
    end}
  elseif p.prompt then unpick() end
  if now - p.since < cfg.found * 1000 then return end
  local o = {id = ID .. ":own:" .. tostring(p.id), from = ID, kind = p.kill and "murder" or p.gun and "shooting" or "assault", at = p.at, dead = p.kill and (p.many and 2 or 1) or 0, hurt = p.kill and 0 or 1, mine = true,
    guilty = {id = p.id, gun = p.gun, mask = p.mask, picked = p.picked, who = p.who}}
  if d > FAR - 20 then                           -- nobody sees them come: it is closed when you pass there again
    unpick()
    pending = nil
    st.asleep = {id = o.id, from = ID, kind = o.kind, x = p.at.x, y = p.at.y, z = p.at.z, dead = o.dead, hurt = o.hurt, area = S.area(p.at), day = S.day(), till = S.minute() + cfg.stays * 60, mine = true, guilty = o.guilty}
    save()
    log("it is found while you are away")
  elseif d > 30 or now - p.since > 90000 then unpick() if open(o) then pending = nil else p.since = now end end
end
local function wake()                            -- a place that was closed when you left
  local a = st.asleep
  if type(a) ~= "table" or sc then return end
  if S.minute() > (tonumber(a.till) or 0) then
    st.asleep = nil                              -- it is all done by now
    local gone = {id = a.id, kind = a.kind, area = a.area, at = clean(a), dead = whole(a.dead, 9), guilty = type(a.guilty) == "table" and a.guilty or nil, spoilt = tonumber(a.spoilt), traces = {}, plan = {reach = 7}}
    gone.at = gone.at or {x = 0, y = 0, z = 0}
    if type(a.traces) == "table" and #a.traces > 0 then for i, f in ipairs(a.traces) do gone.traces[i] = {what = f.what, text = f.text, points = tonumber(f.points) or 0, found = true} end
    else gone.traces = nil trace.make(gone) for _, f in ipairs(gone.traces) do f.found = true end end
    if cfg.traces then trace.close(gone) end
    save()
    return
  end
  local me = S.me()
  local at = me and clean(a)
  if not at or vh.ticks() < wakeAt or S.far(S.pos(me), at) > WAKE or not S.free() or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return end
  wakeAt = vh.ticks() + 30000
  local traces
  if type(a.traces) == "table" and #a.traces > 0 then traces = {} for i, f in ipairs(a.traces) do traces[i] = {what = f.what, text = f.text, points = tonumber(f.points) or 0, at = clean(f) or at, found = f.found == true or nil} end end
  open{id = a.id, from = a.from, kind = a.kind, at = at, dead = a.dead, hurt = a.hurt, area = a.area, day = a.day, till = a.till, mine = a.mine, guilty = type(a.guilty) == "table" and a.guilty or nil, spoilt = a.spoilt, solved = a.solved, traces = traces, back = S.far(S.pos(me), at) > 90}
end

local function tick()
  if vh.has("paused") and vh.paused() then return end
  local now = vh.ticks()
  tickOwn(now)
  if not sc then
    wake()
    if inMission() then return end               -- a result and the candles wait until the mission is over
    trace.results()
    return trace.shrine()
  end
  local me = S.me()
  if not me then return end                      -- nobody is there, as while the game loads: nothing is ended and nothing written
  if not S.alive(me) then return finish("you are down") end
  if inMission() then return finish("a mission runs") end
  if not cfg.on then return finish("switched off") end
  if near() > SLEEP then
    local s = sc
    if s.state == "opening" then return finish("done") end
    finish("you are far away", "asleep")
    return not s.follows and sleep(s)
  end
  if sc.state == "closing" then closing(now) elseif sc.state == "closed" then closed(now) else opening(now) end
  if not sc then return end
  warnDriver(now)
  tickTape(now)
  if sc.state ~= "opening" then people.tick(sc, now) end
  if now - (sc.saidAt or 0) > 3000 and near() < 150 then tell() quiet() end
end

-- ---------------------------------------------------------------- who asks for it
vh.on("crime_scene_ask", function(_, v)
  if type(v) ~= "table" or v.from == ID or type(v.id) ~= "string" and type(v.id) ~= "number" then return end
  local at = clean(v.at)
  local function no(why) vh.emit("crime_scene", {id = v.id, from = ID, kind = v.kind, at = at, state = "none", why = why, dead = whole(v.dead, 9), hurt = whole(v.hurt, 9), finds = 0, solved = false, day = S.day()}) end
  if sc and at and S.far(sc.at, at) < 60 then      -- the same place, told by somebody else: the worse of both
    sc.dead, sc.hurt, sc.mine = math.max(sc.dead, whole(v.dead, 9)), math.max(sc.hurt, whole(v.hurt, 9)), sc.mine or v.mine == true
    log("%s from %s belongs to it", tostring(v.kind), tostring(v.from))
    return tell()
  end
  if whole(v.dead, 9) + whole(v.hurt, 9) == 0 and v.kind ~= "robbery" and v.kind ~= "arson" then return no("nothing bad enough") end
  local g
  if pending and at and S.far(pending.at, at) < 60 then g = {id = pending.id, gun = pending.gun, mask = pending.mask, picked = pending.picked, who = pending.who} end
  local s, why = open{id = v.id, from = tostring(v.from or "a mod"):sub(1, 40), kind = v.kind, at = at, dead = v.dead, hurt = v.hurt, mine = v.mine == true, guilty = g}
  if not s then
    if why == "the police are after you" and st.asleep == nil and at then      -- first they look for you, then they close it off (wake)
      st.asleep = {id = tostring(v.id), from = tostring(v.from or "a mod"):sub(1, 40), kind = KIND[v.kind] and v.kind or "assault", x = at.x, y = at.y, z = at.z, dead = whole(v.dead, 9), hurt = whole(v.hurt, 9), area = S.area(at), day = S.day(),
        till = S.minute() + cfg.stays * 60, mine = v.mine == true, guilty = g}
      if g then unpick() pending = nil end
      save()
      log("%s from %s waits until nobody looks for you", tostring(v.kind), tostring(v.from))
    end
    return no(why)
  end
  if g then unpick() pending = nil end
end)
local worst, lit = {}, {}                        -- incident -> the most people hurt there; -> somebody lit that fire
local stuck, had = {}, {}                        -- incident -> somebody was trapped, or it burned; -> it was closed off already
vh.on("incident_done", function(_, v) if type(v) == "table" and v.what == "cause" and (tonumber(v.n) or 0) > 0 and v.id ~= nil then lit[v.id] = true end end)
vh.on("incident_state", function(_, v)
  if type(v) ~= "table" or v.id == nil or type(v.at) ~= "table" then return end
  if sc and sc.follows == v.id and (v.state == "clear" or v.state == "over") then sc.helped = sc.helped or vh.ticks() end
  if v.state == "over" or v.state == "refused" then worst[v.id], lit[v.id], stuck[v.id], had[v.id] = nil, nil, nil, nil return end
  if whole(v.trapped, 9) > 0 or v.fire == true then stuck[v.id] = true end
  worst[v.id] = math.max(worst[v.id] or 0, whole(v.hurt, 9))
  if sc or had[v.id] or v.state == "open" or v.police ~= "here" then return end
  local mine = pending and S.far(pending.at, v.at) < 60
  local kind = v.kind == "violence" and (mine or worst[v.id] > 0) and (mine and pending.gun and "shooting" or "assault") or v.kind == "fire" and lit[v.id] and "arson"
    or v.kind == "crash" and cfg.crash and v.state == "safe" and (worst[v.id] > 1 or stuck[v.id]) and "accident" or nil
  if not kind then return end
  had[v.id] = true                               -- once, whatever comes of it
  if kind == "accident" then
    open{id = tostring(v.id), from = ID, kind = kind, at = clean(v.at), hurt = v.hurt, mine = v.mine == true, follows = v.id}
    return
  end
  local g = mine and {id = pending.id, gun = pending.gun, mask = pending.mask, picked = pending.picked, who = pending.who} or nil
  if open{id = ID .. ":" .. tostring(v.id), from = ID, kind = mine and pending.kill and "murder" or kind, at = clean(v.at), dead = mine and pending.kill and 1 or 0, hurt = v.hurt, mine = mine, guilty = g} and mine then unpick() pending = nil end
end)
vh.on("crime_scene_result", function(_, v)       -- Cases, for one: the player found out who it was
  if type(v) ~= "table" or v.from == ID or v.id == nil then return end
  if trace.told(v.id) then log("%s ended by %s: %s", tostring(v.id), tostring(v.from), tostring(v.state)) end
  if sc and sc.id == v.id then sc.solved = true tell() end
end)
vh.on("player_spawned", function()
  local arrest = X.arrest
  arrest.stop("the game was loaded")
  if sc then unmark(sc) sc = nil end             -- nothing is written here: the store belongs to another save now
  people.free() road.free()                      -- whoever still stands there goes on with their own life, and no question stays open
  people.forget() road.forget() trace.gone() trace.out()
  st = vh.store.get("scene", {})
  if type(st) ~= "table" then st = {} end
  if type(st.open) ~= "table" then st.open = {} end
  pending, shot, tape.said, worst, lit, stuck, had = nil, nil, 0, {}, {}, {}, {}
end)

X = {ID = ID, S = S, n = function(name, ...) return vh.native(name, ...) end, cfg = function() return cfg end, st = function() return st end, scene = function() return sc end, save = save, log = log, near = near,
  tell = function(why) tell(why) end, quote = quote, member = member, duty = onDuty, isCop = isCop, service = service, money = money, post = post, mine = mine, who = whoNow}
road = load(vh.read_file("road.lua"), "=road")()(vh, X)
X.road = road
trace = load(vh.read_file("trace.lua"), "=trace")()(vh, X)
X.trace = trace
local arrest = load(vh.read_file("arrest.lua"), "=arrest")()(vh, {n = function(...) return X.n(...) end, from = ID, log = function(text) log("%s", text) end, release = function(e) if S.there(e) then vh.release(e) end end})
X.arrest = arrest                                -- whoever went at an officer: the patrol car of City services takes them along
people = load(vh.read_file("people.lua"), "=people")()(vh, X)

X.tick = tick
vh.every(1000, function() X.tick() end)
vh.every(500, function() if sc and sc.state == "closed" then trace.light(sc) end end)
-- The state of the place in one line at the top while you stand there: how many traces are found, whom you can go to, and how long it takes
-- at least. A line and no window: whoever stands at a tape wants to walk on, so no key is taken away.
function X.line()
  local me = S.me()
  if not cfg.notes or not sc or sc.state == "opening" or near() > 45 or not me or S.car(me) or not S.alive(me) then return end
  local text, far = people.waits(sc, S.pos(me))
  local yards = vh.has("units") and vh.units() == "imperial"
  local all, had, rest = #(sc.traces or {}), trace.count(sc), sc.closedAt and not sc.follows and cfg.minutes * 60000 - (vh.ticks() - sc.closedAt) or 0
  vh.task_line(ID, {left = "Crime scene", mid = text and string.format(yards and "%s, %.0f yd" or "%s, %.0f m", vh.translate(text), yards and far * 1.0936 or far) or lineText(), right = all > 0 and string.format("Traces %d of %d", had, all) or rest > 0 and string.format("%d min", math.ceil(rest / 60000)) or nil,
    progress = all > 0 and had / all or nil})
end
if vh.has("task_line") then vh.every(400, function() if not vh.paused() then X.line() end end) end
vh.on_stop(function()
  local s = sc
  if s and s.closedAt and not s.follows then finish("stopped", "asleep") sleep(s) elseif s then finish("stopped") end
  unpick()
  people.free() arrest.stop() trace.gone() trace.out()
end)

-- ---------------------------------------------------------------- the page
local page = vh.page("Crime scene")
page:section("Status")
page:status("Now", function()
  if sc then return KIND[sc.kind] .. ": " .. lineText() end
  if type(st.asleep) == "table" then return "Closed off in " .. tostring(st.asleep.area) end
  return "nothing is closed off"
end)
page:help("In testing. Where somebody was killed or badly hurt the police close the place off: barriers, forensics, light at night, people who look on, the press.")
page:status("Traces found", function() return sc and trace.count(sc) .. " of " .. #sc.traces or "none" end)
page:status("Cars turned back", function() return sc and tostring(select(2, road.count())) or "none" end)
page:status("Taken along", function() return arrest.text() end)
page:status("Open files", function() return tostring(#st.open) end)
page:help("The result comes a day or two later, in the paper as well when City news is on.")
page:section("Try it")
local function try(kind)
  local me = S.me()
  if not me then return end
  local h, p = n("ENTITY::GET_ENTITY_HEADING", me) or 0, S.pos(me)
  local s, why = open{id = ID .. ":try" .. S.minute(), from = ID, kind = kind, at = {x = p.x - math.sin(h) * 25, y = p.y + math.cos(h) * 25, z = p.z}, dead = 1, hurt = 0}
  vh.notify(s and "Crime scene: the police are on their way" or "Crime scene: " .. tostring(why))
end
page:action("Close off the place in front of me", function() try("shooting") end)
page:help("25 metres in the direction you look, on a road at best. City services has to be on.")
page:action("Somebody makes trouble at the tape", function() if not people.make(({"relative", "film", "drunk", "angry"})[math.random(4)]) then vh.notify("Nothing is closed off") end end)
page:action("Open the road again", function() if sc then openUp("you asked for it") else vh.notify("Nothing is closed off") end end)
cfg = page:settings({
  {id = "on", label = "Places are closed off", section = "Settings", default = true},
  {id = "own", label = "After what I did myself, too", default = true, help = "When you killed somebody and nobody looks for you any more, the place is found. If you come back while it is still closed, you find it so."},
  {id = "found", label = "My deed is found after", min = 10, max = 120, step = 10, default = 30, unit = "s", help = "In testing. Real seconds after nobody looks for you any more."},
  {id = "stays", label = "Closed while I am away", min = 2, max = 24, step = 1, default = 8, unit = "h", help = "In testing. Hours of the game a place stays closed when you are not there. It counts for places that are closed from now on."},
  {id = "crash", label = "After bad accidents, too", default = true, help = "Several people hurt, somebody trapped, or a fire: the road is closed until everybody is helped. No forensics."},
  {id = "minutes", label = "How long it stays closed", min = 2, max = 14, step = 1, default = 6, unit = "min", help = "Real minutes while you are there. Forensics always finishes first."},
  {id = "road", label = "Close the road and turn cars back", default = true, help = "Off: only the place itself is closed, and the cars drive on."},
  {id = "rules", label = "Behind the tape costs a fine", default = true, help = "Two warnings first. Driving in, or stepping onto the place itself, is worse. On duty you may be there."},
  {id = "forensics", label = "Forensics", section = "Who comes", default = true, help = "Two people go from trace to trace. What they find counts in the end, before the judge as well."},
  {id = "press", label = "The press", default = true, help = "Not always. They film from behind the tape and ask around."},
  {id = "interview", label = "The press asks me, too", default = true},
  {id = "lookers", label = "People who stop and look", min = 0, max = 6, step = 1, default = 3, help = "At most so many at the same time. They are the ones who walk past there anyway."},
  {id = "trouble", label = "Somebody makes trouble", options = {"Never", "Rarely", "Now and then", "Often"}, default = 2, help = "A relative, somebody with a camera, a drunk, or one who goes at an officer and is arrested."},
  {id = "light", label = "Floodlights at night", section = "What stands there", default = true},
  {id = "bright", label = "How bright", min = 10, max = 200, step = 10, default = 50, unit = "%", help = "Nobody has seen yet which strength looks right out in the street."},
  {id = "shrine", label = "Candles and flowers afterwards", default = true, help = "For three days, where somebody died."},
  {id = "traces", label = "It has a result later", default = true, help = "A day or two later: somebody is caught, known, or the file goes into a cupboard."},
  {id = "notes", label = "Notes on the screen", default = true},
})
save()
