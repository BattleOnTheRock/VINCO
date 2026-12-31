-- Work for the gangs, and a rank in each of them, 0 (Unknown) to 5 (Confidant). Part of Street life (main.lua loads it).
-- Both switches are off when you start: "Ranks in the gangs" (jobs, ranks) and "Gangs clash" (two gangs go for each other).
-- What helps one harms the other: the gang whose place is nearest to theirs likes you a little less after each job.
return function(H)
  local vh, S, n, KINDS, STEP = H.vh, H.S, H.n, H.KINDS, H.STEP
  local pos, dist, alive, finish, mark, money, GANGS = H.pos, H.dist, H.alive, H.finish, H.mark, H.money, H.GANGS
  local R = {}
  local NAMES = {[0] = "Unknown", "Errand runner", "Familiar face", "Trusted", "Right hand", "Confidant"}
  local NEED = {1, 3, 6, 10, 15}                 -- jobs done for each rank
  function R.of(id)                              -- while they dislike you a rank is worth nothing
    local g = H.gangs()[id]
    if not g or g.v <= 35 then return 0 end
    local r = 0
    for i, jobs in ipairs(NEED) do if (tonumber(g.jobs) or 0) >= jobs then r = i end end
    return r
  end
  function R.name(id) return NAMES[R.of(id)] end
  function R.rival(id)                           -- the gang you know whose place is nearest to theirs
    local all = H.gangs()
    local g, best, far = all[id], nil, 1e12
    for other, o in pairs(all) do
      if other ~= id and GANGS[other] and o.x and g and g.x then
        local d = (o.x - g.x) ^ 2 + (o.y - g.y) ^ 2
        if d < far or d == far and other < best then best, far = other, d end
      end
    end
    return best
  end
  local function done(id, text, sum, points)     -- a job is done: money, friendship, and maybe the next rank
    local was = R.of(id)
    finish(text, math.floor(sum * (1 + was * 0.1)))
    local g = H.gangs()[id]
    if not g then return end
    g.jobs = (tonumber(g.jobs) or 0) + 1
    H.opinion(id, points, "a job")
    local rival = R.rival(id)
    if rival then H.opinion(rival, -4, "you work for " .. id) end
    if R.of(id) > was then vh.notify(GANGS[id] .. " call you: " .. R.name(id):lower()) end
  end
  local function here(p, foot)                   -- somebody of a gang who gives you work
    local g = H.near()
    if not H.cfg().ranks or not H.cfg().gangs or not g or not alive(g.ped) or H.gangs()[g.id].v <= 35 or foot and not H.onFoot(p) then return nil end
    return g
  end
  local function begin(g, line, late)
    local ev = H.ev()
    ev.gang, ev.line, ev.late, ev.lateDeed, ev.fights, ev.dirty = g.id, line, late, 0, true, true
    return ev
  end

  KINDS.guard = function(p)
    local g = here(p)
    if not g then return false end
    local ev = begin(g, "Stand guard for " .. GANGS[g.id] .. ": stay in the circle for 60 s", "Nobody stood guard")
    ev.goal, ev.kept, ev.last = pos(g.ped), 0, vh.ticks()
    ev.limit = math.max(180, H.cfg().limit)
    H.markSpot(ev.goal, "yellow")
    return true
  end
  STEP.guard = function(_, at, now)
    local ev = H.ev()
    local d = dist(at, ev.goal)
    if d < 12 then ev.kept = ev.kept + math.min(1000, now - ev.last) end
    ev.last = now
    if d > 60 then
      local id = ev.gang
      finish("You left your post")
      return H.opinion(id, -4, "left the post")
    end
    if ev.kept >= 60000 then return done(ev.gang, "All quiet. " .. GANGS[ev.gang] .. " pay you", money(100, 200), 6) end
  end

  KINDS.drive = function(p)
    local g = here(p)
    if not g or not vh.has("road_near") then return false end
    local ev = begin(g, "Drive one of " .. GANGS[g.id] .. ": stop beside them in a car", "They found another car")
    ev.rider, ev.people, ev.limit = g.ped, {g.ped}, 240
    H.hold(g.ped); mark(g.ped, "green")
    return true
  end
  STEP.drive = function(p, at, now)
    local ev = H.ev()
    local r = ev.rider
    if not alive(r) then return finish("They are dead", nil, -4) end
    local car = S.car(p)
    if not ev.goal then
      if dist(pos(r), at) > 120 then return finish("They look for somebody else") end
      if car and S.car(r) == car then
        local goal
        for _ = 1, 8 do                          -- the game knows roads about 400 m around you
          local angle, far = math.random() * 2 * math.pi, 300 + math.random() * 100
          goal = vh.road_near({x = at.x + math.cos(angle) * far, y = at.y + math.sin(angle) * far, z = at.z})
          if goal and dist(goal, at) >= 200 then break end
          goal = nil
        end
        if not goal then return finish("They want to get out: no way there") end
        ev.goal, ev.line = goal, "Drive to the marker"
        ev.limit = math.max(150, math.floor(dist(goal, at) / 3)) + (now - ev.started) // 1000
        H.markSpot(goal, "yellow")
        vh.emit("guide_to", {name = "Their goal", x = goal.x, y = goal.y, z = goal.z, from = "street-life"})
      elseif car and dist(pos(r), at) < 12 and n("ENTITY::GET_ENTITY_SPEED", car) < 1 and now >= (ev.nextStep or 0) then
        ev.tries, ev.nextStep = (ev.tries or 0) + 1, now + 12000
        if ev.tries > 3 then return finish("They would rather walk") end
        n("TASK::TASK_ENTER_VEHICLE", r, car, 15000, 0, 1.5, 0)
      end
      return
    end
    if dist(pos(r), at) > 60 then return finish("You lost them on the way") end
    if car and dist(at, ev.goal) < 18 and n("ENTITY::GET_ENTITY_SPEED", car) < 1.5 then
      n("TASK::TASK_LEAVE_VEHICLE", r, car, 0, nil, 0, 0)
      ev.people = {}                              -- out of the car first, then on their way
      H.later(4000, r)
      return done(ev.gang, "They get out without a word. " .. GANGS[ev.gang] .. " pay you", money(180, 320), 7)
    end
  end

  KINDS.warn = function(p)
    local g = here(p)
    if not g then return false end
    local who
    for _, q in ipairs(H.candidates(20, 70)) do if not H.gangOf(q) then who = q break end end
    if not who then return false end
    local ev = begin(g, "A warning from " .. GANGS[g.id] .. ": talk to the marked person", "They are gone")
    ev.people, ev.can = {who}, true
    H.hold(who); mark(who, "red")
    n("TASK::TASK_STAND_STILL", who, 90000)
    return true
  end
  STEP.warn = function(p, at)
    local ev = H.ev()
    local who = ev.people[1]
    if not alive(who) then return finish("They are dead. A warning was all they wanted", nil, -6) end
    local d = dist(pos(who), at)
    if d > 150 then return finish("They are gone") end
    if d < 3.5 and H.onFoot(p) then
      H.ask({ped = who, name = "The marked person", text = "\"What do you want? I have no trouble with anybody.\"", seconds = 25, options = {
        {id = "tell", text = "Stay out of this street"}, {id = "spare", text = "Go away for a while. I saw nobody"}, {id = "no", text = "Wrong person"}}})
    elseif d > 8 and not ev.panel then ev.told = nil end
    local pick = ev.pick or ev.yes and "tell"
    ev.pick, ev.yes = nil, nil
    if not pick then return end
    if d > 5 then ev.told = nil return vh.notify("Stand next to them") end
    local id = ev.gang
    if pick == "no" then return finish() end
    H.flee(who, p)
    if pick == "tell" then
      done(id, "They understood. " .. GANGS[id] .. " pay you", money(80, 180), 5)
      S.deed("threat", {points = -2, seen = "witness"})
    else
      finish("They thank you and run. Nobody has to know", nil, 4)
      H.opinion(id, -5, "the warning did not work")
    end
  end

  -- ---------------------------------------------------------------- two gangs meet (in testing: never seen in the game)
  local clash, nextClash = nil, 0
  local function endClash()
    if not clash then return end
    for _, q in ipairs(clash.people) do H.release(q) end
    vh.log("street-life: the clash is over")
    clash = nil
  end
  local function sides()                         -- two gangs in this street: up to two of each
    local of, order = {}, {}
    for _, q in ipairs(vh.nearby_people(60, 32)) do
      local id = H.gangOf(q)
      if id and alive(q) and H.onFoot(q) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q) then
        if not of[id] then of[id] = {}; order[#order + 1] = id end
        if #of[id] < 2 then table.insert(of[id], q) end
      end
    end
    if #order >= 2 then return of[order[1]], of[order[2]], order[1], order[2] end
  end
  local function start()
    local a, b, x, y = sides()
    if not a then return false end
    clash = {people = {}, till = vh.ticks() + 40000, police = vh.ticks() + 8000}
    for i = 1, math.max(#a, #b) do
      local p, q = a[i] or a[1], b[i] or b[1]
      if a[i] then clash.people[#clash.people + 1] = p; H.hold(p); n("TASK::TASK_COMBAT_PED", p, q, 0, 2, 0, 0) end
      if b[i] then clash.people[#clash.people + 1] = q; H.hold(q); n("TASK::TASK_COMBAT_PED", q, p, 0, 2, 0, 0) end
    end
    vh.notify(GANGS[x] .. " and " .. GANGS[y] .. " go for each other. Keep away")
    vh.log("street-life: clash of " .. x .. " and " .. y .. ", " .. #clash.people .. " people")
    S.news(GANGS[x] .. " and " .. GANGS[y] .. " fight in the open street", {kind = "crime", big = true})
    return true
  end
  vh.every(2000, function()
    local now = vh.ticks()
    if clash then
      if now > clash.till then return endClash() end
      if clash.police and now > clash.police then      -- an officer who is there anyway takes one of them
        clash.police = nil
        for i, q in ipairs(clash.people) do
          if alive(q) and H.officerNear(q) then
            table.remove(clash.people, i)
            H.arrested(q)
            vh.notify("The police step in")
            vh.log("street-life: the police step in")
            return
          end
        end
        vh.log("street-life: no officer near the clash")
      end
      return
    end
    if not H.cfg().clash or H.ev() or now < nextClash or not S.mayCall() then return end
    nextClash = now + 60000
    if math.random(100) <= 30 and start() then S.called(); nextClash = now + 1200000 end
  end)
  function R.clash()
    if clash then return vh.notify("One is going on") end
    if not start() then vh.notify("It takes people of two gangs in one street") end
  end
  function R.stop() endClash() end
  function R.text()
    if not H.cfg().ranks then return "off" end
    local list = {}
    for id in pairs(H.gangs()) do if GANGS[id] and R.of(id) > 0 then list[#list + 1] = GANGS[id] .. ": " .. R.name(id) end end
    table.sort(list)
    return #list > 0 and table.concat(list, ", ") or "none yet"
  end
  return R
end
