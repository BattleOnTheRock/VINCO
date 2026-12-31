-- City services, the emergency call: something happened to somebody else, and you call the control room. It asks three things: what happened, how
-- many are hurt, whether it is dangerous. Who comes, and in which order, follows from what you say (incident.lua). They see what is true when they are
-- there: more hurt than you said wait longer, a weapon you did not mention stops the medics, and nothing at all is a false alarm.
--   the call       from the City app, a contact, the mod's page, or one key beside somebody who is badly hurt
--   until they come   the control room says what to do, and you can stay with the hurt one and talk
--   a false alarm  the first one is a warning; from then on $150, as an offence to Police Supremacy when that is on
--   the day after  now and then a letter of thanks from the one you stayed with
-- Built and tested outside the game.

return function(vh, H)
  local n, S, cfg, crews = H.n, H.S, H.cfg, H.crews
  local function log(...) H.log("emergency call: " .. string.format(...)) end
  local FALSE, AROUND, PAUSE = 150, 40, 60000    -- dollars; metres round you that count; ms between two calls
  local E = {}
  local call                                     -- {kind, hurt, danger, at, who, panel, id, stays}
  local readyAt, no = 0, 0
  local offer                                    -- {ped, prompt, till}: the key beside somebody
  local asked = {}                               -- tostring(ped) -> when it was offered
  local letters, alarms = {}, 0                  -- the thanks still to come: {day, area}; how many false alarms there were
  function E.reload()                            -- another save, another day
    letters, alarms = {}, tonumber(vh.store.get("alarms", 0)) or 0
    for _, t in ipairs(vh.store.get("thanks", {}) or {}) do if type(t) == "table" and tonumber(t.day) then letters[#letters + 1] = t end end
  end
  E.reload()

  local WHAT = {{id = "crash", text = "There was an accident"}, {id = "fire", text = "Something is burning"}, {id = "collapse", text = "Somebody is lying here"}, {id = "violence", text = "Somebody was attacked"}}
  local HURT = {{id = "0", text = "Nobody is hurt"}, {id = "1", text = "One person"}, {id = "3", text = "Several"}, {id = "?", text = "I cannot see that from here"}}
  local DANGER = {{id = "no", text = "No, it is quiet"}, {id = "armed", text = "Somebody has a weapon"}, {id = "fuel", text = "It burns, or smells of fuel"}, {id = "?", text = "I do not know"}}
  local ADVICE = {
    crash = "Stay beside the road and do not pull anybody out unless it burns. Talk to them until the medics are here.",
    fire = "Keep away, with the wind in your back, and keep others away. Do not go back for things.",
    collapse = "Stay with them, keep them warm and give them nothing to drink. Talk to them.",
    violence = "Do not go near. Get out of sight and wait for the police. The medics come when it is safe.",
  }

  local function share(p) return (n("ENTITY::GET_ENTITY_HEALTH", p) or 0) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
  local function story(p) return vh.has("story_person") and vh.story_person(p) == true end
  local function hurtOnes(at, metres, most)      -- who lies there badly hurt, the nearest first
    local list = {}
    for _, p in ipairs(vh.nearby_people(metres + 20, 32)) do
      if p ~= H.me() and crews.alive(p) and not story(p) and crews.flat(crews.pos(p), at) < metres and share(p) < (most or 0.5) then list[#list + 1] = p end
    end
    table.sort(list, function(a, b) return crews.flat(crews.pos(a), at) < crews.flat(crews.pos(b), at) end)
    return list
  end
  local function wreck(at)                       -- a car that will not go on, near the place
    for _, v in ipairs(vh.has("nearby_vehicles") and vh.nearby_vehicles(AROUND, 16) or {}) do
      if crews.flat(crews.pos(v), at) < AROUND and (tonumber((n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", v))) or 1) < 0.6 then return v end
    end
  end
  local function truth(at)                       -- what is really there: {hurt, fire, crash, danger}
    local t = {who = hurtOnes(at, AROUND)}
    t.hurt = #t.who
    t.fire = (tonumber((n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", {x = at.x, y = at.y, z = at.z}, AROUND + 0.0))) or 0) > 0 or H.fire.find ~= nil and H.fire.find() ~= nil
    t.wreck = wreck(at)
    t.crash = t.wreck ~= nil
    t.shots = H.report.truth("shots", at) == "yes" or H.report.truth("fight", at) == "yes"
    return t
  end
  E.look = truth

  -- ---------------------------------------------------------------- what it was worth
  local function falseAlarm(area, at)
    alarms = alarms + 1
    vh.store.set("alarms", alarms)
    local times = alarms
    log("nothing of it is true, false alarm number %d", times)
    if times == 1 and not (H.strict and H.strict()) then      -- life is "strict" ("tone"): no warning, the first one costs already
      vh.note{kind = "alarm", title = "Control room", text = "There is nothing here. Somebody else had to wait for this. We leave it at a warning."}
      return S.deed("false_alarm", {points = -1, seen = "officer", at = at})
    end
    local fine = S.cost(FALSE)
    vh.note{kind = "alarm", title = "Control room", text = times == 1 and "A false alarm. This one costs money." or "Another false alarm. This one costs money.", amount = "$" .. fine}
    if H.runs("police-supremacy") then
      vh.emit("offence", {id = H.ID .. ":alarm" .. times, from = H.ID, what = "false alarm", key = "false_alarm", grade = 1, seen = "officer", evidence = 80, fine = fine, area = area, day = S.day()})
    else H.charge("False alarm", fine) end
    S.deed("false_alarm", {points = -3, seen = "officer", at = at})
  end
  local function thanks()                        -- once a minute: the letters of the day before
    local today, left = S.day(), {}
    if #letters == 0 or S.hour() < 9 or not S.me() then return end
    for _, t in ipairs(letters) do
      if t.day ~= today then
        local text = "You stayed with me in " .. tostring(t.area) .. " until help came. I do not remember much, but I remember your voice. Thank you."
        if H.runs("phone") then vh.emit("mail", {from = H.ID, sender = "Somebody you helped", subject = "Thank you", text = text}) else vh.note{kind = "info", title = "A letter for you", text = text} end
        S.deed("thanked", {points = 2, seen = "witness", area = t.area})
      else left[#left + 1] = t end
    end
    if #left == #letters then return end
    letters = left
    vh.store.set("thanks", letters)
  end
  vh.every(60000, thanks)
  E.thanks = thanks

  -- ---------------------------------------------------------------- with the hurt one, until they come
  local SAID = {
    {"My leg ... I cannot feel my leg.", "It is cold. Why is it so cold?", "Please do not go away.", "What happened? I do not remember it."},
    {"You are not alone. Help is on the way", "I hear them. You are doing well.", "All right. I hold on to that."},
    {"Where does it hurt?", "Everywhere. My side, most of all.", "My head. It is only my head, I think."},
    {"Tell me about somebody at home", "My sister. She waits with dinner. Somebody has to call her.", "I have a dog. He will stand at the door all night."},
  }
  local function pick(list, from) return list[math.random(from or 1, #list)] end
  local function stopStay(c) if c.prompt then vh.note_close(c.prompt) c.prompt = nil end end
  local function stay(c, ped)
    if call ~= c or c.prompt or not vh.has("prompt") then return end
    c.with = ped
    c.prompt = vh.prompt{text = "Talk to them", entity = ped, radius = 3.0, on_use = function()
      if call ~= c or c.talking or not crews.alive(ped) then return end
      local options = {}
      for i = 2, #SAID do if not (c.saidWhat or {})[i] then options[#options + 1] = {id = tostring(i), text = SAID[i][1]} end end
      if #options == 0 then return H.say("you hold their hand. That is enough now") end
      c.talking = vh.talk{ped = ped, name = "Somebody who is hurt", text = c.saidWhat and "Are you still there?" or pick(SAID[1]), options = options, seconds = 20, on_answer = function(id)
        c.talking = nil
        local i = tonumber(id)
        if call ~= c or not i or not SAID[i] then return end
        c.saidWhat = c.saidWhat or {}
        c.saidWhat[i], c.stays = true, (c.stays or 0) + 1
        vh.notify("\"" .. pick(SAID[i], 2) .. "\"")
      end}
    end}
  end

  -- ---------------------------------------------------------------- the scene that comes of it
  local function ended(c, why)
    if call ~= c then return end
    call = nil
    stopStay(c)
    if c.talking then vh.note_close(c.talking) end
    readyAt = vh.ticks() + PAUSE
    if why ~= "done" then return end
    local good = 2 + math.min(2, c.stays or 0)
    S.deed("called_help", {points = good, seen = "officer", at = c.at})
    if (c.stays or 0) >= 2 then
      if #letters < 4 then letters[#letters + 1] = {day = S.day(), area = c.area} end
      vh.store.set("thanks", letters)
    end
    vh.note{kind = "info", title = "Control room", text = c.wrong and "It is over. Next time say what you see: they came prepared for something else." or "It is over, everybody is looked after. You did the right thing."}
  end
  local function check(c, i)                     -- the first of them is there and sees what is true
    local t = truth(c.at)
    log("said: hurt %s, danger %s, %s. There is: hurt %d, fire %s, a wreck %s, shots %s", c.hurt, c.danger, c.kind, t.hurt, tostring(t.fire), tostring(t.crash), tostring(t.shots))
    if t.hurt == 0 and not t.fire and not t.crash and not t.shots and not c.saw then
      H.incident.finish("false alarm", true)
      return falseAlarm(c.area, c.at)
    end
    if t.hurt > i.hurt then
      c.wrong = true
      vh.notify("Control room: there are more hurt than you said. Some of them have to wait")
    elseif t.hurt < i.hurt and i.hurt > 0 and not c.saw then i.trapped = math.min(i.trapped, t.hurt) end
    i.hurt = (t.hurt > 0 or not c.saw) and t.hurt or math.min(i.hurt, 1)
    for _, p in ipairs(t.who) do i.who[tostring(p)] = true end
    if t.fire and not i.fire then
      c.wrong = true
      i.fire, i.wasFire = true, true
      vh.notify("Control room: you did not say that it burns. The fire service is only called now")
    elseif not t.fire and i.fire then i.fire = false end
    i.most = math.max(i.most, i.hurt)
    H.incident.soon(i)
  end
  local function send(c)
    local t = truth(c.at)
    local first = t.who[1]
    local place = first and crews.pos(first) or c.at
    c.saw = t.hurt > 0 or t.fire or t.crash or t.shots      -- it was true when you called, whatever they find
    c.at, c.area = {x = place.x, y = place.y, z = place.z}, S.area(place)
    no = no + 1
    c.id = H.ID .. ":call" .. no
    local who = {}
    for _, p in ipairs(t.who) do who[#who + 1] = tostring(p) end
    local hurt = tonumber(c.hurt) or 1
    local v = {id = c.id, from = H.ID, kind = c.kind, at = c.at, hurt = c.kind == "collapse" and math.max(1, hurt) or hurt, who = who, fire = c.kind == "fire" or c.danger == "fuel" and t.fire, mine = true,
      danger = c.danger == "armed" or c.kind == "violence" and c.danger == "?"}
    local i, why = H.incident.open(v, {check = function(i) check(c, i) end, ended = function(w) ended(c, w) end, surprised = function()
      if c.danger == "armed" or call ~= c then return end
      c.wrong = true
      vh.notify("Control room: you did not say that somebody is armed. The medics pull back until the police have it")
    end})
    if not i then
      call = nil
      return H.say("nobody can come now: " .. tostring(why))
    end
    log("%s, hurt %s, danger %s, %d hurt seen", c.kind, c.hurt, c.danger, t.hurt)
    vh.note{kind = "info", title = "Control room", text = "Help is on the way. " .. (c.danger == "armed" and ADVICE.violence or ADVICE[c.kind])}
    if first and c.danger ~= "armed" then stay(c, first) end
  end

  -- ---------------------------------------------------------------- the three questions
  local function ask(c, text, options, answer)
    local function got(id, why)
      c.panel = nil
      if call ~= c then return end
      if id == nil or id == "end" then
        call = nil
        log("hung up (%s)", tostring(why))
        return
      end
      answer(id)
    end
    local me = H.me()
    if vh.has("phone_call") then c.panel = vh.phone_call{name = "Control room", icon = "shield", text = text, options = options, seconds = 40, on_answer = got} end      -- in the phone while it is in the hand
    if c.panel then return end
    if vh.has("talk") and me and n("PED::IS_PED_ON_FOOT", me) then c.panel = vh.talk{name = "Control room", text = text, options = options, seconds = 40, on_answer = got}
    else c.panel = vh.decide{title = "Control room", text = text, options = options, confirm = "Say it", cancel = "Hang up", seconds = 40, on_answer = got} end
    if not c.panel then call = nil H.say("nobody picks up. Try it again") end
  end
  function E.why()                               -- why you cannot call now, or nil
    if not cfg.incident then return "Switched off on the mod's page" end
    if call then return "They know about it" end
    if H.incident.now() then return "They are at a scene already" end
    if vh.ticks() < readyAt then return "The line is busy, try again in a minute" end
    return H.busy()
  end
  function E.start(ped)
    local why = E.why()
    if why then return H.say(why) end
    E.close()
    local here = ped and crews.alive(ped) and crews.pos(ped) or H.posOf(H.me())
    local c = {at = {x = here.x, y = here.y, z = here.z}}
    call = c
    ask(c, "Emergency control room. What happened?", WHAT, function(kind)
      c.kind = kind
      ask(c, "Is somebody hurt? How many?", HURT, function(hurt)
        c.hurt = hurt
        ask(c, "Is it dangerous there?", DANGER, function(danger)
          c.danger = danger
          send(c)
        end)
      end)
    end)
  end

  -- ---------------------------------------------------------------- one key beside somebody who needs it
  local eventAt = -99999                         -- an event of another mod asks its own questions
  vh.on("event_running", function(_, v) if type(v) == "table" and v.id ~= H.ID then eventAt = vh.ticks() end end)
  function E.close() if offer then if offer.prompt then vh.note_close(offer.prompt) end offer = nil end end
  vh.every(2000, function()
    local now = vh.ticks()
    if offer and (now > offer.till or not crews.alive(offer.ped) or E.why() or crews.flat(crews.pos(offer.ped), H.posOf(H.me())) > 10) then E.close() end
    if offer or not cfg.incident or not cfg.helpcall or not vh.has("prompt") or now - eventAt < 8000 or E.why() or H.incident.onDuty() or S.engaged() or H.report.case() then return end
    local me = H.me()
    if n("PED::IS_PED_SHOOTING", me) == true or n("PED::IS_PED_IN_MELEE_COMBAT", me) == true or not n("PED::IS_PED_ON_FOOT", me) then return end
    for _, p in ipairs(hurtOnes(H.posOf(me), 7, 0.4)) do
      local key = tostring(p)
      if now - (asked[key] or -1e9) > 180000 and not S.taken(p) and n("PED::IS_PED_HUMAN", p) == true and n("PED::IS_PED_IN_COMBAT", p, me) ~= true then
        asked[key] = now
        offer = {ped = p, till = now + 20000}
        offer.prompt = vh.prompt{text = "Call for help", entity = p, radius = 5.0, on_use = function() E.start(p) end}
        return
      end
    end
  end)
  function E.busy() return call ~= nil end
  function E.alarms() return alarms end           -- how many false alarms the control room has written down
  function E.text() return call and (call.id and "help is on the way" or "you are on the phone") or "no call" end
  function E.stop()
    E.close()
    local c = call
    call = nil
    if not c then return end
    stopStay(c)
    for _, k in ipairs({"panel", "talking"}) do if c[k] then vh.note_close(c[k]) end end
  end
  return E
end
