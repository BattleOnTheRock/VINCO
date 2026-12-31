-- What became of them: the day after an ambulance call of City jobs you hear of it, by letter or because somebody walks up to you.
-- In testing: not yet seen in the game.
--   A.add(q, how, value)   a patient of medic.lua is out of your hands. value 0 to 100: how well it went for them, all in all
--   A.tick()               now and then, never on a call: at most one a game day, the weightiest first; nothing is older than four days
-- What is kept: {name, key (their look), case, out = "well", "long" or "lost", why = "sent", "hid", "harm" or "signed", at (minutes of the game)}
-- Whoever thanks you calms you down a little; a family that asks why gets an answer from you, or none. Nothing here costs money.

return function(vh, H)
  local A = {}
  local S, ID = H.S, H.ID
  local function log(...) vh.log("city-jobs: " .. string.format(...)) end
  local NAMES = {"Alex", "Sam", "Robin", "Casey", "Morgan", "Riley", "Jamie", "Taylor", "Drew", "Quinn", "Jordan", "Avery"}
  local list = vh.store.get("after", {})
  if type(list) ~= "table" then list = {} end
  A.list = function() return list end
  local function keep() vh.store.set("after", list) end
  local lastDay = vh.store.get("after_day", -1)

  local WEIGHT = {lost = 4, sent = 3, hid = 3, harm = 2, signed = 2, well = 1, long = 1}
  function A.add(q, how, value)
    if not H.cfg().after or q.given then return end      -- somebody of another mod has a story of their own there
    local out = q.over == "lost" and "lost" or value >= 72 and "well" or "long"
    local why = q.wronged and "sent" or q.hid and "hid" or q.bads >= 2 and "harm" or q.signed and "signed" or nil
    if out == "well" and why ~= "hid" then why = nil end
    list[#list + 1] = {name = NAMES[math.random(#NAMES)], key = S.there(q.ped) and S.keep(q.ped) or nil, case = q.id, out = out, why = why, at = S.minute() + math.random(14, 24) * 60}
    while #list > 5 do table.remove(list, 1) end
    keep()
    log("%s, %s: %s%s, value %.0f", q.id, how, out, why and " (" .. why .. ")" or "", value)
  end

  -- ---------------------------------------------------------------- the words
  local CASE = {bleeding = "the wound", leg = "the broken leg", heart = "the heart attack", stroke = "the stroke", heat = "the heatstroke", sugar = "the blood sugar", asthma = "the asthma",
    allergy = "the allergy", overdose = "that evening", burn = "the burn", head = "the fall on the head", drunk = "that evening", panic = "the panic"}
  local WELL = {
    "I am back at home. They say it was close, and that somebody knew what to do. That was you.",
    "I do not remember your face, only your voice. It said: I am here. Thank you.",
    "The doctor says that the first minutes decide. You were there in the first minutes.",
  }
  local LONG = {
    "I am still in hospital, but it goes uphill. A nurse helped me to find out who you are. Thank you for coming.",
    "It takes longer than I hoped. But I can sit at the window again, and I wanted you to know.",
  }
  local ASK = {
    lost = "They did not make it. We were told that you were with them at the end. Did they say something? Were you in time?",
    sent = "You sent them home. In the night an ambulance had to come after all. They are still in hospital. Why did you not take them along?",
    hid = "The doctors looked for a day for something that you could have told them. Why did you not say it?",
    harm = "They are getting better, slowly. The hospital says that not everything went right out there. Is that so?",
  }
  local REPLY = {{id = "truth", text = "I tell you how it was"}, {id = "sorry", text = "I am sorry"}, {id = "no", text = "I cannot talk about it"}}
  local ANSWER = {
    truth = "Thank you. It is easier when you know it.",
    sorry = "I hear that you mean it. It does not bring anything back, but I hear it.",
    no = "Then somebody else will have to tell us.",
  }
  local SIGNED = "You told me, and I signed your paper all the same. Two days later I rang you after all. I should have listened to you."
  local function kind(e) return e.why or e.out == "lost" and "lost" or e.out end
  local function words(e)
    local k = kind(e)
    if ASK[k] then return ASK[k], true end
    if k == "signed" then return SIGNED, false end
    local from = k == "well" and WELL or LONG
    return from[(e.at + #e.name) % #from + 1], false
  end
  local function answered(id, k)                   -- -> what they say to it
    vh.emit("calm", {by = id == "truth" and 0.05 or id == "sorry" and 0 or -0.1})
    if id == "no" then S.deed("no answer", {points = -1, seen = "witness"}) end
    log("the family (%s): %s", k, tostring(id))
    return ANSWER[id]
  end

  -- ---------------------------------------------------------------- a letter
  local function letter(e)
    local text, asks = words(e)
    local id = "medic." .. e.at .. "." .. e.name
    e.sent = id
    vh.emit("mail", {from = ID, id = id, sender = asks and "The family of " .. e.name or e.name, subject = asks and "a question about " .. CASE[e.case] or "about " .. CASE[e.case], text = text, replies = asks and REPLY or nil})
    if not asks then vh.emit("calm", {by = 0.1}) end
  end
  vh.on("mail_reply", function(_, v)
    if type(v) ~= "table" or v.from ~= ID or type(v.id) ~= "string" or v.id:sub(1, 6) ~= "medic." or not ANSWER[v.reply] then return end
    local text = answered(v.reply, "letter")
    vh.emit("mail", {from = ID, sender = "The family", subject = "your answer", text = text})
  end)

  -- ---------------------------------------------------------------- somebody walks up to you
  local guest
  local function hidden(here)                      -- where somebody of the street walks whom you do not see
    for _, p in ipairs(vh.nearby_people(60, 24)) do
      local at = S.pos(p)
      if S.far(at, here) > 18 and not S.car(p) and not S.seen(at) then return {x = at.x + 1, y = at.y, z = at.z} end
    end
  end
  local function gone() if guest and guest.talk then vh.note_close(guest.talk) end guest = nil end
  local function speak(g)
    local e, text, asks = g.e, words(g.e)
    local options = asks and REPLY or {{id = "glad", text = "I am glad to see you"}, {id = "job", text = "That is what I am there for"}}
    g.talk = vh.talk{ped = g.q.ped, name = asks and "The family of " .. e.name or e.name, level = asks and 2 or 5, text = text, options = options, seconds = 40, on_answer = function(id)
      g.talk = nil
      if guest ~= g then return end
      if asks then
        local said = ANSWER[id] and answered(id, kind(e))
        if said then vh.note{kind = "info", title = "The family of " .. e.name, text = said, seconds = 7} end
      else
        vh.emit("calm", {by = 0.2})
        S.deed("thanks", {points = 1, seen = "witness"})
      end
      S.leave(g.q, "done")
    end}
    if not g.talk then S.leave(g.q, "no time") letter(e) end
  end
  local function visit(e)
    local p = S.me()
    if guest or not p or S.car(p) or S.hour() < 7 or S.hour() >= 22 or not S.mayCall() or S.room() == 0 then return false end      -- a letter then
    local _, asks = words(e)
    local from = hidden(S.pos(p))
    local key = not asks and e.key or S.passer(80)      -- their own look, or somebody of the family
    if not from or not key then return false end
    local q = S.person{model = key, at = from, name = e.name, stay = 180000, gone = function(how) local g = guest gone() if g and not g.spoke and how ~= "dead" then letter(e) end end}      -- the dead do not write
    if not q then return false end
    S.called()
    guest = {q = q, e = e, since = vh.ticks()}
    vh.native("TASK::TASK_GO_TO_ENTITY", q.ped, p, -1, 1.8, 1.4)
    log("somebody of yesterday comes to you: %s", kind(e))
    return true
  end
  local function walk()                            -- once a second while somebody comes
    local g, p = guest, S.me()
    if not g or g.spoke or not p or not S.alive(g.q.ped) then return end
    if not S.free() then return S.leave(g.q, "not now") end
    if S.far(S.pos(g.q.ped), S.pos(p)) < 3.2 and not S.car(p) then
      g.spoke = true
      vh.native("TASK::TASK_TURN_PED_TO_FACE_ENTITY", g.q.ped, p, -1, 0.0, 0.0, 0.0)
      speak(g)
    elseif vh.ticks() - g.since > 60000 then S.leave(g.q, "did not get to you") end
  end

  function A.tick(byForce)
    if not H.cfg().after or guest or H.call() or #list == 0 or not S.free() then return end
    local now, best = S.minute(), nil
    for i = #list, 1, -1 do if now - list[i].at > 4 * 1440 or list[i].at - now > 2 * 1440 then table.remove(list, i) keep() end end      -- too old; or an older save, whose clock is behind
    if S.day() == lastDay and not byForce then return end
    for i, e in ipairs(list) do if now >= e.at and (not best or WEIGHT[kind(e)] > WEIGHT[kind(list[best])]) then best = i end end
    if not best then return end
    local e = table.remove(list, best)
    for i = #list, 1, -1 do if now >= list[i].at then table.remove(list, i) end end      -- one of them speaks for that day
    lastDay = S.day()
    vh.store.set("after_day", lastDay)
    keep()
    if math.random(100) > 55 or not visit(e) then letter(e) end
  end
  vh.every(20000, function() if not vh.paused() then A.tick() end end)
  vh.every(1000, function() if guest and not vh.paused() then walk() end end)
  vh.on("player_spawned", function() list, lastDay = vh.store.get("after", {}), vh.store.get("after_day", -1) if type(list) ~= "table" then list = {} end gone() end)
  return A
end
