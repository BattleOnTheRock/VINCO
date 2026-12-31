-- Firefights, what comes after it. Part of the mod firefights (main.lua loads it after nerves.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   the police      who gave up can wait for them: "suspect_ready", the patrol car of City services comes ("suspect_state"). Nobody answers within
--                   1.5 s, none is free, four minutes or 200 m: they are let go
--   an ambulance    for a wounded one: "hospital_ask", answered with "hospital_state". Nobody answers: you can still bandage them
--   shot after they gave up
--                   the game names who killed them. With somebody who saw it that is an "offence" of the worst grade; without, nobody knows. The
--                   others who had their hands up run
--   what is known   one summary when it is over, "fight_over" {from, began, down, hurt, gave_up, fled, shots, executed, at, area, lost}. shots: hits on people
--                   who had given up; executed: those of them who died. It waits up to half a minute while somebody still stands there with raised hands.
--                   lost = true: you died in it. The summary goes out in that moment, and no place is closed off for it by us
--   the place       somebody dead, or two badly hurt: "crime_scene_ask". Not when officers were in the fight, they have their own ways
-- Nothing of it is certain to be heard. Without the other mods this part works as before.

return function(vh, H)
  local A, S, N, cfg = {}, H.S, H.N, H.cfg
  local function n(name, ...) return vh.native(name, ...) end
  local FROM = "firefights"
  local ANSWER, MOST, CARE_MOST, TOO_FAR, WAIT = 1500, 240000, 300000, 200, 30000
  local count = {held = 0, care = 0, over = 0, scenes = 0}
  local sum                                       -- the fight that runs, or waits for its summary
  local asked                                     -- where a place was to be closed off last: {at, t}
  local no = 0
  A.count = count
  local function log(...) vh.log("firefights: " .. string.format(...)) end
  local function id() no = no + 1 return FROM .. ":" .. S.minute() .. ":" .. no end
  local function place(at) return {x = at.x, y = at.y, z = at.z} end

  -- ---------------------------------------------------------------- the choices beside them
  function A.options(q, options)                  -- before the last one, which lets them go
    if not cfg.hold then return end
    if q.state == "gave up" then table.insert(options, #options, {id = "hold", text = "Wait here for the police"}) end
    if q.hurt then table.insert(options, #options, {id = "doctor", text = "Call an ambulance"}) end
  end
  local function release(q)                       -- out of the hands of police or medics, without a word to the person
    if q.state == "held" then vh.emit("suspect_drop", {who = tostring(q.ped)})
    elseif q.state == "care" and not q.taken then vh.emit("hospital_stop", {id = q.care}) end
  end
  A.let = release
  function A.answer(q, what)                      -- true: it was one of these
    local now = vh.ticks()
    if what == "hold" then
      q.state, q.askedAt, q.answer, q.again = "held", now, nil, now + 15000
      count.held = count.held + 1
      S.claim(q.ped)
      vh.hands_up(q.ped, 20000)
      log("held for the police")
      vh.emit("suspect_ready", {who = tostring(q.ped), from = FROM, mine = false, loose = false})
      return true
    elseif what == "doctor" then
      q.was, q.state, q.askedAt, q.answer, q.taken, q.care = q.state, "care", now, nil, nil, id()
      S.claim(q.ped)
      if q.was == "gave up" then S.pose(q.ped, "sit") end      -- the hands may come down
      log("an ambulance is asked for")
      vh.emit("hospital_ask", {id = q.care, from = FROM, who = "person", ped = tostring(q.ped), hurt = math.floor((1 - N.share(q.ped)) * 100), at = place(S.pos(q.ped))})
      return true
    end
    return false
  end
  local function heldBy(who) for _, q in pairs(N.known()) do if q.state == "held" and tostring(q.ped) == who then return q end end end
  vh.on("suspect_state", function(_, v)
    local q = type(v) == "table" and heldBy(v.who)
    if not q then return end
    if v.state == "taken" then
      q.state = "over"
      S.claim(q.ped, false)
      S.deed("held somebody for the police", {points = 2, seen = "officer", who = v.who})
      vh.notify("Firefights: the police take them along")
      log("the police have them")
    elseif v.state == "refused" then
      vh.notify("Firefights: no patrol car is free. They walk")
      N.let(q, "run")
    else
      if not q.answer then vh.notify("Firefights: a patrol car is on its way. Stay with them") end
      q.answer = v.state
    end
  end)
  local function noCare(q)
    q.state, q.upAt, q.care = q.was, vh.ticks(), nil
    if q.state == "gave up" and S.alive(q.ped) then S.still(q.ped) vh.hands_up(q.ped, 20000) end
    vh.notify("Firefights: no ambulance comes. You can bandage them")
  end
  vh.on("hospital_state", function(_, v)
    if type(v) ~= "table" or v.id == nil then return end
    for _, q in pairs(N.known()) do
      if q.state == "care" and q.care == v.id then
        if v.state == "none" or v.state == "over" and not q.taken then return noCare(q) end
        if v.state == "treated" or v.state == "over" then
          q.state = "over"
          S.claim(q.ped, false)
          count.care = count.care + 1
          S.deed("rescue", {points = 3, seen = "witness", who = tostring(q.ped)})
          return log("the ambulance has them")
        end
        if not q.answer then vh.notify("Firefights: an ambulance is on its way") end
        q.answer = v.state
        if v.state ~= "coming" and v.state ~= "waiting" then q.taken = true end      -- from here on they are the medics' business
        return
      end
    end
  end)

  -- ---------------------------------------------------------------- what is known
  local function sees(q)                          -- somebody of the street, or one of the others, with a clear view of it
    local me = S.me()
    for _, p in ipairs(vh.nearby_people(50, 24)) do
      if p ~= me and p ~= q.ped and S.alive(p) and n("PED::IS_PED_HUMAN", p) == true and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, q.ped, true, false) == true then return p end
    end
  end
  local function close(kind, at, dead, hurt)      -- please close this place off
    if asked and vh.ticks() - asked.t < 300000 and S.far(asked.at, at) < 60 then return end
    asked = {at = place(at), t = vh.ticks()}
    count.scenes = count.scenes + 1
    local area = S.area(at)
    log("the place should be closed off: %s, %d dead, %d badly hurt", kind, dead, hurt)
    vh.emit("crime_scene_ask", {id = id(), from = FROM, kind = kind, at = place(at), dead = dead, hurt = hurt, text = (kind == "assault" and "A fight in " or "Shots in ") .. area, mine = true})
  end
  local function executed(q, now)                 -- shot after giving up
    local at, eye = S.pos(q.ped), sees(q)
    if sum then sum.executed, sum.at = sum.executed + 1, sum.dead or sum.at end
    log("one was shot after giving up, %s", eye and "and somebody saw it" or "nobody saw it")
    S.deed("murder", {points = -15, seen = eye and "witness" or "nobody", who = N.KINDS[q.kind].name, at = at})
    if eye and H.began() ~= "you" then            -- you began: Police Supremacy writes the killing down by itself. They began: it takes that for self-defence
      vh.emit("offence", {id = id(), from = FROM, what = "shooting somebody who had given up", dead = true, key = "violence", grade = 3, seen = "witness", evidence = 70, fine = 0, area = S.area(at), day = S.day(),
        violent = true, gun = true})
    end
    if eye then vh.notify("Firefights: somebody saw that they had given up") end
    for _, o in pairs(N.known()) do               -- the others with their hands up have seen it, too
      if o ~= q and o.state == "gave up" and S.alive(o.ped) and S.far(S.pos(o.ped), at) < 25 then N.let(o, "run") if sum then sum.fled = sum.fled + 1 end end
    end
    if not sum then close("murder", at, 1, 0) end      -- the summary is out already
  end
  function A.look(foes, now, fight)
    if not cfg.after then sum = nil return end
    if sum and sum.ending then A.finish(now) end
    if not sum then
      sum = {since = now, at = place(S.pos(foes[1].ped)), down = 0, gave_up = 0, fled = 0, shots = 0, executed = 0, most = 0}
      for _, q in pairs(N.known()) do q.counted = q.counted or not S.alive(q.ped) end      -- from the fight before
    end
    sum.most, sum.guns = math.max(sum.most, #foes), sum.guns or fight.shots
    for _, f in ipairs(foes) do local q = N.known()[f.key] if q and q.kind == "police" then sum.police = true end end
  end
  function A.ran() if sum then sum.fled = sum.fled + 1 end end
  function A.stayed() if sum then sum.fled = math.max(0, sum.fled - 1) end end
  function A.up() if sum then sum.gave_up = sum.gave_up + 1 end end
  function A.ended(now, began) if sum then sum.ending, sum.began = now, began end end
  function A.lost()                               -- you die in the fight: the others hear how it stood, and that you lost it
    if not sum then return end
    sum.lost, sum.began = true, sum.began or H.began()
    A.finish()
  end
  function A.finish()
    local s = sum
    sum = nil
    local hurt, badly = 0, 0
    for _, q in pairs(N.known()) do
      if not q.counted and S.alive(q.ped) then
        local h = N.share(q.ped)
        if h < 0.5 then hurt = hurt + 1 end
        if h < 0.35 then badly = badly + 1 end
      end
    end
    local at = s.dead or s.at
    count.over = count.over + 1
    log("over: %s began, %d down, %d hurt, %d gave up, %d fled, %d hits on people who had given up, %d of them dead%s", s.began or "they", s.down, hurt, s.gave_up, s.fled, s.shots, s.executed, s.lost and ", and you died in it" or "")
    vh.emit("fight_over", {from = FROM, began = s.began or "they", down = s.down, hurt = hurt, gave_up = s.gave_up, fled = s.fled, shots = s.shots, executed = s.executed, at = place(at), area = S.area(at),
      lost = s.lost or nil})
    if (s.down > 0 or badly >= 2) and not s.police and not s.lost then close(s.executed > 0 and "murder" or s.guns and "shooting" or "assault", at, s.down, badly) end
  end

  -- ---------------------------------------------------------------- twice a second
  function A.tick(now)
    local me = S.me()
    if not me then return end
    local here, waits = S.pos(me), false
    for _, q in pairs(N.known()) do
      if S.there(q.ped) then
        local alive = S.alive(q.ped)
        if not alive and not q.counted then
          q.counted = true
          if sum then sum.down, sum.dead = sum.down + 1, sum.dead or place(S.pos(q.ped)) end
          if H.STILL[q.state] then
            release(q)
            S.claim(q.ped, false)
            q.state = "over"
            if cfg.after and now - H.shot() < 5000 and n("PED::GET_PED_SOURCE_OF_DEATH", q.ped) == me then
              if sum then sum.shots = sum.shots + 1 end
              executed(q, now)
            end
          end
        elseif alive and H.STILL[q.state] then
          local s = N.share(q.ped)
          if q.calm and s < q.calm - 0.02 and now - H.shot() < 4000 and sum then sum.shots = sum.shots + 1 end
          q.calm = s
          local d = S.far(S.pos(q.ped), here)
          if d < 60 then waits = true end
          if q.state == "held" then
            q.at = now                            -- nerves.lua forgets nobody who is waited for
            if not q.answer and now - q.askedAt > ANSWER or now - q.askedAt > MOST or d > TOO_FAR then
              vh.notify("Firefights: no police comes for them. They walk")
              N.let(q, "run")
            elseif q.answer ~= "here" and now >= q.again then q.again = now + 15000 vh.hands_up(q.ped, 20000) end
          elseif q.state == "care" then
            q.at = now
            if not q.taken and (not q.answer and now - q.askedAt > ANSWER or now - q.askedAt > CARE_MOST) then
              if q.answer then vh.emit("hospital_stop", {id = q.care}) end
              noCare(q)
            end
          end
        end
      end
    end
    if sum and sum.ending and (not waits or now - sum.ending > WAIT) then A.finish() end
  end
  function A.stop() sum = nil end
  function A.forget() sum, asked = nil, nil end
  function A.word() return string.format("%d fights over, %d held for the police, %d by ambulance, %d scenes", count.over, count.held, count.care, count.scenes) end      -- over: counted since 0.5.0, shown since this line
  return A
end
