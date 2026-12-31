-- Police duty, calls with two sides (truth.lua plays them): five stories, each with several truths behind it. Only words and numbers, no game
-- in here, so that a test can look at every one of them.
--   act, text, pay    what the caller reports; as in scene.lua
--   caller, other     the two people: name (what the key beside them says), pose
--   truths            one is drawn when the call is taken, and from there on nothing is thrown any more:
--     who             who did it: "caller", "other" or nil (nobody)
--     right           what would be right for each: "arrest", "ticket", "help" or "go"
--     caller, other   says (their side of it, the same each time), look (what you see on them), yes (what they say when it is enough),
--                     hides (they have another reason to be nervous: then `yes` tells that one), runs (they run rather than be taken along)
--     place, radio    what the place shows and what the radio knows
--     against         the traces and whom each speaks against: look = "other" means that the look at the other one counts
--     truth           one sentence for the end
-- No trace may lie with the first one you speak to, the caller, when it settles the matter at once (the test sees to it). Honest people may
-- be nervous too, and liars calm: how somebody looks is no answer.
return function()
  local Y = {ROLES = {"caller", "other"}, WAYS = {"arrest", "ticket", "help", "go"}}
  Y.LIST = {
    {id = "till", act = "theft", text = "money is gone from a food stand", pay = 400, has = {"wallet", "wallet", "nothing"},
      caller = {name = "The owner of the stand", pose = "arms"}, other = {name = "The helper", pose = "wait"},
      truths = {
        {who = "other", right = {caller = "go", other = "arrest"}, against = {look = "other", place = "other", radio = "other"},
          caller = {says = "Two hundred and forty dollars, the whole morning. I was only gone for ten minutes. The helper was here.", look = "They keep counting on their fingers. Nothing else."},
          other = {says = "I was gone myself at noon. I took the bus down to the market for more ice, ask the driver.", look = "One pocket of the apron is thick, and a hand stays on it.", yes = "All right. All right! I wanted to put it back on Friday."},
          place = "The cash box is open, and the lock has no scratch. Whoever did it had the key.", radio = "The radio: the bus to the market has not run since yesterday. The bridge is closed.",
          truth = "The helper took it while the stand was empty, with the spare key."},
        {who = "caller", right = {caller = "ticket", other = "go"}, against = {look = "caller", place = "caller", radio = "caller"},
          caller = {says = "Two hundred and forty dollars, the whole morning. I was only gone for ten minutes. The helper was here.", look = "They ask twice when the paper for the insurance is ready.", yes = "I never thought somebody would really come out for that. Nobody took anything."},
          other = {says = "I sold eleven cups of lemonade today. Eleven. Where should two hundred dollars come from?", look = "Their hands shake, and the apron has nothing in it but napkins."},
          place = "The list of the day hangs beside the cash box: eleven cups, thirty-three dollars.", radio = "The radio: the same owner reported the same sum three weeks ago, at another corner.",
          truth = "Nothing was stolen. The owner wanted the insurance to pay a second time."}}},
    {id = "dent", act = "damage", text = "two people shout at each other over a dented car", pay = 300, has = {"phone", "nothing"},
      caller = {name = "The owner of the car", pose = "arms"}, other = {name = "The neighbour", pose = "smoke"},
      truths = {
        {who = "other", right = {caller = "go", other = "ticket"}, against = {look = "other", place = "other"},
          caller = {says = "They backed into my door, looked at it, and wanted to go. I stood at the window!", look = "Slippers and a bathrobe. They really did come straight from the window."},
          other = {says = "I have not moved my car since Sunday. The engine is as cold as my coffee.", look = "A car key in the hand, and a smear of blue paint on the sleeve.", yes = "It is a very small dent. I thought it could wait until after lunch."},
          place = "Fresh tracks of wet tyres lead away from the dent, and into the drive next door.", radio = "The radio: nothing about either of them.",
          truth = "The neighbour backed into the door and hoped that nobody had seen it."},
        {who = nil, right = {caller = "go", other = "go"}, against = {}, clears = {"place", "radio"},
          caller = {says = "They backed into my door, who else? They park beside me every night!", look = "Red in the face, and hoarse. They have been at it for a while."},
          other = {says = "It was not me. But try to say one word when somebody shouts like that.", look = "They fold their arms and look away. They have had enough."},
          place = "The dent is a metre above the ground, and there is green bark in it. No car did that.", radio = "The radio: the city cut the trees in this street this morning. A branch came down.",
          truth = "It was a branch. Nobody did anything."}}},
    {id = "bike", act = "theft", text = "somebody has found a stolen bicycle, with somebody on it", pay = 350, has = {"tools", "phone", "nothing"},
      caller = {name = "The one who called", pose = "phone"}, other = {name = "The one with the bicycle", pose = "wait"},
      truths = {
        {who = "other", right = {caller = "go", other = "arrest"}, against = {look = "other", place = "other", radio = "other"},
          caller = {says = "That is mine. It has a bell shaped like a duck, I put it on myself.", look = "The helmet in their hand has the same colour as the frame."},
          other = {says = "I have had it for years. It was a birthday present.", look = "The end of a flat bar looks out of the bag.", yes = "It stood there for days! Nobody leaves a good one out for days.", runs = true},
          place = "A lock, cut through, lies behind the bench. The cut still shines.", radio = "The radio: reported this morning. A blue one, with a duck on the handlebar.",
          truth = "They stole it last night and wanted to sell it tomorrow."},
        {who = nil, right = {caller = "go", other = "go"}, against = {}, clears = {"look_other", "radio"},
          caller = {says = "That is mine. It has a bell shaped like a duck, I put it on myself.", look = "They hold up a photo of it. It is a real one."},
          other = {says = "I paid eighty dollars for it, at the flea market. There was a duck on it, that is why I took it.", look = "They have the receipt with them: eighty dollars, one bicycle, with duck."},
          place = "Nothing but gum and bottle tops.", radio = "The radio: a stall at the flea market was closed on Sunday, for stolen bicycles.",
          truth = "It was stolen, but not by them: they paid for it and knew nothing."},
        {who = nil, right = {caller = "go", other = "arrest"}, against = {look = "other"}, clears = {"place", "radio"}, odd = "other",
          caller = {says = "I think that is mine. Or it looks like it. They ran when I called out.", look = "Now that they stand close, they are no longer sure."},
          other = {says = "It is my own bicycle. Can I go now? I have to go now.", look = "They look round at every car. Their weight is on the front foot.", yes = "The bicycle is mine! It is only... there is something from last year. A paper from the court.", hides = true, runs = true},
          place = "There is a number under the saddle, and it fits the papers they carry.", radio = "The radio: the bicycle is theirs. But there is a warrant for the name.",
          truth = "The bicycle was their own. They were nervous because of an old warrant."}}},
    {id = "fall", act = "hurt", text = "somebody lay at the foot of some steps, and somebody else stood above", pay = 420, has = {"phone", "nothing"},
      caller = {name = "The one who fell", pose = "exhausted"}, other = {name = "The one who stood above", pose = "stressed"},
      truths = {
        {who = "other", right = {caller = "help", other = "arrest"}, against = {look = "other", place = "other"},
          caller = {says = "I felt two hands on my back. Then there were only steps.", look = "One arm hangs, and they are pale. They should see a doctor."},
          other = {says = "I only just came round the corner, and there they lay. I wanted to help.", look = "A button is missing on the coat, and the thread still hangs there.", yes = "They owe me money since spring! I only gave them a push. Only one."},
          place = "A torn off button lies on the top step.", radio = "The radio: the two were here before, for shouting. Nobody was charged.",
          truth = "They pushed, over money. The button on the top step was theirs."},
        {who = nil, right = {caller = "help", other = "go"}, against = {}, clears = {"place", "look_caller"},
          caller = {says = "Somebody pushed me. I think. I am quite sure that somebody must have pushed me.", look = "They smell of beer, and one shoe is open. One arm hangs."},
          other = {says = "I only just came round the corner, and there they lay. I wanted to help.", look = "They have put their own jacket under the other one's head."},
          place = "The third step is loose and tips when you tread on it. A shoelace hangs on it.", radio = "The radio: the city knows about these steps. Three calls this month.",
          truth = "Nobody pushed. It was a loose step, an open shoe and some beer."}}},
    {id = "door", act = "damage", text = "somebody climbs through a window next door", pay = 450, has = {"tools", "tools", "goods"},
      caller = {name = "The one from next door", pose = "phone"}, other = {name = "The one at the window", pose = "wait"},
      truths = {
        {who = "other", right = {caller = "go", other = "arrest"}, against = {look = "other", place = "other", radio = "other"},
          caller = {says = "They went in by the kitchen window, head first. The people there are away, I water the flowers.", look = "They have a watering can with them. It is still full."},
          other = {says = "I live here. I lost my key. Is it forbidden to climb into your own kitchen?", look = "Work gloves in this heat, and somebody else's ring on the little finger.", yes = "The window stood open. Almost. I took nothing yet!", runs = true},
          place = "The frame is broken from outside, with a flat bar. The marks are fresh.", radio = "The radio: the people of that house are on a ship until Thursday.",
          truth = "They broke in, because the house stood empty."},
        {who = nil, right = {caller = "go", other = "help"}, against = {}, clears = {"look_other", "radio"},
          caller = {says = "They went in by the kitchen window, head first. I have never seen that face before.", look = "They talk very quietly, and look at the ground. They are not sure of it any more."},
          other = {says = "I moved in yesterday. The door fell shut, my key is inside, and the cooker is on.", look = "Flour on the shirt, no shoes. The name on the parcel in the hall is theirs."},
          place = "Boxes from a move stand in front of the house. It smells of something burnt.", radio = "The radio: the house was let last week. The name fits.",
          truth = "They live there since yesterday and had locked themselves out."}}},
  }
  function Y.get(id) for _, s in ipairs(Y.LIST) do if s.id == id then return s end end end
  -- The traces of a truth that count: those against somebody and those that clear somebody. -> {place = true, look_other = true, ...}, how many
  function Y.traces(t)
    local out, count = {}, 0
    local function add(k) if not out[k] then out[k] = true count = count + 1 end end
    for where, whom in pairs(t.against) do add(where == "look" and "look_" .. whom or where) end
    for _, k in ipairs(t.clears or {}) do add(k) end
    return out, count
  end
  -- How many of the found traces speak against this one. found: {place = true, look_other = true, radio = true, ...}
  function Y.against(t, role, found)
    local c = 0
    for where, whom in pairs(t.against) do if whom == role and found[where == "look" and "look_" .. role or where] then c = c + 1 end end
    return c
  end
  -- They are told what does not fit. timid: they give in sooner. -> "yes", "no" (they stick to it) or "empty" (nothing speaks against them)
  function Y.confront(t, role, found, timid)
    local c = Y.against(t, role, found)
    if c == 0 then return "empty" end
    if t[role].hides then return "yes" end
    if t.who ~= role then return "empty" end
    return c >= (timid and 1 or 2) and "yes" or "no"
  end
  -- One decision against what would be right. how: "arrest", "ticket", "help", "go", "away", "dead", "gone" -> "right", "part", "wrong", "open"
  function Y.rate(right, how, hides)
    if how == "gone" then return "open" end      -- they left before you came to it: not held against you
    if how == "away" then return right == "arrest" and "part" or "open" end      -- innocent, and off all the same: they had a reason of their own
    if how == "dead" then return "wrong" end
    if how == right then return "right" end
    if right == "go" then return how == "help" and "right" or "wrong" end
    if right == "help" then return how == "go" and "part" or "wrong" end
    if right == "ticket" then return how == "arrest" and "part" or how == "go" and "wrong" or "part" end
    return how == "ticket" and "part" or hides and "part" or "wrong"
  end
  -- The end of it. done: role -> how; found as above. -> {good = true, nil (neither) or false, found, of, marks = {role -> mark}}
  function Y.sum(t, done, found, lost)
    local traces, of = Y.traces(t)
    local r = {found = 0, of = of, marks = {}}
    for k in pairs(traces) do if found[k] then r.found = r.found + 1 elseif lost and lost[k] then r.of = r.of - 1 end end
    local worst = "right"
    for _, role in ipairs(Y.ROLES) do
      local m = Y.rate(t.right[role], done[role] or "go", t[role].hides)
      r.marks[role] = m
      if m == "wrong" then worst = "wrong" elseif m ~= "right" and worst == "right" then worst = "part" end
    end
    if worst ~= "part" then r.good = worst == "right" end
    return r
  end
  -- Which story comes next: not one of the last ones. last: a list of ids
  function Y.pick(last, dice)
    local free = {}
    for _, s in ipairs(Y.LIST) do local was = false for _, id in ipairs(last or {}) do was = was or id == s.id end if not was then free[#free + 1] = s end end
    if #free == 0 then free = Y.LIST end
    return free[dice(#free)]
  end
  return Y
end
