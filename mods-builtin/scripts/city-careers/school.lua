-- City careers, third file: the evening school and helping for nothing.
--   school   four subjects with three lessons each, one lesson an evening, from six to ten, in the classroom if Shops and counters has it. The teacher explains, you answer two questions and
--            do something. Both wrong: the lesson comes once more. All three done: "course_done" {id = "school-1" ... "school-4", name}, and
--            three percent more pay in every career, for good
--   helping  no money. City rhythm does it when it is on (its contact is asked for); without it there is a small version here, with the same
--            events: "deed" volunteer, "volunteered", and after three times a "vouch" before a judge
return function(vh, S, R, E)
  local M = {}
  local log = E.log
  local G = load(vh.read_file("house.lua"), "=house")()(vh, E.ID)      -- the classroom of Shops and counters; without it the lesson is at the door
  local SUBJECTS = {
    {id = "school-1", name = "Book-keeping", teacher = "Ms Ferrante", lessons = {
      {"What is left", "Money that comes in is not what you earned. First take off what it cost you: goods, petrol, rent. What is left is your profit, and only that is yours.",
        {"You sold for $500, the goods cost $200 and the petrol $50. Your profit?", "$250", "$500", "$300", "Everything it cost comes off, the petrol, too."}, {"What belongs to you?", "What is left after the costs", "Everything in the till", "Half of the till", "The till also holds the rent."}},
      {"Two sides", "Every booking has two sides. If you pay a bill in cash, the bill goes and the cash goes. Write it down on the same day, with the reason. Later you will not remember.",
        {"You pay a bill in cash. What changes?", "The bill and the cash", "Only the bill", "Nothing", "Each booking has two sides."}, {"When do you write it down?", "On the same day", "At the end of the year", "When somebody asks", "Nobody remembers a petrol bill from March."}},
      {"Put something by", "Tax is due later, on money you have today. Put a fifth aside at once, in another account. And compare a loan by what you pay back in the end, not by the rate per week.",
        {"When do you put money aside for the tax?", "As soon as it comes in", "When the letter comes", "Never", "When the letter comes, it is spent."}, {"Which loan is cheaper?", "The one where you pay back less in all", "The one with the smaller weekly rate", "The one with the friendlier letter", "A small rate can run for a very long time."}}}},
    {id = "school-2", name = "Law for every day", teacher = "Mr Castellan", lessons = {
      {"What you sign", "Read before you sign, all of it. What somebody only says is hard to prove. Ask for it in writing, and keep a copy. A day to think it over is never too much to ask.",
        {"The seller says the car is as good as new. What helps you later?", "The same sentence in the contract", "Your good memory", "His honest face", "What was only said is hard to prove."}, {"They want your signature at once. What do you ask for?", "A day to think it over", "A better pen", "Nothing", "Whoever will not wait has a reason."}},
      {"At work", "A contract says what you do, for how much, and how it ends. A warning comes before a dismissal, unless it was something bad. If you are ill, say so before the shift begins.",
        {"You are ill. When do you call?", "Before the shift begins", "After the shift", "When you are well again", "They need somebody else for the day."}, {"What usually comes before a dismissal?", "A warning", "A party", "A pay rise", "You get a chance to do it better."}},
      {"When there is trouble", "You may stay silent, and you may ask for a lawyer. Never sign what is not true. In court it counts what you can show: a paper, a photo, somebody who was there.",
        {"The statement is wrong in one place. Do you sign?", "Not before it is corrected", "Yes, it is only one place", "Yes, but with a cross", "Your name stands under every line."}, {"What counts in court?", "What you can show", "Who is louder", "Who was there first", "Papers, photos, people who saw it."}}}},
    {id = "school-3", name = "Engines and machines", teacher = "Ms Oyelaran", lessons = {
      {"Heat", "An engine that gets too hot wants to be switched off, not opened. The water in it is under pressure. Wait until you can lay a hand on the bonnet. Then look for the leak.",
        {"Steam comes out of the bonnet. What first?", "Stop and switch off", "Open the radiator", "Drive faster, for the wind", "Hot water under pressure burns at once."}, {"When may you open the radiator?", "When it has cooled down", "At once", "While it runs", "Lay a hand on the bonnet first."}},
      {"Stopping", "Twice the speed needs four times the way to stop. A soft pedal means air or a leak: do not drive on. And tyres are all that touches the road, so look at them first.",
        {"From 30 to 60. How much longer is the way to stop?", "Four times", "Twice", "The same", "It grows with the square of the speed."}, {"The brake pedal is soft. What do you do?", "Do not drive on", "Press harder", "Turn the radio up", "Air or a leak: the next time it may not hold."}},
      {"Lifting", "Lift with your legs and keep the load close. Never stand under something that hangs. Before you reach into a machine, it is off, and the key is in your pocket.",
        {"The machine is jammed. Before you reach in?", "Off, and the key in your pocket", "Gloves on", "Quickly, before it starts again", "Somebody else could switch it on."}, {"Where do you never stand?", "Under a load that hangs", "Beside the door", "Behind the line", "Chains break without a word."}}}},
    {id = "school-4", name = "Talking to people", teacher = "Mr Whitlock", lessons = {
      {"Listening", "Whoever is angry wants to be heard first. Let them finish. Say in your own words what you understood. Then say what you can do, not what you cannot.",
        {"A customer shouts. What first?", "Let them finish", "Shout back", "Explain the rules", "Nobody hears rules while they shout."}, {"And then?", "Say what you can do", "Say what you cannot do", "Say nothing", "A small thing you can do beats a big no."}},
      {"Asking for more", "Whoever asks for more pay brings reasons, not needs. Show what you did. Name a number and then be quiet. The first one to speak again pays.",
        {"What do you bring when you ask for more pay?", "What you have done", "Your bills", "A loud voice", "Everybody has bills."}, {"You have named your number. Now?", "Be quiet", "Name a smaller one", "Say sorry", "The silence works for you."}},
      {"Saying no", "A good no is short, friendly and has a reason. Then offer another way, if there is one. Whoever explains for ten minutes sounds as if they were not sure.",
        {"How long is a good no?", "Short, with one reason", "As long as possible", "One shrug", "Ten minutes sound like a maybe."}, {"What helps after a no?", "Another way", "The same no, louder", "A joke about them", "People remember what they were offered."}}}},
  }
  M.SUBJECTS = SUBJECTS
  local HOURS = {18, 22}

  local function got(s) return math.min(3, math.max(0, math.floor(tonumber(E.my().school[s.id]) or 0))) end
  M.got = got
  function M.finished() local c = 0 for _, s in ipairs(SUBJECTS) do if got(s) >= 3 then c = c + 1 end end return c end
  function M.why(s)                               -- what speaks against a lesson now
    if got(s) >= 3 then return "You have finished it" end
    if R.now() then return "One thing after the other" end
    if E.my().lesson == S.day() then return "One lesson an evening is enough" end
    if S.hour() < HOURS[1] or S.hour() >= HOURS[2] then return "Lessons are from six to ten in the evening" end
    local wait = E.busy()
    if wait then return wait end
  end
  local function shuffled(q)                      -- the right one is not always the first
    local list = {{id = "right", text = q[2]}, {id = "b", text = q[3]}, {id = "c", text = q[4]}}
    for i = 3, 2, -1 do local k = math.random(i) list[i], list[k] = list[k], list[i] end
    return list
  end
  function M.lesson(i)
    local s = SUBJECTS[i]
    if not s then return false end
    local why = M.why(s)
    if why then E.say(why) return false end
    local number = got(s) + 1
    local l = s.lessons[number]
    R.start({title = s.name}, function(c)
      local at = E.place("school", 3000)
      E.say(string.format("%s, lesson %d of 3: %s. At %s", s.name, number, l[1], at.name))
      local q = R.go(at, at.name, {radius = 8, foot = true, meet = {at = R.beside(at, at.r, 3, 1), heading = at.r, pose = "clipboard", name = s.teacher}})
      R.key(at, "Go to the lesson", 5)
      E.day("lesson")
      local inside, no = G.enter("class", {spot = "row", text = s.name})
      if R.now() ~= c then if inside then G.leave() end return end      -- it was called off behind the dark picture: nobody stays in the classroom
      log("the lesson is %s", inside and "in the classroom" or "at the door: " .. tostring(no))
      if inside then q = nil end
      R.ask{name = s.teacher, text = l[2], ped = q and q.ped, seconds = 60, options = {"Understood"}}
      R.act("Take notes", "notes", 20)
      local right = 0
      for k = 3, 4 do
        local ask = l[k]
        local a = R.ask{name = s.teacher, text = ask[1], ped = q and q.ped, options = shuffled(ask)}
        if a == "right" then right = right + 1 R.tell(s.teacher, "Right.", q and q.ped) else R.tell(s.teacher, ask[2] .. ". " .. ask[5], q and q.ped) end
        if k == 3 then R.act("Work it out on paper", "notes", 15) end
      end
      c.right = right
    end, function(c, why2)
      if G.here() then vh.after(why2 and 0 or 2500, function() G.leave() end) end
      if why2 then log("lesson %s ends: %s", s.id, why2) if why2 ~= "switched off" then E.say("The lesson is over for you. It costs nothing, come another evening") end return end
      local my = E.my()
      my.lesson = S.day()
      if c.right == 0 then
        E.save()
        log("lesson %s %d: nothing right", s.id, number)
        return vh.note{kind = "info", title = s.name, text = "None right today. " .. s.teacher .. " does this lesson once more with you."}
      end
      my.school[s.id] = number
      E.save()
      log("lesson %s %d done, %d right", s.id, number, c.right)
      if number < 3 then return vh.note{kind = "info", title = s.name, text = string.format("Lesson %d of 3 done, %d of 2 right.", number, c.right)} end
      vh.emit("course_done", {from = E.ID, id = s.id, name = "Evening school: " .. s.name, day = S.day(), points = 0})
      vh.note{kind = "info", title = s.name, text = "Finished. Every career pays you three percent more from now on.", seconds = 12}
    end)
    return true
  end

  -- ---------------------------------------------------------------- helping
  local KIND = {
    {id = "bank", name = "Food bank", who = "Sister Amparo", steps = {{"Carry boxes", "box_up", 12}, {"Fill the shelves", "shelf", 14}, {"Hand out bags", "counter", 16}}, thanks = "Forty families eat tonight. Come back whenever you like."},
    {id = "beach", name = "Cleaning up", who = "Coach Verity", steps = {{"Sweep up", "sweep", 14}, {"Pick up glass", "squat", 12}, {"Carry the bags away", "box_down", 10}}, thanks = "You can see the grass again. The kids will play here tomorrow."},
  }
  M.KIND = KIND
  local rhythm, rhythmAt = nil, -1e9              -- City rhythm's own contact for it
  vh.on("contacts", function(_, v)
    if type(v) ~= "table" or v.from ~= "city-rhythm" or type(v.list) ~= "table" then return end
    for _, p in ipairs(v.list) do if type(p) == "table" and p.id == "volunteer" then rhythm, rhythmAt = p, vh.ticks() end end
  end)
  function M.help(i)
    local k = KIND[i]
    if not k then return end
    if R.now() then return E.say("One thing after the other") end
    vh.emit("contacts_ask", {})
    vh.after(500, function()
      if rhythm and vh.ticks() - rhythmAt < 5000 then
        log("helping: City rhythm does it, %s", k.id)
        return vh.emit("contact_call", {from = "city-rhythm", id = "volunteer", act = k.id})
      end
      local wait = E.busy()
      if wait then return E.no(wait) end
      local my = E.my()
      if my.helpedOn == S.day() then return E.say("Once a day is enough") end
      local place
      R.start({title = k.name}, function()
        place = E.place("centre", 3000)
        E.say(k.name .. ": they wait for you at " .. place.name .. ". There is no money for it")
        local q = R.go(place, place.name, {radius = 8, foot = true, meet = {at = R.beside(place, place.r, 3, 1), heading = place.r, pose = "wait", name = k.who}})
        R.key(place, "Lend a hand", 5)
        for n, s in ipairs(k.steps) do
          R.act(s[1], s[2], s[3])
          if n < #k.steps then R.key(R.beside(place, place.r, n % 2 == 1 and 7 or 0, 1), k.steps[n + 1][1]) end
        end
        R.tell(k.who, k.thanks, q and q.ped)
      end, function(_, why)
        if why then if why ~= "switched off" then E.say("They understand. Another time") end return end
        my = E.my()
        my.helped, my.helpedOn = my.helped + 1, S.day()
        E.save()
        S.deed("volunteer", {points = 4, seen = "witness"})
        vh.emit("volunteered", {kind = k.id, place = place.name, total = my.helped, day = S.day()})
        log("helped: %s, %d times", k.id, my.helped)
        vh.note{kind = "info", title = k.name, text = my.helped < 3 and "Thank you. After three times they speak up for you, also before a judge." or "Thank you. They speak up for you when somebody asks, also before a judge.", seconds = 10}
      end)
    end)
  end
  vh.on("vouch_ask", function(_, v)
    local my = E.my()
    if type(v) ~= "table" or not v.id or not my or my.helped < 3 or not my.helpedOn or S.day() - my.helpedOn > 14 then return end
    vh.emit("vouch", {from = E.ID, id = v.id, list = {{name = KIND[1].who, from = E.ID, trust = math.min(90, 50 + 5 * my.helped)}}})
  end)
  return M
end
