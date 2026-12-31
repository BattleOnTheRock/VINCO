-- Outdoors, hunting: off until the switch "Hunting has rules" is on. Then the rangers of Leonida look after the animals:
--   a licence    class J of Gun permits (event "gun_law"); without that part the course of the rangers is enough (course.lua)
--   seasons      they go round in four weeks of the game: X.GAME says from which to which day, and how many a day. The numbers are ours
--   protected    every kind that is not in X.GAME. Never open, whatever the licence says
--   places       not in a park, not within 60 m of a road, not near houses and shops; at night only what comes at night
--   who did it   the game is not asked to be right: a kill counts only when it names you as the source and you had fired just before, or when
--                you were aiming at this animal, hit it and fired within four seconds. Everything else is unclear. An unclear one is written
--                down for nobody; "That one was mine" on the phone is for you to press. A car, a fight and a mission never count
--   a ranger     two of them, each with an area. They come at most once a day, look at the licence and into the bag, and remember you
--   the bag      meat to cook at the camp, to share, to take home or to sell to a kitchen; the best antlers go on the board
-- Events: "hunt_ask" -> "hunt" {licence, season, taken}; "offence", "bill", "licence_set" when a ranger finds something. Log: "outdoors: animal".

return function(vh, H)
  local S, n, A, X = H.S, H.n, H.A, {}
  local CYCLE = 28
  -- word -> first and last day of the season in the cycle, how many a day, portions of meat, what a kitchen pays for one, does the head go on the board
  X.GAME = {
    deer = {1, 16, 1, 5, 14, true}, boar = {1, 28, 2, 4, 11, true}, alligator = {8, 22, 1, 4, 16, true}, duck = {15, 28, 3, 1, 12}, rabbit = {1, 28, 3, 1, 9}, squirrel = {15, 28, 4, 1, 4},
    fox = {18, 28, 1, 0, 0}, bobcat = {18, 28, 1, 0, 0}, coyote = {1, 28, 2, 0, 0}, raccoon = {8, 28, 2, 0, 0}, opossum = {8, 28, 2, 0, 0}, armadillo = {8, 28, 2, 0, 0}, skunk = {8, 28, 2, 0, 0},
    python = {1, 28, 9, 0, 0}, iguana = {1, 28, 9, 1, 3},
  }
  local NIGHT = {alligator = true, boar = true, python = true, raccoon = true, opossum = true, coyote = true}
  local FINE = {protected = 600, licence = 250, closed = 180, place = 150, limit = 120, night = 120}
  local WHY = {protected = "It is protected", licence = "You have no hunting licence", closed = "It is not the season for it", place = "Nobody may hunt here", limit = "You have your number for today", night = "Not at night"}
  X.WHY, X.FINE = WHY, FINE
  local RANGERS = {{name = "Odell Price", model = {"s_m_x_aa_wildernessranger_00", "s_m_x_aa_parkranger_00"}}, {name = "Inez Calloway", model = {"s_f_x_aa_parkranger_00", "s_m_x_aa_parkranger_00"}}}
  X.RANGERS = RANGERS
  X.dice = math.random
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function money(v) return "$" .. whole(v) end
  local function on() return H.cfg().hunt == true end

  -- ---------------------------------------------------------------- who you are, and what is kept of you
  local who, my
  function X.my()
    local p = S.me()
    local key = p and vh.model_key(p)
    if key then
      key = string.format("%X", math.type(key) == "integer" and key or 0)
      if key ~= who then
        who = key
        my = vh.store.get("hunt_" .. who, nil)
        if type(my) ~= "table" then my = {} end
        X.forget()
      end
    end
    my = my or {}
    for _, k in ipairs({"taken", "sins", "meat", "heads", "rangers", "stamps", "fish"}) do if type(my[k]) ~= "table" then my[k] = {} end end
    return my
  end
  function X.save() if who then vh.store.set("hunt_" .. who, my) end end

  -- ---------------------------------------------------------------- the law
  local law, lawAt = nil, -1e9
  vh.on("gun_law", function(_, v)
    if type(v) ~= "table" then return end
    if v.off == true then law = nil return end
    law, lawAt = type(v.classes) == "table" and v.classes.hunting or nil, vh.ticks()
  end)
  function X.byLaw() return law ~= nil and vh.ticks() - lawAt < 60000 end
  function X.licence()                           -- "none", "valid" or "rests", and why
    if X.byLaw() then
      if law == "valid" or law == "rests" then return law end
      return "none", law == "expired" and "Class J has run out. Renew it: app Gun permits" or law == "applied" and "Class J is applied for, and not there yet" or "Apply for class J: app Gun permits"
    end
    if X.my().course then return "valid" end
    return "none", "Take the hunting course"
  end
  function X.cycle(day) day = (day or S.day()) return day % CYCLE + 1, day // CYCLE end
  function X.season(word, day)                   -- is it open, and how many days until that changes; nil: protected
    local g = X.GAME[word]
    if not g then return nil end
    local d = X.cycle(day)
    if d >= g[1] and d <= g[2] then return true, g[1] == 1 and g[2] == CYCLE and CYCLE or g[2] - d + 1 end
    return false, (g[1] - d) % CYCLE
  end
  local function today(word) local c = 0 for _, t in ipairs(X.my().taken) do if t.animal == word and t.day == S.day() then c = c + 1 end end return c end
  X.today = today
  function X.place(at)                           -- why nobody hunts here, or nil
    local park = H.park(at)
    if park then return "This is " .. park end
    local road = vh.road_near(at)
    if road and S.far(road, at) < 60 then return "A road is " .. whole(S.far(road, at)) .. " m away, it takes 60" end
    for _, s in ipairs(H.shops()) do if S.far(s, at) < 150 then return "Too close to " .. tostring(s.name) end end
  end
  function X.judge(word, at)                     -- everything that is wrong with taking this one here and now
    local bad = {}
    if not X.GAME[word] then return {"protected"} end
    if X.licence() ~= "valid" then bad[#bad + 1] = "licence" end
    if not X.season(word) then bad[#bad + 1] = "closed" elseif today(word) >= X.GAME[word][3] then bad[#bad + 1] = "limit" end
    if X.place(at) then bad[#bad + 1] = "place" end
    local h = S.hour()
    if (h >= 21 or h < 5) and not NIGHT[word] then bad[#bad + 1] = "night" end
    return bad
  end
  function X.tell()
    local season, taken = {}, {}
    for _, a in ipairs(A.list) do
      if X.GAME[a[1]] then local open, left = X.season(a[1]) season[#season + 1] = {animal = a[1], open = open, left = left} end
    end
    for _, t in ipairs(X.my().taken) do if S.day() - t.day < 7 then taken[#taken + 1] = {animal = t.animal, day = t.day} end end
    vh.emit("hunt", {from = "outdoors", on = on(), licence = X.licence(), season = season, taken = taken})
  end
  vh.on("hunt_ask", function() if on() then X.tell() end end)
  vh.on("docs_ask", function()                   -- the licence of the rangers' own course. With Gun permits it is a card of class J, and that part shows it
    if not on() or X.byLaw() or X.licence() ~= "valid" then return end
    vh.emit("docs", {from = "outdoors", list = {{id = "hunting", group = "ID and licences", name = "Hunting licence", sub = "valid", tone = "good", items = {{kind = "card", text = "Hunting licence", right = "valid", tone = "good",
      fields = {{"Good for", "Shotguns and hunting guns"}, {"State", "Leonida"}, {"Issued by", "Rangers of Leonida"}, {"Valid until", "never"}}}}}}})
  end)

  -- ---------------------------------------------------------------- what you carry
  function X.portions() local c = 0 for _, v in pairs(X.my().meat) do c = c + whole(v) end return c end
  function X.eat()                               -- a portion for the pan: what there is most of. Its name
    local best for word, c in pairs(X.my().meat) do if whole(c) > 0 and (not best or c > X.my().meat[best]) then best = word end end
    if not best then return nil end
    my.meat[best] = my.meat[best] > 1 and my.meat[best] - 1 or nil
    X.save()
    return X.name(best)
  end
  function X.name(word) for _, a in ipairs(A.list) do if a[1] == word then return a[2] end end return word end
  function X.home()                              -- into the kitchen of Needs
    local list = {}
    for word, c in pairs(X.my().meat) do if whole(c) > 0 then list[#list + 1] = {id = "meat", name = X.name(word), n = math.min(20, whole(c))} end end
    if #list == 0 then return "You have no meat" end
    if not (vh.has("better.running") and vh.better.running("needs") == true) then return "Switch on the part Needs, it keeps the kitchen" end      -- you keep it
    my.meat = {}
    X.save()
    vh.emit("groceries", {where = "home", list = list})
    H.say("the meat is in the kitchen")
  end
  function X.kitchen() local p = S.me() and S.pos(S.me()) for _, s in ipairs(H.shops()) do if p and (s.kind == "food" or s.kind == "bar") and S.far(s, p) < 40 then return s end end end
  function X.worth() local sum = 0 for word, c in pairs(X.my().meat) do sum = sum + (X.GAME[word] and X.GAME[word][5] or 0) * whole(c) end return math.min(1500, whole(S.wage(sum))) end
  function X.sellWhy()
    if X.portions() == 0 then return "You have no meat" end
    if not X.kitchen() then return "Go to a restaurant or a bar" end
    if X.licence() ~= "valid" then return "They want to see a licence first" end
  end
  function X.sell()
    local why = X.sellWhy()
    if why then return why end
    local sum, place = X.worth(), X.kitchen()
    if sum < 1 then return "Nobody pays for that" end
    local paid, why = vh.cash_add(sum)
    if not paid then return why and "The money could not be paid (" .. tostring(why) .. ")" or "The money could not be paid" end      -- you keep the game
    my.meat = {}
    X.save()
    vh.emit("income", {from = "outdoors", what = "Game for " .. tostring(place.name), sum = sum, kind = "sale"})
    H.say("the kitchen takes it all for " .. money(sum))
  end

  -- ---------------------------------------------------------------- an animal has died
  local watched, firedAt, firedFor = {}, -1e9, nil      -- [entity as a text] = {a, at, e}; the last shot, and the animal in the sights then
  local fresh                                    -- the last one: {a, at, e, clear, till, bad, prompt}
  local out = {day = nil, ms = 0, shots = 0}     -- today with a gun in the wild
  local visit
  function X.forget()
    if fresh and fresh.prompt then vh.note_close(fresh.prompt) end
    if fresh and fresh.panel then vh.note_close(fresh.panel) end
    fresh, watched, firedAt, firedFor = nil, {}, -1e9, nil
    if visit then local q = visit.q if visit.panel then vh.note_close(visit.panel) end visit = nil S.leave(q, "over") end
  end
  function X.fresh() return fresh end
  local EMPTY = {[0] = true, [0x5595784F] = true, [0xA2719263] = true, [vh.joaat("weapon_unarmed") & 0xFFFFFFFF] = true}
  local function gun(me) local k = vh.weapon(me) return math.type(k) == "integer" and not EMPTY[k & 0xFFFFFFFF] end
  function X.shot()                              -- five times a second
    if not on() then return end
    local me = S.me()
    if not me or S.car(me) or not gun(me) then return end
    if n("PED::IS_PED_SHOOTING", me) ~= true then return end
    local now = vh.ticks()
    if now - firedAt > 1000 then out.shots = out.shots + 1 end
    firedAt, firedFor = now, vh.aimed_entity(1500)
  end
  local function whose(w, me)                    -- "yours", "other" or "unclear"
    local now, source = vh.ticks(), n("PED::GET_PED_SOURCE_OF_DEATH", w.e)
    if source ~= nil and source ~= 0 and source ~= me then return "other" end
    if source == me and now - firedAt < 15000 then return "yours" end
    if now - firedAt < 4000 and firedFor == w.e and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", w.e, me, true, false) == true then return "yours" end
    return "unclear"
  end
  local function witness(at)                     -- somebody who saw it
    for _, p in ipairs(vh.nearby_people(80, 24)) do if n("PED::IS_PED_HUMAN", p) and S.alive(p) and S.far(S.pos(p), at) < 80 then return true end end
    return false
  end
  local function mark(w)                         -- how fine the head is, 1 to 5; the same animal always the same
    local name = tostring(vh.model_name(vh.model_key(w.e) or 0)):lower()
    if name:find("legendary", 1, true) then return 5 end
    return math.min(5, 1 + X.dice(0, 1) + X.dice(0, 1) + X.dice(0, 1) + (X.dice(100) <= 12 and 1 or 0))
  end
  local function write(kept)                     -- into your book; with a fault it is something a ranger can find
    local f = fresh
    if f.done then return end
    f.done = true
    if f.prompt then vh.note_close(f.prompt) f.prompt = nil end
    local g = X.GAME[f.a[1]]
    my.taken[#my.taken + 1] = {animal = f.a[1], day = S.day(), area = f.area, kept = kept or nil}
    while #my.taken > 60 do table.remove(my.taken, 1) end
    if #f.bad > 0 then
      my.sins[#my.sins + 1] = {animal = f.a[1], day = S.day(), area = f.area, why = f.bad, kept = kept or nil, seen = f.seen or nil}
      while #my.sins > 12 do table.remove(my.sins, 1) end
    end
    if kept and g then
      if g[4] > 0 then my.meat[f.a[1]] = math.min(20, whole(my.meat[f.a[1]]) + g[4]) end
      if g[6] and #f.bad == 0 then
        my.heads[#my.heads + 1] = {animal = f.a[1], mark = f.mark, day = S.day(), area = f.area}
        table.sort(my.heads, function(a, b) if a.mark ~= b.mark then return a.mark > b.mark end return a.day > b.day end)
        while #my.heads > 12 do table.remove(my.heads) end
      end
    end
    X.save()
    X.tell()
  end
  local function selfReport()                    -- told before anybody asked: half the fine, nothing in the record, and the licence stays
    local f = fresh
    write(false)
    local x = table.remove(my.sins)
    local sum = X.charge({x}, "self")
    X.save()
    H.say("reported. " .. (sum > 0 and "Half the fine, " .. money(sum) .. ", and nobody writes it down" or "Nobody writes it down"))
    for i in ipairs(RANGERS) do X.like(i, 1) end
    H.log("animal: %s reported by yourself", f.a[1])
  end
  local function take()
    local f, me = fresh, S.me()
    if not f or f.done or f.busy or not me or S.car(me) then return end
    if #f.bad == 0 then
      f.busy = true
      S.pose(me, "inspect")
      vh.after(5000, function()
        if S.me() then S.still(S.me()) end
        if fresh ~= f or not S.alive(S.me()) then return end
        write(true)
        local g = X.GAME[f.a[1]]
        vh.note{kind = "receipt", title = f.a[2], text = (g[4] > 0 and g[4] .. " portions of meat" or "Written down, nothing to eat on it") .. (g[6] and ". The head: " .. f.mark .. " of 5" or ""), seconds = 7}
      end)
      return
    end
    local words = {}
    for i, b in ipairs(f.bad) do words[i] = WHY[b] end
    f.panel = vh.talk{name = f.a[2], text = table.concat(words, ". ") .. ". What now?", seconds = 60, options = {
      {id = "report", text = "Ring the rangers and say so", right = "half the fine"}, {id = "leave", text = "Leave it and go"}, {id = "keep", text = "Take it along, nobody saw it", why = not X.GAME[f.a[1]] and "Nobody buys or eats that" or nil}}, on_answer = function(id)
      if fresh ~= f then return end
      f.panel = nil
      if id == "report" then selfReport() elseif id == "keep" then write(true) H.say("it lies in the bag. Let us hope that nobody looks") elseif id == "leave" then write(false) end
    end}
  end
  local function died(w, me)
    local sure = whose(w, me)
    H.log("animal: %s dead, %s, source %s, last shot %d ms ago", w.a[1], sure, tostring(n("PED::GET_PED_SOURCE_OF_DEATH", w.e)), math.min(999999, vh.ticks() - firedAt))
    if sure == "other" or sure == "unclear" and vh.ticks() - firedAt > 15000 then return end      -- nothing to do with you
    X.forgetLast()
    fresh = {a = w.a, e = w.e, at = w.at, area = S.area(w.at), clear = sure == "yours", till = vh.ticks() + 240000, bad = X.judge(w.a[1], w.at), mark = mark(w)}
    if fresh.clear then X.claim() else vh.notify("Outdoors: " .. w.a[2] .. " down. Was it yours? The app Outdoors writes it down only if you say so") end
  end
  function X.forgetLast()                        -- the one before was left where it lay
    if fresh and fresh.clear and not fresh.done then write(false) end
    if fresh and fresh.panel then vh.note_close(fresh.panel) end
    fresh = nil
  end
  function X.claim()                             -- a clear one, or one you say was yours
    local f = fresh
    if not f or f.done or f.prompt then return end
    f.clear = true
    f.seen = witness(f.at)
    f.prompt = vh.prompt{text = f.a[2], at = f.at, radius = 3.5, on_use = take}
    local bad = f.bad[1]
    vh.note{kind = bad and "alarm" or "info", title = f.a[2], text = bad and WHY[bad] .. ". Go there and decide what to do" or "Fair and in season. Go there and take it along", seconds = 8}
  end

  -- ---------------------------------------------------------------- the rangers
  function X.like(i, by) local r = X.my().rangers[i] if type(r) ~= "table" then r = {met = 0, like = 0, fined = 0} my.rangers[i] = r end r.like = math.max(-5, math.min(5, whole(r.like) + (by or 0))) return r end
  function X.charge(list, how)                   -- "self": half and quiet; else a fine, the record, and for a protected one the licence rests. The sum
    local sum, worst, words = 0, nil, {}
    for _, x in ipairs(list) do
      for _, b in ipairs(x.why) do
        sum = sum + (FINE[b] or 0)
        if b == "protected" then worst = x end
      end
      words[#words + 1] = X.name(x.animal)
    end
    sum = whole(S.cost(math.min(2000, sum) * (how == "self" and 0.5 or 1)))
    if sum < 1 then return 0 end
    local id = "hunt-" .. S.minute()
    if how ~= "self" then
      vh.emit("offence", {id = id, from = "outdoors", what = worst and "Shot a protected animal" or "Broke the rules of hunting", grade = worst and 2 or 1, seen = "officer", evidence = 80, who = "you", fine = sum, area = S.area(), day = S.day(), gun = true})
      if worst then vh.emit("licence_set", {kind = "gun", suspend = 10, why = "a protected animal"}) end
    end
    H.bill("Fine of the rangers: " .. table.concat(words, ", "):sub(1, 60), sum, how ~= "self" and id or nil)
    return sum
  end
  function X.look(i)                             -- a ranger looks at the papers and into the bag. What they say, and what it cost
    local r, found = X.like(i), {}
    local licence, why = X.licence()
    for k = #my.sins, 1, -1 do
      local x = my.sins[k]
      if S.day() - x.day > 3 then table.remove(my.sins, k)      -- old stories
      elseif x.kept and x.day == S.day() or x.seen or X.dice(100) <= 40 then table.insert(found, 1, table.remove(my.sins, k)) end
    end
    r.met = whole(r.met) + 1
    if #found == 0 then
      if licence ~= "valid" and (out.shots > 0 or today("deer") > 0) then
        X.like(i, -1) X.save()
        return "No licence, and I heard a shot. I found nothing, so this is a word and not a paper. " .. (licence == "rests" and "Yours rests, leave the gun at home." or tostring(why) .. "."), 0
      end
      X.like(i, 1) X.save()
      return licence == "valid" and "All in order. Good to see somebody who knows how it is done." or "Nothing shot, nothing to say. If you want to: the course first.", 0
    end
    local small = #found == 1 and #found[1].why == 1 and found[1].why[1] ~= "protected"
    if small and whole(r.fined) == 0 and whole(r.like) >= 0 and not found[1].kept then
      r.warned = S.day() X.like(i, -1) X.save()
      return "A " .. X.name(found[1].animal):lower() .. ". " .. WHY[found[1].why[1]] .. ". Everybody gets one warning from me. This was yours.", 0
    end
    local sum = X.charge(found)
    r.fined = whole(r.fined) + 1
    X.like(i, -2)
    for _, x in ipairs(found) do if x.kept then my.meat[x.animal] = nil end end      -- the meat stays with the rangers
    X.save()
    return X.name(found[1].animal) .. ". " .. WHY[found[1].why[1]] .. ". That is " .. money(sum) .. ", and I will know you next time.", sum
  end
  local function hello(r, name)
    if whole(r.met) == 0 then return "Morning. Ranger " .. name .. ". Licence, please, and what is in the bag?" end
    if whole(r.fined) > 0 and whole(r.like) < 0 then return "You. I have not forgotten the last time. The bag, please." end
    if whole(r.like) >= 2 then return "There you are again. A quick look, and then I tell you where I saw something." end
    return "We know each other. The usual: licence and bag, please."
  end
  function X.which() return (vh.joaat(S.area()) & 0xFFFFFFFF) % 2 + 1 end
  function X.visit()                             -- from a timer: somebody has to be made
    if visit or S.room() == 0 then return false end
    local i, me = X.which(), S.me()
    local at, a = S.pos(me), X.dice() * 2 * math.pi
    local q, why = S.person{model = RANGERS[i].model, at = {x = at.x + math.cos(a) * 18, y = at.y + math.sin(a) * 18, z = at.z}, pose = "guard", name = RANGERS[i].name, stay = 240000}
    if not q then H.log("no ranger: %s", tostring(why)) return false end
    local v = {q = q, i = i}
    visit = v
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", q.ped, me, {x = 0, y = 2.0, z = 0}, 1.2, -1, 1.5, true, false, false, false, false)
    H.log("ranger %s comes to look", RANGERS[i].name)
    vh.wait(9000)
    if visit == v and q.over then visit = nil end      -- something happened to them on the way: until 2026-12-31 no ranger came any more
    if visit ~= v then return true end
    local r = X.like(i)
    local function over(how) if visit == v then visit = nil end S.leave(q, "over", how or "walk") end
    if not S.me() or S.far(S.pos(S.me()), S.pos(q.ped)) > 45 then over() return true end      -- they never reached you: nothing to hold against you
    local open = #my.sins > 0
    v.panel = vh.talk{ped = q.ped, name = "Ranger " .. RANGERS[i].name, text = hello(r, RANGERS[i].name), seconds = 60, options = {
      {id = "show", text = "Here you are"}, open and {id = "tell", text = "There is something I have to tell you"} or {id = "ask", text = "Seen anything good today?", why = whole(r.like) < 1 and "They do not know you well enough" or nil},
      {id = "walk", text = "I have no time for this"}}, on_answer = function(id, why)
      if visit ~= v then return end
      v.panel = nil
      -- No answer, or you walk away in the middle of it: once it is overlooked, and you hear so. After that it is the same as saying no
      -- (until 2026-12-31 to turn your back cost nothing at all, and to say it a fine).
      if not id and (why == "timeout" or why == "closed") then
        if r.away then id = "walk" else r.away = true X.like(i, -1) X.save() H.say("the ranger looks after you. The next time it is written down") end
      elseif id then r.away = nil end
      if id == "show" then
        local words = X.look(i)
        vh.note{kind = "info", title = "Ranger " .. RANGERS[i].name, text = words, seconds = 10}
      elseif id == "tell" then
        local list = my.sins
        my.sins = {}
        local sum = X.charge(list, "self")
        X.like(i, 1) r.met = whole(r.met) + 1 X.save()
        vh.note{kind = "info", title = "Ranger " .. RANGERS[i].name, text = "That took something. Half of it, " .. money(sum) .. ", and we leave it there.", seconds = 9}
      elseif id == "ask" then
        r.met = whole(r.met) + 1 X.save()
        vh.note{kind = "info", title = "Ranger " .. RANGERS[i].name, text = X.tip(), seconds = 10}
      elseif id == "walk" then
        X.like(i, -2) X.save()
        vh.emit("offence", {id = "hunt-walk-" .. S.minute(), from = "outdoors", what = "Walked away from a ranger", grade = 1, seen = "officer", evidence = 70, who = "you", fine = S.cost(80), area = S.area(), day = S.day()})
        H.say("the ranger writes something down")
      end
      over()
    end}
    if not v.panel and visit == v then over() end
    return true
  end
  function X.tip()                               -- a kind you have not seen, or one whose season is open: when and where
    local h, best = S.hour(), nil
    for _, a in ipairs(A.list) do if A.awake(a, h) and (not H.seen()[a[1]] or not best) then best = a if not H.seen()[a[1]] then break end end end
    best = best or A.list[1]
    return best[2] .. ": " .. best[3] .. ", best from " .. string.format("%02d:00 to %02d:00", best[4], best[5]) .. ". Slowly, and against the wind."
  end

  -- ---------------------------------------------------------------- the board of the season
  local RIVALS = {"Earl Dupree", "June Tillery", "Wade Boone"}
  function X.board(cycle)                        -- the best deer of a season: three others, and yours
    local list = {}
    for i, name in ipairs(RIVALS) do list[i] = {name = name, mark = 2 + (cycle * 7 + i * 5) % 3} end
    local best for _, t in ipairs(X.my().heads) do if t.animal == "deer" and select(2, X.cycle(t.day)) == cycle and (not best or t.mark > best) then best = t.mark end end
    if best then list[#list + 1] = {name = "You", mark = best, you = true} end
    table.sort(list, function(a, b) if a.mark ~= b.mark then return a.mark > b.mark end return a.you == true and not b.you end)
    return list
  end
  local function prize()                         -- the day after the last day for deer
    local d, cycle = X.cycle()
    if d <= X.GAME.deer[2] or my.board == cycle then return end
    local list = X.board(cycle)
    local sum = math.min(5000, whole(S.wage(250)))
    local won = list[1].you == true and (vh.cash_add(sum) or vh.bank_add(sum))
    -- Yours, and neither the wallet nor the account took it: it is asked again on the next day (until 2026-12-26 the season was ticked off
    -- before the money was there, and the prize was gone).
    if list[1].you == true and not won then return H.log("the prize of the season could not be paid yet") end
    my.board = cycle
    X.save()
    if won then
      vh.emit("income", {from = "outdoors", what = "The best head of the season", sum = math.min(5000, whole(S.wage(250))), kind = "prize"})
      vh.emit("mail", {from = "outdoors", sender = "Hunters of Leonida", subject = "First place", text = "The best deer of the season is yours: " .. list[1].mark .. " of 5. The prize is in your wallet, and your name is on the board."})
    end
  end

  -- ---------------------------------------------------------------- once a second
  local lookAt, day = 0, nil
  function X.tick(now)
    if not on() then if fresh or visit or next(watched) then X.forget() end return end
    local me = S.me()
    if not me or not S.alive(me) then return X.forget() end
    if vh.has("mission") and vh.mission() == true then return X.forget() end
    X.my()
    if S.day() ~= day then
      day = S.day()
      out = {day = day, ms = 0, shots = 0}
      if my.taken[1] or my.board then prize() end
      for i = #my.sins, 1, -1 do if my.sins[i].day > day then table.remove(my.sins, i) end end      -- an older save: that has not been
    end
    if fresh and now > fresh.till then X.forgetLast() end
    for key, w in pairs(watched) do
      if not S.there(w.e) or now - w.last > 20000 then watched[key] = nil
      elseif n("ENTITY::IS_ENTITY_DEAD", w.e) == true then watched[key] = nil died(w, me)
      else w.at = S.pos(w.e) end
    end
    if S.car(me) or not gun(me) then return end
    out.ms = out.ms + 1000
    if now - lookAt >= 2000 then
      lookAt = now
      for _, p in ipairs(vh.nearby_people(110, 32)) do
        if not n("PED::IS_PED_HUMAN", p) and S.alive(p) then
          local w = watched[tostring(p)]
          if w then w.last = now else
            local a = A.of(vh.model_name(vh.model_key(p) or 0))
            if a then watched[tostring(p)] = {a = a, e = p, at = S.pos(p), last = now} end
          end
        end
      end
    end
    if not visit and my.ranger ~= day and out.ms > 90000 and (not fresh or fresh.done) and S.mayCall() and not H.busy() then
      local at = S.pos(me)
      local road = vh.road_near(at)
      if road and S.far(road, at) < 60 then return end
      my.ranger = day
      X.save()
      if X.dice(100) <= (#my.sins > 0 and 60 or 35) then S.called() vh.after(0, X.visit) end
    end
  end
  function X.out() return out end
  return X
end
