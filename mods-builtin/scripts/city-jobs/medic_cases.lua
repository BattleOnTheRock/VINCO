-- What people have, for the ambulance call of City jobs (medic.lua). In testing: not yet seen in the game.
-- A person is a table q of new(): a case, a condition from 0 to 100 and how fast it falls. Whoever helps never sees that number: they see
-- words, and the vital signs, which follow it. Each case knows what the caller said (not always right), what you see and hear, what helps,
-- what harms, how fast it gets worse and whether it needs a hospital. Several ways work, some better. First aid as it is taught, no doses.
--   v         two kinds of it that differ in what is true: how bad, awake or not, what was seen
--   good      act = {what it brings at once, by how much a second it slows the fall}
--   bad       act = {what it costs, why}
--   hospital  "must", "better" or "no"; urgent: every minute counts
-- C.new(o), C.step(q, seconds), C.look(q, id), C.act(q, id), C.words(q), C.trend(q), C.monitor(q), C.like(q) for the doctor's question

return function(vh, o)
  local C = {}
  local rand = function(a, b) return math.random(a, b) end
  local EVEN = "Face, arms, speech and pupils are as they should be."
  local OK = {pulse = 78, up = 122, low = 78, oxy = 98, breath = 14, sugar = 96, temp = 36.8}
  C.list = {
    {id = "bleeding", name = "A bleeding wound", pose = "sit", hospital = "must", urgent = true, sink = 0.22, cap = 82, like = {"leg", "head"},
     low = {pulse = 150, up = 60, low = 35, oxy = 93, breath = 30},
     good = {press = {8, 0.10}, tourniquet = {8, 0.11}, flat = {4, 0.04}, warm = {3, 0.02}, drip = {5, 0.04}},
     bad = {aspirin = {8, "It thins the blood: the wound bleeds more."}, up = {3, "They get dizzy when they sit up."}},
     v = {{said = "There is glass everywhere, and so much blood. Please hurry.", look = "A deep cut in the arm. It bleeds heavily, the skin is pale.", told = "I fell into the shop window. I feel cold.", from = {55, 72}},
          {said = "Somebody cut themselves a little.", look = "Not a little: a wound in the thigh, and the trousers are soaked.", told = "It was a saw. It does not stop.", from = {48, 62}, sink = 0.28}}},
    {id = "leg", name = "A broken leg", pose = "sit", hospital = "must", sink = 0.05, cap = 88, like = {"bleeding", "head"}, calm = true,
     low = {pulse = 135, up = 155, low = 95, breath = 28},
     good = {splint = {12, 0.05}, cool = {4, 0.01}, calm = {4, 0.01}, drip = {3, 0.01}, warm = {2, 0.01}},
     bad = {side = {6, "Turning them hurts badly. The leg should lie still."}},
     v = {{said = "They fell off a ladder and cannot get up.", look = "The lower leg is bent where it should be straight. No wound.", told = "I heard it crack. Do not touch it, please.", from = {68, 85}},
          {said = "I think they broke their back!", look = "They move both arms and feel both feet. One ankle is thick and stands wrong.", told = "The kerb. I just missed the kerb.", from = {74, 90}}}},
    {id = "heart", name = "A heart attack", pose = "sit", hospital = "must", urgent = true, sink = 0.20, cap = 72, like = {"panic", "asthma"},
     low = {pulse = 135, up = 75, low = 45, oxy = 88, breath = 28}, ecg = "The heart trace shows a heart attack.",
     good = {aspirin = {8, 0.08}, up = {5, 0.05}, calm = {4, 0.04}, oxygen = {3, 0.02}, drip = {1, 0.01}},
     bad = {flat = {7, "With the legs up the heart has to work harder."}, pen = {12, "It drives a heart that cannot go on."}},
     v = {{said = "They hold their chest and are as white as a wall.", look = "Grey in the face, cold sweat, one hand on the chest.", told = "Like a stone on my chest. It goes into the arm.", from = {55, 72}},
          {said = "Somebody ate something bad, they feel sick.", look = "Pale and sweating. They hold their stomach, then their jaw.", told = "It is only my stomach. And my back. And my jaw.", from = {50, 66}, stops = true}}},
    {id = "stroke", name = "A stroke", pose = "sit", hospital = "must", urgent = true, sink = 0.12, cap = 64, like = {"sugar", "drunk"},
     low = {pulse = 62, up = 235, low = 135, breath = 9, oxy = 91}, neuro = "One corner of the mouth hangs, one arm sinks, the words come out wrong.",
     good = {up = {5, 0.04}, calm = {4, 0.03}, oxygen = {2, 0.01}, drip = {2, 0.02}},
     bad = {aspirin = {10, "Nobody knows yet whether it bleeds in the head. No blood thinner, and nothing to swallow."}, sugar = {6, "They choke on it. They cannot swallow well."}},
     v = {{said = "There is a drunk who cannot walk straight.", look = "No smell of alcohol. They lean to one side and do not notice.", told = "I ... the ... the thing. The thing.", from = {55, 70}},
          {said = "My colleague suddenly talks nonsense.", look = "They look at their right hand as if it was not theirs.", told = "A colleague says: it began ten minutes ago, in the middle of a sentence.", from = {60, 75}}}},
    {id = "heat", name = "Heatstroke", pose = "sit", hospital = "must", urgent = true, sink = 0.18, cap = 85, like = {"drunk", "sugar"},
     low = {pulse = 165, up = 80, low = 45, breath = 34, temp = 42.2},
     good = {cool = {14, 0.14}, drip = {6, 0.05}, flat = {3, 0.02}, oxygen = {2, 0.01}},
     bad = {warm = {10, "They are much too hot already."}},
     v = {{said = "Somebody sits in the sun and does not make sense.", look = "The skin is red, hot and dry.", told = "Is it Monday? I have been working on the roof since Monday.", from = {52, 68}},
          {said = "A runner lies beside the road.", look = "Running shoes, a red face, the shirt is wet. They shiver although they glow.", told = "They do not answer. A passer-by says: they ran past twice, then they swayed.", awake = false, from = {45, 60}}}},
    {id = "sugar", name = "Low blood sugar", pose = "wall", hospital = "no", sink = 0.14, cap = 97, like = {"drunk", "stroke"},
     low = {pulse = 130, breath = 20, sugar = 12}, neuro = "Confused, but both sides are equally strong.",
     good = {sugar = {16, 0.75}, drip = {14, 0.70}, calm = {1, 0.01}}, bad = {},
     v = {{said = "A drunk shouts at people.", look = "They tremble and sweat. No smell of alcohol. A small bracelet: diabetic.", told = "Leave me ... I only have to ... where is my bag?", from = {42, 58}, temper = "angry"},
          {said = "Somebody sleeps on the pavement and cannot be woken.", look = "Pale, wet with sweat. In the open bag there is a sugar meter.", told = "They do not answer.", awake = false, from = {32, 46}}}},
    {id = "asthma", name = "An asthma attack", pose = "wall", hospital = "better", urgent = true, sink = 0.20, cap = 92, like = {"panic", "allergy"},
     low = {pulse = 150, oxy = 74, breath = 44},
     good = {spray = {14, 0.30}, up = {6, 0.05}, oxygen = {6, 0.06}, calm = {4, 0.03}},
     bad = {flat = {9, "Lying down they get even less air."}},
     v = {{said = "They cannot breathe!", look = "They lean on their arms and whistle with every breath.", told = "My spray ... is ... empty.", from = {50, 66}},
          {said = "Somebody has a panic attack, I think.", look = "The lips are bluish. You hear the breath from two metres away.", told = "Dust ... in the ... cellar.", from = {44, 58}, sink = 0.24}}},
    {id = "allergy", name = "An allergic shock", pose = "sit", hospital = "must", urgent = true, sink = 0.30, cap = 86, like = {"asthma", "heat"},
     low = {pulse = 155, up = 55, low = 30, oxy = 80, breath = 36},
     good = {pen = {18, 0.24}, flat = {4, 0.04}, oxygen = {5, 0.04}, drip = {6, 0.05}, spray = {3, 0.02}}, bad = {},
     v = {{said = "A wasp stung them, and now their face looks strange.", look = "The lips and eyes swell up. Red spots on the neck and the arms.", told = "My throat ... it gets tight.", from = {52, 66}},
          {said = "Food poisoning, right beside the food stall.", look = "A rash up to the ears, a hoarse voice. Beside them a bag of nuts.", told = "I asked them. They said there was nothing in it.", from = {48, 62}}}},
    {id = "overdose", name = "An overdose", pose = "out_cold", hospital = "must", urgent = true, drugs = true, sink = 0.24, cap = 84, like = {"drunk", "sugar"}, awake = false,
     low = {pulse = 46, oxy = 60, breath = 2, up = 85, low = 50}, neuro = "The pupils are as small as the head of a pin.",
     good = {naloxone = {18, 0.24}, oxygen = {7, 0.07}, side = {5, 0.04}, drip = {1, 0.01}}, bad = {},
     v = {{said = "My friend does not wake up. No police, please.", look = "They hardly breathe. The lips are blue.", told = "The friend says: pills. I do not know which ones. They were not from a pharmacy.", from = {42, 56}},
          {said = "Somebody is asleep in the bushes.", look = "This is not sleep: one breath, then nothing for a long time.", told = "They do not answer.", from = {36, 50}}}},
    {id = "burn", name = "A burn", pose = "sit", hospital = "better", sink = 0.10, cap = 90, like = {"allergy", "bleeding"},
     low = {pulse = 140, up = 90, low = 55, breath = 28},
     good = {cool = {12, 0.09}, press = {5, 0.03}, calm = {3, 0.01}, drip = {5, 0.03}, warm = {2, 0.01}},
     bad = {},
     v = {{said = "The grill, a flame, and then the whole arm.", look = "The forearm is red and full of blisters.", told = "It burns, it burns. My sister wanted to put butter on it.", from = {62, 80}},
          {said = "Only a bit of hot oil.", look = "Both hands and the chest: that is a lot of skin.", told = "The pan slipped. I wanted to catch it.", from = {52, 66}, sink = 0.15, hospital = "must"}}},
    {id = "head", name = "A head injury", pose = "sit", hospital = "must", urgent = true, sink = 0.13, cap = 74, like = {"drunk", "stroke"},
     low = {pulse = 46, up = 195, low = 105, breath = 7, oxy = 90}, neuro = "One pupil is larger than the other. They do not know what day it is.",
     good = {head = {8, 0.06}, up = {4, 0.03}, press = {3, 0.02}, oxygen = {3, 0.02}, calm = {2, 0.01}},
     bad = {aspirin = {9, "It thins the blood, and it may be bleeding inside."}, side = {4, "The neck moves with it. It should be held still."}},
     v = {{said = "They fell off the bike, but they say that they are fine.", look = "A bump above the ear, no helmet. They ask the same question twice.", told = "I am fine. What happened? I am fine. What happened?", from = {60, 75}},
          {said = "A drunk fell over and sleeps it off.", look = "They do smell of alcohol. But there is blood in the hair.", told = "They mumble and want to sleep.", from = {50, 64}, sink = 0.17, drugs = true}}},
    {id = "drunk", name = "Too much alcohol", pose = "wall", hospital = "no", drugs = true, sink = 0.05, cap = 88, like = {"sugar", "head"}, alone = true,
     low = {pulse = 105, breath = 8, oxy = 90, temp = 33.6, sugar = 74}, neuro = "They sway and slur, but both sides are equally strong.",
     good = {side = {8, 0.05}, warm = {6, 0.04}, drip = {5, 0.03}, calm = {4, 0.02}},
     bad = {flat = {8, "They are sick, and on their back that is dangerous."}},
     v = {{said = "A heart attack! They fell over in front of the bar!", look = "They smell of rum. No wound anywhere.", told = "I love you. You are a good person. I love you.", from = {66, 82}, temper = "angry"},
          {said = "Somebody lies there and does not wake up.", look = "They smell of alcohol. They grumble when you pinch them. The skin is cold.", told = "They mumble something about a taxi.", awake = false, from = {48, 62}, sink = 0.10, hospital = "better"}}},
    {id = "panic", name = "A panic attack", pose = "stressed", hospital = "no", sink = 0.04, cap = 98, like = {"heart", "asthma"},
     low = {pulse = 155, up = 165, low = 95, breath = 46, oxy = 99}, ecg = "Fast, but regular: this is no heart attack.",
     good = {calm = {14, 0.55}, up = {3, 0.03}, cool = {2, 0.02}},
     bad = {pen = {14, "The heart was racing already."}, flat = {2, "Lying down frightens them even more."}},
     v = {{said = "I think I am having a heart attack.", look = "They breathe very fast. No sweat, good colour.", told = "My fingers tingle. I am dying, am I not?", from = {60, 80}},
          {said = "Somebody cannot get out of their car. They just sit there and gasp.", look = "Wide eyes, fast breath, the hands are cramped.", told = "The bridge. I cannot drive over the bridge.", from = {55, 72}}}},
  }
  C.by = {}
  for _, k in ipairs(C.list) do C.by[k.id] = k end

  -- What you can do. time in seconds; bag: it comes out of the bag. The word in done is what you did.
  C.acts = {
    calm = {text = "Talk to them, breathe with them", time = 5, done = "You talk quietly and breathe with them."},
    up = {text = "Raise the upper body", time = 3, done = "They sit, their back against something.", pose = "wall"},
    flat = {text = "Lay them flat, legs up", time = 3, done = "They lie flat, the legs up.", pose = "lie"},
    side = {text = "Recovery position", time = 4, done = "They lie on their side, the airway is free.", pose = "out_cold"},
    head = {text = "Hold the head still", time = 5, done = "Head and neck lie still now."},
    cpr = {text = "Heart massage", time = 6, done = "You press, hard and fast."},
    cool = {text = "Shade and cool water", time = 6, done = "You cool them with water."},
    warm = {text = "A blanket", time = 3, done = "The blanket keeps them warm."},
    press = {text = "Press on the wound, bandage it", time = 5, bag = 6, done = "The bandage is tight."},
    tourniquet = {text = "Tie the limb off above the wound", time = 4, bag = 2, done = "The strap is tight. You write the time on it."},
    splint = {text = "Put on a splint", time = 6, bag = 2, done = "The leg lies still in the splint."},
    oxygen = {text = "Oxygen through a mask", time = 3, bag = 4, done = "The mask is on."},
    sugar = {text = "Sugar to drink", time = 4, bag = 3, done = "They drink it."},
    drip = {text = "Put in a drip", time = 7, bag = 4, done = "The drip runs."},
    spray = {text = "Asthma spray", time = 4, bag = 3, done = "They breathe the spray in."},
    pen = {text = "Adrenaline pen", time = 3, bag = 2, done = "The pen clicks, into the thigh."},
    naloxone = {text = "Naloxone, works against opioids", time = 4, bag = 2, done = "You give the spray into the nose."},
    aspirin = {text = "Aspirin to chew", time = 3, bag = 4, done = "They chew it."},
  }
  C.groups = {
    hands = {"calm", "up", "flat", "side", "head", "cpr"},
    wounds = {"press", "tourniquet", "splint", "cool", "warm"},
    medicine = {"oxygen", "sugar", "drip", "spray", "pen", "naloxone", "aspirin"},
    measure = {"pulse", "breath", "bloodsugar", "temp", "ecg", "neuro"},
  }
  C.looks = {
    look = {text = "Look at them from head to toe", time = 3}, told = {text = "Ask what happened", time = 3},
    pulse = {text = "Pulse and blood pressure", time = 4}, breath = {text = "Breathing and oxygen", time = 3}, bloodsugar = {text = "Blood sugar", time = 3},
    temp = {text = "Temperature", time = 3}, ecg = {text = "Heart trace", time = 6}, neuro = {text = "Face, arms, speech, pupils", time = 4},
  }

  -- o: only = {ids}, drugs = false leaves out alcohol and drugs, id: this one, kind: 1 or 2
  function C.new(p)
    p = p or {}
    local list = {}
    for _, k in ipairs(C.list) do
      local fits = not p.only
      for _, id in ipairs(p.only or {}) do fits = fits or id == k.id end
      if p.id and k.id ~= p.id then fits = false end
      if fits and (p.drugs ~= false or not k.drugs) then list[#list + 1] = k end
    end
    local k = list[rand(1, #list)]
    local kinds = {}
    for _, v in ipairs(k.v) do if p.drugs ~= false or not v.drugs then kinds[#kinds + 1] = v end end
    local v = kinds[p.kind or rand(1, #kinds)]
    local q = {case = k, id = k.id, name = k.name, said = v.said, condition = rand(v.from[1], v.from[2]), sink = v.sink or k.sink, slow = 0, seen = {}, done = {}, gave = {}, bads = 0, goods = 0,
               hospital = v.hospital or k.hospital, awake = v.awake ~= false and k.awake ~= false, look = v.look, told = v.told, stops = v.stops, temper = v.temper}
    q.first, q.pose = q.condition, not q.awake and "out_cold" or k.pose
    return q
  end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  function C.rate(q)                              -- a second; above 0 they get better
    if q.arrest then return -0.45 end
    local r = q.slow - q.sink
    if r > 0 and q.condition >= q.case.cap then return 0 end
    return r
  end
  function C.step(q, s, least)                    -- -> "arrest" when the heart stops now
    if q.lost then return end
    local r = C.rate(q)
    q.condition = math.max(least or 0, r > 0 and math.max(q.condition, math.min(q.case.cap, q.condition + r * s)) or q.condition + r * s)
    if q.condition < 30 and q.case.id ~= "panic" then q.awake = false elseif q.condition > 45 and not q.arrest and q.id ~= "overdose" then q.awake = true end
    if q.condition > 60 then q.awake = true end
    if not q.arrest and q.condition <= 14 then q.arrest, q.rounds, q.awake = true, 0, false return "arrest" end
    if q.arrest and q.condition <= 0 then q.lost = true end
  end
  function C.words(q)
    local c = q.condition
    if q.arrest then return "No heartbeat" end
    return c >= 80 and "Doing well" or c >= 60 and "Holding on" or c >= 40 and "Weak" or c >= 22 and "Very weak" or "In danger of death"
  end
  function C.trend(q) local r = C.rate(q) return r > 0.03 and "getting better" or r < -0.03 and "getting worse" or "stable" end

  -- ---------------------------------------------------------------- the vital signs follow the condition
  function C.value(q, key)
    if q.arrest then return ({pulse = 0, up = 0, low = 0, breath = 0, oxy = 55})[key] or OK[key] end
    local bad, f = q.case.low[key] or OK[key], (q.condition / 100) ^ 2
    return bad + (OK[key] - bad) * f
  end
  local function whole(v) return math.floor(v + 0.5) end
  local function judge(v, from, to, low, high) return v < from and low or v > to and high or "That is normal." end
  function C.temperature(t)
    if vh.units() == "imperial" then return string.format("%.1f °F", t * 1.8 + 32) end
    return string.format("%.1f °C", t)
  end
  local READ = {
    pulse = function(q)
      if q.arrest then return "No pulse." end
      local p, u = whole(C.value(q, "pulse")), whole(C.value(q, "up"))
      return string.format("Pulse %d, blood pressure %d over %d. ", p, u, whole(C.value(q, "low"))) .. (u < 95 and "The pressure is too low." or u > 160 and "The pressure is much too high." or judge(p, 55, 105, "The pulse is too slow.", "The pulse is too fast."))
    end,
    breath = function(q)
      if q.arrest then return "No breath to feel." end
      local x, b = whole(C.value(q, "oxy")), whole(C.value(q, "breath"))
      return string.format("Oxygen %d %%, %d breaths a minute. ", x, b) .. (x < 94 and "They get too little oxygen." or judge(b, 9, 22, "They breathe too slowly.", "They breathe too fast."))
    end,
    bloodsugar = function(q) local v = whole(C.value(q, "sugar")) return string.format("Blood sugar %d mg/dL. ", v) .. judge(v, 70, 180, "That is much too low.", "That is too high.") end,
    temp = function(q) local v = C.value(q, "temp") return "Temperature " .. C.temperature(v) .. ". " .. judge(v, 35.7, 38.2, "They are too cold.", "They are much too hot.") end,
    ecg = function(q) return q.arrest and "The line is flat: no heartbeat." or q.case.ecg or "The heart trace is regular." end,
    neuro = function(q) return q.arrest and "The pupils do not react." or not q.awake and not q.case.neuro and "They do not answer, but both pupils are equal." or q.case.neuro or EVEN end,
    look = function(q) return q.arrest and "They do not move and do not breathe." or q.look end,
    told = function(q) return not q.awake and not q.told:find("say", 1, true) and "They do not answer." or q.told end,
  }
  function C.look(q, id) q.seen[id] = true return READ[id](q) end
  function C.monitor(q)                           -- what is on the finger and the arm stays on
    local t = {}
    if q.seen.pulse then t[#t + 1] = "Pulse " .. whole(C.value(q, "pulse")) end
    if q.seen.breath then t[#t + 1] = "O2 " .. whole(C.value(q, "oxy")) .. " %" end
    return #t > 0 and table.concat(t, " · ") or nil
  end

  -- ---------------------------------------------------------------- what you do -> what is said, "good", "bad" or "none"
  function C.act(q, id)
    local a, k = C.acts[id], q.case
    if id == "cpr" then
      if not q.arrest then q.bads = q.bads + 1 q.condition = math.max(1, q.condition - 8) q.wrong = q.wrong or id return "Their heart beats. That only hurts them.", "bad" end
      q.rounds, q.condition = q.rounds + 1, q.condition + 7
      if q.rounds >= 3 then
        q.arrest, q.condition, q.back = false, math.max(30, q.condition), true
        q.goods = q.goods + 1
        return "A pulse! It is weak, but it is there.", "good"
      end
      return a.done .. " Nothing yet. Go on.", "good"
    end
    if q.arrest then return "Without a heartbeat only heart massage helps now.", "none" end
    local swallow = (id == "sugar" or id == "aspirin") and not q.awake
    q.gave[id] = true
    if swallow then q.bads = q.bads + 1 q.wrong = q.wrong or id q.condition = math.max(1, q.condition - 8) return "They are not awake and cannot swallow. It goes down the wrong way.", "bad" end
    local bad = k.bad[id]
    if bad then q.bads = q.bads + 1 q.wrong = q.wrong or id q.condition = math.max(1, q.condition - bad[1]) return a.done .. " " .. bad[2], "bad" end
    local good = k.good[id]
    if not good then return a.done .. " It changes nothing.", "none" end
    if q.done[id] then return "That is done already.", "none" end
    q.done[id], q.goods = true, q.goods + 1
    q.condition, q.slow = math.max(q.condition, math.min(k.cap, q.condition + good[1])), q.slow + good[2]
    if id == "naloxone" or id == "sugar" or id == "drip" and q.id == "sugar" then q.awake = true end
    return a.done .. " " .. (good[1] >= 12 and "That helps a lot." or good[1] >= 4 and "That helps." or "It helps a little."), "good"
  end
  -- What the doctor could take it for: the right one and two like it, always in the order of the list
  function C.like(q)
    local ids = {[q.id] = true}
    for _, id in ipairs(q.case.like) do ids[id] = true end
    local t = {}
    for _, k in ipairs(C.list) do if ids[k.id] then t[#t + 1] = {id = k.id, text = k.name} end end
    return t
  end
  function C.helped(q) return q.goods > 0 and C.rate(q) > -0.08 end
  C.clamp = clamp
  return C
end
