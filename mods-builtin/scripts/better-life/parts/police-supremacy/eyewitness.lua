-- Police Supremacy, you as a witness (in testing): an officer has dealt with somebody near you, or the police came to a crash or a fight,
-- and you stood there. Once a day at most, and only when nobody else drops in on you.
--   you saw     what the card says, and it is thrown each time: the one in handcuffs may be the wrong one
--   the truth   helps the case, and this officer remembers it: one thing they held against you is forgotten (beat.lua)
--   look away   nothing follows. So does no answer, and walking away
--   a lie       may be found out the next day, and that is a small matter of its own with a fine
--   accused     sometimes the one they hold points at you, and somebody else says you only stood there. Say it as it was, point at somebody
--               else (that is a lie like every other one), or say nothing. They compare what they heard; nobody is taken in for it
--   stay here   accused, and you did not blame somebody else: the officer asks you to wait 15 seconds until they have compared it. Walk off and
--               you hear it once more; walk on, and it is a small matter. Your controls stay yours. A car, a mission, the officer gone: it is off
-- Tested outside the game only.
return function(vh, H, S)                         -- H: what main.lua lends
  local cfg = H.cfg
  local E = {}
  local NEAR, SAW, WAIT = 7, 30, 40000             -- metres to talk; metres in which you saw it; ms the officer waits
  local at                                        -- {cop, what, since, panel, right, saw}
  local later = vh.store.get("eyewitness", {})    -- what comes of it: {who, day, name, area, what, how}
  if type(later) ~= "table" then later = {} end
  local seen = {}                                 -- incidents that were asked about
  local function log(text, ...) H.log("eyewitness: " .. string.format(text, ...)) end
  local function save() vh.store.set("eyewitness", later) end
  -- right: they have the right one. wrong: they have not. For each what you saw, and what a lie would be.
  E.SAW = {
    ["a fight"] = {right = {"The one they hold hit first.", "They only hit back"}, wrong = {"The other one hit first. The one they hold only hit back.", "The one they hold hit first"}},
    ["a car theft"] = {right = {"They pulled the driver out and wanted the car.", "It was their own car"}, wrong = {"It was their own car, and the other one sat in it.", "They pulled the driver out"}},
    ["shots fired"] = {right = {"The one they hold shot first, and at nobody who was armed.", "Somebody else shot, and ran"}, wrong = {"Somebody else shot first, and ran.", "The one they hold shot first"}},
    crash = {right = {"One of them drove far too fast.", "They both drove slowly"}, wrong = {"A dog ran into the road. Nobody drove too fast.", "One of them drove far too fast"}},
  }
  local STAY, ROOM = 15000, 9                      -- ms; metres from the officer
  local stay                                       -- {cop, name, since, told, text}
  function E.free(why, text)                       -- the one way out of the waiting
    local w = stay
    if not w then return end
    stay = nil
    vh.task_line("eyewitness")
    log("waiting over: %s", why)
    if text then vh.note{kind = "info", title = w.name, text = text} end
  end
  local function hold(cop, name, text)
    if not H.cfg.eyewitness_stay then return vh.note{kind = "info", title = name, text = text} end
    stay = {cop = cop, name = name, since = vh.ticks(), text = text}
    vh.note{kind = "info", title = name, text = "Stay here for a moment. I ask the others, and then you hear from me"}
  end
  function E.waits(now, busy)                      -- twice a second while you wait
    local w, me = stay, S.me()
    if not w then return end
    if not me or busy or not S.free() or S.car(me) or not S.alive(w.cop) then return E.free("not now") end
    local left = STAY - (now - w.since)
    if left <= 0 then return E.free("compared", w.text) end
    local d = S.far(S.pos(w.cop), S.pos(me))
    if d > 45 then return E.free("they went away from you") end
    if d > ROOM then
      if not w.told then w.told = now vh.notify("Police: I said, stay here. Come back, please")
      elseif now - w.told > 6000 then
        E.free("you walked off", "Then I write down that you did not wait")
        return H.walked(w)
      end
    else w.told = nil end
    vh.task_line("eyewitness", {left = "Wait here", mid = "The officer asks the others", right = math.ceil(left / 1000) .. " s", progress = 1 - left / STAY, warn = d > ROOM})
  end
  vh.every(400, function() if stay and not vh.paused() then E.waits(vh.ticks(), H.busy()) end end)
  function E.on() return at ~= nil or stay ~= nil end
  function E.over(why)
    local v = at
    if not v then return end
    at = nil
    if v.panel then vh.note_close(v.panel) end
    log("over: %s", why)
  end
  local function today() local d = vh.store.get("eyewitness.day", nil) return d == S.day() end
  -- Somebody is held, or the police stand at a crash. cop: the officer who asks
  function E.offer(what, cop, place)
    if at or stay or not cfg.eyewitness or not E.SAW[what] or today() then return false end
    local me = S.me()
    if not me or S.car(me) or S.far(S.pos(me), place) > SAW or not S.mayCall(10, true) or math.random(100) > 60 then return false end
    at = {what = what, cop = cop, since = vh.ticks(), right = math.random(100) <= 65}
    at.accused = what ~= "crash" and math.random(100) > 75 or nil      -- it is you they point at
    at.saw = E.SAW[what][at.right and "right" or "wrong"]
    vh.store.set("eyewitness.day", S.day())
    S.called()
    log("asked about %s, they have the %s one%s", what, at.right and "right" or "wrong", at.accused and ", and they point at you" or "")
    vh.notify(at.accused and "Police: the one they hold says it was you. An officer wants to hear your side. Walk up to them if you like" or "Police: an officer wants to know what you saw. Walk up to them if you like")
    return true
  end
  local function answer(v, id)
    local f = H.beat().officer(v.cop)
    local name = f and "Officer " .. f.name or "An officer"
    E.over(tostring(id))
    if v.accused and id == "away" then return hold(v.cop, name, "That is your right. Somebody else saw it, too, and we ask them again") end
    if id ~= "truth" and id ~= "lie" then return end
    later[#later + 1] = {who = H.who(), day = S.day() + 1, name = name, area = S.area(), what = v.what, how = id, right = v.right, accused = v.accused}
    while #later > 5 do table.remove(later, 1) end
    save()
    if id == "lie" then return vh.note{kind = "info", title = name, text = "Good to know. We will look at that again"} end
    H.beat().kind(f)
    S.deed("witness", {points = 1, seen = "officer", who = name})
    if v.accused then return hold(v.cop, name, "The two of you say the same, and one says something else. You can go") end
    vh.note{kind = "info", title = name, text = v.right and "Thank you. That is what we needed" or "Then we have the wrong one here. Thank you for saying it"}
  end
  local function ask(v)
    if v.accused then
      v.panel = vh.talk{ped = v.cop, name = "An officer", side = "They point at you", text = "The one we hold says it was you. Somebody else says you only stood there. What do you say?", seconds = 40, options = {
        {id = "truth", text = "I stood there and had nothing to do with it"}, {id = "away", text = "I say nothing"}, {id = "lie", text = "It was the one next to me, I saw it", danger = true}}, on_answer = function(id)
        v.panel = nil
        if at == v then answer(v, id) end
      end}
      if not v.panel then E.over("there is no room for a question") end
      return
    end
    v.panel = vh.talk{ped = v.cop, name = "An officer", side = "You saw it", text = "You stood over there. What did you see? (" .. v.saw[1] .. ")", seconds = 40, options = {
      {id = "truth", text = "Say it as it was"}, {id = "away", text = "I looked the other way"}, {id = "lie", text = v.saw[2], danger = true}}, on_answer = function(id)
      v.panel = nil
      if at == v then answer(v, id) end
    end}
    if not v.panel then E.over("there is no room for a question") end
  end
  local TOLD = {
    truth = {"Your word counted. They were found guilty", "Your word counted. They sent the right one home"},
    lie = {"They let the wrong one go, and nobody knows why", "They kept the wrong one, and nobody knows why"},
  }
  local CLEAR = {truth = "Nobody says any more that it was you", lie = "They asked the one you pointed at. That one is still angry"}
  local function hear()                           -- a day later; one at a time
    for i, r in ipairs(later) do
      if type(r) ~= "table" or r.day > S.day() + 1 then table.remove(later, i) return save() end      -- an older save was loaded
      if r.day <= S.day() and (r.who == nil or r.who == H.who()) then
        table.remove(later, i)
        save()
        if r.how == "lie" and math.random(100) <= 45 then
          vh.notify("Police: what you said as a witness was not true. That is a matter of its own now")
          return H.lied(r)
        end
        return vh.note{kind = "info", title = r.name, text = r.accused and CLEAR[r.how] or TOLD[r.how][r.right and 1 or 2]}
      end
    end
  end
  vh.on("incident_state", function(_, v)          -- City services: the police are at a crash or a fight
    if type(v) ~= "table" or v.police ~= "here" or v.mine or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or not tonumber(v.at.z) then return end
    local id, what = tostring(v.id), v.kind == "crash" and "crash" or v.kind == "violence" and "a fight" or nil
    if not what or seen[id] then return end
    local cop = H.near(v.at, 25)
    if not cop then return end
    seen[id] = true
    E.offer(what, cop, v.at)
  end)
  function E.tick(now, busy)                      -- once a second
    local v, me = at, S.me()
    if not me or not cfg.eyewitness then return E.over("switched off") end
    if not v then if not busy and S.free() and not S.engaged() then hear() end return end
    if busy or not S.free() or S.car(me) or not S.alive(v.cop) then return E.over("not now") end
    local d = S.far(S.pos(v.cop), S.pos(me))
    if v.panel then if d > 16 then E.over("you walked away") end return end
    if d <= NEAR then return ask(v) end
    if now - v.since > WAIT or d > 60 then E.over("you did not come") end
  end
  function E.reset() E.over("a load"); E.free("a load"); seen = {} end
  return E
end
