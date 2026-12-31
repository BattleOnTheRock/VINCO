-- Work, fifth file: the courses of the job centre. About ten minutes each, and played: somebody explains, you do it, somebody asks. Who gets most of it
-- right has the certificate ("course_done" {id, name, day}), in Documents and as the answer to "course_ask" ("courses"). Not passed: nothing but the
-- fee is lost, and the next try costs half. In the week after prison, or while you get unemployment pay, the first one is free.
--   steps   {"say", text}   {"ask", question, right, wrong, wrong, why}   {"act", text, posture, seconds}   {"walk", metres, what it is, key}
--           {"drive", from, to, what it is, key}   {"car", {models}, what they say when there is none}   {"back", text}
-- What other mods teach (evening school, hunting) is kept here, too, as long as it comes with an id.
return function(vh, S, E, R)
  local M = {}
  local say, log, money = E.say, E.log, E.money
  local LIST = {
    {id = "forklift", name = "Forklift certificate", teacher = "Nils Aker", price = 180, about = "Lift, drive, set down. Opens the better offers in yards.", steps = {
      {"say", "A forklift steers with the back wheels, so the back swings out. The load rides low, a hand above the ground. And nobody ever rides on the fork."},
      {"ask", "How high is the load while you drive?", "A hand above the ground", "As high as it goes", "At eye level", "High up it tips over in the first bend."},
      {"ask", "Somebody wants to ride on the fork, only as far as the gate.", "No", "Yes, slowly", "Yes, if they hold tight", "Nobody, not even slowly."},
      {"act", "Check the chains and the horn", "inspect", 14}, {"car", {"forklift"}, "The forklift is at the workshop. We do it on foot, with the hand truck. The rules are the same."},
      {"walk", 30, "The first pallet", "Take the pallet"}, {"act", "Set the fork, lift, tilt back", "box_up", 14}, {"walk", -45, "The ramp", "Set the pallet down"}, {"act", "Lower it slowly", "box_down", 14},
      {"ask", "You cannot see over the load. What now?", "Drive backwards", "Drive faster", "Lean out", "Backwards you see where you are going."},
      {"walk", 60, "The second pallet", "Take the pallet"}, {"act", "Set the fork, lift, tilt back", "box_up", 14}, {"walk", -25, "Between the two marks", "Set the pallet down"}, {"act", "Lower it slowly", "box_down", 14},
      {"walk", 70, "The high shelf", "Lift it onto the shelf"}, {"act", "Slowly up, and stop", "box_up", 20}, {"ask", "The load is up and the floor is wet. How do you turn?", "Not at all, first the load comes down", "Quickly", "With the horn", "Up there every bend counts double."},
      {"walk", -60, "The lorry at the ramp", "Load the lorry"}, {"act", "First pallet in, to the front", "box_up", 18}, {"ask", "The lorry moves a hand's breadth when you drive in.", "Out, and chocks under its wheels", "Faster, before it rolls off", "It will stop by itself", "People have fallen between ramp and lorry."}, {"act", "Chocks under the wheels", "inspect", 14}, {"act", "Second pallet beside it", "box_down", 18},
      {"walk", 25, "The charging point", "Park it"}, {"act", "Fork down, key out", "inspect", 10}, {"back", "Back to Nils Aker"}}},
    {id = "first-aid", name = "First aid", teacher = "Dr. Ima Sorel", price = 120, about = "Bleeding, breathing, burns. You will be glad of it one day.", steps = {
      {"say", "First look whether it is safe for you. Then talk to them. Then listen for breath. Then call for help. In that order, always."},
      {"ask", "Somebody lies on the road. What comes first?", "Look whether it is safe for me", "Run to them", "Take a photo", "A second person under a car helps nobody."},
      {"walk", 35, "Dummy number one: it does not move", "Kneel down"}, {"act", "Talk to it, then listen for breath", "inspect", 16},
      {"ask", "It breathes, but does not answer.", "On its side, and stay there", "On its back, and go", "Give it water", "On the side the airway stays open."}, {"act", "Turn it on its side", "squat", 14},
      {"walk", -40, "Dummy number two: no breath", "Kneel down"}, {"say", "Both hands in the middle of the chest. Hard and fast, about a hundred times a minute. You stop when somebody takes over."}, {"act", "Press, and count aloud", "inspect", 40},
      {"ask", "How long do you go on?", "Until somebody takes over", "One minute", "Until my arms hurt", "It hurts long before the ambulance comes."},
      {"walk", 45, "Dummy number three: a deep cut", "Kneel down"}, {"act", "Press a cloth on it", "squat", 20}, {"ask", "Blood comes through the cloth.", "A second cloth on top, and press on", "Take it off and look", "Wash it", "Whoever looks, opens it again."},
      {"act", "The bandage, tight, but not blue", "inspect", 20}, {"walk", -30, "Dummy number four: hot oil", "Look at the hand"}, {"ask", "A burned hand. What helps?", "Lukewarm water, for a long time", "Butter", "Ice", "Ice and butter make it worse."}, {"act", "Hold it under the tap", "wait", 25},
      {"say", "That was the quiet half. Now I play the patients, and you do not know what is wrong with me. Ask, look, then decide."},
      {"walk", 60, "Somebody sits against a wall", "Talk to them"}, {"act", "Ask, and look at the face", "inspect", 18}, {"ask", "Half of the face hangs down, the speech is slurred.", "Call at once, every minute counts", "Let them sleep it off", "Give them coffee", "A stroke. Write down the time it began, too."}, {"act", "Stay with them and keep talking", "squat", 25},
      {"walk", -55, "Somebody holds their throat", "Go to them"}, {"ask", "They cannot cough and cannot speak.", "Bend them forward and strike between the shoulder blades", "Give them water", "Wait whether it passes", "Water cannot get past it either."}, {"act", "Five strikes, look, five more", "stretch", 20},
      {"walk", 50, "Somebody fell off a ladder", "Kneel down"}, {"act", "Hold the head still", "inspect", 30}, {"ask", "They want to get up. Their legs tingle.", "They stay down, and I hold the head", "I help them up", "I turn them over", "It may be the back. Nobody moves until help is here."},
      {"walk", -50, "Somebody shakes all over", "Go to them"}, {"ask", "A fit. What do you do?", "Clear away what they could hit, and wait", "Hold them down", "Put something between the teeth", "Holding breaks bones, and teeth break too."}, {"act", "Clear the ground around them", "box_up", 15}, {"act", "Afterwards on the side", "squat", 18},
      {"walk", 40, "The telephone", "Make the call"}, {"ask", "The ambulance asks. What do you say first?", "Where it is", "My name and address", "What I think it is", "If the line breaks, they know where to go."}, {"act", "Where, what, how many, and wait for questions", "phone", 20}, {"back", "Back to Dr. Sorel"}}},
    {id = "guard", name = "Course for guards", teacher = "Sgt. (ret.) Moira Tate", price = 220, about = "Your rights, which are few, and your eyes, which are many. Bayline Security asks for it.", steps = {
      {"say", "You are not the police. You may ask people to leave. You may hold somebody you saw doing it, until the police come. You may not search them, and you may not hurt them."},
      {"ask", "You saw somebody steal. What may you do?", "Hold them until the police come", "Search their bag", "Lock them in the cellar", "Holding, yes. Searching is for the police."},
      {"ask", "Somebody stands in the yard and will not leave.", "Ask once more, then call the police", "Push them out", "Shout until they go", "Hands stay in your own pockets."},
      {"walk", 50, "The first door", "Try the door"}, {"act", "Look at the lock, the frame, the floor", "inspect", 14}, {"walk", 55, "The second door", "Try the door"}, {"act", "Stand still and listen", "guard", 18},
      {"ask", "This door had been closed an hour ago. Now it stands open.", "Call it in, then look", "Close it and go on", "Go in at once, in the dark", "First somebody has to know where you are."},
      {"walk", -70, "The gate", "Take over the gate"}, {"act", "Look at everybody who comes in", "guard", 30}, {"ask", "A man in a tie says he is the owner. He has no pass.", "No pass, no way in, and I ring the office", "He has a tie, so in with him", "I ask him for money", "The real owner will praise you for it."},
      {"walk", 60, "The desk", "Write the report"}, {"say", "A report says when, where, who and what. It does not say what you think of them."}, {"act", "Write the report", "notes", 25}, {"ask", "What does not belong in a report?", "What I think of them", "The time", "The place", "The judge thinks for himself."}, {"say", "Now a night shift, in small. I am everybody you meet, and I am not always nice."},
      {"walk", 65, "Somebody at the fence", "Speak to them"}, {"ask", "\"I only want my ball back.\" It is two in the morning.", "I fetch it, you wait there", "Climb over, quickly", "Go away or I shoot", "A friendly no with a way out ends most nights."}, {"act", "Look for the ball", "inspect", 20},
      {"walk", -60, "The car park", "Look at the cars"}, {"act", "Number plates, windows, engine still warm?", "notes", 25}, {"ask", "A van with its engine running, nobody in it, the back door open.", "Write down the plate, keep away, call it in", "Sit in it and wait", "Take the key and go on", "Somebody is about to come back, and not alone."},
      {"walk", 70, "The fire door", "Try the door"}, {"ask", "A chain hangs on the fire door. \"Because of thieves,\" they say.", "The chain comes off, now", "It stays, thieves are worse", "I tell them next week", "People have died behind such chains."}, {"act", "Take the chain off", "inspect", 20},
      {"walk", -45, "Somebody shouts", "Stand where they can see you"}, {"act", "Hands open, two steps away, listen", "wait", 25}, {"ask", "They come nearer and clench a fist.", "Back away, call for help, keep the way out free", "Clench mine", "Turn my back on them", "A guard who goes home whole has done it right."},
      {"walk", 55, "The end of the round", "Hand over"}, {"act", "Tell the next one what is open and what is odd", "clipboard", 25}, {"back", "Back to Sergeant Tate"}}},
    {id = "lorry", name = "Lorry course", teacher = "Big Ada Molnar", price = 260, about = "Length, weight, brakes. Coastline Freight asks for it.", steps = {
      {"say", "A lorry is long, heavy and slow to stop. In a bend the back wheels cut the corner. Behind you there is a place where you see nothing at all, and children stand exactly there."},
      {"ask", "You want to reverse and see nobody.", "Get out and look, or have somebody guide me", "Reverse, nobody is there", "Sound the horn and go", "What you do not see is the problem."},
      {"act", "Walk round it: tyres, lights, straps", "inspect", 22}, {"ask", "A strap is loose, and you are late.", "Tighten it now", "At the next stop", "It will hold", "At the first braking the load comes to visit you."}, {"act", "Pull the straps tight", "inspect", 14},
      {"car", {"mule", "benson"}, "The school's lorry is out. Take your own car, and drive it as if it were ten metres long."},
      {"drive", 500, 900, "First point: a wide bend", "Report on the radio"}, {"drive", 500, 900, "Second point: keep your distance", "Report on the radio"}, {"ask", "Loaded, on a wet road. Your distance?", "Three times as long as in a car", "As in a car", "Shorter, I sit higher", "Twenty tons do not stop for a wish."},
      {"ask", "A bridge: 3.80 metres. Your lorry: four.", "Stop, hazard lights, and back with somebody to guide me", "Let some air out of the tyres and try", "Fast, then it slips through", "The bridge always wins."}, {"drive", 500, 900, "Third point: stop without a jolt", "Report on the radio"}, {"act", "Look after the load", "inspect", 14}, {"drive", 500, 900, "Last point: the loading ramp", "Reverse up to it"}, {"act", "Chocks under the wheels", "inspect", 10}, {"back", "Back to Ada Molnar"}}},
    {id = "catering", name = "Kitchen and service", teacher = "Chef Benoit Achard", price = 120, about = "Clean hands, hot plates, and three orders in your head.", steps = {
      {"say", "Wash your hands before, after, and in between. Raw below, cooked above. Cold stays cold, hot stays hot. The rest is a smile."},
      {"ask", "Raw chicken and cream in one fridge. What goes where?", "The chicken at the bottom", "The chicken at the top", "Beside each other", "It drips. Nobody wants it in the cream."}, {"act", "Wash your hands, twenty seconds, really", "wipe", 20}, {"act", "Cut the onions", "counter", 18},
      {"walk", 20, "Table one", "Take the order"}, {"say", "Table one: \"The soup without cream, a fish, and two waters, one of them warm.\""}, {"act", "Remember it on the way", "wait", 12}, {"walk", -20, "The kitchen", "Call out the order"}, {"ask", "What was it, for table one?", "Soup without cream, a fish, two waters", "Soup with cream, a fish, one water", "Two soups, a fish, a water", "Without cream. He will tell you why, for ten minutes."},
      {"act", "Lay the plates", "counter", 16}, {"walk", 24, "Table two", "Take the order"}, {"say", "Table two: \"Three burgers, one without the burger, and the bill at once, we have a bus to catch.\""}, {"act", "Two plates on one arm", "box_up", 14}, {"walk", -24, "The kitchen", "Call out the order"}, {"ask", "And table two?", "Three burgers, one without meat, and the bill now", "Three burgers, the bill later", "Two burgers and a bus ticket", "They were gone in nine minutes, with the bus."},
      {"ask", "A guest says: no nuts, it is serious.", "I tell the kitchen and check the plate myself", "I take the nuts off", "I say there are none", "Traces are enough. It is really serious."}, {"act", "Wipe the counter", "wipe", 18},
      {"say", "Lunch is over. Now comes the evening, and the evening has no mercy."},
      {"walk", 30, "Table three", "Take the order"}, {"say", "Table three: \"Two steaks, one bloody, one like a shoe. The potatoes for her, the salad for him.\""}, {"act", "Fill the glasses on the way", "drink", 18}, {"walk", -30, "The kitchen", "Call out the order"}, {"ask", "Who gets the potatoes, and how are the steaks?", "She does. One bloody, one well done", "He does. Both bloody", "Nobody. Two salads", "The shoe was for him. He was very happy with it."}, {"act", "Turn the steaks", "counter", 25},
      {"walk", 28, "Table four", "Listen to the guest"}, {"ask", "\"This soup is cold!\" It is a cold soup.", "I explain it, and offer to warm it", "I laugh", "I take it away without a word", "It is his evening. The soup does not mind."}, {"act", "Warm the soup", "counter", 22},
      {"walk", -28, "The cold store", "Count what is there"}, {"act", "Count it, the oldest to the front", "clipboard", 25}, {"ask", "The fish smells, but the label says tomorrow.", "Into the bin", "Into the soup", "On today's menu, cheaper", "The nose is older than the label."},
      {"walk", 35, "The bar", "Help at the bar"}, {"act", "Three coffees, one without anything", "counter", 25}, {"ask", "Somebody has had enough and wants another one.", "Water, something to eat, and a cab", "One more, the last", "I throw him out", "He comes back on Thursday and says thank you."},
      {"walk", -35, "Table one, again", "Bring the bill"}, {"ask", "They have paid twenty too much and are at the door.", "I run after them", "It is a tip", "I give it to the chef", "They tell ten others. You could not buy that for twenty."}, {"act", "Chairs up, floor clean", "sweep", 30}, {"act", "Carry the bins out", "box_down", 16}, {"back", "Back to Chef Achard"}}},
  }
  local BY = {}
  for _, c in ipairs(LIST) do BY[c.id] = c end
  M.LIST, M.BY = LIST, BY
  function M.read(my, s)
    my.courses, my.tried = {}, {}
    for _, c in ipairs(type(s.courses) == "table" and s.courses or {}) do
      if type(c) == "table" and type(c.id) == "string" and type(c.name) == "string" and #my.courses < 40 then my.courses[#my.courses + 1] = {id = c.id:sub(1, 40), name = c.name:sub(1, 60), day = math.floor(tonumber(c.day) or 0)} end
    end
    for id, v in pairs(type(s.tried) == "table" and s.tried or {}) do if BY[id] and v then my.tried[id] = true end end
    my.gift = s.gift == true or nil                -- the free one is used up
    local fee = type(s.paid) == "table" and math.floor(tonumber(s.paid.sum) or 0) or 0
    if fee > 0 and not R.now() then                -- a course that was paid for and never ended: the part was switched off, or the game was left
      my.back = math.min(20000, my.back + math.min(5000, fee))
      log("the fee of a course that never ended is owed back: $%d", fee)
    end
  end
  local function followed() local s = vh.has("save_state") and vh.save_state() return type(s) == "table" and s.on ~= false end      -- the stores follow the saves
  function M.has(id) for _, c in ipairs(E.my() and E.my().courses or {}) do if c.id == id then return c end end end
  function M.tell() local my = E.my() if my then vh.emit("courses", {who = E.person(), list = my.courses}) end end
  local function add(id, name)
    local my = E.my()
    if not my or M.has(id) or #my.courses >= 40 then return false end
    my.courses[#my.courses + 1] = {id = id:sub(1, 40), name = name:sub(1, 60), day = S.day()}
    E.save()
    M.tell()
    return true
  end
  vh.on("course_ask", M.tell)
  vh.on("course_done", function(_, v)
    if type(v) ~= "table" or v.from == E.ID or type(v.id) ~= "string" or v.id == "" or v.id == "drive" then return end
    if add(v.id, type(v.name) == "string" and v.name ~= "" and v.name or v.id) then log("a course from elsewhere: %s", v.id) end
  end)
  function M.price(c)                             -- what it costs now
    local my = E.my()
    if E.free() and not my.gift then return 0 end
    return S.cost(my.tried[c.id] and c.price // 2 or c.price)
  end
  function M.why(c)
    if M.has(c.id) then return "You have the certificate" end
    if E.elsewhere() then return "First finish the job you are doing" end
    if R.now() or E.busy() then return "One thing after the other" end
    if not S.free() then return E.notNow(true) end
    if S.hour() < 7 or S.hour() >= 20 then return "Courses are from seven to eight in the evening" end
    if (vh.cash() or 0) < M.price(c) then return "Not enough money in your wallet" end
  end

  -- ---------------------------------------------------------------- playing one
  local function play(c, x, cost)
    local base, r = x.at, x.r
    local q = R.go(base, c.name, {radius = 8, foot = true, meet = {at = R.beside(base, r, 3, 1), heading = r, pose = "clipboard", name = c.teacher}})
    r = base.r or r                               -- it may have moved beside its road on the way
    R.key(base, "Begin the course", 5)
    if cost > 0 and not vh.cash_take(cost) then x.broke = true return end      -- the fee is taken when it really begins
    if cost > 0 then
      vh.emit("expense", {from = E.ID, what = c.name, sum = cost, kind = "fun"})
      E.my().paid = {id = c.id, sum = cost}        -- written down until the course has ended, whichever way
      E.save()
    end
    x.begun = true
    x.right, x.asked, x.damage = 0, 0, 0
    local at = base
    for i, s in ipairs(c.steps) do
      local kind = s[1]
      x.step = i
      local ped = q and S.alive(q.ped) and at == base and q.ped or nil
      if kind == "say" then R.ask{name = c.teacher, text = s[2], ped = ped, seconds = 60, options = {"Understood"}}
      elseif kind == "ask" then
        local list = {{id = "right", text = s[3]}, {id = "b", text = s[4]}, {id = "c", text = s[5]}}
        for k = 3, 2, -1 do local o = math.random(k) list[k], list[o] = list[o], list[k] end
        x.asked = x.asked + 1
        if R.ask{name = c.teacher, text = s[2], ped = ped, seconds = 90, options = list} == "right" then x.right = x.right + 1 R.tell(c.teacher, "Right. " .. s[6], ped)
        else R.tell(c.teacher, "Not quite: " .. s[3]:gsub("%.$", "") .. ". " .. s[6], ped) end
      elseif kind == "act" then R.act(s[2], s[3], s[4])
      elseif kind == "walk" then
        at = R.beside(base, r, s[2], 1)
        R.go(at, s[3], {radius = 5})
        R.key(at, s[4], 5)
      elseif kind == "car" then
        local road, h = vh.road_near({x = base.x, y = base.y, z = base.z})
        local car, why
        if road then car, why = R.car(s[2], road, math.rad(h or 0)) end
        log("%s: %s", c.id, car and "the vehicle stands there" or "no vehicle: " .. tostring(why or "no road"))
        if not car then R.tell(c.teacher, s[3], ped) end
      elseif kind == "drive" then
        R.fresh()
        at = R.spot(s[2], s[3], 5)
        R.go(at, s[4], {radius = 9, foot = true})
        x.damage = math.max(x.damage, x.hurt)
        R.key(at, s[5], 5)
      elseif kind == "back" then
        at = base
        R.go(at, s[2], {radius = 6, foot = true})
        R.key(at, "Hear how you did", 5)
      end
    end
  end
  function M.start(id)
    local c = BY[id]
    if not c or not E.my() then return end
    local why = M.why(c)
    if why then return say(why) end
    local at = E.centre(2500)
    local r = at.r
    local cost = M.price(c)
    log("course %s begins at %s, $%d", id, at.name, cost)
    say(string.format("%s: %s waits for you at %s. %s", c.name, c.teacher, at.name, cost > 0 and money(cost) .. ", paid when it begins" or "Free for you"))
    R.start({title = c.name, at = {x = at.x, y = at.y, z = at.z, r = r, open = at.open}, r = r}, function(x) play(c, x, cost) end, function(x, over)
      local my = E.my()
      if over or not my then
        log("course %s ends: %s", id, tostring(over))
        if not my or over == "switched off" then return end      -- switched off: the fee stays written down, and comes back when the part starts again
        local paid = x.begun and cost > 0
        my.paid = nil
        if over == "the other character" then      -- theirs, when they are played again
          if paid then my.back = my.back + cost end
        elseif over == "loaded" then               -- a load brings the wallet of the save. Where the stores follow the saves, this save has the fee paid
          if paid and followed() then my.back = my.back + cost end
        elseif x.begun then
          if paid and not E.back(cost, "a course that was cut short") then my.back = my.back + cost end      -- no room anywhere: later
          say("the course was cut short. The fee is yours again, come back whenever you like")
        end
        if x.begun then E.save() end
        return
      end
      if my.paid then my.paid = nil E.save() end
      if x.broke then return say("not enough money in your wallet") end
      if cost == 0 then my.gift = true end
      local passed = x.right / math.max(1, x.asked) >= 0.6 and x.damage < 0.2
      log("course %s: %d of %d right, damage %.2f, %s", id, x.right, x.asked, x.damage, passed and "passed" or "not passed")
      if not passed then
        my.tried[id] = true
        E.save()
        return vh.note{kind = "info", title = c.name, text = x.damage >= 0.2 and "Not passed: too many dents. The next try costs half." or string.format("Not passed: %d of %d right. The next try costs half.", x.right, x.asked), seconds = 10}
      end
      my.tried[id] = nil
      add(id, c.name)
      vh.emit("course_done", {from = E.ID, id = id, name = c.name, day = S.day(), points = 0})
      vh.note{kind = "info", title = c.name, text = string.format("Passed, %d of %d right. The certificate is in your Documents.", x.right, x.asked), seconds = 10}
      if E.learned then E.learned() end
    end)
  end
  function M.papers(list)
    local my = E.my()
    if #my.courses == 0 then return end
    local items = {}
    for _, c in ipairs(my.courses) do items[#items + 1] = {text = c.name, right = S.day() - c.day <= 0 and "today" or S.day() - c.day .. " days ago"} end
    list[#list + 1] = {id = "certificates", name = "Certificates", group = "Work", sub = #my.courses == 1 and "one course" or #my.courses .. " courses", tone = "good", items = items}
  end
  return M
end
