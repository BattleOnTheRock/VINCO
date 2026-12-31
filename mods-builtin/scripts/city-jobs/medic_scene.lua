-- What stands between you and the patient on an ambulance call of City jobs, and the calls of the city. In testing: not yet seen in the game.
--   not easy    somebody does not want help, or is drunk or afraid and angry; a relative stands in the way; the same lonely person rings again
--   not safe    a fight, or a smell of gas: wait at the corner until the police or the fire service are done. Going in has a price
--   several     two or three hurt: sort them first, red, yellow or green, then treat
--   the city    an incident of City services in which your role is needed is offered to you as the next call. Its people are not ours: they are
--               looked after and left where they are, never taken out of the world
-- Shared scene events: sends "duty_role", "incident_open", "incident_done", "incident_over", "incident_take"; hears "incident_state". Nobody answers: it goes on alone.
-- M is medic.lua: C, show(c, q, text), leave(c, q, how, now), log, say. H as there.

return function(vh, H, M)
  local Z = {}
  local S, J, ID, C = H.S, H.J, H.ID, M.C
  local function n(name, ...) return vh.native(name, ...) end
  local function cfg() return H.cfg() end
  local function one(list) return list[math.random(#list)] end
  local function chance(c) return math.random(100) <= c end
  local function note(who, text) vh.note{kind = "info", title = who, text = text, seconds = 7} end
  local function ask(c, q, o, fn)                  -- a question of this call: fn(id) once, id = nil without an answer; nothing when the call is gone
    if c.ask then vh.note_close(c.ask) end
    o.on_answer = function(id) if H.call() == c then c.ask = nil fn(id) end end
    o.seconds = o.seconds or 30
    c.ask = vh.talk(o)
    if not c.ask then c.quiet = vh.ticks() + 1000 end
  end

  -- ---------------------------------------------------------------- the lonely one
  local lonely = vh.store.get("lonely", {n = 0, day = 0})
  local LONELY = {
    {said = "I do not feel well. Could somebody come?", look = "They are well dressed for a sick person. The table is laid for two.", told = "It is better now that you are here. Would you like a coffee?"},
    {said = "It is me again. My heart, I think. Or the stomach.", look = "The same person as last time, and nothing wrong with them. They smile.", told = "I know that you have a lot to do. It is only so quiet in the evening."},
    {said = "I am sorry. I did not know whom else to ring.", look = "They are not ill. There are three cups on the wall, and only one is used.", told = "My sister used to ring on Sundays. She does not ring any more."},
  }
  local CASE = {id = "lonely", name = "Nothing at all", pose = "sit", hospital = "no", sink = 0, cap = 100, like = {"panic", "heart"}, low = {}, good = {calm = {2, 0}}, bad = {}}
  local function keepLonely() vh.store.set("lonely", lonely) end
  local function lonelyCase()
    if not cfg().people or lonely.over or lonely.day == S.day() or not chance(lonely.n > 0 and 18 or 8) then return end
    lonely.day = S.day()
    if lonely.sent then                            -- you told them not to ring: they waited too long this time
      lonely.sent, lonely.over = nil, true
      keepLonely()
      local q = C.new{id = "heart", kind = 2}
      q.said, q.told, q.condition = "You said that this number is for emergencies. I waited. But now it hurts since noon.", "I did not want to be a bother again.", math.max(34, q.condition - 16)
      return q
    end
    local v = LONELY[math.min(3, lonely.n + 1)]
    return {case = CASE, id = "lonely", name = CASE.name, said = v.said, condition = 96, first = 96, sink = 0, slow = 0, seen = {}, done = {}, gave = {}, bads = 0, goods = 1, hospital = "no", awake = true,
      look = v.look, told = v.told, pose = "sit", temper = "lonely"}
  end
  local function lonelyAsk(c, q)
    local t = {{id = "stay", text = "Sit with them for a while"}, {id = "rule", text = "This number is for emergencies"}}
    if lonely.n >= 1 then t[#t + 1] = {id = "help", text = "Ask the neighbourhood help to look in every day"} end
    ask(c, q, {ped = q.ped, name = "Patient", side = C.words(q), text = q.told, options = t}, function(id)
      if not id then c.quiet = vh.ticks() + 3000 return end
      local function done(text, stars, pay)
        q.temper, q.over, q.stars, q.quietly = nil, "free", stars, true
        c.text, c.pay = "Ambulance: " .. text, c.pay * pay
        M.log("the lonely one, call %d: %s", lonely.n + 1, id)
        lonely.n = lonely.n + 1
        keepLonely()
      end
      if id == "stay" then
        q.temper = nil
        c.busy = {q = q, text = "You sit with them", till = vh.ticks() + 8000, done = function() vh.emit("calm", {by = 0.05}) done("nobody was ill, and still it was good that you came", 5, 0.7) end}
      elseif id == "rule" then lonely.sent = true done("nobody was ill. They say sorry three times", 3, 0.7)
      else
        lonely.over = true
        S.deed("neighbourhood help", {points = 2, seen = "witness"})
        vh.emit("mail", {from = ID, sender = "Neighbourhood help", subject = "somebody you sent us", text = "We drink coffee there every day at four now. They tell everybody about you. Thank you for ringing us and not only driving on."})
        done("somebody will look in on them every day from now on", 5, 0.7)
      end
    end)
  end

  -- ---------------------------------------------------------------- not everybody wants you there
  local NO = {"I do not need a doctor. I need a moment, that is all.", "No hospital. Do you know what that costs?", "Leave it. Others need you more than I do."}
  local ANGRY = {"Hands off! Who are you anyway?", "Do not touch me! Where is my phone?", "I said go away! All of you!"}
  local function calmed(c, q, text) q.temper = nil c.quiet = 0 M.show(c, q, text) end
  local function refuse(c, q)
    ask(c, q, {ped = q.ped, name = "Patient", side = C.words(q), level = 2, text = q.no or one(NO), options = {{id = "listen", text = "Ask what they are afraid of"}, {id = "tell", text = "Tell them what may happen"},
      {id = "sign", text = "Let them sign, and go"}, {id = "push", text = "Take their arm all the same"}}}, function(id)
      if not id then c.quiet = vh.ticks() + 3000 return end
      if id == "listen" then      -- takes its time, but it works
        c.busy = {q = q, text = "You listen", till = vh.ticks() + 6000, done = function() calmed(c, q, "The bill, the job, the dog at home. Then: all right, have a look.") end}
      elseif id == "tell" then
        if q.tried or chance(60) then return calmed(c, q, "They think about it. Then they nod.") end
        q.tried, q.no = true, "You all say that. I still do not want it."
        c.quiet = 0
      elseif id == "sign" then
        q.signed = true
        M.leave(c, q, "free", vh.ticks())
      else
        q.bads, q.temper = q.bads + 1, "angry"
        c.quiet = 0
      end
    end)
  end
  local function angry(c, q)
    ask(c, q, {ped = q.ped, name = "Patient", side = C.words(q), level = 1, text = one(ANGRY), options = {{id = "quiet", text = "Speak quietly and keep your distance"}, {id = "firm", text = "One clear sentence: I am here to help"},
      {id = "hold", text = "Hold them down"}, {id = "police", text = "Step back and call the police"}}}, function(id)
      if not id then c.quiet = vh.ticks() + 3000 return end
      if id == "quiet" then c.busy = {q = q, text = "You speak quietly", till = vh.ticks() + 6000, done = function() calmed(c, q, "The voice gets lower. They let you come nearer.") end}
      elseif id == "firm" then
        if q.tried or chance(55) then return calmed(c, q, "They look at your bag, then at you. All right.") end
        q.tried, c.quiet = true, 0
      elseif id == "hold" then
        q.bads, q.condition = q.bads + 1, math.max(5, q.condition - 6)
        calmed(c, q, "You hold them until they give in. Nobody feels better for it.")
      else
        c.patrol = {id = ID .. ":p:" .. vh.ticks(), since = vh.ticks(), q = q}
        vh.emit("service_ask", {id = c.patrol.id, from = ID, kind = "patrol", at = {x = c.at.x, y = c.at.y, z = c.at.z}, text = "Somebody is angry at the ambulance"})
        M.say("a few steps back, and wait")
      end
    end)
  end
  local function patrol(c, now)                    -- it comes, or they calm down when nobody stands over them
    local w = c.patrol
    local since = now - w.since
    if not (w.state == "working" or not w.state and since > 9000 or (w.state == "none" or w.state == "gone") and since > 6000 or since > 90000) then return end
    c.patrol = nil
    vh.emit("service_done", {id = w.id})
    w.q.temper, c.quiet = nil, 0
    c.last = w.state == "working" and "An officer stands beside you. They are quiet now." or "With nobody standing over them they calm down."
  end
  vh.on("service_state", function(_, v)
    local c = H.call()
    if type(v) == "table" and c and c.patrol and c.patrol.id == v.id then c.patrol.state = v.state end
  end)

  -- ---------------------------------------------------------------- a relative
  local function kinAsk(c, q)
    c.kinAsked = true
    ask(c, q, {ped = c.kin.ped, name = "Somebody of the family", level = 2, seconds = 20, text = one({"Do something! Why does it take so long?", "What are you doing there? Is that right like that?", "They were fine this morning. They were fine!"}),
      options = {{id = "job", text = "Give them something to do"}, {id = "tell", text = "Say what you do, and why"}, {id = "away", text = "Send them away"}}}, function(id)
      c.quiet = 0
      if id == "job" then c.slower = 0.75 note("Somebody of the family", "The light? Like this? I hold it.")
      elseif id == "tell" then q.condition = math.min(100, q.condition + 2) note("Somebody of the family", "All right. I am here. I do not say anything any more.")
      else c.slower = 1.25 if id then note("Somebody of the family", "I will not go anywhere! That is my family!") end end
    end)
  end

  -- ---------------------------------------------------------------- not safe yet
  local DANGER = {
    fight = {kind = "violence", text = "They are still fighting there, and one of them has a bottle.", crew = "The police", talk = true},
    gas = {kind = "fire", text = "It smells of gas, and nobody knows where it comes from.", crew = "The fire service"},
  }
  local function safe(c, text)
    c.danger = nil
    M.say(text)
  end
  local function danger(c, d, now, here)           -- -> true while nobody can be treated
    local x = c.danger
    local w = DANGER[x.what]
    if x.told then c.till = c.till + 250 end       -- whoever waits at the corner is not late
    if d < 13 and x.told and not x.paid then       -- in the middle of it
      x.paid, c.slower = true, math.max(1.3, c.slower or 1)
      for _, q in ipairs(c.folk) do q.condition = math.max(20, q.condition - 6) end
      c.rushed = true
      if c.ask then vh.note_close(c.ask) c.ask = nil end
      safe(c, x.what == "gas" and "you hold your breath and pull them away from it. That was close" or "somebody pushes you, and it takes a while until they let you through")
      return false
    end
    if not x.told and d < 45 then
      x.told, x.till = true, now + math.random(25, 40) * 1000
      if c.ask then vh.note_close(c.ask) end
      local t = {{id = "wait", text = "Wait at the corner"}, {id = "in", text = "Go in all the same"}}
      if w.talk then table.insert(t, 2, {id = "talk", text = "Call out to them that you want to help"}) end
      ask(c, c.folk[1], {name = "Control room", text = w.text .. " " .. w.crew .. " is on its way.", options = t, seconds = 20}, function(id)
        if id == "talk" then if chance(50) then return safe(c, "they look at you, then at the one on the ground. The bottle goes down") end M.say("they do not even look at you. Better wait") end
      end)
      return true
    end
    if x.told and d >= 13 then
      if x.state == "safe" or x.state == "clear" or x.answered and x.danger == false then safe(c, w.crew:sub(1, 1):lower() .. w.crew:sub(2) .. " says that it is safe now") return false end
      local alone = not x.answered or x.state == "refused"
      if alone and now > x.till or now > x.till + 120000 then safe(c, w.crew:sub(1, 1):lower() .. w.crew:sub(2) .. " says that it is safe now") return false end
    end
    return true
  end

  -- ---------------------------------------------------------------- several hurt: sort them first
  local function tagFor(q)
    if q.arrest or q.case.urgent and q.condition < 68 or q.condition < 50 then return "red" end
    return (q.hospital ~= "no" or q.condition < 70) and "yellow" or "green"
  end
  local function sort(c, q)
    ask(c, q, {ped = q.ped, name = "Patient", side = C.words(q), text = q.look, options = {{id = "red", text = "Red: at once"}, {id = "yellow", text = "Yellow: they can wait a little"}, {id = "green", text = "Green: they can wait"},
      {id = "none", text = "No time to sort, I begin here"}}}, function(id)
      if not id then c.quiet = vh.ticks() + 3000 return end
      q.tag = id
      c.quiet = 0
      if id == "none" then return end
      local want = tagFor(q)
      if id == want then q.report = (q.report or 0) + 4 elseif want == "red" and id == "green" then q.mistag = true end
      M.log("sorted as %s, was %s", id, want)
      for _, o in ipairs(c.folk) do if not o.tag and not o.over then return M.say("and the next one") end end
      M.say("sorted. The red ones first")
      c.quiet = vh.ticks() + 2500
    end)
  end

  -- ---------------------------------------------------------------- what medic.lua asks
  function Z.case() return lonelyCase() end
  function Z.begin(c, at, h)                       -- what is special about this call
    local q = c.folk[1]
    if q.id == "lonely" then return end
    local extra = cfg().scenes and math.random(100) or 101
    if extra <= 16 and h and S.room() >= 2 then
      for i = 1, extra <= 6 and S.room() >= 3 and 2 or 1 do
        local ped = H.person(H.beside(at, h, 5.0, i == 1 and 5 or -5))
        if ped then
          n("TASK::TASK_STAND_STILL", ped, -1)
          local o = C.new{only = {"bleeding", "leg", "head", "burn", "panic"}, drugs = cfg().drugs}
          o.ped, c.folk[#c.folk + 1], c.people[#c.people + 1] = ped, o, ped
        end
      end
      if #c.folk > 1 then M.log("%d hurt", #c.folk) note("Control room", "There is more than one. Have a look at all of them before you begin.") end
    elseif extra <= 30 then
      c.danger = {what = chance(65) and "fight" or "gas"}
      c.incident = ID .. ":" .. vh.ticks()
      vh.emit("incident_open", {id = c.incident, from = ID, kind = DANGER[c.danger.what].kind, at = {x = c.at.x, y = c.at.y, z = c.at.z}, hurt = #c.folk, trapped = 0, fire = false, danger = true, mine = true, text = DANGER[c.danger.what].text})
    end
    for _, o in ipairs(c.folk) do
      if not cfg().people then o.temper = nil
      elseif o.awake and not o.temper and #c.folk == 1 then
        local r = math.random(100)
        o.temper = r <= 14 and "refuse" or r <= 22 and "angry" or nil
      end
      if not o.awake then o.temper = nil end
    end
    if cfg().people and #c.folk == 1 and not c.danger and S.room() >= 2 and chance(22) then c.wantsKin = true end
  end
  -- Before you can do anything for q. d: how far you are from the nearest. -> true while something else comes first
  function Z.first(c, q, d, now, here, foot)
    if c.danger and danger(c, d, now, here) then return true end
    if c.wantsKin and d < 60 and not c.kin then      -- they stand there as you come
      c.wantsKin = nil
      local at = S.pos(q.ped)
      local key = S.passer(80) or S.there(q.ped) and vh.model_key(q.ped)
      local k = key and S.person{model = key, at = {x = at.x + 1.6, y = at.y + 0.8, z = at.z}, pose = "stressed", name = "Somebody of the family", stay = 600000, gone = function() c.kin = nil end}
      if k then c.kin, q.company = k, true end
    end
    if c.patrol then patrol(c, now) return true end
    if c.ask or c.busy or not foot or d > M.TOUCH or now < (c.quiet or 0) or q.arrest then return false end
    if #c.folk > 1 and not q.tag then sort(c, q) return true end
    if q.temper and q.awake then
      if q.temper == "lonely" then if q.seen.look or q.seen.told then lonelyAsk(c, q) return true end return false end
      if q.temper == "refuse" then refuse(c, q) else angry(c, q) end
      return true
    end
    if c.kin and not c.kinAsked and q.goods > 0 then kinAsk(c, q) return true end
    return false
  end
  function Z.line(c)                               -- while it is not safe, and while you wait for the police
    if c.patrol then return {left = "Patient", mid = "Wait for the police"} end
    if c.danger and c.danger.told then return {left = "Patient", mid = "Not safe yet, wait at the corner", warn = true} end
  end
  function Z.over(c, q)                            -- one of them is looked after
    local id = c.city or c.incident
    if id then vh.emit("incident_done", {id = id, from = ID, what = "hurt", n = 1, text = q.over == "lost" and "Somebody did not make it" or "The ambulance looks after them"}) end
  end
  function Z.clear(c)                              -- the call is gone, for whatever reason
    if c.kin then S.leave(c.kin, "over") end
    if c.patrol then vh.emit("service_done", {id = c.patrol.id}) end
    if c.city then
      for _, q in ipairs(c.folk) do if q.over == "ride" and S.alive(q.ped) and S.car(q.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0) end end
      local open = #c.folk == 0
      for _, q in ipairs(c.folk) do open = open or not q.over end
      if open then vh.emit("incident_take", {id = c.city, from = ID, role = "medic", on = false}) end
    elseif c.incident then
      local open = false
      for _, q in ipairs(c.folk) do open = open or not q.over end
      if open then vh.emit("incident_over", {id = c.incident}) end
    end
  end

  -- ---------------------------------------------------------------- the calls of the city
  local told = {}                                  -- incident -> {ped text, ...} the middle told us of
  local asked = {}
  local ONLY = {crash = {"bleeding", "leg", "head", "panic"}, violence = {"bleeding", "head", "panic"}, fire = {"burn", "panic", "asthma"}, rescue = {"leg", "head", "heat"}}
  function Z.hurt(v) told[v.incident] = told[v.incident] or {} told[v.incident][tostring(v.ped)] = true end
  local function lies(p)
    if n("PED::IS_PED_RAGDOLL", p) then return true end
    local h, m = n("ENTITY::GET_ENTITY_HEALTH", p), n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)
    return type(h) == "number" and type(m) == "number" and m > 0 and h <= m * 0.6
  end
  local function find(c)                           -- who is hurt there: those we were told of, else who lies near the place
    local known = told[c.city] or {}
    for _, p in ipairs(vh.nearby_people(80, 48)) do
      if #c.folk >= c.most then break end
      local key, there = tostring(p), false
      for _, q in ipairs(c.folk) do there = there or q.ped == p end
      if not there and S.alive(p) and p ~= S.me() and (known[key] or next(known) == nil and S.far(S.pos(p), c.at) < 25 and lies(p)) and not (vh.has("story_person") and vh.story_person(p) and not known[key]) then
        local q = C.new{only = ONLY[c.what], drugs = cfg().drugs}
        q.ped, q.given = p, true
        c.folk[#c.folk + 1] = q
      end
    end
  end
  function Z.city(c, now, here)                    -- a call of the city whose people are not found yet -> true: wait
    if not c.city or #c.folk >= c.most or #c.folk > 0 and c.met then return false end
    local d = S.far(here, c.at)
    if d < 60 and now >= (c.findAt or 0) then c.findAt = now + 1000 find(c) end
    if #c.folk > 0 then return false end
    if c.danger then danger(c, d, now, here) return true end
    if d < 20 then c.there = c.there or now end
    if c.there and now - c.there > 12000 then
      H.clear()
      H.wait(10)
      M.say("nobody is hurt here any more")
    end
    return true
  end
  local function take(v)
    local d = S.far(S.pos(S.me()), v.at)
    vh.emit("incident_take", {id = v.id, from = ID, role = "medic", on = true})
    local c = {kind = 2, at = {x = v.at.x, y = v.at.y, z = v.at.z}, till = H.seconds(240), held = 0, people = {}, pay = 250 + d / 3, state = "help", condition = 60, need = 20, folk = {}, city = v.id, what = v.kind,
      most = math.max(1, math.min(3, math.floor(tonumber(v.hurt) or 1)))}
    if v.danger == true then c.danger = {what = v.kind == "fire" and "gas" or "fight", told = true, answered = true, danger = true, till = vh.ticks() + 60000} end
    H.set(c)
    H.mark(c.at, "Patient", "green")
    M.log("a call of the city: %s, %s, %d hurt", tostring(v.id), tostring(v.kind), c.most)
    vh.notify(string.format("Ambulance: %d hurt, %s away", c.most, J.dist(d)))
  end
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or type(v.id) ~= "string" then return end
    local c = H.call()
    if c and (c.incident == v.id or c.city == v.id) then
      local x = c.danger
      if x then x.answered, x.state, x.danger = true, v.state, v.danger end
      if c.city and (v.state == "over" or v.state == "refused") and not c.met then H.clear() H.wait(8) M.say("others were there first") end
      return
    end
    if v.state == "over" or v.state == "clear" or v.state == "refused" then asked[v.id], told[v.id] = nil, nil return end
    if v.medic ~= "you" or c or asked[v.id] or not H.working() or H.job() ~= 2 or not cfg().care or not cfg().scenes or not S.free() then return end
    if type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or (tonumber(v.hurt) or 0) < 1 then return end
    v.at.z = tonumber(v.at.z) or 0.0
    asked[v.id] = true
    J.ask(string.format("The police are asking for an ambulance: %d hurt, %s away. Do you take it?", math.floor(v.hurt), J.dist(S.far(S.pos(S.me()), v.at))), "Control room", "I take it", "Another one", function(yes)
      if yes and H.working() and not H.call() then take(v) end
    end)
  end)

  -- ---------------------------------------------------------------- which role you are in
  local role = false
  local function tellRole()
    local on = H.working() and H.job() == 2
    if on or role then vh.emit("duty_role", {from = ID, role = "medic", on = on}) end
    role = on
  end
  vh.every(3000, function() if not vh.paused() then tellRole() end end)
  vh.on("player_spawned", function() asked, told, lonely = {}, {}, vh.store.get("lonely", {n = 0, day = 0}) end)
  vh.on_stop(function() if role then vh.emit("duty_role", {from = ID, role = "medic", on = false}) end end)
  return Z
end
