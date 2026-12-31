-- Police duty, a call with two sides (in testing): somebody called, somebody else is there too, and each tells it their way. stories.lua has
-- the stories and the arithmetic; here they are put on the stage.
--   hear          the key beside each of the two: what happened, a closer look at them, what does not fit, your decision
--   look          the key at the place: kneel down once and see what is there. There too: ask the radio once, and close the case
--   what does not fit   open once they have told their side and a trace speaks against them. Enough of it, and they admit it; else they
--                 stick to it, and the same comes again only with a new trace
--   decide        each of the two gets one end, and the first one counts: taken in, a ticket, helped, let go, got away, dead or gone
--   still open    somebody in handcuffs does not end it: the other one is still there, and the line at the top says what is missing
--   the end       a card: what it was, how much of it you found, whether you were right. It ends when both are decided, by your word, when you
--                 drive off for good (measured from the nearest you had come) or do nothing for long: there is one reminder before that
-- One way out, Q.over(). The people go, the marker, the keys, the line and your posture too. After a load nothing of it is left.
-- Tested outside the game only. X.on(), X.over(), X.text(), X.backup() and X.tick() of scene.lua answer for this one as well: a call is a call.
return function(vh, H, S, U, X, Y)
  local n, cfg = H.n, H.cfg
  local Q = {}
  local s                                        -- the call that runs
  local cards, shown = 0, nil                     -- a card that waits or is up goes with the next Q.over()
  local MODELS = {"a_f_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_o_aa_activewear_casual_mixed_mid_00", "a_f_y_aa_hipsterarty_casual_mixed_mid_00", "a_f_o_aa_activewear_casual_mixed_mid_00"}
  local ALL, IDLE, LAST = 900000, 180000, 60000   -- ms: the whole call; nothing done: a reminder; after it
  local AWAY, GONE = 150, 15000                   -- metres further off than you had come already; ms of it
  local KNEEL, READ, CARD = 3000, 4000, 60000     -- ms: kneeling; the last answer is read; the card waits so long for a quiet moment
  local STAY = 400                                -- metres: they wait while a chase ends some streets on
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: two sides: " .. string.format(text, ...)) end
  local function role(c, r) return c.story[r], c.truth[r] end

  -- ---------------------------------------------------------------- the only way out
  local function rise(c) if c.kneels then c.kneels = nil S.still(S.me()) end end
  function Q.over(why)
    local c = s
    cards = cards + 1
    if shown then U.unask(shown) shown = nil end
    if not c then return end
    s = nil
    if c.panel then vh.note_close(c.panel) end
    if c.key then vh.note_close(c.key) end
    if c.mark then vh.marker_remove(c.mark) end
    rise(c)
    vh.task_line("scene")
    for _, r in ipairs(Y.ROLES) do
      local q = c.people[r]
      if q and not q.over then S.offer(q) vh.after(1500, function() S.leave(q, "done") end) end
    end
    log("over: %s", why)
    if not H.call() then H.schedule() end
  end
  local function nameOf(c, r) return vh.translate(c.story[r].name) end
  local WORD = {arrest = "taken in", ticket = "a ticket", help = "helped", go = "let go", away = "got away", dead = "dead", gone = "gone"}
  local MARK = {right = "right", part = "not quite right", wrong = "wrong", open = "not up to you"}
  local function card(c, r)
    local t, facts = c.truth, {{"Traces found", string.format("%d of %d", r.found, r.of)}}
    for _, x in ipairs(Y.ROLES) do facts[#facts + 1] = {nameOf(c, x), vh.translate(WORD[c.done[x] or "go"]) .. ": " .. vh.translate(MARK[r.marks[x]]), tone = r.marks[x] == "right" and "good" or r.marks[x] == "wrong" and "bad" or nil} end
    local text = vh.translate(t.truth)
    local since, mine = vh.ticks(), cards
    local function show()
      if cards ~= mine then return end
      if not S.free() or H.call() or S.car(S.me()) then
        if vh.ticks() - since > CARD then return say(text) end
        return vh.after(2000, show)
      end
      shown = U.ask{window = {icon = "note", paper = true, facts = facts}, name = "What it was", text = text, seconds = 30, options = {{id = "ok", text = "I see"}}, on_answer = function() shown = nil end}
      if not shown then say(text) end
    end
    vh.after(2500, show)
  end
  local function finish(why)                      -- everybody has an end: what it was, and what you made of it
    local c = s
    if not c then return end
    for _, r in ipairs(Y.ROLES) do if not c.done[r] then c.done[r] = c.people[r] and "go" or "gone" end end
    local r = Y.sum(c.truth, c.done, c.found, c.lost)
    c.sum = r
    Q.over(why)
    log("%s: %d of %d traces, %s", c.story.id, r.found, r.of, r.good == true and "right" or r.good == false and "wrong" or "neither")
    local part = r.of > 0 and r.found / r.of or 1
    H.book.add(c.story.text, r.good and "right" or r.good == false and "mistake" or "neither", 0)
    U.judged(r.good, r.good and math.floor(c.story.pay * (c.took and 0.2 or 0.5) * (0.5 + 0.5 * part)) or 0, r.good and "you saw through it" or r.good == false and "that was not how it was" or "not everything of it was right")
    X.told({what = {text = c.story.text}}, r.good and "right" or r.good == false and "innocent" or "off")
    card(c, r)
  end
  Q.finish = finish
  local function left(c) local out = {} for _, r in ipairs(Y.ROLES) do if not c.done[r] then out[#out + 1] = r end end return out end
  local function decided(r, how)
    local c = s
    if not c or c.done[r] then return end          -- the first one counts
    c.done[r], c.at = how, vh.ticks()
    log("%s: %s", r, how)
    if #left(c) == 0 then c.closes = c.closes or vh.ticks() + READ end      -- the last answer is read first
  end
  local function gone(r, why)                     -- somebody left the stage before you had decided about them
    local c = s
    if not c or why == "taken" or why == "done" then return end
    c.people[r] = nil
    c.lost["look_" .. r] = true
    decided(r, why == "dead" and "dead" or "gone")
  end

  -- ---------------------------------------------------------------- the talk
  local function ask(o)
    local c = s
    if not c or c.panel then return end
    c.at = vh.ticks()
    c.panel = vh.talk{ped = o.ped, name = o.name, side = o.side, text = o.text, seconds = o.seconds or 40, options = o.options, on_answer = function(id)
      c.panel = nil
      c.at = vh.ticks()
      if s == c then o.on(id) end
    end}
    if not c.panel then o.on(nil) end
  end
  local function find(c, k, whose)                -- a trace: found once, and it stays
    if c.found[k] then return end
    c.found[k] = true
    log("found: %s%s", k, whose and ", against " .. whose or "")
  end
  local function hunt(c, r, up)                    -- to main.lua, as every arrest: hands up, or they run
    local q, t = c.people[r], c.truth
    if not q or not S.alive(q.ped) then return end
    local did = t.who == r or t[r].hides
    local kind = {text = c.story.text, act = t.who == r and c.story.act or t[r].hides and "warrant" or nil, warrant = t[r].hides, pay = c.story.pay, has = did and c.story.has or {"nothing", "phone"}, scene = {innocent = not did}, word = "calm",
      confessed = c.yes[r] and t.who == r or nil, proof = Y.against(t, r, c.found) > 0 or nil, look = q.model}
    function kind.ended(result)
      if s ~= c then return end
      c.people[r] = nil
      decided(r, result == "arrest" and "arrest" or result == "dead" and "dead" or result == "off" and "go" or "away")
    end
    c.took = true
    local ped = q.ped
    q.ped = nil S.leave(q, "taken", "stay") q.ped = ped      -- off the stage, but still ours: as in scene.lua
    H.hunt(ped, kind, up)
  end
  local talk
  local function decide(r)
    local c = s
    local who = role(c, r)
    ask{ped = c.people[r].ped, name = who.name, side = "Your decision", text = "What do you do with them?", seconds = 30, options = {
        {id = "arrest", text = "Take them in", danger = true}, {id = "ticket", text = "A ticket"}, {id = "help", text = "Help them"}, {id = "go", text = "They can go"}, {id = "later", text = "Not yet"}},
      on = function(id)
        local q = c.people[r]
        if not id or id == "later" or not q then return end
        if H.call() then return say("one after the other") end
        if id == "arrest" then return hunt(c, r, not c.truth[r].runs) end
        S.offer(q)
        if id == "help" then say("somebody will look after them")
          S.pose(q.ped, "wait")
        else vh.after(2000, function() if not q.over then S.leave(q, "done") end end) c.people[r] = nil end
        decided(r, id)
      end}
  end
  function talk(r, text)
    local c = s
    local q = c and c.people[r]
    if not q or not S.alive(q.ped) then return end
    local who, t = role(c, r)
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, S.me(), 4000, 0.0, 0.0, 0.0)
    local against = Y.against(c.truth, r, c.found)
    local why = not c.told[r] and "Hear their side first" or c.yes[r] and "They have said it" or against == 0 and "Nothing speaks against them so far" or against <= (c.held[r] or 0) and "Only with something new" or nil
    ask{ped = q.ped, name = who.name, text = text or (c.told[r] and "Yes?" or "Good that you are here."), options = {
        {id = "says", text = "What happened here?"}, {id = "look", text = "Take a closer look at them", why = c.found["look_" .. r] and "You did" or nil}, {id = "hold", text = "Tell them what does not fit", why = why}, {id = "decide", text = "Decide about them"}},
      on = function(id)
        if id == "says" then c.told[r] = true return talk(r, t.says) end      -- the same words each time
        if id == "look" then find(c, "look_" .. r, c.truth.against.look == r and r or nil) return talk(r, "You see: " .. vh.translate(t.look)) end
        if id == "decide" then return decide(r) end
        if id ~= "hold" or why then return end
        c.held[r] = against
        local answer = Y.confront(c.truth, r, c.found, c.timid[r])
        log("%s hears what does not fit, %d traces: %s", r, against, answer)
        if answer == "yes" then
          c.yes[r] = true
          if t.runs and c.bolts and not H.call() then return hunt(c, r, false) end
          return talk(r, t.yes)
        end
        talk(r, "I have told you how it was, and I am not going to tell it differently.")
      end}
  end

  -- ---------------------------------------------------------------- the place
  local spot
  local function look(c)
    c.looked, c.kneels = true, true
    S.pose(S.me(), "inspect")
    vh.after(KNEEL, function()
      if s ~= c then return end
      rise(c)
      find(c, "place", c.truth.against.place)
      spot("You see: " .. vh.translate(c.truth.place))
    end)
  end
  function spot(text)
    local c = s
    ask{name = "The place", text = text or "This is where it is said to have happened.", options = {{id = "look", text = "Kneel down and look", why = c.looked and "You did" or nil}, {id = "radio", text = "Ask the radio about the call", why = c.found.radio and "You did" or nil},
        {id = "close", text = "Close the case", danger = true}, {id = "no", text = "Go on"}}, on = function(id)
      if id == "look" and not c.looked then return look(c) end
      if id == "radio" and not c.found.radio then find(c, "radio", c.truth.against.radio) return spot(c.truth.radio) end
      if id == "close" then finish("closed by you") end
    end}
  end

  -- ---------------------------------------------------------------- it begins; from a timer
  -- o: {story = id, truth = number, timid = {caller, other}, bolts}, by chance when left out. Everything is thrown here, nothing later
  function Q.begin(o)
    o = o or {}
    if s or X.on() or not cfg.truth or not U.free() or S.room() < 1 or H.inquiry.off() then return false end
    local at, heading = U.spot(65, 25, 105)
    if not at then return false end
    local last = vh.store.get("stories", {})
    if type(last) ~= "table" then last = {} end
    local story = Y.get(o.story) or Y.pick(last, function(m) return math.random(m) end)
    local c = {story = story, truth = story.truths[o.truth or math.random(#story.truths)], place = {x = at.x, y = at.y, z = at.z}, since = vh.ticks(), at = vh.ticks(), people = {}, told = {}, found = {}, lost = {}, done = {}, yes = {}, held = {}, timid = o.timid or {}, bolts = o.bolts}
    for _, r in ipairs(Y.ROLES) do if c.timid[r] == nil then c.timid[r] = math.random(100) <= 30 end end
    if c.bolts == nil then c.bolts = math.random(100) <= 50 end
    s = c
    local turn = math.random() * 6.28
    for i, r in ipairs(Y.ROLES) do
      local a = turn + (i - 1) * math.pi
      local where = {x = at.x + math.cos(a) * 2.6, y = at.y + math.sin(a) * 2.6, z = at.z}
      local model = MODELS[(math.random(#MODELS) + i) % #MODELS + 1]
      local q, why = S.person{model = model, at = where, heading = a + math.pi / 2, pose = story[r].pose, name = story[r].name, text = "Speak to them", radius = 2.2, far = STAY,
        on_use = function() if s == c and not c.panel and not c.kneels and not H.call() then talk(r) end end, gone = function(w) if s == c then gone(r, w) end end}
      if s ~= c then if q then S.leave(q, "done", "now") end return false end
      if q then q.model = model q.home = where c.people[r] = q
      elseif r == "caller" then log("nobody placed: %s", tostring(why)) s = nil return false
      else                                       -- no room for the second one: the radio reads what they said
        log("no room for the second one: %s", tostring(why))
        c.told[r], c.absent, c.lost["look_" .. r] = true, r, true
        c.done[r] = "gone"
        vh.after(6000, function() if s == c then vh.notify("Dispatch: the other one has left, but we have it on tape. " .. vh.translate(story[r].name) .. ": " .. vh.translate(c.truth[r].says)) end end)
      end
    end
    last[#last + 1] = story.id
    while #last > 3 do table.remove(last, 1) end
    vh.store.set("stories", last)
    c.mark = vh.marker_add(c.place, "objective")
    if c.mark then vh.marker_colour(c.mark, "light_blue") vh.marker_name(c.mark, "Two sides of a story") end
    vh.notify("Dispatch: " .. story.text .. ". Hear both of them")
    log("%s, truth %s", story.id, c.truth.who or "nobody")
    return true
  end

  -- ---------------------------------------------------------------- once a second
  local function missing(c)                       -- one line: what is still open
    for _, r in ipairs(Y.ROLES) do if not c.done[r] and not c.told[r] then return "Hear the other side" end end
    if not c.looked then return "Look at the place" end
    return "Decide about them"
  end
  function Q.tick(now)
    local c = s
    if not c then return end
    local call, me = H.call(), S.me()
    if call then                                  -- a chase of this case: the others wait, and where it ends the way back begins
      c.since, c.ticked = c.since + now - (c.ticked or now), now
      c.at, c.off, c.best = now, nil, nil
      return vh.task_line("scene")
    end
    c.ticked = nil
    if c.closes and now >= c.closes and not c.panel then return finish("both decided") end
    if now - c.since > ALL then say("the call timed out") return finish("time") end
    local d = S.far(S.pos(me), c.place)
    c.best = math.min(c.best or d, d)
    c.off = d > c.best + AWAY and (c.off or now) or nil
    if c.off and now - c.off > GONE then
      if not c.told.caller and not c.told.other then say("the call goes to another unit") return Q.over("too far away") end
      say("you left. The case is closed as it is") return finish("too far away")
    end
    if not c.panel and not c.kneels then
      if now - c.at > IDLE + LAST then say("nothing more happens. The case is closed as it is") return finish("nothing done") end
      if now - c.at > IDLE and not c.reminded then c.reminded = true say("the case is still open. Decide, or close it at the place") end
    end
    vh.task_line("scene", {left = c.story.text, right = missing(c)})
    if d < 25 then                                -- they were frightened off a few steps: back to where they stood
      for _, r in ipairs(Y.ROLES) do
        local q = c.people[r]
        if q and not q.over and S.alive(q.ped) and S.far(S.pos(q.ped), q.home) > 12 and now - (q.sent or -1e9) > 10000 then
          q.sent = now
          n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", q.ped, {x = q.home.x, y = q.home.y, z = q.home.z}, 1.6, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
        end
      end
    end
    local near = d < 1.6 and not c.panel and not c.kneels and not S.car(me)
    if near and not c.key then c.key = vh.prompt{text = "Look at the place", at = c.place, radius = 1.6, on_use = function() if s ~= c or c.panel or c.kneels then return end vh.note_close(c.key) c.key = nil spot() end}
    elseif not near and c.key then vh.note_close(c.key) c.key = nil end
  end
  function Q.on() return s end
  function Q.text() return s and missing(s) end

  -- A call is a call: whoever asks scene.lua hears of this one, too.
  local on, over, text, backup, tick = X.on, X.over, X.text, X.backup, X.tick
  function X.on() return on() or s end
  function X.over(why) Q.over(why) return over(why) end
  function X.text() return Q.text() or text() end
  function X.backup() if s then return say("nobody is free right now") end return backup() end
  function X.tick(now) Q.tick(now) return tick(now) end
  return Q
end
