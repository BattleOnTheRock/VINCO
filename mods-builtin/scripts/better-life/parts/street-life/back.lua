-- People who come back. Part of Street life (main.lua loads it).
-- Whom you helped looks for you one or two game days later: with a present, with a request, or with work. Whom you caught comes back
-- as well, angry or sorry. The look is kept (the model), so it is somebody you know. They come on foot, one at a time, never
-- during a mission, and only when nobody of another mod came in the last ten minutes. Walking away costs nothing. They come to the one
-- of the two (Jason, Lucia) who helped or caught them.
-- An old enemy: whoever fought you for four seconds and got away alive, more than 60 m, may stand before you two to five days later. Say sorry,
-- pay, run or hit: then it is settled. Run or hit, and once more somebody comes, this time in twos, and then never again. In testing.
-- From your work with the police (grudge.lua): a ticket, an arrest, a wound, a death in the family, or your mercy. In testing.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local B = {}
  local list = H.get("back") or {}               -- {key = "0x..", day, good, kind, tries, name}: Jason's or Lucia's
  if type(list) ~= "table" then list = {} end
  local who                                      -- the one who is here now: {q, e, asked}
  local function save() H.set("back", list) end
  local G = load(vh.read_file("grudge.lua"), "=grudge")()()
  local function clean()                          -- what the store gives back is looked at first
    if type(list) ~= "table" then list = {} end
    for i = #list, 1, -1 do
      local e = list[i]
      if type(e) ~= "table" or type(e.key) ~= "string" or e.kind == "duty" and not G.clean(e.duty) then table.remove(list, i) elseif e.kind == "duty" then e.duty = G.clean(e.duty) end
    end
  end
  clean()
  local function weight(e) return e.kind == "duty" and G.sev(e.duty.how) or e.kind == "fight" and 3 or 1 end
  local function trim()                           -- a full list: the lightest goes first, and of those the oldest
    while #list > 6 do
      local out = 1
      for i, e in ipairs(list) do if i < #list and weight(e) < weight(list[out]) then out = i end end
      table.remove(list, out)
    end
  end
  local GOOD = {wallet = true, faint = true, tourist = true, hungry = true, dog = true, drunk = true, lost = true, key = true, quarrel = true, proposal = true}

  function B.remember(key, good, kind)
    if not H.cfg().back or not key or key == "0x0" or math.random(100) > 60 then return end
    local foes = 0
    for _, e in ipairs(list) do if e.key == key then return end if e.kind == "fight" then foes = foes + 1 end end      -- two with the same look would be one too many
    if kind == "fight" and foes >= 2 then return end
    list[#list + 1] = {key = key, day = S.day() + (kind == "fight" and math.random(2, 5) or math.random(1, 2)), good = good, kind = kind}
    trim()
    save()
    vh.log(string.format("street-life: somebody will come back (%s, %s), day %d", kind, good and "helped" or kind == "fight" and "fought" or "caught", list[#list].day))
  end
  function B.duty(v)                             -- somebody from a shift: {key, name, how, what, area, fair, hot, kin}
    local d = H.cfg().back and H.cfg().back_duty and type(v) == "table" and type(v.key) == "string" and v.key ~= "0x0" and G.clean(v)
    if not d or math.random(100) > G.chance(d.how) then return end
    for i = #list, 1, -1 do local e = list[i] if e.key == v.key then if weight(e) >= G.sev(d.how) then return end table.remove(list, i) end end
    local day = S.day() + math.random(G.days(d.how))
    list[#list + 1] = {key = v.key, day = day, good = d.how == "mercy", kind = "duty", duty = d, name = type(v.name) == "string" and v.name ~= "" and v.name:sub(1, 40) or nil}
    trim()
    save()
    vh.log(string.format("street-life: somebody will come back (duty, %s%s), day %d", d.how, d.kin and ", family" or "", day))
  end
  vh.on("duty_memory", function(_, v) B.duty(v) end)
  function B.after(ev, deed)                     -- an event ended
    if ev.saved and deed and deed >= 5 and H.alive(ev.saved) then B.remember(S.keep(ev.saved), true, ev.kind) end      -- whose purse it was
    if ev.back then return B.remember(ev.back.key, false, ev.kind) end
    if deed and deed >= 5 and GOOD[ev.kind] and H.alive(ev.people[1]) then B.remember(S.keep(ev.people[1]), true, ev.kind) end
  end
  function B.count() return #list end
  local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
  -- They get a name when they come back, and with it they are one of the people you know (Conversations) and perhaps a friend.
  local HER, HIS = {"Alma", "Bea", "Carmen", "Dana", "Elena", "Gloria", "Ines", "Joy", "Luz", "Mara", "Nina", "Rosa"}, {"Andre", "Ben", "Carlos", "Eddie", "Felix", "Hector", "Jorge", "Leon", "Manny", "Omar", "Rafa", "Theo"}
  local function called(e)
    if not e.name then
      local key = tonumber(e.key) or 0
      local list = tostring(vh.model_name(key) or ""):lower():match("^%a+_f_") and HER or HIS
      e.name = list[key % #list + 1]
      save()
    end
    return e.name
  end
  local function forget(e) for i = #list, 1, -1 do if list[i] == e then table.remove(list, i) end end save() end

  local function leave(why, how)
    if not who then return end
    local w = who
    who = nil
    if w.panel then vh.note_close(w.panel) end
    if w.mark then vh.marker_remove(w.mark) end
    if w.two then S.leave(w.two, why, how == "gone" and "walk" or how) end
    if how ~= "gone" then S.leave(w.q, why, how) end
  end
  local function spot(here)                      -- where somebody else stands now, out of sight: there is ground to stand on
    for _, p in ipairs(vh.nearby_people(70, 24)) do
      local at = H.pos(p)
      if S.far(at, here) > 18 and not S.car(p) and not S.seen(at) then return {x = at.x + 1, y = at.y, z = at.z} end
    end
    if not vh.has("road_near") then return nil end
    for i = 0, 5 do
      local a = i * math.pi / 3
      local at = vh.road_near({x = here.x + math.cos(a) * 45, y = here.y + math.sin(a) * 45, z = here.z})
      if at and S.far(at, here) > 20 and S.far(at, here) < 80 and math.abs(at.z - here.z) < 8 and not S.seen(at) then return at end
    end
  end
  local function come(e)
    local here = H.pos(S.me())
    local at = spot(here)
    if not at then return false, "no place out of sight" end
    if e.two and S.room() < 2 then return false, "full" end
    local w = {e = e}
    local kin = e.kind == "duty" and e.duty.kin
    local q, why = S.person{model = kin and S.passer(80) or e.key, at = at, name = "Somebody you know", stay = 150000, gone = function(reason)
      if who == w and reason == "dead" then forget(e) end      -- the dead do not come back, with or without a friend
      if who == w then leave(reason, "gone") end
    end}
    if not q then
      if why == "model" then forget(e) end       -- this game no longer has that look
      return false, why
    end
    w.q, who = q, w
    if e.two then w.two = S.person{model = S.passer(80) or e.key, at = {x = at.x + 1.2, y = at.y, z = at.z}, name = "A friend of theirs", stay = 150000} end      -- not there: they come alone
    w.mark = vh.marker_add_for(q.ped, "friendly")
    if w.mark and vh.has("marker_colour") then vh.marker_colour(w.mark, e.good and "green" or "yellow") end
    w.way = e.way or math.random(3)
    e.tries = (e.tries or 0) + 1
    if e.tries >= 2 or e.two then forget(e) else e.day = S.day() + 1; save() end      -- missed once, they try once more
    vh.notify(e.kind == "duty" and (e.good and "Somebody from your work with the police wants to thank you" or "Somebody from your work with the police is looking for you") or e.good and "Somebody you helped is looking for you" or e.kind == "fight" and (e.two and "Somebody you fought is looking for you, and not alone" or "Somebody you fought is looking for you") or "Somebody you caught is looking for you")
    vh.log("street-life: " .. (e.kind == "duty" and "duty, " .. e.duty.how or e.good and "helped" or e.kind == "fight" and "fought" or "caught") .. " person is back (" .. e.kind .. ")")
    return true
  end

  local function over(w, text, how) forget(w.e); leave("done", how); if text then vh.notify(text) end end
  -- It went well, and somebody could keep the name: they say who they are, and leave you their number when you want it.
  local function parting(w, text)
    local friends = runs("friends")
    if not friends and not runs("conversations") then return over(w, text) end
    if text then vh.notify(text) end
    local e = w.e
    called(e)
    vh.emit("known_add", {from = "street-life", who = tostring(w.q.ped), name = e.name, model = e.key, note = "You helped them once"})
    if not friends then return over(w) end
    w.panel = vh.talk{ped = w.q.ped, name = e.name, seconds = 20, text = "\"I'm " .. e.name .. ", by the way. If you ever need somebody, here is my number.\"",
      options = {{id = "keep", text = "I'll call you"}, {id = "no", text = "Take care"}}, on_answer = function(id)
        w.panel = nil
        if who ~= w then return end
        if id == "keep" then vh.emit("friend_add", {name = e.name, model = e.key, who = tostring(w.q.ped)}) end
        over(w)
      end}
    if not w.panel then over(w) end
  end
  local function pay(w, sum, what)
    sum = S.wage(sum)
    local ok, why = vh.cash_add(math.max(1, math.min(5000, sum)))
    if not ok then ok, why = vh.bank_add(math.max(1, math.min(5000, sum))) end      -- a full wallet
    if ok then H.income(what, sum, "prize") end
    return ok, why, sum
  end
  local function fight(w, kept)                  -- your choice: it comes to blows
    local ped = w.q.ped
    n("TASK::TASK_COMBAT_PED", ped, S.me(), 0, 2, 0, 0)
    w.fight = vh.ticks() + 30000
    if w.two and S.alive(w.two.ped) then n("TASK::TASK_COMBAT_PED", w.two.ped, S.me(), 0, 2, 0, 0) end
    if not kept then forget(w.e) end
    vh.notify("They swing at you")
  end
  local function onceMore(e)                      -- not settled: one last time, in twos
    if e.two then return forget(e) end
    local there = false
    for _, x in ipairs(list) do there = there or x == e end
    if not there then list[#list + 1] = e end
    e.two, e.tries, e.day = true, 0, S.day() + math.random(2, 5)
    save()
  end
  local AMENDS = 150
  local function enemy(w, spec)                   -- somebody you fought, days ago
    spec.name = called(w.e)
    spec.text = w.e.two and "\"" .. w.e.name .. ". You remember me. This time I brought a friend.\"" or "\"" .. w.e.name .. ". You remember me? I remember you, and what you did to me.\""
    spec.options = {{id = "sorry", text = "I am sorry. Really"}, {id = "pay", text = "Something for the doctor", right = "$" .. AMENDS, why = (vh.cash() or 0) < AMENDS and "You have no $" .. AMENDS .. " on you" or nil},
      {id = "run", text = "Run"}, {id = "hit", text = "Hit first", danger = true}}
    spec.on_answer = function(id)
      if id == "sorry" then
        if math.random(100) <= (w.e.two and 40 or 60) then S.deed("made peace", {points = 1, seen = "witness"}) return over(w, "They nod. It is settled") end
        return fight(w)
      elseif id == "pay" then
        if not vh.cash_take(AMENDS) then return over(w) end
        S.deed("made peace", {points = 1, seen = "witness"})
        vh.emit("expense", {from = "street-life", what = "making up", sum = AMENDS, t = S.minute()})
        return over(w, "You are even now")
      elseif id == "run" then
        onceMore(w.e) fight(w, true)
      elseif id == "hit" then
        onceMore(w.e) fight(w, true)
      else over(w, "They think about it, and go") end
    end
  end
  local function last(what) local gap = H.get("backgap") return type(gap) == "table" and tonumber(gap[what]) or -99 end
  local function mark(what) H.set("backgap", {fists = S.day(), gun = what == "gun" and S.day() or last("gun")}) end
  local function officer()                        -- one of your colleagues stands beside you
    for _, p in ipairs(vh.nearby_people(15, 16)) do if H.isCop(p) and S.alive(p) then return true end end
    return false
  end
  local function duty(w, answer)                  -- somebody from a shift; answer: what they say to your last word
    local e, d = w.e, w.e.duty
    local name = called(e)
    w.asked = true
    if e.good then
      w.panel = vh.talk{ped = w.q.ped, name = name, seconds = 30, text = vh.translate(G.first(d, name)) .. " " .. vh.translate("\"Listen, people tell me things now and then.\""), options = {{id = "ask", text = "What do they tell you?"}, {id = "fine", text = "Just keep out of trouble"}}, on_answer = function(id)
        w.panel = nil
        if who ~= w then return end
        if id == "ask" then vh.emit("duty_hint", {from = "street-life", name = name}) elseif id then S.deed("modest", {points = 1, seen = "witness"}) end
        over(w, id == "fine" and "They nod, and mean it" or nil)
      end}
      if not w.panel then over(w) end
      return
    end
    w.heat = w.heat or {heat = G.start(d)}
    w.panel = vh.talk{ped = w.q.ped, name = d.kin and "Somebody of the family" or name, sub = G.mood(w.heat.heat), seconds = 25, text = answer or G.first(d, name), options = {
      {id = "listen", text = "Let them talk"}, {id = "explain", text = "Say why it had to be"}, {id = "away", text = "Tell them to go"}}, on_answer = function(id)
      w.panel = nil
      if who ~= w then return end
      local how = G.step(d, w.heat, id, officer())
      vh.log(string.format("street-life: duty, %s: %s, heat %.0f%s", d.how, tostring(id), w.heat.heat, how and ", " .. how or ""))
      if how == "settled" then
        S.deed("made peace", {points = 1, seen = "witness"})
        return over(w, "It is settled. They go, and it is easier for both of you")
      elseif not how then return duty(w, G.answer(d, w.heat, id)) end
      local act = how == "acts" and G.acts(d, H.cfg().back_harm or 2, {fists = S.day() - last("fists"), gun = S.day() - last("gun")}) or nil
      forget(e)
      if (act or w.heat.heat >= 60) and not d.again then      -- not settled: once more, more heated, and never again
        d.again, e.tries, e.day = true, 0, S.day() + math.random(3, 6)
        list[#list + 1] = e
        trim() save()
      end
      if act == "gun" then
        mark("gun")
        w.draws = vh.ticks() + 4000
        return vh.note{kind = "alarm", title = "Careful", text = "Their hand goes into the jacket. Get away, or get behind something"}
      elseif act == "fists" then mark("fists") return fight(w, true) end
      leave("done")
      vh.notify(act and "They shout at you, and storm off" or "They go. It is not over for them")
    end}
    if not w.panel then over(w) end
  end
  local function talk(w)
    if w.e.kind == "duty" then return duty(w) end
    local spec = {ped = w.q.ped, seconds = 30}
    if w.e.kind == "fight" then enemy(w, spec)
    elseif w.e.good then
      spec.name = "Somebody you helped"
      if w.way == 1 then
        local sum = math.random(50, 200)
        spec.text = "\"There you are! I never thanked you properly. This is for you.\""
        spec.options = {{id = "take", text = "Take it", right = "$" .. sum}, {id = "keep", text = "Keep it, I'm fine"}}
        spec.on_answer = function(id)
          if id == "take" then
            local ok, why, got = pay(w, sum, "a present")
            parting(w, ok and "$" .. got .. " from somebody who did not forget you" or "Your pockets are full: " .. tostring(why))
          elseif id == "keep" then S.deed("modest", {points = 2, seen = "witness"}); parting(w, "They will tell others about you")
          else over(w) end
        end
      else
        local work = w.way == 3
        spec.text = work and "\"My boss needs somebody he can trust. One parcel, good money.\"" or "\"You helped me once. My sister needs this today, and I can't walk.\""
        spec.options = {{id = "yes", text = work and "I'll take it" or "I'll bring it to her", right = work and "paid" or nil}, {id = "no", text = "Not today"}}
        spec.on_answer = function(id)
          if id ~= "yes" then return over(w) end
          over(w)
          if not H.errand(work) then vh.notify("They have to do it themselves: something else is going on") end
        end
      end
    else
      spec.name = "Somebody you caught"
      if w.way == 2 then
        spec.text = "\"I gave everything back. I wash dishes now. I wanted you to know.\""
        spec.options = {{id = "good", text = "Good for you"}, {id = "cold", text = "We'll see"}}
        spec.on_answer = function(id)
          if id == "good" then S.deed("forgave", {points = 2, seen = "witness"}); over(w, "They shake your hand")
          else over(w) end
        end
      else
        spec.text = "\"You. Because of you I sat in a cell for two days.\""
        spec.options = {{id = "pay", text = "Something for the lost days", right = "$50"}, {id = "earned", text = "You earned it"}, {id = "go", text = "Say nothing"}}
        spec.on_answer = function(id)
          if id == "pay" then
            local ok = vh.cash_take(50)
            if ok then S.deed("made peace", {points = 1, seen = "witness"}); vh.emit("expense", {from = "street-life", what = "making up", sum = 50, t = S.minute()}) end
            over(w, ok and "You are even now" or "You have no $50. They leave, still angry")
          elseif id == "earned" and math.random(100) <= 50 then fight(w)
          else over(w, id == "earned" and "They think about it, and go" or nil) end
        end
      end
    end
    local say = spec.on_answer
    spec.on_answer = function(id) w.panel = nil; if who == w then say(id) end end
    w.asked, w.panel = true, vh.talk(spec)
  end

  -- Who goes for you, and gets away with it
  local foes = {}                                 -- tostring(person) -> {ped, since, seen, real}
  local function hostile(p)
    return S.alive(p) and n("PED::IS_PED_HUMAN", p) and n("PED::IS_PED_IN_COMBAT", p, S.me()) == true and H.onFoot(p) and not H.isCop(p) and not H.helper(p) and not H.gangOf(p) and not S.taken(p)
      and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and not (vh.has("story_person") and vh.story_person(p))
  end
  function B.watch(now)
    local p = S.me()
    if not H.cfg().back or not H.cfg().foes or not p or not S.alive(p) or vh.has("mission") and vh.mission() ~= false then foes = {} return end
    local here, some = S.pos(p), 0
    for _ in pairs(foes) do some = some + 1 end
    for _, q in ipairs(vh.nearby_people(60, 24)) do
      local key = tostring(q)
      if hostile(q) and not (who and (who.q.ped == q or who.two and who.two.ped == q)) then
        local f = foes[key]
        if not f and some < 8 then f = {ped = q, since = now} foes[key], some = f, some + 1 end
        if f then f.seen = now if now - f.since >= 4000 then f.real = true end end
      end
    end
    for key, f in pairs(foes) do
      if not S.alive(f.ped) or now - f.seen > (f.real and 300000 or 3000) then foes[key] = nil
      elseif f.real and S.far(S.pos(f.ped), here) > 60 then
        foes[key] = nil
        B.remember(S.keep(f.ped), false, "fight")
      end
    end
  end
  vh.every(2000, function() if not vh.paused() then B.watch(vh.ticks()) end end)

  vh.every(1000, function()                      -- the one who is here
    local w = who
    if not w then return end
    local p = S.me()
    if not p or not S.alive(p) or vh.has("mission") and vh.mission() == true then return leave("not now") end
    local d = S.far(S.pos(w.q.ped), S.pos(p))
    if w.fight then
      if vh.ticks() > w.fight or d > 60 then leave("enough", "flee") end
      return
    end
    if w.draws then
      if d > 30 or not S.alive(w.q.ped) then return leave("enough", "walk") end
      if vh.ticks() < w.draws then return end
      w.draws = nil
      vh.give_weapon(w.q.ped, "weapon_pistol")
      return fight(w, true)
    end
    if w.asked then if w.panel and d > 12 then vh.note_close(w.panel) w.panel = nil over(w) end return end      -- you walk away: that ends it, and costs nothing
    if w.two and w.two.over then w.two = nil end
    if d < 3.5 and H.onFoot(p) then
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", w.q.ped, p, -1, 0.0, 0.0, 0.0)
      return talk(w)
    end
    if vh.ticks() >= (w.nextStep or 0) then w.nextStep = vh.ticks() + 4000; n("TASK::TASK_GO_TO_ENTITY", w.q.ped, p, -1, 1.8, 1.5) if w.two then n("TASK::TASK_GO_TO_ENTITY", w.two.ped, p, -1, 3.0, 1.5) end end
  end)
  local function due()                           -- is somebody due?
    if who or #list == 0 or not H.cfg().back or H.ev() or not S.mayCall() then return end
    local p = S.me()
    if not H.onFoot(p) then return end
    for i = #list, 1, -1 do local e = list[i] if weight(e) == 1 and S.day() - (tonumber(e.day) or 0) > 10 then table.remove(list, i) save() end end      -- a small thing, long ago
    for _, e in ipairs(list) do
      local bad = weight(e) >= 3 and not e.good      -- whoever may go for you: not soon after another one
      if S.day() >= (tonumber(e.day) or 0) and S.room() > 0 and (not bad or S.mayHarm()) then
        if come(e) then S.called(bad) end
        return
      end
    end
  end
  vh.every(20000, due)
  B.due = due
  function B.now()                               -- the row: the first one comes at once
    if who then return vh.notify("They are on their way") end
    if #list == 0 then return vh.notify("Nobody has a reason to look for you yet") end
    vh.after(100, function()
      if who or not list[1] then return end
      local ok, why = come(list[1])
      if not ok then vh.notify("They can't come here: " .. (why == "full" and "too many people around" or tostring(why))) end
    end)
  end
  function B.turn() foes = {} leave("another one is played"); list = H.get("back") or {}; clean() end
  function B.stop() foes = {} leave("stopped") end
  function B.clear() leave("stopped"); list = {}; save() end
  return B
end
