-- Police duty, a traffic stop in steps (in testing). duty.lua has the stop, its papers and the four decisions, and every one of them can be
-- taken from the first moment on. This file adds what you may do before: each step brings one fact and costs a little time.
--   radio          the answer is heard at the window as well. A few metres away they do not hear it, but nobody looks at them meanwhile
--   questions      where from, whose car, what is in it, once each. What does not fit the papers is a reason to go on
--   out            the driver stands beside the car, on the side without traffic. Only then: pat them down, look into the car, walk a line
--   a reason       something that does not fit, the dog, the radio or a sign. Without one a search is a mistake, once for each stop
--   sober          (sober.lua) the line, one leg, the device. The mistakes follow what they drank, fixed when the stop begins
--   no             some do not want to. You explain, you say it again, or you leave it: the rules of nature.lua and no others
--   away           whoever has something to lose may drive off, run or, seldom, attack. One dice for the whole stop, thrown when it begins. Each
--                  moment (radio, out, search, cuffs) uncovers more of it, and a step you leave out counts at the next one. It sinks when
--                  you talk first and stay turned to them, it rises when you walk away. Without anything to lose it is next to nothing
-- One stop has one way out: U.stopOver in duty.lua. It calls M.over here, which closes keys and lines and sends whoever stands outside back
-- into the car. What runs is s.busy; the time of the stop only counts while nothing does. A window closed without an answer is no decision.
-- What they carry is thrown once and holds for the dog, both searches and the search after the cuffs.
return function(vh, H, S, U)
  local n, N = H.n, H.nature
  local M = {}
  local OUT, HOME, BACK = 9000, 14000, 4.6      -- ms to get out; to be back in the car; metres from the window
  local HEARD = 5                                 -- metres in which they hear the radio
  local MOMENT = {radio = 0.2, out = 0.45, search = 0.7, cuffs = 1.0}      -- how much of the dice is uncovered by then
  local LOSES = {none = 1, expired = 3, speed = 2, car = 34, warrant = 44}      -- percent, before who they are
  local BODY = {pistol = true, knife = true, wallet = true}      -- the rest lies in the car
  local THING = {pistol = "a pistol", knife = "a knife", wallet = "a wallet that is not theirs", goods = "headphones with the price tags still on", tools = "a flat bar and a bent wire"}
  local function log(text, ...) vh.log("police-duty: stop in steps: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Police duty: " .. text) end
  local function some(list) return list[math.random(#list)] end
  local Z = load(vh.read_file("sober.lua"), "=sober")()(vh, S, function(text) vh.log("police-duty: " .. text) end)
  M.sober = Z
  function M.on() return H.cfg.steps == true end

  -- ---------------------------------------------------------------- who sits there
  local KIND = {none = {"gives", "gives", "afraid", "afraid", "hides"}, warrant = {"runs", "runs", "hides", "afraid", "gives"}, car = {"runs", "hides", "hides", "afraid"}}
  local SIGN = {
    bad = {"Their hands are not where you can see them.", "They look into the mirror all the time.", "They answer before you have finished the question.", "The engine stays on, and a foot stays on the pedal."},
    drink = {"It smells of beer when the window comes down.", "They look for the licence for a long time, and it lies in their lap.", "Their eyes are red, and they speak very carefully."},
  }
  function M.begin(s)                             -- once, when the stop begins
    if not M.on() then return end
    local bad = s.fault == "car" or s.fault == "warrant"
    s.steps, s.said, s.test, s.asked2 = true, {}, {}, 0
    s.nature = some(KIND[s.fault] or KIND.none)
    s.lose = bad
    local late = S.hour() >= 21 or S.hour() < 5
    if not bad and math.random(100) > (late and 75 or 90) then s.drunk = 0.2 + math.random(0, 50) / 100 s.nature = "drunk" else s.drunk = math.random(100) > 90 and 0.08 or 0 end
    local risk = LOSES[s.fault] + (s.nature == "runs" and 12 or 0) - (s.nature == "gives" and LOSES[s.fault] // 2 or 0) + (s.drunk >= 0.2 and 8 or 0)
    s.risk, s.throw = H.cfg.steps_flee and math.max(1, math.min(80, risk)) or 0, math.random(1, 1000) / 10
    if s.drunk >= 0.2 and math.random(100) <= 80 or s.drunk < 0.2 and math.random(100) > 94 then s.sign = some(SIGN.drink) s.smell = true
    elseif math.random(100) <= (bad and 65 or 15) then s.sign = some(SIGN.bad) end
    log("fault %s, %s, risk %d of 100, drank %.2f", s.fault, s.nature, s.risk, s.drunk)
  end
  local function factor(s)                        -- what you did so far
    local f = 1
    if s.asked2 >= 2 then f = f - 0.2 end         -- talked first
    if s.turned then f = f + 0.3 end              -- turned away, or gone
    if s.rough then f = f + 0.2 end
    return f
  end
  function M.chance(s, moment)                    -- 0 to 90, for the test too
    if not s.risk or s.risk <= 0 then return 0 end
    return math.max(0.5, math.min(90, s.risk * MOMENT[moment] * factor(s)))
  end
  local function breaks(s, moment) return s.steps and not s.broke and s.throw <= M.chance(s, moment) end

  -- ---------------------------------------------------------------- away
  local function front(s)                         -- is nobody, above all not you, before the car
    local c, p, h = S.pos(s.car), S.pos(S.me()), n("ENTITY::GET_ENTITY_HEADING", s.car) or 0
    local along = (p.x - c.x) * -math.sin(h) + (p.y - c.y) * math.cos(h)
    local side = math.abs((p.x - c.x) * math.cos(h) + (p.y - c.y) * math.sin(h))
    if along > 0 and along < 12 and side < 2.2 then return false end
    for _, v in ipairs(vh.nearby_vehicles(20, 12)) do
      if v ~= s.car and S.there(v) then
        local q = S.pos(v)
        local a, b = (q.x - c.x) * -math.sin(h) + (q.y - c.y) * math.cos(h), math.abs((q.x - c.x) * math.cos(h) + (q.y - c.y) * math.sin(h))
        if a > 2 and a < 8 and b < 1.8 then return false end
      end
    end
    return true
  end
  local function text(s) return s.fault == "car" and "somebody in a car that is not theirs" or s.fault == "warrant" and "somebody with a warrant" or s.drunk >= 0.2 and "somebody who drove drunk" or "somebody who ran from a traffic stop" end
  local function kind(s, o)
    local k = {text = text(s), pay = s.lose and 550 or 300, quick = true, has = {s.carries or "nothing"}, warrant = s.fault == "warrant" or nil, name = s.papers and s.papers.name, nature = s.nature}
    for a, b in pairs(o or {}) do k[a] = b end
    return k
  end
  local function away(s, moment)                  -- the one escalation of this stop
    s.broke = true
    if s.panel then U.unask(s.panel) s.panel = nil end
    M.quiet(s)
    U.my.stops = (U.my.stops or 0) + 1
    local who, car, inside = s.who, s.car, S.car(s.who) == s.car
    local armed = not inside and not s.disarmed and (s.carries == "pistol" or s.carries == "knife") and s.throw * 7 % 100 < 25 and U.my.stopBroke ~= "attack"
    local how = armed and "attack" or inside and front(s) and "drive" or "run"
    if how == "drive" and U.my.stopBroke == "drive" and s.throw * 3 % 10 < 5 then how = "run" end      -- not the same twice, when it can be helped
    U.my.stopBroke = how
    U.save()
    H.book.add("a traffic stop", "fled", 0)
    log("%s at the moment %s: chance %.0f, the dice says %.1f", how, moment, M.chance(s, moment), s.throw)
    if how == "drive" then
      s.out = nil
      U.stopOver("they drive away", true)         -- takes the fix off the car before anybody steps on the pedal
      return H.chase(who, car, kind(s))
    end
    if how == "attack" then
      say("watch out, they reach under their shirt")
      U.stopOver("they attack", true)
      return H.hunt(who, kind(s, {armed = s.carries == "pistol" and "weapon_pistol" or "weapon_knife", pay = 700, began = true}))
    end
    if not inside then U.stopOver("they run", true) return H.hunt(who, kind(s)) end
    s.breaking = vh.ticks()                       -- out of the car first, and then they run
    n("TASK::TASK_LEAVE_ANY_VEHICLE", who, 0, 0)
    say("they throw the door open")
  end
  function M.cuffs(s) if breaks(s, "cuffs") then away(s, "cuffs") return true end return false end      -- duty.lua, before the arrest

  -- ---------------------------------------------------------------- one thing after the other
  function M.quiet(s)                             -- nothing of ours is on the screen any more
    if s.again then vh.note_close(s.again) s.again = nil end
    if s.busy or s.lined then s.busy, s.lined = nil, nil vh.task_line("steps") end
    if s.scene then Z.stop(s.scene) s.scene = nil end
  end
  local function busy(s, ms, left, fn, o)         -- o: far (metres you may go meanwhile), done() earlier, pose, bar (ms it takes as a rule)
    s.busy = {since = vh.ticks(), till = vh.ticks() + ms, ms = ms, left = left, fn = fn, far = o and o.far or 14, done = o and o.done, pose = o and o.pose, bar = o and o.bar or ms}
    if s.busy.pose then S.pose(S.me(), s.busy.pose) end
  end
  local function window(s) if U.stop == s and not s.panel and not s.broke then s.since, s.state = vh.ticks(), "window" U.window(s) end end
  local function still(b) if b.pose then local p = S.me() if p then S.still(p) end end end
  local function stand(s, ms) n("TASK::TASK_STAND_STILL", s.who, ms) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", s.who, S.me(), 2000, 0.0, 0.0, 0.0) end

  -- ---------------------------------------------------------------- questions
  local ASK = {{id = "where", text = "Where are you coming from?"}, {id = "whose", text = "Whose car is this?"}, {id = "things", text = "Is there anything in the car I should know about?"}}
  local TELL = {
    where = {ok = {"From work. I have been on my feet since six.", "From my sister's. She talks a lot.", "From the shop. The milk gets warm."}, odd = {"From home. No, from work. I mean, I am going home.", "From up there. You would not know it."},
      drunk = {"From a friend. We only sat there. A while."}},
    whose = {ok = {"Mine. Every scratch of it.", "Mine, and the bank's."}, odd = {"A friend's. He lets me. His name? He has a few.", "Mine. What it says on the papers? I would have to look."}, drunk = {"Mine. I think I had it washed."}},
    things = {ok = {"A blanket, a jack and too many cups.", "Only what always lies there."}, odd = {"No. Why? What should be in there?", "Nothing that is any of your business."}, drunk = {"No. Well. Empty ones."}},
  }
  function M.answer(s, id)                        -- what they say, and whether it is odd
    local t = TELL[id]
    if s.drunk >= 0.2 then return t.drunk[1], id == "things" end
    local odd = s.fault == "car" and id ~= "where" or s.fault == "warrant" and id == "where" or s.carries ~= nil and id == "things"
    if odd and s.nature == "gives" and id == "whose" then odd = true end
    return some(odd and t.odd or t.ok), odd
  end
  local function questions(s)
    local options = {}
    for _, q in ipairs(ASK) do options[#options + 1] = {id = q.id, text = q.text, why = s.said[q.id] and "You asked" or nil} end
    options[#options + 1] = {id = "back", text = "Nothing more"}
    s.panel = U.ask{window = {icon = "card", sub = s.papers.name}, ped = s.who, name = s.papers.name, text = s.reply or "What do you want to know?", seconds = 40, options = options, on_answer = function(id)
      s.panel = nil
      if U.stop ~= s then return end
      if not id or id == "back" then s.reply = nil return window(s) end
      local words, odd = M.answer(s, id)
      s.said[id], s.asked2, s.reply = true, s.asked2 + 1, words
      if odd then s.odd = true end
      log("asked %s: %s", id, odd and "it does not fit" or "it fits")
      if s.asked2 >= 3 then return window(s) end
      questions(s)
    end}
    if not s.panel then window(s) end
  end

  -- ---------------------------------------------------------------- they do not want to
  local NO = {out = {"Why should I? You have my papers.", "It is warm in here. I stay."}, test = {"I am not going to dance for you.", "I had nothing. That has to be enough."}}
  local function will(s, what)                    -- do they do it when they are asked the first time
    if s.obeys == nil then s.obeys = {} end
    if s.obeys[what] == nil then
      local c = ({gives = 95, afraid = 90, drunk = 60, hides = 60, runs = 65})[s.nature] or 80
      s.obeys[what] = math.random(100) <= c
    end
    return s.obeys[what]
  end
  local function no(s, what, go, first)           -- go(): when they do it after all
    s.round = (s.round or 0) + 1
    s.panel = U.ask{window = {icon = "card", sub = s.papers.name}, ped = s.who, name = s.papers.name, side = "They refuse", text = first or some(NO[what]), seconds = 30, options = {
      {id = "calm", text = "Explain it calmly"}, {id = "order", text = "Say it again, firmly"}, {id = "leave", text = "Leave it"}}, on_answer = function(id)
      s.panel = nil
      if U.stop ~= s then return end
      if not id or id == "leave" then s.refused = true log("%s refused, you leave it", what) return window(s) end
      local r = N.next(s.nature, id, {round = s.round, far = 3, rough = s.rough}, math.random(100))
      if r ~= "up" and r ~= "again" then r = s.lose and breaks(s, "out") and "run" or s.round >= 3 and "up" or "again" end      -- nobody runs who has nothing to lose
      log("%s refused, %s: %s", what, id, r)
      if r == "run" then return away(s, "out") end
      if r == "up" then s.obeys[what] = true return go() end
      if id == "order" then s.rough = true end
      no(s, what, go, some(N.AGAIN[s.nature] or NO[what]))
    end}
    if not s.panel then window(s) end
  end

  -- ---------------------------------------------------------------- out of the car
  local function beside(s)                        -- on the side without traffic, a step from the door
    local h, c, r = n("ENTITY::GET_ENTITY_HEADING", s.car) or 0, S.pos(s.car), nil
    local road = vh.road_near(c)
    if road then r = (road.x - c.x) * math.cos(h) + (road.y - c.y) * math.sin(h) end
    local side = r and r > 0.5 and -1 or 1        -- the middle of the road lies to the right: then the left side. Else the right one
    return {x = c.x + math.cos(h) * 2.0 * side, y = c.y + math.sin(h) * 2.0 * side, z = c.z}
  end
  local function out(s)
    if breaks(s, "out") then return away(s, "out") end
    s.out = "going"
    n("TASK::TASK_LEAVE_ANY_VEHICLE", s.who, 0, 0)
    busy(s, OUT, "They get out", function()
      if S.car(s.who) then
        s.out = nil
        log("they do not get out")
        say("the door does not open. They stay in the car")
        return window(s)
      end
      s.out = "there"
      stand(s, 60000)
      window(s)
    end, {done = function(b, now)
      if S.car(s.who) then return false end
      if not b.at then b.at, b.out = beside(s), now n("TASK::TASK_GO_TO_COORD_ANY_MEANS", s.who, b.at, 1.0, nil, false, 0, -1.0) end
      return S.far(S.pos(s.who), b.at) < 1.0 or now - b.out > 6000
    end})
  end
  local function asked(s, what, go) if will(s, what) then return go() end no(s, what, go) end

  -- ---------------------------------------------------------------- searching
  local function reason(s) return s.odd or s.smelt == "growls" or s.sign ~= nil and not s.smell or s.radio and (s.fault == "warrant" or s.like ~= nil and s.like.right) or s.found ~= nil end
  M.reason = reason
  local function unfair(s)                        -- a search without a reason, noted once
    if reason(s) or s.noReason then return end
    s.noReason = true
    U.wrong()
    say("there was no reason for a search. That is noted against you")
  end
  local function search(s, what)                  -- "pat" or "look"
    if breaks(s, "search") then return away(s, "search") end
    s[what] = true
    unfair(s)
    if what == "pat" then n("TASK::TASK_HANDS_UP", s.who, 4500, S.me(), -1, 0) else stand(s, 9000) end
    busy(s, what == "pat" and 3000 or 5000, what == "pat" and "You pat them down" or "You look into the car", function()
      local mine = s.carries and (BODY[s.carries] == true) == (what == "pat")
      if mine then s.found = s.carries if s.carries == "pistol" or s.carries == "knife" then s.disarmed = true end end
      log("%s: %s", what, mine and s.carries or "nothing")
      say(mine and "you find " .. THING[s.carries] or what == "pat" and "they have nothing on them" or "there is nothing in the car")
      if what == "pat" then stand(s, 60000) end
      window(s)
    end)
  end
  local function searching(s)
    local options = {{id = "pat", text = "Pat them down", why = s.pat and "You did" or nil}, {id = "look", text = "Look into the car", why = s.look and "You did" or nil}}
    if H.k9.dog() then options[3] = {id = "dog", text = "Let your dog sniff at the car", why = s.dog and "It did" or nil} end
    options[#options + 1] = {id = "back", text = "Not now"}
    s.panel = U.ask{window = {icon = "shield", sub = s.papers.name}, ped = s.who, name = "Traffic stop", side = "You search", text = reason(s) and "You have a reason to look." or "You have no reason yet. Without one it is noted against you.", seconds = 30, options = options, on_answer = function(id)
      s.panel = nil
      if U.stop ~= s then return end
      if id == "pat" or id == "look" then return search(s, id) end
      if id == "dog" then return M.dog(s) end
      window(s)
    end}
    if not s.panel then window(s) end
  end

  -- ---------------------------------------------------------------- sober
  local PART = {walk = "Walk a line, nine steps", leg = "Stand on one leg", blow = "Blow into the device"}
  local WORDS = {nothing = "nothing", little = "a little, within the limit", much = "too much", far = "far too much", refused = "refused"}
  M.words = WORDS
  local function tested(s, part)
    if part == "blow" then
      s.test.blow = Z.breath(s.drunk)
      say("the device says: " .. WORDS[s.test.blow])
    else
      s.test[part] = Z.signs(part, s.drunk, function(k) return math.random(k) end)
      say(s.test[part] == 0 and "without a mistake" or s.test[part] == 1 and "one mistake" or s.test[part] .. " mistakes")
    end
    log("%s: %s, so far %s", part, tostring(s.test[part]), Z.result(s.test))
    stand(s, 60000)
    window(s)
  end
  local function perform(s, part)
    local over                                    -- the scene is over, or it does not come

    s.scene = s.who
    Z.play(s.who, part, false, function(ok)
      if U.stop ~= s then return end
      s.scene, over = nil, vh.ticks()
      if ok or part ~= "walk" or not S.alive(s.who) or S.car(s.who) then return end
      local p, h = S.pos(s.who), n("ENTITY::GET_ENTITY_HEADING", s.car) or 0      -- without the scene: along the car and back
      local b = s.busy
      if b then b.back, b.wait = p, vh.ticks() + 5500 n("TASK::TASK_GO_TO_COORD_ANY_MEANS", s.who, {x = p.x + math.sin(h) * 6, y = p.y - math.cos(h) * 6, z = p.z}, 1.0, nil, false, 0, -1.0) end
    end)
    busy(s, Z.MOST + 3000, PART[part], function() if s.scene then Z.stop(s.scene) s.scene = nil end tested(s, part) end, {done = function(b, now)
      if b.wait then
        if now < b.wait then return false end
        if b.back then n("TASK::TASK_GO_TO_COORD_ANY_MEANS", s.who, b.back, 1.0, nil, false, 0, -1.0) b.back, b.wait = nil, now + 5500 return false end
        return true
      end
      return over ~= nil and now - over > 1500 and now - b.since > 2500
    end, bar = Z.TAKES[part] + 1500})
  end
  local function test(s)
    local sits = S.car(s.who) ~= nil
    local function why(part) return s.test[part] ~= nil and "You did" or part ~= "blow" and sits and "They have to get out first" or nil end
    s.panel = U.ask{window = {icon = "note", sub = s.papers.name}, ped = s.who, name = "Traffic stop", side = "Are they sober?", text = "What do you want to see?", seconds = 30, options = {
      {id = "walk", text = PART.walk, why = why("walk")}, {id = "leg", text = PART.leg, why = why("leg")}, {id = "blow", text = PART.blow, why = why("blow")}, {id = "back", text = "Not now"}}, on_answer = function(id)
      s.panel = nil
      if U.stop ~= s then return end
      if not PART[id or ""] then return window(s) end
      if id == "blow" and not will(s, "test") and s.drunk >= 0.2 and s.round and s.round >= 2 then
        s.test.blow = "refused"
        say("they refuse the device. That counts like a yes")
        return window(s)
      end
      asked(s, "test", function() perform(s, id) end)
    end}
    if not s.panel then window(s) end
  end

  -- ---------------------------------------------------------------- the radio and the dog
  local function radio(s)
    s.radio = true
    if not U.my.stopHint then U.my.stopHint = true U.save() vh.notify("Police duty: whoever stands at the window hears the radio, too. Some steps away they do not") end
    busy(s, 4000, "The radio looks them up", function()
      local d = S.far(S.pos(S.me()), S.pos(s.who))
      local bad = s.fault == "warrant" or s.like ~= nil and s.like.right
      vh.notify("Dispatch: " .. U.heard(s))
      if d > HEARD then s.turned = true end       -- they did not hear it, but nobody looked at them
      log("radio: %s, %.1f m from them%s", bad and "a warrant" or "nothing", d, d <= HEARD and ", they heard it" or "")
      if bad and d <= HEARD and breaks(s, "radio") then return away(s, "radio") end
      if d <= HEARD then return window(s) end
      s.state = "stopped"                         -- walk up again
      s.gone = true
    end, {far = 60, pose = "phone"})
  end
  function M.dog(s)
    s.dog = true
    if not H.k9.order("sniff", s.car, s.carries ~= nil and not s.found, function(ok, found)
      if U.stop ~= s then return end
      s.smelt = ok and (found and "growls" or "nothing") or nil
      say(not ok and "your dog does not work now" or found and "your dog growls at the car: there is something in it" or "your dog finds nothing")
      window(s)
    end) then say("there is no dog with you") window(s) end
  end

  -- ---------------------------------------------------------------- what duty.lua asks
  function M.options(s, list)                     -- the steps, before the four decisions
    if not s.steps then return list end
    local o = {{id = "radio", text = "Ask the radio", why = s.radio and "You did" or nil}, {id = "ask", text = "Ask them something", why = s.asked2 >= 3 and "You asked" or nil}}
    if S.car(s.who) then o[3] = {id = "out", text = "Have them get out"} else o[3] = {id = "search", text = "Search", why = s.pat and s.look and "You did" or nil} end
    o[4] = {id = "test", text = "Are they sober?", why = s.test.blow and "You did" or nil}
    for _, x in ipairs(list) do if x.id ~= "radio" and (x.id ~= "dog" or S.car(s.who)) then o[#o + 1] = x end end
    return o
  end
  function M.facts(s, facts)
    if not s.steps then return end
    if s.sign then facts[#facts + 1] = {"You notice", s.sign, tone = "warn"} end
    if s.odd then facts[#facts + 1] = {"What they said", "does not fit", tone = "warn"} end
    if s.found then facts[#facts + 1] = {"You found", THING[s.found], tone = "bad"} end
    if s.test.blow then facts[#facts + 1] = {"The device", WORDS[s.test.blow], tone = Z.result(s.test) == "failed" and "bad" or nil}
    elseif s.test.walk or s.test.leg then facts[#facts + 1] = {"Mistakes in the test", (s.test.walk or 0) + (s.test.leg or 0), tone = Z.result(s.test) == "failed" and "bad" or nil} end
  end
  function M.take(s, id)                          -- true: it is a step and no decision
    if not s.steps then return false end
    if not id then                                -- closed without a word: no decision, you can walk up again
      s.state, s.gone = "stopped", true
      return true
    end
    if id == "radio" then radio(s) elseif id == "ask" then s.reply = nil questions(s)
    elseif id == "out" then asked(s, "out", function() out(s) end)
    elseif id == "search" then searching(s) elseif id == "test" then test(s) elseif id == "dog" then M.dog(s) else return false end
    return true
  end
  -- What was right, with what the steps have shown: true, false, why, or nothing when the papers alone decide.
  function M.judge(s, id)
    if not s.steps then return end
    if s.drunk >= 0.2 and not s.lose and (s.smell or next(s.test)) then      -- nobody holds against you what nothing told you
      if Z.result(s.test) == "failed" then return id == "take", "they had been drinking" end
      if id == "take" then return false, "nobody has tested whether they drank" end
      return false, "they had been drinking"
    end
    if s.found and id == "take" then return true, "you found something on them" end
    if id == "take" and Z.result(s.test) == "failed" then return true, "they had been drinking" end
  end
  function M.kind(s) return s.drunk and s.drunk >= 0.2 and not s.lose and {text = "somebody who drove drunk", pay = 350} or nil end
  -- true: this file has the stop for this look. d: metres from the car
  function M.tick(s, now, d)
    if not s.steps then return false end
    if s.breaking then                            -- the door is open: as soon as they stand outside, they run
      if not S.car(s.who) then local who = s.who U.stopOver("they run", true) H.hunt(who, kind(s)) return true end
      if now - s.breaking > 4000 then s.breaking = nil log("they do not get out to run: it goes on as an arrest") local who = s.who U.stopOver("arrest", true) H.arrest(who, kind(s)) end
      return true
    end
    local b = s.busy
    if b then
      s.since = now
      if S.far(S.pos(S.me()), S.pos(s.who)) > b.far then
        still(b)
        M.quiet(s)
        s.state, s.gone, s.turned = "stopped", true, true
        say("you walked away. They wait")
        return true
      end
      if now >= b.till or b.done and b.done(b, now) then still(b) s.busy, s.lined = nil, nil vh.task_line("steps") b.fn() end
      return true
    end
    if s.panel then return false end
    if s.gone and s.state == "stopped" then       -- the window was closed or left: a key beside them opens it again
      if not s.again and d < 12 then s.again = vh.prompt{text = "Talk to the driver again", entity = s.who, radius = BACK, on_use = function()
        if U.stop ~= s then return end
        if s.again then vh.note_close(s.again) s.again = nil end
        s.gone = nil
        vh.after(0, function() window(s) end)
      end} end
      if d > 25 then s.turned = true end
      return d < 150
    end
    return false
  end
  function M.line(s, now)                         -- every 300 ms, for the bar
    local b = s.busy
    if not b then return end
    s.lined = true
    vh.task_line("steps", {left = "Traffic stop", mid = b.left, progress = math.max(0, math.min(1, (now - b.since) / b.bar))})
  end

  -- ---------------------------------------------------------------- the end
  local home = {}                                 -- whoever stood outside goes back into the car and drives on: {who, car, till, tasked}
  local function given(x)
    if S.alive(x.who) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", x.who, false)
      if S.there(x.car) and S.car(x.who) == x.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", x.who, x.car, 15.0, H.drives.calm, false)
      else n("TASK::TASK_WANDER_STANDARD", x.who, 10.0, 0) end
    end
    vh.release(x.who) vh.release(x.car)
  end
  function M.over(s, keep)                        -- true: the driver and the car are ours for a moment more
    if s.busy then still(s.busy) end
    M.quiet(s)
    if keep or not s.out or not S.alive(s.who) or not S.there(s.car) or S.car(s.who) then return false end
    n("TASK::CLEAR_PED_TASKS", s.who, false, false)
    n("TASK::TASK_ENTER_VEHICLE", s.who, s.car, HOME, -1, 1.0, 1)
    home[#home + 1] = {who = s.who, car = s.car, till = vh.ticks() + HOME}
    return true
  end
  function M.homes(now, all)                      -- all: a load, a mission or the end: at once
    for i = #home, 1, -1 do
      local x = home[i]
      if all or now > x.till or not S.alive(x.who) or not S.there(x.car) or S.car(x.who) == x.car then table.remove(home, i) given(x) end
    end
  end
  function M.waits() return #home end
  vh.every(300, function()
    if vh.paused() then return end
    local s = U.stop
    if s and s.steps and s.busy then M.line(s, vh.ticks()) end
    if #home > 0 then M.homes(vh.ticks(), false) end
  end)
  return M
end
