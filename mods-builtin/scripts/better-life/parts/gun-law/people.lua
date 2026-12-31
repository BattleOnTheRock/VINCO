-- The people of Gun permits: somebody at the door of each gun shop, the man at the range, the woman who holds the courses, officers who
-- see a gun in your hand, and passers-by. They know you again: what they say depends on what was before (my.met).
-- Places: places.txt, "Open GTA 6 Map" and "GTA VI Landmarks Data" (gtadb.org), both CC BY 4.0. Whether each point is the door is
-- question V5 of the plan: the first visit to each writes a line "measure: V5 ...".

return function(vh, S, H)
  local n, cfg, L, log = H.n, H.cfg, H.L, H.log
  local W = {}
  local COURSE = load(vh.read_file("course.lua"), "=course")()
  W.COURSE = COURSE
  local NAMES = {"Walt Denning", "Nora Quist", "Hector Baines", "Lou Trask", "Ivy Marsh", "Gus Keller", "Marlene Okafor", "Cruz Ybarra"}
  local TEACHER, KEEPER, CLERKS = NAMES[7], NAMES[8], 6
  local MODEL = {gun = {{"s_m_x_aa_ammunationcity_00", "s_m_x_aa_ammunationrural_00"}, {"s_f_x_aa_ammunationcity_00", "s_f_x_aa_ammunationrural_00"}}, range = {"s_m_x_aa_shootingrangeworker_00", "s_m_x_aa_ammunationrural_00"}}
  local PLACES = {}
  for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
    local kind, x, y, z, name = line:match("^(%l+)|([^|]+)|([^|]+)|([^|]+)|(.+)$")
    if kind then PLACES[#PLACES + 1] = {kind = kind, x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
  end
  W.PLACES = PLACES
  function W.nearest(kind, at)
    at = at or S.me() and S.pos(S.me())
    local best, d
    for _, p in ipairs(PLACES) do if p.kind == kind and at then local f = S.far(p, at); if not d or f < d then best, d = p, f end end end
    return best, d
  end
  function W.shop(at) local p, d = W.nearest("gun", at); return d and d < 60 and p or nil end
  function W.place(at)
    local _, d = W.nearest("range", at)
    return d and d < 90 and "range" or W.shop(at) and "shop" or nil
  end
  function W.guide(kind)
    local p, d = W.nearest(kind)
    if not p then return end
    vh.emit("guide_to", {name = p.name, x = p.x, y = p.y, z = p.z, from = "Gun permits"})
    H.say(p.name .. (vh.units() == "imperial" and string.format(", %.1f miles", d / 1609) or string.format(", %.1f km", d / 1000)) .. ". Map markers leads you there")
  end

  -- ---------------------------------------------------------------- they know you again
  local function met(name)                         -- how often before, and it counts
    local m = H.my().met[name] or {n = 0}
    H.my().met[name] = m
    local before = m.n
    if not m.at or H.my().clock - m.at > 60 then m.n = m.n + 1 end
    m.at = H.my().clock
    H.save()
    return before, m
  end
  local function armed() local ped = S.me(); return ped and H.hands.key(ped) ~= nil end
  local panel
  local function talk(name, ped, text, options, fn)
    if panel then vh.note_close(panel) end
    local mine
    mine = vh.talk{name = name, ped = ped, text = text, options = options, seconds = 60, on_answer = function(id) if panel == mine then panel = nil end if id then vh.after(250, function() fn(id) end) end end}
    panel = mine
    return mine
  end
  W.talk = talk

  -- ---------------------------------------------------------------- the course: a small story in five parts
  local lesson                                     -- {kind, list = {{q, order}}, at, right}
  function W.lesson() return lesson end
  function W.courseWhy(kind)
    local my = H.my()
    if kind == "calm" then return L.cutWhy(my, "course") end
    if my.course[kind] then return "You have taken it" end
  end
  function W.coursePrice(kind) return H.my().tries[kind] and 0 or L.COURSE[kind] end
  local function shuffle(t) for i = #t, 2, -1 do local j = math.random(i); t[i], t[j] = t[j], t[i] end return t end
  function W.enrol(kind)                           -- paid once; whoever fails comes back for nothing
    if lesson then return true end
    if W.courseWhy(kind) then return false end
    local my = H.my()
    if not my.tries[kind] then
      if not H.pay(L.COURSE[kind], COURSE.title[kind]) then return false end
      my.tries[kind] = {}
    end
    local pool, list = {}, {}
    local wrong = my.tries[kind]                   -- what went wrong last time comes first
    for i in ipairs(COURSE[kind]) do pool[#pool + 1] = i end
    shuffle(pool)
    table.sort(pool, function(a, b) local x, y = wrong[tostring(a)] and 0 or 1, wrong[tostring(b)] and 0 or 1 return x < y end)
    for i = 1, COURSE.drawn do list[i] = {no = pool[i], q = COURSE[kind][pool[i]], order = shuffle({1, 2, 3})} end
    lesson = {kind = kind, list = list, at = 1, right = 0, before = met(TEACHER)}
    H.save()
    return true
  end
  function W.reply(i)                              -- the answer number i as it is shown. What she says, and whether it is over
    local z = lesson
    local e = z and z.list[z.at]
    if not e or not e.order[i] then return nil end
    local good = e.order[i] == 1
    local my = H.my()
    my.tries[z.kind][tostring(e.no)] = not good or nil
    if good then z.right = z.right + 1 end
    z.word = e.q[good and 3 or 4]
    z.at = z.at + 1
    if z.at <= #z.list then H.save() return z.word, false end
    lesson = nil
    local ok = z.right >= COURSE.need
    W.last = {kind = z.kind, right = z.right, total = #z.list, ok = ok, word = z.word, text = ok and COURSE.passed[z.kind] or COURSE.failed}
    log("course %s: %d of %d", z.kind, z.right, #z.list)
    if ok then
      if z.kind == "calm" then L.cut(my, "course"); my.tries.calm = nil else my.course[z.kind] = my.clock end
      vh.note{kind = "receipt", title = COURSE.title[z.kind], text = z.kind == "calm" and "Your gun ban is two days shorter." or "Passed. You can apply for the permit now.", seconds = 8}
    end
    H.changed()
    return z.word, true
  end
  function W.quit() lesson = nil end
  function W.teach(kind, ped)                      -- she tells, in panels: at a shop or a range
    if not W.enrol(kind) then return end
    local z = lesson
    local function ask(lead)
      local e = z.list[z.at]
      local options = {}
      for i, a in ipairs(e.order) do options[i] = {id = tostring(i), text = e.q[2][a]} end
      talk(TEACHER, ped, lead .. " " .. e.q[1], options, function(id)
        if lesson ~= z then return end
        local word, over = W.reply(tonumber(id))
        if not word then return end
        if not over then return ask(word) end
        talk(TEACHER, ped, word .. " " .. W.last.text, {{id = "bye", text = "Thank you, Marlene"}}, function() end)
      end)
    end
    ask(z.at > 1 and z.word or z.before > 0 and COURSE.again or COURSE.open[z.kind])
  end

  -- ---------------------------------------------------------------- applying, said to somebody
  local function reason(k, name, ped)
    local options = {}
    for i, r in ipairs(L.REASONS) do options[i] = {id = r[1], text = r[2]} end
    talk(name, ped, L.INFO[k].name .. ". And what for?", options, function(why)
      talk(name, ped, "Any convictions? I have to ask everybody. They look it up.", {{id = "none", text = "No, none"}, {id = "some", text = "Yes, there is something"}}, function(claim)
        local ok, text = W.apply(k, why, claim)
        talk(name, ped, text, {{id = "bye", text = ok and "Thank you" or "I see"}}, function() end)
      end)
    end)
  end
  function W.apply(k, why, claim)                  -- also from the phone. Whether it was sent, and what is said
    local my = H.my()
    local block, help = L.why(my, k, H.facts())
    if block then return false, block .. "." .. (help and " " .. help .. "." or "") end
    local fee = L.INFO[k].fee
    local sure = L.convicted(H.facts()) and claim ~= "none"
    if not sure and fee > 0 and not H.canPay(fee) then return false, "You do not have the fee: $" .. S.cost(fee) end
    local how, no, what = L.apply(my, k, why, claim, H.facts())
    if how == "no" then return false, "Thank you for being honest. Then I need not take your money: " .. no .. "." .. (what and " " .. what .. "." or "") end
    if not H.pay(fee, L.INFO[k].name) then my.app[k] = nil return false, "The fee was not paid" end
    H.changed()
    if my.app[k].due <= my.clock then return true, "That goes quickly. You hear from the office in a moment." end
    return true, "It is on its way. The office looks at the register, that takes " .. H.days((my.app[k].due - my.clock) / L.DAY) .. " of the game."
  end

  -- ---------------------------------------------------------------- the clerk at a gun shop, the desk at a police station
  local function greeting(name, before)
    local my, d = H.my(), L.banDays(H.my())
    local hour = S.hour()
    if d then return before > 0 and "I heard about it. I cannot sell you anything, but I can lock yours away." or "The register says gun ban. I do not judge. Shall I lock yours away?" end
    if my.block and my.block > my.clock then return "The office called me about what you wrote. That was not clever, was it?" end
    if before == 0 then return "Welcome. " .. name .. ". Looking, buying, or paperwork?" end
    if L.valid(my, "carry") then return "There you are again. Papers in order, that is how I like it." end
    if next(my.app) then return "Still waiting? They take their time, but they always answer." end
    if hour >= 20 then return "Nearly closing time. But for you I have a minute." end
    return before > 4 and "You could work here by now. What is it today?" or "Back again. What can I do for you?"
  end
  local function permits(name, ped)                -- which one
    local my, at, options = H.my(), H.facts(), {}
    for _, k in ipairs(L.ORDER) do
      local why = L.why(my, k, at)
      options[#options + 1] = {id = k, text = L.INFO[k].name, right = L.INFO[k].fee > 0 and "$" .. S.cost(L.INFO[k].fee) or nil, why = why}
    end
    options[#options + 1] = {id = "bye", text = "Not today"}
    talk(name, ped, "Which one? What is grey still lacks something, and it says what.", options, function(k) if L.INFO[k] then reason(k, name, ped) end end)
  end
  local function away(ped) return function() H.hands.put(S.me()); talk(ped.name, ped.ped, "Better. Now, what is it?", {{id = "go", text = "The paperwork"}, {id = "bye", text = "Nothing"}}, function(id) if id == "go" then ped.again() end end) end end
  local function counter(name, ped, where)
    local my = H.my()
    if not my.begun then return end
    local function again() vh.after(300, function() counter(name, ped, where) end) end
    if armed() then
      return talk(name, ped, where == "police" and "Gun away! Now. Then we can talk." or "Not in here. Put it away, and I put the coffee on.", {{id = "put", text = "Sorry"}, {id = "bye", text = "Then not"}},
        function(id) if id == "put" then away({name = name, ped = ped, again = again})() end end)
    end
    local before = met(name)
    local o, waiting, stored, some = {}, 0, 0, 0
    for _, e in pairs(my.guns) do if e.stored then stored = stored + 1 elseif not e.gone then some = some + 1 end end
    for _, g in ipairs(L.list(my)) do if g.state == "waiting" then waiting = waiting + 1 end end
    if my.rest and my.rest.kind == "contacts" and where == "police" then o[#o + 1] = {id = "appointment", text = "I am here for the appointment"} end
    if L.banned(my) then
      o[#o + 1] = {id = "give", text = "I hand my guns in", why = some == 0 and "There is nothing to hand in" or nil}
      if my.ban.till ~= "good" then o[#o + 1] = {id = "calm", text = "The course against violence", right = W.coursePrice("calm") > 0 and "$" .. S.cost(W.coursePrice("calm")) or nil, why = W.courseWhy("calm")} end
    else
      o[#o + 1] = {id = "permit", text = "I need a permit"}
      if where ~= "police" then
        for _, k in ipairs({"hand", "hunt"}) do if not my.course[k] then o[#o + 1] = {id = k, text = COURSE.title[k], right = W.coursePrice(k) > 0 and "$" .. S.cost(W.coursePrice(k)) or "free"} end end
        if waiting > 0 then o[#o + 1] = {id = "when", text = "When is my gun released?"} end
      end
      if stored > 0 then o[#o + 1] = {id = "fetch", text = "I fetch my guns"} end
    end
    o[#o + 1] = {id = "bye", text = "Nothing, thank you"}
    talk(name, ped, greeting(name, before), o, function(id)
      if id == "permit" then permits(name, ped)
      elseif COURSE.title[id] then W.teach(id, ped)
      elseif id == "give" then H.handIn(where == "police" and "at the station" or "at the shop"); talk(name, ped, "All written down. You get every one of them back.", {{id = "bye", text = "Good"}}, function() end)
      elseif id == "fetch" then H.fetch(); talk(name, ped, "Here they are. Count them, if you like.", {{id = "bye", text = "All there"}}, function() end)
      elseif id == "appointment" then
        talk(name, ped, "Three times in one week. What is going on with you?", {{id = "a", text = "A bad week. It will not happen again"}, {id = "b", text = "Wrong place, wrong time"}, {id = "c", text = "That is none of your business"}}, function(a)
          H.appointment()
          talk(name, ped, a == "c" and "It is, as long as you want to have a gun. You may go, but I remember faces." or "Good. I believe you once. Your permits count again.", {{id = "bye", text = "Thank you"}}, function() end)
        end)
      elseif id == "when" then
        local first                                -- the one that is ready next
        for _, g in ipairs(L.list(my)) do if g.state == "waiting" and (not first or g.left < first.left) then first = g end end
        talk(name, ped, first and first.name .. (H.real(first.left) == 1 and ": in about one real minute." or ": in about " .. H.real(first.left) .. " real minutes.") or "All released. Off you go.", {{id = "bye", text = "Good"}}, function() end)
      end
    end)
  end
  W.counter = counter

  -- ---------------------------------------------------------------- the range: ten hits, and the barrel down the range
  local run                                        -- {at, hits, faults, set, till, shotAt, q}
  local SHOTS = 15                                 -- dollars
  function W.practising() return run ~= nil end
  local function endRun(text, done, keep)         -- keep: it was not you who ended it (a mission, a load, the part goes): the fee counts for the next ten
    local r = run
    run = nil
    if not r then return end
    vh.task_line("range")
    if r.set then S.strike(r.set) end
    local my = H.my()
    if not keep then my.rangePaid = nil end
    if r.hits > my.hits then my.hits = r.hits end
    if done and my.lastVisit < math.floor(my.clock / L.DAY) then my.visits, my.lastVisit = my.visits + 1, math.floor(my.clock / L.DAY) end
    vh.note{kind = done and "receipt" or "info", title = "Shooting range", text = text, seconds = 8}
    log("range: %d hits, %d faults, %d targets, visits %d: %s", r.hits, r.faults, r.set and #r.set or 0, my.visits, text)
    H.changed()
  end
  function W.practise(ped)
    if run or not S.me() then return end
    local my = H.my()
    if not my.rangePaid then                       -- paid once, like a course: a run that was broken off is not paid again
      if not H.pay(SHOTS, "Shooting range") then return end
      my.rangePaid = true
      H.save()
    end
    local me = S.me()
    local at, h = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me) or 0
    run = {at = {x = at.x, y = at.y, z = at.z}, hits = 0, faults = 0, shots = 0, till = vh.ticks() + 300000, shotAt = 0, ped = ped}
    vh.after(0, function()                         -- three targets ahead of you, 9, 12 and 15 m away; without them each safe shot counts
      local r, list = run, {}
      if not r then return end
      for i, d in ipairs({9, 12, 15}) do
        local a = h + (i - 2) * -0.16
        list[i] = {model = {"prop_am_range_target_01a", "prop_am_target_comp_01a"}, at = {x = at.x - math.sin(a) * d, y = at.y + math.cos(a) * d, z = at.z - 0.9}, heading = h}
      end
      local set = vh.has("spawn_object") and S.things(list)
      if run ~= r then if set then S.strike(set) end return end
      r.set = set and #set > 0 and set or nil
      log("range: %d targets stand", r.set and #r.set or 0)
    end)
    talk(KEEPER, ped, "Ten hits. The barrel points at the targets or at the ground, never at anybody. Take your gun out when you are ready.", {{id = "go", text = "Ready"}}, function() end)
  end
  local function range(ped)
    local before = met(KEEPER)
    local my = H.my()
    if not my.begun then return end
    if L.banned(my) then return talk(KEEPER, ped, "Not with a ban, my friend. Marlene has a course for that, and I keep your place free.", {{id = "calm", text = "The course against violence", why = W.courseWhy("calm")}, {id = "bye", text = "All right"}}, function(id) if id == "calm" then W.teach("calm", ped) end end) end
    local o = {{id = "go", text = "Ten hits, please", right = my.rangePaid and "paid" or "$" .. S.cost(SHOTS)}}
    for _, k in ipairs({"hand", "hunt"}) do if not my.course[k] then o[#o + 1] = {id = k, text = COURSE.title[k], right = W.coursePrice(k) > 0 and "$" .. S.cost(W.coursePrice(k)) or "free"} end end
    o[#o + 1] = {id = "bye", text = "Only looking"}
    talk(KEEPER, ped, before == 0 and "First time? I am Cruz. Ears on, eyes open, and you do what I say." or my.hits >= L.HITS and "My best customer. The usual?" or "Back again. Last time it was " .. my.hits .. " of ten. Shall we?", o,
      function(id) if id == "go" then W.practise(ped) elseif COURSE.title[id] then W.teach(id, ped) end end)
  end
  W.range = range
  vh.every(200, function()
    local r, me = run, S.me()
    if not r then return end
    if not me or not S.alive(me) or H.mission() then return endRun("Broken off. What you hit counts, and your fee counts for the next ten.", false, true) end
    local now = vh.ticks()
    if S.far(S.pos(me), r.at) > 40 then return endRun("You left. What you hit counts.") end
    if now > r.till then return endRun("Time is up. What you hit counts.") end
    local e = H.hands.key(me) and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true and vh.aimed_entity(60)
    if e and n("ENTITY::IS_ENTITY_A_PED", e) == true and S.alive(e) and now - (r.faultAt or -1e9) > 4000 then
      r.faults, r.faultAt = r.faults + 1, now
      if r.faults >= 3 then return endRun("Cruz sends you home: you aimed at people. What you hit counts.") end
      vh.notify("Cruz Ybarra: The barrel! Down the range, not at people")
    end
    local hit = false
    if r.set then
      for _, t in ipairs(r.set) do
        if S.there(t) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", t, me, true, false) == true then n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", t); hit = true end
      end
    elseif n("PED::IS_PED_SHOOTING", me) == true and not (e and n("ENTITY::IS_ENTITY_A_PED", e) == true) then hit = true end
    if hit and now - r.shotAt > 250 then r.hits, r.shotAt = r.hits + 1, now end
    if r.hits >= L.HITS then return endRun("Ten hits. That is written down, for the carry permit and for collectors.", true) end
    if now - (r.lineAt or -1e9) >= 600 then r.lineAt = now; vh.task_line("range", {left = "Shooting range", mid = r.hits .. " of " .. L.HITS .. " hits", right = r.faults > 0 and r.faults .. " warnings" or "", progress = r.hits / L.HITS}) end
  end)

  -- ---------------------------------------------------------------- who stands there
  local post, tryAt, building, prompt = nil, -1e9, false, nil      -- {place, q, name}; prompt = {id, place}
  local measured = {}
  local function use(p, name, ped) if p.kind == "range" then range(ped) else counter(name, ped, p.kind) end end
  local function nameOf(p) return p.kind == "range" and KEEPER or p.kind == "police" and "Desk officer" or NAMES[(vh.joaat(p.name) & 0xFFFFFFFF) % CLERKS + 1] end
  -- Do you stand at a building? The points on the map were set by people, most on the roof of the house: 45 m around one was half the
  -- block. So near the point, and a wall within REACH metres of you (2026-12-30).
  local function atWall(p, reach)
    if not vh.has("ray") then return true end
    for i = 0, 7 do
      local x, y = math.cos(i * math.pi / 4) * reach, math.sin(i * math.pi / 4) * reach
      local hit = vh.ray({x = p.x, y = p.y, z = p.z + 0.3}, {x = p.x + x, y = p.y + y, z = p.z + 0.3}, {what = "world"})
      if hit and math.abs(hit.nz or 0) < 0.5 then return true end
    end
    return false
  end
  local lookAt = 0
  local function unprompt() if prompt then vh.note_close(prompt.id); prompt = nil end end
  local function unpost(why) local p = post; post = nil; if p and not p.q.over then S.leave(p.q, why) end end
  local function doorstep(p)                       -- beside the road, towards the shop
    local road, deg = vh.road_near({x = p.x, y = p.y, z = p.z}, 120)
    local d = road and S.far(road, p)
    if not road or d > 120 then return nil end
    local at = S.beside(road, p, deg, 6)
    return {x = at.x, y = at.y, z = road.z + 0.3}, math.atan(-(road.x - p.x), road.y - p.y), d
  end
  local function stand(p)
    building = true
    vh.after(0, function()
      local at, way, d = doorstep(p)
      local me = S.me()
      building = false
      if not me then return end
      if at and S.seen(at) and S.far(at, S.pos(me)) < 45 then return end      -- you would see them appear
      tryAt = vh.ticks() + 60000
      if not at then return log("%s: no road", p.name) end
      local name = nameOf(p)
      local woman = name == "Nora Quist" or name == "Ivy Marsh"
      local q, why = S.person{model = p.kind == "range" and MODEL.range or MODEL.gun[woman and 2 or 1], at = at, heading = way, pose = p.kind == "range" and "arms" or "clipboard", name = name, text = "Talk to " .. name, radius = 3,
        on_use = function(q) use(p, name, q.ped) end, gone = function() if post and post.place == p then post.q.over = true; post = nil end end}
      if q then post = {place = p, q = q, name = name}; unprompt() end
      log("%s: %s, %.0f m from the road", p.name, q and name .. " stands there" or "nobody (" .. tostring(why) .. ")", d)
    end)
  end
  vh.every(1500, function()
    local me = S.me()
    if not me or not H.my() or not H.my().begun or vh.paused() then return end
    local here = S.pos(me)
    if post and (not cfg.clerk or S.far(post.place, here) > 130) then unpost(cfg.clerk and "you left" or "switched off") end
    local p, d
    for _, kind in ipairs({"gun", "range", "police"}) do local q, f = W.nearest(kind, here); if q and (not d or f < d) then p, d = q, f end end
    if not p or panel or run or not S.free() or S.car(me) or d > 90 then return unprompt() end
    if d < 25 and not measured[p.name] then
      measured[p.name] = true
      local _, _, road = doorstep(p)
      vh.log(string.format("measure: V5 %s (%s): you stand %.0f m from the point, ground there %.1f, yours %.1f, road %s m away, inside %s: open", p.name, p.kind, d, p.z, here.z, road and string.format("%.0f", road) or "?",
        tostring((n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0)))
    end
    if cfg.clerk and p.kind ~= "police" and not post and not building and vh.ticks() > tryAt and S.room() > 0 then stand(p) end
    if prompt and S.far(prompt.at, here) > 4 then unprompt() end
    if d < 30 and not (post and post.place == p) then
      if (not prompt or prompt.place ~= p) and vh.ticks() > lookAt then
        unprompt()
        lookAt = vh.ticks() + 1000
        if not atWall(here, 5) then return end
        local name = nameOf(p)
        prompt = {place = p, at = here, id = vh.prompt{text = p.kind == "police" and "Gun desk" or p.kind == "range" and "Shooting range: " .. name or "Gun shop: " .. name, at = here, radius = 3, on_use = function() use(p, name) end}}
      end
    else unprompt() end
  end)

  -- ---------------------------------------------------------------- a gun in your hand: officers, passers-by, whoever you aim at
  local seen, lookAt, wordAt, aim = nil, 0, 0, nil      -- {q, at}
  local function human(p) return n("PED::IS_PED_HUMAN", p) == true and S.alive(p) and not (vh.has("story_person") and vh.story_person(p)) end
  local isCop = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
  local function sees(p, ped) return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, ped, true, false) == true end
  function W.hand(ped, g, locked, defending)       -- four times a second; looks round once a second
    local now = vh.ticks()
    if not g or defending or run or now < lookAt then if not g then seen, aim = nil, nil end return end
    lookAt = now + 1000
    if H.place(ped) or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then seen, aim = nil, nil return end
    local cop, passer, others, here = nil, nil, 0, S.pos(ped)
    for _, p in ipairs(vh.nearby_people(40, 24)) do
      if p ~= ped and human(p) then
        if isCop(p) then cop = cop or cfg.officers and sees(p, ped) and p or nil
        else
          local d = S.far(S.pos(p), here)          -- asked once for each of them, not four times
          if d < 25 then others = others + 1; if not passer and d < 9 then passer = p end end
        end
      end
    end
    -- somebody you hold it at, and who does not fight you
    local e = n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true and vh.aimed_entity(30)
    if e and n("ENTITY::IS_ENTITY_A_PED", e) == true and human(e) and n("PED::IS_PED_IN_COMBAT", e, ped) ~= true then
      aim = aim or now
      if now - aim >= 1000 and (cop or others >= 2) and now - (W.threatAt or -1e9) > 600000 then
        W.threatAt = now
        H.warned("You threatened somebody with a gun", {witness = not cop, who = cop and "an officer" or "a passer-by"})
        S.deed("threat", {seen = cop and "officer" or "witness", points = -3})
      end
    else aim = nil end
    if cop then
      vh.emit("marked_person", {from = "gun-law", who = tostring(cop), name = "Officer", kind = "officer"})
      if not seen then
        seen = {at = now}
        local j = H.look().hand
        vh.notify("Police: " .. (j and j.what ~= "ok" and j.what ~= "hand" and "Put the gun down, slowly!" or H.drunk() and "You have been drinking. Put the gun away!" or "Put that gun away, please"))
      elseif now - seen.at > 8000 and not seen.done then
        seen.done = true
        local j = H.look({closely = math.random(4) == 1}).hand
        if j and j.ok and H.drunk() then H.warned("You had been drinking, with a gun in your hand", {who = "an officer"})
        else H.caught(j, {from = "gun-law", who = "an officer", searched = j ~= nil and not j.ok}) end
      end
    elseif seen and now - seen.at > 15000 then seen = nil end
    if passer and cfg.crowd and not cop and now - wordAt > 25000 then
      wordAt = now
      vh.emit("talk_say", {who = tostring(passer), moment = "open_carry"})
    end
  end
  local LINES = [[
@open_carry
* | Is that real?
* | I am going to the other side of the street
nervous | Please. I have children
nervous | I saw nothing, I am leaving
hot | Put that away, this is not the Wild West
hot | You feel big with that, do you?
easy | Easy. Nobody wants any trouble here
tourist | They told us about this. Nobody believes us at home
old | In my day we settled that with words
rural | Nice piece. But the holster is for walking about
office | I am calling somebody
shop | Not in front of my shop, please
crook | Put it away, you scare the customers
guard | Excuse me. I have to ask you to put that away
permit rural | You have papers for it, I hope. So have I
night | At this hour, and with that? I am gone
@ask
> Where do I get a gun permit? | once -> permit_where
@permit_where
* | At any gun shop. First a course, then they look you up
police | Course, application, wait for the letter. In that order
gang | A what?
crook | You? I know somebody who does not ask for one
rural | Marlene does the course. Tell her you know me
nervous | I would rather not talk about guns
permit | You have one already. It shows, you look after it]]
  local function lines() vh.emit("talk_lines", {from = "Gun permits", words = {"permit"}, text = LINES}) end
  vh.after(3000, lines)
  W.LINES = LINES

  -- ---------------------------------------------------------------- a visit at home during a ban
  local function visitDate(d) S.date("visit", "An officer looks in about your guns", d, 18) end
  function W.dates() local v = H.my().visit; if v and not v.done then visitDate(v.day) end end
  local function found(ped)                        -- the look round your home
    local my, left = H.my(), 0
    for _, e in pairs(my.guns) do if not e.stored and not e.gone and not e.lost and not (e.seized and e.seized > my.clock) and not (e.from == "menu" and L.menuFree) then left = left + 1 end end
    local v = my.visit
    v.done, v.at = true, my.clock
    if left == 0 then
      if my.ban.till ~= "good" then my.ban.till = math.max(my.clock + 60, my.ban.till - L.DAY) end
      talk("Officer Reyes", ped, "Nothing here. I write that down, it takes a day off your ban. Have a quiet evening.", {{id = "bye", text = "Thank you"}}, function() end)
      H.changed()
    else
      talk("Officer Reyes", ped, "And what is this in the cupboard? You had a whole day to bring it in.", {{id = "bye", text = "I forgot"}}, function() end)
      for key in pairs(H.hands.have) do
        local e = L.entry(my, key)
        if e and not e.stored and not (e.seized and e.seized > my.clock) and not (e.from == "menu" and L.menuFree) then return H.caught({what = "banned", ok = false, grade = 3, fine = 1000, name = e.name, key = key, class = e.class, hot = e.hot, todo = "Hand your guns in"}, {from = "gun-law", who = "Officer Reyes", searched = true}) end
      end
    end
  end
  vh.every(5000, function()
    local my = H.my()
    if not my or not my.begun or not cfg.visits or not L.banned(my) then return end
    local v, today = my.visit, S.day()
    if my.ban.late and H.atHome() and (not v or v.done and my.clock - v.at >= 5 * L.DAY) then      -- by letter first, for the next evening
      my.visit = {day = today + 1}
      H.letter("A visit", "Tomorrow between 18 and 21 o'clock an officer looks in at your home and sees whether there are guns. If you are not there, he comes another day.", "ban")
      visitDate(today + 1)
      H.save()
      return
    end
    if not v or v.done then return end
    local hour = S.hour()
    if v.day > today + 2 then v.day = today + 1 end  -- an older save
    if today > v.day or today == v.day and hour >= 21 then v.done, v.at = true, my.clock; S.undate("visit"); H.save() return end      -- you were not there: another day
    if today == v.day and hour >= 18 and H.atHome() and not v.open and S.mayCall() and not S.car(S.me()) then
      S.called()
      v.open = true
      S.undate("visit")
      local before = met("Officer Reyes")
      local function door(ped)
        talk("Officer Reyes", ped, before == 0 and "Good evening. It is about your gun ban. May I look round for a moment?" or "Me again. You know how it goes. May I?", {{id = "yes", text = "Come in"}, {id = "no", text = "Not without a warrant"}}, function(id)
          v.open = nil
          if not L.banned(my) then return end
          if id == "yes" then return found(ped) end
          v.done, v.at = true, my.clock - 3 * L.DAY      -- in two days again
          talk("Officer Reyes", ped, "That is your right. Then I come back, and I write down that you said so.", {{id = "bye", text = "Do that"}}, function() end)
          H.save()
        end)
      end
      door()
    end
  end)

  -- people who vouch for you: the register knows them; without it one of your own acquaintances does
  local asked, known = false, nil
  local function vouched(list)
    if not asked or not H.my() then return end
    asked = false
    local c = 0
    for _, p in ipairs(list) do if type(p) == "table" and p.name then c = c + 1 end end
    if c == 0 then return H.say("nobody would vouch for you at the moment. People you are friendly with might") end
    if L.cut(H.my(), "vouch", c) then H.say(c == 1 and "somebody vouches for you: your ban is one day shorter" or "people vouch for you: your ban is " .. math.min(3, c) .. " days shorter"); H.changed() end
  end
  vh.on("vouch", function(_, v) if type(v) == "table" and v.id == "gun-law.ban" and type(v.list) == "table" then vouched(v.list) end end)
  vh.on("known", function(_, v) if type(v) == "table" and type(v.list) == "table" then known = v.list end end)
  function W.vouch()
    if L.cutWhy(H.my(), "vouch") or asked then return end
    asked = true
    vh.emit("vouch_ask", {id = "gun-law.ban", ["for"] = "gun", n = 3})
    vh.emit("known_ask", {})
    vh.after(1500, function()                      -- no register: whoever likes you, out of Conversations
      local list = {}
      for _, p in ipairs(known or {}) do if type(p) == "table" and p.name and (tonumber(p.mood) or 0) >= 2 then list[#list + 1] = p end end
      vouched(list)
    end)
  end
  function W.stop()
    endRun("Broken off. What you hit counts, and your fee counts for the next ten.", false, true)
    lesson = nil
    if panel then vh.note_close(panel); panel = nil end
    unprompt()
    unpost("stopped")
  end
  function W.turn() lesson = nil if panel then vh.note_close(panel) panel = nil end end      -- another one is played: what was said, was not said to them
  vh.on("player_spawned", function() W.turn() run, lesson, seen, aim = nil, nil, nil, nil; vh.task_line("range"); unprompt(); post = nil end)
  return W
end
