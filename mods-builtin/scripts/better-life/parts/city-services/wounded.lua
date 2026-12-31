-- City services, hurt at your arrest: before anybody puts cuffs on you, the officers lay you down, one or two kneel beside you and give first aid, one
-- keeps watch, and an ambulance is called. ownarrest.lua asks W.begin first; when it takes over, the arrest ends there with "own_arrest_state" over
-- {hurt = true}, and Police Supremacy waits for you at the hospital, or takes you in on the spot when none came (after.lua, as after Bleeding out).
--   What it does to your wounds is not decided here: "first_aid" is said once a second while somebody kneels, and Injuries answers "first_aid_state"
--   (tended.lua: held, slowed, failed). Without a wound that bleeds it is only a picture, no value changes.
--   The ambulance: the Hospital part ("hospital_ask", lying), else the one of this part ("service_ask"). Neither, or it does not get through: the
--   officers dress the wounds ("officer_aid", as in the cuffs) and take you along.
--   The officers of the street are held like the passer-by of Injuries (vh.adopt), and the police leave you alone as long as it runs. Without both the
--   one beside you stood on his feet, and after twenty seconds they fought you again and the ambulance turned back (2026-12-30). Whether somebody
--   really kneels is measured; who does not, keeps watch, and another one kneels.
--   You go down for real meanwhile (Bleeding out): the ambulance is handed over ("aid_handover" {id, way}), the scene ends here.
--   Who helps: the officer who has hold of you, others of the street near you, and when there are fewer than two one more person of ours, if there
--   is room (S.room). One owner each (S.claim), and all of them are given back on every way out.
--   The way out is always yours: hold Shift to get up, or the key of the hint to be taken to a clinic at once.
-- H: {n, log, crews, S, runs, COP, on = function -> is it wanted}
return function(vh, H)
  local n, S, crews, runs = H.n, H.S, H.crews, H.runs
  local W, w = {}, nil                           -- w: {ped, since, people, ask, ...}, the scene that runs
  local MOST, ALONE, AGAIN = 240000, 60000, 600000      -- ms: the longest scene; without an ambulance on its way; until the next one for the same person
  local COMES = 130000                           -- ms an ambulance that said it comes is waited for, as in Bleeding out
  local TREAT, WATCH, WALK = 0.8, 2.2, 12000     -- metres beside you; the one who keeps watch; ms for the way to you
  local KNEELS, LOW, ASKS = 5500, 1.25, 3        -- ms until somebody has to be on their knees; metres head over feet, less is kneeling; how often they are asked
  local MANY = 4                                 -- stars from which on it is over
  local HOLD, SHIFT = 1200, 0x10
  local STILL = {}
  for _, name in ipairs({"INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_SPRINT", "INPUT_JUMP", "INPUT_ENTER", "INPUT_ATTACK", "INPUT_AIM"}) do STILL[#STILL + 1] = vh.joaat(name) end
  local heard, heardAt, state, lastAt, lastPed, seq = {}, -99999, nil, -9e9, nil, 0
  local timer
  local function log(...) H.log("first aid: " .. string.format(...)) end
  vh.on("wounds", function(_, v) if type(v) == "table" then heard, heardAt = v, vh.ticks() end end)
  vh.on("first_aid_state", function(_, v)
    if not w or type(v) ~= "table" or v.who ~= "player" or v.state == state then return end
    state = v.state
    log("%s%s", tostring(v.state), v.chance and string.format(" (%d %% to hold it)", math.floor(v.chance * 100 + 0.5)) or "")
  end)
  local function health(p) return n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
  local function fresh() return vh.ticks() - heardAt < 8000 end
  local function bleeds() return fresh() and (tonumber(heard.bleed) or 0) > 0.3 end      -- a graze closes by itself
  function W.on() return w ~= nil end
  -- May it be a scene now? nil: yes. Asked by ownarrest.lua, which has looked at mission, water, house and air already.
  function W.whyNot(ped, v)
    if w then return "one runs" end
    if not H.on() then return "switched off" end
    if type(v) ~= "table" or v.from ~= "police-supremacy" or v.cuffed == true then return "not for this arrest" end      -- only Police Supremacy knows how it goes on afterwards
    if v.waits == false then return "nobody would wait for you at the hospital" end
    if lastPed == ped and vh.ticks() - lastAt < AGAIN then return "you had it a moment ago" end
    local h, max = health(ped)
    if not bleeds() and h >= max * 0.5 then return "not badly hurt" end
  end

  local function unseen(ped, on)                  -- the officers do not fight you while you lie there; the menu's own switch stays as it is
    local ok, yours
    if vh.has("row_state") then ok, yours = vh.row_state("Wanted", "Police ignore you") end
    if on or not (ok and yours) then n("PLAYER::SET_POLICE_IGNORE_PLAYER", ped, on) end
  end

  local isCop = load(vh.read_file("police.lua"), "=police")()(vh, function(...) return n(...) end)      -- by the model and by the group COP
  -- Stars that were taken away come back within half a second as long as officers stand near who fought you (question 816, 2026-12-30: the first aid
  -- ended after four seconds because of them). You are arrested and lie there: they are taken away again, once a second, as in Bleeding out, and those
  -- officers stop. Four stars and more are not from this arrest.
  local function hush(ped, level)
    w.hushed = (w.hushed or 0) + 1
    if w.hushed == 1 then log("%d stars came back, taken away again", level) end
    for _, p in ipairs(vh.nearby_people(40, 48)) do
      local ours = false
      for _, q in ipairs(w.people) do ours = ours or q.ped == p end
      if not ours and S.alive(p) and not S.taken(p) and not S.car(p) and isCop(p) and n("PED::IS_PED_IN_COMBAT", p, ped) == true and not (vh.has("story_person") and vh.story_person(p)) then n("TASK::CLEAR_PED_TASKS", p, false, false) end
    end
    n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
  end

  -- ---------------------------------------------------------------- who helps
  local height = load(vh.read_file("kneel.lua"), "=kneel")()(vh, {n = function(...) return n(...) end, alive = S.alive, log = log}).height
  local function join(p, ours)
    if not S.alive(p) or #w.people >= 3 then return end
    for _, q in ipairs(w.people) do if q.ped == p then return end end
    local i = #w.people + 1
    local q = {ped = p, ours = ours, at = vh.ticks(), role = i == 2 and "watch" or "treat"}
    w.people[i] = q
    if not ours then
      S.claim(p)
      q.held = vh.has("adopt") and vh.adopt(p) == true      -- else the game goes on giving them orders of its own
    end
    for _, o in ipairs(w.people) do if o.stands and o.role == "treat" then q.role, o.role, o.there, o.sent = "treat", "watch", nil, nil break end end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
    return q
  end
  local function giveBack(q, load)
    if q.ours then return S.leave(q.ours, "first aid is over", load and "stay" or "walk") end
    S.claim(q.ped, false)
    if q.held then q.held = nil if S.there(q.ped) then vh.release(q.ped) end end
    if load or not S.alive(q.ped) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
    S.still(q.ped)
  end
  local function gather()
    for _, p in ipairs(vh.nearby_people(40, 48)) do
      if #w.people >= 3 then return end
      if S.alive(p) and not S.taken(p) and not S.car(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and isCop(p) and not (vh.has("story_person") and vh.story_person(p)) then join(p) end
    end
  end
  local function second()                        -- fewer than two: one of ours comes round the corner, never out of thin air
    local able = 0
    for _, q in ipairs(w.people) do if not q.stands then able = able + 1 end end
    if #w.people >= 3 or able > 0 and #w.people >= 2 or w.sent or S.room() < 1 then return end
    w.sent = true
    local mine = w
    vh.after(0, function()
      if w ~= mine then return end                -- over in the moment between: you got up
      local at = S.pos(mine.ped)
      for k = 0, 3 do
        local a = k * math.pi / 2
        local r = vh.road_near({x = at.x + math.cos(a) * 35, y = at.y + math.sin(a) * 35, z = at.z}, 25)
        if r and S.far(r, at) > 18 and not S.seen(r) then
          local q = S.person{model = H.COP, at = r, heading = 0}
          if not q then return end
          if w ~= mine then return S.leave(q, "nobody needs them", "now") end
          if not join(q.ped, q) then S.leave(q, "enough are there", "now") end
          return
        end
      end
    end)
  end
  local function place(q, i)                     -- where they kneel or stand: each on a side of their own
    local a = w.turn + (i - 1) * 2.1
    local d = q.role == "watch" and WATCH or TREAT
    return {x = w.at.x + math.cos(a) * d, y = w.at.y + math.sin(a) * d, z = w.at.z}
  end
  local function onKnees(q, now)                 -- measured, never believed: the game says "scenario runs" for somebody who stands
    if q.stands or now - q.asked < KNEELS then return end
    q.asked = now
    local up = height(q.ped)
    if not up or up < LOW then return end
    q.asks = q.asks + 1
    if q.asks <= ASKS then
      log("one of them stands (%.2f m): asked once more", up)
      n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
      return S.pose(q.ped, "inspect")
    end
    q.stands = true
    log("one of them does not kneel (%.2f m)", up)
    for _, o in ipairs(w.people) do              -- the one who keeps watch takes the place; is there nobody, one of ours comes (second)
      if o.role == "watch" and not o.stands then
        o.role, o.there, o.sent, o.tries = "treat", nil, nil, nil
        q.role, q.there, q.sent, q.tries = "watch", nil, nil, nil
        return
      end
    end
  end
  local function work(now)
    for i = #w.people, 1, -1 do                  -- somebody died or is gone: the others go on
      local q = w.people[i]
      if not S.alive(q.ped) then giveBack(q) table.remove(w.people, i) log("one of them is gone, %d left", #w.people) end
    end
    local treats = false
    for _, q in ipairs(w.people) do treats = treats or q.role == "treat" end
    if w.people[1] and not treats then w.people[1].role, w.people[1].there = "treat", nil end
    w.hands = false
    for i, q in ipairs(w.people) do
      local to, p = place(q, i), S.pos(q.ped)
      if not q.sent then
        q.sent = now
        n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", q.ped, to, 2.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
      elseif not q.there and (S.far(p, to) < 0.6 or now - q.sent > WALK and S.far(p, w.at) < 4) then
        q.there = now
        n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
        n("ENTITY::SET_ENTITY_HEADING", q.ped, math.atan(p.x - w.at.x, w.at.y - p.y))
        q.asked, q.asks = now, 1
        S.pose(q.ped, (q.role == "watch" or q.stands) and "guard" or "inspect")
      elseif not q.there and now - q.sent > WALK then
        q.sent, q.tries = nil, (q.tries or 0) + 1      -- once more; the third time they stay where they are
        if q.tries > 2 then q.sent, q.there = now, now end
      end
      if q.there and q.role == "treat" and S.far(p, w.at) < 3 then
        w.hands = true
        if q.asked then onKnees(q, now) end
      end
    end
  end

  -- ---------------------------------------------------------------- the end, whatever the reason
  -- o: load (another world: nobody is touched), carried (the medics have you), down (you lie there for Bleeding out), along (the officers dress it and take you)
  local function finish(why, o)
    local x = w
    if not x then return end
    o = o or {}
    w, lastAt, lastPed = nil, vh.ticks(), x.ped
    if timer then vh.cancel(timer) timer = nil end
    log("over after %.0f s: %s", (vh.ticks() - x.since) / 1000, why)
    if x.key then vh.note_close(x.key) end
    vh.task_line("first_aid", nil)
    if not o.down then unseen(x.ped, false) end  -- down: Bleeding out hides you itself, and gives it back
    vh.emit("first_aid", {from = "city-services", who = "player", on = false})
    for _, q in ipairs(x.people) do giveBack(q, o.load) end
    if not o.load then
      if x.posed and S.alive(x.ped) and not o.down then S.still(x.ped) end
      if x.ask and not o.carried then
        if o.down and x.ask.state ~= "none" then vh.emit("aid_handover", {id = x.ask.id, way = x.ask.way, state = x.ask.state})
        elseif x.ask.way == "hospital" then vh.emit("hospital_stop", {id = x.ask.id}) else vh.emit("service_done", {id = x.ask.id}) end
      end
      if o.along then vh.emit("officer_aid", {from = "city-services"}) end
    end
    vh.emit("apart", {from = "city-services.wounded", on = false, why = "first aid"})
  end
  W.finish = finish

  -- ---------------------------------------------------------------- the ambulance
  local function call(now)
    local a = w.ask or {tries = 0}
    w.ask = a
    seq = seq + 1
    a.id, a.at, a.state = "city-services.wounded:" .. now .. ":" .. seq, now, "asked"
    local h, max = health(w.ped)
    if a.tries < 2 and runs("hospital") then
      a.way = "hospital"
      vh.emit("hospital_ask", {id = a.id, from = "city-services", who = "player", ped = tostring(w.ped), hurt = math.max(60, math.floor(100 - h / max * 100)), at = {x = w.at.x, y = w.at.y, z = w.at.z}, lying = true})
    else
      a.way = "city"
      vh.emit("service_ask", {id = a.id, from = "city-services.wounded", kind = "ambulance", at = {x = w.at.x, y = w.at.y, z = w.at.z}, text = "Ambulance for you"})
    end
    log("an ambulance is asked for: %s", a.way)
  end
  local function refused(now, why)
    local a = w.ask
    log("%s: %s", a.way, why)
    a.tries, a.state, a.next = a.tries + 1, "none", now + 4000
  end
  local function said(way, v)
    local a = w and w.ask
    if type(v) ~= "table" or not a or v.id ~= a.id or a.way ~= way then return end
    local s, now = v.state, vh.ticks()
    if s == "none" then return refused(now, tostring(v.text or "nobody can come")) end
    if s == "coming" or s == "near" then
      if a.state ~= "coming" then a.since = now end
      a.state = "coming"
    elseif s == "loading" or s == "here" or s == "working" then      -- the medics kneel now: the officers make room
      if a.state ~= "here" then
        a.state, a.since = "here", now
        vh.emit("first_aid", {from = "city-services", who = "player", skill = "medic"})
        for _, q in ipairs(w.people) do giveBack(q) end
        w.people = {}
      end
    elseif s == "lifting" or s == "dark" or s == "driving" or s == "arrived" or s == "treated" then finish("the medics have you", {carried = true})
    elseif s == "over" or s == "gone" then
      if a.treated then return finish("treated where you lay", {carried = true}) end
      finish("the ambulance is gone without you", {along = true})
    end
  end
  vh.on("hospital_state", function(_, v) said("hospital", v) end)
  vh.on("service_state", function(_, v) said("city", v) end)
  vh.on("bleeding_out", function(_, v) if w and type(v) == "table" and v.down == true then finish("you went down", {down = true}) end end)

  -- ---------------------------------------------------------------- the clock
  local STEP = {begins = "They look at the wound", held = "They hold the bleeding", slowed = "It bleeds less", failed = "They cannot stop it", scene = "They look after you"}
  local function line()
    local a = w.ask
    vh.task_line("first_aid", {left = "First aid", mid = w.hands and STEP[state] or "Officers are coming to you", right = a and (a.state == "coming" and "Ambulance on its way" or a.state == "here" and "The medics are here") or nil})
  end
  local function lay(now)                        -- on your back; the game may end that by itself, then once more, at the most four times; sitting is what is left
    if w.posing and now - w.posing < 6000 or w.posed and S.runs(w.ped, w.posed) then return end
    if (w.lays or 0) >= 4 then return end
    w.lays, w.posing = (w.lays or 0) + 1, now
    local mine = w
    w.posed = "lie"
    S.pose(w.ped, w.lays > 2 and "sit" or "lie", function(name, ok)
      if w ~= mine then return end
      log("your posture, %s: %s", tostring(name), ok and "it holds" or "the game did not start it")
      w.posed = ok and name or w.posed
    end)
  end
  local function tick()
    if not w then return end
    if vh.has("paused") and vh.paused() then return end
    local now, ped = vh.ticks(), S.me()
    if ped ~= w.ped then return finish("somebody else is played") end
    if not S.alive(ped) then return finish("you are dead") end
    if not vh.has("mission") or vh.mission() ~= false then return finish("a mission began") end
    if n("CAM::IS_SCREEN_FADED_OUT") == true then
      w.dark = w.dark or now
      if now - w.dark > 3000 then return finish("the picture went dark") end      -- a scene of the game, or somebody moves you
      return
    end
    w.dark = nil
    if S.car(ped) or S.far(S.pos(ped), w.at) > 12 then return finish("you are somewhere else") end
    local level = n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0
    if level >= MANY then
      w.stars = w.stars or now
      if now - w.stars > 3000 then return finish("the police are after you again") end
    else
      w.stars = nil
      if level > 0 and now - (w.hushAt or -9e9) >= 1000 then w.hushAt = now hush(ped, level) end
    end
    if now - (w.tellAt or -9e9) > 3000 then
      w.tellAt = now
      vh.emit("apart", {from = "city-services.wounded", on = true, why = "first aid"})      -- Police Supremacy waits with the arrest
      vh.emit("event_running", {id = "city-services"})
    end
    local a = w.ask
    if a and a.state == "here" then
      if a.way == "city" and not a.treated and now - a.since > 8000 then      -- treated where you lie; "ambulance" is what Injuries listens to
        a.treated = true
        vh.emit("ambulance", {})
        return finish("treated where you lay", {carried = true})
      end
      vh.emit("first_aid", {from = "city-services", who = "player", skill = "medic"})
      if now - a.since > 60000 then return finish("the medics do not get on with it", {along = true}) end
      return line()
    end
    lay(now)
    work(now)
    if #w.people == 0 then
      w.alone = w.alone or now
      gather()
      if #w.people == 0 and now - w.alone > 10000 then return finish("nobody is with you any more") end
    else w.alone = nil end
    if now - w.since > 2500 then second() end
    if w.hands and now - (w.beat or -9e9) >= 1000 then w.beat = now vh.emit("first_aid", {from = "city-services", who = "player", skill = "officer", people = #w.people}) end
    if now - w.since > 3000 then
      if not a then call(now) vh.note{kind = "info", title = "Ambulance", text = "The police call an ambulance for you"}
      elseif a.state == "asked" and now - a.at > 2500 then refused(now, "no answer")
      elseif a.state == "none" and a.tries < 4 and now >= a.next then call(now)
      elseif a.state == "coming" and now - a.since > COMES then return finish("the ambulance does not get through", {along = true})
      elseif a.state == "none" and a.tries >= 4 and now - w.since > ALONE / 2 or a.state ~= "coming" and now - w.since > ALONE then return finish("no ambulance can come", {along = true}) end
    end
    if now - w.since > MOST then return finish("it took too long", {along = true}) end
    line()
  end
  local held, frameAt = 0, 0
  vh.on_frame(function()
    local now = vh.ticks()
    local dt = math.min(200, now - frameAt)
    frameAt = now
    if not w or vh.has("paused") and vh.paused() then held = 0 return end
    for _, c in ipairs(STILL) do n("PAD::DISABLE_CONTROL_ACTION", 0, c, true) end
    held = vh.key_down(SHIFT) == true and held + dt or 0
    if held >= HOLD then held = 0 finish("you got up") end
  end)
  function W.begin(ped, v, officer)
    local why = W.whyNot(ped, v)
    if why then return false, why end
    local at = S.pos(ped)
    w = {ped = ped, since = vh.ticks(), at = {x = at.x, y = at.y, z = at.z}, turn = 0, people = {}}
    state = nil
    if officer and S.alive(officer) and not S.car(officer) then
      local q = S.pos(officer)
      w.turn = math.atan(q.y - at.y, q.x - at.x)      -- the first one stays on the side they come from
      join(officer)
    end
    gather()
    if #w.people == 0 and S.room() < 1 then w = nil return false, "nobody is there who could help" end
    unseen(ped, true)
    log("you are hurt (%s, bleeding %.1f): %d officers", fresh() and tostring(heard.name or heard.kind) or "no wound is known", fresh() and tonumber(heard.bleed) or 0, #w.people)
    vh.notify("Police: you are hurt. Stay down, they look after you. Hold Shift to get up")
    if vh.has("prompt") and runs("injuries") then
      w.key = vh.prompt{text = "Be at a clinic at once", price = "$" .. S.cost(220), on_use = function()
        if not w then return end
        finish("skipped", {along = true})
        vh.emit("clinic_take", {from = "Ambulance", fee = S.cost(220)})      -- Injuries: dark, treated, and the bill
      end}
    end
    timer = timer or vh.every(500, tick)
    return true
  end
  function W.stop(why, load) finish(why, {load = load}) end
  return W
end
