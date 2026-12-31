-- City news, the people who read it: letters under a story about you, and the reporter who rings you up. main.lua loads it.
--   letters     one or two readers write under each story about you; once a day of the game you can answer them, in one of three tones
--   reporters   two people who come back. A big story, and they know enough of you to find your number: one of them calls (never more often
--               than the uninvited things of all mods together, stage.lua mayCall) and asks. "No comment" costs nothing. You reach them in
--               your contacts: your side of it, something nobody knows (for money), or a threat, which stands in the paper the next day
--   the door    they know your name, and something big stands in the paper: once in six days one of them walks up to you at your home
return function(vh, H)
  local S = H.S
  local R = {}
  local function n(name, ...) return vh.native(name, ...) end
  local GOOD = {"\"Finally somebody who looks. Hazel, 71\"", "\"My daughter wants to be like that now. Thank you\"", "\"I was there. It was even better than you write. Leon\"",
    "\"And what did they want for it? Nobody does that for nothing\"", "\"More of this, less weather. A reader\"", "\"Free coffee at my stand, any time. Dee\""}
  local BAD = {"\"I moved away because of people like that\"", "\"There are two sides to it. Has anybody asked? Walt\"", "\"My cousin saw it. It was worse\"",
    "\"In my day they would have said sorry. Hazel, 71\"", "\"Leave them alone, you were all young once\"", "\"Prison. No, wait: cleaning the beach. Ruby\""}
  local ANSWERS = {                              -- act, what you write, points for a good story, points for a bad one, what comes back
    {"thank", "Write back: thank you for reading", 1, 1, "The letters get friendlier"},
    {"explain", "Write back: tell how it really was", 0, 2, "Some believe you. More than yesterday"},
    {"joke", "Write back: make a joke of it", 2, -2, "Half the city laughs. The other half writes again"},
  }
  local talking = false
  function R.dead(it) local s = it.story and H.stories.find(it.story) return s ~= nil and (s.dead or 0) > 0 end      -- nobody is funny about that
  function R.letters(it)                         -- the same ones each time: they hang on the number of the story
    if it.side == 0 or it.interview or R.dead(it) then return {} end
    local from = it.side > 0 and GOOD or BAD
    local a = (it.no * 7) % #from + 1
    if it.weight < 4 then return {from[a]} end
    return {from[a], from[a % #from + 1]}
  end
  function R.may(it) return it and it.side ~= 0 and not it.interview and it.day == S.day() and H.st().wrote ~= S.day() end
  function R.rows(it) local out = {} for _, a in ipairs(ANSWERS) do if a[1] ~= "joke" or not R.dead(it) then out[#out + 1] = {text = a[2], act = a[1] .. ":" .. it.no} end end return out end
  function R.write(it, act)
    if not R.may(it) then return vh.notify("One letter a day is enough") end
    for _, a in ipairs(ANSWERS) do
      if a[1] == act then
        H.st().wrote = S.day()
        local points = it.side > 0 and a[3] or a[4]
        if points ~= 0 then S.deed("interview", {points = points, seen = "witness", area = it.area}) end
        local story = it.story and H.stories.find(it.story)
        if story then H.stories.wrote(story, act) end      -- tomorrow it is printed
        H.save()
        return vh.notify(a[5])
      end
    end
  end
  -- The two reporters: Ines Calder of the Leonida Observer is fair, Rocco Vane of Vice Flash wants a headline (presstexts.lua). What you say is
  -- an interview like the others, and how you treat them shows in how they write.
  function R.paper(it) return it.no % 2 == 0 and "sober" or "loud" end      -- each story belongs to one of them
  function R.ask(it, paper, o)                    -- o: ped when they stand before you, done(how) when it is over
    o = o or {}
    local good, P = it.side > 0, H.P
    local options = {
      {id = "calm", text = good and "Anybody would have done it" or "I'm not proud of it"},
      {id = "loud", text = good and "Because I'm good at it" or "I would do it again"}}
    if not good then options[3] = {id = "deny", text = "That was somebody else"} end      -- it is in the paper, and it can come out
    options[#options + 1] = {id = "none", text = "No comment"}
    talking = true
    local id = vh.talk{ped = o.ped, name = P.people[paper], text = P.ask[good and "good" or "bad"][paper], seconds = 40, options = options, on_answer = function(how)
      talking = false
      local said = P.ask.done[how]
      if how == "calm" or how == "loud" or how == "deny" then
        H.interview(how == "loud", it, how == "deny")
        H.stories.trust(paper, 1)
      elseif how == "none" then H.stories.trust(paper, paper == "loud" and -1 or 0) end
      if said then vh.note{kind = "info", title = P.people[paper], text = said[paper], seconds = 7} end
      H.save()
      if o.done then o.done(how) end
    end}
    if not id then talking = false end
    return id ~= nil
  end
  function R.talking() return talking end
  function R.minute()
    local st = H.st()
    if talking or not H.cfg("reporter") or st.interview == S.day() or st.rang == S.day() or H.step() < 2 or not S.free() then return end
    local it = H.topic()
    if not it or it.weight < 6 or it.day ~= S.day() or S.hour() < 8 or not S.mayCall() then return end
    st.rang = S.day()
    H.save()
    S.called()
    local paper = R.paper(it)
    vh.log("news: " .. H.P.papers[paper] .. " calls about " .. tostring(it.key or "a story"))
    vh.call{name = H.P.people[paper], text = H.P.ask.call[paper], yes = "Go on", no = "No comment", seconds = 25, on_answer = function(yes)
      if yes ~= "yes" then return end
      if S.car(S.me()) then return vh.notify("City news: \"We hear an engine. Look at the page of City news later\"") end      -- nobody chooses answers at the wheel
      R.ask(it, paper)
    end}
  end

  -- ---------------------------------------------------------------- their numbers in your phone, once they have written about you
  local SECRET = 300                               -- dollars for something nobody else knows
  function R.secret() local x = H.st().secret return x and S.day() - x.day <= 3 and (H.st().sold or -9) < S.day() - 1 and x or nil end
  function R.pay() return S.wage(SECRET) end
  function R.tell()                                -- something nobody saw, for money: it stands there without your name
    local st, x = H.st(), R.secret()
    if not x then return vh.notify("You know nothing that is new to them") end
    local sum = R.pay()
    local ok, why = vh.cash_add(math.min(5000, sum))
    if not ok then return vh.notify(why or "The money did not come") end
    st.secret, st.sold = nil, S.day()
    vh.emit("income", {from = "news", what = "a story for the paper", sum = sum, kind = "sale"})
    vh.note{kind = "receipt", text = "They print it, and nobody hears where it came from", amount = "$" .. sum}
    H.stories.trust("loud", 1)
    H.add("s_" .. x.what, {area = x.area, weight = 4})
    H.save()
  end
  function R.press()                               -- you lean on them: the worst story of the days
    local best
    for _, it in ipairs(H.sorted()) do local s = it.story and H.stories.find(it.story) if s and H.stories.canPress(s) and (not best or it.weight > best.weight) then best = it end end
    return best
  end
  function R.lean(it)
    local s = it and it.story and H.stories.find(it.story)
    if not s or not H.stories.pressure(s) then return vh.notify("There is no story to talk about") end
    vh.notify("They write down what you say, word for word")
  end
  vh.on("contacts_ask", function()
    local st = H.st()
    if not H.cfg("on") or not st.known and st.face <= 0 then return end
    local list, topic, day = {}, H.topic(), S.day()
    for _, paper in ipairs({"sober", "loud"}) do
      local x, lean = R.secret(), R.press()
      list[#list + 1] = {id = paper, name = H.P.people[paper], sub = H.tr(H.P.papers[paper]) .. " · " .. H.tr(H.P.manner[H.stories.manner(paper)]), acts = {
        {act = "side", text = "Tell your side", why = not topic and "They have nothing about you" or st.interview == day and "One interview a day is enough" or nil},
        {act = "secret", text = "Tell something nobody knows", right = "$" .. R.pay(), why = not x and "You know nothing that is new to them" or nil, confirm = "They print it without your name."},
        {act = "press", text = "Tell them to leave you alone", danger = true, why = not lean and "They have nothing bad about you" or nil, confirm = "They may write about that, too."}}}
    end
    vh.emit("contacts", {from = "news", list = list})
  end)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= "news" or v.id ~= "sober" and v.id ~= "loud" then return end
    if H.mission() then return vh.notify("Not during a mission") end
    if v.act == "side" then
      local it = H.topic()
      if not it then return vh.notify("Nobody wants an interview now") end
      if H.st().interview == S.day() then return vh.notify("One interview a day is enough") end
      if not talking then R.ask(it, v.id) end
    elseif v.act == "secret" then R.tell() elseif v.act == "press" then R.lean(R.press()) end
  end)

  -- ---------------------------------------------------------------- once in a while one of them stands at your door
  local homes, at = {}, nil                        -- your homes; the visit {it, paper, q, state, since}
  local PEOPLE = {sober = {"s_f_x_aa_officeworkermid_00", "s_f_x_aa_officeworkercasual_00"}, loud = {"s_m_x_aa_officeworkercasual_00", "s_m_x_aa_officeworkermid_00"}}
  local EVERY = 6                                  -- days between two visits
  vh.on("home_folk", function(_, v) if type(v) == "table" and type(v.list) == "table" then homes = v.list end end)
  function R.home(p) for _, h in ipairs(homes) do if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and S.far(p, h) <= 60 then return h end end end
  function R.over(why, how)
    local v = at
    if not v then return end
    at = nil
    if v.q and not v.q.over then S.leave(v.q, "done", how) end
    vh.log("news: the visit is over: " .. why)
  end
  function R.visiting() return at end
  function R.begin(it, paper)
    if at or S.room() < 1 then return false end
    local v = {it = it, paper = paper, state = "comes", since = vh.ticks()}
    at = v
    vh.after(0, function()
      local me, spot = S.me(), nil
      local p = me and S.pos(me)
      for _ = 1, 6 do                              -- beside a road, 25 to 60 m away, and not where you look
        local a = math.random() * 2 * math.pi
        local q, degrees
        if p and at == v then q, degrees = vh.road_near{x = p.x + math.cos(a) * 38, y = p.y + math.sin(a) * 38, z = p.z} end
        if q and S.far(q, p) > 18 and S.far(q, p) < 60 and math.abs(q.z - p.z) < 10 and not S.seen(q) then spot = S.beside(q, nil, degrees, 5) break end
      end
      v.q = spot and S.person{model = PEOPLE[paper], at = spot, name = H.P.people[paper], gone = function() v.q = nil if at == v then R.over("they are gone") end end} or nil
      if at ~= v then if v.q then S.leave(v.q, "done", "now") end return end
      if not v.q then return R.over("no place or no person") end
      n("TASK::TASK_GO_TO_ENTITY", v.q.ped, me, -1, 2.0, 1.4)
      vh.log(string.format("news: %s comes to your door, %.0f m", H.P.papers[paper], S.far(S.pos(v.q.ped), S.pos(me))))
    end)
    return true
  end
  local function outdoors(me) return not S.car(me) and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) == 0 end
  function R.tick()                                -- once a second
    local me, st, v = S.me(), H.st(), at
    if v then
      if not me or not H.cfg("on") or not H.cfg("visits") or not S.free() or S.engaged() then return R.over("not now") end
      if not outdoors(me) then return R.over("a car or a door between you") end
      if not v.q then return end
      if not S.alive(v.q.ped) then return R.over("they are gone", "stay") end
      local d = S.far(S.pos(v.q.ped), S.pos(me))
      if v.state == "comes" then
        if d < 3.5 and not talking then
          v.state = "asks"
          if not R.ask(v.it, v.paper, {ped = v.q.ped, done = function() if at == v then R.over("asked", "walk") end end}) then R.over("there is no room for a question") end
        elseif d > 90 or vh.ticks() - v.since > 60000 then R.over("they did not reach you") end
      elseif d > 14 then R.over("you walked away") end
      return
    end
    if not me or #homes == 0 or not H.cfg("on") or not H.cfg("visits") or H.step() < 3 or st.interview == S.day() or talking then return end
    if (st.visit or -99) > S.day() then st.visit = nil end      -- an older save
    if S.day() - (st.visit or -99) < EVERY or S.hour() < 9 or S.hour() >= 20 or not outdoors(me) or not R.home(S.pos(me)) then return end
    local it = H.topic()
    if not it or it.weight < 6 or not S.mayCall() then return end
    local paper = R.paper(it)
    if R.begin(it, paper) then
      st.visit = S.day()
      H.save()
      S.called()
      vh.notify("Somebody from the paper comes up to your home on foot")
    end
  end
  function R.reset() talking = false R.over("the game was loaded", "now") end
  return R
end
