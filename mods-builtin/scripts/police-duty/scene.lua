-- Police duty, a call with a scene (in testing): no red marker that runs, but somebody who was there and says what they saw.
--   the witness     stands where the radio sends you. You ask what the person looked like and where they went; whoever does not ask does not
--                   know. One thing in three they remember wrongly: the clothes, the age or the way, and then they say "I think"
--   the search      a district on the map and somebody who walks or stands there like anybody else. Beside whoever stands near you is a key:
--                   ask them. "Have you seen somebody" costs nothing. "It is you" at the wrong one costs a little standing, and they are
--                   so taken aback that they tell you what they really saw
--   the circle      they are in it, but never in its middle. Words come in by themselves and make it smaller, and in the end somebody stays with
--                   them. Whoever knows what they look like and really sees them for a moment has them marked (area.lua)
--   they see you    running, a siren, a gun in the hand: they notice, and then it depends on who they are (nature.lua)
--   the words       calm, order, warn, before any force. What comes of it: they give up, talk, run, or the knife or the gun is out. From
--                   there it is an arrest like every other one (main.lua, "hunt")
--   not everybody   did it: one in five has a good reason, and only who lets them talk hears it. Taken in all the same is a mistake
-- What is true is thrown for each call: who, what kind of person, where, what the witness has wrong, and whether they did it at all.
-- The people: the witness, the one who is looked for and one officer of yours at most, each only when S.room() has a place. Whoever is
-- in the street besides belongs to the game and gets their way back (S.borrow).
-- Tested outside the game only: nobody has seen a witness, a search or the words in the game yet.
return function(vh, H, S, U, N)                  -- H: main.lua's table; N: nature.lua
  local n, cfg = H.n, H.cfg
  local X = {}
  local s                                        -- the scene that runs
  local A = load(vh.read_file("area.lua"), "=area")()(vh)
  local LIMIT, WIDE = 480000, 230                 -- ms for all of it; metres from both places, and the call goes to somebody else
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: scene: " .. string.format(text, ...)) end
  local function some(list) return list[math.random(#list)] end
  local NONE = {[0] = true, [0x5595784F] = true, [0xA2719263] = true, [(vh.joaat("weapon_unarmed") or 0) & 0xFFFFFFFF] = true}
  local function gun(me) local k = vh.weapon(me) return math.type(k) == "integer" and not NONE[k & 0xFFFFFFFF] end      -- something is in your hand
  local function point(p) return {x = p.x, y = p.y, z = p.z} end

  -- Who they are: only what somebody would say who saw them for a moment, man or woman, about how old, and the clothes.
  X.LOOKS = {
    {model = "a_f_y_aa_basketball_casual_mixed_mid_00", woman = true, clothes = "dressed for basketball"}, {model = "a_m_y_aa_basketball_casual_mixed_mid_00", clothes = "dressed for basketball"},
    {model = "a_f_y_aa_skatewear_casual_mixed_mid_00", woman = true, clothes = "in the clothes of a skater"}, {model = "a_m_y_aa_skatewear_casual_mixed_mid_00", clothes = "in the clothes of a skater"},
    {model = "a_f_y_aa_motocrosscity_casual_mixed_mid_00", woman = true, clothes = "dressed as if for a motocross race"}, {model = "a_m_y_aa_motocrosscity_casual_mixed_mid_00", clothes = "dressed as if for a motocross race"},
    {model = "a_f_y_aa_nightlife_casual_mixed_mid_00", woman = true, clothes = "dressed for a night out"}, {model = "a_m_y_aa_nightlife_casual_mixed_mid_00", clothes = "dressed for a night out"},
    {model = "a_f_y_aa_touriststreetglamrefined_mixed_mixed_mid_00", woman = true, clothes = "dressed like a tourist"}, {model = "a_m_y_aa_tourist_casual_mixed_mid_00", clothes = "dressed like a tourist"},
    {model = "a_f_o_aa_activewear_casual_mixed_mid_00", woman = true, old = true, clothes = "in sports clothes"}, {model = "a_m_o_aa_activewear_casual_mixed_mid_00", old = true, clothes = "in sports clothes"},
    {model = "a_f_y_aa_streetwear_casual_mixed_mid_00", woman = true, clothes = "in ordinary street clothes"}, {model = "a_m_y_aa_streetwear_casual_mixed_mid_00", clothes = "in ordinary street clothes"},
  }
  local WITNESS = {"a_f_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_o_aa_activewear_casual_mixed_mid_00", "a_f_y_aa_hipsterarty_casual_mixed_mid_00"}
  local OFFICER = {"s_f_x_ca_policeambient_00", "s_m_x_ca_policeambient_00"}
  function X.person(look, old) if old == nil then old = look.old end return (old and "an older " or "a young ") .. (look.woman and "woman" or "man") end
  function X.look(model) for _, l in ipairs(X.LOOKS) do if l.model == model then return l end end return {model = model or X.LOOKS[14].model, clothes = "in ordinary street clothes"} end

  -- What happened. saw: the witness; who: the kinds of people it may have been (one twice is twice as likely); lie, true_: what they say when
  -- they talk, and only the second one can be checked on the spot
  X.WHAT = {
    {id = "bag", act = "theft", text = "somebody took a bag from a table", saw = "My bag hung on the chair. They took it and walked off, as if it were theirs.", pay = 380, has = {"wallet", "wallet", "phone", "nothing"},
      who = {"gives", "afraid", "runs", "hides", "knife"}, lie = "It is my bag. My name? That must be in there somewhere, I think.", true_ = "It is my own bag. Look, my name and my street are inside the flap."},
    {id = "window", act = "damage", text = "somebody broke the window of a parked car", saw = "One blow, and the window was gone. They looked in, and then they saw me.", pay = 350, has = {"tools", "tools", "phone", "nothing"},
      who = {"drunk", "runs", "hides", "gives", "afraid"}, lie = "That was broken before. The cut on my hand? That is from cooking.", true_ = "It is my own car, and the key is inside. Here are the papers, with my picture."},
    {id = "blow", act = "hurt", text = "somebody knocked another person down", saw = "They shouted at each other, then one of them lay there. The other one walked off.", pay = 420, has = {"phone", "nothing"},
      who = {"drunk", "drunk", "afraid", "runs", "gives"}, lie = "They looked at me in a stupid way. What should I have done?", true_ = "They had my sister by the arm and did not let go. She is on the phone, ask her."},
    {id = "pockets", act = "theft", text = "somebody goes through other people's pockets", saw = "I felt a hand. When I turned round, they were gone, and my phone too.", pay = 360, has = {"wallet", "phone", "phone"},
      who = {"runs", "hides", "gives", "afraid", "knife"}, lie = "Four phones, yes. I collect them.", true_ = "These are from the box for lost things. I work for the buses. Here is my card, call them."},
    {id = "threat", act = "threat", text = "somebody threatened a shop with a knife", saw = "They held a knife over the counter. Nobody is hurt. I still hear my heart.", pay = 600, has = {"knife"},
      who = {"knife", "knife", "drunk", "runs", "shoots"}, lie = "What knife? Oh, that knife.", true_ = "I cook over there. I only carried the knife across the street, and they screamed at me."},
    {id = "kiosk", act = "robbery", text = "somebody robbed a kiosk, with a gun, as it seems", saw = "I saw a gun, or something that looked like one. They took what was in the till.", pay = 800, has = {"pistol"},
      who = {"shoots", "shoots", "knife", "gives", "runs"}, lie = "The gun is made of plastic. I only needed the money for the rent."},
  }
  local WAYS = {{"to the north", 0, 1}, {"to the east", 1, 0}, {"to the south", 0, -1}, {"to the west", -1, 0}}
  function X.way(from, to)                       -- which of the four that is
    local best, most
    for i, w in ipairs(WAYS) do local d = (to.x - from.x) * w[2] + (to.y - from.y) * w[3]; if not most or d > most then best, most = i, d end end
    return best
  end

  function X.on() return s end
  function X.text() return s and (s.state == "caller" and "Speak to the witness" or s.state == "words" and "You speak to them" or "Look for them in the district") end
  local function mark(at, name, colour)
    if s.mark then vh.marker_remove(s.mark) end
    s.mark = vh.marker_add(at, "objective")
    if s.mark then vh.marker_colour(s.mark, colour); vh.marker_name(s.mark, name) end
  end
  local function circle(c, fixed)                -- the marker and the ring; fixed: the person themselves
    c.mid = c.area.mid
    if fixed then
      if s.mark then vh.marker_remove(s.mark) end
      s.mark, c.marked = vh.marker_add_for(c.man.ped, "objective"), true
      if s.mark then vh.marker_colour(s.mark, "yellow"); vh.marker_name(s.mark, "That could be them") end
      return A.show("scene", nil)
    end
    c.marked, c.sight = nil, nil                  -- slipped away again: words and looks count once more
    mark(c.mid, "Seen around here", "light_blue")
    A.show("scene", c.area)
  end
  local function unprompt() local p = s and s.prompt; if p then s.prompt, s.near = nil, nil; vh.note_close(p) end end
  -- The one way out of a scene. how: the people walk off, unless main.lua has taken the one who is looked for.
  function X.over(why)
    local c = s
    if not c then return end
    unprompt()
    s = nil
    if c.panel then vh.note_close(c.panel) end
    if c.mark then vh.marker_remove(c.mark) end
    if c.area then A.show("scene", nil) end
    vh.task_line("scene")
    for _, k in ipairs({"caller", "man", "mate"}) do      -- by name: the witness may be gone already, and a list with a hole ends there
      local q = c[k]
      if q and not q.over then
        S.offer(q)                                -- their key goes at once: for these seconds it was offered and did nothing
        vh.after(k == "caller" and 6000 or 1500, function() S.leave(q, "done") end)
      end
    end
    log("over: %s", why)
    if not H.call() then H.schedule() end
  end
  local function off(text) say(text); X.over(text) end
  local function ask(o)                          -- a question of this scene: one at a time, and no answer is one, too
    local c = s
    if not c or c.panel then return end
    c.panel = vh.talk{ped = o.ped, name = o.name, side = o.side, text = o.text, seconds = o.seconds or 40, options = o.options, on_answer = function(id, why)
      c.panel = nil
      if s == c then o.on(id, why) end
    end}
    if not c.panel then o.on(nil, "no panel") end
  end

  -- ---------------------------------------------------------------- where they went: beside a road, that way, out of sight
  local function place(from, way)
    local w = WAYS[way]
    for _, r in ipairs({75, 60, 95, 50}) do
      for _, side in ipairs({0, 0.5, -0.5}) do
        local q, degrees = vh.road_near{x = from.x + (w[2] + side * w[3]) * r, y = from.y + (w[3] + side * w[2]) * r, z = from.z}
        if q and S.far(q, from) > 25 and math.abs(q.z - from.z) < 20 and not S.seen(q) then return S.beside(q, nil, degrees, 5) end
      end
    end
  end
  local POSE = {gives = "wait", afraid = "smoke", drunk = "drink", hides = "phone"}      -- the others walk about
  local function settle()                        -- from a timer: the one who is looked for is put into the district
    local c = s
    if not c or c.man then return end
    local at = c.spot or place(c.at, c.way) or U.spot(70, 30, 110)
    if not at then return off("nobody has seen them since. The call is closed") end
    c.way = c.spot and c.way or X.way(c.at, at)
    if S.room() == 0 and c.caller then S.leave(c.caller, "done"); c.caller = nil end
    local q, why = S.person{model = c.look.model, at = at, heading = math.random() * 6.28, pose = POSE[c.nature], name = "Somebody", far = 280, gone = function(w) X.lost(w) end}
    if s ~= c then if q then S.leave(q, "done", "now") end return end
    if not q then log("nobody placed: %s", tostring(why)) return off("nobody has seen them since. The call is closed") end
    c.man, c.home, c.state = q, point(at), "search"
    if not POSE[c.nature] then n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end
    -- The marker is the middle of a circle and not the person. With the way wrong it lies wrong, until somebody says so
    c.area = A.new(at, vh.ticks(), A.FOOT, c.what.id == "visit" and 40 or nil)
    if c.wrong == "way" then
      local w = WAYS[c.way % 4 + 1]
      c.area.mid = {x = c.at.x + w[2] * 75, y = c.at.y + w[3] * 75, z = c.at.z}
      c.astray = vh.ticks()
    end
    circle(c)
    say(c.what.id == "visit" and string.format("%s should be round here. Walk up quietly", c.name) or c.knows and "look for them around the marker. Nobody runs there who does not have to" or "somewhere around the marker. You do not know what they look like, so ask people")
  end

  -- ---------------------------------------------------------------- the witness
  local function think(c, what) return (c.wrong == what or c.unsure == what) and "I think it was " or "It was " end
  function X.said(c)                             -- what the witness makes of them
    local clothes, old = c.look.clothes, c.look.old
    if c.wrong == "clothes" then clothes = c.other.clothes elseif c.wrong == "age" then old = not old end
    return think(c, c.wrong == "age" and "age" or "clothes") .. X.person(c.look, old) .. ", " .. clothes .. "."
  end
  local function witness(c)
    local text = c.told and "Is there anything else?" or c.what.saw
    if c.heard then text, c.heard = c.heard, nil end
    c.told = true
    ask{ped = c.caller.ped, name = "Witness", text = text, options = {
        {id = "look", text = "What did they look like?", why = c.knows and "You know that" or nil}, {id = "way", text = "Which way did they go?", why = c.knowsWay and "You know that" or nil},
        {id = "before", text = "Have you seen them before?", why = c.asked and "You asked" or nil}, {id = "go", text = "Thank you. Stay here, please"}},
      on = function(id)
        if id == "look" then c.knows, c.heard = X.said(c), X.said(c)
        elseif id == "way" then
          local w = c.wrong == "way" and WAYS[c.way % 4 + 1] or WAYS[c.way]
          c.knowsWay, c.heard = true, ((c.wrong == "way" or c.unsure == "way") and "I think they went " or "They went ") .. w[1] .. "."
        elseif id == "before" then c.asked, c.heard = true, c.before and c.before.line or "No, never. And I sit here every day."
        else                                     -- "go", or no answer: with what you have by now
          if not c.caller or c.caller.over then return end
          S.offer(c.caller, nil)
          S.pose(c.caller.ped, "arms")
          return vh.after(0, settle)
        end
        if id == "before" and c.before then c.knows = c.knows or X.said(c); c.name = c.before.name end
        witness(c)
      end}
  end

  -- ---------------------------------------------------------------- whoever stands near you
  local HELLO = {"Yes? Is something wrong?", "Officer. What can I do for you?", "Me? What is it?"}
  local function truth(c) return (c.wrong == "clothes" or c.wrong == "age" or not c.knows) and "I saw " .. X.person(c.look) .. ", " .. c.look.clothes .. "." or "They went " .. WAYS[X.way(c.at, c.home)][1] .. "." end
  local function learn(c)                        -- somebody told you what they really saw
    c.knows = X.person(c.look) .. ", " .. c.look.clothes
    if c.marked then c.wrong, c.astray = nil, nil return end
    A.word(c.area, S.alive(c.man.ped) and S.pos(c.man.ped) or c.home, vh.ticks())      -- where, too: the circle gets smaller
    c.wrong, c.astray = nil, nil
    circle(c)
  end
  function X.passer(p)
    local c, key = s, tostring(p)
    c.spoke = c.spoke or {}
    if c.spoke[key] then return say("you asked them already") end
    if not S.borrow(p, nil, 45000) then return say("they do not stop for you") end
    local function back() S.give(p) end
    ask{ped = p, name = "Somebody", text = some(HELLO), options = {{id = "ask", text = "Have you seen somebody who was in a hurry?"}, {id = "you", text = "It is you I am looking for"}, {id = "no", text = "Nothing. Have a good day"}}, on = function(id)
      if id ~= "ask" and id ~= "you" then return back() end
      c.spoke[key] = true
      local text
      if id == "you" then
        c.miss = (c.miss or 0) + 1
        if c.miss <= 3 then U.standing(-1) end
        text = "Me? I have been at work since six! But you are right, there was somebody. " .. truth(c)
        learn(c)
        log("the wrong one, %d", c.miss)
      elseif math.random(100) <= 50 then text = "There was somebody. " .. truth(c); learn(c)
      else
        local name = H.known.hear(S.area())      -- they may know somebody else you look for
        text = name and string.format("Not that one. But %s sits round here most evenings, if you want to know.", name) or "No, sorry. I only just came out."
      end
      ask{ped = p, name = "Somebody", text = text, seconds = 12, options = {{id = "ok", text = id == "you" and "Excuse me" or "Thank you"}}, on = back}
    end}
    if not c.panel then back() end
  end

  -- ---------------------------------------------------------------- the one you look for
  local function used(c)                         -- how it stands between you and them just now
    local me = S.me()
    local stun = H.stun.inHand()
    local mate = c.mate and S.alive(c.mate.ped) and S.far(S.pos(c.mate.ped), S.pos(c.man.ped)) < 15
    return {gun = not stun and gun(me), stun = stun, mate = mate or nil, far = S.far(S.pos(me), S.pos(c.man.ped)), rough = c.rough ~= nil, round = c.round or 1, before = c.before and c.before.how, out = c.out}
  end
  local function hand(c, how)                    -- to main.lua: "up", "run", "shoot" or "stab"; from here on it is an arrest like any other
    local q, armed = c.man, how == "shoot" and "weapon_pistol" or (how == "stab" or c.out) and "weapon_knife" or nil      -- c.out: the knife was drawn, also when they gave up after it
    if not q or not S.alive(q.ped) then return X.over("they are gone") end
    local kind = {text = c.what.text, act = c.what.act, clear = c.told and not c.wrong and not c.unsure, confessed = c.confessed, warrant = c.what.id == "visit" and c.before.state == "warrant" or nil, pay = c.what.pay, has = c.what.has, armed = armed, scene = c, look = c.look.model, nature = c.nature, name = c.name, no = c.before and c.before.no, word = c.word, warned = c.word == "warn" or c.word == "order", began = how == "shoot" or how == "stab"}
    function kind.ended(result) X.result(c, kind, result) end
    local mate = c.mate
    if mate and not mate.over then c.mate = nil else mate = nil end
    local who, officer = q.ped, mate and mate.ped
    -- Off the stage, but not given back to the game: main.lua does that when its call closes, as with every suspect of its own. Given back
    -- here, the menu took them away as soon as they were 70 m off and out of sight, long before a chase is lost. (S.leave gives back
    -- whoever it still knows the body of; stage.lua has no word for "yours now".)
    for _, o in ipairs({q, mate}) do local ped = o.ped; o.ped = nil; S.leave(o, "taken", "stay"); o.ped = ped end
    H.hunt(who, kind, how == "up", officer)
    X.over("handed over: " .. how)
  end
  local function tale(c)                         -- they stay, and they talk: did they do it?
    ask{ped = c.man.ped, name = c.name or "The person", text = c.innocent and c.what.true_ or c.what.lie, seconds = 45, options = {{id = "take", text = "You come with me"}, {id = "go", text = "That is all right. You can go"}}, on = function(id)
      if id == "go" then
        local ok = c.innocent
        U.judged(ok == true, ok and math.floor(c.what.pay / 2) or 0, ok and "it was as they said. The witness was wrong about them" or "you let them go, and it was them")
        H.book.add(c.what.text, ok and "right" or "mistake", 0)
        if not ok then H.known.lost({kind = {text = c.what.text, look = c.look.model, nature = c.nature, name = c.name, no = c.before and c.before.no}, suspect = c.man.ped}, "let go") end
        if ok then U.remember("mercy", c.man.ped, {name = c.name, what = c.what.text}) end
        X.told(c, ok and "let go, and rightly" or "let go")
        return X.over("let go")
      end
      c.confessed = not c.innocent
      hand(c, "up")                               -- no answer too: they stand there with their hands up, and the cuffs are up to you
    end}
  end
  function X.words(first)                        -- the ladder: words first. What they do shows before you choose
    local c = s
    if not c or not c.man or not S.alive(c.man.ped) then return end
    c.state, c.round = "words", (c.round or 0) + 1
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c.man.ped, S.me(), -1, 0.0, 0.0, 0.0)
    ask{ped = c.man.ped, name = c.name or "The person", side = c.out and "The knife is out" or nil, text = first or N.some(N.SIGNS[c.nature]), seconds = c.out and 15 or 30, options = {
        {id = "calm", text = "Calm: nobody has to get hurt. Tell me what happened"}, {id = "order", text = "Order: stop, police, hands where I can see them"}, {id = "warn", text = "Warn: one more step, and I use force", danger = true}},
      on = function(id)
        if not S.alive(c.man.ped) then return end
        if not id then                            -- no word from you: they walk on, and you may try again
          c.state, c.out = "search", nil
          n("TASK::TASK_WANDER_STANDARD", c.man.ped, 10.0, 0)
          return say("they walk on. You can still speak to them")
        end
        local o = used(c)
        local what = N.next(c.nature, id, o, math.random(100))
        c.word = id
        log("%s to somebody who %s, chance %d: %s", id, c.nature, N.chance(c.nature, id, o), what)
        if what == "up" then
          if N.SOFT[c.nature] and not c.out then return tale(c) end
          return hand(c, "up")
        elseif what == "again" then return X.words(N.some(N.AGAIN[c.nature]))
        elseif what == "draw" then
          c.out = true
          vh.give_weapon(c.man.ped, "weapon_knife")
          return X.words("Now there is a knife in their hand. They do not come nearer.")
        end
        hand(c, what)
      end}
  end
  function X.man()                               -- the same key and the same first question as beside everybody else
    local c = s
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c.man.ped, S.me(), -1, 0.0, 0.0, 0.0)
    local text = c.asks and "Still me. Was there something else?" or some(HELLO)
    ask{ped = c.man.ped, name = c.name or "Somebody", text = text, options = {{id = "ask", text = "Have you seen somebody who was in a hurry?", why = c.asks and "You asked" or nil}, {id = "you", text = "It is you I am looking for"}, {id = "no", text = "Nothing. Have a good day"}}, on = function(id)
      if id == "you" then return X.words() end
      if id ~= "ask" then
        if POSE[c.nature] then S.pose(c.man.ped, POSE[c.nature]) else n("TASK::TASK_WANDER_STANDARD", c.man.ped, 10.0, 0) end
        return
      end
      c.asks = true                              -- they say no, as others do. How they say it is what you came for
      ask{ped = c.man.ped, name = "Somebody", side = "You notice", text = N.some(N.SIGNS[c.nature]), seconds = 15, options = {{id = "you", text = "It is you I am looking for"}, {id = "no", text = "Thank you"}}, on = function(again) if again == "you" then X.words() end end}
    end}
  end
  local function spooked(c, why)                 -- they have seen how you come
    c.rough = why
    c.heat = 0
    log("they notice you: %s", why)
    if c.nature == "gives" or c.nature == "drunk" then return end      -- they stay where they are
    if c.nature == "hides" and not c.moved then  -- away from there, quietly: once
      c.moved = true
      local at = place(c.home, math.random(4))
      if at then
        c.home = point(at)
        A.word(c.area, at, vh.ticks(), false)
        S.still(c.man.ped)
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", c.man.ped, point(at), 1.6, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
        circle(c)
        return say(string.format("they saw %s and slipped away. Somebody has seen them a street further", why))
      end
    end
    say(string.format("they saw %s", why))
    hand(c, c.nature == "shoots" and math.random(100) <= 40 and "shoot" or "run")
  end
  function X.lost(why)                           -- the one who is looked for is gone before you had them
    local c = s
    if not c or why == "taken" or why == "done" then return end
    if why == "dead" then
      if not H.inquiry.mine(c.man.ped) then return off("the one you were looking for is dead. It was not you, so others look into it") end
      U.judged(false, 0, "the one you were looking for is dead, and nobody had asked them anything")
      H.book.add(c.what.text, "dead", 0)
      H.inquiry.note{dead = true, armed = false, warned = false, began = false}
      X.told(c, "dead")
      return X.over("dead")
    end
    off("nobody has seen them since. The call is closed")
  end
  -- How the arrest went, told by main.lua: "arrest", "dead", "away" or "off".
  function X.result(c, kind, result)
    if result == "arrest" and c.innocent then
      local who, till = c.man.ped, vh.ticks() + 1200000
      local function told()                        -- once, when search, questions and the way to the station are over
        if not H.asks.knows(who) then return end   -- you let them go yourself, or a load
        if H.asks.held(who) and vh.ticks() < till then return vh.after(3000, told) end
        if not kind.letGo then U.judged(false, 0, "it was as they would have told you: they did nothing. They are free again") end      -- else you saw it yourself
      end
      vh.after(9000, told)
      result = "innocent"
    end
    X.told(c, result)
    log("%s: %s, words: %s", c.what.id, result, tostring(c.word))
  end
  function X.told(c, how) if H.arc then H.arc.told(c, how) end end      -- arc.lua keeps it for the end of the shift

  -- ---------------------------------------------------------------- backup: one officer who walks beside you
  local function comes(q)                        -- 3 runs, 2 only walks (measured on 2026-12-26): from afar they run
    local p, me = S.pos(q.ped), S.pos(S.me())
    q.toMe = {d = S.far(p, me), at = vh.ticks()}
    n("TASK::TASK_GO_TO_ENTITY", q.ped, S.me(), -1, 3.0, q.toMe.d > 12 and 3.0 or 1.0)
    log("the officer on foot is %.0f m away, %+.1f m in height", q.toMe.d, p.z - me.z)
  end
  local function beside(q, now)                  -- once a second: they stay with you, and are told again when they stand
    local d = S.far(S.pos(q.ped), S.pos(S.me()))
    if d < 6 or d < q.toMe.d - 3 then q.toMe.d, q.toMe.at = d, now return end
    if now - q.toMe.at < 5000 then return end
    log("the officer on foot comes no nearer: %.0f m, was %.0f, %.1f m/s", d, q.toMe.d, n("ENTITY::GET_ENTITY_SPEED", q.ped) or 0)
    comes(q)
  end
  function X.backup()
    local c = s
    if c.mate then return say("backup is already on its way") end
    if S.room() == 0 and c.caller and c.man then S.leave(c.caller, "done"); c.caller = nil end
    local at = U.spot(35, 15, 60)
    local q = at and S.person{model = some(OFFICER), at = at, name = "Officer", far = 280}
    if not q then return say("nobody is free right now") end
    if s ~= c then return S.leave(q, "done", "now") end
    c.mate = q
    comes(q)
    say("an officer comes on foot and stays with you (a quarter less pay)")
  end

  -- ---------------------------------------------------------------- once a second
  local function near(c, here)                   -- whoever stands beside you, the one you look for among them
    local best, d
    local function look(p)
      if not S.alive(p) or S.car(p) then return end
      local f = S.far(S.pos(p), here)
      if f < 3.2 and (not d or f < d) then best, d = p, f end
    end
    look(c.man.ped)
    for _, p in ipairs(vh.nearby_people(6, 12)) do
      local mine = c.caller and p == c.caller.ped or c.mate and p == c.mate.ped or p == c.man.ped
      if not mine and n("PED::IS_PED_HUMAN", p) == true and not (vh.has("story_person") and vh.story_person(p)) and not S.taken(p) and not (vh.outfit and (vh.outfit(p) or {}).uniform) then look(p) end
    end
    return best
  end
  function X.tick(now)
    local c = s
    if not c then return end
    local me = S.me()
    local here = S.pos(me)
    if now - c.since > LIMIT then return off("the call timed out") end
    if S.far(c.at, here) > WIDE and (not c.mid or S.far(c.mid, here) > WIDE) then return off("you are too far away. The call goes to another unit") end
    if c.state == "caller" then return end
    if not c.man then return end
    vh.task_line("scene", {left = "Look for " .. (c.name or c.knows and (c.knows:gsub("^It was ", ""):gsub("^I think it was ", ""):gsub("%.$", "")) or "somebody who was in a hurry"), right = c.state == "search" and "around the marker" or nil})
    if c.caller and not c.caller.over and S.far(S.pos(c.caller.ped), here) > 35 then S.leave(c.caller, "done"); c.caller = nil end
    if c.mate and (c.mate.over or not S.alive(c.mate.ped)) then c.mate = nil end
    if c.mate and not H.crew.has(c.mate.ped) then beside(c.mate, now) end      -- with an order of yours they are crew.lua's
    if c.state ~= "search" or c.panel then unprompt() return end
    local p = S.pos(c.man.ped)
    if c.mid and not c.astray and not c.marked and A.out(c.area, p) then c.home = point(p) A.word(c.area, p, now, false) circle(c) end      -- they walked on, and somebody saw them
    if c.astray and now - c.astray > 75000 and S.far(c.mid, here) < 60 or c.astray and now - c.astray > 120000 then
      c.wrong, c.astray, c.home = nil, nil, point(p)
      A.word(c.area, p, now)
      circle(c)
      vh.notify("Dispatch: another caller has seen them elsewhere. The marker is moved")
    elseif not c.marked and not c.astray and A.due(c.area, now, here) then
      local way = A.word(c.area, p, now)
      c.home = point(p)
      if c.area.words >= A.WORDS then
        circle(c, true)
        log("word %d: marked", c.area.words)
        vh.notify("Dispatch: somebody has them in sight and stays with them. They are marked")
      else
        circle(c)
        log("word %d: %.0f m round them, the player %.0f m from them", c.area.words, c.area.r, S.far(p, here))
        vh.notify(way and string.format("Dispatch: seen again, on the way %s. The circle is smaller now", way) or "Dispatch: seen again, about the same place. The circle is smaller now")
      end
    end
    if c.marked then c.mid = p end
    local d = S.far(p, here)
    -- Really seen: you know what they look like, and they stand in your view, near and with nothing between, for three looks
    if not c.marked and c.knows and c.wrong ~= "clothes" and c.wrong ~= "age" then
      c.sight = d < 18 and d > 3.2 and S.seen(p) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", me, c.man.ped, true, false) == true and (c.sight or 0) + 1 or 0
      if c.sight >= 3 then circle(c, true) log("seen by the player, %.0f m", d) say("that could be them. Walk up quietly") end
    end
    -- How you come. They have to have an eye on you for about two seconds
    local car = S.car(me)
    local speed = n("ENTITY::GET_ENTITY_SPEED", car or me) or 0
    local held = not car and gun(me)
    local why = d < 90 and (U.sirenOn() or car and n("VEHICLE::IS_VEHICLE_SIREN_ON", car) == true) and "the siren" or d < 30 and held and "the weapon in your hand" or d < 30 and not car and speed > 4.5 and "you running" or d < 40 and car and speed > 15 and "a car that comes too fast"
    if not why then c.heat = math.max(0, (c.heat or 0) - 1) else c.heat = (c.heat or 0) + 1 end
    if (c.heat or 0) >= 3 then unprompt() return spooked(c, why) end
    local who = not car and near(c, here) or nil
    if who ~= c.near then
      unprompt()
      if who then
        c.near = who
        c.prompt = vh.prompt{text = "Speak to them", entity = who, radius = 3.5, on_use = function()
          if s ~= c or c.state ~= "search" or c.panel or not S.alive(who) then return end
          unprompt()
          if who == c.man.ped then X.man() else X.passer(who) end
        end}
      end
    end
  end

  -- ---------------------------------------------------------------- it begins
  -- From a timer. o: {what = id, before = {no, name, how, line, look, nature}, nature, wrong, innocent, spot}, all by chance when left out. -> did it begin?
  function X.begin(o)
    o = o or {}
    if s or not U.free() or S.room() < 2 or H.inquiry.off() then return false end
    local at = U.spot(65, 25, 105)
    if not at then return false end
    local what = X.WHAT[math.random(#X.WHAT)]
    for _, w in ipairs(X.WHAT) do if w.id == o.what then what = w end end
    local look = o.before and X.look(o.before.look) or some(X.LOOKS)
    local other, from = look, math.random(#X.LOOKS)
    for i = 0, #X.LOOKS - 1 do if other.clothes == look.clothes then other = X.LOOKS[(from + i) % #X.LOOKS + 1] end end
    local c = {what = what, at = point(at), since = vh.ticks(), state = "caller", look = look, other = other, before = o.before, spot = o.spot, way = math.random(4), nature = o.before and o.before.nature or o.nature or some(what.who)}
    c.wrong = o.wrong
    if c.wrong == nil and math.random(100) <= 33 then c.wrong = some({"clothes", "age", "way"}) end
    if c.wrong == "clothes" and other.clothes == look.clothes then c.wrong = nil end
    c.unsure = not c.wrong and math.random(100) <= 33 and some({"clothes", "way"}) or nil      -- "I think", and it is right all the same
    if o.innocent ~= nil then c.innocent = o.innocent else c.innocent = N.SOFT[c.nature] and not o.before and what.true_ ~= nil and math.random(100) <= 35 end
    s = c
    local q = S.person{model = some(WITNESS), at = at, heading = math.random() * 6.28, pose = "phone", name = "Witness", text = "Ask what they saw", radius = 3, far = 280,
      on_use = function() if s == c and c.state == "caller" and not c.panel then witness(c) end end,
      gone = function(why)
        if s ~= c then return end
        c.caller = nil
        if c.state == "caller" and why ~= "done" then off("the witness is gone") end
      end}
    if not q or s ~= c then s = s ~= c and s or nil; if q then S.leave(q, "done", "now") end return false end
    c.caller = q
    mark(c.at, "Witness", "light_blue")
    vh.notify("Dispatch: " .. what.text .. ". A witness waits at the marker")
    log("%s, somebody who %s, wrong: %s, innocent: %s", what.id, c.nature, tostring(c.wrong), tostring(c.innocent))
    return true
  end
  -- Somebody of the list (known.lua) at the place where they were seen: no witness, and you know the name.
  function X.visit(e, before)
    if s or not U.free() or S.room() < 1 then return false end
    local q, degrees = vh.road_near{x = e.x, y = e.y, z = e.z}
    local at = q and S.far(q, e) < 60 and S.beside(q, nil, degrees, 5) or {x = e.x, y = e.y, z = e.z}
    if S.seen(at) and S.far(at, S.pos(S.me())) < 60 then return false end
    local nature = before.how ~= "hurt" and math.random(100) <= 75 and some({"gives", "afraid"}) or before.nature
    local what = {id = "visit", text = e.what, pay = 350, has = {"phone", "nothing", "wallet"}, lie = "I knew you would come sooner or later. I am tired of looking over my shoulder."}
    s = {what = what, at = point(at), spot = at, since = vh.ticks(), state = "caller", look = X.look(e.look), before = before, name = e.name, knows = e.name, nature = nature, way = 1, innocent = false, asked = true}
    settle()
    return s ~= nil
  end
  return X
end
