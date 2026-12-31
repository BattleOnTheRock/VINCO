-- Cases, the engine: plays one story of story.lua, a step at a time. What happens to the player here is only what a step can be: go
-- somewhere, talk, follow, search, photograph, wait, choose, drive, fight, end. If somebody cannot be made (three people of all mods are
-- there, a model is missing), the step goes on without them: by phone, or as if it had gone well. So no story ever stands still.
-- The same file lies in Cases and in Strange Leonida, see story.lua. H is what the mod around it does:
--   tr(text), cfg(), log(...), save(state), clue(name, odds), over(story, step, text), dog(); P: pursuit.lua, or a stand-in without cars
--   name     how it calls itself, "Cases" when left out; line: the id of its line at the top
--   blind    true: no marker, no way, no name and no distance is ever shown. The player finds the places alone
return function(vh, S, M, P, H)
  local E = {}
  local NAME, LINE = H.name or "Cases", H.line or "case"
  local run                                      -- {story, step, has, places, cast = {name -> person}, s = what this step is at}
  local go, enter
  local function n(name, ...) return vh.native(name, ...) end
  local function fill(text) return (H.tr(text):gsub("{([%w_]+)}", function(k) return run.places[k] and run.places[k].name or k end)) end
  E.fill = fill
  local function metres(m) return vh.units() == "imperial" and (m < 300 and string.format("%d yd", math.floor(m * 1.0936)) or string.format("%.1f mi", m / 1609.344)) or m < 1000 and string.format("%d m", math.floor(m)) or string.format("%.1f km", m / 1000) end
  local function tell(text) vh.notify(NAME .. ": " .. text) end
  local function person(name) return run.story.people[name] end

  -- A place of the list is a point on a map, often inside a house. People stand between it and the road, off the lane.
  local function spot(pl)
    if pl.spot then return pl.spot end
    local r, deg = vh.road_near({x = pl.x, y = pl.y, z = pl.z})
    if not r or S.far(r, pl) > 90 then return {x = pl.x, y = pl.y, z = pl.z} end
    pl.spot = S.beside(r, pl, deg, 6.5)
    return pl.spot
  end

  -- ---------------------------------------------------------------- marks, prompts, people
  local function mark(at, name)
    if run.mark then vh.marker_remove(run.mark); run.mark = nil end
    if H.blind then return end
    if not at then vh.emit("guide_off", {from = NAME}) return end
    run.mark = vh.marker_add(at, "objective")
    if run.mark then vh.marker_colour(run.mark, "gold") end
    vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = NAME})
  end
  local function unask()
    if not run then return end
    for _, id in ipairs(run.prompts) do vh.note_close(id) end
    run.prompts = {}
  end
  local function prompt(o) local id = vh.prompt(o); if id then run.prompts[#run.prompts + 1] = id end return id end
  local function dismiss(but)                    -- everybody but BUT goes their way
    for name, q in pairs(run.cast) do if name ~= but then run.cast[name] = nil; S.leave(q, "done") end end
  end
  local function bring(name, at, pose, tag)      -- somebody of the story; nil when it does not work (this time)
    tag = tag or name
    if run.cast[tag] then return run.cast[tag] end
    local s = run.s
    if s.alone or (s.tryAt and vh.ticks() - s.tryAt < 4000) then return nil end
    if S.seen(at) and S.far(S.pos(S.me()), at) < 40 and (s.waited or 0) < 8 then s.waited = (s.waited or 0) + 1 return nil end      -- nobody appears before your eyes; after 4 s they do
    s.tryAt = vh.ticks()
    local look = person(name).look
    local model = look == "passer" and S.passer() or M.LOOKS[look][1] and M.LOOKS[look] or M.LOOKS.man
    local r = vh.road_near(at)
    if H.blind then r = S.pos(S.me()) end
    local heading = r and math.atan(-(r.x - at.x), r.y - at.y) or 0      -- they look at the road, or at you where there may be none
    local mine = run
    local q, why = S.person{model = model, at = at, heading = heading, pose = pose, name = person(name).name, gone = function(how, q)
      if run == mine and run.cast[tag] == q then run.cast[tag] = nil; run.s.gone = how; H.log("%s is gone: %s", name, how) end
    end}
    if not q then
      s.fails = (s.fails or 0) + 1
      H.log("%s cannot come (%s), try %d", name, why, s.fails)
      if s.fails >= 3 then s.alone = true end
      return nil
    end
    n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true)
    run.cast[tag] = q
    return q
  end
  local function hear(name)                      -- a clue goes into the notebook
    if not name or run.has[name] then return end
    local odds = M.add(run.story, run.has, name)
    H.clue(name, odds)
  end
  local function done(way)                       -- the step has come to an end: next, seen, lost, won, failed
    local st = run.step
    if way == "next" or way == "won" then hear(st.finds) end
    H.log("step %s: %s after %.0f s", st.label, way, (vh.ticks() - run.s.since) / 1000)
    go(st[way])
  end

  -- ---------------------------------------------------------------- one function for each kind of step; called twice a second
  local DO = {}
  local function near(d, most, text)             -- on the way there: the line at the top
    if d <= most then return true end
    if H.blind and not run.places[run.step.place].found then vh.task_line(LINE) return false end
    vh.task_line(LINE, {left = text or run.places[run.step.place].name, right = metres(d)})
    return false
  end
  -- Nobody leads there: the text is all there is. Whoever stands in the right place at the wrong time is told what is wrong, once a minute.
  function E.wrong(st)                            -- why it is not yet found, or nil
    local me, only = S.me(), st.only or {}
    local car = S.car(me)
    if st.hours then
      local h, a, b = S.hour(), st.hours[1], st.hours[2]
      if not (a < b and h >= a and h < b or a > b and (h >= a or h < b)) then return "Something is here, but not at this hour" end
    end
    if only.foot and car then return "You see nothing from in here. Get out" end
    if only.boat and not (vh.scene and select(2, vh.scene()) == "boat") then return "It wants to be looked at from the water" end
    if only.rain and (n("MISC::GET_RAIN_LEVEL") or 0) < 0.1 then return "Everything is dry. It has to rain" end
    if only.unarmed and vh.weapon and ((vh.weapon(me) or 0) & 0xFFFFFFFF) ~= 0 and (vh.weapon(me) & 0xFFFFFFFF) ~= 0x5595784F then return "Put the gun away" end
    if st.facing then
      local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
      local at = -math.deg(cam and cam.z or 0) % 360                        -- clockwise from north; the game counts the other way round
      if math.abs((at - st.facing + 180) % 360 - 180) > 35 then return "You are looking the wrong way" end
    end
  end
  function DO.find(st, s, here, to, now)
    local pl = run.places[st.place]
    if not S.car(S.me()) and S.far(here, pl) < st.metres + 60 then      -- the way they came: where feet have been, somebody can stand later
      s.trail = s.trail or {}
      local last = s.trail[#s.trail]
      if not last or S.far(last, here) > 2 then s.trail[#s.trail + 1] = {x = here.x, y = here.y, z = here.z} end
    end
    if S.far(here, pl) > st.metres then s.stayed = nil vh.task_line(LINE) return end
    local why = E.wrong(st)
    if why then
      if s.why ~= why or now - (s.whyAt or -1e9) > 60000 then s.why, s.whyAt = why, now tell(why) end
      s.stayed = nil
      return vh.task_line(LINE)
    end
    if st.stay then
      local still = (n("ENTITY::GET_ENTITY_SPEED", S.me()) or 0) < 0.6
      s.stayed = still and (s.stayed or 0) + 0.5 or 0
      if s.stayed < st.stay then return vh.task_line(LINE, {left = still and "Something is here" or "Stand still", progress = s.stayed / st.stay}) end
    end
    pl.found = true
    for i = #(s.trail or {}), 1, -1 do local t = s.trail[i]; if S.far(t, here) >= 6 and S.far(t, here) < 30 then pl.spot = t break end end
    local kept = run.kept[st.place]
    if kept then kept.found, kept.spot = true, pl.spot end
    done("next")
  end
  function E.hint()                               -- the next one, or nil; the last says which part of the map
    local st = run and run.step
    if not st or st.kind ~= "find" then return nil end
    local list, had = st.hint or {}, run.hints[st.label] or 0
    if had > #list then return nil end
    had = had + 1
    run.hints[st.label] = had
    H.save(E.state())
    return E.hints()[had]
  end
  function E.hints()                              -- those that were asked for
    local st, out = run and run.step, {}
    if not st or st.kind ~= "find" then return out end
    for i = 1, run.hints[st.label] or 0 do
      out[i] = st.hint and st.hint[i] and fill(st.hint[i]) or (H.tr("Look in this part of the map:") .. " " .. S.area(run.places[st.place]))
    end
    return out, #(st.hint or {}) + 1
  end
  function DO.go(st, s, here, to) if near(S.far(here, to), 12) then done("next") end end

  local function ask(st, s)
    local list, options = M.open(st, run.has), {}
    for i, a in ipairs(list) do options[i] = {id = tostring(i), text = fill(a.text)} end
    local mine = s
    local function answer(id)
      mine.asking = nil
      if not run or run.s ~= mine then return end
      local a = list[tonumber(id) or 0]
      if not a then mine.askAt = vh.ticks() + (st.kind == "choose" and 15000 or 1500) return end
      for _, c in ipairs(a.gives) do hear(c) end
      H.log("step %s: answer %s", st.label, id)
      go(a.go)
    end
    if st.kind == "choose" then s.asking = H.window.decide{window = {icon = "note", look = "counter", facts = H.known}, title = H.tr(run.story.title), text = fill(st.text), options = options, confirm = "That is it", cancel = "Let me think", on_answer = answer}
    else
      local q = run.cast[st.who]
      s.asking = vh.talk{ped = q and q.ped or nil, name = H.tr(person(st.who).name), text = fill(st.text), options = options, seconds = 90, on_answer = answer}
      if q then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, S.me(), 1500, 0.0, 0.0, 0.0) end
    end
    if not s.asking then s.askAt = vh.ticks() + 2000 end
  end
  local function start(st, s)
    unask()
    if vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) > 0 then s.offered = nil return tell("not with the police behind you") end
    s.begun = true
    ask(st, s)
  end
  function DO.talk(st, s, here, to, now)
    if s.asking then return end
    local q, d = run.cast[st.who], S.far(here, to)
    if q then d = S.far(here, S.pos(q.ped)) end
    if s.begun or (q and s.kept) then              -- the same talk goes on, or it was closed: ask again when they stand together
      if (s.askAt or 0) <= now and (d < 6 or (s.alone and d < 25)) then s.begun = true return ask(st, s) end
      if d < 6 then return end
      s.begun, s.kept, s.offered = nil, nil, nil
    end
    if d < 70 and not q then q = bring(st.who, to, "wait") end
    local name = H.tr(person(st.who).name)
    if q and not s.offered then s.offered = prompt{text = "Talk to " .. name, entity = q.ped, radius = 3, on_use = function() start(st, s) end}
    elseif not q and s.alone and d < 25 and not s.offered then s.offered = prompt{text = "Call " .. name, at = here, radius = 25, on_use = function() start(st, s) end} end
    if s.gone and not q then s.gone, s.offered = nil, nil end
    near(d, 4)
  end
  function DO.choose(st, s, _, _, now) if not s.asking and (s.askAt or 0) <= now then ask(st, s) end end

  function DO.search(st, s, here, to, now)
    local d = S.far(here, to)
    if not s.spots then
      if not near(d, 40) then return end
      s.spots, s.near = {}, 0
      s.right = math.random(3)
      local dog, turn = H.dog(), math.random() * 6.28
      for i = 1, 3 do
        local a, r = turn + i * 2.09, 4 + math.random() * 5
        s.spots[i] = {x = to.x + math.sin(a) * r, y = to.y + math.cos(a) * r, z = to.z}
      end
      s.looks, s.open = {}, 3
      for i, at in ipairs(s.spots) do
        local id
        id = prompt{text = "Look here", at = at, radius = 4, on_use = function()
          if run.s ~= s then return end
          vh.note_close(id)
          if i == s.right then done("next") else tell("nothing here") end
        end}
        s.looks[i] = id
      end
      if dog then                                  -- your dog goes ahead (Pet dog, "dog_trail") and sits down at the right place
        s.dogAsk = prompt{text = "Let the dog look", at = to, radius = 25, on_use = function()
          if run.s ~= s or s.trail then return end
          s.trail = "out"
          vh.note_close(s.dogAsk)
          local at = s.spots[s.right]
          vh.emit("dog_trail", {x = at.x, y = at.y, z = at.z, from = "cases"})
          H.log("search: %s looks", dog)
        end}
      end
    end
    if d < 25 then s.near = s.near + 0.5 end
    if s.near > 60 then H.log("search: found by staying a minute") return done("next") end      -- a spot may lie behind a wall
    vh.task_line(LINE, {left = "Look around", mid = s.open == 1 and "one place" or "three places", right = d > 25 and metres(d) or nil})
  end

  vh.on("dog_trail_done", function(_, v)           -- ok: the dog is there; not ok: no dog, you sit in a car, or the trail is lost
    if type(v) ~= "table" or v.from ~= "cases" or not run or run.s.trail ~= "out" then return end
    local s = run.s
    s.trail = v.ok and "there" or "no"
    H.log("search: the dog: %s", s.trail)
    if not v.ok then return tell("the dog has no trail here. Look for yourself") end
    s.open = 1
    for i, id in ipairs(s.looks) do if i ~= s.right then vh.note_close(id) end end
    tell("the dog has picked up something. Look where the dog is")
  end)

  function DO.photo(st, s, here, to, now)
    local who = st.who ~= "place" and st.who or nil
    local d = S.far(here, to)
    local q = who and run.cast[who]
    if who and d < 90 and not q then q = bring(who, to, "phone") end
    if q then d = S.far(here, S.pos(q.ped)) end
    if not near(d, 45) then return end
    if who and not q and not s.alone then return end
    if s.gone and not q then s.gone, s.offered = nil, nil end
    if not s.offered then
      s.offered = prompt{text = "Take the photo", entity = q and q.ped or nil, at = not q and {x = to.x, y = to.y, z = to.z + 1} or nil, radius = 38, on_use = function()
        if run.s ~= s or s.taken then return end
        local me = S.me()
        local p, at = S.pos(me), q and S.there(q.ped) and S.pos(q.ped) or to
        if S.far(p, at) < (q and 6 or 3) then return tell("too close, they would notice") end
        if not S.seen(at) then return tell("that is not in the picture. Look there first") end
        s.taken = true
        vh.dim(0.85, 60)
        vh.after(150, function() vh.dim(0, 250); if run and run.s == s then done("next") end end)
      end}
    end
    vh.task_line(LINE, {left = "Take a photo", mid = d < 6 and "too close" or "from here", right = metres(d), warn = d < 6})
  end

  function DO.wait(st, s, here, to)
    local d = S.far(here, to)
    if not s.here and not near(d, 30) then return end
    s.here, s.waitedFor = true, s.waitedFor or 0
    if d < 45 then s.waitedFor = s.waitedFor + 0.5 end
    if s.waitedFor >= st.seconds then return done("next") end
    vh.task_line(LINE, {left = "Wait and watch", mid = d >= 45 and "too far away" or nil, right = string.format("%d s", math.ceil(st.seconds - s.waitedFor)), progress = s.waitedFor / st.seconds, warn = d >= 45})
  end

  local function walkOn(q, st, s, here)           -- they walk away from you, along the streets
    local p = S.pos(q.ped)
    local away = math.atan(p.x - here.x, p.y - here.y)
    s.to = nil
    for _, turn in ipairs({0, 0.5, -0.5, 1, -1, 1.6, -1.6}) do
      local a = away + turn + (s.turns or 0) * 0.8
      local far = math.max(60, st.metres)
      local r = vh.road_near({x = p.x + math.sin(a) * far, y = p.y + math.cos(a) * far, z = p.z})
      if r and S.far(r, p) > far * 0.5 and S.far(r, here) > S.far(p, here) then s.to = r break end
    end
    s.to = s.to or {x = p.x + math.sin(away) * st.metres, y = p.y + math.cos(away) * st.metres, z = p.z}
    n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", q.ped, s.to, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
    s.taskAt = vh.ticks()
  end
  function DO.follow(st, s, here, to, now)
    local d, q = S.far(here, to), run.cast[st.who]
    if not q then
      if s.walking then return done("lost") end
      if s.alone then return done("next") end
      if d < 75 then q = bring(st.who, to, "phone") end
      if not q then near(d, 0) return end
    end
    local p = S.pos(q.ped)
    d = S.far(here, p)
    if not s.walking then
      if not near(d, 45) then return end
      s.walking, s.walked, s.last, s.doubt, s.farFor, s.still, s.startAt = true, 0, p, 0, 0, 0, now
      if run.mark then vh.marker_remove(run.mark); run.mark = nil end
      vh.emit("guide_off", {from = NAME})
      S.still(q.ped)
      walkOn(q, st, s, here)
      return
    end
    local low, high = 15, 40
    if H.cfg().easy then low, high = 9, 55 end
    local step = S.far(p, s.last)
    s.walked, s.last = s.walked + math.min(step, 6), p
    s.still = step < 0.15 and s.still + 0.5 or 0
    if d < low and now - s.startAt > 6000 then s.doubt = s.doubt + 0.5 / (d < low / 2 and 2 or 5) else s.doubt = math.max(0, s.doubt - 0.06) end
    if n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), q.ped) then s.doubt = 1 end
    s.farFor = d > high and s.farFor + 0.5 or 0
    if s.doubt >= 1 then return done("seen") end
    if s.farFor > 10 or d > 90 then return done("lost") end
    if s.walked >= st.metres or S.far(p, s.to) < 5 or now - s.startAt > 300000 then return done("next") end
    if s.still >= 8 then
      s.still, s.turns = 0, (s.turns or 0) + 1
      if s.turns > 3 then H.log("follow: they do not get on, %.0f m so far", s.walked) return done("next") end
      walkOn(q, st, s, here)
    elseif now - s.taskAt > 20000 then walkOn(q, st, s, here) end
    vh.task_line(LINE, {left = H.tr(person(st.who).name), mid = d < low and "too close" or d > high and "too far away" or "good distance", right = metres(d), progress = s.doubt, warn = d < low or d > high})
  end

  function DO.drive(st, s, here, to, now)
    local me, d = S.me(), S.far(here, to)
    local car = S.car(me)
    if st.who and st.dead and s.gone == "dead" then return done("dead") end      -- nobody brings them home any more
    if st.who and not s.riding and not s.alone then
      local q = run.cast[st.who]
      if not q then
        local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
        local a = (cam and cam.z or 0) + math.pi
        q = bring(st.who, {x = here.x - math.sin(a) * 8, y = here.y + math.cos(a) * 8, z = here.z}, nil)
        if not q then return end
      end
      local gap = S.far(S.pos(q.ped), here)
      if car and S.car(q.ped) == car then s.riding, s.rideAt, s.first = true, now, d; H.log("%s sits in the car", st.who) return end
      local slow = car and n("ENTITY::GET_ENTITY_SPEED", car) < 2
      if car and slow and gap < 25 then
        if not s.boardAt then
          for seat = 0, 2 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, seat) then s.seat = seat break end end
          if not s.seat then if not s.told then s.told = true; tell("this car has no free seat") end return end
          s.boardAt = now
          S.still(q.ped)
          n("TASK::TASK_ENTER_VEHICLE", q.ped, car, 15000, s.seat, 1.5, 1)
        elseif now - s.boardAt > 16000 then n("PED::SET_PED_INTO_VEHICLE", q.ped, car, s.seat); s.boardAt = now end
      else
        s.boardAt, s.seat = nil, nil
        if gap > 6 and now - (s.taskAt or -1e9) > 3000 then s.taskAt = now; n("TASK::TASK_GO_TO_ENTITY", q.ped, me, -1, 3.0, 2.0) end
      end
      vh.task_line(LINE, {left = car and "Stop and let them in" or "Get a car with a free seat", right = metres(d)})
      return
    end
    s.first, s.rideAt = s.first or d, s.rideAt or now
    if st.who and not s.alone then
      local q = run.cast[st.who]
      if not q then return done("failed") end      -- something has happened to them on the way
      if not car or S.car(q.ped) ~= car then
        s.outFor = (s.outFor or 0) + 0.5
        if s.outFor > 8 then s.riding, s.boardAt, s.seat, s.outFor = nil, nil, nil, nil end      -- they come along to the next car
        return
      end
      s.outFor = nil
    end
    local speed = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
    if d < 35 and speed < 2 then return done("next") end
    local mid, part, warn
    if st.quiet then
      s.nerve = s.nerve or 0
      if speed > 24 then s.nerve = s.nerve + 0.025 end
      if car and n("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", car) then if now - (s.hitAt or -1e9) > 1500 then s.hitAt = now; s.nerve = s.nerve + 0.12 end end
      if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then s.nerve = s.nerve + 0.02 end
      s.nerve = math.max(0, s.nerve - 0.002)
      if s.nerve >= 1 then return done("failed") end
      mid, part, warn = s.nerve > 0.6 and "slower, no bumps" or "calm", s.nerve, s.nerve > 0.6
    elseif st.fast then
      s.till = s.till or now + math.floor((60 + s.first / 12) * 1000 * (H.cfg().easy and 1.5 or 1))
      if now > s.till then return done("failed") end
      local left = (s.till - now) // 1000
      mid, warn = string.format("%d:%02d", left // 60, left % 60), left < 20
    end
    if st.chased then
      if not s.chaseAt then s.chaseAt = now + 15000
      elseif not s.sent and now > s.chaseAt and (d > 250 or s.first < 400) then
        s.sent = true
        vh.after(0, function()
          if not run or run.s ~= s then return end
          local u, why = P.send{model = M.LOOKS.crook, arrived = function() if run and run.s == s then tell("they have caught up with you. Drive!") s.caught = vh.ticks() end end,
            over = function(how) if run and run.s == s then s.free = how; H.log("the chase: %s", how) end end}
          if u then tell("a car is following you") else                                   -- no good place just now: three tries, ten seconds apart
            H.log("no chase: %s", why)
            s.noCar = (s.noCar or 0) + 1
            if s.noCar < 3 then s.sent, s.chaseAt = nil, vh.ticks() + 10000 end
          end
        end)
      end
      if s.caught and not s.free then
        if (P.far() or 99) > 20 then s.caught = nil elseif now - s.caught > 9000 then return done("failed") end
      end
      if P.running() then mid, warn = "somebody is behind you", true end
    end
    vh.task_line(LINE, {left = run.places[st.place].name, mid = mid, right = metres(d), progress = part, warn = warn})
  end

  function DO.fight(st, s, here, to, now)
    if s.died then return done("lost") end
    local d = S.far(here, to)
    if not s.set then
      if not near(d, 60) then return end
      s.men = s.men or {}
      local i = #s.men + 1
      if i <= st.n and not s.alone then
        local q = bring(st.who, {x = to.x + (i - 1) * 1.6, y = to.y + (i - 1) * 0.8, z = to.z}, "arms", st.who .. i)
        if q then s.men[i] = q; s.waited = 99; s.tryAt = nil end
        return
      end
      if #s.men == 0 then return done("won") end
      s.set = true
    end
    local up = 0
    for _, q in ipairs(s.men) do
      if not q.over and S.alive(q.ped) then
        if s.on and n("ENTITY::GET_ENTITY_HEALTH", q.ped) < 0.45 * n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false) then S.leave(q, "beaten", "flee")
        else up = up + 1 end
      end
    end
    if up == 0 then return done("won") end
    if not s.on and (d < 14 or n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX"))) then
      s.on = true
      for _, q in ipairs(s.men) do if not q.over and S.alive(q.ped) then S.still(q.ped); n("TASK::TASK_COMBAT_PED", q.ped, S.me(), 0, 0, 0, 0) end end
    end
    if s.on and d > 100 then return done("lost") end
    vh.task_line(LINE, {left = "Fight them off, or get away", mid = string.format("%d of them", up), right = metres(d), warn = s.on})
  end
  DO["end"] = function(st, s)
    if s.told then return end
    s.told = true
    local story, text = run.story, fill(st.text)
    H.log("story %s ends with %s", run.id, st.label)
    E.stop("over", true)
    H.over(story, st, text)
  end

  -- ---------------------------------------------------------------- from step to step
  function enter()                               -- also after a load, and when a mission of the game is over
    local st = run.step
    unask()
    local keep = st.who and run.cast[st.who] and (st.kind == "talk" or st.kind == "drive" or st.kind == "follow" or st.kind == "photo") and st.who or nil
    if st.kind == "choose" then keep = run.lastWho end      -- they wait for what you decide
    run.lastWho = keep
    dismiss(keep)
    P.stop("the next step")
    run.s = {since = vh.ticks(), kept = keep ~= nil and st.kind == "talk"}
    run.entered = true
    vh.task_line(LINE)
    local pl = st.place and run.places[st.place]
    if pl and st.kind ~= "find" and not (keep and st.kind == "talk") then mark(pl, pl.name) else mark(nil) end
    if st.kind ~= "talk" and st.kind ~= "choose" and st.kind ~= "end" then vh.note{kind = "info", title = H.tr(run.story.title), text = fill(st.text), seconds = H.blind and 25 or 12} end
  end
  function E.state() return {id = run.id, step = run.step.label, has = run.has, places = run.kept, hints = run.hints} end
  function go(label)
    run.step = run.story.steps[label]
    H.save(E.state())
    H.log("step %s (%s)", label, run.step.kind)
    enter()
  end
  function E.start(id, story, places, state)     -- state: where it stood, out of the store
    E.stop("another case")
    local has, open = {}, {}
    for k in pairs(state and state.has or {}) do has[k] = true end
    for k, p in pairs(places) do open[k] = {x = p.x, y = p.y, z = p.z, name = p.name, found = p.found, spot = p.spot} end      -- with room for the spot at the kerb
    run = {id = id, story = story, has = has, places = open, kept = places, cast = {}, prompts = {}, s = {}, hints = type(state and state.hints) == "table" and state.hints or {}}
    go(state and story.steps[state.step or ""] and state.step or story.order[1].label)
  end
  function E.stop(why, quiet)
    if not run then return end
    unask()
    if run.s.asking then H.window.close(run.s.asking) end
    P.stop(why)
    mark(nil)
    vh.task_line(LINE)
    for name, q in pairs(run.cast) do run.cast[name] = nil; q.gone = nil; S.leave(q, why, why == "the game was loaded" and "stay" or "walk") end
    if not quiet then H.log("the case stops: %s", why) end
    run = nil
  end
  function E.running() return run end
  function E.go(label) if run and run.story.steps[label] then go(label) end end      -- for the tests
  function E.done(way) if run and run.step[way] then done(way) end end
  function E.read() if run and run.step.text then vh.note{kind = "info", title = H.tr(run.story.title), text = fill(run.step.text), seconds = 25} end end
  function E.text() return run and run.step.text and fill(run.step.text) or "" end
  function E.again() if run and run.entered and run.s then run.s.askAt = 0; local pl = run.step.place and run.places[run.step.place]; if pl and run.step.kind ~= "find" then mark(pl, pl.name) end end end
  function E.pause(why)                          -- a mission began: everybody goes, the step begins again afterwards
    if not run or not run.entered then return end
    run.entered = false
    unask()
    if run.s.asking then H.window.close(run.s.asking) end
    dismiss()
    P.stop(why)
    mark(nil)
    vh.task_line(LINE)
    H.log("pause: %s", why)
  end
  function E.died() if run and run.step.kind == "fight" then run.s.died = true end end
  function E.tick(me, now)                       -- twice a second
    if not run then return end
    if not run.entered then enter() end
    local st, s = run.step, run.s
    local pl = st.place and run.places[st.place]
    DO[st.kind](st, s, S.pos(me), pl and spot(pl), now)
  end
  return E
end
