-- Traffic stop, at the window: what the officer says, what you can answer, and what comes of it. Plain Lua without a call of the game,
-- so the tests play every way through it. main.lua knows the facts and does what the verdict says.
--   local talk = load(vh.read_file("talk.lua"), "=talk")()(vh)
--   local c = talk.open(facts)              the facts: see open()
--   local step = talk.step(c)               {text, options, act, last}: shown on the panel; act is done before it: "papers", "breath", "search"
--   talk.answer(c, id)                      nil: you said nothing. Then talk.step(c) again, until it gives nil: c.verdict says what came of it
-- Never more than six steps: greeting, what is wrong, breath test, search, verdict, and one more after a bribe.
-- Patience runs from 0 to 100; the panel shows it as five marks and a word.

return function(vh)
  local T = {}
  local function tr(text) return vh.translate(text) end
  local function dice(chance) return math.random(100) <= chance end
  local function join(...)                       -- sentences, each translated by itself
    local out, all = {}, table.pack(...)
    for i = 1, all.n do local s = all[i] if s and s ~= "" then out[#out + 1] = s end end      -- a nil in front must not swallow the rest
    return table.concat(out, " ")
  end
  -- The panel holds 260 bytes, and other languages are longer: what stands in {} is left out first when it does not fit.
  local function fit(...)
    local list = {...}
    for k = 0, #list do
      local dropped, out = 0, {}
      for _, s in ipairs(list) do
        local extra = type(s) == "table"
        if extra and dropped < k then dropped = dropped + 1 elseif extra then out[#out + 1] = s[1] or "" else out[#out + 1] = s or "" end
      end
      local text = join(table.unpack(out))
      if #text <= 255 or dropped < k then return text end
    end
  end

  -- The words, sums and points are those of Police Supremacy, so that a thing costs the same whoever stops you.
  T.WORD = {gunban = "a gun despite a ban", suspended = "driving with a suspended licence", speed = "speeding", fast = "speeding by far", crash = "reckless driving", phone = "the phone at the wheel", licence = "no valid licence", wrongway = "driving against the traffic",
    redlight = "running a red light", pavement = "driving on the pavement", hitped = "hitting a person", hitcar = "hitting another vehicle", drunk = "driving drunk", belt = "no seatbelt",
    gun = "a gun without a permit", forged = "forged papers", registered = "car not registered", insured = "no insurance", stolen = "stolen car",
    card = "no licence card on you", wreck = "a car in bad shape", refused = "refusing the breath test", bribe = "trying to bribe an officer", warrant = "an open warrant",
    stayed = "driving a car that had to stay", goods = "stolen goods in the car"}
  T.FINE = {gunban = 750, suspended = 450, speed = 150, fast = 400, crash = 250, phone = 200, licence = 300, registered = 100, insured = 150, stolen = 750, wrongway = 200, redlight = 250, pavement = 150, hitped = 500,
    hitcar = 250, drunk = 600, belt = 100, gun = 250, forged = 500, card = 50, wreck = 100, refused = 400, bribe = 500, warrant = 500, stayed = 200, goods = 600}
  T.POINTS = {speed = 3, fast = 4, crash = 4, phone = 1, wrongway = 2, redlight = 3, pavement = 2, hitped = 6, hitcar = 3, drunk = 6, refused = 4, stayed = 2}
  T.GRADE = {gunban = 2, fast = 2, crash = 2, licence = 2, stolen = 2, hitped = 2, hitcar = 2, drunk = 2, gun = 2, forged = 2, refused = 2, bribe = 2, warrant = 2, stayed = 2, goods = 2}

  -- ---------------------------------------------------------------- how somebody is
  -- patience at the start; warn: how easily a small thing ends in a warning; breath and look: how often they test and search without
  -- a reason; bribe: how easily they take it; miss: what they overlook in the papers; eye: how often they
  -- see that a paper is forged. All in per cent.
  T.MANNERS = {
    calm = {patience = 80, warn = 55, breath = 20, look = 8, bribe = 8, miss = 0, eye = 25},
    strict = {patience = 55, warn = 15, breath = 45, look = 30, bribe = 2, miss = 0, eye = 45},
    new = {patience = 70, warn = 40, breath = 35, look = 20, bribe = 12, miss = 30, eye = 15},
    tired = {patience = 60, warn = 45, breath = 10, look = 4, bribe = 28, miss = 15, eye = 15},
  }
  T.ORDER = {"calm", "strict", "new", "tired"}
  T.LABEL = {calm = "calm", strict = "strict", new = "new on the job", tired = "at the end of a long shift"}
  T.NAMES = {"Abbott", "Barrera", "Crane", "Delgado", "Eastman", "Farrow", "Guerra", "Hale", "Iverson", "Jimenez", "Keane", "Lozano", "Marsh", "Navarro", "Osborne", "Pike"}
  local MOOD = {"Out of patience", "Annoyed", "Impatient", "Still patient", "Friendly"}
  function T.level(c) return math.max(1, math.min(5, 1 + c.patience // 20)) end
  function T.mood(c) return MOOD[T.level(c)] end
  local function feel(c, by) c.patience = math.max(0, math.min(100, c.patience + by)) end

  -- ---------------------------------------------------------------- what is said
  local ROUTINE = {calm = "A routine check, nothing more. Licence and papers, please.", strict = "Traffic police. Licence, registration and insurance, please.",
    new = "This is, well, a check. Licence and papers, please.", tired = "It is a long shift for both of us. Licence and papers, please."}
  local CAUSE = {calm = "Do you know why I stopped you? Licence and papers, please.", strict = "You know exactly why you stand here. Licence, registration and insurance, please.",
    new = "I saw something, so I have to stop you. Licence and papers, please.", tired = "It was a quiet shift until you came along. Licence and papers, please."}
  -- alike: your car fits a description. That is no offence of yours: nothing of it goes on a ticket
  local ALIKE = {calm = "Your car looks like one that was just reported. Licence and papers, please, and we clear it up.", strict = "Your car fits a description. Licence, registration and insurance, please.",
    new = "The radio just described a car, and yours fits. I think. Licence and papers, please.", tired = "Of all cars it has to be one like yours. Licence and papers, please."}
  local FINE = {calm = "Everything is in order. Have a good journey.", strict = "No complaints. Drive on, and keep to the rules.",
    new = "Everything is fine, I think. Yes, it is fine. Drive safely.", tired = "Everything is in order. Get home before I do."}
  local MILD = {calm = "I leave it at a warning this time. Next time it costs.", strict = "One warning. You will not get a second one.",
    new = "I am allowed to give a warning, so this is one.", tired = "The form for a ticket has four pages. This is a warning."}
  local REPLY = {                                -- to your last answer: liked it, or did not
    polite = {"Thank you."}, hands = {"Thank you. That makes it easier for both of us."}, silent = {"You do not say much. Fine by me."},
    joke = {"Not bad. I have heard worse.", "I do not laugh on duty."}, deny = {"We will see about that."}, admit = {"At least you are honest."},
    excuse = {"Everybody is in a hurry. Not everybody drives like that."}, rude = {"Careful with your tone."}, none = {"Hello? I am talking to you."},
    friend = {"I will note that down."}, bought = {"Then have it put in your name."},
  }
  local WRONG = {none = "You have no valid licence.", suspended = "Your licence is suspended.", expired = "Your licence has run out.", card = "You have a licence, but not the card with you.", registered = "This car is not registered.",
    insured = "This car has no insurance.", forged = "This paper is forged.", stolen = "This car is reported as stolen.", doubt = "This car is not in your name. Whose is it?",
    warrant = "There is a warrant for you.", tyre = "One of your tyres is flat.", glass = "One of your windows is broken.", body = "This car falls apart while I look at it.", belt = "You wear no seatbelt.", stayed = "This car had to stay where we left it."}

  -- Who has met you on another day begins with that. knows: they think well of you.
  local MET = {fled = "You drove off last time. I have not forgotten it.", lied = "Last time you told me a story.", warning = "Last time I let you off with a warning.",
    ticket = "We have met. The last one was a ticket.", word = "I know you. Last time everything was in order.", bribed = "We know each other, I think.", arrest = "I know you. The last time ended at the station."}
  local function met(c)
    local p = c.officer.past
    if c.officer.again or not p then return c.officer.again and tr("You again.") or nil end
    local text = p.last ~= "fled" and p.lied and MET.lied or MET[p.last]
    return text and tr(text)
  end
  local function reply(c)                        -- what the officer says to your last answer
    local a, after = c.last, c.after
    c.last, c.after = nil, nil
    if after then return after end
    if a == "why" then
      if c.cause then return join(tr("You were stopped for this:"), tr(c.cause.what) .. ".") end
      if c.alike then return tr("A car like yours was reported stolen. Same colour, same shape. I only have to look.") end
      return tr("Just a check. Everybody gets one.")
    end
    local r = a and REPLY[a]
    return r and tr(r[a == "joke" and not c.laughed and 2 or 1]) or nil
  end

  -- The answers: {id, text, patience}. A joke is liked by some.
  local ANSWERS = {
    greet = {{"polite", "Here you are, officer.", 5}, {"hands", "Here. Engine off, hands on the wheel.", 12}, {"why", "What is this about?", 0}, {"joke", "Did you like how I parked?"},
      {"deny", "I did nothing wrong.", -8}, {"silent", "Hand them over and say nothing", -3}},
    cause = {{"admit", "You are right. I am sorry.", 12}, {"excuse", "I was in a hurry.", -3}, {"joke", "My foot fell asleep on the pedal."}, {"deny", "That was not me.", -12}, {"silent", "Say nothing", -3}},
    papers = {{"admit", "I know. I am sorry.", 10}, {"deny", "That must be a mistake.", -5}, {"joke", "The dog ate it."}, {"rude", "And what do you want to do about it?", -20}, {"silent", "Say nothing", -3}},
    owner = {{"friend", "It belongs to a friend.", 0}, {"bought", "I bought it yesterday.", 0}, {"joke", "Mine. Finders, keepers."}, {"rude", "That is none of your business.", -20}, {"silent", "Say nothing", -8}},
    breath = {{"go", "Go ahead, test me.", 6}, {"no_drop", "Not a drop.", 0}, {"beer", "One beer, hours ago.", 2}, {"refuse", "I refuse the test.", -20, true}},
    foot = {{"out", "All right. I am getting out.", 6}, {"device", "I would rather blow into the device.", 0}, {"stay", "I stay in here.", -15}, {"run", "Step on it and drive off", -40, true}},
    search = {{"yes", "Go ahead.", 8}, {"reason", "Only if you have a reason.", -4}, {"no", "No. That is my right.", -8}},
    good = {{"thanks", "Thank you. Stay safe.", 5}, {"bye", "Can I go now?", 0}},
    pay = {{"thanks", "Understood, officer.", 5}, {"unfair", "That is unfair.", -10}},
    arrest = {{"come", "All right. I am getting out.", 5}, {"no", "Not today.", -30, true}},
    done = {{"bye", "Understood.", 0}},
  }
  local function options(c, name)
    local out = {}
    for _, a in ipairs(ANSWERS[name]) do
      if not (a[1] == "hands" and (c.onFoot or c.bike)) and not (a[1] == "why" and name == "greet" and c.short) then
        out[#out + 1] = {id = a[1], text = a[2], danger = a[4] or nil}
      end
    end
    return out
  end
  local function bribe(c, list, sum)             -- your offer, among the answers
    if not c.bribes or c.offered then return end
    c.sum = math.max(100, math.min(2000, math.floor(sum / 2 / 50 + 0.5) * 50))
    list[#list + 1] = {id = "bribe", text = "Can we settle this between us?", right = "$" .. c.sum, danger = true, why = (c.cash or 0) < c.sum and "You do not have that much on you" or nil}
  end

  -- ---------------------------------------------------------------- the facts
  -- f: cause {key, what, fine, grade} or nil for a general check; officer {name, manner, again, warned = {key = true}}; papers {licence = "valid",
  --    "none", "suspended", "expired"; card = false: not with you; registered, insured, forged}; nolic: how often without a licence before; drunk 0 to 1; belt = false: not worn;
  --    stolen "reported", "doubt" or nil; warrant, probation; gun: one without a permit, forgedGun: with a forged one; inHand; damage {tyre, glass, body}; fled, rude, bribed: today;
  --    tone: -10 to 10, how relaxed the town is; company: people sit in the car with you; contract: you bought the car days ago; gunBan: a gun, and you may have none
  --    officer.past {days, last, lied, honest}: met on another day. cause.pace: "58 kph where 48 is the limit"
  --    look: they search in any case; two: a second one stays beside the car; warnBy: 0 to 1, how much of the chance of a warning is left (all three: your register);
  --    armed: how many with a gun sit in your car; held: the gun in your hand
  --    alike: what was reported fits your car, "red, tall car"; without a cause of its own it is cleared up by the papers
  --    left: you drove this car away although it had to stay; fare: somebody you drive for money sits in the back
  --    late: you stopped only after the warning; aside = false: in the middle of the road; moved: you drove on to a better place; onFoot, bike; hour, cash; bribes, breath, arrests, fines (%)
  function T.open(f)
    local c = {}
    for k, v in pairs(f) do c[k] = v end
    c.manner = T.MANNERS[c.officer.manner] or T.MANNERS.calm
    c.patience = c.manner.patience - (c.officer.again and 10 or 0) - (c.rude and 10 or 0) - (c.fled and 15 or 0) - (c.late and 15 or 0) - (c.aside == false and 5 or 0) + (c.moved and 8 or 0) - (c.onFoot and 5 or 0) - (c.inHand and 20 or 0) + (tonumber(c.tone) or 0)
    local past = c.officer.past
    if past and not c.officer.again then c.patience = c.patience + (past.last == "fled" and -15 or past.lied and -10 or (past.honest or past.last == "word") and 5 or 0) end
    c.knows = past ~= nil and not past.lied and (past.honest or past.last == "word") and not c.fled and not c.rude or false
    if c.company and c.cause and (tonumber(c.cause.grade) or 1) > 1 then c.patience = c.patience - 5 end
    c.said = {}                                  -- what counts later, when the ticket is objected to: admit, deny, lied
    c.patience = math.max(5, math.min(100, c.patience))
    c.laughed = c.officer.manner == "calm" or c.officer.manner == "tired"
    c.keys, c.steps, c.at, c.has, c.fakes = {}, 0, "greet", {}, {}      -- fakes: forged papers that were seen through, "car" and "gun"
    c.damage = c.damage or {}
    return c
  end
  local function add(c, key) if not c.has[key] then c.has[key] = true; c.keys[#c.keys + 1] = key end end

  -- What the papers and a look at the car show.
  local function read(c)
    if c.read then return end
    c.read = true
    local p, out = c.papers or {}, {}
    local overlooks = c.manner.miss > 0 and dice(c.manner.miss)
    if c.warrant then add(c, "warrant"); out[#out + 1] = tr(WRONG.warrant) end
    if c.stolen == "reported" then add(c, "stolen"); out[#out + 1] = tr(c.alike and "This is the car we look for. It is reported as stolen." or WRONG.stolen) end
    if p.licence and p.licence ~= "valid" then add(c, "licence"); out[#out + 1] = tr(WRONG[p.licence] or WRONG.none) end
    if p.licence == "valid" and p.card == false then add(c, "card"); out[#out + 1] = tr(WRONG.card) end
    if p.forged and dice(c.manner.eye) then add(c, "forged"); c.fakes.car = true; out[#out + 1] = tr(WRONG.forged) end
    if not overlooks then
      if p.registered == false then add(c, "registered"); out[#out + 1] = tr(WRONG.registered) end
      if p.insured == false then add(c, "insured"); out[#out + 1] = tr(WRONG.insured) end
    end
    c.overlooked = overlooks and (p.registered == false or p.insured == false) or nil
    if c.cause and c.cause.key then add(c, c.cause.key) end
    if c.left then add(c, "stayed"); out[#out + 1] = tr(WRONG.stayed) end
    if c.belt == false then add(c, "belt"); out[#out + 1] = tr(WRONG.belt) end
    if c.damage.tyre or c.damage.glass or c.damage.body then
      add(c, "wreck")
      out[#out + 1] = tr(c.damage.tyre and WRONG.tyre or c.damage.glass and WRONG.glass or WRONG.body)
    end
    c.found = out
  end

  -- ---------------------------------------------------------------- the verdict
  -- {kind = "word", "warning", "ticket" or "arrest"; keys, text, fine, points, grade; stay: the car stays here; tow: it is towed off the road;
  --  order = {keys}: papers to be shown within a day; why: the reason of an arrest}
  function T.judge(c)
    local v = {kind = "ticket", keys = {}, fine = 0, points = 0, grade = 1}
    local words, small = {}, true
    for _, k in ipairs(c.keys) do
      local mine = c.cause and c.cause.key == k
      v.keys[#v.keys + 1] = k
      local as = k == "licence" and c.papers.licence == "suspended" and "suspended" or k
      words[#words + 1] = mine and c.cause.what or k == "goods" and c.goods or T.WORD[as]
      local sum = mine and c.cause.fine or math.floor((T.FINE[as] or 100) * (c.fines or 100) / 100)
      v.fine = v.fine + (k == "licence" and c.papers.licence == "expired" and sum // 2 or sum)
      v.points = v.points + (T.POINTS[k] or 0)
      local grade = mine and c.cause.grade or k == "goods" and c.goodsGrade or T.GRADE[k] or 1
      v.grade = math.max(v.grade, grade)
      if grade > 1 or k == "bribe" then small = false end
    end
    v.words, v.text = words, table.concat(words, ", ")
    if #v.keys == 0 then v.kind = "word" return v end

    local reason
    if c.has.warrant then reason = "warrant"
    elseif c.has.stolen and (c.officer.manner == "strict" or c.probation or c.bribed or c.fled) then reason = "stolen"
    elseif c.has.licence and c.papers.licence ~= "expired" and (c.nolic or 0) >= 2 then reason = "licence"
    elseif c.has.bribe and c.patience < 35 then reason = "bribe"
    elseif c.has.gunban and c.officer.manner == "strict" then reason = "gunban"
    elseif c.has.goods and (c.goodsGrade >= 3 or c.goodsGrade == 2 and (c.probation or c.fled or c.officer.manner == "strict")) then reason = "goods"
    elseif (c.has.gun or c.has.gunban) and c.inHand and c.patience < 30 then reason = "gun" end
    if reason and c.arrests ~= false then v.kind, v.why = "arrest", reason return v end

    if c.has.licence and c.papers.licence ~= "expired" then
      -- a suspended one cannot be shown tomorrow either: so the car stays, the first time as well
      if (c.nolic or 0) == 0 and c.papers.licence ~= "suspended" then v.order = {"licence"} else v.stay = true end
    elseif c.has.licence then v.order = {"licence"} end
    if c.has.drunk or c.has.refused or c.has.stolen then v.stay, v.order = true, nil end
    if c.damage.tyre then v.stay, v.tow = true, true end
    if v.stay and c.aside == false then v.tow = true end
    if reason then v.stay, v.order = true, nil end      -- arrests are switched off: the car stays, that is all

    -- The card or the papers of the car alone, for the first time today: bring them, and it costs nothing. The strict want money.
    local onlyPapers = true
    for _, k in ipairs(v.keys) do if k ~= "registered" and k ~= "insured" and k ~= "card" then onlyPapers = false end end
    local fresh = c.contract and c.has.registered or nil      -- bought days ago: the contract does for now
    if onlyPapers and (c.officer.manner ~= "strict" or fresh) and not c.officer.warned.papers then
      v.kind, v.order, v.fine, v.points, v.warned, v.fresh = "warning", v.keys, 0, 0, "papers", fresh
      return v
    end
    -- A broken window, and the officer thinks well of you: somebody else would have paid for that. Once.
    if #v.keys == 1 and v.keys[1] == "wreck" and c.knows and c.officer.manner ~= "strict" and not v.stay and not c.officer.warned.wreck then
      v.kind, v.order, v.fine, v.points, v.warned, v.favour = "warning", {"wreck"}, 0, 0, "wreck", true
      return v
    end
    local key = c.cause and c.cause.key or v.keys[1]
    if small and not v.stay and not c.officer.warned[key] and not c.fled and dice(math.floor((c.manner.warn + (c.patience - 60) // 2 + (tonumber(c.tone) or 0)) * math.max(0, math.min(1, tonumber(c.warnBy) or 1)))) then
      v.kind, v.fine, v.points, v.warned = "warning", 0, 0, key
      return v
    end
    if c.patience < 20 then v.fine = v.fine + v.fine // 4; v.tone = true end      -- they can also be petty
    return v
  end

  -- ---------------------------------------------------------------- the steps
  local WHY = {gunban = "You may not have a gun at all, and you know it.", warrant = "There is a warrant for you.", stolen = "This car is stolen, and you drive it.", licence = "This is the third time without a licence.",
    goods = "These things are stolen, and they lie in your car.", bribe = "Nobody buys me.", gun = "A gun in your hand and no permit for it."}
  local function show(c, step)
    c.steps = c.steps + 1
    step.no = c.steps
    c.shown = step
    return step
  end
  local function verdict(c)
    local v = T.judge(c)
    c.verdict = v
    c.at = "end"
    if v.kind == "arrest" then return show(c, {text = join(reply(c), tr(WHY[v.why]), tr(c.onFoot and "You are under arrest." or "You are under arrest. Step out of the car.")), options = options(c, "arrest"), last = "arrest"}) end
    if v.kind == "word" then return show(c, {text = join(reply(c), tr(FINE[c.officer.manner])), options = options(c, "good"), last = "word"}) end
    local list = options(c, "pay")
    if v.kind == "warning" then
      local text = v.favour and join(tr("Somebody else would pay for that."), tr("Have it mended, and show the car at the police within a day."))
        or join(v.fresh and tr("You bought it only days ago, so the contract will do for now.") or v.warned == "papers" and "" or tr(MILD[c.officer.manner]), v.order and tr("Show the papers at the police within a day."))
      return show(c, {text = fit({reply(c)}, text), options = list, last = "warning"})
    end
    if c.has.bribe then list = options(c, "done") else bribe(c, list, v.fine) end
    local said = {}
    for i = 1, math.min(3, #v.words) do said[i] = tr(v.words[i]) end
    return show(c, {text = fit({reply(c)}, {v.tone and tr("A quarter of it is for your tone.")}, tr("That is a ticket: $" .. (c.price and c.price(v.fine) or v.fine) .. "."), {tr("What for:") .. " " .. table.concat(said, ", ") .. "."},
      v.tow and tr("The car is not driven on. It is taken off the road.") or v.stay and tr("You do not drive on. The car stays here.") or "",
      v.order and tr("Show your licence at the police within a day.") or ""), options = list, last = "ticket"})
  end
  local function wantsBreath(c)
    if not c.breath or c.tested then return false end
    if c.sure or (c.noFoot or 0) > 0 then return true end      -- they asked you out already
    if c.cause and (c.cause.key == "drunk" or c.cause.key == "hitped") then return true end
    if (c.drunk or 0) >= 0.4 then return true end                                -- you can smell it
    return dice(c.manner.breath + (((c.hour or 12) >= 21 or (c.hour or 12) < 5) and 20 or 0))
  end
  -- Out of the car, to see how you walk (foot.lua): main.lua says with c.foot that there is room for it. Told twice, then the device has to do.
  local function wantsFoot(c) return c.foot == true and not c.footed and not c.onFoot and not c.bike and ((c.noFoot or 0) > 0 or (c.drunk or 0) >= 0.2 or dice(50)) end
  local function blown(c, id)                     -- the device
    if id == "refuse" or not id then
      add(c, "refused")
      c.after, c.tested = tr("Then I write down that you refuse. That counts like a yes."), "refused"
      return
    end
    c.tested = "done"
    if (c.drunk or 0) >= 0.2 then
      if id == "no_drop" then feel(c, -15); c.said.lied = true end
      add(c, "drunk")
      c.after = tr((c.drunk or 0) >= 0.6 and "The device says: far too much." or "The device says: too much.")
    else c.after = tr("The device says: nothing. Thank you.") end
  end
  function T.walked(c, how)                       -- foot.lua: "passed", "failed", "unclear" or "no"
    c.footed = how
    if how == "failed" and (c.drunk or 0) >= 0.2 then add(c, "drunk") c.tested, c.after = "walked", tr("That was no straight line. You have been drinking.")
    elseif how == "passed" and (c.drunk or 0) < 0.2 then c.tested, c.after = "walked", tr("That was straight enough. Thank you.") feel(c, 5)
    else
      c.sure, c.at = true, "breath"               -- the device has the last word
      c.after = tr(how == "no" and "Then not. The device will do as well." or "I am not sure what I saw. So the device as well.")
      if how == "no" then feel(c, -10) end
    end
  end
  local function reasonToLook(c) return c.look or c.inHand or c.probation or c.has.stolen or c.has.drunk or c.has.refused or c.fled or c.inDoubt or false end
  local function wantsLook(c)
    if c.looked or c.has.warrant then return false end
    if c.look or c.armed then return true end    -- your register says so, or somebody in your car carries a gun
    return reasonToLook(c) and dice(75) or dice(c.manner.look + (c.has.licence and 25 or 0) + (c.patience < 40 and 15 or 0))
  end

  local function named(c) return c.officer and c.officer.name and "Officer " .. c.officer.name or nil end
  function T.step(c)                             -- the next thing the officer says, or nil when the talk is over
    if c.at == "greet" then
      c.at = "papers"
      if c.inHand and c.gunLaw then vh.emit("gun_found", {from = "traffic-stop", key = c.held, closely = dice(c.manner.eye), who = named(c)}) end      -- seen without any search
      local h = c.hour or 12
      local first = tr(h >= 5 and h < 12 and "Good morning." or h >= 12 and h < 18 and "Good afternoon." or "Good evening.")
      return show(c, {text = fit(first, tr("Officer " .. c.officer.name .. "."), c.inHand and tr("Put the weapon away first.") or {met(c)},
        tr((c.cause and CAUSE or c.alike and ALIKE or ROUTINE)[c.officer.manner]), c.alike and not c.cause and {tr("The radio says:") .. " " .. c.alike .. "."} or "",
        c.two and tr("My colleague stays beside your car.") or c.onFoot and tr("And next time stay in the car.") or c.aside == false and tr("And next time stop at the side.") or c.late and tr("That took you long enough.") or "", {c.fare and tr("Your passenger can stay in the back.") or nil}), options = options(c, "greet")})
    end
    if c.at == "papers" then
      read(c)
      c.at = "breath"
      if c.has.warrant then                      -- nothing else matters now
        local step = verdict(c)
        step.act = "papers"
        return step
      end
      if #c.found > 0 or c.cause then
        c.owner = c.stolen == "doubt" and #c.found == 0
        local topic = #c.found > 0 and "papers" or c.owner and "owner" or "cause"
        local what = #c.found > 0 and table.concat({c.found[1], c.found[2]}, " ") or c.owner and tr(WRONG.doubt) or fit(tr("Your papers are in order."), tr("But you were stopped for this:"), tr(c.cause.what) .. ".",
          {c.cause.pace and tr("I measured " .. c.cause.pace .. ".") or nil}, {c.company and (c.cause.grade or 1) > 1 and tr(c.fare and "And with a passenger in the back." or "And with somebody in the car.") or nil})
        return show(c, {act = "papers", topic = topic, text = fit({reply(c)}, what), options = options(c, #c.found > 0 and "papers" or c.owner and "owner" or "cause")})
      end
      if c.stolen == "doubt" then
        c.owner = true
        return show(c, {act = "papers", text = join(reply(c), tr(WRONG.doubt)), options = options(c, "owner")})
      end
      c.act = "papers"
      if c.alike then                            -- the plate is another one: that is all it was
        c.cleared, c.after = true, tr("The radio has another plate. It was not your car. Sorry to hold you up.")
        feel(c, 8)
      end
    end
    if c.at == "breath" then
      c.at = "search"
      if wantsBreath(c) then
        if wantsFoot(c) then
          c.asked, c.at = "foot", "breath"
          local act = c.act
          c.act = nil
          return show(c, {act = act, text = join(reply(c), tr((c.noFoot or 0) > 0 and "I say it once more: step out of the car, please." or "Step out of the car, please. I want to see how you walk.")), options = options(c, "foot")})
        end
        c.asked = "breath"
        local act = c.act
        c.act = nil
        return show(c, {act = act, text = join(reply(c), tr("Have you been drinking?")), options = options(c, "breath")})
      end
    end
    if c.at == "search" then
      c.at = "verdict"
      if wantsLook(c) then
        c.asked, c.looked = "search", true
        local act = c.tested == "done" and "breath" or c.act
        c.act, c.tested = nil, c.tested and "told"
        return show(c, {act = act, text = join(reply(c), tr(c.armed and "Your people in there carry guns. Do you have one in the car, too? I would like to look." or c.look and "I know your name from the register. I look into this car. Do you agree?" or "I would like to look into the car. Do you agree?")), options = options(c, "search")})
      end
    end
    if c.at == "verdict" then
      local act = c.searched and "search" or c.tested == "done" and "breath" or c.act
      local step = verdict(c)
      step.act = act
      return step
    end
    if c.at == "bribe" then
      c.at = "end"
      if c.taken then
        c.verdict = {kind = "bribed", keys = c.keys, fine = 0, points = 0, grade = 1, sum = c.sum, text = "a bribe"}
        return show(c, {text = join(tr("Put that away. No, here. I saw nothing, and you were never here.")), options = options(c, "done"), last = "bribed"})
      end
      add(c, "bribe")
      c.after = tr("Did you just try to bribe me?")
      return verdict(c)
    end
    return nil
  end

  function T.answer(c, id)                       -- ID of the option, or nil when you said nothing
    local step = c.shown
    if not step then return end
    c.shown, c.last = nil, id or "none"
    if not id then feel(c, -12) end
    for _, list in pairs(ANSWERS) do             -- how that goes down
      for _, a in ipairs(list) do
        if a[1] == id then
          local known
          for _, o in ipairs(step.options) do known = known or o.id == id and o.text == a[2] end
          if known then feel(c, a[3] or (c.laughed and 7 or -9)) goto felt end
        end
      end
    end
    ::felt::
    if id == "rude" or id == "unfair" then c.wasRude = true end
    if id == "deny" and step.no == 1 and c.cause then c.said.deny = true end
    if step.topic == "cause" then
      if id == "admit" then c.said.admit, c.said.deny = true, nil
      elseif id == "deny" and c.cause.pace then c.said.lied, c.after = true, tr("The device says something else.")
      elseif id == "deny" then c.said.deny = true end
    elseif step.topic == "papers" and id == "deny" and c.has.licence then c.said.lied, c.after = true, tr("The register says something else.") end
    if id == "admit" then c.honest = true end
    if id == "hands" then c.engineOff = true end
    if id == "bribe" then
      c.offered = true
      local chance = c.manner.bribe + (c.bribed and -20 or 0) + (c.patience - 50) // 5
      c.taken = c.verdict.grade == 1 and dice(chance) or c.verdict.grade > 1 and dice(chance // 2)
      feel(c, c.taken and 5 or -40)
      c.at, c.last = "bribe", nil
      return
    end
    if c.asked == "breath" then
      c.asked = nil
      blown(c, id)
      c.last = nil
    elseif c.asked == "foot" then
      c.asked = nil
      if id == "out" then c.footed = "going"
      elseif id == "device" then c.footed, c.at = "device", "search" blown(c, "go")
      elseif id == "run" then c.flees = true
      else
        c.noFoot = (c.noFoot or 0) + 1
        if c.noFoot >= 2 then c.footed, c.after = "no", tr("Then not. The device will do as well.") end
      end
      c.last = nil
    elseif c.asked == "search" then
      c.asked = nil
      local forced = id ~= "yes" and reasonToLook(c)
      if id == "yes" or forced then
        c.searched = true
        c.fakes.gun = c.forgedGun and dice(c.manner.eye) or nil
        if c.gunLaw then vh.emit("gun_found", {from = "traffic-stop", searched = true, closely = dice(c.manner.eye), who = named(c)}) end
        if c.gunBan then add(c, "gunban") elseif c.gun then add(c, "gun") elseif c.fakes.gun then add(c, "forged") end
        c.after = join(forced and tr("I have a reason, so I look anyway."), tr(c.gunLaw == "wrong" and "And what is this? About that gun you will hear from us." or c.gunBan and "And what is this? You may not have a gun at all." or c.gun and "And what is this? A gun without a permit." or c.fakes.gun and WRONG.forged or "Nothing. Thank you."))
      else c.after = tr("That is your right. I note it down.") end
      c.last = nil
    elseif c.owner then
      c.owner = nil
      if id == "rude" or not id then c.inDoubt = true end
    end
    if step.last == "arrest" then c.resists = id == "no" end
  end
  function T.find(c, what, grade)                -- the search found something of another mod: main.lua asks, before the next step
    if c.has.goods or not c.searched then return end
    c.goods, c.goodsGrade = type(what) == "string" and what ~= "" and what:sub(1, 48) or T.WORD.goods, math.max(1, math.min(3, math.floor(tonumber(grade) or 2)))
    add(c, "goods")
    c.after = join(tr("And what is this?"), tr(c.goods) .. ".", (c.has.gun or c.has.gunban) and tr("And a gun without a permit.") or "")
  end
  return T
end
