-- City jobs, a call of the fire service from the way there to the grade. The fire itself is in blaze.lua, your crew, clothes and engine in
-- firecrew.lua, the calls without a burning car in firecalls.lua, what lit it in firecause.lua.
--   first look   walk round it once: each side shows what is there, somebody in the car, a tank that hisses, wires. What you do not see comes later
--   first order  what comes first? It is done by your colleague, or by you when you are alone. People, then wires, then a tank, then the flames
--   at work      you fight one seat after the other, your crew carries out one order each, the hurt get worse meanwhile
--   the end      nobody left inside, no flames; what still glows is your decision: wet it, or call it out and hope
--   the grade    every call begins with 100 points; what you did wrong costs some, and the sheet says what. It weighs the pay by a half to 1.15
-- Every question answers itself in a harmless way, every wrong step costs something, and nobody dies of it: who is badly hurt goes to a hospital.
-- In testing: not seen in the game yet. The log says each step.

return function(vh, H)                           -- H: S, J, n, log, cfg, job, rank, sheet, call, set, finish, broken, noSpawn, carSpot, roadSpot, beside, person, burningCar, mark, lookAgain, ... (main.lua)
  local S, J, n = H.S, H.J, H.n
  local FJ = {}
  local function log(...) H.log("fire: " .. string.format(...)) end
  local C                                        -- firecrew.lua
  local B = load(vh.read_file("blaze.lua"), "=blaze")()(vh, {S = S, n = n, log = H.log, storm = function() return H.storm() == "on" end, engine = function() return C.engine() end, dressed = function() return C.dressed() end})
  C = load(vh.read_file("firecrew.lua"), "=firecrew")()(vh, H, B)
  FJ.B, FJ.C = B, C
  local LOOK, LIMIT, LONG = 40000, 330000, 150000      -- ms: the first look; at the scene at most; burning before you are there
  local CLOSE = 45                               -- metres: you are at the scene
  local c                                        -- the call: main.lua holds the same table
  local STORY = {}                               -- the other kinds of calls: name -> {start(o), step(c, now, dt, p, here), line(c, now), clear(c)}
  FJ.STORY = STORY
  local W = {}                                   -- what the other files share: hint, ask, offer, ...
  FJ.W = W

  -- ---------------------------------------------------------------- small things
  function W.now() return c end
  function W.hint(text, ms) if c then c.hint, c.hintTill = text, vh.ticks() + (ms or 6000) end end      -- in the line of the job, no notice
  function W.fault(points, text)                 -- the same mistake costs once
    if not c then return end
    for _, f in ipairs(c.faults) do if f.text == text then return end end
    c.faults[#c.faults + 1] = {points = points, text = text}
    log("-%d: %s", points, text)
  end
  function W.good(points, text) if c then c.plus = c.plus + points log("+%d: %s", points, text) end end
  function W.grade(x)
    local sum = 100 + x.plus
    for _, f in ipairs(x.faults) do sum = sum - f.points end
    sum = math.max(0, math.min(115, sum))
    local letter = sum >= 85 and "A" or sum >= 65 and "B" or sum >= 40 and "C" or "D"
    return letter, sum, ({A = 5, B = 4, C = 3, D = 2})[letter]
  end
  function W.drop(id) local x = c and c.prompts[id] if x then vh.note_close(x) c.prompts[id] = nil end end
  function W.offer(id, on, text, at, fn, radius)      -- a prompt that is there as long as ON is true; at: a place, or a person or car
    if not c then return end
    if not on then return W.drop(id) end
    if c.prompts[id] or c.asking then return end
    local mine = c
    local o = {text = text, radius = radius or 2.5, on_use = function() if c == mine and not c.asking and not c.hands then fn() end end}
    if type(at) == "table" and at.x then o.at = {x = at.x, y = at.y, z = at.z} else o.entity = at end
    c.prompts[id] = vh.prompt(o)
  end
  function W.ask(o)                              -- one question at a time; fn(id or nil) is called once, unless the call is over
    if not c or c.asking then return false end
    local mine, fn = c, o.fn
    c.asking = true
    local id = vh.talk{ped = o.ped, name = o.name or "You", side = o.side, text = o.text, seconds = o.seconds or 25, options = o.options, on_answer = function(answer)
      if c ~= mine then return end
      c.asking = nil
      fn(answer)
    end}
    if not id then c.asking = nil fn(nil) return false end      -- no panel can come now: as if nobody had answered
    if c == mine and c.asking then c.asking = id end
    return true
  end
  function W.hands(seconds, text, at, fn, pose)  -- something you do with your hands; walk away and it waits for you
    if not c or c.hands then return end
    c.hands = {left = seconds, all = seconds, text = text, at = {x = at.x, y = at.y, z = at.z}, fn = fn}
    if pose and H.cfg().kneel then S.pose(S.me(), pose) c.hands.pose = true end
  end
  function W.say(text)                           -- your colleague, or the radio
    local name, ped = C.name()
    W.tell(name, text, ped)
  end
  function W.tell(name, text, ped)               -- a talk that only says something; gone with the call
    if c.telling then vh.note_close(c.telling) end
    c.telling = vh.talk{ped = ped, name = name, text = text, seconds = 7}
  end
  function W.add(p) c.people[#c.people + 1] = p c.added[#c.added + 1] = vh.ticks() H.tellRoom() return p end
  function W.room()                              -- how many more there is room for. Who has just been added is not counted by the stage yet
    local fresh = 0
    for _, at in ipairs(c.added) do if vh.ticks() - at < 60 then fresh = fresh + 1 end end
    return S.room() - fresh
  end
  function W.upwind(m, turn)                     -- a place M metres from the middle, with the wind in the back
    local _, _, from = B.weather()
    local a = math.rad((from - 1) * 45) + (turn or 0)
    return {x = c.at.x + math.sin(a) * m, y = c.at.y + math.cos(a) * m, z = c.at.z}
  end
  function W.walk(p, at, speed) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = at.x, y = at.y, z = at.z}, speed or 1.4, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
  function W.things(id, list)                    -- into the world from a timer; gone with the call
    local mine = c
    c.sets[id] = c.sets[id] or false
    vh.after(0, function()
      if c ~= mine then return end
      local set = S.things(list)
      if c ~= mine then return S.strike(set) end
      c.sets[id] = set
      if not set or #set < #list then log("%s: %d of %d things could be put there", id, set and #set or 0, #list) end
    end)
  end
  function W.base(o)                             -- what every call of ours has
    local x = {kind = 1, people = {}, faults = {}, plus = 0, prompts = {}, sets = {}, facts = {}, phase = "way", sides = {}, held = 0, began = vh.ticks(), cones = 0, added = {}, looked = o.wreck == nil}
    for k, v in pairs(o) do x[k] = v end
    return x
  end
  function W.set(x) c = x H.set(x) end
  -- Handed on to a hospital: the part Hospital when it answers, else out of sight. Condition 0 to 100.
  function W.hospital(ped, condition)
    c.rides = (c.rides or 0) + 1
    vh.emit("hospital_ask", {id = H.ID .. ":fire" .. vh.ticks() .. ":" .. c.rides, from = H.ID, who = "person", ped = tostring(ped), ours = true, hurt = math.floor(100 - condition), at = {x = c.at.x, y = c.at.y, z = c.at.z}})
    c.sent = c.sent or {}
    c.sent[tostring(ped)] = true
  end
  function W.done(text, share, least, spared)    -- the call is over: SHARE of the pay, by the grade. LEAST: no better than so many stars. SPARED: not done, and nobody's fault
    local x = c
    if not x then return end
    local letter, points, stars = W.grade(x)
    local why
    table.sort(x.faults, function(a, b) return a.points > b.points end)
    if x.faults[1] then why = x.faults[1].text .. (x.faults[2] and ". " .. x.faults[2].text or "") end
    if least then stars = math.min(stars, least) end
    local pay = share and x.pay * share * (0.5 + 0.65 * points / 115) or nil
    local s = H.sheet()
    if s then
      s.lines = s.lines or {}
      if #s.lines < 20 then s.lines[#s.lines + 1] = {what = x.title, grade = pay and letter or "-", why = why or pay and "Nothing to say against it" or text} end
    end
    log("%s: %s, grade %s (%d), %.0f s, %d mistakes", x.title, text, letter, points, (vh.ticks() - x.began) / 1000, #x.faults)
    x.fin = pay ~= nil                           -- done: a shared scene goes on by itself; else it is called off (FJ.clear)
    H.finish("Fire service: " .. text .. (pay and ", grade " .. letter or "") .. (why and ". " .. why or ""), pay, stars, spared)
  end
  function W.other(text) W.done(text or "another crew takes over", c and c.fought and 0.5 or nil, 2) end

  -- ---------------------------------------------------------------- the calls with a fire
  local TELL = {car = "a car is burning", rubbish = "rubbish is burning at the road", grass = "the grass burns beside the road", power = "a power box is on fire", fuel = "fuel has run out and burns"}
  local PROPS = {
    rubbish = {"prop_am_dumpster_01a", "prop_am_binbag_01a", "prop_am_binbag_01a"},
    power = {"prop_am_electricbox_01a", "prop_am_fuse_box_01a"},
    fuel = {"prop_am_jerrycan_01a", "prop_am_oil_can_01a"},
  }
  local function pick()                          -- which fire: the weather has a say
    local rain = B.weather()
    local list = {{"car", 40}, {"rubbish", 22}, {"grass", rain > 0.2 and 0 or 20}, {"power", rain > 0.2 and 16 or 9}, {"fuel", 9}}
    local all = 0
    for _, q in ipairs(list) do all = all + q[2] end
    local r = math.random() * all
    for _, q in ipairs(list) do r = r - q[2] if r <= 0 then return q[1] end end
    return "car"
  end
  function FJ.start(kind)                        -- 1: a call, 5: a big call-out. In the place of START[1] and START[5]
    local name = kind == 1 and FJ.other and FJ.other() or nil
    if name then return STORY[name].start() end
    return FJ.fire(kind)
  end
  function W.open(o)                             -- a call of firecalls.lua: a place at the road, the marker, the words
    local at, h, d
    if o.at then at, h = vh.road_near(o.at) if at then d = S.far(at, S.pos(S.me())) end end
    if not at then at, h, d = H.carSpot(250, 600, o.off) end
    if not at then return nil end
    local spot = o.city and {x = o.at.x, y = o.at.y, z = o.at.z} or H.beside(at, h, o.off)
    local wreck
    if o.car then
      wreck = H.burningCar(spot, h)
      if not wreck then H.noSpawn() return nil end
    end
    W.set(W.base{story = o.story, title = o.title, at = spot, road = at, r = math.rad(h or 0), off = o.off, wreck = wreck, d = d, till = H.seconds((90 + d / 8) * H.cfg().time / 100), pay = o.pay + d / 3, incident = o.city, city = o.city and true or nil})
    H.mark(spot, o.mark, "red")
    c.text = o.text
    vh.notify(string.format("Fire service: %s, %s away", o.text, J.dist(d)))
    if FJ.called then FJ.called(c) end
    return c
  end
  function FJ.fire(kind, o)                      -- O: fire (its kind), title, text, at (a place already known)
    o = o or {}
    local what = kind == 5 and "car" or o.fire or pick()
    local off = what == "car" and 3.5 or what == "grass" and 6.5 or 4.5
    local at, h, d
    if o.at then at, h = vh.road_near(o.at) if at then d = S.far(at, S.pos(S.me())) end end
    if not at then at, h, d = H.carSpot(250, 600, off) end
    if not at then return end
    local spot = H.beside(at, h, off)
    if o.city then spot = {x = o.city.at.x, y = o.city.at.y, z = tonumber(o.city.at.z) or at.z} end
    local wreck
    if what == "car" and not o.city then
      wreck = H.burningCar(spot, h)
      if not wreck then return H.noSpawn() end
    end
    W.set(W.base{kind = kind, story = "fire", fire_ = what, at = spot, road = at, r = math.rad(h or 0), off = off, wreck = wreck, d = d, till = H.seconds((90 + d / 8) * H.cfg().time / 100),
      pay = ((kind == 5 and 700 or 380) + d / 3) * 1.0, title = o.title or B.KINDS[what].name, again = o.again, city = o.city and true or nil, incident = o.city and o.city.id or nil})
    -- What is true this time. In the car: its driver; beside the others somebody who did not get away.
    local inside = kind == 5 or math.random(100) <= (what == "car" and 45 or what == "power" and 0 or 30)
    if inside then c.wants = {what == "car" and "in" or "near"} end
    if kind == 5 then c.wants = {"in", "near"} end
    if o.city then c.wants = nil end             -- its people are not ours
    c.tank = not o.city and what ~= "power" and what ~= "grass" and math.random(100) <= 45
    c.strong = 0.35 + math.min(0.4, d / 1500)
    H.mark(spot, kind == 5 and "Big call-out" or "Fire", "red")
    c.text = o.text or kind == 5 and "a burning car and two people in danger" or TELL[what]
    vh.notify(string.format("%s: %s, %s away", kind == 5 and "Big call-out" or "Fire service", c.text, J.dist(d)))
    if FJ.called then FJ.called(c) end
  end
  local function along(m, side) return H.beside(c.road, math.deg(c.r), side or c.off, m) end
  W.along = along
  local function storyNear(at)                   -- nothing burns beside somebody of the story
    if not vh.has("story_person") then return false end
    for _, p in ipairs(vh.nearby_people(120, 48)) do if S.far(S.pos(p), at) < 25 and vh.story_person(p) == true then return true end end
    return false
  end
  local function prepare(p, here)                -- you come near: it is lit, and whoever is there is there
    H.lookAgain(S.far(here, c.at))
    c.ready = vh.ticks()
    if storyNear(c.at) then
      log("somebody of the story is there: the call goes to others")
      vh.notify("Fire service: another crew takes this one. Nobody blames you")
      return H.broken("cut short")
    end
    c.blaze = B.new(c.fire_, c.at, math.deg(c.r), {strong = c.strong, tank = c.tank, foreign = c.city})
    if not c.city then FJ.truth(c) end
    B.light(c.blaze)
    C.arrive(W.upwind(12))
    c.victims = {}
    for i, where in ipairs(c.wants or {}) do
      if W.room() < 1 then break end
      local q = H.person(where == "in" and along(-6) or along(3 + i, c.off - 1.5))
      if q then
        W.add(q)
        n("ENTITY::SET_ENTITY_PROOFS", q, 0xFF, false)      -- the fire of the game must not take them, ours does it by numbers
        if where == "in" and c.wreck then n("PED::SET_PED_INTO_VEHICLE", q, c.wreck, -1) else n("TASK::TASK_STAND_STILL", q, -1) end
        c.victims[#c.victims + 1] = {ped = q, where = where, condition = 95 - math.random(0, 20)}
      end
    end
    local props = PROPS[c.fire_]
    if props then
      local list = {}
      for i, m in ipairs(props) do list[i] = {model = m, at = along((i - 1) * 1.3 - 1, c.off + 0.8), heading = c.r} end
      W.things("props", list)
    end
    if c.blaze.live then c.switch = along(9, c.off + 0.5) W.things("switch", {{model = "prop_am_fuse_box_01a", at = c.switch, heading = c.r}}) end
    -- What a look round shows, each on its side
    local f = c.facts
    for _, v in ipairs(c.victims) do
      f[#f + 1] = {id = "people", v = v, at = v.where == "in" and along(0.5, c.off + 1.5) or S.pos(v.ped), text = v.where == "in" and "Somebody sits in the car" or "Somebody stands much too near"}
    end
    if c.blaze.tank then f[#f + 1] = {id = "tank", at = c.blaze.tank.seat, text = c.fire_ == "car" and "The tank hisses" or "A canister lies in it and hisses"} end
    if c.blaze.live then f[#f + 1] = {id = "power", at = c.switch, text = "Bare wires, and the box still hums"} end
    if c.kind == 5 and #c.victims > 0 then FJ.share(c) end
    if c.fire_ == "fuel" then f[#f + 1] = {id = "fuel", at = along(-2), text = "Fuel on the ground. It floats on water"} end
  end
  local function known(id) for _, f in ipairs(c.facts) do if f.id == id and f.seen then return f end end end
  W.known = known
  local function hidden(id) for _, f in ipairs(c.facts) do if f.id == id and not f.seen then return f end end end
  local function see(f, late)
    f.seen = true
    log("seen%s: %s", late and " too late" or "", f.text)
    W.hint(f.text, 7000)
    if late then W.fault(10, "You did not look round first") end
  end

  -- ---------------------------------------------------------------- what comes first
  local FIRST = {people = "Get the people out", power = "Switch the power off", tank = "Cool the tank", hose = "Fight the flames"}
  local function right()                         -- what should come first, as far as it is there, seen or not
    local tank = c.blaze.tank
    if tank and not tank.over and tank.heat > 0.65 then return "tank", "people" end
    for _, v in ipairs(c.victims) do if v.where ~= "safe" then return "people", c.blaze.live and "power" or nil end end
    if c.blaze.live then return "power" end
    if tank and not tank.over then return "tank", "hose" end
    return "hose"
  end
  local order                                    -- order(mate, what): below
  local function firstOrder()
    c.phase = "order"
    local list, text = {}, {}
    for _, f in ipairs(c.facts) do if f.seen then text[#text + 1] = f.text end end
    for _, id in ipairs({"people", "power", "tank"}) do if known(id) then list[#list + 1] = {id = id, text = FIRST[id]} end end
    list[#list + 1] = {id = "hose", text = FIRST.hose}
    local name, ped = C.name()
    W.ask{ped = ped, name = name, text = "What comes first? " .. (#text > 0 and table.concat(text, ". ") .. "." or "I see only the flames."), options = list, fn = function(id)
      local best, also = right()
      c.first = id or "hose" c.phase = "work"
      if id and (id == best or id == also) then W.good(5, "the right thing first")
      elseif id then W.fault(12, best == "people" and "People come before everything else" or best == "power" and "First the power, then the water" or best == "tank" and "The tank came first" or "The flames came first") end
      local m = C.free()
      if m then order(m, c.first) else W.hint(FIRST[c.first], 8000) end
      local second = C.free()
      if second then vh.after(600, function() if c and c.phase == "work" and not second.order then FJ.askMate(second) end end) end
    end}
  end

  -- ---------------------------------------------------------------- your crew
  function W.cones(at, who)                      -- three across the lane, AT is where the cars come from or go to
    local back = S.far(at, c.at)
    c.cones = c.cones + 1
    c.closed = back >= 8 and back <= 45 or c.closed
    local list = {}
    for i = 1, 3 do list[i] = {model = {"prop_am_roadcone_01a", "prop_am_roadcone_01b"}, at = {x = at.x + math.cos(c.r) * (i - 2) * 1.6, y = at.y + math.sin(c.r) * (i - 2) * 1.6, z = at.z}} end
    W.things("cones" .. c.cones, list)
    if not c.closed then W.hint("That is too near or too far to warn anybody") else W.hint((who or "You") .. (who and " has closed the road" or " closed the road")) end
  end
  local function victim(where) for _, v in ipairs(c.victims or {}) do if v.where == where then return v end end end
  local function getOut(v)
    if v.where ~= "in" and v.where ~= "near" then return end
    local was = v.where
    v.where, v.since = "out", vh.ticks()
    local mine, ped = c, v.ped
    local to = W.upwind(15, (#c.people - 1) * 0.3)
    if was == "in" then n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0) else W.walk(ped, to, 2.4) end
    vh.after(4000, function()
      if c ~= mine or not S.alive(ped) then return end
      if S.car(ped) then log("they did not get out by themselves: put beside the car") n("PED::_WARP_PED_OUT_OF_VEHICLE", ped) end
      if was == "in" then W.walk(ped, to, 1.6) end
    end)
    log("out of the danger, condition %.0f", v.condition)
    if c.incident and was == "in" then vh.emit("incident_done", {id = c.incident, from = H.ID, what = "trapped", n = 1}) end
  end
  local function care(v, good)
    v.where = "safe"
    if W.medics() then return W.hint("The medics take over") end
    if v.condition < 55 then W.hospital(v.ped, v.condition) elseif good then W.hint("They are all right") end
    if c.incident then vh.emit("incident_done", {id = c.incident, from = H.ID, what = "hurt", n = 1}) end
    if not (c.sent and c.sent[tostring(v.ped)]) then S.pose(v.ped, "sit") end
  end
  order = function(m, what)
    local mine = c
    local name = m.name
    local function guard(fn) return function(...) if c == mine then return fn(...) end return true end end
    if what == "people" then
      local v = victim("in") or victim("near") or victim("out")
      if not v then return false end
      return C.order(m, {what = what, at = function() return S.alive(v.ped) and S.pos(v.ped) or nil end, seconds = 7, pose = v.where == "out" and "inspect" or nil, done = guard(function()
        if v.where == "out" then care(v) elseif v.where ~= "safe" then getOut(v) W.hint(name .. " has them out") if #c.victims > 0 then vh.after(5000, function() if c == mine and not m.order then order(m, "people") end end) end end
      end)})
    elseif what == "power" then
      if not c.switch then return false end
      return C.order(m, {what = what, at = c.switch, seconds = 5, done = guard(function() c.blaze.live = false W.hint(name .. ": the power is off") end)})
    elseif what == "cones" then
      return C.order(m, {what = what, at = along(-16, 1.0), seconds = 5, done = guard(function() W.cones(along(-16, 0.5), name) end)})
    end
    local own = 12                               -- without the engine: a small extinguisher of their own
    local tank = what == "tank"
    return C.order(m, {what = "hose", reach = 7, face = c.at, hose = C.engine() ~= nil, at = function() return W.upwind(6, 0.5) end, work = guard(function(dt)
      local f = c.blaze
      if not f or f.stopped then return true end
      if f.live then
        if not m.waits then m.waits = true W.hint(name .. " waits: the power is still on") end
        return false
      end
      m.waits = nil
      local q = tank and f.tank and not f.tank.over and f.tank.seat or nil
      if not q then
        tank = false
        for _, s in ipairs(f.seats) do if s.state == "fire" and s ~= c.target and (not q or s.s > q.s) then q = s end end
        q = q or B.near(f, c.at)
        if not q then for _, s in ipairs(f.seats) do if s.state == "ember" then q = s end end end
      end
      if not q then return true end
      local with = c.fire_ == "fuel" and "foam" or "water"
      if C.engine() and (with == "foam" and B.gear.foam or B.gear.tank) > 0 then
        if with == "foam" then B.gear.foam = math.max(0, B.gear.foam - dt * 0.012) else B.gear.tank = math.max(0, B.gear.tank - dt * 0.006) end
      elseif own > 0 then own, with = own - dt, "powder"
      else W.hint(name .. " has nothing left") return true end
      B.hit(f, q, dt * 0.55, with)
      return false
    end)})
  end
  FJ.order = order
  function FJ.askMate(m)
    local st = STORY[c.story]
    if st.orders then
      local text, options = st.orders()
      return W.ask{ped = m.q.ped, name = m.name, text = text, seconds = 18, options = options, fn = function(id) if not m.q.over then st.order(m, id or not c.closed and "cones" or options[1].id) end end}
    end
    local list = {{id = "hose", text = "Take the second hose"}, {id = "cones", text = "Close the road with cones", why = c.closed and "It is closed already" or nil}}
    if victim("in") or victim("near") or victim("out") then list[#list + 1] = {id = "people", text = "Look after the people", why = not known("people") and "You have seen nobody yet" or nil} end
    if c.blaze and c.blaze.live and known("power") then list[#list + 1] = {id = "power", text = "Switch the power off"} end
    W.ask{ped = m.q.ped, name = m.name, text = "And me? What do I do?", seconds = 18, options = list, fn = function(id) if not m.q.over then order(m, id or not c.closed and "cones" or "hose") end end}
  end

  -- ---------------------------------------------------------------- what you take out of your vehicle
  local function equipment()
    local engine, g = C.engine(), B.gear
    local list = {{id = "powder", text = "Extinguisher", right = (g.bottles + (g.powder > 0 and 1 or 0)) .. " left", why = g.powder <= 0 and g.bottles == 0 and "All of them are empty" or nil}}
    if engine then
      list[#list + 1] = {id = "water", text = "Hose with water", right = math.floor(g.tank * 100 + 0.5) .. " %", why = g.tank <= 0 and "The tank is empty" or nil}
      list[#list + 1] = {id = "foam", text = "Hose with foam", right = math.floor(g.foam * 100 + 0.5) .. " %", why = g.foam <= 0 and "The foam is used up" or nil}
    end
    list[#list + 1] = {id = "cones", text = "Cones: put them where I stand next", why = c.cones >= 2 and "There are no more" or nil}
    if B.tool() then list[#list + 1] = {id = "back", text = "Put it back"} end
    W.ask{name = "Equipment", text = engine and "What do you take?" or "You came without a fire engine: there is no hose.", options = list, fn = function(id)
      if id == "powder" then B.take("powder") elseif id == "water" or id == "foam" then B.take("hose", id) elseif id == "back" then B.take(nil) elseif id == "cones" then c.carries = true W.hint("Carry them to where the cars come from") end
      if id and id ~= "cones" and id ~= "back" then log("you take %s", id) end
    end}
  end
  FJ.equipment = equipment

  -- ---------------------------------------------------------------- one look at a fire that is yours, a few times a second
  local SAID = {glows = "Powder does not cool what glows. Water, or pull it apart", worse = "Water spreads the fuel. Take foam", far = "The hose does not reach that far", next = "Empty. You take the next one", empty = "Empty. Get something else"}
  local function fight(now, dt, p, here)
    local f = c.blaze
    local car = S.car(p)
    local inEngine = car ~= nil and car == C.engine()
    local news = B.tick(f, now, dt, here, inEngine)
    if news == "jump" then W.hint("It has reached the next place") c.jumped = (c.jumped or 0) + 1
    elseif news == "back" then W.hint("It burns again: the embers") if c.reported then c.reported = nil W.fault(15, "You called it out while it still glowed") end
    elseif news == "tank" then
      W.fault(20, "The tank went up")
      W.hint("The tank goes up")
      if S.far(f.tank.seat, here) < 6 then B.hurt(p, 0.2) end
    end
    if c.fire_ == "fuel" and hidden("fuel") and (f.wrong or 0) > 0 then see(hidden("fuel")) end
    c.target = nil
    if not car and not c.hands and not c.asking then
      local came, q = B.fight(f, dt, here, n("ENTITY::GET_ENTITY_HEADING", p) or 0)
      c.target = q
      if came then c.fought = now end
      if came == "shock" then
        B.hurt(p, 0.12)
        B.take(nil)
        if hidden("power") then see(hidden("power"), true) end
        W.fault(18, "Water on wires with the power on")
        W.hint("A shock! First the power has to be off")
      elseif came == "smoke" then W.hint("You stand in the smoke. Go round it: " .. B.windText(), 3000)
      elseif came == "empty" and B.tool() == "hose" and select(2, B.tool()) == "water" and B.reserve() then W.hint("The tank is empty: the engine opens its reserve")
      elseif SAID[came] then
        W.hint(SAID[came], 4000)
        if came == "worse" then W.fault(10, "Water on burning fuel") end
      end
    end
    local harm = not car and B.harm(f, now, dt, p, here)
    if harm then W.hint(harm == "heat" and "Too near: step back" or "Smoke! Get the wind in your back", 3000) end
    -- The people: they get worse, faster where it burns
    local _, sum = B.flames(f)
    for _, v in ipairs(c.victims) do
      local fact
      for _, x in ipairs(c.facts) do if x.v == v then fact = x end end
      if v.where ~= "safe" then
        v.condition = v.condition - dt * ((v.where == "in" or v.where == "near") and 0.25 + math.min(1.4, sum) * 0.7 or 0.08)
        if v.condition < 12 then
          v.condition = 12
          if not v.bad then v.bad = true W.fault(30, "Somebody was left in the fire too long") end
        elseif fact and not fact.seen and v.condition < 60 then see(fact, true) W.hint("Somebody knocks and calls for help") end
      end
    end
    local t = f.tank
    if t and not t.over and t.heat > 0.7 and hidden("tank") then see(hidden("tank"), true) end
    -- Cars that drive through it
    if not c.closed and c.arrived and now - c.arrived > 40000 and now >= (c.carLook or 0) then
      c.carLook = now + 2000
      for _, v in ipairs(vh.nearby_vehicles(20, 8)) do
        if v ~= H.lastCar() and v ~= c.wreck and (n("ENTITY::GET_ENTITY_SPEED", v) or 0) > 7 then W.fault(8, "The road was still open") W.hint("A car drives through. Close the road with cones") break end
      end
    end
  end
  local function nearestEmber(here)
    local best, d
    for _, q in ipairs(c.blaze.seats) do if q.state == "ember" then local m = S.far(q, here) if not d or m < d then best, d = q, m end end end
    return best, d
  end
  local function prompts(now, here)              -- what can be done where you are
    local f, car = c.blaze, H.lastCar()
    local work = c.phase == "work" or c.phase == "look"
    if c.gearCar ~= car then W.drop("gear") c.gearCar = car end
    W.offer("gear", work and car ~= nil and S.there(car), "Equipment", car, equipment, 4.0)
    W.offer("cones", c.carries == true, "Put the cones down here", S.me(), function() c.carries = nil W.cones(S.pos(S.me())) end, 3.0)
    for i, v in ipairs(c.victims) do
      local seen = known("people")
      W.offer("out" .. i, work and seen and v.where == "in", "Get them out of the car", c.wreck, function()
        W.hands(3, "The door is hot, it gives way", S.pos(S.me()), function() getOut(v) end)
      end, 3.5)
      W.offer("away" .. i, work and v.where == "near", "Take them away from the fire", v.ped, function() getOut(v) end)
      W.offer("care" .. i, work and v.where == "out" and now - (v.since or now) > 6000, "Look after them", v.ped, function()
        W.ask{ped = v.ped, name = "Somebody", side = math.floor(v.condition) .. " %", text = v.condition < 55 and "They cough black, and their lips are blue." or "They cough and shake. \"I did not see it coming.\"", seconds = 15, options = {
          {id = "air", text = "Sit them up in the fresh air and stay calm"}, {id = "drink", text = "Give them something to drink"}, {id = "home", text = "Send them home"}}, fn = function(id)
            if id == "home" then W.fault(v.condition < 55 and 15 or 5, "You sent somebody home who needed help") v.condition = math.max(12, v.condition - 10)
            elseif id == "drink" then v.condition = math.max(12, v.condition - 5) end
            care(v, id == "air")
          end}
      end)
    end
    W.offer("switch", work and f.live and known("power") ~= nil, "Switch the power off", c.switch, function() W.hands(2, "The main switch", c.switch, function() f.live = false W.hint("The power is off. Now water") end) end)
    W.offer("battery", work and f.battery == true and c.wreck ~= nil and f.seats[1].state ~= "fire", "Disconnect the battery", f.seats[1], function()
      W.hands(3, "The battery", f.seats[1], function() f.battery = nil W.hint("The battery is off: nothing lights it again") end)
    end, 3.0)
    local ember, d = nearestEmber(here)
    if c.emberAt ~= ember then W.drop("ember") c.emberAt = ember end
    W.offer("ember", work and ember ~= nil and d < 6 and B.flames(f) == 0, "Pull it apart and stamp it out", ember, function() W.hands(4, "You pull it apart", ember, function() if ember.state == "ember" then ember.state = "out" end end, "inspect") end, 2.5)
    -- A hydrant fills the tank
    local thirsty = C.engine() ~= nil and B.gear.tank < 0.85
    if thirsty and now >= (c.hydrantAt or 0) then
      c.hydrantAt = now + 700
      local h = B.hydrant(here)
      if h ~= c.hydrant then W.drop("hydrant") c.hydrant = h end
    end
    W.offer("hydrant", work and thirsty and c.hydrant ~= nil and S.far(S.pos(C.engine() or S.me()), c.hydrant) < 15, "Connect the hydrant", c.hydrant, function()
      W.hands(4, "You connect the hydrant", c.hydrant, function() B.fill() W.good(3, "water from the hydrant") W.hint("The tank is full") end)
    end)
    for i, m in ipairs(C.list()) do W.offer("mate" .. i, c.phase == "work" and not m.order and not S.car(m.q.ped), "Give " .. m.name .. " an order", m.q.ped, function() FJ.askMate(m) end) end
  end

  local function arrive(now, car)
    c.arrived, c.limit, c.phase = now, now + LIMIT, "look"
    c.lookTill = now + LOOK
    B.take(nil)
    if c.again then W.say(c.again) end
    W.hint("Walk round it once before you begin", 8000)
    log("at the scene after %.0f s, the fire at %.2f", (now - c.began) / 1000, select(2, B.flames(c.blaze)))
    if FJ.atScene then FJ.atScene(c, now) end
  end
  local function lookRound(now, here)            -- the four sides, and what each of them shows
    local a = math.atan(here.y - c.at.y, here.x - c.at.x)
    local d = S.far(here, c.at)
    if d < 16 then c.sides[math.floor((a + math.pi) / (math.pi / 2)) % 4 + 1] = true end
    for _, f in ipairs(c.facts) do
      if not f.seen then
        local b = math.atan(f.at.y - c.at.y, f.at.x - c.at.x)
        local off = math.abs((a - b + math.pi) % (2 * math.pi) - math.pi)
        if d < 16 and off < 1.0 or S.far(f.at, here) < 4 then see(f) end
      end
    end
    local sides = 0
    for i = 1, 4 do if c.sides[i] then sides = sides + 1 end end
    c.seen = sides
  end
  W.look = lookRound
  STORY.fire = {}
  function STORY.fire.step(now, dt, p, here)
    local d = S.far(here, c.at)
    if not c.ready then
      if d < 105 then return prepare(p, here) end
      if now > c.till then return W.other("too late, others were there first") end
      return
    end
    local f, car = c.blaze, S.car(p)
    fight(now, dt, p, here)
    if not c then return end
    if c.phase == "way" then
      if d < CLOSE and (not car or car == C.engine() and d < 25 and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 2) then arrive(now, car)
      elseif now - c.ready > LONG or now > c.till + 60000 then return W.other("you came too late, another crew is there") end
      return
    end
    if not c.arrived then return end
    if d > 160 then
      if c.phase == "cause" or c.phase == "over" then return FJ.close() end
      return W.done("you drove away from it", nil)
    end
    if now > c.limit then return W.other("it took too long, another crew takes over") end
    lookRound(now, here)
    if c.phase == "look" or c.phase == "work" then prompts(now, here) end
    if c.phase == "look" then
      local all = true
      for _, x in ipairs(c.facts) do all = all and x.seen end
      if (c.seen >= 3 and (all or c.seen == 4)) or now > c.lookTill or c.fought and now - c.fought < 500 then
        if c.fought and c.seen < 3 then W.fault(5, "You began before you had looked round") end
        firstOrder()
      end
      return
    end
    local flames = B.flames(f)
    if c.phase ~= "work" and c.phase ~= "order" then
      if flames == 0 or c.phase ~= "cause" then return STORY.fire.after(now, p, here) end
      c.phase = "work"                           -- the embers: back to work
      for id in pairs(c.prompts) do W.drop(id) end
    end
    if c.phase ~= "work" then return end
    if flames > 0 and B.empty() and not C.doing("hose") then
      c.dry = c.dry or now
      W.hint("Nothing left to put it out with")
      if now - c.dry > 8000 then return W.other("nothing left to fight it with, another engine takes over") end
    else c.dry = nil end
    if flames > 0 then c.clear = nil return end
    c.clear = c.clear or now
    for _, v in ipairs(c.victims) do if v.where ~= "safe" then
      if not known("people") then see(hidden("people"), true) end
      return
    end end
    local glow = B.embers(f)
    if glow == 0 or c.reported then return FJ.out(now) end
    W.offer("report", now - c.clear > 1500, "Report: the fire is out", H.lastCar() or c.at, function()
      W.ask{name = "Control room", text = "Is it out for good?", seconds = 15, options = {{id = "out", text = "It is out"}, {id = "wait", text = "Not yet, I look once more"}}, fn = function(id)
        if id == "out" then c.reported = vh.ticks() log("called out with %d places that glow", B.embers(c.blaze)) end
      end}
    end, 5.0)
  end
  function FJ.out(now)                           -- no flames, nobody in danger
    W.drop("report")
    if c.incident and not c.told then c.told = true vh.emit("incident_done", {id = c.incident, from = H.ID, what = "fire"}) end
    if c.city and c.scene and (tonumber(c.scene.trapped) or 0) > 0 then return STORY.trapped.join(c) end
    if FJ.cause and FJ.cause(now) then
      for _, id in ipairs({"gear", "cones", "battery", "ember", "hydrant", "switch"}) do W.drop(id) end
      return
    end
    FJ.close()
  end
  function FJ.close()                            -- the last word about a fire
    if B.embers(c.blaze) > 0 then
      W.fault(20, "It still glowed when you left, and another crew had to go back")
    end
    W.done("the fire is out", 1)
  end
  local windAt, windSaid = -1e9, nil             -- the wind for the line at the top: asked once a second, not with every frame (six natives)
  local function wind(now) if now - windAt > 1000 or now < windAt then windAt, windSaid = now, B.windText() end return windSaid end
  function STORY.fire.line(now)
    if c.phase == "way" then return nil end
    local f = c.blaze
    local tool, agent = B.tool()
    local mid = tool and string.format("%s: %d %%", tool == "powder" and "Extinguisher" or agent == "foam" and "Foam" or "Water", math.floor(B.left() * 100 + 0.5)) or wind(now)
    local flames, glow = B.flames(f), B.embers(f)
    if c.phase == "cause" and flames == 0 then return "What lit it? Look for traces", (c.looked_ or 0) .. " of 3 traces", glow > 0 and "It still glows" or nil end
    if c.phase == "hold" or c.phase == "over" then return c.phase == "hold" and "Wait for the police" or "The fire is out", c.title end
    local left = c.phase == "look" and "First look: walk round it" or flames > 0 and (flames == 1 and "It burns at one place" or "It burns at " .. flames .. " places") or glow > 0 and (glow == 1 and "One place still glows" or glow .. " places still glow") or "The fire is out"
    local bad = 100
    for _, v in ipairs(c.victims) do if v.where ~= "safe" and known("people") then bad = math.min(bad, v.condition) end end
    return left, mid, bad < 100 and "Person: " .. math.floor(bad) .. " %" or c.phase == "look" and (c.seen or 0) .. " of 4 sides" or nil, bad < 35 or f.tank ~= nil and not f.tank.over and f.tank.heat > 0.7 and known("tank") ~= nil
  end

  load(vh.read_file("firecalls.lua"), "=firecalls")()(vh, H, FJ)
  load(vh.read_file("firecause.lua"), "=firecause")()(vh, H, FJ)
  load(vh.read_file("fireshift.lua"), "=fireshift")()(vh, H, FJ)

  -- ---------------------------------------------------------------- called by main.lua
  function FJ.on(kind) return H.cfg().alive ~= false and (kind == 1 or H.job() == 1) end
  local last = 0
  function FJ.step(now, p, here)
    vh.emit("fire_job", {on = true})             -- this fire is yours: the fire service of Better Life stays away
    local dt = math.min(1, math.max(0, now - last) / 1000)
    last = now
    if c.asking then c.till = c.till + dt * 1000 if c.limit then c.limit = c.limit + dt * 1000 end end      -- the clock waits while you are asked
    local w = c.hands
    if w and S.far(w.at, here) < 3.5 and not S.car(p) then
      w.left = w.left - dt
      if w.left <= 0 then
        c.hands = nil
        if w.pose then S.still(p) end
        w.fn()
        if not c then return end
      end
    elseif w and S.far(w.at, here) > 8 then c.hands = nil if w.pose then S.still(p) end end
    return STORY[c.story].step(now, dt, p, here)
  end
  function FJ.tick(now, dt)                      -- on duty, a few times a second
    local mine = H.job() == 1 and H.cfg().alive ~= false
    if mine and not C.on() then C.begin() elseif not mine and C.on() then C.over() end
    C.tick(now, dt)
    FJ.shift(now)
  end
  function FJ.off() C.over() B.forget() FJ.shiftOver() end      -- the shift is over, or the mod stops
  function FJ.loaded() C.loaded() B.forget() end
  function FJ.clear(x)                           -- on every way out of a call
    if x.hands and x.hands.pose then S.still(S.me()) end
    for _, id in pairs(x.prompts) do vh.note_close(id) end
    if math.type(x.asking) then vh.note_close(x.asking) end
    if x.telling then vh.note_close(x.telling) end
    B.stop(x.blaze)
    for _, set in pairs(x.sets) do S.strike(set or nil) end
    local st = STORY[x.story]
    if st.clear then st.clear(x) end
    if x.incident and not x.fin then
      if x.city then vh.emit("incident_take", {id = x.incident, from = H.ID, role = "fire", on = false}) else vh.emit("incident_over", {id = x.incident}) end
    end
    if x.incident and x.fin and x.scene then      -- the medics of the shared scene are with them: they stay as they are
      x.sent = x.sent or {}
      for _, v in ipairs(x.victims or {}) do x.sent[tostring(v.ped)] = true end
    end
    for i = #x.people, 1, -1 do
      local ped = x.people[i]
      if S.alive(ped) then
        n("ENTITY::SET_ENTITY_PROOFS", ped, 0, false)
        if S.car(ped) then n("PED::_WARP_PED_OUT_OF_VEHICLE", ped) end
        if not (x.sent and x.sent[tostring(ped)]) then S.still(ped) end
      end
      if x.sent and x.sent[tostring(ped)] then vh.release(ped) table.remove(x.people, i) end      -- the hospital has them
    end
    C.releaseAll()
    B.take(nil)
    c = nil
  end
  local function clock(now) local left = math.max(0, math.floor((c.till - now) / 1000)) return string.format("%d:%02d", left // 60, left % 60), left < 20 end
  function FJ.draw(now)                          -- every frame while a call of ours runs and the clock is shown
    if not c then return end
    local st = STORY[c.story]
    local left, mid, side, warn = st.line(now)
    if not left then
      left = c.title
      mid, warn = clock(now)
    end
    if c.hands then left, mid = c.hands.text, nil elseif c.hint and now < c.hintTill then left = c.hint end
    vh.task_line("call", {left = left, mid = mid, right = side, warn = warn or nil, progress = c.hands and 1 - c.hands.left / c.hands.all or nil})
    local f = c.blaze
    if not f or c.phase == "way" or not vh.has("draw_icon") then return end
    for _, q in ipairs(f.seats) do
      if q.state == "fire" or q.state == "ember" then
        local x, y = vh.world_to_screen(q.x, q.y, q.z + 1.2)
        if x and x > 0.02 and x < 0.98 and y > 0.05 and y < 0.95 then
          vh.draw_icon("flame", x, y, q == c.target and 0.034 or 0.024, q.state == "ember" and 0xC8C8C8D0 or 0xFFFFFFE6, q.state == "ember" and 0x55555599 or q.s > 0.7 and 0xC0392BE6 or 0xD98324E6)
        end
      end
    end
  end
  function FJ.text()
    if not c then return "Waiting for a call" end
    return c.phase == "way" and "On the way: " .. c.title or c.title
  end
  return FJ
end
