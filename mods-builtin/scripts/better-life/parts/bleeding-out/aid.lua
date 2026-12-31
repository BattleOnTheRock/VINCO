-- Bleeding out, first aid: once an ambulance is called, the officer who found you kneels down and gives first aid, a second one of the street keeps watch,
-- a third one helps. While somebody kneels, the time you have left may stand still (firstaid.lua: held, slowed, failed; one more try after that).
-- What it goes by is the worst open wound Injuries told of last ("wounds"); is none known, a bleeding nobody can name. After hunger or thirst, and in
-- the seat of a car, nobody can hold anything: they only stay with you.
-- Without an officer one of the passers-by who came may try it, now and then (C.WILL), once, and less good (firstaid.lua, "passer"): never head and neck,
-- on the trunk they can only slow it down. They stop when an officer or the medics take over, when shots fall or stars come, and after a minute.
-- People of the street only, three people in all with the passers-by, taken with come() and given back with giveBack() of main.lua, as everybody here.
-- H: {S, n, log, F, come, giveBack, isCop, usable, on = function -> may the police help, passers = function -> may the others}
return function(vh, H)
  local S, n, F = H.S, H.n, H.F
  local C = {WILL = 0.35}
  local TREAT, WATCH, WALK, LOOK = 0.8, 2.2, 12000, 3000      -- metres beside you; ms for the way; ms between two looks round
  local wound, woundAt = nil, -99999
  vh.on("wounds", function(_, v)
    if type(v) == "table" and (tonumber(v.count) or 0) > 0 then wound, woundAt = v, vh.ticks() elseif type(v) == "table" then wound = nil end
  end)
  function C.roll() return math.random() end      -- a test puts its own numbers here
  local function report(d, state, c)
    c = c or d.care
    c.state, c.told = state, vh.ticks()
    vh.emit("first_aid_state", {who = "player", from = "bleeding-out", state = state, again = not c.lay and c.tries < 2 and (state == "slowed" or state == "failed"), name = c.wound and c.wound.name or nil, chance = c.chance})
  end
  local function drop(d, i)
    local q = table.remove(d.people, i)
    H.giveBack(q)
    if d.officer == q then d.officer = nil end
    if d.caller == q then d.caller = nil end
  end
  local function gather(d, cops)                 -- the one who called, and up to two more of those who are near
    local mine = {}
    for _, q in ipairs(d.people) do mine[q.key] = true end
    for _, p in ipairs(vh.nearby_people(40, 48)) do
      if cops >= 3 or #d.people >= 3 then return end
      if not mine[tostring(p)] and H.isCop(p) and H.usable(p) and not S.car(p) then
        local q = H.come(d, p, vh.ticks(), true)
        d.officer = d.officer or q
        cops = cops + 1
      end
    end
  end
  local function move(d, q, i, now, turn)              -- to their place, then the posture; anew when they ran or you were moved
    local at, p = S.pos(d.ped), S.pos(q.ped)
    if q.calmed ~= q.calmSeen then q.calmSeen, q.walk, q.pose = q.calmed, nil, nil end
    if q.pose then
      if S.far(p, at) > 4 and (q.tries or 0) < 3 then q.pose, q.walk = nil, nil end
      return
    end
    local a, r = (i - 1) * 2.1 + (turn or d.care.turn), q.role == "watch" and WATCH or TREAT
    local to = {x = at.x + math.cos(a) * r, y = at.y + math.sin(a) * r, z = at.z}
    if not q.walk then
      q.walk, q.tries = now, (q.tries or 0) + 1
      n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", q.ped, to, 2.0, nil, false, 0, -1.0)
    elseif S.far(p, to) < 0.6 or now - q.walk > WALK then
      if S.far(p, at) > 4 and q.tries < 3 then q.walk = nil return end
      q.there, q.pose = now, q.role == "watch" and "guard" or "inspect"
      n("TASK::CLEAR_PED_TASKS", q.ped, true, false)
      n("ENTITY::SET_ENTITY_HEADING", q.ped, math.atan(p.x - at.x, at.y - p.y))
      S.pose(q.ped, q.pose)
    end
  end
  -- One of those who came kneels down. The same numbers as C.tick: how fast your time runs.
  local STAY, WAIT = 60000, 15000                -- ms on their knees; ms until one of them is there
  local function lay(d, now)
    local l = d.press
    if not l then
      local w = now - woundAt < 600000 and wound or nil
      l = {lay = true, tries = 0, since0 = now, wound = w}
      l.no = d.dry or w and w.passer == true or not F.may(w or {}) or C.roll() >= C.WILL
      d.press = l
      if not l.no then H.log("one of the passers-by will try to help") end
    end
    local function after() return l.state == "held" and F.PACE.slowed or 1 end      -- what they tied still sits
    if l.no then return after() end
    local at, medics = S.pos(d.ped), d.aid and d.aid.state == "working"
    local function over(why)
      l.no = true
      for i, q in ipairs(d.people) do if q == l.q then drop(d, i) break end end
      l.q, l.hands = nil, false
      H.log("the passer-by stops: " .. why)
      if l.state then report(d, "over", l) end
      if l.last then l.state = l.last end
      return after()
    end
    if not H.passers() then return over("switched off") end
    if medics then return over("the medics are here") end
    if S.car(d.ped) then return over("you sit in a car") end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", d.ped) or 0) > 0 then return over("the police are after you") end
    if n("MISC::HAS_BULLET_IMPACTED_IN_AREA", at, 15.0, true, true) == true then return over("shots") end
    local q = l.q
    if not q then
      for _, o in ipairs(d.people) do
        if not q and not o.cop and o.there and not o.role and not o.calmed and S.alive(o.ped) and not S.car(o.ped) then q = o end
      end
      if not q then return now - l.since0 > WAIT and over("nobody is there") or 1 end
      local p = S.pos(q.ped)
      l.q, l.turn, q.role, q.walk, q.pose, q.tries = q, math.atan(p.y - at.y, p.x - at.x), "treat", nil, nil, 0
    end
    if not S.alive(q.ped) then return over("they are gone") end
    if q.calmed or n("PED::IS_PED_IN_COMBAT", q.ped, d.ped) == true then return over("they are afraid") end
    move(d, q, 1, now, l.turn)
    l.hands = q.pose == "inspect" and S.far(S.pos(q.ped), at) < 3
    if not l.hands then return l.since and over("they are too far away") or now - l.since0 > STAY and over("they do not reach you") or 1 end
    if not l.since then l.since = now report(d, "begins", l) end
    if now - l.since > STAY then return over("a minute is over") end
    if l.tries == 0 and now - l.since >= F.TAKES then
      local w, state = l.wound or {}, nil
      l.tries = 1
      state, l.chance = F.try{zone = w.zone, part = w.part, cause = w.cause, heavy = w.heavy, inner = w.inner, lost = 0.9, after = (l.since - d.since) / 1000, who = "passer"}
      H.log("first aid by a passer-by on %s: %d %% to hold it: %s", tostring(w.name or "a wound nobody named"), math.floor(l.chance * 100 + 0.5), state)
      report(d, state, l)
      l.last = state
      if state ~= "failed" and d.found ~= q then      -- whoever phoned is told of at the end (main.lua)
        vh.emit("known_add", {from = "bleeding-out", who = q.key, name = q.name or "Somebody who helped you", model = S.keep(q.ped), note = "pressed on your wound in the street"})
      end
    elseif now - l.told > 2000 then report(d, l.state, l) end
    if l.state == "failed" and now - l.since > F.TAKES + 5000 then return over("there is nothing more they can do") end
    return F.PACE[l.state] or 1
  end
  -- How fast your time runs: 1 as ever, 0 not at all. Four times a second, from the clock of main.lua.
  function C.tick(d, now)
    if not d.called or d.away then return 1 end
    if not H.on() or not (d.officer or d.called == "officer") then return lay(d, now) end
    local c = d.care
    if not c then
      local at, p = S.pos(d.ped), d.officer and S.alive(d.officer.ped) and S.pos(d.officer.ped)
      c = {tries = 0, look = now + 1000, wound = now - woundAt < 600000 and wound or nil, turn = p and math.atan(p.y - at.y, p.x - at.x) or 0}
      d.care = c
      local l = d.press
      if l and l.q then                          -- an officer takes over from the passer-by; what was won is not lost
        if l.state == "held" or l.state == "slowed" then c.state, c.told, c.chance = l.state, now, l.chance end
        for i, q in ipairs(d.people) do if q == l.q then drop(d, i) break end end
        l.q, l.hands, l.no = nil, false, true
      end
    end
    for i = #d.people, 1, -1 do if not S.alive(d.people[i].ped) then drop(d, i) end end
    if S.car(d.ped) then return 1 end            -- nobody kneels beside a seat: they stand there, as before
    local medics = d.aid and d.aid.state == "working"
    local cops = 0
    for _, q in ipairs(d.people) do
      if q.cop then
        cops = cops + 1
        local role = (medics or cops == 2) and "watch" or "treat"
        if q.role ~= role and not q.out then q.role, q.walk, q.pose, q.tries = role, nil, nil, 0 end
        if q.role then move(d, q, cops, now) end
      end
    end
    if not medics and now >= c.look then c.look = now + LOOK gather(d, cops) end
    local hands = false
    for _, q in ipairs(d.people) do if q.role == "treat" and q.pose == "inspect" and S.far(S.pos(q.ped), S.pos(d.ped)) < 3 then hands = true end end
    c.hands = hands
    if d.dry then if hands and not c.state then report(d, "scene") end return 1 end
    if hands and not c.since then c.since, c.next = now, now + F.TAKES H.log("first aid begins, %.0f s after you went down", (now - d.since) / 1000) if not c.state then report(d, "begins") end end
    if hands and c.tries < 2 and c.state ~= "held" and now >= c.next then
      local w, before = c.wound or {}, c.state
      c.tries, c.next = c.tries + 1, now + F.AGAIN
      local state
      state, c.chance = F.try{zone = w.zone, part = w.part, cause = w.cause, heavy = w.heavy, inner = w.inner, lost = 0.9, after = (c.since - d.since) / 1000, who = "officer", bandage = true, again = c.tries > 1}
      if state == "failed" and before == "slowed" then state = "slowed" end      -- what was slowed is not lost again
      H.log("first aid, try %d on %s: %d %% to hold it: %s", c.tries, tostring(w.name or "a wound nobody named"), math.floor(c.chance * 100 + 0.5), state)
      report(d, state)
    elseif c.state and now - c.told > 2000 then report(d, c.state) end
    if hands then return F.PACE[c.state] or 1 end
    return c.state == "held" and not (c.wound and c.wound.inner) and F.PACE.slowed or 1      -- they were called away: the dressing is still on
  end
  function C.word(d)                             -- for the line at the top
    local c = d.care or d.press
    if not c or not c.hands then return nil end
    return c.state == "held" and "They hold the bleeding" or c.state == "slowed" and "It bleeds less" or c.state == "failed" and "They cannot stop it" or nil
  end
  function C.over(d)
    local c = d.care or d.press
    if c and c.state and (c == d.care or c.q) then report(d, "over", c) end
    d.care, d.press = nil, nil
  end
  return C
end
