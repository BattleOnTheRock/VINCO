-- Neighbours, what happens between you: at most one new thing a day, by letter, or at the door when you are at home. Loaded by main.lua.
--   noise    yours (a late party, shots) or theirs
--   car      somebody's car before your drive
--   parcel   theirs came to you, or yours to them
--   lend     money that comes back, late or not at all, and tools that come back broken: what is left goes to small claims
--   plants   be at home within two days
--   fight    two of them against each other, and you in the middle
--   quarrel  somebody who has had enough of you: say sorry, let somebody mediate, or meet in court
-- Every one has a way out on the phone, an answer that costs something, and somebody who remembers it. Nobody cares: it ends by itself.
-- H: {S, L, F, my = fn, save = fn, say = fn, log = fn, pay = fn, give = fn, rule = fn, changed = fn}

return function(vh, H)
  local S, L, F, M = H.S, H.L, H.F, {}
  local MOST = 3                                  -- open at a time
  local ALL = {}
  local function my() return H.my() end
  local function person(m) return F.find(m.k, m.name) end
  local function find(id) for i, m in ipairs(my().matters) do if m.id == id then return m, i end end end
  M.find = find
  local function close(m)
    local _, i = find(m.id)
    if i then table.remove(my().matters, i) end
    L.drop(m.id)
    H.save()
    H.changed()
  end
  local function first(p) return p.name:match("^%S+") end
  local function done(m, by, log, words)          -- the end of it: what they think, what they remember, what you read
    local p = person(m)
    close(m)
    if p and by ~= 0 then F.change(p, by, log) end
    if words then H.say(words) end
    H.changed()
  end
  local function letter(m)                        -- the same words and answers as at the door
    local d, p = ALL[m.what], person(m)
    if not d or not p then return end
    local answers = {}
    for i, o in ipairs(M.options(m)) do if i <= 3 and not o.why and not o.here then answers[#answers + 1] = {id = o.id, text = o.text .. (o.price and ", $" .. S.cost(o.price) or "")} end end
    L.send{id = m.id, sender = p.name, subject = d.subject, text = d.text(p, m), due = m.due, answers = answers, app = "phone.docs", path = H.PATH}
  end
  function M.options(m)                           -- the ones that fit now
    local d, list = ALL[m.what], {}
    for _, o in ipairs(d and d.options or {}) do if not o.when or o.when(m) then list[#list + 1] = o end end
    return list
  end
  function M.open(what, p, more)                  -- -> the matter, or nil
    local list = my().matters
    if #list >= MOST or not p then return nil end
    for _, m in ipairs(list) do if m.name == p.name and m.k == p.k then return nil end end
    local d = ALL[what]
    local m = {id = what .. ":" .. S.day() .. ":" .. p.i, what = what, k = p.k, name = p.name, due = S.day() + d.days}
    for k, v in pairs(more or {}) do m[k] = v end
    if find(m.id) then return nil end
    list[#list + 1] = m
    H.save()
    letter(m)
    H.log("%s with %s at %s", what, p.name, p.k)
    H.changed()
    return m
  end
  function M.act(m, id, here)                     -- here: said to their face, which counts a little more
    local d, p = ALL[m.what], person(m)
    if not d or not p or not find(m.id) then return end
    for _, o in ipairs(M.options(m)) do
      if o.id == id then
        if o.price and not H.pay(S.cost(o.price), o.pays or "a neighbour") then return H.say("you do not have $" .. S.cost(o.price)) end
        return o.go(m, p, here and 1.5 or 1)
      end
    end
  end
  local function tow(at, text) vh.emit("service_ask", {id = "neighbours-tow", from = H.ID, kind = "tow", at = at, text = text}) vh.after(60000, function() vh.emit("service_done", {id = "neighbours-tow"}) end) end
  local function home(m) return F.homes[m.k] end

  local SAYS = {time = "Take two more days", remind = "I need it back today", court = "Then we meet in court"}
  local function owing(m, p, text, ids)           -- the letter about money that did not come back
    local answers = {}
    for i, id in ipairs(ids) do answers[i] = {id = id, text = SAYS[id]} end
    L.send{id = m.id, sender = p.name, subject = "About the $" .. m.sum, text = text, due = m.due, answers = answers, app = "phone.docs", path = H.PATH}
    H.changed()
  end

  ALL.noise = {subject = "Last night", days = 2,
    text = function(p, m) return (m.shots and "Those were shots, at your house. My children were in the garden." or "Your music was in my bedroom until morning.") .. " I would like to hear what you say to it." end,
    options = {
      {id = "sorry", text = "I am sorry. It won't happen again", go = function(m, p, k) done(m, 5 * k, "you said sorry for the noise", first(p) .. " nods. That was all they wanted") end},
      {id = "cake", text = "Send a cake", price = 20, pays = "a cake for a neighbour", go = function(m, p) done(m, 10, "a cake after the noise", first(p) .. " likes the cake") end},
      {id = "rude", text = "It is my house", go = function(m, p) done(m, -12, "you did not care about the noise", first(p) .. " will not forget that") end}},
    late = function(m) done(m, -6, "no answer after the noise") end}
  ALL.loud = {subject = "About the party next door", days = 1,
    text = function(p) return "You have heard it, I suppose. It is my cousin's birthday, and it may get late. I hope that is all right?" end,
    options = {
      {id = "fine", text = "Enjoy it", go = function(m, p, k) done(m, 6 * k, "you let them have their party", first(p) .. " owes you a quiet night") end},
      {id = "ten", text = "Until midnight, please", go = function(m, p) if F.trust(p) >= 40 then done(m, 2, "quiet at midnight, as you asked", "at midnight it is quiet") else done(m, -3, "you asked them to be quiet", "it goes on until two") end end},
      {id = "police", text = "I call the police", go = function(m, p)
          local h = home(m)
          if h then vh.emit("service_ask", {id = "neighbours-noise", from = H.ID, kind = "patrol", at = {x = h.x, y = h.y, z = h.z}, text = "Noise"}) end
          done(m, -18, "you sent them the police", "it is quiet now, and " .. first(p) .. " knows who called")
        end}},
    late = function(m) done(m, 1, "you did not mind the music") end}
  ALL.car = {subject = "The car before your drive", days = 1,
    text = function(p) return "The green one before your drive belongs to my visitor. They went for a walk with the key in their pocket. Is it very much in your way?" end,
    options = {
      {id = "wait", text = "It can wait until tonight", go = function(m, p, k) done(m, 7 * k, "you let the car stand", first(p) .. " brings you a beer for it") end},
      {id = "now", text = "It has to go now", go = function(m, p) done(m, -2, "their visitor had to move the car", "ten minutes later it is gone") end},
      {id = "tow", text = "Have it towed", price = 60, pays = "a tow truck", go = function(m, p)
          local h = home(m)
          if h then tow({x = h.x, y = h.y, z = h.z}, "A car before the drive") end
          done(m, -16, "you had their visitor's car towed", "the drive is free. " .. first(p) .. " pays $200 to get the car back")
        end}},
    late = function(m) done(m, 2, "their visitor's car did not bother you") end}
  ALL.parcel = {subject = "I have a parcel for you", days = 3,
    text = function(p) return "They rang at your door and you were out, so it is with me. Come by when you are at home, or I put it on your step, but then I cannot promise anything." end,
    options = {
      {id = "come", text = "I pick it up", here = true, go = function(m, p, k) done(m, 4 * k, "you picked up your parcel", first(p) .. " gives you the parcel") M.parcel(1) end},
      {id = "step", text = "Put it on the step", go = function(m, p) done(m, 0) if math.random(100) <= 70 then M.parcel(0.7) else H.say("somebody was faster: the step is empty") end end}},
    late = function(m) done(m, -4, "your parcel stood in their hall for days", "your parcel went back to the sender") end}
  ALL.theirs = {subject = "Did my parcel come to you?", days = 3,
    text = function(p) return "They write that somebody at your address took it. It is a small brown box, and I have waited three weeks for it." end,
    options = {
      {id = "bring", text = "I bring it over", here = true, go = function(m, p, k) done(m, 8 * k, "you kept their parcel safe", first(p) .. " is very glad about it") end},
      {id = "fetch", text = "It is at my door, fetch it", go = function(m, p) done(m, 3, "they fetched their parcel at your door", first(p) .. " has fetched the parcel") end},
      {id = "keep", text = "What parcel?", go = function(m, p)
          H.give(S.wage(60), "a parcel that was not yours", "dirty")
          if math.random(100) <= 50 then done(m, -25, "you kept their parcel, and they know it", "$" .. S.wage(60) .. " worth of tea cups. The carrier told " .. first(p) .. " whose name is on the list") S.deed("theft", {points = -2, seen = "witness", who = p.name})
          else done(m, 0, nil, "$" .. S.wage(60) .. " worth of tea cups. " .. first(p) .. " believes you, for now") end
        end}},
    late = function(m) done(m, -8, "you did not say a word about their parcel") end}
  ALL.lend = {subject = "I hate to ask", days = 2,
    text = function(p, m) return "The car broke down and my wage comes in four days. Could you lend me $" .. m.sum .. "? You get it back, every dollar." end,
    options = {
      {id = "yes", text = "Lend it", when = function(m) return m.lent == nil end, go = function(m, p, k)
          if not H.pay(m.sum, "lent to a neighbour", true) then return H.say("you do not have $" .. m.sum) end
          F.change(p, 8 * k, "you lent them $" .. m.sum)
          m.lent, m.due = S.day(), S.day() + 4
          L.drop(m.id)
          H.save()
          H.say(first(p) .. " has the money. It comes back in four days, they say")
          H.changed()
        end},
      {id = "no", text = "I am short myself", when = function(m) return m.lent == nil end, go = function(m) done(m, -2, "you did not lend them anything", "they understand. More or less") end},
      {id = "time", text = "Take two more days", when = function(m) return m.owes == true end, go = function(m, p, k)
          m.owes, m.said, m.due, m.asked = nil, nil, S.day() + 2, (m.asked or 0) + 1
          F.change(p, 4 * k, "you gave them time for the money")
          L.drop(m.id) H.save() H.say(first(p) .. " is glad about it") H.changed()
        end},
      {id = "remind", text = "I need it back today", when = function(m) return m.owes == true and not m.said end, go = function(m, p)
          if math.random(100) <= 30 + F.trust(p) * 0.4 then H.give(m.sum, "what you had lent") return done(m, -3, "you asked for your money", first(p) .. " pays you $" .. m.sum .. ", without a word") end
          m.due, m.said = S.day() + 1, true
          F.change(p, -5, "you asked for your money")
          H.save() H.say(first(p) .. " has nothing. Give them time, or take it to the small claims court")
          owing(m, p, "I have looked everywhere. There is nothing today. I can only ask you once more.", {"time", "court"})
        end},
      {id = "court", text = "Then we meet in court", when = function(m) return m.owes == true end, go = function(m, p) M.sue(m, p, "money you lent to " .. p.name, m.sum, 55) end}},
    late = function(m, p)
      if m.owes then H.say(first(p) .. " still owes you $" .. m.sum .. ", and nobody talks about it any more") return done(m, -4, "they never paid you back") end
      if not m.lent then return done(m, -1, "no answer when they asked for money") end
      if math.random(100) <= 40 + F.trust(p) * 0.5 + (m.asked or 0) * 10 then H.give(m.sum, "what you had lent") return done(m, 5, "they paid you back", first(p) .. " pays you back: $" .. m.sum) end
      m.owes, m.due = true, S.day() + 3
      H.save()
      owing(m, p, "I know what I said. It is not there yet, and I am ashamed enough. What do we do?", {"time", "remind", "court"})
    end}
  ALL.tool = {subject = "Your ladder", days = 3,
    text = function(p, m) return "The ladder you lent me last week: it is broken. The third step, and then all of them. It was old, was it not?" end,
    options = {
      {id = "fine", text = "It was old. Forget it", go = function(m, p, k) done(m, 9 * k, "you forgave them the ladder", first(p) .. " mows your lawn on Sunday") end},
      {id = "half", text = "Pay me half of it", go = function(m, p) if math.random(100) <= 35 + F.trust(p) * 0.5 then H.give(m.sum // 2, "half of a ladder") done(m, -1, "they paid half of the ladder", first(p) .. " pays $" .. m.sum // 2) else done(m, -8, "you wanted money for the ladder", first(p) .. " says it was broken before") end end},
      {id = "court", text = "All of it, or we meet in court", go = function(m, p) M.sue(m, p, "a ladder that came back broken", m.sum, 40) end}},
    late = function(m) done(m, 0) end}
  ALL.plants = {subject = "A small favour", days = 2,
    text = function(p) return "I am away for two days, and the tomatoes need water once. The can stands by the door. You only have to be at home for a minute." end,
    options = {
      {id = "yes", text = "I look after them", when = function(m) return not m.said end, go = function(m, p)
          m.said = true L.drop(m.id) H.save() H.say("be at home once before " .. (m.due - S.day() < 1 and "tonight" or "the day after tomorrow") .. ", then they are watered") H.changed()
        end},
      {id = "no", text = "Ask somebody else", when = function(m) return not m.said end, go = function(m) done(m, -2, "you had no time for the tomatoes") end},
      {id = "boy", text = "Pay a boy to do it", price = 10, pays = "somebody who waters plants", go = function(m, p) done(m, 4, "somebody watered their tomatoes for you", "the boy did it. " .. first(p) .. " will hear it from him") end}},
    late = function(m, p) if m.said then done(m, -9, "their tomatoes died, and you had promised", first(p) .. " is back. The tomatoes are not") else done(m, 0) end end}
  ALL.fight = {subject = "You have to hear this", days = 3,
    text = function(p, m) return m.other .. " planted a hedge on my side of the fence. On my side! You know us both. Who is right?" end,
    options = {
      {id = "you", text = "You are right", go = function(m, p, k) done(m, 9 * k, "you took their side", first(p) .. " tells everybody that you said so") M.other(m, -10, "you took the other side") end},
      {id = "them", text = "It is only a hedge", go = function(m, p) done(m, -7, "you took the other side", first(p) .. " had expected more of you") M.other(m, 7, "you spoke for them") end},
      {id = "both", text = "Come over, both of you", price = 15, pays = "coffee for two neighbours", go = function(m, p, k)
          local good = math.random(100) <= 45 + F.mean(m.k) * 0.4
          done(m, good and 6 * k or -2, good and "you made peace about the hedge" or "the coffee about the hedge went wrong", good and "three cups of coffee, and the hedge stays" or "it got loud, and the coffee got cold")
          M.other(m, good and 8 or -2, good and "you made peace about the hedge" or "the coffee about the hedge went wrong")
        end}},
    late = function(m) done(m, 0) end}
  ALL.quarrel = {subject = "I have had enough", days = 3,
    text = function(p) return "The noise, the cars, and never a word. I have written everything down, and I know a lawyer. This is the last letter without one." end,
    options = {
      {id = "sorry", text = "I am sorry. Let us start again", go = function(m, p, k)
          if p.temper.id == "proud" and k == 1 then m.tried = true H.save() return H.say(first(p) .. " wants to hear that to their face, or from a mediator") end
          if math.random(100) <= 55 + (k > 1 and 25 or 0) then done(m, 22, "you settled the quarrel", first(p) .. " takes your hand. It is over") else done(m, 6, "you said sorry, too late", first(p) .. " puts the pen away. For now") end
        end},
      {id = "mediator", text = "Pay a mediator", price = 80, pays = "a mediator", go = function(m, p) done(m, math.max(24, 45 - F.trust(p)), "a mediator settled the quarrel", "an hour at one table, and it is over. " .. first(p) .. " even laughed once") end},
      {id = "court", text = "See you in court", go = function(m, p) done(m, -6, "you wanted to see them in court") M.sued(p) end}},
    late = function(m, p) done(m, -4, "you did not answer their last letter") M.sued(p) end}
  M.ALL = ALL

  -- ---------------------------------------------------------------- what follows
  function M.other(m, by, text) local q = F.find(m.k, m.other) if q then F.change(q, by, text) end end
  function M.parcel(part)                         -- what was in it
    local sum = math.max(5, math.floor(S.wage(math.random(20, 90)) * part))
    H.give(sum, "sold what was in a parcel")
    H.say("in the parcel: something you ordered long ago. It is worth $" .. sum .. " to somebody else")
  end
  function M.sue(m, p, about, sum, proof)
    local h = home(m)
    local id = "n:" .. m.id
    if L.claim{id = id, against = p.name, about = about, sum = sum, proof = proof, kind = "neighbour", at = h and {x = h.x, y = h.y, z = h.z} or nil} then
      my().claims[id] = {k = m.k, name = p.name, mine = true}
      return done(m, -20, "you took them to court", "the claim is on its way to the court")
    end
    H.give(math.max(1, sum // 2), "a neighbour")  -- nobody looks after small claims: they settle it over the fence
    done(m, -10, "you argued about money over the fence", first(p) .. " pays half of it, to have peace")
  end
  function M.sued(p)
    local my, h, bad = my(), F.homes[p.k], 0
    for _, e in ipairs(F.of(p).log) do if (tonumber(e.by) or 0) < 0 then bad = bad + 1 end end
    local id = "q:" .. S.day() .. ":" .. p.i
    local sum = S.cost(120 + 60 * bad)
    my.quiet = my.quiet or {}
    my.quiet[p.k .. "|" .. p.name] = S.day() + 10
    if L.claim{id = id, by = p.name, about = "noise and trouble around your home", sum = sum, proof = 25 + 12 * bad, kind = "neighbour", at = h and {x = h.x, y = h.y, z = h.z} or nil} then my.claims[id] = {k = p.k, name = p.name, mine = false}
    else H.say(p.name .. " does not greet you any more") end
    H.save()
  end
  function M.ended(v)                             -- "claim_done": they, too, know how it ended
    local c = my().claims[tostring(v.id)]
    if not c then return end
    my().claims[tostring(v.id)] = nil
    local p = F.find(c.k, c.name)
    if p then
      if v.why == "you let it be" then F.change(p, 8, "you took the claim back")
      elseif v.why and (v.why:find("middle") or v.why:find("door") or v.why:find("half")) then F.change(p, 6, "you met half way, before the judge")
      else F.change(p, v.won and -6 or 3, v.won and "the court was on your side" or "the court was on their side") end
    end
    H.save()
    H.changed()
  end

  -- ---------------------------------------------------------------- the days
  local WHAT = {{"loud", 3}, {"car", 3}, {"parcel", 3}, {"theirs", 2}, {"lend", 2}, {"tool", 2}, {"plants", 3}, {"fight", 2}}
  M.WHAT = WHAT
  function M.new(k, only)                         -- something happens at this home. only: this one
    local people = {}
    for _, p in ipairs(F.at(k)) do if not p.theirs then people[#people + 1] = p end end      -- the two of Home and sleep have their own asks
    if #people == 0 then return nil end
    local worst
    for _, p in ipairs(people) do
      local wait = (my().quiet or {})[k .. "|" .. p.name]
      if F.trust(p) < 20 and (not wait or S.day() >= wait) and (not worst or F.trust(p) < F.trust(worst)) then worst = p end
    end
    if worst and not only then return M.open("quarrel", worst) end
    local all = 0
    for _, w in ipairs(WHAT) do all = all + (w[1] == my().last and 0 or H.rule("quiet") and w[1] == "loud" and 0 or w[2]) end
    local roll, what = math.random(all), only
    for _, w in ipairs(WHAT) do
      local v = w[1] == my().last and 0 or H.rule("quiet") and w[1] == "loud" and 0 or w[2]
      if not what and v > 0 then roll = roll - v if roll <= 0 then what = w[1] end end
    end
    local p = people[math.random(#people)]
    local more
    if what == "lend" then more = {sum = S.cost(math.random(4, 15) * 10)} elseif what == "tool" then more = {sum = S.cost(math.random(5, 14) * 10)}
    elseif what == "fight" then
      if #people < 2 then return nil end
      local q = p
      while q == p do q = people[math.random(#people)] end
      more = {other = q.name}
    end
    local m = M.open(what, p, more)
    if m then my().last = what H.save() end
    return m
  end
  function M.tick(at)                             -- once a second. at: the home you stand at, or nil
    local today = S.day()
    for i = #my().matters, 1, -1 do
      local m = my().matters[i]
      local d, p = m and ALL[m.what], m and person(m)
      if m and (not d or not p) then               -- the home is sold, or they moved: what you lent them comes back first
        if m.lent and tonumber(m.sum) then H.give(m.sum, "what you had lent") H.say(tostring(m.name or "your neighbour") .. " pays you back before you part: $" .. m.sum) end
        close(m)
      elseif m and m.what == "plants" and m.said and at == m.k then done(m, 12, "you watered their tomatoes", "the tomatoes have water. " .. first(p) .. " will be glad")
      elseif m and today > m.due then d.late(m, p) end
    end
  end
  function M.earlier() for _, m in ipairs(my().matters) do m.due = math.min(m.due, S.day() + 5) end end
  function M.died(p)                              -- what was open between you ends with them, and so does what you lent them
    for i = #my().matters, 1, -1 do
      local m = my().matters[i]
      if m.k == p.k and m.name == p.name then
        if m.lent and tonumber(m.sum) then H.say("the $" .. m.sum .. " you lent " .. p.name .. " are gone with them") end
        close(m)
      end
    end
  end
  function M.with(p) for _, m in ipairs(my().matters) do if m.k == p.k and m.name == p.name then return m end end end
  function M.text(m) local d, p = ALL[m.what], person(m) return d and p and (m.owes and "I know what I said about the $" .. m.sum .. ". It is not there yet" or m.lent and "The money comes, I promise" or m.said and "Do you still think of my tomatoes?" or d.text(p, m)) or "" end
  return M
end
