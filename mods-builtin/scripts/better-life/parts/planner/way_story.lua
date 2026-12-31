-- The long way, what is told: the people, the eight chapters, their ways, their questions and what comes of each answer, the last evening
-- and the years after it. way.lua plays it. Everybody here is made up for this mod and has nothing to do with the story of the game.
--   chapter   {title, goal, who, open = text or fn(my, G), ways, ask, told = what the other one of the two hears of it}
--   way       {text, parts = ids of Better Life, mods = built-in mods, have = fn(G), need, fresh = counted from the start of the chapter}
--   ask       {who = name or fn, at = kinds of places, subject, text = text or fn, more = {question, answer}, options}
--   option    {id, text, cost, say = what they answer (text or fn), sum = the line at the end, warm = you helped somebody}
-- Every text is a whole piece the menu can look up: sentences are put one after the other, never cut in two.
return function()
  local M = {}
  M.PEOPLE = {
    consuelo = {name = "Consuelo Quintero", sub = "Night desk at the motel", pose = "notes", look = {"a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}},
    renee = {name = "Renée Baptiste", sub = "Keeps books for people who have none", pose = "tablet", look = {"s_f_x_aa_officeworkermid_00"}},
    toby = {name = "Toby Finch", sub = "Room nine, two weeks behind", pose = "wait", look = {"a_m_y_aa_genpop_casual_mixed_mid_00"}},
    dale = {name = "Dale Huckaby", sub = "Repairs boats, slowly", pose = "arms", look = {"a_m_o_aa_genpopretireecasual_mixed_mixed_mid_00"}},
    vane = {name = "Curtis Vane", sub = "Lends money, and likes your door", pose = "phone", look = {"s_m_x_aa_officeworkermid_00"}},
  }
  local function pick(my, k) return my.picks[k] and my.picks[k].id end
  M.pick = pick
  local function is(my, k, ...) local p = pick(my, k) for _, id in ipairs({...}) do if p == id then return true end end return false end
  local JOBS = {parts = {"work", "business", "passport", "storm"}, mods = {"taxi", "courier", "city-jobs", "city-careers", "harbour", "air-service", "photo-mode", "bounty", "police-duty", "train-driver"}, say = "Work, Taxi, Courier or City jobs"}
  local GOOD = {parts = {"street-life", "conversations", "city-services", "neighbours", "friends"}, say = "Street life or Conversations"}
  local function way(id, text, need, have, from, o)
    local w = {id = id, text = text, need = need, have = have, parts = from.parts or {}, mods = from.mods or {}, say = from.say}
    for k, v in pairs(o or {}) do w[k] = v end
    return w
  end

  -- What came of the money in chapter two, and what it became: the bill of chapter five
  function M.trouble(my)
    if my.debt then return "loan" end
    if is(my, "toby", "keys") then return "till" end
    return "street"
  end
  M.BILL = {loan = 9000, till = 1200, street = 2000}
  local function toby(my) return is(my, "toby", "keys", "watch", "come") and not is(my, "bill", "go") end      -- he is with you
  M.toby = toby
  local function jacket(my) return is(my, "toby", "no", "jacket") end                                              -- he works for Vane
  function M.warm(my) local n = 0 for _, p in pairs(my.picks) do if p.warm then n = n + 1 end end return n end

  M.CHAPTERS = {
    {title = "A door that locks", who = "consuelo", told = "Found the two of you a place to sleep",
      goal = "Get away from the motel: a home of your own, or some nights and some work.",
      open = "This is Consuelo Quintero, night desk at the motel. Your name is in my book, under \"only for a week\". Everybody writes that. A few of them get out. I would like to know about you. Find a door that locks, and sleep behind it.",
      ways = {
        way("home", "Own a home, however small", 1, function(G) return G.homes end, {parts = {"home"}, say = "Home and sleep"}),
        way("nights", "Sleep well on three nights", 3, function(G) return G.nights end, {parts = {"home", "outdoors", "hospital"}, say = "Home and sleep or Outdoors"}),
        way("jobs", "Finish four jobs", 4, function(G) return G.jobs end, JOBS, {work = true}),
      },
      ask = {key = "rent", who = "consuelo", at = {"hotel"}, subject = "The boy in room nine",
        text = "There is a boy in room nine, Toby Finch. He is two weeks behind, and he says sorry so often that I could charge for it. Tomorrow I have to put him out. You were in that book once, too.",
        more = {"What did he do?", "Nothing. That is the trouble with him. He waited for somebody to tell him where to start."},
        options = {
          {id = "pay", text = "Pay his two weeks", cost = 300, warm = true, say = "Paid. I told him it was a mistake of the tax office. He does not believe me. He asked who you are.", sum = "You paid two weeks for a boy you did not know."},
          {id = "word", text = "Give your word for him", warm = true, say = "Your word. I have a drawer full of those. All right, he stays. If he runs, I come to you.", sum = "You gave your word for a boy you did not know."},
          {id = "leave", text = "That is not my business", say = "No, it is mine. He packed in ten minutes. That is how much he owned.", sum = "You let them put a boy out of room nine."},
        }}},
    {title = "Steady money", who = "renee", told = "Brought steady money home, for the two of you",
      goal = "Show that money comes back every week, not once.",
      open = function(my)
        return "My name is Renée Baptiste. I keep books for people who have none yet. Mrs Quintero gave me your name. One good week is luck. I want to see work that comes back. Then we talk.",
          is(my, "rent", "word") and "She also says that the boy in room nine has paid half. Your word is worth half, for now." or is(my, "rent", "pay") and "She also says that room nine is swept every morning. Nobody asked for that." or nil
      end,
      ways = {
        way("jobs", "Finish eight jobs", 8, function(G) return G.jobs end, JOBS, {work = true}),
        way("steady", "Have a steady job", 1, function(G) return G.steady end, {parts = {"work"}, say = "Work"}),
        way("earned", "Earn $3,000 on this way", 3000, function(G) return G.earned end, {parts = {"work", "business", "market", "car-trade"}, mods = JOBS.mods, say = JOBS.say}, {unit = "$"}),
      },
      ask = {key = "loan", who = "vane", at = {"bar", "food"}, subject = "Five thousand dollars",
        text = "Curtis Vane. I own a little of the street you work in. People like you are never short of ideas, my friend, only of money. Take five thousand. You give me back six. There is no hurry. There never is, at first.",
        more = {"And if I am late?", "Then the number grows a little. Numbers are like children. You look away, and they are tall."},
        options = {
          {id = "take", text = "Take $5,000 and owe him $6,000", loan = 5000, say = "Good. It is in your pocket already. I never write about money, my friend. I drop by.", sum = "You took the money of Curtis Vane."},
          {id = "no", text = "No, thank you", say = "A no is an answer, too. I shall remember how nicely you said it.", sum = "You said no to Curtis Vane."},
        }}},
    {title = "Your own name on it", who = "renee", told = "Put your names on something of your own",
      goal = "Something that is yours: a shop, a firm, or a trade in which they know you.",
      open = "A wage is somebody else's name on your day. Put your own on something. A stall, a cab, anything with a till. I have opened a ledger for you. The first page is always the ugliest. Keep it.",
      ways = {
        way("shop", "Own a shop or a stall", 1, function(G) return G.shops end, {parts = {"business"}, say = "Small businesses"}),
        way("taxi", "Open a taxi firm", 1, function(G) return G.taxi end, {mods = {"taxi"}, say = "Taxi"}),
        way("rank", "Reach rank 3 in one trade", 3, function(G) return G.rank end, {parts = {"work"}, say = "Work"}),
        way("sales", "Sell three things on this way", 3, function(G) return G.sales end, {parts = {"market", "car-trade", "business", "outdoors"}, say = "Market or Car trade"}),
      },
      ask = {key = "toby", who = "toby", at = {"food", "snack"}, subject = "Sorry, it is Toby",
        text = function(my)
          if is(my, "rent", "leave") then return "You don't know me. Room nine, the one who had to go. I work for Mr Vane now. I collect. He gave me this jacket. It isn't my size. I only wanted to see who it was that didn't want to know." end
          return "I'm Toby. Sorry. Room nine. You helped me, and I never said thank you, so I'm saying it now. Sorry. I could work for you. I can do tills. I've never done a till. But I could learn a till."
        end,
        more = {"What can you do?", "I get up early. I know that's not a thing. But I'm always there first, and then I'm not in the way."},
        options = function(my)
          if is(my, "rent", "leave") then return {
            {id = "come", text = "Leave him, and work for me", warm = true, say = "Can I keep the jacket until Friday? It's the only one I have. Then I'm yours. Sorry. I mean, thank you.", sum = "You got Toby out of a jacket that was not his size."},
            {id = "jacket", text = "It is a nice jacket", say = "Thanks. I mean. Thanks.", sum = "You liked Toby's jacket, and left him in it."},
          } end
          return {
            {id = "keys", text = "Give him the keys and the till", warm = true, say = "The keys? Just like that? I won't lose them. I know everybody says that. Sorry.", sum = "You gave Toby the keys."},
            {id = "watch", text = "Hire him, and Renée counts the till", warm = true, say = "Renée says good morning to every coin. I think she likes me. She said \"adequate\".", sum = "You hired Toby, and had the till counted."},
            {id = "no", text = "Not now, Toby", say = "No, that's fine. That's fine. Mr Vane always has something, he says.", sum = "You had no place for Toby."},
          }
        end}},
    {title = "A better address", who = "consuelo", told = "Found the two of you a better address",
      goal = "Be somebody the post finds: a real address, or people who know where you are.",
      open = "Room six is let to somebody with a guitar. I tell you so that you do not come back. Whoever has a ledger needs an address, too. Or enough people who know where to find you. That is the same thing, only cheaper.",
      ways = {
        way("house", "Own a flat, a house or a villa", 1, function(G) return G.house end, {parts = {"home"}, say = "Home and sleep"}),
        way("areas", "Be known in two parts of town", 2, function(G) return G.areas end, {parts = {"street-life"}, say = "Street life"}),
        way("people", "Know three people by name", 3, function(G) return G.known end, {parts = {"conversations"}, say = "Conversations"}),
      },
      ask = {key = "yard", who = "dale", at = {"boat", "gas"}, subject = "A yard and an old diesel",
        text = "Dale Huckaby. I repair boats. My yard is like an old diesel: loud, slow, and it has always started. Now the man who holds the paper wants it by Friday. Vane is his name. With four thousand I keep the gate open.",
        more = {"Why did you sign it?", "The crane broke. You sign a lot of things with a boat hanging in the air."},
        options = {
          {id = "lend", text = "Lend him $4,000", cost = 4000, fixed = true, warm = true, say = "I'll pay it back the way I do everything. Slow, and it holds.", sum = "You lent Dale the money for his yard."},
          {id = "speak", text = "Speak for him at the harbour", warm = true, weak = function(G) return G.stained or G.good < 3 end,
            say = "They called me sir. Forty years, and now they call me sir. The yard stays open. What did you tell them?",
            weakSay = "They heard you out, but they did not know your name. I keep the small shed, not the slip. A small engine is still an engine.", sum = "You spoke for Dale."},
          {id = "let", text = "I cannot help you there", say = "That's all right. You said it straight. I'll be out by Friday. Now I need a place for the radio.", sum = "Dale lost his yard, and you told him straight."},
        }}},
    {title = "The bill", who = function(my) return M.trouble(my) == "till" and "toby" or "vane" end, told = "Had trouble with a man named Vane, and stood up to him",
      goal = "Something has gone wrong. Put it right, or stand it out.",
      open = function(my)
        local t = M.trouble(my)
        if t == "loan" then return "My friend, your six thousand have become nine. It was a bad season for numbers. There is no hurry. I only stand in front of your door because I like the door." end
        if t == "till" then return "It's Toby. There are twelve hundred missing from the till. Nobody broke in. It was me. I owed it to Mr Vane from before, and he asked so nicely. I'm at work. I didn't run. I thought you should have that from me." end
        return is(my, "loan", "take") and "Curtis Vane here. You paid me back so quickly that I hardly noticed you, my friend. That was not polite. And a street costs money. Two thousand, once. Everybody pays it."
            or "Curtis Vane here. You are doing well, my friend, and a street costs money. Two thousand, once. Everybody pays it. You said no so nicely the first time that I am sure you know how to say yes, too.",
          jacket(my) and "I am sending Toby to collect it. You know Toby. He says sorry before he knocks." or is(my, "yard", "lend", "speak") and "And I had such plans for that yard." or nil
      end,
      ways = {
        way("pay", "Pay what is missing", 1, function(G) return G.settled end, {always = true}, {pay = true, always = true}),
        way("jobs", "Finish six jobs from now on", 6, function(G) return G.jobs end, JOBS, {fresh = "jobs", work = true}),
        way("earned", "Earn $4,000 from now on", 4000, function(G) return G.earned end, {parts = {"work", "business", "market", "car-trade"}, mods = JOBS.mods, say = JOBS.say}, {fresh = "earned", unit = "$"}),
        way("good", "Do five good turns, so that the street stands by you", 5, function(G) return G.good end, GOOD, {fresh = "good"}),
      },
      ask = {key = "bill", who = function(my) return my.trouble == "till" and "toby" or "vane" end, at = {"bar", "food"}, subject = "How this ends",
        text = function(my)
          if my.trouble == "till" then return my.settled and "The till is right again. That was you, and I know it. I'm not saying sorry this time. I mean, I am. What happens to me now?"
            or "I have put aside what I could. It isn't all of it. I'm not saying sorry this time. I mean, I am. What happens to me now?" end
          return my.settled and "Paid to the dollar. I was getting used to you, my friend. So we are even. Unless there is something else on your mind?"
            or "You found me. Good. Nobody finds me by accident. You are still on your feet, so I shall make it easy. How do we end this, my friend?"
        end,
        more = function(my)
          if my.trouble == "till" then return {"Why did you tell me?", "Because you gave me the keys. Nobody hides anything from somebody who gave them the keys. I tried. I was sick."} end
          return {"Why do you do this?", "Somebody lent me five thousand once. I have been asking myself the same thing ever since."}
        end,
        options = function(my)
          if my.trouble == "till" then return {
            {id = "stay", text = "Stay, and pay it off", warm = true, say = "Ten dollars a week. I've worked it out. It takes a while. I'll still be here.", sum = "Toby took money from the till, and you kept him."},
            {id = "go", text = "Give me the keys, Toby", say = "Here. I had them polished. I don't know why I'm telling you that.", sum = "Toby took money from the till, and you took back the keys."},
          } end
          if my.settled then return {
            {id = "even", text = "No. We are even", say = "Even. An ugly word. Look after your door, my friend.", sum = "You paid Curtis Vane, and shook his hand."},
            {id = "report", text = "Yes. The police get Renée's copies", say = "Copies. That woman. You could have been rich with me, you know. You will only be right.", sum = "You paid Curtis Vane, and then you told the police about him."},
          } end
          return {
            {id = "pay", text = "Pay him, and never again", debt = true, say = "To the dollar. You disappoint me. I was getting used to you.", sum = "You paid Curtis Vane, and shook his hand."},
            {id = "report", text = "The police get Renée's copies", say = "Copies. That woman. You could have been rich with me, you know. You will only be right.", sum = "You told the police about Curtis Vane."},
            {id = "favour", text = "One favour instead of the money", say = "A letter, through a door, tonight. No questions. There, that was easy. We are even, my friend.", sum = "You carried a letter for Curtis Vane, and did not ask."},
          }
        end}},
    {title = "Two at the table", who = "consuelo", told = "Sat down at a table with somebody, for once",
      goal = "Stop for a moment. Spend some time with people, and find out what it is all for.",
      open = function(my)
        return "You work as if somebody was behind you. Look round. Nobody is there. So who sits at your table? I ask because I have eaten standing up for nineteen years, and I can tell you how that is.",
          is(my, "bill", "favour") and "Somebody put a letter through my door at night. It was about the motel. I did not see who." or nil
      end,
      ways = {
        way("both", "Jason and Lucia each do a job or a good turn", 2, function(G) return G.both end, {parts = JOBS.parts, mods = JOBS.mods, say = JOBS.say}, {two = true}),
        way("along", "Go somewhere with somebody", 1, function(G) return G.along end, {parts = {"friends", "night-out", "two-lives"}, mods = {"partner", "crew"}, say = "Partner or Friends"}, {fresh = "along"}),
        way("good", "Do three good turns", 3, function(G) return G.good end, GOOD, {fresh = "good"}),
        way("talks", "Talk to five people", 5, function(G) return G.talks end, {parts = {"conversations"}, say = "Conversations"}, {fresh = "talks"}),
      },
      ask = {key = "wish", who = function(my, G) return G.other or "consuelo" end, at = {"hotel"}, subject = "What is it all for?",
        text = function(_, G)
          return G.other and "I have been thinking. We get up, we work, we count. That is fine. But say it once, so that I know it, too. When you close your eyes, and it is all done: what do you see?"
            or "You have a ledger now, and an address. Fine. But say it once, so that somebody else knows it. When you close your eyes, and it is all done: what do you see?"
        end,
        options = {
          {id = "water", text = "Water, and nobody on it", say = "Water. Good. Then we know which way to walk.", sum = "You wanted the water."},
          {id = "sky", text = "All of it from above", say = "From above. You never did like queues.", sum = "You wanted the sky."},
          {id = "ground", text = "Ground, with my name on it", say = "Ground. It does not go anywhere. I like that about it.", sum = "You wanted a piece of ground."},
        }}},
    {title = "Water, sky or ground", who = function(my) return is(my, "wish", "sky") and "renee" or is(my, "wish", "ground") and "consuelo" or "dale" end, told = "Got the two of you the big thing at last",
      goal = "One big thing of your own. What it is, is up to you.",
      open = function(my)
        if is(my, "wish", "sky") then return "I have worked out what an aeroplane costs. Then I worked it out again. It did not help. But your ledger says that it is not foolish any more, only expensive. That is progress." end
        if is(my, "wish", "ground") then return "Ground, you said. My mother said that, too, and she got two square metres with flowers on them. Do better. A second door, a dock, a shop that carries itself. Something that is still there when you sleep." end
        return is(my, "yard", "let") and "Dale here. The yard is gone, but the ears still work, and I hear you want the water. Buy one that starts. Pretty comes later. If it knocks when it's cold, walk away." or
          "Dale here. I hear you want the water. Buy one that starts. Pretty comes later. If it knocks when it's cold, walk away. If it knocks when it's warm, run."
      end,
      ways = {
        way("boat", "Own a boat", 1, function(G) return G.boats end, {mods = {"my-boat"}, say = "My boat"}, {wish = "water"}),
        way("plane", "Own a plane or a helicopter", 1, function(G) return G.planes end, {mods = {"my-plane"}, say = "My plane"}, {wish = "sky"}),
        way("land", "Own a dock, a hangar, some land or a second home", 1, function(G) return G.land end, {parts = {"home"}, say = "Home and sleep"}, {wish = "ground"}),
        way("firm", "Own shops worth $40,000 together", 40000, function(G) return G.worth end, {parts = {"business"}, say = "Small businesses"}, {unit = "$"}),
        way("saved", "Have $75,000 on the account", 75000, function(G) return G.bank end, {always = true}, {unit = "$", always = true}),
      },
      ask = {key = "motel", who = "consuelo", at = {"hotel"}, subject = "They are selling the motel",
        text = function(my)
          return "They are selling the motel. I have nineteen years of books in there, and no other house.",
            is(my, "bill", "favour") and "It began with a letter through my door at night. Now I know who carried it. I say that without anger. I only want you to know that I know." or
            is(my, "bill", "report") and "Curtis Vane wanted it, but Curtis Vane has a lawyer now and no time. So it is a bank." or "Curtis Vane is buying it. He says he likes the doors."
        end,
        more = {"What would you do with it?", "The same thing. Only with a roof that keeps the rain outside, and nobody who asks for the rent on a Sunday."},
        options = {
          {id = "buy", text = "Put money into it", cost = 25000, warm = true, say = "I have read the number three times. I shall not say thank you, I would do it badly. Room six is yours for as long as there is a room six.", sum = "You put your money into an old motel."},
          {id = "together", text = "Get everybody together", warm = true, weak = function(_, my) return M.warm(my) < 3 end,
            say = "They all came. Forty people in a room for twelve. The buyer has gone home. I did not know that I knew so many people.",
            weakSay = "Some came. It was enough for half of the house. The other half gets new owners and yellow curtains. I can live with half.", sum = "You got people together for an old motel."},
          {id = "let", text = "Let it go", say = "Nineteen years go into two boxes. I am taking the book with me. The book is mine.", sum = "You let the motel go."},
        }}},
    {title = "The last evening", who = "consuelo", told = "Had an invitation for the two of you",
      goal = "They are waiting for you at a table. Come whenever you like.",
      open = function(my)
        return "I have put a table outside, and I have said seven o'clock, but nobody here can read a clock. Come whenever you like. They are all asking what you will look like when you sit down for once.",
          my.passed > 0 and "You left something out on the way. So did I. We can talk about that, too." or nil
      end,
      ways = {}},
  }
  M.MORE_AT = {"food", "sight", "hotel"}         -- where the table stands

  -- Who sits there, and what each has to say. The first one is the one who counts it all up.
  function M.guests(my)
    local list = {{"consuelo", is(my, "motel", "let") and "I have a room at my sister's now. There is a lock on the door. I tried it eleven times the first night. Sit down. You look tired in a good way." or
      is(my, "bill", "favour") and "I have thought about that letter for a long time. Then I thought about the rest of it. The rest is longer. Sit down." or "I have crossed out \"only for a week\" behind your name. In nineteen years I have done that four times. Sit down."}}
    if toby(my) then list[#list + 1] = {"toby", is(my, "bill", "stay") and "I'm still paying. Ten a week. Renée says it takes a hundred and twenty weeks. I've never had a date for anything before." or
      is(my, "toby", "come") and "I gave the jacket back. He said keep it. I said it isn't my size. That's the bravest thing I ever said, and it was about a jacket." or
      "I run it on Sundays now, all alone. Nobody's told me to stop. I keep waiting for it. Sorry. I'm really happy, is what I mean."}
    end
    if not is(my, "yard", "let") and my.picks.yard then list[#list + 1] = {"dale", is(my, "yard", "lend") and "Paid you back, didn't I? Slow, and it holds. The yard's got a new crane. Nothing's hanging in the air any more." or "Come by the yard. I've put your name on the wall, next to the tide table. That's the only wall people read."} end
    if #list < 3 then list[#list + 1] = {"renee", my.passed > 0 and "I have closed your ledger. There are gaps in it. I do not like gaps. I have decided to call them holidays." or "I have closed your ledger. It balances. I checked it twice, and then I had a glass of wine. One."} end
    if #list < 3 then list[#list + 1] = {jacket(my) and "toby" or "dale", jacket(my) and "I'm not really here. Mr Vane thinks I'm collecting. I only wanted to see it from close up. How you do it. Sorry." or "Working on somebody else's boats now. Same noise, less paper. I brought the radio."} end
    return list
  end
  function M.last(my)                             -- the words before the end
    local n = M.warm(my)
    return n >= 4 and "Look at them. Every one of them sits here because you stopped somewhere for a minute. That is all it ever is. A minute." or
      n >= 2 and "It was not always pretty. I have seen the pretty ones. They never come back to say how it went." or
      "You did it alone, most of it. That is possible. I have seen it before. The chair beside you is free all the same, whenever you like."
  end
  function M.title(my) local n = M.warm(my) return n >= 4 and "Keeper of the door" or n >= 2 and "A name in the book" or "Self-made" end

  -- What people give you on the way. It is worth nothing and stays with you, also after the end.
  M.THINGS = {
    ledger = {"The first page of your ledger", "Renée was right. It is ugly."},
    compass = {"Dale's compass", "It points to the north, and a little to the yard."},
    photo = {"A photograph of the table", "Everybody is looking the wrong way."},
    key = {"The key to room six", "It has not been changed. Nobody at the motel has asked for it."},
  }
  M.TITLES = {[3] = "Own boss", [5] = "Still standing"}

  -- ---------------------------------------------------------------- what comes in between, because of what you did
  M.BETWEEN = {
    arrest = {"renee", "You were with the police", "The police were here, very politely. I told a customer that you are travelling. He took his orders somewhere else. For now you need two jobs more than others do. Two good turns, and people talk about something else."},
    clean = {"renee", "People talk about something else", "Nobody asks me about the police any more. They ask about you. That is the better question. It is as it was before."},
    dale = {"dale", "What I owe you", "Here are your four thousand. Count them, they smell of diesel, but they are all there. And I found a compass in the drawer. It was my father's. It should go somewhere."},
    loan = {"renee", "Six thousand and Mr Vane", "I see six thousand that belong to Curtis Vane. My advice is short: give them back before he remembers them. You can do that on any day."},
    paid = {"renee", "Even with Mr Vane", "The line with Curtis Vane is crossed out. I used a ruler. I enjoyed that more than I should."},
    hurt = {"", "From the hospital", "I am lying in a white room, and they say that it was you. Perhaps it was dark. Perhaps you were afraid. I am going to write to you from now on. We do not have to meet."},
  }

  -- ---------------------------------------------------------------- afterwards: the room next door
  -- One of them a week at most, six in all. BACK: what they write a while later.
  M.NEXT = {
    {id = "nurse", cost = 250, subject = "Somebody for room four", text = "A nurse, straight from the night shift. Her car has died in front of the door. She needs two hundred and fifty for the tow, and an hour of sleep. The sleep she gets from me.", back = "The nurse from room four has a car again. She has left a box of plasters here, a big one. She says that you look as if you could use it."},
    {id = "cook", cost = 800, subject = "He cooks at three in the morning", text = "Room two cooks at three in the morning, and the whole house wakes up and is hungry. He needs eight hundred for a cart. If he does not get it, I shall gain more weight.", back = "The cook from room two has a cart and a queue in front of it. He brings me soup. I have stopped eating standing up."},
    {id = "father", cost = 1500, subject = "Two children and one suitcase", text = "A father, two children, one suitcase. He has a job from Monday on, and a flat, if somebody pays the first month. The little one has already drawn on my book. I left it there.", back = "The father with the suitcase has sent a drawing. You are on it. You have very long arms."},
    {id = "singer", cost = 3000, subject = "The one with the guitar", text = "The guitar from room six. I did not like her for a year. Now I wait for it in the evening. She could record three songs, for three thousand. One of them is about the ice machine.", back = "The song about the ice machine was on the radio. I turned it up. I have never turned anything up before."},
    {id = "mechanic", cost = 6000, subject = "She can hear engines", text = "A girl who hears what is wrong with an engine before it does. Dale says that he has nothing left to teach her. She needs tools of her own. Six thousand, he says, and buy them once.", back = "The girl with the tools has a queue of her own now. She sends people away when nothing is wrong with their car. They come back because of that.",
      with = {"nurse", "The girl with the tools has repaired the car of the nurse. Neither of them knew that they both know you. I did not say anything. I enjoyed it."}},
    {id = "desk", cost = 12000, subject = "My own chair", text = "Now it is about me. I want to stop working at night. For that somebody has to learn the desk, for a year, with a wage. Twelve thousand. There is somebody already who is always there first.", back = "I slept through the night. The new one at the desk has bought a second book. On the first page it says \"for as long as you like\"."},
  }
  -- What the tin is for: five things, then only what the house costs.
  M.HOUSE = {{1000, "A lock for every door"}, {3500, "A lamp on the stairs"}, {8500, "A washing machine that works"}, {18500, "Water in the pool"}, {43500, "A van for whoever moves out"}}
  M.KEEP = 400                                    -- a week, once all five are there
  M.ELSEWHERE = "The last evening is over. My sister has eight rooms and needs only one, so the book lies on a table by her door now. Now and then somebody comes with one suitcase. I shall write to you about it, once a week at the most. You do not have to answer. There is also a tin."      -- the motel is gone
  M.FIRST = "The last evening is over, and the book has empty pages. Now and then somebody comes with one suitcase. I shall write to you about it, once a week at the most. You do not have to answer. There is also a tin on the desk."
  return M
end
