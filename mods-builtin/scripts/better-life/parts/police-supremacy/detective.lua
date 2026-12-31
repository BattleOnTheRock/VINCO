-- Police Supremacy, an investigation (in testing): a middle or severe matter that is open, or waits for its hearing, brings a detective.
--   when      from the next day on, between 9 am and 8 pm: you are on foot in the open, and nobody else drops in on you just now. Once for each
--             matter, never twice a day; after four days nobody asks any more
--   what      they say how sure whoever saw you is, and that is true. You admit it, say nothing, tell a story, or ask for a lawyer
--   money     a lot of it, and it seldom works. Refused: a matter of its own, and more evidence in this one
--   a story   is held against the record: the place (were you written down somewhere else that day?), the day (were you written down at
--             all?), and whoever saw you (how sure are they?). One that holds takes evidence away, one that does not adds some
--   the end   too little to go on: the matter is gone. Else it goes the way it went before, to the court or to a penalty order, and what you
--             said counts there (event "record_set" {id, confessed, found}). A severe matter and a story that fell apart: a warrant,
--             where a court is; a bondsman there takes it back, and so does the next stop, with an arrest
-- No answer, or walking away, is the same as saying nothing. A mission, stars, a car or a door between you: they go, and come another day.
-- Tested outside the game only: the detective has not been seen in the game yet.
return function(vh, H, S)                         -- H: what main.lua lends
  local n, book, cfg = H.n, H.book, H.cfg
  local D = {}
  local PEOPLE = {"s_m_x_aa_officeworkermid_00", "s_f_x_aa_officeworkermid_00"}
  local NAMES = {"Marsh", "Delgado", "Whitaker", "Osborne"}
  local ENOUGH, DAYS = 45, 4                       -- percent of evidence a matter needs; days
  local at                                        -- the visit: {e, q, sure, state, since, panel, ped}
  local outside = 0                               -- seconds in the open, one after the other
  local my = vh.store.get("detective", {})        -- "jason", "lucia" or "you" -> {name, day, met, stories}
  if type(my) ~= "table" then my = {} end
  local function log(text, ...) H.log("detective: " .. string.format(text, ...)) end
  local function mine()
    local who = book.who() or "you"
    if type(my[who]) ~= "table" then my[who] = {name = NAMES[math.random(#NAMES)], met = 0, stories = 0} end
    return my[who]
  end
  local function save() vh.store.set("detective", my) end
  local function open(e)
    return e.grade >= 2 and not e.part and not e.asked and e.due == 0 and (e.state == "open" or e.state == "court") and (S.day() - e.day <= DAYS or H.known.may(e) == true) and H.known.may(e) ~= false
  end
  -- Nobody brings it before a court: the penalty order waits two days for the detective (record.lua, "order").
  function D.holds(e) return cfg.detective == true and open(e) and S.day() - e.day <= 2 end
  function D.on() return at ~= nil end
  function D.matter()                             -- the heaviest one from another day
    local best
    for _, e in ipairs(book.list) do if open(e) and S.day() > e.day and (not best or e.grade > best.grade) then best = e end end
    return best
  end
  local function outdoors(me) return not S.car(me) and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) == 0 end

  -- ---------------------------------------------------------------- the end of it
  function D.over(why, how)
    local v = at
    if not v then return end
    at = nil
    if v.panel then vh.note_close(v.panel) end
    if v.q and not v.q.over then S.leave(v.q, "done", how) end
    log("over: %s", why)
  end
  local function say(v, text) vh.note{kind = "info", title = "Detective " .. mine().name, text = text, seconds = 9} end
  local function decide(v, found, o)              -- found: what the talk did to the evidence
    local e, sure = v.e, math.max(0, math.min(100, v.sure + found))
    o = o or {}
    D.over("decided", "walk")
    if not book.find(e.id) then return end        -- settled meanwhile
    e.asked, e.evidence, e.confessed = true, sure, o.confessed or nil
    book.save()
    log("%s: %d %%, found %d, confessed %s", e.what, sure, found, tostring(o.confessed == true))
    H.known.answered(e, sure, o)
    if not o.confessed and not o.gone and sure < ENOUGH then
      H.free(e.id, "too little to go on")
      vh.emit("record_set", {id = e.id, state = "closed"})
      say(v, "That is too little to go on. The matter is closed, and it is out of your record")
      return book.say()
    end
    vh.emit("record_set", {id = e.id, confessed = o.confessed, found = found ~= 0 and found or nil})
    if o.gone then
      H.free(e.id, "the file is gone")
      vh.emit("record_set", {id = e.id, state = "closed"})
      say(v, "I was never here, and there is no file. Do not make me regret it")
      return book.say()
    end
    if o.bribed then
      H.offend("trying to bribe a detective", {grade = 2, seen = "officer", evidence = 90, state = "open", who = "Detective " .. mine().name, deed = "crime"})
      say(v, "Did you just offer me money? I write that down as well")
    elseif o.broken and e.grade == 3 and sure >= 90 and H.court() then
      book.set{warrant = true}
      say(v, "I do not believe a word of it. There is a warrant for you now. A bondsman at the court can take it back, or the next stop ends in an arrest")
    elseif o.confessed then say(v, "Thank you for saying it. That counts for you later")
    elseif o.broken then say(v, "I write down what you said, and that it does not fit. The rest is not up to me")
    else say(v, "Then somebody else has to decide it. You will hear from us") end
    book.say()
  end

  -- ---------------------------------------------------------------- the story
  local function sameDay(e, elsewhere)            -- another entry of that day; elsewhere: only from another part of the city
    for _, x in ipairs(book.list) do if x ~= e and x.part ~= e.id and x.day == e.day and (not elsewhere or x.area ~= e.area) then return x end end
  end
  -- Answers whether it holds, and what the detective says to it.
  function D.check(e, sure, claim)
    local trust = 55 - 10 * math.min(2, mine().stories)      -- how sure somebody may be so that your word still counts: less after stories of before
    if claim == "place" then
      local x = sameDay(e, true)
      if x then return true, "An officer did write you down in " .. x.area .. " that day" end
      return sure < trust, sure < trust and "Nobody can say that it is not so" or "Nobody saw you anywhere else"
    elseif claim == "day" then
      local x = sameDay(e)
      if x then return false, "You were written down in " .. x.area .. " that day. You were not at home" end
      return sure < trust, sure < trust and "Nobody can say that it is not so" or "Then somebody who looks like you was out in your clothes"
    end
    if e.seen == "officer" or e.seen == "camera" then return false, e.seen == "officer" and "An officer saw it, not some passer-by" or "I have the picture here. Nobody else is in it" end
    return sure < trust + 10, sure < trust + 10 and "It was crowded there. That may be so" or "The witness saw one person, and it was you"
  end
  local function talk(v, o)
    v.panel = vh.talk{urgent = true, ped = v.q and S.alive(v.q.ped) and v.q.ped or nil, name = "Detective " .. mine().name, side = o.side, text = o.text, seconds = o.seconds or 45, options = o.options, on_answer = function(id)
      v.panel = nil
      if at == v then o.on(id) end
    end}
    if not v.panel and at == v then D.over("there is no room for a question") end
  end
  local function when(e) local d = S.day() - e.day return d <= 1 and "yesterday" or d .. " days ago" end
  local function story(v)
    local e = v.e
    local x = sameDay(e, true)
    talk(v, {text = "Then tell me. Where were you " .. when(e) .. "?", options = {
      {id = "place", text = x and "In " .. x.area .. ", all day" or "At the other end of town"}, {id = "day", text = "At home, the whole day"},
      {id = "other", text = "I was there, but it was somebody else"}, {id = "none", text = "I would rather say nothing"}}, on = function(id)
      if not id or id == "none" then return decide(v, 0) end
      local holds, why = D.check(e, v.sure, id)
      local m = mine()
      if not holds then m.stories = m.stories + 1; save() end
      talk(v, {text = why .. ".", seconds = 12, options = {{id = "ok", text = holds and "As I said" or "That is all I have to say"}}, on = function() decide(v, holds and -25 or 20, {broken = not holds}) end})
    end})
  end
  local SURE = {
    officer = {"The officer is certain that it was you", "The officer thinks that it was you", "The officer only saw your back"},
    camera = {"There is a picture, and it is a good one", "There is a picture, and it is not a good one", "There is a picture, and it could be anybody"},
    witness = {"The witness is certain that it was you", "The witness thinks that it was you", "The witness is not certain at all"},
    nobody = {"Nobody saw a face, but a lot speaks for you", "Nobody saw a face. Your name came up", "Nobody saw anything. Your name came up"},
  }
  function D.hint(e, sure) return (SURE[e.seen] or SURE.nobody)[sure >= 65 and 1 or sure >= ENOUGH and 2 or 3] end
  local function ask(v)
    local e, m = v.e, mine()
    v.state = "asks"
    e.asked = true                                -- once, whatever comes of it
    m.met = m.met + 1
    save()
    book.save()
    local fee = S.cost(300)
    local under = S.cost(e.worst and 60000 or e.grade == 3 and 25000 or 8000)      -- dear, and it works once in seven or ten times
    talk(v, {side = "Do you have a moment?", text = (m.met > 1 and "It is me again. " or "") .. string.format("It is about %s, %s, %s. %s. What do you say?", e.what, e.area, when(e), D.hint(e, v.sure)), options = {
      {id = "admit", text = "It was me"}, {id = "silent", text = "I say nothing"}, {id = "story", text = "I was not there"},
      {id = "lawyer", text = "Not without my lawyer", right = "$" .. fee, why = not H.canPay(fee) and "Not enough money" or nil},
      {id = "bribe", text = "We can settle this another way", right = "$" .. under, why = not H.canPay(under) and "Not enough money" or nil}}, on = function(id)
      if id == "bribe" then
        if math.random(100) <= (e.worst and 7 or e.grade == 3 and 10 or 15) and H.payFor(under, "a favour") then log("the money was taken") return decide(v, 0, {gone = true}) end
        return decide(v, 25, {broken = true, bribed = true})      -- refused: the money stays with you, and it counts against you
      end
      if id == "admit" then return decide(v, 20, {confessed = true}) end
      if id == "story" then return story(v) end
      if id == "lawyer" then
        if H.payFor(fee, "a lawyer for a talk with the police") then return decide(v, -10) end
        vh.notify("Police: the lawyer was not paid and does not come. You said nothing")      -- the price was there a moment ago: say why nothing came of it
      end
      decide(v, 0)
    end})
  end

  -- ---------------------------------------------------------------- the visit
  local function spot(me)                         -- beside a road, 30 to 60 m away, and not where you look
    local p = S.pos(me)
    for _ = 1, 6 do
      local a = math.random() * 2 * math.pi
      local q, degrees = vh.road_near{x = p.x + math.cos(a) * 42, y = p.y + math.sin(a) * 42, z = p.z}
      if q and S.far(q, p) > 20 and S.far(q, p) < 65 and math.abs(q.z - p.z) < 12 and not S.seen(q) then return S.beside(q, nil, degrees, 5) end
    end
  end
  function D.begin(e)                             -- true: they are on the way
    if at or S.room() < 1 then return false end
    -- how sure they are is thrown once, around what the entry says
    local v = {e = e, state = "comes", since = vh.ticks(), sure = math.max(5, math.min(95, (e.seen == "nobody" and math.min(30, e.evidence) or e.evidence) + math.random(-2, 2) * 8))}
    at = v
    mine().day = S.day()
    save()
    vh.after(0, function()
      local me = S.me()
      local place = at == v and me and spot(me)
      v.q = place and S.person{model = PEOPLE, at = place, name = "Detective", gone = function() v.q = nil; if at == v then D.over("they are gone") end end} or nil
      if at ~= v then if v.q then S.leave(v.q, "done", "now") end return end
      if not v.q then return D.over("no place or no person") end
      n("TASK::TASK_GO_TO_ENTITY", v.q.ped, me, -1, 2.0, 1.4)
      log("on the way about %s, %.0f m, %d %% sure", e.what, S.far(S.pos(v.q.ped), S.pos(me)), v.sure)
      vh.notify("Police: a detective comes up to you on foot. They only want to talk")
    end)
    return true
  end
  function D.tick(now, busy)                      -- once a second; busy: the police have something else with you
    local me = S.me()
    local v = at
    if not cfg.detective or not me then outside = 0 return D.over("switched off") end
    if v then
      if busy or not S.free() or S.engaged() then return D.over("not now") end
      if not outdoors(me) then return D.over("a car or a door between you") end
      if not v.q then return end
      if not S.alive(v.q.ped) then return D.over("they are gone", "stay") end
      local d = S.far(S.pos(v.q.ped), S.pos(me))
      if v.state == "comes" then
        if d < 3.5 then return ask(v) end
        if d > 90 or now - v.since > 60000 then D.over("they did not reach you") end
      elseif d > 14 and v.panel then              -- you walk away: nothing was said
        vh.note_close(v.panel)
        v.panel = nil
        decide(v, 0)
      end
      return
    end
    local hour = S.hour()
    outside = (busy or hour < 9 or hour >= 20 or not outdoors(me)) and 0 or outside + 1
    if outside < 45 or outside % 15 ~= 0 or mine().day == S.day() then return end
    local e = D.matter()
    if not e or not S.mayCall() then return end
    if D.begin(e) then S.called() end
  end
  function D.reset() if at then local v = at; at = nil; if v.panel then vh.note_close(v.panel) end if v.q then S.leave(v.q, "done", "now") end end outside = 0 end      -- a load
  return D
end
