-- Police duty, questions to somebody in cuffs while the patrol car is on its way (in testing). A key beside them after the search: "Talk to them".
-- Nobody has to: whoever does not ask loses nothing of the pay. The car is not held up by it.
--   the questions   was it you, who was with you, where is the rest; each once. Have you found something, you can hold it up to them, once
--   the answers     admitted, a way round it, a lie or silence: by what kind of person it is, how you got them (a gun or the stun gun makes them
--                   shut up) and what you have in your hand. M.reply is words and numbers only, for a test
--   what it brings  admitted: the charge stands. A name: somebody on the list of those you look for. A place: a marker near by, and there it lies
--                   or, when it was a lie, it does not
--   the wrong one   says something that shows it. Taking off the cuffs yourself is then the best way out of a mistake. Letting go somebody who
--                   did it costs a little standing, less than an innocent one at the station
--   in one window   "Take them in yourself" (bring.lua) and letting go stand there too, so that one key is enough beside them
-- The end: M.over(why), the only way out: the officer of the car is with them, they are gone or in a car, you are far away, six minutes, a load, a
-- mission. A place that was named has its own key and stays two minutes longer (M.away).
-- Hurt somebody gets the medics first, there is no key then. No answer is ever a threat.
return function(vh, H, S, U, arrest, bring)
  local M = {}
  local cfg, n = H.cfg, H.n
  local MOST, NEAR, FAR, SPOT, FIRST = 360000, 3, 60, 120000, 12000      -- ms for all of it; metres of the key; metres; ms a place stays; ms the report waits for you
  local known = {}                                -- who the next one in cuffs is: {who, kind, facts, rough}
  local caught = {}                               -- the last eight arrests: {who, kind, facts}, until they are let go
  local run, spot, timer                          -- run: {who, kind, facts, said, prompt, panel, since}; spot: {at, mark, prompt, true_, since}
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: questions: " .. string.format(text, ...)) end
  local function some(list) return list[math.random(#list)] end

  local TALKS = {gives = 60, afraid = 50, drunk = 45, hides = 20, runs = 25, knife = 25, shoots = 10}
  -- o: rough, holds (you found something), shown (you held it up), innocent. dice: 1 to 100. -> "clear", "admit", "lie", "round" or "silent"
  function M.reply(nature, o, dice)
    if o.innocent then return "clear" end
    local t = (TALKS[nature] or 35) + (o.rough and -25 or 10) + (o.holds and 15 or 0) + (o.shown and 25 or 0)
    t = math.max(5, math.min(90, t))
    if dice <= t then return "admit" end
    local rest = (dice - t) / (100 - t)
    if o.rough then return rest <= 0.3 and "lie" or "silent" end
    return rest <= 0.4 and "lie" or rest <= 0.75 and "round" or "silent"
  end
  M.SAYS = {
    did = {admit = {"Yes. It was me. Can we stop now?", "All right. I did it, and I am tired of running."}, lie = {"I was at home. Ask my neighbour. No, not that one."},
      round = {"What does it matter? You have me."}, silent = {"They look at the ground."}, clear = {"No! The one you want wore the same jacket. They ran the other way."}},
    with = {admit = {"There was one more. They call them %s."}, lie = {"Nobody. And if there was, I did not see them."}, round = {"You know how it is. People come, people go."},
      silent = {"They shake their head."}, clear = {"With me? I was on my way home, alone."}},
    where = {admit = {"Over there. I dropped it when I saw you."}, lie = {"Over there, I think. You will find it."}, round = {"Gone. That is how it goes."},
      silent = {"They look past you."}, clear = {"I have nothing. Look at the time on my receipt, I was at the till."}},
  }
  local FRIENDS = {"Dez", "Little Ruth", "Marco", "Fitz", "Pearl"}
  local ASK = {did = "Was it you?", with = "Who was with you?", where = "Where is the rest of it?"}
  local TAKES = {theft = true, robbery = true, cartheft = true}

  -- ---------------------------------------------------------------- a place that was named
  function M.away(why)
    local p = spot
    if not p then return end
    spot = nil
    if p.mark then vh.marker_remove(p.mark) end
    if p.prompt then vh.note_close(p.prompt) end
    log("the place: %s", why)
  end
  local function place(r, honest)
    M.away("another one")
    local a, at = math.random() * 2 * math.pi, S.pos(r.who)
    local q, degrees = vh.road_near{x = at.x + math.cos(a) * 25, y = at.y + math.sin(a) * 25, z = at.z}
    local to = q and S.far(q, at) < 60 and math.abs(q.z - at.z) < 6 and S.beside(q, nil, degrees, 5) or {x = at.x + 3, y = at.y + 3, z = at.z}
    local p = {at = {x = to.x, y = to.y, z = to.z}, since = vh.ticks()}
    p.mark = vh.marker_add(p.at, "objective")
    if p.mark then vh.marker_colour(p.mark, "light_blue") vh.marker_name(p.mark, "Where it should be") end
    p.prompt = vh.prompt{text = "Look here", at = p.at, radius = 4, on_use = function()
      if spot ~= p then return end
      M.away("looked")
      if not honest then r.lied = true return say("nothing. That was not true") end
      r.facts.proof, r.facts.holds = true, true
      U.standing(1)
      say("here it is. That fits, and the charge stands")
    end}
    if p.prompt or p.mark then spot = p end
  end

  -- ---------------------------------------------------------------- the talk
  local function clock(on) if on and not timer then timer = vh.every(500, function() M.tick(vh.ticks()) end) elseif not on and timer and not run and not spot then vh.cancel(timer) timer = nil end end
  function M.over(why)
    local r = run
    if not r then return end
    run = nil
    if r.prompt then vh.note_close(r.prompt) end
    if r.panel then U.unask(r.panel) end
    log("over: %s, %d asked", why, r.count)
    clock(false)
  end
  function M.has(who) return run ~= nil and run.who == who end      -- bring.lua: then its key stands in our window
  function M.holds()                              -- the report waits: you talk to them, or have only just got them and stand there
    local r = run
    if not r then return false end
    return r.panel ~= nil or r.count > 0 or vh.ticks() - r.since < FIRST and S.me() ~= nil and S.far(S.pos(S.me()), S.pos(r.who)) < 6
  end
  -- Whoever is let go is charged with nothing, and the arrest is not paid. The wrong one, seen in time (keep): the pay stays.
  function M.letGo(who, keep)
    for i, o in ipairs(caught) do
      if o.who == who then
        table.remove(caught, i)
        o.kind.letGo = true
        U.drop(o.facts)
        local back = keep and 0 or math.floor(math.min(o.facts.got or 0, vh.cash() or 0))
        if back < 1 or not vh.cash_take(back, "The pay for an arrest") then return end
        H.earn(-back)
        vh.emit("untaxed", {amount = -back, what = "the pay for an arrest"})
        return say(string.format("the pay for the arrest goes back: $%d", back))
      end
    end
  end
  function M.knows(who) for _, o in ipairs(caught) do if o.who == who then return true end end return false end
  function M.wrong(who) for _, o in ipairs(caught) do if o.who == who then return o.kind.scene ~= nil and o.kind.scene.innocent == true end end return false end
  function M.held(who) return M.holds() or H.searching() or bring.busy() or arrest.state(who) ~= nil end      -- searched, asked, in cuffs or on the way: not over yet
  local function free(r)                          -- the cuffs come off
    local who = r.who
    M.over("let go")
    for _, o in ipairs(arrest.give(who) or {}) do H.release(o) end
    if n("TASK::IS_PED_CUFFED", who) then n("TASK::UNCUFF_PED", who) end
    if arrest.cuffs then arrest.cuffs.off(who) end
    H.release(who)
    M.letGo(who, r.innocent)
    if r.innocent then return U.judged(nil, 0, "you take the cuffs off and say sorry. It was the wrong one, and you saw it in time") end
    U.standing(-3)
    say("you let them go. The caller will ask why")
  end
  local window
  local function answer(r, id)
    r.said[id], r.count = true, r.count + 1
    local how = M.reply(r.nature, {rough = r.rough, holds = r.facts.holds, shown = r.shown, innocent = r.innocent}, math.random(100))
    local text = some(M.SAYS[id][how])
    if id == "did" and how == "admit" then r.facts.confessed = true
    elseif id == "with" and how == "admit" then
      local name = some(FRIENDS)
      text = string.format(vh.translate(text), name)
      if cfg.known then H.known.add{what = r.kind.text, nature = "hides", how = "fair", at = S.pos(r.who), name = name} end
    elseif id == "where" and (how == "admit" or how == "lie") then place(r, how == "admit") clock(true) end
    log("%s: %s", id, how)
    r.text = text
    window(r)
  end
  function window(r)
    if run ~= r or r.panel then return end
    local list = {}
    for _, id in ipairs({"did", "with", "where"}) do
      if id ~= "where" or TAKES[r.kind.act or ""] and not r.kind.car then list[#list + 1] = {id = id, text = ASK[id], why = r.said[id] and "You asked" or nil} end
    end
    if r.facts.holds and not r.shown and not r.facts.confessed then list[#list + 1] = {id = "show", text = "Show them what you found"} end
    if bring.can(r.who) then list[#list + 1] = {id = "bring", text = "Take them in yourself"} end
    list[#list + 1] = {id = "free", text = "Take the cuffs off and let them go", danger = true}
    list[#list + 1] = {id = "close", text = "Nothing more"}
    r.panel = U.ask{window = {icon = "card", sub = "In cuffs"}, ped = r.who, name = r.kind.name or "Your prisoner", text = r.text or "They stand there in their cuffs and wait.", seconds = 45, options = list, on_answer = function(id)
      r.panel = nil
      if run ~= r then return end
      if ASK[id or ""] then return answer(r, id) end
      if id == "show" then                        -- they see it, and a question that was dodged may be asked again
        r.shown, r.said.did = true, nil
        r.text = r.innocent and "That? I have never seen it before." or "They look at it for a long time."
        return window(r)
      end
      if id == "bring" then M.over("you take them") return bring.take(r.who) end
      if id == "free" then return free(r) end
      if r.count >= 2 then M.over("nothing more") bring.offer(r.who) end
    end}
    if not r.panel then M.over("no room for a question") bring.offer(r.who) end
  end
  function M.about(who, o)                        -- main.lua, at the arrest
    known = {who = who, kind = o.kind, facts = o.facts, rough = o.rough}
    caught[#caught + 1] = known
    if #caught > 8 then table.remove(caught, 1) end
  end
  function M.begin(who)                           -- they are handed over: the patrol car is asked. -> does the key stand there
    M.over("somebody else")
    local k = known
    known = {}
    if not cfg.asks or k.who ~= who or not arrest.has(who) then return false end
    local r = {who = who, kind = k.kind, facts = k.facts, rough = k.rough and true or false, since = vh.ticks(), said = {}, count = 0, innocent = k.kind.scene ~= nil and k.kind.scene.innocent == true,
      nature = k.kind.nature or k.kind.armed and "knife" or some({"gives", "afraid", "drunk", "hides", "runs"})}
    r.facts.holds = r.facts.holds or r.facts.proof or r.facts.found ~= nil and r.facts.found ~= "nothing" and r.facts.found ~= "phone" or r.kind.proof
    r.facts.proof = r.facts.proof or r.kind.proof      -- picked up after the cuffs (twist.lua)
    r.prompt = vh.prompt{text = "Talk to them", entity = who, radius = NEAR, on_use = function() if run == r then window(r) end end}
    if not r.prompt then return false end
    run = r
    clock(true)
    return true
  end
  function M.tick(now)
    local me = S.me()
    if vh.paused() then return end
    if not me or not S.alive(me) or vh.mission() == true then M.over("not now") M.away("not now") return clock(false) end
    if spot and (now - spot.since > SPOT or S.far(S.pos(me), spot.at) > 150) then M.away("nobody looked") end
    local r = run
    if r then
      local state = arrest.state(r.who)
      if not S.alive(r.who) or not state then M.over("they are gone")
      elseif state == "here" or S.car(r.who) then M.over("the patrol car has them")
      elseif state == "foot" then M.over("led away")
      elseif S.far(S.pos(me), S.pos(r.who)) > (H.crew.guarded(r.who) and 150 or FAR) or now - r.since > MOST then M.over("you left them") end
    end
    clock(false)
  end
  function M.halt(why) known, caught = {}, {} M.over(why) M.away(why) clock(false) end
  return M
end
