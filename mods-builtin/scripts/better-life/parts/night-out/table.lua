-- Night out, what happens at a stop: you eat and drink with your hands, the one beside you says something, and once an evening somebody bumps
-- into you.
--   A.show(option)     the posture for what you ordered, for you and the friend who came along
--   A.talk()           a line of your friend with three answers, or of the bar when you are alone: once at each stop
--   A.bump()           once an evening, at the bar or the club: laugh, pay, or shove. Shoving gets both of you thrown out
-- H: {S, night = function, cfg = function, say, log, pay = function(sum, what) -> ok, next = function}
return function(vh, H)
  local S = H.S
  local A = {}
  local function mate() local e = H.night() return e and e.mate and not e.mate.over and S.alive(e.mate.ped) and e.mate or nil end
  local function mood(e, by) e.mood = math.max(0, math.min(100, e.mood + by)) end

  function A.show(o)
    local me, e = S.me(), H.night()
    if not e or not H.cfg().show or not me or S.car(me) or o.dance or o.id == "watch" then return end
    local pose = o.fed and (o.fed.food or 0) > 0 and "eat" or "drink"
    if not S.canPose(pose) then return end
    S.pose(me, pose)
    local q = mate()
    if q then S.pose(q.ped, pose) end
    vh.after(12000, function()
      if S.me() == me and not (H.night() and H.night().dancing) then S.still(me) end
      if q and not q.over and S.alive(q.ped) then S.still(q.ped) if H.night() == e then e.task = 0 end end
    end)
  end

  -- what they say; three answers: text, mood, what comes back
  local TALK = {
    {"Do you remember our first evening? You ordered fish and got a cat.", {"It was a good cat", 6, "It still sends its regards"}, {"I paid for that cat", 4, "And tipped it, too"}, {"That was somebody else", -2, "Was it? Well. Cheers anyway"}},
    {"I might leave the city. Tell me not to.", {"Do not leave", 7, "I needed to hear that"}, {"Where would you go?", 5, "Somewhere with fewer sirens"}, {"Maybe you should", 1, "Honest, as ever"}},
    {"You look tired. Is it work or trouble?", {"Work", 3, "Then tonight we do not talk about it"}, {"Trouble", 5, "Say the word and I am there"}, {"I am fine", -1, "You always say that"}},
    {"What do we drink to?", {"To us", 7, "To us. And to nobody in particular"}, {"To money", 3, "May it find us one day"}, {"To quiet nights", 5, "In this city? Cheers"}},
  }
  local ALONE = {
    {"Long day? You sit like somebody who has carried something heavy.", {"You could say that", 5, "Then this one is for the way home"}, {"It is over now", 4, "That is the spirit"}, {"I came for the quiet", 2, "Say no more"}},
    {"First time here? I never forget a face.", {"I hope that is good news", 5, "So far"}, {"I live around the corner", 4, "Then I will see you again"}, {"Just passing through", 2, "They all say that"}},
  }
  A.lines, A.alone = TALK, ALONE
  function A.talk()
    local e = H.night()
    if not e or e.talked == e.at or e.panel or e.dancing or not H.cfg().talk then return end
    e.talked = e.at
    local q, name = mate(), e.with[1] and e.with[1].name
    local list = name and TALK or ALONE
    local t = list[(S.day() + e.at) % #list + 1]
    e.panel = vh.talk{ped = q and q.ped or nil, name = name or "Behind the bar", text = t[1], seconds = 30, level = 4,
      options = {{id = "2", text = t[2][1]}, {id = "3", text = t[3][1]}, {id = "4", text = t[4][1]}}, on_answer = function(id)
      if H.night() ~= e then return end
      e.panel = nil
      local a = t[tonumber(id)]
      if not a then return end
      mood(e, a[2])
      vh.emit("calm", {by = 0.06})
      vh.notify((name or "Behind the bar") .. ": \"" .. (vh.translate and vh.translate(a[3]) or a[3]) .. "\"")
    end}
  end

  function A.bump()
    local e = H.night()
    if not e or e.bumped or e.panel or e.dancing or not H.cfg().bump or not e.stop or not e.stop.door then return end
    e.bumped = true
    local sum = S.cost(12)
    e.panel = vh.talk{name = "Somebody", text = "Watch where you are standing! That was a full glass.", seconds = 30, level = 2, options = {
      {id = "sorry", text = "Sorry. Are you all right?"}, {id = "pay", text = "The next one is on me", right = "$" .. sum, why = e.spent + sum > H.cfg().budget and "Over your budget" or nil}, {id = "shove", text = "Shove them away"}}, on_answer = function(id)
      if H.night() ~= e then return end
      e.panel = nil
      if id == "shove" then
        H.log("thrown out")
        mood(e, -20)
        S.deed("brawl", {points = -2, seen = "witness"})
        vh.emit("calm", {by = -0.1})
        H.say("the doorman throws both of you out")
        if H.cfg().news then S.news(e.stop.id == "club" and "Two guests were thrown out of a club last night" or "Two guests were thrown out of a bar last night", {kind = "people"}) end
        return H.next()
      end
      if id == "pay" and H.pay(sum, "a drink for somebody") then
        mood(e, 6)
        S.deed("bought_round", {points = 1, seen = "witness"})
        return H.say("they laugh. In the end you know each other's names")
      end
      H.say(id == "sorry" and "they wave it off" or "they mutter something and go")
    end}
  end
  return A
end
