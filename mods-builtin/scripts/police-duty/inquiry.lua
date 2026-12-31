-- Police duty, after a shot or somebody hurt by you (in testing): an officer from inside comes and asks three questions.
--   the facts      are known before the first question: who began, armed or not, warned or not, given up already, and whether somebody else
--                  was hit. What you say is held against them, so the truth is always the better answer
--   justified      they were armed, had not given up, and nobody else was hit: nothing follows
--   not justified  standing, and the shift is over. For somebody unarmed, or who had nothing to do with it, and dead: some days without duty
--   the way back   the days go by; one talk at the desk of any station takes one of them off
-- Nobody comes in a car, in a mission or on a call: they wait up to ten minutes, and then the facts decide without you, as if you had said nothing.
-- An open file lies in the store ("duty", field ask) until it is decided: a load, a cell or switching the mod off and on does not make it go
-- away. The store follows the save, so a save from before the shot knows nothing of it.
-- Tested outside the game only: the officer has not been seen in the game yet.
return function(vh, H, S, U)                      -- H: main.lua's table
  local n, cfg, my = H.n, H.cfg, U.my
  local I = {}
  local file                                      -- {facts, at, state, q, said, no, panel}
  local SOON, LATE, LONG = 25000, 600000, 5       -- ms; ms; days, the most there can be
  local OFFICER = {"s_f_x_ca_policeambient_00", "s_m_x_ca_policeambient_00"}
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: inquiry: " .. string.format(text, ...)) end
  local function mine(p, me, car) return n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, true) == true or car ~= nil and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, car, true, true) == true end

  function I.mine(p) local me = S.me() return me ~= nil and S.there(p) and mine(p, me, S.car(me)) end      -- was it you?
  function I.busy() return file ~= nil end
  function I.here() return file ~= nil and file.state ~= "waits" end      -- the officer is on the way or asks: no call meanwhile
  function I.fair(f) return f.armed and not f.up and not f.other end
  function I.weight(f) return I.fair(f) and 0 or (f.dead and not f.armed or f.other == "dead") and 3 or (f.dead or f.other) and 2 or 1 end
  function I.note(f)                              -- facts: {dead, armed, warned, began, up (had given up), other ("hurt" or "dead")}
    if not cfg.inquiry then return end
    if file then if I.weight(f) > I.weight(file.facts) and file.state == "waits" then file.facts = f; my.ask = f; U.save() end return end
    file = {facts = f, at = vh.ticks() + SOON, since = vh.ticks(), state = "waits", said = {}, no = 0}
    if my.ask ~= f then my.ask = f; U.save() end
    log("dead %s, armed %s, began %s, warned %s, given up %s, others %s", tostring(f.dead), tostring(f.armed), tostring(f.began), tostring(f.warned), tostring(f.up), tostring(f.other))
  end
  function I.call(c, result)                      -- a call of main.lua is over: is there something to ask about?
    local me = S.me()
    if not cfg.inquiry or not me then return end
    local car, other = S.car(me), nil
    if c.shot or car then
      for _, p in ipairs(vh.nearby_people(60, 32)) do
        if p ~= c.suspect and p ~= me and mine(p, me, car) then other = S.alive(p) and (other or "hurt") or "dead" end
      end
    end
    local hit = (result == "dead" or c.shot) and S.there(c.suspect) and mine(c.suspect, me, car)
    if not hit and not other then return end
    I.note{dead = hit and result == "dead" or nil, armed = c.kind.armed ~= nil, warned = c.kind.warned == true or c.gaveUp ~= nil, began = c.kind.armed ~= nil and (c.kind.began == true or not c.kind.scene), up = hit and (c.state == "hands up" or c.state == "stunned") or nil, other = other}
  end
  function I.over(why)                            -- the one way out
    local f = file
    if not f then return end
    file = nil
    if f.panel then vh.note_close(f.panel) end
    if f.q and not f.q.over then S.leave(f.q, "done") end
    if why ~= "stopped" and my.ask then my.ask = nil; U.save() end      -- stopped: a load, a cell, the mod: it is asked again afterwards
    log("over: %s", why)
  end

  -- ---------------------------------------------------------------- what follows
  local function days() return my.off and tonumber(my.off.till) and my.off.till - S.day() or 0 end
  function I.off()                                -- no duty: the reason and what helps, or nil
    local left = days()
    if left > LONG then my.off = nil; U.save() return nil end      -- an older save was loaded
    if left <= 0 then return nil end
    return (left == 1 and "You are off duty because of a shot, one day to go" or string.format("You are off duty because of a shot, %d days to go", left)) .. (my.off.talked and "" or ". A talk at the desk of a station makes it one less")
  end
  local function decide(f)
    local facts, said, lies = f.facts, f.said, 0
    if said.began ~= nil and said.began ~= (facts.began == true) then lies = lies + 1 end
    if said.armed ~= nil and said.armed ~= (facts.armed == true) then lies = lies + 1 end
    if said.warned ~= nil and said.warned ~= (facts.warned == true) then lies = lies + 1 end
    local weight = I.weight(facts)
    log("weight %d, %d answers that do not fit", weight, lies)
    I.over("decided")
    if weight == 0 then
      if lies == 0 then return say("the shots were justified. Nothing is noted") end
      U.standing(-3 * lies)
      return say("the shots were justified, but what you said does not fit. That is noted")
    end
    local honest = lies == 0 and (said.began ~= nil or said.armed ~= nil or said.warned ~= nil)
    U.standing(-({8, 12, 15})[weight] // (honest and 2 or 1))
    local off = weight == 3 and 2 or 0
    if lies > 0 and weight > 1 then off = off + 1 end
    if H.arc then H.arc.told({what = {text = "the shot"}}, off > 0 and "off" or "noted") end
    if U.shift() then U.finish() end
    H.duty(false)
    if off > 0 then
      my.off = {till = S.day() + off}
      U.save()
      vh.note{kind = "alarm", title = "Police duty", text = I.off(), seconds = 12}
    else say(honest and "the shot was not justified. You said how it was, and that counts. The shift is over" or "the shot was not justified. The shift is over") end
  end
  local ASK = {
    {id = "began", text = "Who began?", yes = "They came at me", no = "It was me who began", skip = "I would rather not say"},
    {id = "armed", text = "Did they have a weapon?", yes = "Yes, they had one", no = "No, they had none", skip = "I could not see it"},
    {id = "warned", text = "Did you warn them?", yes = "Yes, more than once", no = "No, there was no word", skip = "It went too fast"},
  }
  local function ask(f)
    f.no = f.no + 1
    local a = ASK[f.no]
    if not a then return decide(f) end
    f.panel = vh.talk{ped = f.q and S.alive(f.q.ped) and f.q.ped or nil, name = f.q and "Officer from inside" or "Officer from inside, on the radio", side = string.format("Question %d of 3", f.no), seconds = 45,
      text = f.no == 1 and (f.facts.other and "Somebody got hurt who had nothing to do with it. I have seen the place. Who began?" or "There was a shot. I have seen the place, and now I want to hear you. Who began?") or a.text,
      options = {{id = "yes", text = a.yes}, {id = "no", text = a.no}, {id = "skip", text = a.skip}}, on_answer = function(id)
        f.panel = nil
        if file ~= f then return end
        if id == "yes" then f.said[a.id] = true elseif id == "no" then f.said[a.id] = false end      -- no answer: nothing was said, and nothing is a lie
        ask(f)
      end}
    if not f.panel and file == f then f.no = f.no - 1; f.state, f.at = "waits", vh.ticks() + 10000 end
  end
  function I.tick(now)                            -- once a second
    local f = file
    if not f then
      if cfg.inquiry and type(my.ask) == "table" then I.note(my.ask) end      -- one that was cut off: it begins again
      return
    end
    if f.state == "waits" then
      if now - f.since > LATE then return decide(f) end
      if now < f.at or not U.free() or S.car(S.me()) then return end
      if f.no > 0 or f.q then f.state = "asks" return ask(f) end
      f.state = "comes"
      vh.after(0, function()
        if file ~= f then return end
        local at = S.room() > 0 and U.spot(35, 15, 60)
        f.q = at and S.person{model = OFFICER[math.random(#OFFICER)], at = at, name = "Officer from inside", gone = function() f.q = nil end} or nil
        f.at = vh.ticks()
        if f.q then n("TASK::TASK_GO_TO_ENTITY", f.q.ped, S.me(), -1, 2.0, 1.6); say("an officer from inside is on the way to you. Stay here for a moment") end
      end)
    elseif f.state == "comes" and now - f.since > LATE + 60000 then return decide(f)      -- you were never free for them
    elseif f.state == "comes" and not H.call() and not H.scene.on() and not S.car(S.me()) then
      if not f.q and now - f.at > 1500 or f.q and (S.far(S.pos(f.q.ped), S.pos(S.me())) < 3.5 or now - f.at > 40000) then f.state = "asks"; ask(f) end
    end
  end
  -- The talk at a desk, once. While it runs no key is offered at the station (duty.lua): the hint would lie over the question.
  local talkingAt
  function I.talking() return talkingAt ~= nil and vh.ticks() - talkingAt < 45000 end
  function I.desk()
    if I.talking() then return end
    talkingAt = vh.ticks()
    vh.talk{name = "Desk officer", text = "I have read it. What would you do another time?", seconds = 40, options = {{id = "talk", text = "Speak first, and wait for the backup"}, {id = "same", text = "The same again"}}, on_answer = function(id)
      talkingAt = nil
      if not id or not my.off then return end
      if id == "same" then return say("then you had better stay at home until it is over") end
      my.off.talked, my.off.till = true, my.off.till - 1
      U.save()
      say(I.off() and "that is what I wanted to hear. One day less" or "that is what I wanted to hear. You may come back")
    end}
  end
  function I.canTalk() return I.off() ~= nil and not my.off.talked end
  return I
end
