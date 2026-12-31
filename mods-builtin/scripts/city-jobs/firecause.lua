-- City jobs, what lit it. Once the fire is out there are three traces to look at, and one conclusion for the report: a fault, carelessness, somebody
-- lit it, or "I cannot say", which costs nothing. The traces fit the truth of this one fire; one of the three says nothing.
--   lit        the police hear of it by the shared scene ("incident_open" and "incident_done", what = "cause", n = 1), and the news
--   the series the same hand strikes again in the same part of town and leaves the same sign. With the third fire they stand there and watch:
--              what they say and do gives them away, never how they look. The police fetch them ("suspect_ready"); without City services they come later
-- In testing: not seen in the game yet.

return function(vh, H, FJ)
  local S, n, W, STORY = H.S, H.n, FJ.W, FJ.STORY
  local TIME, FORGET = 90000, 10                 -- ms for the traces; days of the game after which a series is over
  local function log(...) H.log("fire: " .. string.format(...)) end
  local function one(list) return list[math.random(#list)] end
  local ODDS = {car = {50, 20}, rubbish = {12, 50}, grass = {8, 57}, power = {80, 10}, fuel = {45, 30}}      -- a fault, carelessness; the rest was lit
  local FAULT = {
    car = "The cables at the battery have melted into one lump.", rubbish = "The battery of a phone, burst open, in the middle of it.", grass = "The bottom of a bottle, like a burning glass, where it is darkest.",
    power = "The box burnt from the inside out.", fuel = "The clip of the fuel line is old, and the line has slipped off."}
  local TRACE = {
    fault = {"One dark spot, and from there it spread evenly.", "The ground round it is clean: nobody was here."},
    careless = {"A cigarette end, trodden on, but not enough.", "The coals of a barbecue, tipped out here.", "Steps run up to it with a bucket, and away again.", "A candle, burnt down to the last bit."},
    arson = {"It began at two places at once.", "It smells of petrol, where no petrol should be.", "A rag, twisted, and burnt at one end only.", "The bushes are trodden down: somebody waited here."},
    none = {"Soot and wet ash. It says nothing.", "A melted cup. It may have lain here for days.", "Broken glass. The heat did that, or somebody last week."},
  }
  local SIGNS = {"Long matches, laid down side by side.", "A small flame, drawn on the kerb in chalk.", "A bottle with a strip of blue cloth in it."}
  local series = vh.store.get("arson", {})       -- part of town -> {n = how many you have recognised, sign, day}
  if type(series) ~= "table" then series = {} end
  FJ.series = series
  local function save() vh.store.set("arson", series) end

  function FJ.truth(c)                           -- what lit this one; asked once, when it is lit
    local area = S.area(c.at)
    local s = series[area]
    if s and S.day() - (s.day or 0) > FORGET then series[area] = nil s = nil save() end
    local r, odds = math.random(100), ODDS[c.fire_] or ODDS.car
    c.area = area
    if s and r <= 60 then c.truth, c.sign, c.same = "arson", s.sign, true
    else c.truth = r <= odds[1] and "fault" or r <= odds[1] + odds[2] and "careless" or "arson" end
    if c.truth == "arson" and not c.sign then c.sign = s and s.sign or one(SIGNS) end
  end
  local function traces(c)
    local own, list = {}, {}
    for _, t in ipairs(TRACE[c.truth]) do own[#own + 1] = t end
    if c.truth == "fault" then list = {FAULT[c.fire_] or FAULT.car, one(own)}
    else
      local i = math.random(#own)
      list[1] = table.remove(own, i)
      list[2] = c.sign or one(own)
    end
    table.insert(list, math.random(3), one(TRACE.none))
    c.traces = {}
    for i, text in ipairs(list) do c.traces[i] = {text = text, at = W.along(({-4.5, 0.6, 5})[i], c.off + ({0.8, 2.4, -0.4})[i])} end
  end

  -- ---------------------------------------------------------------- who stands there and watches, at the third fire
  local function watchers(c)
    local s = series[c.area]
    if not c.same or not s or s.n < 2 or c.watch or W.room() < 1 then return end
    c.watch = {}
    local mine = c
    vh.after(0, function()
      for i = 1, math.min(2, W.room()) do      -- the one who did it first; the other has only seen it
        if W.now() ~= mine then return end
        local from, to = W.upwind(34, i * 0.9), W.upwind(17, i * 0.7)
        local q = S.person{model = H.PEOPLE, at = from, far = 200}
        if not q then break end
        if W.now() ~= mine then return S.leave(q, "over") end
        q.lit = i == 1
        W.walk(q.ped, to, 1.4)
        mine.watch[#mine.watch + 1] = q
        vh.after(14000, function() if W.now() == mine and not q.over and not q.left then S.pose(q.ped, q.lit and "arms" or "phone") end end)
        vh.wait(300)
      end
      if W.now() ~= mine then return end
      log("%d people watch", #mine.watch)
      W.hint("The same sign as twice before. Look who watches", 9000)
    end)
  end
  local SAYS = {
    [true] = {"\"I only just came by. ... It took nicely, did it not? I mean, quickly.\"", "\"Me? I have been here the whole time. No. I mean, I have just come.\""},
    [false] = {"\"I called you! That one over there was here before there was any smoke.\"", "\"I filmed it from the start. Somebody ran away, and then came back to look.\""},
  }
  local function ending(c, text) c.phase, c.endAt, c.endText = "over", vh.ticks() + 3000, text end
  local function caught(c, q)
    c.hold, c.phase = {q = q, who = tostring(q.ped), since = vh.ticks()}, "hold"
    series[c.area] = nil
    save()
    W.good(12, "the one who lit three fires")
    S.offer(q)
    S.still(q.ped)
    n("TASK::TASK_STAND_STILL", q.ped, -1)
    vh.emit("suspect_ready", {who = c.hold.who, from = H.ID, mine = true})
    S.news("The fires in " .. c.area .. ": the fire service has stopped somebody", {kind = "crime", area = c.area})
    W.hint("Stay with them until the police are here", 9000)
  end
  vh.on("suspect_state", function(_, v)
    local c = W.now()
    if type(v) ~= "table" or not c or not c.hold or v.who ~= c.hold.who then return end
    c.hold.state = v.state
  end)
  local function talkTo(c, q)
    W.ask{ped = q.ped, name = "Somebody who watches", text = one(SAYS[q.lit]), seconds = 25, options = {{id = "thanks", text = "Thank you. You can go"}, {id = "keep", text = "You stay here until the police come", danger = true}}, fn = function(id)
      if q.over then return end
      if id ~= "keep" then if id then q.left = true S.offer(q) W.walk(q.ped, W.upwind(70, 1), 1.5) end return end
      if q.lit then return caught(c, q) end
      W.fault(15, "You held somebody who had only called you")
      q.left = true
      S.offer(q)
      for _, o in ipairs(c.watch) do if o.lit and not o.over then o.left = true S.offer(o) W.walk(o.ped, W.upwind(80, 2), 2.4) end end
      W.hint("They show you the call on their phone. The other one is gone")
    end}
  end

  -- ---------------------------------------------------------------- the conclusion
  local function conclude(c, id)
    if not id or id == "unsure" then log("no conclusion, it was %s", c.truth) return ending(c) end
    log("concluded %s, it was %s", id, c.truth)
    if id == c.truth then W.good(8, "the right cause") else W.fault(10, "The cause in your report is wrong") end
    if id ~= "arson" then return ending(c) end
    local at, scene = {x = c.at.x, y = c.at.y, z = c.at.z}, c.incident
    if not scene then
      scene = H.ID .. ":cause" .. vh.ticks()
      vh.emit("incident_open", {id = scene, from = H.ID, kind = "fire", at = at, hurt = 0, trapped = 0, fire = false, danger = false, mine = true, text = "A fire that somebody lit"})
    end
    vh.emit("incident_done", {id = scene, from = H.ID, what = "cause", n = 1, text = "Somebody lit it"})
    S.news("Police: the fire in " .. c.area .. " was lit", {kind = "crime", area = c.area})
    if c.truth ~= "arson" then return ending(c) end
    local s = series[c.area]
    if s and c.same then s.n, s.day = s.n + 1, S.day() else s = {n = 1, sign = c.sign, day = S.day()} series[c.area] = s end
    save()
    if s.n == 2 then W.hint("The same sign as last time: the same hand", 9000) end
    ending(c)
  end
  function FJ.cause(now)                         -- the fire is out. True: there is something to look at first
    local c = W.now()
    if not H.cfg().cause or c.city or not c.truth or c.done then return false end
    c.phase, c.causeTill = "cause", c.causeTill or now + TIME
    c.limit = math.max(c.limit, now + TIME * 2)
    if not c.traces then
      traces(c)
      W.hint("The fire is out. What lit it? Look round", 8000)
      watchers(c)
    end
    return true
  end
  function STORY.fire.after(now, p, here)        -- the phases after the fire; called by STORY.fire.step
    local c = W.now()
    if c.phase == "over" then
      if now > c.endAt then c.done = true FJ.close() end
      return
    end
    if c.phase == "hold" then
      local h = c.hold
      local over = h.state == "taken" and "taken" or (h.state == "refused" or not h.state and now - h.since > 1500 or now - h.since > 120000) and "later"
      if over then
        S.leave(h.q, over, over == "taken" and "stay" or "walk")
        for _, o in ipairs(c.watch or {}) do S.leave(o, "over") end
        c.watch = nil
        W.hint(over == "taken" and "The police have them" or "The police have the name and fetch them later")
        ending(c)
      end
      return
    end
    local seen = 0
    for i, t in ipairs(c.traces) do
      if t.seen then seen = seen + 1 end
      W.offer("trace" .. i, not t.seen, "Look at it", t.at, function()
        W.hands(1.5, "You look at it", t.at, function() t.seen = true W.tell("Trace", t.text) end, "inspect")
      end)
    end
    for i, q in ipairs(c.watch or {}) do
      W.offer("watch" .. i, not q.over and not q.left, "Talk to them", q.ped, function() talkTo(c, q) end, 3.0)
    end
    c.looked_ = seen
    local function ask()
      local text = {}
      for _, t in ipairs(c.traces) do if t.seen then text[#text + 1] = t.text end end
      local why = seen < 2 and "You have looked at too little" or nil
      W.ask{name = "Your report", text = "What lit it? " .. table.concat(text, " "), seconds = 30, options = {{id = "fault", text = "A fault, nobody is to blame", why = why}, {id = "careless", text = "Carelessness", why = why},
        {id = "arson", text = "Somebody lit it", why = why}, {id = "unsure", text = "I cannot say"}}, fn = function(id) conclude(c, id) end}
    end
    W.offer("report", true, "Write the report", H.lastCar() or c.at, ask, 5.0)
    if now > c.causeTill and not c.asking then ask() end
  end
  STORY.fire.clear = function(c) for _, q in ipairs(c.watch or {}) do S.leave(q, "over") end c.watch = nil end
end
