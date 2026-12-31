-- Crime scene, the people at the tape: passers-by who stop and look, now and then one who does not accept the tape, the officer you can talk to,
-- and a team of the television.
--   passers-by   are borrowed from the street, never made: they walk up, look or film, and walk on. An officer sends some of them away
--   trouble      at most one for each scene, and rare. It has a sign before: somebody gets louder. relative: runs in, is held and led back; film: wants
--                a picture from inside; drunk: does not understand; angry: goes at an officer and is arrested (arrest.lua, the patrol car of City services)
--   press        films, asks an officer, somebody who saw it, and you ("crime_scene_quote")
-- On duty as police you may settle the trouble yourself. Whoever shoots there empties the place: everybody is let go at once.
return function(vh, X)
  local S = X.S
  local function n(...) return X.n(...) end
  local P = {}
  local list = {}                                -- those who look on: {ped, key, i, k, to, step, since, till, pose}
  local arrest = X.arrest

  local function walk(ped, to, fast) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", ped, {x = to.x, y = to.y, z = to.z}, fast and 3.0 or 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end      -- 3 runs, 2 only walks (measured)
  local function face(ped, at) n("TASK::TASK_TURN_PED_TO_FACE_COORD", ped, {x = at.x, y = at.y, z = at.z}, 1500) end
  local function fit(p)
    return S.alive(p) and p ~= S.me() and not S.car(p) and not S.taken(p) and n("PED::IS_PED_HUMAN", p) and not (vh.has("story_person") and vh.story_person(p)) and
      not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and not X.isCop(p) and n("PED::IS_PED_FLEEING", p) ~= true and n("PED::IS_PED_IN_MELEE_COMBAT", p) ~= true
  end
  local function drop(g, stay)                   -- they go on with their own life
    for i, o in ipairs(list) do if o == g then table.remove(list, i) break end end
    S.claim(g.ped, false)
    if not S.alive(g.ped) then return end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", g.ped, false)      -- also those who stay: else they film on while shots are fired
    if stay then return end
    if S.car(g.ped) or n("PED::IS_PED_FLEEING", g.ped) == true then return end
    S.still(g.ped)
    n("TASK::TASK_WANDER_STANDARD", g.ped, 10.0, 0)
  end
  P.drop = drop
  function P.count() return #list end
  function P.lookers() return list end

  -- ---------------------------------------------------------------- those who look on
  local POSES = {"phone", "photo", "camera", "arms", "arms", "wait"}
  local nextLook, nextSend, shotAt = 0, 0, -1e9
  local function spot(sc)                        -- a free place at the tape: nobody stands inside somebody else
    for k = 0, 7 do
      for i = 1, 2 do
        local taken = false
        for _, g in ipairs(list) do if g.i == i and g.k == k then taken = true end end
        if not taken then return i, k, X.road.view(sc.plan, i, (k % 2 == 0 and 1 or -1) * ((k + 1) // 2)) end
      end
    end
  end
  local function join(sc, now)
    for _, p in ipairs(vh.nearby_people(90, 32)) do
      local at = S.pos(p)
      local d = S.far(at, sc.at)
      if d < 45 and not X.road.inside(sc.plan, at) and math.abs(at.z - sc.at.z) < 5 and not sc.met[tostring(p)] and fit(p) then
        sc.met[tostring(p)] = true
        if math.random() < 0.55 then              -- the others have seen it before, or are in a hurry
          local i, k, to = spot(sc)
          if not i then return end
          S.claim(p)
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
          list[#list + 1] = {ped = p, key = tostring(p), i = i, k = k, to = to, step = "walk", since = now, till = now + 40000 + math.random(0, 60000), pose = POSES[math.random(#POSES)]}
          walk(p, to)
          return
        end
      end
    end
  end
  local function looker(sc, g, now)
    if not S.alive(g.ped) or S.car(g.ped) then return drop(g, true) end
    if g.step == "busy" then return end          -- they are in a scene of their own
    if n("PED::IS_PED_FLEEING", g.ped) == true then return drop(g, true) end
    if now > g.till then return drop(g) end
    if g.step == "walk" then
      if S.far(S.pos(g.ped), g.to) < 1.5 then g.step, g.since = "look", now face(g.ped, sc.at) vh.after(1200, function() if g.step == "look" and S.alive(g.ped) then S.pose(g.ped, g.pose) end end)
      elseif now - g.since > 45000 then return drop(g)
      elseif now - (g.asked or g.since) > 6000 then g.asked = now walk(g.ped, g.to) end
    end
  end

  -- ---------------------------------------------------------------- trouble
  local t                                        -- {kind, g, ped, step, since, cop, copN, by, prompt}
  local KINDS = {{"relative", 35}, {"film", 30}, {"drunk", 20}, {"angry", 15}}
  local SIGN = {relative = "Somebody at the tape shouts a name", film = "Somebody holds a phone over the tape and leans in", drunk = "Somebody at the tape sways and laughs", angry = "Somebody at the tape gets louder and louder"}
  local ENDS = {relative = "They are led back and somebody stays with them", film = "The picture is gone, and so are they", drunk = "They find their way out again", angry = "They are taken along"}
  function P.trouble() return t end
  local function note(sc, text) if X.near() < 45 and X.cfg().notes then vh.note{kind = "info", title = "At the tape", text = text} end X.log("trouble: %s", text) end
  local function unprompt() if t and t.prompt then vh.note_close(t.prompt) t.prompt = nil end if t and t.panel then vh.note_close(t.panel) t.panel = nil end end
  local function post(i)                         -- the officer goes back to where he stood
    local sc = X.scene()
    if sc and sc.cordon and sc.cordon.state == "working" then X.post(sc, i) end
  end
  local function settled(how, text)
    local x = t
    if not x then return end
    unprompt()
    t = nil
    if text and X.scene() then note(X.scene(), text) end
    X.log("trouble over: %s, %s", x.kind, how)
    if how == "arrest" and S.alive(x.ped) then
      for i, o in ipairs(list) do if o == x.g then table.remove(list, i) break end end
      local cop = x.cop and S.alive(x.cop) and x.cop or nil
      if cop then n("TASK::TASK_HANDS_UP", x.ped, 15000, cop, -1, 0) n("TASK::TASK_ARREST_PED", cop, x.ped) end
      local ok = arrest.take(x.ped, {cops = {cop}, back = function() post(x.copN) end})
      vh.after(20000, function() S.claim(x.ped, false) end)
      if ok == false then drop(x.g) post(x.copN) end
      if x.by == "you" then S.deed("arrest", {points = 1, seen = "witness"}) end
      return
    end
    post(x.copN)
    if S.alive(x.ped) then
      local sc = X.scene()
      if sc then walk(x.ped, X.road.view(sc.plan, x.g.i, 4)) end
      vh.after(5000, function() drop(x.g) end)
    else drop(x.g, true) end
  end
  P.settled = settled
  local function begin(sc, g, now, kind)
    t = {kind = kind, g = g, ped = g.ped, step = "sign", since = now}
    g.step, g.till = "busy", now + 180000
    S.still(g.ped)
    face(g.ped, sc.at)
    vh.after(900, function() if t and t.g == g and S.alive(g.ped) then S.pose(g.ped, kind == "film" and "photo" or kind == "drunk" and "drunk" or "stressed") end end)
    note(sc, SIGN[kind])
  end
  function P.roll(sc)                            -- once for each scene: will there be any, when and which
    local share = ({0, 12, 25, 50})[X.cfg().trouble or 2] or 12
    if math.random() * 100 >= share then return end
    local roll, sum = math.random() * 100, 0
    for _, k in ipairs(KINDS) do sum = sum + k[2] if roll < sum then sc.trouble = {kind = k[1], at = vh.ticks() + 35000 + math.random(0, 60000)} return end end
  end
  local TALK = {
    relative = {text = "Let me through! I know them! Please!", calm = "You put an arm round them and walk them back.", firm = "They cry, but they stop."},
    film = {text = "I am allowed to film here. This is a free country.", calm = "They look at the ground, and delete it.", firm = "They walk backwards, still filming, until they stand outside."},
    drunk = {text = "Is there a party? I heard there is a party.", calm = "You turn them round by the shoulders. They thank you.", firm = "They salute, and march off."},
    angry = {text = "Get out of my way. You never do anything for us!", calm = "It takes a while. Then the shoulders go down.", firm = "They spit on the ground, and come a step closer."},
  }
  local function onDutyPrompt()                  -- you are the police here
    if t.prompt or t.panel or not X.duty("police") or not vh.has("prompt") then return end
    t.prompt = vh.prompt{text = "Speak to them", entity = t.ped, radius = 3, on_use = function()
      local x = t
      if not x or x.panel or not S.alive(x.ped) then return end
      if x.prompt then vh.note_close(x.prompt) x.prompt = nil end
      x.by, x.since = "you", vh.ticks()
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", x.ped, S.me(), 4000, 0.0, 0.0, 0.0)
      x.panel = vh.talk{ped = x.ped, name = "At the tape", text = TALK[x.kind].text, seconds = 20, options = {{id = "calm", text = "Talk to them calmly"}, {id = "firm", text = "Step back, now"}, {id = "arrest", text = "Arrest them", danger = true}},
        on_answer = function(id)
          x.panel = nil
          if t ~= x then return end
          if id == "arrest" then return settled("arrest", "You take them along") end
          if id == "calm" and (x.kind ~= "angry" or math.random() < 0.6) then S.deed("calm", {points = 1, seen = "witness"}) return settled("calm", TALK[x.kind].calm) end
          if id == "firm" and x.kind ~= "angry" then return settled("firm", TALK[x.kind].firm) end
          x.by, x.since = nil, vh.ticks()         -- it did not help: the officers do it
          if id then vh.notify(TALK.angry.firm) end
        end}
    end}
  end
  local STEP = {}
  function STEP.sign(sc, now)
    if now - t.since < 6000 then return end
    t.step, t.since = "in", now
    S.still(t.ped)
    local at, i = S.pos(t.ped), t.g.i
    t.copN = sc.cordon and sc.cordon.crew and #sc.cordon.crew > 1 and i or 1
    t.cop = X.member(sc.cordon, t.copN)
    local d = math.max(0.1, S.far(at, sc.at))
    t.to = {x = at.x + (sc.at.x - at.x) / d * 6, y = at.y + (sc.at.y - at.y) / d * 6, z = at.z}
    walk(t.ped, t.to, t.kind == "relative" or t.kind == "angry")
    if t.cop then
      vh.say(t.cop, "go_away")
      vh.emit("service_order", {id = sc.cordon.id, n = t.copN, to = {x = (at.x + t.to.x) / 2, y = (at.y + t.to.y) / 2, z = at.z}, look = at, fast = true, key = "stop"})
    end
  end
  STEP["in"] = function(sc, now)
    onDutyPrompt()
    if t.by == "you" then if now - t.since > 30000 then t.by, t.since = nil, now end return end
    local met = t.cop and S.alive(t.cop) and S.far(S.pos(t.cop), S.pos(t.ped)) < 2.5
    if not met and now - t.since < (X.duty("police") and 25000 or 9000) then
      if now - (t.asked or t.since) > 3000 then t.asked = now walk(t.ped, t.to, t.kind == "relative" or t.kind == "angry") end
      return
    end
    if t.kind == "angry" and t.cop and S.alive(t.cop) then      -- two and a half seconds, then he has them
      t.step, t.since = "fight", now
      vh.say(t.ped, "insult")
      n("TASK::TASK_COMBAT_PED", t.ped, t.cop, 0, 2, 0, 0)
      return
    end
    t.step, t.since = "talk", now
    n("TASK::CLEAR_PED_TASKS", t.ped, false, false)
    if t.cop then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", t.ped, t.cop, 4000, 0.0, 0.0, 0.0) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", t.cop, t.ped, 4000, 0.0, 0.0, 0.0) end
    if t.kind == "relative" then S.pose(t.ped, "stressed") end
  end
  function STEP.talk(sc, now)
    if now - t.since < (t.kind == "relative" and 9000 or 6000) then return end
    if t.kind == "relative" and sc.press and sc.press.state == "working" then X.quote("family", nil, "We only wanted to know if it is really them.") end
    if t.kind == "drunk" and math.random() < 0.4 then return settled("arrest", "They come back a third time, and are taken along") end
    settled("led back", ENDS[t.kind])
  end
  function STEP.fight(sc, now)
    if now - t.since < 2500 then return end
    n("TASK::CLEAR_PED_TASKS", t.ped, false, false)
    settled("arrest", ENDS.angry)
  end
  local function tickTrouble(sc, now)
    if t then
      if not S.alive(t.ped) then return settled("gone") end
      return STEP[t.step](sc, now)
    end
    if sc.trouble and now > sc.trouble.at and sc.cordon and sc.cordon.state == "working" then
      for _, g in ipairs(list) do
        if g.step == "look" then local kind = sc.trouble.kind sc.trouble = nil return begin(sc, g, now, kind) end      -- it is one who has been standing there
      end
    end
  end
  function P.make(kind)                          -- the page's test: whoever stands there
    local sc = X.scene()
    if not sc or t then return false end
    sc.trouble = {kind = kind, at = 0}
    return true
  end

  -- ---------------------------------------------------------------- talking to an officer, and to somebody at the tape
  local prompts = {}                             -- {id, ped, till}
  local function rumour(sc)
    local HEARD = {murder = {"Somebody lies there. They will not get up again.", "I heard shouting, then nothing.", "They say it was about money. They always say that."},
      shooting = {"Five shots, one after the other. I counted.", "A car drove off, a dark one. Or a blue one.", "First I thought it was fireworks."}, robbery = {"Somebody ran past me with a bag.", "It took less than a minute."},
      arson = {"It smelt of petrol before it burned.", "Somebody stood over there and watched it burn."}, hit_and_run = {"It did not even slow down.", "Half of the number plate had a seven in it."}, assault = {"Three against one. Nobody did anything.", "They knew each other, I think."},
      accident = {"I heard the brakes, and then the noise.", "They came over the junction far too fast.", "I hope they get them out in time."}}
    local l = HEARD[sc.kind] or HEARD.assault
    return l[math.random(#l)]
  end
  P.rumour = rumour
  local function talkOfficer(sc, cop)
    local options = {{id = "what", text = "What happened here?"}}
    if not sc.statement then options[#options + 1] = {id = "saw", text = "I saw something"} end
    if X.mine(sc) and not sc.guilty.owned then options[#options + 1] = {id = "me", text = "It was me", danger = true} end
    options[#options + 1] = {id = "bye", text = "Never mind"}
    vh.say(cop, "greet")
    vh.talk{ped = cop, name = "Officer", text = sc.state == "closed" and "Stay behind the tape, please." or "We are just closing the road. Please keep back.", seconds = 25, options = options, on_answer = function(id)
      if X.scene() ~= sc or not id or id == "bye" then return end
      if id == "what" then
        local many = sc.follows and "A bad accident. They are being helped, and that takes as long as it takes." or sc.dead > 0 and "Somebody has died. That is all I may say." or "Somebody was badly hurt. That is all I may say."
        vh.note{kind = "info", title = "Officer", text = sc.solved and "We know who it was. Thank you for asking." or many}
      elseif id == "me" then
        sc.guilty.owned, sc.solved = true, true
        vh.emit("record_set", {id = sc.guilty.id, confessed = true, who = sc.guilty.who})
        vh.emit("police_called", {from = X.ID})
        n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", S.me(), 1)
        vh.note{kind = "alarm", title = "Officer", text = "Put your hands where I can see them. Slowly."}
        X.log("you said that it was you")
      else
        sc.statement = true
        if X.mine(sc) then                        -- you tell them something that is not true
          local good = X.trace.sum(sc) < 40
          sc.spoilt = (sc.spoilt or 0) + (good and 12 or -10)
          vh.note{kind = "info", title = "Officer", text = good and "A tall one, you say, who ran towards the water. Thank you, that helps." or "That does not fit with what we found. Stay in town, please."}
          X.log("a false statement, %s", good and "believed" or "not believed")
        else
          for i, f in ipairs(sc.traces) do if not f.found then X.trace.found(sc, i, "you") break end end
          S.deed("statement", {points = 2, seen = "officer"})
          vh.note{kind = "info", title = "Officer", text = "Thank you. That is more than most people do."}
        end
      end
    end}
  end
  local function offers(sc, now)
    for i = #prompts, 1, -1 do local q = prompts[i] if now > q.till or not S.alive(q.ped) or t and t.ped == q.ped then vh.note_close(q.id) table.remove(prompts, i) end end
    if not vh.has("prompt") or #prompts > 1 or X.duty() or X.near() > 60 or not S.me() or S.car(S.me()) then return end
    local me = S.pos(S.me())
    local function offer(ped, text, fn)
      for _, q in ipairs(prompts) do if q.ped == ped then return end end
      local id = vh.prompt{text = text, entity = ped, radius = 2.5, on_use = fn}
      if id then prompts[#prompts + 1] = {id = id, ped = ped, till = now + 15000} end
    end
    for i = 1, 2 do
      local cop = X.member(sc.cordon, i)
      if cop and S.alive(cop) and S.far(S.pos(cop), me) < 6 and not (t and t.copN == i) then offer(cop, "Talk to the officer", function() talkOfficer(sc, cop) end) end
    end
    for _, g in ipairs(list) do
      if g.step == "look" and not g.asked_ and S.far(S.pos(g.ped), me) < 4 then
        offer(g.ped, "Ask what happened", function() g.asked_ = true vh.say(g.ped, "greet") vh.note{kind = "info", title = "Somebody at the tape", text = rumour(sc)} end)
      end
    end
  end

  -- ---------------------------------------------------------------- the second officer asks somebody who saw it
  local SAW = {{"A witness saw a car drive off, and remembers half of the number plate.", 14}, {"A witness saw somebody run away, but not the face.", 6}, {"A witness heard it, and saw nothing.", 0}}
  local function asks(sc, now)
    local q = sc.asks
    if sc.follows or sc.asksDone or t or sc.state ~= "closed" or not sc.cordon or sc.cordon.state ~= "working" then
      if q and t then X.post(sc, 2) sc.asks = nil end      -- something else is more urgent
      return
    end
    if not q then
      if now - sc.closedAt < 25000 then return end
      for _, g in ipairs(list) do
        if g.step == "look" then
          local at = S.pos(g.ped)
          g.till = math.max(g.till, now + 40000)
          sc.asks = {g = g, since = now}
          vh.emit("service_order", {id = sc.cordon.id, n = 2, to = {x = at.x - 0.9, y = at.y - 0.6, z = at.z}, look = at, pose = "notes", key = "ask"})
          return
        end
      end
      return
    end
    if not S.alive(q.g.ped) or q.g.step ~= "look" or now - q.since > 45000 then X.post(sc, 2) sc.asks, sc.asksDone = nil, now - q.since > 45000 or nil return end
    if q.there and not q.said then q.said = true face(q.g.ped, S.pos(X.member(sc.cordon, 2) or q.g.ped)) vh.say(q.g.ped, "greet") end
    if q.there and now - q.there > 11000 then
      sc.asks, sc.asksDone = nil, true
      local saw = SAW[sc.guilty and sc.guilty.mask and 2 or math.random(#SAW)]
      sc.traces[#sc.traces + 1] = {what = "witness", text = saw[1], points = saw[2], at = S.pos(q.g.ped)}
      X.trace.found(sc, #sc.traces, "an officer who asked")
      X.post(sc, 2)
    end
  end
  function P.at(sc, v) if v.key == "ask" and sc.asks then if v.ok == false then sc.asks.since = -1e9 else sc.asks.there = vh.ticks() end end end

  -- ---------------------------------------------------------------- the press
  local W = {officer = {{"no_comment", "The police say nothing yet."}, {"saw", "The police ask everybody who was near to come forward."}},
    witness = {{"saw", "I heard it, and then it was very quiet."}, {"saw", "Somebody ran past me. I only saw the shoes."}, {"nothing", "I only came because of the lights."}},
    crash = {{"saw", "I heard the brakes, and then the noise."}, {"saw", "Everybody ran over there to help them."}, {"nothing", "I only came because of the lights."}}}
  local ANSWERS = {
    saw = "I saw somebody run away.", nothing = "I only came by. I saw nothing.", no_comment = "I have nothing to say about that.", lie = "I was at home. I heard about it from you.", proud = "Some people get what they deserve."}
  local function press(sc, now)
    local job = sc.press
    if not job or job.state ~= "working" then return end
    local step = job.step or 0
    if job.next and now < job.next then return end
    job.step = step + 1
    if step == 0 then                            -- pictures first
      job.next = now + 14000
      local i = 1
      job.line = i
      vh.emit("service_order", {id = job.id, n = 1, to = X.road.view(sc.plan, i, -3), look = sc.at, pose = "notes", key = "film"})
      vh.emit("service_order", {id = job.id, n = 2, to = X.road.view(sc.plan, i, -4.5), look = sc.at, pose = "camera", key = "film"})
    elseif step == 1 then                        -- the officer
      job.next = now + 12000
      local q = W.officer[math.random(#W.officer)]
      vh.after(8000, function() if X.scene() == sc then X.quote("officer", q[1], q[2]) end end)
      vh.emit("service_order", {id = job.id, n = 1, to = X.road.view(sc.plan, job.line, 2.2), look = (X.road.post(sc.plan, job.line)), pose = "notes", key = "officer"})
    elseif step == 2 then                        -- somebody who stands there
      job.next = now + 12000
      for _, g in ipairs(list) do
        if g.step == "look" then
          local at = S.pos(g.ped)
          vh.emit("service_order", {id = job.id, n = 1, to = {x = at.x + 1.1, y = at.y + 0.4, z = at.z}, look = at, pose = "notes", key = "witness"})
          vh.after(7000, function() if X.scene() == sc and S.alive(g.ped) then local l = sc.follows and W.crash or W.witness local q = l[math.random(#l)] X.quote("witness", q[1], q[2]) end end)
          return
        end
      end
      job.next = now
    elseif step < 9 then                         -- you, when you stand there: she waits a while for you
      job.next = now + 6000
      local me = S.me()
      local who = X.member(job, 1)
      if not me or not who or S.car(me) or X.road.inside(sc.plan, S.pos(me)) and not X.duty() or S.far(S.pos(me), S.pos(who)) > 16 or not X.cfg().interview or not S.free() then return end
      job.step = 9
      job.next = now + 30000
      local options = {}
      if X.duty() then options = {{id = "no_comment", text = "No comment"}, {id = "saw", text = "We ask everybody who saw something to call"}}
      else
        options = {{id = "saw", text = "I saw somebody"}, {id = "nothing", text = "I saw nothing"}, {id = "no_comment", text = "Leave me alone"}}
        if X.mine(sc) then options = {{id = "lie", text = "I was at home"}, {id = "no_comment", text = "Leave me alone"}, {id = "proud", text = "They had it coming", danger = true}} end
      end
      vh.say(who, "greet")
      vh.talk{ped = who, name = "Reporter", text = X.duty() and "Can you tell our viewers what happened here?" or "You were near, weren't you? Did you see anything?", seconds = 25, options = options, on_answer = function(id)
        if X.scene() ~= sc then return end
        job.next = vh.ticks() + 2000
        if not id then return end
        local text = X.duty() and id == "saw" and "We ask everybody who saw something to call us." or ANSWERS[id]
        X.quote("player", id, text)
        if id == "proud" then
          sc.spoilt = (sc.spoilt or 0) - 15
          vh.note{kind = "alarm", title = "Reporter", text = "The officer behind you turns round and has heard that, too."}
        end
      end}
    else
      vh.emit("service_done", {id = job.id})
      job.next = now + 600000
    end
  end

  -- ---------------------------------------------------------------- once a second
  function P.tick(sc, now)
    local cfg, me = X.cfg(), S.me()
    if me and n("PED::IS_PED_SHOOTING", me) == true then shotAt = now end
    if now - shotAt < 8000 then P.free(true) return end      -- nobody looks on where shots are fired
    for i = #list, 1, -1 do if list[i] then looker(sc, list[i], now) end end
    if sc.state == "closed" and cfg.lookers > 0 and #list < cfg.lookers and now > nextLook then nextLook = now + 4000 join(sc, now) end
    if #list >= 3 and now > nextSend then         -- now and then an officer sends somebody on
      if nextSend > 0 then
        local cop = X.member(sc.cordon, 1)
        if cop then vh.say(cop, "go_away") end
        for _, g in ipairs(list) do if g.step == "look" then g.till = now + 2500 break end end
      end
      nextSend = now + 50000
    end
    tickTrouble(sc, now)
    asks(sc, now)
    press(sc, now)
    offers(sc, now)
  end
  -- Whom you can go to, for the line at the top of the screen: the press while she waits for you, or somebody who has not been asked yet.
  function P.waits(sc, me)                       -- -> what to say, metres
    local job = sc.press
    local who = job and job.state == "working" and (job.step or 0) >= 3 and job.step < 9 and X.cfg().interview and X.member(job, 1)
    if who and S.alive(who) then return "The press wants a word", S.far(S.pos(who), me) end
    if X.duty() then return end
    local best, far
    for _, g in ipairs(list) do
      if g.step == "look" and not g.asked_ and S.alive(g.ped) then local d = S.far(S.pos(g.ped), me) if d < 40 and (not far or d < far) then best, far = g, d end end
    end
    if best then return "Somebody at the tape to ask", far end
  end
  function P.free(run)                           -- run: they are frightened and flee
    local me = run and S.me()
    local function go(g)
      drop(g, run)
      if me and S.alive(g.ped) and not S.car(g.ped) and n("PED::IS_PED_FLEEING", g.ped) ~= true then S.still(g.ped) n("TASK::TASK_FLEE_PED", g.ped, me, 0, 0) end
    end
    if t then local x = t unprompt() t = nil go(x.g) end
    while list[1] do go(list[1]) end
    for _, q in ipairs(prompts) do vh.note_close(q.id) end
    prompts = {}
    nextLook, nextSend = 0, 0
  end
  function P.forget() list, t, prompts, nextLook, nextSend, shotAt = {}, nil, {}, 0, 0, -1e9 end
  return P
end
